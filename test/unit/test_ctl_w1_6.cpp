// Control decks W1-6 (2026-12-25; docs/design/control-decks-integration-plan-batch5.md, the Braid of Fire resolvers):
// Starstorm, Impulse, Sphinx's Revelation, Comet Storm, Karn's Bastion, Drown in Dreams, Expansion // Explosion, and the
// engine items E48 (a split card's off-stack mana value in the transmute exact-MV filter), E50 (an add-mana cumulative
// upkeep's age counter is a proven-beneficial proliferate kind) and the E19 VERIFY (a kicked {X} spell's stack MV).
// Every TEST_CASE name starts with "W1-6 " so the integrator can run `mtg-test -tc='W1-6*'`.
// WRITTEN AHEAD WITHOUT A COMPILE (write-ahead batch w1-6): the integrator's first build is the first run.
#include <doctest/doctest.h>

#include "mtg_test_seam.h"

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/ModalPlan.h"
#include "core/ModalSpell.h"
#include "core/OpponentDeck.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& W6Def(const std::string& name)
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
const GenericProvider& W6Gen()
{
    static const GenericProvider p;
    return p;
}
Card W6Card(const std::string& name, int number)
{
    Card c = W6Def(name).card;
    c.m_number = number;
    return c;
}
GameState W6Board(int library = 10)
{
    GameState s;
    s.m_provider          = &W6Gen();
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < library; ++k) { s.players[0].library.push_back(W6Card("Island", 900 + k)); }
    return s;
}
int W6Put(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card             = W6Def(name).card;
    p.card.m_number    = number;
    p.controller_index = controller;
    p.owner_index      = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
bool W6Has(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return true; } }
    return false;
}
StackEntry W6Spell(const std::string& name, int number, int x)
{
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = W6Card(name, number);
    e.controller_index = 0;
    e.chosen_x         = x;
    return e;
}
}   // namespace

// ================================================================================================================
// Card data
// ================================================================================================================

TEST_CASE("W1-6 data: the batch-5 cards load with their params; the split card links both ways")
{
    CHECK(W6Def("Starstorm").params.x_damage_all_creatures);
    CHECK(W6Def("Starstorm").card.m_mana_cost.has_x);
    CHECK(W6Def("Impulse").params.cast_dig_count == 4);
    CHECK(W6Def("Impulse").params.cast_dig_mandatory);
    CHECK(W6Def("Sphinx's Revelation").params.draw_x_gain_life_x);
    CHECK(W6Def("Comet Storm").params.multikick_extra_targets);
    CHECK(W6Def("Comet Storm").params.multikicker_cost.has_value());
    CHECK(W6Def("Karn's Bastion").params.tap_proliferate_cost.has_value());
    CHECK(W6Def("Drown in Dreams").params.modal_mill_x_multiplier == 2);
    REQUIRE(W6Def("Drown in Dreams").params.modal_modes.size() == 2u);
    CHECK(W6Def("Drown in Dreams").params.modal_modes[0] == ModalMode::TargetPlayerDrawsX);
    CHECK(W6Def("Drown in Dreams").params.modal_modes[1] == ModalMode::TargetPlayerMillsX);
    CHECK(ModalModeTargeted(ModalMode::TargetPlayerDrawsX));
    CHECK(ModalModeTargeted(ModalMode::TargetPlayerMillsX));

    const CardDefinition& ee = W6Def("Expansion // Explosion");
    CHECK(ee.params.cast_draw_equals_x);
    CHECK(ee.params.split_face_name == "Expansion");
    CHECK(ee.params.split_combined_mana_value == 6);
    const CardDefinition& ex = W6Def("Expansion");
    CHECK(ex.params.split_parent_name == "Expansion // Explosion");
    CHECK(ex.params.copy_target_spell_max_mv == 4);
    // No existing card carries a W1-6 param it did not carry before (the byte-identity audit's premise), and no
    // card sets the P21 payload yet.
    CHECK(W6Def("Varchild's War-Riders").params.cumulative_upkeep_add_mana.empty());
}

