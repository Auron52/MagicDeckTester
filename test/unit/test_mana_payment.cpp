// Unit seed for the Tier C executor/rollout unification (backlog C2).
//
// The engine's rules exist twice: the executor (AIEngine) and the search rollout (TurnSolver).
// They must agree exactly, and historically each divergence was a real bug (see
// docs/design/rollout-executor-lockstep.md). These tests pin the CURRENT behaviour of the
// most-duplicated leaf -- mana payment -- as golden values, and assert the two twins produce
// IDENTICAL end-states on fixed boards. That gives the unification a seconds-long faithfulness
// check before it spends 15+ minutes on a smoke digest.
//
// Scope is deliberately tiny (backlog C2): twin units only, not a general suite.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"  // ResolveProvider -- ManaSourceRank, the scarcity-first tap order
#include "ai/EngineFlags.h"       // RpColorAnchorOn -- shared payer switch
#include "ai/HeuristicArm.h"  // heurarm::t_arm -- per-test lever control (env reads are static)
#include "ai/LandPlay.h"
#include "ai/ManaPayment.h"   // AvailableManaPool: the unified accounting pool (C1 unit 4)
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/EnvFlags.h"            // EnvPut -- portable setenv (MSVC has only _putenv_s)
#include "core/SpellEffects.h"        // CreatureAbilityPayScope (D12 payment context)
#include "core/WorkCounters.h"        // workctr::t_mute (the priced ledger's muted recompute)
#include "core/HeuristicDefaults.h"   // ResolveHeuristicDefaultsPath: exe-relative path walk

#include <string>
#include <vector>

#include "mtg_test_seam.h"   // MtgTestSeam: friend of AIEngine (executor private paths)

TEST_CASE("nested AIEngine restores the outer searched-play policy")
{
    struct Restore
    {
        bool saved = g_searched_play;
        ~Restore() { TurnSolver::SetSearchedPlay(saved); }
    } restore;
    TurnSolver::SetSearchedPlay(false);
    {
        AIEngine outer(MulliganProfile::DefaultProfile(), 0, 0);
        CHECK_FALSE(g_searched_play);
        {
            AIEngine response(MulliganProfile::DefaultProfile(), 1, 0);
            CHECK(g_searched_play);
        }
        CHECK_FALSE(g_searched_play);
    }
    {
        AIEngine outer(MulliganProfile::DefaultProfile(), 1, 0);
        CHECK(g_searched_play);
        {
            AIEngine response(MulliganProfile::DefaultProfile(), 0, 0);
            CHECK_FALSE(g_searched_play);
        }
        CHECK(g_searched_play);
    }
    CHECK_FALSE(g_searched_play);
}

namespace
{

// Load the real card database once (same data both twins see in production).
void EnsureCards()
{
    static const bool loaded = []
    {
        const auto path = ResolveHeuristicDefaultsPath("src/cards/data/cards.json");
        CardDatabase::Instance().LoadFromJson(path);
        return true;
    }();
    REQUIRE(loaded);
}

Permanent MakeLand(const std::string& name, bool tapped = false)
{
    const CardDefinition* def = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(def != nullptr, "card not in cards.json: ", name);
    Permanent p;
    p.card              = def->card;
    p.controller_index  = 0;
    p.owner_index       = 0;
    p.tapped            = tapped;
    p.entered_this_turn = false;
    return p;
}

GameState MakeBoard(const std::vector<std::string>& lands)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 3;
    for (const auto& n : lands) { s.battlefield.push_back(MakeLand(n)); }
    return s;
}

ManaCost Cost(int generic, int w = 0, int u = 0, int b = 0, int r = 0, int g = 0)
{
    ManaCost c;
    c.generic = generic; c.white = w; c.blue = u; c.black = b; c.red = r; c.green = g;
    return c;
}

// Everything a payment may touch, flattened for equality checks.
struct PayEnd
{
    bool              ok = false;
    std::vector<bool> tapped;
    int               floating_total = 0;
    int               life0 = 0, life1 = 0;
    bool              opp_lost = false;

    bool operator==(const PayEnd& o) const
    {
        return ok == o.ok && tapped == o.tapped && floating_total == o.floating_total
            && life0 == o.life0 && life1 == o.life1 && opp_lost == o.opp_lost;
    }
};

PayEnd Snapshot(const GameState& s, bool ok)
{
    PayEnd e;
    e.ok = ok;
    for (const Permanent& p : s.battlefield) { e.tapped.push_back(p.tapped); }
    e.floating_total = s.floating_mana.Total();
    e.life0 = s.players[0].life;
    e.life1 = s.players[1].life;
    e.opp_lost = s.opponent_lost_life_this_turn;
    return e;
}

// Run the EXECUTOR twin (AIEngine::TapForCost) on a copy of the board.
PayEnd RunExecutor(const GameState& board, const ManaCost& cost, bool for_creature)
{
    GameState s = board;
    AIEngine  eng;
    ManaPool  avail = AvailableManaPool(s);
    const bool ok = MtgTestSeam::TapForCost(eng, s, cost, avail, for_creature);
    return Snapshot(s, ok);
}

// Run the ROLLOUT twin (TapForCostDirect, via the C2 test seam) on a copy of the board.
PayEnd RunRollout(const GameState& board, const ManaCost& cost, bool for_creature)
{
    GameState s = board;
    const bool ok = TapForCostDirect(s, cost, for_creature);
    return Snapshot(s, ok);
}

// One cast of `name`, carrying the card's real cost (hybrid metadata included -- ColorFeasibility
// un-bakes those, so Deathrite Shaman must arrive as a {B/G} pip and not as flat black).
Action CastOf(const std::string& name, const GameState& s)
{
    const CardDefinition* def = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(def != nullptr, "card not in cards.json: ", name);
    Action a;
    a.kind           = Action::Kind::CastFromHand;
    a.cost           = EffectiveSpellCost(*def, s);
    a.is_noncreature = !def->card.IsCreature();
    return a;
}

// "Would the colour-exact gate admit this set of casts off this board?"
bool ColorExactAdmits(const GameState& board, const std::vector<std::string>& casts)
{
    const ColorFeasibility feas = BuildColorFeasibility(board);
    REQUIRE(feas.usable);            // the fixtures below all hold a multi-colour source
    std::vector<Action> cands;
    std::vector<int>    sel;
    for (const std::string& n : casts)
    { sel.push_back(static_cast<int>(cands.size())); cands.push_back(CastOf(n, board)); }
    return feas.Payable(cands, sel, ManaPool{});
}

// The same question for a hand-built cost, against either the full pool or the NON-CREATURE one.
bool ColorExactAdmitsCost(const GameState& board, const ManaCost& cost, bool noncreature)
{
    const ColorFeasibility feas = BuildColorFeasibility(board, noncreature);
    REQUIRE(feas.usable);
    Action a;
    a.kind           = Action::Kind::CastFromHand;
    a.cost           = cost;
    a.is_noncreature = noncreature;
    const std::vector<Action> cands{a};
    const std::vector<int>    sel{0};
    return feas.Payable(cands, sel, ManaPool{}, noncreature);
}

// The combined cost of those same casts, as the enumerator sums it.
ManaCost CombinedCost(const GameState& board, const std::vector<std::string>& casts)
{
    ManaCost c;
    for (const std::string& n : casts)
    {
        const ManaCost one = CastOf(n, board).cost;
        c.generic += one.generic; c.white += one.white; c.blue  += one.blue;
        c.black   += one.black;   c.red   += one.red;   c.green += one.green;
        c.colorless += one.colorless;
    }
    return c;
}

void CheckTwinsAgree(const GameState& board, const ManaCost& cost, bool for_creature,
                     bool expect_ok)
{
    const PayEnd ex = RunExecutor(board, cost, for_creature);
    const PayEnd ro = RunRollout(board, cost, for_creature);
    CAPTURE(cost.ToString());
    CHECK(ex.ok == expect_ok);
    CHECK(ro.ok == expect_ok);
    CHECK(ex == ro);
}

} // namespace

TEST_CASE("Merfolk keeps true blue sources for Spreading Seas after a first payment")
{
    EnsureCards();
    static const MerfolkProvider merfolk;
    auto seas_in_hand = [](GameState& s)
    {
        Card c;
        c.m_name = "Spreading Seas";
        c.RehashName();
        s.players[0].hand.push_back(c);
    };

    // The first Seas can spend two Islands, but doing so strands the second Seas.
    GameState two_seas = MakeBoard({"Secluded Courtyard", "Secluded Courtyard", "Island", "Island"});
    two_seas.m_provider = &merfolk;
    seas_in_hand(two_seas);
    seas_in_hand(two_seas);
    REQUIRE(TapForCostDirect(two_seas, Cost(1, 0, 1), false));
    CHECK(two_seas.battlefield[0].tapped);
    CHECK_FALSE(two_seas.battlefield[1].tapped);
    REQUIRE(TapForCostDirect(two_seas, Cost(1, 0, 1), false));

    // An Adept can use Courtyard's creature-only blue; the following Seas cannot.
    GameState adept_then_seas = MakeBoard({"Secluded Courtyard", "Secluded Courtyard",
                                           "Island", "Unclaimed Territory"});
    adept_then_seas.m_provider = &merfolk;
    seas_in_hand(adept_then_seas);
    REQUIRE(TapForCostDirect(adept_then_seas, Cost(1, 0, 1), true));
    CHECK_FALSE(adept_then_seas.battlefield[2].tapped);
    REQUIRE(TapForCostDirect(adept_then_seas, Cost(1, 0, 1), false));
}

TEST_CASE("unpayable cost: both twins fail and leave the board untouched")
{
    EnsureCards();
    const GameState board = MakeBoard({"Mountain"});
    const PayEnd before = Snapshot(board, false);

    const PayEnd ex = RunExecutor(board, Cost(2, 0, 0, 0, 1), false);
    const PayEnd ro = RunRollout(board, Cost(2, 0, 0, 0, 1), false);
    CHECK(ex == before);   // failed payment must not tap anything
    CHECK(ro == before);
}

TEST_CASE("basic payment: {1}{R} from three Mountains")
{
    EnsureCards();
    const GameState board = MakeBoard({"Mountain", "Mountain", "Mountain"});
    CheckTwinsAgree(board, Cost(1, 0, 0, 0, 1), false, true);

    // Exactly two lands tapped, none left floating.
    const PayEnd ex = RunExecutor(board, Cost(1, 0, 0, 0, 1), false);
    int tapped = 0;
    for (bool t : ex.tapped) { tapped += t ? 1 : 0; }
    CHECK(tapped == 2);
    CHECK(ex.floating_total == 0);
}

TEST_CASE("colour selection: {R}{W} from Mountain + 2 Plains")
{
    EnsureCards();
    const GameState board = MakeBoard({"Mountain", "Plains", "Plains"});
    CheckTwinsAgree(board, Cost(0, /*w=*/1, 0, 0, /*r=*/1), false, true);
    CheckTwinsAgree(board, Cost(0, /*w=*/2, 0, 0, /*r=*/1), false, true);
    CheckTwinsAgree(board, Cost(0, /*w=*/0, 0, 0, /*r=*/2), false, false);  // only one red source
}

