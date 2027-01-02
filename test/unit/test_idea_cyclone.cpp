// idea-cyclone (docs/design/duel-idea-cyclone.md section 3): the cycler-conservation tie order
// (ai/duel/CyclerConserve.h, MTG_NCK_CYCLER_CONSERVE, DEFAULT OFF). Pure pieces only: which cycles are conservable, the
// hold-twin keys, the rival the vote's pick yields to (set11 S11__Cyclone__EE__01 seq 9's values), the bound mask, and the
// hold-hint bit's name. The vote wiring (AIEngine) is covered by the repro in the doc.
#include <doctest/doctest.h>

#include "ai/NcK.h"
#include "ai/TurnSolver.h"
#include "ai/duel/CyclerConserve.h"
#include "ai/duel/HoldHints.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <cstdlib>
#include <string>
#include <vector>

namespace
{
constexpr int kIcMax = 15;
constexpr int kIcNw = kIcMax + 1;
const CardDefinition* IcDef(const std::string& name)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return d;
}
Card IcCard(const std::string& name, int number)
{
    Card c = IcDef(name)->card;
    c.m_number = number;
    return c;
}
// A cycle seed as CollectActions makes it (by name, with its definition: IsCycleSeed).
Action IcCycle(const std::string& name)
{
    Action a;
    a.kind = Action::Kind::DigDraw;
    a.dig_sacrifice = false;
    a.card_name = InternedName(name);
    a.def = IcDef(name);
    a.hand_index = -1;
    return a;
}
Action IcCast(const std::string& name)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = InternedName(name);
    a.def = IcDef(name);
    return a;
}
// Our side (player 0, active) with `bf` on the battlefield, `hand` in hand and a library of islands; the deck replaces
// cycle draws (Unpredictable Cyclone in its list).
GameState IcState(const std::vector<std::string>& bf, const std::vector<std::string>& hand, bool deck_replaces = true)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.deck_has_cycle_draw_replacement = deck_replaces;
    int num = 200;
    for (const std::string& n : bf)
    {
        Permanent p;
        p.card = IcCard(n, num++);
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    for (const std::string& n : hand) { s.players[0].hand.push_back(IcCard(n, num++)); }
    for (int i = 0; i < 10; ++i) { s.players[0].library.push_back(IcCard("Island", num++)); }
    return s;
}
TurnSolver::Plan IcPlan(const std::string& land, std::vector<Action> acts)
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.land_to_play = land;
    p.actions = std::move(acts);
    return p;
}
}   // namespace

TEST_CASE("idea-cyclone: MTG_NCK_CYCLER_CONSERVE defaults OFF")
{
    if (std::getenv("MTG_NCK_CYCLER_CONSERVE") == nullptr) { CHECK_FALSE(cycconserve::On()); }
    CHECK(std::string(holdhint::Name(holdhint::kCyclerConserve)) == "cycler-conserve");
}

