# EE fix: handoff 3 (2026-12-26 ~07:40 UTC; second agent, stopped at ~295K context)

Worktree `.claude/worktrees/ee-fix`, branch `wip/ee-fix` (pushed), tip **be476ce97**. Base af0d607cb.
Previous handoff: `ee-fix-handoff.md` (F1/F2/F3/F4b/F9 details; its last section summarises this agent's work).
Read big files by line range only.

## Commits (all pushed to wip/ee-fix)
| hash | what | built? |
|---|---|---|
| b43add6f7 | F1/F2/F3/F4b/F9 | yes (eefix1/2) |
| 5ef3d84aa | test_ee_fix `duel::` fix | yes, eefix2: mtg-test 5848 cases, 1 fail = known base test_ctl_w1_9.cpp:942 |
| 1c3adae89 | `MTG_DUEL_LA_TRACE` diagnostic (print-only, default off; `MTG_DUEL_LA_TRACE_K=<k>`, `MTG_DUEL_LA_TRACE_CAND=<substr>`) | yes (eefix3) |
| 392e236d7 | F3 lever `MTG_KNOWN_TOP_DRAW_PUBLIC` (default ON; =0 = pre-F3 model; process env only, NOT a heurarm slot) | yes (eefix4) |
| be476ce97 | **F4 fix** (below) + tests | **building now: burst eefix5 (with tests)** |

## F4 (D3): cause and fix
- **Both hypotheses REFUTED.** Not Apex Altisaur, and not a horizon effect: rollouts run to T15, and the Opalescence line dies on T7.
- **Cause.** Trace: `build/scratch/ee-fix/rep/s09lb_err_T6.txt`. It was run on the tip+trace binary with
  `MTG_KNOWN_TOP_DRAW_PUBLIC=0 MTG_EE_LETHAL_WAVE_FIRST=0`, which reproduces the base T6 table exactly.
  - In every Opalescence line of sample k=1, our T6 attack (the animated Wave 4/4 + Enchantress's Presence) is blocked.
  - The lookahead's FIXED attacker answer (`Combat.cpp AttackerAnswerModel` -> `ctrlblock::AttackerBlockAnswer`, added for the USER's 12-24 Wave-attack rule) knows nothing of the loop. It spends the Wave's last 2 counters exiling Worldspine Wurm and an Archdruid.
  - The Wave enters the opponent's turn at fc=0, so the always-sweep has `cycles=0`. The Wave fades at our T7 upkeep, everything linked to it returns, and we die on T7.
  - The Grove line has no animated Wave, so nothing attacks and nothing is spent. That is why the Grove line won more samples.
- **Fix: heurarm `EE_ANSWER_LOOP` / `MTG_EE_ANSWER_LOOP`, default ON.** Described in Blocking.h under "THE LOOP AS THE ATTACKER'S ANSWER".
  1. Real game: `opresp::ActiveBlockExiles` offers the Wave + Opalescence loop (`PerformWaveOpalSweep`) as an after-blockers option, first, while the loop is legal. This only adds an option; pass stays offered by the driver.
  2. Lookahead model: when the single exiles would leave a legal loop illegal, the loop is the answer instead.
  3. Neither applies when the loop would blink an UNBLOCKED attacker. The blinked Wave keeps its card number, and the driver re-finds attackers by number, so it would deal damage illegally.
  - Helpers: `ctrlblock::AnswerLoopOn`, `OwnWaveLoopLegal`, `LoopWouldBlinkUnblockedAttacker` (Blocking.cpp).
  - Not done: `RuleKills` (attack hold-back) does not count the loop as a save. That is conservative.
- **Default ON is a USER question.** It was taken as a model correction plus a menu addition. Arm E measures it.

## What eefix5 must show
- Marker: `build/scratch/duel/stage3_stack/burst_eefix5.DONE`. It must read `build=0 test=1`, with the only failure being test_ctl_w1_9.cpp:942.
  - Outputs: `burst_eefix5.{log,build.out,test.out}`.
  - New tests: `test/unit/test_duel_wave_attack.cpp`, three cases named "EE fix F4: ...".
  - Fragile points: the `fc == 5` checks after the loop (the second cycle exiles the Hoof, then the blink refreshes the Wave), and the menu size 2 vs 1.
  - If test_duel_wave_attack's older cases change, note that `WaveBoard` does not set `deck_has_wave_opal_sweep`, so they should be unaffected.
- Then freeze the binary: `cp <wt>/build/Release/mtg build/scratch/ee-fix/tip_bin/mtg`, and write `be476ce97` (or the fix commit) to `tip_bin/TIP.txt`.
- Replays on the frozen F4 binary, through the lane:
  ```
  bash scripts/box_lane.sh --slots 2 --cap-gb 8 -- bash build/scratch/ee-fix/rep/run2.sh build/scratch/ee-fix/tip_bin/mtg build/scratch/ee-fix/rep/dec5.json build/scratch/ee-fix/rep/tipF4
  ```
  Also run the D3 position on the F4 binary with the base-position env:
  ```
  bash scripts/box_lane.sh --slots 1 --cap-gb 7 -- bash build/scratch/ee-fix/rep/run.sh build/scratch/ee-fix/tip_bin/mtg build/scratch/ee-fix/rep/s09.json build/scratch/ee-fix/rep/s09F4 MTG_KNOWN_TOP_DRAW_PUBLIC=0 MTG_EE_LETHAL_WAVE_FIRST=0
  ```
  - Expected: at seed=9500010 T6, the Opalescence candidate wins more samples than before (it was `nw nw nw 8 8 nw nw 8`).
  - Stompy__EE__09 takes about 1 h of wall time.
  - Outcome lines: `grep '^\[duel\] job' <out>/err.txt`.

## Replay results so far (base_bin af0d607cb vs tip_bin 5ef3d84aa; F4 not yet included)
| game | base | tip | defect line |
|---|---|---|---|
| Stompy__EE__00 | Stompy r4 | Stompy r5 | Changed. With F3 the Craterhoof stays public, every sample sees no win, and EE casts the Wave at r4. Terastodon then kills the Wave and Craterhoof kills at r5. This is the census "grey" line. |
| Stompy__EE__09 | Stompy r8 | Stompy r7 | Diverges at Stompy's r4 because of F3 (EE's Grove tutor is public), so the D3 position never arises. EE casts the Wave at T4. |
| Merfolk__EE__01 | Merfolk r4 | Merfolk r4, byte-identical | Unchanged. Needs D2 (F2, OFF) and D7. |
| Merfolk__EE__05 | Merfolk r4 | Merfolk r4, byte-identical | Not exercised. The current base diverges from the census binary, the r4 bounce hits Enchantress's Presence, and no Wave is on board. F1 never fires. |
| EE__Merfolk__07 | Merfolk r4 | Merfolk r4, byte-identical | F4b never fires. The T3 upkeep Grove tutor took Utopia Sprawl, the Wave is never in hand, and on-board power stays below EE's life. |

