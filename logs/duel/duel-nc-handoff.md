# duel-nc handoff (compact, current state only; parent session 9343bb0f; 2026-12-10 ~14:35 UTC)

Worktree `.claude/worktrees/duel-nc`, branch `wip/duel-nc` (local tip = this handoff commit; remote still has the pre-rebase tip). Design + audit:
`docs/design/duel-nc.md` (sections 1-5, 2.8 opponent hidden zones, 2.9 resolution isolation; section 6.1-6.3 filled, 6.4-6.6 pending).
History: git log of wip/duel-nc. Scratch: `build/scratch/duel/nc/` (S below).

## USER rulings (verbatim, 2026-12-10)
"I didn't use the replay viewer as much for goldfishing, but that was because it was clairvoyant and would take weird
lines. My hope is that the non-clairvoyant 1v1 play will be much closer to human play and hence be easier to evaluate."
"Okay, we need to fix that. You can't play fairly vs the opponent unless you hide your library."
"Beyond any cards you actually know like those that were revealed by Ponder or other effects and those that we put
back with Brainstorm etc."
Also (via parent): "We do need the duel-viewer to act the same as normal play." Settings (K, budget, depth) are the
USER's: report numbers, don't settle them.

## Commits (wip/duel-nc, REBASED 14:27 UTC onto origin/feature/control-mode 946237abf; pre-rebase tip kept as
   backup/2026-12-10/duel-nc-prerebase = e17c65aac; not yet pushed after the rebase)
* fb5358155 NC implementation; a1a10d968 MTG_BLIND_K (default 1); f1574f171 canonical determinisation + resolution
  isolation; 014cc050a ClearPrivatePins; c9e1554d5 doc 6.1-6.3 (cost root cause).

## Goal 1 DONE (no code change): the "~670 s unexplained" was a misread. `[duel-cost] dev=<n>/<cpu_ms>/<added>`, so
Elementals' dev=8/700483/26632 = 700 s in B's 8 development forecasts of EE (perf profile agrees: B 549 s, forecasts
543 s). Forecast scratch threads are not blind; per-forecast ratio NC/cand11 median ~0.95x, heavy tail where the NC game
reached a big EE board. Doc section 6.3 has the numbers. => bin3 stays the A/B binary; ab3 not touched.

## Measurements (bin3 = S/bin3/mtg, src a698202c3 pre-rebase)
* Units 4648/4648 (S/units3.log). Identity goldfish/control vs cand11 23/23 (S/identity3/identity_result.txt).
* Smoke 21 K=1 vs cand11 (pair_nc.py S/smoke3/batch.err build/scratch/duel/cand11/smoke/log/batch.err): EE delta -0.048
  (se 0.146), 4 flips to EE / 5 to opp, CPU 1.42x. Breakdown (S/costsum.py): B's forecasts of EE 2482 vs 1492 s, EE turns
  978 vs 721 s, EE's forecasts of B 251 vs 152 s, B turns 192 vs 255 s. Per duel: S/costcmp.py.
* K=4 vs K=1 on the PRE-FIX binary (indicative only): 13.0% of 261 main decisions changed plan; CPU 1.26x; delta 0.

## Running jobs (all mine)
* ab3 chain PID 2998115 (S/ab3_run.sh, bin3, 1200 screen duels, nc on, full cores) queued on BOX.lock behind another
  agent's c11fix measurement (PID 3032254). Markers S/ab3/DONE | STOPPED. Pair: `python3 S/pair_nc.py S/ab3/batch.err
  build/scratch/duel/cand11/ab/batch.err` (cand11 ab complete: 3100 duels).
* K=4 smoke relaunch PID 3048535 (S/k4b.sh, bin3, MTG_BLIND_K=4, lane 2) -> S/smoke3_k4/{batch.err,DONE}. (The first
  K=4 launch was stopped by me at 14:12 to let the profile run; its partial err is batch.err.part1, ignore.)
  Compare: pair_nc.py smoke3_k4/batch.err smoke3/batch.err; costsum.py; grep '^\[nc-k\]' (agree0, changed).
* build4 chain PID 3050667 (S/build4.sh): rebased build -> S/bin4 (+SHA.txt) -> units4 -> identity4 -> replay4 (5 smoke
  flips cyclone/landfall/mill/snow/pd with --game-trace-dir S/replay4/trace; their [duel] digests must equal smoke3's ->
  bin4 play == bin3). Marker S/build4.ALLDONE.

## Remaining, in order
1. K=4 numbers (smoke3_k4 vs smoke3): CPU ratio, % decisions changed, flips. Default stays K=1 (USER).
2. build4 chain: units4 pass, identity4 23/23, replay4 digests == smoke3 -> bin4 is the READY binary (play == bin3).
   Explain each replayed EE loss (cyclone, landfall, mill, snow) from the trace: not knowing the draw, not a bug.
3. ab3 result: per-deck EE win %, delta vs cand11 with se, flips, CPU; EE goal >50% overall, ~60% vs creature decks.
4. Fill duel-nc.md 6.4-6.6; write S/READY.txt; push wip/duel-nc (force-with-lease: it was rebased); CI watch
   `gh run watch <id> --interval 60 --exit-status` in background; report Windows.

## Open questions (defaults taken)
* K (samples per decision): default 1; K=4 numbers above for the USER.
* FoV window probes keep the active side's own in-turn plan pins (the responder's model of X uses X's real plan
  for the rest of X's turn). Default: unchanged; flag to the USER.
* Asymmetric a_nc/b_nc: the canonical-determinisation flag follows the thread's side (windows run on the active
  side's thread). Default: accepted (A/B arms are symmetric).
* Not covered (no gauntlet card): miracle choice, Dimir Machinations, Expressive Iteration, stages_cards draws.

## Hard rules for the next agent
Push wip/duel-nc only; never feature/control-mode or phase-1-2-deck-analyzer. Builds only via ./build.sh through
box_lane (<=2 slots). Big batches only under flock build/scratch/control-mode/BOX.lock as ONE --batch. No timeouts,
no pgrep -f/pkill -f, no `cd X && ...`, no rm on variable paths, never edit a running script in place. Hand off at
~250K with a compact handoff like this one.
