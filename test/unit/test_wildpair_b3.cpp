// Unit tests for the WILD PAIR onboarding, integrator batch B3 (2026-12-25) -- the combo core.
//
//  1. CAST-FROM-HAND PROVENANCE (CastOriginIsHand / SpellCastFromHand, core/GameState.h): one predicate, false for a
//     free walk, graveyard, top-of-library, exile, staged and copied casts.
//  2. WILD PAIR (ResolveWildPairTriggers, core/SpellEffects.h): the exact-total filter, the front / rank / decline pins,
//     no trigger for a put or a non-hand cast, one fetch per Wild Pair, no retrigger off the put, last-known total.
//  3. PHYREXIAN DREADNOUGHT (ResolveSacUnlessTotalPowerEtb + SacPowerMenu): the menu's identity / readiness / minimality
//     folds, the Ashen Rider superset, the decline pin, the forced sacrifice under 12, the simultaneous sacrifice, and
//     the Wild Pair line (Dreadnought fetches Dreadnought: one 12/12 stays).
//  4. THE POST-COMBAT DREADNOUGHT CLAUSE -- DELETED 2026-12-25 (the USER's Dreadnought ruling (c) made it dead): the
//     restricted second main never opens for a Dreadnought in hand; and the deck stamps.
//
// Written under the CPU-free phase rule (no build, no run): syntax-checked only.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

namespace
{

void LoadWp3()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& Dw3(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

const char* const kWildPair   = "Wild Pair";
const char* const kDread      = "Phyrexian Dreadnought";
const char* const kHorror     = "Hunted Horror";
const char* const kRhonas     = "Rhonas the Indomitable";
const char* const kGriselbrand = "Griselbrand";
const char* const kRider      = "Ashen Rider";
const char* const kGisela     = "Gisela, Blade of Goldnight";

// A state where no creature's death is observable unless the test says so (graveyard readers and reanimation off).
GameState FreshWp3()
{
    GameState s;
    s.active_player_index        = 0;
    s.turn_number                = 5;
    s.game_seed                  = 1225;
    s.players[0].life            = 20;
    s.players[1].life            = 20;
    s.deck_gy_readers            = 0;
    s.deck_has_endstep_reanimate = false;
    s.deck_has_upkeep_reanimate  = false;
    s.deck_has_wild_pair         = true;
    s.deck_has_sac_power_etb     = true;
    return s;
}

int PutW3(GameState& s, const std::string& name, int number, bool sick = false, bool tapped = false)
{
    Permanent p;
    p.card              = Dw3(name).card;
    p.card.m_number     = number;
    p.controller_index  = 0;
    p.owner_index       = 0;
    p.entered_this_turn = sick;
    p.tapped            = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

void LibW3(GameState& s, const std::string& name, int number)
{
    Card c = Dw3(name).card;
    c.m_number = number;
    s.players[0].library.push_back(c);
}

int CountOnBoard(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name == name) { ++n; } }
    return n;
}

bool OnBoard(const GameState& s, int number)
{
    return std::any_of(s.battlefield.begin(), s.battlefield.end(),
                       [&](const Permanent& p) { return p.card.m_number == number; });
}

// Installs a pin list on a stream for one scope and restores it.
struct LandPins
{
    std::vector<int> pins;
    explicit LandPins(std::vector<int> p) : pins(std::move(p))
    { g_scripted_land_search_pins = &pins; g_scripted_land_search_cursor = 0; }
    ~LandPins() { g_scripted_land_search_pins = nullptr; g_scripted_land_search_cursor = 0; }
};
struct ChampionPins
{
    std::vector<int> pins;
    explicit ChampionPins(std::vector<int> p) : pins(std::move(p))
    { g_prophets_champion_pins = &pins; g_prophets_champion_cursor = 0; }
    ~ChampionPins() { g_prophets_champion_pins = nullptr; g_prophets_champion_cursor = 0; }
};

// The menu as sorted name lists (positions -> names), for order-free comparison.
std::vector<std::vector<std::string>> MenuNames(const GameState& s, const std::vector<SacPowerVictim>& v,
                                                const std::vector<std::vector<int>>& menu)
{
    std::vector<std::vector<std::string>> out;
    for (const std::vector<int>& o : menu)
    {
        std::vector<std::string> names;
        for (int p : o) { names.push_back(s.battlefield[static_cast<std::size_t>(v[static_cast<std::size_t>(p)].bf)].card.m_name.str()); }
        std::sort(names.begin(), names.end());
        out.push_back(std::move(names));
    }
    std::sort(out.begin(), out.end());
    return out;
}

}   // namespace

