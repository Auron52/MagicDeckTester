// Unit tests for the Prevent Damage onboarding, phase I1 (2026-09-27): the damage-event core in
// src/core/DamageEvents.h. Every number here is a RULES number read off the cards' Oracle text and
// rulings, pinned exactly -- the per-EVENT granularity is observable (Dina drains per event, Bilbo
// adds per event), so an aggregate that sums right but counts events wrong must fail here.
//
//  1. Tamanoa gains on a painland's coloured tap; nothing on its painless {C} tap.
//  2. Rhox Faithmender doubles every lifegain event; two multiply (x4); Bilbo's +1 goes FIRST.
//  3. Vito drains "that much" (the REPLACED amount); Dina drains 1 per EVENT.
//  4. Manabarbs: one damage event per land tap -> one Tamanoa trigger each -> one Dina drain each.
//  5. Lethal self-damage LOSES even with Tamanoa out (the SBA runs before the trigger resolves), and
//     the loss is sticky (a later gain cannot revive us).
//  6. Purity prevents the pain and gains instead; prevented damage is not dealt, so no Tamanoa.
//  7. Ancient Tomb deals 2 on its {C}{C} tap (tap_self_damage_any_mode).
//  8. Both players to 0 in one event is a DRAW (CR 104.4a) -- not a win.
//  9. An UNARMED board is the legacy model: raw pain, no triggers.
// 10. Routing: the deck lands on PreventDamageProvider, and the signature survives any one cut.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/ManaPayment.h"
#include "cards/CardDatabase.h"
#include "deck/DeckLoader.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <string>

namespace
{

void EnsureCardsPd()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const PreventDamageProvider& Prov()
{
    static const PreventDamageProvider p;
    return p;
}

// An ARMED board (what StampDeckTraits stamps for this deck), PreventDamageProvider attached.
GameState Board(bool armed = true)
{
    EnsureCardsPd();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.dmg_events_armed    = armed;
    s.own_death_live      = armed;
    s.m_provider          = &Prov();
    return s;
}

int g_num = 1;
void Put(GameState& s, const std::string& name, int controller = 0)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Permanent p;
    p.card              = d->card;
    p.card.m_number     = g_num++;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
}

ManaCost Cost(int generic, int w = 0, int b = 0, int r = 0, int g = 0)
{
    ManaCost c;
    c.generic = generic; c.white = w; c.black = b; c.red = r; c.green = g;
    return c;
}

bool Pay(GameState& s, const ManaCost& c)
{ return TapForCostShared(s, c, /*for_creature=*/false, /*available=*/nullptr, /*honor_legacy_cco=*/true); }

int Me(const GameState& s)  { return s.players[0].life; }
int Opp(const GameState& s) { return s.players[1].life; }

}   // namespace

TEST_CASE("Prevent Damage reviewed order places Zenith by target and searches only the drain pair")
{
    GameState s = Board();
    const auto cast = [](const char* name, const char* target = "")
    {
        const CardDefinition* def = CardDatabase::Instance().Lookup(name);
        REQUIRE(def != nullptr);
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.def = def;
        a.card_name = name;
        a.tutor_target = target;
        a.cost = def->card.m_mana_cost;
        return a;
    };
    const Action tamanoa = cast("Tamanoa");
    const Action zenith = cast("Green Sun's Zenith", "Tamanoa");
    const Action zenith_dina = cast("Green Sun's Zenith", "Dina, Soul Steeper");
    const Action zenith_fail = cast("Green Sun's Zenith", kTutorDeclineTarget);
    const Action vito = cast("Vito, Thorn of the Dusk Rose");
    const Action dina = cast("Dina, Soul Steeper");
    const Action spellshock = cast("Spellshock");
    const auto rank = [&](const Action& a)
    { return Prov().CastOrderActionRank(s, a, Prov().CastOrderRank(s, *a.def)); };
    struct Arm
    {
        explicit Arm(int value) { heurarm::t_arm[heurarm::PD_REVIEWED_ORDER] = value; }
        ~Arm() { heurarm::t_arm[heurarm::PD_REVIEWED_ORDER] = -1; }
    };
    {
        Arm off(0);
        CHECK(rank(tamanoa) == rank(zenith));
        CHECK_FALSE(Prov().WantsCastOrderingSearch());
    }
    {
        Arm on(1);
        CHECK(rank(tamanoa) == 10);
        CHECK(rank(zenith) == 11);
        CHECK(rank(zenith_dina) == 12);
        CHECK(rank(zenith_fail) == 20);
        CHECK(rank(vito) == rank(dina));
        CHECK(Prov().WantsCastOrderingSearch());
        const std::vector<Action> plan = {vito, spellshock, dina, zenith, tamanoa};
        std::vector<std::vector<int>> orders;
        REQUIRE(Prov().CastOrderingCandidates(s, plan, plan, orders));
        REQUIRE(orders.size() == 2);
        for (const std::vector<int>& order : orders)
        {
            REQUIRE(order.size() == plan.size());
            CHECK(plan[static_cast<std::size_t>(order[0])].card_name == "Tamanoa");
            CHECK(plan[static_cast<std::size_t>(order[1])].card_name == "Green Sun's Zenith");
            CHECK(plan[static_cast<std::size_t>(order[4])].card_name == "Spellshock");
        }
        CHECK(plan[static_cast<std::size_t>(orders[0][2])].card_name == "Vito, Thorn of the Dusk Rose");
        CHECK(plan[static_cast<std::size_t>(orders[1][2])].card_name == "Dina, Soul Steeper");
    }
}

TEST_CASE("Prevent Damage activation hold keeps a cast-needed green source free")
{
    GameState s = Board();
    Put(s, "Karplusan Forest");
    Put(s, "Battlefield Forge");
    PlanTraits t;
    t.act_pips[3] = 1; // Pyrohemia activation after Dina and Beseech
    PlanTraitsScope plan(&t);
    LineUnpaidCostScope line(Cost(0, 0, /*b=*/4, /*r=*/1, /*g=*/1));
    const std::int8_t old = heurarm::t_arm[heurarm::ACT_LINE_HOLD];
    const std::int8_t old_rank = heurarm::t_arm[heurarm::ACT_HOLD_CAST_DEMAND];
    heurarm::t_arm[heurarm::ACT_LINE_HOLD] = 1;
    heurarm::t_arm[heurarm::ACT_HOLD_CAST_DEMAND] = 0;
    CHECK(ActLineHoldMask(s, Cost(0, 0, /*b=*/1, 0, /*g=*/1)) == (1ull << 0));
    heurarm::t_arm[heurarm::ACT_HOLD_CAST_DEMAND] = 1;
    CHECK(ActLineHoldMask(s, Cost(0, 0, /*b=*/1, 0, /*g=*/1)) == (1ull << 1));
    heurarm::t_arm[heurarm::ACT_HOLD_CAST_DEMAND] = old_rank;
    heurarm::t_arm[heurarm::ACT_LINE_HOLD] = old;
}

TEST_CASE("Prevent Damage: Tamanoa gains on a painland's coloured tap, not on its painless {C} tap")
{
    GameState s = Board();
    Put(s, "Tamanoa");
    Put(s, "Battlefield Forge");
    REQUIRE(Pay(s, Cost(0, 0, 0, /*r=*/1)));   // {R}: the coloured mode -- 1 damage, Tamanoa +1
    CHECK(Me(s) == 20);
    CHECK(s.players[0].life_gained_this_turn == 1);
    for (const Permanent& p : s.battlefield) { CHECK(p.mana_tap_mark == 0); }   // flushed

    GameState c = Board();
    Put(c, "Tamanoa");
    Put(c, "Battlefield Forge");
    Put(c, "Vito, Thorn of the Dusk Rose");
    // Vito makes the Tamanoa trigger visible on the opponent: 1 gained -> opponent loses 1.
    REQUIRE(Pay(c, Cost(0, 0, 0, 1)));
    CHECK(Opp(c) == 19);

    // A GENERIC pip: with a provider that does not want our damage (Generic) the painland takes its
    // separate painless {C} ability -- no damage, no Tamanoa trigger...
    GameState g = Board();
    g.m_provider = &DefaultProvider();
    Put(g, "Tamanoa");
    Put(g, "Battlefield Forge");
    REQUIRE(Pay(g, Cost(1)));
    CHECK(Me(g) == 20);
    CHECK(g.players[0].life_gained_this_turn == 0);
    // ...while PreventDamageProvider (SelfDamageUseful with Tamanoa out) takes the damaging mode.
    GameState d = Board();
    Put(d, "Tamanoa");
    Put(d, "Battlefield Forge");
    REQUIRE(Pay(d, Cost(1)));
    CHECK(Me(d) == 20);
    CHECK(d.players[0].life_gained_this_turn == 1);
}

TEST_CASE("Prevent Damage: Faithmender doubles, two multiply, Bilbo's +1 applies first")
{
    {
        GameState s = Board();
        Put(s, "Rhox Faithmender");
        GainLife(s, 0, 3);
        CHECK(Me(s) == 26);
        CHECK(s.players[0].life_gained_this_turn == 6);
    }
    {
        GameState s = Board();
        Put(s, "Rhox Faithmender");
        Put(s, "Rhox Faithmender");
        GainLife(s, 0, 3);
        CHECK(Me(s) == 32);   // x4
    }
    {
        GameState s = Board();
        Put(s, "Rhox Faithmender");
        Put(s, "Bilbo, Birthday Celebrant");
        GainLife(s, 0, 3);
        CHECK(Me(s) == 28);   // (3+1)*2, never 3*2+1
    }
    {
        // Tamanoa + Faithmender on a painland tap: -1, then Tamanoa's 1 doubled to 2.
        GameState s = Board();
        Put(s, "Tamanoa");
        Put(s, "Rhox Faithmender");
        Put(s, "Battlefield Forge");
        REQUIRE(Pay(s, Cost(0, 0, 0, 1)));
        CHECK(Me(s) == 21);
    }
}

TEST_CASE("Prevent Damage: Vito drains the replaced amount; Dina drains 1 per event")
{
    GameState s = Board();
    Put(s, "Rhox Faithmender");
    Put(s, "Vito, Thorn of the Dusk Rose");
    Put(s, "Dina, Soul Steeper");
    GainLife(s, 0, 3);   // one event of 6
    CHECK(Opp(s) == 20 - 6 - 1);
    GainLife(s, 0, 1);   // a second event of 2
    CHECK(Opp(s) == 13 - 2 - 1);
    CHECK(s.opponent_lost_life_this_turn);
}

TEST_CASE("Prevent Damage: two Manabarbs land taps are two events -> two Dina drains")
{
    GameState s = Board();
    Put(s, "Manabarbs");
    Put(s, "Tamanoa");
    Put(s, "Dina, Soul Steeper");
    Put(s, "Forest");
    Put(s, "Forest");
    REQUIRE(Pay(s, Cost(0, 0, 0, 0, /*g=*/2)));
    CHECK(Me(s) == 20);        // -1 +1, twice
    CHECK(Opp(s) == 18);       // one drain per lifegain EVENT
    // Without Tamanoa the barbs are pure damage and nothing is drained.
    GameState t = Board();
    Put(t, "Manabarbs");
    Put(t, "Dina, Soul Steeper");
    Put(t, "Forest");
    Put(t, "Forest");
    REQUIRE(Pay(t, Cost(0, 0, 0, 0, 2)));
    CHECK(Me(t) == 18);
    CHECK(Opp(t) == 20);
}

TEST_CASE("Prevent Damage: lethal self-damage LOSES even with Tamanoa out, and stays lost")
{
    GameState s = Board();
    s.players[0].life = 1;
    Put(s, "Tamanoa");
    Put(s, "Rhox Faithmender");
    Put(s, "Battlefield Forge");
    REQUIRE(Pay(s, Cost(0, 0, 0, 1)));   // {R}: 1 damage takes us to 0 before Tamanoa resolves
    CHECK(Me(s) <= 0);
    CHECK(SelfHasLost(s));
    CHECK(s.players[0].life_gained_this_turn == 0);   // the trigger never resolved
    GainLife(s, 0, 50);                               // a later gain cannot revive us
    CHECK(SelfHasLost(s));
    s.players[1].life = 0;                            // ...and a later opponent death is no win
    CHECK_FALSE(OpponentHasLost(s));
}

