// Control-deck package W1-9 (logs/control-decks, Reduce Cost Instants): the RCI tutors, reducers and the loop.
//   * S-FLASH: CardMatchesTypeName's "Flash" keyword pseudo-name (Mystical Teachings, Waterlogged Teachings), and the
//     flashback tutor's searched pick (GyCastTutorIndexFans);
//   * Curtains' Call: S-DESTROY-N (an exact two-target typed destroy) and UNDAUNTED; E54 (the own filler target);
//   * Whir of Invention: E40 (the X put-tutor reads tutor_types), IMPROVISE, E39 (the put Anvil's imprint axis), E41;
//   * Sprout Swarm: the generic noncreature convoke cast and the S-LOOP driver.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace
{

void LoadW19()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefW19(const std::string& name)
{
    LoadW19();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardW19(const std::string& name, int number)
{
    Card c = DefW19(name).card;
    c.m_number = number;
    return c;
}

Permanent& PutW19(GameState& s, const std::string& name, int number, int ctrl = 0, bool tapped = false)
{
    Permanent p;
    p.card = CardW19(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

Permanent* BfW19(GameState& s, int number)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

template <class Zone>
bool InZoneW19(const Zone& zone, int number)
{
    return std::any_of(zone.begin(), zone.end(), [number](const Card& c) { return c.m_number == number; });
}

template <class Zone>
bool NameInZoneW19(const Zone& zone, const std::string& name)
{
    return std::any_of(zone.begin(), zone.end(), [&name](const Card& c) { return c.m_name.str() == name; });
}

int CountNamedW19(const GameState& s, const std::string& name, int ctrl)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == ctrl && p.card.m_name.str() == name) { ++n; } }
    return n;
}

void ResolveAllW19(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

GameState BaseW19()
{
    LoadW19();
    GameState s;
    s.turn_number = 4;
    s.active_player_index = 0;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;   // no land drop: every plan below is casts / activations only
    return s;
}

GameState RunExecutorW19(const GameState& s, const TurnSolver::Plan& plan)
{
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    GameState exec = s;
    eng.TakeTurn(exec, true, ResolveAllW19);
    return exec;
}

TurnSolver::Plan PlanOfW19(const Action& a)
{
    TurnSolver::Plan p;
    p.actions.push_back(a);
    p.land_decided = true;
    return p;
}

std::vector<Action> CastsOfW19(const std::vector<Action>& acts, const std::string& name,
                               Action::Kind kind = Action::Kind::CastFromHand)
{
    std::vector<Action> out;
    for (const Action& a : acts)
    { if (a.kind == kind && a.card_name.str() == name) { out.push_back(a); } }
    return out;
}

// Both apply worlds for one plan (the P1a shape): the rollout's ApplyPlan and the executor's TakeTurn.
struct W19Worlds
{
    AIEngine   eng{ MulliganProfile::DefaultProfile(), 3, 20 };
    GameEngine ge{ eng };
    GameState  roll;
    GameState  exec;
    void Run(const GameState& s, const TurnSolver::Plan& plan)
    {
        roll = s;
        TurnSolver::ApplyPlan(roll, plan, true);
        MtgTestSeam::CommitPhasePlan(eng, plan, true);
        exec = s;
        eng.TakeTurn(exec, true, [this](GameState& st) { MtgTestSeam::GeResolveStack(ge, st); });
    }
    void Check(const std::function<void(const GameState&)>& f) const
    {
        for (const GameState* g : { &roll, &exec })
        {
            INFO("world: " << std::string(g == &roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
            f(*g);
        }
    }
};

// The single-cast plans of `name` and their tutor_target pins.
std::set<std::string> PinsOfW19(const std::vector<TurnSolver::Plan>& plans, const std::string& name)
{
    std::set<std::string> out;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1 || p.actions.front().kind != Action::Kind::CastFromHand
            || p.actions.front().card_name.str() != name) { continue; }
        out.insert(p.actions.front().tutor_target.str());
    }
    return out;
}

std::optional<TurnSolver::Plan> PlanWithPinW19(const std::vector<TurnSolver::Plan>& plans, const std::string& name,
                                               const std::string& pin)
{
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1 || p.actions.front().card_name.str() != name
            || p.actions.front().tutor_target.str() != pin) { continue; }
        return p;
    }
    return std::nullopt;
}

struct ScopedHeadsW19
{
    int saved;
    explicit ScopedHeadsW19(int n) : saved(gamesetup::t_setup.opponent_heads) { gamesetup::t_setup.opponent_heads = n; }
    ~ScopedHeadsW19() { gamesetup::t_setup.opponent_heads = saved; }
};

}  // namespace

// ================================================================================================================
// S-FLASH: Mystical Teachings / Waterlogged Teachings
// ================================================================================================================

TEST_CASE("W1-9 S-FLASH: 'Flash' is the keyword pseudo-name; the Teachings filter is 'an instant or a card with flash'")
{
    const Card& snap = DefW19("Snapcaster Mage").card;      // a creature with Flash
    const Card& bolt = DefW19("Lightning Bolt").card;       // an instant
    const Card& spike = DefW19("Lava Spike").card;          // a sorcery
    CHECK(CardMatchesTypeName(snap, "Flash"));
    CHECK_FALSE(CardMatchesTypeName(bolt, "Flash"));        // an instant has no Flash keyword: the "Instant" name admits it
    CHECK_FALSE(CardMatchesTypeName(spike, "Flash"));
    CHECK_FALSE(CardMatchesTypeName(DefW19("Island").card, "Flash"));

    const CardDefinition& mt = DefW19("Mystical Teachings");
    GameState s = BaseW19();
    const char* lib[] = { "Lava Spike", "Snapcaster Mage", "Island", "Lightning Bolt", "Goblin Guide" };
    for (int k = 0; k < 5; ++k) { s.players[0].library.push_back(CardW19(lib[k], 900 + k)); }
    std::set<std::string> picks;
    for (const std::string& c : RankedTutorCandidates(ResolveProvider(s), s, 0, mt.params)) { picks.insert(c); }
    CHECK(picks == std::set<std::string>{ "Snapcaster Mage", "Lightning Bolt" });
    // Waterlogged Teachings carries the identical filter.
    std::set<std::string> wpicks;
    for (const std::string& c : RankedTutorCandidates(ResolveProvider(s), s, 0, DefW19("Waterlogged Teachings").params))
    { wpicks.insert(c); }
    CHECK(wpicks == picks);
}

