# Gods: back under the suite cost bar (started 2027-01-02)

**Goal (USER 2027-01-02):** *"For Gods it turns out that the deck no longer makes the bar for usage in the test suite. Another agent is
removing it temporarily. I would like you to pick up the work to get it back in."* The other agent measured Gods at **1.18x Hinata**; the bar
is **0.65x** (`suite_gate.py --cost`, wall, same run, shipped settings d6 b20 against Hinata d5 b30). *"Which means we'll need any of the
changes you are putting through and potentially even more to get it under the bar."* Search and per-node work only: no change to
keep policy or to the play settings.

- Branch `gods-cost-20270102` (worktree `.claude/worktrees/gods-cost`) = the 25 `gods-pbs-20261231` commits replayed on
  `533d16c726`. It tracks the shared branch, so push it ONLY as `git push origin HEAD:gods-cost-20270102`.
- The removal from the suite was not on origin when this started (only Cantrips, on `wip/suite-shrink-20270102-claude`). This branch does not
  touch `test/regression_cases.sh`; putting the rows back is the last step.
- **What the budget stop is worth:** 0.603x units, 0.565x CPU on Gods (550 pairs, older source). 1.18 x 0.565 = 0.67, so alone it is
  about at the bar, not clearly under it. It is quality-neutral only with the dredge leak open (-0.0036); with the leak closed +0.0893 (SE 0.0286)
  under rule 4. Under the USER's rule (15) that is not measured yet.
- RUNNING: `build/scratch/claude/gods-cost/probe.sh` (build, then `p1`/`p2`): 40 Gods play games (seeds 2002+i, d6 b20) for `base` (stop off),
  `pbs`, `rule` (rule 15, keep 3, leak closed, stop off), `rulepbs`, with 24 Hinata games (d5 b30) in the same run. `cmp.py` prints wall, units
  and CPU ratios. The cost is a tail, so 40 games give a direction, not the verdict.
- PAUSED with SIGSTOP (resume with `pkill -CONT -f 'binX --batch.*/b4.json'`): four of the dredge-rule comparison runs (`chainX.sh`).
- NEXT: (1) read the probe; (2) profile the slowest games and find wasted branches; (3) settle the dredge rule and the budget stop together,
  quality and cost; (4) the formal gate on an empty box; (5) put the rows back under the push lease.

## Findings so far (2027-01-02)

- **The cost is a tail, not the typical game.** 550 play-setting games (`hG.out`, Dec 28 source): median about 2 CPU-s; mean 13.7 (stop off) and 7.7
  (stop on). With the stop on, the top 1% of games are 35% of the CPU and the top 10% are 65%.
- **Part of the rise was a cache policy, already reverted on the shared branch.** With `MTG_BP_CACHE_KEEP_CURRENT` on (Dec 31 source, the base of
  `gods-pbs`), the same games with the same digest and units cost up to 15x more CPU (z0238: 136 -> 2,085 s; the 450 identical stop-off games: 5,366 ->
  20,403 s, of which about 1.4x is machine load). z0281 alone on one thread: 65 / 55 s with it on, 15-17 s with it off, old binary about 12 s. The
  current code reads the flag default OFF. Any Gods cost measured with it on overstates today's.
- **Uncounted work is the next target.** With the stop on, CPU beyond 200 s per million units is 1,604 of 4,255 s (38%), nearly all in z0130,
  z0022, z0051, z0505, z0474 and z0356 (1,100 to 2,500 s per million units against about 157 for ordinary games). The budget cannot stop work it does not count.
- Tools in `build/scratch/claude/gods-cost/`: `one.sh` (time one game), `prof.sh` (perf one game), `cmp.py` (probe ratios). Seeds are 120000 + n.
- **CAUSE of the uncounted work (perf, z0505 and z0051, cache policy off):** `BpEnumEntryFor` -> `BpDeriveContinuationList` ->
  `AppendSubdecisionAxes` -> `ApplyPlanDirect` -> nested `BpEnumEntryFor`. In z0051, 6,462 of the 6,835 samples that reach a list build (95%) come from ONE
  call site in the axis builder; by reading the code it is the dredge singleton RECORD pass (one full apply of every plan in every list, to write the rule's
  single answer per draw into `dredge_pins`). None of it is billed. (Most samples have truncated stacks, so the share of total CPU is not known from this.)
