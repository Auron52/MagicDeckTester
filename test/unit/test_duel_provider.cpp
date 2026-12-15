// DUEL PROVIDER SCAFFOLD (docs/design/duel-provider.md B; duel-audit-round2.md WP11): the per-deck duel classes, their
// selection, the per-matchup OPPONENT PROFILE, and that the empty classes play exactly as the goldfish providers.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/OpponentProfile.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "duel/DuelRunner.h"

#include <cstdio>
#include <memory>
#include <string>
#include <typeinfo>
#include <vector>

namespace
{
void EnsureCardsLoadedDp()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

struct GauntletDeck { const char* path; const char* provider; };
// EE and the 16-deck gauntlet (duel-audit-round2.md): the deck file and the goldfish provider it routes to.
const std::vector<GauntletDeck>& Gauntlet()
{
    static const std::vector<GauntletDeck> g = {
        { "decks/Enchanted Evening/Enchanted Evening.cod",         "EnchantedEvening" },
        { "decks/1 Drop Burn/1 Drop Burn.cod",                     "OneDropBurn" },
        { "decks/Anti-Lifegain/Anti-Lifegain.cod",                 "AntiLifegain" },
        { "decks/Breaching Dragonstorm/Breaching Dragonstorm.cod", "BreachingDragonstorm" },
        { "decks/Burn/Burn.txt",                                   "Burn" },
        { "decks/Creature Giving/Creature Giving.cod",             "CreatureGiving" },
        { "decks/Critter Lifegain/Critter Lifegain.cod",           "CritterLifegain" },
        { "decks/Dragons/Dragons.cod",                             "Dragons" },
        { "decks/Giants/Giants.cod",                               "Giants" },
        { "decks/Landfall Elementals/Landfall Elementals.cod",     "LandfallElementals" },
        { "decks/Merfolk/Merfolk.cod",                             "Merfolk" },
        { "decks/Mill/Mill.cod",                                   "Mill" },
        { "decks/Modern RW Burn/Modern RW Burn.cod",               "ModernRwBurn" },
        { "decks/Prevent Damage/Prevent Damage.cod",               "PreventDamage" },
        { "decks/Spirits/Spirits.cod",                             "Spirits" },
        { "decks/Stompy Surprise/Stompy Surprise.cod",             "Stompy" },
        { "decks/Unpredictable Cyclone/Unpredictable Cyclone.cod", "Cyclone" },
    };
    return g;
}

Decklist Load(const char* path) { return DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(path)); }

// The profile an opponent would see of `deck` (its own duel class names its lock pieces).
duelprov::OpponentProfile ProfileOf(const Decklist& deck)
{
    const DecisionProvider& gold = DetectDecisionProvider(deck);
    return duelprov::DeriveOpponentProfile(deck, duelprov::DuelProviderFor(gold, duelprov::OpponentProfile{}));
}
}  // namespace

TEST_CASE("Duel provider: every gauntlet deck has a duel class that keeps the goldfish provider's identity")
{
    EnsureCardsLoadedDp();
    // WP22 X1: every provider class has a duel class (17 gauntlet + the rest; test_duel_wp22.cpp checks each).
    CHECK(duelprov::RegisteredDuelClasses() == static_cast<int>(AllDecisionProviderInstances().size()));
    const Decklist ee = Load("decks/Enchanted Evening/Enchanted Evening.cod");
    for (const GauntletDeck& g : Gauntlet())
    {
        CAPTURE(g.path);
        const Decklist deck = Load(g.path);
        const DecisionProvider& gold = DetectDecisionProvider(deck);
        CHECK(std::string(gold.Name()) == g.provider);
        CHECK(!gold.IsDuelProvider());
        CHECK(gold.DuelOpponent() == nullptr);
        CHECK(gold.DuelMulliganKey() == "goldfish");
        duelprov::OpponentProfile seen;
        const DecisionProvider& dprov = duelprov::SelectDuelProvider(gold, ee, DetectDecisionProvider(ee), &seen);
        REQUIRE(dprov.IsDuelProvider());
        CHECK(&dprov != &gold);
        CHECK(typeid(dprov) != typeid(gold));
        CHECK(std::string(dprov.Name()) == gold.Name());                      // Name()-keyed sites see the deck
        CHECK(std::string(dprov.DuelName()) == std::string(g.provider) + "Duel");
        REQUIRE(dprov.DuelOpponent() != nullptr);
        CHECK(*dprov.DuelOpponent() == seen);
        // A class whose play reads the opponent profile appends its bits (WP16: Giants, Stompy, LFE).
        CHECK(dprov.DuelMulliganKey().rfind(std::string("duel:") + g.provider + "Duel", 0) == 0);
        // Same matchup -> the same interned instance; another opponent profile -> another instance.
        CHECK(&duelprov::SelectDuelProvider(gold, ee, DetectDecisionProvider(ee)) == &dprov);
    }
    // A provider with no duel class falls back to itself. Since WP22 X1 every routed provider has one, so the
    // fallback is exercised with a provider type the registry cannot know.
    struct UnregisteredProvider final : GenericProvider { const char* Name() const override { return "Unregistered"; } };
    const UnregisteredProvider unreg;
    CHECK(duelprov::DuelProviderFor(unreg, duelprov::OpponentProfile{}) == nullptr);
    CHECK(&duelprov::SelectDuelProvider(unreg, ee, DetectDecisionProvider(ee)) == &unreg);
    // ModernRwBurn derives from AntiLifegain but gets its OWN duel class (exact-type registry).
    const Decklist mrw = Load("decks/Modern RW Burn/Modern RW Burn.cod");
    const DecisionProvider* mrw_duel = duelprov::DuelProviderFor(DetectDecisionProvider(mrw), duelprov::OpponentProfile{});
    REQUIRE(mrw_duel != nullptr);
    CHECK(std::string(mrw_duel->DuelName()) == "ModernRwBurnDuel");
    CHECK(dynamic_cast<const AntiLifegainProvider*>(mrw_duel) != nullptr);   // the goldfish dynamic_casts still hold
}