TEST_CASE("Prevent Damage: Purity prevents the pain and gains; Tamanoa does NOT trigger on it")
{
    GameState s = Board();
    Put(s, "Purity");
    Put(s, "Tamanoa");
    Put(s, "Vito, Thorn of the Dusk Rose");
    Put(s, "Battlefield Forge");
    REQUIRE(Pay(s, Cost(0, 0, 0, 1)));
    CHECK(Me(s) == 21);    // no damage dealt; Purity's gain of 1
    CHECK(Opp(s) == 19);   // ONE lifegain event (Purity's) -- a Tamanoa trigger would make it 18

    // And a Manabarbs damage event is prevented the same way.
    GameState t = Board();
    Put(t, "Purity");
    Put(t, "Manabarbs");
    Put(t, "Forest");
    REQUIRE(Pay(t, Cost(0, 0, 0, 0, 1)));
    CHECK(Me(t) == 21);
}

TEST_CASE("Prevent Damage: Ancient Tomb deals 2 on its {C}{C} tap")
{
    GameState s = Board();
    Put(s, "Ancient Tomb");
    REQUIRE(Pay(s, Cost(2)));
    CHECK(Me(s) == 18);
    GameState t = Board();
    Put(t, "Tamanoa");
    Put(t, "Ancient Tomb");
    REQUIRE(Pay(t, Cost(2)));
    CHECK(Me(t) == 20);    // one 2-damage event, one Tamanoa trigger for 2
    // Its signature separates it from a painless {C}{C} land.
    CHECK(CardDatabase::Instance().Lookup("Ancient Tomb")->params.tap_self_damage_any_mode);
}

TEST_CASE("Prevent Damage: both players to 0 in one event is a DRAW, not a win")
{
    GameState s = Board();
    s.players[0].life = 1;
    s.players[1].life = 1;
    Put(s, "Tamanoa");
    dmgev::DealDamageEvent(s, 0, /*src_is_creature=*/false, /*combat=*/false,
                           /*to_self=*/1, /*to_opp=*/1, 0, "test sweeper");
    CHECK(SelfHasLost(s));
    CHECK_FALSE(OpponentHasLost(s));
    // Contrast: the opponent dying FIRST is a win, and later damage to us is a no-op (won-lock).
    GameState w = Board();
    w.players[1].life = 1;
    w.players[0].life = 1;
    dmgev::DealDamageEvent(w, 0, false, false, 0, 1, 0, "test burn");
    CHECK(OpponentHasLost(w));
    dmgev::DealDamageEvent(w, 0, false, false, 5, 0, 0, "test self-hit");
    CHECK(Me(w) == 1);
    CHECK(OpponentHasLost(w));
}

TEST_CASE("Prevent Damage: an UNARMED board keeps the legacy model byte-for-byte")
{
    GameState s = Board(/*armed=*/false);
    Put(s, "Tamanoa");
    Put(s, "Rhox Faithmender");
    Put(s, "Battlefield Forge");
    REQUIRE(Pay(s, Cost(0, 0, 0, 1)));
    CHECK(Me(s) == 19);     // raw pain, no trigger
    GainLife(s, 0, 3);
    CHECK(Me(s) == 22);     // no replacement
    for (const Permanent& p : s.battlefield) { CHECK(p.mana_tap_mark == 0); }
}

TEST_CASE("Prevent Damage routing: PreventDamageProvider, and the signature survives any one cut")
{
    EnsureCardsPd();
    const Decklist full = DeckLoader::LoadFromFile(
        ResolveHeuristicDefaultsPath("decks/Prevent Damage/Prevent Damage.cod"));
    CHECK(std::string(DetectDecisionProvider(full).Name()) == "PreventDamage");
    for (const char* cut : {"Tamanoa", "Manabarbs", "Vito, Thorn of the Dusk Rose", "Dina, Soul Steeper"})
    {
        Decklist d = full;
        d.mainboard.erase(std::remove_if(d.mainboard.begin(), d.mainboard.end(),
                                         [&](const Card& c) { return c.m_name.str() == cut; }),
                          d.mainboard.end());
        CHECK_MESSAGE(std::string(DetectDecisionProvider(d).Name()) == "PreventDamage", "cutting ", cut);
    }
}

// ---- PAIN-AWARE PAYMENT (dmgev::PainAwarePay, MTG_PD_PAIN_PAY; claude-play sweep 2026-09-27) ----
namespace
{
struct PainPayArm
{
    std::int8_t prev;
    explicit PainPayArm(bool on) : prev(heurarm::t_arm[heurarm::PD_PAIN_PAY])
    { heurarm::t_arm[heurarm::PD_PAIN_PAY] = on ? 1 : 0; }
    ~PainPayArm() { heurarm::t_arm[heurarm::PD_PAIN_PAY] = prev; }
};

// Sweep gi9's board: 5 life, Tamanoa + Vito out, the Citadels first in battlefield order.
GameState Gi9Board()
{
    GameState s = Board();
    s.players[0].life = 5;
    Put(s, "Tarnished Citadel");
    Put(s, "Tarnished Citadel");
    Put(s, "Reflecting Pool");
    Put(s, "Tamanoa");
    Put(s, "Grand Coliseum");
    Put(s, "Vito, Thorn of the Dusk Rose");
    Put(s, "Battlefield Forge");
    return s;
}
}   // namespace

TEST_CASE("Prevent Damage pain-aware payment: a COLOURED payment never pays itself dead (sweep gi9)")
{
    // CONTROL ARM (the lever off = the pain-blind payer): Dina's {B}{G} goes on both Citadels in
    // their coloured mode, 3 + 3 = 6 >= 5 -- the SBA kills us before either Tamanoa gain resolves.
    // This arm MUST lose, or the test below has no power.
    // MTG_PD_FLOAT_FLUSH is pinned OFF here: floated one tap at a time (3 -> gain -> 3 -> gain) the
    // pain-blind payment survives too (that lever's own test is "floated pain" below).
    {
        PainPayArm off(false);
        const auto prev_ff = heurarm::t_arm[heurarm::PD_FLOAT_FLUSH];
        heurarm::t_arm[heurarm::PD_FLOAT_FLUSH] = 0;
        GameState s = Gi9Board();
        REQUIRE(Pay(s, Cost(0, 0, /*b=*/1, 0, /*g=*/1)));
        CHECK(SelfHasLost(s));
        heurarm::t_arm[heurarm::PD_FLOAT_FLUSH] = prev_ff;
    }
    // The fix: the same payment survives (a Citadel + the painless Pool, or Coliseum + a Citadel),
    // and -- a gain engine being out -- it still takes pain, which Tamanoa pays back and Vito drains.
    PainPayArm on(true);
    GameState s = Gi9Board();
    REQUIRE(Pay(s, Cost(0, 0, 1, 0, 1)));
    CHECK_FALSE(SelfHasLost(s));
    CHECK(Me(s) >= 5);            // pain p then +p from Tamanoa
    CHECK(Opp(s) < 20);           // the pain was USED: Vito drained the gain
    for (const Permanent& p : s.battlefield) { CHECK(p.mana_tap_mark == 0); }   // flushed
}

TEST_CASE("Prevent Damage pain-aware payment: with NO gain engine the minimum-pain assignment (sweep gi2)")
{
    // {1}{W} off Battlefield Forge + City of Brass. Pain-blind: {W} on the Forge (1) and the generic
    // on City (its tap always hurts, 1) = 2. Minimal: City pays the {W} (1), the Forge its painless
    // {C} (0) = 1.
    auto board = []()
    {
        GameState s = Board();
        Put(s, "Battlefield Forge");
        Put(s, "City of Brass");
        return s;
    };
    {
        PainPayArm off(false);
        GameState s = board();
        REQUIRE(Pay(s, Cost(1, /*w=*/1)));
        CHECK(Me(s) == 18);   // the control arm reproduces the sweep's extra life
    }
    PainPayArm on(true);
    GameState s = board();
    REQUIRE(Pay(s, Cost(1, 1)));
    CHECK(Me(s) == 19);
}

TEST_CASE("Prevent Damage pain-aware payment: Manabarbs hits count when nothing pays them back")
{
    // No Tamanoa, Manabarbs out, a painless land and a painland: {G} from Forest costs the barb (1);
    // the painland's coloured mode would cost barb + pain. Either way the minimum is ONE land tap.
    PainPayArm on(true);
    GameState s = Board();
    Put(s, "Manabarbs", /*controller=*/1);
    Put(s, "Karplusan Forest");
    Put(s, "Forest");
    REQUIRE(Pay(s, Cost(0, 0, 0, 0, /*g=*/1)));
    CHECK(Me(s) == 19);   // Forest: 0 pain + 1 barb (Karplusan {G} would be 1 + 1)
}

TEST_CASE("Prevent Damage pain-aware payment: when EVERY assignment is lethal the payment is still made")
{
    // The plan is a suicide: the self-lethal guard / kOwnDeath own that, not the payer (which must
    // not report a payable cost unpayable).
    PainPayArm on(true);
    GameState s = Board();
    s.players[0].life = 2;
    Put(s, "Tamanoa");
    Put(s, "Tarnished Citadel");
    REQUIRE(Pay(s, Cost(0, 0, 1)));
    CHECK(SelfHasLost(s));
}

// ---- The pain sweep runs ONCE, at the true end of main 1 (claude-play sweep gi0 / gi7) ----
#include "ai/TurnSolver.h"
TEST_CASE("Prevent Damage: the pain sweep is deferred while human play is still applying the phase")
{
    auto board = []()
    {
        GameState s = Board();
        Put(s, "Tamanoa");
        Put(s, "Battlefield Forge");
        return s;
    };
    auto forge_tapped = [](const GameState& s)
    {
        for (const Permanent& p : s.battlefield)
        { if (p.card.m_name.str() == "Battlefield Forge") { return p.tapped; } }
        return false;
    };
    // An applied plan that ends main 1 sweeps (the rollout / search / breakpoint-resume contract)...
    {
        GameState s = board();
        TurnSolver::ApplyPlan(s, TurnSolver::Plan{}, /*is_pre_combat=*/true);
        CHECK(forge_tapped(s));
    }
    // ...but the human-play loop applies the phase plan by plan and holds the scope: a plan applied
    // under it leaves the lands for the human's next pick (gi7: Karplusan, the only red source).
    GameState s = board();
    {
        PainSweepDeferScope defer;
        TurnSolver::ApplyPlan(s, TurnSolver::Plan{}, true);
        CHECK_FALSE(forge_tapped(s));
    }
    TapPainSourcesIfUseful(s, 0);   // the loop's one explicit sweep when the phase ends
    CHECK(forge_tapped(s));
}

// ---- The mana oracle tells the end-of-main-1 sweep's taps apart from a payment (mana-clean pass 1) ----
TEST_CASE("Prevent Damage: the end-of-main-1 sweep names the lands it tapped to the oracle's sink, on the observed board only")
{
    GameState s = Board();
    Put(s, "Tamanoa");
    Put(s, "Battlefield Forge");
    Put(s, "City of Brass");
    std::vector<int> want;
    for (const Permanent& p : s.battlefield) { if (p.card.IsLand()) { want.push_back(p.card.m_number); } }
    std::vector<int> got;
    GameState other = s;
    g_endm1_sweep_tap_sink = &got;
    g_endm1_sweep_tap_target = &other;   // a nested apply on another copy is not the observed line
    TapPainSourcesIfUseful(s, 0);
    CHECK(got.empty());
    g_endm1_sweep_tap_target = &other;
    TapPainSourcesIfUseful(other, 0);
    g_endm1_sweep_tap_sink = nullptr;
    g_endm1_sweep_tap_target = nullptr;
    std::sort(got.begin(), got.end());
    CHECK(got == want);   // both lands, swept for Tamanoa's gain (no mana, no payment)
    for (const Permanent& p : other.battlefield) { if (p.card.IsLand()) { CHECK(p.tapped); } }
}

// ---- The viewer valve bounds PAYABLE positions, not the raw odometer (claude-play sweep gi4) ----
#include "ai/EngineFlags.h"
TEST_CASE("Viewer plan-cap estimate: an unpayable tutor fan does not count against the bound")
{
    // gi4's T6 shape: two Beseech the Queen digits of 68 variants (MV 3..6), Faithmender / Dina /
    // Spellshock singletons, Green Sun's Zenith (2 variants), 4 lands up (bound 4).
    std::vector<int> beseech;
    for (int k = 0; k < 68; ++k) { beseech.push_back(3 + (k % 4)); }
    const std::vector<std::vector<int>> g = { {4}, beseech, {2}, {3}, beseech, {3, 4} };
    const std::pair<double, double> e = viewerplancap::Estimate(g, 0, 4);
    CHECK(e.first == doctest::Approx(114264.0));          // the raw product the old valve read
    CHECK(e.second < viewerplancap::Positions());         // what the walk can actually materialise
    CHECK(e.second < 200.0);
    // A usable bound is required; without one the estimate is the raw product (conservative).
    CHECK(viewerplancap::Estimate(g, 0, -1).second == doctest::Approx(e.first));
}

