// Panglacial Wurm (2026-12-25; docs/design/analysis-Panglacial-Ramp.md): "While you're searching your library, you may
// cast this card from your library." The number of copies a land search casts is a searched count on the search action
// (Action::library_casts), paid as one bill with it; LibrarySearchCasts (SpellEffects.h) moves the cards round both
// search bodies. End to end: test/scenarios/panglacial_wurm_*.json.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/LandSearch.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{
const char* const kWurm  = "Panglacial Wurm";
const char* const kHeath = "Windswept Heath";
const char* const kVerge = "Krosan Verge";
const char* const kCult  = "Cultivate";

const PanglacialRampProvider& PwProv() { static const PanglacialRampProvider p; return p; }

const CardDefinition& PwDef(const std::string& name)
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
Card PwCard(const std::string& name, int number) { Card c = PwDef(name).card; c.m_number = number; return c; }

int PwPut(GameState& s, const std::string& name)
{
    Permanent p;
    p.card = PwCard(name, 1 + static_cast<int>(s.battlefield.size()));
    p.controller_index = p.owner_index = 0;
    s.battlefield.push_back(p);
    return p.card.m_number;
}
// Main 1, land drop used: `forests` Forests and `perms` untapped, `hand`, `wurms` Wurms under `lib`.
GameState PwBoard(int forests, const std::vector<std::string>& perms, const std::vector<std::string>& hand = {},
                  int wurms = 1, const std::vector<std::string>& lib = {"Forest", "Plains", "Swamp", "Forest", "Plains"})
{
    PwDef("Forest");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 777;
    s.players[0].lands_played_this_turn = 1;
    s.m_provider          = &PwProv();
    for (int i = 0; i < forests; ++i) { PwPut(s, "Forest"); }
    for (const std::string& n : perms) { PwPut(s, n); }
    int num = 100;
    for (const std::string& n : hand) { s.players[0].hand.push_back(PwCard(n, num++)); }
    num = 200;
    for (const std::string& n : lib) { s.players[0].library.push_back(PwCard(n, num++)); }
    for (int i = 0; i < wurms; ++i) { s.players[0].library.push_back(PwCard(kWurm, 300 + i)); }
    return s;
}
int PwTotalK(const TurnSolver::Plan& p)
{
    int k = 0;
    for (const Action& a : p.actions) { k += a.library_casts; }
    return k;
}
std::vector<TurnSolver::Plan> PwPlans(const GameState& s) { return TurnSolver::EnumerateMainPlans(s, true); }
int PwMaxK(const GameState& s)
{
    int k = 0;
    bool idle = false;
    for (const TurnSolver::Plan& p : PwPlans(s)) { k = std::max(k, PwTotalK(p)); idle = idle || p.actions.empty(); }
    // "Do nothing" is on every menu the search sees: the enumeration holds the empty plan only while the land drop is open
    // (it is spent here), and every search host appends the idle pass when the list lacks it (IdlePassMissing ->
    // AppendIdlePassAxes; the convention of test_ancestors_prophet.cpp).
    if (!idle)
    {
        const std::vector<TurnSolver::Plan> pass = TurnSolver::IdlePassWithAxes(s);
        idle = !pass.empty() && pass.front().actions.empty() && pass.front().land_to_play.empty();
    }
    CHECK(idle);
    return k;
}
int PwCount(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name == name) { ++n; } }
    return n;
}
int PwInLibrary(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Card& c : s.players[0].library) { if (c.m_name == name) { ++n; } }
    return n;
}
std::vector<int> PwOrder(const GameState& s)
{
    std::vector<int> v;
    for (const Card& c : s.players[0].library) { v.push_back(c.m_number); }
    return v;
}
// The first plan made of exactly one action, the search, casting `k` copies.
bool PwOnlySearch(const GameState& s, int k, TurnSolver::Plan& out)
{
    for (const TurnSolver::Plan& p : PwPlans(s))
    { if (p.actions.size() == 1 && p.actions[0].library_casts == k && p.land_search_pins.empty()) { out = p; return true; } }
    return false;
}
}   // namespace

