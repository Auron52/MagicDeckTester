// Control decks P27-X (2026-12-25): Confusion in the Ranks' EXCHANGE ENTRY STREAM -- the NO-GREEDY close-out of every
// exchange entry that is neither a pinned cast (Action::exchange_pin) nor a pinned land drop (Plan::land_exchange_pin).
//   * Plan::exchange_entry_pins: [entrant, slot0..3] per entry in replay order, consumed by FireExchangeWatchersFor
//     through ExchangeEntryStreamTake (identity-checked, homed on the applying GameState, the active player's choices
//     only), installed by ExchangeEntryPinScope in both worlds and by ContPinScope for a breakpoint continuation.
//   * The exchange fan's stream probe (ExchangeEntryProbe): single-outcome entries are forced, the first open entry
//     publishes its outcomes; a cast/land answer closes it (replay order).
//   * Enumeration: a non-cast entry (two Saproling tokens) is branched over its real outcomes; the twin fold keeps one
//     of two siblings whose applies end on the same state.
// WRITTEN AHEAD WITHOUT A COMPILE (write-ahead package p27x): the integrator's first build is the first run.
#include <doctest/doctest.h>

#include "ai/ContPinScope.h"
#include "ai/DecisionProviders.h"
#include "ai/LandPlay.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace
{
const char* const kXConfusion = "Confusion in the Ranks";
const char* const kXElves     = "Llanowar Elves";
const char* const kXDen       = "Ancient Den";
const char* const kXForest    = "Forest";
const char* const kXIsland    = "Island";
const char* const kXRing      = "Sol Ring";
const char* const kXMigration = "Saproling Migration";

const CardDefinition& XDef(const std::string& name)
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

int XAdd(GameState& s, const std::string& name, int number, int controller)
{
    Permanent p;
    p.card = XDef(name).card;
    p.card.m_number = number;
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

const Permanent& XPerm(const GameState& s, int number)
{
    const int i = ExchangeFindByNumber(s, number);
    REQUIRE(i >= 0);
    return s.battlefield[static_cast<std::size_t>(i)];
}

GameState XState(bool stamped = true)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 20;
    if (stamped) { s.deck_ctl_layers |= GameState::kCtlExchangeWatcher; }
    return s;
}

// Our Confusion; the opponent holds a Sol Ring (engine order: the first artifact candidate) and an Ancient Den (an
// artifact land: the second). A Treasure we make shares Artifact with both, so its exchange is a two-outcome choice.
GameState XTreasureBoard()
{
    GameState s = XState();
    XAdd(s, kXConfusion, 20, 0);
    XAdd(s, kXRing, 600, 1);
    XAdd(s, kXDen, 601, 1);
    s.next_token_number = 1000;
    return s;
}

std::vector<std::int32_t> XStream(std::initializer_list<std::pair<int, const char*>> elems)
{
    std::vector<std::int32_t> v;
    for (const auto& e : elems) { AppendExchangeEntryPin(v, e.first, e.second); }
    return v;
}
}   // namespace

TEST_CASE("P27-X the stream encoding: one [entrant, slot0..3] element per entry; the label")
{
    const std::vector<std::int32_t> v = XStream({ { 1000, "X601" }, { 1001, "X5,7" }, { 1002, "X" } });
    REQUIRE(v.size() == static_cast<std::size_t>(3 * kExchangeEntryStride));
    CHECK(v[0] == 1000);
    CHECK(v[1] == 601);
    CHECK(v[2] == 0);
    CHECK(v[5] == 1001);
    CHECK(v[6] == 5);
    CHECK(v[7] == 7);
    CHECK(v[10] == 1002);
    CHECK(v[11] == 0);   // "X": every slot unpinned
    CHECK(ExchangeEntryPinsLabel(v) == "e1000=X601,0,0,0;e1001=X5,7,0,0;e1002=X0,0,0,0");
    CHECK(ExchangeEntryPinsLabel({}).empty());
}

