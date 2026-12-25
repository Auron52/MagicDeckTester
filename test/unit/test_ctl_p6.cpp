// P6 (control-decks batch): GRAVEYARD LAND PLAY -- Crucible of Worlds and Icetill Explorer's "You may play lands
// from your graveyard" (CardParams::play_lands_from_graveyard), the graveyard as a land-drop SOURCE ZONE
// (Plan::land_from_gy), the Courser of Kruphix library-top precedent (test_courser.cpp) generalised. Plus Icetill's
// "Landfall -- mill a card" (CardParams::landfall_mill_self). Plan: docs/design/control-decks-integration-plan.md.
//
// What is guarded, and why each failure would be SILENT:
//  1. THE SHARED PREDICATES (GyLandPlayStaticSource / PlayableGraveyardLandNames / PlayableGraveyardLandIndex):
//     one definition both worlds read. No permission, an OPPONENT's Crucible, a cleared deck constant and a
//     numberless card must all read "no graveyard land"; names are DISTINCT (the identity fold).
//  2. THE SHARED BODY (PlayLandFromGraveyard): the card leaves the GRAVEYARD (not the hand), it is the turn's
//     drop (not an extra one), it is no draw, and the landfall dispatch fires.
//  3. COUNTED AGAINST THE DROP LIMIT: a used drop offers no graveyard option and plays nothing.
//  4. NEVER A SUBSTITUTE: a graveyard play of a name with no graveyard copy plays NOTHING, never the hand copy.
//  5. BRANCHED vs the hand, FOLDED within the graveyard: a hand Forest and a graveyard Forest are both offered;
//     two graveyard Forests are ONE option.
//  6. LOCKSTEP: the rollout's applier (ApplyPlan -> PlayLandByName) and the executor's TryPlaySpecificLand take
//     the SAME copy and leave the same state; the d0 runner's greedy drop reaches the graveyard too.
//  7. THE BREAKPOINT PREDICATE (GraveyardLandNewlyPlayable): a NEW playable graveyard name with a drop open.
//  8. MAIN 2: graveyard lands playable as main 1 began are "held"; a copy that arrived later is preferred.
//  9. BYTE IDENTITY: without the permission nothing changes (no gy plan, no greedy gy pick, same main-1 stamp).
// 10. ICETILL: the self-mill fires per land, and a milled land re-arms the drop (with Icetill's extra drop).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/LandPlay.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{

void EnsureCardsLoadedP6()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefP6(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

GameState FreshP6()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    return s;
}

int PutP6(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card              = DefP6(name).card;
    p.card.m_number     = number;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

Card CardP6(const std::string& name, int number)
{
    Card c = DefP6(name).card;
    c.m_number = number;
    return c;
}

void GraveyardP6(GameState& s, const std::vector<std::pair<std::string, int>>& cards)
{
    for (const auto& e : cards) { s.players[0].graveyard.push_back(CardP6(e.first, e.second)); }
}

// The library, top first.
void LibraryP6(GameState& s, const std::vector<std::pair<std::string, int>>& top_first)
{
    for (const auto& e : top_first) { s.players[0].library.push_back(CardP6(e.first, e.second)); }
}

bool OnBattlefieldP6(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return true; } }
    return false;
}

bool InGraveyardP6(const GameState& s, int number)
{
    for (const Card& c : s.players[0].graveyard) { if (c.m_number == number) { return true; } }
    return false;
}

int HandCountP6(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Card& c : s.players[0].hand) { if (c.m_name.str() == name) { ++n; } }
    return n;
}

int GyPlanCountP6(const std::vector<TurnSolver::Plan>& plans, const std::string& name)
{
    int n = 0;
    for (const TurnSolver::Plan& p : plans)
    { if (p.land_from_gy && p.land_to_play == name && p.actions.empty()) { ++n; } }
    return n;
}

TurnSolver::Plan GyPlanP6(const std::string& name)
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.land_to_play = name;
    p.land_from_gy = true;
    return p;
}

std::vector<int> BattlefieldNumbersP6(const GameState& s)
{
    std::vector<int> v;
    for (const Permanent& p : s.battlefield) { v.push_back(p.card.m_number); }
    std::sort(v.begin(), v.end());
    return v;
}

std::vector<int> GraveyardNumbersP6(const GameState& s)
{
    std::vector<int> v;
    for (const Card& c : s.players[0].graveyard) { v.push_back(c.m_number); }
    return v;
}

constexpr const char* kCrucibleP6 = "Crucible of Worlds";
constexpr const char* kIcetillP6  = "Icetill Explorer";

}   // namespace