TEST_CASE("Panglacial Wurm: a fetch needs seven OTHER mana")
{
    CHECK(PwMaxK(PwBoard(7, {kHeath})) == 1);
    CHECK(PwMaxK(PwBoard(6, {kHeath})) == 0);   // the fetched land arrives after the cast
}

TEST_CASE("Panglacial Wurm: Krosan Verge needs nine other mana, Cultivate ten lands")
{
    CHECK(PwMaxK(PwBoard(8, {kVerge})) == 0);   // Verge taps for its own search, not for mana
    CHECK(PwMaxK(PwBoard(9, {kVerge})) == 1);
    CHECK(PwMaxK(PwBoard(9, {}, {kCult})) == 0);
    CHECK(PwMaxK(PwBoard(10, {}, {kCult})) == 1);
}

TEST_CASE("Panglacial Wurm: Mirari's Wake pays for it")
{
    CHECK(PwMaxK(PwBoard(4, {"Mirari's Wake", kHeath})) == 1);   // eight mana
    CHECK(PwMaxK(PwBoard(3, {"Mirari's Wake", kHeath})) == 0);   // six
    CHECK(PwMaxK(PwBoard(7, {"Mirari's Wake", kHeath}, {}, 2)) == 2);
}

TEST_CASE("Panglacial Wurm: the count stops at the copies in the library")
{
    CHECK(PwMaxK(PwBoard(14, {kHeath}, {}, 2)) == 2);
    CHECK(PwMaxK(PwBoard(14, {kHeath}, {}, 1)) == 1);
    // Two searches in one plan share the one copy; with two copies each may take one.
    CHECK(PwMaxK(PwBoard(14, {kHeath, "Verdant Catacombs"}, {}, 1)) == 1);
    CHECK(PwMaxK(PwBoard(14, {kHeath, "Verdant Catacombs"}, {}, 2)) == 2);
}

TEST_CASE("Panglacial Wurm: what a fetch that casts it does")
{
    const GameState s = PwBoard(7, {kHeath});
    TurnSolver::Plan p0, p1;
    REQUIRE(PwOnlySearch(s, 0, p0));
    REQUIRE(PwOnlySearch(s, 1, p1));
    GameState a = s, b = s;
    TurnSolver::ApplyPlan(a, p0, true);
    TurnSolver::ApplyPlan(b, p1, true);

    CHECK(b.players[0].life == 19);
    CHECK(PwCount(b, kHeath) == 0);
    CHECK(PwCount(b, kWurm) == 1);
    CHECK(b.battlefield.back().card.m_name == kWurm);   // after the land
    CHECK(b.battlefield.back().entered_this_turn);
    int tapped = 0;
    for (const Permanent& p : b.battlefield) { if (p.card.IsLand() && p.tapped) { ++tapped; } }
    CHECK(tapped == 7);                                 // the fetched land stays untapped
    CHECK(PwInLibrary(b, kWurm) == 0);
    CHECK(b.players[0].library.size() + 2 == s.players[0].library.size());
    CHECK(b.spells_cast_this_turn == s.spells_cast_this_turn + 1);
    CHECK(b.search_count == s.search_count + 1);        // one search, one shuffle
    CHECK(a.search_count == b.search_count);
    std::vector<int> want = PwOrder(a);
    want.erase(std::remove(want.begin(), want.end(), 300), want.end());
    CHECK(PwOrder(b) == want);                          // the same shuffle, one card fewer
}

TEST_CASE("Panglacial Wurm: Cultivate and Krosan Verge cast it the same way")
{
    for (const bool verge : {true, false})
    {
        const GameState s = verge ? PwBoard(9, {kVerge}) : PwBoard(10, {}, {kCult});
        TurnSolver::Plan p1;
        REQUIRE(PwOnlySearch(s, 1, p1));
        GameState b = s;
        TurnSolver::ApplyPlan(b, p1, true);
        CHECK(PwCount(b, kWurm) == 1);
        CHECK(PwInLibrary(b, kWurm) == 0);
        CHECK(b.search_count == s.search_count + 1);
        CHECK(b.spells_cast_this_turn == s.spells_cast_this_turn + (verge ? 1 : 2));
        CHECK(AvailableManaPool(b).Total() == 0);       // S + the Wurm took everything; the found lands are tapped
    }
}

