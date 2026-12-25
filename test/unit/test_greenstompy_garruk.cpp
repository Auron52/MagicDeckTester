// Unit tests for Garruk, Caller of Beasts (Green Stompy onboarding, 2026-12-20):
//   +1: "Reveal the top five cards of your library. Put all creature cards revealed this way into your hand and the
//        rest on the bottom of your library in any order."
//   -3: "You may put a green creature card from your hand onto the battlefield."
//   -7: "You get an emblem with 'Whenever you cast a creature spell, you may search your library for a creature card,
//        put it onto the battlefield, then shuffle.'"
//
//  1. Card data and the shared pin encoding.
//  2. +1: creatures to hand (a put, not a draw), the rest bottomed in reveal order; a short library.
//  3. -3: the named card is put (sick, not a cast); a stale or non-green name puts nothing; the -3 from 3 bins him;
//     a hybrid {G/W} card is green; a put Primordial Hydra (X = 0) dies.
//  4. -3 enumeration: one action per DISTINCT green creature name; none without one; Indrik's DA<n> variants, and a
//     DA variant realised in both worlds.
//  5. -7: the emblem is set, Garruk at 7 is binned; the simulation key sees the emblem.
//  6. The emblem trigger (FireOnCastTriggers): rank pins, the front, the decline, a noncreature cast, no emblem, the
//     Indrik DA pin, and the human dialog (fail-to-find and decline).
//  7. The in-plan pin axis: a creature cast under the emblem fans every rank + the decline, realised in both worlds.
//  8. Breakpoints: the -3 / -7 mark site 9, the +1 site 10; the emblem's continuation key is a new key.
//  9. The idle pass survives with Garruk's abilities available.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/EngineFlags.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace
{
const char* const kGarruk = "Garruk, Caller of Beasts";
const char* const kIndrikG = "Indrik Stomphowler";
constexpr int kGarrukNum = 1;

const CardDefinition& GDef(const std::string& name)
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
Card GCard(const std::string& name, int number)
{
    Card c = GDef(name).card;
    c.m_number = number;
    c.RehashName();
    return c;
}
int GPut(GameState& s, const std::string& name, int number, int controller = 0, bool sick = false)
{
    Permanent p;
    p.card = GCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.entered_this_turn = sick;
    const CardDefinition& d = GDef(name);
    if (d.params.loyalty_start > 0)
    {
        p.loyalty = d.params.loyalty_start;
        p.counters.Add(Counter::Type::Loyalty, p.loyalty);
    }
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
GameState GBase()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.game_seed           = 4242;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    return s;
}
const Permanent* GNum(const GameState& s, int num)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return &p; } }
    return nullptr;
}
bool GInZone(const std::vector<Card>& zone, int num)
{
    return std::any_of(zone.begin(), zone.end(), [num](const Card& c) { return c.m_number == num; });
}
bool GInHand(const GameState& s, int num)
{
    for (const Card& c : s.players[0].hand) { if (c.m_number == num) { return true; } }
    return false;
}
std::vector<int> GLib(const GameState& s)
{
    std::vector<int> v;
    for (std::size_t i = 0; i < s.players[0].library.size(); ++i) { v.push_back(s.players[0].library[i].m_number); }
    return v;
}
int GAbility(const std::string& effect)
{
    const CardDefinition& d = GDef(kGarruk);
    for (int i = 0; i < static_cast<int>(d.params.loyalty_abilities.size()); ++i)
    { if (d.params.loyalty_abilities[static_cast<std::size_t>(i)].effect == effect) { return i; } }
    return -1;
}
std::vector<Action> GLoyalty(const GameState& s, int ability)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivateLoyalty && a.sac_source_id == kGarrukNum && a.loyalty_ability == ability)
        { out.push_back(a); }
    }
    return out;
}
void GResolveAll(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}
// The rollout (TurnSolver::ApplyPlan) and the executor (AIEngine::TakeTurn on the committed plan) both realise `plan`.
void GCheckWorlds(const GameState& s, const TurnSolver::Plan& plan,
                  const std::function<void(const GameState&)>& check)
{
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, plan, true);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    GameState exec = s;
    eng.TakeTurn(exec, true, GResolveAll);
    for (const GameState* g : { static_cast<const GameState*>(&roll), static_cast<const GameState*>(&exec) })
    {
        INFO("world: " << std::string(g == &roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
        check(*g);
    }
}
// Garruk (#1) at `loyalty`; Lightning Greaves (#23) and Exploration (#22) on the battlefield.
GameState GTwoTargets(int loyalty)
{
    GameState s = GBase();
    const int gi = GPut(s, kGarruk, kGarrukNum);
    s.battlefield[static_cast<std::size_t>(gi)].loyalty = loyalty;
    GPut(s, "Lightning Greaves", 23);
    GPut(s, "Exploration", 22);
    return s;
}
// The emblem held; a library of Forests (#900..) with Kitchen Finks (#301) and Kalonian Tusker (#302) among them.
GameState GEmblemBoard()
{
    GameState s = GBase();
    s.players[0].emblem_creature_cast_tutor = true;
    for (int k = 0; k < 3; ++k) { s.players[0].library.push_back(GCard("Forest", 900 + k)); }
    s.players[0].library.push_back(GCard("Kitchen Finks", 301));
    s.players[0].library.push_back(GCard("Forest", 910));
    s.players[0].library.push_back(GCard("Kalonian Tusker", 302));
    for (int k = 0; k < 4; ++k) { s.players[0].library.push_back(GCard("Forest", 920 + k)); }
    return s;
}
int GNumByName(const GameState& s, const std::string& name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return p.card.m_number; } }
    return 0;
}
}   // namespace

