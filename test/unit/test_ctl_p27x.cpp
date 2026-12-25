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
    // deck_ctl_layers DEFAULTS to 0xFF (an unstamped unit-test state sees every static), so "unstamped" must CLEAR the
    // watcher bit, as P27State(false) does.
    if (stamped) { s.deck_ctl_layers |= GameState::kCtlExchangeWatcher; }
    else { s.deck_ctl_layers = static_cast<std::uint8_t>(s.deck_ctl_layers & ~GameState::kCtlExchangeWatcher); }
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

// ======================================================================================================================
// P27-X GAP 1: THE ENTRY TAIL -- the entries AFTER the main-phase apply (combat; end step through the next upkeep).
//   * Plan::exchange_entry_pins = [main elements] [kExchangeTailMark, window, 0, 0, 0] [tail elements]; the main stream
//     stops at the header; WritePostApplyStatePins carries the header + tail onto GameState::scripted_exchange_tail
//     (owner, age stamped); an entry on a state not under its own main-phase stream consumes it (identity-checked, the
//     owner's choices only); ExchangeTailTurnStart expires it; AppendExchangeTailAxis (the last axis) fans it.
// ======================================================================================================================
namespace
{
std::vector<std::int32_t> XTail(std::int32_t window, std::initializer_list<std::pair<int, const char*>> elems,
                                std::vector<std::int32_t> main = {})
{
    std::vector<std::int32_t> v = std::move(main);
    v.push_back(kExchangeTailMark); v.push_back(window); v.push_back(0); v.push_back(0); v.push_back(0);
    for (const auto& e : elems) { AppendExchangeTailPin(v, e.first, e.second); }
    return v;
}
TurnSolver::Plan XPlanWith(std::vector<std::int32_t> pins)
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.exchange_entry_pins = std::move(pins);
    return p;
}
const std::size_t kXS = static_cast<std::size_t>(kExchangeEntryStride);
}   // namespace

TEST_CASE("P27-X tail: encoding -- the main stream's appends go before the header; the label; ExchangeTailAt")
{
    std::vector<std::int32_t> v = XTail(kExchangeTailCombat, { { 1001, "X600" } });
    CHECK(ExchangeTailAt(v) == 0);
    CHECK(HasExchangeTail(v));
    AppendExchangeEntryPin(v, 1000, "X601");   // a main-stream element: inserted BEFORE the header
    REQUIRE(v.size() == 3 * kXS);
    CHECK(v[0] == 1000);
    CHECK(v[1] == 601);
    CHECK(ExchangeTailAt(v) == kXS);
    CHECK(v[kXS] == kExchangeTailMark);
    CHECK(v[kXS + 1] == kExchangeTailCombat);
    CHECK(v[2 * kXS] == 1001);
    CHECK(ExchangeEntryPinsLabel(v) == "e1000=X601,0,0,0|tail1|e1001=X600,0,0,0");
    CHECK(!HasExchangeTail(XStream({ { 1000, "X601" } })));
    CHECK(ExchangeTailAt({}) == 0);   // == size: none
}

TEST_CASE("P27-X tail: WritePostApplyStatePins carries it onto the state (owner, age), write-when-set; an aged tail drops")
{
    GameState g = XTreasureBoard();
    TurnSolver::WritePostApplyStatePins(g, XPlanWith(XTail(kExchangeTailCombat, { { 1000, "X601" } }, XStream({ { 999, "X600" } }))));
    REQUIRE(g.scripted_exchange_tail.size() == 2 * kXS);   // the header + the tail element (the main element stays on the plan)
    CHECK(g.scripted_exchange_tail[0] == kExchangeTailMark);
    CHECK(g.scripted_exchange_tail[kExchangeTailWindowAt] == kExchangeTailCombat);
    CHECK(g.scripted_exchange_tail[kExchangeTailOwnerAt] == 0);
    CHECK(g.scripted_exchange_tail[kExchangeTailAgeAt] == 0);
    CHECK(g.scripted_exchange_tail[kXS] == 1000);
    CHECK(g.scripted_exchange_tail[kXS + 1] == 601);
    // Write-when-set: a plan without a header (a breakpoint continuation, an unfanned plan) leaves it standing.
    TurnSolver::WritePostApplyStatePins(g, XPlanWith(XStream({ { 999, "X600" } })));
    CHECK(g.scripted_exchange_tail.size() == 2 * kXS);
    TurnSolver::WritePostApplyStatePins(g, XPlanWith({}));
    CHECK(g.scripted_exchange_tail.size() == 2 * kXS);
    // ...but an AGED tail (last turn's end tail, past the upkeep it covered) is dropped by the next plan write.
    g.scripted_exchange_tail[kExchangeTailAgeAt] = 1;
    TurnSolver::WritePostApplyStatePins(g, XPlanWith({}));
    CHECK(g.scripted_exchange_tail.empty());
    // Unstamped game: a plan never carries one, and nothing is written.
    GameState u = XState(false);
    TurnSolver::WritePostApplyStatePins(u, XPlanWith({}));
    CHECK(u.scripted_exchange_tail.empty());
}