TEST_CASE("creature-only source: Ancient Ziggurat pays creatures, never non-creatures")
{
    EnsureCards();
    const GameState board = MakeBoard({"Ancient Ziggurat"});
    CheckTwinsAgree(board, Cost(1), /*for_creature=*/true,  true);
    CheckTwinsAgree(board, Cost(1), /*for_creature=*/false, false);
}

TEST_CASE("turn-scoped reserve (floating ritual mana) drains before tapping")
{
    EnsureCards();
    GameState board = MakeBoard({"Mountain"});
    board.floating_mana.red = 2;   // as if a ritual resolved earlier this main
    CheckTwinsAgree(board, Cost(0, 0, 0, 0, /*r=*/3), false, true);   // 2 floating + 1 tap
    CheckTwinsAgree(board, Cost(0, 0, 0, 0, /*r=*/4), false, false);  // 1 short

    const PayEnd ex = RunExecutor(board, Cost(0, 0, 0, 0, 3), false);
    CHECK(ex.floating_total == 0);       // reserve consumed
    CHECK(ex.tapped == std::vector<bool>{true});
}

// ---- Colour-exact subset affordability (MTG_COLOR_EXACT) --------------------------------------
// The flat accounting pool books every multi-colour source as one `wild` that pays ANY pip, so it
// admits subsets the board cannot pay and the executor silently drops a cast. These pin the exact
// board that surfaced it (Anti-Lifegain gi=697 turn 5) and the two ways the gate must NOT overreach.

TEST_CASE("colour-exact: two white pips off one white source is rejected, one is not")
{
    EnsureCards();
    // The lever is read once into a function-local static; set it before the first call.
    EnvPut("MTG_COLOR_EXACT", "1", /*overwrite=*/true);
    const GameState board = MakeBoard({"Godless Shrine", "Grove of the Burnwillows",
                                       "Ignoble Hierarch", "Forest"});

    // What the flat pool sees: green 1 + wild 3. It says the pair is affordable...
    const ManaPool pool = AvailableManaPool(board);
    CHECK(pool.wild == 3);
    CHECK(pool.CanPay(CombinedCost(board, {"Fiery Justice", "Enlightened Tutor"})));

    // ... but only Godless Shrine makes white, and the pair needs two white pips.
    CHECK_FALSE(ColorExactAdmits(board, {"Fiery Justice", "Enlightened Tutor"}));

    // Each on its own is genuinely payable and must survive.
    CHECK(ColorExactAdmits(board, {"Fiery Justice"}));
    CHECK(ColorExactAdmits(board, {"Enlightened Tutor"}));
}

TEST_CASE("colour-exact: hybrid pips are un-baked, not demanded in their first colour")
{
    EnsureCards();
    EnvPut("MTG_COLOR_EXACT", "1", /*overwrite=*/true);
    // {B/G}{B/G} with no black source at all: payable green, and the gate must say so. Reading the
    // flat pips alone would demand BLACK twice and reject it (the pip is stored in its first colour).
    const GameState board = MakeBoard({"Breeding Pool", "Forest"});
    CHECK(ColorExactAdmits(board, {"Deathrite Shaman", "Deathrite Shaman"}));
    // Three copies off two sources is short on COUNT, whichever colour pays.
    CHECK_FALSE(ColorExactAdmits(board, {"Deathrite Shaman", "Deathrite Shaman",
                                         "Deathrite Shaman"}));
}

TEST_CASE("colour-exact: a filter land is credited its GROSS yield, in its own colours only")
{
    EnsureCards();
    EnvPut("MTG_COLOR_EXACT", "1", /*overwrite=*/true);
    // Cascade Bluffs turns one {U} into {R}{R}. The flat pool books that as one net wild, which loses
    // the fact that it can make two red -- and also the fact that it can never make WHITE. Credit the
    // gross in its own colours: permissive on count (so a real filter chain is never rejected), exact
    // on colour (so the white shortfall is still caught).
    const GameState board = MakeBoard({"Cascade Bluffs", "Island"});
    CHECK(BuildColorFeasibility(board).usable);
    // Feed the Island's {U} into the Bluffs for {R}{R}: genuinely payable, must not be rejected.
    CHECK(ColorExactAdmitsCost(board, Cost(0, 0, 0, 0, /*r=*/2), false));

    // ... but the Bluffs makes no white, so a second white pip has only one source to come from.
    const GameState wboard = MakeBoard({"Cascade Bluffs", "Island", "Godless Shrine"});
    CHECK(ColorExactAdmitsCost(wboard, Cost(0, /*w=*/1), false));
    CHECK_FALSE(ColorExactAdmitsCost(wboard, Cost(0, /*w=*/2), false));
}

TEST_CASE("colour-exact: the NON-CREATURE pool is gated too (creature-only sources dropped)")
{
    EnsureCards();
    EnvPut("MTG_COLOR_EXACT", "1", /*overwrite=*/true);
    // Ancient Ziggurat makes any colour but only for creature spells. Two white pips on a NONCREATURE
    // spell may therefore draw on Godless Shrine alone, even though the full pool holds two
    // white-capable sources -- the phantom the flat eff_nc.CanPay admits (wild 2 covers deficit 2).
    const GameState board = MakeBoard({"Ancient Ziggurat", "Godless Shrine", "Breeding Pool"});
    ManaPool flat_nc; flat_nc.wild = 2;                     // Shrine + Breeding Pool, Ziggurat dropped
    CHECK(flat_nc.CanPay(Cost(0, /*w=*/2)));                // the flat pool says {W}{W} is affordable

    CHECK(ColorExactAdmitsCost(board, Cost(0, /*w=*/2), /*noncreature=*/true)  == false);
    // A creature spell may use the Ziggurat, so the same cost is fine against the full pool.
    CHECK(ColorExactAdmitsCost(board, Cost(0, /*w=*/2), /*noncreature=*/false) == true);
}

TEST_CASE("Karoo colour identity: Azorius Chancery makes ONE blue, not two")
{
    EnsureCards();
    // "{T}: Add {W}{U}" is a fixed bundle -- one white and one blue -- not two mana of either. A
    // board whose only blue source is a Chancery therefore cannot pay {1}{U}{U}.
    const GameState board = MakeBoard({"Azorius Chancery", "Forest", "Stomping Ground"});
    CheckTwinsAgree(board, Cost(/*generic=*/1, 0, /*u=*/2), false, /*expect_ok=*/false);
    // The bundle's own colours are of course payable, and so is one blue plus generic.
    CheckTwinsAgree(board, Cost(0, /*w=*/1, /*u=*/1), false, true);
    CheckTwinsAgree(board, Cost(/*generic=*/2, 0, /*u=*/1), false, true);

    // The live case this was found on: mirrorwing_smoke_d3_s1001 gi10 turn 5. Board is four Forests
    // and one Gruul Turf ({R}{G}), i.e. exactly ONE red -- and the engine cast Mirrorwing Dragon
    // {3}{R}{R} off it and won a turn earlier for the trouble. The GT it beat was inflated by an
    // illegal payment, which is why fixing this makes the suite metric WORSE on Karoo decks.
    const GameState mw = MakeBoard({"Gruul Turf", "Forest", "Forest", "Forest", "Forest"});
    CheckTwinsAgree(mw, Cost(/*generic=*/3, 0, 0, 0, /*r=*/2), false, /*expect_ok=*/false);
    CheckTwinsAgree(mw, Cost(/*generic=*/3, 0, 0, 0, /*r=*/1), false, true);   // one red is fine
}

TEST_CASE("twin equivalence matrix: mixed board, sweep of costs")
{
    EnsureCards();
    const GameState board =
        MakeBoard({"Mountain", "Mountain", "Plains", "Plains", "Ancient Ziggurat"});
    for (int generic = 0; generic <= 5; ++generic)
    for (int r = 0; r <= 2; ++r)
    for (int w = 0; w <= 2; ++w)
    for (int fc = 0; fc <= 1; ++fc)
    {
        const ManaCost cost = Cost(generic, w, 0, 0, r);
        if (cost.ManaValue() == 0) { continue; }
        const PayEnd ex = RunExecutor(board, cost, fc != 0);
        const PayEnd ro = RunRollout(board, cost, fc != 0);
        CAPTURE(cost.ToString()); CAPTURE(fc);
        CHECK(ex == ro);
    }
}

TEST_CASE("ramp filter: FLOATING mana feeds it, so the pool credits what the payer can really make")
{
    EnsureCards();
    // Ferrous Lake is "{1},{T}: Add {U}{R}" -- a filter that needs a mana INPUT. The payment path
    // has always spent floating mana on that {1} ("use floating if any, else feed one mana from a
    // non-ramp source"), but AddSourceToPool only looked for another untapped PERMANENT, so on a
    // board whose sole feeder was the floating reserve the pool credited the Lake ZERO and every
    // cast needing it was pruned before enumeration. Found from a saved viewer artifact
    // (treasure_hunt s3/gi2 T3, verdict legal_not_enumerated): floating {R} + an untapped Ferrous
    // Lake casts Treasure Hunt {1}{U}, and none of the 24 enumerated plans contained it.
    GameState fed = MakeBoard({"Ferrous Lake"});
    fed.floating_mana.Add(Color::Red, 1);
    // NET accounting, so this cannot double-count: the floating {R} is added once by the caller and
    // the Lake contributes only its +1 net. Two total is exactly what the board makes -- spend the
    // {R}, receive {U}{R}.
    CHECK(AvailableManaPool(fed).Total() == 2);

    // And the pool is not merely optimistic here: both payment twins really can cast {1}{U} off it.
    CheckTwinsAgree(fed, Cost(1, 0, /*u=*/1), false, true);

    // With NOTHING to feed it the Lake still credits zero -- it has no free mode, so this stays a
    // credit for a real conversion rather than a phantom mana.
    const GameState starved = MakeBoard({"Ferrous Lake"});
    CHECK(AvailableManaPool(starved).Total() == 0);
    CheckTwinsAgree(starved, Cost(1, 0, /*u=*/1), false, false);

    // A PERMANENT feeder is the case that always worked; pin it beside the new one so a future
    // refactor cannot fix one by breaking the other.
    const GameState land_fed = MakeBoard({"Ferrous Lake", "Island"});
    CHECK(AvailableManaPool(land_fed).Total() == 2);
    CheckTwinsAgree(land_fed, Cost(1, 0, /*u=*/1), false, true);
}