TEST_CASE("W1-9 Mystical Teachings: the hand cast fans one plan per legal name")
{
    GameState s = BaseW19();
    for (int k = 0; k < 4; ++k) { PutW19(s, "Island", 20 + k); }
    s.players[0].hand.push_back(CardW19("Mystical Teachings", 41));
    const char* lib[] = { "Snapcaster Mage", "Lava Spike", "Lightning Bolt" };
    for (int k = 0; k < 3; ++k) { s.players[0].library.push_back(CardW19(lib[k], 900 + k)); }
    std::set<int> choices;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (p.actions.size() != 1 || p.actions[0].card_name.str() != "Mystical Teachings") { continue; }
        choices.insert(p.tutor_choice);
    }
    CHECK(choices == std::set<int>{ -1, 1 });
}

TEST_CASE("W1-9 Mystical Teachings flashback: the graveyard cast's tutor pick is SEARCHED (one plan per legal name)")
{
    // Before W1-9 the resolution tutor axis fanned only hand casts and puts, so a flashback tutor took the provider's
    // front inside the window: only tutor_choice -1 was ever enumerated.
    GameState s = BaseW19();
    for (int k = 0; k < 5; ++k) { PutW19(s, "Island", 20 + k); }
    PutW19(s, "Swamp", 25);
    s.players[0].graveyard.push_back(CardW19("Mystical Teachings", 41));
    const char* lib[] = { "Snapcaster Mage", "Lava Spike", "Lightning Bolt" };
    for (int k = 0; k < 3; ++k) { s.players[0].library.push_back(CardW19(lib[k], 900 + k)); }
    std::set<int> choices;
    std::string seen;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (p.actions.size() != 1 || p.actions[0].kind != Action::Kind::CastFromGraveyard
            || p.actions[0].card_name.str() != "Mystical Teachings") { continue; }
        choices.insert(p.tutor_choice);
        seen += " [tc=" + std::to_string(p.tutor_choice) + "]";
    }
    INFO("flashback plans:", seen);
    CHECK(choices == std::set<int>{ -1, 1 });
    // Byte-identity guard for the excluded routes.
    CHECK(GyCastTutorIndexFans(DefW19("Mystical Teachings").params));
    CHECK_FALSE(GyCastTutorIndexFans(DefW19("Mystic Retrieval").params));      // a regrowth: its own route
    CHECK_FALSE(GyCastTutorIndexFans(DefW19("Increasing Ambition").params));   // its package axis
    CHECK_FALSE(GyCastTutorIndexFans(DefW19("Faithless Looting").params));     // not a tutor
    CHECK_FALSE(GyCastTutorIndexFans(DefW19("Waterlogged Teachings").params)); // no flashback
}

TEST_CASE("W1-9 Mystical Teachings flashback: both worlds fetch the pinned name, shuffle, and exile the card")
{
    GameState s = BaseW19();
    for (int k = 0; k < 5; ++k) { PutW19(s, "Island", 20 + k); }
    PutW19(s, "Swamp", 25);
    s.players[0].graveyard.push_back(CardW19("Mystical Teachings", 41));
    const char* lib[] = { "Snapcaster Mage", "Lava Spike", "Lightning Bolt" };
    for (int k = 0; k < 3; ++k) { s.players[0].library.push_back(CardW19(lib[k], 900 + k)); }
    const std::vector<std::string> ranked = RankedTutorCandidates(ResolveProvider(s), s, 0, DefW19("Mystical Teachings").params);
    REQUIRE(ranked.size() >= 2);
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (p.actions.size() != 1 || p.actions[0].kind != Action::Kind::CastFromGraveyard
            || p.actions[0].card_name.str() != "Mystical Teachings" || p.tutor_choice != 1) { continue; }
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        const GameState exec = RunExecutorW19(s, p);
        const GameState* worlds[] = { &roll, &exec };
        for (const GameState* g : worlds)
        {
            INFO("world: ", g == &roll ? "rollout" : "executor");
            CHECK(InZoneW19(g->exile, 41));                       // flashback: exiled as it leaves the stack
            CHECK_FALSE(InZoneW19(g->players[0].graveyard, 41));
            CHECK(NameInZoneW19(g->players[0].hand, ranked[1]));  // the pin = the second-ranked legal name
            CHECK(g->players[0].library.size() == 2);
        }
    }
}

TEST_CASE("W1-9 Mystical Teachings flashback under Semblance Anvil imprinting an instant costs {3}{B}")
{
    GameState s = BaseW19();
    Permanent& anvil = PutW19(s, "Semblance Anvil", 10);
    anvil.lens_imprinted_land = DefW19("Lightning Bolt").card.m_name;
    const ManaCost fb = GraveyardCastSpellCost(DefW19("Mystical Teachings"), s);
    CHECK(fb.generic == 3);
    CHECK(fb.black == 1);
    const ManaCost hand = EffectiveSpellCost(DefW19("Mystical Teachings"), s);
    CHECK(hand.generic == 1);
    CHECK(hand.blue == 1);
}

TEST_CASE("W1-9 Waterlogged Teachings: the MDFC back is a tapped U/B land; the hybrid front pip survives the Anvil")
{
    const CardDefinition& back = DefW19("Inundated Archive");
    CHECK(back.card.IsLand());
    CHECK(back.params.enters_tapped);
    CHECK(back.params.produces.size() == 2);
    CHECK(std::find(back.params.produces.begin(), back.params.produces.end(), Color::Blue) != back.params.produces.end());
    CHECK(std::find(back.params.produces.begin(), back.params.produces.end(), Color::Black) != back.params.produces.end());
    CHECK(back.params.mdfc_front_name == "Waterlogged Teachings");

    const CardDefinition& wt = DefW19("Waterlogged Teachings");
    CHECK(wt.card.m_mana_cost.hybrid_count == 1);
    CHECK(wt.card.m_mana_cost.ManaValue() == 4);
    GameState s = BaseW19();
    Permanent& anvil = PutW19(s, "Semblance Anvil", 10);
    anvil.lens_imprinted_land = DefW19("Lightning Bolt").card.m_name;
    const ManaCost c = EffectiveSpellCost(wt, s);
    CHECK(c.generic == 1);             // {3} - {2}
    CHECK(c.hybrid_count == 1);        // the {U/B} pip is never absorbed
    CHECK(c.ManaValue() == 2);
}