## A/B (prepared, NOT run). Directory `build/scratch/ee-fix/ab/`
- `manifest_A.json`: 120 jobs, base binary.
- `manifest_T.json`: 480 jobs on the tip binary.
- Both are generated by `mk_manifest.py`, and the dry check passed.
- Deals: EE seeds 962pdd, opponent seeds 963pdd, game_index 74pdd. Opponents are Stompy, Merfolk and MBurn; both seats; 20 deals each.

| arm | manifest | binary | levers |
|---|---|---|---|
| A | manifest_A.json | base af0d607cb | all at their defaults |
| B | manifest_T.json | tip | all defaults: F1, F3, F4b, F4 ON; F2 OFF |
| C | manifest_T.json | tip | B + F2 (`MTG_DUEL_WAVE_RESERVE_AHEAD: true`) |
| D | manifest_T.json | tip | B with F4b OFF (`MTG_EE_LETHAL_WAVE_FIRST: false`) |
| E | manifest_T.json | tip | B with F4 OFF (`MTG_EE_ANSWER_LOOP: false`) |

- Before running:
  ```
  cp build/scratch/ee-fix/base_bin/mtg ab/bin_base/mtg
  cp <wt>/build/Release/mtg ab/bin_tip/mtg            # the eefix5 build
  cp <wt>/src/cards/data/cards.json ab/cards.json
  echo be476ce97 > ab/TIP.txt
  ```
  Then re-run the dry check: every flag name must be present in HeuristicArm.h, which the eefix5 tree satisfies.
