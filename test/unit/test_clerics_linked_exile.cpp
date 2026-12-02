// Fiend Hunter / Leonin Relic-Warder (Clerics, 2026-12-02): the Oblivion Ring linked-exile machinery with a TYPE
// FILTER (etb_exile_until_leaves_types) and an OPTIONAL exile (etb_exile_until_leaves_optional).
//   1. the search offers decline (the base) and one pinned variant per legal target class, both sides;
//   2. a pinned own creature is exiled and linked in BOTH worlds; the Hunter leaving returns it as a new object
//      through the full enter cascade (Soul's Attendant gains);
//   3. an exiled token / opponent spawn ceases to exist;
//   4. Relic-Warder's legal set is artifacts and enchantments (Heliod whether or not it is a creature), and an
//      exile lowers devotion at once (the leave refreshes);
//   5. human play: the dig "(may exile until leaves)" modal, asked even with one target; -1 declines;
//   6. the Hunter exiling a Relic-Warder that holds Heliod returns Heliod at once;
//   7. the decline pin and the hand / devotion pins of the enumeration.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameLogger.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <functional>
#include <string>
#include <vector>

namespace
{
const char* const kHunter = "Fiend Hunter";
const char* const kWarder = "Leonin Relic-Warder";
const char* const kHeliod = "Heliod, Sun-Crowned";

const CardDefinition& LxDef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card LxZone(const std::string& name, int number)
{
    Card c = LxDef(name).card;
    c.m_number = number;
    return c;
}

int LxPut(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = LxDef(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

int LxSpawn(GameState& s, int pw, int number)
{
    Card c;
    c.m_name = std::to_string(pw) + "/" + std::to_string(pw) + " Creature";
    c.RehashName();
    c.AddType(CardType::Creature);
    c.m_power = pw;
    c.m_toughness = pw;
    c.m_number = number;
    Permanent p;
    p.card = c;
    p.controller_index = p.owner_index = 1;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

GameState LxBoard(int plains)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    int n = 100;
    for (int k = 0; k < plains; ++k) { LxPut(s, "Plains", ++n); }
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(LxZone("Plains", 910 + k)); }
    return s;
}

int LxIndex(const GameState& s, const std::string& name, int controller = -1)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        if (s.battlefield[i].card.m_name.str() == name
            && (controller < 0 || s.battlefield[i].controller_index == controller)) { return i; }
    }
    return -1;
}

int LxByNum(const GameState& s, int num)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[i].card.m_number == num) { return i; } }
    return -1;
}

void LxResolveAll(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

GameState LxRunExecutor(const GameState& s, const TurnSolver::Plan& plan)
{
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    GameState exec = s;
    eng.TakeTurn(exec, true, LxResolveAll);
    return exec;
}

void LxCheckWorlds(const GameState& s, const TurnSolver::Plan& plan,
                   const std::function<void(const GameState&)>& check)
{
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, plan, true);
    const GameState exec = LxRunExecutor(s, plan);
    for (const GameState* g : { static_cast<const GameState*>(&roll), &exec })
    {
        INFO("world: " << std::string(g == &roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
        check(*g);
    }
}

// The plan whose ONLY action casts `name` with tutor_target `pin`.
const TurnSolver::Plan* LxFindPlan(const std::vector<TurnSolver::Plan>& plans, const std::string& name,
                                   const std::string& pin = "")
{
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1) { continue; }
        const Action& a = p.actions.front();
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name && a.tutor_target.str() == pin)
        { return &p; }
    }
    return nullptr;
}

bool LxAnyPlanPins(const std::vector<TurnSolver::Plan>& plans, const std::string& name, const std::string& pin)
{
    for (const TurnSolver::Plan& p : plans)
    {
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name && a.tutor_target.str() == pin)
            { return true; }
        }
    }
    return false;
}

bool LxLinked(const GameState& g, int num, int source)
{
    for (const Card& c : g.exile)
    {
        if (c.m_number == num) { return CardIsExileUntilLeaves(c) && ExileUntilLeavesSource(c) == source; }
    }
    return false;
}

// Remove the permanent numbered `num` and fire its leave triggers (the generic leave route every chokepoint takes).
void LxLeave(GameState& g, int num)
{
    const int i = LxByNum(g, num);
    REQUIRE(i >= 0);
    const Permanent left = g.battlefield[static_cast<std::size_t>(i)];
    g.battlefield.erase(g.battlefield.begin() + i);
    FireLeavesBattlefieldTriggers(g, left.controller_index, left.card);
}

// RAII human dig chooser: records the frame, answers `answer` (an index into examined, or -1).
struct LxDig
{
    DigChooser fn;
    DigChooser* saved;
    std::string source;
    std::vector<Card> examined;
    int dflt = -2;
    int calls = 0;
    explicit LxDig(int answer) : saved(g_play_dig_chooser)
    {
        fn = [this, answer](const GameState&, int, const std::string& src, const std::vector<Card>& ex,
                            const std::vector<int>&, int d)
        { ++calls; source = src; examined = ex; dflt = d; return answer; };
        g_play_dig_chooser = &fn;
    }
    ~LxDig() { g_play_dig_chooser = saved; }
};
}   // namespace