// ================================================================================================================
// Curtains' Call: S-UNDAUNTED + S-DESTROY-N
// ================================================================================================================

TEST_CASE("W1-9 Curtains' Call undaunted: {1} less per opponent ({4}{B} 1v1, {3}{B} 2HG), stacks with Semblance Anvil")
{
    const CardDefinition& cc = DefW19("Curtains' Call");
    CHECK(cc.params.undaunted);
    CHECK(cc.params.destroy_target_count == 2);
    CHECK((cc.params.destroy_target_type_mask & kDestroyTypeCreature) != 0);
    GameState s = BaseW19();
    {
        const ManaCost c = EffectiveSpellCost(cc, s);
        CHECK(c.generic == 4);          // "for EACH opponent": one opponent -> {1} less (not "beyond the first")
        CHECK(c.black == 1);
        CHECK(EffectiveSpellCostFor(cc, s, 1).generic == 4);   // the duel: either caster has one opponent
    }
    {
        ScopedHeadsW19 heads(2);
        CHECK(EffectiveSpellCost(cc, s).generic == 3);          // 2HG: two opponents
    }
    Permanent& anvil = PutW19(s, "Semblance Anvil", 10);
    anvil.lens_imprinted_land = DefW19("Lightning Bolt").card.m_name;
    CHECK(EffectiveSpellCost(cc, s).generic == 2);              // {5} - 1 - 2, one floor
    PutW19(s, "Semblance Anvil", 11).lens_imprinted_land = DefW19("Lightning Bolt").card.m_name;
    CHECK(EffectiveSpellCost(cc, s).generic == 0);              // {5} - 1 - 4, floored
    CHECK(EffectiveSpellCost(cc, s).black == 1);                // the coloured pip is never reduced
    // Byte-identity guard: no other card carries the self-reduction.
    CHECK_FALSE(DefW19("Smash").params.undaunted);
    CHECK(DefW19("Smash").params.destroy_target_count == 1);
}

TEST_CASE("W1-9 Curtains' Call legality: creatures (an animated land too), two DISTINCT targets, no single-creature cast")
{
    const CardDefinition& cc = DefW19("Curtains' Call");
    const DestroyTargetSpec spec = DestroyTargetSpecOf(cc.params);
    CHECK(spec.n_max == 2);
    CHECK(spec.Exact());
    GameState s = BaseW19();
    PutW19(s, "Goblin Guide", 100050, 1);
    Permanent& land = PutW19(s, "Mountain", 100051, 1);
    CHECK(DestroyTargetLegal(s, 0, s.battlefield[0], spec, cc.card.m_color_mask));
    CHECK_FALSE(DestroyTargetLegal(s, 0, land, spec, cc.card.m_color_mask));
    // One creature on the whole battlefield: no legal SET, so no cast at any budget (CR 601.2c).
    CHECK(DestroyTargetLegalSets(s, 0, spec, cc.card.m_color_mask).empty());
    BfW19(s, 100051)->is_animated = true;                       // an animated land is a creature target
    CHECK(DestroyTargetLegal(s, 0, *BfW19(s, 100051), spec, cc.card.m_color_mask));
    CHECK(DestroyTargetLegalSets(s, 0, spec, cc.card.m_color_mask).size() == 1);
    // Smash's spec is untouched (n_max 1: the pair builder emits nothing for it).
    CHECK(DestroyTargetLegalSets(s, 0, DestroyTargetSpecOf(DefW19("Smash").params), 0u).empty());
}

TEST_CASE("W1-9 Curtains' Call: one searched variant per full target SET (identical creatures fold); S13 at set level")
{
    GameState s = BaseW19();
    for (int k = 0; k < 5; ++k) { PutW19(s, "Swamp", 20 + k); }
    PutW19(s, "Goblin Guide", 100050, 1);       // two identical opposing Goblin Guides: one identity class
    PutW19(s, "Goblin Guide", 100051, 1);
    PutW19(s, "Keldon Marauders", 100052, 1);
    PutW19(s, "Llanowar Elves", 60, 0);         // ours
    s.players[0].hand.push_back(CardW19("Curtains' Call", 41));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const std::set<std::string> pins = PinsOfW19(plans, "Curtains' Call");
    std::set<std::string> want{ DestroyUpToArtEnchPin({ 100050, 100051 }), DestroyUpToArtEnchPin({ 100050, 100052 }) };
    if (DecisionUnpruned(UnprunedGate::CounterDestroy))
    {
        want.insert(DestroyUpToArtEnchPin({ 100050, 60 }));
        want.insert(DestroyUpToArtEnchPin({ 100052, 60 }));
    }
    // Either class order is legal (the provider orders classes); compare as sets of target sets.
    auto norm = [](const std::set<std::string>& in)
    {
        std::set<std::set<int>> out;
        for (const std::string& p : in)
        {
            std::vector<int> nums;
            if (DestroyUpToArtEnchPinTargets(p, nums)) { out.insert(std::set<int>(nums.begin(), nums.end())); }
            else { out.insert(std::set<int>{ -1 }); }
        }
        return out;
    };
    CHECK(norm(pins) == norm(want));
    CHECK(pins.count("") == 0);                 // never an unpinned cast in the decision space
}

TEST_CASE("W1-9 Curtains' Call resolution: both targets destroyed together in both worlds; CR 608.2b per target")
{
    GameState s = BaseW19();
    for (int k = 0; k < 5; ++k) { PutW19(s, "Swamp", 20 + k); }
    PutW19(s, "Goblin Guide", 100050, 1);
    PutW19(s, "Keldon Marauders", 100052, 1);
    s.players[0].hand.push_back(CardW19("Curtains' Call", 41));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    std::optional<TurnSolver::Plan> hit = PlanWithPinW19(plans, "Curtains' Call", DestroyUpToArtEnchPin({ 100050, 100052 }));
    if (!hit) { hit = PlanWithPinW19(plans, "Curtains' Call", DestroyUpToArtEnchPin({ 100052, 100050 })); }
    REQUIRE(hit.has_value());
    W19Worlds w;
    w.Run(s, *hit);
    w.Check([](const GameState& g) {
        CHECK(std::none_of(g.battlefield.begin(), g.battlefield.end(),
                           [](const Permanent& p) { return p.controller_index == 1; }));
        CHECK(InZoneW19(g.players[1].graveyard, 100050));
        CHECK(InZoneW19(g.players[1].graveyard, 100052));
        CHECK(InZoneW19(g.players[0].graveyard, 41));
    });

    // CR 608.2b, direct: one target gone -> the other is still destroyed (the spell resolved); both gone -> it does not.
    const CardDefinition& cc = DefW19("Curtains' Call");
    {
        GameState g = s;
        g.battlefield.erase(std::remove_if(g.battlefield.begin(), g.battlefield.end(),
                                           [](const Permanent& p) { return p.card.m_number == 100050; }),
                            g.battlefield.end());
        CHECK(ResolveDestroyTarget(g, 0, cc, DestroyUpToArtEnchPin({ 100050, 100052 })));
        CHECK(BfW19(g, 100052) == nullptr);
    }
    {
        GameState g = s;
        CHECK_FALSE(ResolveDestroyTarget(g, 0, cc, DestroyUpToArtEnchPin({ 424242, 434343 })));
        CHECK(BfW19(g, 100050) != nullptr);
        CHECK(BfW19(g, 100052) != nullptr);
    }
}