- **Fix under test, `MTG_DREDGE_SKIP_RECORD` (default ON, acts only with `MTG_DREDGE_UNPINNED_POLICY=1`):** with the leak closed an unpinned draw asks
  the same rule at the same state, so the recording repeats it. Differences to check: a recorded plan also gets `bp_wave0 = false` (its breakpoint
  variants are fanned again from rank 0), and pins are part of a plan's identity, so play and units may move slightly: a play change, needs its A/B.
  Coded in the `gods-pbs` worktree (`gods-cost/skip.log`, `binSkip`), timed on z0281, z0505, z0051 against the recording pass. Then port to this branch.
- **RETRACTED (05:08 UTC): the recording pass is NOT the cost.** Same binary, leak closed, cache policy off, one thread each: skip / record = 12.1 / 13.1 s
  (z0281) and 74.8 / 75.2 s (z0505). The one hot call site in the axis builder is real, but it was named by reading, not by line; it is another axis.
  `MTG_DREDGE_SKIP_RECORD` is not ported. NEXT: `gods-cost/site.sh` profiles the symbol build (`bin0`) and prints the source line.
- Side note: under rule 4 with the leak closed, z0281 and z0505 go from turn 6 to unwon.
- **CAUSE, by source line (symbol build, 05:10 UTC):** the LIFE FROM THE LOAM target fan in `AppendSubdecisionAxes`. 1,363 of 1,462 list-building samples in
  z0505 (93%) and 40 of 66 in z0281 come from its replay. It replayed every plan in the list, also those with no unanswered Loam, and each replay ran
  on past the cast to the end of the main, deriving continuation lists under its own cache key. None of it is billed.
- **Fix, `MTG_LOAM_PROBE_LEAN` (default ON, =0 restores):** keep a plan with no unanswered Loam without a replay; end a replay once the menu is read
  (`NativeMainCompleted`, the existing early end). Same list out by construction; play can move only because a priced ceiling trips later. Building
  (`lean.log`); `lean.sh` times z0281, z0505, z0051, z0123 on and off.
