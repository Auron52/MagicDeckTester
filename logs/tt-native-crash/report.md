# Triple Triad crash: "native main continuation has no current search horizon"

Branch `wip/tt-native-crash-20261228`, based on `origin/phase-1-2-deck-analyzer` c33d6c797.

* 832b0e236: first version. It ended the offer probes at a native window in every host.
* ce06239f3: **the fix to take.** It narrows the first version to the case with no horizon, which is
  exactly where the base binary throws.

All changes are in `src/ai/TurnSolver.cpp`.

## Repro (confirmed on origin c33d6c797)

```
build/Release/mtg "decks/Triple Triad/Triple Triad.cod" --games 1 --seed 7350013 --game-index 12
```
No profile, default play settings (d5 b20). The base binary aborts with
`std::logic_error: native main continuation has no current search horizon`, rc=134. The fixed binaries
complete the game: ce06239f3 completes it too (T6 win, rc=0).

## Mechanism

gdb `catch throw` on the crash, with thread-locals read at the throw:

```
RunNativeMainContinuation                 <- throws: t_main_continuation.live=false, greedywindow::t_depth=-1
ApplyPlanDirectBody apply-one lambda      <- the probed plan opened a native main-phase priority window
ApplyPlanDirect (scratch copy)            g_apd_depth = 2
AppendSubdecisionAxes {lambda(Plan const&, vector<int>&)#2} = dredge_offer_probe
PbAxesAndTwins / EnumeratePlansWithLand*
BpDeriveContinuationList / BpEnumEntryFor g_bp_enum_depth = 1 (a breakpoint continuation list)
ApplyPlanDirectBody bp lambda             <- a breakpoint occurrence inside the LIVE apply
ApplyPlanDirect                           g_live_resolve set, g_live_resolve_depth = 1
TurnSolver::ApplyPlanLive
AIEngine::TakeTurn                        (the executor; no search frame open)
GameEngine::MainPhase / PlayOutFrom
AIEngine::RolloutWinTurnFrom <- AIEngine::BottomCards <- HandleMulligan   (a mulligan bottom rollout)
```

1. The executor's real apply (`ApplyPlanLive` under `AIEngine::TakeTurn`'s `LiveResolveScope`) reaches a
   breakpoint occurrence and enumerates its continuation list (`BpEnumEntryFor`; a fresh post-draw board,
   so the memo misses).
2. `AppendSubdecisionAxes` runs the dredge axis: it applies every candidate to a scratch copy to read the
   dredge menu its first unpinned draw offers. Triple Triad reaches this axis because `deck_has_dredge` is
   its opponent pool's flag.
3. A probed plan opens a native main-phase priority window (Triad has owned stack rules). The live apply's
   own windows hand back to the executor (`LiveMainPriorityBoundary`, only at
   `g_apd_depth == g_live_resolve_depth`). The probe is one level deeper, so it falls through to
   `RunNativeMainContinuation`. That needs the enclosing search's horizon (`MainContinuationScope` and a
   `greedywindow` frame), and under the live apply neither exists, so it throws.

Inside a search the same probe has a horizon, so it does not crash. There it runs a nested
`SolveWithLookahead` over the rest of the main, charged to the decision budget.

## Fix (ce06239f3)

The probe's answer is complete when the window opens:

* The dredge probes (adaptive first offer and the Gods singleton record) and the Keranos probe read only
  the chooser their own `ApplyPlanDirectBody` installs at the probe's depth (`ScriptedDredge`,
  `ScriptedKeranosTargets`).
* `RunNativeMainContinuation` opens `MainPreparationContextScope` for the whole continuation, covering
  both its search and its committed apply. That scope installs `ScriptedDredge{empty}` and
  `ScriptedKeranosTargets{empty}`.
* The apply then ends with `NativeMainCompleted`, and no old trailing work runs.
* Keranos triggers and draw pings flush at the site, under the probe's chooser, before the window opens.

So nothing after the window can reach the probe's answer.

At the window site, after the live apply's `LiveMainPriorityBoundary` check, the fix adds
`if (NativeWindowClosesOfferProbe()) { throw NativeMainCompleted{}; }`. The helper returns true only when
both of these hold:

* the current apply is one of those probes, at the probe's depth;
* no horizon is live (`!t_main_continuation.live || greedywindow::t_depth < 0`).

That is exactly the condition under which the next statement, `RunNativeMainContinuation`, threw. So:

* Every path the base binary completed is unchanged (byte-identical by construction).
* Where it crashed, the probe's scratch apply now ends where the continuation would have ended it. The
  answer is the same, and no choice is made: the continuation is not decided, and nothing reads it.
* "Do nothing more" is untouched: real and searched applies open and search the window as before.

### Why not end these probes inside a search too (832b0e236)

Inside a search, ending the probe at the window gives the same answer and drops a nested search per
window-reaching probe. That makes it a candidate sound collapse. Measured on Triple Triad tt_b gi 18
(`--seed 7350019 --game-index 18`), sequential runs on one lane slot:

| binary | run 1 user s | run 2 user s | units | win turn / digest |
|---|---|---|---|---|
| base c33d6c797 | 252 | 323 | 1,539,856 | T4, identical |
| 832b0e236 (probe ends everywhere) | 956 | 1,144 | 1,268,616 | T4, identical |