TEST_CASE("depletion tap order: plain land first, then the depletion land with MORE counters")
{
    EnsureCards();
    // A depletion land's tap SPENDS a counter (finite; the last one sacrifices the land), so
    // (1) it ranks one slot past its plain-tier peers and (2) among depletion lands the fresher
    // copy taps first, preserving per-turn burst (see DepletionTapOrderEnabled). Motivating board:
    // treasure_hunt seed 8 T5, where Fiery Islet's sac-to-draw {1} killed a last-counter Saprazzan
    // Skerry over a fresh Island on a battlefield-order tie. Under MTG_NO_DEPLETION_TAP_ORDER=1
    // (whole-binary A/B hatch; the readers cache, so it cannot be toggled in-process) the tapped
    // patterns below revert to first-in-battlefield-order.
    auto with_dep = [](Permanent p, int n)
    {
        Counter c; c.type = Counter::Type::Depletion; c.count = n;
        p.counters.Add(c);
        return p;
    };

    // (1) TIER: {1} on [Skerry(1 counter), Island] taps the ISLAND -- exact, keeps the Skerry's
    // last counter -- even though the Skerry sits earlier on the battlefield.
    {
        GameState s;
        s.active_player_index = 0;
        s.turn_number         = 3;
        s.battlefield.push_back(with_dep(MakeLand("Saprazzan Skerry"), 1));
        s.battlefield.push_back(MakeLand("Island"));
        const PayEnd ex = RunExecutor(s, Cost(1), false);
        const PayEnd ro = RunRollout(s, Cost(1), false);
        CHECK(ex.ok); CHECK(ro.ok); CHECK(ex == ro);
        CHECK(ex.tapped == std::vector<bool>{false, true});   // Island pays; Skerry spared
        CHECK(ex.floating_total == 0);                         // and nothing over-produced
    }

    // (2) TIEBREAK: two Skerries, the battlefield-earlier one on its LAST counter. {1}{U} taps the
    // FRESHER copy (2 counters): both lands stay alive = two taps available next turn, where the
    // old first-in-order winner died for the same total mana.
    {
        GameState s;
        s.active_player_index = 0;
        s.turn_number         = 3;
        s.battlefield.push_back(with_dep(MakeLand("Saprazzan Skerry"), 1));
        s.battlefield.push_back(with_dep(MakeLand("Saprazzan Skerry"), 2));
        const PayEnd ex = RunExecutor(s, Cost(1, 0, /*u=*/1), false);
        const PayEnd ro = RunRollout(s, Cost(1, 0, /*u=*/1), false);
        CHECK(ex.ok); CHECK(ro.ok); CHECK(ex == ro);
        CHECK(ex.tapped == std::vector<bool>{false, true});   // the 2-counter copy pays
    }

    // (3) The nudge is ORDERING, not exclusion: a cost only the depletion land can pay still taps it.
    {
        GameState s;
        s.active_player_index = 0;
        s.turn_number         = 3;
        s.battlefield.push_back(with_dep(MakeLand("Saprazzan Skerry"), 2));
        s.battlefield.push_back(MakeLand("Mountain"));
        const PayEnd ex = RunExecutor(s, Cost(0, 0, /*u=*/1), false);
        const PayEnd ro = RunRollout(s, Cost(0, 0, /*u=*/1), false);
        CHECK(ex.ok); CHECK(ro.ok); CHECK(ex == ro);
        CHECK(ex.tapped == std::vector<bool>{true, false});   // only the Skerry makes {U}
    }
}

TEST_CASE("filter {C} mode pays a generic pip first in HUMAN play; the search keeps its order")
{
    EnsureCards();
    // USER 2026-08-27 (treasure_hunt s11 T6): paying a cycling cost tapped the real dual and left
    // Cascade Bluffs "up on its own" -- a feeder-less filter whose only mana is {C}. In HUMAN play
    // the filter's plain "{T}: Add {C}" now pays a generic pip first (FilterCFirstEnabled +
    // HumanPlayActive). AUTONOMOUS play keeps the historical dual-first order: the unconditional
    // tier measured WORSE on the suite everywhere it moved (regression th/hinata, zero cells
    // faster) -- the dual-first spend preserves the filter's conversion for the turn's later
    // casts. This test runs WITHOUT MTG_HUMAN_PLAY, so it pins the autonomous contract; the
    // human-play behaviour is exercised end-to-end by the viewer protocol sweep.
    {
        GameState s = MakeBoard({"Cascade Bluffs", "Island"});
        const PayEnd ex = RunExecutor(s, Cost(1), false);
        const PayEnd ro = RunRollout(s, Cost(1), false);
        CHECK(ex.ok); CHECK(ro.ok); CHECK(ex == ro);
        CHECK(ex.tapped == std::vector<bool>{false, true});   // autonomous: the mono land pays
    }
    // A COLOURED pip: the Island is the Bluffs' LAST feeder, so the adopted feed-aware reroute
    // (MTG_FEED_FILTER_FIRST, 2026-09-01) routes it THROUGH the filter -- both tap, and the
    // conversion's second unit floats for the turn's later casts instead of the filter
    // stranding as a {C}-only source. (Pre-adoption: Island paid directly, Bluffs stayed up.)
    {
        GameState s = MakeBoard({"Cascade Bluffs", "Island"});
        const PayEnd ex = RunExecutor(s, Cost(0, 0, /*u=*/1), false);
        const PayEnd ro = RunRollout(s, Cost(0, 0, /*u=*/1), false);
        CHECK(ex.ok); CHECK(ro.ok); CHECK(ex == ro);
        CHECK(ex.tapped == std::vector<bool>{true, true});    // Island feeds the Bluffs
        CHECK(ex.floating_total == 1);                        // the banked leftover {U}
    }
}

TEST_CASE("D12: Secluded Courtyard's coloured mana pays a creature-source ABILITY, cast-only lands do not")
{
    EnsureCards();
    // Burning-Fist's "{1}{R}, Discard a card" / Sethron's "{2}{B/R}" are activated abilities of
    // creature sources of the chosen type -- Secluded Courtyard's oracle text allows its restricted
    // coloured mana there; Unclaimed Territory's clause covers CASTS only. The payment context is
    // the CreatureAbilityPayScope guard the ActivatePump sites install.
    const GameState courtyard = MakeBoard({"Secluded Courtyard"});
    const GameState territory = MakeBoard({"Unclaimed Territory"});
    const ManaCost  red       = Cost(0, 0, 0, 0, /*r=*/1);

    // Outside the scope (a plain non-creature payment): both lands are {C}-only for the pip.
    CheckTwinsAgree(courtyard, red, /*for_creature=*/false, /*expect_ok=*/false);
    CheckTwinsAgree(territory, red, /*for_creature=*/false, /*expect_ok=*/false);

    {   // Inside the scope: Courtyard's colours become payment-legal...
        CreatureAbilityPayScope scope;
        CheckTwinsAgree(courtyard, red, /*for_creature=*/false, /*expect_ok=*/true);
        // ...but a cast-only land is unchanged (the clause is per-card, not per-context).
        CheckTwinsAgree(territory, red, /*for_creature=*/false, /*expect_ok=*/false);
    }

    // Scope is RAII: legality reverts once the activation payment ends.
    CheckTwinsAgree(courtyard, red, /*for_creature=*/false, /*expect_ok=*/false);
}

TEST_CASE("strict filter feed: on-colour feeds work, off-colour laundering is refused")
{
    EnsureCards();
    // Force the lever through its heurarm slot (the env read is a process-lifetime static, so a
    // test cannot toggle it via EnvPut once anything has read it). Cleared at each block's end.
    struct ArmScope
    {
        ArmScope(bool on) { heurarm::t_arm[heurarm::FILTER_FEED_STRICT] = on ? 1 : 0; }
        ~ArmScope() { heurarm::Clear(); }
    };

    const GameState island_board = MakeBoard({"Cascade Bluffs", "Island"});
    const GameState ring_board   = MakeBoard({"Cascade Bluffs", "Sol Ring"});
    const ManaCost  rr = Cost(0, 0, 0, 0, /*r=*/2);
    const ManaCost  ur = Cost(0, 0, /*u=*/1, 0, /*r=*/1);

    {   // STRICT: the Island's {U} is a legal {U/R} feed -- {R}{R} and {U}{R} must both stay payable.
        ArmScope strict(true);
        CheckTwinsAgree(island_board, rr, /*for_creature=*/false, /*expect_ok=*/true);
        CheckTwinsAgree(island_board, ur, /*for_creature=*/false, /*expect_ok=*/true);
        // Sol Ring makes only {C}, which cannot pay the {U/R} feed: without the launder the board's
        // only red is unreachable, so {R}{R} must be refused.
        CheckTwinsAgree(ring_board, rr, /*for_creature=*/false, /*expect_ok=*/false);
    }

    {   // LENIENT (the pre-fix model, still the default until adoption): the same {R}{R} is paid by
        // feeding the Bluffs with Sol Ring's {C} -- the exact laundering the strict mode removes.
        ArmScope lenient(false);
        CheckTwinsAgree(ring_board, rr, /*for_creature=*/false, /*expect_ok=*/true);
    }
}

TEST_CASE("strict filter feed: a DORK's mana feeds the filter inside a joint bill (gi68 T2 shape)")
{
    EnsureCards();
    struct ArmScope
    {
        ArmScope() { heurarm::t_arm[heurarm::FILTER_FEED_STRICT] = 1; }
        ~ArmScope() { heurarm::Clear(); }
    } strict;
    // gi68's control T2: Cascade Bluffs + Sol Ring + Ornithopter of Paradise paying the joint bill
    // of Preordain {U} + Ornithopter {2} + Ponder {U}. Strictly legal: the dork makes {U}, feeds
    // the Bluffs -> {U}{U}; Sol Ring's {C}{C} covers the generics.
    const GameState board = MakeBoard({"Cascade Bluffs", "Sol Ring", "Ornithopter of Paradise"});
    CheckTwinsAgree(board, Cost(2, 0, /*u=*/2), /*for_creature=*/false, /*expect_ok=*/true);
    // A third U is genuinely out of reach (the feed spends the dork's unit).
    CheckTwinsAgree(board, Cost(2, 0, /*u=*/3), /*for_creature=*/false, /*expect_ok=*/false);
}

TEST_CASE("strict filter feed: a DEPLETION land's burst feeds the filter (gi448 T2 shape)")
{
    EnsureCards();
    struct ArmScope
    {
        ArmScope() { heurarm::t_arm[heurarm::FILTER_FEED_STRICT] = 1; }
        ~ArmScope() { heurarm::Clear(); }
    } strict;
    auto with_dep = [](Permanent p, int n)
    {
        Counter c; c.type = Counter::Type::Depletion; c.count = n;
        p.counters.Add(c);
        return p;
    };
    // gi448's control T2: Saprazzan Skerry ({T}, remove a counter: add {U}{U}) + Cascade Bluffs
    // paying Land's Edge {1}{R}{R}. Strictly legal: one Skerry {U} feeds the Bluffs -> {R}{R},
    // the other pays the generic.
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 3;
    s.battlefield.push_back(with_dep(MakeLand("Saprazzan Skerry"), 2));
    s.battlefield.push_back(MakeLand("Cascade Bluffs"));
    CheckTwinsAgree(s, Cost(1, 0, 0, 0, /*r=*/2), /*for_creature=*/false, /*expect_ok=*/true);
    // ...and {1}{R}{R}{R} is genuinely out of reach (only two Bluffs outputs exist).
    CheckTwinsAgree(s, Cost(1, 0, 0, 0, /*r=*/3), /*for_creature=*/false, /*expect_ok=*/false);
}

