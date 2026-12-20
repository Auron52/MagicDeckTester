// DUEL-FETCH (USER rulings 2026-12-20, verbatim: "That isn't entirely correct. Sometimes you want the dual for future
// turns." / "But, if you already have the other colours you need in hand or board or additional fetchlands that can get
// them we can defer it as needed." / "As long as we don't need them all at once anyway." / "In decks with more than 2
// colours you much more often need to get multiple shocks taking 6 or more damage." / Five Colour: "goldfish should
// maintain the existing one and five colour should occasionally grab basics to minimize life loss."): the duel fetch
// deferral (ai/duel/DuelProviders.h DuelFetchDeferBasic), its two routes (RuledFetchPrune for the searched fan,
// FiveColourDuel::FetchCandidates for Five Colour's top-1 doctrine) and the lever (MTG_DUEL_FETCH_DEFER, default off).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/OpponentProfile.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
void LoadCardsDf()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
int g_num = 1000;
Card CardD(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = ++g_num;
    return c;
}
GameState Base()
{
    LoadCardsDf();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 1;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.own_death_live = true;
    return s;
}
void Lib(GameState& s, const std::string& name, int n = 1) { for (int i = 0; i < n; ++i) { s.players[0].library.push_back(CardD(name)); } }
void Hand(GameState& s, const std::string& name, int n = 1) { for (int i = 0; i < n; ++i) { s.players[0].hand.push_back(CardD(name)); } }
void Board(GameState& s, const std::string& name)
{
    Permanent p;
    p.card = CardD(name);
    p.controller_index = 0;
    s.battlefield.push_back(p);
}
const CardDefinition& Def(const char* n)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(n);
    REQUIRE(d != nullptr);
    return *d;
}
// The lever for this scope, as a manifest "flags" block sets it (heurarm), restored after.
struct Lever
{
    heurarm::Arm saved = heurarm::t_arm;
    explicit Lever(bool on) { heurarm::t_arm[heurarm::DUEL_FETCH_DEFER] = on ? 1 : 0; }
    ~Lever() { heurarm::t_arm = saved; }
};
// Enchanted Evening's lands still in the library on the deal-080 T1 (the deck: 6 Forest, 4 Temple Garden, 2 Plains,
// 1 Sunpetal Grove, 4 Windswept Heath, 4 Wooded Foothills; the hand holds Heath, Foothills x2, Forest).
void EeLibrary(GameState& s)
{
    Lib(s, "Forest", 5);
    Lib(s, "Temple Garden", 4);
    Lib(s, "Plains", 2);
    Lib(s, "Sunpetal Grove");
    Lib(s, "Windswept Heath", 3);
    Lib(s, "Wooded Foothills", 2);
}
std::vector<std::string> Ruled(const GameState& s, std::vector<std::string> c, const char* fetch, bool pressured = true)
{
    duelprov::RuledFetchPrune(s, 0, c, false, pressured, &Def(fetch));
    return c;
}
using V = std::vector<std::string>;
}  // namespace

TEST_CASE("DUEL-FETCH: deal 080 T1 -- the colours Temple Garden adds are covered, so Heath takes the Forest")
{
    // EE vs Merfolk, deal 080 (TTM__merfolk__080 gi680): T1 hand Windswept Heath, Wooded Foothills x2, Forest, Wild
    // Growth, Utopia Sprawl, Force of Vigor, Parallax Wave. The M arm cracked Heath for an untapped Temple Garden (20 ->
    // 17) to cast Wild Growth ({G}); the Forest casts it too, and white is covered by the two Foothills (Temple Garden is
    // a Forest) for Wave's {W}{W} when it is castable.
    GameState s = Base();
    EeLibrary(s);
    Hand(s, "Windswept Heath");
    Hand(s, "Wooded Foothills", 2);
    Hand(s, "Forest");
    Hand(s, "Wild Growth");
    Hand(s, "Utopia Sprawl");
    Hand(s, "Force of Vigor");
    Hand(s, "Parallax Wave");
    const V fan{ "Forest", "Plains", "Temple Garden" };
    {
        Lever off(false);
        CHECK(Ruled(s, fan, "Windswept Heath") == fan);   // lever off: WP21 keeps the whole fan searched (pressured)
    }
    Lever on(true);
    CHECK(duelprov::DuelFetchDeferBasic(s, 0, fan, 2, &Def("Windswept Heath").params.fetch_land_types) == 0);
    CHECK(Ruled(s, fan, "Windswept Heath") == V{ "Forest" });
    CHECK(Ruled(s, fan, "Windswept Heath", false) == V{ "Forest" });   // no pressure: the same deferral
}

