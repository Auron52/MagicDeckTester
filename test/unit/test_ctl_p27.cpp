// Control decks P27 (2026-12-25; docs/design/control-decks-integration-plan-batch5.md §2b): THE CONTROL EXCHANGE CORE,
// engine + goldfish half (Confusion in the Ranks).
//   * ExchangeControl (the primitive W3-CC builds the duel half on): void unless both are on the battlefield under
//     different controllers (CR 701.12b); sick by control (CR 302.6); owners unchanged; projections refused.
//   * FireExchangeWatchersFor (the any-side enter watcher): targets up front by the entrant's controller, re-checked
//     at resolution (CR 608.2b) -- a second trigger is void, or swaps back when it names the same permanent.
//   * Enter routes: OnLandEntered (an artifact land), Treasure creation (E36), the linked-exile return (F6).
//   * ExchangeOutcomeOffers (the search fan's sound outcome fold) and the pin encoding both worlds arm.
//   * E37 (land-Aura mana follows the enchanted land), E47 (the sim key splits owner != controller and control
//     sickness), F6 (Brutal Cathar's linked exile returns under its recorded owner).
// WRITTEN AHEAD WITHOUT A COMPILE (write-ahead batch p27): the integrator's first build is the first run.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/LandPlay.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace
{
const char* const kConfusion = "Confusion in the Ranks";
const char* const kElves     = "Llanowar Elves";
const char* const kDen       = "Ancient Den";
const char* const kForest    = "Forest";
const char* const kIsland    = "Island";
const char* const kRing      = "Sol Ring";
const char* const kPilgrim   = "Deeproot Pilgrimage";
const char* const kWild      = "Wild Growth";

const CardDefinition& P27Def(const std::string& name)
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

int P27Add(GameState& s, const std::string& name, int number, int controller, int owner = -1)
{
    Permanent p;
    p.card = P27Def(name).card;
    p.card.m_number = number;
    p.controller_index = controller;
    p.owner_index = owner < 0 ? controller : owner;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

const Permanent& P27Perm(const GameState& s, int number)
{
    const int i = ExchangeFindByNumber(s, number);
    REQUIRE(i >= 0);
    return s.battlefield[static_cast<std::size_t>(i)];
}

GameState P27State(bool stamped)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.phase = Phase::PreCombatMain;
    // deck_ctl_layers DEFAULTS to 0xFF (an unstamped unit-test state sees every static), so "unstamped" must CLEAR the
    // watcher bit -- a real game stamps it from both lists (CtlLayerBits) and leaves it clear without the card.
    if (stamped) { s.deck_ctl_layers |= GameState::kCtlExchangeWatcher; }
    else { s.deck_ctl_layers = static_cast<std::uint8_t>(s.deck_ctl_layers & ~GameState::kCtlExchangeWatcher); }
    return s;
}

constexpr int kSpawnA = GameState::kFirstOppSpawnNumber + 1;
constexpr int kSpawnB = GameState::kFirstOppSpawnNumber + 2;
}   // namespace

TEST_CASE("P27 Confusion in the Ranks parses its parameter and stamps the exchange watcher")
{
    const CardDefinition& d = P27Def(kConfusion);
    CHECK(d.params.enters_exchange_control_shared_type);
    CHECK((CtlLayerBits(d.params) & GameState::kCtlExchangeWatcher) != 0);
    // Every other card: no bit (byte-identity of the stamp).
    CHECK((CtlLayerBits(P27Def(kElves).params) & GameState::kCtlExchangeWatcher) == 0);
}

TEST_CASE("P27 ExchangeControl swaps controllers, both sick by control, owners and order unchanged")
{
    GameState s = P27State(true);
    P27Add(s, kElves, 11, 0);
    P27Add(s, kElves, kSpawnA, 1);
    s.battlefield[1].skip_next_untap = true;
    CHECK(ExchangeControl(s, 11, kSpawnA, "test"));
    CHECK(s.battlefield[0].card.m_number == 11);        // battlefield order unchanged
    CHECK(P27Perm(s, 11).controller_index == 1);
    CHECK(P27Perm(s, 11).owner_index == 0);
    CHECK(P27Perm(s, kSpawnA).controller_index == 0);
    CHECK(P27Perm(s, kSpawnA).owner_index == 1);
    CHECK(P27Perm(s, 11).gained_control_this_turn);
    CHECK(P27Perm(s, kSpawnA).gained_control_this_turn);
    CHECK_FALSE(P27Perm(s, kSpawnA).skip_next_untap);
}