TEST_CASE("Garruk, Caller of Beasts: card data and the emblem's pin encoding")
{
    const CardDefinition& g = GDef(kGarruk);
    CHECK(g.card.HasType(CardType::Planeswalker));
    CHECK(g.card.m_mana_cost.ManaValue() == 6);
    CHECK(g.params.loyalty_start == 4);
    REQUIRE(g.params.loyalty_abilities.size() == 3u);
    CHECK(g.params.loyalty_abilities[0].delta == 1);
    CHECK(g.params.loyalty_abilities[0].effect == "reveal_top_creatures_to_hand");
    CHECK(g.params.loyalty_abilities[0].amount == 5);
    CHECK(g.params.loyalty_abilities[1].delta == -3);
    CHECK(g.params.loyalty_abilities[1].effect == "put_green_creature_from_hand");
    CHECK(g.params.loyalty_abilities[2].delta == -7);
    CHECK(g.params.loyalty_abilities[2].effect == "emblem_creature_cast_tutor_put");
    // The emblem's Indrik pin never collides with a rank or the decline, and round-trips.
    CHECK(GarrukEmblemIndrikPin(22) > kLandSearchPinMask);
    CHECK(GarrukEmblemIndrikPinTarget(GarrukEmblemIndrikPin(22)) == 22);
    CHECK(GarrukEmblemIndrikPinTarget(kLandSearchPinMask) == 0);
    CHECK(GarrukEmblemIndrikPinTarget(3) == 0);
    // The -3's labels.
    CHECK(LoyaltyPutPickSuffix(g.params.loyalty_abilities[1], "Kalonian Tusker") == " -- put Kalonian Tusker");
    CHECK(LoyaltyPutPickSuffix(g.params.loyalty_abilities[1], "") == " -- put nothing");
    CHECK(LoyaltyPutPickSuffix(g.params.loyalty_abilities[0], "Kalonian Tusker").empty());
}