TEST_CASE("Duel provider: the opponent profile of each gauntlet deck, from its decklist card data")
{
    EnsureCardsLoadedDp();
    for (const GauntletDeck& g : Gauntlet())
    {
        const duelprov::OpponentProfile p = ProfileOf(Load(g.path));
        std::printf("[opp-profile] %-22s %s\n", g.provider, p.Describe().c_str());
    }
    struct Want { const char* path; bool sw, ex, sm, ae; };
    // Hand-derived from the lists (OpponentProfile.h thresholds); each line says why.
    const Want want[] = {
        // Wave + Opalescence; O-Ring + Wave exile; Opalescence bodies mostly MV >= 3 (5 small of 22); lock pieces.
        { "decks/Enchanted Evening/Enchanted Evening.cod",         true,  true,  false, true },
        // Pyroclasm; no exile; every Giant has toughness >= 3; 6 artifacts.
        { "decks/Giants/Giants.cod",                               true,  false, false, false },
        // nothing sweeps or exiles; 21 of 30 creatures are 1/1 or x/2 elves; 5 artifacts / enchantments.
        { "decks/Stompy Surprise/Stompy Surprise.cod",             false, false, true,  false },
        // Reverent Silence is an ENCHANTMENT sweeper only; Swords exiles; 12 of 16 small; Aria + Remedy = 8.
        { "decks/Anti-Lifegain/Anti-Lifegain.cod",                 false, true,  true,  true },
        // Ajani's 0 is a one-sided exile wipe; Unexpectedly Absent tucks; small critters; 3 enchantment creatures.
        { "decks/Critter Lifegain/Critter Lifegain.cod",           true,  true,  true,  false },
        // Rolling Earthquake + Pyrohemia; no exile; no creature below toughness 3; Manabarbs + Spellshock + Pyrohemia.
        { "decks/Prevent Damage/Prevent Damage.cod",               true,  false, false, true },
        // Toxic Deluge not implemented yet (WP13); Ulamog's cast trigger exiles; big bodies; Cyclone is the engine.
        { "decks/Unpredictable Cyclone/Unpredictable Cyclone.cod", false, true,  false, true },
        // Massacre Wurm's -2/-2; no exile; Wardens / Birds / Priests; Defense of the Heart is the combo piece.
        { "decks/Creature Giving/Creature Giving.cod",             true,  false, true,  true },
        // Counterspells, Fatal Push and Drown in the Loch (destroy, not exile); 4 of 8 creatures are Hedron Crabs (toughness 2); no artifacts.
        { "decks/Mill/Mill.cod",                                   false, false, true,  false },
    };
    for (const Want& w : want)
    {
        CAPTURE(w.path);
        const duelprov::OpponentProfile p = ProfileOf(Load(w.path));
        CHECK(p.has_sweepers == w.sw);
        CHECK(p.exile_removal == w.ex);
        CHECK(p.small_creatures == w.sm);
        CHECK(p.relies_on_art_ench == w.ae);
    }
    // The evidence behind EE's bits.
    const duelprov::OpponentProfile ee = ProfileOf(Load("decks/Enchanted Evening/Enchanted Evening.cod"));
    CHECK(ee.wave_opal_pair);
    CHECK(ee.creature_sweepers == 0);
    CHECK(ee.exile_removal_cards == 5);   // 1 Oblivion Ring + 4 Parallax Wave
    CHECK(ee.lock_pieces == 12);          // 4 Opalescence + 4 Enchanted Evening + 4 Parallax Wave
}

