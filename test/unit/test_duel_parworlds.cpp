// duel-parworlds (src/duel/DuelParWorlds.h; MTG_DUEL_PAR_WORLDS): the NC-K worlds on parallel lanes are an IDENTITY:
// a duel plays byte-for-byte the same game with the worlds sequential and on 4 or 8 lanes -- every half-turn's
// HalfTurnDigest of both sides, the result, and both sides' search units. The pairings are the slow ones of the small
// set (Enchanted Evening against Stompy and against Unpredictable Cyclone), at a short depth and budget and cut after a
// few rounds. The DEFAULT run is the TINY shape (Enchanted Evening vs Stompy only, K = 3 worlds, round 1, one forecast
// turn, seed 4106 whose first vote reaches a completeness round, 1 / 3 lanes: ~100 s on a loaded box); MTG_PW_TEST_SHAPE=light runs
// both pairings at K = 4, round 1, 1 / 2 / 4 lanes, full forecasts (~20 min), and MTG_PW_TEST_SHAPE=heavy (or MTG_PW_TEST_HEAVY=1) K = 8, three rounds, 1 / 4 / 8 lanes (tens of
// minutes per case). The N-lane arms also run the speculative stage 1 (MTG_DUEL_PW_SPEC, default on): worlds 1..K-1's
// proposal searches start before world 0's own search. MTG_NCK_PAR_COMPLETENESS=1 in the environment checks the
// parallel completeness round (a play change: 1 lane vs N lanes must still agree). The sequential reference is
// MTG_DUEL_PAR_WORLDS=1 (lanes = 1): the parallel-worlds MODE, so the plan-cache pool's per-thread view is on in every
// arm (TurnSolver.cpp plancache "THE PER-THREAD VIEW"). Run the binary again with the duel-speed bundle in the environment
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
#include "core/EnvFlags.h"
#include <cstdlib>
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

PwRun RunPair(const char* a_path, const char* b_path, std::uint64_t seed, int threads, int rounds, int k, int dev_turns)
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
    c.a.nc_k = k; c.b.nc_k = k;
    if (dev_turns > 0) { c.a.develop_turns = dev_turns; c.b.develop_turns = dev_turns; }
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

// The test shape: 0 = tiny (default), 1 = light, 2 = heavy.
static int PwShape()
{
    if (EnvOn("MTG_PW_TEST_HEAVY")) { return 2; }
    const char* e = std::getenv("MTG_PW_TEST_SHAPE");
    if (e == nullptr) { return 0; }
    const std::string v(e);
    return v == "heavy" ? 2 : v == "light" ? 1 : 0;
}

// One pairing at the chosen shape: the same game on 1 lane and on the wider ones.
static void CheckPairing(const char* a, const char* b, std::uint64_t seed)
{
    const int shape = PwShape();
    int rounds = shape == 2 ? 3 : 1;
    const int k = shape == 2 ? 8 : shape == 1 ? 4 : 3, dev = shape == 0 ? 1 : 0;
    // Probing overrides (finding a seed whose votes reach stage 2 and a completeness round): MTG_PW_TEST_SEED_ADD,
    // MTG_PW_TEST_ROUNDS.
    if (const char* e = std::getenv("MTG_PW_TEST_SEED_ADD")) { seed += std::strtoull(e, nullptr, 10); }
    if (const char* e = std::getenv("MTG_PW_TEST_ROUNDS")) { rounds = std::atoi(e); }
    const PwRun seq = RunPair(a, b, seed, 1, rounds, k, dev);
    REQUIRE(!seq.halves.empty());
    if (shape == 0) { CheckSame(seq, RunPair(a, b, seed, 3, rounds, k, dev)); return; }
    CheckSame(seq, RunPair(a, b, seed, shape == 2 ? 4 : 2, rounds, k, dev));
    CheckSame(seq, RunPair(a, b, seed, shape == 2 ? 8 : 4, rounds, k, dev));
}

TEST_CASE("duel-parworlds: Enchanted Evening vs Stompy plays the same game on 1 lane and on parallel lanes")
{
    // Tiny shape: seed 4106, whose round-1 Enchanted Evening vote has two proposals, 7 candidates and a completeness
    // round (stage 1 speculative, stage 2 and stage 3 on the lanes); 4100 at the larger shapes.
    CheckPairing("decks/Enchanted Evening/Enchanted Evening.cod", "decks/Stompy Surprise/Stompy Surprise.cod",
                 PwShape() == 0 ? 4106 : 4100);
}

TEST_CASE("duel-parworlds: Unpredictable Cyclone vs Enchanted Evening plays the same game on 1 lane and on parallel lanes")
{
    if (PwShape() == 0) { return; }   // light / heavy only
    CheckPairing("decks/Unpredictable Cyclone/Unpredictable Cyclone.cod", "decks/Enchanted Evening/Enchanted Evening.cod", 4200);
}