TEST_CASE("Viewer plan-cap estimate prices actual cast permutations and the canonical cutoff")
{
    std::vector<std::vector<viewerplancap::OrderCost>> g(5, { { 0, true } });
    const auto five = viewerplancap::EstimateCastOrders(g, 0, 0);
    CHECK(five.first == doctest::Approx(32.0));
    CHECK(five.second == doctest::Approx(326.0));
    // The full six-cast selection is canonical-only, but its five-cast
    // subsets still expand. Applying6! to everything would be wrong too.
    g.push_back({ { 0, true } });
    const auto six = viewerplancap::EstimateCastOrders(g, 0, 0);
    CHECK(six.first == doctest::Approx(64.0));
    CHECK(six.second == doctest::Approx(1238.0));
}

TEST_CASE("Viewer ordered-plan estimate agrees with a brute-force legal-selection oracle")
{
    const std::vector<std::vector<viewerplancap::OrderCost>> groups = {
        { { 1, true }, { 4, true } }, { { 2, true }, { 0, false } },
        { { 0, false }, { 3, true } }, { { 1, true } }
    };
    // Independent non-casts retain the existing unconditional powerset
    // credit. The oracle enumerates every selection and its permutations;
    // it does not reproduce the estimate's mana/cast-count DP.
    for (int bound = -1; bound <= 12; ++bound)
    {
        int positions = 0, materialised = 0;
        std::vector<int> picks(groups.size(), -1);
        while (true)
        {
            ++positions;
            int mana = 0;
            std::vector<int> casts;
            for (std::size_t g = 0; g < groups.size(); ++g)
            {
                if (picks[g] < 0) { continue; }
                const auto& choice = groups[g][picks[g]];
                mana += choice.mana;
                if (choice.reorderable) { casts.push_back(static_cast<int>(g)); }
            }
            if (bound < 0 || mana <= bound)
            {
                do { ++materialised; } while (std::next_permutation(casts.begin(), casts.end()));
            }
            std::size_t digit = 0;
            for (; digit < picks.size(); ++digit)
            {
                ++picks[digit];
                if (picks[digit] < static_cast<int>(groups[digit].size())) { break; }
                picks[digit] = -1;
            }
            if (digit == picks.size()) { break; }
        }
        const auto estimate = viewerplancap::EstimateCastOrders(groups, 2, bound);
        CHECK(estimate.first == doctest::Approx(positions * 4.0));
        CHECK(estimate.second == doctest::Approx(materialised * 4.0));
    }
    // A bailed scalar bound must price every selection AND its orders,
    // rather than fall back to the smaller raw action-set count.
    CHECK(viewerplancap::EstimateCastOrders(groups, 2, 257).second
          == doctest::Approx(viewerplancap::EstimateCastOrders(groups, 2, -1).second));
}

TEST_CASE("Prevent Damage pain-aware payment: the damage floor is EXACT on a simple board")
{
    // The floor the payer's one-retry path trusts (PaymentDamageFloor's DP). gi2's {1}{W}: 1.
    GameState s = Board();
    Put(s, "Battlefield Forge");
    Put(s, "City of Brass");
    dmgev::PayFloor f = PaymentDamageFloor(s, Cost(1, 1), ManaPool{}, false, 0);
    CHECK(f.exact);
    CHECK(f.floor == 1);
    // + Ancient Tomb and a Reflecting Pool, {3}{W}: Tomb {C}{C} (2) + Pool {W} (0) + Forge {C} (0) = 2.
    Put(s, "Ancient Tomb");
    Put(s, "Reflecting Pool");
    f = PaymentDamageFloor(s, Cost(3, 1), ManaPool{}, false, 0);
    CHECK(f.exact);
    CHECK(f.floor == 2);
    // The same board under an opponent's Manabarbs with no Tamanoa (barbs counted, 1 per land tap):
    // 3 land taps (Tomb makes 2) + 2 pain = 5.
    f = PaymentDamageFloor(s, Cost(3, 1), ManaPool{}, true, 1);
    CHECK(f.exact);
    CHECK(f.floor == 5);
    // And the payer realises it.
    GameState t = s;
    Put(t, "Manabarbs", 1);
    REQUIRE(Pay(t, Cost(3, 1)));
    CHECK(Me(t) == 15);
}

TEST_CASE("Prevent Damage pain-aware payment: among equal damage, the WIDEST sources stay up (gi15)")
{
    // s31016 gi15 T5: {3}{G} (Green Sun's Zenith X=3) off Ancient Tomb x2, City of Brass, Grand
    // Coliseum, Tarnished Citadel, no gain engine. Minimum damage 3 two ways: Citadel {C} +
    // Coliseum {C} + City {G} + a Tomb (strands everything but a Tomb), or a Tomb + City {G} +
    // Citadel {C} (keeps Coliseum -- any colour -- for the line's Rolling Earthquake {R}).
    GameState s = Board();
    s.players[0].life = 10;
    Put(s, "Ancient Tomb");
    Put(s, "Ancient Tomb");
    Put(s, "City of Brass");
    Put(s, "Grand Coliseum");
    Put(s, "Tarnished Citadel");
    const dmgev::PayFloor f = PaymentDamageFloor(s, Cost(3, 0, 0, 0, /*g=*/1), ManaPool{}, false, 0);
    CHECK(f.exact);
    CHECK(f.floor == 3);
    REQUIRE(Pay(s, Cost(3, 0, 0, 0, 1)));
    CHECK(Me(s) == 7);
    int untapped_rainbow = 0;
    for (const Permanent& p : s.battlefield)
    {
        const std::string n = p.card.m_name.str();
        if (!p.tapped && (n == "Grand Coliseum" || n == "Tarnished Citadel" || n == "City of Brass"))
        { ++untapped_rainbow; }
    }
    CHECK(untapped_rainbow >= 1);   // a {R} is still there for the Quake
}

// ---- PAIN DEFERRAL (dmgev::DeferredPainPay, MTG_PD_PAIN_DEFER; USER report 2026-10-08) ----------
// references/Prevent_Damage/claude_s11_gi10.json, T5 (decision 15): Tamanoa + Vito out, 16 life vs
// 15, Rhox Faithmender ({3}{W}) cast off Brushland x2, Grand Coliseum, Reflecting Pool and Tarnished
// Citadel. The pain-first payer tapped Brushland {W} + Brushland {G} + Coliseum + Citadel (6 pain at
// x1, Vito drains 6) and left the painless Pool; the user kept the Citadel for after Rhox resolved
// (the end-of-main sweep: 3 damage -> Tamanoa gains 3, doubled -> 6 -> Vito drains 6).
namespace
{
struct PainDeferArm
{
    std::int8_t prev;
    explicit PainDeferArm(bool on) : prev(heurarm::t_arm[heurarm::PD_PAIN_DEFER])
    { heurarm::t_arm[heurarm::PD_PAIN_DEFER] = on ? 1 : 0; }
    ~PainDeferArm() { heurarm::t_arm[heurarm::PD_PAIN_DEFER] = prev; }
};

struct AllMain2Arm
{
    std::int8_t prev;
    explicit AllMain2Arm(bool on) : prev(heurarm::t_arm[heurarm::PD_ALL_M2])
    { heurarm::t_arm[heurarm::PD_ALL_M2] = on ? 1 : 0; }
    ~AllMain2Arm() { heurarm::t_arm[heurarm::PD_ALL_M2] = prev; }
};

GameState S11T5Board(bool vito = true)
{
    GameState s = Board();
    s.turn_number = 5;
    s.phase = Phase::PreCombatMain;   // the sweep that realises a held land follows (end of main 1)
    s.players[0].life = 16;
    s.players[1].life = 15;
    Put(s, "Grand Coliseum");         // the recorded battlefield order
    Put(s, "Brushland");
    Put(s, "Brushland");
    Put(s, "Tamanoa");
    Put(s, "Tarnished Citadel");
    if (vito) { Put(s, "Vito, Thorn of the Dusk Rose"); }
    Put(s, "Reflecting Pool");
    return s;
}

bool TappedNamed(const GameState& s, const std::string& n)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == n && p.tapped) { return true; } }
    return false;
}

// Pay Rhox's {3}{W} as the cast sites do (the paying spell in scope), resolve it onto the battlefield,
// then end main 1 (the pain sweep). `as_rhox` false pays the same cost for no spell in particular.
void CastRhoxAndEndMain1(GameState& s, bool as_rhox = true)
{
    const CardDefinition* rhox = CardDatabase::Instance().Lookup("Rhox Faithmender");
    REQUIRE(rhox != nullptr);
    {
        SpellSubtypePayScope scope(as_rhox ? &rhox->card : nullptr);
        REQUIRE(Pay(s, Cost(3, /*w=*/1)));
    }
    Put(s, "Rhox Faithmender");
    TapPainSourcesIfUseful(s, 0);
}
}   // namespace

TEST_CASE("Prevent Damage pain deferral: Rhox Faithmender keeps the Citadel for after it resolves (s11 gi10 T5)")
{
    // CONTROL ARM (the lever off): the pain-first payment the user reported -- the Citadel is spent
    // at x1 and the painless Pool is what is left for the sweep.
    {
        PainDeferArm off(false);
        GameState s = S11T5Board();
        CastRhoxAndEndMain1(s);
        CHECK(TappedNamed(s, "Tarnished Citadel"));
        CHECK(Opp(s) == 15 - 6);         // 1+1+1+3 pain, each drained once
        CHECK(Me(s) == 16);
    }
    // The fix: Pool + Coliseum + both Brushlands pay (3 pain at x1: the opponent loses 3), the Citadel
    // is held, and the sweep taps it AFTER Rhox: 3 damage, Tamanoa gains 3, doubled to 6, Vito drains 6.
    PainDeferArm on(true);
    GameState s = S11T5Board();
    const CardDefinition* rhox = CardDatabase::Instance().Lookup("Rhox Faithmender");
    {
        SpellSubtypePayScope scope(&rhox->card);
        REQUIRE(Pay(s, Cost(3, 1)));
    }
    CHECK_FALSE(TappedNamed(s, "Tarnished Citadel"));
    CHECK(TappedNamed(s, "Reflecting Pool"));
    CHECK(Opp(s) == 15 - 3);
    Put(s, "Rhox Faithmender");
    TapPainSourcesIfUseful(s, 0);
    CHECK(TappedNamed(s, "Tarnished Citadel"));
    CHECK(Opp(s) == 15 - 3 - 6);         // 3 MORE than the control arm -- the user's line
    CHECK(Me(s) == 16 + 3);              // and our life is up 3 (the swept Citadel's gain is doubled)
}

TEST_CASE("Prevent Damage pain deferral: without Vito the opponent is untouched either way (control)")
{
    // No drain watcher: the payment cannot move the opponent, so neither arm does. The deferral still
    // keeps the Citadel -- the swept 3 is gained back x2 under Rhox -- so our life ends 3 higher.
    GameState off_s = S11T5Board(/*vito=*/false), on_s = S11T5Board(false);
    { PainDeferArm off(false); CastRhoxAndEndMain1(off_s); }
    { PainDeferArm on(true);   CastRhoxAndEndMain1(on_s); }
    CHECK(Opp(off_s) == 15);
    CHECK(Opp(on_s) == 15);
    CHECK(Me(on_s) == Me(off_s) + 3);
}

TEST_CASE("Prevent Damage pain deferral: a payment funding NO amplifier is the pain-first payment, tap for tap")
{
    // The same {3}{W} with no chain-growing spell pending (e.g. a plain creature): nothing to defer
    // to, so the lever must not move a single tap.
    GameState off_s = S11T5Board(), on_s = S11T5Board();
    { PainDeferArm off(false); CastRhoxAndEndMain1(off_s, /*as_rhox=*/false); }
    { PainDeferArm on(true);   CastRhoxAndEndMain1(on_s, false); }
    REQUIRE(off_s.battlefield.size() == on_s.battlefield.size());
    for (std::size_t i = 0; i < off_s.battlefield.size(); ++i)
    { CHECK(off_s.battlefield[i].tapped == on_s.battlefield[i].tapped); }
    CHECK(Opp(on_s) == Opp(off_s));
    CHECK(Me(on_s) == Me(off_s));
}