TEST_CASE("Panglacial Wurm: crack for it first, then spend the fetched land")
{
    // The USER's land rule wants white here (no Plains yet), so the library holds the dual that also makes {G}.
    const GameState s = PwBoard(7, {kHeath}, {"Exploration"}, 1, {"Temple Garden", "Plains", "Swamp", "Forest", "Plains"});
    bool found = false;
    for (const TurnSolver::Plan& p : PwPlans(s))
    {
        if (PwTotalK(p) != 1) { continue; }
        GameState g = s;
        TurnSolver::ApplyPlan(g, p, true);
        found = found || (PwCount(g, kWurm) == 1 && PwCount(g, "Exploration") == 1);
    }
    CHECK(found);
}

TEST_CASE("Panglacial Wurm: a search with no land to find still casts it, and still shuffles")
{
    const std::vector<std::string> none = {"Farewell", "Farewell", kCult};
    for (const bool verge : {true, false})
    {
        const GameState s = verge ? PwBoard(9, {kVerge}, {}, 1, none) : PwBoard(7, {kHeath}, {}, 1, none);
        TurnSolver::Plan p1;
        REQUIRE(PwOnlySearch(s, 1, p1));
        GameState b = s;
        TurnSolver::ApplyPlan(b, p1, true);
        CHECK(PwCount(b, kWurm) == 1);
        CHECK(b.search_count == s.search_count + 1);
    }
    // A Verge that can find nothing and pay for no Wurm stays off the menu, as for every other deck.
    for (const TurnSolver::Plan& p : PwPlans(PwBoard(5, {kVerge}, {}, 1, none)))
    { for (const Action& a : p.actions) { CHECK_FALSE(TurnSolver::IsLandSearchActivation(a)); } }
}

TEST_CASE("Panglacial Wurm: casting none and casting one are never the same plan or the same state")
{
    for (const bool act : {true, false})
    {
        const GameState s = act ? PwBoard(7, {kHeath}) : PwBoard(10, {}, {kCult});
        std::set<int> counts;
        for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
        { if (a.def != nullptr && a.def->params.land_search_count > 0) { counts.insert(a.library_casts); } }
        CHECK(counts == std::set<int>{0, 1});
        TurnSolver::Plan p0, p1;
        REQUIRE(PwOnlySearch(s, 0, p0));   // both survive the signature dedup...
        REQUIRE(PwOnlySearch(s, 1, p1));
        GameState a = s, b = s;
        TurnSolver::ApplyPlan(a, p0, true);
        TurnSolver::ApplyPlan(b, p1, true);
        CHECK(TurnSolver::PriorityStateKeyForTest(a, false) != TurnSolver::PriorityStateKeyForTest(b, false));
    }
}

TEST_CASE("Panglacial Wurm: an unpaid search casts nothing and leaves nothing behind for the next one")
{
    GameState s = PwBoard(6, {kHeath});
    Action crack;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    { if (TurnSolver::IsLandSearchActivation(a)) { crack = a; } }
    REQUIRE(crack.def != nullptr);
    AddLibrarySearchCastCost(crack.cost, s, 1);
    crack.library_casts = 1;   // a stranded plan: seven mana wanted, six there
    TurnSolver::ApplyLandSearchActs(s, {crack});
    CHECK(PwCount(s, kHeath) == 1);
    CHECK(PwCount(s, kWurm) == 0);
    CHECK(g_library_search_casts == 0);
    PerformLandSearch(s, 0, LandSearchSpecOf(PwDef(kHeath).params), "test", -1);
    CHECK(PwInLibrary(s, kWurm) == 1);
}

TEST_CASE("Panglacial Wurm: from hand it is an ordinary seven-mana creature, and no copy in the library")
{
    const GameState s = PwBoard(7, {kHeath}, {kWurm}, 0);
    CHECK(PwMaxK(s) == 0);
    bool cast = false;
    for (const TurnSolver::Plan& p : PwPlans(s))
    {
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name == kWurm) { cast = a.cost.ManaValue() == 7; } }
    }
    CHECK(cast);
    CHECK(PwDef(kWurm).card.HasKeyword(Keyword::Trample));
}