TEST_CASE("feed-filter-first: the last feeder routes THROUGH the filter so a later cast keeps its feed (th gi448 T3 shape)")
{
    EnsureCards();
    // th gi448's control T3: Saprazzan Skerry (1 counter) + Cascade Bluffs + Reliquary Tower paying
    // Treasure Hunt {1}{U} TWICE. The per-cast greedy pays TH#1 from the Skerry's {U}{U} alone --
    // which SUCCEEDS, so the complete backtracker is never consulted -- and strands the Bluffs
    // (Tower is {C}-only, no strict feed left): TH#2 unpayable, a whole-turn stranding no per-cast
    // fallback can see. MTG_FEED_FILTER_FIRST reroutes the Skerry (the Bluffs' LAST feeder)
    // THROUGH the filter: same two taps float {U}{U}{U}, the leftover {U} carries (CR 500.4
    // float retention) and TH#2 pays off it plus the Tower.
    struct ArmScope
    {
        ArmScope(bool fff)
        {
            heurarm::t_arm[heurarm::FILTER_FEED_STRICT] = 1;
            heurarm::t_arm[heurarm::FEED_FILTER_FIRST]  = fff ? 1 : 0;
        }
        ~ArmScope() { heurarm::Clear(); }
    };
    auto board = []
    {
        GameState s;
        s.active_player_index = 0;
        s.turn_number         = 3;
        Permanent skerry = MakeLand("Saprazzan Skerry");
        Counter c; c.type = Counter::Type::Depletion; c.count = 1;
        skerry.counters.Add(c);
        s.battlefield.push_back(skerry);
        s.battlefield.push_back(MakeLand("Cascade Bluffs"));
        s.battlefield.push_back(MakeLand("Reliquary Tower"));
        return s;
    };
    {   // ON: both casts pay, and the twins agree on the end state.
        ArmScope on(true);
        GameState ex = board();
        AIEngine  eng;
        ManaPool  avail = AvailableManaPool(ex);
        CHECK(MtgTestSeam::TapForCost(eng, ex, Cost(1, 0, /*u=*/1), avail, false));
        CHECK(MtgTestSeam::TapForCost(eng, ex, Cost(1, 0, /*u=*/1), avail, false));
        GameState ro = board();
        CHECK(TapForCostDirect(ro, Cost(1, 0, /*u=*/1), false));
        CHECK(TapForCostDirect(ro, Cost(1, 0, /*u=*/1), false));
        CHECK(Snapshot(ex, true) == Snapshot(ro, true));
    }
    {   // OFF (the gap this lever exists for): TH#1 pays, TH#2 is strictly stranded.
        ArmScope off(false);
        GameState ro = board();
        CHECK(TapForCostDirect(ro, Cost(1, 0, /*u=*/1), false));
        CHECK_FALSE(TapForCostDirect(ro, Cost(1, 0, /*u=*/1), false));
    }
}

// USER, viewer seed 10 T3 (2026-09-05): "I want to leave black untapped and cycle until I get
// unearth and stinger in the graveyard, but the tap order is really bad and taps both black lands."
//
// Board: Canyon Slough (B/R), Fetid Pools (U/B), Capital City -- the exact Fluctuator T3 board --
// paying Fluctuator's {2}. One land must survive, and it has to be one that makes BLACK, because
// Unearth {B} is the rest of the turn. Capital City cannot be that land: its "{1},{T}: Add one
// mana of any color" needs a FEEDER, so alone it makes {C} and nothing else.
//
// The regression this pins: Capital City became an any_color_filter (0cd008cf), and
// ManaSourceRank sends every conversion source to 25 -- BEHIND a dual at 20. So the generic pips
// spent both duals and kept the one land that cannot make a colour by itself. As a plain [C] land
// it ranked 5 and spent first, which is the correct scarcity order and what this asserts.
TEST_CASE("any-colour filter spends its free {C} FIRST, sparing a real colour source (viewer s10)")
{
    EnsureCards();
    auto board = []
    {
        GameState s = MakeBoard({ "Canyon Slough", "Fetid Pools", "Capital City" });
        return s;
    };
    auto black_still_available = [](const GameState& s)
    {
        for (const Permanent& p : s.battlefield)
        {
            if (p.tapped) { continue; }
            const CardDefinition* d = CardDatabase::Instance().Lookup(p.card.m_name.str());
            if (d == nullptr || d->params.any_color_filter) { continue; }   // needs a feeder: not a source
            for (Color c : d->params.produces) { if (c == Color::Black) { return true; } }
        }
        return false;
    };
    {   // EXECUTOR twin
        GameState s = board();
        AIEngine  eng;
        ManaPool  avail = AvailableManaPool(s);
        CHECK(MtgTestSeam::TapForCost(eng, s, Cost(2), avail, false));
        CHECK_MESSAGE(black_still_available(s),
                      "Fluctuator's {2} tapped both black lands and kept the feeder-less filter");
    }
    {   // ROLLOUT twin -- lockstep, or the search plans a line the executor cannot play
        GameState s = board();
        CHECK(TapForCostDirect(s, Cost(2), false));
        CHECK_MESSAGE(black_still_available(s),
                      "rollout twin tapped both black lands");
    }
}

// PAINLAND ({T}: Add {C}. / {T}: Add {G} or {W}. This land deals 1 damage to you.) -- the two are
// SEPARATE abilities and only the coloured one hurts. A GENERIC pip must take the painless {C}
// mode (DripLandAnyPipColor's painland branch on the greedy; the {C}-first colour order in the
// backtracker); a COLOURED pip still taps the coloured ability and takes the damage.
// USER-found, EDF seed 5 (2026-09-07): the blink loop's generic pips re-tapped the painlands
// coloured every iteration, bleeding life no pip required.
TEST_CASE("painland: a generic pip taps the separate painless {C} ability")
{
    EnsureCards();
    const GameState board = MakeBoard({"Brushland"});

    const PayEnd ex = RunExecutor(board, Cost(1), false);
    const PayEnd ro = RunRollout(board, Cost(1), false);
    CHECK(ex.ok);
    CHECK(ro.ok);
    CHECK(ex.life0 == 20);   // painless (was 19: the tap paid the pip as prod[0] = {G})
    CHECK(ex == ro);

    // The coloured ability is unchanged: a {G} pip taps it and takes the printed damage.
    const PayEnd g = RunRollout(board, Cost(0, 0, 0, 0, 0, /*g=*/1), false);
    CHECK(g.ok);
    CHECK(g.life0 == 19);
}

// MANA-CACHE KEY vs LAND AURAS (USER-found twice on EDF, 2026-09-07). The payment DFS credits an
// enchanted land's bonus when the host taps, but the cache key identified a source only by
// (index, def, tapped) -- so "unpayable" cached on the bare board replayed onto the SAME board
// after an aura attached (s3 gi2: Trace of Abundance on Adarkar Wastes, '{1}{G} for Living Wish'
// falsely illegal; s6 T3: a committed Overgrowth cast silently dropped against turn 2's cached
// negative). The fixture makes the aura the ONLY route to the pip: nothing on the bare board
// produces green, so both solves reach the backtracker and the second is answered by the cache
// unless the key splits on the attach.
TEST_CASE("mana cache: attaching a land aura splits the key (no stale unpayable replay)")
{
    EnsureCards();
    GameState s = MakeBoard({"Adarkar Wastes"});
    s.battlefield[0].card.m_number = 4242;         // per-copy ID the aura attaches to
    const ManaCost cost = Cost(1, 0, 0, 0, 0, /*g=*/1);   // {1}{G}

    {   // bare board: W/U/C only -> unpayable, and the negative is cached
        GameState bare = s;
        ManaPool  leftover;
        CHECK_FALSE(TapForCostBacktrack(bare, cost, /*for_creature=*/false, ManaPool{},
                                        nullptr, nullptr, &leftover));
    }

    const CardDefinition* trace = CardDatabase::Instance().Lookup("Trace of Abundance");
    REQUIRE(trace != nullptr);
    Permanent aura;
    aura.card             = trace->card;
    aura.controller_index = 0;
    aura.owner_index      = 0;
    aura.aura_attached_to = 4242;                  // "adds an additional one mana of any color"
    s.battlefield.push_back(aura);

    ManaPool leftover;
    CHECK(TapForCostBacktrack(s, cost, /*for_creature=*/false, ManaPool{},
                              nullptr, nullptr, &leftover));
}

// TREASURE COLOURS IN THE BACKTRACKER (MTG_BT_PAYSAC_COLORS). A Treasure's `produces` is empty -- its
// "one mana of any color" lives in EffectiveProduces' pay-sac branch -- and the backtracker read the raw
// vector, so every Treasure it tapped booked {C}: it could never pay a coloured pip with one (the greedy
// always could), and on Coin Flip it cracked ~50 Treasures for useless {C} before reaching the lands
// that made the colours. Pinned: (1) a Treasure pays a coloured pip; (2) Treasures sitting FIRST in
// battlefield order are not cracked when the lands alone pay.
TEST_CASE("backtracker: a Treasure pays a coloured pip, and lands pay before Treasures")
{
    EnsureCards();
    ManaCacheClearPerGame();
    for (const bool leftover_on : { false, true })   // colour collapse runs only without out_leftover
    {
        CAPTURE(leftover_on);
        {   // {U}{R} on Mountain + Treasure: payable ONLY with the Treasure's blue
            GameState s = MakeBoard({ "Mountain", "Treasure Token" });
            s.battlefield[1].is_token = true;
            ManaPool leftover;
            CHECK(TapForCostBacktrack(s, Cost(0, 0, /*u=*/1, 0, /*r=*/1), false, ManaPool{},
                                      nullptr, nullptr, leftover_on ? &leftover : nullptr));
        }
        ManaCacheClearPerGame();
        {   // {1}{U} with two Treasures ahead of two Islands: the Islands pay, the Treasures survive
            GameState s = MakeBoard({ "Treasure Token", "Treasure Token", "Island", "Island" });
            s.battlefield[0].is_token = s.battlefield[1].is_token = true;
            ManaPool leftover;
            REQUIRE(TapForCostBacktrack(s, Cost(1, 0, /*u=*/1), false, ManaPool{},
                                        nullptr, nullptr, leftover_on ? &leftover : nullptr));
            CHECK_FALSE(s.battlefield[0].tapped);
            CHECK_FALSE(s.battlefield[1].tapped);
            CHECK(s.battlefield[2].tapped);
            CHECK(s.battlefield[3].tapped);
        }
        ManaCacheClearPerGame();
    }
}