// ================================================================================================================
// E48 -- a split card's off-stack mana value in the transmute exact-MV conjunct
// ================================================================================================================

TEST_CASE("W1-6 E48: transmute's exact-MV filter reads a split card's combined mana value (6), not the cast half's")
{
    CardParams pp;
    pp.tutor_exact_mv = 6;
    CHECK(TutorNumericFilterOk(W6Card("Expansion // Explosion", 70), pp));
    pp.tutor_exact_mv = 4;   // {X}{U}{U}{R}{R}: the Explosion half's printed cost (X = 0 off the stack)
    CHECK_FALSE(TutorNumericFilterOk(W6Card("Expansion // Explosion", 70), pp));
    // A non-split card is unchanged: Impulse is MV 2.
    pp.tutor_exact_mv = 2;
    CHECK(TutorNumericFilterOk(W6Card("Impulse", 71), pp));
    pp.tutor_exact_mv = 6;
    CHECK_FALSE(TutorNumericFilterOk(W6Card("Impulse", 71), pp));
}

// ================================================================================================================
// E19 VERIFY -- a kicked {X} spell's mana value on the stack: printed + X, kicks excluded (CR 202.3)
// ================================================================================================================

TEST_CASE("W1-6 E19: a once-kicked Comet Storm's printed MV is the base card's 2; at X = 2 the stack MV is 4")
{
    const CardDefinition& cs = W6Def("Comet Storm");
    const CardDefinition* face = KickedFaceFor(cs, /*kicked=*/true, /*kick_count=*/1);
    REQUIRE(face != nullptr);
    CHECK(face->card.m_mana_cost.ManaValue() == 3);   // the synthesized face sums the kick ({X}{1}{R}{R})
    CHECK(PrintedSpellManaValue(*face) == 2);          // ... but the printed MV ignores it
    CHECK(face->card.m_mana_cost.has_x);
    // FactsOf (OpponentResponses.cpp, file-local) = PrintedSpellManaValue + X * x_pips: 2 + 2 * 1.
    CHECK(PrintedSpellManaValue(*face) + 2 * std::max(1, face->card.m_mana_cost.x_pips) == 4);
}

// ================================================================================================================
// Starstorm -- X to each creature
// ================================================================================================================

TEST_CASE("W1-6 Starstorm: X damage to each creature on both sides; every X 1..max is a candidate")
{
    const CardDefinition& ss = W6Def("Starstorm");
    GameState s = W6Board();
    W6Put(s, "Patron Wizard", 50, 0);           // 2/2, ours
    W6Put(s, "Patron Wizard", 60, 1);           // 2/2, theirs
    W6Put(s, "Varchild's War-Riders", 61, 1);   // 3/4, theirs
    CHECK(W6Gen().XCandidates(s, ss, 3) == std::vector<int>{ 1, 2, 3 });

    GameState a = s;
    StackEntry e = W6Spell("Starstorm", 41, 2);
    EffectHandler::Resolve(a, e, ss);
    CHECK_FALSE(W6Has(a, 50));
    CHECK_FALSE(W6Has(a, 60));
    CHECK(W6Has(a, 61));
    CHECK(a.players[1].life == 20);   // creatures only
    CHECK(a.players[0].life == 20);
}

// ================================================================================================================
// Impulse -- a mandatory take of one of the top four
// ================================================================================================================

TEST_CASE("W1-6 Impulse: looks at four, takes one (mandatory), the rest go to the bottom")
{
    const CardDefinition& im = W6Def("Impulse");
    GameState s = W6Board(10);
    const std::size_t hand0 = s.players[0].hand.size();
    StackEntry e = W6Spell("Impulse", 42, 0);
    EffectHandler::Resolve(s, e, im);
    CHECK(s.players[0].hand.size() == hand0 + 1);
    CHECK(s.players[0].library.size() == 9u);
}

// ================================================================================================================
// Sphinx's Revelation -- gain X, then draw X
// ================================================================================================================