TEST_CASE("P6 cards: Crucible of Worlds and Icetill Explorer carry their params")
{
    EnsureCardsLoadedP6();
    const CardDefinition& c = DefP6(kCrucibleP6);
    CHECK(c.params.play_lands_from_graveyard);
    CHECK(c.card.m_mana_cost.ManaValue() == 3);
    const CardDefinition& i = DefP6(kIcetillP6);
    CHECK(i.params.play_lands_from_graveyard);
    CHECK(i.params.static_extra_land_drops == 1);
    CHECK(i.params.landfall_mill_self == 1);
    CHECK(i.landfall_watcher);                                   // DefHasLandfallTrigger counts the self-mill
    CHECK(i.card.m_power.value_or(-1) == 2);
    CHECK(i.card.m_toughness.value_or(-1) == 4);
    CHECK(i.card.m_mana_cost.ManaValue() == 4);
    CHECK_FALSE(DefP6("Courser of Kruphix").params.play_lands_from_graveyard);
}

TEST_CASE("P6 predicates: distinct playable graveyard land NAMES under OUR permission, and nothing else")
{
    EnsureCardsLoadedP6();
    GameState s = FreshP6();
    PutP6(s, "Forest", 10);
    GraveyardP6(s, { { "Mountain", 7 }, { "Lightning Bolt", 9 }, { "Mountain", 8 }, { "Forest", 6 } });
    CHECK(GyLandPlayStaticSource(s) == nullptr);
    CHECK(PlayableGraveyardLandNames(s).empty());
    CHECK_FALSE(AnyPlayableGraveyardLand(s));
    CHECK(PlayableGraveyardLandIndex(s, "Mountain") == -1);
    PutP6(s, kCrucibleP6, 90, /*controller=*/1);                 // an OPPONENT's Crucible does nothing for us
    CHECK(PlayableGraveyardLandNames(s).empty());
    PutP6(s, kCrucibleP6, 3);
    REQUIRE(GyLandPlayStaticSource(s) != nullptr);
    const std::vector<InternedName> names = PlayableGraveyardLandNames(s);
    REQUIRE(names.size() == 2);                                  // one per NAME, the Bolt is no land
    CHECK(names[0].str() == "Mountain");                         // first-seen graveyard order
    CHECK(names[1].str() == "Forest");
    CHECK(AnyPlayableGraveyardLand(s));
    CHECK(PlayableGraveyardLandIndex(s, "Mountain") == 2);       // the LAST copy (#8)
    CHECK(PlayableGraveyardLandIndex(s, "Lightning Bolt") == -1);
    GameState u = s;
    u.deck_has_gy_land_play = false;                             // the deck constant gates every walk
    CHECK(GyLandPlayStaticSource(u) == nullptr);
    CHECK(PlayableGraveyardLandNames(u).empty());
    GameState v = FreshP6();
    PutP6(v, kCrucibleP6, 3);
    GraveyardP6(v, { { "Forest", 0 } });                         // a numberless card is never offered
    CHECK_FALSE(AnyPlayableGraveyardLand(v));
}

TEST_CASE("P6 PlayLandFromGraveyard: the card leaves the GRAVEYARD as the turn's drop, is no draw")
{
    EnsureCardsLoadedP6();
    GameState s = FreshP6();
    PutP6(s, kCrucibleP6, 3);
    PutP6(s, "Forest", 10);
    s.players[0].hand.push_back(CardP6("Forest", 20));
    GraveyardP6(s, { { "Mountain", 7 }, { "Lightning Bolt", 9 } });
    LandPlayOptions o;
    REQUIRE(PlayLandFromGraveyard(s, 0, DefP6("Mountain"), o));
    CHECK(OnBattlefieldP6(s, 7));
    CHECK_FALSE(InGraveyardP6(s, 7));
    CHECK(InGraveyardP6(s, 9));                                  // the rest of the graveyard stays
    CHECK(HandCountP6(s, "Forest") == 1);                        // the hand is untouched
    CHECK(s.players[0].lands_played_this_turn == 1);             // it IS the land drop
    CHECK(s.players[0].cards_drawn_this_turn == 0);              // and NOT a draw
    CHECK(s.players[0].land_entered_this_turn);                  // the landfall chokepoint ran
}

