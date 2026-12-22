// Enchanted Evening: the duel FULL cast order (duelhook::t_ee_cast_draft, manifest "ee_cast": "draft"; ADOPTED for EE
// duels by the USER 2026-12-22, Q1, so "draft" is the duel default and "generic" the A/B control arm). The USER (2026-12-20): "For an order I want a full list with one item per position always."
// and "ties are broken my hand order or something that isn't useful. We should do the tie breaking." Revised: "We should
// include abilities in the list. (like Sterling Groves tutor and Parallax Wave)" -- 15 items, two of them abilities.
//   * off (every goldfish / control / mulligan thread): the generic ranks and hooks, unchanged;
//   * on: the twelve casts and two abilities at positions 2..15 (position 1 is the land drop), every rank distinct, an
//     unlisted card after the list, name tie-break and rank-sorted opaque sets switched on, the shared executor /
//     rollout comparator (CastOrderLess) realises exactly that sequence whatever the hand order, and Sterling Grove's
//     LEAD tutor runs at position 6 in both worlds (after an earlier enchantment's Presence draw, not before it).
// Plus the land-under-lock rules check: under Enchanted Evening + Opalescence a land played from hand is a 0/0
// enchantment creature and dies to the SBA before its controller gets priority, so it never pays for a cast.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/LandPlay.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "duel/DuelRunner.h"
#include "runner/GoldFishRunner.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace
{
// The draft, one card per position (position 1 = the land drop, not a cast).
// The twelve spells of the list (order irrelevant here).
const char* const kDraft[] = {
    "Utopia Sprawl", "Wild Growth", "Exploration", "Enchantress's Presence", "Idyllic Tutor", "Sterling Grove",
    "Oblivion Ring", "Parallax Wave", "Enchanted Evening", "Force of Vigor", "Calming Verse", "Opalescence" };
// The USER's order, positions 2..14 (1 = the land drop; 15 = Parallax Wave's exile, which trails every cast). kTutor marks
// Sterling Grove's sacrifice tutor (the LEAD activation). Idyllic Tutor (2) and Enchantress's Presence (3) carry ranges.
const char* const kTutor = "#Sterling Grove: tutor";
const char* const kTable[] = {
    "Idyllic Tutor", "Enchantress's Presence", "Utopia Sprawl", "Wild Growth", "Exploration", "Sterling Grove", kTutor,
    "Oblivion Ring", "Parallax Wave", "Enchanted Evening", "Force of Vigor", "Calming Verse", "Opalescence" };

const CardDefinition& CoDef(const std::string& name)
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

Card CoCard(const std::string& name, int number)
{
    Card c = CoDef(name).card;
    c.m_number = number;
    return c;
}

const Decklist& CoDeck()
{
    static const Decklist d = [] {
        Decklist k;
        int n = 1;
        for (const char* nm : kDraft) { k.mainboard.push_back(CoCard(nm, n++)); }
        for (const char* nm : { "Forest", "Plains", "Windswept Heath" }) { k.mainboard.push_back(CoCard(nm, n++)); }
        return k;
    }();
    return d;
}

GameState CoBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.m_provider = &DetectDecisionProvider(CoDeck());
    GoldFishRunner::StampDeckTraits(s, CoDeck());
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(CoCard("Plains", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(CoCard("Plains", 100900 + k)); }
    return s;
}

int CoPut(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = CoCard(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

int CoLands(const GameState& s, int controller)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == controller && p.card.IsLand()) { ++n; } }
    return n;
}

bool CoOnBattlefield(const GameState& s, const std::string& name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return true; } }
    return false;
}

bool CoInGraveyard(const GameState& s, int player, const std::string& name)
{
    for (const Card& c : s.players[player].graveyard) { if (c.m_name.str() == name) { return true; } }
    return false;
}

// RAII: the duel thread-local the DuelRunner sets per side (false on every other thread).
struct DraftOn
{
    bool prev;
    explicit DraftOn(bool on) : prev(duelhook::t_ee_cast_draft) { duelhook::t_ee_cast_draft = on; }
    ~DraftOn() { duelhook::t_ee_cast_draft = prev; }
};

Action CoCast(const std::string& name)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = name;
    a.def = &CoDef(name);
    return a;
}
}   // namespace

