# WP-A handoff (2026-12-20)

Read first: `logs/duel/review-set1/wp-a-findings.md` (DRAFT: root cause, design and rule compliance are written there;
the results sections are still pending).

## Done
* Branch `wip/duel-rs1-wpa` (worktree `/workspaces/MagicDeckTester/.claude/worktrees/rs1-wpa`, base
  origin/feature/control-mode c40293560), commit **2cea0a8e2**, pushed. It is NOT YET BUILT or tested.
  * `src/ai/DuelDefenderModel.{h,cpp}` (new, added to mtg-core in CMakeLists.txt) provides:
    * `ProjectionBaseDef`;
    * `DefenderAttackerExile`, which reads the card-driven capability `fade_exile_target_creature` on the defending
      side's projections. Capacity = fade counters, or unbounded when the Wave + Opalescence loop is live (at most one
      Grove, and the Wave has >= 1 + groves counters);
    * `DefenderShowsAnswer`;
    * `ApplyDefenderAttackerExile`: the defender's best response, a greedy pick on the damage each exile removes. A lord
      counts through the creatures it pumps. Each exile spends one counter, or none under the loop. It uses
      `FadeExilePermanent` under `g_tap_speculating`;
    * `TapsOutIntoHexTax`;
    * `LoopHoldsAttacker`.
  * `TurnSolver.cpp` `SimulateOneCombatAfterTitan`: one call, placed before exalted and firebreathing, gated on
    `state.duel_hex_search`. It runs in search and rollout only; the executor is untouched.
  * `DuelBase.h`: a `PlanMoveOrderBack` override (the Hexcatcher tax ORDER).
  * `DecisionProviders.cpp` `AttackWith`: the loop hold, placed after `HoldBackAttacker`.
  * `HeuristicArm.h`: three slots.
    * `MTG_DUEL_WAVE_MODEL` is ON by default. Its `=0` setting is only the control arm for the A/B; delete the lever
      after the A/B.
    * `MTG_DUEL_HEX_TAX_ORDER` is OFF by default.
    * `MTG_DUEL_WAVE_LOOP_HOLD` is OFF by default.
  * `test/unit/test_duel_wpa.cpp` (6 cases, registered in CMakeLists.txt).
* Key design decision: items 1 and 2 were merged into one site. Every this-turn-kill verification goes through the
  rollout combat:
  * the 0-opts `[bp child]` exit `SimulateCombat(s3); if (OpponentHasLost(s3)) return win;` in `FSLineWinBody`;
  * the horizon exit;
  * `LethalCutKillIsReal`.

  So modelling the Wave in that combat is what makes the kill trustworthy. A separate "don't trust, rerun the frame"
  gate without the model would change nothing, because every attacking option scores the same false win.
* The e173 finding: the own-turn Hexcatcher counter model already exists (`duel_hex_search`, cand11-fix). In e173 r4 no
  line could pay the tax (4 mana, Opalescence costs 4). The defect is a tie: every line was "no win", and the static
  value order (v=200, which counts the countered Opalescence) won. HEX_TAX_ORDER addresses this. PaymentHoldUp
  cannot, because it only picks which sources pay.

## Running jobs (do not kill; all mine)
* **Build + unit tests.** Lane-job PID **619198**:
  `box_lane.sh --slots 2 --cap-gb 8 -- bash build/scratch/duel/review-set1/wpa/build_test.sh`.
  * Marks: `build.STARTED` is written on admission. `build.log`, `build.rc` (build / wpa / all rcs), `mtg.wpa` (a
    copy of the binary), `units_wpa.log`, `units_all.log`.
  * DONE marker: `build_test.DONE` (`rc=0` means the build succeeded; check the unit rcs in `build.rc`).
  * All of these are in `/workspaces/MagicDeckTester/build/scratch/duel/review-set1/wpa/`.
  * When I left, it was queued behind about 8 lane jobs (several hours).