TEST_CASE("P6 drop limit: a used drop offers no graveyard land and the applier plays nothing")
{
    EnsureCardsLoadedP6();
    GameState s = FreshP6();
    PutP6(s, kCrucibleP6, 3);
    for (int i = 0; i < 3; ++i) { PutP6(s, "Forest", 10 + i); }
    GraveyardP6(s, { { "Forest", 6 } });
    s.players[0].lands_played_this_turn = 1;
    CHECK(GyPlanCountP6(TurnSolver::EnumerateMainPlans(s, true), "Forest") == 0);
    GameState t = s;
    TurnSolver::ApplyPlan(t, GyPlanP6("Forest"), true);
    CHECK(t.players[0].lands_played_this_turn == 1);
    CHECK(InGraveyardP6(t, 6));
    // An EXTRA drop (Exploration-class bonus) re-opens it: the graveyard Forest is offered again.
    GameState u = s;
    u.players[0].bonus_land_drops_this_turn = 1;
    CHECK(GyPlanCountP6(TurnSolver::EnumerateMainPlans(u, true), "Forest") == 1);
}

TEST_CASE("P6 never a substitute: a graveyard play with no such graveyard land plays NOTHING")
{
    EnsureCardsLoadedP6();
    GameState s = FreshP6();
    PutP6(s, kCrucibleP6, 3);
    PutP6(s, "Forest", 10);
    s.players[0].hand.push_back(CardP6("Forest", 20));
    GraveyardP6(s, { { "Mountain", 7 } });
    GameState t = s;
    TurnSolver::ApplyPlan(t, GyPlanP6("Forest"), true);
    CHECK(t.players[0].lands_played_this_turn == 0);             // refused...
    CHECK(HandCountP6(t, "Forest") == 1);                        // ...and the hand Forest NOT played instead
    CHECK(InGraveyardP6(t, 7));
    GameState u = s;
    AIEngine eng(MulliganProfile::DefaultProfile(), /*depth=*/1, /*budget_ms=*/0);
    CHECK_FALSE(MtgTestSeam::TryPlaySpecificLand(eng, u, "Forest", false, true));
    CHECK(u.players[0].lands_played_this_turn == 0);
    CHECK(HandCountP6(u, "Forest") == 1);
}

TEST_CASE("P6 enumeration: hand Forest and graveyard Forest are BOTH offered; graveyard copies fold to one")
{
    EnsureCardsLoadedP6();
    GameState s = FreshP6();
    PutP6(s, kCrucibleP6, 3);
    for (int i = 0; i < 3; ++i) { PutP6(s, "Forest", 10 + i); }
    s.players[0].hand.push_back(CardP6("Forest", 20));
    GraveyardP6(s, { { "Forest", 6 }, { "Forest", 8 }, { "Mountain", 9 } });
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    bool hand_plan = false;
    const TurnSolver::Plan* gy_plan = nullptr;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.land_to_play != "Forest" || !p.actions.empty()) { continue; }
        CHECK_FALSE((p.land_from_gy && p.land_from_top));
        if (p.land_from_gy) { if (gy_plan == nullptr) { gy_plan = &p; } }
        else if (!p.land_from_top) { hand_plan = true; }
    }
    CHECK(hand_plan);
    REQUIRE(gy_plan != nullptr);
    CHECK(GyPlanCountP6(plans, "Forest") == 1);                  // two graveyard Forests: ONE option
    CHECK(GyPlanCountP6(plans, "Mountain") == 1);
    GameState t = s;
    TurnSolver::ApplyPlan(t, *gy_plan, true);
    CHECK(HandCountP6(t, "Forest") == 1);                        // the hand copy is kept
    CHECK(OnBattlefieldP6(t, 8));                                // the LAST graveyard copy was played
    CHECK(InGraveyardP6(t, 6));
    CHECK(t.players[0].lands_played_this_turn == 1);
}

TEST_CASE("P6 enumeration: a graveyard FETCHLAND is a land option (the Crucible + fetch loop is findable)")
{
    EnsureCardsLoadedP6();
    GameState s = FreshP6();
    PutP6(s, kCrucibleP6, 3);
    PutP6(s, "Forest", 10);
    GraveyardP6(s, { { "Wooded Foothills", 6 } });
    LibraryP6(s, { { "Island", 7 }, { "Mountain", 8 }, { "Forest", 9 } });
    bool offered = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    { if (p.land_from_gy && p.land_to_play == "Wooded Foothills") { offered = true; } }
    CHECK(offered);
}