TEST_CASE("W1-9 E54: against a LONE opposing creature Curtains' Call pairs it with our own filler, cheapest first")
{
    // Before E54 the set-level S13 prune withdrew every set holding our own creature, so with one opposing creature no
    // set was left and the spell was uncastable against a lone threat at every budget.
    const CardDefinition& cc = DefW19("Curtains' Call");
    const DestroyTargetSpec spec = DestroyTargetSpecOf(cc.params);
    GameState s = BaseW19();
    for (int k = 0; k < 5; ++k) { PutW19(s, "Swamp", 20 + k); }
    PutW19(s, "Keldon Marauders", 100052, 1);
    PutW19(s, "Llanowar Elves", 60, 0);
    PutW19(s, "Goblin Guide", 61, 0).is_token = true;   // a token: the cheapest filler
    const std::vector<std::vector<int>> legal = DestroyTargetLegalSets(s, 0, spec, cc.card.m_color_mask);
    CHECK(legal.size() == 3);                            // {opp, elves}, {opp, token}, {elves, token} in some order
    if (DecisionUnpruned(UnprunedGate::CounterDestroy)) { return; }   // unpruned: every legal set (nothing to test)
    const std::vector<std::vector<int>> offered = DestroyTargetSearchSets(s, 0, cc, spec, cc.card.m_color_mask);
    REQUIRE(offered.size() == 2);                        // never the own-only set
    auto holds = [&](const std::vector<int>& set, int number)
    {
        return std::any_of(set.begin(), set.end(), [&](int bi)
                           { return s.battlefield[static_cast<std::size_t>(bi)].card.m_number == number; });
    };
    CHECK(holds(offered[0], 100052));
    CHECK(holds(offered[0], 61));                        // the token first
    CHECK(holds(offered[1], 100052));
    CHECK(holds(offered[1], 60));
    // ...and the plan menu carries both casts.
    s.players[0].hand.push_back(CardW19("Curtains' Call", 41));
    CHECK(PinsOfW19(TurnSolver::EnumerateMainPlans(s, true), "Curtains' Call").size() == 2);
    // With two opposing creatures the plain S13 set prune applies again: no own filler.
    PutW19(s, "Goblin Guide", 100053, 1);
    for (const std::vector<int>& set : DestroyTargetSearchSets(s, 0, cc, spec, cc.card.m_color_mask))
    { CHECK_FALSE((holds(set, 60) || holds(set, 61))); }
}

TEST_CASE("W1-9 E40: Chord of Calling / Green Sun's Zenith still fan exactly their creature targets (tutor_types filter)")
{
    // E40 swapped the Chord branch's hard-coded IsCreature() + colour test for the card's own filter
    // (TutorPutTargetMatches, the resolution's predicate). Both cards list tutor_types ["Creature"], so the fan is the
    // same: creatures only (an artifact and an instant in the library are never pinned), GSZ green creatures only.
    // The artifact case (Whir of Invention), which the hard-code got wrong, is tested with Whir below.
    GameState s = BaseW19();
    for (int k = 0; k < 7; ++k) { PutW19(s, "Forest", 20 + k); }
    Player& me = s.players[0];
    me.library.push_back(CardW19("Llanowar Elves", 60));
    me.library.push_back(CardW19("Goblin Guide", 61));        // a red creature: Chord yes, GSZ no
    me.library.push_back(CardW19("Semblance Anvil", 62));     // an artifact: neither
    me.library.push_back(CardW19("Mystical Teachings", 63));  // an instant: neither
    {
        GameState g = s;
        g.players[0].hand.push_back(CardW19("Chord of Calling", 40));
        const std::set<std::string> pins = PinsOfW19(TurnSolver::EnumerateMainPlans(g, true), "Chord of Calling");
        CHECK(pins.count("Llanowar Elves") == 1);
        CHECK(pins.count("Goblin Guide") == 1);
        CHECK(pins.count("Semblance Anvil") == 0);
        CHECK(pins.count("Mystical Teachings") == 0);
    }
    {
        GameState g = s;
        g.players[0].hand.push_back(CardW19("Green Sun's Zenith", 40));
        const std::set<std::string> pins = PinsOfW19(TurnSolver::EnumerateMainPlans(g, true), "Green Sun's Zenith");
        CHECK(pins.count("Llanowar Elves") == 1);
        CHECK(pins.count("Goblin Guide") == 0);
        CHECK(pins.count("Semblance Anvil") == 0);
        CHECK(pins.count("Mystical Teachings") == 0);
    }
}

// ================================================================================================================
// Whir of Invention: E40 (an artifact X put-tutor) + IMPROVISE
// ================================================================================================================