TEST_CASE("Prevent Damage pain deferral: no sweep follows a POST-combat payment, so nothing is held")
{
    // Main 2 has no pain sweep: a held land would never be tapped, so the deferral must not fire.
    GameState off_s = S11T5Board(), on_s = S11T5Board();
    off_s.phase = on_s.phase = Phase::PostCombatMain;
    const CardDefinition* rhox = CardDatabase::Instance().Lookup("Rhox Faithmender");
    { PainDeferArm off(false); SpellSubtypePayScope sc(&rhox->card); REQUIRE(Pay(off_s, Cost(3, 1))); }
    { PainDeferArm on(true);   SpellSubtypePayScope sc(&rhox->card); REQUIRE(Pay(on_s, Cost(3, 1))); }
    for (std::size_t i = 0; i < off_s.battlefield.size(); ++i)
    { CHECK(off_s.battlefield[i].tapped == on_s.battlefield[i].tapped); }
    CHECK(Opp(on_s) == Opp(off_s));
}

TEST_CASE("Prevent Damage ALL_M2 sweeps after main 2, even with a castable card held")
{
    auto board = []()
    {
        GameState s = Board();
        s.phase = Phase::PostCombatMain;
        s.uses_second_main = true;
        Put(s, "Tamanoa");
        Put(s, "Vito, Thorn of the Dusk Rose");
        Put(s, "Battlefield Forge");
        s.players[0].hand.push_back(CardDatabase::Instance().Lookup("Fatal Push")->card);
        return s;
    };
    {
        AllMain2Arm off(false);
        GameState s = board();
        CHECK_FALSE(Prov().PainSweepInSecondMain());
        TurnSolver::ApplyPlan(s, TurnSolver::Plan{}, /*is_pre_combat=*/false);
        CHECK_FALSE(TappedNamed(s, "Battlefield Forge"));
        CHECK(Opp(s) == 20);
    }
    {
        AllMain2Arm on(true);
        GameState s = board();
        CHECK(Prov().PainSweepInSecondMain());
        TurnSolver::ApplyPlan(s, TurnSolver::Plan{}, /*is_pre_combat=*/false);
        CHECK(TappedNamed(s, "Battlefield Forge"));
        CHECK(Opp(s) == 19);
        CHECK(Me(s) == 20);
    }
}

TEST_CASE("Prevent Damage ALL_M2 defers a pain tap until the post-combat Rhox sweep")
{
    AllMain2Arm main2(true);
    PainDeferArm defer(true);
    GameState s = S11T5Board();
    s.phase = Phase::PostCombatMain;
    s.uses_second_main = true;
    const CardDefinition* rhox = CardDatabase::Instance().Lookup("Rhox Faithmender");
    REQUIRE(rhox != nullptr);
    {
        SpellSubtypePayScope scope(&rhox->card);
        REQUIRE(Pay(s, Cost(3, 1)));
    }
    CHECK_FALSE(TappedNamed(s, "Tarnished Citadel"));
    Put(s, "Rhox Faithmender");
    TapPainSourcesIfUseful(s, 0);
    CHECK(TappedNamed(s, "Tarnished Citadel"));
    CHECK(Opp(s) == 15 - 3 - 6);
    CHECK(Me(s) == 19);
}

TEST_CASE("Prevent Damage pain deferral: a plan that can hit our own board before the sweep defers nothing")
{
    // PlanTraits::own_board_hazard (a Pyrohemia ping, a Rolling Earthquake, a sac outlet in the same
    // plan) could shrink the chain between the payment and the sweep: the pain-first payment stands.
    PlanTraits t;
    t.own_board_hazard = true;
    PlanTraitsScope ts(&t);
    GameState off_s = S11T5Board(), on_s = S11T5Board();
    const CardDefinition* rhox = CardDatabase::Instance().Lookup("Rhox Faithmender");
    { PainDeferArm off(false); SpellSubtypePayScope sc(&rhox->card); REQUIRE(Pay(off_s, Cost(3, 1))); }
    { PainDeferArm on(true);   SpellSubtypePayScope sc(&rhox->card); REQUIRE(Pay(on_s, Cost(3, 1))); }
    for (std::size_t i = 0; i < off_s.battlefield.size(); ++i)
    { CHECK(off_s.battlefield[i].tapped == on_s.battlefield[i].tapped); }
}

TEST_CASE("Prevent Damage pain deferral: casting Vito holds the painful lands too (the drain is what is pending)")
{
    // Tamanoa out, NO Vito yet: every pain point before Vito resolves drains nothing. Paying Vito's
    // {2}{B} off Pool + Brushland + Coliseum + Citadel: pain-first spends Citadel/Coliseum/Brushland
    // (drains 0); the deferral pays with the least future value and sweeps the rest after Vito.
    GameState off_s = S11T5Board(/*vito=*/false), on_s = S11T5Board(false);
    const CardDefinition* vito = CardDatabase::Instance().Lookup("Vito, Thorn of the Dusk Rose");
    auto cast = [&](GameState& s)
    {
        { SpellSubtypePayScope sc(&vito->card); REQUIRE(Pay(s, Cost(2, 0, /*b=*/1))); }
        Put(s, "Vito, Thorn of the Dusk Rose");
        TapPainSourcesIfUseful(s, 0);
    };
    { PainDeferArm off(false); cast(off_s); }
    { PainDeferArm on(true);   cast(on_s); }
    CHECK(Opp(on_s) <= Opp(off_s));     // never worse...
    CHECK(Me(on_s) >= Me(off_s));
    CHECK(Opp(on_s) < Opp(off_s));      // ...and here strictly better: the Citadel's 3 drains after Vito
}

// ---- COLOUR-EXACT REST-OF-LINE CHECK (MTG_PD_LINE_OK_EXACT; claude-play sweep s61001 T5) ------------
// Human-menu plan "land=City of Brass; cast: Rolling Earthquake (X=2), Tamanoa". The X spell keeps the
// whole-turn prepay out (PP_XSPELL), so each cast pays per-cast; no gain engine is out, so the Quake's
// {2}{R} takes the MINIMUM-damage assignment (Pool {R} + Forge {C} + Coliseum {C} = 0 pain) and leaves
// Ancient Tomb ({C}{C}) + City of Brass -- ONE coloured source for Tamanoa's three coloured pips. The
// rest-of-line check (`line_ok`, TapForCostSharedOnce) read that as payable because its per-colour
// PRESENCE test credits City's one mana to W, R and G at once, so the historical assignment (Tomb
// {C}{C} + Forge {R}, which keeps Coliseum / Pool / City for {R}{G}{W}) was never tried and Tamanoa
// was silently dropped.
#include "ai/PlanContext.h"
namespace
{
struct LineOkExactArm
{
    std::int8_t prev;
    explicit LineOkExactArm(bool on) : prev(heurarm::t_arm[heurarm::PD_LINE_OK_EXACT])
    { heurarm::t_arm[heurarm::PD_LINE_OK_EXACT] = on ? 1 : 0; }
    ~LineOkExactArm() { heurarm::t_arm[heurarm::PD_LINE_OK_EXACT] = prev; }
};

// The recorded T5 board after the City drop (s61001, decision 15): 14 life, no Tamanoa yet.
GameState S61001T5Board()
{
    GameState s = Board();
    s.turn_number = 5;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 14;
    Put(s, "Grand Coliseum");
    Put(s, "Ancient Tomb");
    Put(s, "Vito, Thorn of the Dusk Rose");
    Put(s, "Reflecting Pool");
    Put(s, "Rhox Faithmender");
    Put(s, "Battlefield Forge");
    Put(s, "Spellshock");
    Put(s, "City of Brass");
    return s;
}

// What ComputePlanTraits records for the plan being applied: Quake X=2 ({2}{R}) + Tamanoa ({R}{G}{W}).
PlanTraits QuakeThenTamanoa()
{
    PlanTraits t;
    t.mana_casts    = 2;
    t.cast_mv_total = 6;
    t.cast_pips[0]  = 1;   // W
    t.cast_pips[3]  = 2;   // R
    t.cast_pips[4]  = 1;   // G
    return t;
}

const ManaCost kQuakeX2   = Cost(2, 0, 0, /*r=*/1);
const ManaCost kTamanoa   = Cost(0, /*w=*/1, 0, /*r=*/1, /*g=*/1);
}   // namespace

TEST_CASE("ColorFeasibility::PayablePips: one any-colour land is ONE pip, not one of every colour")
{
    // Tomb + City: presence reads W, R and G all >= 1 (City makes each) -- an assignment has one
    // coloured unit for three coloured pips.
    GameState s = Board();
    Put(s, "Ancient Tomb");
    Put(s, "City of Brass");
    const int rgw[5] = { 1, 0, 0, 1, 1 };
    const int r1[5]  = { 0, 0, 0, 1, 0 };
    ColorFeasibility f = BuildColorFeasibility(s);
    REQUIRE(f.usable);
    CHECK_FALSE(f.PayablePips(rgw, ManaPool{}));
    CHECK(f.PayablePips(r1, ManaPool{}));                 // a single pip is still City's to pay
    ManaPool two_float; two_float.white = 1; two_float.wild = 1;
    CHECK(f.PayablePips(rgw, two_float));                 // credit counts: {W} + one wild + City
    // Coliseum + Pool + City: three distinct coloured sources -> assignable.
    GameState t = Board();
    Put(t, "Grand Coliseum");
    Put(t, "Reflecting Pool");
    Put(t, "City of Brass");
    CHECK(BuildColorFeasibility(t).PayablePips(rgw, ManaPool{}));
    // A colour no remaining source makes is short however many units there are.
    GameState u = Board();
    Put(u, "Battlefield Forge");
    Put(u, "Battlefield Forge");
    const int g1[5] = { 0, 0, 0, 0, 1 };
    CHECK_FALSE(BuildColorFeasibility(u).PayablePips(g1, ManaPool{}));
}

TEST_CASE("Prevent Damage pain-aware payment: the rest-of-line check is an ASSIGNMENT, not presence (s61001 T5)")
{
    PainPayArm pay(true);
    // CONTROL ARM (presence alone, the pre-fix check): the Quake takes the painless minimum and
    // strands Tamanoa. This arm MUST strand it, or the arm below has no power.
    {
        LineOkExactArm off(false);
        GameState s = S61001T5Board();
        const PlanTraits t = QuakeThenTamanoa();
        PlanTraitsScope ts(&t);
        REQUIRE(Pay(s, kQuakeX2));
        CHECK(Me(s) == 14);                                   // 0 pain: Pool {R} + Forge {C} + Coliseum {C}
        CHECK_FALSE(TappedNamed(s, "Ancient Tomb"));
        CHECK_FALSE(TappedNamed(s, "City of Brass"));
        CHECK_FALSE(Pay(s, kTamanoa));                        // the drop the sweep reported
    }
    // The fix: the minimum strands the line, so the historical assignment is taken -- it costs pain
    // (Tomb's 2 + a coloured {R}) but leaves three coloured sources, and Tamanoa is paid.
    LineOkExactArm on(true);
    GameState s = S61001T5Board();
    const PlanTraits t = QuakeThenTamanoa();
    PlanTraitsScope ts(&t);
    REQUIRE(Pay(s, kQuakeX2));
    CHECK(Me(s) < 14);
    CHECK_FALSE(SelfHasLost(s));
    CHECK(Pay(s, kTamanoa));
    CHECK_FALSE(SelfHasLost(s));
}

TEST_CASE("Prevent Damage pain-aware payment: the exact check leaves a line that IS assignable alone")
{
    // Same plan with no Ancient Tomb and two Cities + a Brushland: every painless minimum for the
    // Quake (Pool {R} + two of the Forge / Coliseum / Brushland {C} modes) leaves two Cities and a
    // third coloured land -- a real {R}{G}{W} assignment. The exact check must NOT fire here: the
    // minimum stands and no pain is taken for nothing.
    PainPayArm pay(true);
    LineOkExactArm on(true);
    GameState s = Board();
    s.turn_number = 5;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 14;
    Put(s, "Grand Coliseum");
    Put(s, "Reflecting Pool");
    Put(s, "Battlefield Forge");
    Put(s, "City of Brass");
    Put(s, "City of Brass");
    Put(s, "Brushland");
    const PlanTraits t = QuakeThenTamanoa();
    PlanTraitsScope ts(&t);
    REQUIRE(Pay(s, kQuakeX2));
    CHECK(Me(s) == 14);                                       // the painless minimum stood
    CHECK(Pay(s, kTamanoa));
}

