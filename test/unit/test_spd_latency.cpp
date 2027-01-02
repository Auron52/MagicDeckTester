// Unit tests for spd-latency (docs/design/duel-spd-latency.md section 3, R1): THE WORLD LINE CACHE
// (MTG_DUEL_WORLD_LINE_CACHE, DEFAULT OFF; TurnSolver.h "THE WORLD LINE CACHE").
//
// Inside one NC-K vote a world's stage-2 cells and completeness rounds re-search subtrees its stage-1 search already
// completed, because every world switch clears the per-game caches. The lever keeps a frozen copy of world k's stage-1
// game line cache and lets world k's later searches read it. These tests pin the READ path the cells run:
//   * default OFF (Take gives nothing, a null store / empty slot reads nothing, the scope restores what it found);
//   * the IDENTITY of the answer: an unlimited re-search from cleared caches returns the same win turn with the frozen
//     read as without it (the game line cache's soundness rules apply unchanged), and the read fires and saves leaf visits.
// The thread-count invariance is by construction (the slot is written once on the deciding thread before any reader);
// the vote-level identity check is the VERIFY arm of the validation plan (duel-spd-latency.md 3.6).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"

#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace
{

void EnsureCardsLoaded()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(
            ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& Def(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

constexpr int kMaxTurns = 8;

// The board of test_leafless_reads_leafed.cpp: turn 6, our pre-combat main with the land drop spent, a library of
// Swamps, the Vampires provider, three Swamps and a summoning-sick Legion Lieutenant (2 power): it first attacks on
// turn 7, so the kill turn is set by the opponent's life (2 -> turn 7, 4 -> turn 8). Falkenrath Gorger stays uncastable.
GameState Board(int opp_life)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = opp_life;
    s.players[0].lands_played_this_turn = 1;
    s.m_provider = &SelectDecisionProvider(DeckLoader::LoadFromFile(
        ResolveHeuristicDefaultsPath("decks/Vampires/Vampires.cod")));
    for (int k = 0; k < 20; ++k)
    {
        Card c = Def("Swamp").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    for (int k = 0; k < 3; ++k)
    {
        Permanent p;
        p.card = Def("Swamp").card; p.card.m_number = 50 + k;
        p.controller_index = 0; p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    Permanent lt;
    lt.card = Def("Legion Lieutenant").card; lt.card.m_number = 1;
    lt.controller_index = 0; lt.owner_index = 0; lt.entered_this_turn = true;
    s.battlefield.push_back(lt);
    Card g = Def("Falkenrath Gorger").card; g.m_number = 10;
    s.players[0].hand.push_back(g);
    return s;
}

bool SpdEnvSet(const char* name)
{
    const char* v = std::getenv(name);
    return v != nullptr && *v != '\0' && std::string(v) != "0";
}

}   // namespace

TEST_CASE("World line cache: default OFF; a null store or an empty slot reads nothing")
{
    if (!SpdEnvSet("MTG_DUEL_WORLD_LINE_CACHE") && !SpdEnvSet("MTG_DUEL_WORLD_LINE_CACHE_VERIFY"))
    {
        CHECK_FALSE(TurnSolver::WorldLineCache::On());
        CHECK(TurnSolver::WorldLineCache::Take() == nullptr);   // off: no snapshot is ever made
    }
    // A store whose slots are empty (or out of range) gives no frozen read.
    const TurnSolver::WorldLineCache store(std::vector<std::shared_ptr<const TurnSolver::GlcSnapshot>>(3));
    CHECK(store.Slot(0) == nullptr);
    CHECK(store.Slot(2) == nullptr);
    CHECK(store.Slot(3) == nullptr);
    CHECK(store.Slot(-1) == nullptr);
    {
        const TurnSolver::WorldLineCacheReadScope a(nullptr, 0);   // a null store is inert
        const TurnSolver::WorldLineCacheReadScope b(&store, 5);    // ...and so is an out-of-range world
    }
}

TEST_CASE("World line cache: the frozen stage-1 read returns a cold search's answer with less work (next-turn kill)")
{
    EnsureCardsLoaded();
    // depth 3 from turn 6: the kill is on turn 7 (opponent at 2).
    const TurnSolver::WorldLineCacheProbe r = TurnSolver::WorldLineCacheProbeForTest(Board(2), 3, kMaxTurns, false);
    CHECK(r.stage1_win == 7);
    CHECK(r.cold_win == 7);
    CHECK(r.warm_win == r.cold_win);          // identity of the answer
    CHECK(r.cold_hits == 0);                  // no frozen read without a slot
    CHECK(r.warm_leaves <= r.cold_leaves);    // never more work
}

TEST_CASE("World line cache: the frozen read keeps a kill one turn later, and fires")
{
    EnsureCardsLoaded();
    // depth 3 from turn 6, opponent at 4: the kill is on turn 8, inside the window; the stage-1 entries answer the
    // warm search's interior nodes.
    const TurnSolver::WorldLineCacheProbe r = TurnSolver::WorldLineCacheProbeForTest(Board(4), 3, kMaxTurns, false);
    CHECK(r.stage1_win == 8);
    CHECK(r.cold_win == 8);
    CHECK(r.warm_win == r.cold_win);
    CHECK(r.cold_hits == 0);
    CHECK(r.warm_hits > 0);                   // the read actually fired
    CHECK(r.warm_leaves < r.cold_leaves);     // ...and saved leaf visits
}

TEST_CASE("World line cache: a win past the window stays a no-win with the frozen read")
{
    EnsureCardsLoaded();
    // depth 2 from turn 6, opponent at 4: the window is turns 6-7 and the only kill (turn 8) is the rollout leaf's. The
    // stage-1 search is the same search, so whatever it stored is the same answer; the warm search must agree.
    const TurnSolver::WorldLineCacheProbe r = TurnSolver::WorldLineCacheProbeForTest(Board(4), 2, kMaxTurns, false);
    CHECK(r.cold_win == r.stage1_win);
    CHECK(r.warm_win == r.cold_win);
    CHECK(r.warm_leaves <= r.cold_leaves);
}