// NO TREASURE CRACKED FOR A COLOUR THE BILL CANNOT USE (MTG_BT_GENERIC_EXCESS). Mirrorwing Dragon s7 gi6 T4 (USER
// viewer report, 2026-12-24): the whole-turn prepay's joint {G}{G} (Oracle's Restoration + Fortifying Draught) on
// Game Trail (tapped), Ignoble Hierarch (tapped), Ignoble Hierarch (summoning sick) and five Treasures cracked FOUR
// Treasures, two of them for white that nothing could spend. The backtracker took the colour collapse's generic-only
// representative (White) once per missing {G} before the total-based generic-surplus prune armed, and its first
// success kept that surplus; a sacrificed Treasure cannot be given back. Pinned, in every surfaced-pool mode of the
// backtracker: (1) that board's {G}{G} cracks exactly two Treasures, both green, nothing floats; (2) a {G} on it
// cracks exactly one. (3) The per-cast payer pays a {G} with the second Hierarch UNTAPPED off exactly one source
// and floats nothing.
TEST_CASE("backtracker: a coloured bill cracks only the Treasures it needs and floats no unneeded colour")
{
    EnsureCards();
    ManaCacheClearPerGame();
    auto reference_board = []()
    {
        GameState s = MakeBoard({ "Game Trail", "Ignoble Hierarch", "Ignoble Hierarch", "Treasure Token",
                                  "Treasure Token", "Treasure Token", "Treasure Token", "Treasure Token" });
        s.battlefield[0].tapped = true;
        s.battlefield[1].tapped = true;
        s.battlefield[2].entered_this_turn = true;   // summoning sick: cannot tap for mana
        for (std::size_t i = 3; i < s.battlefield.size(); ++i) { s.battlefield[i].is_token = true; }
        return s;
    };
    auto treasures = [](const GameState& s)
    {
        int n = 0;
        for (const Permanent& p : s.battlefield) { if (p.card.m_name == "Treasure Token") { ++n; } }
        return n;
    };
    for (int mode = 0; mode < 3; ++mode)   // 0: no surfaced pool (colour collapse on), 1: out_leftover, 2: out_full_pool
    {
        for (int greens : { 2, 1 })
        {
            CAPTURE(mode);
            CAPTURE(greens);
            GameState s = reference_board();
            ManaPool leftover, full;
            REQUIRE(TapForCostBacktrack(s, Cost(0, 0, 0, 0, 0, /*g=*/greens), false, ManaPool{}, nullptr, nullptr,
                                        mode == 1 ? &leftover : nullptr, 0, -1, 0, mode == 2 ? &full : nullptr));
            CHECK(treasures(s) == 5 - greens);
            CHECK_FALSE(s.battlefield[2].tapped);   // the sick Hierarch
            if (mode == 1) { CHECK(leftover.Total() == 0); }
            if (mode == 2) { CHECK(full.green == greens); CHECK(full.Total() == greens); }
            ManaCacheClearPerGame();
        }
    }
    {
        GameState s = reference_board();
        s.battlefield[2].entered_this_turn = false;   // the second Hierarch can tap
        REQUIRE(TapForCostDirect(s, Cost(0, 0, 0, 0, 0, /*g=*/1), /*for_creature=*/false));
        // Which one source pays is the payer's policy (a Treasure ahead of an attacker: the measured Mirrorwing
        // ruling, docs/design/mw-treasure-vs-dork-generalisation.md); that it is exactly ONE, and nothing floats, is not.
        INFO("treasures=" << treasures(s) << " hierarch_tapped=" << s.battlefield[2].tapped);
        CHECK((5 - treasures(s)) + (s.battlefield[2].tapped ? 1 : 0) == 1);
        CHECK(s.floating_mana.Total() == 0);
    }
    ManaCacheClearPerGame();
}

TEST_CASE("storage land backtracker releases every counter and caches the full burst")
{
    EnsureCards();
    ManaCacheClearPerGame();
    for (const std::string& name : { "Dwarven Hold", "Mercadian Bazaar" })
    {
        CAPTURE(name);
        for (int pass = 0; pass < 2; ++pass) // second payment may replay the cached tap
        {
            GameState s = MakeBoard({ name });
            s.battlefield[0].storage_counters = 3;
            ManaPool leftover;
            REQUIRE(TapForCostBacktrack(s, Cost(2), false, ManaPool{},
                                        nullptr, nullptr, &leftover));
            CHECK(s.battlefield[0].tapped);
            CHECK(s.battlefield[0].storage_counters == 0);
            CHECK(leftover.red == 1);
        }
    }
    ManaCacheClearPerGame();
}

// A MUTED RECOMPUTE LEAVES NO TRACE (Hydras P5). Under workctr::t_mute the plan caches' priced ledger recomputes
// what its virtual cache served (or replayed); whether that recompute runs at all depends on the real plan cache's
// residency, so an entry it stored would let later COUNTED payments count less, and units would follow the byte pool.
TEST_CASE("mana cache: a solve under workctr::t_mute leaves no entry once the mute ends")
{
    EnsureCards();
    ManaCacheClearPerGame();
    const GameState s = MakeBoard({"Adarkar Wastes"});
    const ManaCost cost = Cost(1, 0, 0, 0, 0, /*g=*/1);   // {1}{G}: unpayable, and a negative is always stored
    {
        GameState b = s;
        ManaPool leftover;
        ++workctr::t_mute;
        CHECK_FALSE(TapForCostBacktrack(b, cost, /*for_creature=*/false, ManaPool{}, nullptr, nullptr, &leftover));
        --workctr::t_mute;
        ManaCacheMuteEnd();   // what pledger::Mute does when the outermost mute ends: drop the mute overlay
    }
    CHECK(ManaCacheSizeForTest() == 0);
    {
        GameState b = s;
        ManaPool leftover;
        CHECK_FALSE(TapForCostBacktrack(b, cost, /*for_creature=*/false, ManaPool{}, nullptr, nullptr, &leftover));
    }
    CHECK(ManaCacheSizeForTest() == 1);   // the same solve, counted, stores as before
    ManaCacheClearPerGame();
}

// MANA-CACHE KEY vs SCALED MANA DORKS (2026-10-06, the pooled-suite-only SelesnyaLifegain play
// flicker). Elvish Archdruid / Priest of Titania tap for the live Elf count and Accomplished
// Alchemist for this turn's life gained -- inputs outside every source's (def, tapped), so a
// non-source Elf (Wellwisher) or a life gain changes the payment without changing what the key saw.
// The cache is thread_local and outlives a game and a batch job, so an entry stored at one count and
// replayed at another made a game's play depend on which games had shared its worker
// (MTG_MANA_CACHE_VERIFY: 7,937 stale hits in one Selesnya d3 game). Each pair below poses the SAME
// source board and cost twice, differing only in the scaled yield; the second answer must be its
// own, in BOTH directions (a stale negative and a stale positive).
TEST_CASE("mana cache: a scaled dork's live yield splits the key (Elf count, life gained)")
{
    EnsureCards();
    const ManaCost cost = Cost(2, 0, 0, 0, 0, /*g=*/1);   // {2}{G}

    // Forest + Elvish Archdruid: 1 + (1 Elf) = 2 mana. + Wellwisher (an Elf, not a mana source):
    // 1 + 2 = 3 mana. Wellwisher is not a source, so both boards present the same source list.
    const GameState lone = MakeBoard({"Forest", "Elvish Archdruid"});
    GameState with_elf = lone;
    with_elf.battlefield.push_back(MakeLand("Wellwisher"));

    {   // stale NEGATIVE: unpayable first, then the grown board must still pay
        GameState a = lone;  ManaPool la;
        CHECK_FALSE(TapForCostBacktrack(a, cost, false, ManaPool{}, nullptr, nullptr, &la));
        GameState b = with_elf;  ManaPool lb;
        CHECK(TapForCostBacktrack(b, cost, false, ManaPool{}, nullptr, nullptr, &lb));
    }
    {   // stale POSITIVE: payable first (cached), then the smaller board must refuse
        const ManaCost c2 = Cost(2, 0, 0, 0, 0, 2);   // {2}{G}{G}: 4 = Forest + 3-Elf Archdruid
        GameState two = with_elf;
        two.battlefield.push_back(MakeLand("Wellwisher"));
        ManaPool lt;
        CHECK(TapForCostBacktrack(two, c2, false, ManaPool{}, nullptr, nullptr, &lt));
        GameState one = with_elf;  ManaPool lo;
        CHECK_FALSE(TapForCostBacktrack(one, c2, false, ManaPool{}, nullptr, nullptr, &lo));
    }

    // Accomplished Alchemist: max(1, life gained this turn) of one colour.
    if (CardDatabase::Instance().Lookup("Accomplished Alchemist") != nullptr)
    {
        const GameState alch = MakeBoard({"Forest", "Accomplished Alchemist"});
        GameState gained = alch;
        gained.players[0].life_gained_this_turn = 2;      // Alchemist yields 2 -> 3 total
        GameState none = alch;                            // Alchemist yields 1 -> 2 total
        ManaPool lg, ln;
        CHECK(TapForCostBacktrack(gained, cost, false, ManaPool{}, nullptr, nullptr, &lg));
        CHECK_FALSE(TapForCostBacktrack(none, cost, false, ManaPool{}, nullptr, nullptr, &ln));
    }
}

// ENERGY REFUND ON FAILED PAYMENT (USER-found, EDF s3 T2, 2026-09-07: "Fertile Ground -> Adarkar
// Wastes was silently ignored"). tap_source spends Aether Hub's {E} as part of the coloured tap's
// activation cost, but the total-failure restore in TapForCostSharedOnce put back the battlefield,
// life and graveyard and NOT the energy -- so the aura-host RESERVED attempt (which must fail, the
// host being the only other source) burned the Hub's {E}, and the unreserved retry found a
// spent-out Hub with no coloured mode and dropped a payable cast. The failing-then-payable pair
// below is that exact shape.
TEST_CASE("failed payment refunds Aether Hub energy (the retry must see it)")
{
    EnsureCards();
    GameState s = MakeBoard({"Aether Hub", "Adarkar Wastes"});
    s.players[0].energy_counters = 1;
    // {G}{G}: the Hub's energy mode covers one G, nothing covers the second -> must fail...
    CHECK_FALSE(TapForCostDirect(s, Cost(0, 0, 0, 0, 0, /*g=*/2), false));
    CHECK(s.players[0].energy_counters == 1);   // leaked to 0 before the fix
    // ...and the SAME state must still pay {1}{G} (the cast the leak was dropping).
    CHECK(TapForCostDirect(s, Cost(1, 0, 0, 0, 0, /*g=*/1), false));
    CHECK(s.players[0].energy_counters == 0);   // the successful payment spends it for real
}

