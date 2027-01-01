// s12fix-tiefix (logs/duel/s12fix-tiefix.md; set 11 fix queue items 17 and 15).
//   * item 17, ST1: Stompy declares its own threat tiers (StompyDuel::ThreatTier, MTG_DUEL_STOMPY_THREAT, DEFAULT ON),
//     read by the opponent's removal ORDER (DuelBase OrderByThreat). S11__EE__Stompy__00 seq 23's board: Priest of
//     Titania leads the one-drop elves (the two identical elves tie on the tier); Archdruid leads Priest;
//     a resolved Craterhoof's body ranks below a fatty but above a dork; Elderscale Wurm goes first while the remover races.
//   * item 15: the land-swap twin (lifetwin::LandSwapTwins, MTG_NCK_LAND_SWAP, DEFAULT ON) on S11__MBurn__EE__00 seq 31's
//     board (EE at 11 life: Temple Garden + Forest out; O-Ring, Presence, two Forests, Wooded Foothills, Utopia Sprawl and
//     Windswept Heath in hand). A Wooded Foothills leader gets the basic Forest making the same plays as its swap (never the
//     Heath, which costs as much life); with the lever off nothing is offered. The int13k-a replay of that game no longer
//     reaches the board (it diverges at EE's T1), so this fixture is the check.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/LifeTwin.h"
#include "ai/NcK.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "cards/CardDatabase.h"
#include "core/EnvFlags.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"

#include <algorithm>
#include <cstdlib>
#include <deque>
#include <string>
#include <vector>

namespace
{
const CardDefinition& TfDef(const std::string& name)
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
Card TfCard(const std::string& name, int number)
{
    Card c = TfDef(name).card;
    c.m_number = number;
    return c;
}
int TfPut(GameState& s, const std::string& name, int number, int controller, bool tapped = false)
{
    Permanent p;
    p.card = TfCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
const Decklist& TfDeck(const std::string& path)
{
    static std::deque<std::pair<std::string, Decklist>> cache;
    for (const auto& e : cache) { if (e.first == path) { return e.second; } }
    TfDef("Forest");
    cache.emplace_back(path, DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(path)));
    return cache.back().second;
}
const char* const kEE     = "decks/Enchanted Evening/Enchanted Evening.cod";
const char* const kStompy = "decks/Stompy Surprise/Stompy Surprise.cod";
// Stompy's duel class (the tier owner) and EE's duel class facing Stompy (the remover; its profile's threat_owner is
// Stompy's duel class, as in a real duel).
const DecisionProvider& StompyOwner()
{
    const DecisionProvider* d = duelprov::DuelProviderFor(DetectDecisionProvider(TfDeck(kStompy)), duelprov::OpponentProfile{});
    REQUIRE(d != nullptr);
    return *d;
}
const DecisionProvider& EeVsStompy()
{
    const Decklist& o = TfDeck(kStompy);
    return duelprov::SelectDuelProvider(DetectDecisionProvider(TfDeck(kEE)), o, DetectDecisionProvider(o));
}
int Tier(const GameState& s, int idx)
{
    ThreatCtx ctx;
    return StompyOwner().ThreatTier(s, idx, ctx);
}
// The remover (EE) is player 0; Stompy's permanents are player 1's.
GameState Remover(int turn)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = turn;
    s.players[0].life = s.players[1].life = 20;
    return s;
}

// A portable set / unset of one variable for the scope (restores the prior value).
struct TfEnvScope
{
    const char* key;
    bool had;
    std::string prior;
    TfEnvScope(const char* k, const char* value) : key(k)
    {
        const char* old = std::getenv(key);
        had = old != nullptr;
        prior = old ? old : "";
        Set(value);
    }
    ~TfEnvScope() { Set(had ? prior.c_str() : nullptr); }
    void Set(const char* value) const
    {
#ifdef _WIN32
        _putenv_s(key, value ? value : "");
#else
        if (value) { setenv(key, value, 1); }
        else { unsetenv(key); }
#endif
    }
};
}  // namespace

