// Enchanted Evening: the duel FULL cast-order draft (duelhook::t_ee_cast_draft, manifest "ee_cast": "draft"; an agent
// DRAFT for USER review). The USER (2026-12-20): "For an order I want a full list with one item per position always."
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
// Sterling Grove's sacrifice tutor (the LEAD activation). Idyllic Tutor (4) carries a range to right after Exploration.
const char* const kTutor = "#Sterling Grove: tutor";
const char* const kTable[] = {
    "Utopia Sprawl", "Wild Growth", "Idyllic Tutor", "Exploration", "Enchantress's Presence", kTutor, "Sterling Grove",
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
        CHECK(p.CastOrderRank(s, d) == p.GenericProvider::CastOrderRank(s, d));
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

TEST_CASE("EE cast-order draft ON: one item per position 2..15, Idyllic Tutor's range, unlisted after the list, hooks on")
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
    // Idyllic Tutor's range: ideal 4, cost-efficient end right after Exploration (before Enchantress's Presence); the
    // late end is also what breakpoint condemnation reads. Every other card is a point.
    const CastOrderRange r = CastOrderRangeOf(s, CoDef("Idyllic Tutor"));
    CHECK(r.ideal == 40);
    CHECK(r.cost_efficient == eecastorder::kIdyllicLate);
    CHECK(r.cost_efficient > p.CastOrderRank(s, CoDef("Exploration")));
    CHECK(r.cost_efficient < p.CastOrderRank(s, CoDef("Enchantress's Presence")));
    CHECK(p.CastOrderRankLatest(s, CoDef("Idyllic Tutor")) == eecastorder::kIdyllicLate);
    CHECK_FALSE(CastOrderRangeOf(s, CoDef("Exploration")).Ranged());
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

static int CoInHand(const GameState& g, const std::string& name)
{
    int n = 0;
    for (const Card& c : g.players[0].hand) { if (c.m_name.str() == name) { ++n; } }
    return n;
}

// A Presence and a Grove on our battlefield, the land drop spent, eight Plains on top of the library.
static GameState CoGroveBoard()
{
    GameState s = CoBoard();
    s.deck_float_wild_exact = true;
    CoPut(s, "Enchantress's Presence", 77);
    CoPut(s, "Sterling Grove", 78);
    CoPut(s, "Forest", 101);
    for (int k = 0; k < 4; ++k) { CoPut(s, "Plains", 102 + k); }
    s.players[0].lands_played_this_turn = 1;
    s.players[0].library.push_back(CoCard("Opalescence", 960));        // below the eight Plains
    s.players[0].library.push_back(CoCard("Enchanted Evening", 961));
    return s;
}

TEST_CASE("EE cast-order draft ON: Sterling Grove's lead tutor goes right before the first DRAWING cast, after Idyllic Tutor's shuffle (both worlds)")
{
    // Presence out; the line casts Idyllic Tutor (for Enchanted Evening; it SHUFFLES) and Exploration (draws), and leads
    // the Grove's tutor for Opalescence. The rule: tutor right before Exploration, so after the shuffle -- Exploration's
    // Presence draw takes Opalescence. The pre-cast pass (draft off) tutors first and the shuffle buries it.
    GameState s = CoGroveBoard();
    s.players[0].hand.push_back(CoCard("Idyllic Tutor", 30));
    s.players[0].hand.push_back(CoCard("Exploration", 31));
    DraftOn on(true);
    const std::optional<TurnSolver::Plan> plan = CoFindPlan(TurnSolver::EnumerateMainPlans(s, true),
        { { "Idyllic Tutor", "Enchanted Evening" }, { "Exploration", "" } }, "Opalescence");
    REQUIRE(plan.has_value());
    CoWorlds(s, *plan, [](const GameState& g) {
        CHECK_FALSE(CoOnBattlefield(g, "Sterling Grove"));                   // the tutor ran
        CHECK(CoOnBattlefield(g, "Exploration"));
        CHECK(CoInHand(g, "Enchanted Evening") == 1);                        // Idyllic Tutor's find
        CHECK(CoInHand(g, "Opalescence") == 1);                              // Exploration's draw took the tutored card
    });
}

TEST_CASE("EE cast-order draft ON: with a Presence out the Grove's tutor goes before the first mana Aura (both worlds)")
{
    // "We still want the Sterling Grove Tutor ability first if the earlier enchantments would draw." Wild Growth (3)
    // draws off the Presence, so the tutor goes before it: Wild Growth draws Opalescence; the top is a Plains again.
    GameState s = CoGroveBoard();
    s.players[0].hand.push_back(CoCard("Wild Growth", 30));
    DraftOn on(true);
    const std::optional<TurnSolver::Plan> plan =
        CoFindPlan(TurnSolver::EnumerateMainPlans(s, true), { { "Wild Growth", "" } }, "Opalescence");
    REQUIRE(plan.has_value());
    CoWorlds(s, *plan, [](const GameState& g) {
        CHECK_FALSE(CoOnBattlefield(g, "Sterling Grove"));
        CHECK(CoOnBattlefield(g, "Wild Growth"));
        CHECK(CoInHand(g, "Opalescence") == 1);
        REQUIRE(g.players[0].library.size() > 0);
        CHECK(g.players[0].library.RawAt(0).m_name.str() == "Plains");
    });
}

TEST_CASE("PlaceSacTutorTopLeads: before the first drawing enchantment cast; at its rank when nothing draws")
{
    DraftOn on(true);
    auto names = [](const std::vector<Action>& acts, const std::vector<int>& ord)
    {
        std::vector<std::string> v;
        for (int i : ord)
        { v.push_back(TurnSolver::IsSacTutorTopLead(acts[static_cast<std::size_t>(i)]) ? std::string(kTutor)
                                                                                         : acts[static_cast<std::size_t>(i)].card_name.str()); }
        return v;
    };
    const std::vector<Action> acts = { CoLead(), CoCast("Utopia Sprawl"), CoCast("Idyllic Tutor"), CoCast("Enchantress's Presence"),
                                       CoCast("Oblivion Ring") };
    const std::vector<int> casts = { 1, 2, 3, 4 };   // already in draft order, the lead not yet placed
    {   // Presence out: Utopia Sprawl draws -> the tutor goes first.
        GameState s = CoBoard();
        CoPut(s, "Enchantress's Presence", 77);
        std::vector<int> ord = casts;
        TurnSolver::PlaceSacTutorTopLeads(s, acts, ord);
        CHECK(names(acts, ord) == std::vector<std::string>{ kTutor, "Utopia Sprawl", "Idyllic Tutor", "Enchantress's Presence", "Oblivion Ring" });
    }
    {   // No Presence out, one cast in the line: Oblivion Ring is the first drawing cast (after the Presence cast).
        GameState s = CoBoard();
        std::vector<int> ord = casts;
        TurnSolver::PlaceSacTutorTopLeads(s, acts, ord);
        CHECK(names(acts, ord) == std::vector<std::string>{ "Utopia Sprawl", "Idyllic Tutor", "Enchantress's Presence", kTutor, "Oblivion Ring" });
    }
    {   // Nothing draws: its rank, 7 (after Idyllic Tutor, before Oblivion Ring).
        GameState s = CoBoard();
        std::vector<int> ord = { 1, 2, 4 };
        TurnSolver::PlaceSacTutorTopLeads(s, acts, ord);
        CHECK(names(acts, ord) == std::vector<std::string>{ "Utopia Sprawl", "Idyllic Tutor", kTutor, "Oblivion Ring" });
    }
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
TEST_CASE("Lock mana: Opalescence out, Enchanted Evening + Calming Verse in one main phase, Verse paid from the float")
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