TEST_CASE("P27-X tail: expiry at the turn-start clear -- a combat tail ends; an end tail lives one boundary (age 1)")
{
    GameState g = XTreasureBoard();
    TurnSolver::WritePostApplyStatePins(g, XPlanWith(XTail(kExchangeTailCombat, { { 1000, "X601" } })));
    ExchangeTailTurnStart(g);
    CHECK(g.scripted_exchange_tail.empty());
    TurnSolver::WritePostApplyStatePins(g, XPlanWith(XTail(kExchangeTailEnd, { { 1000, "X601" } })));
    ExchangeTailTurnStart(g);
    REQUIRE(g.scripted_exchange_tail.size() == 2 * kXS);
    CHECK(g.scripted_exchange_tail[kExchangeTailAgeAt] == 1);   // our upkeep / draw still read it
    ExchangeTailTurnStart(g);
    CHECK(g.scripted_exchange_tail.empty());
    // ExchangeTailFresh: elements of ours written this turn (age 0) -- the tail fan's "replace it" trigger.
    TurnSolver::WritePostApplyStatePins(g, XPlanWith(XTail(kExchangeTailCombat, { { 1000, "X601" } })));
    CHECK(ExchangeTailFresh(g));
    g.scripted_exchange_tail.resize(kXS);   // a header with nothing behind it
    CHECK(!ExchangeTailFresh(g));
}

TEST_CASE("P27-X tail: an entry outside the main-phase apply takes the tail's element; the last consumption clears it")
{
    // No stream installed (combat / end step / upkeep): the Treasure's entry reads the state's tail.
    {
        GameState g = XTreasureBoard();
        TurnSolver::WritePostApplyStatePins(g, XPlanWith(XTail(kExchangeTailCombat, { { 1000, "X601" } })));
        REQUIRE(g_exchange_entry_stream == nullptr);
        CreateTreasureTokens(g, 0, 1, false);
        CHECK(XPerm(g, 601).controller_index == 0);   // the searched outcome, not the default (Sol Ring)
        CHECK(XPerm(g, 600).controller_index == 1);
        CHECK(g.scripted_exchange_tail.empty());      // fully consumed: cleared
    }
    // Identity-checked: an element of another entrant is not consumed (and stays); this entry takes the default.
    {
        GameState g = XTreasureBoard();
        TurnSolver::WritePostApplyStatePins(g, XPlanWith(XTail(kExchangeTailCombat, { { 999, "X601" } })));
        CreateTreasureTokens(g, 0, 1, false);
        CHECK(XPerm(g, 600).controller_index == 0);
        CHECK(g.scripted_exchange_tail.size() == 2 * kXS);
    }
    // Only the matched element goes: a later entrant's element BEFORE it in the tail survives for that entrant.
    {
        GameState g = XTreasureBoard();
        TurnSolver::WritePostApplyStatePins(g, XPlanWith(XTail(kExchangeTailCombat, { { 1001, "X600" }, { 1000, "X601" } })));
        CreateTreasureTokens(g, 0, 1, false);
        CHECK(XPerm(g, 601).controller_index == 0);
        REQUIRE(g.scripted_exchange_tail.size() == 2 * kXS);
        CHECK(g.scripted_exchange_tail[kXS] == 1001);
    }
    // Under the state's OWN main-phase stream the tail is not read (the main elements answer there)...
    {
        GameState g = XTreasureBoard();
        TurnSolver::WritePostApplyStatePins(g, XPlanWith(XTail(kExchangeTailCombat, { { 1000, "X601" } })));
        const std::vector<std::int32_t> none;
        ExchangeEntryPinScope sc(none, g, true);
        CreateTreasureTokens(g, 0, 1, false);
        CHECK(XPerm(g, 600).controller_index == 0);   // the default: no main element, and the tail waits for combat
        CHECK(g.scripted_exchange_tail.size() == 2 * kXS);
    }
    // ...while a copy under another state's stream (a projection inside an apply) reads its own copy's tail.
    {
        GameState home = XTreasureBoard();
        GameState g = XTreasureBoard();
        TurnSolver::WritePostApplyStatePins(g, XPlanWith(XTail(kExchangeTailCombat, { { 1000, "X601" } })));
        const std::vector<std::int32_t> none;
        ExchangeEntryPinScope sc(none, home, true);
        CreateTreasureTokens(g, 0, 1, false);
        CHECK(XPerm(g, 601).controller_index == 0);
    }
    // The passive opponent's own entrant never reads our tail (its pick is its model, Q-B5-16).
    {
        GameState g = XTreasureBoard();
        TurnSolver::WritePostApplyStatePins(g, XPlanWith(XTail(kExchangeTailCombat, { { 1000, "X601" } })));
        CreateTreasureTokens(g, 1, 1, false);
        CHECK(g.scripted_exchange_tail.size() == 2 * kXS);
    }
    // The main stream stops at the header: a plan list whose only element for 1000 is in the TAIL does not answer a
    // main-phase entry with it.
    {
        GameState g = XTreasureBoard();
        const std::vector<std::int32_t> pins = XTail(kExchangeTailCombat, { { 1000, "X601" } });
        ExchangeEntryPinScope sc(pins, g, true);
        CreateTreasureTokens(g, 0, 1, false);
        CHECK(XPerm(g, 600).controller_index == 0);
        CHECK(sc.stream.cursor == 0);
    }
}