TEST_CASE("s12fix-tiefix item 17: Stompy's threat tiers on S11__EE__Stompy__00 seq 23 (Priest above the one-drop elves)")
{
    REQUIRE(std::string(StompyOwner().DuelName()) == "StompyDuel");
    GameState s = Remover(2);
    TfPut(s, "Forest", 20, 0);
    TfPut(s, "Forest", 19, 0);
    const int f15  = TfPut(s, "Forest", 915, 1, true);
    const int fynd = TfPut(s, "Fyndhorn Elves", 930, 1, true);
    TfPut(s, "Forest", 922, 1, true);
    const int llan = TfPut(s, "Llanowar Elves", 934, 1);
    const int pri  = TfPut(s, "Priest of Titania", 942, 1);
    // Early game, no fatty: the mana is T1; Priest above the dorks, the two identical dorks tied, lands T3.
    CHECK(Tier(s, pri) == 3 * DecisionProvider::kThreatTierStep + 15);
    CHECK(Tier(s, llan) == 3 * DecisionProvider::kThreatTierStep + 5);
    CHECK(Tier(s, llan) == Tier(s, fynd));
    CHECK(Tier(s, f15) == 1 * DecisionProvider::kThreatTierStep);
    // EE's Oblivion Ring target ORDER (DuelBase::EtbExileNonlandTargets): Priest first, then the elves (inside one tier
    // the generic RemovalValue breaks the tie: the untapped Llanowar before the tapped Fyndhorn); nothing removed.
    const std::vector<int> legal = { fynd, llan, pri };
    const std::vector<int> out = EeVsStompy().EtbExileNonlandTargets(s, 0, legal);
    REQUIRE(out.size() == legal.size());
    CHECK(out[0] == pri);
    CHECK(out[1] == llan);
    CHECK(out[2] == fynd);
    // Archdruid (the Elf lord and mana) above Priest.
    const int arch = TfPut(s, "Elvish Archdruid", 907, 1);
    CHECK(Tier(s, arch) > Tier(s, pri));
    // Later in the game with 5+ sources and no fatty: Priest and Archdruid drop to T2, still above the dorks.
    s.turn_number = 6;
    TfPut(s, "Forest", 926, 1);
    CHECK(Tier(s, arch) == 2 * DecisionProvider::kThreatTierStep + 60);
    CHECK(Tier(s, pri) == 2 * DecisionProvider::kThreatTierStep + 55);
    CHECK(Tier(s, llan) == 2 * DecisionProvider::kThreatTierStep + 20);
}

TEST_CASE("s12fix-tiefix item 17: a fatty leads a resolved Craterhoof, which leads a dork; Elderscale first while EE races")
{
    GameState s = Remover(6);
    const int hoof = TfPut(s, "Craterhoof Behemoth", 901, 1);
    const int vault = TfPut(s, "Vaultborn Tyrant", 902, 1);
    const int llan = TfPut(s, "Llanowar Elves", 903, 1);
    // The generic order (RemovalValue: mana value) would put the Hoof (MV 8) above Vaultborn (MV 7).
    const std::vector<int> out = EeVsStompy().EtbExileNonlandTargets(s, 0, { hoof, llan, vault });
    REQUIRE(out.size() == 3);
    CHECK(out[0] == vault);
    CHECK(out[1] == hoof);
    CHECK(out[2] == llan);

    // Elderscale Wurm vs Ghalta. Stompy at 20, EE with a 4-power body: 20 > 7 + 4, no race: by power (Ghalta 12 first).
    GameState r = Remover(6);
    const int elder = TfPut(r, "Elderscale Wurm", 910, 1);
    const int ghalta = TfPut(r, "Ghalta, Stampede Tyrant", 911, 1);
    Permanent body;
    body.card = TfCard("Vaultborn Tyrant", 50);   // any creature: 6 power
    body.controller_index = body.owner_index = 0;
    r.battlefield.push_back(body);
    CHECK(Tier(r, ghalta) > Tier(r, elder));
    // Stompy at 13 <= 7 + 6: EE is racing, and the Wurm's floor at 7 stops that clock: T0.
    r.players[1].life = 13;
    CHECK(Tier(r, elder) == 4 * DecisionProvider::kThreatTierStep + 20);
    CHECK(Tier(r, elder) > Tier(r, ghalta));
}

