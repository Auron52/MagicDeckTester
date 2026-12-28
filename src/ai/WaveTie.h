#pragma once
// WAVE MEASURED TIES (MTG_WAVE_MEASURED_TIE, DEFAULT ON; s7fix-cyc item 1). The pure rule SolveWithLookahead's deferred
// waves (the breakpoint continuation waves and the group-wave tranches) use to decide whether a wave-scored variant
// replaces the pass's best. Kept here, pure, so it is unit-tested (test/unit/test_wave_tie.cpp).
//
// The waves' original contract: a variant takes the best only on a STRICTLY earlier win turn. Their reason: a deferred
// rank shares its base plan's static value, so the main loop's last tie key (plan.value) would let it displace an
// equally good searched line for no measured reason, and requiring a strict improvement is what makes stopping mid-wave
// safe. But it also made every wave variant unpickable on an equal win turn whatever it MEASURED, and the duel's no-win
// plateau is all equal win turns: S7__Cyclone__Merfolk__02 seq 63 -- Brainstorm, scored as a wave variant, could never
// displace Ponder, the wave-0 rank, so the no-win fallback's choice between them was the enumeration order. A variant
// that survives the opponent's notional turn could not displace a base that dies there either (OWN DEATH RANKS LAST
// covered the main loop only).
//
// The rule: a strictly earlier win always takes; on an equal win turn (flag on) the variant takes only by a strictly
// better MEASURED key, in the main candidate loop's order -- own death ranks last, then the graded no-win leaf where
// both are graded -- never by plan.value, and never for a variant the main loop forbids a tie (`no_tie`: an FB
// banked-hold flip, a Soulstoke-hold twin). Every variant taken is strictly better under that order, so stopping mid-wave
// stays safe. Flag off: the strict win turn alone.
#include "RootTrace.h"

namespace wavetie
{
struct Best
{
    bool has = false;                           // the pass holds a best
    int win = 0;                                // its win turn
    long long tb = roottrace::kInvalidTb;       // its graded no-win leaf key (kInvalidTb = unmeasured)
};
// `measured_ties` = MTG_WAVE_MEASURED_TIE; `own_death_last` = MTG_OWN_DEATH_RANKS_LAST; `leaf_live` = the graded leaf
// is the tie key at this root (leafeval::Active() || the win-probability root), as the main loop's tb_live.
inline bool Takes(const Best& b, int win, long long tb, bool no_tie, bool measured_ties, bool own_death_last, bool leaf_live)
{
    if (!b.has) { return true; }
    if (win != b.win) { return win < b.win; }
    if (!measured_ties || no_tie) { return false; }
    const bool dead = tb == roottrace::kOwnDeathTb, best_dead = b.tb == roottrace::kOwnDeathTb;
    if (own_death_last && dead != best_dead) { return !dead; }
    return leaf_live && tb != roottrace::kInvalidTb && b.tb != roottrace::kInvalidTb && tb < b.tb;
}
}   // namespace wavetie