TEST_CASE("W1-6 Sphinx's Revelation: the caster gains X life and draws X (the shared PerformDrawXSpell)")
{
    const CardDefinition& sr = W6Def("Sphinx's Revelation");
    GameState s = W6Board(10);
    const std::size_t hand0 = s.players[0].hand.size();
    PerformDrawXSpell(s, 0, sr, /*target_opponent=*/false, 3);
    CHECK(s.players[0].life == 23);
    CHECK(s.players[0].hand.size() == hand0 + 3);
    // X = 0: nothing.
    GameState z = W6Board(10);
    PerformDrawXSpell(z, 0, sr, false, 0);
    CHECK(z.players[0].life == 20);
    // Stroke of Genius (no life rider) is PerformDrawX exactly.
    GameState g = W6Board(10);
    PerformDrawXSpell(g, 0, W6Def("Stroke of Genius"), false, 2);
    CHECK(g.players[0].life == 20);
    CHECK(g.players[0].hand.size() == 2u);
}

// ================================================================================================================
// Drown in Dreams -- target player draws X / mills twice X
// ================================================================================================================

TEST_CASE("W1-6 Drown in Dreams: draw-X and mill-2X modes at the cast's X, on either player")
{
    const CardDefinition& dd = W6Def("Drown in Dreams");
    // Mode 0 on the caster: draws X.
    {
        GameState s = W6Board(10);
        ModalPlan plan;
        plan.mask   = 1u << 0;
        plan.tgt[0] = 0;
        ResolveModalSpell(s, 0, dd, plan, "Drown in Dreams", 0xFFu, 2);
        CHECK(s.players[0].hand.size() == 2u);
        CHECK(s.players[0].library.size() == 8u);
    }
    // Mode 1 on the caster: mills 2X.
    {
        GameState s = W6Board(10);
        ModalPlan plan;
        plan.mask   = 1u << 1;
        plan.tgt[1] = 0;
        ResolveModalSpell(s, 0, dd, plan, "Drown in Dreams", 0xFFu, 3);
        CHECK(s.players[0].library.size() == 4u);
        CHECK(s.players[0].graveyard.size() == 6u);
    }
    // Mode 1 on the opponent (a dealt library: 53 cards): mills 2X.
    {
        GameState s = W6Board(10);
        opponentdeck::Deal(s, /*needed=*/true, 12345);
        REQUIRE(s.players[1].library.size() == 53u);
        ModalPlan plan;
        plan.mask   = 1u << 1;
        plan.tgt[1] = 1;
        ResolveModalSpell(s, 0, dd, plan, "Drown in Dreams", 0xFFu, 3);
        CHECK(s.players[1].library.size() == 47u);
    }
    // X = 0 does nothing.
    {
        GameState s = W6Board(10);
        ModalPlan plan;
        plan.mask   = 1u << 1;
        plan.tgt[1] = 0;
        ResolveModalSpell(s, 0, dd, plan, "Drown in Dreams", 0xFFu, 0);
        CHECK(s.players[0].library.size() == 10u);
    }
}

TEST_CASE("W1-6 MillXCandidates: the opponent's lethal X (or max); the caster's capped self-mill set")
{
    const CardDefinition& dd = W6Def("Drown in Dreams");
    GameState s = W6Board(10);
    // Undealt opponent library: milling them changes nothing.
    CHECK(W6Gen().MillXCandidates(s, dd, /*target_opponent=*/true, 30).empty());
    opponentdeck::Deal(s, /*needed=*/true, 12345);   // 53 cards
    CHECK(W6Gen().MillXCandidates(s, dd, true, 30) == std::vector<int>{ 27 });   // ceil(53 / 2)
    CHECK(W6Gen().MillXCandidates(s, dd, true, 5) == std::vector<int>{ 5 });     // not affordable: max
    CHECK(W6Gen().MillXCandidates(s, dd, true, 0).empty());
    // The caster: library 10 -> cap = min(8, ceil(10 / 2)) = 5; {cap, half, 1, 2, 3} deduplicated.
    CHECK(W6Gen().MillXCandidates(s, dd, false, 8) == std::vector<int>{ 5, 3, 1, 2 });
    CHECK(W6Gen().MillXCandidates(s, dd, false, 1) == std::vector<int>{ 1 });
}