// A GENERIC PIP NEVER SPENDS {E} (MTG_ENERGY_C_MODE, default ON; the s13_gi12 report: "I should have
// the energy to drake, but I cannot"). DripLandAnyPipColor is the last word on which mode a source
// takes for a generic pip, and for Aether Hub it must return the FREE {C} whatever colour the
// caller's line-demand pick (LineDemandAnyPipColor) offered -- the coloured modes cost the {E}.
// Pinned here directly because the end-to-end witness lost its power: since b513fcf93 (generic pips
// read the line NET of the payment's own coloured pips) the seed-13 Overgrowth line owes nothing
// beyond its own {G}, so the line-demand pick is the Hub's prod[0] = {C} and the lever is never
// reached on that board (test/manual_tap_check.py arm i). A board where a LATER cast in the same
// line owes a Hub colour still reaches it.
TEST_CASE("a generic pip takes Aether Hub's free {C}, never an energy-paid colour")
{
    EnsureCards();
    const GameState s = MakeBoard({"Aether Hub", "Forest"});
    const CardDefinition* hub = CardDatabase::Instance().Lookup("Aether Hub");
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    REQUIRE(hub != nullptr);
    REQUIRE(forest != nullptr);
    for (Color pick : { Color::White, Color::Blue, Color::Black, Color::Red, Color::Green })
    {
        CHECK(DripLandAnyPipColor(s, 0, *hub, pick) == Color::Colorless);
    }
    // ...and the override is the Hub's own: a plain land keeps the pick it was handed.
    CHECK(DripLandAnyPipColor(s, 0, *forest, Color::Green) == Color::Green);
}

// GENERIC PIPS MUST NOT EAT THE COLOURLESS A {C} PIP NEEDS (USER-found, EDF seed 5 reference,
// 2026-09-07: "we drain the colourless before green even when the colourless matters").
//
// Essence Depleter's drain is {1}{C}. Paying it from a go-off float of {G:24, C:37} used to take
// TWO colourless -- one for the {C} pip and one for the GENERIC -- while 24 green sat untouched,
// so the bank paid for half the drains it should have. The mana is already FLOATING at that point
// (the blink loop untapped and banked it), so the old rationale for the default order -- "a drain
// can just tap a colourless land each pass" -- has no lands left to tap. A cost carrying a {C} pip
// now pushes colourless to the BACK of its own generic order.
TEST_CASE("a {C}-pip cost pays its generic from a COLOUR, sparing colourless for the pip")
{
    ManaCost drain = Cost(1);                     // {1}{C}: Essence Depleter
    drain.colorless = 1;
    ManaPool pool;  pool.green = 24; pool.colorless = 37;
    SpendFloatingTowardCost(pool, drain, /*keep_flexible=*/false);
    CHECK(drain.generic == 0);                    // fully paid
    CHECK(drain.colorless == 0);
    CHECK(pool.colorless == 36);                  // the PIP only -- was 35 before the fix
    CHECK(pool.green == 23);                      // the generic came out of green

    // No colour to spare -> colourless still pays the generic; the cost must never go unpaid.
    ManaCost only_c = Cost(1);  only_c.colorless = 1;
    ManaPool cpool;  cpool.colorless = 5;
    SpendFloatingTowardCost(cpool, only_c, false);
    CHECK(only_c.generic == 0);
    CHECK(only_c.colorless == 0);
    CHECK(cpool.colorless == 3);

    // A cost with NO {C} pip is untouched by this rule (colourless stays first in the generic
    // order, which is what every measurement outside an Eldrazi deck was taken under).
    ManaCost plain = Cost(2);
    ManaPool ppool;  ppool.colorless = 2; ppool.green = 2;
    SpendFloatingTowardCost(ppool, plain, false);
    CHECK(plain.generic == 0);
    CHECK(ppool.colorless == 0);
    CHECK(ppool.green == 2);
}

// ---------------------------------------------------------------------------------------------
// A COLOURLESS-ONLY SOURCE TAPS BEFORE A MONO-COLOURED ONE (eaccc120).
//
// THIS RULE HAD NO LIST-INDEPENDENT TEST, AND ITS ONLY GUARD WENT SILENTLY RED. `eaccc120`
// ("fix(mana): a COLOURLESS-only source must tap before a mono-coloured one") shipped with exactly
// one check: `testColorlessFirstTapOrder` in test/viewer_client_check.js, which walks a REAL game of
// StompySurprise seed 9 and hard-codes `queueCard('Wirewood Lodge', 'land')`. StompySurprise was
// later revised and its predecessor archived to decks/Stompy Surprise/v1-arborelf-worldspine4/ --
// **Wirewood Lodge is in the archived list and absent from the shipped one**. So the card can never
// be in hand, the line cannot be built, the commit does nothing, and the check has been failing ever
// since on two assertions that read like an engine regression ("Sol Ring resolved", "Natural Order
// actually left hand") while the engine was fine.
//
// Two lessons, both worth more than the rule itself:
//   * A viewer check that names CARDS is coupled to a DECKLIST, and the deck-revision convention
//     (CLAUDE.md: archive the predecessor as v<N>-<slug>/) has no step that sweeps the checks. A
//     rule whose only guard is such a check is one list revision away from unguarded.
//   * The property is a pure function of two CardDefinitions. It never needed a game walk.
//
// So it is pinned here instead: no deck, no seed, no shuffle, nothing a list revision can reach.
// The ordering is the whole claim -- LOWER rank taps EARLIER -- and it is asserted as an inequality
// rather than against the literal rungs (5 and 10), because the rungs around it have been renumbered
// repeatedly by later measured tiers and the INVARIANT is what eaccc120 bought.
TEST_CASE("scarcity-first: a {C}-only land outranks a mono-coloured one (eaccc120)")
{
    EnsureCards();

    // No {C} SINK on the board and no untap-burst target, so both of the tiers that deliberately
    // INVERT this rule are dormant: an Eldrazi-style {C} pip sink sends the colourless land to 59
    // ("last of the lands"), and a live Wirewood Lodge burst sends it to 63. Those are separate,
    // measured reserves with their own reasons; this case pins the plain ladder underneath them.
    const GameState s = MakeBoard({"Forest"});
    const DecisionProvider& prov = ResolveProvider(s);

    // Reliquary Tower is the clean {C}-only land in cards.json: its only parameter is
    // `no_max_hand_size`, so it trips none of the reserve tiers (no animate, no storage, no scaled
    // yield, no untap burst) and lands on the plain ladder this rung governs.
    const CardDefinition* tower  = CardDatabase::Instance().Lookup("Reliquary Tower");
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    REQUIRE(tower  != nullptr);
    REQUIRE(forest != nullptr);

    const int c_only = prov.ManaSourceRank(s, *tower);
    const int mono   = prov.ManaSourceRank(s, *forest);

    // THE CLAIM: spend the least flexible first. A {C}-only source pays generic pips only; a
    // Forest's {G} pays generic AND green, so the Forest must be kept back. Before eaccc120 both
    // read as "mono" (ncol == 1) and tied, which let a GENERIC pip eat the coloured source and
    // strand a later cast's coloured pips in the same turn.
    CHECK(c_only < mono);

    // ...and it must not have overshot into the RESERVE band. Everything at 60 and above is
    // deliberately held back (animated manland 60, scaled dork/land 61, storage 62, untap burst 63,
    // creatures 64+); a plain {C} land belongs in front of the plain lands, not behind the reserves.
    CHECK(c_only < 60);

    // THE CARD FROM THE ORIGINAL REPORT, with no decklist in sight. Wirewood Lodge is a {C}-only
    // land whose untap-burst reserve (63) is gated on a LIVE burst -- a 2+ scaled Elf on our board.
    // This board is one Forest, so the burst is dead and the Lodge must fall through to exactly the
    // rung above. That is the precise configuration of the 2026-08-24 report
    // (`land=Wirewood Lodge; cast Sol Ring, Natural Order`), reduced to the two definitions that
    // actually decide it.
    if (const CardDefinition* lodge = CardDatabase::Instance().Lookup("Wirewood Lodge"))
    {
        CHECK(prov.ManaSourceRank(s, *lodge) == c_only);
    }

    // The reserve the rung must NOT have swallowed: an animated manland is held back ON PURPOSE
    // (its {C} is marginal but its body attacks), so it ranks BEHIND the plain mono-coloured land
    // even though it is also {C}-only. Asserting both directions is what makes the case a pin on
    // the ORDER rather than on "colourless is early".
    if (const CardDefinition* muta = CardDatabase::Instance().Lookup("Mutavault"))
    {
        CHECK(prov.ManaSourceRank(s, *muta) > mono);
    }
}

// EXACT BUNDLE / UNTAP-BURST PRICING in the backtracker's two relaxations (MTG_TAP_BUNDLE_EXACT,
// 2026-10-06, docs/design/selesnya-keepgen-tail.md). The flow oracle used to credit a Karoo with TWO
// of either colour and the colour gate credited Wirewood Lodge with ALL SIX colours at the Priest's
// burst yield, so every {W}-short Nykthos Paragon prepay read as feasible and the DFS proved it
// unpayable by exhausting its tree (11.7 M nodes for one solve). The relaxations may only ever claim
// INFEASIBLE when the DFS cannot pay, so the verdicts below are the soundness contract: the
// tightened bounds must refuse what is really unpayable and still admit every payable cost --
// including a {W}{W} that needs the Karoo's ONE {W} plus another source's, and a {G}-heavy cost that
// is payable ONLY through the Lodge's burst.
TEST_CASE("payment: Karoo and untap-land are priced exactly by the flow oracle and colour gate")
{
    EnsureCards();
    // Selesnya Sanctuary ({G}{W} bundle) + Brushland ({G}/{W}/{C}) + Lodge + Priest + 2 Elves.
    const GameState board = MakeBoard({"Selesnya Sanctuary", "Brushland", "Wirewood Lodge",
                                       "Priest of Titania", "Llanowar Elves", "Elvish Mystic"});
    {   // three {W} pips against exactly two {W} sources: unpayable, however much {G} there is
        GameState s = board; ManaPool lo;
        CHECK_FALSE(TapForCostBacktrack(s, Cost(0, /*w=*/3), true, ManaPool{}, nullptr, nullptr, &lo));
    }
    {   // {2}{W}{W}: the Sanctuary's ONE {W} + Brushland's {W} -- must still pay
        GameState s = board; ManaPool lo;
        CHECK(TapForCostBacktrack(s, Cost(2, /*w=*/2), true, ManaPool{}, nullptr, nullptr, &lo));
    }
    {   // a lone Sanctuary cannot make {W}{W}
        GameState s = MakeBoard({"Selesnya Sanctuary"}); ManaPool lo;
        CHECK_FALSE(TapForCostBacktrack(s, Cost(0, /*w=*/2), true, ManaPool{}, nullptr, nullptr, &lo));
    }
    {   // the whole-turn prepay shape (out_full_pool), the site the keep-gen tail lived in
        GameState s = board; ManaPool full;
        CHECK_FALSE(TapForCostBacktrack(s, Cost(0, /*w=*/3), true, ManaPool{}, nullptr, nullptr, nullptr,
                                        0, -1, 0, &full));
        GameState t = board; ManaPool full2;
        CHECK(TapForCostBacktrack(t, Cost(2, /*w=*/2), true, ManaPool{}, nullptr, nullptr, nullptr,
                                  0, -1, 0, &full2));
    }
    {   // Forest 1 + Priest 3 (three Elves) + Llanowar 1 + Mystic 1 = 6 {G}; the Lodge's plain mode is
        // {C}, so {G}x7 is payable ONLY through the burst (feed one {G}, re-tap the Priest for 3: +2).
        const GameState g = MakeBoard({"Forest", "Priest of Titania", "Llanowar Elves",
                                       "Elvish Mystic", "Wirewood Lodge"});
        GameState s = g; ManaPool lo;
        CHECK(TapForCostBacktrack(s, Cost(0, 0, 0, 0, 0, /*g=*/7), true, ManaPool{}, nullptr, nullptr, &lo));
        GameState t = g; ManaPool lt;   // ...but the burst makes {G}, never {W}
        CHECK_FALSE(TapForCostBacktrack(t, Cost(0, /*w=*/1, 0, 0, 0, /*g=*/5), true, ManaPool{}, nullptr,
                                        nullptr, &lt));
    }
}