TEST_CASE("Garruk +1: creature cards go to hand (not drawn), the rest to the bottom in reveal order")
{
    GameState s = GBase();
    GPut(s, kGarruk, kGarrukNum);
    s.players[0].library.push_back(GCard("Kalonian Tusker", 301));
    s.players[0].library.push_back(GCard("Forest", 302));
    s.players[0].library.push_back(GCard("Llanowar Elves", 303));
    s.players[0].library.push_back(GCard("Forest", 304));
    s.players[0].library.push_back(GCard("Exploration", 305));
    s.players[0].library.push_back(GCard("Forest", 306));
    s.players[0].library.push_back(GCard("Kitchen Finks", 307));
    ApplyLoyaltyAbility(s, 0, kGarrukNum, GAbility("reveal_top_creatures_to_hand"));
    CHECK(GNum(s, kGarrukNum)->loyalty == 5);
    CHECK(s.players[0].hand.size() == 2u);
    CHECK(GInHand(s, 301));
    CHECK(GInHand(s, 303));
    CHECK(s.players[0].cards_drawn_this_turn == 0);          // a put into hand, not a draw
    CHECK(GLib(s) == std::vector<int>{ 306, 307, 302, 304, 305 });   // Finks (6th) is not revealed

    // A library shorter than five: every card is revealed.
    GameState t = GBase();
    GPut(t, kGarruk, kGarrukNum);
    t.players[0].library.push_back(GCard("Forest", 311));
    t.players[0].library.push_back(GCard("Kalonian Tusker", 312));
    ApplyLoyaltyAbility(t, 0, kGarrukNum, GAbility("reveal_top_creatures_to_hand"));
    CHECK(GInHand(t, 312));
    CHECK(GLib(t) == std::vector<int>{ 311 });
}

TEST_CASE("Garruk -3: the named green creature is put (sick, not cast); stale and non-green names put nothing")
{
    GameState s = GBase();
    GPut(s, kGarruk, kGarrukNum);
    s.players[0].hand.push_back(GCard("Kalonian Tusker", 10));
    s.players[0].hand.push_back(GCard("Stinkweed Imp", 11));
    const int minus = GAbility("put_green_creature_from_hand");

    GameState put = s;
    ApplyLoyaltyAbility(put, 0, kGarrukNum, minus, 0, "Kalonian Tusker");
    REQUIRE(GNum(put, 10) != nullptr);
    CHECK(GNum(put, 10)->entered_this_turn);
    CHECK(GNum(put, 10)->controller_index == 0);
    CHECK_FALSE(GInHand(put, 10));
    CHECK(put.spells_cast_this_turn == 0);                  // a put, not a cast
    CHECK(GNum(put, kGarrukNum)->loyalty == 1);

    GameState black = s;                                     // Stinkweed Imp is not green
    ApplyLoyaltyAbility(black, 0, kGarrukNum, minus, 0, "Stinkweed Imp");
    CHECK(GNum(black, 11) == nullptr);
    CHECK(GInHand(black, 11));
    CHECK(GNum(black, kGarrukNum)->loyalty == 1);           // the cost is paid regardless

    GameState stale = s;                                     // no such card in hand
    ApplyLoyaltyAbility(stale, 0, kGarrukNum, minus, 0, "Kitchen Finks");
    CHECK(stale.players[0].hand.size() == 2u);
    CHECK(stale.battlefield.size() == 1u);

    GameState nothing = s;                                   // the human's "put nothing"
    ApplyLoyaltyAbility(nothing, 0, kGarrukNum, minus, 0, "");
    CHECK(nothing.players[0].hand.size() == 2u);
    CHECK(GNum(nothing, kGarrukNum)->loyalty == 1);
}

TEST_CASE("Garruk -3: from loyalty 3 he dies; Kitchen Finks ({G/W}) is green; a put Primordial Hydra (X = 0) dies")
{
    const int minus = GAbility("put_green_creature_from_hand");
    GameState s = GBase();
    const int gi = GPut(s, kGarruk, kGarrukNum);
    s.battlefield[static_cast<std::size_t>(gi)].loyalty = 3;
    s.players[0].hand.push_back(GCard("Kitchen Finks", 12));
    ApplyLoyaltyAbility(s, 0, kGarrukNum, minus, 0, "Kitchen Finks");
    CHECK(GNum(s, 12) != nullptr);
    CHECK(GNum(s, kGarrukNum) == nullptr);
    CHECK(GInZone(s.players[0].graveyard, kGarrukNum));

    GameState h = GBase();
    GPut(h, kGarruk, kGarrukNum);
    h.players[0].hand.push_back(GCard("Primordial Hydra", 14));
    ApplyLoyaltyAbility(h, 0, kGarrukNum, minus, 0, "Primordial Hydra");
    CHECK(GNum(h, 14) == nullptr);
    CHECK_FALSE(GInHand(h, 14));
    CHECK(GInZone(h.players[0].graveyard, 14));
}