// ---- 1. PROVENANCE ----------------------------------------------------------------------------------------------

TEST_CASE("cast from hand: one predicate, false for free, graveyard, top, exile and staged casts and for copies")
{
    CHECK(CastOriginIsHand(false, false, false, false, false));
    CHECK_FALSE(CastOriginIsHand(true,  false, false, false, false));   // top of library
    CHECK_FALSE(CastOriginIsHand(false, true,  false, false, false));   // exile (suspend, foretell, impulse)
    CHECK_FALSE(CastOriginIsHand(false, false, true,  false, false));   // staged
    CHECK_FALSE(CastOriginIsHand(false, false, false, true,  false));   // graveyard (flashback, retrace)
    CHECK_FALSE(CastOriginIsHand(false, false, false, false, true));    // free walk (cascade, Bridge)
    StackEntry e;
    e.type           = StackEntry::EntryType::Spell;
    e.cast_from_hand = true;
    CHECK(SpellCastFromHand(e));
    e.is_copy = true;
    CHECK_FALSE(SpellCastFromHand(e));
    e.is_copy        = false;
    e.cast_from_hand = false;
    CHECK_FALSE(SpellCastFromHand(e));
}

// ---- 2. WILD PAIR -----------------------------------------------------------------------------------------------

TEST_CASE("Wild Pair: the exact-total filter lists distinct library creature names of that printed total")
{
    LoadWp3();
    CHECK(Dw3(kWildPair).params.cast_creature_enter_tutor_same_total_pt);
    GameState s = FreshWp3();
    LibW3(s, kRhonas, 101);       // 5/5 = 10
    LibW3(s, kRider, 102);        // 5/5 = 10
    LibW3(s, kRider, 103);        // a second copy: one name
    LibW3(s, kGriselbrand, 104);  // 7/7 = 14
    const std::vector<std::string> ten = WildPairCandidates(s, 0, 10);
    CHECK(ten.size() == 2);
    CHECK(std::find(ten.begin(), ten.end(), kRhonas) != ten.end());
    CHECK(std::find(ten.begin(), ten.end(), kRider) != ten.end());
    const std::vector<std::string> fourteen = WildPairCandidates(s, 0, 14);
    REQUIRE(fourteen.size() == 1);
    CHECK(fourteen[0] == kGriselbrand);
    CHECK(WildPairCandidates(s, 0, 24).empty());
}

TEST_CASE("Wild Pair: a cast-from-hand entrant fetches one same-total creature, PUT, and the put does not retrigger")
{
    LoadWp3();
    GameState s = FreshWp3();
    PutW3(s, kWildPair, 1);
    PutW3(s, kHorror, 10, /*sick=*/true);   // 7/7: the entrant
    LibW3(s, kGriselbrand, 101);
    LibW3(s, kHorror, 102);                 // also 14, and the put of either would match a retrigger
    LibW3(s, kRhonas, 103);
    REQUIRE(WildPairCount(s, 0) == 1);
    REQUIRE(WildPairEntrantTotal(s, 10) == 14);
    ResolveWildPairTriggers(s, 0, 10, /*cast_from_hand=*/true);
    CHECK(s.battlefield.size() == 3);       // exactly one fetch (the put creature raises no trigger)
    CHECK(s.players[0].library.size() == 2);
    CHECK(CountOnBoard(s, kRhonas) == 0);
}

TEST_CASE("Wild Pair: no trigger for a non-hand cast, and the decline pin searches nothing")
{
    LoadWp3();
    GameState s = FreshWp3();
    PutW3(s, kWildPair, 1);
    PutW3(s, kHorror, 10, true);
    LibW3(s, kGriselbrand, 101);
    ResolveWildPairTriggers(s, 0, 10, /*cast_from_hand=*/false);
    CHECK(s.battlefield.size() == 2);
    CHECK(s.players[0].library.size() == 1);
    {
        ChampionPins pins({ -2 });   // B6a: the fetch rides the champion stream; -2 = decline
        ResolveWildPairTriggers(s, 0, 10, true);
        CHECK(g_prophets_champion_cursor == 1);   // the ordinal was consumed
    }
    CHECK(s.battlefield.size() == 2);
    CHECK(s.players[0].library.size() == 1);
    // With the deck stamp clear nothing happens at all.
    s.deck_has_wild_pair = false;
    ResolveWildPairTriggers(s, 0, 10, true);
    CHECK(s.battlefield.size() == 2);
}