TEST_CASE("P27 ExchangeControl is void for one controller or a missing permanent; a duel projection exchanges (W3-CC)")
{
    GameState s = P27State(true);
    P27Add(s, kElves, 11, 0);
    P27Add(s, kElves, 12, 0);
    P27Add(s, kElves, GameState::kDuelProjectionBase + 5, 1);
    CHECK_FALSE(ExchangeControl(s, 11, 12, "test"));                 // CR 701.12b: one controller
    CHECK_FALSE(ExchangeControl(s, 11, 999, "test"));                // gone
    CHECK_FALSE(ExchangeControl(s, 11, 11, "test"));                 // itself
    CHECK(P27Perm(s, 11).controller_index == 0);
    CHECK_FALSE(P27Perm(s, 11).gained_control_this_turn);
    // W3-CC closed the deferral seam: the duel channel carries the exchange (test_w3_cc.cpp covers the crossing).
    CHECK(ExchangeControl(s, 11, GameState::kDuelProjectionBase + 5, "test"));
    CHECK(P27Perm(s, 11).controller_index == 1);
    CHECK(P27Perm(s, GameState::kDuelProjectionBase + 5).controller_index == 0);
}

TEST_CASE("P27 unstamped: the watcher is a no-op (byte-identity for every deck without the card)")
{
    GameState s = P27State(false);
    P27Add(s, kConfusion, 20, 0);
    P27Add(s, kElves, 11, 0);
    P27Add(s, kElves, kSpawnA, 1);
    FireExchangeWatchersFor(s, 11);
    CHECK(P27Perm(s, 11).controller_index == 0);
    CHECK(P27Perm(s, kSpawnA).controller_index == 1);
}

TEST_CASE("P27 a creature entering under one Confusion takes the opponent's creature")
{
    GameState s = P27State(true);
    P27Add(s, kConfusion, 20, 0);
    P27Add(s, kElves, 11, 0);
    P27Add(s, kElves, kSpawnA, 1);
    P27Add(s, kForest, 600, 1);   // no shared type with a creature: never a candidate
    FireExchangeWatchersFor(s, 11);
    CHECK(P27Perm(s, 11).controller_index == 1);
    CHECK(P27Perm(s, kSpawnA).controller_index == 0);
    CHECK(P27Perm(s, 600).controller_index == 1);
    CHECK(P27Perm(s, 20).controller_index == 0);
    // The pins are consumed whatever happens.
    CHECK(s.scripted_exchange_entrant == 0);
}

TEST_CASE("P27 two triggers: the second is void after the first exchange, or swaps back on the same target")
{
    // Pinned to two DIFFERENT targets: the first swaps the Elves for A; B is then controlled by the Elves'
    // controller (no longer "another player"), so the second does nothing.
    {
        GameState s = P27State(true);
        P27Add(s, kConfusion, 20, 0);
        P27Add(s, kConfusion, 21, 0);
        P27Add(s, kElves, 11, 0);
        P27Add(s, kElves, kSpawnA, 1);
        P27Add(s, kElves, kSpawnB, 1);
        ArmExchangePins(s, 11, ExchangePinString({ kSpawnA, kSpawnB }));
        CHECK(s.scripted_exchange_entrant == 11);
        FireExchangeWatchersFor(s, 11);
        CHECK(P27Perm(s, 11).controller_index == 1);
        CHECK(P27Perm(s, kSpawnA).controller_index == 0);
        CHECK(P27Perm(s, kSpawnB).controller_index == 1);
    }
    // Pinned to the SAME target twice: the second exchange swaps it back (the reading taken: "another player" is
    // relative to the entrant's CURRENT controller at resolution; listed as a USER question in the handoff).
    {
        GameState s = P27State(true);
        P27Add(s, kConfusion, 20, 0);
        P27Add(s, kConfusion, 21, 0);
        P27Add(s, kElves, 11, 0);
        P27Add(s, kElves, kSpawnA, 1);
        ArmExchangePins(s, 11, ExchangePinString({ kSpawnA, kSpawnA }));
        FireExchangeWatchersFor(s, 11);
        CHECK(P27Perm(s, 11).controller_index == 0);
        CHECK(P27Perm(s, kSpawnA).controller_index == 1);
    }
}