TEST_CASE("Panglacial Wurm: a fetch may wait within the turn only while seven other mana is in reach")
{
    const CardDefinition& heath = PwDef(kHeath);
    GameState s = PwBoard(7, {}, {kHeath});
    s.players[0].lands_played_this_turn = 0;
    CHECK(PwProv().ConsiderFetchHold(s, heath));
    CHECK_FALSE(FetchResolvesOnPlay(s, heath));
    CHECK(PwMaxK(s) == 1);   // play the Heath, leave it, crack it for the Wurm
    GameState six = PwBoard(6, {}, {kHeath});
    six.players[0].lands_played_this_turn = 0;
    CHECK_FALSE(PwProv().ConsiderFetchHold(six, heath));
    six.players[0].hand.push_back(PwCard("Forest", 150));   // no second drop to play it with...
    CHECK_FALSE(PwProv().ConsiderFetchHold(six, heath));
    six.players[0].hand.push_back(PwCard("Exploration", 151));   // ...until Exploration
    CHECK(PwProv().ConsiderFetchHold(six, heath));
    GameState none = PwBoard(7, {}, {kHeath}, 0);
    none.players[0].lands_played_this_turn = 0;
    CHECK_FALSE(PwProv().ConsiderFetchHold(none, heath));
    // Wake from hand: it pays only once enough lands are left to double (nine lands: 4 x 2 = 8, still under 9).
    GameState wake = PwBoard(6, {}, {kHeath, "Mirari's Wake"});
    wake.players[0].lands_played_this_turn = 0;
    CHECK(LibrarySearchManaBound(wake, &heath) < 7);
    GameState wake9 = PwBoard(9, {}, {kHeath, "Mirari's Wake"});
    wake9.players[0].lands_played_this_turn = 0;
    CHECK(LibrarySearchManaBound(wake9, &heath) == 9);
}

TEST_CASE("Panglacial Wurm: an uncracked fetch is cracked at the end of our turn, casting nothing")
{
    GameState s = PwBoard(7, {kHeath, kVerge});
    PerformEndOfTurnFetchCrack(s);
    CHECK(PwCount(s, kHeath) == 0);
    CHECK(PwCount(s, kVerge) == 1);   // Verge's search costs mana: never automatic
    CHECK(PwCount(s, kWurm) == 0);
    CHECK(s.players[0].life == 19);
    CHECK(s.battlefield.size() == 9);
    GameState low = PwBoard(7, {kHeath});
    low.players[0].life = 3;          // the low-life hold every deck has
    PerformEndOfTurnFetchCrack(low);
    CHECK(PwCount(low, kHeath) == 1);
    GameState other = PwBoard(7, {kHeath}, {}, 0);   // a deck without the card
    PerformEndOfTurnFetchCrack(other);
    CHECK(PwCount(other, kHeath) == 1);
}

TEST_CASE("Panglacial Wurm: human play is asked during the search, once per copy it can pay for")
{
    GameState s = PwBoard(14, {kHeath}, {}, 3);
    int asked = 0, say = 0;
    DigChooser ask = [&](const GameState&, int, const std::string&, const std::vector<Card>& cards,
                         const std::vector<int>& legal, int) -> int
    {
        ++asked;
        CHECK(cards.size() == 1);
        CHECK(cards[0].m_name == kWurm);
        CHECK(legal == std::vector<int>{0});
        return asked <= say ? 0 : -1;
    };
    DigChooser* const saved = g_play_dig_chooser;
    g_play_dig_chooser = &ask;
    GameState declined = s, one = s, two = s;
    const LandSearchSpec spec = LandSearchSpecOf(PwDef(kHeath).params);
    PerformLandSearch(declined, 0, spec, "test", -1);
    CHECK(asked == 1);
    CHECK(PwCount(declined, kWurm) == 0);
    asked = 0; say = 1;
    PerformLandSearch(one, 0, spec, "test", -1);
    CHECK(asked == 2);
    CHECK(PwCount(one, kWurm) == 1);
    CHECK(AvailableManaPool(one).Total() == 8);   // seven Forests and the land it found
    asked = 0; say = 9;
    PerformLandSearch(two, 0, spec, "test", -1);
    CHECK(asked == 2);                            // the third copy cannot be paid for: not asked
    CHECK(PwCount(two, kWurm) == 2);
    g_play_dig_chooser = saved;
}