TEST_CASE("EE cast order: the USER's order is the duel DEFAULT (USER Q1 2026-12-22); the thread flag stays off outside a duel")
{
    // Q1: "My order is probably good, but we do have a bit of an issue right now evaluating such changes in 1v1." -> the
    // draft is ADOPTED for EE duels: a duel side built from defaults (and a manifest without "ee_cast", BatchRunner's
    // default "draft") plays it; "generic" remains only as the A/B control arm.
    CHECK(duel::SideConfig{}.ee_cast_draft);
    // The thread-local the DuelRunner installs per side: false on every goldfish / control / mulligan thread.
    CHECK_FALSE(duelhook::t_ee_cast_draft);
}

TEST_CASE("EE cast-order draft OFF: the generic ranks and hooks, unchanged")
{
    GameState s = CoBoard();
    const DecisionProvider& p = ResolveProvider(s);
    REQUIRE(std::string(p.Name()) == "EnchantedEvening");
    DraftOn off(false);
    CHECK_FALSE(p.CastOrderTotalByName());
    CHECK_FALSE(p.OrderOpaqueCastsByRank());
    CHECK_FALSE(p.SacTutorTopLeadInCastOrder());
    CHECK(p.LandDropCastOrderRank() == -1);
    for (const char* nm : kDraft)
    {
        CAPTURE(nm);
        const CardDefinition& d = CoDef(nm);
        CHECK(p.CastOrderRank(s, d) == static_cast<const GenericProvider&>(p).GenericProvider::CastOrderRank(s, d));
    }
    // The goldfish report's values today (--cast-order-report): mana Auras 5, everything else 20.
    CHECK(p.CastOrderRank(s, CoDef("Wild Growth")) == 5);
    CHECK(p.CastOrderRank(s, CoDef("Opalescence")) == 20);
}

static Action CoLead()
{
    Action lead;
    lead.kind = Action::Kind::ActivatePermAbility;
    lead.ability_mode = Action::AbilityMode::SacTutorTop;
    lead.chosen_x = 1;
    lead.card_name = std::string("Sterling Grove");
    lead.def = &CoDef("Sterling Grove");
    return lead;
}

TEST_CASE("EE cast-order draft ON: one item per position 2..15, the two ranges, unlisted after the list, hooks on")
{
    GameState s = CoBoard();
    const DecisionProvider& p = ResolveProvider(s);
    DraftOn on(true);
    CHECK(p.CastOrderTotalByName());
    CHECK(p.OrderOpaqueCastsByRank());
    CHECK(p.SacTutorTopLeadInCastOrder());
    CHECK(p.LandDropCastOrderRank() == -1);   // the land drop is position 1 by the engine's land-first execution
    for (int i = 0; i < 13; ++i)
    {
        CAPTURE(kTable[i]);
        const int want = (i + 2) * eecastorder::kStep;
        if (std::string(kTable[i]) == kTutor)
        {
            CHECK(eecastorder::kGroveTutor == want);
            CHECK(p.CastOrderActionRank(s, CoLead(), p.CastOrderRank(s, CoDef("Sterling Grove"))) == want);
        }
        else
        {
            CHECK(eecastorder::DraftPosition(kTable[i]) * eecastorder::kStep == want);
            CHECK(p.CastOrderRank(s, CoDef(kTable[i])) == want);
        }
    }
    Action wave = CoLead();
    wave.ability_mode = Action::AbilityMode::FadeExileCreature;
    wave.chosen_x = 0;
    wave.card_name = std::string("Parallax Wave");
    wave.def = &CoDef("Parallax Wave");
    CHECK(p.CastOrderActionRank(s, wave, p.CastOrderRank(s, CoDef("Parallax Wave"))) == 15 * eecastorder::kStep);
    // The two ranges: ideal, then behind Utopia Sprawl / Wild Growth / Exploration; the late end is what breakpoint
    // condemnation reads. Every other card is a point.
    CHECK(p.CastOrderFallbackRanks(s, CoDef("Idyllic Tutor")) == std::vector<int>{ 20, 44, 54, 64 });
    CHECK(p.CastOrderFallbackRanks(s, CoDef("Enchantress's Presence")) == std::vector<int>{ 30, 46, 56, 66 });
    CHECK(p.CastOrderRankLatest(s, CoDef("Enchantress's Presence")) == 66);
    CHECK(p.CastOrderFallbackRanks(s, CoDef("Exploration")).empty());
    for (const char* other : { "Lightning Bolt", "Llanowar Elves" })
    {
        CAPTURE(other);
        CHECK(eecastorder::DraftPosition(other) == 0);
        CHECK(p.CastOrderRank(s, CoDef(other)) > eecastorder::kUnlisted);
    }
}