- `run_ab.sh` runs the two binaries concurrently under both box locks. Run it with `nohup setsid bash run_ab.sh`; the marker is `ab/AB.DONE`.
- Summarise with `python3 ab/summarise.py`. It prints EE wins per arm x pairing x seat, and paired flips for A->B, A->C, A->D, A->E, B->C, D->B and E->B.
- **Sequential instead of concurrent: yes, fine.** The two batches have no data dependency, and duel budgets are units, so results are identical either way.
  - Per bigq job: `env -C <wt> MTG_RSS_CAP_GB=<cap> <dir>/mtg.kab --batch ab/manifest_A.json --resume --threads $(nproc) --cards-json ab/cards.json --game-log-dir ab/A/logs --game-trace-dir ab/A/trace`
  - Do the same with `manifest_T.json` and `ab/T/...`.
  - **The binaries differ.** Use two copies, both named `mtg.kab`, in separate directories: `ab/bin_base/mtg.kab` and `ab/bin_tip/mtg.kab`.
  - `summarise.py` reads only `ab/{A,T}/trace/*_duel.json`, so the order does not matter.
  - The only cost of sequential is the first batch's tail, which a preemptible queue can backfill.
  - Note that `burst_build_v2.sh` SIGTERMs any `mtg.kab`, so `--resume` must be honoured.

## Remaining, in order
1. Check eefix5: tests, then fix and rebuild if anything fails. Freeze `tip_bin`.
2. Run the F4 replays above (dec5 tipF4 and s09F4). Report outcomes vs base and whether the D3 line changed (the T6 candidate table).
3. Copy the A/B binaries and cards, re-run the dry check, and hand the A/B to the parent's bigq.
4. Report the A/B per arm. Root-cause any game a default-ON lever (F4b, F4, F3, F1) makes worse, separating clairvoyant losses from non-clairvoyant ones.
5. Optional, unscheduled:
   - widen F4b's trigger to forecast-lethal or publicly known lethal (EE__Merfolk__07 shows the on-board test is too narrow);
   - make `RuleKills` loop-aware;
   - the upkeep Grove tutor target choice in EE__Merfolk__07 T3.

## Open USER questions (defaults taken; repeat them to the USER)
- F2 cannot be an ORDER (see handoff 1). It is a scoring refund, ships OFF, and arm C measures it. Adopting it is the USER's call.
- F4b is a plan-trial ORDER, not the USER's intra-turn cast order. It ships ON, and arm D measures it.
- F4 (`MTG_EE_ANSWER_LOOP`) is a model correction plus a menu addition. It ships ON, and arm E measures it.
- F3 is an information-model correctness fix. It ships ON; `=0` exists only as a diagnostic and control lever.

## USER rulings (verbatim, binding)
- "Only heuristics in the provider are allowed to interfere with the search and there just to prune options."
- "everything should be findable at unlimited or large budgets. Adding more budget should fill in more of these lines proportionally."
- "Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling." (A lossy prune ships default OFF via EnvOn; a pure order or sound fold may default ON.)
- "This needs to stop reappearing. I say every time that it must always be able to do nothing to end the phase."
- EE: "With the combo active we should be attacking with at least Parallax Wave every turn." "(there is no disadvantage to attacking with Parallax Wave unless there is an untargetable creature that can attack or block or some other way we get punished. Most opponents don't have anything like that)"
- "If the prune is lossy on a non-clairvoyant scale then we would need to figure out why that is the case and address it, either by fixing a bug or fixing the prune itself."
- Clairvoyant wins are not regressions.
- Windows CI: "we should NEVER wait on it."
- Executor and rollout stay in lockstep; caps are budget prices, never gates.
- Parent defaults already accepted: F2 ships OFF (`MTG_DUEL_WAVE_RESERVE_AHEAD`); F4b (`MTG_EE_LETHAL_WAVE_FIRST`) ships ON as a plan-trial order.
- Box rules: build only via `./build.sh` / `burst_build_v2.sh` (MTG_PGO=0). Also never: raw cmake, `timeout`, `pgrep -f` / `pkill -f`, `cd X && ...`, `rm` on variable paths, or editing a running shell script in place. Run git with `-c gc.auto=0 -c maintenance.auto=false`. Push only wip/ee-fix.

## Running jobs
- Burst `eefix5` (build + mtg-test of be476ce97): marker `build/scratch/duel/stage3_stack/burst_eefix5.DONE`. The parent watches it.
- Nothing else of mine is running. The traced replays were stopped after use; `s09lb_err_T6.txt` is the kept copy.