TEST_CASE("Garruk -3 enumeration: one action per distinct green creature name; none without one")
{
    const int minus = GAbility("put_green_creature_from_hand");
    GameState s = GBase();
    GPut(s, kGarruk, kGarrukNum);
    s.players[0].hand.push_back(GCard("Kalonian Tusker", 10));
    s.players[0].hand.push_back(GCard("Kalonian Tusker", 11));   // an interchangeable copy: one action
    s.players[0].hand.push_back(GCard("Kitchen Finks", 12));
    s.players[0].hand.push_back(GCard("Stinkweed Imp", 13));     // not green
    s.players[0].hand.push_back(GCard("Exploration", 14));       // not a creature
    std::set<std::string> picks;
    for (const Action& a : GLoyalty(s, minus)) { picks.insert(a.tutor_target.str()); }
    CHECK(picks == std::set<std::string>{ "Kalonian Tusker", "Kitchen Finks" });
    CHECK(GLoyalty(s, minus).size() == 2u);

    GameState none = GBase();
    GPut(none, kGarruk, kGarrukNum);
    none.players[0].hand.push_back(GCard("Stinkweed Imp", 13));
    CHECK(GLoyalty(none, minus).empty());                     // putting nothing is dominated by not activating

    GameState low = s;                                        // the cost is unpayable at loyalty 2
    low.battlefield.front().loyalty = 2;
    CHECK(GLoyalty(low, minus).empty());
}

TEST_CASE("Garruk -3 putting Indrik Stomphowler: its mandatory destroy is SEARCHED (DA<n>), realised in both worlds")
{
    const int minus = GAbility("put_green_creature_from_hand");
    GameState s = GTwoTargets(4);
    s.players[0].hand.push_back(GCard(kIndrikG, 60));
    std::set<std::string> picks;
    for (const Action& a : GLoyalty(s, minus)) { picks.insert(a.tutor_target.str()); }
    const std::string base = kIndrikG;
    CHECK(picks == std::set<std::string>{ base, base + "|" + EtbDestroyArtEnchPin(22),
                                          base + "|" + EtbDestroyArtEnchPin(23) });

    // Applied directly: the pin decides which permanent dies.
    for (int target : { 22, 23 })
    {
        GameState g = s;
        ApplyLoyaltyAbility(g, 0, kGarrukNum, minus, 0, base + "|" + EtbDestroyArtEnchPin(target));
        CHECK(GNum(g, 60) != nullptr);
        CHECK(GNum(g, target) == nullptr);
        CHECK(GNum(g, target == 22 ? 23 : 22) != nullptr);
    }

    // The searched plan, realised by the rollout and the executor alike.
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* pinned = nullptr;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() == 1 && p.actions.front().kind == Action::Kind::ActivateLoyalty
            && p.actions.front().tutor_target.str() == base + "|" + EtbDestroyArtEnchPin(22))
        { pinned = &p; break; }
    }
    REQUIRE(pinned != nullptr);
    GCheckWorlds(s, *pinned, [](const GameState& g) {
        CHECK(GNum(g, 60) != nullptr);
        CHECK(GNum(g, 22) == nullptr);
        CHECK(GNum(g, 23) != nullptr);
        REQUIRE(GNum(g, kGarrukNum) != nullptr);
        CHECK(GNum(g, kGarrukNum)->loyalty == 1);
    });
}

