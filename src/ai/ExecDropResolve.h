#pragma once
// THE DROP RE-SOLVE (set7 review defect 2c; S7__MBurn__Cyclone__02 seq 34/51). On a duel side's REAL turn the executor
// can be handed a plan whose casts cannot be paid on the real board (an NC-K vote's plan was scored in sampled worlds;
// the real one differs). A declared cast the executor could not pay is a DROP: the rest of the plan was scored on a turn
// that is not happening, so AIEngine::TakeTurn asks GameEngine::MainPhase for a fresh search of the phase, rooted on the
// board as it is (idle pass included; an open land drop decided again) -- never an idle phase.
//
// This header holds the two pieces of that loop that do not need an engine, so they are unit-tested on their own
// (test/unit/test_s7fix_exec.cpp):
//   * ProgressStamp: a fingerprint of everything a main-phase pass can change on the active side's real state.
//   * AfterDrop: given the stamps around a pass that dropped a cast, whether to request the re-solve, and the
//     root-plan exclusions the re-solve's root reads (AIEngine::m_unexec_keys). A pass that realised NOTHING excludes
//     its root plan's key (the same root would be re-picked); failing again with no progress while that key is already
//     excluded ends the re-solves (the fallback search, which reads no root filter, re-picked it). Each request
//     therefore follows progress on the real board or excludes one more root plan, so the loop terminates.
#include "../core/EnvFlags.h"
#include "../core/GameState.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace execdrop
{
// A fingerprint, not an identity: two equal stamps around a pass mean the pass realised nothing at all, so a fresh
// search rooted on the same state would see the same position. A collision can only end the re-solves one pass early,
// never loop them.
inline std::uint64_t ProgressStamp(const GameState& state, bool is_pre_combat_main)
{
    std::uint64_t h = 1469598103934665603ull;
    auto mix = [&h](std::uint64_t v) { h ^= v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2); };
    const Player& ap = state.ActivePlayer();
    mix(static_cast<std::uint64_t>(state.turn_number));
    mix(is_pre_combat_main ? 1u : 2u);
    mix(static_cast<std::uint64_t>(state.active_player_index));
    mix(static_cast<std::uint64_t>(state.spells_cast_this_turn));
    mix(static_cast<std::uint64_t>(ap.lands_played_this_turn));
    mix(ap.hand.size());
    mix(ap.library.size());
    mix(ap.graveyard.size());
    mix(state.battlefield.size());
    for (const Permanent& bp : state.battlefield)
    {
        mix((static_cast<std::uint64_t>(static_cast<std::uint32_t>(bp.card.m_number)) << 2)
            | (bp.tapped ? 1u : 0u) | (bp.controller_index == state.active_player_index ? 2u : 0u));
    }
    const ManaPool& f = state.floating_mana;
    mix(static_cast<std::uint64_t>(f.white + 7 * f.blue + 49 * f.black + 343 * f.red + 2401 * f.green
                                   + 16807 * f.colorless + 117649 * f.wild));
    mix(static_cast<std::uint64_t>(static_cast<std::int64_t>(ap.life)));
    mix(static_cast<std::uint64_t>(static_cast<std::int64_t>(state.Opponent().life)));
    return h;
}

// At the top of a pass: exclusions recorded for another position do not apply to this one.
inline void ResetIfMoved(std::vector<std::string>& keys, std::uint64_t& memo_stamp, std::uint64_t stamp_now)
{
    if (stamp_now != memo_stamp) { keys.clear(); memo_stamp = 0; }
}

// After a pass that dropped a declared cast. `stamp0` = ProgressStamp before the pass executed anything, `stamp_now`
// after it; `root_key` = the executed plan's nck::RootKey (empty: no key to exclude). Returns whether to request the
// re-solve; `no_progress_out` (optional) reports whether the pass realised nothing.
inline bool AfterDrop(std::vector<std::string>& keys, std::uint64_t& memo_stamp, const std::string& root_key,
                      std::uint64_t stamp0, std::uint64_t stamp_now, bool* no_progress_out = nullptr)
{
    const bool no_progress = stamp_now == stamp0 && !root_key.empty();
    if (no_progress_out != nullptr) { *no_progress_out = no_progress; }
    if (!no_progress) { return true; }
    if (memo_stamp != stamp_now) { keys.clear(); memo_stamp = stamp_now; }
    if (std::find(keys.begin(), keys.end(), root_key) != keys.end()) { return false; }
    keys.push_back(root_key);
    return true;
}