832b0e236 used 3.5-3.8x the user time with fewer units. The end-of-run counters show where the time went:

| counter | base | 832b0e236 |
|---|---|---|
| `[linepay-live] @search` live_applies | 254K | 9.5M |
| `[enum-memo]` hits / misses | 651 / 8,799 | 25 / 11,257 |
| `[pb-lazy-cands] bp-cache` lazy_lists | 150 | 656 |

The most likely reading: the probe applies are not billed to the decision budget, and the nested
continuation search was what drained the budget for window-reaching probes. With it gone, more priced
enumeration ran, and each list was probed in full by unbilled applies. That collapse is worth having, but
only with a probe charge, as the champion and reflection probes already have (`wildpairfan::ProbeCharge`,
`RfxFanChargeProbe`). Adding a charge re-prices budgeted play for every dredge / Gods / Triad deck, so it
is a play change to A/B separately. It is not part of this crash fix.

## Evidence

* **Crash game:** the base binary aborts (rc=134). 832b0e236 completes it (T6 win, rc=0). ce06239f3 completes it too (T6 win, rc=0).
* **Unit tests:** `mtg-test` (ce06239f3) built in the worktree, filtered by source file to the native-main / Triad / dredge / Gods / Keranos suites (`test_triad_permissions`, `test_passive_bp_records`, `test_cantrips`, `test_extra_turns_permanents`, `test_gods_dredge`, `test_gods_coliseum`, `test_gods_timing`, `test_merfolk_turns`, `test_spirits_discard`, `test_wildpair_b2`, `test_life_changes`, `test_cache_read_guard`): **423 test cases, 193,040 assertions, all passed**.
* **Pooled sample, base vs fix.** One `mtg --batch` per arm, `--threads 2`, `MTG_PGO=0` on both, run on
  the lane. Per-game `<gi> <win_turn> <digest>` are compared below. For 832b0e236, the
  Hinata/Cantrips/Coin Flip jobs and the Triad jobs ran in separate batches; for ce06239f3 all five jobs ran in one batch.

| deck | games | settings | base vs 832b0e236 | base vs ce06239f3 |
|---|---|---|---|---|
| Hinata (Orchard) | 10 | profile play settings | identical; digest 1966244cd0a446c0, units equal | identical; same digest, units equal |
| Cantrips | 20 | profile play settings | identical; digest 67493f2ea733c762, units equal | identical; same digest, units equal |
| Coin Flip | 20 | profile play settings | identical; digest 60ce48853c9c0a45, units equal | identical; same digest, units equal |
| Triple Triad tt_a (seed 7350001, gi 0-11, gi 5 skipped) | 11 | d5 b20, no profile | identical; digest 902955b57f72cec7, units equal | identical; same digest, units equal (5,470,454) |
| Triple Triad tt_b (seed 7350014, gi 13-20, gi 13 skipped) | 7 | d5 b20, no profile | identical win turns + digest 86e75c7f43ed8059; units 3,403,405 -> 3,132,165 (gi 18) | identical; same digest, **units equal (3,403,405; gi 18 1,539,856)** |

The crash game (gi 12) ran on its own, because the base binary aborts on it.

**Play changes outside the crash:** none for either version (68 games, same win turns and digests). The narrow
fix (ce06239f3) also matches base work units exactly on every job, as it must: it acts only where base
threw.

Two Triad games were excluded because they ran for over an hour on the BASE binary:

* tt_a gi 5 (seed 7350006): still running at 1.1 h.
* tt_b gi 13 (seed 7350014): still running at 0.93 h.

Both sat at RSS ~3.6 GB. This is a separate Triad cost problem that predates the fix. The first pooled run
was killed to free the lane, and the A/B was re-run with `skip_games` for those two games.

Wall-clock numbers across batches are not comparable: the box load average was 18-33, and identical unit
counts showed CPU times differing by up to 2x. The gi 18 timing above was taken sequentially on one slot.

## Remaining risks (same class, not fixed here)

* **Other enumeration probes can still throw.** Other enumeration-time probe applies can also open a native
  window under the live apply: the Well probe, the damage-reflection probes, the EOT hold probe, the loam /
  harvest / ring-bearer probes and the slot-prefix probe. They read end state, or depth-matched hooks that
  `MainPreparationContextScope` does not reset. In an owned-stack deck they would still throw the same
  `logic_error`. For them, ending at the window is not answer-identical, because inside a search the
  continuation does reach their answer. They need a decision: either give live-apply enumeration a real
  horizon and budget, or let a probe stop at the window by rule.
* **Board-keyed memo vs horizon-dependent lists.** `BpEnumEntryFor`'s memo is keyed on the board only.
  Inside a search, MTG_PREP_PLY stubs and the end-state probes' nested continuations depend on the horizon
  and the budget. So a list memoised inside a search and served to the live apply can differ from a fresh
  one. A served prep stub would reach `PrepPlyMerge` under the live apply and throw "main preparation stub
  has no current search context". This has not been observed; it is flagged only.
* **Triad's dredge axis may be pure cost.** `deck_has_dredge` is set for Triple Triad from its opponent
  pool. Dredge works only from its owner's graveyard, and Triad's stolen casts go to the opponent's, so
  the dredge axis may be inert for this deck. In that case its probes (one scratch apply per enumerated
  plan) cost time and decide nothing. This fix does not change that.