TEST_CASE("Prevent Damage pain-aware payment: the LAST cast of a line owes nothing after it -- no fallback")
{
    // The demand half of the same lever, on a board captured from a lever-off PD game (seed 9101, d3:
    // the same shape recurred dozens of times in 60 games). Line {1}{R} then {1}{R}; the first is
    // paid, so the line's unpaid hold (g_line_unpaid_cost, as both apply paths bind it) owes only
    // THIS {1}{R}. The legacy estimate (plan total minus this cost) still asks for the first cast's
    // {R} and 2 mana: the minimum (City {R} + City, 2 pain) leaves only Ancient Tomb, which
    // "strands" that phantom, so the legacy check falls back to the historical assignment -- City
    // {R} + Tomb (3 pain, a {C} left floating) -- one life paid for a cast that does not exist.
    auto run = [](bool exact) -> GameState
    {
        PainPayArm pay(true);
        LineOkExactArm arm(exact);
        GameState s = Board();
        s.turn_number = 6;
        s.phase = Phase::PreCombatMain;
        s.players[0].life = 15;
        Put(s, "City of Brass");
        Put(s, "City of Brass");
        Put(s, "Grand Coliseum");
        s.battlefield.back().tapped = true;
        Put(s, "Ancient Tomb");
        Put(s, "Reflecting Pool");
        s.battlefield.back().tapped = true;
        PlanTraits t;
        t.mana_casts    = 2;
        t.cast_mv_total = 4;
        t.cast_pips[3]  = 2;   // {1}{R} + {1}{R}
        PlanTraitsScope ts(&t);
        LineUnpaidCostScope owed(Cost(1, 0, 0, /*r=*/1));   // only this cast is still owed
        REQUIRE(Pay(s, Cost(1, 0, 0, /*r=*/1)));
        return s;
    };
    // CONTROL ARM (legacy estimate): the phantom {R} drags the payment onto the Tomb. MUST differ.
    const GameState off = run(false);
    CHECK(Me(off) == 12);
    CHECK(TappedNamed(off, "Ancient Tomb"));
    // The fix: nothing is owed after this cast, so the minimum stands.
    const GameState on = run(true);
    CHECK(Me(on) == 13);
    CHECK_FALSE(TappedNamed(on, "Ancient Tomb"));
}

// ---- BATCH TIMING (MTG_PD_BATCH_TIMING) + PAIN DEFERRAL {C} AS GENERIC (MTG_PD_DEFER_C_GENERIC) ------
// Claude-play sweep 2026-10-08. The whole-turn batch prepay (TurnSolver::BatchPrepayMainCasts) pays a
// multi-cast plan before its first cast resolves, so a later cast's pain lands while an earlier cast
// that grows the gain chain is still on the stack. Driven through the real rollout apply
// (TurnSolver::ApplyPlan -> ApplyPlanDirect), which shares the prepay with the executor.
namespace
{
struct BatchTimingArm
{
    std::int8_t prev;
    explicit BatchTimingArm(bool on) : prev(heurarm::t_arm[heurarm::PD_BATCH_TIMING])
    { heurarm::t_arm[heurarm::PD_BATCH_TIMING] = on ? 1 : 0; }
    ~BatchTimingArm() { heurarm::t_arm[heurarm::PD_BATCH_TIMING] = prev; }
};
struct DeferCArm
{
    std::int8_t prev;
    explicit DeferCArm(bool on) : prev(heurarm::t_arm[heurarm::PD_DEFER_C_GENERIC])
    { heurarm::t_arm[heurarm::PD_DEFER_C_GENERIC] = on ? 1 : 0; }
    ~DeferCArm() { heurarm::t_arm[heurarm::PD_DEFER_C_GENERIC] = prev; }
};

bool OnBf3Pd(const GameState& s, const std::string& name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return true; } }
    return false;
}

void HandPd(GameState& s, const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card; c.m_number = g_num++; s.players[0].hand.push_back(c);
}

// The plan that casts exactly `names`, in that order, and does nothing else.
const TurnSolver::Plan* FindCastPlan(const std::vector<TurnSolver::Plan>& plans,
                                     const std::vector<std::string>& names)
{
    for (const TurnSolver::Plan& p : plans)
    {
        std::vector<std::string> casts;
        bool other = false;
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::CastFromHand) { casts.push_back(a.card_name.str()); }
            else { other = true; }
        }
        if (!other && casts == names) { return &p; }
    }
    return nullptr;
}

// s61005 T5 after the City of Brass drop: Dina + Pyrohemia out, NO Tamanoa yet; 11 vs 18.
GameState S61005T5Board()
{
    GameState s = Board();
    s.turn_number = 5;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 11;
    s.players[1].life = 18;
    Put(s, "Ancient Tomb");
    Put(s, "Dina, Soul Steeper");
    Put(s, "Reflecting Pool");
    Put(s, "Grand Coliseum");
    Put(s, "Pyrohemia");
    Put(s, "Grand Coliseum");
    Put(s, "City of Brass");
    HandPd(s, "Tamanoa");
    HandPd(s, "Vito, Thorn of the Dusk Rose");
    return s;
}

// s61013 T4 after the Reflecting Pool drop: Tamanoa out; 14 vs 20.
GameState S61013T4Board()
{
    GameState s = Board();
    s.turn_number = 4;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 14;
    s.players[1].life = 20;
    Put(s, "City of Brass");
    Put(s, "Ancient Tomb");
    Put(s, "Tamanoa");
    Put(s, "Brushland");
    Put(s, "Reflecting Pool");
    HandPd(s, "Vito, Thorn of the Dusk Rose");
    HandPd(s, "Dina, Soul Steeper");
    return s;
}

GameState ApplyNamedPlan(const GameState& board, const std::vector<std::string>& names)
{
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(board, /*is_pre_combat=*/true);
    const TurnSolver::Plan* p = FindCastPlan(plans, names);
    REQUIRE_MESSAGE(p != nullptr, "plan not enumerated");
    GameState after = board;
    TurnSolver::ApplyPlan(after, *p, /*is_pre_combat=*/true);
    return after;
}
}   // namespace

TEST_CASE("Prevent Damage batch timing: Tamanoa then Vito pays Vito AFTER Tamanoa resolves (s61005 T5)")
{
    // Same five lands, same modes either way -- only WHEN Vito's share of the pain lands differs.
    // CONTROL ARM (the batch): every tap before Tamanoa exists -> no gain, no Dina drain. MUST differ.
    {
        BatchTimingArm off(false);
        const GameState s = ApplyNamedPlan(S61005T5Board(), { "Tamanoa", "Vito, Thorn of the Dusk Rose" });
        CHECK(Me(s) == 6);
        CHECK(Opp(s) == 18);
    }
    // The fix: Tamanoa's own payment (2 pain) is still before it, Vito's (Tomb 2 + City 1) is after:
    // Tamanoa gains each event back and Dina drains once per gain.
    BatchTimingArm on(true);
    const GameState s = ApplyNamedPlan(S61005T5Board(), { "Tamanoa", "Vito, Thorn of the Dusk Rose" });
    CHECK(Me(s) == 9);
    CHECK(Opp(s) == 16);
    CHECK(OnBf3Pd(s, "Tamanoa"));
    CHECK(OnBf3Pd(s, "Vito, Thorn of the Dusk Rose"));
}

TEST_CASE("Prevent Damage batch timing: the decline is the batch prepay's, and only on a dominated timing")
{
    // Direct: the shared prepay declines this plan (state untouched) under the lever, prepays it without.
    const GameState board = S61005T5Board();
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(board, true);
    const TurnSolver::Plan* p = FindCastPlan(plans, { "Tamanoa", "Vito, Thorn of the Dusk Rose" });
    REQUIRE(p != nullptr);
    {
        BatchTimingArm off(false);
        GameState s = board;
        CHECK(TurnSolver::BatchPrepayMainCasts(s, p->actions));
        CHECK(s.floating_mana.Total() > 0);
    }
    {
        BatchTimingArm on(true);
        GameState s = board;
        CHECK_FALSE(TurnSolver::BatchPrepayMainCasts(s, p->actions));
        CHECK(s.floating_mana.Total() == 0);
        for (const Permanent& q : s.battlefield) { CHECK_FALSE(q.tapped); }
    }
    // ORDER-INDEPENDENT: the same two casts reversed (built by hand -- the enumeration's cast order
    // does not offer it) get the same verdict, because the predicate never guesses the apply's order.
    {
        std::vector<Action> rev = p->actions;
        std::reverse(rev.begin(), rev.end());
        REQUIRE(rev.front().card_name.str() == "Vito, Thorn of the Dusk Rose");
        BatchTimingArm on(true);
        GameState s = board;
        CHECK_FALSE(TurnSolver::BatchPrepayMainCasts(s, rev));
    }
    // The batch STANDS when nothing in it grows the chain: Vito + Spellshock with no Tamanoa anywhere
    // (pain is not gained, so a Vito drains nothing).
    {
        GameState b = board;
        b.players[0].hand.clear();
        HandPd(b, "Vito, Thorn of the Dusk Rose");
        HandPd(b, "Spellshock");
        const std::vector<TurnSolver::Plan> ps = TurnSolver::EnumerateMainPlans(b, true);
        const TurnSolver::Plan* vs = FindCastPlan(ps, { "Vito, Thorn of the Dusk Rose", "Spellshock" });
        if (vs == nullptr) { vs = FindCastPlan(ps, { "Spellshock", "Vito, Thorn of the Dusk Rose" }); }
        REQUIRE(vs != nullptr);
        BatchTimingArm on(true);
        CHECK(TurnSolver::BatchPrepayMainCasts(b, vs->actions));
    }
    // ...and when the batch holds a NON-monotone card: a Manabarbs makes the later land taps worse
    // before a Tamanoa is out and better after, so the realised order would decide -- keep the batch.
    // (MTG_PD_BATCH_BARBS exempts a Manabarbs only when the Tamanoa is ALREADY out; here it is in the plan.)
    {
        GameState b = board;
        Put(b, "City of Brass");   // seven mana: Tamanoa {R}{G}{W} + Manabarbs {3}{R}
        b.players[0].hand.clear();
        HandPd(b, "Tamanoa");
        HandPd(b, "Manabarbs");
        const std::vector<TurnSolver::Plan> ps = TurnSolver::EnumerateMainPlans(b, true);
        const TurnSolver::Plan* tm = FindCastPlan(ps, { "Tamanoa", "Manabarbs" });
        if (tm == nullptr) { tm = FindCastPlan(ps, { "Manabarbs", "Tamanoa" }); }
        REQUIRE(tm != nullptr);
        BatchTimingArm on(true);
        CHECK(TurnSolver::BatchPrepayMainCasts(b, tm->actions));
    }
}

TEST_CASE("Prevent Damage batch timing + deferral: Vito then Dina with Tamanoa out (s61013 T4)")
{
    const std::vector<std::string> line = { "Vito, Thorn of the Dusk Rose", "Dina, Soul Steeper" };
    // CONTROL ARM 1 (the batch): all three pain taps before Vito resolves -> no drain. MUST differ.
    {
        BatchTimingArm off(false);
        const GameState s = ApplyNamedPlan(S61013T4Board(), line);
        CHECK(Opp(s) == 20);
    }
    // CONTROL ARM 2 (per-cast, but the deferral's {C}-aware test): Vito is paid pain-first with City +
    // Tomb before it exists; Dina's Brushland tap is the only drained event. MUST differ.
    {
        BatchTimingArm on(true);
        DeferCArm off(false);
        const GameState s = ApplyNamedPlan(S61013T4Board(), line);
        CHECK(Opp(s) == 19);
    }
    // Both: Vito is paid with Pool {B} + Tomb (City held for Dina), and Dina's City + Brushland taps
    // land after Vito resolved -> two gains, two drains.
    BatchTimingArm on(true);
    DeferCArm c_on(true);
    const GameState s = ApplyNamedPlan(S61013T4Board(), line);
    CHECK(Opp(s) == 18);
    CHECK(Me(s) == 14);
}

// MTG_PD_BATCH_BARBS (mana-clean item 10, gate 17000-21999 {Manabarbs + Dina} ORACLE-GAP): with a Tamanoa already
// out, a Manabarbs hit is gained back (>= 0 life, >= 0 drain), so a batch holding Manabarbs is dominated like any
// other: Dina's share of the plan is paid one cast at a time, and the Manabarbs payment's taps land after Dina.
namespace
{
struct BatchBarbsArm
{
    std::int8_t prev;
    explicit BatchBarbsArm(bool on) : prev(heurarm::t_arm[heurarm::PD_BATCH_BARBS])
    { heurarm::t_arm[heurarm::PD_BATCH_BARBS] = on ? 1 : 0; }
    ~BatchBarbsArm() { heurarm::t_arm[heurarm::PD_BATCH_BARBS] = prev; }
};
GameState BarbsDinaBoard()
{
    GameState s = S61013T4Board();   // City of Brass, Ancient Tomb, Tamanoa, Brushland, Reflecting Pool
    Put(s, "City of Brass");         // six mana: Dina {B}{G} + Manabarbs {3}{R}
    s.players[0].hand.clear();
    HandPd(s, "Dina, Soul Steeper");
    HandPd(s, "Manabarbs");
    return s;
}
}   // namespace