TEST_CASE("Garruk -7: the emblem is set, Garruk at 7 is binned, and the simulation key sees the emblem")
{
    GameState s = GBase();
    const int gi = GPut(s, kGarruk, kGarrukNum);
    s.battlefield[static_cast<std::size_t>(gi)].loyalty = 7;
    const int ult = GAbility("emblem_creature_cast_tutor_put");
    CHECK(GLoyalty(s, ult).size() == 1u);
    GameState low = s;
    low.battlefield.front().loyalty = 6;
    CHECK(GLoyalty(low, ult).empty());

    ApplyLoyaltyAbility(s, 0, kGarrukNum, ult);
    CHECK(bool(s.players[0].emblem_creature_cast_tutor));
    CHECK(GNum(s, kGarrukNum) == nullptr);

    GameState a = GBase();
    GameState b = a;
    b.players[0].emblem_creature_cast_tutor = true;
    CHECK(TurnSolver::SimulationKeyForTest(a) != TurnSolver::SimulationKeyForTest(b));
}

TEST_CASE("Garruk's emblem: a creature cast searches -- rank pins, the front, the decline; a noncreature cast does not")
{
    const CardDefinition& creature = GDef("Stinkweed Imp");
    const GameState s = GEmblemBoard();
    const std::vector<std::string> cands = GarrukEmblemCandidates(s, 0);
    REQUIRE(cands.size() == 2u);
    CHECK(std::find(cands.begin(), cands.end(), "Kitchen Finks") != cands.end());
    CHECK(std::find(cands.begin(), cands.end(), "Kalonian Tusker") != cands.end());

    for (int rank : { 0, 1 })
    {
        INFO("rank pin " << rank);
        GameState g = s;
        {
            const std::vector<int> pins{ rank };
            ScriptedLandSearch scripted(pins);
            FireOnCastTriggers(g, creature, 0);
        }
        const int num = GNumByName(g, cands[static_cast<std::size_t>(rank)]);
        REQUIRE(num != 0);
        CHECK(GNum(g, num)->entered_this_turn);
        CHECK(g.players[0].library.size() == s.players[0].library.size() - 1);
        CHECK(g.spells_cast_this_turn == s.spells_cast_this_turn);   // the put is not a cast
    }

    {   // a rank past the list clamps to the last name (a duplicate, never a whiff)
        GameState g = s;
        const std::vector<int> pins{ 7 };
        ScriptedLandSearch scripted(pins);
        FireOnCastTriggers(g, creature, 0);
        CHECK(GNumByName(g, cands.back()) != 0);
    }

    GameState front = s;                                       // unpinned: the provider's front
    FireOnCastTriggers(front, creature, 0);
    CHECK(GNumByName(front, cands.front()) != 0);

    GameState decline = s;
    {
        const std::vector<int> pins{ kLandSearchPinMask };
        ScriptedLandSearch scripted(pins);
        FireOnCastTriggers(decline, creature, 0);
    }
    CHECK(decline.battlefield.empty());
    CHECK(GLib(decline) == GLib(s));                           // no search, no shuffle

    GameState noncreature = s;
    FireOnCastTriggers(noncreature, GDef("Rancor"), 0);
    CHECK(noncreature.battlefield.empty());
    CHECK(GLib(noncreature) == GLib(s));

    GameState no_emblem = s;
    no_emblem.players[0].emblem_creature_cast_tutor = false;
    FireOnCastTriggers(no_emblem, creature, 0);
    CHECK(no_emblem.battlefield.empty());
    CHECK(GLib(no_emblem) == GLib(s));
}

TEST_CASE("Garruk's emblem: an Indrik pin puts Indrik with its destroy pinned; an empty library declines")
{
    const CardDefinition& creature = GDef("Stinkweed Imp");
    GameState s = GBase();
    s.players[0].emblem_creature_cast_tutor = true;
    GPut(s, "Lightning Greaves", 23);
    GPut(s, "Exploration", 22);
    s.players[0].library.push_back(GCard("Kalonian Tusker", 302));
    s.players[0].library.push_back(GCard(kIndrikG, 60));
    for (int k = 0; k < 4; ++k) { s.players[0].library.push_back(GCard("Forest", 920 + k)); }
    for (int target : { 22, 23 })
    {
        INFO("Indrik pinned on #" << target);
        GameState g = s;
        {
            const std::vector<int> pins{ GarrukEmblemIndrikPin(target) };
            ScriptedLandSearch scripted(pins);
            FireOnCastTriggers(g, creature, 0);
        }
        CHECK(GNum(g, 60) != nullptr);
        CHECK(GNum(g, target) == nullptr);
        CHECK(GNum(g, target == 22 ? 23 : 22) != nullptr);
        CHECK(GNum(g, 302) == nullptr);
    }

    GameState empty = GBase();                                  // nothing to find: the autonomous trigger declines
    empty.players[0].emblem_creature_cast_tutor = true;
    for (int k = 0; k < 4; ++k) { empty.players[0].library.push_back(GCard("Forest", 920 + k)); }
    FireOnCastTriggers(empty, creature, 0);
    CHECK(empty.battlefield.empty());
    CHECK(GLib(empty) == std::vector<int>{ 920, 921, 922, 923 });   // no search, no shuffle
}