TEST_CASE("Fiend Hunter / Relic-Warder: cards.json params")
{
    const CardParams& h = LxDef(kHunter).params;
    CHECK(h.etb_exile_nonland_until_leaves);
    CHECK(h.etb_exile_until_leaves_optional);
    CHECK(h.etb_exile_until_leaves_type_mask == 1);
    const CardParams& w = LxDef(kWarder).params;
    CHECK(w.etb_exile_until_leaves_optional);
    CHECK(w.etb_exile_until_leaves_type_mask == (2 | 4));
    CHECK(LxDef(kHunter).card.m_mana_cost.ToString() == "{1}{W}{W}");
    CHECK(LxDef(kWarder).card.m_mana_cost.ToString() == "{W}{W}");
}

TEST_CASE("Fiend Hunter: the search offers DECLINE (the base) and one pinned variant per legal target, both sides")
{
    GameState s = LxBoard(3);
    LxPut(s, "Soul Warden", 40);
    LxPut(s, "Soul's Attendant", 41);
    LxSpawn(s, 2, 700001);
    s.players[0].hand.push_back(LxZone(kHunter, 30));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* base = LxFindPlan(plans, kHunter);
    REQUIRE(base != nullptr);
    CHECK(LxFindPlan(plans, kHunter, ExileUntilLeavesPin(40)) != nullptr);
    CHECK(LxFindPlan(plans, kHunter, ExileUntilLeavesPin(41)) != nullptr);
    CHECK(LxFindPlan(plans, kHunter, ExileUntilLeavesPin(700001)) != nullptr);
    CHECK_FALSE(LxAnyPlanPins(plans, kHunter, ExileUntilLeavesDeclinePin()));   // the base IS the decline
    // The base declines in both worlds: nothing leaves.
    LxCheckWorlds(s, *base, [](const GameState& g) {
        CHECK(LxIndex(g, kHunter, 0) >= 0);
        CHECK(LxByNum(g, 40) >= 0);
        CHECK(LxByNum(g, 41) >= 0);
        CHECK(LxByNum(g, 700001) >= 0);
        CHECK(g.exile.empty());
    });
}

TEST_CASE("Fiend Hunter: a pinned own creature is exiled + linked in both worlds; the Hunter leaving returns it anew")
{
    GameState s = LxBoard(3);
    LxPut(s, "Soul Warden", 40);
    LxPut(s, "Soul's Attendant", 41);
    LxSpawn(s, 2, 700001);
    s.players[0].hand.push_back(LxZone(kHunter, 30));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* pin = LxFindPlan(plans, kHunter, ExileUntilLeavesPin(40));
    REQUIRE(pin != nullptr);
    LxCheckWorlds(s, *pin, [](const GameState& g) {
        const int hi = LxIndex(g, kHunter, 0);
        REQUIRE(hi >= 0);
        CHECK(LxByNum(g, 40) < 0);
        CHECK(LxLinked(g, 40, 30));
        CHECK(g.battlefield[static_cast<std::size_t>(hi)].linked_exile_number == 40);
        // The Hunter leaves -> Soul Warden returns as a NEW object; Soul's Attendant sees it enter.
        GameState h = g;
        const int life0 = h.players[0].life;
        LxLeave(h, 30);
        const int wi = LxByNum(h, 40);
        REQUIRE(wi >= 0);
        CHECK(h.battlefield[static_cast<std::size_t>(wi)].entered_this_turn);
        CHECK(h.players[0].life > life0);
        CHECK_FALSE(LxLinked(h, 40, 30));
    });
}

TEST_CASE("Fiend Hunter: an exiled opponent spawn (a token) ceases to exist and never returns")
{
    GameState s = LxBoard(3);
    LxSpawn(s, 2, 700001);
    LxPut(s, kHunter, 30);
    ResolveEtbExileNonlandUntilLeaves(s, 0, 30, kHunter, ExileUntilLeavesPin(700001));
    CHECK(LxByNum(s, 700001) < 0);
    CHECK(s.exile.empty());
    CHECK(s.battlefield[static_cast<std::size_t>(LxByNum(s, 30))].linked_exile_number == 0);
    LxLeave(s, 30);
    CHECK(LxByNum(s, 700001) < 0);
    // The decline pin exiles nothing even with a legal target.
    GameState t = LxBoard(3);
    LxSpawn(t, 2, 700001);
    LxPut(t, kHunter, 30);
    ResolveEtbExileNonlandUntilLeaves(t, 0, 30, kHunter, ExileUntilLeavesDeclinePin());
    CHECK(LxByNum(t, 700001) >= 0);
    // ...and the unpinned pick (the default provider) declines too.
    ResolveEtbExileNonlandUntilLeaves(t, 0, 30, kHunter);
    CHECK(LxByNum(t, 700001) >= 0);
}