TEST_CASE("P27-X tail: the tail probe -- an open entry publishes its outcomes, a single outcome is forced, other states never")
{
    // Two outcomes (Sol Ring, Ancient Den): published, closed, the replay takes the default.
    {
        GameState g = XTreasureBoard();
        TurnSolver::WritePostApplyStatePins(g, XPlanWith(XTail(kExchangeTailCombat, {})));   // the probe's header-only tail
        std::vector<std::int32_t> forced;
        std::vector<std::string> offer;
        ExchangeTailProbe tp;
        tp.state = &g; tp.owner = 0; tp.forced = &forced; tp.offer = &offer;
        {
            const ExchangeTailProbeScope sc(&tp);
            CreateTreasureTokens(g, 0, 1, false);
        }
        CHECK(g_exchange_tail_probe == nullptr);
        CHECK(tp.closed);
        CHECK(tp.entrant == 1000);
        CHECK(offer.size() == 2);
        CHECK(forced.empty());
    }
    // One outcome (only the Sol Ring shares a type): recorded as forced and used.
    {
        GameState g = XState();
        XAdd(g, kXConfusion, 20, 0);
        XAdd(g, kXRing, 600, 1);
        g.next_token_number = 1000;
        std::vector<std::int32_t> forced;
        std::vector<std::string> offer;
        ExchangeTailProbe tp;
        tp.state = &g; tp.owner = 0; tp.forced = &forced; tp.offer = &offer;
        {
            const ExchangeTailProbeScope sc(&tp);
            CreateTreasureTokens(g, 0, 1, false);
        }
        CHECK(!tp.closed);
        CHECK(offer.empty());
        REQUIRE(forced.size() == kXS);
        CHECK(forced[0] == 1000);
        CHECK(forced[1] == 600);
        CHECK(XPerm(g, 600).controller_index == 0);
    }
    // A probe installed for another state (the probed copy) is never fed by this one; nor by the opponent's choice.
    {
        GameState g = XTreasureBoard();
        GameState other = XTreasureBoard();
        std::vector<std::int32_t> forced;
        std::vector<std::string> offer;
        ExchangeTailProbe tp;
        tp.state = &other; tp.owner = 0; tp.forced = &forced; tp.offer = &offer;
        const ExchangeTailProbeScope sc(&tp);
        CreateTreasureTokens(g, 0, 1, false);
        CreateTreasureTokens(other, 1, 1, false);
        CHECK(!tp.closed);
        CHECK(offer.empty());
        CHECK(forced.empty());
    }
}

