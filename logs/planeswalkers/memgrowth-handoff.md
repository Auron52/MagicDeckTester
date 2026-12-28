# Planeswalkers Stage 4 memory growth: handoff (2026-12-27)

Full write-up: `docs/design/planeswalkers-stage4-memory.md`.

## Done
- 78f51382e: mtg-analyze memory-aware admission (`MTG_ANALYZE_ADMIT_PCT`, default 50% of the RSS cap, 0 = off)
  in `AnalyzerEngine::RunForRecords`; `MTG_AXES_MEM_TRACE=2` list-shape diagnostic in TurnSolver.cpp
  (inert unless set).
- Design note + this handoff committed after it (see `git log`).
- Root cause: no leak. The live heap is the plan list of searched mains (mostly inside mulligan bottoming
  rollouts) = cross product of 5-6 walkers' loyalty options: 190,608 plans x 1.15M Actions (680 B) ~1.4 GB per
  list; single-game peaks 1.3-2.0 GB; long games are the ones in flight.

## Measurements
- Single games (Release, d5 b20, no profile, seeds 5000000+gi): peaks 56 MB .. 2.0 GB (gi5 2.0 G, gi6 1.98 G, gi3 1.33 G).
- 12 games sequential in one process: no accumulation (min 0.12-0.5 G between heavy turns, max 1.6 G).
- Analyzer 14 workers cap 4 G seed 777: before = cap hit at 1,008 s (45 dispatched); after = 2.74 G max at 666 s
  when the box OOM-rebooted (06:07 UTC) -- comparison incomplete.
- Identity: Burn MTG_ANALYZE_SCALE=10 seed 4242, holds forced: profile JSON byte-identical to pre-change binary.

## Side effect to clean (coordinator's call)
- `decks/Burn/Burn.profile.json` was OVERWRITTEN by my mtg-analyze identity runs (mtg-analyze writes the profile
  next to the deck). Not intended; `git checkout decks/Burn/Burn.profile.json` restores it.

## Remaining
1. Release rebuild at HEAD (build/Release, mtg + mtg-analyze) -- check `build/scratch/claude-planeswalkers/mem/build-release2.done`.
2. Optional: a completed before/after analyzer window (not run: box memory).
3. Deferred, play change: F6 identity fold for Oko +1 at identical Food tokens / identical Birds (doc section).

## No jobs running from this work.