TEST_CASE("W1-9 E40: Whir of Invention fans the library's ARTIFACTS (never its creatures), X = the target's MV")
{
    // Before E40 the Chord branch hard-coded IsCreature(): Whir fanned Llanowar Elves (which the resolution's artifact
    // filter then refused to put) and never the Anvil.
    GameState s = BaseW19();
    for (int k = 0; k < 6; ++k) { PutW19(s, "Island", 20 + k); }
    Player& me = s.players[0];
    me.library.push_back(CardW19("Llanowar Elves", 60));
    me.library.push_back(CardW19("Semblance Anvil", 62));
    me.library.push_back(CardW19("Mystical Teachings", 63));
    me.hand.push_back(CardW19("Whir of Invention", 40));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const std::set<std::string> pins = PinsOfW19(plans, "Whir of Invention");
    // The Anvil carries E39's put imprint carrier: "@IM0" (decline) is always offered, and the hand holds no other card.
    CHECK(pins.count("Semblance Anvil@IM0") == 1);
    CHECK(pins.count("Llanowar Elves") == 0);
    CHECK(pins.count("Mystical Teachings") == 0);
    const std::optional<TurnSolver::Plan> hit = PlanWithPinW19(plans, "Whir of Invention", "Semblance Anvil@IM0");
    REQUIRE(hit.has_value());
    CHECK(hit->actions.front().chosen_x == 3);
    CHECK(hit->actions.front().cost.ManaValue() == 6);   // {3}{U}{U}{U}: no artifact on board to improvise
    // Both worlds put the Anvil and shuffle the Whir away.
    W19Worlds w;
    w.Run(s, *hit);
    w.Check([](const GameState& g) {
        CHECK(CountNamedW19(g, "Semblance Anvil", 0) == 1);
        CHECK_FALSE(InZoneW19(g.players[0].library, 62));
        CHECK(InZoneW19(g.players[0].graveyard, 40));
    });
}

TEST_CASE("W1-9 improvise: the bodies are untapped artifacts; a live mana rock and a non-artifact creature are not")
{
    GameState s = BaseW19();
    PutW19(s, "Semblance Anvil", 10);
    PutW19(s, "Mind Stone", 11);         // a live mana ability: excluded by dominance
    PutW19(s, "Hollow One", 12);         // an artifact creature that could attack: the would-attack class
    PutW19(s, "Llanowar Elves", 13);     // a creature, not an artifact
    PutW19(s, "Semblance Anvil", 14, 0, /*tapped=*/true);
    const ConvokeRules r = ConvokeRulesFor(DefW19("Whir of Invention"), false);
    CHECK(r.artifacts);
    const ConvokeClasses cc = ClassifyConvokeBodiesEx(s, 0, r);
    CHECK(cc.free_green.empty());
    CHECK(cc.atk_green.empty());
    CHECK(cc.free_other == std::vector<int>{ 10 });
    CHECK(cc.atk_other == std::vector<int>{ 12 });
    // After combat an artifact creature can no longer attack: every body is free.
    const ConvokeClasses post = ClassifyConvokeBodiesEx(s, 0, ConvokeRulesFor(DefW19("Whir of Invention"), true));
    CHECK(post.free_other == std::vector<int>{ 10, 12 });
    // Convoke's classifications are unchanged (Chord: the creatures, not the artifacts).
    const ConvokeClasses chord = ClassifyConvokeBodies(s, 0);
    CHECK(std::find(chord.free_other.begin(), chord.free_other.end(), 10) == chord.free_other.end());
}

TEST_CASE("W1-9 improvise: the imprinted Anvil discounts Whir's X AND pays {1} tapped -> Whir for an Anvil is {U}{U}{U}")
{
    // CR 601.2f: the Anvil's {2} comes off X (the printed generic is 0); improvise then taps the Anvil itself for the
    // remaining {1} (its reduction is static, so it still applies while tapped). Both worlds tap it AT THE CAST.
    GameState s = BaseW19();
    for (int k = 0; k < 3; ++k) { PutW19(s, "Island", 20 + k); }
    Permanent& anvil = PutW19(s, "Semblance Anvil", 10);
    anvil.lens_imprinted_land = DefW19("Lightning Bolt").card.m_name;
    s.players[0].library.push_back(CardW19("Semblance Anvil", 62));
    s.players[0].hand.push_back(CardW19("Whir of Invention", 40));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const std::optional<TurnSolver::Plan> hit = PlanWithPinW19(plans, "Whir of Invention", "Semblance Anvil@IM0");
    REQUIRE(hit.has_value());   // fails without improvise or without the X discount: 3 Islands cannot pay {1}{U}{U}{U}
    const Action& a = hit->actions.front();
    CHECK(a.convoke_green == 0);
    CHECK(a.convoke_other == 1);
    CHECK(a.cost.ManaValue() == 3);
    CHECK(a.cost.blue == 3);
    W19Worlds w;
    w.Run(s, *hit);
    w.Check([](const GameState& g) {
        CHECK(CountNamedW19(g, "Semblance Anvil", 0) == 2);
        CHECK(InZoneW19(g.players[0].graveyard, 40));
        const Permanent* old = nullptr;
        for (const Permanent& p : g.battlefield) { if (p.card.m_number == 10) { old = &p; } }
        REQUIRE(old != nullptr);
        CHECK(old->tapped);        // improvised
    });
}

TEST_CASE("W1-9 improvise never pays a coloured pip: three blank Anvils + two Islands cannot cast Whir for an Anvil")
{
    GameState s = BaseW19();
    for (int k = 0; k < 2; ++k) { PutW19(s, "Island", 20 + k); }
    for (int k = 0; k < 3; ++k) { PutW19(s, "Semblance Anvil", 10 + k); }   // blank: no imprint, no discount
    s.players[0].library.push_back(CardW19("Semblance Anvil", 62));
    s.players[0].hand.push_back(CardW19("Whir of Invention", 40));
    CHECK(PinsOfW19(TurnSolver::EnumerateMainPlans(s, true), "Whir of Invention").empty());
    // A third Island pays the {U}{U}{U}; the three Anvils pay X = 3.
    PutW19(s, "Island", 22);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const std::optional<TurnSolver::Plan> hit = PlanWithPinW19(plans, "Whir of Invention", "Semblance Anvil@IM0");
    REQUIRE(hit.has_value());
    CHECK(hit->actions.front().convoke_other == 3);
    CHECK(hit->actions.front().cost.ManaValue() == 3);
}