TEST_CASE("idea-cyclone: a cycle is conservable only as walk fuel with no replacer live")
{
    const GameState none = IcState({ "Island" }, { "Street Wraith", "Curator of Mysteries", "Unpredictable Cyclone" });
    // Street Wraith and Curator are fuel; cycled with no Cyclone out, both are conservable.
    CHECK(cycconserve::ConservableCycles(IcPlan("", { IcCycle("Street Wraith") }), none) == std::vector<std::size_t>{ 0 });
    CHECK(cycconserve::ConservableCycles(IcPlan("Island", { IcCycle("Curator of Mysteries") }), none)
          == std::vector<std::size_t>{ 0 });
    // Unpredictable Cyclone's own cycling is not fuel (USER prune item 6 covers it).
    CHECK(cycconserve::ConservableCycles(IcPlan("", { IcCycle("Unpredictable Cyclone") }), none).empty());
    // A Cyclone on our battlefield: the walk follows, nothing to conserve.
    const GameState out = IcState({ "Island", "Unpredictable Cyclone" }, { "Street Wraith" });
    CHECK(cycconserve::ConservableCycles(IcPlan("", { IcCycle("Street Wraith") }), out).empty());
    // A Cyclone cast EARLIER in the plan makes the cycle live; one cast after it does not.
    CHECK(cycconserve::ConservableCycles(IcPlan("", { IcCast("Unpredictable Cyclone"), IcCycle("Street Wraith") }), none).empty());
    CHECK(cycconserve::ConservableCycles(IcPlan("", { IcCycle("Street Wraith"), IcCast("Unpredictable Cyclone") }), none)
          == std::vector<std::size_t>{ 0 });
    // A deck with no cycle-draw replacement: never.
    const GameState plain = IcState({ "Island" }, { "Street Wraith" }, /*deck_replaces=*/false);
    CHECK(cycconserve::ConservableCycles(IcPlan("", { IcCycle("Street Wraith") }), plain).empty());
    // A KNOWN top (a Ponder keep, a Brainstorm put-back): the cycle draws a card we chose, not conserved.
    GameState known = IcState({ "Island" }, { "Street Wraith" });
    known.players[0].library.NoteKnownAt(0);
    CHECK(cycconserve::ConservableCycles(IcPlan("", { IcCycle("Street Wraith") }), known).empty());
    // A land sacrifice dig (Treasure Hunt style) is not a cycle.
    Action sac = IcCycle("Street Wraith");
    sac.dig_sacrifice = true;
    CHECK(cycconserve::ConservableCycles(IcPlan("", { sac }), none).empty());
}

TEST_CASE("idea-cyclone: the hold twins' keys are the plan without its conservable cycles")
{
    const GameState s = IcState({ "Island" }, { "Street Wraith", "Curator of Mysteries", "Island" });
    // {land= + Street Wraith} -> the idle pass's key (S11__Cyclone__EE__01 seq 9).
    const std::vector<std::string> k1 = cycconserve::HoldKeys(IcPlan("", { IcCycle("Street Wraith") }), s);
    CHECK(std::find(k1.begin(), k1.end(), nck::RootKey(IcPlan("", {}), &s)) != k1.end());
    CHECK(nck::RootKey(IcPlan("", {}), &s) == "<pass>");
    // {Island + Street Wraith} -> {Island} (S11__EE__Cyclone__01 seq 38).
    const std::vector<std::string> k2 = cycconserve::HoldKeys(IcPlan("Island", { IcCycle("Street Wraith") }), s);
    CHECK(std::find(k2.begin(), k2.end(), nck::RootKey(IcPlan("Island", {}), &s)) != k2.end());
    // Two fuel cycles: each one alone and both removed.
    const TurnSolver::Plan two = IcPlan("Island", { IcCycle("Street Wraith"), IcCycle("Curator of Mysteries") });
    const std::vector<std::string> k3 = cycconserve::HoldKeys(two, s);
    CHECK(std::find(k3.begin(), k3.end(), nck::RootKey(IcPlan("Island", {}), &s)) != k3.end());
    CHECK(std::find(k3.begin(), k3.end(), nck::RootKey(IcPlan("Island", { IcCycle("Curator of Mysteries") }), &s)) != k3.end());
    CHECK(std::find(k3.begin(), k3.end(), nck::RootKey(IcPlan("Island", { IcCycle("Street Wraith") }), &s)) != k3.end());
    // The searched dig axis is cleared too: the hold twin of a digging plan is the plan that does not dig.
    TurnSolver::Plan dig = IcPlan("Island", { IcCycle("Street Wraith") });
    dig.dig_choice = 2;
    const std::vector<std::string> k4 = cycconserve::HoldKeys(dig, s);
    CHECK(std::find(k4.begin(), k4.end(), nck::RootKey(IcPlan("Island", {}), &s)) != k4.end());
    // Nothing conservable: no keys.
    CHECK(cycconserve::HoldKeys(IcPlan("Island", {}), s).empty());
}