TEST_CASE("P27 Confusion triggers on itself: removed with no opposing enchantment, exchanges with one")
{
    {
        GameState s = P27State(true);
        P27Add(s, kConfusion, 20, 0);
        P27Add(s, kElves, kSpawnA, 1);
        FireExchangeWatchersFor(s, 20);
        CHECK(P27Perm(s, 20).controller_index == 0);
        CHECK(P27Perm(s, kSpawnA).controller_index == 1);
    }
    {
        GameState s = P27State(true);
        P27Add(s, kConfusion, 20, 0);
        P27Add(s, kPilgrim, 600, 1);
        FireExchangeWatchersFor(s, 20);
        CHECK(P27Perm(s, 20).controller_index == 1);
        CHECK(P27Perm(s, 20).owner_index == 0);
        CHECK(P27Perm(s, 600).controller_index == 0);
    }
}

TEST_CASE("P27 an artifact land entering (OnLandEntered) takes a land: all of its types count")
{
    GameState s = P27State(true);
    P27Add(s, kConfusion, 20, 0);
    P27Add(s, kForest, 600, 1);
    P27Add(s, kDen, 12, 0);
    OnLandEntered(s, 0, 12);
    CHECK(P27Perm(s, 12).controller_index == 1);
    CHECK(P27Perm(s, 600).controller_index == 0);
}

TEST_CASE("P27 the passive opponent as the chooser takes the engine front (Q-B5-16 adversarial default)")
{
    GameState s = P27State(true);
    P27Add(s, kConfusion, 20, 0);
    P27Add(s, kElves, 11, 0);     // shares no type with an artifact land
    P27Add(s, kForest, 13, 0);
    P27Add(s, kIsland, 14, 0);
    P27Add(s, kDen, 601, 1);      // the opponent's artifact land enters
    FireExchangeWatchersFor(s, 601);
    // Engine order among lands: ties to the lowest battlefield index -> the Forest.
    CHECK(P27Perm(s, 13).controller_index == 1);
    CHECK(P27Perm(s, 14).controller_index == 0);
    CHECK(P27Perm(s, 601).controller_index == 0);
    CHECK(P27Perm(s, 11).controller_index == 0);
}

TEST_CASE("P27 E36: creating a Treasure runs the exchange watcher")
{
    GameState s = P27State(true);
    P27Add(s, kConfusion, 20, 0);
    P27Add(s, kRing, 602, 1);
    s.next_token_number = 1000;
    CreateTreasureTokens(s, 0, 1, false);
    CHECK(P27Perm(s, 602).controller_index == 0);
    CHECK(P27Perm(s, 1000).controller_index == 1);
    CHECK(P27Perm(s, 1000).owner_index == 0);
}

TEST_CASE("P27 ExchangeOutcomeOffers: identical permanents fold; 'no net exchange' is offered last")
{
    GameState s = P27State(true);
    const int ei = P27Add(s, kDen, 12, 0);
    const int f1 = P27Add(s, kForest, 600, 1);
    const int f2 = P27Add(s, kForest, 601, 1);
    const int is = P27Add(s, kIsland, 602, 1);
    const std::vector<int> legal{ f1, f2, is };
    // One trigger: two outcomes (a Forest, the Island); the second Forest is the same outcome.
    {
        const std::vector<std::string> o = ExchangeOutcomeOffers(s, ei, { legal }, legal);
        REQUIRE(o.size() == 2);
        CHECK(o[0] == "X600");
        CHECK(o[1] == "X602");
    }
    // Two triggers: a Forest, the Island, and "no net exchange" (the same permanent twice: swapped back), last.
    {
        const std::vector<std::string> o = ExchangeOutcomeOffers(s, ei, { legal, legal }, legal);
        REQUIRE(o.size() == 3);
        CHECK(o.back() == "X600,600");
    }
    // The provider-restricted set removes an OUTCOME, never the "no net exchange" one.
    {
        const std::vector<int> only_forests{ f1, f2 };
        const std::vector<std::string> o = ExchangeOutcomeOffers(s, ei, { legal }, only_forests);
        REQUIRE(o.size() == 1);
        CHECK(o[0] == "X600");
    }
    // No legal target anywhere: nothing to offer (the caller publishes the explicit "X").
    CHECK(ExchangeOutcomeOffers(s, ei, { std::vector<int>{} }, {}).empty());
}