TEST_CASE("Panglacial Wurm: a fetchland Burgeoning puts on the opponent's turn may cast it, and may be declined")
{
    GameState s = PwBoard(7, {"Burgeoning"}, {kHeath});
    GameState playout = s, decline = s, cast = s, six = PwBoard(6, {"Burgeoning"}, {kHeath});
    const PassiveOpponentTurnScope opponents_turn;      // where ResolvePassiveOpponentLandTurn calls it
    ResolveBurgeoningTriggers(playout);                 // unpinned: the put happens, nothing is cast
    CHECK(PwCount(playout, kHeath) == 1);
    CHECK(PwCount(playout, kWurm) == 0);
    decline.scripted_crossing_lands = 0;                // {put Heath, decline}
    ResolveBurgeoningTriggers(decline);
    CHECK(PwCount(decline, kWurm) == 0);
    cast.scripted_crossing_lands = 1ll << kCrossingLandPinBits;   // {put Heath, crack it}; one copy, the front land
    ResolveBurgeoningTriggers(cast);
    CHECK(PwCount(cast, kWurm) == 1);
    CHECK(PwCount(cast, kHeath) == 0);
    CHECK(cast.players[0].life == 19);
    CHECK(cast.search_count == s.search_count + 1);
    CrossingLandProbe pr;                               // six other lands: the only question is the put itself
    t_crossing_land_probe = &pr;
    ResolveBurgeoningTriggers(six);
    t_crossing_land_probe = nullptr;
    CHECK(pr.n == 1);
    CHECK(PwCount(six, kWurm) == 0);
    GameState none = PwBoard(7, {"Burgeoning", kHeath});   // no put, no question
    CrossingLandProbe pr2;
    t_crossing_land_probe = &pr2;
    ResolveBurgeoningTriggers(none);
    t_crossing_land_probe = nullptr;
    CHECK(pr2.n == 0);
}

TEST_CASE("Panglacial Wurm: on the opponent's turn a fetch may be cracked for the land another search needs")
{
    // One green source and eight lands: neither the Heath (one green) nor the Verge ({2} and {5}{G}{G} need nine) can cast
    // it alone. The Heath cracked for an untapped Forest makes both true.
    std::vector<std::string> perms(7, "Swamp");
    perms.push_back(kVerge);
    perms.push_back("Burgeoning");
    const GameState s = PwBoard(1, perms, {kHeath}, 1, {"Forest", "Forest"});
    const PassiveOpponentTurnScope opponents_turn;
    auto run = [&s](std::int64_t pin) { GameState b = s; b.scripted_crossing_lands = pin; ResolveBurgeoningTriggers(b); return b; };
    const std::int64_t crack = 1ll << kCrossingLandPinBits, verge = 1ll << (2 * kCrossingLandPinBits);
    const GameState cast = run(crack | verge);   // {put Heath}, {decline, Heath}, {decline, Verge}
    CHECK(PwCount(cast, kHeath) == 0);
    CHECK(PwCount(cast, kVerge) == 0);
    CHECK(PwCount(cast, kWurm) == 1);
    const GameState only_crack = run(crack);      // the second question may still be declined
    CHECK(PwCount(only_crack, kHeath) == 0);
    CHECK(PwCount(only_crack, kVerge) == 1);
    CHECK(PwCount(only_crack, kWurm) == 0);
    CHECK(PwCount(run(0), kHeath) == 1);          // and so may the first
    // Out of the turn's reach whatever is found: no question but the put.
    GameState short_board = PwBoard(3, {kVerge, "Burgeoning"}, {kHeath});
    CrossingLandProbe pr;
    t_crossing_land_probe = &pr;
    ResolveBurgeoningTriggers(short_board);
    t_crossing_land_probe = nullptr;
    CHECK(pr.n == 1);
}

