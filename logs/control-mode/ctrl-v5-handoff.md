# ctrl-v5 integration: checkpoint / handoff (2026-12-05)

Worktree `.claude/worktrees/control-mode`, branch `feature/control-mode`. Scratch: `build/scratch/ctrl-v5/`.

## USER rulings in force (verbatim, from the brief of 2026-12-04)
* "you don't need to wait for the push queue if you are using your own branch" / "we shouldn't be using the shared
  branch for this work" / "You have full access to your branch for control." -> push `feature/control-mode` and
  `wip/*` directly; never `phase-1-2-deck-analyzer`, never push_queue.py; linear history only.
* Defaults (`logs/control-mode/defaults-2026-12-04.md`): "Please try your best to come up with good defaults. I'm not
  so set on any particular idea at this time. I'm treating this more as a prototype with the goal being to model the
  advantage in real play. ..." -- Q2/Q3 (threat = the rule's actual declaration), Q5 (model art/ench removal of EE's
  enchantments), Q6 (3 swings).
* Compute: small lane only (`scripts/box_lane.sh --slots 2`), never `build/scratch/control-mode/BOX.lock`.

## Done
1. Integration (pushed `feature/control-mode` f3c55aa62..ab878b71f): wip/ctrl-perf (7, fast-forward, 524f0b7d9..
   6f9bf66e2), pb-lazy-mat parts 1+2 (a949e2188 + 8714f7d37 = 491fcf32f + d85bd76a5; src diff identical to the validated
   wip/pb-lazy-mat-ctrl 5ef55ca27; logs handoff conflict dropped), wip/ctrl-keyword-audit (11) + 83231f9f2 + 8fcdffc80.
2. Gates on the integrated binary (frozen copy `build/scratch/ctrl-v5/bin/integ/`):
   * units 4436 / 4436 (`unit_integ2.log`; NOTE the first run "failed" 30 card-data cases because the binary resolved
     `src/cards/data/cards.json` EXE-RELATIVE to the PRIMARY checkout -- see "Tooling hazard" below);
   * goldfish sample (ctrl-perf goldfish_k3, 195 jobs) vs the v4 frozen binary (= f3c55aa62 src 1097c7d98be3):
     195 / 195 identical;
   * EE sample (ctrl-perf sample_k3, 195 arm (a) jobs): 19 / 195 differ from v4, and 195 / 195 are identical to the
     keyword-audit binary (census `mtg.new`, e96d6708d src = the gang + rampage + audit commits): every difference is
     the gang / keyword commits; Stage B cut and the pb-lazy fix are identities. CPU 1283 -> 867 s (0.68x).
3. v5 code (committed, pushed to `wip/ctrl-v5`; NOT yet on feature/control-mode until its gates pass):
   * 0ac9bc53a Q3 + delete MTG_CTRL_GANG_LOSSLESS + Q6 (swings 3), unit cases "ctrl_block v5 Q3/Q6", doc 5.6.1.
   * Q5 by a subagent (wip/ctrl-v5-q5, cherry-picked 85ac87a65..ac4122b98): EE permanents in the replay (`perm`,
     `id=`/`src=`), removal targets them, harness doc section 13; its handoff `logs/control-mode/ctrl-v5-q5-handoff.md`.

## v5 gates and measurement (DONE 2026-12-05; pushed to feature/control-mode)
* v5 units 4448 / 4448 (`unit_v5.log`, frozen root `build/scratch/ctrl-v5/v5root/`); goldfish sample 195 / 195
  identical to v4.
* Census cells (11 decks, 1,875 cells): v5 vs integrated: 7 Minotaur cells move, kill round unchanged, E 0 on every
  deck; swings=2 arm moves the same 7 (Q6 moved none). Elves recheck: +0.119 (0.044) chain / +0.095 (0.042) prefix vs v4,
  unchanged by Q3 (0 Elves cells move). EE sample: 7 / 195 differ from the integrated binary. `ev5.txt`, `ev5.log`.
* Q5 (subagent): 210 full-schedule cells, 7 decks: mean kill round 8.410 -> 8.352 (-0.057); elementals -0.333, beasts
  -0.067; EE permanents removed in 38 cells. Cost: +59% prefix levels (cells), Beasts cpu 2.2x (Migloz targets).

## Remaining
Nothing owed on v5. Open USER questions are in the final report (trade exclusion in the Q3 threat test; Q5 cost
and value order; the exe-relative data-path hazard below).

## Tooling hazard (report to the USER)
`ResolveHeuristicDefaultsPath` resolves data paths relative to `/proc/self/exe`; a worktree build lives on the build
volume (`<primary>/build/wt/<name>/Release/`), so walking up reaches the PRIMARY checkout's `src/` first. A worktree's
`mtg-test` therefore loads the primary checkout's `cards.json` (and `mtg` its heuristic_defaults.env) -- unit results
in a worktree are against the wrong card data whenever the two differ. Worked around here with a frozen root that
carries its own `src/` data. `MTG_HEURISTIC_DEFAULTS_FILE` (exported by ctrl-perf's batch_run.sh) is read nowhere.