* **Post-build repro games.** Chain PID **619449** (`after_build.sh`).
  * It waits for `build_test.DONE`, then runs `run_games.sh mtg.wpa wpa` with `manifest_wpa.json`: 5 deals x 3 arms.
    * `WPAm` = model.
    * `WPAx` = model + both levers.
    * `WPA0` = `MTG_DUEL_WAVE_MODEL` off.
  * Output: `wpa/trace`, `wpa/batch.err`. DONE marker: `wpa/DONE`. `wpa.STOPPED` means the build failed.
* **Baseline games.** PID **612723** runs `run_games.sh mtg.base base`. `mtg.base` is the c40293560 tip binary.
  * Same 5 deals, names `WPA__...`. Output: `base/trace`. DONE marker: `base/DONE`.
* Deals: merfolk e049 / e057 / e173, burn e029, stompy e002, all with the set4 job shapes.
* Read a trace with `python3 build/scratch/duel/review-set1/merfolk/pp.py <trace>_duel.json 60`.

## Remaining, in order
1. When the build lands: fix any compile errors. I could not syntax-check while the lane was congested. Watch the
   `std::vector<Action>` forward declaration in `DuelDefenderModel.h` and `DuelBase.h`, and the test's
   `WaFresh` / `SetupGame` use. Then make `units_wpa` and `units_all` pass. If the source changed, rebuild through the
   lane, and re-launch `after_build.sh` if it already stopped.
2. Compare the repros against `base`:
   * e049 r4 / e057 r4: does Merfolk still commit the `d1 0 opts win T4*` kill?
   * e029 r4: does Burn still Volley and Bolt into the Wave?
   * e002 r4: what does Stompy do pre-combat?
   * e173 r4 under `WPAx`: does EE cast Wild Growth only?

   Note that the executor still attacks into a non-loop Wave, because attacking is a rule.
3. Goldfish byte-identity / smoke. Run this under both locks:

   ```
   flock /workspaces/MagicDeckTester/build/scratch/claude_box.lock flock /workspaces/MagicDeckTester/build/scratch/control-mode/BOX.lock env -C <worktree> MTG_PGO=0 bash test/regression.sh --smoke
   ```

   Do not accept GT; report what moved. Adding heurarm slots may move key folds, so check that.
4. Finish `wp-a-findings.md`: the results, the repro table, and the A/B list. The A/B list:
   * the model (`WPA0` vs default), paired across EE vs Merfolk / Burn / Stompy / Cyclone;
   * each lever on vs off.

   Also note there: the window scorer's forecasts in EE's process now also run X's searches Wave-aware, but the
   forecast's real combat is the executor's, so it is unaffected.
5. Commit, push `wip/duel-rs1-wpa` only, and send the final report (<= 25 lines).

## USER rulings from the brief (verbatim)
* USER ruling 2026-12-13, when asked whether the opponent should model EE's defence: "Yes, it should."
* USER direction 2026-12-20: "make the engine truly play well on a smaller set of decks first and this will provide a
  foundation to build out the full set."

## Box rules from the brief
* Builds, unit tests and single games go only through
  `bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb 8 -- <cmd>`, one job at a time.
* Smoke runs only under both locks.
* Scratch goes under `build/scratch/duel/review-set1/wpa/`.
* No `timeout`, no `cd X &&`, no `pgrep -f` waits.
* Push the WP branch only; the parent lands.
* Never touch `references/`, `test/ref_bench.json`, or the untracked `o1/r*.txt` files in the primary checkout.
* Other agents own WP-B, C1, C2 and Terastodon; keep the change inside WP-A.
* 2026-12-20T12:27:11Z: build_test.sh was admitted by the lane (build.STARTED = 2026-12-20T12:26:36Z); the build is now running.
* 2026-12-20T12:45:43Z: build_test.DONE rc=0 -- build rc=0; WP-A unit tests rc=0 ([doctest] test cases: 6 | 6 passed | 0 failed | 4805 skipped); full unit suite rc=0 ([doctest] test cases: 4811 | 4811 passed | 0 failed | 0 skipped). Remaining step 1 is DONE; the repro chain (after_build.sh, PID 619449) is now queued in the lane.