TEST_CASE("Panglacial Wurm: a shock land Burgeoning puts may enter untapped only when a search could use it")
{
    GameState s = PwBoard(8, {kVerge, "Burgeoning"}, {"Temple Garden"});
    const PassiveOpponentTurnScope opponents_turn;                  // the provider's tapped default is for that turn
    auto run = [](GameState b, std::int64_t pin) { b.scripted_crossing_lands = pin; ResolveBurgeoningTriggers(b); return b; };
    const GameState tapped = run(s, 0);                             // rank 0: the provider's tapped entry, no question after
    CHECK(PwCount(tapped, kWurm) == 0);
    CHECK(tapped.players[0].life == 20);
    // rank 1: untapped (2 life); then {decline, Verge} = Verge, one copy, its front pair: {2} + {5}{G}{G} on nine lands
    const GameState cast = run(s, 1ll | (1ll << kCrossingLandPinBits));
    CHECK(PwCount(cast, kWurm) == 1);
    CHECK(PwCount(cast, kVerge) == 0);
    CHECK(cast.players[0].life == 18);
    auto width0 = [](GameState b)
    {
        CrossingLandProbe pr;
        t_crossing_land_probe = &pr;
        ResolveBurgeoningTriggers(b);
        t_crossing_land_probe = nullptr;
        return pr.size[0];
    };
    CHECK(width0(s) == 3);                                                          // tapped, untapped, none
    CHECK(width0(PwBoard(8, {"Burgeoning"}, {"Temple Garden"})) == 2);              // no search land
    CHECK(width0(PwBoard(8, {kVerge, "Burgeoning"}, {"Temple Garden"}, 0)) == 2);   // no Wurm
}

TEST_CASE("Panglacial Wurm: a shock land played on our turn keeps its mana when a Burgeoning put can still complete a Wurm")
{
    // Five Forests, a Temple Garden to play: six mana this turn, one short of the Wurm, so the 2 life buys nothing...
    const CardDefinition& garden = PwDef("Temple Garden");
    GameState s = PwBoard(5, {"Burgeoning"}, {"Temple Garden", "Forest", kHeath});
    s.opponent_plays_lands = false;
    CHECK_FALSE(PwProv().LandEntersUntapped(s, garden, true));
    // ...unless the opponent's land play lets Burgeoning put a seventh source beside it.
    s.opponent_plays_lands = true;
    CHECK(PwProv().LandEntersUntapped(s, garden, true));
    GameState short_board = PwBoard(4, {"Burgeoning"}, {"Temple Garden", "Forest", kHeath});   // five and one: still short
    short_board.opponent_plays_lands = true;
    CHECK_FALSE(PwProv().LandEntersUntapped(short_board, garden, true));
}

TEST_CASE("Panglacial Wurm: a cleared deck stamp turns every part of it off")
{
    GameState s = PwBoard(14, {kHeath}, {kCult}, 2);
    s.deck_has_library_search_cast = false;
    CHECK(PwMaxK(s) == 0);
    CHECK_FALSE(PwProv().ConsiderFetchHold(s, PwDef(kHeath)));
    PerformEndOfTurnFetchCrack(s);
    CHECK(PwCount(s, kHeath) == 1);
}

TEST_CASE("Panglacial Wurm: a held fetchland's plan names the hold, and the land drop keeps it on a poorer board")
{
    GameState s = PwBoard(7, {}, {kHeath});
    s.players[0].lands_played_this_turn = 0;
    bool named = false, cracked = false;
    for (const TurnSolver::Plan& p : PwPlans(s))
    {
        if (p.land_to_play != kHeath) { continue; }
        if (p.fetch_target == kFetchHoldTarget) { named = true; }
        else { cracked = cracked || !p.fetch_target.empty(); }
        CHECK_FALSE(p.fetch_target.empty());
    }
    CHECK(named);
    CHECK(cracked);   // the crack-on-play variants stay beside it
    TurnSolver::Plan hold;
    hold.land_decided = true;
    hold.land_to_play = kHeath;
    hold.fetch_target = kFetchHoldTarget;
    GameState poor = PwBoard(2, {}, {kHeath});   // two lands: re-deciding here would crack it
    poor.players[0].lands_played_this_turn = 0;
    TurnSolver::ApplyPlan(poor, hold, true);
    CHECK(PwCount(poor, kHeath) == 1);
}