TEST_CASE("DUEL-FETCH: the dual's colour is needed NOW -> take the dual")
{
    // Board Forest; hand Wooded Foothills (cracking), Windswept Heath, Sterling Grove ({G}{W}, castable now on two
    // lands). White IS covered (Heath reaches Plains), but this turn's Grove needs G and W at once: Forest + Forest
    // pays one pip, Forest + Temple Garden pays both.
    GameState s = Base();
    s.turn_number = 2;
    Board(s, "Forest");
    EeLibrary(s);
    Hand(s, "Wooded Foothills");
    Hand(s, "Windswept Heath");
    Hand(s, "Sterling Grove");
    Lever on(true);
    const V fan{ "Forest", "Temple Garden" };   // Foothills: a Forest or a Mountain (no Mountain in EE)
    CHECK(duelprov::DuelFetchDeferBasic(s, 0, fan, 1, &Def("Wooded Foothills").params.fetch_land_types) == -1);
    CHECK(Ruled(s, fan, "Wooded Foothills") == fan);   // the WP21 fan stands (pressured: searched)
    // ...whereas Heath's fan holds a Plains, which pays the W beside the board Forest now: the basic, no life.
    CHECK(duelprov::DuelFetchDeferBasic(s, 0, V{ "Forest", "Plains", "Temple Garden" }, 2,
                                        &Def("Windswept Heath").params.fetch_land_types) == 1);
}

TEST_CASE("DUEL-FETCH: white is covered, but not twice at once -> take the dual")
{
    // T1, cracking Wooded Foothills; hand Windswept Heath, Forest, Parallax Wave ({2}{W}{W}), Wild Growth ({G}). The
    // only other white path is the Heath (one source), so Wave's {W}{W} needs Temple Garden now AND the Heath later
    // ("As long as we don't need them all at once anyway").
    GameState s = Base();
    Lib(s, "Forest", 3);
    Lib(s, "Plains");
    Lib(s, "Temple Garden");
    Hand(s, "Wooded Foothills");
    Hand(s, "Windswept Heath");
    Hand(s, "Forest");
    Hand(s, "Parallax Wave");
    Hand(s, "Wild Growth");
    Lever on(true);
    const V fan{ "Forest", "Temple Garden" };
    CHECK(duelprov::DuelFetchDeferBasic(s, 0, fan, 1, &Def("Wooded Foothills").params.fetch_land_types) == -1);
    // With a second white path (another Heath in hand) the {W}{W} is payable without the dual now: defer.
    Hand(s, "Windswept Heath");
    Lib(s, "Plains");
    CHECK(duelprov::DuelFetchDeferBasic(s, 0, fan, 1, &Def("Wooded Foothills").params.fetch_land_types) == 0);
}

TEST_CASE("DUEL-FETCH: no deferral path (the colour is covered nowhere else) -> take the dual")
{
    GameState s = Base();
    EeLibrary(s);
    Hand(s, "Wooded Foothills");
    Hand(s, "Forest");
    Hand(s, "Sterling Grove");   // {G}{W}: white only from the dual
    Lever on(true);
    CHECK(duelprov::DuelFetchDeferBasic(s, 0, V{ "Forest", "Temple Garden" }, 1,
                                        &Def("Wooded Foothills").params.fetch_land_types) == -1);
    // A non-shock dual costs no life: never deferred.
    CHECK(duelprov::DuelFetchDeferBasic(s, 0, V{ "Forest", "Sunpetal Grove" }, 1,
                                        &Def("Wooded Foothills").params.fetch_land_types) == -1);
}