TEST_CASE("P27 the pin encoding: round trip, the sentinel and the bare X never arm")
{
    std::array<std::int32_t, 4> t{};
    CHECK(ParseExchangePin("X5,7", t));
    CHECK(t[0] == 5);
    CHECK(t[1] == 7);
    CHECK(t[2] == 0);
    CHECK_FALSE(ParseExchangePin(kExchangeUnresolved, t));
    CHECK_FALSE(ParseExchangePin("X", t));
    CHECK_FALSE(ParseExchangePin("X5,a", t));
    CHECK(ExchangePinString({ 5, 0, 7 }) == "X5,0,7");

    GameState s = P27State(true);
    // Since P27-X the sentinel KEYS its entry with every slot unpinned (the plan's entry stream must not count it as
    // its own; the pick is still the default), so it arms the entrant with zero targets. The bare "X" arms nothing.
    ArmExchangePins(s, 11, kExchangeUnresolved);
    CHECK(s.scripted_exchange_entrant == 11);
    CHECK(s.scripted_exchange_targets[0] == 0);
    ClearExchangePins(s);
    ArmExchangePins(s, 11, "X");
    CHECK(s.scripted_exchange_entrant == 0);
    ArmExchangePins(s, 11, "X9");
    CHECK(s.scripted_exchange_entrant == 11);
    CHECK(s.scripted_exchange_targets[0] == 9);
    ClearExchangePins(s);
    CHECK(s.scripted_exchange_entrant == 0);
    CHECK(s.scripted_exchange_targets[0] == 0);
}

TEST_CASE("P27 E37: a land Aura the opponent controls still adds to the enchanted land its controller taps")
{
    GameState s = P27State(true);
    s.deck_has_land_aura = true;
    P27Add(s, kForest, 13, 0);
    const int wi = P27Add(s, kWild, 30, 1, 0);   // exchanged away: the opponent controls our Wild Growth
    s.battlefield[static_cast<std::size_t>(wi)].aura_attached_to = 13;
    CHECK(LandAuraBonusOfLandUncached(s, P27Perm(s, 13)) == 1);
    // A duel projection on the other side is still cross-side.
    Permanent proj = P27Perm(s, 30);
    proj.card.m_number = GameState::kDuelProjectionBase + 30;
    CHECK(LandAuraCrossSide(proj, P27Perm(s, 13)));
    CHECK_FALSE(LandAuraCrossSide(P27Perm(s, 30), P27Perm(s, 13)));
}

TEST_CASE("P27 E47: the sim key splits owner != controller and control sickness, never merges them")
{
    GameState a = P27State(true);
    P27Add(a, kElves, 11, 0);
    GameState b = a;
    b.battlefield[0].owner_index = 1;              // a stolen Elves
    GameState c = a;
    c.battlefield[0].gained_control_this_turn = true;
    CHECK(TurnSolver::MidTurnStateKeyOf(a) != TurnSolver::MidTurnStateKeyOf(b));
    CHECK(TurnSolver::MidTurnStateKeyOf(a) != TurnSolver::MidTurnStateKeyOf(c));
    GameState a2 = a;                              // value-gated: an unchanged board keeps its key
    CHECK(TurnSolver::MidTurnStateKeyOf(a) == TurnSolver::MidTurnStateKeyOf(a2));
}

