// Control-deck package P7 (reanimation), 2026-12-25. Every case is prefixed "P7 " so the integrator can filter them
// (-tc='P7*'). Sections, in commit order:
//   * core  -- the shared reanimation route (SpellEffects.h "P7 REANIMATION"): the searched target list (distinct
//              (graveyard, name) options, provider-ordered), the rank fan + #RA signatures, Reanimate's resolution and
//              life loss, the reanimation Auras (enter, return, attach, -1/-0 / +1/+1, sacrifice on leave), Dance of
//              the Dead's untap skip and its searched upkeep pay, rollout == executor for each.
//   * E31   -- Unearth's target rides the same pin (fanned only when two names are legal).
//   * cards -- the cards.json params.
// Written ahead of compilation (write-ahead batch): NOT built. Card numbers: ours < 1000; the passive opponent's from
// opponentdeck::kNumberBase (100000).
#include <doctest/doctest.h>
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDeck.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"
#include <algorithm>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
const CardDefinition& P7Def(const char* name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, name);
    return *d;
}
Card P7Card(const char* name, int number)
{
    Card c = P7Def(name).card;
    c.m_number = number;
    return c;
}
Permanent& P7Put(GameState& s, const char* name, int number, int controller = 0)
{
    Permanent p;
    p.card = P7Card(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
// Our main phase with `swamps` untapped Swamps (numbers 20..), a library of Islands, and an empty board otherwise.
GameState P7Board(int swamps = 6)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < swamps; ++k) { P7Put(s, "Swamp", 20 + k); }
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(P7Card("Island", 40 + k)); }
    return s;
}
int P7Index(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
const Permanent* P7Find(const GameState& s, int number)
{
    const int i = P7Index(s, number);
    return i < 0 ? nullptr : &s.battlefield[static_cast<std::size_t>(i)];
}
bool P7InGy(const GameState& s, int player, int number)
{
    for (const Card& c : s.players[static_cast<std::size_t>(player)].graveyard) { if (c.m_number == number) { return true; } }
    return false;
}
// Every enumerated main plan's casts of `card`, as their tutor_target pins.
std::multiset<std::string> P7CastPins(const GameState& s, const char* card)
{
    std::multiset<std::string> pins;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        {
            if ((a.kind == Action::Kind::CastFromHand || a.kind == Action::Kind::CastFromGraveyard)
                && a.card_name == card)
            { pins.insert(a.tutor_target.str()); }
        }
    }
    return pins;
}
// The first enumerated plan that casts `card` with pin `pin` and nothing else but lands / mana.
TurnSolver::Plan P7PlanWith(const GameState& s, const char* card, const std::string& pin)
{
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        int casts = 0;
        bool hit = false;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand && a.kind != Action::Kind::CastFromGraveyard) { continue; }
            ++casts;
            if (a.card_name == card && a.tutor_target.str() == pin) { hit = true; }
        }
        if (hit && casts == 1) { return p; }
    }
    FAIL("no plan casts " << card << " with pin '" << pin << "'");
    return TurnSolver::Plan{};
}
// The executor's stack resolver (TakeTurn's callback): resolves every entry, top first, through EffectHandler::Resolve.
void P7ResolveStack(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}
// Run `plan` through the rollout (ApplyPlan) and the executor (committed line + TakeTurn) on copies of `s`.
void P7BothWorlds(const GameState& s, const TurnSolver::Plan& plan, GameState& ro, GameState& ex)
{
    ro = s;
    TurnSolver::ApplyPlan(ro, plan, true);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    ex = s;
    eng.TakeTurn(ex, true, P7ResolveStack);   // a no-op resolver left the cast on the stack (nothing resolved)
}
}   // namespace

// =====================================================================================================================
// cards
// =====================================================================================================================

