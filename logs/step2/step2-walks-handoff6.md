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

* Census (task 4) on v21, ONE pooled batch (arms off/CONFIRM/FULL as per-job `MTG_LINEPAYS_WALKS` flags; light 40 games,
  heavy 20, seed 7310001; MTG_MANA_ORACLE=2 MTG_GATE_ATTRIB=1). **Run 1** (`$S/cen/run.sh`, 18 threads, cap 28) finished 84
  of 153 jobs (every light deck + AA, Hinata, Five Colour, Landfall Elementals, Melira Pod, ...) and then ABORTED at 11:33
  UTC on the RSS cap (rc 137): all 18 workers were on Blood Sun games at once (~1.55 GB each). Its finished jobs are kept.
* **Run 2** (`$S/cen/run2.sh`, pid in `$S/cen/pid2`, launched 11:37 UTC, waiting on the bigrun lock): the 69 unfinished
  (deck, arm) jobs split into 5-game chunks (same games: chunk k = seed+5k, game_index 5k; names `<deck>~c<k>__m<a>`),
  ordered round-robin so concurrent games mix decks; 16 threads, MTG_RSS_CAP_GB=30, `memguard.sh` kills it if
  MemAvailable < 3 GB. ~1,380 heavy games: expect 3-5 h after the lock. Then `merge.py` (run 1's finished jobs + run 2,
  chunk names stripped) -> `$S/cen/all/`, `split.py` -> `all/arm{0,4,1}/` + `gate.tsv`, `cmp.py` -> `all/cmp-m4.txt`,
  `all/cmp-m1.txt`. Marker `$S/cen/DONE2`; status `$S/cen/status`. If it aborts again, rerun with fewer threads.
* Run-1 results (84 finished jobs, `$S/cen/cmp-m4.txt`, `cmp-m1.txt`; the arm0 CAPPED-DECISION excess there is Blood
  Sun's partial lines, which merge.py drops):

| class | off | CONFIRM | FULL |
|---|---|---|---|
| ENUM-GAP | 261 | 262 | 260 |
| PHANTOM | 9,788 | 9,710 | 11,035 |
| APPLY-DROP | 139 | 139 | 134 |
| APPLY-DROP-ORDER | 76 | 72 | 72 |
| ORACLE-GAP | 84 | 69 | 124 |
| UNMODELED | 742 | 727 | 699 |
| DOMINATED-LAND | 5,649 | 5,624 | 5,319 |

  Gate attribution (gate-attrib lines, all three arms): odo-bound ~1.17M, odo-selgate ~62K, ef-no-interact ~19.5K,
  odo-selexact ~17.5K, ef-aura-scalar ~8.8K, ef-walk-fail 5,330 / 5,491 / 5,214 (off / CONFIRM / FULL); essentially
  unchanged by either mode. FULL's PHANTOM rise is new admissions, not a re-labelling: Beasts 1,472 -> 2,611 (plans with
  `act:Contested Cliffs`, the engine drops the activation), Keep Mana 14 -> 105 (Myriad Landscape / Eye of Ugin
  activations): MTG_LINEPAYS_ACT_DROP_OK lets the trial say yes with an activation dropped, so FULL's rescues admit
  activation phantoms the walks refused. ORACLE-GAP rise under FULL is Creature Giving (Forbidden Orchard bank-tap
  plans, 25 -> 65). CONFIRM: phantoms -1%, everything else flat.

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