## UPDATE 2026-12-21 (second agent)
* Build of 2cea0a8e2 clean; units 6/6 WP-A, 4811/4811 all. Smoke (both locks): 255/255 PASS, 0 play changes.
* FOUND: manifest `flags` reached side A only, so run 1's WPA0 == WPAm (burn e029). Fixed in **ac2f001ea** (pushed):
  `"duel": {"flags": {...}}` arms side B; the split wire carries a side's flags. Run 1 stopped (own experiment) and
  set aside as `wpa/wpa.run1/` (its burn WPAm is valid and used).
* Rebuilt (units 4811/4811), corrected repro manifest `wpa/manifest_wpa2.json` (14 games; WPA0/WPAx armed on both
  sides) running via `after_build2.sh` (PID in `wpa/after_build2.pid`), output `wpa/wpa2/`, DONE marker `wpa/wpa2/DONE`.
* Findings sections 4 and 6 written; section 5 (repro table) pending wpa2.
* DONE 2026-12-21: findings complete (sections 5-7); no jobs running.

## Parent addendum 2026-12-22: Hexcatcher threat (USER, verbatim)
*"Just even the threat of countering force the opponent to play a very tough game when they want to drop 4 or 5 mana
enchantments."* -> In the DUEL_HEX_TAX_ORDER A/B readout, report how often EE/Cyclone tapped out into a public
Hexcatcher and got countered, with and without the lever, and whether the opponent's plan search already sees the
counter when it taps out (if it does not, that is a model gap to fix, not something the order lever should paper over).

## HANDOFF 2026-12-22 ~09:20 UTC (third agent -> Codex session): the WP-A paired A/B is QUEUED, not started

Brief for this stage (parent, 2026-12-21): build, queue, run and report WP-A's paired A/B (findings section 6 spec,
section 7 cost); write results into `wp-a-findings.md` section 8; commit on `wip/duel-rs1-wpa` (`git commit -- <paths>`
only, trailer `Co-Authored-By: ...`), push that wip branch only. Never push feature/control-mode or
phase-1-2-deck-analyzer (the parent lands). The M0 arm records the model's effect BEFORE the `=0` path is deleted (USER
ruled for the model; do NOT delete it yourself, report). HEX_TAX_ORDER and LOOP_HOLD defaults are USER-owned: report
numbers + a recommendation, do not decide.

### Done (commits on wip/duel-rs1-wpa, pushed; tip a4be8dd82 before this handoff commit)
* 2cea0a8e2 model + two levers; ac2f001ea side-B flags (`"duel": {"flags": ...}`) + split wire carries a side's flags.
* a4be8dd82: findings file committed (force-added, `logs/` is gitignored) with the DUPLICATE-KEY note in section 6:
  other branches (wip/duel-rs1-wpc1c 7eed13cb7, wip/duel-life, wip/duel-burn-order) arm side B as
  `"duel": {"b_flags": ...}`; unify to `b_flags` at landing, drop ac2f001ea's BatchRunner hunk, KEEP its 14-line
  `DuelSplit.inc` half (`SideToJson` / `SideScalarsFromJson` carry `flags`), which `b_flags` (7eed13cb7) lacks: in a
  split (two-process) duel the server-side model of a side runs every lever on the env default. In-process batch A/Bs
  are unaffected.
* Binary: `build/scratch/duel/review-set1/wpa/mtg.wpa2` = ac2f001ea Release (byte-identical to the rs1-wpa worktree's
  `build/Release/mtg`; worktree clean at ac2f001ea for src). Units 4811/4811.