// THE PHASE RE-ENTRY BACKSTOP (idea-mburn R1; MTG_PHASE_REENTRY_NOPROG_STOP, DEFAULT ON: a sound fold, =0 off).
// GameEngine::MainPhase re-enters a main phase while a breakpoint re-solve is pending (AIEngine::BpReSolveRequested),
// bounded by library + hand + 8 passes on the premise that each request follows real progress. Set11 (int13j): four
// Midrange Burn END_TURN steps with Light Up the Stage cards staged held 54-61 BYTE-IDENTICAL NC-K votes, each playing
// <pass> (S11__Cyclone__MBurn__01 r4: 61 votes, the bound library + hand + 8; S11__EE__MBurn__01 r3: 59; S11__Merfolk__MBurn__00
// r5: 56; S11__MBurn__EE__01 r5: 54; ~900 s of own-search CPU). The arming path was the staged-card section snapshot
// (fixed at the source by s11fix-vote2 B: MTG_EXEC_SECTION_AFTER_MERGE and the executor's MTG_BP_RESOLVE_NOPROG_FOLD);
// this is the loop's own guard, so any OTHER path that re-arms without progress cannot spin to the bound again.
// A re-entry pass that realised nothing on the real board (equal ProgressStamps around it), drew no unknown card, and
// whose only reason to go on is a breakpoint re-solve would root the same search on the same position: it repeats a
// decision already made, so the phase ends there. Window and drop re-solves are excluded (a window changes the other
// side, a drop re-solve excludes one more root plan: the next search differs), as is a human chooser. Pure; unit-tested
// (test_idea_mburn.cpp).
inline bool PhaseReentryRepeats(bool bp_requested, bool other_requested, int new_unknown_draws, bool human,
                                std::uint64_t stamp_before, std::uint64_t stamp_after)
{
    return bp_requested && !other_requested && new_unknown_draws == 0 && !human && stamp_before == stamp_after;
}
// THE SEED RE-SOLVE SURVIVES THE NC DRAW COUNT (s12fix-vote3, set11 FIX-QUEUE #38; MTG_NC_SEED_RESOLVE_KEEP, DEFAULT ON, =0
// the old loss; a completeness fix). GameEngine::MainPhase decides after every pass whether to re-enter the phase. On a
// non-clairvoyant side (nc_redraw) the pass's own request -- TakeTurn's return -- is OVERWRITTEN by "did the pass draw an
// unknown card", and the window, drop and breakpoint re-solves are then re-asserted. The SEED re-solve (E7: a pass that
// realised a searched cycle seed stops right after it and asks for a fresh search on the post-cycle board,
// AIEngine::SeedReSolveRequested) was not, so it was lost whenever the cycled card was already KNOWN when the pass decided
// (MTG_NC_REDRAW_SEEN): AB__CH__Cyclone__MBurn__00 r2 seq 21-26 -- Ponder kept {Seething Song, Mountain, Island} on top and
// drew the Song; the breakpoint re-search then cycled Street Wraith, which drew the (seen) Mountain; zero unknown draws, so
// the phase ended with no search, no land drop on one land, and Ponder discarded at cleanup. This is the whole post-pass
// decision, so both of MainPhase's call sites share it. `new_unknown_draws`: the pass's unknown draws as the caller counts
// them (a human's main phase excludes the draws it has seen). Pure; unit-tested (test_s12fix_vote3.cpp).
inline bool NcSeedResolveKeepOn()
{
    static const bool on = EnvOn("MTG_NC_SEED_RESOLVE_KEEP", true);
    return on;
}
struct ReentryAfterPass
{
    bool nc_redraw = false;      // a non-clairvoyant side: the pass's return is replaced by its unknown-draw count
    bool take_turn = false;      // AIEngine::TakeTurn's return for the pass
    int new_unknown_draws = 0;
    bool turn_over = false;      // duelhook::TurnOver(): a window ended the game
    bool window = false;         // AIEngine::WindowReSolveRequested
    bool drop = false;           // AIEngine::DropReSolveRequested
    bool bp = false;             // AIEngine::BpReSolveRequested
    bool seed = false;           // AIEngine::SeedReSolveRequested
};
inline bool PhaseReentryWanted(const ReentryAfterPass& in, bool seed_keep)
{
    bool may = in.take_turn;
    if (in.nc_redraw) { may = in.new_unknown_draws > 0; }
    if (in.turn_over) { return may; }
    if (in.window || in.drop || in.bp) { may = true; }
    if (seed_keep && in.seed) { may = true; }
    return may;
}
}  // namespace execdrop
