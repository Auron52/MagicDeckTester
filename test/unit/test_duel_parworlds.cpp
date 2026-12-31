// duel-parworlds (src/duel/DuelParWorlds.h; MTG_DUEL_PAR_WORLDS): the NC-K worlds on parallel lanes are an IDENTITY:
// a duel plays byte-for-byte the same game with the worlds sequential and on 4 or 8 lanes -- every half-turn's
// HalfTurnDigest of both sides, the result, and both sides' search units. The pairings are the slow ones of the small
// set (Enchanted Evening against Stompy and against Unpredictable Cyclone), at a short depth and budget and cut after a
// few rounds, so a unit run stays affordable. Run the binary again with the duel-speed bundle in the environment
// (MTG_FCAST_AFFORD=1 MTG_FCAST_CPU_PRICE=1 MTG_DUEL_BLOCK_PRICE=1 MTG_NCK_COMPLETENESS_PRICE=1
// MTG_NCK_RESCORE_BASE_CEIL=1) for the levers-on half: the levers are read once per process.
#include <doctest/doctest.h>
#include "ai/AIEngine.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "duel/DuelParWorlds.h"
#include "duel/DuelRunner.h"
#include <memory>
#include <string>
#include <vector>

namespace
{
void EnsureCardsPw()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

struct PwRun
{
    duel::DuelResult r;
    std::vector<std::string> halves;   // "round:mover a_digest b_digest" per half-turn
};

// The process-wide default is what the side threads read (MTG_DUEL_PAR_WORLDS unset in a unit run).
struct PwThreadsScope
{
    int saved;
    explicit PwThreadsScope(int n) : saved(parworlds::g_default_threads.load()) { parworlds::g_default_threads.store(n); }
    ~PwThreadsScope() { parworlds::g_default_threads.store(saved); }
};

PwRun RunPair(const char* a_path, const char* b_path, std::uint64_t seed, int threads, int rounds)
{
    EnsureCardsPw();
    const Decklist da = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(a_path));
    const Decklist db = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(b_path));
    auto prof = std::make_shared<const MulliganProfile>(MulliganProfile::DefaultProfile());
    PwThreadsScope _t(threads);
    PwRun out;
    duel::DuelConfig c;
    c.a.name = "A"; c.a.deck = &da; c.a.profile = prof; c.a.depth = 2; c.a.budget_ms = 4; c.a.seed = seed; c.a.nc = true;
    c.b.name = "B"; c.b.deck = &db; c.b.profile = prof; c.b.depth = 2; c.b.budget_ms = 4; c.b.seed = seed + 101; c.b.nc = true;
    c.a.nc_k = 8; c.b.nc_k = 8;
    c.game_index = 0;
    c.max_turns = 15;
    c.stop_after_round = rounds;
    c.job = "unit-parworlds";
    c.on_half_turn = [&out](int round, bool a_moved, const GameState&, const GameState&, const std::string& ad,
                            const std::string& bd)
    { out.halves.push_back(std::to_string(round) + (a_moved ? "A " : "B ") + ad + " " + bd); };
    out.r = duel::RunDuel(c);
    return out;
}

void CheckSame(const PwRun& seq, const PwRun& par)
{
    REQUIRE(seq.halves.size() == par.halves.size());
    for (std::size_t i = 0; i < seq.halves.size(); ++i) { CHECK(seq.halves[i] == par.halves[i]); }
    CHECK(seq.r.a_digest == par.r.a_digest);
    CHECK(seq.r.b_digest == par.r.b_digest);
    CHECK(seq.r.winner == par.r.winner);
    CHECK(seq.r.round == par.r.round);
    CHECK(seq.r.a_life == par.r.a_life);
    CHECK(seq.r.b_life == par.r.b_life);
    CHECK(seq.r.units == par.r.units);
}
}  // namespace

TEST_CASE("duel-parworlds: Enchanted Evening vs Stompy plays the same game on 1, 4 and 8 lanes")
{
    const char* ee = "decks/Enchanted Evening/Enchanted Evening.cod";
    const char* st = "decks/Stompy Surprise/Stompy Surprise.cod";
    const PwRun seq = RunPair(ee, st, 4100, 0, 3);
    REQUIRE(!seq.halves.empty());
    CheckSame(seq, RunPair(ee, st, 4100, 4, 3));
    CheckSame(seq, RunPair(ee, st, 4100, 8, 3));
}

TEST_CASE("duel-parworlds: Unpredictable Cyclone vs Enchanted Evening plays the same game on 1, 4 and 8 lanes")
{
    const char* cy = "decks/Unpredictable Cyclone/Unpredictable Cyclone.cod";
    const char* ee = "decks/Enchanted Evening/Enchanted Evening.cod";
    const PwRun seq = RunPair(cy, ee, 4200, 0, 3);
    REQUIRE(!seq.halves.empty());
    CheckSame(seq, RunPair(cy, ee, 4200, 4, 3));
    CheckSame(seq, RunPair(cy, ee, 4200, 8, 3));
}