TEST_CASE("P7 cards: the reanimation params load as drafted")
{
    const CardParams& r = P7Def("Reanimate").params;
    CHECK(r.reanimate_target_creature);
    CHECK(r.reanimate_any_graveyard);
    CHECK(r.reanimate_lose_life_mv);
    const CardParams& a = P7Def("Animate Dead").params;
    CHECK(a.is_aura);
    CHECK(a.aura_reanimate);
    CHECK(a.aura_ltb_sacrifice_host);
    CHECK(a.aura_power_bonus == -1);
    const CardParams& d = P7Def("Dance of the Dead").params;
    CHECK(d.aura_reanimate);
    CHECK(d.reanimate_tapped);
    CHECK(d.aura_host_doesnt_untap);
    REQUIRE(d.aura_upkeep_untap_cost.has_value());
    CHECK(d.aura_upkeep_untap_cost->ManaValue() == 2);
    const CardParams& u = P7Def("Unburial Rites").params;
    CHECK(u.reanimate_target_creature);
    CHECK_FALSE(u.reanimate_any_graveyard);
    CHECK(u.flashback_cost.has_value());
    CHECK(P7Def("Soul of Innistrad").card.HasKeyword(Keyword::Deathtouch));
}

// =====================================================================================================================
// core -- the searched target list
// =====================================================================================================================

TEST_CASE("P7 core: the target list folds copies, reads both graveyards for 'a graveyard', ours first, highest MV first")
{
    GameState s = P7Board();
    s.players[0].graveyard = { P7Card("Drannith Stinger", 101), P7Card("Hollow One", 102),
                               P7Card("Drannith Stinger", 103), P7Card("Island", 104) };
    s.players[1].graveyard = { P7Card("Goblin Fireslinger", opponentdeck::kNumberBase + 5) };
    const std::vector<ReanimateOpt> any = ReanimateTargetOptions(s, 0, P7Def("Reanimate").params);
    REQUIRE(any.size() == 3);                            // fails without P7 (no such list)
    CHECK(any[0].owner == 0); CHECK(any[0].number == 102);   // Hollow One, MV 5
    CHECK(any[1].owner == 0); CHECK(any[1].number == 101);   // Stinger, the lowest-numbered copy
    CHECK(any[2].owner == 1); CHECK(any[2].number == opponentdeck::kNumberBase + 5);
    // Unburial Rites reads YOUR graveyard only.
    CHECK(ReanimateTargetOptions(s, 0, P7Def("Unburial Rites").params).size() == 2);
    CHECK(ReanimateTargetUpperBound(s, 0, P7Def("Reanimate").params) == 3);
    // No legal creature card anywhere: not castable (CR 601.2c).
    GameState e = P7Board();
    e.players[0].graveyard = { P7Card("Island", 104) };
    CHECK_FALSE(ReanimateCastHasTarget(e, 0, P7Def("Animate Dead").params));
    CHECK(ReanimateCastHasTarget(e, 0, P7Def("Lightning Bolt").params));   // off the route: always true
}

TEST_CASE("P7 core: Reanimate's target is a searched cast axis -- one variant per option rank, keyed apart")
{
    GameState s = P7Board();
    s.players[0].hand = { P7Card("Reanimate", 1) };
    s.players[0].graveyard = { P7Card("Drannith Stinger", 101), P7Card("Hollow One", 102) };
    const std::multiset<std::string> pins = P7CastPins(s, "Reanimate");
    CHECK(pins.count("RA0") >= 1);                       // fails without the fan: one unpinned cast only
    CHECK(pins.count("RA1") >= 1);
    // One legal name: a single unpinned cast (the front is the only card).
    GameState one = P7Board();
    one.players[0].hand = { P7Card("Reanimate", 1) };
    one.players[0].graveyard = { P7Card("Drannith Stinger", 101), P7Card("Drannith Stinger", 103) };
    const std::multiset<std::string> p1 = P7CastPins(one, "Reanimate");
    CHECK(p1.count("") >= 1);
    CHECK(p1.count("RA1") == 0);
    // No target: no cast at all.
    GameState none = P7Board();
    none.players[0].hand = { P7Card("Reanimate", 1) };
    CHECK(P7CastPins(none, "Reanimate").empty());
}

