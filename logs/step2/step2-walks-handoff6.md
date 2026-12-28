# Step 2.0 (MTG_LINEPAYS_WALKS) -- handoff 6 (2026-12-28)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/step2-walks`, branch `wip/step2-walks-20261227` (push only wip/
branches, `--force-with-lease`; never `phase-1-2-deck-analyzer`; subagents never push the shared branch). Report:
`logs/step2/step2-walks-report.md`, section "Session 6". Scratch `S=/workspaces/MagicDeckTester/build/scratch/step2-walks`.

## Done

* Task 1, v20 (= e8379211d) verified. Identity vs v19: AA200 off and CONFIRM 0/200; `$S/v19/inv.json` (AA + Maze gi
  0-99, seed 8960001) 0/200 per arm, all three arms (`$S/v20/`). Unit target on v21 (= v20 + a diagnostic print):
  mode 0 5453/5453; CONFIRM 2 failed (AA:3678, merfolk:1501 -- expected); FULL 6 cases / 7 checks (AA:3678,
  merfolk:1501, edf_pay_rescue:290, jumbo_cactuar:1038/1045, seq_free_attach:144/208 -- expected). `$S/v21/unit.m*.log`.
* Task 2, pause-sink branch: `wip/pause-sink-20261228` head **5b66ef7aa** (from origin/phase-1-2-deck-analyzer
  1c03cf1c4): GameLogger.h only (fast path requires a null cast sink; nothing of cdd1e1c0a is needed, its strict
  counter is what e8379211d deleted). Built, smoke sample 26 decks x 3 games: every digest equal to the origin batch-10
  binary (`$S/ps2/`). Pushed; Windows CI green (run 52259740867). The parent lands it with smoke + regression GT.
* Task 3, Treasure Hunt gi 123: CLEAR CLAIRVOYANCE (MTG_NC_SEARCH=1: all three arms one digest, T5). Report section.
* 10f37039f: `[gate-attrib]` lines carry `job= gi=` (diagnostic print) so a pooled census splits by arm. v21 binary
  `$S/mtg.v21`. da4ce530f report.

## Running

* Census (task 4), ONE pooled batch, v21, 51 decks x arms off/CONFIRM/FULL (light 40 games, heavy 20, seed 7310001),
  18 threads, MTG_RSS_CAP_GB=28, MTG_MANA_ORACLE=2 MTG_GATE_ATTRIB=1: chain `$S/cen/run.sh` (pid in `$S/cen/pid`), batch
  started 10:06 UTC under the bigrun lock, ~4 min per job late on (153 jobs), ETA ~16:00 UTC. Output `$S/cen/on.err`,
  then `split.py` -> `$S/cen/arm{0,4,1}/` (+ `gate.tsv`), `cmp.py` -> `$S/cen/cmp-m4.txt`, `cmp-m1.txt`; marker
  `$S/cen/DONE`. `$S/cen/memguard.sh` kills OUR batch if MemAvailable < 3 GB (log `memguard.log`; an orphaned odometer
  heavy census ran beside it without the lock at the start).
* Partial (light decks, `$S/cen/partial/`): CONFIRM ~neutral (PHANTOM 8884 -> 8805, ENUM-GAP 100 -> 101, ORACLE-GAP
  71 -> 56); FULL PHANTOM 8884 -> 10114 (Beasts 1472 -> 2611: plans with `act:Contested Cliffs` whose activation the
  engine drops; Keep Mana: Myriad Landscape / Eye of Ugin activations) -- MTG_LINEPAYS_ACT_DROP_OK lets the trial say
  yes with an activation dropped, so FULL's rescues admit activation phantoms the walks refused. ENUM-GAP unchanged.

## Remaining, in order

1. When `$S/cen/DONE`: read `cmp-m4.txt` / `cmp-m1.txt` and `arm*/gate.tsv`; report the table (off / CONFIRM / FULL)
   by class and ENUM-GAP by gate; answer: does the trial close walk-caused gaps or phantoms, and does it add a class.
2. Tasks 5 (FULL CPU cuts) and 6 (step 2.1) only if the census shows real soundness gains. Flat perf profiles
   already exist (`$S/perf/*.top.txt`: diffuse, no single hot spot; EDF 29.7 -> 41.7 s, Beasts 34.5 -> 40.6 s CPU).
3. Recommend continue / park to the parent.

## USER rulings (verbatim, from the brief)

- "The mana system NEVER adds branches." "best way to pay turn with plan X is not something that should add branches." "the search informs the mana system."
- NC: "We need to make the tricky payment decision before we reveal the new cards." "Importantly we cannot look at our actual future first." "Even if we are looking at possible futures ahead to do so."
- "Most cases we want to be solved without any extra search."
- "we want to take the non-clairvoyant case seriously since initial 1v1 work is already underway on a branch."
- CPU: "Remember that we still need to be careful about the non-clairvoyant case... I do expect to pay some cost for this no matter what we do and 15% is not totally out of the realm of expectation."
- "My more than native just means that I was recognizing the lack of convergence under native previously. I'll let you decide what was causing it and work from there. So essentially I want any compromises on performance to be well-used to significantly speed up convergence."
- Adoption bar (USER 11-24): many decks gain at play settings, and every slower game must recover at `--depth 8 --budget-ms 0`. Clear clairvoyance is excepted; check it with MTG_NC_SEARCH=1. CPU is minimised, never justified by headroom.
- Cast order (12-28): reordering inside the mana system is a cast-order change and needs USER approval. Prototype freely, but never adopt one: "it must be approved by me as a change to the cast order, not randomly searched by the engine."
- Parent decisions: step 2.0 stays on the wip branch (does NOT land default-off on the shared branch); keep
  MTG_LINEPAYS_ACT_DROP_OK default ON under the trial (handoff 4).

Box: one big run at a time under `flock /workspaces/MagicDeckTester/build/scratch/line-payer/bigrun.lock`; small jobs
via `bash scripts/box_lane.sh --slots 2 --`; `free -g` first; ./build.sh only, MTG_PGO=0; no timeout, no pkill -f /
pgrep -f, no rm -rf with variables, never touch references/. 9p lag ~200 s before building. Hand off past ~250K.
