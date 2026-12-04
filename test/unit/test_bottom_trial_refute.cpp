// MTG_BOTTOM_TRIAL_REFUTE (AIEngine::TakeTurn, 2026-12-04; with MTG_BOTTOM_TRIAL_HORIZON only): a horizon-clipped
// bottom trial ends at the first decision whose BUDGETED full-line search completed the clamped rung through its stop
// S with no win, no truncation event and no budget bind. See docs/design/bottom-trial-horizon-crossdeck.md section 6.
//
//   1. Lever off: byte-identical to the v2 horizon alone (same bottomed cards, same win turn, same work units), and
//      the dry-run record (t_bottom_trial_refute) still names the turns the lever WOULD have cut at.
//   2. Lever on: identical wherever no trial met the test; strictly fewer units wherever one did; and on the seeds
//      checked here the same bottomed cards and win turn (the lever only ends trials that were going to lose).
//   3. An unlimited budget: inert (the unlimited proven-no-win finish already ends those trials).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/GameWorkMeter.h"
#include "ai/HeuristicArm.h"
#include "ai/MulliganProfileIO.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HandEntry.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <cstdint>
#include <vector>

namespace
{
void EnsureCardsBtr()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

// Walls: no keep table and no refine stage, so every mulligan's bottom is chosen by clairvoyant trials under the
// strict turn cut -- the decks MTG_BOTTOM_TRIAL_HORIZON touches.
const char* kWallsDeck = "decks/Walls/Walls.cod";
const char* kWallsProf = "decks/Walls/Walls.profile.json";

struct ArmScope
{
    std::int8_t h, r;
    ArmScope(int horizon, int refute)
        : h(heurarm::t_arm[heurarm::BOTTOM_TRIAL_HORIZON]), r(heurarm::t_arm[heurarm::BOTTOM_TRIAL_REFUTE])
    {
        heurarm::t_arm[heurarm::BOTTOM_TRIAL_HORIZON] = static_cast<std::int8_t>(horizon);
        heurarm::t_arm[heurarm::BOTTOM_TRIAL_REFUTE]  = static_cast<std::int8_t>(refute);
    }
    ~ArmScope()
    {
        heurarm::t_arm[heurarm::BOTTOM_TRIAL_HORIZON] = h;
        heurarm::t_arm[heurarm::BOTTOM_TRIAL_REFUTE]  = r;
    }
};

struct Result
{
    int win = 0;
    std::vector<int> bottomed;
    long long units = 0;
    int refute_turn = 0;   // the first strict refutation recorded over the call's trials (0 = none)
};

Result Run(const MulliganProfile& prof, const GameState& s, int depth, int budget_ms, int refute)
{
    ArmScope arm(1, refute);
    AIEngine eng(prof, depth, budget_ms);
    // Untraced trials never reset the record (GameEngine::PlayOutFrom resets it per TRACED trial), so it holds the
    // first turn any trial of this call met the test.
    t_bottom_trial_refute[0] = 0;
    t_bottom_trial_refute[1] = 0;
    const long long u0 = gamework::t_used;
    Result r;
    r.win         = eng.RolloutKeepWinTurn(s, 1, 8);
    r.units       = gamework::t_used - u0;
    r.bottomed    = eng.LastBottomedNumbers();
    r.refute_turn = t_bottom_trial_refute[0];
    return r;
}
}   // namespace

TEST_CASE("MTG_BOTTOM_TRIAL_REFUTE: off is the v2 horizon; on cuts only the trials it names, and keeps the pick")
{
    EnsureCardsBtr();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kWallsDeck));
    const MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath(kWallsProf));
    int fired = 0;
    for (std::uint64_t seed = 20020; seed < 20026; ++seed)
    {
        GameState s = GoldFishRunner::SetupGame(deck, seed);
        DrawIntoHand(s, s.active_player_index, 7, HandEntryReason::Opening);
        const Result off  = Run(prof, s, 3, 10, 0);
        const Result off2 = Run(prof, s, 3, 10, 0);
        const Result on   = Run(prof, s, 3, 10, 1);
        INFO("seed " << seed);
        // The dry-run record is a read: two lever-off runs agree on everything, the record included.
        CHECK(off.units == off2.units);
        CHECK(off.refute_turn == off2.refute_turn);
        // The lever acts exactly where the record says a trial met the test.
        CHECK(on.refute_turn == off.refute_turn);
        if (off.refute_turn == 0) { CHECK(on.units == off.units); }
        else                      { CHECK(on.units < off.units); ++fired; }
        CHECK(on.bottomed == off.bottomed);
        CHECK(on.win == off.win);
    }
    CHECK(fired > 0);   // the seeds exercise the cut (if this drops, pick seeds whose trials still meet the test)
}

TEST_CASE("MTG_BOTTOM_TRIAL_REFUTE: inert at an unlimited budget")
{
    EnsureCardsBtr();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kWallsDeck));
    const MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath(kWallsProf));
    for (std::uint64_t seed = 20020; seed < 20022; ++seed)
    {
        GameState s = GoldFishRunner::SetupGame(deck, seed);
        DrawIntoHand(s, s.active_player_index, 7, HandEntryReason::Opening);
        const Result off = Run(prof, s, 2, 0, 0);
        const Result on  = Run(prof, s, 2, 0, 1);
        INFO("seed " << seed);
        CHECK(on.units == off.units);
        CHECK(on.bottomed == off.bottomed);
        CHECK(on.win == off.win);
        CHECK(off.refute_turn == 0);   // the unlimited finish ends these trials first; the budgeted test never runs
    }
}