TEST_CASE("P27-X tail fan: an attack trigger's token is branched over its real outcomes (combat window, pre-combat plan)")
{
    // Adeline attacks (no summoning sickness) and makes a 1/1 Human tapped and attacking; Confusion exchanges it for an
    // opposing creature: the untapped Elves (600) or the tapped one (601) -- two distinct outcomes. The do-nothing plan's
    // combat used to take the default pick with depth remaining; now each outcome is a plan variant carrying its tail.
    GameState s = XState();
    XAdd(s, kXConfusion, 20, 0);
    XAdd(s, "Adeline, Resplendent Cathar", 21, 0);
    XAdd(s, kXElves, 600, 1);
    const int tapped = XAdd(s, kXElves, 601, 1);
    s.battlefield[static_cast<std::size_t>(tapped)].tapped = true;
    s.next_token_number = 1000;
    for (int k = 0; k < 10; ++k)
    {
        Card c = XDef(kXForest).card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    const std::vector<TurnSolver::Plan> out = TurnSolver::SubdecisionAxesForTest(s, /*is_pre_combat=*/true, { XPlanWith({}) });
    REQUIRE(!out.empty());
    int to600 = 0, to601 = 0;
    for (const TurnSolver::Plan& p : out)
    {
        const std::vector<std::int32_t>& v = p.exchange_entry_pins;
        REQUIRE(HasExchangeTail(v));                       // every variant carries its combat tail
        const std::size_t at = ExchangeTailAt(v);
        CHECK(v[at + 1] == kExchangeTailCombat);
        REQUIRE(v.size() >= at + 2 * kXS);
        CHECK(v[at + kXS] == 1000);                        // the Human token
        if (v[at + kXS + 1] == 600) { ++to600; }
        if (v[at + kXS + 1] == 601) { ++to601; }
    }
    CHECK(to600 > 0);
    CHECK(to601 > 0);
    // Lockstep: the chosen variant's tail, written onto the state by the plan apply, is what the combat entry reads.
    for (const TurnSolver::Plan& p : out)
    {
        GameState g = s;
        TurnSolver::WritePostApplyStatePins(g, p);
        REQUIRE(g.scripted_exchange_tail.size() >= 2 * kXS);
        CHECK(g.scripted_exchange_tail[kXS] == 1000);
    }
}

TEST_CASE("P27-X tail fan: an end-step token is branched (end window, post-combat plan); no entry = the plan untouched")
{
    // Brightcap Badger: "At the beginning of your end step, create a 1/1 green Saproling" (unconditional). The idle main-2
    // plan's end step makes it; the exchange outcomes (600 untapped / 601 tapped Elves) are searched on the main-2 plan.
    GameState s = XState();
    s.phase = Phase::PostCombatMain;
    XAdd(s, kXConfusion, 20, 0);
    XAdd(s, "Brightcap Badger", 21, 0);
    XAdd(s, kXElves, 600, 1);
    const int tapped = XAdd(s, kXElves, 601, 1);
    s.battlefield[static_cast<std::size_t>(tapped)].tapped = true;
    s.next_token_number = 1000;
    for (int k = 0; k < 10; ++k)
    {
        Card c = XDef(kXForest).card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    const std::vector<TurnSolver::Plan> out = TurnSolver::SubdecisionAxesForTest(s, /*is_pre_combat=*/false, { XPlanWith({}) });
    int to600 = 0, to601 = 0;
    for (const TurnSolver::Plan& p : out)
    {
        const std::vector<std::int32_t>& v = p.exchange_entry_pins;
        REQUIRE(HasExchangeTail(v));
        const std::size_t at = ExchangeTailAt(v);
        CHECK(v[at + 1] == kExchangeTailEnd);
        REQUIRE(v.size() >= at + 2 * kXS);
        if (v[at + kXS + 1] == 600) { ++to600; }
        if (v[at + kXS + 1] == 601) { ++to601; }
    }
    CHECK(to600 > 0);
    CHECK(to601 > 0);
    // Without the Badger nothing enters after the apply: the probed header comes off again (the plan is byte-identical).
    GameState q = XState();
    q.phase = Phase::PostCombatMain;
    XAdd(q, kXConfusion, 20, 0);
    XAdd(q, kXElves, 600, 1);
    q.next_token_number = 1000;
    for (int k = 0; k < 10; ++k)
    {
        Card c = XDef(kXForest).card;
        c.m_number = 900 + k;
        q.players[0].library.push_back(c);
    }
    for (const TurnSolver::Plan& p : TurnSolver::SubdecisionAxesForTest(q, /*is_pre_combat=*/false, { XPlanWith({}) }))
    { CHECK(p.exchange_entry_pins.empty()); }
}