TEST_CASE("Prevent Damage batch timing: a Manabarbs under a Tamanoa no longer keeps the batch (MTG_PD_BATCH_BARBS)")
{
    BatchTimingArm timing(true);
    const GameState board = BarbsDinaBoard();
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(board, true);
    const TurnSolver::Plan* p = FindCastPlan(plans, { "Dina, Soul Steeper", "Manabarbs" });
    if (p == nullptr) { p = FindCastPlan(plans, { "Manabarbs", "Dina, Soul Steeper" }); }
    REQUIRE(p != nullptr);
    {
        // CONTROL ARM: the old rule keeps the batch. MUST differ.
        BatchBarbsArm off(false);
        GameState s = board;
        CHECK(TurnSolver::BatchPrepayMainCasts(s, p->actions));
    }
    {
        BatchBarbsArm on(true);
        GameState s = board;
        CHECK_FALSE(TurnSolver::BatchPrepayMainCasts(s, p->actions));
        for (const Permanent& q : s.battlefield) { CHECK_FALSE(q.tapped); }
    }
    // Applied: the per-cast line drains the opponent at least once more than the batch (the batch's pain all
    // lands before Dina exists), and costs us nothing (Tamanoa gains every event back).
    std::vector<std::string> names;
    for (const Action& a : p->actions) { names.push_back(a.card_name.str()); }
    int opp_off = 0, me_off = 0;
    {
        BatchBarbsArm off(false);
        const GameState s = ApplyNamedPlan(board, names);
        opp_off = Opp(s); me_off = Me(s);
        CHECK(Opp(s) == 20);
    }
    BatchBarbsArm on(true);
    const GameState s = ApplyNamedPlan(board, names);
    CHECK(OnBf3Pd(s, "Dina, Soul Steeper"));
    CHECK(OnBf3Pd(s, "Manabarbs"));
    CHECK(Opp(s) < opp_off);
    CHECK(Me(s) >= me_off);
}

TEST_CASE("Prevent Damage pain deferral: {C} is generic while no {C} pip is live (s61013 T4, lone Vito)")
{
    EnsureCardsPd();   // the lookup runs before any Board(): load the DB here (order-independent)
    const CardDefinition* vito = CardDatabase::Instance().Lookup("Vito, Thorn of the Dusk Rose");
    REQUIRE(vito != nullptr);
    auto pay = [&](bool c_generic) -> GameState
    {
        PainPayArm pay_on(true);
        DeferCArm arm(c_generic);
        GameState s = S61013T4Board();
        SpellSubtypePayScope sc(&vito->card);
        REQUIRE(Pay(s, Cost(2, 0, /*b=*/1)));
        return s;
    };
    // CONTROL ARM: the Pool reflects the Tomb's / Brushland's {C} and City cannot, so the superset test
    // refuses to hold City -- the pain-first payment spends City before Vito exists. MUST differ.
    const GameState off = pay(false);
    CHECK(TappedNamed(off, "City of Brass"));
    CHECK_FALSE(TappedNamed(off, "Reflecting Pool"));
    // The fix: nothing this turn has a {C} pip, so City may stand in for the Pool: the painless Pool
    // pays {B}, City and Brushland are held for after Vito resolves.
    const GameState on = pay(true);
    CHECK(TappedNamed(on, "Reflecting Pool"));
    CHECK_FALSE(TappedNamed(on, "City of Brass"));
    CHECK_FALSE(TappedNamed(on, "Brushland"));
}

TEST_CASE("Fiery Islet: life payment is neither preventable nor a damage event")
{
    for (bool purity : {false, true})
    {
        GameState s = Board();
        Put(s, "Tamanoa");
        Put(s, "Vito, Thorn of the Dusk Rose");
        if (purity) { Put(s, "Purity"); }
        Put(s, "Fiery Islet");
        REQUIRE(Pay(s, Cost(0, 0, 0, 1)));
        CHECK(Me(s) == 19);
        CHECK(Opp(s) == 20);
        CHECK(s.players[0].life_gained_this_turn == 0);
        for (const Permanent& p : s.battlefield) { CHECK(p.mana_tap_mark == 0); }
    }
}

TEST_CASE("Fiery Islet: affordability, memo replay, and manual tap respect life cost")
{
    for (int life : {2, 0, 1, 0, 2})
    {
        GameState s = Board(false);
        s.players[0].life = life;
        Put(s, "Fiery Islet");
        CHECK(AvailableManaPool(s).Total() == (life > 0 ? 1 : 0));
        CHECK(!HumanPreTapFaces(s, s.battlefield.back()).empty() == (life > 0));
        const bool paid = Pay(s, Cost(0, 0, 0, 1));
        CHECK(paid == (life > 0));
        CHECK(Me(s) == (life > 0 ? life - 1 : 0));
        CHECK(s.battlefield.back().tapped == paid);
    }
    GameState s = Board(false);
    s.players[0].life = 1;
    Put(s, "Fiery Islet");
    Put(s, "Fiery Islet");
    CHECK_FALSE(Pay(s, Cost(0, 0, 0, 2)));
    CHECK(Me(s) == 1);
    for (const Permanent& p : s.battlefield) { CHECK_FALSE(p.tapped); }
}

TEST_CASE("Fiery Islet: Manabarbs still sees the land tap")
{
    GameState s = Board();
    Put(s, "Tamanoa");
    Put(s, "Manabarbs");
    Put(s, "Fiery Islet");
    REQUIRE(Pay(s, Cost(0, 0, 0, 1)));
    CHECK(Me(s) == 19);  // one paid life, then one damage and one Tamanoa gain
    CHECK(s.players[0].life_gained_this_turn == 1);
}

TEST_CASE("Searing Blaze: legal player or walker plus same-controller creature pairs")
{
    GameState s = Board(false);
    Put(s, "Gideon, Ally of Zendikar");
    Put(s, "Monastery Swiftspear");
    Put(s, "Monastery Swiftspear", 1);
    const CardDefinition& blaze = *CardDatabase::Instance().Lookup("Searing Blaze");
    const int walker = s.battlefield[0].card.m_number;
    const int own = s.battlefield[1].card.m_number;
    const int opp = s.battlefield[2].card.m_number;
    const auto legal = FixedBurnCandidates(s, 0, blaze);
    CHECK(legal.size() == 3);  // self+own, own walker+own, opponent+opponent creature
    FixedBurnPin pin;
    CHECK(PrepareFixedBurnPin(s, 0, blaze, EncodeFixedBurnPin({walker, own, 0}), pin));
    CHECK(PrepareFixedBurnPin(s, 0, blaze, EncodeFixedBurnPin({0, opp, 1}), pin));
    CHECK_FALSE(PrepareFixedBurnPin(s, 0, blaze, EncodeFixedBurnPin({0, own, 0}), pin));
    CHECK_FALSE(PrepareFixedBurnPin(s, 0, blaze, EncodeFixedBurnPin({walker, opp, 1}), pin));
}

TEST_CASE("Searing Blaze: each surviving target resolves independently, walkers lose loyalty")
{
    GameState s = Board(false);
    Put(s, "Gideon, Ally of Zendikar");
    Put(s, "Monastery Swiftspear");
    s.battlefield[0].loyalty = 5;
    const FixedBurnPin pin{s.battlefield[0].card.m_number, s.battlefield[1].card.m_number, 0};
    const CardDefinition& blaze = *CardDatabase::Instance().Lookup("Searing Blaze");
    GameState no_creature = s;
    no_creature.battlefield.pop_back();
    ResolveFixedBurnPin(no_creature, 0, blaze, pin, 3);
    CHECK(no_creature.battlefield[0].loyalty == 2);
    CHECK(no_creature.battlefield[0].damage == 0);
    CHECK(Me(no_creature) == 20);

    GameState no_walker = s;
    no_walker.battlefield.erase(no_walker.battlefield.begin());
    ResolveFixedBurnPin(no_walker, 0, blaze, pin, 3);
    CHECK(no_walker.battlefield.empty());
    CHECK(no_walker.players[0].graveyard.size() == 1);

    GameState no_creature_player = s;
    no_creature_player.battlefield.pop_back();
    ResolveFixedBurnPin(no_creature_player, 0, blaze, {-1, pin.second, 0}, 3);
    CHECK(Me(no_creature_player) == 17);
}

TEST_CASE("Searing Blaze: human chooses the first target and the paired creature separately")
{
    GameState s = Board(false);
    Put(s, "Gideon, Ally of Zendikar");
    Put(s, "Monastery Swiftspear");
    const CardDefinition& blaze = *CardDatabase::Instance().Lookup("Searing Blaze");
    int prompts = 0;
    TargetChooser chooser = [&](const GameState&, const CardDefinition&, int, int, int,
                                const std::vector<ChosenTarget>&) -> std::vector<ChosenTarget>
    {
        ++prompts;
        CHECK(g_paired_burn_stage == prompts);
        if (prompts == 2) { CHECK(g_paired_burn_controller == 0); }
        return {{1, prompts == 1 ? 0 : 1, 0}};
    };
    TargetChooser* previous = g_play_target_chooser;
    g_play_target_chooser = &chooser;
    FixedBurnPin selected;
    const bool prepared = PrepareFixedBurnPin(s, 0, blaze, "", selected);
    g_play_target_chooser = previous;
    CHECK(prepared);
    CHECK(prompts == 2);
    CHECK(selected.first == s.battlefield[0].card.m_number);
    CHECK(selected.second == s.battlefield[1].card.m_number);
    CHECK(g_paired_burn_stage == 0);
}

TEST_CASE("Fixed burn: stable target pins preserve Fireblast costs and any-target walker damage")
{
    GameState s = Board(false);
    Put(s, "Gideon, Ally of Zendikar");
    s.battlefield[0].loyalty = 5;
    const CardDefinition& bolt = *CardDatabase::Instance().Lookup("Lightning Bolt");
    const FixedBurnPin target{s.battlefield[0].card.m_number, -2, -1};
    const std::string token = WithFixedBurnPin("fireblast:10,11", target);
    CHECK(token.rfind("fireblast:10,11|@burn/", 0) == 0);
    FixedBurnPin parsed;
    REQUIRE(DecodeFixedBurnPin(token, parsed));
    CHECK(parsed.first == target.first);
    REQUIRE(PrepareFixedBurnPin(s, 0, bolt, token, parsed));
    ResolveFixedBurnPin(s, 0, bolt, parsed, 3);
    CHECK(s.battlefield[0].loyalty == 2);
    CHECK(Opp(s) == 20);
}

// ---- Mana-clean gate, Prevent Damage, 2026-11-04 (MTG_PD_DEFER_LINE / MTG_PD_USEFUL_LINE_OK) ----------
namespace
{
struct HeurArmSet
{
    heurarm::Slot slot; std::int8_t prev;
    HeurArmSet(heurarm::Slot s, bool on) : slot(s), prev(heurarm::t_arm[s]) { heurarm::t_arm[s] = on ? 1 : 0; }
    ~HeurArmSet() { heurarm::t_arm[slot] = prev; }
};

// Seed 30000020 T6: 8 life, two Tamanoas and Dina out, City of Brass before Tarnished Citadel.
GameState S20T6Board(int& victim)
{
    GameState s = Board();
    s.turn_number = 6;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 8;
    Put(s, "City of Brass");
    Put(s, "Tamanoa");
    victim = s.battlefield.back().card.m_number;
    Put(s, "Tamanoa");
    Put(s, "Dina, Soul Steeper");
    Put(s, "Tarnished Citadel");
    return s;
}

// Pay Dina's {1}, sacrifice the victim, end main 1 (the sweep).
void SacTamanoaAndEndMain1(GameState& s, int victim, bool line)
{
    HeurArmSet arm(heurarm::PD_DEFER_LINE, line);
    PlanTraits t;
    t.own_board_hazard = true;     // what ComputePlanTraits records for {sacoutlet: Dina, victim Tamanoa}
    t.pd_victims[0] = victim;
    t.pd_victim_count = 1;
    PlanTraitsScope ts(&t);
    REQUIRE(Pay(s, Cost(1)));
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    {
        if (s.battlefield[i].card.m_number == victim) { s.battlefield.erase(s.battlefield.begin() + static_cast<long>(i)); break; }
    }
    TapPainSourcesIfUseful(s, 0);
}
}   // namespace