TEST_CASE("s12fix-tiefix item 15: the land-swap twin on S11__MBurn__EE__00 seq 31 (a Foothills leader gets the Forest)")
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.phase = Phase::PreCombatMain;
    s.step = Step::MainPhase;
    s.players[0].life = 11;
    s.players[1].life = 20;
    TfPut(s, "Temple Garden", 41, 0);
    TfPut(s, "Forest", 19, 0);
    // Burn's board (numbers kept clear of EE's).
    TfPut(s, "Mountain", 929, 1, true);
    TfPut(s, "Monastery Swiftspear", 925, 1, true);
    TfPut(s, "Mountain", 930, 1, true);
    TfPut(s, "Monastery Swiftspear", 926, 1, true);
    for (const auto& h : std::vector<std::pair<const char*, int>>{ { "Oblivion Ring", 25 }, { "Enchantress's Presence", 8 },
                                                                   { "Forest", 17 }, { "Forest", 18 },
                                                                   { "Wooded Foothills", 58 }, { "Utopia Sprawl", 45 },
                                                                   { "Windswept Heath", 53 } })
    { s.players[0].hand.push_back(TfCard(h.first, h.second)); }
    s.players[0].graveyard.push_back(TfCard("Wooded Foothills", 57));
    std::vector<Card> lib = { TfCard("Forest", 60), TfCard("Plains", 61), TfCard("Temple Garden", 62), TfCard("Forest", 63) };
    s.players[0].library.assign(lib.begin(), lib.end());

    const int foothills_life = TfDef("Wooded Foothills").params.land_search_activation_life_cost;
    REQUIRE(foothills_life > 0);
    REQUIRE(TfDef("Windswept Heath").params.land_search_activation_life_cost >= foothills_life);

    // Every Foothills plan that casts something is a leader shape of seq 31 (all 7 candidates were Foothills lines).
    std::vector<TurnSolver::Plan> leaders;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        if (!p.land_decided || p.land_to_play != "Wooded Foothills") { continue; }
        const bool casts = std::any_of(p.actions.begin(), p.actions.end(),
                                       [](const Action& a) { return a.kind == Action::Kind::CastFromHand; });
        if (casts) { leaders.push_back(p); }
    }
    REQUIRE_FALSE(leaders.empty());

    int with_forest = 0, sprawl_leaders = 0, sprawl_with_forest = 0;
    for (const TurnSolver::Plan& P : leaders)
    {
        const bool sprawl = std::any_of(P.actions.begin(), P.actions.end(), [](const Action& a)
        { return a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Utopia Sprawl"; });
        sprawl_leaders += sprawl ? 1 : 0;
        const std::vector<nck::LandSwapCand> twins = lifetwin::LandSwapTwins(s, P, foothills_life, true);
        for (const nck::LandSwapCand& t : twins)
        {
            CHECK(t.plan.land_to_play != "Windswept Heath");   // a fetch costing as much life is never a swap
            CHECK(t.plan.land_to_play != "Wooded Foothills");  // nor the leader's own land choice
            CHECK(lifetwin::SpellsKey(t.plan, s) == lifetwin::SpellsKey(P, s));
        }
        if (!twins.empty() && twins[0].plan.land_to_play == "Forest" && twins[0].rank == 0)
        {
            ++with_forest;
            sprawl_with_forest += sprawl ? 1 : 0;
            // One plan per land group: the two Forests in hand are one group.
            int forests = 0;
            for (const nck::LandSwapCand& t : twins) { forests += t.plan.land_to_play == "Forest" ? 1 : 0; }
            CHECK(forests == 1);
        }
    }
    CHECK(with_forest > 0);
    if (sprawl_leaders > 0) { CHECK(sprawl_with_forest > 0); }

    // The lever OFF: the swap offers nothing, so the vote scores only the Foothills lines (the set-11 seq 31 shape).
    {
        TfEnvScope off("MTG_NCK_LAND_SWAP", "0");
        CHECK_FALSE(lifetwin::LandSwapOn());
        for (const TurnSolver::Plan& P : leaders) { CHECK(lifetwin::LandSwapTwins(s, P, foothills_life, true).empty()); }
    }
    CHECK(lifetwin::LandSwapOn());
    // A leader that cost no life has no swap.
    CHECK(lifetwin::LandSwapTwins(s, leaders.front(), 0, true).empty());
}