TEST_CASE("Duel provider: duel classes whose hooks are inert preserve the duel outcome and state")
{
    EnsureCardsLoadedDp();
    // WP16: Giants' duel class now reads its opponent (Pyroclasm is live vs Stompy's small elves), so B is Mill, whose
    // class is still empty; Stompy's WP16 hook (Vaultborn vs exile_removal) is inert vs Mill (no exile removal).
    const Decklist da = Load("decks/Stompy Surprise/Stompy Surprise.cod");
    // Merfolk has no active duel hook at this integration point.
    const Decklist db = Load("decks/Merfolk/Merfolk.cod");
    const DecisionProvider& ga = DetectDecisionProvider(da);
    const DecisionProvider& gb = DetectDecisionProvider(db);
    const DecisionProvider& pa = duelprov::SelectDuelProvider(ga, db, gb);
    const DecisionProvider& pb = duelprov::SelectDuelProvider(gb, da, ga);
    REQUIRE(pa.IsDuelProvider());
    REQUIRE(pb.IsDuelProvider());
    auto prof = std::make_shared<const MulliganProfile>(MulliganProfile::DefaultProfile());
    auto run = [&](bool duel_prov, const std::string& key)
    {
        duel::DuelConfig c;
        c.a.name = "A"; c.a.deck = &da; c.a.profile = prof; c.a.depth = 1; c.a.budget_ms = 5; c.a.seed = 104;
        c.b.name = "B"; c.b.deck = &db; c.b.profile = prof; c.b.depth = 1; c.b.budget_ms = 5; c.b.seed = 205;
        c.a.race = c.b.race = true;
        if (duel_prov) { c.a.provider = &pa; c.b.provider = &pb; }
        c.a.share_key = key.empty() ? "" : "A" + key;
        c.b.share_key = key.empty() ? "" : "B" + key;
        c.game_index = 0;
        c.max_turns = 15;
        c.job = "unit-dp";
        const char* route = duel_prov ? (key.empty() ? "duel" : "duel-shared") : "gold";
        const auto state_line = [](const GameState& s)
        {
            std::string out = "life=" + std::to_string(s.players[0].life) + " hand=";
            for (const Card& c : s.players[0].hand)
            { out += std::to_string(c.m_number) + ":" + c.m_name.str() + ","; }
            out += " bf=";
            for (const Permanent& p : s.battlefield)
            {
                if (p.controller_index == 0)
                { out += std::to_string(p.card.m_number) + ":" + p.card.m_name.str() + (p.tapped ? "t," : ","); }
            }
            out += " gy=";
            for (const Card& c : s.players[0].graveyard)
            { out += std::to_string(c.m_number) + ":" + c.m_name.str() + ","; }
            return out;
        };
        c.on_half_turn = [route, state_line](int round, bool a_moved, const GameState& a, const GameState& b,
                                 const std::string& ad, const std::string& bd)
        {
            const std::string as = state_line(a), bs = state_line(b);
            std::fprintf(stderr, "[provider-fixture-diag] route=%s round=%d side=%c a_state=%s b_state=%s A{%s} B{%s}\n",
                         route, round, a_moved ? 'A' : 'B', ad.c_str(), bd.c_str(), as.c_str(), bs.c_str());
        };
        std::fprintf(stderr, "[provider-fixture-diag] route=%s begin\n", route);
        const duel::DuelResult result = duel::RunDuel(c);
        std::fprintf(stderr, "[provider-fixture-diag] route=%s winner=%d round=%d a_log=%llu b_log=%llu\n",
                     route, result.winner, result.round,
                     static_cast<unsigned long long>(result.a_digest),
                     static_cast<unsigned long long>(result.b_digest));
        return result;
    };
    const duel::DuelResult gold = run(false, "");
    const duel::DuelResult dpr = run(true, "");
    CHECK(gold.winner == dpr.winner);
    CHECK(gold.round == dpr.round);
    CHECK(gold.a_digest == dpr.a_digest);
    CHECK(gold.b_digest == dpr.b_digest);
    // Provider-specific search can visit a different number of nodes while preserving the played states.
    CHECK(gold.units > 0);
    CHECK(dpr.units > 0);
    // The shared-mulligan route re-stamps this duel's instance on the copied state: same game again.
    const duel::DuelResult shared1 = run(true, "|unit-dp|prov=duel");
    const duel::DuelResult shared2 = run(true, "|unit-dp|prov=duel");
    CHECK(shared2.a_cost.mull == 2);
    CHECK(shared1.a_digest == gold.a_digest);
    CHECK(shared2.a_digest == gold.a_digest);
    CHECK(shared2.b_digest == gold.b_digest);
}