TEST_CASE("P27 F6: Brutal Cathar's linked exile returns under its RECORDED owner")
{
    // Owner 1 keeps the exact prior encoding.
    {
        Card c = P27Def(kElves).card;
        c.m_number = 14;
        c.m_is_staged = false;
        c.m_staged_expiry = kLinkedExileBase - 40;
        CHECK(CardIsLinkedExile(c));
        CHECK(LinkedExileSource(c) == 40);
        CHECK(LinkedExileOwner(c) == 1);
    }
    // Owner 0 (our own creature the opponent controlled, exiled by our Cathar): returns to us.
    {
        GameState s = P27State(true);
        Card c = P27Def(kElves).card;
        c.m_number = 14;
        c.m_is_staged = false;
        c.m_staged_expiry = kLinkedExileBase - 40 - kLinkedExileOwn0Offset;
        CHECK(CardIsLinkedExile(c));
        CHECK(LinkedExileSource(c) == 40);
        CHECK(LinkedExileOwner(c) == 0);
        s.exile.push_back(c);
        ReturnOrphanedLinkedExiles(s);   // the source (40) is not on the battlefield
        CHECK(s.exile.empty());
        CHECK(P27Perm(s, 14).controller_index == 0);
        CHECK(P27Perm(s, 14).owner_index == 0);
    }
}

// Integration fix (wip/ctl-integrated; the coordinator's KNOWN NO-GREEDY GAP): a LAND DROP's exchange target is a
// searched land sub-decision. The enumeration makes every exchange OUTCOME its own land option (Plan::land_exchange_pin),
// and the one land-play body both worlds share (PlayLandCore via PlayLandFromHand) arms the pin on the played copy.
TEST_CASE("P27 land drop: every exchange outcome of an artifact land's entry is its own searched land option")
{
    GameState s = P27State(true);
    s.players[0].life = 20;
    s.players[1].life = 20;
    P27Add(s, kConfusion, 20, 0);
    P27Add(s, kForest, 600, 1);
    P27Add(s, kIsland, 601, 1);
    Card den = P27Def(kDen).card;
    den.m_number = 12;
    s.players[0].hand.push_back(den);
    for (int k = 0; k < 10; ++k)
    {
        Card c = P27Def(kForest).card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    std::vector<std::string> pins;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        if (!p.land_decided || p.land_to_play != kDen) { continue; }
        const std::string pin = p.land_exchange_pin.str();
        if (std::find(pins.begin(), pins.end(), pin) == pins.end()) { pins.push_back(pin); }
    }
    std::sort(pins.begin(), pins.end());
    CHECK(pins == std::vector<std::string>{ "X600", "X601" });   // take the Forest / take the Island: both searched

    // The arming path both worlds share: the pinned outcome is the one that happens.
    for (const int want : { 600, 601 })
    {
        GameState g = s;
        LandPlayOptions o;
        o.exchange_pin = "X" + std::to_string(want);
        REQUIRE(PlayLandFromHand(g, 0, P27Def(kDen), o));
        CHECK(P27Perm(g, 12).controller_index == 1);
        CHECK(P27Perm(g, want).controller_index == 0);
        CHECK(P27Perm(g, want == 600 ? 601 : 600).controller_index == 1);
        CHECK(g.scripted_exchange_entrant == 0);   // consumed by the entry
    }

    // No watcher on the battlefield (or an unstamped game): no axis, no pin -- byte-identical drops.
    GameState u = P27State(false);
    u.players[0].hand.push_back(den);
    P27Add(u, kForest, 600, 1);
    for (int k = 0; k < 10; ++k) { Card c = P27Def(kForest).card; c.m_number = 900 + k; u.players[0].library.push_back(c); }
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(u, /*is_pre_combat=*/true))
    { CHECK(p.land_exchange_pin.empty()); }
}