TEST_CASE("P27-X a Treasure entry takes the plan's stream element (the default pick would take the other target)")
{
    // No stream: the default pick (the engine front, Sol Ring). This is the pick that used to happen inside the window.
    {
        GameState g = XTreasureBoard();
        CreateTreasureTokens(g, 0, 1, false);
        CHECK(XPerm(g, 600).controller_index == 0);
        CHECK(XPerm(g, 601).controller_index == 1);
    }
    // The stream pins the Den: the searched outcome is the one that happens, and the cursor moves past it.
    {
        GameState g = XTreasureBoard();
        const std::vector<std::int32_t> pins = XStream({ { 1000, "X601" } });
        ExchangeEntryPinScope sc(pins, g, true);
        CreateTreasureTokens(g, 0, 1, false);
        CHECK(XPerm(g, 601).controller_index == 0);
        CHECK(XPerm(g, 600).controller_index == 1);
        CHECK(XPerm(g, 1000).controller_index == 1);
        CHECK(sc.stream.cursor == 1);
    }
    CHECK(g_exchange_entry_stream == nullptr);   // the scope restored the (empty) outer stream
}

TEST_CASE("P27-X the stream is identity-checked and homed: another entrant's element is skipped, a copy never consumes")
{
    // An element keyed on another entrant (an entry this world does not make) is skipped, never misapplied...
    {
        GameState g = XTreasureBoard();
        const std::vector<std::int32_t> pins = XStream({ { 999, "X601" } });
        ExchangeEntryPinScope sc(pins, g, true);
        CreateTreasureTokens(g, 0, 1, false);
        CHECK(XPerm(g, 600).controller_index == 0);   // the default pick
        CHECK(sc.stream.cursor == 0);
    }
    // ...and the first element at or after the cursor keyed on THIS entrant is the one taken.
    {
        GameState g = XTreasureBoard();
        const std::vector<std::int32_t> pins = XStream({ { 999, "X600" }, { 1000, "X601" } });
        ExchangeEntryPinScope sc(pins, g, true);
        CreateTreasureTokens(g, 0, 1, false);
        CHECK(XPerm(g, 601).controller_index == 0);
        CHECK(sc.stream.cursor == 2);
    }
    // A speculative copy of the home state (an enumeration probe, a payment trial) does not consume the stream.
    {
        GameState home  = XTreasureBoard();
        GameState other = XTreasureBoard();
        const std::vector<std::int32_t> pins = XStream({ { 1000, "X601" } });
        ExchangeEntryPinScope sc(pins, home, true);
        CreateTreasureTokens(other, 0, 1, false);
        CHECK(XPerm(other, 600).controller_index == 0);   // the default pick on the copy
        CHECK(sc.stream.cursor == 0);
    }
    // Unstamped: the scope installs nothing at all.
    {
        GameState u = XState(false);
        const std::vector<std::int32_t> pins = XStream({ { 1000, "X601" } });
        ExchangeEntryPinScope sc(pins, u, ExchangeWatcherStamped(u));
        CHECK(g_exchange_entry_stream == nullptr);
    }
}

TEST_CASE("P27-X the passive opponent's own entrant never reads our stream (its pick is its model, Q-B5-16)")
{
    GameState g = XState();
    XAdd(g, kXConfusion, 20, 0);
    XAdd(g, kXRing, 30, 0);      // ours: the only artifact the opponent's Treasure can take
    g.next_token_number = 1000;
    const std::vector<std::int32_t> pins = XStream({ { 1000, "X30" } });
    ExchangeEntryPinScope sc(pins, g, true);
    CreateTreasureTokens(g, 1, 1, false);   // the OPPONENT makes the Treasure: the opponent chooses
    CHECK(XPerm(g, 30).controller_index == 1);   // the engine front (adversarial), as before P27-X
    CHECK(sc.stream.cursor == 0);                // not a stream entry
}

TEST_CASE("P27-X the X? sentinel keys its entry (the cast/land probe answers for it, never the stream); X arms nothing")
{
    GameState g = XState();
    ArmExchangePins(g, 13, kExchangeUnresolved);
    CHECK(g.scripted_exchange_entrant == 13);
    CHECK(std::all_of(g.scripted_exchange_targets.begin(), g.scripted_exchange_targets.end(),
                      [](std::int32_t t) { return t == 0; }));
    ClearExchangePins(g);
    ArmExchangePins(g, 13, "X");
    CHECK(g.scripted_exchange_entrant == 0);
    ArmExchangePins(g, 13, "X601");
    CHECK(g.scripted_exchange_entrant == 13);
    CHECK(g.scripted_exchange_targets[0] == 601);
}