TEST_CASE("DUEL-FETCH: goldfish unchanged -- the lever reads nothing outside a duel side")
{
    LoadCardsDf();
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    const DecisionProvider& ee_gold = DetectDecisionProvider(ee);
    duelprov::OpponentProfile merfolk;
    merfolk.pressures_life = true;
    const DecisionProvider* ee_duel = duelprov::DuelProviderFor(ee_gold, merfolk);
    REQUIRE(ee_duel != nullptr);
    GameState s = Base();
    EeLibrary(s);
    Hand(s, "Windswept Heath");
    Hand(s, "Wooded Foothills", 2);
    Hand(s, "Forest");
    Hand(s, "Wild Growth");
    Hand(s, "Parallax Wave");
    auto narrow = [&](const DecisionProvider* p, bool on)
    {
        Lever lv(on);
        s.m_provider = p;
        std::vector<std::string> c{ "Forest", "Plains", "Temple Garden" };
        NarrowOnPlayFetch(s, 0, Def("Windswept Heath"), c);
        return c;
    };
    const bool ll0 = duelhook::t_land_life;
    const int fm0 = duelhook::t_fetch_mode;
    // A goldfish thread (t_land_life false): lever on == lever off, for the goldfish and the duel provider alike.
    duelhook::t_land_life = false;
    CHECK(narrow(&ee_gold, true) == narrow(&ee_gold, false));
    CHECK(narrow(ee_duel, true) == narrow(ee_duel, false));
    // The goldfish provider on a duel thread: the hook's default (no prune), lever or not.
    duelhook::t_land_life = true;
    duelhook::t_fetch_mode = 3;
    CHECK(narrow(&ee_gold, true) == narrow(&ee_gold, false));
    // The duel provider on a duel thread: lever off = WP21 (searched), lever on = the Forest.
    CHECK(narrow(ee_duel, false) == V{ "Forest", "Plains", "Temple Garden" });
    CHECK(narrow(ee_duel, true) == V{ "Forest" });
    duelhook::t_land_life = ll0;
    duelhook::t_fetch_mode = fm0;

    // Five Colour: the duel class's FetchCandidates equals the goldfish doctrine whenever it is not a duel side's own
    // crack (goldfish thread, or the end-of-opponent's-turn crack), lever on.
    const Decklist fc = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Five Colour/Five Colour.cod"));
    const DecisionProvider& fc_gold = DetectDecisionProvider(fc);
    const DecisionProvider* fc_duel = duelprov::DuelProviderFor(fc_gold, merfolk);
    REQUIRE(fc_duel != nullptr);
    GameState t = Base();
    t.turn_number = 4;
    Board(t, "Stomping Ground");
    Board(t, "Overgrown Tomb");
    Board(t, "Godless Shrine");
    Board(t, "Steam Vents");
    for (const char* n : { "Mountain", "Island", "Breeding Pool", "Blood Crypt", "Zagoth Triome", "Jetmir's Garden" }) { Lib(t, n); }
    Hand(t, "Scalding Tarn");
    Hand(t, "Mana Cannons");
    Hand(t, "Oko, Thief of Crowns");
    const CardParams& tarn = Def("Scalding Tarn").params;
    Lever on(true);
    duelhook::t_land_life = false;
    CHECK(fc_duel->FetchCandidates(t, 0, tarn) == fc_gold.FetchCandidates(t, 0, tarn));
    duelhook::t_land_life = true;
    duelhook::t_fetch_off_turn = true;
    CHECK(fc_duel->FetchCandidates(t, 0, tarn) == fc_gold.FetchCandidates(t, 0, tarn));
    duelhook::t_fetch_off_turn = false;
    duelhook::t_land_life = ll0;
}