TEST_CASE("EE cast-order draft ON: the shared comparator realises the order whatever the hand order")
{
    GameState s = CoBoard();
    std::vector<Action> acts;
    for (int i = 12; i >= 0; --i) { acts.push_back(std::string(kTable[i]) == kTutor ? CoLead() : CoCast(kTable[i])); }
    // Two unlisted cards whose generic ranks tie: the name decides, not the plan order.
    acts.insert(acts.begin(), CoCast("Sol Ring"));
    acts.insert(acts.begin(), CoCast("Mind Stone"));
    std::vector<int> ord(acts.size());
    for (std::size_t i = 0; i < ord.size(); ++i) { ord[i] = static_cast<int>(i); }
    {
        DraftOn on(true);
        std::stable_sort(ord.begin(), ord.end(), [&](int x, int y) { return CastOrderLess(s, acts[x], acts[y]); });
    }
    std::vector<std::string> got;
    for (int i : ord)
    {
        const Action& a = acts[static_cast<std::size_t>(i)];
        got.push_back(a.kind == Action::Kind::ActivatePermAbility ? std::string(kTutor) : a.card_name.str());
    }
    std::vector<std::string> want(std::begin(kTable), std::end(kTable));
    want.push_back("Mind Stone");
    want.push_back("Sol Ring");
    CHECK(got == want);
    // Off: the ten generic-20 spells keep plan order (the defect the draft fixes) -- Opalescence, listed first in the
    // reversed hand, is cast before Enchantress's Presence.
    std::vector<Action> casts;
    for (int i = 12; i >= 0; --i) { if (std::string(kTable[i]) != kTutor) { casts.push_back(CoCast(kTable[i])); } }
    std::vector<int> off_ord(casts.size());
    for (std::size_t i = 0; i < off_ord.size(); ++i) { off_ord[i] = static_cast<int>(i); }
    std::stable_sort(off_ord.begin(), off_ord.end(), [&](int x, int y) { return CastOrderLess(s, casts[x], casts[y]); });
    auto pos = [&](const std::string& nm)
    {
        for (std::size_t k = 0; k < off_ord.size(); ++k)
        { if (casts[static_cast<std::size_t>(off_ord[k])].card_name.str() == nm) { return k; } }
        return off_ord.size();
    };
    CHECK(pos("Opalescence") < pos("Enchantress's Presence"));
}

// A plan holding exactly these hand casts (an empty target = any) plus a Sterling Grove LEAD tutor naming lead_target.
static std::optional<TurnSolver::Plan> CoFindPlan(const std::vector<TurnSolver::Plan>& plans,
                                                  std::vector<std::pair<std::string, std::string>> casts,
                                                  const std::string& lead_target)
{
    for (const TurnSolver::Plan& p : plans)
    {
        auto want = casts;
        bool lead = lead_target.empty();
        bool ok = true;
        for (const Action& a : p.actions)
        {
            if (TurnSolver::IsSacTutorTopLead(a) && !lead && !lead_target.empty() && a.tutor_target.str() == lead_target)
            { lead = true; continue; }
            if (a.kind != Action::Kind::CastFromHand) { ok = false; break; }
            auto it = std::find_if(want.begin(), want.end(), [&](const std::pair<std::string, std::string>& w)
            { return w.first == a.card_name.str() && (w.second.empty() || w.second == a.tutor_target.str()); });
            if (it == want.end()) { ok = false; break; }
            want.erase(it);
        }
        if (ok && lead && want.empty()) { return p; }
    }
    return std::nullopt;
}

