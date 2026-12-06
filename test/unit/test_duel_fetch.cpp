// WP21: the USER's fetch ruling in duels (2026-12-06, verbatim: "Fetch-land should be possible to prune in most cases.
// We only need to worry about life if we need the mana this turn, need more colours and are against a deck that
// threatens our life total in the early-mid game."): the ruled prune (ai/duel/DuelProviders.h RuledFetchPrune), its
// wiring through NarrowOnPlayFetch (t_fetch_mode 3) and the opponent profile's pressures_life bit for all 17 decks.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/OpponentProfile.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"

#include <cstdio>
#include <string>
#include <vector>

namespace
{
void LoadCardsWp21()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card CardW(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
GameState FetchBase()
{
    LoadCardsWp21();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 2;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.own_death_live = true;
    s.players[0].library.push_back(CardW("Forest", 900));
    s.players[0].library.push_back(CardW("Plains", 901));
    s.players[0].library.push_back(CardW("Temple Garden", 902));
    return s;
}
void AddLand(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = CardW(name, number);
    p.controller_index = 0;
    s.battlefield.push_back(p);
}
std::vector<std::string> Prune(const GameState& s, bool off_turn, bool pressured)
{
    std::vector<std::string> c{ "Forest", "Plains", "Temple Garden" };
    duelprov::RuledFetchPrune(s, 0, c, off_turn, pressured);
    return c;
}
Decklist LoadDeckWp21(const char* path) { return DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(path)); }
}  // namespace

TEST_CASE("WP21 ruled fetch prune: one target unless the mana is needed now, for a colour a basic lacks, under pressure")
{
    using V = std::vector<std::string>;
    {   // (b) both colours missing (Sterling Grove {G}{W}, no land): only all three conditions keep the whole fan
        GameState s = FetchBase();
        s.players[0].hand.push_back(CardW("Sterling Grove", 70));
        CHECK(Prune(s, false, true) == V{ "Forest", "Plains", "Temple Garden" });   // (a)(b)(c): searched
        CHECK(Prune(s, false, false) == V{ "Temple Garden" });                       // no pressure: most colours
        CHECK(Prune(s, true, true) == V{ "Temple Garden" });                         // not needed now: most colours
        CHECK(Prune(s, true, false) == V{ "Temple Garden" });
    }
    {   // (b) false: only green is missing (Utopia Sprawl) and a Forest gives it -> the basic, pressured or not
        GameState s = FetchBase();
        s.players[0].hand.push_back(CardW("Utopia Sprawl", 71));
        CHECK(Prune(s, false, true) == V{ "Forest" });
        CHECK(Prune(s, false, false) == V{ "Forest" });
        CHECK(Prune(s, true, true) == V{ "Temple Garden" });                         // ...but the end-step crack: most colours
    }
    {   // (b) false: a Forest on the battlefield, white missing (Idyllic Tutor {2}{W}) -> Plains
        GameState s = FetchBase();
        AddLand(s, "Forest", 80);
        s.players[0].hand.push_back(CardW("Idyllic Tutor", 72));
        CHECK(Prune(s, false, true) == V{ "Plains" });
    }
    {   // nothing missing: a basic (the provider's first)
        GameState s = FetchBase();
        AddLand(s, "Temple Garden", 81);
        s.players[0].hand.push_back(CardW("Sterling Grove", 73));
        CHECK(Prune(s, false, true) == V{ "Forest" });
    }
    {   // the hybrid {W/U}{W/U} of Enchanted Evening is met by Plains and by Temple Garden: no colour a basic lacks
        GameState s = FetchBase();
        AddLand(s, "Forest", 82);
        s.players[0].hand.push_back(CardW("Enchanted Evening", 74));
        CHECK(Prune(s, false, true) == V{ "Plains" });
    }
    {   // a single target is left alone; no basic among the targets -> the most-colours land
        GameState s = FetchBase();
        std::vector<std::string> one{ "Forest" };
        duelprov::RuledFetchPrune(s, 0, one, false, true);
        CHECK(one == V{ "Forest" });
        std::vector<std::string> nb{ "Sunpetal Grove", "Temple Garden" };
        duelprov::RuledFetchPrune(s, 0, nb, false, false);
        CHECK(nb.size() == 1);
    }
}