TEST_CASE("DUEL-FETCH: Five Colour takes several shocks (3+ colours), and a basic only when every colour is covered")
{
    LoadCardsDf();
    const Decklist fc = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Five Colour/Five Colour.cod"));
    const DecisionProvider& fc_gold = DetectDecisionProvider(fc);
    duelprov::OpponentProfile merfolk;
    merfolk.pressures_life = true;
    const DecisionProvider* fc_duel = duelprov::DuelProviderFor(fc_gold, merfolk);
    REQUIRE(fc_duel != nullptr);
    const bool ll0 = duelhook::t_land_life;
    duelhook::t_land_life = true;
    Lever on(true);
    auto is_shock = [](const std::string& n) { return Def(n.c_str()).params.etb_pay_life_to_untap > 0; };
    auto lib5c = [](GameState& s, const std::vector<std::string>& gone)
    {
        for (const char* n : { "Mountain", "Island", "Stomping Ground", "Overgrown Tomb", "Breeding Pool", "Steam Vents",
                               "Godless Shrine", "Blood Crypt", "Zagoth Triome", "Jetmir's Garden" })
        { if (std::find(gone.begin(), gone.end(), n) == gone.end()) { Lib(s, n); } }
        Lib(s, "Windswept Heath", 2);
        Lib(s, "Verdant Catacombs", 2);
    };
    // T1 (life 20): hand Wooded Foothills, Scalding Tarn, Misty Rainforest, Birds of Paradise, Maelstrom Archangel
    // ({W}{U}{B}{R}{G}), Oko, Mana Cannons. Birds needs {G} now and Foothills' only basic is the Mountain: a shock.
    GameState s1 = Base();
    lib5c(s1, {});
    for (const char* n : { "Wooded Foothills", "Scalding Tarn", "Misty Rainforest", "Birds of Paradise",
                           "Maelstrom Archangel", "Oko, Thief of Crowns", "Mana Cannons" }) { Hand(s1, n); }
    const std::vector<std::string> r1 = fc_duel->FetchCandidates(s1, 0, Def("Wooded Foothills").params);
    REQUIRE(!r1.empty());
    std::printf("[duel-fetch-defer] 5c T1 Foothills -> %s\n", r1.front().c_str());
    CHECK(r1 == fc_gold.FetchCandidates(s1, 0, Def("Wooded Foothills").params));
    CHECK(is_shock(r1.front()));
    // T2 (life 17): Stomping Ground + Birds; crack Scalding Tarn (Island / Mountain). The Island covers blue, but the
    // Archangel's five pips need every source on a colour of its own: with the Island the plan finishes only off the
    // right colour of the next draw, with the shock off any. A shock again.
    GameState s2 = Base();
    s2.turn_number = 2;
    s2.players[0].life = 17;
    Board(s2, "Stomping Ground");
    Board(s2, "Birds of Paradise");
    lib5c(s2, { "Stomping Ground" });
    for (const char* n : { "Scalding Tarn", "Misty Rainforest", "Maelstrom Archangel", "Oko, Thief of Crowns",
                           "Mana Cannons" }) { Hand(s2, n); }
    const std::vector<std::string> r2 = fc_duel->FetchCandidates(s2, 0, Def("Scalding Tarn").params);
    REQUIRE(!r2.empty());
    std::printf("[duel-fetch-defer] 5c T2 Tarn -> %s\n", r2.front().c_str());
    CHECK(r2 == fc_gold.FetchCandidates(s2, 0, Def("Scalding Tarn").params));
    if (is_shock(r2.front()))
    {
        // T3 (life 14): + that shock; crack Misty Rainforest (Forest / Island). Black is still made only by Birds.
        GameState s3 = Base();
        s3.turn_number = 3;
        s3.players[0].life = 14;
        Board(s3, "Stomping Ground");
        Board(s3, "Birds of Paradise");
        Board(s3, r2.front());
        lib5c(s3, { "Stomping Ground", r2.front() });
        for (const char* n : { "Misty Rainforest", "Maelstrom Archangel", "Oko, Thief of Crowns", "Mana Cannons" }) { Hand(s3, n); }
        const std::vector<std::string> r3 = fc_duel->FetchCandidates(s3, 0, Def("Misty Rainforest").params);
        REQUIRE(!r3.empty());
        std::printf("[duel-fetch-defer] 5c T3 Misty -> %s\n", r3.front().c_str());
        CHECK(r3 == fc_gold.FetchCandidates(s3, 0, Def("Misty Rainforest").params));
    }
    // The rare basic: four shocks out (every colour at least once), hand Mana Cannons ({2}{R}) + Oko ({1}{G}{U}); a
    // Tarn's Breeding Pool adds nothing the board does not already pay at once -> the Island, 2 life saved.
    GameState s4 = Base();
    s4.turn_number = 4;
    s4.players[0].life = 11;
    for (const char* n : { "Stomping Ground", "Overgrown Tomb", "Godless Shrine", "Steam Vents" }) { Board(s4, n); }
    lib5c(s4, { "Stomping Ground", "Overgrown Tomb", "Godless Shrine", "Steam Vents" });
    Hand(s4, "Scalding Tarn");
    Hand(s4, "Mana Cannons");
    Hand(s4, "Oko, Thief of Crowns");
    CHECK(duelprov::DuelFetchDeferBasic(s4, 0, V{ "Island", "Breeding Pool" }, 1,
                                        &Def("Scalding Tarn").params.fetch_land_types) == 0);
    const std::vector<std::string> r4 = fc_duel->FetchCandidates(s4, 0, Def("Scalding Tarn").params);
    const std::vector<std::string> g4 = fc_gold.FetchCandidates(s4, 0, Def("Scalding Tarn").params);
    REQUIRE(!r4.empty());
    std::printf("[duel-fetch-defer] 5c T4 Tarn -> duel %s, goldfish %s\n", r4.front().c_str(), g4.front().c_str());
    if (is_shock(g4.front())) { CHECK(!is_shock(r4.front())); }
    duelhook::t_land_life = ll0;
}