// RESERVED BURST TARGETS (MTG_TAP_BURST_RESERVE_EXACT, 2026-10-07, selesnya-keepgen-tail.md §8). The
// whole-turn prepay's reserve rungs hold the mana creatures home; the DFS never taps a reserved
// source, so Wirewood Lodge can never burst off a reserved Priest that is still untapped -- but the
// relaxations credited that burst, and every such prepay was proved unpayable by enumeration. The
// soundness contract again: refuse what the held board really cannot pay, and still admit a burst
// off a Priest that is reserved but ALREADY tapped (the untap reverses a tap that happened).
TEST_CASE("payment: Wirewood Lodge cannot burst off a reserved, untapped Priest")
{
    EnsureCards();
    // Forest + Priest (three Elves: Priest, Llanowar, Mystic -> taps for 3) + 2 Elves + Lodge.
    const std::vector<std::string> names = {"Forest", "Priest of Titania", "Llanowar Elves",
                                            "Elvish Mystic", "Wirewood Lodge"};
    const std::uint64_t hold_priest = 1ull << 1;
    const GameState held = MakeBoard(names);
    auto pays = [](const GameState& b, const ManaCost& c, std::uint64_t res, bool prepay) -> bool
    {
        GameState s = b; ManaPool lo, full;
        return TapForCostBacktrack(s, c, true, ManaPool{}, nullptr, nullptr, prepay ? nullptr : &lo,
                                   0, -1, res, prepay ? &full : nullptr);
    };
    for (const bool prepay : {false, true})
    {
        // Held Priest: Forest {G} + Llanowar {G} + Mystic {G} + Lodge {C} = 4. A burst off a 1-yield
        // Elf nets nothing, so 4 is the whole board.
        CHECK(pays(held, Cost(4), hold_priest, prepay));
        CHECK_FALSE(pays(held, Cost(5), hold_priest, prepay));
        CHECK_FALSE(pays(held, Cost(0, 0, 0, 0, 0, /*g=*/4), hold_priest, prepay));   // Lodge's {C} is not {G}
        // Same board, Priest NOT held: tap it for 3, then the Lodge bursts it again (+2) -> 3+3+2 = 8.
        CHECK(pays(held, Cost(0, 0, 0, 0, 0, /*g=*/8), 0, prepay));
    }
    // Priest reserved but tapped at entry: the burst reverses that tap. Forest + Llanowar + Mystic =
    // {G}{G}{G}; the Lodge eats one {G} and re-taps the Priest for 3 -> five {G}, and no sixth.
    GameState tapped = MakeBoard(names);
    tapped.battlefield[1].tapped = true;
    for (const bool prepay : {false, true})
    {
        CHECK(pays(tapped, Cost(0, 0, 0, 0, 0, /*g=*/5), hold_priest, prepay));
        CHECK_FALSE(pays(tapped, Cost(0, 0, 0, 0, 0, /*g=*/6), hold_priest, prepay));
    }
}

// MTG_PAINLESS_AURA_PIP: a COLOURED pip off a painland whose land Aura already pays it takes the
// painless {C} face (EDF viewer seeds 3000-4000: Living Wish {1}{G} off Brushland + Wild Growth tapped
// Brushland's damaging {G} in 724 of 1,001 games). Only where the swap reaches nothing but life.
namespace
{
GameState PainAuraBoard(const std::vector<std::string>& more)
{
    EnsureCards();
    GameState s = MakeBoard({ "Brushland" });
    s.battlefield[0].card.m_number = 6;
    int num = 100;
    for (const std::string& n : more) { s.battlefield.push_back(MakeLand(n)); s.battlefield.back().card.m_number = num++; }
    Permanent wg = MakeLand("Wild Growth");
    wg.card.m_number    = 53;
    wg.aura_attached_to = 6;
    s.battlefield.push_back(wg);
    s.deck_has_land_aura = true;
    s.players[0].life    = 20;
    s.players[1].life    = 20;
    return s;
}
int PainAuraLife(GameState s, const ManaCost& c, int arm, int refine = -1)
{
    heurarm::t_arm[heurarm::PAINLESS_AURA_PIP] = static_cast<std::int8_t>(arm);
    heurarm::t_arm[heurarm::PAY_REFINE]        = static_cast<std::int8_t>(refine);
    const bool ok = TapForCostShared(s, c, /*for_creature=*/false, nullptr, true);
    heurarm::t_arm[heurarm::PAINLESS_AURA_PIP] = -1;
    heurarm::t_arm[heurarm::PAY_REFINE]        = -1;
    REQUIRE(ok);
    return s.players[0].life;
}
}

TEST_CASE("payment: {1}{G} off Brushland + Wild Growth taps the painless {C}, the Aura pays the {G}")
{
    const GameState s = PainAuraBoard({});
    CHECK(PainAuraLife(s, Cost(1, 0, 0, 0, 0, /*g=*/1), -1) == 20);
    CHECK(PainAuraLife(s, Cost(1, 0, 0, 0, 0, /*g=*/1), 0, 0) == 19); // =0 (and no refine): the historical coloured tap
    CHECK(PainAuraLife(s, Cost(1, 0, 0, 0, 0, /*g=*/1), 0, 1) == 20); // ...which MTG_PAY_REFINE re-faces on its own
    GameState t = s;
    REQUIRE(TapForCostShared(t, Cost(1, 0, 0, 0, 0, /*g=*/1), false, nullptr, true));
    CHECK(t.battlefield[0].tapped);
    CHECK(t.floating_mana.Total() == 0);
}

TEST_CASE("payment: the painless {C} is not taken where it would strand a pip or float a different unit")
{
    // {1}{G}{G} with a Plains: Brushland's {G} and Wild Growth's {G} pay both {G}; a {C} would leave one
    // {G} pip to a board with no other green. Still pays, with the damage.
    CHECK(PainAuraLife(PainAuraBoard({ "Plains" }), Cost(1, 0, 0, 0, 0, /*g=*/2), -1) == 19);
    // {G} alone: no generic pip spends the {C}, so it would float {C} where the coloured tap floats {G}.
    CHECK(PainAuraLife(PainAuraBoard({}), Cost(0, 0, 0, 0, 0, /*g=*/1), -1) == 19);
}

// The plan cache may be hot from a derivation outside CanonWaveBillScope, where odometer
// visits are free. Inside that scope they consume actual SearchBudget units: a hot lookup
// must do the same work as a cold computation, not only produce a different key bit.
extern std::vector<long long> CanonBillPlanCacheForTest(const GameState& state);
TEST_CASE("counter lands spend only their limited mana mode")
{
    EnsureCards();

    SUBCASE("Gemstone Mine uses three mining counters and sacrifices after the last tap")
    {
        GameState s = MakeBoard({"Gemstone Mine"});
        s.battlefield[0].charge_counters = 3;
        ManaCost colorless; colorless.colorless = 1;
        CHECK_FALSE(TapForCostDirect(s, colorless, false));
        CHECK(s.battlefield[0].charge_counters == 3);
        for (int n = 2; n >= 0; --n)
        {
            REQUIRE(TapForCostDirect(s, Cost(0, 0, 0, 0, 1), false));
            CHECK(s.battlefield[0].charge_counters == n);
            s.battlefield[0].tapped = false;
        }
        SacrificeDepletedLands(s);
        CHECK(s.battlefield.empty());
        REQUIRE(s.players[0].graveyard.size() == 1);
        CHECK(s.players[0].graveyard[0].m_name == "Gemstone Mine");
    }

    SUBCASE("Tendo keeps its charge on a colorless tap and remains colorless after spending it")
    {
        GameState s = MakeBoard({"Tendo Ice Bridge"});
        s.battlefield[0].charge_counters = 1;
        REQUIRE(TapForCostDirect(s, Cost(1), false));
        CHECK(s.battlefield[0].charge_counters == 1);
        s.battlefield[0].tapped = false;
        REQUIRE(TapForCostDirect(s, Cost(0, 0, 0, 0, 1), false));
        CHECK(s.battlefield[0].charge_counters == 0);
        s.battlefield[0].tapped = false;
        CHECK_FALSE(TapForCostDirect(s, Cost(0, 0, 0, 0, 1), false));
        CHECK(TapForCostDirect(s, Cost(1), false));
    }

    SUBCASE("Vivid Creek keeps charges on blue taps and remains blue after spending them")
    {
        GameState s = MakeBoard({"Vivid Creek"});
        s.battlefield[0].charge_counters = 2;
        REQUIRE(TapForCostDirect(s, Cost(0, 0, 1), false));
        CHECK(s.battlefield[0].charge_counters == 2);
        s.battlefield[0].tapped = false;
        for (int n = 1; n >= 0; --n)
        {
            REQUIRE(TapForCostDirect(s, Cost(0, 0, 0, 1), false));
            CHECK(s.battlefield[0].charge_counters == n);
            s.battlefield[0].tapped = false;
        }
        CHECK_FALSE(TapForCostDirect(s, Cost(0, 0, 0, 1), false));
        CHECK(TapForCostDirect(s, Cost(0, 0, 1), false));
    }

    SUBCASE("a failed payment refunds a counter consumed by a trial tap")
    {
        GameState s = MakeBoard({"Tendo Ice Bridge"});
        s.battlefield[0].charge_counters = 1;
        CHECK_FALSE(TapForCostDirect(s, Cost(0, 1, 0, 0, 1), false));
        CHECK(s.battlefield[0].charge_counters == 1);
        CHECK_FALSE(s.battlefield[0].tapped);
        CHECK(TapForCostDirect(s, Cost(0, 1), false));
        CHECK(s.battlefield[0].charge_counters == 0);
    }

    SUBCASE("the filter fallback payer also charges the chosen mode")
    {
        GameState mine = MakeBoard({"Gemstone Mine"});
        mine.battlefield[0].charge_counters = 1;
        CHECK(TapForCostBacktrack(mine, Cost(0, 0, 0, 0, 1), false, ManaPool{}));
        CHECK(mine.battlefield[0].charge_counters == 0);

        GameState tendo = MakeBoard({"Tendo Ice Bridge"});
        tendo.battlefield[0].charge_counters = 1;
        CHECK(TapForCostBacktrack(tendo, Cost(1), false, ManaPool{}));
        CHECK(tendo.battlefield[0].charge_counters == 1);
    }
}