TEST_CASE("Prevent Damage pain deferral: a sac-outlet victim leaves the sweep's chain (seed 30000020 T6)")
{
    PainPayArm pay(true);
    PainDeferArm defer(true);
    int v_off = 0, v_on = 0;
    GameState off_s = S20T6Board(v_off), on_s = S20T6Board(v_on);
    SacTamanoaAndEndMain1(off_s, v_off, /*line=*/false);
    SacTamanoaAndEndMain1(on_s, v_on, /*line=*/true);
    // Control: the hazard keeps the deferral off; City (1 pain) pays at two Tamanoas, Citadel's 3 is swept at one.
    // Fix: Citadel's 3 is taken while both Tamanoas are out (+3) and City is swept at one (+0).
    CHECK(Me(on_s) == Me(off_s) + 2);
    CHECK(Opp(on_s) <= Opp(off_s));
}

TEST_CASE("Prevent Damage useful-mode payment: the rest of the line stays payable (seed 30006387 T4)")
{
    // City of Brass, Karplusan Forest, Brushland, Ancient Tomb; Tamanoa out; 16 life. Line: Dina {B}{G}, then
    // Rolling Earthquake X=2 {2}{R}. City must pay {B}, so Dina's {G} has to come off Brushland: Karplusan is
    // the Earthquake's only {R} left.
    PainPayArm pay(true);
    PlanTraits t;
    t.mana_casts    = 2;
    t.cast_mv_total = 5;
    t.cast_pips[2]  = 1;   // B
    t.cast_pips[3]  = 1;   // R
    t.cast_pips[4]  = 1;   // G
    PlanTraitsScope ts(&t);
    auto board = []()
    {
        GameState s = Board();
        s.turn_number = 4;
        s.phase = Phase::PreCombatMain;
        s.players[0].life = 16;
        Put(s, "City of Brass");
        Put(s, "Karplusan Forest");
        Put(s, "Brushland");
        Put(s, "Tamanoa");
        Put(s, "Ancient Tomb");
        return s;
    };
    EnsureCardsPd();   // the lookup runs before any Board(): load the DB here (order-independent)
    const CardDefinition* dina = CardDatabase::Instance().Lookup("Dina, Soul Steeper");
    REQUIRE(dina != nullptr);
    bool control_strands = false;
    {
        HeurArmSet off(heurarm::PD_USEFUL_LINE_OK, false);
        GameState s = board();
        { SpellSubtypePayScope sc(&dina->card); REQUIRE(Pay(s, Cost(0, 0, /*b=*/1, 0, /*g=*/1))); }
        control_strands = !Pay(s, Cost(2, 0, 0, /*r=*/1));
    }
    HeurArmSet on(heurarm::PD_USEFUL_LINE_OK, true);
    GameState s = board();
    { SpellSubtypePayScope sc(&dina->card); REQUIRE(Pay(s, Cost(0, 0, /*b=*/1, 0, /*g=*/1))); }
    CHECK_FALSE(TappedNamed(s, "Karplusan Forest"));
    CHECK(Pay(s, Cost(2, 0, 0, /*r=*/1)));
    CHECK_FALSE(SelfHasLost(s));
    CHECK(control_strands);   // the control arm reproduces the drop (else this test has no power)
}

TEST_CASE("Prevent Damage floated pain repairs a low-life two-cast line (seed 30044517 T6)")
{
    PainPayArm pay(true);
    PlanTraits t;
    t.mana_casts = 2;
    t.cast_mv_total = 5;
    t.cast_pips[3] = 1;   // Spellshock R
    t.cast_pips[4] = 1;   // Living Wish G
    PlanTraitsScope traits(&t);
    auto board = []()
    {
        GameState s = Board();
        s.turn_number = 6;
        s.players[0].life = 3;
        Put(s, "Tarnished Citadel");
        Put(s, "Tarnished Citadel");
        Put(s, "Ancient Tomb");
        Put(s, "Battlefield Forge");
        Put(s, "Tamanoa");
        Put(s, "Rhox Faithmender");
        return s;
    };
    auto run = [&](bool enabled)
    {
        HeurArmSet arm(heurarm::PD_FLOAT_LINE_REPAIR, enabled);
        GameState s = board();
        LineUnpaidCostScope owed(Cost(3, 0, 0, /*r=*/1, /*g=*/1));
        CHECK(Pay(s, Cost(2, 0, 0, /*r=*/1)));
        const bool citadels_free = !s.battlefield[0].tapped && !s.battlefield[1].tapped;
        const bool wish_pays = Pay(s, Cost(1, 0, 0, 0, /*g=*/1));
        CHECK_FALSE(SelfHasLost(s));
        return citadels_free && wish_pays;
    };
    CHECK_FALSE(run(false));
    CHECK(run(true));
}

TEST_CASE("Prevent Damage harmful-mode payment: the rest of the line stays payable (seed 30024638 T3)")
{
    // Karplusan Forest, Ancient Tomb, Brushland, Dina out (no gain engine); 17 life. Line: Living Wish {1}{G},
    // then Rolling Earthquake X=1 {1}{R}. Both one-damage assignments of the Wish tap Karplusan, the board's
    // only {R}; Tomb {C} + Brushland {G} (three damage) leaves it for the Earthquake.
    PainPayArm pay(true);
    PlanTraits t;
    t.mana_casts    = 2;
    t.cast_mv_total = 4;
    t.cast_pips[3]  = 1;   // R
    t.cast_pips[4]  = 1;   // G
    PlanTraitsScope ts(&t);
    auto board = []()
    {
        GameState s = Board();
        s.turn_number = 3;
        s.phase = Phase::PreCombatMain;
        s.players[0].life = 17;
        Put(s, "Karplusan Forest");
        Put(s, "Ancient Tomb");
        Put(s, "Dina, Soul Steeper");
        Put(s, "Brushland");
        return s;
    };
    bool control_strands = false;
    {
        HeurArmSet off(heurarm::PD_HARM_LINE_REPAIR, false);
        GameState s = board();
        REQUIRE(Pay(s, Cost(1, 0, 0, 0, /*g=*/1)));
        control_strands = !Pay(s, Cost(1, 0, 0, /*r=*/1));
    }
    HeurArmSet on(heurarm::PD_HARM_LINE_REPAIR, true);
    GameState s = board();
    REQUIRE(Pay(s, Cost(1, 0, 0, 0, /*g=*/1)));
    CHECK_FALSE(TappedNamed(s, "Karplusan Forest"));
    CHECK(Pay(s, Cost(1, 0, 0, /*r=*/1)));
    CHECK_FALSE(SelfHasLost(s));
    CHECK(control_strands);   // the control arm reproduces the drop (else this test has no power)
}

TEST_CASE("Prevent Damage nonexact pain floor preserves red for a second Earthquake (seed 30058249 T5)")
{
    PainPayArm pay(true);
    GameState s = Board();
    s.turn_number = 5;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 17;
    Put(s, "Grand Coliseum");
    Put(s, "Brushland");
    Put(s, "Reflecting Pool");
    Put(s, "Vito, Thorn of the Dusk Rose");
    Put(s, "Ancient Tomb");
    Put(s, "Ancient Tomb");
    // Living Wish has just used Brushland {G} and the first Tomb {C}{C}.
    s.battlefield[1].tapped = true;
    s.battlefield[4].tapped = true;
    s.floating_mana.colorless = 1;
    PlanTraits t;
    t.mana_casts = 3;
    t.cast_mv_total = 7;     // Wish {1}{G}, then Earthquakes {2}{R} and {1}{R}
    t.cast_pips[3] = 2;
    t.cast_pips[4] = 1;
    PlanTraitsScope traits(&t);
    LineUnpaidCostScope line(Cost(3, 0, 0, /*r=*/2));
    const ManaCost first = Cost(2, 0, 0, /*r=*/1);
    REQUIRE(Pay(s, first));
    CHECK_FALSE(s.battlefield[0].tapped); // Coliseum's red mode remains for the second cast
    SubManaCost(g_line_unpaid_cost, first);
    CHECK(Pay(s, Cost(1, 0, 0, /*r=*/1)));
    CHECK_FALSE(SelfHasLost(s));
}

TEST_CASE("Prevent Damage holds red for a known later Earthquake after Living Wish (seed 30050876 T5)")
{
    PainPayArm pay(true);
    PlanTraits t;
    t.mana_casts = 1;   // The initial Dina plan has ended; Wish and Earthquake are a continuation.
    PlanTraitsScope traits(&t);
    auto board = []()
    {
        GameState s = Board();
        s.turn_number = 5;
        s.players[0].life = 8;
        Put(s, "Tarnished Citadel");
        Put(s, "Ancient Tomb");
        Put(s, "Vito, Thorn of the Dusk Rose");
        Put(s, "Battlefield Forge");
        Put(s, "City of Brass");
        Put(s, "Reflecting Pool");
        Put(s, "Dina, Soul Steeper");
        s.battlefield[4].tapped = true;   // Dina's {B}
        s.battlefield[5].tapped = true;   // Dina's {G}
        const CardDefinition* quake = CardDatabase::Instance().Lookup("Rolling Earthquake");
        REQUIRE(quake != nullptr);
        s.players[0].hand.push_back(quake->card);
        return s;
    };
    {
        HeurArmSet off(heurarm::PD_LATER_HAND_HOLD, false);
        GameState s = board();
        REQUIRE(Pay(s, Cost(1, 0, 0, 0, /*g=*/1)));   // Living Wish
        CHECK(s.battlefield[3].tapped);               // Forge spent as generic
        CHECK_FALSE(Pay(s, Cost(1, 0, 0, /*r=*/1)));
    }
    {
        HeurArmSet on(heurarm::PD_LATER_HAND_HOLD, true);
        GameState s = board();
        REQUIRE(Pay(s, Cost(1, 0, 0, 0, /*g=*/1)));
        CHECK_FALSE(s.battlefield[3].tapped);
        CHECK(s.battlefield[1].tapped);   // Tomb paid generic, its spare {C} floats.
        CHECK(Pay(s, Cost(1, 0, 0, /*r=*/1)));
        CHECK_FALSE(SelfHasLost(s));
    }
}

// Overnight s6006 gi47 (2026-11-20 rebaseline): T8 win -> unwon, also at d8 b0. The T8 kill is Ancient Tomb +
// Rolling Earthquake X=2 + Vito's lifelink, and it lands at 1 life, so it needs every land drop from T4 on and the
// minimum-pain T7 lifelink payment. T7 (old line): Brushland, City of Brass, Tarnished Citadel, two Battlefield
// Forges and Ancient Tomb untapped, 14 life, the just-drawn Earthquake in hand, and the turn's plan is Vito's
// {3}{B}{B} lifelink activation alone. The cheapest payment is City + Citadel for {B}{B} and the three painless {C}
// (4 damage), which leaves Ancient Tomb. The later-hand hold read that as "no red left for the Earthquake" and
// re-paid with Ancient Tomb to keep a Forge (6 damage) for an Earthquake nothing this turn casts; the two life
// made the T8 kill lethal, so every land-drop line lost its win and the search stopped playing lands on T4/T5.
TEST_CASE("Prevent Damage: the later-hand Earthquake hold pays no pain for a line that does not cast it (s6006 gi47 T7)")
{
    PainPayArm pay(true);
    auto board = []()
    {
        GameState s = Board();
        s.turn_number = 7;
        s.phase = Phase::PreCombatMain;
        s.players[0].life = 14;
        Put(s, "Brushland");
        Put(s, "City of Brass");
        Put(s, "Dina, Soul Steeper");
        Put(s, "Tarnished Citadel");
        Put(s, "Battlefield Forge");
        Put(s, "Battlefield Forge");
        Put(s, "Ancient Tomb");
        Put(s, "Vito, Thorn of the Dusk Rose");
        for (const char* n : { "Spellshock", "Rolling Earthquake" })
        {
            const CardDefinition* d = CardDatabase::Instance().Lookup(n);
            REQUIRE(d != nullptr);
            s.players[0].hand.push_back(d->card);
        }
        return s;
    };
    const ManaCost lifelink = Cost(3, 0, /*b=*/2);
    {
        HeurArmSet off(heurarm::PD_LATER_HAND_HOLD, false);
        GameState s = board();
        REQUIRE(Pay(s, lifelink));
        CHECK(Me(s) == 10);                 // City + Citadel for {B}{B}, three painless {C}
        CHECK_FALSE(s.battlefield[6].tapped);   // Ancient Tomb left
    }
    {   // No plan traits: nothing says what the line casts, so the hold stands (Tomb pays, a Forge is kept).
        HeurArmSet on(heurarm::PD_LATER_HAND_HOLD, true);
        GameState s = board();
        REQUIRE(Pay(s, lifelink));
        CHECK(Me(s) == 8);
        CHECK(s.battlefield[6].tapped);
    }
    {   // The applying plan is the activation alone: no mana cast, nothing unseen -> no hold.
        HeurArmSet on(heurarm::PD_LATER_HAND_HOLD, true);
        PlanTraits t;
        PlanTraitsScope traits(&t);
        GameState s = board();
        REQUIRE(Pay(s, lifelink));
        CHECK(Me(s) == 10);
        CHECK_FALSE(s.battlefield[6].tapped);
    }
    {   // ...and =0 restores the hold on that castless plan.
        HeurArmSet on(heurarm::PD_LATER_HAND_HOLD, true);
        HeurArmSet castless(heurarm::PD_CASTLESS_LINE_NO_HOLD, false);
        PlanTraits t;
        PlanTraitsScope traits(&t);
        GameState s = board();
        REQUIRE(Pay(s, lifelink));
        CHECK(Me(s) == 8);
        CHECK(s.battlefield[6].tapped);
    }
    {   // A plan that names a mana cast (the T8 shape: Earthquake beside the lifelink) keeps the hold.
        HeurArmSet on(heurarm::PD_LATER_HAND_HOLD, true);
        PlanTraits t;
        t.mana_casts = 1;
        PlanTraitsScope traits(&t);
        GameState s = board();
        REQUIRE(Pay(s, lifelink));
        CHECK(Me(s) == 8);
        CHECK(s.battlefield[6].tapped);
    }
}