// Wild Pair 2d round-2 BUG 1 (B6c): an Indrik-coded pin whose Indrik is gone (the in-plan fan unions the Indrik codes
// into EVERY emblem ordinal, so a second trigger can read one after the first fetched the only Indrik) falls back to
// the provider's FRONT -- never to its encoded value read as a rank, which clamps to the LAST name.
TEST_CASE("Garruk's emblem: an Indrik pin with no Indrik in the library takes the front, not the last name")
{
    const CardDefinition& creature = GDef("Stinkweed Imp");
    const GameState s = GEmblemBoard();
    const std::vector<std::string> cands = GarrukEmblemCandidates(s, 0);
    REQUIRE(cands.size() == 2u);
    for (const std::string& nm : cands) { REQUIRE(nm != kIndrikG); }
    GameState g = s;
    {
        const std::vector<int> pins{ GarrukEmblemIndrikPin(22) };
        REQUIRE(pins.front() > kLandSearchPinMask);
        ScriptedLandSearch scripted(pins);
        FireOnCastTriggers(g, creature, 0);
    }
    CHECK(GNumByName(g, cands.front()) != 0);
    CHECK(GNumByName(g, cands.back()) == 0);
}

TEST_CASE("Garruk's emblem: human play asks over every name plus the fail-to-find; -1 declines")
{
    const CardDefinition& creature = GDef("Stinkweed Imp");
    const GameState s = GEmblemBoard();
    const std::vector<std::string> cands = GarrukEmblemCandidates(s, 0);
    int answer = 0, calls = 0;
    std::vector<std::string> seen;
    std::string source;
    TutorChooser ask = [&](const GameState&, int, const std::string& src, const std::vector<std::string>& choices,
                           int, const std::vector<int>&) -> int
    {
        ++calls;
        seen = choices;
        source = src;
        return answer;
    };
    TutorChooser* saved = g_play_tutor_chooser;
    g_play_tutor_chooser = &ask;
    {
        GameState g = s;                                        // the second name
        answer = 1;
        FireOnCastTriggers(g, creature, 0);
        CHECK(GNumByName(g, cands[1]) != 0);
        std::vector<std::string> want = cands;
        want.push_back(kGarrukEmblemFailToFind);
        CHECK(seen == want);
        CHECK(source == kGarrukEmblemSource);
    }
    {
        GameState g = s;                                        // fail to find: nothing put, the library shuffled
        answer = static_cast<int>(cands.size());
        FireOnCastTriggers(g, creature, 0);
        CHECK(g.battlefield.empty());
        CHECK(g.players[0].library.size() == s.players[0].library.size());
    }
    {
        GameState g = s;                                        // decline: no search, no shuffle
        answer = -1;
        FireOnCastTriggers(g, creature, 0);
        CHECK(g.battlefield.empty());
        CHECK(GLib(g) == GLib(s));
    }
    g_play_tutor_chooser = saved;
    CHECK(calls == 3);
}