TEST_CASE("P7 core: a pinned Reanimate returns the searched card and loses life = its MV, rollout == executor")
{
    GameState s = P7Board();
    s.players[0].hand = { P7Card("Reanimate", 1) };
    s.players[0].graveyard = { P7Card("Drannith Stinger", 101), P7Card("Hollow One", 102) };
    GameState ro, ex;
    P7BothWorlds(s, P7PlanWith(s, "Reanimate", "RA1"), ro, ex);   // rank 1 = Drannith Stinger (MV 2)
    for (const GameState* g : { &ro, &ex })
    {
        REQUIRE(P7Find(*g, 101) != nullptr);             // fails without the pin: the front (Hollow One) returns
        CHECK(P7Find(*g, 101)->controller_index == 0);
        CHECK(P7Find(*g, 102) == nullptr);
        CHECK(P7InGy(*g, 0, 102));
        CHECK(g->players[0].life == 18);                 // lose 2 (loss, not damage)
        CHECK(P7InGy(*g, 0, 1));                         // the sorcery is in the graveyard
    }
}

TEST_CASE("P7 core: an opposing creature card comes back under OUR control and stays the opponent's card")
{
    GameState s = P7Board();
    const int opp = opponentdeck::kNumberBase + 7;
    s.players[1].graveyard = { P7Card("Hollow One", opp) };
    const std::string exact = ReanimatePinAtCast(s, 0, P7Def("Reanimate"), std::string());
    CHECK(exact == ReanimateCardPin(1, opp));
    REQUIRE(ResolveReanimateSpell(s, 0, P7Def("Reanimate"), exact));
    REQUIRE(P7Find(s, opp) != nullptr);
    CHECK(P7Find(s, opp)->controller_index == 0);
    CHECK(P7Find(s, opp)->owner_index == 1);             // CR 400.3: it dies into its owner's graveyard
    CHECK(s.players[0].life == 15);
    CHECK(s.players[1].graveyard.empty());
}

TEST_CASE("P7 core: a target gone at resolution -- nothing returns and no life is lost (CR 608.2b)")
{
    GameState s = P7Board();
    s.players[0].graveyard = { P7Card("Hollow One", 102) };
    const std::string exact = ReanimatePinAtCast(s, 0, P7Def("Reanimate"), ReanimateRankPin(0));
    s.players[0].graveyard.clear();                      // exiled in response
    s.players[0].graveyard = { P7Card("Drannith Stinger", 101) };   // another legal card is NOT a substitute
    CHECK_FALSE(ResolveReanimateSpell(s, 0, P7Def("Reanimate"), exact));
    CHECK(P7Find(s, 101) == nullptr);
    CHECK(s.players[0].life == 20);
}

// =====================================================================================================================
// core -- the reanimation Auras
// =====================================================================================================================

TEST_CASE("P7 core: Animate Dead returns the card, attaches to it, -1/-0; rollout == executor")
{
    GameState s = P7Board();
    s.players[0].hand = { P7Card("Animate Dead", 2) };
    s.players[0].graveyard = { P7Card("Drannith Stinger", 101), P7Card("Hollow One", 102) };
    CHECK(P7CastPins(s, "Animate Dead").count("RA1") >= 1);   // the target fan, not the battlefield host fan
    GameState ro, ex;
    P7BothWorlds(s, P7PlanWith(s, "Animate Dead", "RA0"), ro, ex);   // rank 0 = Hollow One
    for (const GameState* g : { &ro, &ex })
    {
        REQUIRE(P7Find(*g, 102) != nullptr);             // fails without P7: an Aura with no host is not castable
        REQUIRE(P7Find(*g, 2) != nullptr);
        CHECK(P7Find(*g, 2)->aura_attached_to == 102);
        CHECK(AuraBonusFor(*P7Find(*g, 102), *g) == std::pair<int, int>{ -1, 0 });   // 4/4 -> 3/4
        CHECK(g->aura_host_links == std::vector<int>{ 2, 102 });
    }
}