TEST_CASE("P6 lockstep: the rollout applier and the executor take the SAME graveyard copy")
{
    EnsureCardsLoadedP6();
    GameState s = FreshP6();
    PutP6(s, kCrucibleP6, 3);
    PutP6(s, "Forest", 10);
    s.players[0].hand.push_back(CardP6("Forest", 20));
    GraveyardP6(s, { { "Forest", 6 }, { "Lightning Bolt", 9 }, { "Forest", 8 } });
    GameState rollout = s;
    TurnSolver::ApplyPlan(rollout, GyPlanP6("Forest"), true);
    GameState exec = s;
    AIEngine eng(MulliganProfile::DefaultProfile(), /*depth=*/1, /*budget_ms=*/0);
    REQUIRE(MtgTestSeam::TryPlaySpecificLand(eng, exec, "Forest", false, true));
    CHECK(BattlefieldNumbersP6(rollout) == BattlefieldNumbersP6(exec));
    CHECK(GraveyardNumbersP6(rollout) == GraveyardNumbersP6(exec));
    CHECK(rollout.players[0].hand.size() == exec.players[0].hand.size());
    CHECK(rollout.players[0].lands_played_this_turn == exec.players[0].lands_played_this_turn);
    CHECK(OnBattlefieldP6(exec, 8));
}

TEST_CASE("P6 greedy: GreedyLandChoice and the d0 runner reach the graveyard; a better pass still wins")
{
    EnsureCardsLoadedP6();
    GameState s = FreshP6();
    PutP6(s, kCrucibleP6, 3);
    PutP6(s, "Forest", 10);
    s.players[0].hand.push_back(CardP6("Forest", 20));
    GraveyardP6(s, { { "Forest", 6 } });
    const GreedyLandPick gp = GreedyLandChoice(s);
    CHECK(gp.gy_index == 0);                                     // same pass, provider default: graveyard first
    CHECK_FALSE(gp.from_top);
    // An untapped hand land beats a tapped graveyard land (a better PASS beats the tie rule).
    GameState u = FreshP6();
    PutP6(u, kCrucibleP6, 3);
    PutP6(u, "Forest", 10);
    u.players[0].hand.push_back(CardP6("Forest", 20));
    GraveyardP6(u, { { "Gruul Turf", 6 } });
    const GreedyLandPick up = GreedyLandChoice(u);
    CHECK(up.gy_index == -1);
    CHECK(up.hand_index == 0);
    // The d0 runner's greedy drop with only a graveyard land plays it.
    GameState w = FreshP6();
    PutP6(w, kCrucibleP6, 3);
    PutP6(w, "Forest", 10);
    GraveyardP6(w, { { "Mountain", 7 } });
    AIEngine eng(MulliganProfile::DefaultProfile(), /*depth=*/1, /*budget_ms=*/0);
    CHECK(MtgTestSeam::TryPlayLand(eng, w));
    CHECK(OnBattlefieldP6(w, 7));
    CHECK(w.players[0].lands_played_this_turn == 1);
}

TEST_CASE("P6 GraveyardLandNewlyPlayable: a NEW playable graveyard name with a drop open and not reserved")
{
    EnsureCardsLoadedP6();
    GameState s = FreshP6();
    PutP6(s, kCrucibleP6, 3);
    PutP6(s, "Forest", 10);
    GraveyardP6(s, { { "Forest", 6 } });
    const std::vector<InternedName> snap = TurnSolver::GraveyardLandNamesSnapshot(s);
    CHECK_FALSE(TurnSolver::GraveyardLandNewlyPlayable(snap, s, false));   // nothing new
    GraveyardP6(s, { { "Forest", 8 } });
    CHECK_FALSE(TurnSolver::GraveyardLandNewlyPlayable(snap, s, false));   // a second copy of a known NAME
    GraveyardP6(s, { { "Mountain", 7 } });
    CHECK(TurnSolver::GraveyardLandNewlyPlayable(snap, s, false));         // a new name
    CHECK_FALSE(TurnSolver::GraveyardLandNewlyPlayable(snap, s, true));    // a reserved drop
    GameState t = s;
    t.players[0].lands_played_this_turn = 1;                               // the drop is used
    CHECK_FALSE(TurnSolver::GraveyardLandNewlyPlayable(snap, t, false));
    GameState u = s;
    u.deck_has_gy_land_play = false;                                       // the deck constant
    CHECK_FALSE(TurnSolver::GraveyardLandNewlyPlayable(snap, u, false));
    // Crucible ENTERING with a land already in the graveyard: an empty snapshot sees it as new.
    GameState v = FreshP6();
    PutP6(v, "Forest", 10);
    GraveyardP6(v, { { "Forest", 6 } });
    const std::vector<InternedName> none = TurnSolver::GraveyardLandNamesSnapshot(v);
    CHECK(none.empty());
    PutP6(v, kCrucibleP6, 3);
    CHECK(TurnSolver::GraveyardLandNewlyPlayable(none, v, false));
}

