# Grozoth G18 handoff (2026-12-27, ~23:59 UTC)

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/grozoth`, branch `grozoth-analysis` (LOCAL: never push, never
merge; the parent lands through the push queue). Ledger `docs/design/analysis-Grozoth.md` section **G18** (partial:
task 1 done, tasks 2/3 repro results in, measurements owed). Scratch `S=/workspaces/MagicDeckTester2/build/scratch/claude/grozoth/g18/`.
Handing off early (~225K) because what remains starts with a ~6 h batch wait; idling through it here would cost more
than a fresh agent reading this file.

## Done (commits, on top of G17's 2939f01f3)
- `0b6aad051` **TASK 1 FIX: the units-history carrier.** `_pab1` aspiration state (`s_pab_seed/win/turn`, function-static
  thread_locals in FullSearchLine's `_pab` block) survived the game and matched on game_seed; the suite's 1-head / 2HG /
  d3 / d5 rows share seeds, so a pooled worker's previous same-seed game (another job) bounded the next game's T1 pass 1.
  Now `p18ab::` namespace state, cleared in `ClearPerGameCaches` (also after bottoming trials) and swapped by the
  observer isolation. Repro `S/h/` (scenario manifests S*/T*/U*, `run.sh <out> <scen...>`): Beasts 2HG gi1 14,253 alone,
  27,168 after Beasts 1-head gi1 (same seed 1002) on `mtg.off`; 14,253 in every scenario on `mtg.f1`. Ledger written.
- `b808a00f6` **TASK 2: `MTG_TRUNC_PASS_KEEP`** (default ON; HeuristicArm `TRUNC_PASS_KEEP`): a ladder pass that met a budget
  cut (`g_fs_trunc_events` or `budgetbind::t_binds` moved during it) and reads a strictly later win than the last
  completed pass's win, or (both no-win) a strictly worse grade (`GradeBetter`), keeps that pass's line. TRACE line under
  `MTG_TRACE=search`: "CUT pass ... -> keep its line". **Same commit: TASK 3 `MTG_BP_BOUNCED_STRICT`** (default ON, inert
  while `MTG_BP_BOUNCED_LAND` is off; EngineFlags.h `BpBouncedStrictOn`; lambda `bounced_standdown` in ApplyPlanDirect
  before the site-10 census block): stand down only if `BouncedLandsOnlyGain && !AnyHandCastableNow(state) &&
  !PostEntryActivationPending(state, pre_plan_keys)`.
- `b428622ad` ledger: task 2 repro table, Creatureless Burn root dump, task 3 amendment as built.
- Binaries: `S/mtg.off` (= G17 HEAD src), `S/mtg.f1` (fix 1 only), `S/mtg.b3` (= HEAD src b808a00f6; the measurement
  binary). `S/mtg.b2` is an intermediate (TPK without the grade clause) -- ignore.

## Task 2 repro results (S/t2, mtg.b3, 1 thread, NOWIN on, TPK 1 vs 0)
- Keep Mana s8008002 gi1: TPK=1 **T8** (10,191 units) vs no win (57,716). Fires at T1 (d6 cut no-win vs d5 win 8).
- Keep Mana 2HG gi1: TPK=1 **T8**, digest 0689d28d796893ff = the NOWIN=0 arm's (10,196 vs 57,820 units). Fires at T1 on
  the GRADE (d5 suspend child 5M, cut d6 24M for every child).
- Creatureless Burn gi31: identical both arms (no win, 16,144). T1/T2 searched only d2 (start gate), no cut pass; every
  child grades 1,000,000 and the tie goes to plan.value (Boltwave). Old arm won only via the fallback's FRESH budget;
  budget-bound (G15: T7 at d8 b0). TPK correctly does not touch it. This one stays a USER item (see below).

## RUNNING (owned by G18; hand to the successor)
1. **`S/big` -- the pooled measurement batch.** engine PID **1677337** (`kill -0 1677337`), DONE marker `S/big/DONE`
   ("rc=N"; written by `S/big/run.sh`). Launched 23:56 UTC, 2 threads, `mtg.b3`, ~6 h expected (6,057 games).
   Log `S/big/big.log` (per-job lines), per-game files `S/big/logs/<job>__<arm>.{wins,units,gamecost}`. Generator
   `S/big/gen.py`. Arms:
   - `k1` / `k0` (NOWIN on, TPK 1 / 0) on every c3 held-out row (`*_ab_d5_s8008001`, 28 jobs x 32 games) and the ab2 rows
     (games 32-127) of Keep Mana / Creatureless Burn (+2HG); `old` (NOWIN 0, TPK 0) on those 4 decks' ab + ab2.
   - `bs` (BOUNCED_LAND 1, STRICT 1) / `bg` (BOUNCED_LAND 1, STRICT 0 = the G16 shape) / `b0` (off), TPK on: Grozoth gate
     `groz_d5_s2002__gNN` (100) + `kc1_*` (44) + Maze's End ab 1-head/2HG (32 each) + Blood Sun ab 1-head/2HG (32 each).
   - `s1` = every p3 smoke row with TPK on; `s0` = the same smoke games as 1,098 ONE-game jobs with random weights (shuffled
     order) with TPK off = fix-1 play (the invariance arm).
2. **`S/inv/r1` -- PAUSED with SIGSTOP, PID 1656128** (`mtg.f1`, p3's manifest `S/inv/r1.json`, default order, 1 thread;
   ~50/360 jobs done: kc1 + the ab rows; the smoke rows remain). Paused so `big` gets the 2-thread budget (no wall-clock
   guard in these manifests; units/digests are unaffected by the pause). **After `big` finishes: `kill -CONT 1656128`**
   (it is G18's run, handed to you; kill it instead if you decide `s0` + the alone repros suffice). DONE marker
   `S/inv/r1.DONE`; logs `S/inv/r1logs/`.

## Remaining, in order
1. Wait for `S/big/DONE` (run_in_background waiter on the marker; never pgrep by name). Then `kill -CONT 1656128`.
2. **Task 1 invariance + A/B** (`python3 S/tools/pg.py A[:suffix] B[:suffix]` = per-game units/digest/turn diffs; names are
   normalised by stripping trailing `__tag` / `__gN`):
   - `pg.py S/big/logs:__s0 S/inv/r1logs` (after r1 finishes): MUST be 0 units diffs, 0 digest diffs (2 threads shuffled
     vs 1 thread default order, b3 TPK=0 vs f1 -- if TPK=0 is not exactly f1 a diff shows; then compare on rows TPK cannot
     reach or re-run a sample on mtg.f1).
   - alone check: a sample of ~10 s0 games each as its own 1-thread process (pattern `S/h/run.sh`), units must match.
   - play A/B of the fix: `pg.py S/g17/../g17/p3/logs S/inv/r1logs` i.e. `/workspaces/MagicDeckTester2/build/scratch/claude/grozoth/g17/p3/logs`
     vs r1 (old binary pooled 2 threads vs fixed binary): count games whose units/digest/turn moved = how much play the
     history leak was moving in a pooled tier (expect Beasts 2HG gi0/gi1 at least).
3. **Task 2 verdict**: `python3 /workspaces/MagicDeckTester2/build/scratch/claude/grozoth/g14/tools/abcmp.py S/big/logs k0 S/big/logs k1`
   (per deck: slower/faster, sum delta with no-win scored 99, units) and `... old ... k1` for the 4 KM/CB rows (the NOWIN
   bar vs the original baseline). Smoke census: `pg.py S/big/logs:__s0 S/big/logs:__s1`. The bar: every slower game
   recovers at `--depth 8 --budget-ms 0` (build a manifest like `/workspaces/MagicDeckTester2/build/scratch/claude/grozoth/g15/rec/rec.json`:
   depth 8, budget_ms 0, ignore_play_profile true, both arms) and every deck net <= 0 ("+1 is not neutral. 0 is neutral.").
   Creatureless Burn gi31 will still read +90ish vs `old` (budget-bound, see above).
4. **Task 3 verdict**: `abcmp.py S/big/logs b0 S/big/logs bs` and `... b0 ... bg` per deck (Grozoth gate/kc1, Maze's End,
   Blood Sun), units and turns; d8 b0 for any slower game. If the amendment still does not pay, root-cause one game
   (G17 tools: `/workspaces/MagicDeckTester2/build/scratch/claude/grozoth/g17/tools/firstdiv.py`, `MTG_FS_ROOT_DUMP=2`)
   and report; class B (fold post-ETB activations into the plan) on Maze's End is the alternative route the brief names.
5. **Validation of b3 as a play change**: build the unit target `MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg-test-g14`
   and run it (G17: 150/150); full scenarios `MTG_PGO=0 MTG_RSS_CAP_GB=4 MTG_BIN=S/mtg.b3 SCEN_JOBS=2 bash test/scenarios.sh`
   (G17: 797/797). Do these after `big` (2-thread cap). NOTE: editing `src/ai/HeuristicArm.h` / `EngineFlags.h` triggers a
   ~2 h wide rebuild on this loaded box at 2 jobs; a TurnSolver.cpp-only change is ~30-40 min.
6. Ledger G18: fill the owed measurements; then final report to the parent.

## USER-owned items (surface, do not settle)
- `MTG_NOWIN_LINE` (G17): with TPK the two Keep Mana slower games recover at d5 b20 (T8 both); Creatureless Burn gi31
  remains a budget-bound loss vs the fallback (old wins only on a fresh second budget). Recommendation: NOWIN ON + TPK ON;
  report the held-out numbers when `big` lands.
- `MTG_BP_BOUNCED_LAND` (default OFF pending the USER) and now the amended shape (`MTG_BP_BOUNCED_STRICT`): numbers owed.
- Carried: unit pricing of post-apply duplicates.

## USER rulings (verbatim; carried from g17-handoff.md, which carries g16's)
- 2026-12-27, on moving the breakpoint roadmap and the bounced-land exemption ahead: "3. Let's try them out."
- "Yes, that simplifies things for now. We might want to try allowing replay of any bounced land without a
  breakpoint…" / "But this is a follow-up step."
- "Yeah, I can't see a great reason for the additional breakpoints on additional lands… It would be great if it
  actually helped decks like Blood Sun and Maze's End which are difficult cases."
- Second search, 12-26: "I consider it a bug if we have to open main 2 just to reconsider options." / "Unless it is
  truly something relevant to going after combat (like the Krovikan Horror Sacrifice) it should be either considered by
  the original line or after a breakpoint. We often seem to use the second main as a crutch to fix issues with our line
  or breakpoint handling."
- Units (2026-10-30, from the G18 brief): "They should run the same statements if given the same budget and depth etc.
  How much cache space or how many other threads are running should only be able to impact performance at most." And:
  "If we are adding caches we should make sure they don't change the units."
- G12 brief: "We can't break "the hit charges what a miss would" for the shared cache. That was an intention design
  decision to keep games consistent everywhere."
- Cost bar: 0.65x Hinata real-game units at the deck's shipped play settings. "I'm the only one who decides when an
  exception is required." / "The 0.65 is preferably wall time, but on this box we should use work units because of
  contention." / "I guess comparing play settings of the deck to play settings on Hinata is the primary thing. They
  don't need to be the same settings, but what we ship for the deck." / THE GOAL: "real-game cost at most 0.65x Hinata.
  Real game means excluding the new deck's bottoming (mulligan trial) cost. Only the USER grants exceptions, and agents
  never propose one."
- Adoption bar: every slower game recovers at d8 b0; every deck net <= 0: "+1 is not neutral. 0 is neutral."
- Earlier rulings (multi-land, Karoo cycle, breakpoint minimisation): `logs/grozoth/g16-handoff.md`, copied verbatim there.

## Brief rules (G18 brief)
2 threads total (box shared, 8-thread cap); `./build.sh` only (MTG_BUILD_JOBS=2, or 1 while an engine run uses a
thread); MTG_PGO=0; MTG_RSS_CAP_GB 12 batch / 4 single; no timeouts; setsid nohup + DONE marker + run_in_background
waiter (kill -0 / marker; never pgrep/pkill by name); one pooled --batch per run; scratch under S, summaries into
logs/grozoth/; never TaskStop/kill processes you did not start; no push/land; 250K handoff rule.

## UPDATE 2026-12-28 11:43 UTC
- `S/big` FINISHED: `S/big/DONE` = rc=0, 1917 jobs / 6057 games. Ready to read (Remaining steps 2-4).
- `S/inv/r1` RESUMED by G18 (`kill -CONT 1656128` at 11:42 UTC); wait on `S/inv/r1.DONE` (kill -0 1656128 waiter).
  It uses 1 thread, so the second thread is free for the unit-target build (MTG_BUILD_JOBS=1) or the scenario run.

## UPDATE 2026-12-28 (r1 finished) -- task 1 invariance read, and a SECOND carrier
- `S/inv/r1.DONE` rc=0. `pg.py S/big/logs:__s0 S/inv/r1logs` (1,071 smoke games; 2 threads shuffled one-game jobs on b3
  TPK=0 vs 1 thread default order on f1): **0 digest / 0 turn diffs, 1 units diff**. `pg.py g17/p3/logs S/inv/r1logs` (the
  fix's pooled A/B): 1,243 games, **0 digest / 0 turn diffs, 1 units diff (Beasts 2HG gi0 24,256 -> 24,033, the fixed
  carrier)**. So in this tier the `_pab1` leak moved units only, no play.
- **Residual = a second carrier, NOT fixed by 0b6aad051.** WW Elves smoke d5 s1001 gi0 is **1,276 units alone** (on f1 AND
  b3 TPK=0; `S/h/wf`, `S/h/wb`) and in the shuffled s0, but **1,258 after WW Elves smoke d3 gi0 (same seed 1001) on the
  same thread** (`S/h/wx/logs_X1`, f1, 1 thread); after the d0 or 2HG sibling it stays 1,276. Repro manifests
  `S/h/X1.json` (`BIN=S/mtg.f1 S/h/run.sh <out> X1`). The d3 job has `ignore_play_profile: true`, depth 3, budget 10.
  NEXT: bisect it like task 1 -- look for state keyed on game_seed / deck key that a d3 (no-profile) game leaves behind
  (grep thread_local/static near `state.game_seed` comparisons; the `t_o_seed` oracle (research only) and `etchain` are
  already cleared; check the hybrid/valuearm keys, `s_pab_key`-style lazily-recomputed statics, and the
  `ClearPerGameCaches(false)` path). Then fix, re-run X1 + s0 vs a default-order run.
