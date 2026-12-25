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
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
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

bool InZoneW19(const std::vector<Card>& zone, int number)
{
    return std::any_of(zone.begin(), zone.end(), [number](const Card& c) { return c.m_number == number; });
}

bool NameInZoneW19(const std::vector<Card>& zone, const std::string& name)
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
