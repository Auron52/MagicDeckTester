# duel-nc handoff (compact, current state only; parent session 9343bb0f; 2026-12-11 ~01:15 UTC)

Worktree `.claude/worktrees/duel-nc` (now checked out on **wip/duel-nc-land**). Design + results: `docs/design/duel-nc.md`
(6.7 the fix, **6.8 gates / A/B ab4 / T1 land / perf**). Scratch S = `build/scratch/duel/nc/`. READY state: `S/READY.txt`.

## USER rulings (verbatim, 2026-12-10)
"I didn't use the replay viewer as much for goldfishing, but that was because it was clairvoyant and would take weird
lines. My hope is that the non-clairvoyant 1v1 play will be much closer to human play and hence be easier to evaluate."
"Okay, we need to fix that. You can't play fairly vs the opponent unless you hide your library."
"Beyond any cards you actually know like those that were revealed by Ponder or other effects and those that we put
back with Brainstorm etc."
Also (via parent): "We do need the duel-viewer to act the same as normal play." Settings (K, budget, depth) are the
USER's: report numbers, don't settle them. K stays 1 (USER decision).

## Branches
* wip/duel-nc: ... 989df2116 (the sampled-copy shuffle, src of bin5) ... d62955a50 (doc 6.8). src tree 83e03286.
* **wip/duel-nc-land** = wip/duel-nc replayed (`git replay`, no merges) onto origin/feature/control-mode 39164bb7d;
  tip 4e5025d31 + the handoff commit. Same src/test/cmake tree as wip/duel-nc (upstream had docs only).
  The parent lands it on feature/control-mode; agents never push feature/control-mode.

## Results (doc 6.8)
* bin5 gates: units 4649/4649, identity 23/23 vs cand11, smoke5 21/21 (EE 9 vs smoke3 8), CI 48633853808 green.
* ab4 (1195 common duels): vs ab3 -0.2 pp (se 1.1), CPU 1.04x; vs cand11 -3.8 pp (se 1.5), creature13 -8.3 pp
  (se 1.9), CPU 1.20x. EE 41.2% overall, 48.3% creature13 (anchor >50% / ~60%). Tables: `S/rep/ab4_report.txt`.
* T1 land: raw "no T1 entry" counts (176/201/150) are mostly fetches played T1 and cracked at the opponent's end step
  (`2:x`). Real no-T1-land: ab4 14, ab3 27 (+22 unclear), cand11 37 (`S/rep/t1land.py`).
* Perf: tail = EE plan enumeration (EnumeratePlansWithLandUncached / odometer / SubsetPayable) under-priced in units on
  mana-aura boards; present in bin3 and (milder) cand11; the shuffle is 0.01-0.19% of samples. No fix (open item).
  Profiles `S/perf/*.data`; ab4 batch RSS 12.5 -> 16.5 G with 2-4 workers left (process total; the standalone critter
  repro sits at 0.7-2.8 G in EE's round-6 turn, `S/perf/critter.watch`).

## Running jobs (mine)
None. The landing gates finished: `S/land.sh` built wip/duel-nc-land -> S/binland/mtg, sha256 5d83853e... = bin5
(byte-identical); units 4649/4649 (S/land.units.log); identity 23/23 vs cand11 (S/landid/identity_result.txt).
Critter e081_g16n repro killed after ~35 min in EE's round-6 turn: RSS oscillated 0.7-3.0 GB (peak 2.98 GB), no
steady growth, so the ab4 16.5 G was the batch process's total, not this duel (`S/perf/critter.watch`).

## Remaining, in order
1. Parent: land wip/duel-nc-land on feature/control-mode (fast-forward from origin 39164bb7d). Windows CI for the
   pushed land branch: `gh run list --branch wip/duel-nc-land --limit 1`, then `gh run watch <id> --interval 60`.
2. wip/duel-nc is superseded by wip/duel-nc-land (same src; the land branch carries this handoff).

## Open questions for the USER (defaults taken)
* K (samples per decision): default 1 (K=4 / K=8 numbers in doc 6.6-6.7).
* NC costs EE 3.8 pp overall / 8.3 pp vs creature13 vs the clairvoyant arm; NC is the USER's fairness requirement, so
  default = land NC; EE's gap to the anchor is a deck/play question, not an NC defect.
* Plan-enumeration under-pricing (perf tail): default = leave for a separate perf change (it moves play when priced).
* FoV window probes keep the active side's own in-turn plan pins; asymmetric a_nc/b_nc canonical determinisation
  follows the thread's side. Defaults: unchanged / accepted.

## Hard rules for the next agent
Push wip/* only; never feature/control-mode or phase-1-2-deck-analyzer. Builds only via ./build.sh through box_lane
(<=2 slots). Big batches only under flock build/scratch/control-mode/BOX.lock as ONE --batch. No timeouts, no
pgrep -f/pkill -f, no `cd X && ...`, no rm on variable paths, never edit a running script in place. Hand off at ~250K.