TEST_CASE("Reflecting Pools spend before their sole last-counter mana anchor")
{
    EnsureCards();
    GameState s = MakeBoard({"Gemstone Mine", "Reflecting Pool", "Reflecting Pool"});
    s.battlefield[0].card.m_number = 17;
    s.battlefield[1].card.m_number = 41;
    s.battlefield[2].card.m_number = 42;
    s.battlefield[0].charge_counters = 1;

    // Life from the Loam ({1}{G}) followed by Careful Study ({U}).
    // Spending Mine on Loam sacrifices the only land the two Pools reflect.
    REQUIRE(TapForCostDirect(s, Cost(1, 0, 0, 0, 0, 1), false));
    const bool anchor_first = !EnvOn("MTG_LEGACY_RP_ANCHOR_ORDER");
    CHECK(s.battlefield[0].charge_counters == (anchor_first ? 1 : 0));
    SacrificeDepletedLands(s);
    CHECK(TapForCostDirect(s, Cost(0, 0, 1), false) == anchor_first);
}

TEST_CASE("Reflecting Pool keeps a last-counter colour anchor beside other lands")
{
    EnsureCards();
    GameState s = MakeBoard({"Forest", "Cephalid Coliseum", "Gemstone Mine",
                             "Reflecting Pool", "Cephalid Coliseum"});
    for (int i = 0; i < 5; ++i) { s.battlefield[i].card.m_number = 100 + i; }
    s.battlefield[2].charge_counters = 1;

    // Magus of the Bazaar ({1}{U}) can spend the Mine, but its last counter
    // removes the Pool's only {R}. Pool/Coliseum can pay Magus while Mine stays
    // for Faithless Looting's later {2}{R} flashback.
    REQUIRE(TapForCostDirect(s, Cost(1, 0, 1), false));
    const bool preserve = !EnvOn("MTG_LEGACY_RP_ANCHOR_ORDER") && RpColorAnchorOn();
    CHECK(s.battlefield[2].charge_counters == (preserve ? 1 : 0));
    SacrificeDepletedLands(s);
    CHECK(TapForCostDirect(s, Cost(2, 0, 0, 0, 1), false) == preserve);
}

TEST_CASE("plan cache: a free warm entry cannot skip canon-wave enumeration billing")
{
    EnsureCards();
    GameState state = MakeBoard({"Island", "Island"});
    state.battlefield[0].card.m_number = 1;
    state.battlefield[1].card.m_number = 2;
    const CardDefinition* d = CardDatabase::Instance().Lookup("Ornithopter of Paradise");
    REQUIRE(d != nullptr);
    Card card = d->card;
    card.m_number = 77;
    state.players[0].hand.push_back(card);
    const auto r = CanonBillPlanCacheForTest(state);
    REQUIRE(r.size() == 8);
    CHECK(r[0] == 0);       // the real derivation was free before billing was armed
    CHECK(r[1] == 1);       // the production store really warmed the plan cache
    CHECK(r[2] == 0);       // legacy-key negative control demonstrably skips all billing
    CHECK(r[4] > 0);        // the real cold derivation reaches charged odometer visits
    CHECK(r[3] == r[4]);    // hot-after-free equals cold computation, in exact units
    CHECK(r[5] > 0);
    CHECK(r[5] == r[6]);
    CHECK(r[7] == 1);       // same actual plans, not a branch removal or order substitution
}

TEST_CASE("Forbidden Orchard creates a Spirit only after a committed mana tap")
{
    EnsureCards();
    GameState s = MakeBoard({});
    const CardDefinition* orchard = CardDatabase::Instance().Lookup("Forbidden Orchard");
    REQUIRE(orchard != nullptr);
    Card land = orchard->card;
    land.m_number = 41;
    s.players[0].hand.push_back(land);
    REQUIRE(PlayLandFromHand(s, 0, *orchard, LandPlayOptions{}));
    auto spirits = [&]()
    {
        int n = 0;
        for (const Permanent& p : s.battlefield)
        { if (p.controller_index == 1 && p.card.IsCreature()) { ++n; } }
        return n;
    };
    CHECK(spirits() == 0);
    REQUIRE(TapForCostDirect(s, Cost(1), false));
    CHECK(spirits() == 1);
    CHECK_FALSE(TapForCostDirect(s, Cost(1), false));
    CHECK(spirits() == 1);
    s.battlefield[0].tapped = false;
    REQUIRE(TapForCostDirect(s, Cost(1), false));
    CHECK(spirits() == 2);
    s.battlefield[0].tapped = false;
    REQUIRE(ApplyKruphixBankTap(s, 41, 'R'));
    CHECK(spirits() == 3);
    CHECK(s.floating_mana.red == 1);
}

TEST_CASE("Forbidden Orchard joint prepayment creates its Spirit before the spells")
{
    EnsureCards();
    GameState s = MakeBoard({"Forbidden Orchard", "Island"});
    s.battlefield[0].card.m_number = 41;
    s.battlefield[1].card.m_number = 42;
    std::vector<Action> line;
    for (const char* name : {"Lightning Bolt", "Ponder"})
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        Card c = d->card;
        c.m_number = 100 + static_cast<int>(line.size());
        s.ActivePlayer().hand.push_back(c);
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = c.m_name;
        a.def = d;
        a.cost = c.m_mana_cost;
        a.is_noncreature = true;
        a.card_mv = a.cost.ManaValue();
        a.hand_index = static_cast<int>(line.size());
        line.push_back(a);
    }
    auto spirits = [](const GameState& board)
    {
        return std::count_if(board.battlefield.begin(), board.battlefield.end(),
            [](const Permanent& p) { return p.controller_index == 1 && p.card.IsCreature(); });
    };
    SUBCASE("the committed batch triggers once and spending its float does not trigger again")
    {
        REQUIRE(TurnSolver::BatchPrepayMainCasts(s, line));
        CHECK(s.battlefield[0].tapped);
        CHECK(spirits(s) == 1);
        for (const Action& a : line) { REQUIRE(TapForCostDirect(s, a.cost, false)); }
        CHECK(spirits(s) == 1);
    }
    SUBCASE("an unaffordable batch does not create a Spirit")
    {
        s.battlefield[1].tapped = true;
        CHECK_FALSE(TurnSolver::BatchPrepayMainCasts(s, line));
        CHECK_FALSE(s.battlefield[0].tapped);
        CHECK(spirits(s) == 0);
    }
    SUBCASE("Blood Sun removes the trigger from a committed batch")
    {
        Permanent sun = MakeLand("Blood Sun");
        sun.card.m_number = 43;
        s.battlefield.push_back(sun);
        REQUIRE(TurnSolver::BatchPrepayMainCasts(s, line));
        CHECK(s.battlefield[0].tapped);
        CHECK(spirits(s) == 0);
    }
}

TEST_CASE("Forbidden Orchard's ritual tap-ahead creates a Spirit only after the cast commits")
{
    EnsureCards();
    auto spirits = [](const GameState& s)
    {
        int n = 0;
        for (const Permanent& p : s.battlefield)
        { if (p.controller_index == 1 && p.card.IsCreature()) { ++n; } }
        return n;
    };
    GameState failed = MakeBoard({"Forbidden Orchard", "Island"});
    failed.battlefield[0].card.m_number = 41;
    failed.battlefield[1].card.m_number = 42;
    {
        TapAheadUndo undo;
        undo.Run(failed, 0, [&] { RitualTapAheadIntoFloat(failed, 2); });
        CHECK(failed.battlefield[0].tapped);
        CHECK(spirits(failed) == 0);
    }
    CHECK_FALSE(failed.battlefield[0].tapped);
    CHECK(spirits(failed) == 0);

    GameState committed = MakeBoard({"Forbidden Orchard", "Island"});
    committed.battlefield[0].card.m_number = 41;
    committed.battlefield[1].card.m_number = 42;
    {
        TapAheadUndo undo;
        undo.Run(committed, 0, [&] { RitualTapAheadIntoFloat(committed, 2); });
        CHECK(spirits(committed) == 0);
        undo.Commit();
    }
    CHECK(committed.battlefield[0].tapped);
    CHECK(spirits(committed) == 1);
}

TEST_CASE("mana cache replays a payment from a source above ordinal 64")
{
    EnsureCards();
    ManaCacheClearPerGame();
    GameState board = MakeBoard(std::vector<std::string>(70, "Forest"));
    for (int i = 0; i < 69; ++i) { board.battlefield[i].tapped = true; }
    GameState first = board;
    GameState replay = board;
    ManaPool first_leftover, replay_leftover;
    const ManaCost cost = Cost(0, 0, 0, 0, 0, 1);

    CHECK(TapForCostBacktrack(first, cost, false, ManaPool{}, nullptr, nullptr, &first_leftover));
    CHECK(ManaCacheSizeForTest() == 1);
    CHECK(TapForCostBacktrack(replay, cost, false, ManaPool{}, nullptr, nullptr, &replay_leftover));
    CHECK(ManaCacheSizeForTest() == 1);
    CHECK(first.battlefield[69].tapped);
    CHECK(replay.battlefield[69].tapped);
    CHECK(first_leftover.Total() == replay_leftover.Total());
    ManaCacheClearPerGame();
}

TEST_CASE("Coin flip outcomes belong to each physical card across turns")
{
    EnsureCards();
    GameState interleaved = MakeBoard({});
    GameState isolated = interleaved;
    interleaved.game_seed = isolated.game_seed = 987654;
    Card first;
    first.m_name = "Frenetic Efreet";
    first.RehashName();
    first.m_number = 101;
    Card other = first;
    other.m_number = 202;
    for (int k = 0; k < 12; ++k)
    {
        CHECK(FlipCoin(interleaved, 0, first, true) == FlipCoin(isolated, 0, first, true));
        CHECK(CoinFlipEventIndex(interleaved, 101) == k + 1);
        CHECK(CoinFlipEventIndex(isolated, 101) == k + 1);
        FlipCoin(interleaved, 0, other, true);
        interleaved.turn_number += 1;
    }
    CHECK(CoinFlipEventIndex(interleaved, 202) == 12);
    CHECK(CoinFlipEventIndex(isolated, 202) == 0);
}