TEST_CASE("W1-9 E39: Whir's put Semblance Anvil imprints the SEARCHED hand card in both worlds (or declines)")
{
    // Before E39 the put Anvil entered blank in every world: the imprint body declined any entry without a cast
    // variant, so Whir modelled the fetch but never the discount.
    CHECK(ImprintPutChoicePin("Semblance Anvil", 41) == "Semblance Anvil@IM41");
    CHECK(TeraPutChoiceName("Semblance Anvil@IM41") == "Semblance Anvil");
    CHECK(TeraPutChoiceName("Semblance Anvil") == "Semblance Anvil");   // no carrier: unchanged
    GameState s = BaseW19();
    for (int k = 0; k < 6; ++k) { PutW19(s, "Island", 20 + k); }
    Player& me = s.players[0];
    me.library.push_back(CardW19("Semblance Anvil", 62));
    me.hand.push_back(CardW19("Whir of Invention", 40));
    me.hand.push_back(CardW19("Lightning Bolt", 41));     // an instant: the deck's engine fodder
    me.hand.push_back(CardW19("Llanowar Elves", 42));     // any nonland card is legal
    me.hand.push_back(CardW19("Lightning Bolt", 43));     // a same-name copy: folded
    me.hand.push_back(CardW19("Island", 44));             // a land: never
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const std::set<std::string> pins = PinsOfW19(plans, "Whir of Invention");
    CHECK(pins == std::set<std::string>{ "Semblance Anvil@IM0", "Semblance Anvil@IM41", "Semblance Anvil@IM42" });

    const std::optional<TurnSolver::Plan> bolt = PlanWithPinW19(plans, "Whir of Invention", "Semblance Anvil@IM41");
    REQUIRE(bolt.has_value());
    W19Worlds w;
    w.Run(s, *bolt);
    w.Check([](const GameState& g) {
        const Permanent* anvil = nullptr;
        for (const Permanent& p : g.battlefield) { if (p.card.m_number == 62) { anvil = &p; } }
        REQUIRE(anvil != nullptr);
        CHECK(anvil->lens_imprinted_land.str() == "Lightning Bolt");
        CHECK(InZoneW19(g.exile, 41));
        CHECK_FALSE(InZoneW19(g.players[0].hand, 41));
        CHECK(InZoneW19(g.players[0].hand, 43));
        // ...and the discount is live: an instant costs {2} less.
        const ManaCost mt = EffectiveSpellCost(DefW19("Mystical Teachings"), g);
        CHECK(mt.generic == 1);
    });

    const std::optional<TurnSolver::Plan> none = PlanWithPinW19(plans, "Whir of Invention", "Semblance Anvil@IM0");
    REQUIRE(none.has_value());
    W19Worlds w0;
    w0.Run(s, *none);
    w0.Check([](const GameState& g) {
        const Permanent* anvil = nullptr;
        for (const Permanent& p : g.battlefield) { if (p.card.m_number == 62) { anvil = &p; } }
        REQUIRE(anvil != nullptr);
        CHECK(anvil->lens_imprinted_land.empty());
        CHECK(InZoneW19(g.players[0].hand, 41));
    });
}

TEST_CASE("W1-9 E41: an Anvil Whir puts with a pinned imprint discounts the plan's LATER casts (credit + walk + apply)")
{
    // Five Islands. Whir for the Anvil costs {U}{U}{U} (three blank Anvils improvise X = 3) and pins Lightning Bolt as the
    // put Anvil's imprint; Mystical Teachings then costs {1}{U} instead of {3}{U}: 3 + 2 = 5. Before E41 the mana
    // bounds and the subset bill priced Teachings at {3}{U} (7 > 5) -- a cast Anvil was credited, a put one was not --
    // so the two-spell line was never enumerated.
    GameState s = BaseW19();
    for (int k = 0; k < 5; ++k) { PutW19(s, "Island", 20 + k); }
    for (int k = 0; k < 3; ++k) { PutW19(s, "Semblance Anvil", 10 + k); }   // blank: improvise fodder only
    Player& me = s.players[0];
    me.library.push_back(CardW19("Semblance Anvil", 62));
    me.library.push_back(CardW19("Lightning Bolt", 64));                    // Teachings' fetch
    me.hand.push_back(CardW19("Whir of Invention", 40));
    me.hand.push_back(CardW19("Lightning Bolt", 41));
    me.hand.push_back(CardW19("Mystical Teachings", 45));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* both = nullptr;
    for (const TurnSolver::Plan& p : plans)
    {
        bool whir = false, teach = false;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            whir  = whir  || (a.card_name.str() == "Whir of Invention" && a.tutor_target.str() == "Semblance Anvil@IM41");
            teach = teach || a.card_name.str() == "Mystical Teachings";
        }
        if (whir && teach) { both = &p; break; }
    }
    REQUIRE(both != nullptr);
    W19Worlds w;
    w.Run(s, *both);
    w.Check([](const GameState& g) {
        CHECK(InZoneW19(g.players[0].graveyard, 40));   // Whir resolved
        CHECK(InZoneW19(g.players[0].graveyard, 45));   // ...and so did the discounted Teachings
        CHECK(NameInZoneW19(g.players[0].hand, "Lightning Bolt"));   // the fetched Bolt (the hand one is imprinted)
        CHECK(InZoneW19(g.exile, 41));
    });
}

// ================================================================================================================
// Sprout Swarm: the GENERIC NONCREATURE CONVOKE cast
// ================================================================================================================

namespace
{
int SaprolingsW19(const GameState& g)
{
    int n = 0;
    for (const Permanent& p : g.battlefield)
    { if (p.controller_index == 0 && p.is_token && CardHasSubtype(p.card, "Saproling")) { ++n; } }
    return n;
}

std::vector<Action> SproutCastsW19(const std::vector<TurnSolver::Plan>& plans)
{
    std::vector<Action> out;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1) { continue; }
        const Action& a = p.actions.front();
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str().rfind("Sprout Swarm", 0) == 0) { out.push_back(a); }
    }
    return out;
}
}  // namespace

TEST_CASE("W1-9 Sprout Swarm convoke: a summoning-sick green body pays the {G}; one Forest pays the rest; both worlds")
{
    // Before the generic noncreature convoke branch, Sprout Swarm was castable only for full mana: {1}{G} on one land
    // was never offered.
    GameState s = BaseW19();
    PutW19(s, "Forest", 20);
    PutW19(s, "Llanowar Elves", 30).entered_this_turn = true;   // sick: no live mana tap, cannot attack -> a FREE body
    s.players[0].hand.push_back(CardW19("Sprout Swarm", 40));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const std::vector<Action> casts = SproutCastsW19(plans);
    const auto hit = std::find_if(casts.begin(), casts.end(), [](const Action& a)
                                  { return !a.kicked && a.convoke_green == 1 && a.convoke_other == 0; });
    REQUIRE(hit != casts.end());
    CHECK(hit->cost.ManaValue() == 1);
    CHECK(hit->cost.green == 0);
    W19Worlds w;
    w.Run(s, PlanOfW19(*hit));
    w.Check([](const GameState& g) {
        CHECK(SaprolingsW19(g) == 1);
        CHECK(InZoneW19(g.players[0].graveyard, 40));
        CHECK(BfW19(const_cast<GameState&>(g), 30)->tapped);   // convoked
        CHECK(BfW19(const_cast<GameState&>(g), 20)->tapped);
    });
}

