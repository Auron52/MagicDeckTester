# duel-nc handoff (compact, current state only; parent session 9343bb0f; 2026-12-10 ~18:45 UTC)

Worktree `.claude/worktrees/duel-nc`, branch `wip/duel-nc`, rebased onto origin/feature/control-mode 946237abf and
pushed with --force-with-lease (pre-rebase tip e17c65aac kept as branch backup/2026-12-10/duel-nc-prerebase).
Design + results: `docs/design/duel-nc.md` (section 6 filled). Scratch: `build/scratch/duel/nc/` (S below).
READY state: `S/READY.txt`.

## USER rulings (verbatim, 2026-12-10)
"I didn't use the replay viewer as much for goldfishing, but that was because it was clairvoyant and would take weird
lines. My hope is that the non-clairvoyant 1v1 play will be much closer to human play and hence be easier to evaluate."
"Okay, we need to fix that. You can't play fairly vs the opponent unless you hide your library."
"Beyond any cards you actually know like those that were revealed by Ponder or other effects and those that we put
back with Brainstorm etc."
Also (via parent): "We do need the duel-viewer to act the same as normal play." Settings (K, budget, depth) are the
USER's: report numbers, don't settle them.

## Commits (wip/duel-nc)
fb5358155 NC; a1a10d968 MTG_BLIND_K; f1574f171 canonical determinisation + resolution isolation; 014cc050a
ClearPrivatePins; c9e1554d5 / 2590105cd / 104544230 doc section 6 (cost root cause, K=4, replays, A/B).

## Results (details in doc section 6)
* Binary S/bin4/mtg (src 14208d175a40): units 4648/4648, identity 23/23 vs cand11, play == bin3 on 8 replayed duels.
* "~670 s" Elementals cost = misread field: `[duel-cost] dev=<n>/<cpu_ms>/<added>`; it is the opponent's development
  forecasts of EE (perf profile agrees). Not an NC defect; no code change.
* K=4 vs K=1 (smoke, bin3): 11.5% of 244 decisions changed, CPU 1.21x, delta -0.048 (se 0.084). Default K=1 (USER).
* A/B 1199/1200 vs cand11 (S/ab3_report_1199.txt): EE 45.1% -> 41.3%, -3.8 pp (se 1.4); non-burn -5.4 (1.6);
  creature(11) -2.6 (2.0); burn +5.0; CPU 1.16x. Snow -22.0, Boars -18.3, Dragons -16.7, Landfall -16.7.

## Running jobs (mine)
* ab3 chain PID 2998115: one duel left (N9__snow__e043_g12), holds BOX.lock. Marker S/ab3/DONE (then S/ab3/batch.err
  is written). Then rerun `python3 S/ab_report.py S/ab3/batch.err build/scratch/duel/cand11/ab/batch.err`, update doc 6.5
  + READY.txt with the 1200 numbers.
* CI watch for the wip/duel-nc push (gh run watch <id> --interval 60 --exit-status), started by this agent.

## Remaining, in order
1. OPEN DEFECT (likely part of the EE drop): under NC, EE's budget-bound T1 root search can return the idle pass over
   an equal-win-turn line that plays a land; the land is deferred and never played. Repro (digest-identical to the A/B
   game): `bash S/t1probe2.sh` (dragons e006_g19, MTG_FD_TRACE=1) -> S/t1probe2/batch.err; EE's real T1 is the block
   after the first `[duel-dev] ... round=1 by=A` line: searched_depth=1, used=14346, line `<pass>{land=<none>}` win=8,
   `land=(defer)`. Old arm: S/t1probe_old.sh (cand11 replay binary): depth 1, used=59768, line Foothills + Exploration.
   Also snow e065_g15n (no T1 land with Forest in hand). Find why the NC root spent fewer units and kept the pass on the
   tie (pass evaluated first and the budget cut before land lines? the graded tie-break missing on the blinded root?).
   A fix must be sound (no greedy pick in the search window; the idle pass must remain an option) and then needs the
   usual: units, identity, smoke, A/B on the decks that move.
2. ab3 1200 numbers into doc 6.5 / READY.txt.

## Open questions for the USER (defaults taken)
* K (samples per decision): default 1; K=4 numbers above.
* FoV window probes keep the active side's own in-turn plan pins. Default: unchanged.
* Asymmetric a_nc/b_nc: the canonical-determinisation flag follows the thread's side. Default: accepted.
* Not covered (no gauntlet card): miracle choice, Dimir Machinations, Expressive Iteration, stages_cards draws.

## Hard rules for the next agent
Push wip/duel-nc only; never feature/control-mode or phase-1-2-deck-analyzer. Builds only via ./build.sh through
box_lane (<=2 slots). Big batches only under flock build/scratch/control-mode/BOX.lock as ONE --batch. No timeouts,
no pgrep -f/pkill -f, no `cd X && ...`, no rm on variable paths, never edit a running script in place. Hand off at
~250K with a compact handoff like this one.