TEST_CASE("P27-X OnLandEntered: an artifact land played with NO land pin is a stream entry")
{
    GameState s = XState();
    XAdd(s, kXConfusion, 20, 0);
    XAdd(s, kXForest, 600, 1);
    XAdd(s, kXIsland, 601, 1);
    Card den = XDef(kXDen).card;
    den.m_number = 12;
    s.players[0].hand.push_back(den);
    const std::vector<std::int32_t> pins = XStream({ { 12, "X601" } });
    GameState g = s;
    ExchangeEntryPinScope sc(pins, g, true);
    LandPlayOptions o;   // exchange_pin empty: the land route leaves this entry to the stream
    REQUIRE(PlayLandFromHand(g, 0, XDef(kXDen), o));
    CHECK(XPerm(g, 12).controller_index == 1);
    CHECK(XPerm(g, 601).controller_index == 0);   // the stream's Island, not the default Forest
    CHECK(XPerm(g, 600).controller_index == 1);
    CHECK(sc.stream.cursor == 1);
}

TEST_CASE("P27-X the stream probe: an open entry publishes its outcomes; a single outcome is forced; a rival answer closes it")
{
    // Two outcomes: published (engine order), the probe closed, nothing forced.
    {
        GameState g = XTreasureBoard();
        std::vector<std::int32_t> list, forced;
        std::vector<std::string> offer, rival;
        ExchangeEntryProbe pr;
        pr.owner = &list; pr.forced = &forced; pr.offer = &offer; pr.rival = &rival;
        const ExchangeEntryProbeScope ps(&pr);
        ExchangeEntryPinScope sc(list, g, true);
        CreateTreasureTokens(g, 0, 1, false);
        CHECK(offer == std::vector<std::string>{ "X600", "X601" });
        CHECK(pr.closed);
        CHECK(pr.entrant == 1000);
        CHECK(forced.empty());
    }
    // One outcome (the opponent holds only the Sol Ring): no width -- recorded as forced and used.
    {
        GameState g = XState();
        XAdd(g, kXConfusion, 20, 0);
        XAdd(g, kXRing, 600, 1);
        g.next_token_number = 1000;
        std::vector<std::int32_t> list, forced;
        std::vector<std::string> offer, rival;
        ExchangeEntryProbe pr;
        pr.owner = &list; pr.forced = &forced; pr.offer = &offer; pr.rival = &rival;
        const ExchangeEntryProbeScope ps(&pr);
        ExchangeEntryPinScope sc(list, g, true);
        CreateTreasureTokens(g, 0, 1, false);
        CHECK(offer.empty());
        CHECK_FALSE(pr.closed);
        CHECK(forced == XStream({ { 1000, "X600" } }));
        CHECK(XPerm(g, 600).controller_index == 0);
    }
    // An earlier cast/land choice of the same replay is open (the rival answered): this entry is left to the next pass.
    {
        GameState g = XTreasureBoard();
        std::vector<std::int32_t> list, forced;
        std::vector<std::string> offer, rival{ "X5" };
        ExchangeEntryProbe pr;
        pr.owner = &list; pr.forced = &forced; pr.offer = &offer; pr.rival = &rival;
        const ExchangeEntryProbeScope ps(&pr);
        ExchangeEntryPinScope sc(list, g, true);
        CreateTreasureTokens(g, 0, 1, false);
        CHECK(offer.empty());
        CHECK(forced.empty());
    }
    // A nested apply of ANOTHER plan (its own list) never feeds this plan's probe.
    {
        GameState g = XTreasureBoard();
        std::vector<std::int32_t> list, other, forced;
        std::vector<std::string> offer, rival;
        ExchangeEntryProbe pr;
        pr.owner = &list; pr.forced = &forced; pr.offer = &offer; pr.rival = &rival;
        const ExchangeEntryProbeScope ps(&pr);
        ExchangeEntryPinScope sc(other, g, true);
        CreateTreasureTokens(g, 0, 1, false);
        CHECK(offer.empty());
        CHECK(forced.empty());
        CHECK(g_exchange_entry_probe == nullptr);   // disabled inside the other plan's scope (restored at its exit)
    }
    CHECK(g_exchange_entry_probe == nullptr);
}

