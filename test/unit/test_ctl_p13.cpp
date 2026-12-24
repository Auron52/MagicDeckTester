// Control-deck package P13 (logs/control-decks): imprint and the cost-reducer unification.
//   * ONE spell-cost-reducer predicate family (CardDatabase.h: ReducesSpellBy*, IsGenericSpellCostReducer,
//     IsSpellCostReducer, GenericSpellReductionCeiling) -- the ~30 open-coded sites converted byte-identically;
//   * the shared per-permanent HAND imprint (Permanent::lens_imprinted_land, the Extraplanar Lens slot): Semblance
//     Anvil (any nonland card) and Isochron Scepter (an instant of mana value 2 or less), a SEARCHED cast variant per
//     distinct legal name plus the decline;
//   * Semblance Anvil's discount (clause (4) of the one walk) and its same-turn credit;
//   * Isochron Scepter's copy-cast activation (PermAbilityMode::ImprintCopyCast, StackEntry::cast_copy), in both
//     apply worlds;
//   * E10: PushFreeCast honours a searched free-cast burn target.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{

void LoadP13()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefP13(const std::string& name)
{
    LoadP13();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardP13(const std::string& name, int number)
{
    Card c = DefP13(name).card;
    c.m_number = number;
    return c;
}

Permanent& PutP13(GameState& s, const std::string& name, int number, int ctrl = 0, bool tapped = false)
{
    Permanent p;
    p.card = CardP13(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

Permanent* BfP13(GameState& s, int number)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

int IndexP13(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

bool InZone(const std::vector<Card>& zone, int number)
{
    return std::any_of(zone.begin(), zone.end(), [number](const Card& c) { return c.m_number == number; });
}

bool NameInZone(const std::vector<Card>& zone, const std::string& name)
{
    return std::any_of(zone.begin(), zone.end(), [&name](const Card& c) { return c.m_name.str() == name; });
}

// GameEngine::ResolveStack's shape (top first), for the executor world and the direct PushFreeCast checks.
void ResolveAllP13(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

GameState BaseP13()
{
    LoadP13();
    GameState s;
    s.turn_number = 4;
    s.active_player_index = 0;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;   // no land drop: every plan below is casts / activations only
    return s;
}

GameState RunExecutorP13(const GameState& s, const TurnSolver::Plan& plan)
{
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    GameState exec = s;
    eng.TakeTurn(exec, true, ResolveAllP13);
    return exec;
}

TurnSolver::Plan PlanOf(const Action& a)
{
    TurnSolver::Plan p;
    p.actions.push_back(a);
    p.land_decided = true;
    return p;
}

// The CastFromHand variants of `name` in the enumerated menu.
std::vector<Action> CastsOf(const std::vector<Action>& acts, const std::string& name)
{
    std::vector<Action> out;
    for (const Action& a : acts)
    { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name) { out.push_back(a); } }
    return out;
}

std::vector<Action> ScepterActivations(const std::vector<Action>& acts)
{
    std::vector<Action> out;
    for (const Action& a : acts)
    {
        if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::ImprintCopyCast)
        { out.push_back(a); }
    }
    return out;
}

// The activation variant aimed at the opponent's face (or the unpinned one, off the searched-target route).
const Action* FaceVariant(const std::vector<Action>& acts)
{
    for (const Action& a : acts)
    {
        if (a.scry_pin >= 0) { continue; }
        FixedBurnPin pin;
        if (a.tutor_target.empty() || (DecodeFixedBurnPin(a.tutor_target.str(), pin) && pin.first == 0)) { return &a; }
    }
    return nullptr;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------
// Commit 1: the predicate family is the old open-coded predicates, exactly, for every existing reducer.
// ---------------------------------------------------------------------------------------------------------------
TEST_CASE("P13 predicate family: every existing reducer classifies as the old open-coded predicates did")
{
    const char* names[] = { "Ruby Medallion", "Sapphire Medallion", "Goblin Warchief", "Krosan Warchief",
                            "Stinkdrinker Daredevil", "Dragonspeaker Shaman", "Stonybrook Banneret",
                            "Undead Warchief", "Urza's Incubator", "Herald's Horn", "Ragemonger",
                            "Lightning Bolt", "Mind Stone", "Goblin Guide" };
    for (const char* n : names)
    {
        const CardParams& p = DefP13(n).params;
        INFO("card: ", n);
        // The pre-P13 spellings (the converted sites' old text).
        const bool old_color    = !p.reduces_spell_color.empty();
        const bool old_subtype  = !p.reduces_spell_subtype.empty();
        const bool old_generic  = old_color || old_subtype || p.chooses_creature_type;
        const bool old_pips     = !p.reduces_subtype_colored_subtype.empty() && p.reduces_subtype_colored_cost.has_value();
        const int  old_ceiling  = (old_color ? 1 : 0)
                                + ((old_subtype || p.chooses_creature_type) ? std::max(1, p.reduces_spell_subtype_amount) : 0);
        CHECK(ReducesSpellByColor(p) == old_color);
        CHECK(ReducesSpellByPrintedSubtype(p) == old_subtype);
        CHECK(ReducesSpellBySubtype(p) == (old_subtype || p.chooses_creature_type));
        CHECK(ReducesSpellColoredPips(p) == old_pips);
        CHECK_FALSE(ReducesSpellByImprint(p));   // no pre-P13 card carries the new clause
        CHECK(IsGenericSpellCostReducer(p) == old_generic);
        CHECK(IsSpellCostReducer(p) == (old_generic || old_pips));
        CHECK(GenericSpellReductionCeiling(p) == old_ceiling);
    }
    // Semblance Anvil joins the GENERIC class through clause (4) only.
    const CardParams& anvil = DefP13("Semblance Anvil").params;
    CHECK(ReducesSpellByImprint(anvil));
    CHECK_FALSE(ReducesSpellByColor(anvil));
    CHECK_FALSE(ReducesSpellBySubtype(anvil));
    CHECK(IsGenericSpellCostReducer(anvil));
    CHECK(IsSpellCostReducer(anvil));
    CHECK(GenericSpellReductionCeiling(anvil) == 2);
}

// ---------------------------------------------------------------------------------------------------------------
// Semblance Anvil: the discount (clause (4) of EffectiveSpellCostImpl).
// ---------------------------------------------------------------------------------------------------------------
TEST_CASE("P13 Semblance Anvil: spells sharing a card type with the imprint cost {2} less, floored, never coloured pips")
{
    GameState s = BaseP13();
    Permanent& anvil = PutP13(s, "Semblance Anvil", 10);
    // Nothing imprinted (declined): no discount at all.
    CHECK(EffectiveSpellCost(DefP13("Magma Jet"), s).generic == 1);

    anvil.lens_imprinted_land = DefP13("Lightning Bolt").card.m_name;   // an INSTANT imprinted
    {
        const ManaCost jet = EffectiveSpellCost(DefP13("Magma Jet"), s);   // {1}{R}, an instant
        CHECK(jet.generic == 0);                                            // {2} off one generic: floored at 0
        CHECK(jet.red == 1);                                                // the coloured pip is never reduced
        const ManaCost cs = EffectiveSpellCost(DefP13("Counterspell"), s);  // {U}{U}: no generic to take
        CHECK(cs.generic == 0);
        CHECK(cs.blue == 2);
        // Not an instant: no shared type.
        CHECK(EffectiveSpellCost(DefP13("Mind Stone"), s).generic == 2);
        CHECK(EffectiveSpellCost(DefP13("Ponder"), s).blue == 1);
    }
    BfP13(s, 10)->lens_imprinted_land = DefP13("Goblin Guide").card.m_name;   // a CREATURE imprinted
    {
        const ManaCost wc = EffectiveSpellCost(DefP13("Goblin Warchief"), s);    // {1}{R}{R} creature
        CHECK(wc.generic == 0);
        CHECK(wc.red == 2);
        CHECK(EffectiveSpellCost(DefP13("Magma Jet"), s).generic == 1);          // an instant no longer shares
        CHECK(EffectiveSpellCost(DefP13("Isochron Scepter"), s).generic == 2);   // an artifact does not share
    }
    // An OPPONENT's Anvil discounts only its controller's spells (the caster-aware walk, WP-C1).
    BfP13(s, 10)->controller_index = 1;
    BfP13(s, 10)->owner_index = 1;
    CHECK(EffectiveSpellCost(DefP13("Goblin Warchief"), s).generic == 1);
    CHECK(EffectiveSpellCostFor(DefP13("Goblin Warchief"), s, 1).generic == 0);
}

TEST_CASE("P13 Semblance Anvil stacks with a colour reducer under one floor")
{
    GameState s = BaseP13();
    PutP13(s, "Ruby Medallion", 11);
    Permanent& anvil = PutP13(s, "Semblance Anvil", 10);
    anvil.lens_imprinted_land = DefP13("Goblin Guide").card.m_name;
    PutP13(s, "Mountain", 20);
    // Stinkdrinker Daredevil {2}{R}, a red creature: Medallion 1 + Anvil 2 = all three generic... of which two exist.
    const ManaCost dd = EffectiveSpellCost(DefP13("Stinkdrinker Daredevil"), s);
    CHECK(dd.generic == 0);
    CHECK(dd.red == 1);
}

// ---------------------------------------------------------------------------------------------------------------
// The hand imprint: searched cast variants.
// ---------------------------------------------------------------------------------------------------------------
TEST_CASE("P13 Isochron Scepter: one imprint variant per distinct instant of mana value <= 2, plus the decline")
{
    GameState s = BaseP13();
    PutP13(s, "Mountain", 20);
    PutP13(s, "Mountain", 21);
    s.players[0].hand.push_back(CardP13("Isochron Scepter", 1));
    s.players[0].hand.push_back(CardP13("Lightning Bolt", 2));
    s.players[0].hand.push_back(CardP13("Lightning Bolt", 3));       // a second copy: no second variant
    s.players[0].hand.push_back(CardP13("Counterspell", 4));
    s.players[0].hand.push_back(CardP13("Ponder", 5));                // a sorcery: not imprintable
    s.players[0].hand.push_back(CardP13("Stroke of Genius", 6));      // an instant of mana value 3 (X = 0 in hand)
    s.players[0].hand.push_back(CardP13("Seething Song", 7));         // an instant of mana value 3
    const std::vector<Action> casts = CastsOf(TurnSolver::CollectActionsForTest(s, true), "Isochron Scepter");
    std::vector<int> xs;
    for (const Action& a : casts) { xs.push_back(a.chosen_x); }
    std::sort(xs.begin(), xs.end());
    xs.erase(std::unique(xs.begin(), xs.end()), xs.end());
    INFO("variants: ", casts.size());
    REQUIRE(xs.size() == 3);
    CHECK(xs[0] == 0);                         // the decline is always offered
    CHECK((xs[1] == 2 || xs[1] == 3));         // ONE Lightning Bolt (either copy)
    CHECK(xs[2] == 4);                         // Counterspell
}

TEST_CASE("P13 Semblance Anvil: one imprint variant per distinct NONLAND name, plus the decline")
{
    GameState s = BaseP13();
    for (int i = 0; i < 3; ++i) { PutP13(s, "Mountain", 20 + i); }
    s.players[0].hand.push_back(CardP13("Semblance Anvil", 1));
    s.players[0].hand.push_back(CardP13("Goblin Guide", 2));
    s.players[0].hand.push_back(CardP13("Lightning Bolt", 3));
    s.players[0].hand.push_back(CardP13("Mountain", 4));              // a land: never imprinted
    const std::vector<Action> casts = CastsOf(TurnSolver::CollectActionsForTest(s, true), "Semblance Anvil");
    std::vector<int> xs;
    for (const Action& a : casts) { xs.push_back(a.chosen_x); }
    std::sort(xs.begin(), xs.end());
    xs.erase(std::unique(xs.begin(), xs.end()), xs.end());
    REQUIRE(xs.size() == 3);
    CHECK(xs[0] == 0);
    CHECK(xs[1] == 2);
    CHECK(xs[2] == 3);
}

TEST_CASE("P13 imprint resolution: exactly the pinned card is exiled and stamped; a stale or illegal pin declines")
{
    auto board = []
    {
        GameState s = BaseP13();
        s.players[0].hand.push_back(CardP13("Lightning Bolt", 2));
        s.players[0].hand.push_back(CardP13("Ponder", 5));
        PutP13(s, "Isochron Scepter", 1);
        return s;
    };
    {
        GameState s = board();
        FireOwnEtbTriggers(s, 0, IndexP13(s, 1), std::string(), 2);
        CHECK(BfP13(s, 1)->lens_imprinted_land.str() == "Lightning Bolt");
        CHECK(InZone(s.exile, 2));
        CHECK_FALSE(InZone(s.players[0].hand, 2));
        CHECK(InZone(s.players[0].hand, 5));
    }
    {
        GameState s = board();
        FireOwnEtbTriggers(s, 0, IndexP13(s, 1), std::string(), 0);   // the decline
        CHECK(BfP13(s, 1)->lens_imprinted_land.empty());
        CHECK(s.players[0].hand.size() == 2);
        CHECK(s.exile.empty());
    }
    {
        GameState s = board();
        FireOwnEtbTriggers(s, 0, IndexP13(s, 1), std::string(), 99);  // the pinned card left the hand: decline
        CHECK(BfP13(s, 1)->lens_imprinted_land.empty());
        CHECK(s.players[0].hand.size() == 2);
    }
    {
        GameState s = board();
        FireOwnEtbTriggers(s, 0, IndexP13(s, 1), std::string(), 5);   // a sorcery pin is illegal: decline
        CHECK(BfP13(s, 1)->lens_imprinted_land.empty());
        CHECK(InZone(s.players[0].hand, 5));
    }
}

TEST_CASE("P13 imprint cast: the rollout and the executor realise the same imprint")
{
    GameState s = BaseP13();
    PutP13(s, "Mountain", 20);
    PutP13(s, "Mountain", 21);
    s.players[0].hand.push_back(CardP13("Isochron Scepter", 1));
    s.players[0].hand.push_back(CardP13("Lightning Bolt", 2));
    const std::vector<Action> casts = CastsOf(TurnSolver::CollectActionsForTest(s, true), "Isochron Scepter");
    const Action* pick = nullptr;
    for (const Action& a : casts) { if (a.chosen_x == 2) { pick = &a; } }
    REQUIRE(pick != nullptr);
    const TurnSolver::Plan plan = PlanOf(*pick);
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, plan, true);
    const GameState exec = RunExecutorP13(s, plan);
    const GameState* worlds[] = { &roll, &exec };
    for (const GameState* g : worlds)
    {
        INFO("world: ", g == &roll ? "rollout" : "executor");
        const Permanent* sc = nullptr;
        for (const Permanent& p : g->battlefield) { if (p.card.m_number == 1) { sc = &p; } }
        REQUIRE(sc != nullptr);
        CHECK(sc->lens_imprinted_land.str() == "Lightning Bolt");
        CHECK(InZone(g->exile, 2));
        CHECK_FALSE(InZone(g->players[0].hand, 2));
    }
}

TEST_CASE("P13 Semblance Anvil same-turn credit: Anvil imprinting a creature, then a creature it discounts, on five lands")
{
    // Anvil {3} + Goblin Warchief {1}{R}{R} is six mana undiscounted; with Goblin Guide imprinted the Warchief costs
    // {R}{R}, so five Mountains cast both -- a line the plan enumerator must see (SameTurnReducerCounts::type_red).
    GameState s = BaseP13();
    for (int i = 0; i < 5; ++i) { PutP13(s, "Mountain", 20 + i); }
    s.players[0].hand.push_back(CardP13("Semblance Anvil", 1));
    s.players[0].hand.push_back(CardP13("Goblin Guide", 2));
    s.players[0].hand.push_back(CardP13("Goblin Warchief", 3));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    bool found = false, realised = false;
    std::string diag;
    for (const TurnSolver::Plan& p : plans)
    {
        bool anvil_guide = false, warchief = false;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            if (a.card_name.str() == "Semblance Anvil" && a.chosen_x == 2) { anvil_guide = true; }
            if (a.card_name.str() == "Goblin Warchief") { warchief = true; }
        }
        if (!anvil_guide || !warchief) { continue; }
        found = true;
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        if (BfP13(roll, 1) != nullptr && BfP13(roll, 3) != nullptr) { realised = true; break; }
        // On failure: what the plan held, in plan order, and what the rollout left behind.
        diag += "| plan:";
        for (const Action& a : p.actions) { diag += " " + a.card_name.str() + "/x" + std::to_string(a.chosen_x); }
        diag += " searched_order=" + std::to_string(p.searched_order ? 1 : 0) + " bf:";
        for (const Permanent& bp : roll.battlefield)
        { diag += " " + bp.card.m_name.str() + (bp.tapped ? "(T)" : "") + (bp.lens_imprinted_land.empty() ? "" : "[" + bp.lens_imprinted_land.str() + "]"); }
        diag += " hand:";
        for (const Card& c : roll.players[0].hand) { diag += " " + c.m_name.str(); }
    }
    INFO("unrealised plans ", diag);
    CHECK(found);
    CHECK(realised);
}

// ---------------------------------------------------------------------------------------------------------------
// Isochron Scepter: the copy-cast activation.
// ---------------------------------------------------------------------------------------------------------------
TEST_CASE("P13 Isochron Scepter activation: a {T} mode, offered only for a supported imprint")
{
    CHECK(PermAbilityTaps(PermAbilityMode::ImprintCopyCast));
    CHECK(ImprintCopyCastSupported(DefP13("Lightning Bolt")));
    CHECK(ImprintCopyCastSupported(DefP13("Magma Jet")));
    // P12: every instant / sorcery is supported (the generic route); a counterspell is still never OFFERED on our
    // own turn (CastableOnItsOwn -- see the Counterspell imprint below).
    CHECK(ImprintCopyCastSupported(DefP13("Counterspell")));
    CHECK(ImprintCopyCastSupported(DefP13("Brainstorm")));
    CHECK_FALSE(ImprintCopyCastBurnRoute(DefP13("Brainstorm")));

    GameState s = BaseP13();
    PutP13(s, "Mountain", 20);
    PutP13(s, "Mountain", 21);
    Permanent& sc = PutP13(s, "Isochron Scepter", 1);
    // Nothing imprinted: no activation.
    CHECK(ScepterActivations(TurnSolver::CollectActionsForTest(s, true)).empty());
    sc.lens_imprinted_land = DefP13("Counterspell").card.m_name;
    CHECK(ScepterActivations(TurnSolver::CollectActionsForTest(s, true)).empty());   // no cast of its own (P12)
    BfP13(s, 1)->lens_imprinted_land = DefP13("Lightning Bolt").card.m_name;
    CHECK_FALSE(ScepterActivations(TurnSolver::CollectActionsForTest(s, true)).empty());
    BfP13(s, 1)->tapped = true;
    CHECK(ScepterActivations(TurnSolver::CollectActionsForTest(s, true)).empty());   // {T} already spent
    BfP13(s, 1)->tapped = false;
    BfP13(s, 20)->tapped = true;
    CHECK(ScepterActivations(TurnSolver::CollectActionsForTest(s, true)).empty());   // {2} unaffordable
    BfP13(s, 20)->tapped = false;
    s.casts_remaining_this_turn = 0;
    CHECK(ScepterActivations(TurnSolver::CollectActionsForTest(s, true)).empty());   // no cast left (Irencrag)
}

TEST_CASE("P13 Isochron Scepter activation: the copy of Lightning Bolt is cast free, deals 3, and leaves no card")
{
    GameState s = BaseP13();
    PutP13(s, "Mountain", 20);
    PutP13(s, "Mountain", 21);
    PutP13(s, "Isochron Scepter", 1).lens_imprinted_land = DefP13("Lightning Bolt").card.m_name;
    const std::vector<Action> acts = ScepterActivations(TurnSolver::CollectActionsForTest(s, true));
    const Action* face = FaceVariant(acts);
    REQUIRE(face != nullptr);
    const TurnSolver::Plan plan = PlanOf(*face);
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, plan, true);
    const GameState exec = RunExecutorP13(s, plan);
    const GameState* worlds[] = { &roll, &exec };
    for (const GameState* g : worlds)
    {
        INFO("world: ", g == &roll ? "rollout" : "executor");
        CHECK(g->players[1].life == 17);
        CHECK(g->spells_cast_this_turn == 1);                        // the copy was CAST
        CHECK_FALSE(NameInZone(g->players[0].graveyard, "Lightning Bolt"));   // ...and ceased to exist
        CHECK_FALSE(NameInZone(g->players[0].hand, "Lightning Bolt"));
        CHECK_FALSE(NameInZone(g->exile, "Lightning Bolt"));
        CHECK(g->stack.empty());
        const Permanent* sc = nullptr;
        for (const Permanent& p : g->battlefield) { if (p.card.m_number == 1) { sc = &p; } }
        REQUIRE(sc != nullptr);
        CHECK(sc->tapped);
        CHECK(sc->lens_imprinted_land.str() == "Lightning Bolt");    // the imprint stays for next turn
    }
    CHECK(roll.next_token_number == exec.next_token_number);         // one minted copy number in each world
}

TEST_CASE("P13 Isochron Scepter activation: a creature target is a searched variant on the searched-target route")
{
    GameState s = BaseP13();
    PutP13(s, "Mountain", 20);
    PutP13(s, "Mountain", 21);
    PutP13(s, "Goblin Guide", 30, /*ctrl=*/1);
    PutP13(s, "Isochron Scepter", 1).lens_imprinted_land = DefP13("Lightning Bolt").card.m_name;
    const std::vector<Action> acts = ScepterActivations(TurnSolver::CollectActionsForTest(s, true));
    REQUIRE_FALSE(acts.empty());
    if (!FixedBurnSearchEnabled(s))
    {
        CHECK(acts.size() == 1);   // off the route: ONE unpinned variant, the hand cast's provider default
        CHECK(acts.front().tutor_target.empty());
        return;
    }
    const Action* at_guide = nullptr;
    for (const Action& a : acts)
    {
        FixedBurnPin pin;
        if (a.scry_pin < 0 && DecodeFixedBurnPin(a.tutor_target.str(), pin) && pin.first == 30) { at_guide = &a; }
    }
    REQUIRE(at_guide != nullptr);
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, PlanOf(*at_guide), true);
    CHECK(BfP13(roll, 30) == nullptr);   // the Guide died
    CHECK(roll.players[1].life == 20);
}