* PRE-FLIGHT 1 PASSED (`wpa/ab/chk/`): full-manifest parse (every game `skip_games`'d: "535 jobs, 0 games", rc 0) and
  the side-B arming control on burn e029 (old Burn deck): CTLDEF digest b9013f1733edd3af (= WPAm), CTLM0
  d8e9bbe28aba9792 (= WPA0 = base). So `duel.flags` reaches side B on this binary.

### The A/B (all under `build/scratch/duel/review-set1/wpa/ab/`)
* `make_manifest.py` -> `manifest.json`: 535 jobs, ONE pooled batch. Arms (lever set on BOTH sides: job `flags` = EE,
  `duel.flags` = opponent): DEF (none), M0 (`MTG_DUEL_WAVE_MODEL` false), LH (`MTG_DUEL_WAVE_LOOP_HOLD` true), HX
  (`MTG_DUEL_HEX_TAX_ORDER` true). Matchups (EE = side A): merfolk 160 jobs (DEF/M0/LH/HX x 40), stompy / cyclone /
  mburn 125 each (DEF/M0/LH x 40 + HX x 5 = the HX byte-identity gate deals 00-04). Names `<ARM>__<opp>__<ii>`.
  Seeds: EE 14400001+1000*m+i, opp 14500001+1000*m+i, game_index 4400+100*m+i (m: merfolk 0, stompy 1, cyclone 2,
  mburn 3). Set4 shapes from wpc1/ab3: K8 both sides, NC on, 100 ms turn budgets, race/respond/develop/develop_alt on,
  budget_ms 20 (Midrange Burn: omitted = its own default, as the census does), max_turns 15, same_seed_inflight 0,
  LPT weights merfolk 90000 > stompy 70000 > cyclone 50000 > mburn 40000 (+3 DEF, +2 LH, +1 HX, +0 M0).
* USER change 2026-12-22 (via parent): "Burn is out of the small set (agent-built deck); Midrange Burn replaces it."
  The Burn cells were replaced by Midrange Burn (`decks/Midrange Burn/Midrange Burn.cod`; worktree copy = primary
  modulo CRLF; deck + cards.json unchanged since ac2f001ea). The burn e029 control stands as passed.
* `envunset.sh`: the `env -u` list (every MTG_DUEL_* the binary reads + ab3's list).
* `compare.py [abdir] [--detail]`: per matchup per arm vs DEF: EE wins + mean win round, opp-win round, paired delta
  with 95% CI, byte-identical count, CPU core-h and ratio; every winner FLIP with the first round whose PLAYED action
  differs and the first round whose decision trace ('why') differs (from `trace/*_duel.json`). `--detail` also lists
  non-flip differing games (use it for the HX gate: non-Merfolk HX deals must be byte-identical to DEF). Untested on
  real output (no games yet) -- check it on the first results.
* Cost estimate: ~1,500 CPU-s/game seen for Cyclone in ab3, Merfolk under the model up to 11.5M ms on one game ->
  ~270 core-h, ~11 h wall at 24 threads plus a multi-hour Merfolk tail. Spans the 12:30-20:00 UTC window -> it needs a
  2-hourly status check (the Claude agent had no CronCreate; the parent was asked to arm one).

### Running jobs (leave them running; none is to be killed)
* **WP-A queue** `queue_after_census2.sh`, PID **1379829** (in `ab/queue.pid`; written by the parent, marker-only):
  waits for `build/scratch/duel/int/census/batch.DONE` (census = `int/census/queue_census2.sh`, PID 1379473, not yet
  holding the locks at 09:10 UTC), then flocks `build/scratch/claude_box.lock` + `build/scratch/control-mode/BOX.lock`,
  writes `ab/locks.HELD`, runs `mtg.wpa2 --batch ab/manifest.json --threads $(nproc) --resume` with MTG_PGO=0,
  MTG_RSS_CAP_GB=20, cwd = the rs1-wpa worktree, logs `ab/logs`, traces `ab/trace`, `ab/batch.out` / `ab/batch.err`,
  then `ab/batch.DONE` (`rc=N`). Progress in `ab/lock.log`. (`queue_after_census.sh` / `queue_after_life.sh` are dead
  earlier versions; do not relaunch them.) A resumed run: relaunch the same command with `--resume` under both locks.
* **Midrange Burn lane check** `check2.sh` via `box_lane.sh --slots 2`, lane PID **1379189** (waiting for a lane slot
  since 03:37 UTC; ~10 lane jobs queued): (1) parse of the new manifest (`manifest_parse.json`, all skipped), (2) ONE
  Midrange Burn deal (`manifest_mburn1.json`, = the deal of DEF__mburn__00). Output `ab/chk2/{parse,mburn}.{out,err}`,
  `ab/chk2/rc` (`parse rc=` / `mburn rc=`), marker `ab/chk2/DONE`. The Terastodon r6 agent runs its own 1-deal Midrange
  Burn check (`build/scratch/duel/terastodon/r6/mburn/DONE`) -- either answers "does Midrange Burn abort a batch".
* Waiters: BOTH of mine were harness-tracked Claude `run_in_background` shells (task ids b446m0r3d on chk2/DONE and
  bkh2natoz on locks.HELD, re-armed every ~110 min); they die with this session and NOTHING will wake a new session.
  The jobs themselves are detached (setsid/nohup) and survive.

### Next actions, per marker, in order
1. `ab/chk2/DONE`: read `ab/chk2/rc`. `parse rc=0` required. If `mburn rc` != 0 or `mburn.err` shows an abort
   (SIGABRT/SIGSEGV, rc 134/139) AND `ab/locks.HELD` does not exist yet: drop the mburn cells -- edit
   `make_manifest.py` (remove the `mburn` OPP entry; keep `--control` working) and regenerate `manifest.json` +
   `manifest_parse.json` (the queue reads `manifest.json` only when the batch starts; do NOT edit the running queue
   script). If the batch already started, let it run (each game is its own work item; a crash kills the process --
   then relaunch with --resume after dropping the cells; finished games are kept). If mburn passed, also note its CPU.
2. `ab/locks.HELD` appears: within ~10 min, `grep -a heartbeat ab/batch.err | tail -2` must show all workers busy
   (N/N with N = nproc). If not, it is a scheduling defect: stop it (own experiment, first 10 min) and fix.
3. While it runs: wait on `ab/batch.DONE` (PID-free); re-check every 2 h (heartbeat, `SLOW-GAME` lines, RSS).
4. `ab/batch.DONE`: `python3 ab/compare.py ab --detail > ab/result.txt`. Then, for each FLIP in M0 and LH, root-cause
   briefly from the traces (`python3 build/scratch/duel/review-set1/merfolk/pp.py <trace>_duel.json 60` pretty-prints;
   `wpa/firstdiff.py` is a pairwise first-diff): the first differing decision, and whether it is the Wave model (M0:
   the attacker no longer counting a kill the Wave breaks) / the loop hold (LH: an attacker staying home from the live
   loop) acting as intended. HX: the gate (non-Merfolk HX deals byte-identical to DEF) and the Merfolk effect.
5. USER addendum (parent, 2026-12-22, kept above verbatim): in the HX readout report how often EE tapped out into a
   public Hexcatcher and got countered, with and without the lever, and whether the opponent's plan search already
   sees the counter (if not, a model gap to fix, not something the order lever should paper over). NOTE: this A/B has
   Hexcatcher only in EE vs Merfolk; Cyclone vs Merfolk is in the small-set census, not here -- count Cyclone there or
   say it is not covered. Count from the traces (Merfolk side's Hexcatcher counter-unless-pays events on EE spells).
6. Write `wp-a-findings.md` section 8 (primary checkout copy; then copy to the worktree
   `.claude/worktrees/rs1-wpa/logs/duel/review-set1/` and `git add -f` + `git commit -- <path>` there), push
   `wip/duel-rs1-wpa` only, report: per-matchup numbers, the M0 record (the `=0` path is then the parent's/USER's to
   delete), and for HX and LH the numbers + a recommendation as USER-owned default questions.

### USER rulings (verbatim)
* 2026-12-13, on whether the opponent should model EE's defence: "Yes, it should."
* 2026-12-20: "make the engine truly play well on a smaller set of decks first and this will provide a foundation to
  build out the full set."
* 2026-12-22 (via parent): "Burn is out of the small set (agent-built deck); Midrange Burn replaces it."
* 2026-12-22 (via parent): the small-set census (all 5 small-set decks play each other) is the critical path; the WP-A
  A/B runs after it.
* 2026-12-22 Hexcatcher addendum: see the parent addendum section above (verbatim quote kept there).