- **First current ratios (`probe.sh`, seeds 2002+i, NOT final: 12 of 24 Hinata games in, and the rule arms still running), CPU against Hinata:** today's
  Gods **1.18x** (40 games, the same as the other agent's figure); with the budget stop **0.52x** (40 games); rule 15 with the leak closed 2.03x
  (29 games) and with the stop 1.35x (27 games). Without the Loam fix, then, the USER's dredge rule roughly doubles the cost.
- **`probe.sh` DONE (05:21 UTC; replaces the interim ratios above, which had only 12 Hinata games).** 40 Gods games per arm, 24 Hinata, CPU ratio
  (90% bootstrap range): today **1.62x** (0.94-2.76); budget stop **0.72x** (0.46-1.14); rule 15 with the leak closed 2.75x (1.44-4.82); the same with
  the stop 2.08x (0.97-3.87). Mean turn 5.775 / 5.725 / 5.350 / 5.450. Hinata is heavy-tailed too (1 to 64 s), so 24 games are far too few.
- NEXT probe: `mk2.py` -> `q1.json` / `q2.json`: 120 Gods games per arm (stop on; and stop + rule 15) and 120 Hinata, fresh seeds 710000+i, on the
  binary with the Loam fix.
- **The Loam fix works (05:39 UTC; same binary, on / off, budget stop on, rule 4, one thread each, CPU s):** z0051 29.4 / 122.2, z0505 29.4 / 75.0, z0123
  40.2 / 56.7, z0281 9.0 / 11.7. Same win turn in all four. Units move by about 2% where both were logged (z0123), as expected from a later priced ceiling.
- RUNNING: `probe2.sh` (`q1`, `q2`, `boot.py`) on `binLean`, 6 threads. The `chainX` runs are paused again (`kill -CONT 1869041 1869042 1869045`; 1869043 and
  1869044 have been paused since 04:26).
- **`probe2.sh` (05:50 UTC, `binLean`): budget stop + Loam fix, no dredge change: 0.33x Hinata CPU (90% 0.21-0.52)**, 120 Gods games and 60 Hinata, fresh seeds
  710000+i; 0.39x units. Under the 0.65x bar on this sample; the formal gate (wall, standard rows) is still to run.
- The USER-rule half died at 48 of 120 games: RSS 10.7 GB against the 10 GB cap, with game 43 in flight for 41 s (plan pools only 0.46 GB, so the memory is
  elsewhere). Interim 0.64x (0.28-1.21), unfit to use: the worst game is missing. Slowest: games 4 (177 s, 1.11M units) and 11 (102 s, 0.88M).
  `probe3.sh` (`q3`) plays the rest without 43; `prule.sh` profiles 43, 4 and 11.

## Memory under rule 15 with the leak closed (2027-01-02, 06:30 UTC)

- The rule-15 half of probe 2 was killed by the 10 GB cap twice (games 43, then 53/55/62 in flight). Its partial
  ratios are unusable: the worst games are missing.
- Game 43 alone peaks at 8.6 GB. It is not a build-up: RSS jumps to ~7.5 GB and drops to ~0.4 GB again and again.
  Shrinking the continuation cache or the malloc arenas changes nothing. Page-fault stacks put ~all of it on the
  Loam target fan in `AppendSubdecisionAxes` (the plan copy per offered land set), called from the decision root.
- Cause: `GodsProvider::LoamTargetSearchCandidates` merges same-name land copies EXCEPT when the full search root
  has a Magus of the Bazaar. Then every physical copy counts: 16 lands in the graveyard = up to 696 sets per plan.
- Under test: `MTG_GODS_LOAM_SAME_NAME_MAGUS` (default ON) merges there too. Copies in a graveyard are identical, so
  every distinct return stays offered. Scratch: `build/scratch/claude/gods-cost/{mem,memB}.sh`, binary `binFold`.

## Loam probe fix: quality check (2027-01-02, 06:32 UTC)

400 fresh games (seeds 720000+i), budget stop on both arms, `MTG_LOAM_PROBE_LEAN` 1 vs 0: win turn identical in all
400, play identical in 397, CPU 7.6 -> 6.0 s/game, units 1.002x. Clean.

## Full probe with the land merge (2027-01-02, 08:50 UTC): the whole package is under the bar

`q4.out`: 120 Gods (710000+i) + 60 Hinata, one batch, 3 threads, `binFold`, no game missing, no cap hit.
Rule 15 + leak closed + guard 3 + budget stop + Loam fix + land merge = **0.33x Hinata CPU (90% 0.20-0.57)**, wall 0.33x,
units 0.43x, turn 5.417, worst games 121 / 65 / 49 s. Not the formal gate, which is still to run.

- Land merge per game: 43 8.6 -> 0.33 GB and 264 -> 62 s; 11 148 -> 70 s; 4 155 -> 30 s. Win turns 43 T7 -> T8, 4 T7 -> T6.
- Merge vs none under rule 15: 0.0000 (SE 0.0238, n=60; 1 slower, 1 faster; heaviest games underrepresented).
- Rule 15 vs rule 4, both with the stop, normal play: -0.0833 (SE 0.0562, n=120; 6 slower, 16 faster).
- Merge under rule 4: 400 games running (`foldq.sh`, `l4-fold.out`, `foldcmp.py`).
- Trap: `./build.sh profile -- -j3` drops the default targets and builds every unit test. Pass `--target mtg` too.

## FORMAL COST GATE: PASS, 0.397x Hinata wall (2027-01-02, 09:33 UTC)

Rebased onto origin `e4143cbedb` (branch `gods-return-20270102`), Release. Rule 15 + leak closed + guard 3 + budget stop +
Loam fix + land merge, set through the environment (not yet the Gods defaults). `suite_gate.py --cost decks/Gods --probe`, default
wall mode, one batch, fresh seeds 730000+i: 200 Gods 7.14 s/game, 80 Hinata 17.97 s/game = **0.397x wall, 0.397x CPU,
0.386x units** (bar 0.65x; 90% bootstrap 0.21-0.75). Turn 5.300. Worst games: 118 241 s, 40 141 s. wall/CPU 1.00.

## Land merge: quality settled, neutral (2027-01-02, 09:53 UTC)

- Shipping settings, the 200 gate games: merged minus unmerged **-0.0150 (SE 0.0150; 1 slower, 5 faster)**, same play in 184,
  CPU 13.4 -> 7.1 s/game. Without the merge Gods would be ~0.75x Hinata, over the bar.
- Old rule 4, leak open, 400 games: +0.0250 (SE 0.0158; 7 slower, 4 faster), 0.804x units. Two of the 7 recover at 200 ms (13, 201).
  With the stop off and 200 ms, the other five end merged/unmerged 7/7, 7/7, 8/8, 5/6, 7/7: the merge loses no line; the
  early unmerged wins came from how the budget was spent. NOTE: those T5 lines are then not found at 200 ms by either arm.
- Scratch: `nomerge.out`, `nmcmp.py`, `why0/1.out`, `recm.out`.

## Defaults on the branch (USER-APPROVED 2027-01-02)

USER: "Did I not already approve any of those?" (budget stop, their dredge rule and the leak fix: yes), then "3 is probably fine and
I'm not set on having the purphoros rule if it doesn't benefit us." So: library reserve 3, Purphoros rule stays OFF (no
change in any game with reserve 3). Rule 16 (+0.0189, SE 0.0147, n=264) and 17, drawing normally without green (-0.0117, SE 0.0210,
n=257), vs rule 15: no gain, not adopted.