TEST_CASE("Garruk's emblem: a creature cast's pick is a SEARCHED in-plan axis (every rank + the decline), both worlds")
{
    GameState s = GEmblemBoard();
    s.players[0].hand.push_back(GCard("Llanowar Elves", 40));
    GPut(s, "Forest", 30);
    const std::vector<std::string> cands = GarrukEmblemCandidates(s, 0);
    REQUIRE(cands.size() == 2u);
    std::set<int> pins;
    std::vector<TurnSolver::Plan> elves;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (p.actions.size() != 1 || p.actions.front().kind != Action::Kind::CastFromHand
            || p.actions.front().card_name != "Llanowar Elves") { continue; }
        elves.push_back(p);
        if (p.land_search_pins.empty()) { pins.insert(0); continue; }
        REQUIRE(p.land_search_pins.size() == 1u);
        pins.insert(p.land_search_pins.front());
    }
    CHECK(pins == std::set<int>{ 0, 1, kLandSearchPinMask });
    for (const TurnSolver::Plan& p : elves)
    {
        const int pin = p.land_search_pins.empty() ? 0 : p.land_search_pins.front();
        INFO("pin " << pin);
        GCheckWorlds(s, p, [&](const GameState& g) {
            CHECK(GNum(g, 40) != nullptr);
            if (pin == kLandSearchPinMask) { CHECK(GNumByName(g, cands[0]) == 0); CHECK(GNumByName(g, cands[1]) == 0); }
            else { CHECK(GNumByName(g, cands[static_cast<std::size_t>(pin)]) != 0); }
        });
    }
}

TEST_CASE("Garruk: the -3 and -7 open site 9, the +1 site 10; the emblem's continuation key is new when gained")
{
    GameState s = GBase();
    GPut(s, kGarruk, kGarrukNum);
    auto plan_of = [&](int ability, const std::string& pick) {
        TurnSolver::Plan p;
        Action a;
        a.kind = Action::Kind::ActivateLoyalty;
        a.card_name = kGarruk;
        a.sac_source_id = kGarrukNum;
        a.loyalty_ability = ability;
        a.tutor_target = pick;
        p.actions.push_back(a);
        return p;
    };
    CHECK((TurnSolver::PlanOpensBreakpointForTest(s, plan_of(GAbility("put_green_creature_from_hand"),
                                                             "Kalonian Tusker")) & (1 << 9)) != 0);
    CHECK((TurnSolver::PlanOpensBreakpointForTest(s, plan_of(GAbility("emblem_creature_cast_tutor_put"), ""))
           & (1 << 9)) != 0);
    if (BpPutInHandEnabled() && BpHandEntryEnabled())
    {
        CHECK((TurnSolver::PlanOpensBreakpointForTest(s, plan_of(GAbility("reveal_top_creatures_to_hand"), ""))
               & (1 << 10)) != 0);
    }

    if (TurnSolver::PostEntryBreakpointClassOn())
    {
        GameState e = GBase();
        e.players[0].hand.push_back(GCard("Llanowar Elves", 40));
        const std::vector<uint64_t> before = TurnSolver::SnapshotActivatableAbilities(e);
        CHECK_FALSE(TurnSolver::PostEntryActivationPending(e, before));
        e.players[0].emblem_creature_cast_tutor = true;            // the -7 resolved mid-plan
        CHECK(TurnSolver::PostEntryActivationPending(e, before));
        const std::vector<uint64_t> held = TurnSolver::SnapshotActivatableAbilities(e);
        CHECK_FALSE(TurnSolver::PostEntryActivationPending(e, held));
    }
}

TEST_CASE("Garruk: with every ability available the search still offers doing nothing")
{
    GameState s = GTwoTargets(7);
    s.players[0].hand.push_back(GCard("Kalonian Tusker", 10));
    s.players[0].library.push_back(GCard("Llanowar Elves", 303));
    for (int k = 0; k < 5; ++k) { s.players[0].library.push_back(GCard("Forest", 920 + k)); }
    // The pass is appended by the hosts, never by the enumerator (IdlePassWithAxes: element 0 is the pass).
    const std::vector<TurnSolver::Plan> idle = TurnSolver::IdlePassWithAxes(s);
    REQUIRE_FALSE(idle.empty());
    CHECK(idle[0].actions.empty());
    CHECK_FALSE(TurnSolver::EnumerateMainPlans(s, true).empty());   // Garruk's abilities are on the menu beside it
}