// ================================================================================================================
// Comet Storm -- the searched multi-target set
// ================================================================================================================

TEST_CASE("W1-6 Comet Storm: pin round trip; X to each pinned target; own and illegal targets refused")
{
    std::vector<int> out;
    CHECK(CometStormEncodePin({ 0, 60, 61 }) == "CS0,60,61");
    REQUIRE(CometStormDecodePin("CS0,60,61", out));
    CHECK(out == std::vector<int>{ 0, 60, 61 });
    REQUIRE(CometStormDecodePin("CS-2", out));
    CHECK(out == std::vector<int>{ -2 });
    CHECK_FALSE(CometStormDecodePin("BT3", out));
    CHECK_FALSE(CometStormDecodePin("CS", out));

    const CardDefinition& cs = W6Def("Comet Storm");
    GameState s = W6Board();
    W6Put(s, "Patron Wizard", 50, 0);           // ours
    W6Put(s, "Patron Wizard", 60, 1);           // theirs, 2/2
    W6Put(s, "Varchild's War-Riders", 61, 1);   // theirs, 3/4

    GameState a = s;
    CHECK(PerformMultiTargetXDamage(a, 0, cs, 3, "CS0,60,61"));
    CHECK(a.players[1].life == 17);
    CHECK_FALSE(W6Has(a, 60));
    CHECK(W6Has(a, 61));   // 3 damage on a 3/4

    // Our own permanent in a pin is refused (never damaged); the other targets still resolve.
    GameState b = s;
    CHECK(PerformMultiTargetXDamage(b, 0, cs, 3, "CS50,60"));
    CHECK(W6Has(b, 50));
    CHECK_FALSE(W6Has(b, 60));

    // Every target gone: the spell does nothing.
    GameState c = s;
    CHECK_FALSE(PerformMultiTargetXDamage(c, 0, cs, 3, "CS77"));
    CHECK(c.players[1].life == 20);
    // A second head is no target outside 2HG.
    GameState d = s;
    CHECK_FALSE(PerformMultiTargetXDamage(d, 0, cs, 3, "CS-2"));
    // Unpinned (a free / copied route): the opponent's face.
    GameState f = s;
    CHECK(PerformMultiTargetXDamage(f, 0, cs, 2, ""));
    CHECK(f.players[1].life == 18);
}

// ================================================================================================================
// Explosion -- X damage plus "target player draws X"
// ================================================================================================================

TEST_CASE("W1-6 Explosion: the draw rider draws X for the caster when the draw target is self")
{
    const CardDefinition& ee = W6Def("Expansion // Explosion");
    GameState s = W6Board(10);
    StackEntry e = W6Spell("Expansion // Explosion", 43, 2);
    e.player_target = 0;
    EffectHandler::Resolve(s, e, ee);
    CHECK(s.players[0].hand.size() == 2u);
    CHECK(s.players[0].library.size() == 8u);
    CHECK(s.players[1].life <= 20);
}

// ================================================================================================================
// Karn's Bastion -- {4},{T}: proliferate (the shared chooser)
// ================================================================================================================