TEST_CASE("idea-cyclone: the pick yields to its hold twin on equal worlds won, unless consistently better")
{
    const std::vector<std::string> keys = { "cyc", "<pass>", "other" };
    const std::vector<std::string> hold = { "<pass>" };
    // S11__Cyclone__EE__01 seq 9: cycle T7 T5 T7 T6 T6 T6 T6 T6 (sum 49) vs pass T7 T5 T6 T7 T6 T6 T7 T7 (sum 51), 8/8 each:
    // the cycle is better in 3 worlds and worse in 1 -- not consistent -- so the hold twin is played.
    std::vector<std::vector<int>> v = { { 7, 5, 7, 6, 6, 6, 6, 6 }, { 7, 5, 6, 7, 6, 6, 7, 7 }, { 5, 5, 5, 5, 5, 5, 5, 5 } };
    CHECK(cycconserve::ConserveRival(v, 0, keys, hold, {}, kIcMax) == 1);
    // A candidate that is not a hold twin is never the rival, however good.
    CHECK(cycconserve::ConserveRival(v, 0, keys, { "nothing" }, {}, kIcMax) == -1);
    // Fewer worlds won by the twin: the pick stands (worlds won always decide).
    v[1] = { 7, 5, 6, 7, 6, 6, 7, kIcNw };
    CHECK(cycconserve::ConserveRival(v, 0, keys, hold, {}, kIcMax) == -1);
    // The cycle consistently better (better in >= 2 worlds, worse in none): the futures' direction keeps the cycle.
    v[1] = { 7, 5, 7, 7, 6, 7, 6, 6 };
    CHECK(cycconserve::ConserveRival(v, 0, keys, hold, {}, kIcMax) == -1);
    // ...but better in only ONE world is not consistent: the twin is played.
    v[1] = { 7, 5, 7, 7, 6, 6, 6, 6 };
    CHECK(cycconserve::ConserveRival(v, 0, keys, hold, {}, kIcMax) == 1);
    // A twin absent on some world (bound-cut / unplayable) is not a rival; nor one excluded by `keep`.
    v[1] = { 7, 5, 7, 7, 6, 6, 6, -1 };
    CHECK(cycconserve::ConserveRival(v, 0, keys, hold, {}, kIcMax) == -1);
    v[1] = { 7, 5, 7, 7, 6, 6, 6, 6 };
    CHECK(cycconserve::ConserveRival(v, 0, keys, hold, { 1, 0, 1 }, kIcMax) == -1);
    // No-win everywhere on both: equal worlds won (0) and nothing consistent -> the twin (holding costs nothing measured).
    std::vector<std::vector<int>> nw = { std::vector<int>(8, kIcNw), std::vector<int>(8, kIcNw) };
    CHECK(cycconserve::ConserveRival(nw, 0, { "cyc", "<pass>" }, hold, {}, kIcMax) == 1);
    // Bad input: no lead, empty hold keys.
    CHECK(cycconserve::ConserveRival(v, -1, keys, hold, {}, kIcMax) == -1);
    CHECK(cycconserve::ConserveRival(v, 0, keys, {}, {}, kIcMax) == -1);
}

TEST_CASE("idea-cyclone: the bound mask marks every candidate that is some candidate's hold twin")
{
    const std::vector<std::string> keys = { "land= + 5:Street Wraith", "<pass>", "land=Island", "land=Island + 5:Street Wraith" };
    const std::vector<std::vector<std::string>> hk = { { "<pass>" }, {}, {}, { "land=Island" } };
    const std::vector<char> m = cycconserve::HoldTwinMask(keys, hk);
    CHECK(m == std::vector<char>{ 0, 1, 1, 0 });
    CHECK(cycconserve::HoldTwinMask(keys, { {}, {}, {}, {} }) == std::vector<char>(4, 0));
}