TEST_CASE("P7 core: when the reanimation Aura leaves, its creature is sacrificed; the host leaving files the Aura")
{
    GameState s = P7Board();
    s.players[0].graveyard = { P7Card("Hollow One", 102) };
    P7Put(s, "Animate Dead", 2);
    ResolveReanimationAuraEntered(s, 0, 2, P7Def("Animate Dead"), ReanimateCardPin(0, 102));
    REQUIRE(P7Find(s, 102) != nullptr);
    GameState gone = s;
    SacrificePermanentAt(gone, 0, P7Index(gone, 2));     // the Aura leaves (destroyed / bounced alike)
    SweepOrphanedAuras(gone);
    CHECK(P7Find(gone, 102) == nullptr);                 // fails without the link: the host stays
    CHECK(P7InGy(gone, 0, 102));
    CHECK(gone.aura_host_links.empty());
    GameState host = s;
    SacrificePermanentAt(host, 0, P7Index(host, 102));   // the creature leaves first
    SweepOrphanedAuras(host);
    CHECK(P7Find(host, 2) == nullptr);                   // the orphan SBA files the Aura (CR 704.5m)
    CHECK(host.aura_host_links.empty());
}

TEST_CASE("P7 core: a reanimation Aura whose target is gone does not resolve -- it goes to the graveyard")
{
    GameState s = P7Board();
    s.players[0].graveyard = { P7Card("Hollow One", 102) };
    const std::string exact = ReanimatePinAtCast(s, 0, P7Def("Animate Dead"), ReanimateRankPin(0));
    s.players[0].graveyard.clear();
    CHECK(ReanimationAuraTargetAtResolve(s, 0, P7Def("Animate Dead"), exact).empty());
}

TEST_CASE("P7 core: Dance of the Dead -- enters tapped, +1/+1, skips the untap step (rollout == executor)")
{
    GameState s = P7Board();
    s.players[0].graveyard = { P7Card("Drannith Stinger", 101) };
    P7Put(s, "Dance of the Dead", 3);
    ResolveReanimationAuraEntered(s, 0, 3, P7Def("Dance of the Dead"), ReanimateCardPin(0, 101));
    REQUIRE(P7Find(s, 101) != nullptr);
    CHECK(P7Find(s, 101)->tapped);
    CHECK(AuraBonusFor(*P7Find(s, 101), s) == std::pair<int, int>{ 1, 1 });
    GameState roll = s;
    roll.scripted_upkeep_gy_reanimate = kUpkeepReanimateDecline;   // decline the upkeep untap (ordinal 0)
    roll.deck_has_upkeep_reanimate = true;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(roll));
    GameState exec = s;
    exec.phase = Phase::Beginning;
    AIEngine eng(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine ge(eng);
    MtgTestSeam::GeUntapStep(ge, exec);
    for (const GameState* g : { &roll, &exec })
    {
        CHECK(P7Find(*g, 101)->tapped);                  // fails without the skip
        CHECK_FALSE(P7Find(*g, 20)->tapped);             // a Swamp untaps as usual
    }
}

TEST_CASE("P7 core: Dance's upkeep {1}{B} is a searched pay/decline -- pay untaps, decline keeps it tapped")
{
    GameState s = P7Board(2);
    s.deck_has_upkeep_reanimate = true;
    s.players[0].graveyard = { P7Card("Drannith Stinger", 101) };
    P7Put(s, "Dance of the Dead", 3);
    ResolveReanimationAuraEntered(s, 0, 3, P7Def("Dance of the Dead"), ReanimateCardPin(0, 101));
    // The probe sees ONE pay/decline ordinal.
    const UpkeepGyReanimateSnapshot snap = SnapshotUpkeepGyReanimate(s);
    REQUIRE(snap.untap_auras.size() == 1);               // fails without P7
    {
        GameState probe = s;
        UpkeepReanimatePickProbe pr;
        t_upkeep_reanimate_pick_probe = &pr;
        PerformUpkeepGyReanimate(probe, snap);
        t_upkeep_reanimate_pick_probe = nullptr;
        CHECK(pr.n == 1);
        CHECK(pr.size[0] == 1);
        CHECK(pr.may[0]);
    }
    GameState pay = s;
    pay.scripted_upkeep_gy_reanimate = 0;
    PerformUpkeepGyReanimate(pay, snap);
    CHECK_FALSE(P7Find(pay, 101)->tapped);
    CHECK(P7Find(pay, 20)->tapped);
    CHECK(P7Find(pay, 21)->tapped);
    GameState decline = s;
    decline.scripted_upkeep_gy_reanimate = kUpkeepReanimateDecline;
    PerformUpkeepGyReanimate(decline, snap);
    CHECK(P7Find(decline, 101)->tapped);
    CHECK_FALSE(P7Find(decline, 20)->tapped);
    // Unaffordable: no choice is offered, nothing is paid.
    GameState broke = s;
    broke.battlefield[static_cast<std::size_t>(P7Index(broke, 20))].tapped = true;
    PerformUpkeepGyReanimate(broke, SnapshotUpkeepGyReanimate(broke));
    CHECK(P7Find(broke, 101)->tapped);
}