TEST_CASE("W1-6 Karn's Bastion: the shared proliferate chooser at rank 0 is the default subset; the activation fans")
{
    GameState s = W6Board();
    const int own = W6Put(s, "Patron Wizard", 50, 0);
    s.battlefield[static_cast<std::size_t>(own)].counters.Add(Counter::Type::PlusOnePlusOne, 1);
    const std::vector<ProliferateCand> cands = ProliferateCandidates(s);
    REQUIRE(cands.size() == 1u);
    const std::vector<int> chosen = ChooseProliferateSubset(s, 0, "Karn's Bastion", cands, 0);
    CHECK(chosen == ProliferateDefaultSubset(s, 0, cands));
    ApplyProliferate(s, 0, cands, chosen);
    int plus = 0;
    for (const Counter& c : s.battlefield[static_cast<std::size_t>(own)].counters)
    { if (c.type == Counter::Type::PlusOnePlusOne) { plus += c.count; } }
    CHECK(plus == 2);
    CHECK(ProliferateCandLabel(s, cands[0], 0).find("Patron Wizard") != std::string::npos);

    // The activation: Bastion + four other lands untapped -> TapProliferate actions, each a menu rank (chosen_x >= 1).
    GameState r = W6Board();
    const int w = W6Put(r, "Patron Wizard", 50, 0);
    r.battlefield[static_cast<std::size_t>(w)].counters.Add(Counter::Type::PlusOnePlusOne, 1);
    W6Put(r, "Karn's Bastion", 30, 0);
    for (int k = 0; k < 4; ++k) { W6Put(r, "Island", 31 + k, 0); }
    int n = 0;
    for (const Action& a : TurnSolver::CollectActionsForTest(r, /*is_pre_combat=*/true))
    {
        if (a.kind != Action::Kind::ActivatePermAbility || a.ability_mode != Action::AbilityMode::TapProliferate) { continue; }
        ++n;
        CHECK(a.chosen_x >= 1);
    }
    CHECK(n >= 1);
    // No counters anywhere: nothing to proliferate, no activation offered.
    GameState q = W6Board();
    W6Put(q, "Karn's Bastion", 30, 0);
    for (int k = 0; k < 4; ++k) { W6Put(q, "Island", 31 + k, 0); }
    for (const Action& a : TurnSolver::CollectActionsForTest(q, true))
    { CHECK_FALSE((a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::TapProliferate)); }
}

// ================================================================================================================
// E50 -- an add-mana cumulative upkeep's age counter is a proven-beneficial proliferate kind
// ================================================================================================================

TEST_CASE("W1-6 E50: an age counter is beneficial only when its cumulative upkeep ADDS mana (Braid of Fire's payload)")
{
    GameState s = W6Board();
    const int i = W6Put(s, "Varchild's War-Riders", 55, 0);
    s.battlefield[static_cast<std::size_t>(i)].age_counters = 1;
    const ProliferateCand c{ i, -1 };
    // A cost-paying cumulative upkeep (Varchild's gives the opponent a token per age counter): not proven.
    CHECK_FALSE(ProliferateCandBeneficial(s, 0, c));
    // The same permanent with an add-mana payload (no card carries one until P21's Braid of Fire; the definition is
    // patched in place for the test and restored).
    CardDefinition& vd = const_cast<CardDefinition&>(W6Def("Varchild's War-Riders"));
    struct Restore
    {
        CardDefinition& d;
        ~Restore() { d.params.cumulative_upkeep_add_mana.clear(); }
    } restore{ vd };
    vd.params.cumulative_upkeep_add_mana = "R";
    CHECK(ProliferateCandBeneficial(s, 0, c));
    // An opponent's permanent is still refused.
    s.battlefield[static_cast<std::size_t>(i)].controller_index = 1;
    CHECK_FALSE(ProliferateCandBeneficial(s, 0, c));
}

// ================================================================================================================
// Expansion -- the copy RIDER on our own instant / sorcery (Action::copy_rider_n)
// ================================================================================================================