TEST_CASE("P6 main 2: graveyard lands playable as main 1 began are held; a later copy is preferred")
{
    EnsureCardsLoadedP6();
    GameState s = FreshP6();
    PutP6(s, kCrucibleP6, 3);
    PutP6(s, "Forest", 10);
    GraveyardP6(s, { { "Forest", 6 } });
    StampMain1LandSources(s);
    CHECK(s.HeldSinceMain1(s.players[0].graveyard[0]));
    GraveyardP6(s, { { "Forest", 8 }, { "Forest", 5 } });        // two copies arrive after main 1 began
    CHECK_FALSE(s.HeldSinceMain1(s.players[0].graveyard[1]));
    CHECK(PlayableGraveyardLandIndex(s, "Forest") == 2);         // the last NOT-held copy (#5)
    GameState t = FreshP6();
    PutP6(t, kCrucibleP6, 3);
    GraveyardP6(t, { { "Forest", 6 }, { "Forest", 8 } });
    StampMain1LandSources(t);
    CHECK(PlayableGraveyardLandIndex(t, "Forest") == 1);         // every copy held: the last copy
}

TEST_CASE("P6 byte identity: without the permission nothing changes")
{
    EnsureCardsLoadedP6();
    GameState s = FreshP6();
    for (int i = 0; i < 3; ++i) { PutP6(s, "Forest", 10 + i); }
    s.players[0].hand.push_back(CardP6("Forest", 20));
    GraveyardP6(s, { { "Forest", 6 }, { "Mountain", 7 } });
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true)) { CHECK_FALSE(p.land_from_gy); }
    CHECK(GreedyLandChoice(s).gy_index == -1);
    CHECK(GreedyLandChoice(s).hand_index == GreedyLandChoiceIndex(s));
    CHECK(TurnSolver::GraveyardLandNamesSnapshot(s).empty());
    // The main-1 stamp is StampMain1Hand's exactly: no graveyard card is marked held.
    GameState a = s;
    GameState b = s;
    StampMain1LandSources(a);
    b.StampMain1Hand(PlayableTopLandNumber(b));
    CHECK(a.HeldSinceMain1(a.players[0].graveyard[0]) == b.HeldSinceMain1(b.players[0].graveyard[0]));
    CHECK_FALSE(a.HeldSinceMain1(a.players[0].graveyard[0]));
    // A Crucible on the battlefield of a deck stamped WITHOUT the permission (the unreachable case, but the gate
    // is what every other deck runs): still no graveyard option.
    GameState c = s;
    PutP6(c, kCrucibleP6, 3);
    c.deck_has_gy_land_play = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(c, true)) { CHECK_FALSE(p.land_from_gy); }
    CHECK(GreedyLandChoice(c).gy_index == -1);
}

TEST_CASE("P6 Icetill Explorer: landfall mills a card; a milled land is a new drop under its extra drop")
{
    EnsureCardsLoadedP6();
    GameState s = FreshP6();
    PutP6(s, kIcetillP6, 3);
    PutP6(s, "Forest", 10);
    s.players[0].bonus_land_drops_this_turn = StaticExtraLandDrops(s, 0);
    REQUIRE(s.players[0].LandDropsAvailable() == 2);             // Icetill's "an additional land"
    GraveyardP6(s, { { "Forest", 6 } });
    LibraryP6(s, { { "Mountain", 7 }, { "Island", 8 } });
    const std::vector<InternedName> snap = TurnSolver::GraveyardLandNamesSnapshot(s);
    LandPlayOptions o;
    REQUIRE(PlayLandFromGraveyard(s, 0, DefP6("Forest"), o));
    CHECK(OnBattlefieldP6(s, 6));
    CHECK(s.players[0].library.size() == 1);                     // landfall: mill one
    CHECK(s.players[0].library.front().m_number == 8);
    CHECK(InGraveyardP6(s, 7));                                  // the milled Mountain
    CHECK(s.players[0].lands_played_this_turn == 1);
    CHECK(TurnSolver::GraveyardLandNewlyPlayable(snap, s, false));   // the milled Mountain, second drop open
    // The second drop takes the milled Mountain from the graveyard (and mills again).
    GameState t = s;
    TurnSolver::ApplyPlan(t, GyPlanP6("Mountain"), true);
    CHECK(OnBattlefieldP6(t, 7));
    CHECK(t.players[0].lands_played_this_turn == 2);
    CHECK(t.players[0].library.empty());
    // An empty library mills nothing (no loss until a draw).
    GameState u = FreshP6();
    PutP6(u, kIcetillP6, 3);
    GraveyardP6(u, { { "Forest", 6 } });
    REQUIRE(PlayLandFromGraveyard(u, 0, DefP6("Forest"), o));
    CHECK(u.players[0].library.empty());
    CHECK(u.players[0].graveyard.empty());
}