TEST_CASE("W1-9 Sprout Swarm convoke: a would-attack body is a SEARCHED extra arm, never the default")
{
    GameState s = BaseW19();
    PutW19(s, "Forest", 20);
    PutW19(s, "Llanowar Elves", 30).entered_this_turn = true;   // free
    PutW19(s, "Skyshroud Cutter", 31);                          // green, can attack: costly
    s.players[0].hand.push_back(CardW19("Sprout Swarm", 40));
    const std::vector<Action> casts = SproutCastsW19(TurnSolver::EnumerateMainPlans(s, true));
    std::set<std::pair<int, int>> arms;
    for (const Action& a : casts) { if (!a.kicked) { arms.insert({ a.convoke_green, a.convoke_other }); } }
    CHECK(arms.count({ 1, 0 }) == 1);   // arm 0: the free Elves
    CHECK(arms.count({ 2, 0 }) == 1);   // + the attacker: Sprout for {0}, the attacker stays home
    CHECK(arms.count({ 0, 0 }) == 0);   // no-convoke is dominated by arm 0
}

TEST_CASE("W1-9 Sprout Swarm buyback under two imprinted Anvils costs {G}; a convoked body makes it free and it returns")
{
    GameState s = BaseW19();
    for (int k = 0; k < 2; ++k)
    {
        Permanent& anvil = PutW19(s, "Semblance Anvil", 10 + k);
        anvil.lens_imprinted_land = DefW19("Lightning Bolt").card.m_name;
    }
    PutW19(s, "Llanowar Elves", 30).entered_this_turn = true;
    s.players[0].hand.push_back(CardW19("Sprout Swarm", 40));
    const std::vector<Action> casts = SproutCastsW19(TurnSolver::EnumerateMainPlans(s, true));
    const auto bb = std::find_if(casts.begin(), casts.end(), [](const Action& a)
                                 { return a.kicked && a.convoke_green == 1 && a.cost.ManaValue() == 0; });
    REQUIRE(bb != casts.end());
    W19Worlds w;
    w.Run(s, PlanOfW19(*bb));
    w.Check([](const GameState& g) {
        CHECK(SaprolingsW19(g) == 1);
        CHECK(InZoneW19(g.players[0].hand, 40));          // buyback
    });
}

// ================================================================================================================
// Sprout Swarm: the S-LOOP driver (Q-B5-12; SpellEffects.h ApplyBuybackTokenLoop, Action::loop_count)
// ================================================================================================================

namespace
{
std::vector<Action> SproutActionsW19(const std::vector<TurnSolver::Plan>& plans)
{
    std::vector<Action> out;
    for (const TurnSolver::Plan& p : plans)
    {
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Sprout Swarm") { out.push_back(a); }
        }
    }
    return out;
}

int UntappedSaprolingsW19(const GameState& g)
{
    int n = 0;
    for (const Permanent& p : g.battlefield)
    { if (p.controller_index == 0 && p.is_token && !p.tapped && CardHasSubtype(p.card, "Saproling")) { ++n; } }
    return n;
}
}  // namespace

TEST_CASE("W1-9 S-LOOP: two imprinted Anvils -- the loop twin is offered beside the single cast and doing nothing; both worlds make K Saprolings")
{
    // Before the driver, one plan could cast the hand slot once: a single free buyback cast (one Saproling), however many
    // free iterations the board paid for.
    GameState s = BaseW19();
    for (int k = 0; k < 2; ++k)
    {
        Permanent& anvil = PutW19(s, "Semblance Anvil", 10 + k);
        anvil.lens_imprinted_land = DefW19("Lightning Bolt").card.m_name;
    }
    PutW19(s, "Llanowar Elves", 30).entered_this_turn = true;   // sick: a FREE green body (no live mana tap)
    s.players[0].hand.push_back(CardW19("Sprout Swarm", 40));
    const int cap = BuybackTokenLoopCap(s, 0);
    CHECK(cap == 22);   // 20 life + 0 opposing creatures + 2
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    // Doing nothing: the enumeration holds the pass only while the land drop is open; with it spent (BaseW19) every
    // searched host appends it (IdlePassOwed) -- the "do nothing more" hard rule lives in the hosts, not here.
    CHECK((std::any_of(plans.begin(), plans.end(), [](const TurnSolver::Plan& p) { return p.actions.empty(); })
           || TurnSolver::HoldPassAppendedForTest(s, plans)));
    const std::vector<Action> acts = SproutActionsW19(plans);
    CHECK(std::any_of(acts.begin(), acts.end(), [](const Action& a) { return a.kicked && a.loop_count == 0; }));
    const auto loop = std::find_if(acts.begin(), acts.end(), [](const Action& a) { return a.kicked && a.loop_count > 0; });
    REQUIRE(loop != acts.end());
    CHECK(loop->loop_count == cap);
    CHECK(loop->cost.ManaValue() == 0);
    CHECK(std::none_of(acts.begin(), acts.end(), [](const Action& a) { return !a.kicked && a.loop_count != 0; }));
    W19Worlds w;
    w.Run(s, PlanOfW19(*loop));
    w.Check([cap](const GameState& g) {
        CHECK(SaprolingsW19(g) == cap);                 // one per cast
        CHECK(UntappedSaprolingsW19(g) == 1);           // each iteration convoked the Saproling the last one made
        CHECK(InZoneW19(g.players[0].hand, 40));        // bought back every time
        CHECK(g.spells_cast_this_turn == cap);          // each iteration is a real cast
        CHECK(BfW19(const_cast<GameState&>(g), 30)->tapped);
    });
    CHECK(w.roll.battlefield.size() == w.exec.battlefield.size());
}