// ---------------------------------------------------------------------------------------------------------------
// E10 + StackEntry::cast_copy (EffectHandler::PushFreeCast).
// ---------------------------------------------------------------------------------------------------------------
TEST_CASE("P13 E10: PushFreeCast honours a searched burn target; unpinned it takes the front, as before")
{
    GameState s = BaseP13();
    PutP13(s, "Goblin Guide", 30, /*ctrl=*/1);
    {
        GameState g = s;
        FixedBurnPin pin;
        pin.first = 30;
        REQUIRE(EffectHandler::PushFreeCast(g, CardP13("Lightning Bolt", 2), 0, true, 0, EncodeFixedBurnPin(pin)));
        REQUIRE(g.stack.size() == 1);
        FixedBurnPin got;
        REQUIRE(DecodeFixedBurnPin(g.stack.back().tutor_target, got));
        CHECK(got.first == 30);
        ResolveAllP13(g);
        CHECK(BfP13(g, 30) == nullptr);
        CHECK(g.players[1].life == 20);
    }
    {
        GameState g = s;
        REQUIRE(EffectHandler::PushFreeCast(g, CardP13("Lightning Bolt", 2), 0));
        REQUIRE(g.stack.size() == 1);
        FixedBurnPin got;
        CHECK(DecodeFixedBurnPin(g.stack.back().tutor_target, got));   // a target was still chosen
    }
}

TEST_CASE("P13 StackEntry::cast_copy: a cast copy counts as a cast and ceases to exist on resolution")
{
    for (const bool copy : { false, true })
    {
        INFO("cast_copy: ", copy);
        GameState g = BaseP13();
        REQUIRE(EffectHandler::PushFreeCast(g, CardP13("Lightning Bolt", 2), 0, true, 0, std::string(), ModalPlan{}, false, -1, copy));
        CHECK(g.spells_cast_this_turn == 1);
        CHECK(g.stack.back().cast_copy == copy);
        ResolveAllP13(g);
        CHECK(g.players[1].life == 17);
        CHECK(InZone(g.players[0].graveyard, 2) == !copy);
    }
    // Returned to hand by a spell-bounce: a copy goes nowhere.
    GameState g = BaseP13();
    REQUIRE(EffectHandler::PushFreeCast(g, CardP13("Lightning Bolt", 2), 0, true, 0, std::string(), ModalPlan{}, false, -1, true));
    BounceTargetSpellAt(g, static_cast<int>(g.stack.size()) - 1);
    CHECK(g.stack.empty());
    CHECK_FALSE(InZone(g.players[0].hand, 2));
}