// Owed no-greedy defect (a) (integration, 2026-12-25): a crack-on-play fetchland never stays on the battlefield, so the
// land drop's exchange entry is the FETCHED land's. Under Mycosynth Lattice the fetched Forest is an artifact entrant:
// each (fetch target, outcome) pair is its own searched land option, and the one land-play body (PlayLandCore ->
// FetchExchangeRedirect -> PerformFetch) arms the pin on the fetched copy in both worlds.
TEST_CASE("P27 land drop (a): a crack-on-play fetch's exchange outcomes are the FETCHED land's, each its own option")
{
    const char* const kHeath   = "Windswept Heath";
    const char* const kLattice = "Mycosynth Lattice";
    GameState s = P27State(true);
    s.deck_ctl_layers |= GameState::kCtlLayerArtifact;
    s.players[0].life = 20;
    s.players[1].life = 20;
    P27Add(s, kConfusion, 20, 0);
    P27Add(s, kLattice, 21, 0);
    P27Add(s, kForest, 600, 1);
    P27Add(s, kIsland, 601, 1);
    RefreshTypeStatics(s);
    Card heath = P27Def(kHeath).card;
    heath.m_number = 12;
    s.players[0].hand.push_back(heath);
    for (int k = 0; k < 10; ++k)
    {
        Card c = P27Def(kForest).card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    std::vector<std::string> pins;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        CHECK(p.land_exchange_pin.str() != kExchangeUnresolved);   // no sentinel escapes enumeration
        if (!p.land_decided || p.land_to_play != kHeath || p.fetch_target != kForest) { continue; }
        const std::string pin = p.land_exchange_pin.str();
        if (std::find(pins.begin(), pins.end(), pin) == pins.end()) { pins.push_back(pin); }
    }
    std::sort(pins.begin(), pins.end());
    CHECK(pins == std::vector<std::string>{ "X600", "X601" });   // the FETCHED Forest takes the Forest / the Island

    // The arming path both worlds share: the pin lands on the fetched copy (the first library Forest, 900).
    for (const int want : { 600, 601 })
    {
        GameState g = s;
        LandPlayOptions o;
        o.fetch_target = kForest;
        o.exchange_pin = "X" + std::to_string(want);
        REQUIRE(PlayLandFromHand(g, 0, P27Def(kHeath), o));
        CHECK(P27Perm(g, 900).controller_index == 1);
        CHECK(P27Perm(g, want).controller_index == 0);
        CHECK(P27Perm(g, want == 600 ? 601 : 600).controller_index == 1);
        CHECK(g.scripted_exchange_entrant == 0);   // consumed by the fetched land's entry
    }
}

// Owed no-greedy defect (b) (integration, 2026-12-25): a land that enters AFTER casts meets the board they leave. The
// deferred Karoo (played after the main casts in both worlds) under Lattice: Llanowar Elves enters first and Confusion
// trades it to the opponent, so the Karoo's entry can take the Elves BACK -- an outcome the land-first probe (made
// before any cast) cannot see. The plan carries the sentinel "X?" and the exchange fan re-probes it at the Karoo's
// own entry, in replay order.
TEST_CASE("P27 land drop (b): a land entering after casts is re-probed at its own entry")
{
    const char* const kKaroo   = "Simic Growth Chamber";
    const char* const kLattice = "Mycosynth Lattice";
    GameState s = P27State(true);
    s.deck_ctl_layers |= GameState::kCtlLayerArtifact;
    s.players[0].life = 20;
    s.players[1].life = 20;
    P27Add(s, kConfusion, 20, 0);
    P27Add(s, kLattice, 21, 0);
    P27Add(s, kForest, 30, 0);
    P27Add(s, kForest, 600, 1);
    P27Add(s, kIsland, 601, 1);
    RefreshTypeStatics(s);
    Card karoo = P27Def(kKaroo).card;
    karoo.m_number = 12;
    s.players[0].hand.push_back(karoo);
    Card elves = P27Def(kElves).card;
    elves.m_number = 13;
    s.players[0].hand.push_back(elves);
    for (int k = 0; k < 10; ++k)
    {
        Card c = P27Def(kForest).card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    bool took_elves_back = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        CHECK(p.land_exchange_pin.str() != kExchangeUnresolved);   // no sentinel escapes enumeration
        if (!p.land_decided || p.land_to_play != kKaroo) { continue; }
        const bool casts_elves = std::any_of(p.actions.begin(), p.actions.end(),
                                             [](const Action& a) { return a.card_name == kElves; });
        if (casts_elves && p.land_exchange_pin.str() == "X13") { took_elves_back = true; }
    }
    CHECK(took_elves_back);
}