TEST_CASE("Wild Pair: a rank pin picks that rank among the distinct names")
{
    LoadWp3();
    GameState s = FreshWp3();
    PutW3(s, kWildPair, 1);
    PutW3(s, kRhonas, 10, true);            // 5/5 = 10
    LibW3(s, kRider, 101);
    LibW3(s, kGisela, 102);
    const std::vector<std::string> names = WildPairCandidates(s, 0, 10);
    REQUIRE(names.size() == 2);
    {
        ChampionPins pins({ 1 });   // B6a: champion stream
        ResolveWildPairTriggers(s, 0, 10, true);
    }
    CHECK(CountOnBoard(s, names[1]) == 1);
    CHECK(CountOnBoard(s, names[0]) == 0);
}

TEST_CASE("Wild Pair: two Wild Pairs fetch twice")
{
    LoadWp3();
    GameState s = FreshWp3();
    PutW3(s, kWildPair, 1);
    PutW3(s, kWildPair, 2);
    PutW3(s, kHorror, 10, true);
    LibW3(s, kGriselbrand, 101);
    LibW3(s, kHorror, 102);
    LibW3(s, kRhonas, 103);
    ResolveWildPairTriggers(s, 0, 10, true);
    // Ours: two Wild Pairs, the Horror, and the two fetches (Griselbrand + Horror). The fetched Hunted Horror's ETB
    // also gives the opponent two 3/3 Centaurs, which share the battlefield vector.
    const auto ours = std::count_if(s.battlefield.begin(), s.battlefield.end(),
                                    [](const auto& p) { return p.controller_index == 0; });
    CHECK(ours == 5);
    CHECK(s.battlefield.size() == 7);
    CHECK(s.players[0].library.size() == 1);
    CHECK(s.players[0].library[0].m_name == kRhonas);
}

TEST_CASE("Wild Pair + Dreadnought: the fetched Dreadnought sacrifices the first; one 12/12 stays; LKI for the next")
{
    LoadWp3();
    REQUIRE(Dw3(kDread).params.etb_sacrifice_unless_sac_total_power == 12);
    GameState s = FreshWp3();
    PutW3(s, kWildPair, 1);
    PutW3(s, kWildPair, 2);
    PutW3(s, kDread, 10, true);             // 12/12 = 24: the entrant
    LibW3(s, kDread, 101);
    LibW3(s, kDread, 102);
    // Trigger 1 puts Dreadnought 101, whose own ETB sacrifices 10 (the menu front: a set without itself). Trigger 2 reads
    // 10's LAST-KNOWN total (24) and puts 102, which sacrifices 101.
    ResolveWildPairTriggers(s, 0, 10, true);
    // The caller then fires 10's own ETB: it is gone, so nothing more happens.
    ResolveSacUnlessTotalPowerEtb(s, 0, 10, 12);
    CHECK(CountOnBoard(s, kDread) == 1);
    CHECK_FALSE(OnBoard(s, 10));
    CHECK(OnBoard(s, 102));
    CHECK(s.players[0].library.empty());
    CHECK(s.players[0].graveyard.size() == 2);
}

// ---- 3. PHYREXIAN DREADNOUGHT -------------------------------------------------------------------------------------

TEST_CASE("Dreadnought alone: Hunted Horror + Rhonas (7 + 5) are sacrificed together and it stays")
{
    LoadWp3();
    GameState s = FreshWp3();
    PutW3(s, kHorror, 2);
    PutW3(s, kRhonas, 3);
    PutW3(s, kDread, 10, true);
    ResolveSacUnlessTotalPowerEtb(s, 0, 10, 12);
    CHECK(OnBoard(s, 10));
    CHECK_FALSE(OnBoard(s, 2));
    CHECK_FALSE(OnBoard(s, 3));            // indestructible does not stop a sacrifice
    CHECK(s.players[0].graveyard.size() == 2);
}

TEST_CASE("Dreadnought: under 12 power it is sacrificed; the decline pin sacrifices it even when 12 is reachable")
{
    LoadWp3();
    {
        GameState s = FreshWp3();
        PutW3(s, kRhonas, 3);
        PutW3(s, kDread, 10, true);
        ResolveSacUnlessTotalPowerEtb(s, 0, 10, 12);
        CHECK_FALSE(OnBoard(s, 10));
        CHECK(OnBoard(s, 3));
    }
    {
        GameState s = FreshWp3();
        PutW3(s, kHorror, 2);
        PutW3(s, kRhonas, 3);
        PutW3(s, kDread, 10, true);
        ChampionPins pins({ -2 });
        ResolveSacUnlessTotalPowerEtb(s, 0, 10, 12);
        CHECK_FALSE(OnBoard(s, 10));
        CHECK(OnBoard(s, 2));
        CHECK(OnBoard(s, 3));
    }
}