Budget stop (already the Gods opt-in), `MTG_GODS_DREDGE_RULE` 4 -> 15, `MTG_GODS_DECK_GUARD` 0 -> 3,
`MTG_DREDGE_UNPINNED_POLICY` OFF -> ON (only Gods plays dredge cards). To restore the suite rows: take the Gods lines of
`test/regression_cases.sh` from `533d16c726` (removed by `b89fc0fb00`), smoke rows of 20+ games cut by 10%.

## Two-headed: 0.76x Hinata, over the bar -- landing HELD (2027-01-02, 10:17 UTC)

Shipping defaults, `binDef`, the handoff's 2HG seeds (276500000+i): 150 Gods 8.8 s/game, 80 Hinata 11.6 s = 0.76x CPU and wall
(90% 0.54-1.04), 0.53x units. Was 1.44x before this work. Worst: 107 142 s, 149 107 s, 66 60 s. Gods pays 273 us/unit, Hinata
190. The formal gate (1v1) passes; the 2HG rows are in the suite, so this is worked on first. `p2h.sh <gi>` profiles one game.
The defaults match the gate run in 200/200 games; all 52 Gods unit tests pass.

## Two-headed: 0.55x Hinata after three savings (2027-01-02, 10:54 UTC)

Same 150 Gods + 80 Hinata 2HG games, `binE`: **0.55x CPU and wall (90% 0.38-0.75)**, was 0.76x. Win turn identical in all 150.
- `MTG_DREDGE_SKIP_RECORD` (default ON): no recording pass where every draw follows the one-answer dredge rule live. 8.62 -> 6.19
  s/game, play identical in 148/150. The earlier "no gain" reading was on a game where the Loam menu hid everything else.
- `GraveyardCastSpellCost` keeps a per-thread flashback twin instead of copying the definition; the Loam menu is built merged.
  Play and units identical in 150/150, 8.80 -> 8.62 s/game. Hinata: 80/80 identical.
- Full stacks need `perf record --call-graph dwarf,65528` (`dw.sh`); `-g` loses ~70% of this engine's callers.

## Final formal gate: 0.283x Hinata wall (2027-01-02, 11:09 UTC), waiting in the push queue

Final code (`6d5b73f759`), the same 200 + 80 games: Gods 5.31 s/game, Hinata 18.73 s = **0.283x wall and CPU**, 0.386x units.
Win turns identical to the previous gate build in 200/200 (play in 198), Hinata 80/80. Unit tests: 97 cases, 1,847 checks pass.
At our turn: rebase, rebuild, smoke + regression with a small cost re-check, `--accept`, `check_gt_logs.py`, land.