// Both worlds on one plan; `check` runs on each.
static void CoWorlds(const GameState& s, const TurnSolver::Plan& plan, const std::function<void(const GameState&)>& check)
{
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, plan, true);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    GameEngine ge(eng);
    GameState exec = s;
    eng.TakeTurn(exec, true, [&ge](GameState& st) { MtgTestSeam::GeResolveStack(ge, st); });
    for (const GameState* g : { static_cast<const GameState*>(&roll), static_cast<const GameState*>(&exec) })
    {
        INFO("world: " << std::string(g == &roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
        check(*g);
    }
}

[[maybe_unused]] static int CoInHand(const GameState& g, const std::string& name)
{
    int n = 0;
    for (const Card& c : g.players[0].hand) { if (c.m_name.str() == name) { ++n; } }
    return n;
}

TEST_CASE("Under EE + Opalescence a land played from hand dies to the SBA before its controller has priority")
{
    // Rules: Enchanted Evening makes the land an enchantment, Opalescence makes it a creature with base P/T = its mana
    // value 0; CR 704.5f puts it into the graveyard at the first SBA check, which happens before any player receives
    // priority (CR 117.5), so it can never be tapped for mana.
    GameState s = CoBoard();
    CoPut(s, "Enchanted Evening", 51);
    CoPut(s, "Opalescence", 54);
    RefreshTypeStatics(s);
    s.players[0].hand.push_back(CoCard("Forest", 40));
    s.players[0].hand.push_back(CoCard("Exploration", 41));

    // The primitive: the land enters and is gone, with no mana to show for it.
    {
        GameState t = s;
        LandPlayOptions o;
        REQUIRE(PlayLandFromHand(t, 0, CoDef("Forest"), o));
        CHECK(t.players[0].lands_played_this_turn == 1);
        CHECK(CoLands(t, 0) == 0);
        CHECK(CoInGraveyard(t, 0, "Forest"));
        CHECK(AvailableManaPool(t).Total() == 0);
        CHECK(t.floating_mana.Total() == 0);
    }

    // The search: no line casts Exploration off the Forest, in either world.
    const TurnSolver::Plan pick = TurnSolver::SolveWithLookahead(s, /*is_pre_combat=*/true, /*depth=*/2);
    for (const Action& a : pick.actions)
    { CHECK_FALSE((a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Exploration")); }
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, pick, true);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, pick, true);
    GameEngine ge(eng);
    GameState exec = s;
    eng.TakeTurn(exec, true, [&ge](GameState& st) { MtgTestSeam::GeResolveStack(ge, st); });
    for (const GameState* g : { static_cast<const GameState*>(&roll), static_cast<const GameState*>(&exec) })
    {
        INFO("world: " << std::string(g == &roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
        CHECK(CoLands(*g, 0) == 0);
        CHECK_FALSE(CoOnBattlefield(*g, "Exploration"));
    }
}

// LOCK MANA (USER 2026-12-20: "if we kill the lands by casting an enchantment we must pull mana out of them first. So for
// example, Enchanted Evening + Calming Verse should be allowed even if Opalescence is out, since we can float the
// mana."). Opalescence out, nine lands, hand Enchanted Evening + Calming Verse: Evening completes the lock (every land a
// 0/0), the pre-float taps the lands first, and Verse is paid from the float -- then destroys every opposing permanent
// (all enchantments now) and, with no untapped land left, none of ours.
// MAY FAIL (2026-12-20, wip/duel-castorder): the {Evening, Verse} plan is NOT offered today. Mana floating before a
// lock kills the lands belongs to wip/duel-ee-lockmana; this probe records the gap for it (see findings.md "lock mana").
TEST_CASE("Lock mana: Opalescence out, Enchanted Evening + Calming Verse in one main phase, Verse paid from the float"
          * doctest::may_fail())
{
    for (const bool opp_ench : { true, false })
    {
        CAPTURE(opp_ench);
        GameState s = CoBoard();
        s.deck_float_wild_exact = true;
        s.players[0].lands_played_this_turn = 1;
        CoPut(s, "Opalescence", 54);
        for (int k = 0; k < 5; ++k) { CoPut(s, "Plains", 110 + k); }
        for (int k = 0; k < 4; ++k) { CoPut(s, "Forest", 120 + k); }
        CoPut(s, "Llanowar Elves", 100700, /*controller=*/1);
        if (opp_ench) { CoPut(s, "Exploration", 100701, /*controller=*/1); }
        RefreshTypeStatics(s);
        s.players[0].hand.push_back(CoCard("Enchanted Evening", 30));
        s.players[0].hand.push_back(CoCard("Calming Verse", 31));
        DraftOn on(true);
        const std::optional<TurnSolver::Plan> plan = CoFindPlan(TurnSolver::EnumerateMainPlans(s, true),
            { { "Enchanted Evening", "" }, { "Calming Verse", "" } }, std::string());
        INFO("the {Enchanted Evening, Calming Verse} plan is offered: " << plan.has_value());
        CHECK(plan.has_value());
        if (!plan.has_value()) { continue; }
        CoWorlds(s, *plan, [](const GameState& g) {
            CHECK(CoOnBattlefield(g, "Enchanted Evening"));
            CHECK(CoInGraveyard(g, 0, "Calming Verse"));
            CHECK(CoOnBattlefield(g, "Opalescence"));
            int opp = 0;
            for (const Permanent& p : g.battlefield) { if (p.controller_index == 1) { ++opp; } }
            CHECK(opp == 0);
        });
    }
}

// A plan holding exactly these hand casts (no lead, no other action kind) -- the first such variant.
static std::optional<TurnSolver::Plan> CoFindCasts(const std::vector<TurnSolver::Plan>& plans,
                                                   const std::vector<std::string>& casts)
{
    for (const TurnSolver::Plan& p : plans)
    {
        std::vector<std::string> want = casts;
        bool ok = true;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { ok = false; break; }
            auto it = std::find(want.begin(), want.end(), a.card_name.str());
            if (it == want.end()) { ok = false; break; }
            want.erase(it);
        }
        if (ok && want.empty()) { return p; }
    }
    return std::nullopt;
}

// THE PRESENCE RANGE (USER 2026-12-20: "there definitely are games where you want to play Enchantresses Presence and
// then land enchantments or Exploration. That is probably the bigger case than grove." / "The presence case definitely
// needs to work as discussed though."). Enchantress's Presence is position 3, ideal ahead of Utopia Sprawl / Wild Growth
// / Exploration (4-6) so each of them draws; it falls back behind the one whose mana (or extra land) pays for it.
// The order is observable through the draw: Presence cast first draws one card off each later enchantment.
TEST_CASE("Presence range (1) ideal end: Presence before Wild Growth when both are affordable; Wild Growth draws")
{
    GameState s = CoBoard();
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 3; ++k) { CoPut(s, "Forest", 120 + k); }
    CoPut(s, "Plains", 110);
    RefreshTypeStatics(s);
    s.players[0].hand.push_back(CoCard("Wild Growth", 30));
    s.players[0].hand.push_back(CoCard("Enchantress's Presence", 31));
    DraftOn on(true);
    const std::optional<TurnSolver::Plan> plan =
        CoFindCasts(TurnSolver::EnumerateMainPlans(s, true), { "Enchantress's Presence", "Wild Growth" });
    REQUIRE(plan.has_value());
    CoWorlds(s, *plan, [](const GameState& g) {
        CHECK(CoOnBattlefield(g, "Enchantress's Presence"));
        CHECK(CoOnBattlefield(g, "Wild Growth"));
        CHECK(g.players[0].hand.size() == 1);   // Presence first: its trigger drew off Wild Growth
        CHECK(CoInHand(g, "Plains") == 1);
    });
}

TEST_CASE("Presence range (2) fallback: Presence affordable only off the land Aura's mana -> the Aura first")
{
    for (const char* aura : { "Wild Growth", "Utopia Sprawl" })
    {
        CAPTURE(aura);
        GameState s = CoBoard();
        s.players[0].lands_played_this_turn = 1;
        for (int k = 0; k < 2; ++k) { CoPut(s, "Forest", 120 + k); }
        CoPut(s, "Plains", 110);
        RefreshTypeStatics(s);
        s.players[0].hand.push_back(CoCard(aura, 30));
        s.players[0].hand.push_back(CoCard("Enchantress's Presence", 31));
        DraftOn on(true);
        const std::optional<TurnSolver::Plan> plan =
            CoFindCasts(TurnSolver::EnumerateMainPlans(s, true), { "Enchantress's Presence", aura });
        REQUIRE(plan.has_value());
        CoWorlds(s, *plan, [aura](const GameState& g) {
            CHECK(CoOnBattlefield(g, "Enchantress's Presence"));   // paid: the Aura went first
            CHECK(CoOnBattlefield(g, aura));
            CHECK(g.players[0].hand.empty());                      // ...so Presence drew nothing
        });
    }
}

// (3) Exploration: when the extra land drop is what pays for Presence, Exploration (and the land) come first; when it
// is not needed, Presence comes first and Exploration draws. The extra drop is played at a breakpoint (site 10's
// extra-drop route: the continuation after the plan's casts), so this one is checked on the SEARCHED line
// (SolveWithLookahead) executed in both worlds, not on a hand-picked base plan.
TEST_CASE("Presence range (3) Exploration: first when its extra land pays for Presence, else after Presence")
{
    for (const bool need : { true, false })
    {
        CAPTURE(need);
        GameState s = CoBoard();
        s.players[0].lands_played_this_turn = 1;
        CoPut(s, "Forest", 120);
        CoPut(s, "Forest", 121);
        CoPut(s, "Plains", 110);
        if (!need) { CoPut(s, "Forest", 122); }
        RefreshTypeStatics(s);
        s.players[0].hand.push_back(CoCard("Exploration", 30));
        s.players[0].hand.push_back(CoCard("Enchantress's Presence", 31));
        s.players[0].hand.push_back(CoCard("Forest", 32));
        DraftOn on(true);
        const TurnSolver::Plan pick = TurnSolver::SolveWithLookahead(s, /*is_pre_combat=*/true, /*depth=*/3);
        std::string txt;
        for (const Action& a : pick.actions) { txt += a.card_name.str() + "; "; }
        MESSAGE("need=" << need << " searched plan: [" << txt << "] land='" << pick.land_to_play << "' bp_choice="
                        << pick.bp_choice << " bp_at=" << pick.bp_at);
        // Rollout: the searched plan through ApplyPlan (its breakpoint continuation included). Executor: the AI's own
        // main phase, uncommitted, as GameEngine drives it (TakeTurn + the draw re-entry) -- a committed single plan
        // carries no continuation for the executor to replay (it has no SearchLine), so it would stop at the breakpoint.
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, pick, true);
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        GameEngine ge(eng);
        GameState exec = s;
        auto resolve = [&ge](GameState& st) { MtgTestSeam::GeResolveStack(ge, st); };
        bool again = eng.TakeTurn(exec, true, resolve);
        for (int pass = 0; again && pass < 4; ++pass) { again = eng.TakeTurn(exec, true, resolve); }
        for (const GameState* gp : { static_cast<const GameState*>(&roll), static_cast<const GameState*>(&exec) })
        {
            const GameState& g = *gp;
            INFO("world: " << std::string(gp == &roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn, uncommitted)"));
            CHECK(CoOnBattlefield(g, "Exploration"));
            CHECK(CoOnBattlefield(g, "Enchantress's Presence"));
            CHECK(g.players[0].lands_played_this_turn == 2);   // the extra drop was taken
            CHECK(CoInHand(g, "Forest") == 0);
            // need: Exploration + Forest paid for Presence, so Presence drew nothing; else Presence drew off Exploration.
            CHECK(static_cast<int>(g.players[0].hand.size()) == (need ? 0 : 1));
        }
    }
}

// THE GROVE CAST THIS TURN (USER 2026-12-20: "Grove in hand and immediately sacrificing it is a real play."): position 7
// casts Sterling Grove, position 8 sacrifices it (a HAND-SOURCE lead, EmitGroveHandLeads), and the next enchantment's
// Enchantress's Presence draw takes the tutored card -- in one plan, in both worlds. Off: no hand-source lead exists.
TEST_CASE("EE cast-order draft ON: a Grove cast this turn tutors at position 8, before the next enchantment draws")
{
    GameState s = CoBoard();
    s.players[0].lands_played_this_turn = 1;
    CoPut(s, "Enchantress's Presence", 50);
    for (int k = 0; k < 4; ++k) { CoPut(s, "Plains", 110 + k); }
    for (int k = 0; k < 3; ++k) { CoPut(s, "Forest", 120 + k); }
    s.players[0].library.push_back(CoCard("Enchanted Evening", 60));   // the bottom: only the tutor reaches it
    RefreshTypeStatics(s);
    s.players[0].hand.push_back(CoCard("Opalescence", 30));
    s.players[0].hand.push_back(CoCard("Sterling Grove", 31));
    {
        DraftOn off(false);
        CHECK_FALSE(CoFindPlan(TurnSolver::EnumerateMainPlans(s, true),
                               { { "Sterling Grove", "" }, { "Opalescence", "" } }, "Enchanted Evening").has_value());
    }
    DraftOn on(true);
    const std::optional<TurnSolver::Plan> plan = CoFindPlan(TurnSolver::EnumerateMainPlans(s, true),
        { { "Sterling Grove", "" }, { "Opalescence", "" } }, "Enchanted Evening");
    REQUIRE(plan.has_value());
    CoWorlds(s, *plan, [](const GameState& g) {
        CHECK(CoInGraveyard(g, 0, "Sterling Grove"));       // sacrificed
        CHECK(CoOnBattlefield(g, "Opalescence"));
        CHECK(CoInHand(g, "Enchanted Evening") == 1);        // Opalescence's Presence draw took the tutored card
        CHECK(CoInHand(g, "Plains") == 1);                   // ...and Grove's own cast drew the old top
    });
    // A plan with the lead but no Grove cast is never offered (rule 6d: the source never enters).
    CHECK_FALSE(CoFindPlan(TurnSolver::EnumerateMainPlans(s, true), { { "Opalescence", "" } }, "Enchanted Evening")
                    .has_value());
}