TEST_CASE("Dreadnought: a Rhonas pump (live power) completes 12 -- the pump-then-cast board")
{
    LoadWp3();
    GameState s = FreshWp3();
    const int h = PutW3(s, kHorror, 2);
    PutW3(s, kDread, 10, true);
    REQUIRE(SacPowerMenu(SacPowerVictimsOnBoard(s, 0, 10), 12).empty());   // 7 alone: forced
    s.battlefield[static_cast<std::size_t>(h)].temp_power_bonus = 4;      // +2/+0 twice
    // 11 < 12 still; a third pump makes 13.
    CHECK(SacPowerMenu(SacPowerVictimsOnBoard(s, 0, 10), 12).empty());
    s.battlefield[static_cast<std::size_t>(h)].temp_power_bonus = 6;
    const std::vector<SacPowerVictim> v = SacPowerVictimsOnBoard(s, 0, 10);
    const std::vector<std::vector<int>> menu = SacPowerMenu(v, 12);
    REQUIRE(menu.size() == 1);
    CHECK(MenuNames(s, v, menu) == std::vector<std::vector<std::string>>{ { kHorror } });
}

TEST_CASE("Dreadnought menu: identical bodies fold, unobservable extras are cut, {itself} alone is the decline")
{
    LoadWp3();
    GameState s = FreshWp3();
    PutW3(s, kHorror, 2);
    PutW3(s, kHorror, 3);                   // identical (both untapped, not new): one class
    PutW3(s, kRhonas, 4);
    PutW3(s, kDread, 10, true);
    const std::vector<SacPowerVictim> v = SacPowerVictimsOnBoard(s, 0, 10);
    REQUIRE(v.size() == 4);
    const std::vector<std::vector<int>> menu = SacPowerMenu(v, 12);
    // {Horror, Horror} (14) and {Horror, Rhonas} (12); never {Horror, Horror, Rhonas} (Rhonas unnecessary), never two
    // copies of {Horror, Rhonas}, never {itself} alone, never {itself, X} (X unnecessary next to its 12).
    CHECK(MenuNames(s, v, menu) == std::vector<std::vector<std::string>>{ { kHorror, kHorror }, { kHorror, kRhonas } });
    // The engine's default order: the least power that could still attack first.
    REQUIRE(menu.size() == 2);
    CHECK(MenuNames(s, v, { menu[0] }) == std::vector<std::vector<std::string>>{ { kHorror, kRhonas } });
}

TEST_CASE("Dreadnought menu: readiness -- a tapped (or new) copy goes before an untapped one of the same name")
{
    LoadWp3();
    GameState s = FreshWp3();
    PutW3(s, kHorror, 2, /*sick=*/false, /*tapped=*/true);
    PutW3(s, kHorror, 3);
    PutW3(s, kRhonas, 4);
    PutW3(s, kDread, 10, true);
    const std::vector<SacPowerVictim> v = SacPowerVictimsOnBoard(s, 0, 10);
    const std::vector<std::vector<int>> menu = SacPowerMenu(v, 12);
    // {tapped Horror, Rhonas} is offered; {untapped Horror, Rhonas} is dominated (keep the copy that can still attack).
    for (const std::vector<int>& o : menu)
    {
        bool rhonas = false, untapped_horror = false, tapped_horror = false;
        for (int p : o)
        {
            const Permanent& q = s.battlefield[static_cast<std::size_t>(v[static_cast<std::size_t>(p)].bf)];
            if (q.card.m_name == kRhonas) { rhonas = true; }
            if (q.card.m_name == kHorror) { (q.tapped ? tapped_horror : untapped_horror) = true; }
        }
        if (rhonas && untapped_horror) { CHECK(tapped_horror); }
    }
    CHECK(menu.size() == 2);   // {both Horrors}, {tapped Horror, Rhonas}
}