TEST_CASE("W1-9 S-LOOP: under ONE imprinted Anvil the buyback face costs two bodies -- no loop twin")
{
    // {4}{G} - {2} = {2}{G}: an iteration taps three bodies for one new one, a trade the single casts already search.
    GameState s = BaseW19();
    Permanent& anvil = PutW19(s, "Semblance Anvil", 10);
    anvil.lens_imprinted_land = DefW19("Lightning Bolt").card.m_name;
    for (int k = 0; k < 3; ++k) { PutW19(s, "Llanowar Elves", 30 + k).entered_this_turn = true; }
    s.players[0].hand.push_back(CardW19("Sprout Swarm", 40));
    const std::vector<Action> acts = SproutActionsW19(TurnSolver::EnumerateMainPlans(s, true));
    CHECK(std::any_of(acts.begin(), acts.end(), [](const Action& a) { return a.kicked; }));
    CHECK(std::none_of(acts.begin(), acts.end(), [](const Action& a) { return a.loop_count != 0; }));
    int g = 0, o = 0;
    CHECK_FALSE(BuybackTokenLoopIterationLive(s, 0, DefW19("Sprout Swarm"), g, o));
}

TEST_CASE("W1-9 S-LOOP: a same-plan Whir put of the second Anvil makes the twin live; the loop is sequenced after the put")
{
    // One imprinted Anvil on the board; Whir of Invention ({U}{U}{U}: X = 3 less the Anvil's {2}, the Anvil improvising
    // {1}) puts the second Anvil imprinting the hand's Lightning Bolt. The loop twin must be on the menu although the
    // board alone leaves the buyback face at {2}{G}, and the plan "Whir, Sprout loop" must loop in both worlds: the loop
    // cast runs last (ApplyBuybackLoopLastOrder), after the put.
    GameState s = BaseW19();
    for (int k = 0; k < 5; ++k) { PutW19(s, "Island", 20 + k); }
    Permanent& anvil = PutW19(s, "Semblance Anvil", 10);
    anvil.lens_imprinted_land = DefW19("Lightning Bolt").card.m_name;
    PutW19(s, "Llanowar Elves", 30).entered_this_turn = true;
    Player& me = s.players[0];
    me.library.push_back(CardW19("Semblance Anvil", 62));
    me.hand.push_back(CardW19("Whir of Invention", 41));
    me.hand.push_back(CardW19("Lightning Bolt", 42));
    me.hand.push_back(CardW19("Sprout Swarm", 43));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* line = nullptr;
    for (const TurnSolver::Plan& p : plans)
    {
        bool whir = false, loop = false;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            whir = whir || (a.card_name.str() == "Whir of Invention" && a.tutor_target.str() == "Semblance Anvil@IM42");
            loop = loop || (a.card_name.str() == "Sprout Swarm" && a.loop_count > 0);
        }
        if (whir && loop) { line = &p; break; }
    }
    REQUIRE(line != nullptr);
    std::vector<int> order;
    for (int i = 0; i < static_cast<int>(line->actions.size()); ++i) { order.push_back(i); }
    std::reverse(order.begin(), order.end());
    ApplyBuybackLoopLastOrder(line->actions, order);
    CHECK(line->actions[static_cast<std::size_t>(order.back())].loop_count > 0);
    W19Worlds w;
    w.Run(s, *line);
    std::string acts;
    for (const Action& a : line->actions)
    {
        acts += " [" + a.card_name.str() + " k" + std::to_string(a.kicked ? 1 : 0) + " lc" + std::to_string(a.loop_count)
              + " cg" + std::to_string(a.convoke_green) + " co" + std::to_string(a.convoke_other) + " t="
              + a.tutor_target.str() + "]";
    }
    INFO("plan:", acts, " casts roll=", w.roll.spells_cast_this_turn, " exec=", w.exec.spells_cast_this_turn);
    w.Check([](const GameState& g) {
        CHECK(CountNamedW19(g, "Semblance Anvil", 0) == 2);
        CHECK(InZoneW19(g.players[0].hand, 43));
        CHECK(SaprolingsW19(g) == 22);
        CHECK(UntappedSaprolingsW19(g) == 1);
    });
}

// TEMPORARY DIAGNOSTIC (integrator #6): where does the rollout's 23rd Sprout cast come from? MESSAGEs only.
TEST_CASE("W1-9 S-LOOP DIAG: rollout vs executor Saproling counts for sub-plans of the Whir line")
{
    GameState s = BaseW19();
    for (int k = 0; k < 5; ++k) { PutW19(s, "Island", 20 + k); }
    Permanent& anvil = PutW19(s, "Semblance Anvil", 10);
    anvil.lens_imprinted_land = DefW19("Lightning Bolt").card.m_name;
    PutW19(s, "Llanowar Elves", 30).entered_this_turn = true;
    Player& me = s.players[0];
    me.library.push_back(CardW19("Semblance Anvil", 62));
    me.hand.push_back(CardW19("Whir of Invention", 41));
    me.hand.push_back(CardW19("Lightning Bolt", 42));
    me.hand.push_back(CardW19("Sprout Swarm", 43));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* line = nullptr;
    for (const TurnSolver::Plan& p : plans)
    {
        bool whir = false, loop = false;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            whir = whir || (a.card_name.str() == "Whir of Invention" && a.tutor_target.str() == "Semblance Anvil@IM42");
            loop = loop || (a.card_name.str() == "Sprout Swarm" && a.loop_count > 0);
        }
        if (whir && loop) { line = &p; break; }
    }
    REQUIRE(line != nullptr);
    auto run = [&](const char* tag, const TurnSolver::Plan& p)
    {
        W19Worlds w;
        w.Run(s, p);
        MESSAGE(tag, ": roll sap=", SaprolingsW19(w.roll), " casts=", w.roll.spells_cast_this_turn, " | exec sap=",
                SaprolingsW19(w.exec), " casts=", w.exec.spells_cast_this_turn);
    };
    run("full", *line);
    TurnSolver::Plan whir_only = *line;
    whir_only.actions.erase(std::remove_if(whir_only.actions.begin(), whir_only.actions.end(),
        [](const Action& a) { return a.card_name.str() == "Sprout Swarm"; }), whir_only.actions.end());
    run("whir-only", whir_only);
    TurnSolver::Plan lc5 = *line;
    for (Action& a : lc5.actions) { if (a.loop_count > 0) { a.loop_count = 5; } }
    run("loop_count=5", lc5);
    TurnSolver::Plan lc1 = *line;
    for (Action& a : lc1.actions) { if (a.loop_count > 0) { a.loop_count = 0; } }
    run("loop_count=0 (single buyback)", lc1);
}