TEST_CASE("Prevent Damage holds two visible Earthquake reds across a Dina breakpoint (seed 30064758 T5)")
{
    PainPayArm pay(true);
    PlanTraits t;
    t.mana_casts = 1;   // The Earthquakes are hand cards, not casts in this outer plan.
    PlanTraitsScope traits(&t);
    GameState s = Board();
    s.turn_number = 5;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 10;
    Put(s, "Reflecting Pool");
    Put(s, "Tarnished Citadel");
    Put(s, "Ancient Tomb");
    Put(s, "Battlefield Forge");
    Put(s, "Vito, Thorn of the Dusk Rose");
    Put(s, "Karplusan Forest");
    const CardDefinition* quake = CardDatabase::Instance().Lookup("Rolling Earthquake");
    REQUIRE(quake != nullptr);
    s.players[0].hand.push_back(quake->card);
    s.players[0].hand.push_back(quake->card);
    const dmgev::PayFloor floor = PaymentDamageFloor(s, Cost(0, 0, /*b=*/1, 0, /*g=*/1),
                                                     ManaPool{}, false, 0);
    INFO("floor exact=", floor.exact, " value=", floor.floor);
    REQUIRE(TapForCostShared(s, Cost(0, 0, /*b=*/1, 0, /*g=*/1),
                             /*for_creature=*/true, nullptr, true)); // Dina
    INFO("post Dina taps: pool=", s.battlefield[0].tapped, " citadel=", s.battlefield[1].tapped,
         " tomb=", s.battlefield[2].tapped, " forge=", s.battlefield[3].tapped,
         " karplusan=", s.battlefield[5].tapped, " life=", s.players[0].life);
    REQUIRE(Pay(s, Cost(1, 0, 0, /*r=*/1)));
    CHECK(Pay(s, Cost(1, 0, 0, /*r=*/1)));
    CHECK_FALSE(SelfHasLost(s));
}

TEST_CASE("Prevent Damage line repair: a deeper hold set when every single hold strands (useful, seed 30029561 T6)")
{
    // Citadel, Forge, Brushland, Vito, Citadel, Brushland, Tamanoa, Reflecting Pool; 8 life. Line: Tamanoa
    // {R}{G}{W}, then Beseech the Queen paid {B}{B}{B}. Only the two Citadels and the Pool make {B}, so the
    // Tamanoa must be Forge + Brushland + Brushland (both the Citadel and the Pool held).
    PainPayArm pay(true);
    PlanTraits t;
    t.mana_casts    = 2;
    t.cast_mv_total = 6;
    t.cast_pips[0]  = 1;   // W
    t.cast_pips[2]  = 3;   // B
    t.cast_pips[3]  = 1;   // R
    t.cast_pips[4]  = 1;   // G
    PlanTraitsScope ts(&t);
    auto board = []()
    {
        GameState s = Board();
        s.turn_number = 6;
        s.phase = Phase::PreCombatMain;
        s.players[0].life = 8;
        Put(s, "Tarnished Citadel");
        Put(s, "Battlefield Forge");
        Put(s, "Brushland");
        Put(s, "Vito, Thorn of the Dusk Rose");
        Put(s, "Tarnished Citadel");
        Put(s, "Brushland");
        Put(s, "Tamanoa");
        Put(s, "Reflecting Pool");
        return s;
    };
    EnsureCardsPd();
    const CardDefinition* tam = CardDatabase::Instance().Lookup("Tamanoa");
    REQUIRE(tam != nullptr);
    bool control_strands = false;
    {
        HeurArmSet off(heurarm::PD_LINE_HOLD_SEARCH, false);
        GameState s = board();
        { SpellSubtypePayScope sc(&tam->card); REQUIRE(Pay(s, Cost(0, /*w=*/1, 0, /*r=*/1, /*g=*/1))); }
        control_strands = !Pay(s, Cost(0, 0, /*b=*/3));
    }
    HeurArmSet on(heurarm::PD_LINE_HOLD_SEARCH, true);
    GameState s = board();
    { SpellSubtypePayScope sc(&tam->card); REQUIRE(Pay(s, Cost(0, /*w=*/1, 0, /*r=*/1, /*g=*/1))); }
    CHECK_FALSE(TappedNamed(s, "Reflecting Pool"));
    CHECK(Pay(s, Cost(0, 0, /*b=*/3)));
    CHECK_FALSE(SelfHasLost(s));
    CHECK(control_strands);   // the control arm reproduces the drop (else this test has no power)
}

// ---- USER ruling 2026-11-04: damage is useful only if a Tamanoa is on the battlefield WHEN it is dealt ----
// The payer's mode (SelfDamageUseful -> dmgev::SelfDamageGainEngine) and the deferral's Now chain read the
// LIVE battlefield at the payment; the deferral's After chain is the board at the end-of-main-1 sweep (a
// Tamanoa the line still casts joins it, a sacrificed one leaves it). Both levers ON and OFF must agree.
namespace
{
struct PdLeversArm
{
    HeurArmSet a, b;
    explicit PdLeversArm(bool on) : a(heurarm::PD_USEFUL_LINE_OK, on), b(heurarm::PD_DEFER_LINE, on) {}
};
}   // namespace

TEST_CASE("Prevent Damage: a payment BEFORE the line's Tamanoa resolves is plain damage (USER 2026-11-04)")
{
    PainPayArm pay(true);
    PainDeferArm defer(true);
    EnsureCardsPd();
    const CardDefinition* tam = CardDatabase::Instance().Lookup("Tamanoa");
    REQUIRE(tam != nullptr);
    for (const bool on : {false, true})
    {
        PdLeversArm arm(on);
        GameState s = Board();
        s.turn_number = 5;
        s.phase = Phase::PreCombatMain;
        s.players[0].life = 12;
        s.players[1].life = 15;
        Put(s, "Dina, Soul Steeper");
        Put(s, "City of Brass");
        Put(s, "Brushland");
        Put(s, "Karplusan Forest");
        // The line casts Tamanoa after this payment (one copy in hand, one cast in the plan).
        Card hand_tam = tam->card;
        hand_tam.m_number = 900;
        s.players[0].hand.push_back(hand_tam);
        PlanTraits t;
        t.pd_amp_key[0] = tam; t.pd_amp_def[0] = tam;
        t.pd_amp_key_hand0[0] = 1; t.pd_amp_key_plan_n[0] = 1; t.pd_amp_count = 1;
        PlanTraitsScope ts(&t);
        REQUIRE(Pay(s, Cost(1)));
        // No Tamanoa on the battlefield: the {1} comes off a painless {C} face; no damage, no gain, no drain.
        CHECK(Me(s) == 12);
        CHECK(Opp(s) == 15);
        CHECK_FALSE(TappedNamed(s, "City of Brass"));
        // Tamanoa resolves; the end-of-main-1 sweep's damage IS dealt with it out: gained back, Dina drains.
        s.players[0].hand.clear();
        Put(s, "Tamanoa");
        TapPainSourcesIfUseful(s, 0);
        CHECK(Me(s) >= 12);
        CHECK(Opp(s) < 15);
    }
}

TEST_CASE("Prevent Damage: a payment AFTER Dina sacrifices the last Tamanoa is plain damage (USER 2026-11-04)")
{
    PainPayArm pay(true);
    PainDeferArm defer(true);
    for (const bool on : {false, true})
    {
        PdLeversArm arm(on);
        GameState s = Board();
        s.turn_number = 5;
        s.phase = Phase::PreCombatMain;
        s.players[0].life = 12;
        s.players[1].life = 15;
        Put(s, "Tamanoa");
        const int victim = s.battlefield.back().card.m_number;
        Put(s, "Dina, Soul Steeper");
        Put(s, "City of Brass");
        Put(s, "City of Brass");
        Put(s, "Brushland");
        PlanTraits t;
        t.own_board_hazard = true;     // {sacoutlet: Dina, victim Tamanoa}
        t.pd_victims[0] = victim;
        t.pd_victim_count = 1;
        PlanTraitsScope ts(&t);
        // Dina's {1} while the Tamanoa is still out: the pain is dealt with it on the battlefield, so the
        // useful mode takes it (1 damage, 1 gained, Dina drains 1).
        REQUIRE(Pay(s, Cost(1)));
        CHECK(Me(s) == 12);
        CHECK(Opp(s) == 14);
        for (std::size_t i = 0; i < s.battlefield.size(); ++i)
        {
            if (s.battlefield[i].card.m_number == victim) { s.battlefield.erase(s.battlefield.begin() + static_cast<long>(i)); break; }
        }
        // The next {1} of the line: no Tamanoa now, so the payer is in the harmful mode -- Brushland's {C}
        // if it is still up, else the one City's unavoidable 1 -- and nothing is gained or drained.
        const bool brush_up = !TappedNamed(s, "Brushland");
        REQUIRE(Pay(s, Cost(1)));
        CHECK(Me(s) == (brush_up ? 12 : 11));
        CHECK(Opp(s) == 14);
        // The sweep after the sacrifice taps nothing: no gain engine is out.
        const int me = Me(s);
        TapPainSourcesIfUseful(s, 0);
        CHECK(Me(s) == me);
        CHECK(Opp(s) == 14);
    }
}

// ---- FLOATED PAIN (MTG_PD_FLOAT_FLUSH): mana-clean gate, seed 30026406 T5 ----
// Life 5, Tamanoa + Vito out, {B}{2} paid by Tarnished Citadel:B (3) + Ancient Tomb:CC (2): 5 pain at once is
// lethal before any gain, but the taps can be activated one at a time before the cast (CR 605.3a), each Tamanoa
// trigger resolving in between: Tomb 5 -> 3 -> 5 (Vito drains 2), Citadel 5 -> 2 -> 5 (Vito drains 3).
TEST_CASE("Prevent Damage: floated pain -- a Tamanoa pays each tap back before the next (seed 30026406 T5)")
{
    PainPayArm pay(true);
    auto board = []()
    {
        GameState s = Board();
        s.turn_number = 5;
        s.phase = Phase::PreCombatMain;
        s.players[0].life = 5;
        Put(s, "Tamanoa");
        Put(s, "Vito, Thorn of the Dusk Rose");
        Put(s, "Tarnished Citadel");
        Put(s, "Ancient Tomb");
        return s;
    };
    bool control_dies = false;
    {
        HeurArmSet off(heurarm::PD_FLOAT_FLUSH, false);
        GameState s = board();
        control_dies = !Pay(s, Cost(2, 0, /*b=*/1)) || SelfHasLost(s);
    }
    HeurArmSet on(heurarm::PD_FLOAT_FLUSH, true);
    GameState s = board();
    const int opp0 = Opp(s);
    REQUIRE(Pay(s, Cost(2, 0, /*b=*/1)));
    CHECK_FALSE(SelfHasLost(s));
    CHECK(Me(s) == 5);
    CHECK(Opp(s) == opp0 - 5);
    for (const Permanent& p : s.battlefield) { CHECK(p.mana_tap_mark == 0); }   // flushed
    CHECK(control_dies);   // the control arm reproduces the lethal batch (else this test has no power)

    // A single tap at least our life still kills: at 3 life the Citadel's 3 cannot be floated.
    GameState d = board();
    d.players[0].life = 3;
    const bool paid = Pay(d, Cost(2, 0, /*b=*/1));
    CHECK((!paid || SelfHasLost(d)));
}