TEST_CASE("P7 core: Unburial Rites' flashback carries its own target rank (graveyard cast pins, keyed apart)")
{
    GameState s = P7Board(4);
    P7Put(s, "Plains", 30);
    s.players[0].graveyard = { P7Card("Unburial Rites", 4), P7Card("Drannith Stinger", 101), P7Card("Hollow One", 102) };
    const std::multiset<std::string> pins = P7CastPins(s, "Unburial Rites");
    CHECK(pins.count("RA0") >= 1);                       // fails without the graveyard fan
    CHECK(pins.count("RA1") >= 1);
    GameState ro, ex;
    P7BothWorlds(s, P7PlanWith(s, "Unburial Rites", "RA1"), ro, ex);
    for (const GameState* g : { &ro, &ex })
    {
        CHECK(P7Find(*g, 101) != nullptr);
        CHECK(P7Find(*g, 102) == nullptr);
        CHECK(g->players[0].life == 20);                 // no life loss on Rites
        CHECK_FALSE(P7InGy(*g, 0, 4));                   // flashback: exiled
    }
}

// =====================================================================================================================
// E31 -- Unearth through the pin
// =====================================================================================================================

TEST_CASE("P7 E31: Unearth's target is searched when two names are legal; one name stays unpinned (Fluctuator)")
{
    GameState s = P7Board();
    s.players[0].hand = { P7Card("Unearth", 5) };
    s.players[0].graveyard = { P7Card("Drannith Stinger", 101), P7Card("Goblin Fireslinger", 102),
                               P7Card("Hollow One", 103) };
    const std::multiset<std::string> pins = P7CastPins(s, "Unearth");
    CHECK(pins.count("RA0") >= 1);                       // fails without E31: the highest-MV pick only
    CHECK(pins.count("RA1") >= 1);
    CHECK(pins.count("RA2") == 0);                       // Hollow One (MV 5) is over the cap
    GameState ro, ex;
    P7BothWorlds(s, P7PlanWith(s, "Unearth", "RA1"), ro, ex);
    for (const GameState* g : { &ro, &ex })
    {
        CHECK(P7Find(*g, 102) != nullptr);               // the Fireslinger (MV 1), not the legacy Stinger
        CHECK(P7Find(*g, 101) == nullptr);
    }
    // Fluctuator's shape: one legal name -> a single unpinned cast, the legacy pick.
    GameState f = P7Board();
    f.players[0].hand = { P7Card("Unearth", 5) };
    f.players[0].graveyard = { P7Card("Drannith Stinger", 103), P7Card("Drannith Stinger", 101), P7Card("Hollow One", 104) };
    const std::multiset<std::string> fp = P7CastPins(f, "Unearth");
    CHECK(fp.count("") >= 1);
    CHECK(fp.count("RA0") == 0);
    CHECK(ReanimatePinAtCast(f, 0, P7Def("Unearth"), std::string()) == ReanimateCardPin(0, 101));
    CHECK(ReanimateTargetIndex(f, 0, 3) == 1);           // the legacy pick is the same card (#101)
}