TEST_CASE("Leonin Relic-Warder: legal = artifacts and enchantments (Heliod even while not a creature); never a creature")
{
    GameState s = LxBoard(3);
    LxPut(s, "Soul Warden", 40);
    LxPut(s, kHeliod, 50);
    LxPut(s, kWarder, 30);
    RefreshDevotionCreatures(s);
    REQUIRE_FALSE(s.battlefield[static_cast<std::size_t>(LxByNum(s, 50))].card.IsCreature());   // devotion 3 < 5
    const std::vector<int> legal = EtbExileNonlandLegal(s, 0, 30, &LxDef(kWarder).params);
    REQUIRE(legal.size() == 1);
    CHECK(s.battlefield[static_cast<std::size_t>(legal[0])].card.m_number == 50);
    // Fiend Hunter cannot target a non-creature Heliod.
    const std::vector<int> hl = EtbExileNonlandLegal(s, 0, 30, &LxDef(kHunter).params);
    for (int i : hl) { CHECK(s.battlefield[static_cast<std::size_t>(i)].card.m_number != 50); }
    ResolveEtbExileNonlandUntilLeaves(s, 0, 30, kWarder, ExileUntilLeavesPin(50));
    CHECK(LxByNum(s, 50) < 0);
    CHECK(LxLinked(s, 50, 30));
}

TEST_CASE("Fiend Hunter exiling a white creature lowers devotion AT ONCE: Heliod at exactly five stops being a creature")
{
    // Heliod {2}{W} (1) + Voice of the Blessed {W}{W} (2) + Soul Warden {W} (1) + Fiend Hunter {1}{W}{W} (2) = 6.
    GameState s = LxBoard(3);
    LxPut(s, kHeliod, 50);
    LxPut(s, "Voice of the Blessed", 41);
    LxPut(s, "Soul Warden", 40);
    LxPut(s, kHunter, 30);
    RefreshDevotionCreatures(s);
    REQUIRE(s.battlefield[static_cast<std::size_t>(LxByNum(s, 50))].card.IsCreature());
    ResolveEtbExileNonlandUntilLeaves(s, 0, 30, kHunter, ExileUntilLeavesPin(41));   // devotion 6 -> 4
    CHECK(LxByNum(s, 41) < 0);
    CHECK_FALSE(s.battlefield[static_cast<std::size_t>(LxByNum(s, 50))].card.IsCreature());
}

TEST_CASE("Fiend Hunter human play: the dig '(may exile until leaves)' modal, asked with ONE target; -1 declines")
{
    GameState s = LxBoard(3);
    LxSpawn(s, 2, 700001);
    LxPut(s, kHunter, 30);
    {
        LxDig dig(-1);
        ResolveEtbExileNonlandUntilLeaves(s, 0, 30, kHunter);
        CHECK(dig.calls == 1);
        CHECK(dig.source == std::string(kHunter) + " (may exile until leaves)");
        REQUIRE(dig.examined.size() == 1);
        CHECK(dig.examined[0].m_number == 700001);
        CHECK(dig.dflt == -1);
    }
    CHECK(LxByNum(s, 700001) >= 0);
    {
        LxDig dig(0);
        ResolveEtbExileNonlandUntilLeaves(s, 0, 30, kHunter);
    }
    CHECK(LxByNum(s, 700001) < 0);
}

TEST_CASE("Fiend Hunter exiling our Relic-Warder that holds Heliod: Heliod returns at once")
{
    GameState s = LxBoard(3);
    LxPut(s, kHeliod, 50);
    LxPut(s, kWarder, 31);
    ResolveEtbExileNonlandUntilLeaves(s, 0, 31, kWarder, ExileUntilLeavesPin(50));
    REQUIRE(LxByNum(s, 50) < 0);
    LxPut(s, kHunter, 30);
    ResolveEtbExileNonlandUntilLeaves(s, 0, 30, kHunter, ExileUntilLeavesPin(31));
    CHECK(LxByNum(s, 31) < 0);
    CHECK(LxLinked(s, 31, 30));
    CHECK(LxByNum(s, 50) >= 0);            // the Warder left -> its linked Heliod came back
    CHECK_FALSE(LxLinked(s, 50, 31));
}

TEST_CASE("Fiend Hunter enumeration: pins for matching hand cards and a devotion-gated God not yet a creature")
{
    GameState s = LxBoard(4);
    LxPut(s, kHeliod, 50);                 // devotion 1: not a creature now
    s.players[0].hand.push_back(LxZone(kHunter, 30));
    s.players[0].hand.push_back(LxZone("Soul Warden", 60));
    s.players[0].hand.push_back(LxZone("Soul Warden", 61));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    CHECK(LxAnyPlanPins(plans, kHunter, ExileUntilLeavesPin(50)));    // Heliod may become a creature in the plan
    CHECK(LxAnyPlanPins(plans, kHunter, ExileUntilLeavesPin(60)));    // the first Soul Warden copy
    CHECK_FALSE(LxAnyPlanPins(plans, kHunter, ExileUntilLeavesPin(61)));   // one pin per name
    CHECK_FALSE(LxAnyPlanPins(plans, kHunter, ExileUntilLeavesPin(30)));   // never the cast card itself
}
