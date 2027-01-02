// memspike-fix (2027-01-01; logs/duel/memspike-fix.md): candidate lists stay lazy through the cross products.
// Each case builds one node's base plans, runs the sub-decision axes eagerly (SubdecisionAxesForTest) and lazily
// (LazySubdecisionAxesViewForTest, as SolveWithLookahead / FSLineWin request the list), and compares every index with
// Plan::operator== (every member). The claim is an IDENTITY: the scorer, indexing the lazy view, reads exactly the plans
// the eager axes build, in the same order.
//   1. The duel ATTACK-vs-HOLD fan over a lazy put-back fan (kFanHold): the members' hold variants are held lazily too.
//   2. The tutor fan x the put-back fan (the tutor variants stay whole; each one's put-back fan is lazy).
//   3. The Ponder keep-vs-shuffle pair x the put-back fan (the pair stays whole; each one's put-back fan is lazy).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/Blocking.h"
#include "ai/Combat.h"
#include "ai/DecisionProviders.h"
#include "ai/DuelDefenderModel.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/EnvFlags.h"
#include "core/EffectHandler.h"
#include "core/SpellEffects.h"
#include "core/DamageReflection.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace
{
void LoadCardsMs()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card CardMs(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
void PermMs(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = CardMs(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
}
Action CastMs(const std::string& name, const std::string& target = std::string())
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Action a;
    a.kind      = Action::Kind::CastFromHand;
    a.card_name = InternedName(name);
    a.def       = d;
    a.cost      = d->card.m_mana_cost;
    if (!target.empty()) { a.tutor_target = InternedName(target); }
    return a;
}
// An empty board on our turn 4, main 1: `lands` on our side, `hand` in hand, a library of `lib` (top first).
GameState BoardMs(const std::vector<std::string>& lands, const std::vector<std::string>& hand,
                  const std::vector<std::string>& lib)
{
    LoadCardsMs();
    Decklist deck;
    for (int i = 0; i < 40; ++i) { deck.mainboard.push_back(CardMs("Island", 0)); }
    GameState s = GoldFishRunner::SetupGame(deck, 8, 0);
    s.players[0].hand.clear();
    s.players[1].hand.clear();
    s.players[0].library = Library{};
    s.battlefield.clear();
    s.opponent_spawns = nullptr;
    s.turn_number = 4;
    s.active_player_index = 0;
    s.phase = Phase::PreCombatMain;
    s.deck_has_dredge = false;   // GameState defaults it ON; the runner clears it for a deck with no dredger
    int n = 10;
    for (const std::string& l : lands) { PermMs(s, l, n++); }
    n = 100;
    for (const std::string& h : hand) { s.players[0].hand.push_back(CardMs(h, n++)); }
    n = 500;
    for (const std::string& c : lib) { s.players[0].library.push_back(CardMs(c, n++)); }
    return s;
}
std::vector<TurnSolver::Plan> PlansMs(const std::vector<std::vector<Action>>& acts)
{
    std::vector<TurnSolver::Plan> plans(acts.size());
    for (std::size_t i = 0; i < acts.size(); ++i)
    {
        plans[i].actions = acts[i];
        plans[i].land_decided = true;
        plans[i].value = 100 - static_cast<int>(i);
    }
    return plans;
}
// Index for index, every member -- with the put-back fan's sibling id (Plan::putback_group) compared up to a consistent
// one-to-one relabelling (0 <-> 0): the two enumerations draw it from one per-thread counter the test cannot rewind, so
// the second run's ids are the first run's shifted (MTG_PB_LAZY_CANDS_VERIFY rewinds the counter instead). Labels, not
// content; the relabelling must still be a bijection, so two different fans never read as one.
void SameListMs(const std::vector<TurnSolver::Plan>& eager, const std::vector<TurnSolver::Plan>& lazy)
{
    REQUIRE(eager.size() == lazy.size());
    std::map<int, int> fwd, inv;
    for (std::size_t i = 0; i < eager.size(); ++i)
    {
        const int a = eager[i].putback_group, b = lazy[i].putback_group;
        bool ok = (a == 0) == (b == 0);
        if (ok && a != 0)
        {
            const int fa = fwd.emplace(a, b).first->second, fb = inv.emplace(b, a).first->second;
            ok = fa == b && fb == a;
        }
        CHECK_MESSAGE(ok, "index ", i, " putback_group ", a, " vs ", b);
        TurnSolver::Plan q = lazy[i];
        q.putback_group = a;
        CHECK_MESSAGE(eager[i] == q, "index ", i);
    }
}
struct ArmMs
{
    explicit ArmMs(int slot, int v) { heurarm::t_arm[static_cast<std::size_t>(slot)] = static_cast<std::int8_t>(v); }
    ~ArmMs() { heurarm::Clear(); }
};
bool HoldsMs(const TurnSolver::Plan& p, int number)
{
    return std::find(p.reflect_targets.begin(), p.reflect_targets.end(), dmgrx::AttackHoldCode(number))
        != p.reflect_targets.end();
}
const std::vector<std::string> kLibMs = { "Island", "Mountain", "Forest", "Plains", "Swamp", "Island", "Mountain",
                                          "Forest", "Plains", "Swamp", "Island", "Mountain" };
}   // namespace

TEST_CASE("memspike-fix: the duel attack-hold fan keeps a lazy put-back fan lazy, the view is the eager list")
{
    // Our Monastery Swiftspear (#10's neighbour) can stay home to block the defender's Craterhoof next turn; the plan
    // casts Brainstorm, whose put-back fan is lazy. Every member of that fan keeps the Swiftspear attacking, so each
    // member gets a hold variant: before memspike-fix the fan materialised the list and built them all whole.
    GameState s = BoardMs({ "Island", "Island", "Monastery Swiftspear" },
                          { "Brainstorm", "Lightning Bolt", "Mountain", "Forest" }, kLibMs);
    s.players[0].life = 3;
    s.players[1].life = 19;
    s.own_death_live = true;
    s.duel_hex_search = true;   // duel::PrepareDuelState's stamp
    const int spear = s.battlefield[2].card.m_number;
    REQUIRE(s.battlefield[2].card.m_name.str() == "Monastery Swiftspear");
    Permanent h;
    h.card = CardMs("Craterhoof Behemoth", GameState::kDuelProjectionBase + 20);
    h.card.m_name = "Craterhoof Behemoth (opp)";
    h.card.RehashName();
    h.def_absent = true;
    h.controller_index = h.owner_index = 1;
    h.tapped = true;
    s.battlefield.push_back(h);
    ArmMs on(heurarm::DUEL_ATTACK_HOLD, 1);
    REQUIRE(dueldef::AttackHoldFanOn(s));
    REQUIRE(dueldef::MayHoldToBlock(s, s.battlefield[2]));
    const auto base = PlansMs({ { CastMs("Brainstorm") }, {} });
    const std::vector<TurnSolver::Plan> eager = TurnSolver::SubdecisionAxesForTest(s, true, base);
    std::size_t lazy_n = 0;
    const std::vector<TurnSolver::Plan> lazy = TurnSolver::LazySubdecisionAxesViewForTest(s, true, base, lazy_n);
    SameListMs(eager, lazy);
    std::size_t clones = 0, clone_holds = 0, holds = 0;
    for (const TurnSolver::Plan& p : eager)
    {
        const bool held = HoldsMs(p, spear);
        holds += held ? 1 : 0;
        if (p.putback_choice >= 1) { ++clones; clone_holds += held ? 1 : 0; }
    }
    REQUIRE(clones > 2);               // the put-back fan...
    REQUIRE(clone_holds > 1);          // ...whose members got hold variants
    CHECK(holds > clone_holds);        // (the two base plans' own hold variants are whole, as before)
    CHECK(lazy_n == clones);           // every clone AND every clone's hold variant was held lazily
}

TEST_CASE("memspike-fix: tutor fan x put-back fan, the lazy view is the eager list")
{
    // Idyllic Tutor fans one variant per other enchantment it can find; Brainstorm in the same plan fans a put-back fan
    // over the base AND over every tutor variant (the cross product). The tutor variants stay whole, each one's
    // put-back fan is lazy.
    GameState s = BoardMs({ "Plains", "Plains", "Island", "Island" },
                          { "Idyllic Tutor", "Brainstorm", "Lightning Bolt", "Mountain" },
                          { "Opalescence", "Parallax Wave", "Sterling Grove", "Island", "Mountain", "Forest",
                            "Plains", "Swamp", "Enchantress's Presence", "Island" });
    const auto base = PlansMs({ { CastMs("Idyllic Tutor", "Opalescence"), CastMs("Brainstorm") },
                                { CastMs("Brainstorm") }, {} });
    const std::vector<TurnSolver::Plan> eager = TurnSolver::SubdecisionAxesForTest(s, true, base);
    std::size_t lazy_n = 0;
    const std::vector<TurnSolver::Plan> lazy = TurnSolver::LazySubdecisionAxesViewForTest(s, true, base, lazy_n);
    SameListMs(eager, lazy);
    std::size_t tutor_vars = 0, clones = 0, tutor_clones = 0;
    for (const TurnSolver::Plan& p : eager)
    {
        // A tutor variant: the index axis's tutor_choice (resolve mode, the default) or another named target.
        const bool tut = !p.actions.empty() && p.actions[0].card_name.str() == "Idyllic Tutor"
                      && (p.tutor_choice >= 0 || p.actions[0].tutor_target.str() != "Opalescence");
        if (p.putback_choice >= 1) { ++clones; tutor_clones += tut ? 1 : 0; }
        else if (tut) { ++tutor_vars; }
    }
    REQUIRE(tutor_vars >= 1);      // the tutor fan
    REQUIRE(tutor_clones > 1);     // the cross product: put-back clones of tutor variants
    CHECK(lazy_n == clones);       // every put-back clone (of a base or of a tutor variant) is lazy
}

TEST_CASE("memspike-fix: Ponder keep-vs-shuffle pair x put-back fan, the lazy view is the eager list")
{
    // Cyclone's keep-vs-shuffle proposal (MTG_CYCLONE_PONDER_KEEPSHUFFLE, default off) narrows Ponder's fan to the pair,
    // which varies actions[ai].ponder_keep: the later put-back axis clones both members (the cross product).
    static const CycloneProvider cyc;
    GameState s = BoardMs({ "Island", "Island", "Island" },
                          { "Ponder", "Brainstorm", "Lightning Bolt", "Mountain" }, kLibMs);
    s.m_provider = &cyc;
    ArmMs ks(heurarm::CYCLONE_PONDER_KEEPSHUFFLE, 1);
    REQUIRE(cyc.ReorderKeepShuffleOnly(s));
    const auto base = PlansMs({ { CastMs("Ponder"), CastMs("Brainstorm") }, { CastMs("Brainstorm") }, {} });
    const std::vector<TurnSolver::Plan> eager = TurnSolver::SubdecisionAxesForTest(s, true, base);
    std::size_t lazy_n = 0;
    const std::vector<TurnSolver::Plan> lazy = TurnSolver::LazySubdecisionAxesViewForTest(s, true, base, lazy_n);
    SameListMs(eager, lazy);
    std::size_t pair = 0, clones = 0, pair_clones = 0;
    for (const TurnSolver::Plan& p : eager)
    {
        const bool kept = !p.actions.empty() && p.actions[0].card_name.str() == "Ponder" && p.actions[0].ponder_keep >= 0;
        if (p.putback_choice >= 1) { ++clones; pair_clones += kept ? 1 : 0; }
        else if (kept) { ++pair; }
    }
    REQUIRE(pair == 2);            // the keep-vs-shuffle pair
    REQUIRE(pair_clones > 1);      // the cross product: put-back clones of the pair
    CHECK(lazy_n == clones);
}