TEST_CASE("P27-X a breakpoint continuation carries its own stream (ContPins, ContPinScope)")
{
    TurnSolver::Plan p;
    p.exchange_entry_pins = XStream({ { 1000, "X601" } });
    const ContPins c = ContPinsOf(p);
    CHECK(c.exchange_entry_pins == p.exchange_entry_pins);
    CHECK(c.Any());
    GameState g = XTreasureBoard();
    {
        ContPinScope scope(&c, g);
        REQUIRE(g_exchange_entry_stream != nullptr);
        CHECK(g_exchange_entry_stream->pins == &c.exchange_entry_pins);
        CHECK(g_exchange_entry_stream->home == &g);
        CreateTreasureTokens(g, 0, 1, false);
        CHECK(XPerm(g, 601).controller_index == 0);
    }
    CHECK(g_exchange_entry_stream == nullptr);
}

// The enumeration: Saproling Migration makes two Saproling tokens -- two NON-CAST entries -- under our Confusion, and the
// opponent holds two different Elves (one tapped: a different outcome class). Every plan that casts it carries both
// entries' searched targets; the first token's two outcomes are both branched; the second token's outcomes are
// re-probed on the board the first one left (it may take the first Saproling back). The two assignments
// "first takes the untapped Elves, second the tapped one" and the reverse end on the SAME board (we hold both Elves,
// the opponent both identical Saprolings): the twin fold keeps exactly one of them per family.
TEST_CASE("P27-X enumeration: a token maker's entries are branched over their real outcomes; the twin fold keeps one twin")
{
    GameState s = XState();
    XAdd(s, kXConfusion, 20, 0);
    XAdd(s, kXForest, 30, 0);
    XAdd(s, kXForest, 31, 0);
    XAdd(s, kXElves, 600, 1);
    const int tapped = XAdd(s, kXElves, 601, 1);
    s.battlefield[static_cast<std::size_t>(tapped)].tapped = true;
    s.next_token_number = 1000;
    Card mig = XDef(kXMigration).card;
    mig.m_number = 12;
    s.players[0].hand.push_back(mig);
    for (int k = 0; k < 10; ++k)
    {
        Card c = XDef(kXForest).card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    const auto stream_is = [](const TurnSolver::Plan& p, int t1, int t2)
    {
        return p.exchange_entry_pins == XStream({ { 1000, ("X" + std::to_string(t1)).c_str() },
                                                  { 1001, ("X" + std::to_string(t2)).c_str() } });
    };
    int casts = 0, first600 = 0, first601 = 0, twin = 0, back_a = 0, back_b = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        const bool casts_mig = std::any_of(p.actions.begin(), p.actions.end(),
                                           [](const Action& a) { return a.card_name == kXMigration; });
        if (!casts_mig) { CHECK(p.exchange_entry_pins.empty()); continue; }   // nothing entered: nothing to pin
        ++casts;
        REQUIRE(p.exchange_entry_pins.size() == static_cast<std::size_t>(2 * kExchangeEntryStride));
        CHECK(p.exchange_entry_pins[0] == 1000);
        CHECK(p.exchange_entry_pins[static_cast<std::size_t>(kExchangeEntryStride)] == 1001);
        if (p.exchange_entry_pins[1] == 600) { ++first600; }
        if (p.exchange_entry_pins[1] == 601) { ++first601; }
        if (stream_is(p, 600, 601) || stream_is(p, 601, 600)) { ++twin; }
        if (stream_is(p, 600, 1000)) { ++back_a; }   // the second Saproling takes the first one back
        if (stream_is(p, 601, 1000)) { ++back_b; }
    }
    REQUIRE(casts > 0);
    CHECK(first600 > 0);       // both outcomes of the first entry are searched...
    CHECK(first601 > 0);
    CHECK(back_a > 0);         // ...and the second entry's, on the board the first left
    CHECK(back_b > 0);
    CHECK(twin == back_a);     // one of the two same-board twins per family, never both
    CHECK(back_a == back_b);
}
