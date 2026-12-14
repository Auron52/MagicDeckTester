# duel-viewer-proc handoff v8 (thirteenth agent -> fourteenth; 2026-12-11 ~20:55 UTC; parent session 9343bb0f)

Read this, then `docs/design/duel-proc-split-plan.md` section "Status 2026-12-11 (thirteenth agent)".
`S` = `build/scratch/duel/viewer_proc`. Worktree `.claude/worktrees/duel-viewer-proc-c11`, branch
**`wip/duel-wp10-c12`** checked out, tip **ce958785b** (pushed). Landing branch **`wip/duel-wp10-c12-land`** = ce958785b
(origin/feature/control-mode was still b34dd7a3d at 20:50, so no rebase was needed). The PARENT lands it.

## Done
1. **Cyclone residual fixed (log-only).** With 65b61afe1 all trace + MTG_FOV_DUMP lines already matched; only a_digest
   differed. Traces (S/c13/trace1, trace2; `--game-trace-dir`) showed extra `DRAW Steam Vents` lines in the ACTIVE
   side's log in-process: copies of the responder's state built on X's thread with X's real logger live --
   BuildWindowMenu (Remand option's `o.pay(after)`), build_answers (`payer_can_pay`), GameOverCheck (Y's
   response-applied copy: the taken Remand's draw). Each now under RevealLogPause (62439a172, b0e3ed1b5).
   **Gate S/c13/gate2 (binary S/bin/mtg_c13b = src of b0e3ed1b5): split == peer_fb == inproc 5/5, 0 gaps, 0 failed.**
2. **Scorer deck-out defect fixed (62439a172, play change, both paths alike).** FovForecast's views were Snapshots with no
   library; Project empties a view-less projected library but `opponent_library_dealt` stays set, so a library READER
   (Cyclone/Ulamog, Critter/Unexpectedly Absent) decked the other side at its first end-of-turn opponent draw: scorer
   "wins" on turn 3. Now each scorer view carries HiddenLibrary(owner state, window+ply seed) exactly when the receiver
   reads libraries (RespCtx::x_reads_lib / y_reads_lib, set in both Briefs: DuelRunner.cpp ~3992, DuelSplit.inc ~1110).
   Cyclone gate FOV dump: 0 decked flags after (was flags=10101 at y1 turn=3); e000_g09 B7 -> A8 in every arm.
   DIAGNOSTIC manifest key `"scorer_lib": "off"` (in-process RunDuel only, duel::t_scorer_lib_off) = old arm.
3. Gates on mtg_c13b: units 4664/4664 (S/c13/val2/units.log); goldfish/control identity 23/23 vs
   build/scratch/duel/nc/landid (S/c13/val2/identity_result.txt).

## Running (detached, setsid)
- **c12 chain** (agent #12) `S/c12/chain.sh` pid 3564971: holds a BOX.lock waiter for the NC-STAMPS run (382 W10on
  duels, binary mtg_c12a) -> `S/c12/stamps/`, DONE marker **`S/c12/DONE`**, log S/c12/chain.log.
- **c13 chain1** `S/c13/chain1.sh` (bash pid 3589033): lane part DONE; queued on BOX.lock for the **decking A/B**
  (S/c13/deckab/m.json: the 48 W10on duels with a library reader -- cyclone 34, critter 14 -- x arms `__lib` / `__nolib`,
  ONE pooled batch, binary mtg_c13a = 62439a172 src; the GameOverCheck log pause in c13b is log-only) ->
  `S/c13/deckab/out/`, DONE marker **`S/c13/DONE1`**, log S/c13/chain1.log.
- BOX.lock queue at 20:50: c11fix5 always-sweep A/B (1255/1257, tail), then nck A/B (2398 jobs, hours), then the two
  above (flock order not guaranteed).

## Remaining, in order
1. When S/c13/DONE1: `python3 S/c13/deckab_report.py S/c13/deckab/out/batch.err` (per deck EE win% nolib vs lib,
   paired; flips). Also check `__nolib` == S/c12/stamps on winner/round/life for the same 48 jobs (the off switch
   reproduces the old views; digests may differ only by the log pauses). Report the effect (a correctness fix of a
   modelling defect, not an adoption question). Root-cause any net-worse deck (find the flipped duels, FOV dump them).
2. When S/c12/DONE: `python3 S/c13/stamps_report.py` (defaults: S/wp10/new/batch.err vs S/c12/stamps/batch.err; per
   deck EE win%, paired). Root-cause any net-worse deck.
3. If origin/feature/control-mode moves before the parent lands: rebase wip/duel-wp10-c12 (no merges), rebuild
   (`bash scripts/box_lane.sh --slots 2 -- env -C <wt> ./build.sh release -- --target mtg mtg-test`), units + landid,
   re-push wip/duel-wp10-c12-land. NOTE: touch an edited source if you edit while a build runs (twice this session a
   compile read the pre-edit file; check `.ninja_log` start time vs the edit).
4. Optional follow-up (noted in the plan doc): end-step sync (`end_step_sync` / `EndStepSyncP`) projects a view without a
   library, so a reader's real state loses its projected library for the rest of that end step (own end step: the
   opponent draw sets opponent_decked). Fix = keep the projected library + its Given numbers across that Project.
5. Not started: the human side over the split (DuelSplit.inc ~2600 throws ProtocolGap): needs a public mirror of the
   remote side kept from its exports for the human's frames (HumanSide::Bind's `opp`), on_half_turn reading the mirror,
   and B's digest from the server. nck's `nc_known` hook: pass the known-card set into NcModelOf (in-process) and
   LocalPeer::Window (split) -- do not duplicate nck.

## Tools (S/c13/)
firstdiff.py <batch.err> [armA armB ctx] (first differing trace line per base, cpu/ms fields stripped);
deckab_report.py; stamps_report.py; wait.sh <markers...>.

## USER rulings (verbatim)
- "Yes, we shouldn't read the opponent's hand. We should, however, know how many cards they have and do some rollouts
  under uncertainty."
- Q5: "It should look at what it thinks the best play is, but then adjust to what I actually do."
- "We do need the duel-viewer to act the same as normal play."
- "Also note that what we see from discard or other things that reveal the opponents hand should be remembered and not
  resampled." (the nck branch adds `nc_known`; don't duplicate.)
- Q6 (USER-owned, unanswered; default in force): FoV probes stop following the active side's private plan pins and
  re-search on a sampled hand.
- No greedy pick inside the search window; pass is always offered; completeness at large budget.