TEST_CASE("W1-6 Expansion rider: face lookup, the MV-4 eligibility, the hybrid bill, the cast")
{
    const CardDefinition& ee = W6Def("Expansion // Explosion");
    const CardDefinition* face = CopyRiderFaceDef(ee);
    REQUIRE(face != nullptr);
    CHECK(face->card.m_name.str() == "Expansion");
    CHECK(CopyRiderFaceDef(W6Def("Impulse")) == nullptr);
    // Eligibility: instant / sorcery, stack MV (printed + X) <= 4.
    CHECK(CopyRiderTargetEligible(*face, W6Def("Impulse"), 0));
    CHECK(CopyRiderTargetEligible(*face, W6Def("Sphinx's Revelation"), 1));        // 3 + 1
    CHECK_FALSE(CopyRiderTargetEligible(*face, W6Def("Sphinx's Revelation"), 2));  // 3 + 2
    CHECK_FALSE(CopyRiderTargetEligible(*face, W6Def("Patron Wizard"), 0));        // a creature spell
    // The bill: {U/R}{U/R} per copier, hybrid metadata kept.
    ManaCost bill = W6Def("Impulse").card.m_mana_cost;
    AddCopyRiderCost(bill, *face, 1);
    CHECK(bill.ManaValue() == 4);
    CHECK(static_cast<int>(bill.hybrid_count) == 2);

    // The hand: Impulse + one Expansion // Explosion; CopyRiderNameInHand finds the copier, the cast card excluded.
    GameState s = W6Board(10);
    s.players[0].hand.push_back(W6Card("Impulse", 81));
    s.players[0].hand.push_back(W6Card("Expansion // Explosion", 82));
    int held = 0;
    CHECK(CopyRiderNameInHand(s, 0, 81, &held) == "Expansion // Explosion");
    CHECK(held == 1);
    CHECK(CopyRiderNameInHand(s, 0, 82, &held).empty());
    CHECK(CopyRiderCount(s, 0, W6Def("Impulse"), 0, /*pin=*/3, 81) == 1);   // capped by the copiers held
    CHECK(CopyRiderCount(s, 0, W6Def("Impulse"), 0, 0, 81) == 0);
    // CastCopyRiders: the copier leaves the hand, is counted as a cast, and lands in the graveyard.
    GameState c = s;
    const int spells0 = c.spells_cast_this_turn;
    CHECK(CastCopyRiders(c, 0, 1, 81, "Impulse") == 1);
    CHECK(c.spells_cast_this_turn == spells0 + 1);
    CHECK(c.players[0].hand.size() == 1u);
    REQUIRE(c.players[0].graveyard.size() == 1u);
    CHECK(c.players[0].graveyard[0].m_number == 82);
}

TEST_CASE("W1-6 Expansion rider: the cast fans copy_rider_n beside the plain cast; the plan resolves the copy")
{
    GameState r = W6Board(10);
    for (int k = 0; k < 3; ++k) { W6Put(r, "Island", 21 + k, 0); }
    for (int k = 0; k < 3; ++k) { W6Put(r, "Mountain", 31 + k, 0); }
    r.players[0].hand.push_back(W6Card("Impulse", 81));
    r.players[0].hand.push_back(W6Card("Expansion // Explosion", 82));
    std::set<int> riders;
    for (const Action& a : TurnSolver::CollectActionsForTest(r, /*is_pre_combat=*/true))
    {
        if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Impulse") { continue; }
        riders.insert(a.copy_rider_n);
        if (a.copy_rider_n == 1) { CHECK(a.cost.ManaValue() == 4); }
    }
    CHECK(riders == std::set<int>{ 0, 1 });
    // The copier is never itself a rider's target.
    for (const Action& a : TurnSolver::CollectActionsForTest(r, true))
    { if (a.card_name.str() == "Expansion // Explosion") { CHECK(a.copy_rider_n == 0); } }

    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(r, /*is_pre_combat=*/true))
    {
        if (p.actions.size() != 1 || p.actions[0].card_name.str() != "Impulse" || p.actions[0].copy_rider_n != 1) { continue; }
        found = true;
        GameState ro = r;
        TurnSolver::ApplyPlan(ro, p, /*is_pre_combat=*/true);
        CHECK(ro.spells_cast_this_turn == 2);              // Impulse + Expansion (the copy is not cast)
        CHECK(ro.players[0].library.size() == 8u);         // two looks of four, one card taken each
        CHECK(ro.players[0].hand.size() == 2u);            // Impulse and Expansion gone; two cards taken
        int ee_in_gy = 0;
        for (const Card& g : ro.players[0].graveyard) { if (g.m_number == 82) { ++ee_in_gy; } }
        CHECK(ee_in_gy == 1);
        break;
    }
    CHECK(found);
}