TEST_CASE("Dreadnought menu: Ashen Rider's observable death keeps a superset ({itself, Rider}, {Horror, Rider})")
{
    LoadWp3();
    REQUIRE(Dw3(kRider).params.dies_exile_target_permanent > 0);
    GameState s = FreshWp3();
    PutW3(s, kHorror, 2);
    PutW3(s, kRhonas, 3);
    PutW3(s, kRider, 4);
    PutW3(s, kDread, 10, true);
    const std::vector<SacPowerVictim> v = SacPowerVictimsOnBoard(s, 0, 10);
    const std::vector<std::vector<std::string>> names = MenuNames(s, v, SacPowerMenu(v, 12));
    auto has = [&](std::vector<std::string> want)
    {
        std::sort(want.begin(), want.end());
        return std::find(names.begin(), names.end(), want) != names.end();
    };
    CHECK(has({ kHorror, kRhonas }));
    CHECK(has({ kHorror, kRider }));
    CHECK(has({ kDread, kRider }));             // "sacrifice it AND the Rider for its exile" stays a choice
    CHECK_FALSE(has({ kHorror, kRhonas, kRider }));   // Rhonas unnecessary once the Rider rides
    CHECK_FALSE(has({ kDread, kHorror }));      // Horror unnecessary next to its own 12
    CHECK_FALSE(has({ kDread }));               // the decline is not repeated as a menu entry
}

TEST_CASE("Dreadnought: a menu-rank pin picks that set; the sacrifice is simultaneous (both reach the graveyard)")
{
    LoadWp3();
    GameState s = FreshWp3();
    PutW3(s, kHorror, 2);
    PutW3(s, kHorror, 3);
    PutW3(s, kRhonas, 4);
    PutW3(s, kDread, 10, true);
    {
        ChampionPins pins({ 1 });               // rank 1 = {Horror, Horror}
        ResolveSacUnlessTotalPowerEtb(s, 0, 10, 12);
    }
    CHECK(OnBoard(s, 10));
    CHECK(OnBoard(s, 4));
    CHECK(CountOnBoard(s, kHorror) == 0);
    CHECK(s.players[0].graveyard.size() == 2);
}

TEST_CASE("SacrificeCreaturesTogether: every victim leaves, unsorted indices included")
{
    LoadWp3();
    GameState s = FreshWp3();
    const int a = PutW3(s, kHorror, 2);
    PutW3(s, kRhonas, 3);
    const int c = PutW3(s, kGisela, 4);
    SacrificeCreaturesTogether(s, 0, { a, c }, kDread);
    CHECK(s.battlefield.size() == 1);
    CHECK(OnBoard(s, 3));
    CHECK(s.players[0].graveyard.size() == 2);
}

// ---- 4. THE POST-COMBAT DREADNOUGHT CLAUSE + STAMPS -----------------------------------------------------------------

TEST_CASE("Wild Pair's restricted post-combat main no longer opens for a Dreadnought in hand (clause deleted)")
{
    LoadWp3();
    namespace fs = std::filesystem;
    const fs::path root = fs::path(ResolveHeuristicDefaultsPath("decks"));
    const DecisionProvider& wp = SelectDecisionProvider(DeckLoader::LoadFromFile(root / "Wild Pair" / "Wild Pair.cod"));
    REQUIRE(std::string(wp.Name()) == "WildPair");
    GameState s = FreshWp3();
    s.phase = Phase::PostCombatMain;
    Card dn = Dw3(kDread).card;
    dn.m_number = 50;
    s.players[0].hand.push_back(dn);
    PutW3(s, "Forest", 60);
    const int h = PutW3(s, kHorror, 2, false, /*tapped=*/true);   // it attacked
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));                 // 7 < 12
    s.battlefield[static_cast<std::size_t>(h)].temp_power_bonus = 6;   // three Rhonas pumps in main 1: power 13
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));                 // the clause that opened here is gone
    s.battlefield[static_cast<std::size_t>(h)].temp_power_bonus = 0;
    PutW3(s, kRhonas, 3, false, true);
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));                 // 7 + 5: still closed
}

TEST_CASE("the Wild Pair list stamps deck_has_wild_pair and deck_has_sac_power_etb; another deck clears both")
{
    LoadWp3();
    namespace fs = std::filesystem;
    const fs::path root = fs::path(ResolveHeuristicDefaultsPath("decks"));
    {
        const Decklist deck = DeckLoader::LoadFromFile(root / "Wild Pair" / "Wild Pair.cod");
        GameState s;
        GoldFishRunner::StampDeckTraits(s, deck);
        CHECK(static_cast<bool>(s.deck_has_wild_pair));
        CHECK(static_cast<bool>(s.deck_has_sac_power_etb));
        CHECK(static_cast<bool>(s.deck_has_land_search));   // the in-plan pin stream carries the fetch
    }
    {
        const Decklist deck = DeckLoader::LoadFromFile(root / "Storage Lands" / "Storage Lands.cod");
        GameState s;
        GoldFishRunner::StampDeckTraits(s, deck);
        CHECK_FALSE(static_cast<bool>(s.deck_has_wild_pair));
        CHECK_FALSE(static_cast<bool>(s.deck_has_sac_power_etb));
    }
}