TEST_CASE("WP21 ruled fetch prune: wired through NarrowOnPlayFetch for a duel provider only (t_fetch_mode 3)")
{
    LoadCardsWp21();
    const Decklist ee = LoadDeckWp21("decks/Enchanted Evening/Enchanted Evening.cod");
    const DecisionProvider& ee_gold = DetectDecisionProvider(ee);
    duelprov::OpponentProfile calm, burn;
    burn.pressures_life = true;
    const DecisionProvider* d_calm = duelprov::DuelProviderFor(ee_gold, calm);
    const DecisionProvider* d_burn = duelprov::DuelProviderFor(ee_gold, burn);
    REQUIRE(d_calm != nullptr);
    REQUIRE(d_burn != nullptr);
    const CardDefinition* heath = CardDatabase::Instance().Lookup("Windswept Heath");
    REQUIRE(heath != nullptr);
    GameState s = FetchBase();
    s.players[0].hand.push_back(CardW("Sterling Grove", 75));
    const bool ll0 = duelhook::t_land_life;
    const int fm0 = duelhook::t_fetch_mode;
    duelhook::t_land_life = true;
    duelhook::t_fetch_mode = 3;
    auto narrow = [&](const DecisionProvider* p, bool off)
    {
        s.m_provider = p;
        std::vector<std::string> c{ "Forest", "Plains", "Temple Garden" };
        duelhook::t_fetch_off_turn = off;
        NarrowOnPlayFetch(s, 0, *heath, c);
        duelhook::t_fetch_off_turn = false;
        return c.size();
    };
    CHECK(narrow(d_burn, false) == 3);    // pressured, both colours missing, needed now: searched
    CHECK(narrow(d_calm, false) == 1);    // not pressured
    CHECK(narrow(d_burn, true) == 1);     // the end-of-opponent's-turn crack
    CHECK(narrow(&ee_gold, false) == 3);  // a goldfish provider on a duel thread: the hook's default, no prune
    duelhook::t_land_life = ll0;
    duelhook::t_fetch_mode = fm0;
}

TEST_CASE("WP21 opponent profile: pressures_life of the 17 duel decks")
{
    LoadCardsWp21();
    struct Want { const char* path; bool pressure; };
    const Want want[] = {
        { "decks/Enchanted Evening/Enchanted Evening.cod",         false },
        { "decks/1 Drop Burn/1 Drop Burn.cod",                     true },
        { "decks/Anti-Lifegain/Anti-Lifegain.cod",                 false },
        { "decks/Breaching Dragonstorm/Breaching Dragonstorm.cod", false },
        { "decks/Burn/Burn.txt",                                   true },
        { "decks/Creature Giving/Creature Giving.cod",             true },
        { "decks/Critter Lifegain/Critter Lifegain.cod",           true },
        { "decks/Dragons/Dragons.cod",                             false },
        { "decks/Giants/Giants.cod",                               false },
        { "decks/Landfall Elementals/Landfall Elementals.cod",     false },
        { "decks/Merfolk/Merfolk.cod",                             true },
        { "decks/Mill/Mill.cod",                                   false },
        { "decks/Modern RW Burn/Modern RW Burn.cod",               true },
        { "decks/Prevent Damage/Prevent Damage.cod",               true },
        { "decks/Spirits/Spirits.cod",                             true },
        { "decks/Stompy Surprise/Stompy Surprise.cod",             false },
        { "decks/Unpredictable Cyclone/Unpredictable Cyclone.cod", false },
    };
    for (const Want& w : want)
    {
        CAPTURE(w.path);
        const Decklist deck = LoadDeckWp21(w.path);
        const duelprov::OpponentProfile p = duelprov::DeriveOpponentProfile(
            deck, duelprov::DuelProviderFor(DetectDecisionProvider(deck), duelprov::OpponentProfile{}));
        std::printf("[wp21-pressure] %-55s pressure=%d cards=%d\n", w.path, p.pressures_life ? 1 : 0,
                    p.life_pressure_cards);
        CHECK(p.pressures_life == w.pressure);
    }
}
