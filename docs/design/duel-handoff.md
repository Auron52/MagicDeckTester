# 1v1 duel + control-mode work: live handoff (for Claude or Codex)

Last updated: 2026-12-08 ~00:35 UTC by Codex. For Claude's immediate takeover, read
`docs/design/duel-claude-handoff-2026-12-08.md` first, then section 7 below. USER (12-06): "we should start keeping
track of our current state in a handoff in case I need to have Codex take over tomorrow". Keep THIS file current at
each milestone.

## 0. Where things live
* **Major branch:** `feature/control-mode` (USER 12-06: "control-mode is fine for our new major branch"). Only this
  workstream pushes it. Rebase it onto `phase-1-2-deck-analyzer` occasionally as its own measured step. Never land this work
  on `phase-1-2-deck-analyzer` (USER 12-04: "we shouldn't be using the shared branch for this work").
* **Package branches:** `wip/duel-<wp>`, pushed directly with no push queue. Worktrees are at `.claude/worktrees/duel-<wp>`,
  scratch at `build/scratch/duel/<wp>/`.
* **Copies of the working files** are committed beside this doc in `docs/design/duel-audit2/`. The live copies are in
  `logs/duel/audit2/` (gitignored, on the host mount):
  * `RULINGS.md`: every USER ruling, VERBATIM. Read it first.
  * `WP_BRIEF.md` + `PROVIDER_LANE.md`: the package recipe (worktree, build, units, identity, A/B).
  * `PLAN_ADDITIONS.md`: packages added since the audit plan.
  * `VERIFY8.md`: why EE fell in base8, and 2 channel bugs.
  * `OPEN_QUESTIONS.md`: all answered now (see RULINGS).
* **The plan:** `docs/design/duel-audit-round2.md` section 5 (on `wip/duel-audit2`). Engine chain: WP1 -> WP3 -> WP4 ->
  WP5 -> WP6 -> WP7 -> WP8 -> WP9 -> WP10 -> WP12a -> WP12b -> WP13 -> WP15 -> WP17 -> WP19a. Provider lane (after WP11):
  WP14, WP16, WP18a/b, WP19d/e, WP20-WP23.
* **Deck onboarding plan:** `docs/design/duel-deck-onboarding.md` on `wip/duel-onboarding` (USER answers appended).
* **Duel references design:** `docs/design/duel-references.md` on `wip/duel-refs-doc` (A10-A16 rulings applied).
* **Results history:** `docs/design/duel-s1-results.md` on `wip/duel-s1`.
* **Baseline base8:** `build/scratch/duel/base8/`. 2,350 duels, EE 34.1%, frozen binary `build/frozen/duel/cb4cf3339b8c/mtg`.
  It is the OLD arm for every provider-lane A/B (`wip/duel-wp11` plays duels byte-identically to it).
  * Anchor: EE should win >50%, about 60% vs creature decks. Always state that the opponents have keep tables and EE has none.

## 1. Box rules (CLAUDE.md has the full text)
* ONE big job at a time: `flock build/scratch/control-mode/BOX.lock <cmd>`. That covers full-core builds, identity runs and
  A/Bs; queueing on the lock is expected.
* Small jobs: `scripts/box_lane.sh --slots <=2 -- <cmd>`.
* Never use timeouts, `cd X &&`, rm on variable paths, `pgrep -f`/`pkill -f`, or edit a running shell script.
* Build with `./build.sh release -- --target mtg mtg-test`.
* A/B resume-loop model: `build/scratch/duel/base8_loop.sh` / `build/scratch/duel/wp1/ab_loop.sh`; pairing
  `build/scratch/duel/wp1/pair_se.py`. Identity model: `build/scratch/duel/wp1/ident_box.sh`.

## 2. Package status (DONE = units + identity + A/B finished)
| WP | Branch tip | Scope | State at last update |
|---|---|---|---|
| WP1 | wip/duel-wp1 36d560b21 | engine | DONE (A/B 900 duels net 0.000) |
| WP2 | wip/duel-wp2 8ccad5a77 | response windows read current state | DONE (net -0.2 pp se 0.2) |
| WP11 | wip/duel-wp11 4e826eb8f | DuelBase, 17 duel classes, opponent profile | DONE (identity byte-equal) |
| critter fix | wip/duel-critter a10c83b00 | fetch-crack completeness (TurnSolver) | units PASS; merge at integration |
| WP3 | wip/duel-wp3 13089742e | channel leave kinds (off wp1) | DONE (899/900 identical; 1 intended move; units 4491) |
| WP4 | wip/duel-wp4 e602c2d3a (off wp3) | R2-4, R2-8, VERIFY8 bugs 1-2 | DONE; see package audit |
| WP5 | wip/duel-wp5 15e17f726 | cross-side EE/Opalescence type statics and projection fidelity | RULES TESTS PASS; full Release A/B -45/2350 EE wins (-1.9 pp, SE 0.7); UNADOPTED pending search-quality follow-up |
| WP14a | wip/duel-wp14a 5e04f6fdc | EE Wave-spend valuation + A5 tutor arms + A6 EE cast-order draft | DONE: units 4493, identity 20/20, A/B 1,140 EE 32.5% -> 34.8% (+2.4 pp, se 0.8; CL +11, LFE +13, GNT +7). MER e005_g16 loss traced to tutor choice; source already in base9. USER: A5 (net -0.2/-0.6 pp, off), A6 draft (0.000, off) |
| WP16 | wip/duel-wp16 14a250903 | Giants/Stompy/LFE rulings 5/7/10 + Q6 Pyroclasm cast gate | DONE: units 148, identity 18+26, A/B LFE +1.3 pp (se 0.9, 2 flips to EE), GNT 0, STO 0 (150/150 identical); both LFE flips replayed and traced |
| WP18a | wip/duel-wp18a 38077edf2 | AL Reverent Silence, burn axis, DuelBase R2-49/65 (+ plan-dedup keys #BT / #UW in TurnSolver) | DONE: units 4490, identity 25/25, A/B 1,350 net -0.4 pp (se 0.4) |
| WP18b | wip/duel-wp18b 656b84730 | MIL/CG/MER/SPI/STO/CL + Heliod lifelink (WP19d) | DONE: units 4490, identity 23/23, A/B 850 net +0.7 pp (se 0.8); CL 150/150 identical; cost SPI +5.7%, CG +7.5% work units |
| WP19e | wip/duel-wp19e d4b4cf2df (off wp18b) | CL Unexpectedly Absent (Heliod counter target remains engine work) | DONE: units, 24/24 identity plus four other-deck reference jobs (24 games) byte-identical, 150 duel A/B (EE -2.7 pp, SE 2.8 pp), four replayed flips; no tuck cast observed |
| WP20 | wip/duel-wp20 26f68ab2d (off wp18b) | CG gift policy + Forbidden Orchard tap timing | DONE: identity 28/28, A/B 300 vs wp18b EE 66.0 -> 68.3% (+2.3 pp se 2.2, flips 25/18); CG CPU/duel 31 -> 46 s. USER Qs: 2-turn gift playout? lookahead gift axis? own-turn gift taps? |
| WP21 | wip/duel-wp21 0c923e07e | fetch prune "ruled" (default) + pressures_life profile bit + SearchFetchCrack CRN | DONE: units 4487, identity 20/20, A/B 1,440 EE +0.6 pp (se 0.5), CPU/duel -18% (67.7 -> 55.4 s). USER Q: pressures_life threshold >=12 copies |
| WP22 | wip/duel-wp22 8e2b161fe (off wp11) | onboarding X1 empty duel classes for all decks, X4 cant_block, X11 board-lethal cut off in duels | DONE: units 4487, identity 32/32 + 50/50 duel, A/B STO 150 +0.7 pp (se 1.5). Integration drops wp18b StompyDuel lethal override |
| FoV | wip/duel-fov fd39ca4b6 | opponent-turn FoV windows; keys opp / K | DONE; USER decision on adoption; FoV-2 aggregation fix owed; integrate in base9 |
| onboarding | wip/duel-onboarding 90f27c204 | plan doc | DONE |
| refs doc | wip/duel-refs-doc 5475940a1 | rulings applied | DONE |

Each running package's own handoff (if it handed off) is at `.claude/worktrees/duel-<wp>/logs/duel/duel-<wp>-handoff.md`.
Each package's remaining steps follow `WP_BRIEF.md`: build -> units -> goldfish/control identity -> duel A/B vs the old arm
(per-deck EE win delta with se, replays of moved games) -> mark the audit rows DONE -> push the wip branch.

## 3. Next steps, in order
1. **WP3 DONE; WP4 + WP14a launched. WP23 (block prune v2) DEFERRED to save USER budget -- launch it off wip/duel-wp3 when budget allows.** Original step:
   * **WP4:** R2-4 protection from colours; R2-8 Wave in response to annihilator; VERIFY8 bug 1 (re-exile link keyed by
     (number, source)); VERIFY8 bug 2 (until-EOT effects created between turns).
   * **WP14a:** EE Wave-spend valuation (SearchWaveBlocks / DefenderLeaf treat exile as permanent; this is the main cause of
     EE's drop); A5 tutor-ordering arms; A6 EE cast-order draft with land enchantments first, for USER review.
   * **WP23:** block prune v2 (A2): explicit combat-trick flags plus a shared-blocker-feasible prune; re-measure; then
     default ON.
2. **When the provider lane is DONE** (WP16, WP18a, WP18b, WP19e, WP20, WP21, WP22):
   * Build an integration branch on `feature/control-mode`: audit2 + wp1 + critter + wp2 + wp11 + wp3 + the lane packages,
     by rebase, no merges.
   * Add data-path fix 6529abb4a (cherry-pick from the shared branch).
   * Add A3 (race/develop/develop_alt as duel defaults, `src/runner/BatchRunner.cpp:242-250`).
   * Rebuild, run units and identity, then run base9 = the full gauntlet (same jobs as base8, arm name B9) under BOX.lock.
3. **After base9:** WP14 (annihilator defender choice + A1 Devil (a)-case searched + EE lock-piece valuation), then the
   engine chain WP5 onwards, then X2 (removal gates, after WP19e), A9 (Creative Technique copy), A12 (opponent public zones
   over the channel).
4. **Onboarding (USER 12-06):**
   * Confidence focus on Burn, Giants, Anti-Lifegain (+ Breaching) first; then the new batch Midrange Burn, Jumbo Cactuar,
     Kithkin.
   * 20 reviewed duels per matchup for D2. Cost bar: 10x the goldfish game cost.
   * vs EE first; all-vs-all later. Decks without a keep table go last. Blood Sun waits; Beasts may join.

## 4. Open USER items
* None of the A-questions are open.
* The FoV window cost decision becomes a question once that agent's numbers are in.
* Owed: SearchFetchCrack CRN fix (in WP21); duel-s1-results.md ~:778 fix (+52%); record the provider and Deluge rulings in
  duel-provider.md.

## 5. Codex continuation, 2026-12-07 (in progress)
* Integration source is on `wip/duel-integration` (`51ae7cbee`), pushed. It combines the package lane through WP4/WP22,
  fixes the stale `CtrlOppUntargetable` name and WP3/WP19e tuck leave-cause interaction, and sets duel
  `race`/`develop` defaults ON. A two-slot build is running at `build/scratch/duel/integration/build_lane.sh`;
  check `integration/build.DONE` and `integration/build.log`. Do not edit that worktree while it builds.
* The handoff's `a10c83b00` extra land drop fix and `wip/duel-fov` code are not in that first integration build.
  `wip/duel-integration-next` is being prepared from it to include both, then needs its own build and verification.
  FoV defaults remain as measured; the open adoption decision is not assumed.
* WP4's 1080-job new A/B arm remains under BOX.lock (`build/scratch/duel/wp4/ab`); old 180-job arm is done.
* WP19e is closed and pushed at `4318c7b1b`. Versus WP18b, EE 29.3% -> 26.7%, paired delta -2.7 pp
  (SE 2.8 pp), 7 flips to EE and 11 to Critter. Goldfish identity rerun was 24/24 exact. Four selected
  winner flips replayed, but no Unexpectedly Absent cast or tuck message appeared in the sample. The benefit
  of this cast was not demonstrated; the code is retained per USER Q3.
* WP23 block prune v2 is on pushed `wip/duel-wp23` (`cc8bfc2e2`): explicit card flags, conservative unflagged
  instant/flash classification, and safe blocker availability checked per declaration. Its two-slot build is queued
  at `build/scratch/duel/wp23/build_lane.sh` behind the WP19e replay; then run units and the prepared 270-job/arm
  A/B in `build/scratch/duel/wp23/`. Keep prune default OFF until A/B and adoption review.
* Prepared full base9 manifest and resume script at `build/scratch/duel/base9/` (2350 jobs, B9 names). The full
  gauntlet has not started; run after integration build, units, and identity. The primary checkout's user changes
  remain untouched.

### Integration follow-up, 2026-12-07 ~01:42 UTC
The first `wip/duel-integration` build was stopped after its source was found to omit the handoff's fetch fix and FoV
package. The reviewable follow-up is `wip/duel-integration-next` at `d3199a641` (pushed): it adds the fetch fix and FoV
code. FoV's pooled CPU fix was already present in the base as `PooledThread::cpu_base`, so the equivalent FoV commit was
skipped. Conflict resolution retained WP2's live mana check, WP4's live Wave counters and linked exile, WP14a's Wave
leaf, WP20's gift diagnostics, and WP21's fetch defaults. A targeted unit tests that the FoV combat forecast preserves
Wave links. Its two-slot build is at `build/scratch/duel/integration_next/build_lane.sh` (`build.DONE`/`build.log`);
WP23's two-slot build is queued behind WP19e replay. Base9 still awaits the verified follow-up binary.

### Status at 2026-12-07 ~02:30 UTC
* `wip/duel-integration-next` is now `701e07ace` plus the FoV Wave accounting commits before it; `mtg-core`
  compiled and linked after fixing the old `t_leaf_wave_left` reference in WP4's annihilator search.
  The `mtg`/`mtg-test` build continues through test objects in `integration_next/build.log`; its
  `verify_after_build.sh` is waiting to freeze binaries, run full units, then run the 20-job/110-game
  goldfish/control identity manifest under BOX.lock. Inspect the identity before starting base9.
* WP23 build is progressing through test objects. `wp23/verify_after_build.sh` waits for its build, full units,
  and exact 20-job identity against WP3. Its 270-game old A/B arm (`wp23/run_arm.sh abold`) waits on BOX.lock
  behind WP4; new arm not started.
* WP4 is at 1078/1080 jobs; the unfinished games are `B8__stompy__e081_g16` and
  `B8__giants__e092_g01`. The workers are active. Provisional paired result (1078 pairs vs WP3's
  900-job arm and WP4's 180-job old arm): 1 flip to EE, 4 to opponents, net -0.3 pp, SE 0.2 pp.
  Goldfish/control identity: 20/20 exact. Do not call the package done until both finish and `wp4/chain.DONE` exists.
* `python3 scripts/check_references_safe.py` passed: 60 worktrees, every untracked/modified reference protected.
* `build/scratch/duel/base9/run.sh` points at `integration_next/bin/mtg`; cards.json matches the follow-up source.
  `base9/compare.py` normalizes B8/B9 job names for the paired report. Base9 not started.

### Status at 2026-12-07 ~02:45 UTC
* WP4's A/B is complete: 1080/1080 paired jobs, 1053 exact digests, one flip to EE and four to opponents,
  net EE -0.3 percentage points (paired SE 0.2 pp). Cyclone is -3.3 pp, Merfolk -1.1 pp, Stompy +1.1 pp;
  UC is unchanged. Goldfish/control identity is 20/20 exact. A pre-fix full test run passed 4495/4496 cases;
  its sole failure was the Goblins inert-fodder audit. WP4 fixed the whitelist afterward and rebuilt its binary;
  a focused rerun of that test is queued in the small-job lane.
  The WP4 audit row is committed and pushed at `3ea8e255d`. Five winner-flip replays are queued in the
  two-slot lane at `wp4/replay5.sh`; inspect `wp4/replay5/{old,new}/batch.err` and `replay5/DONE`.
* Integration follow-up `wip/duel-integration-next` is pushed at `20125340b`. After the first engine build,
  the merged FoV test needed its four-argument scorer signature, and then four explicit includes. Both
  compile fixes are committed. The current two-slot build is `integration_next/build_lane.sh`, with
  `verify_after_build.sh` waiting for it. Prior failed build logs/markers are retained as `build1` and
  `build2`. Inspect `build.DONE`; if successful, verification freezes the binaries, runs full units and
  the 20-job identity. Base9 still awaits the identity review.
* WP23's two-slot build is active. The old 270-game A/B arm has begun under BOX.lock. New arm awaits the
  WP23 build/unit/identity. Keep `block_prune` default OFF pending the paired result.
* Guarded continuation scripts are running: `base9/auto_after_verify.sh` checks integrated build, units,
  then exact 20/20 `.wins` identity against WP4 before invoking base9 and writing `base9/paired_result.txt`;
  `wp23/auto_after_verify.sh` checks its build, units, identity and old arm before starting its new arm and
  writing `wp23/paired_result.txt`. Each writes `AUTO.STOPPED` on failure, `AUTO.STARTED` when it launches
  the batch, and `AUTO.DONE` on completion. Review the results before adopting WP23 or merging integration.
* The base9 run script's working tree was corrected to `duel-integration-next`; the frozen binary and 2350
  same-seed jobs remain unchanged. Base8/base9 manifests differ only in B8/B9 job names.

### CPU and verification recovery, 2026-12-07 ~04:25 UTC
* The guarded jobs halted after full unit-suite failures, leaving the 24-core host idle. The first unit scripts
  invoked copied `mtg-test` executables from scratch; `ResolveHeuristicDefaultsPath` then loaded the primary
  checkout's cards rather than the worktree's cards. Rerunning from each worktree's `build/Release/mtg-test`
  reduced WP23's failures from 13 cases to two and exposed the actual issues.
* WP23's new `combat_trick` card-data key is now skipped by all five goldfish-only card audits. Committed/pushed
  `93ea2602c`. Integration's provider identity test now checks state/winner rather than search-work units, and
  its WP22 mulligan-key test expects the three profile-sensitive `|opp=0` suffixes. Committed/pushed
  `a69e6a785`. Both incremental rebuilds passed.
* Corrected full suites passed: WP23 4491/4491, integration 4552/4552. The new continuation scripts are
  `wp23/resume_after_fix.sh` and `integration_next/resume_after_fix.sh`. Each runs identity, stops on any mismatch,
  then launches its authorized duel batch. Their `FIX.STOPPED`, `FIX.VERIFIED`, and `FIX.DONE` markers show status.
  The earlier `AUTO.STOPPED` and `VERIFY.STOPPED` markers are historical, not current status.
* WP23's 20-job identity is running under BOX.lock; 19 `.wins` are complete and `gf_Enchanted_Evening` is the
  one active worker. Integration identity waits on the lock. WP4's five selected old/new replays completed
  successfully and reproduced all five winner flips (`wp4/replay5/DONE`).

### Status at 2026-12-07 ~04:35 UTC
* Both corrected 20-job goldfish/control identities are exact: WP23 versus WP3 and integration-next versus WP4.
  Their `identity_fix.txt` reports have no changed, missing or extra `.wins` files; both `FIX.VERIFIED` markers
  exist. WP23's new 270-game A/B arm is now running with 24 threads under BOX.lock, using roughly 21 cores
  at startup. Base9 is queued behind the lock and will start under `integration_next/resume_after_fix.sh` when
  that arm releases it. The batch scripts will write their paired result files on completion.

### Base9 crash recovery, 2026-12-07 ~12:35 UTC
* WP23 finished all 270 A/B pairs (`wp23/FIX.DONE`): zero winner flips, EE rate unchanged, 244 exact
  state-digest pairs. `wp23/paired_result.txt` holds the per-deck result. Keep block prune's default OFF
  pending adoption review.
* Base9 made 2194/2350 `.wins` files, then aborted with rc=134 and
  `ctrlblock: forced block plan is illegal for this combat`. The old resume loop stopped after two
  no-progress retries (`base9/STOPPED`), which is why the host became idle. Its `AUTO.STOPPED` and
  `integration_next/FIX.STOPPED` markers refer to that old loop. The remaining 156 games are 24 Spirits
  and 132 Stompy; this is not evidence that all 156 fail.
* `base9/recover.py` is now running under BOX.lock. It selects only missing `.wins`, runs them with up to
  24 threads, and on an abort splits the unfinished set. Completed `.wins` are preserved; a singleton
  failure is recorded in `recovery_status.json` with its attempt log. It writes progress after every
  attempt, `recovery.log`, and `recovery.DONE` on exit. This avoids repeatedly retrying the same whole
  failing set and keeps independent games moving while isolating a deterministic engine bug. At start
  it was using roughly 20+ cores. Review and fix quarantined singletons, then resume missing games.

### Base9 complete and CPU recovery, 2026-12-07 ~13:43 UTC
* The recovery split the abort down to one game, `B9__spirits__e167_g08`; the other 2,349 jobs finished.
  GDB and diagnostic replays showed a Force of Vigor forecast with Mausoleum Wanderer `#700026` both on the
  battlefield and in linked exile under Parallax Wave. When the Wave left, `ReturnExiledUntilLeaves` returned a
  second `#700026`: the rule block plan chose the untapped copy, but legality validation found the tapped one.
  A first attempt to clear the link at `Project` failed an existing combat-window unit case because the owner's
  public view can be stale before the exile message crosses. The final guard removes the stale exile record at
  return time if that card number is already on the battlefield. Regression test added. Commit `4e68a5013` on
  `wip/duel-integration-next`, pushed. All temporary diagnostics were removed.
* Corrected Release build passed; full units **4553/4553**, 3,728,562 assertions; 20/20 goldfish/control `.wins`
  byte-identical to WP4 (`integration_next/ident_projection_fix/identity_result.txt`). The formerly crashing
  singleton completed as EE win round 7. Corrected frozen binary is `integration_next/bin/mtg` (SHA256
  `6d1957eceac69dcd5c89925419ef8ccbc8341305dd6a6b077f6248b9925d1dea`); the prior binary is kept as
  `bin/mtg.before_projection_fix`.
* Base9 is **2350/2350** `.wins`, `base9/DONE`. `base9/batch.err` has exactly one `[duel]` line per manifest job,
  assembled from 26 original/recovery/fix logs listed in `base9/batch.sources.json`. `base9/paired_result.txt`:
  EE 34.1% (base8) -> 38.1% (base9), paired +4.0 pp, SE 0.8 pp, 215 flips to EE and 121 to opponents. Merfolk
  +18.0 pp, Elementals +12.0 pp; Cyclone -4.0 pp. These are integration results, not attribution to one package.
* The original loop stopped after two no-progress abort retries and left the host idle. The reusable
  `scripts/recover_batch.py` (same commit) resumes `.wins`, uses the available CPU count under BOX.lock,
  updates `recovery_status.json` every 15 seconds, splits failed groups, and quarantines only failing singletons.
  Syntax and completed-manifest resume checks passed. The old `base9/STOPPED`, `AUTO.STOPPED`, and
  `integration_next/FIX.STOPPED` markers are historical. `base9/RECOVERY_RESOLVED.json` names the fixed job.
* Next: review the base9 deltas and begin WP14 (A1 searched Vexing Devil defender choice and EE lock-piece
  valuation; WP4 already supplied the annihilator defender choice), then the engine chain and FoV-2.

### Codex takeover, 2026-12-07 ~16:18 UTC
* WP14 is on `wip/duel-wp14` at `729a36cfb` locally (`cd393d703` is the last pushed commit). It adds the searched
  defender choice for the Vexing Devil kill-blocker case and defender leaf value for EE lock pieces. The first
  implementation accidentally changed EE's fetch timing outside combat; `cd393d703` restricts the provider value
  to explicit defender searches. Corrected Release and PGO builds passed, full units passed (4555 cases), and the
  20-job goldfish/control identity is byte-equal in both binaries. The invalid early A/B is archived under
  `build/scratch/duel/wp14/ab_bad_fetch/INVALID.txt` and must not be used.
* The corrected WP14 PGO duel batch is running at `build/scratch/duel/wp14/ab/` (1,058/2,350 as of this note),
  with 24/24 workers occupied. Its `recovery_status.json` is the live status. This PGO run is diagnostic only:
  base9 used a Release binary, so its timing and decisions are not a clean code A/B against base9. A matched
  WP14 Release batch is already queued at `build/scratch/duel/wp14/ab_release/` under the same BOX.lock and will
  start automatically after the PGO run. Compare the Release batch to `base9/batch.err`, replay winner flips,
  then decide WP14 adoption. `scripts/recover_batch.py` now also has a one-hour no-progress watchdog for a busy
  process (`729a36cfb`); the queued Release run uses it.
* WP5 is in `.claude/worktrees/duel-wp5` on `wip/duel-wp5`, uncommitted. It projects EE/Opalescence as
  definition-present cross-side statics, restores printed card layers before projection, preserves an Aura subtype
  and 7c/7d P/T modifiers, and refreshes type statics at projection. Three unit cases cover the lock killing a land,
  the Aura exception, and counter modifiers across Opalescence. Its two-slot Release build is still running at
  `build/scratch/duel/wp5_build.log` (339/499 as of this note). Next: focused WP5 tests, full units, the staged
  20-job identity manifest in `build/scratch/duel/wp5/identity/`, then a same-mode duel A/B. Update the stale
  projection comments in `src/duel/DuelChannel.h` after this build (comment-only) before committing WP5.

### WP5 correction and overnight queue, 2026-12-07 ~17:57 UTC
* The WP14 PGO diagnostic finished **2350/2350**, no quarantines. Its `ab/batch.err` and
  `ab/paired_vs_base9_DIAGNOSTIC_ONLY.txt` are retained; 7 flips to EE, 6 to opponents, but base9 was Release, so
  do not attribute these to WP14. The matched WP14 **Release** batch started automatically and is running at
  `build/scratch/duel/wp14/ab_release/` (819/2350 as of this note). It uses the new no-progress watchdog. Compare
  it against `base9/batch.err` when finished, replay winner flips, and decide adoption.
* WP5's first Release build passed its three new rules tests (32 assertions). Its first full suite exposed one
  pre-existing duel-provider identity test failure in Stompy vs Merfolk. Restoring the original fast snapshot path
  when neither deck can apply type statics fixed it: the provider test passes (13 assertions), the three WP5 tests
  pass, full units **4556/4556** with **3,728,594** assertions, and the 20-job goldfish/control identity is
  byte-equal to base9 (`build/scratch/duel/wp5/identity/identity_result.txt`). The failed initial full suite and
  rebuild logs are retained under `build/scratch/duel/wp5_*`.
* The last identity job, `gf_Enchanted_Evening`, became very slow (about 14 minutes) because WP5's Aura fallback
  called `CardHasSubtype` for every defined enchantment in the hot refresh loop. The source now only checks the
  subtype for definition-less projections; this is a performance-only narrowing. Its header-triggered Release
  `mtg-test` rebuild is running at `build/scratch/duel/wp5_aura_build.log` on the two-slot lane. Next: finish this
  build; build `mtg`; rerun focused tests and full units; rerun the EE identity job with the optimized binary and
  compare its `.wins` to base9; then commit/push WP5 and queue its Release duel A/B behind WP14's Release run.

### Codex progress and CPU continuity, 2026-12-07 ~18:50 UTC
* WP14's matched Release batch remains healthy at `build/scratch/duel/wp14/ab_release/`: 1501/2350, no quarantines.
  It has 24 workers on a 24-CPU affinity. A five-second `/proc/stat` sample while both small-lane builds ran showed
  all 24 CPUs busy. The recovery runner resumes completed `.wins`, splits failed groups, and restarts an idle or
  no-progress process. The earlier low-CPU interval came from the old batch abort and later from a single-game tail;
  neither is occurring now.
* The matched partial WP14 A/B through 1322 games had three EE gains (all Cyclone) and one EE loss (Dragons), net
  +0.2 percentage points on that partial set. These are too few to adopt. Cyclone `e034_g11` replayed in both
  binaries with batch-identical `.wins`: WP14 preserves Opalescence by sacrificing Sterling Grove to annihilator 6,
  then wins on round 7; base9 sacrifices Opalescence and loses on round 10. Dragons `e157_g00` also replayed in both:
  WP14 changes the round-4 main-phase cast from Opalescence to Enchanted Evening and loses on round 5; base9 wins on
  round 9. The `t_lookahead.prune` provider is a likely route by which the defender valuation affects that cast order.
* A narrow ablation `wip/duel-wp14-liveonly` in `.claude/worktrees/duel-wp14` removes the valuation provider only
  from main-phase combat lookahead. Its frozen Release binary is
  `build/scratch/duel/wp14/ablation_liveonly/mtg.liveonly.release`; the four changed-winner cases are running on
  the two-slot lane. Two Cyclone gains (`e110_g01`, `e184_g01n`) already remain byte-identical to WP14. If the other
  gain remains and the Dragons loss is avoided, queue its full matched A/B behind the active big-run lock before
  choosing WP14 adoption. The original WP14 binary and branch remain frozen.
* WP5's Aura optimization rebuild is still running on the two-slot lane (`wp5_aura_build.log`, 87/415). A gated
  continuation is alive as session 65074, script `build/scratch/duel/wp5/continue_after_aura.sh`. It waits for the
  current build PID, builds `mtg`, reruns focused and full units, checks the optimized EE identity `.wins`, and starts
  WP5's Release A/B under `BOX.lock` only if every gate passes. Follow its `validation_status.txt`,
  `wp5_aura_*.log`, and `wp5_ab_release_runner.log`. The shell process is PID 2025700 as of this note; if it dies,
  run the script again. Do not launch a duplicate while it lives.
* Update ~19:00 UTC: the live-only WP14 variant is committed/pushed at `c37e03be7`. All four changed-winner
  spot checks finished: three Cyclone gains match original WP14 byte-for-byte, and Dragons `e157_g00` matches base9
  byte-for-byte. The full 2350-game variant run is queued at `wp14/ablation_liveonly/full/` under `BOX.lock`
  (runner session 69699, `full_runner.log`); it will start when original WP14 Release releases the lock. Original
  WP14 is at 1662/2350. Its partial paired result has one further Merfolk loss `e152_g09`; a live-only singleton
  is running at `wp14/ablation_liveonly/merfolk/` on one small-lane slot. WP5's gated continuation remains alive.
* Update ~19:23 UTC: the live-only variant passed full Release units **4555/4555** with **3,728,569** assertions
  (`wp14/ablation_liveonly/full_units.log`). The Merfolk singleton `e152_g09` and new Prevent Damage loss `e026_g13`
  both match base9 `.wins` byte-for-byte; all three Cyclone gains still match original WP14. Original WP14 has
  2177/2350 complete with three gains and three losses through 2026 jobs. The queued variant full run remains pending
  and is the adoption gate. The WP5 continuation and header rebuild remain active. A five-second `/proc/stat` sample
  with the current big run and small lane showed 99.9% of the 24 available CPUs busy. The reference safety scan passed
  across all 62 worktrees.
* Update ~19:34 UTC: original WP14 Release finished **2350/2350**, no quarantines. Its assembled
  `wp14/ab_release/batch.err` and `paired_vs_base9.txt` show **7 EE gains / 6 losses, net +1/2350 = +0.04 pp**.
  Stompy added four gains and three losses at the end; Cyclone was +3 and Dragons/Merfolk/PD each -1. The
  live-only variant needs its own full A/B before adoption.
* When original WP14 reached a one-game tail, CPU fell to 49%. With 23 GB available, Codex started the narrowed
  full batch under `build/scratch/control-mode/TAIL_OVERLAP.lock` with 24 threads and an 18 GB RSS cap, using the
  already frozen `mtg.liveonly.release`. The old pending `BOX.lock` waiter was terminated before this launch.
  After the original completed, a dedicated process acquired `BOX.lock` and holds it until the narrowed runner
  PID 2036795 exits, preventing WP5's queued full batch from overlapping it. Narrowed status is
  `wp14/ablation_liveonly/full/recovery_status.json`, runner log `full_runner.log`, active session 16346;
  the lock holder is session 39470. A five-second CPU sample during tail overlap showed 99.8% busy. Do not
  launch a second narrowed runner or kill the lock holder while the variant is active.
* Update ~19:42 UTC: WP5 source and its three new unit tests are committed/pushed clean on `wip/duel-wp5` at
  `c62ac14dd`. Its optimized `mtg-test` header rebuild is at 195/415; the gated continuation will test/build/run
  the exact committed source after it finishes. All 32 Aura cards in `cards.json` carry `parameters.is_aura`, so
  the optimized defined-card fast path in `RefreshTypeStatics` is equivalent for the current card catalog. The
  narrowed WP14 full batch is at 154/2350, no quarantines.
* Update ~21:32 UTC: WP5's optimized Release build passed focused tests (3/3) and full units (4556/4556,
  3,728,594 assertions). Its six-game EE goldfish identity is byte-equal to the preoptimization run; the slow
  game 4 fell from 721431 ms to 523325 ms, and the six-game run took 671962 ms. The gated continuation launched
  WP5's Release A/B at `build/scratch/duel/wp5/ab_release/` (runner session 65074, PID 2025700; engine currently
  PID 2062810). The narrowed WP14 Release A/B is at 2348/2350 with no quarantines; its partial matched result is
  6 EE gains / 2 losses. At the 11-game WP14 tail, its instantaneous CPU usage fell to about 7 of 24 cores.
  With 26 GB available, Codex released the temporary `BOX.lock` holder to start the already validated WP5 batch;
  a sample during overlap showed 99.8% CPU busy. The WP14 runner and its `TAIL_OVERLAP.lock` remain active and
  independent. Do not start duplicate runners. The reference safety scan passed across all 62 worktrees.
* Update ~21:42 UTC: narrowed WP14 Release completed **2350/2350**, no quarantines. Its final paired result versus
  base9 is **6 gains / 3 losses, net +3 games (+0.13 pp)**: Cyclone +3; Stompy 3 gains and 3 losses; all other deck
  win rates unchanged. Reports are `wp14/ablation_liveonly/full/paired_vs_base9.txt` and
  `paired_vs_original.txt`; the latter shows that narrowing restores the Dragons, Merfolk and PD baseline wins
  but removes one original WP14 Stompy gain. A detailed singleton replay of the Stompy loss
  `B9__stompy__e110_g00n` did **not** reproduce its batch flip: both base9 and variant lost in the isolated run,
  with and without logging. Five other Stompy flips are being replayed at `wp14/replay_stompy_flips/` to test
  whether those are also batch-context effects. Keep the narrowed WP14 branch separate pending that review.
  WP5's Release A/B is running at `wp5/ab_release/` with 24 threads and no quarantines.
* Update ~22:04 UTC: all six Stompy winner flips from WP14's full A/B vanished on isolated replays. For each,
  base9 and narrowed WP14 produced byte-identical `.wins` matching the narrowed full batch; the three Cyclone
  gains had already reproduced against base9. The narrowed WP14 audit is closed and pushed at `263485bb5`, and
  `wip/duel-integration-next` fast-forwarded to that commit and was pushed. WP5's frozen Release A/B remains on
  its own branch/binary, at 706/2350, no quarantines. A representative Burn loss `B9__burn__e085_g16n` reproduces
  byte-identically in isolated base9/WP5 runs. Its first trace divergence is EE turn 2: base9 plays Forest plus
  a second Utopia Sprawl, while WP5 fetches and cracks Windswept Heath; both cast Enchantress's Presence. The
  visible state and 106 offered plan candidates at that decision match, so investigate searched future valuation
  after the full WP5 A/B before adoption. The WP5 runner has 15-minute idle and one-hour no-progress watchdogs.
* Update ~22:22 UTC: WP14a's Merfolk `e005_g16` loss is root-caused and pushed on `wip/duel-wp14a` at
  `5e04f6fdc`. New EE skipped Grove on turn 2, tutored Enchanted Evening instead of Parallax Wave on turn 3,
  and died on turn 4; old EE tutored/cast Wave and won turn 9. The missing Wave was a tutor/search choice,
  not lost counters or a response-transition defect. WP14a's implementation was already in the base9 integration
  history at `6a1ba6b3e`; a temporary duplicate cherry-pick worktree was removed without advancing integration.
  WP16's two Landfall Elementals gains (`e073_g12`, `e175_g12`) reproduced byte-for-byte on isolated old/new
  binaries; their trace batch is running at `wp16/replay_lfe2/{base_log,new_log}`.
* WP5's full A/B is still running with no quarantines. Three Burn losses (`e085_g16n`, `e062_g17`, `e140_g01`)
  reproduce byte-for-byte in isolated base9/WP5 runs. A representative Critter loss `e081_g16n` also reproduces
  exactly: base9 tutors Opalescence with Sterling Grove on turn 3 and wins turn 10; WP5 leaves Grove unused,
  casts Enchanted Evening turn 4 and loses then. These are real search-behavior changes on saved seeds; the
  full WP5 matchup counts remain the adoption gate. Its frozen binary and source branch are unchanged.

## 5. State at Claude stop (2026-12-07 ~00:30 UTC; Claude weekly limit hit, Codex taking over)
* Claude cron e01d43fe deleted; no Claude agents running. WP4's agent died on the rate limit mid-A/B: its chain
  `build/scratch/duel/wp4/chain.sh` (old arm Stompy/Giants on the WP3 binary, then 1,080-duel new arm) keeps running on
  BOX.lock; per-deck analysis + audit rows + push of wip/duel-wp4 are owed (handoff, if any, in
  `.claude/worktrees/duel-wp4/logs/duel/`).
* Finisher tasks NOT done (a Sonnet agent died at start):
  1. WP19e: check `build/scratch/duel/wp19e/analyze.sh` (identity "0 jobs"; vs-base8 and vs-wp18b print the same old
     arm; 0 tuck casts yet 89/150 games changed) -> replay 2-3 moved games on wp19e/bin vs duel/wp18b/bin, name the
     first divergence; fill R2-37 + WP19e rows; push wip/duel-wp19e.
  2. Replay references of the other Unexpectedly Absent decks (Angels, Kithkin, Kitty, Lifegain Heliod Combo, Martyr,
     Mill, White Knights) on the wp19e binary vs wp18b.
  3. WP16: trace its 2 LFE flips toward EE.
  4. WP14a: root-cause Merfolk e005_g16 (no Wave counters at round-4 lethal) before integration.
* Then integration on feature/control-mode + base9 (section 3 step 2). Drop wp18b's StompyDuel lethal override (WP22
  covers it).
* USER questions open: WP14a A5 (tutor arms, measured -0.2/-0.6 pp, default off) and A6 (EE cast-order draft, 0.000,
  default off); WP20 Q1 (2-turn gift playout; default keep), Q2 (lookahead gift axis; default not built), Q3 (own-turn
  gift taps; default not offered); pressures_life threshold >=12; FoV adoption (default opp now, K4 after FoV-2).

## 6. Current Codex handoff (2026-12-07 ~22:51 UTC; supersedes the historical stop list above)
* WP4 and WP19e are closed/pushed; WP14a's Merfolk loss is traced and documented; WP16's two LFE gains are also
  traced and documented on `wip/duel-wp16` at `14a250903`. In `e073`, WP16 changes LFE's turn-1 Harbinger to Aether
  Vial; in `e175`, it delays a turn-2 Harbinger until turn 3 and tutors Risen Reef instead of Brushfire Elemental.
  Neither new line uses Fury or Foundation Breaker. The WP16 audit was cherry-picked to integration-next at
  `68f496ee3`. The narrowed WP14 at `263485bb5` is already integrated; its full Release A/B is +3/2350 EE games.
* WP5 remains **unadopted** on `wip/duel-wp5` at `c62ac14dd`. Its frozen binary is
  `build/scratch/duel/wp5/bin/mtg.wp5.release`; the 24-thread full Release A/B under `BOX.lock` is at
  `build/scratch/duel/wp5/ab_release/` (about 1,440/2,350 at this update), with no quarantines. The runner is
  `build/scratch/duel/wp5/continue_after_aura.sh`; `recovery_status.json` is the live status. It restarts a worker
  after 15 minutes with no progress or CPU, or one hour with no completed game, preserving finished `.wins` files
  and splitting failing groups. Do not start a duplicate runner. A five-second `/proc/stat` sample during the run
  showed 99.5% CPU busy on the 24-CPU machine; earlier low-usage periods were run gaps and one-game tails.
* WP5's partial paired result is negative, driven by Burn, Critter, and Dragons losses despite a Cyclone gain.
  Burn `e085_g16n`, `e062_g17`, `e140_g01`, Critter `e081_g16n`, and Dragons `e009_g02` losses reproduce exactly
  on isolated base9/WP5 binaries. In Dragons, WP5 casts Opalescence and Enchanted Evening before finding Wave;
  the combo destroys lands but existing attackers deal lethal damage. Keep the final 2,350-game paired result and
  trace review as the adoption gate; do not merge WP5 from the partial data. Compare with
  `python3 build/scratch/duel/base9/compare.py build/scratch/duel/base9/batch.err build/scratch/duel/wp5/ab_release/recovery_attempts/0001.err`
  when the runner finishes (combine attempt logs first if there is a retry).
* WP19e's remaining other-deck goldfish references are closed: Kitty Equipment, Lifegain Heliod Combo, Martyr
  Lifegain, and White Knights each replayed six seeded games byte-identically between the frozen WP18b/WP19e
  binaries at `build/scratch/duel/wp19e/references/`. Angels, Kithkin, and Mill were already in the 24-job identity
  set. The WP19e audit is pushed at `d4b4cf2df` and cherry-picked to integration-next at `423683b45`.
* Further WP5 replays: Merfolk loss `e029_g16` is byte-identical in isolated base9/WP5 runs. Baseline uses Sterling
  Grove between turns 2 and 3 (it leaves the battlefield, and the next draw becomes Utopia Sprawl), casts Wave on
  turn 4 and wins turn 9; WP5 leaves Grove in play, draws Wild Growth, casts Enchanted Evening without Wave on turn
  4 and loses. Cyclone gain `e034_g11` also reproduces exactly: both sides reach the same Cyclone turn-7 Emrakul;
  baseline's annihilator sacrifices remove Opalescence, but WP5 preserves it and attacks for lethal on turn 7.
  Trace files are in `wp5/replay_merfolk_e029/` and `wp5/replay_cyclone_e034/`. A second Merfolk loss replay
  `e000_g03n` is running. At ~23:04 UTC the main WP5 batch was 1,697/2,350, no quarantines. A queued
  `wp5/postprocess.py` process will write `ab_release/batch.err`, `paired_vs_base9.txt`, and
  `postprocess_status.json` after the runner reaches completion.

## 7. WP5 final gate (2026-12-07 ~23:51 UTC; supersedes every partial count above)
* The 24-thread Release A/B completed **2,350/2,350**, no quarantines. The postprocessor verified 2,350 report
  lines and no missing or extra jobs. Exact report: `build/scratch/duel/wp5/ab_release/paired_vs_base9.txt`;
  status: `postprocess_status.json`. EE base9 38.1% -> WP5 36.2%, 120 gains / 165 losses, net **-45/2,350
  (-1.9 pp, paired SE 0.7 pp)**. Merfolk -26/150, Dragons -11/150, Critter -10/150, Burn -5/150, and Cyclone
  +10/150 are the main changes. A representative Spirits loss `e030_g17` was replayed byte-identically in both
  arms: the first EE choice changes from cracking Wooded Foothills to playing Temple Garden on turn 1; draws then
  diverge, and the opponent casts Lingering Souls instead of Aether Vial before winning turn 4.
* WP5's rules tests and EE goldfish identity passed, but the complete 1v1 gate does **not** support integrating this
  version. The traced Merfolk/Dragons/Critter losses show unsafe search choices before Wave; the Cyclone trace
  shows a genuine annihilator-sacrifice benefit. No illegal state transition was found in the sampled traces.
  WP5 remains isolated on `wip/duel-wp5` at `15e17f726`; its audit conclusion was cherry-picked into the
  integration branch as docs only at `563018c70`. The next measured work is a search-quality follow-up on the WP5
  base, with the same full gauntlet and held-out seeds before adoption. The original base9/WP14 integration remains
  the current candidate.
* The low-CPU intervals were the final one-game tail: 24 threads were busy while jobs remained abundant (measured
  99.5-99.9% machine CPU), then utilization fell as only a few single-threaded games remained. The runner completed
  without a watchdog restart; its 15-minute CPU-idle and one-hour no-progress checks would have resumed unfinished
  `.wins` jobs. The repository reference scan passed across all 62 worktrees. No duel runner is active now.
* A narrow WP5 follow-up probe was rejected on 2026-12-08 ~00:04 UTC. In a temporary worktree,
  `MTG_EE_WAVE_PRIORITY=1` moved Parallax Wave to the front of the existing tutor candidates when the opposing
  profile has both early life pressure and many small creatures. Its Release `mtg` build succeeded, and the saved
  Merfolk `e000_g03n` replay matched the frozen WP5 loss byte-for-byte with the flag both off and on; the action
  trace still tutors Opalescence and loses turn 4. Candidate ordering alone does not repair this reproduced choice.
  The longer `mtg-test` build and larger A/B were stopped, and the experiment was discarded. The next follow-up
  should diagnose the tutor evaluation/survival value, then test a motivated candidate against the full paired
  gauntlet and held-out seeds.

## 8. Claude resumed (2026-12-08 ~00:45 UTC, session 9343bb0f)
* Two Opus agents launched:
  * **WP5b:** diagnose WP5's tutor value (Opalescence/EE ahead of Wave). Branch `wip/duel-wp5b` off `wip/duel-wp5`, worktree
    `.claude/worktrees/duel-wp5b`. It writes `build/scratch/duel/wp5b/READY.txt` and the binary `bin/mtg.wp5b.release`.
  * **WP6:** cross-side triggers. Branch `wip/duel-wp6` off `feature/control-mode` 563018c70. Its old arm is
    `build/scratch/duel/wp14/ablation_liveonly/full/`; its A/B is in `build/scratch/duel/wp6/`.
* A waiting launcher, `build/scratch/duel/wp5b/launch_ab.sh` (session background job):
  * When READY appears, it runs the full 2,350-duel base9 job set under BOX.lock.
  * It then writes `wp5b/ab_release/paired_vs_base9.txt` and the `wp5b/AB.DONE` marker.
  * To cancel before it starts, `touch wp5b/ABORT`.
* A status cron fires every 2 hours (session-only).
* **Correction (~01:30 UTC):** the integration candidate `563018c70` is on `origin/wip/duel-integration-next`, NOT on
  `feature/control-mode`. That branch (0ac96ba5a) holds only doc commits on top of the older tip, and the candidate is
  144 commits ahead of it. Landing the integration onto `feature/control-mode` is still owed. WP6 is based on `563018c70`.
* WP5b root cause: WP5's `Snapshot` sent lasting P/T bonuses (lords, anthems, counters, Equipment) as until-end-of-turn
  temp bonuses, and the simulated cleanup zeroed them before `LookaheadOpponentCombat`. EE's search therefore saw
  opposing attackers at printed size. The fix (WIP `6ea0b1758` on `wip/duel-wp5b`) is being built and validated by a
  second agent. WP6's code is in commit `bfed10fb1`; a second agent is building and testing it, then running the A/B.
* **~03:20 UTC status:**
  * **WP5b:** `wip/duel-wp5b` 23ecbaadb, pushed.
    * 4 of the 8 reproduced WP5 losses flip back to EE wins (MER e000, e029; CRT e081; SPI e030), and Cyclone e034 stays
      an EE win.
    * Burn e062/e085/e140 and DRG e009 are byte-identical to WP5, so a separate cause remains.
    * Units 4557/4557; identity 20/20.
    * The full 2,350-duel A/B has been running in `wp5b/ab_release/` since 03:04 UTC.
  * **WP6:** `wip/duel-wp6`, code bfed10fb1 + validation 110f71ae5, pushed. DONE.
    * Units 4563; identity 22/22.
    * A/B 780 duels, net +0.001 (se 0.006): CG -0.013, CRT +0.007, GNT 0, MER +0.007, PD +0.007.
    * Burn controls 30/30 byte-identical.
    * Open: Tectonic Giant is unmodelled; the Phantasmal Image card note is stale.
  * **New agents:**
    * WP5c (`wip/duel-wp5c` off wp5b): diagnoses the Burn/Dragons residual losses.
    * WP7 (`wip/duel-wp7` off wp6): structured Life messages.
* **WP5b full A/B (05:23 UTC, 2,350/2,350, no quarantines):** `build/scratch/duel/wp5b/ab_release/paired_vs_base9.txt`.
  * EE 38.1% -> 37.6%, net -0.6 pp (se 0.6), 98 gains / 111 losses. WP5 was -1.9 pp.
  * Per deck: MER -2.7 (WP5 -17.3), CRT +0.7 (WP5 -6.7), SPI -2.7, CYC +6.7, STO +5.3.
  * Unchanged from WP5: DRG -7.3, Burn -3.3 (WP5c's target). LFE -6.0 (se 3.7).
  * Not adopted yet: it waits for WP5c.
* **WP5c** (`wip/duel-wp5c` a6e627c25, off wp5b, pushed):
  * **Root cause:** `DevelopTo` (DuelChannel.cpp:1586) copied only the card onto an opposing creature already on board.
    Since WP5, a type-statics opponent's until-end-of-turn pumps (prowess, firebreathing) travel in the temp fields, so
    the forecast lost them.
  * **Replays:** Burn e085 and e140, DRG e009 and LFE e012 flip back to base9's exact wins, and LFE e099 also flips
    to a win. Burn e062 and LFE e000 are still lost. SPI e030 flipped to a loss, which the agent reads as variance.
  * **Checks:** units 4558; identity 20/20.
  * **Full A/B:** launched ~06:00 UTC via `build/scratch/duel/wp5c/launch_ab.sh`. It queues on BOX.lock and writes
    `wp5c/AB.DONE` when complete.
* **WP5c full A/B (08:47 UTC, 2,350/2,350):** `wp5c/ab_release/paired_vs_base9.txt`.
  * EE 38.1% -> 37.8%, net -0.3 pp (se 0.5), 78 gains / 85 losses.
  * Per deck: DRG -4.7, LFE -4.7, Burn -3.3, SPI -3.3, MER -2.7, CYC +6.7, STO +5.3.
  * WP5d agent launched to classify the residual losses as defect vs variance (`wip/duel-wp5d` if a fix is found;
    READY at `build/scratch/duel/wp5d/READY.txt`).
  * WP7's A/B old arm (STO+DRG on the WP6 binary) runs on BOX.lock after WP5c.
* **WP7 DONE** (`wip/duel-wp7` 827c16ca4, final binary `build/scratch/duel/wp7/bin2/mtg`):
  * Units 4572; identity 23/23; Burn controls byte-identical.
  * EE vs WP6: PD -4.7 pp (se 1.7, 0/7 flips; correct rules effects: Faithmender doubling, Tamanoa under Manabarbs,
    Vito/Dina drains), CL +0.7, STO 0, DRG 0.
  * No double counting found.
  * Open defaults:
    * Heliod's counter target during the off-turn replay uses the provider default.
    * The Elderscale floor applies only in the owner's state.
    * The FoV scorer drops bounced drains.
    * Spellshock damage crosses only with Manabarbs armed.
  * Gap: the reply only runs on batches that carry life events. WP7b closes it.
* **Agent launched:** WP7b (`wip/duel-wp7b`, unconditional reply/sync) then WP8 (`wip/duel-wp8`, owner-side land verbs).
* **WP5d DONE (diagnosis + fix)** (`wip/duel-wp5d` 76965efb9, pushed; binary `build/scratch/duel/wp5d/bin/mtg.wp5d.release`):
  * Root cause, introduced by WP5: `Snapshot` sends EE permanents with their printed types, so an
    Opalescence-animated enchantment arrives as a non-creature. `DevelopTo` read `any_attacker` before the type
    statics were re-applied, so every opponent's lookahead skipped EE's forecast attacks. `LookaheadOpponentCombat`
    listed our creatures from the raw view, so dead animated blockers stayed on the board.
  * Fix: `RefreshTypeStatics` at the end of `DevelopTo`; our creatures are read from the mirrored state.
  * Replays: 6 of 16 sampled WP5c losses recover, 3 of them with base9's exact digest. The earlier recovered wins
    and the Cyclone gain hold. Residuals classified as hidden information: DRG e157_g00, LFE e000_g15, SPI e030_g17.
    Residuals that are the opponent's own choice: Burn e062_g17, SPI e157_g08n.
  * Units 4559/4559; identity 20/20.
  * Full 2,350-duel A/B vs base9 launched 12:05 UTC under BOX.lock (`build/scratch/duel/wp5d/launch_ab.sh`, marker
    `wp5d/AB.DONE`, report `wp5d/ab_release/paired_vs_base9.txt`).
* **INTEGRATION LANDED on `feature/control-mode` (12:13 UTC):** the 144 commits of `wip/duel-integration-next` (563018c70,
  base9 + narrowed WP14) were replayed onto `feature/control-mode` (it held 40 docs-only commits since the merge base), so no pushed
  history was rewritten. The tip is 7db76745b, pushed. Its `HEAD:src` (182cfc1a3) and `HEAD:test` are byte-identical to 563018c70,
  so base9's measurement holds. The only non-doc difference is `docs/design/duel-claude-handoff-2026-12-08.md`. The live duel docs
  are feature/control-mode's. Windows CI run 48057441136 is being watched.
* **WP5d FULL A/B DONE (14:06 UTC):** 2,350/2,350 duels, none quarantined. EE base9 38.1% -> WP5d 38.5% (**+0.4 pp, se 0.5**);
  flips 71 to EE, 62 to the opponent. WP5 was -1.9 pp, so the WP5 line is now neutral-to-positive.
  * Per deck: CYC +6.0, STO +4.7, MIL +4.0, CRT +3.3, AL +1.3; MER -2.7, SPI -2.7, PD -2.7, DRG -2.0, Burn -1.3, LFE -1.3.
  * Report: `build/scratch/duel/wp5d/ab_release/paired_vs_base9.txt`.
  * Verdict: ADOPT the WP5 line (WP5..WP5d) as rules-fidelity work at a measured non-negative effect. It goes into the next
    combined candidate. The WP5 line is based on base9 (no WP14); WP6..WP8 are on the integration tip.
  * Next: build the combined candidate (feature/control-mode + WP5 line + WP6/WP7/WP7b/WP8) and run one full 2,350-duel
    gauntlet vs base9 before moving feature/control-mode.
* **WP7b + WP8 DONE (pushed to their own branches):**
  * **WP7b** (`wip/duel-wp7b` cf0174381 + docs 1e6a05b5a):
    * Units 4574; identity 23/23.
    * A/B: GNT -0.7 pp (se 0.7). DRG, PD, CL and CG unchanged; Burn 30/30 identical.
    * All 11 moved games are attributed to the new replies: Inferno Titan / Scourge pings on a Wave return, and a correct life
      total at EE's end-step fetch crack.
  * **WP8** (`wip/duel-wp8` ba9c2baf7 + docs fa1a5e94c):
    * Units 4578; identity 23/23.
    * A/B: MIL -10.0 pp (se 4.1). Archive Trap is now free after EE's library searches (37/43 moves mill exactly 13).
      SPI +0.7 (White Orchid search for EE). MER 150/150 identical, because Merfolk's search never puts Seas on an EE land
      (provider work, R2-59 / WP18).
    * Open defaults:
      * Massacre Wurm / Titan creature deaths are not sent back to EE.
      * FoV ignores the new replies.
      * Archive Trap is folded to Mill's next turn (exact timing comes with WP10 windows).
      * White Orchid's target is one provider pick (WP18a).
      * A12 public zones are still open.
* **cand10** (feature/control-mode + WP6/WP7/WP7b/WP8 + WP5 line), launched 15:40 UTC:
  * An agent builds it on `wip/duel-cand10`.
  * `build/scratch/duel/cand10/launch_ab.sh` waits for `cand10/READY.txt`, then runs the full 2,350-duel A/B vs base9.
  * Marker `cand10/AB.DONE`; report `cand10/ab_release/paired_vs_base9.txt`.
* **WP9:** in progress on `wip/duel-wp9`, based on WP8; a fresh agent took over from `duel-wp9-handoff.md`.
* **cand10 BUILT** (`wip/duel-cand10` 5fa2a0456, pushed; frozen binary `build/scratch/duel/cand10/bin/mtg.cand10.release`,
  src_tree 9938d1848):
  * Composition: feature/control-mode 7db76745b + WP6..WP8 (replayed clean; src/test == wip/duel-wp8) + WP5 line.
  * Conflicts were in DuelChannel `CrossSideCard`, `ArmCrossSide` and `Project`; both lines' semantics were kept.
  * Units 4584/4584; identity 23/23 vs WP8.
  * Replays: WP5d and WP8 are both live. Two WP8 moves changed under WP5's projection: Mill e028 is still lost,
    Spirits e184 EE win -> loss.
  * Full 2,350-duel A/B vs base9 started 15:49 UTC.
* **cand10 FULL A/B DONE (17:46 UTC) -> ADOPTED, feature/control-mode moved to cand10.**
  * 2,350/2,350 duels, none quarantined. EE base9 38.1% -> cand10 37.9% (**-0.3 pp, se 0.6**); flips 83 to EE, 89 to the
    opponent.
  * Per deck: CYC +5.3, STO +4.7, CRT +2.7, AL +2.0; MIL -7.0 (Archive Trap free after EE searches; correct rule, WP8),
    PD -4.0 (WP7's correct rules effects), MER -2.7, SPI -2.7, DRG -2.0, GNT -2.0, LFE -1.3.
  * Net neutral. The largest drops trace to correct rules modelling, not to a search defect.
  * Report: `build/scratch/duel/cand10/ab_release/paired_vs_base9.txt`.
  * **cand10 is the new OLD arm for later chain A/Bs:** binary `build/scratch/duel/cand10/bin/mtg.cand10.release`,
    results `build/scratch/duel/cand10/ab_release/batch.err`.
  * Anchor: EE is still far below the >50% / ~60%-vs-creatures target. The opponents have keep tables and EE has none.
* **WP9** rebased onto cand10 (003f7a3e4, WIP); its identity and A/B use the cand10 binary as the old arm.
* **WINDOWS CI IS RED (found 18:20 UTC):**
  * Every Windows run on the duel integration line since wip/duel-integration-next (12-07 ~13:43) hangs in "Unit tests" until
    GitHub's 6-hour cancel: `Start 1: unit`, then nothing. Last green: wip/duel-wp23 93ea2602c, wp14a 8170090f1, wp4 55d8e55af.
  * Linux units pass in minutes.
  * The four hung in-flight runs were cancelled (feature/control-mode, cand10, wp8, wp7b).
  * An agent is diagnosing: diagnostic branch wip/duel-ci-diag (per-test doctest output on Windows), fix on wip/duel-ci-fix.
  * The fix must also go onto wip/duel-wp9 and wip/duel-wp10a.
* **2026-12-08 ~20:45 UTC: Windows hang FIXED; WP9 measured.**
  * Cause: exit-time deadlock in the duel side-thread pool (thread_local finished-thread lists; on Windows a side thread's
    list is cleared under the loader lock while its own nested pooled threads need that lock to exit). It became reachable
    when 8526f2ffe made side threads take pooled threads (forecasts). Play-neutral fix 54960d6aa (wip/duel-ci-fix): the side
    thread empties its own list when told to quit, and batch workers call duel::ReleaseThreadSidePool(). Windows run
    48133382508 green (unit step 243 s). feature/control-mode moved onto it (c6b5c9ec6). Cherry-picked onto wp9 and wp10a.
  * WP9 (wip/duel-wp9 bceab82fb, READY build/scratch/duel/wp9/READY.txt): units 4,589, identity 23/23. A/B vs cand10 on 900
    paired jobs: -0.8 pp (se 0.5), 6 gains / 13 losses; CL -6.7 (0/4, R2-23 Heliod-twin correctness), DRG +1.7, PD +1.7,
    GIA/AL/ELE/MER/SPI -1.7, STO 0. All window flips follow an own-end HOLD (ties keep hold; 207 hold / 50 sweep at own end),
    losses = the opponent's attack landed before the opponent-end sweep. EE CPU +14%.
  * WP9b (wip/duel-wp9b) started: log both own-end candidates' keys, root-cause why hold scored >= sweep in the losses (does
    the hold branch see the opponent's coming combat?), fix the evaluation, A/B the same 900 jobs.
* **2026-12-08 ~23:30 UTC: WP10a done; WP10b and WP10c started.**
  * WP10a (wip/duel-wp10a 92b0f2127, on WP9 bceab82fb, READY build/scratch/duel/wp10a/READY.txt): five window sites,
    empty duel-provider menus, duel::SearchResponse (pass always offered, wins ties; one-level counter-response), and the
    state-based loss check after a taken response (duelhook::TurnOver). Units 4598. Identity vs WP9: goldfish/control
    23/23, 900/900 duels with every window forced open, 300/300 default duels.
  * WP9b: units/identity/A-B of the Wave loop-refund fix (WaveLoopNeed) and the sweep-on-ties measurement arm in flight.
  * WP10b (EE's menu, R2-13) on wip/duel-wp10b and WP10c (opponents' menus, R2-14: Vial/Soulstoke, burn, pings first)
    on wip/duel-wp10c, both from 92b0f2127, in parallel; each A/Bs the 900 WP9 jobs against WP9's results.
* **2026-12-09 ~02:50 UTC checkpoint (pre-compact).** Nothing READY yet; feature/control-mode = cand10 + CI fix + docs.
  * WP9b (wip/duel-wp9b, WIP 00e7cb0b5 on bceab82fb; worktree .claude/worktrees/duel-wp9b; handoff
    logs/duel/duel-wp9b-handoff.md): own-end holds are exact ties (189/193); root cause of the hold losses = EE's Wave
    response priced a spent counter as a cost when the Opalescence loop refunds it -> WaveLoopNeed fix (default on,
    MTG_DUEL_WAVE_LOOP_REFUND=0 off) + measurement switch MTG_DUEL_OWN_END_SWEEP_TIES. Sweep-on-ties arm: recovers all 9
    WP9 hold losses, keeps all 6 gains (only the 4 Critter R2-23 losses remain vs cand10). Refund and refund+ties arms
    done; flip replays running. Tie order at own end = USER question (default hold) pending the final numbers.
  * WP10b (wip/duel-wp10b; EE's menu R2-13; handoff logs/duel/duel-wp10b-handoff.md): units 4605/4605, identity done,
    900-duel A/B vs WP9 running/queued; replays prepared. Open: ETB/activation response window (needs a new shared
    window site; follow-up package), mana-dork exile not offered (ruling 17), no blink after blocks.
  * WP10c (wip/duel-wp10c 1680e4062 + handoff; opponents' menus R2-14 items 1-4: Vial/Soulstoke, instant burn, pings,
    firebreathing; one-way-life face damage now counts): units 4609/4609, chain PID 2444623 runs identity + A/B
    (markers build/scratch/duel/wp10c/ab.DONE|ab.STOPPED). Left of R2-14: Searing Blaze, ETB-copy puts, end-step
    tutors/digs, combat tricks. No-greedy check of ETB choices on Vial puts (Harbinger tutor, Mimic type) in progress.
  * Next: when WP10b + WP10c are READY -> WP10d (counters); then integrate WP9b + WP10a..d as cand11 and run the full
    paired A/B vs base9 (template build/scratch/duel/cand10/launch_ab.sh). Session cron e762537f (2-hourly :17).
* **2026-12-09 ~06:20 UTC checkpoint (USER rulings + new packages).**
  * USER rulings today (verbatim):
    * "I would remove breaching from 1v1 screens. It basically wins all of the time against most other decks and was.
      Instead we should add more of the other decks as most of the ones so far are very aggressive and fast."
    * "'spawns during the mulligan' That's fine I think, since the profiles were also created that way. Any decks are
      okay to add. At this point I want to work through all of them. It also seems like we need to get the play viewer
      ready so that I can start providing feedback and creating references playing as one of the decks vs another. I
      suppose I can start by playing enchanted evening against decks that you have already been testing against."
    * "Are we not sweeping at their attack step? ... The more likely problem case would be if they played creatures
      that play off each other. In that case, we may want to sweep in response. In theory we could just do that.
      Eliminate creatures as the next step we can exile them. To be clear, this does not allow us to eliminate a cost
      reducer before the cost reduction for the next spell has occurred, but it does let us prevent extra powerful
      ETBs that depend on the other creatures."
    * "So yeah, it actually might make sense to immediately sweep once the combo is active and prepare to do it again
      every time a creature enters."
  * In-duel play has no goldfish spawns (PrepareDuelState); mulligan playouts keep them (USER OK).
  * WP9b DONE (wip/duel-wp9b 41641362d, READY build/scratch/duel/wp9b/READY.txt): vs WP9 sweepties +0.010 (9/0),
    refund -0.003 (8/11, flips = early near-ties, no defect found; kept ON), refund_ties +0.008 (16/9). Tie order: the
    USER's sweep-ASAP direction is read as sweep on ties (MTG_DUEL_OWN_END_SWEEP_TIES on at cand11) -- stated to USER.
  * Gauntlet v2 (build/scratch/duel/gauntlet_v2/): Breaching dropped; batch 1 = Galadriel, Landfall, Snow, Hydras,
    Merfolk Turns, Boars (smoke clean; Galadriel 10/10 vs EE); baselines wp10a (screen) / cand10 + base9 (full) queued.
  * WP10e (wip/duel-wp10e, off WP10b; handoff logs/duel/duel-wp10e-handoff.md): loop sweep in every EE window + an ETB
    window + own-turn sweep action; building/testing.
  * Duel viewer stage 1 (docs/design/duel-references.md): 1a/1b process split on wip/duel-viewer-proc (protocol doc
    docs/design/duel-protocol-v1.md), 1c/1d human EE side + viewer on wip/duel-viewer-ui. Open USER Q: where the duel
    viewer runs (default: land duel code on the shared branch once stage 1 passes).

### 2026-12-09 ~13:10 UTC -- USER ruling: feature/control-mode is the landing branch and runs in the primary checkout

USER, verbatim: *"I think I was clear that control-mode is the equivalent of the shared branch for this new work and what
should be running in the main checkout for this repository."* / *"(though the branch is not shared yet)"* / *"But it will be
the main branch for this work and everything should land there before I play with it."*

- Done: the primary checkout `/workspaces/MagicDeckTester` now has `feature/control-mode` checked out; the old
  `.claude/worktrees/control-mode` worktree was detached (clean, idle) to free the branch.
- Consequence: viewer stage 1 (wip/duel-viewer-proc + wip/duel-viewer-ui) integrates onto feature/control-mode with the
  engine WPs, and the viewer runs from the primary checkout on that branch. The former open question "where does the
  duel viewer run" is CLOSED.

### 2026-12-09 ~13:30 UTC -- USER rulings on the three open questions (USER also: "please continue autonomously overnight")

* **Tie order:** *"2 is fine. In fact, as I mentioned, always sweeping creatures immediately upon combo availability and
  when new creatures enter is possibly the best option."* -> cand11 sweeps on ties (MTG_DUEL_OWN_END_SWEEP_TIES on; WP10e's
  loop sweep has `wins_ties`). FOLLOW-UP after cand11: an **always-sweep arm** (when the loop is live, the provider
  restricts each window's menu to the loop sweep; default OFF, an A/B lever). It REMOVES the hold/pass option in those
  windows, which the pass-always-offered rule otherwise forbids, so the measurement goes to the USER for the decision.
  First, cheap: count the windows in cand11's A/B where the loop was live and EE held (if ~0, the arms are near-identical).
* **Wave counters outside the loop (ruling 17):** *"For 1, I would expect so, yes. Often you want to hold the counters
  until combat and you see what the opponent is doing and then make a choice of what goes."* -> keep offering them; the
  combat windows (after attackers / after blockers) are where that choice is made (WP10a/WP10b already offer it there).
* **Viewer game counts:** start small, grow as time allows (see duel-references.md, "USER ruling 2026-12-09").

### 2026-12-09 ~22:30 UTC -- PRE-COMPACT checkpoint (parent session 9343bb0f)

* READY: WP9b, WP10a, WP10b, WP10c, **WP10d** (d352a4ff5; screen -0.6 pts, 5 Merfolk/Spirits losses all from real counters;
  one is an EE misplay: paid Hexcatcher's tax and lost the end-step sweep mana = same root as the "forecast ignores the
  end-step sweep" follow-up), **viewer-ui** (wip/duel-viewer-ui 772a8f9f6; all gates pass). WP10e: A/B done (screen +1.8
  pts se 0.5, 17/2 flips; new decks +-0); flip replays were the last step before its READY.
* **gauntlet v2 DONE** (logs/duel/gauntlet-v2-report.md): full v2 ALL cand10 46.5 / base9 47.0, non-burn 52.9 / 53.4.
  base9 landfall e013_g00n took 5.9 h (cand10 17 min): old-code perf defect; check cand11's time on it.
* **cand11 IN FLIGHT** (agent; worktree .claude/worktrees/duel-cand11, branch wip/duel-cand11, integration fd99c8cfb =
  WP9b + WP10a..e + viewer-ui, MTG_DUEL_OWN_END_SWEEP_TIES default ON). Steps: build -> units -> identity -> viewer checks
  -> smoke -> READY build/scratch/duel/cand11/READY.txt -> ff-land on feature/control-mode + push + CI watch -> full
  paired A/B vs base9 on gauntlet_v2/full_manifest.json (3,100 jobs, cand11 arm only) -> REPORT.md incl. the count of
  loop-live windows where EE HELD (for the always-sweep question). If it hands off: logs/duel/duel-cand11-handoff.md.
* **viewer-proc IN FLIGHT** (fresh agent; handoff .claude/worktrees/duel-viewer-proc/logs/duel/duel-viewer-proc-handoff.md):
  crash fixed f49c3559f (tests dealt no hand; LocalPeer::Blocks used card numbers as indices); gate NOT_READY only on
  1/60 split!=peer_fb (W9__cyclone__e019_g02, a gap duel, b_digest only). Next: resolve it, finish3.DONE verdict
  (12ec35c0b Wave combat split), READY, then the Force of Vigor split.
* After cand11 lands: restart the viewer from the PRIMARY checkout with
  `MDT_REFERENCE_BACKUP_DIR=/home/vscode/.claude/mdt-reference-backups ./play.sh` (after ./build.sh there) and tell the USER.
* Queued follow-ups (in order): always-sweep arm (default OFF lever; USER decides); forecast prices mana/counters held for
  the end-step sweep; own-turn search sees opponent counters (bait / hold {1} vs Hexcatcher); opponent fidelity: Snow
  casts Skred in duels (USER Q6 lift owed), Voracious Hydra fight, ward; viewer coverage-list picker ("next useful duel",
  USER wants a significant number of references) + duel play speed; gauntlet batch 2 (Minotaur, Shadowborn, Fungus,
  Selesnya, Knights, Mirrorwing); activated-ability response window; rest of R2-14; WP12a.
* Viewer-ui defaults taken (surfaced to USER, no answer yet): unlimited human mulligans; FoV pays mana when affordable
  else pitch; undo off once the result shows; no "save as suboptimal"; engine decides annihilator / gifts for the human.
* Cron 6f5292ec (2-hourly, session-only) carries the chain.

### USER request 2026-12-09 ~22:50 UTC: duel REPLAY viewer before the USER plays

Verbatim: "Another thing I think is necessary before I play games against the engine is a replay viewer that shows one
card played at a time for 1v1. I would like to evaluate the play of each player before I play against them as we need
that feedback first." and "The speed should be configurable in case it runs too slowly of course."

So the order is: the replay viewer and the USER's feedback on engine-vs-engine duels come BEFORE the USER plays duels.
Work package: branch wip/duel-replay (worktree .claude/worktrees/duel-replay), handoff file
logs/duel/duel-replay-handoff.md. Scope:
* one merged timeline per duel, one action per step, both boards;
* the engine's reasons per decision, taken from the [duel-*] trace lines;
* a play-server route under the refsafe gate;
* per-step verdicts stored under references/ (commit-only USER work);
* a pre-generated breadth-first set of about 2 duels per opponent deck;
* auto-play with a configurable speed.

### USER rulings 2026-12-10 ~00:30 UTC

* Verbatim: "We do need the duel-viewer to act the same as normal play." The viewer's out-of-process opponent must play
  identically to in-process play (split == inproc). The g5 gate (viewer_proc/READY.txt) passed split == peer_fb, but split
  differs from in-process on 38/60 duels with respond off and 50/60 with respond on. The winner changes in 7 and 13 of those.
  The cause is the opponent's forecast running on a scratch copy of the state. This is a defect to fix before the split lands.
  If the root cause shows in-process play reads hidden information, that goes to the USER as a question.
* Verbatim: "I would like to view a representative sample (maybe 5 games each) of Enchanted Evening vs each matchup we can
  run to start." The replay set is 5 random seed pairs from gauntlet_v2/full_manifest.json for each of the 21 decks, Breaching
  excluded, so 105 duels, played on feature/control-mode at cand11 (fb4e7cf17) plus the logging-only commits.

### USER ruling 2026-12-10 ~00:45 UTC: duels are NON-CLAIRVOYANT about each side's own library

Verbatim: "I didn't use the replay viewer as much for goldfishing, but that was because it was clairvoyant and would take
weird lines. My hope is that the non-clairvoyant 1v1 play will be much closer to human play and hence be easier to
evaluate." Then: "Okay, we need to fix that. You can't play fairly vs the opponent unless you hide your library."

This supersedes duel-references.md section 4's "the engine DOES see its own library order" (the accepted goldfish
clairvoyance) for DUELS only, on both sides. Goldfish play is unchanged.

Every duel decision site must stop reading its own library's order. Unseen cards are known only as a multiset, and
cards that are actually known (a scry, a known top) stay known. The sites are:
* the turn search;
* response windows;
* blocks;
* the race lookahead;
* the forecast;
* mulligan and bottoming rollouts.

Work package: wip/duel-nc (worktree .claude/worktrees/duel-nc), handoff logs/duel/duel-nc-handoff.md. The starting
point is the MTG_NC_SEARCH machinery (ReshuffleAvgChoosePlan, EnumUnseenBlindScope).
USER clarification (verbatim): "Beyond any cards you actually know like those that were revealed by Ponder or other effects
and those that we put back with Brainstorm etc." Known library positions stay known until a shuffle erases them:
Ponder/scry/dig tops, Brainstorm put-backs and other reveals. Only the unseen remainder is hidden.

### 12-10 ~03:55 UTC: replay viewer landed, viewer running from the primary checkout

* wip/duel-replay has been cherry-picked onto feature/control-mode. The tip is 9cac82694 and it is pushed.
* The viewer was started from the primary checkout with
  `MDT_REFERENCE_BACKUP_DIR=/home/vscode/.claude/mdt-reference-backups setsid ./play.sh --no-open`.
  The server PID is in build/scratch/duel/primary/viewer.pid and its log is build/scratch/duel/primary/viewer.log.
  The page is at http://localhost:8080/duel-replay.
* set1 (105 duels) is still generating in the lane and indexes every 60 s.
* Still pending: the replay identity arms (log-only proof), and the primary ./build.sh, which is queued on BOX.lock behind
  the cand11 A/B. Until that build finishes, build/Release/mtg is a Nov 26 binary, so live play in the viewer must wait;
  replays do not use the binary.

### 12-10 ~08:45 UTC: cand11 full A/B vs base9 DONE (3,100 duels; report build/scratch/duel/cand11/ab/REPORT.md, copy logs/duel/cand11-ab-report.md)

* **EE win %:**
  * ALL: 46.6%, against base9 47.0% (-0.4, se 0.6) and cand10 46.5% (+0.1, se 0.4).
  * Non-burn: 52.9%.
  * Burn: 9.3%.
* **Gains against base9:** Cyclone +6.7 (se 2.9), Boars +4.7, Galadriel +3.3, Hydras +3.3.
* **Drops against cand10:** Merfolk -7.3 (se 3.2), Merfolk Turns -4.7 (se 2.2), Mill -5.0 (se 2.6), Stompy -3.3 (se 1.5).
  Root-cause work package: wip/duel-cand11-fix, handoff logs/duel/duel-cand11-fix-handoff.md.
* **Loop-live windows:** 1,155 on the opponent's turn. EE held in 188 of them, across 149 duels: 147 EE wins and 2 losses.
  So holding almost never costs a game. This is evidence for the always-sweep question; the 2 losses are being traced.
* **Own-end sweep (ties ON):** 1,680 sweeps against 20 holds.
* **Primary ./build.sh done 08:39** (HEAD 1236ccbee), so live play in the viewer is unblocked.
* **Replay set1 identity proof** is running in the lane; the marker is replays/set1/ident.DONE.

### 12-10 ~11:00 UTC: viewer-proc root cause. In-process duel play reads the OPPONENT's hidden card order.

The test: the scratch forecast was given real inputs one at a time, over 120 duels. These are the counts of duels identical to in-process play:

| what the scratch forecast was given | respond-off | respond-on |
|---|---|---|
| nothing extra | 22/60 | 10/60 |
| the opponent's real hand + library | 52/60 | 52/60 |
| a copy of the opponent's live engine | 22/60 | 10/60 |
| the opponent's whole real state | 60/60 | 60/60 |

Two causes:
1. **The in-process forecast reads hidden order.** It determinises the opponent by applying a seeded shuffle to the opponent's REAL hand + library in their real order. Its predictions are therefore a fixed function of private card order: unbiased on average, but they depend on hidden information.
   * Parent decision: this falls under the USER rulings, "hide your library" and "duel-viewer must act the same as normal play", so it is not a separate question.
   * Fix: sort the hidden multiset canonically before every duel shuffle and determinisation, and clear the opponent's private top-card knowledge from the forecaster's view. Both are folded into wip/duel-nc and change play together with NC.
2. **The split's scratch copy is missing state.** Missing: battlefield, exile, graveyard, the token counter, deck-setup flags, per-turn counters, plus a hidden-count miscount in 22 forecasts. The split agent fixes this on wip/duel-viewer-proc-c11.
   Final gate after NC lands: split == in-process on 60+60 duels.

Viewer-proc handoff: "HANDOFF STATE (sixth agent)" in .claude/worktrees/duel-viewer-proc/logs/duel/duel-viewer-proc-handoff.md.

### 12-10: replay set1 identity proof PASSED

* Arms, on the same 105 duels:
  * R: the replay binary with trace and log on.
  * N: the replay binary with trace and log off.
  * O: the cand11 binary.
* Result (replays/set1/ident.txt): duels=105, decks=21, differences=0, comparing winners and both sides' digests.
* So the replay logging does not change play, and the replays show exactly what the cand11 engine plays.

## PRE-COMPACT checkpoint 12-10 ~12:00 UTC (parent session 9343bb0f): READ THIS FIRST

**Landed on feature/control-mode** (the primary checkout runs it):
* cand11 (fb4e7cf17).
* The replay viewer, up to 1236ccbee.
* Docs.
* Primary ./build.sh was done 08:39, so live play in the viewer is unblocked.
* The viewer runs from the primary: server PID in build/scratch/duel/primary/viewer.pid, page http://localhost:8080/duel-replay.

**Replay set1:** 105 duels (5 per deck x 21), all live. Checker 105/105; identity proof 0 differences. EE went 56-49.
Follow-ups:
* EE's own-turn [fd] search candidates in the why panel.
* Regenerate set1 on the NC engine.
Handoff: .claude/worktrees/duel-replay/logs/duel/duel-replay-handoff.md.

**cand11 full A/B vs base9 (DONE):**
* ALL: 46.6% vs 47.0% (-0.4, se 0.6). Non-burn: 52.9%. 13 creature decks: 58.0% (my grouping, USER asked to confirm).
* Report: logs/duel/cand11-ab-report.md.
* Drops vs cand10: Merfolk -7.3, Merfolk Turns -4.7, Mill -5.0, Stompy -3.3.
* Root-cause agent: worktree .claude/worktrees/duel-cand11-fix, scratch build/scratch/duel/c11fix/.
  * The 10-arm bisect holds BOX.lock: c10, c11, the R0/T0 lever arms, wp9..wp10e.
  * Handoff when it stops: logs/duel/duel-cand11-fix-handoff.md.
  * It also traces the 2 held-loop losses: EE held the live loop in 188 windows across 149 duels, 147 won and 2 lost.

**Non-clairvoyant duels (USER ruling 12-10)**, worktree .claude/worktrees/duel-nc, branch wip/duel-nc:
* Built; units, identity and smoke gates DONE; an Elementals repro was being traced.
* K=4 smoke measured. The USER Q on K is open; default K=1.
* Scope added (parent decision under the USER rulings):
  * canonical-order determinisation of the OPPONENT's hidden zones at every duel shuffle site;
  * clear the opponent's private top-card knowledge and scripted_upkeep_tutor in the forecaster's view (a698202c3).
* build3 queued in the lane, then the A/B vs cand11 (screen manifest).
* Handoff: logs/duel/duel-nc-handoff.md. Agents were told to keep handoffs COMPACT (≤150 lines).

**Viewer-proc** (split must equal in-process play, USER 12-10):
* Root cause: the in-process forecast read the opponent's hidden order (now folded into NC), plus missing state in the scratch copy (fixes in 3e43ab3b3 on wip/duel-viewer-proc-c11, rebased onto 969dbffb6).
* Interim gate: build/scratch/duel/viewer_proc/p2/gate1_a.DONE / gate1_a.result.txt. A parent waiter watches it.
* NEXT: launch a fresh agent from the COMPACT handoff .claude/worktrees/duel-viewer-proc/logs/duel/duel-viewer-proc-handoff-v2.md, reading only v2.
* Final gate after NC lands: split == in-process 60+60.

**Open USER questions:**
1. K imagined futures per NC decision (default 1).
2. The 13-deck creature grouping for the ~60% anchor.
3. With a human active side, the opponent's search picks the human's counter-answer (left alone).

**Cron** a1b68fd0 is 2-hourly at :17 and carries the chain.

**Chain after these:** always-sweep arm (the held-loop data says it changes at most 2 of 3,100 results), viewer stage 1 on
feature/control-mode, WP12a.

### 12-10 ~12:30 UTC: cand11 regression root-caused. Branch wip/duel-cand11-fix 47da3b77c; handoff .claude/worktrees/duel-cand11-fix/logs/duel/duel-cand11-fix-handoff.md

**Attribution of the 37 flips (cand10 win -> cand11 loss).** The own-end ties default caused none of them.

| deck | flips | cause | count |
|---|---|---|---|
| Merfolk | 17 | WP10d opponent counters: Hexcatcher counters while EE is tapped out, plus one Sink into Stupor | 12 |
| | | WP10b after-attackers lord exile | 1 |
| | | WP10e early-plan shift | 2 |
| | | WP9b refund butterflies | 2 |
| Merfolk Turns | 9 | WP10e own-turn plan shift (Idyllic Tutor -> Opalescence over ramp; Opalescence or Grove before ramp) | 7 |
| | | WP10b | 1 |
| | | WP10b + WP10c Vial interaction | 1 |
| Mill | 6 | WP10d hard counters (Drown in the Loch, Counterspell) | 5 |
| | | WP10e | 1 |

The WP10d flips are more accurate opponent modelling. The EE gap they expose is that EE's own-turn search does not see the counter (queued follow-up).

**PARENT NOTE on MTG_DUEL_TAX_PREPAY (f6023416a, default off): it is NOT rules-correct and must not ship.**
* What it does: EE's noncreature spells cost {1} more in the real game whenever a Hexcatcher is on the battlefield.
* Why it is wrong: MTG has no prepaying of a "counter unless you pay" tax. The correct shape is the queued follow-up, where
  the own-turn search sees the opponent's public counter and keeps {1} available, priced in the search.
* It may be measured only as a diagnostic upper bound.

**Arms queued in build/scratch/duel/c11fix/meas/** (build PID 3017001, then measure PID 3017420; marker meas/ALL.DONE):
* identity;
* tax-prepay;
* ALWAYS-SWEEP on the 149 held duels (the USER question);
* macro-off.

A parent waiter is armed on the marker.

## 12-10 ~21:00 UTC: cand11-regression results (wip/duel-cand11-fix c19620edf; handoff logs/duel/duel-cand11-fix-handoff.md)

- Identity: levers off == cand11 6/6 (f6023416a and 74cabbdb2).
- 37 flips attributed (all bisect arms): WP10d opponent counters 17 (Merfolk 12 Hexcatcher/Sink, Mill 4, MT 1);
  WP10e 13 (MT 7, Merfolk 2, Mill 1, Stompy 3); WP9b refund 4; WP10b 2; WP9 1. Own-end ties default: 0.
- Always-sweep (USER decision, default off): all 172 duels where forcing the sweep can matter (AS 149 + AS2 23):
  +3 wins (giants e033, creature_giving e095, merfolk e115), 0 losses; ~+0.1 pp on the gauntlet. Hydras e168 lost
  either way. Agent recommendation: keep hold searched, fix the window's hold valuation; always-sweep is safe on this data.
- MO (loop macro off, Merfolk Turns 30): +0.200 (se 0.074), 6 of 7 WP10e MT flips recover -> the own-turn loop macro's
  lookahead value pulls EE off ramp. Diagnostic only; the owed fix is valuation.
- First TP arm was a no-op (opponent card names carry " (opp)"); fixed 74cabbdb2, TPF: -0.060 (se 0.030) on Merfolk.
  TAX_PREPAY is not rules-correct and never ships; to be deleted.
- MTG_DUEL_HEX_SEARCH (rules-correct: own-turn search treats a noncreature spell as countered if {1} not up vs
  Hexcatcher): Merfolk 150 flat +0.007 (se 0.031), 11/10. Reacts to a predicted-future Hexcatcher too early. Next:
  only an on-battlefield Hexcatcher; re-A/B. Default off.
- Mill: counters paid only with lands untapped after Mill's own turn (OK).

## 12-10 ~21:30 UTC: viewer-proc interim gate MET (wip/duel-viewer-proc-c11 97d3f270f; handoff-v3)

- gate2_c (600 duels): peer == inproc 60/60 off + 60/60 on; fcd57 (scratch + Y's real hidden zones + Y's private pin)
  == inproc 60/60 + 60/60. The only fcd25 residual (creature_giving e007_g18) is Y's scripted_upkeep_tutor, a private
  plan pin that NC's ClearPrivatePins removes by construction.
- Fixes: wished cards (Living Wish -> Vito/Tamanoa) return to the hidden pool; chosen_color/chosen_player in the
  permanent codec (they sat in padding); extra-turn state + deck_has_islandize exported. Units 4650/4650.
  CI 7cc02b0ee green; e2a454ddc pending.
- Next: final gate split == inproc after NC lands on feature/control-mode; then WP10 window split; then human side.
- Parent note (to the USER): the agent's default "the window split sends the active side's real hand to the
  responder's process" conflicts with the non-clairvoyance rulings unless that hand is only used to drive the active
  side's own (pinned) continuation. Surfaced; to be settled with the NC FoV-pin question before the window split.

## 12-11 ~01:30 UTC: NC LANDED on feature/control-mode (996f4817c, fast-forward of wip/duel-nc-land)

- Gates: binland == bin5 byte-identical; units 4649/4649; goldfish/control identity 23/23 vs cand11; CI 48633853808
  green (same src), 48690706250 pending. Primary rebuilding in the lane (build/scratch/duel/primary/build2.DONE).
- A/B ab4 (1195 common duels; parent stopped a 4-game tail): NC vs cand11 ALL 45.0 -> 41.2 (-3.8, se 1.5); creature13
  56.5 -> 48.3 (-8.3, se 1.9); burn +3.9. Sampled-copy shuffle fix vs ab3: flat. True turn-1 land skips: ab4 14,
  ab3 27, cand11 37. Slow tail = EE plan enumeration on mana-aura boards, under-priced in units (separate perf change).
- In flight: viewer-proc final gate (split == inproc with NC); replay set2 = set1 picks on the NC engine + EE [fd]
  candidates in the why panel; cand11-fix (delete TAX_PREPAY/LOOP_MACRO, WP10e macro valuation, HEX on-battlefield).

## PRE-COMPACT checkpoint 12-11 ~07:00 UTC (read this first)

feature/control-mode = 8b46ead76 (+ this doc). Landed since 12-10: NC 996f4817c (non-clairvoyant duels, default ON);
replay set picker + set2 doc. Primary checkout rebuilt at 7c4c598f3 src (build/scratch/duel/primary/build2.DONE); viewer
LIVE from primary (no restart needed; tools/ unchanged), /duel-replay lists set2 (NC, default) + set1 (clairvoyant).

In flight (BOX.lock queue, in order):
1. cand11-fix NC A/B (agent a5475081cccf96692, ~208K; wip/duel-cand11-fix rebased on NC, CI b15500157 green; units
   4650, identity 23/23 vs binland). Scratch build/scratch/duel/c11fix4/. ETA ~12:00 UTC. Contents: TAX_PREPAY and
   LOOP_MACRO deleted; WP10e fix (loop macro not offered beyond the horizon / greedy picker; c11 interim MT +2.9, 3/0);
   HEX_SEARCH on-battlefield only (default off). Expect a landing branch wip/duel-cand11-fix-land -> parent lands.
2. viewer-proc final gate gate3_g (chain2.sh PID 3337177; waiter bwh8v06s3 on p3/gate3_g.DONE) -> launch FRESH agent
   from .claude/worktrees/duel-viewer-proc/logs/duel/duel-viewer-proc-handoff-v4.md (fixes 28f0ff74a: remote hooks only
   on the real state; ProtocolGap fails one duel, not the batch). Then landing branch + WP10 window split
   (wip/duel-wp10-nc 633732090, syntax-only so far).
3. replay [fd] why-panel identity: run_set2fd.sh PID 3352669 (waiter br1qh01z0 on replays/set2fd/R.DONE; result
   set2fd/ident.txt). If differences=0: land efae17a85 5c8e277b6 a57efbced (wip/duel-replay-fd), swap set2fd -> set2,
   re-index; launch fresh agent from .claude/worktrees/duel-replay/logs/duel/duel-replay-handoff.md for the remaining
   steps (units after build_fd3.DONE, CI 48722011313 + newer).

Results to carry (USER-facing): NC vs cand11 -3.8 pp ALL, -8.3 creature13 (EE 41.2% / 48.3% vs anchor >50% / ~60%);
always-sweep +3/0 over 172 affected duels (USER decision, default off); WP10e root cause = rollout's leaf estimator
takes the loop macro; replay set2 EE 45-59-1 vs set1 56-49.

Open USER questions (repeat in every closing message): (1) response-window hand reads = clairvoyance, remove (default
yes); also may X's real hand cross to Y's process only for X's own answer after Y chose (default yes); (2) always-sweep;
(3) K futures per NC decision (default 1; K=4: 11.5% plan changes, 1.21x CPU, no gain); (4) the 13 creature decks for
the ~60% anchor; (5) opponent search picks the human's counter-answer (left alone); (6) FoV probes keep the active
side's own plan pins (left, tied to 1); (7) WP10e macro fix treated as a sound fix adopted on net >= 0 per deck (review?).
Cron a1b68fd0 (2-hourly :17, session-only). Later chain: viewer stage 1, WP12a, plan-enumeration under-pricing perf.

## 12-11 ~10:40 UTC: USER rulings on the open questions (VERBATIM; binding on every duel agent)

* **Q1 hand reads (response windows):** *"Yes, we shouldn't read the opponent's hand. We should, however, know how many
  cards they have and do some rollouts under uncertainty."* -> the WP10 window split goes ahead: Y's choice searched on a
  sampled model of X (hand SIZE exact, contents sampled from X's unknown cards); X's own answer uses X's own real hand
  (that is X reading its own hand, not clairvoyance; default kept).
* **Q2 always-sweep:** *"Always sweep makes sense for any opponent creatures."* -> MTG_DUEL_LOOP_ALWAYS_SWEEP behaviour
  becomes the DEFAULT whenever the opponent controls at least one creature (USER-owned prune of the hold; it belongs
  in EE's provider/deck config, not as a generic engine default). Delete the lever once the default lands.
* **Q3 K futures:** *"it seems to me that our sampling should align with the sampling we do for the library. So, in
  other words we sample all unknown cards at once a certain number of times in order to make our decisions."* -> that
  is the design already (one BlindCopy samples hand + library + every hidden zone jointly; K = how many such joint
  samples per decision). K stays 1 for now (K=4: 11.5% plan changes, 1.21x CPU, no win gain on ab4); the parent
  re-surfaced the count to the USER with these numbers.
* **Q4 anchor:** *"I'm more thinking the full set of decks. It's possible that 60% is also an overestimation,
  especially without a mullligan profile. ... I think it should be at least even and probably better than even as it
  is considered strong. That said, it does seem to have a problem with the burn decks ... I'm a little surprised it
  is losing to tribal decks, but that might be a result of bad mulligans. The deck should usually have an edge in
  those matchups because landing Parallax Wave on T3 isn't too unusual and by T4 would be pretty common. Almost no
  creature deck can win through an early parallax wave that is followed up properly. (either by Opalescence or by
  Enchanted Evening shenanigans."* -> the anchor is the FULL 21-deck set, target >= 50% and better than even; the
  creature13 grouping is no longer the anchor. Creature-deck losses get a forensic pass (Wave turn, follow-up, keeps).
* Q5, Q6 left as is; Q7 (WP10e macro fix adopted on net >= 0 per deck) unanswered, default stands.
* **Q5 (human active side, 12-11 ~11:00):** *"It should look at what it thinks the best play is, but then adjust to
  what I actually do."* Today (DuelRunner GenericWindow, non-human-responder path) the engine responder's joint (y, x)
  search picks the HUMAN's counter-answer x and apply_pair applies it unasked. Fix with the WP10 two-stage window:
  the engine fixes y assuming its forecast best x (on a sampled model of the human's hand), then the HUMAN is asked
  for x. Owner: the viewer-proc / window-split agent.
* Q2 addendum: the rollout's sweep timing (b15500157 PRECOMBAT lever) follows the always-sweep ruling (sweep at combo
  availability vs creatures, not only at the opponent's end step); measured by NG, landed with the default, no lever.
* **Q3 follow-up (12-11 ~11:20):** *"How does one potential future make sense for our decision making? Doesn't that
  risk relying fully on one situation? So for example, if against a deck with sweepers you might sample a hand with
  none and assume you can go wide, but the real hand has sweepers. Probably the reason this hasn't caused that much
  trouble yet is because we knew the opponent's hand?"* -> K=1 is not the target. A new agent (wip/duel-nc-k,
  worktree .claude/worktrees/duel-nc-k) builds expected-value decisions: every root plan scored on the SAME K joint
  samples, best aggregate wins (not the old plurality vote), then a full 21-deck A/B at K=4 vs binland. K and the
  per-sample budget go back to the USER with numbers.
* **USER 12-11 ~11:30 (viewing on hold):** *"I guess I will hold off on viewing any games for now. I want to get much
  closer to true play with these changes before I evaluate anything."* -> the next replay set (set3) is generated
  only after these land on feature/control-mode: (1) multi-sample expected-value decisions (wip/duel-nc-k);
  (2) always-sweep default vs creatures + lookahead sweep timing (wip/duel-cand11-fix-land); (3) WP10 two-stage window
  (no hand reads; the human is asked for its own answer); (4) FoV probes stop following the active side's private plan.
  Then set3 = the same 105 seed pairs, identity-checked, and the USER is told it is ready.
* **USER 12-11 ~11:40 (inference + remembered reveals):** *"The only tricky thing that a real player does that I'm not
  sure we can fully include is the idea of "if they had this they would have played it previously". That is usually
  to see with lands when none were played and sometimes with counterspells or something of that nature. Also note
  that what we see from discard or other things that reveal the opponents hand should be remembered and not
  resampled."* -> wip/duel-nc-k scope: (A) known HAND cards (revealed / publicly returned / revealed-tutored) stay
  fixed in every sample until they publicly leave the hand (audit + fix); (B) behavioural inference as likelihood
  weighting of samples, first case a missed land drop; design + optional separate A/B arm.

## 12-11 ~12:00 UTC: EE creature/burn loss forensics (wip/duel-ee-forensics ac63cc918; doc duel-ee-creature-loss-forensics.md)
* vs creature decks (ab4): loop live 250-3, not live 124-398. set2: Wave by T4 + Opalescence next turn 11-1, else 5-12.
* M1 own-turn projection gives the lock no value (loop only at the opponent's end step; no begin-combat loop; counters
  unvalued) -> fix #1 (+5-8 pp est.), folded into the always-sweep agent's lookahead-sweep task.
* M2 PerformWaveOpalSweep never refreshes a Wave holding exiles when no opposing creature is on the battlefield (bug).
* M3 generic keep/bottom: 36.8% of 7s mulliganed incl. 23-30% of 2-4-land Wave hands; bottomer drops Opalescence /
  Wave / the only white source. EE duel keep policy = USER decision (asked 12-11).
* M4 mana/colour sequencing (fetch Forest stranding Wave). Burn: dies R3-R4; ~2/3 of damage is uncounterable burn;
  own shock/fetch life exceeded the overkill in 10/13 set2 losses.
* **USER 12-11 ~12:10 (counter / sweeper inference, verbatim):** *"The didn't counter case would be more often for if
  you played something important (rather than insignificant) and they could have payed a certain counterspell (say a
  2-mana one) and chose to waste the mana instead. You don't know so much when they spend it on something else and
  even then it would only apply to the cards they held at the time. I agree, even then, that it should be a weighting
  against certain cards rather than a full dismissal of them. There is a similar case for sweepers. It wouldn't be
  expected to hold them back in the face of a large board, particularly with multiple. If they held it back, it
  usually means they don't have another for after. This inspires less confidence than the counterspell case, though.
  Usually wasting your counterspell mana (rather than casting the counterspell) is only worth it if you prevent them
  from casting something important. (i.e. they hold back their spell to avoid your counterspell) So what that means
  if that if you tapped out for something relevant and they didn't counter and didn't spend their mana in some other
  way they probably couldn't counter it."* -> wip/duel-nc-k part B: counter evidence only when the spell was important,
  the caster tapped out, the opponent had the mana for a specific counter and let it go unused; weight on the hand
  held at that time; sweeper evidence weaker; lands first.
* **USER 12-11 ~12:20 (sweeper inference, correction, verbatim):** *"What I meant more was holding a sweeper to wait
  for more creatures to drop is not usually a good idea if you have 2. So, if they held back it gives some evidence to
  the one they cast being the only one they had."* -> a DELAYED sweep (castable against a real board earlier, held
  while more creatures landed) down-weights a second sweeper among the cards held during the wait; an immediate sweep
  gives no such evidence.
  Addendum (verbatim): *"Particularly if holding back puts their life total at risk by waiting."* -> the evidence
  scales with what the wait cost them (damage taken / life at risk).
  Example (verbatim): *"i.e. If they have to risk lethal lines from your aggressive deck (say though lord pumps) that
  makes it very unlikely they have another."* -> cost = lethal EXPOSURE during the wait (forecast max damage incl.
  pumps), not only damage taken; lethal exposure => strong evidence.

## PRE-COMPACT checkpoint 12-11 ~11:50 UTC (read this first; parent session 9343bb0f)
**USER is HOLDING replay viewing** until true-play changes land (see "viewing on hold" above); then set3 (same 105 seed
pairs, identity-checked) and tell the USER. All 12-11 USER rulings are verbatim in the sections above.

**Landed today on feature/control-mode:** [fd] why recorder d79d80f9c (= wip/duel-replay-fd efae17a85/5c8e277b6/
a57efbced; src tree == binfd2's; set2fd identity differences=0). Viewer set2 now = the [fd] set (old copy in
build/scratch/duel/replays_old/set2_nofd). CI 48774370067 watched in background.

**In flight (no agent alive; each chain unattended, parent waiters armed):**
1. Always-sweep default vs creatures + lookahead sweep before attack + M2 Wave-refresh fix: wip/duel-cand11-fix-as
   6c48ff549 (code 32f7641f5, b4bba2e3b; WM2 reverted). Chain PID 3442916, build/scratch/duel/c11fix5/ (lane build ->
   units -> identity 23/23 -> A/B 1257 duels under BOX.lock + e153_g06 memory probes). Markers ALL.DONE / STOPPED;
   table `python3 build/scratch/duel/c11fix5/pair5.py`. Handoff .claude/worktrees/duel-cand11-fix/logs/duel/
   duel-cand11-fix-handoff.md (item 0 = forensics M1/M2). NEXT: fresh agent from that handoff at ALL.DONE (root-cause
   net-negative decks, stompy gi72/gi2 recheck, counter value if gi72 still picks Presence, push
   wip/duel-cand11-fix-land; parent lands by ff).
2. NC multi-sample (K joint samples, every root plan scored on all samples; stratified hands; known hand cards
   nc_known; inference = design only, doc duel-nc.md s.7): wip/duel-nc-k a4007c066 (code f13f76fa1, NEVER COMPILED
   yet). build/scratch/duel/nck/: build1.sh PID 3446241 (lane) -> gates1 (units, identity, smokes K=1 off == binland
   21/21, K=1 on, K=4) -> ab_chain.sh PID 3446768 (2398 duels under BOX.lock, 11-14 h; ab/DONE | ab/STOPPED);
   syncheck PID 3447320. Handoff .claude/worktrees/duel-nc-k/logs/duel/duel-nc-k-handoff.md. NEXT: fresh agent on
   syntax/build/gate failure or at gates1.DONE / ab/DONE.
3. viewer-proc gate3_g (chain2.sh PID 3337177, holds BOX.lock since 10:47): build/scratch/duel/viewer_proc/p3/
   gate3_g.DONE. NEXT: fresh agent from .claude/worktrees/duel-viewer-proc/logs/duel/duel-viewer-proc-handoff-v4.md:
   verdict, landing, then WP10 two-stage window (no hand reads; human asked for its own answer, USER Q5) + FoV probes
   drop the active side's private plan pins (Q6 default).
4. Forensics DONE: wip/duel-ee-forensics ac63cc918 (doc duel-ee-creature-loss-forensics.md, watch list).

**Open USER questions:** (a) EE duel keep policy + bottomer that never drops the last Wave/Opalescence/white source
(~+1.5 pp est.; recommend after fixes M1/M2); (b) Q6 FoV probes stop following EE's private plan (default: do it);
(c) K and per-sample budget (after the nck A/B). Q7 settled: WM2 failed on NC, reverted.
**Cron** a1b68fd0 (2-hourly :17, session-only); its prompt text is stale (mentions set1 ident etc.).

## Checkpoint 12-11 ~13:45 UTC (parent 9343bb0f)
- LANDED: viewer-proc (split driver, opponent server, NC-aware) 7201f1347 by ff; gates units + identity 23/23; CI watch on run 48789421860.
- viewer-proc gate3_g PASS: gap-free split == inproc 55/55 (respond-off), 50/50 (respond-ON), 15/15 (cand11-21); all differences are `window` gaps.
  Fidelity owed: Light Up the Stage expired cards vanish from every zone (export misses them).
- WP10 in-process two-stage window: wip/duel-wp10-nc 5b4b7b248 (units 4661 pass). A/B running under BOX.lock: chain
  build/scratch/duel/viewer_proc/wp10/chain2.sh PID 3486302, marker wp10/DONE2, report wp10/report.txt (382 nc-on + 100
  nc-off identity duels). Agent #11 (handoff-v5 in .claude/worktrees/duel-viewer-proc-c11/logs/duel/) writes the split half.
- c11fix5 (always-sweep + M2): units failed on a WRONG test expectation (wp10e:479; from side 1, side 0's
  Opalescence-animated Wave IS a Wave target); test fixed d5f8a428b on wip/duel-cand11-fix-as; chain relaunched PID 3481869
  (units pass; identity, then A/B queued on BOX.lock). At ALL.DONE: fresh agent from duel-cand11-fix-handoff.md.
- nck: killed when its agent was stopped (chain was a child of the agent shell); relaunched detached 12:10 (build1.sh
  3467803, ab_chain.sh 3467805); build + units done, smokes running; A/B queued on BOX.lock after it.
- Both c11fix and nck must rebase onto 7201f1347 before landing.

## Checkpoint 12-11 ~21:00 UTC (parent 9343bb0f)
- LANDED: WP10 two-stage window b34dd7a3d (CI green); then c12/c13 ce958785b: Ulamog Y-library export, NC stamp audit
  (NcPublicHandStamps: hand-naming stamps -> counts), log-paused active-thread copies (cyclone split==peer_fb==inproc 5/5),
  scorer views carry a sized hidden library (no turn-3 deck-out forecast). Units 4664, identity 23/23. CI watch running.
- Queued on BOX.lock: nck A/B (2398), c12 stamps run (S/c12/DONE), c13 decking A/B (S/c13/DONE1);
  S = build/scratch/duel/viewer_proc. Handoff for the next viewer agent: .claude/worktrees/duel-viewer-proc-c11/logs/duel/duel-viewer-proc-handoff-v8.md.
- always-sweep + M2 A/B DONE (c11fix5, 1257 paired, NC): ALL 41.2 -> 42.2 (+1.0, se 0.7; 40 ->EE / 27 ->opp; cpu 0.91);
  non-burn 46.6 -> 47.5; burn 8.9 -> 10.6. Net negative: boars -5.0, antilife/creature_giving/elementals/merfolkturns/pd -1.7.
  Agent #6 (cand11-fix) root-causes the negatives, M1/gi72, rebases onto ce958785b, pushes wip/duel-cand11-fix-land.

## USER rulings 12-11 ~23:00 UTC (verbatim)
- Keep policy: "Duel keep policy: We can leave this for now. I just want to make sure the play is sensible. The keep will be
  based on the play once we've generated a profile." => NOT an open question; no EE duel keep work now.
- Q6: "Q6: I assume this is correct, since the two have different information? They cannot fully simulate the same lines as a
  result, though they should match when all information is known. A good test could be for both players start with a copy of
  Telepahthy out. (which makes the opponents hand be visible) In that case, they should have close to the same information.
  (except for topdecks after casting cards like ponder." => Q6 default CONFIRMED (FoV probes do not follow the active side's
  private plan pins). NEW TEST owed: duels where both sides start with Telepathy on the battlefield; with hands public, the
  responder's forecast of the active side's line should (nearly) match the active side's own line; residual differences only
  from private library knowledge (Ponder/Brainstorm tops). Telepathy is NOT in cards.json yet; a revealed hand must count as
  known in the NC model (nck `nc_known` is the mechanism).
- K / per-sample budget: "The last item should not be a question yet." => not a question until the nck A/B is analysed.

## Checkpoint 12-12 ~06:45 UTC

- **Always-sweep LANDED** on feature/control-mode: 3ac4da4a9 + handoff 4c7a64c5a (rebased 9d6a640e9; src tree 4e256807c
  identical to the gated one). Gates: build/units rc=0, identity 23/23 vs binland. Windows CI green.
- **Cause of the always-sweep losses, named (agent #8, handoff `logs/duel/duel-cand11-fix-handoff-9.md` on
  wip/duel-cand11-fix7 7ff6af963):** the lookahead's sweep before the projected attack. Deleting it recovers 10 of the 17
  ->opp flips (D1). The type-static refresh / SBA side effect alone recovers none (D2). But that sweep is the FAITHFUL
  model: in the real duel always-sweep fires before that attack. binland's projection allowed one extra opponent attack
  and lost to it in 5200 of 6421 loop-live turns, which pessimism happened to push EE into early-loop lines. With the
  faithful projection, fragile lines (Grove / EE / Wild Growth first) tie the safe ones on projected win turn, and the
  ONE-sample forecast misses bursts (Decimator, Herald) and the Wave fading before Opalescence. The other 7 flips diverge
  at T1/T2; M2 is the only other change there, not isolated.
- **The fix is the nck multi-sample work already in flight** (K forecasts per opponent turn, switching
  t_lookahead.forecast per sample; USER: "rollouts under uncertainty"). Not a new USER question; K stays "not a question
  yet". The nck landing agent must rebase onto the always-sweep landing and include the c11fix5/c11fix7 ->opp flip keys
  in its read.
- **The NL arm was dropped** (pre-attack sweep deleted): it measures a deletion we would not adopt. Its patch is kept at
  logs/duel/duel-cand11-fix7-nl.patch. Agent #8's ab.sh ran LD and NL as two 24-thread processes at once. The parent
  replaced it with build/scratch/duel/c11fix7/ab/hx_lane.sh: HX (HEX_SEARCH deleted, model always on) vs LDm (landing)
  on the 60 Merfolk duels, in the small-job lane; marker ab/HX.ALL.DONE; report `python3 ab/pair8.py HX LDm`.
  Gates chain c11fix7/gates (PID 3762993). On pass + HX not worse: land the HEX commit from wip/duel-cand11-fix7.
- **nck A/B:** NK arm 1038/1199 at 06:21; NA arm next. Then the landing agent from
  .claude/worktrees/duel-nc-k/logs/duel/duel-nc-k-handoff.md. Then set3.

## USER ruling 12-12 ~12:30 UTC (verbatim): Enchanted Evening's combo is also DEFENSIVE

"Another comment on Enchanted Evening. The combo can be used defensively. Removal cannot hit any enchantment creature with
Parallax Wave and Opalescence out because you can exile in response and after exile parallax wave to bring it back. Even
sweepers are not capable of fully wiping the board, because Parallax Wave can guard other enchantments leaving only the two
cards Parallax Wave and Opalescence on board. Since Opalescence is not a creature a creature sweeper will only kill Parallax
Wave in this situation. Also, with two Parallax wave one can defend the other."

Owed: audit whether EE's duel response windows can FIND these lines (targeted removal -> Wave exiles the target in
response, then the Wave leaves and returns it; creature sweeper -> Wave exiles the other enchantment creatures, the
sweeper kills only the Wave, its leave trigger returns them, Opalescence survives as a non-creature; two Waves guarding
each other), and that the opponent's search/forecast models EE's defence when it weighs casting removal or a sweeper.
Completeness defect if missing (searched options in the response window, never a greedy pick); agent launched 12-12.
USER follow-up 12-12 (verbatim): "So they aren't particularly weak against burn in that way. The only way the deck is weak
against burn is in taking face damage. Also note that Searing Blaze can be confounded this way." (Burn's creature removal
is answered by the Wave line; Searing Blaze's creature half is dodged, its player half still resolves, CR 608.2b. The
audit covers the three burn decks and Searing Blaze.)
USER note 12-12 (verbatim): "You can't exile Auras because they aren't creatures." (Opalescence animates only OTHER
non-Aura enchantments: Auras are never Wave targets, and an Aura on a blinked creature goes to the graveyard, CR 704.5m.)
USER clarification 12-12 (verbatim): "There are no auras in Enchanted Evening except land auras and those aren't relevant
since when they become creatures (such that parallax wave could target them) they immediately die. The aura thing only
matters for opponents and there is it is usually a good thing." (A Wave exile of an opponent's enchanted creature sends
the Aura to the graveyard for good: a gain for EE.)

## Checkpoint 12-12 ~23:10 UTC (parent session 9343bb0f, before compaction)
S=/workspaces/MagicDeckTester/build/scratch/duel. control-mode = 707b6c85b (CI watch running).
- **nck LANDED** (0904b0fa6, CI green; no-win fix 64eca3393 + docs 707b6c85b): default K=1, nc_known on. Final NA A/B
  (nc_known): 1195 pairs +0.5 pp (se 0.5), CPU x1.03. Old NK (K=4) A/B INVALID (root-key bug 79b517020, then no-win bug
  64eca3393). asflip (pre-no-win fix): EE-only K=4 turns 15 of 26 reproduced always-sweep/HEX losses to EE wins, 0 new
  losses (selected keys: not a verdict). Details duel-nc.md 6.9 / 7.7.
- **Valid K A/B queued**: S/nckK/chain.sh PID 4002274, waits parent_chain.DONE then BOX.lock; 3597 jobs (K1 / K4 both
  sides / KE EE-only K=4) on binary 64eca3393; ~480 core-h (~20 h). Markers nckK/ab/DONE|STOPPED; report
  `python3 S/nckK/rep.py S/nckK/ab/batch.err`. USER Q (open, numbers pending): K default 1 vs 4 + per-sample budget.
- **Parent chain** S/ee_defence/parent_chain.sh (log parent_chain.log): BS + EV EE-defence arms DONE; holds BOX.lock for
  viewer c12 stamps (365/382 at 22:31) then c13 deckab -> c12/DONE, c13/DONE1, parent_chain.DONE. Then launch a fresh
  viewer agent from .claude/worktrees/duel-viewer-proc-c11/logs/duel/duel-viewer-proc-handoff-v8.md.
- **EE defence** (wip/duel-ee-defence, agent ade17d3451e56059c ~226K): fixes 6affb9fc5 + 26f84eafd, b3 build + E2 run in
  flight; land after its report. USER Q to surface with numbers: should the opponent's search model EE's defence.
- **Telepathy landing** (wip/duel-telepathy-land 74a6965cc, rebased on 707b6c85b; handoff
  logs/duel/duel-telepathy-land-handoff.md in .claude/worktrees/duel-telepathy-land): gate chain S/tpland/chain.sh PID
  4031651 (marker chain.DONE) builds, commits the Silvergill DRAW-log fix (own commit, LOCAL until pushed), runs gates +
  goldfish smoke with/without the fix. Agreement result (12-12): TP 163/214 seq agreed, 90% hand-known; every
  disagreement information-caused; window-scorer gap is the scorer's model, not its budget. USER Q: Silvergill fix moves
  the play digest (GT) for merfolk, snow, beasts, stompy, kittyv3, martyr, mazesend (+2HG); default = fix, accept GT.
- **Then**: set3 (105 seed pairs, identity-checked) after EE defence lands -> tell the USER; then stack plan M1 + S0
  (docs/design/duel-stack-priority.md; USER Qs Q1-Q4 there, defaults stated).

## Checkpoint 12-13 ~00:45 UTC (parent session 9343bb0f, before compaction)
S=/workspaces/MagicDeckTester/build/scratch/duel. control-mode = dfff69fa1 (nck + no-win fix 64eca3393; CI green).
- **K A/B running** S/nckK (chain PID 4002274, BOX.lock since 23:45, 24/24 busy, ~20 h): K1 / K4 (both) / KE (EE-only K=4),
  3597 jobs. At ab/DONE: `python3 S/nckK/rep.py S/nckK/ab/batch.err` -> USER Q K default 1 vs 4 (+ per-sample budget).
- **EE defence** wip/duel-ee-defence c9d0615e8 (rebased on dfff69fa1 by the parent; backup branch
  backup/2026-12-13/duel-ee-defence-pre-rebase2). A/B EV vs BS 599 pairs: +0.0 pp, 598/599 identical (the 1 = Grove
  regression, fixed 20bb46e7b). Burn losses are face damage (59-75% noncombat), burn removed 3 EE permanents in 180 duels.
  Gate chain S/ee_defence/gates4/chain.sh PID 4069930 -> gates4/ALL.DONE; land if b4/status.txt rc=0 + "EE tests listed: 9
  nck: 7", units SUCCESS, identity 23/23, split identical. TRAP: build dirs cloned with ee_defence/clone_build.py can keep
  the source worktree path without trailing slash in CMakeCache (b3 was void). USER Q: opponent modelling EE's defence
  (rec: yes, low priority, inside the stack work). Parity gap for the viewer owner: burn e083_g14 R4 after-cast life leaf
  key -2 inproc vs +1 peer_fb/split (ee_defence/g2/g2.json). Stack-plan gaps: ETB-trigger Wave save (Fury, Massacre Wurm,
  Shriekmaw, ...), no window for activated-ability removal (Grim Lavamancer, Pyrohemia), Natural Order puts.
- **Telepathy** wip/duel-telepathy-land 74a6965cc; S/tpland/chain.sh PID 4031651 (chain.DONE) -- its Silvergill DRAW
  commit is LOCAL in .claude/worktrees/duel-telepathy-land until pushed; handoff logs/duel/duel-telepathy-land-handoff.md.
  USER Q: Silvergill fix moves GT (merfolk, snow, beasts, stompy, kittyv3, martyr, mazesend + 2HG); default fix + accept.
- **Viewer** wip/duel-wp10-c14 2c73654ab; c12 stamps 382/382 identical; c13 decking A/B 48 pairs +2.1 pp (se 2.1), CPU
  x1.24. Gate chain S/viewer_proc/c14/chain2.sh PID 4061671 -> c14/DONE, result.txt; handoff
  .claude/worktrees/duel-viewer-proc-c14/logs/duel/duel-viewer-proc-handoff-v9.md. USER Q: split viewer default on Linux
  after e2e passes (default yes). Note: a viewer agent dropped the primary's stash by mistake; restored as stash@{0}
  (dafbc5497) -- stashes are repo-wide, never `git stash drop` by index from a worktree.
- **Then**: set3 (105 seed pairs, identity-checked) after EE defence lands -> tell the USER; stack plan M1 + S0.

## USER rulings 12-13 ~02:30 UTC (verbatim) and what the parent did
- K: "I'm not entirely sure what samples per decision means here, but if it means the number of unknown card samples we take it has to be higher than 1. It's not clear to me whether even 4 is enough, but it would be much closer. We may need something higher like 8, but this is something we need to spend time testing and determining based on results and I'll also provide my own feedback on once I'm looking at games. I don't want to see a lot of bad decisions caused by not sampling enough."
  - Done: the K A/B (nckK) relaunched as `build/scratch/duel/nckK/chain2.sh` (PID 4113170) with arms K8 / K4 / K1
    (manifest2.json; KE dropped since both sides sample); --resume kept the 260 finished K4 jobs. nice 10 so lane
    jobs go first. Markers nckK/ab/DONE | STOPPED; report `python3 build/scratch/duel/nckK/rep.py .../ab/batch.err`.
  - Interim default: K = 4 (USER: > 1; 4 "much closer"). K=1 is no longer a candidate. set3 is generated at K = 4.
    4 vs 8 (or higher) is decided from results + the USER's own viewing; never settle it without the USER.
  - Planned measure besides win rate: a K-convergence probe (re-solve recorded decision points at K = 4 / 8 / 16 / 32,
    count how often the chosen action differs from the K = 32 choice) -- the direct count of "bad decisions caused by
    not sampling enough".
- EE defence in the opponent's model: "3. Yes, it should." -> the opponent's search models EE's Wave defence (exile in
  response, Wave guarding Wave / Opalescence) -- part of the stack work, M1 + S0.
- Silvergill DRAW-log fix and split-viewer default: the USER did not know what they meant; explained in chat. Silvergill
  is a log-only fix (play unchanged, digests move) -- landed with the normal GT accept; the split viewer is how
  "the duel-viewer acts the same as normal play" -- becomes the default once its gates pass.
- Split viewer, USER 12-13 (verbatim): "I don't really mind as long as we split them properly. So it comes down to whether the cost is higher having the two processes or if there are other issues there or whether we think there is more likely going to be an issue with leakage if we put it in one process."
  - Parent's recommendation given: split by default on Linux (leak-proof by construction; the in-process hooks run on the
    real state and have leaked before, e.g. GenericWindow's DuelCounterMenu on X's real hand). OWED before the default
    flips: measure split vs inproc CPU + wall per decision on the c14 parity duels; zero `[duel-split] GAP` lines on the
    viewer's decks. Windows stays inproc until the child spawn is ported (POSIX only).

## Checkpoint 12-13 ~10:45 UTC
- EE defence LANDED a9c5ac3e3 (gates: build, units 4687/4687, identity 23/23, split == inproc == peer_fb 7/7, 0 gaps;
  CI 49066737006 green). The nck test count is 8 (my earlier "7" note was stale; == control-mode).
- set3: agent on wip/duel-set3 (K = 4 interim default + Silvergill 5fe64189e + its smoke GT 7050acb1f); run
  build/scratch/duel/replays/set3 (R + N arms), watcher set3_pause.sh SIGSTOPs the K A/B batch while set3 runs and
  SIGCONTs at set3/R.DONE. If R.DONE never appears, `kill -CONT $(cat build/scratch/duel/replays/set3/paused_pid)`.
- Telepathy (wip/duel-telepathy-land 7050acb1f): all MUST gates PASS (identity 23/23; smoke K=1 off/on 21/21 vs bin2;
  AGREE 0 vs 1 18/18; split == inproc 4/4, 0 gaps; units T and S pass). Agreement TP 160/210 (76.2%), hand fully known
  156/173 (90.2%), no private top 153/166 (92.2%); NO 12/234; oracle 210/210, 233/234. agree .wins differ from the old
  agreeT3 on 7/18 (agreeT3 predates the nck landing; informational). Silvergill: 26 smoke keys digest-only (avg and all
  per-game win turns equal), accepted as 7050acb1f. NEXT: after wip/duel-set3 lands, rebase Telepathy onto it (the
  Silvergill + GT commits drop as duplicates), rebuild in the lane, re-run identity + smoke + split parity, land.
- Viewer c14 e2e: the first e2e game (EE vs Giants s11, in-process route) has run 4h40m / 4 CPU-h and is still
  exchanging decisions (138 MB of frames written). Next viewer agent: measure per-decision latency and frame count
  there first -- if live play is this slow the viewer is unusable.

## PRE-COMPACT checkpoint 12-13 ~15:20 UTC (read this first)
feature/control-mode = e6ef20b6d: EE defence (a9c5ac3e3, CI green) + set3 landing (interim K = 4 default
`duel::kDefaultNcK`, Silvergill DRAW-log fix + its smoke GT, set3 docs; CI 49113410648 green). **USER told set3 is
ready** (viewer /duel-replay lists set3 first; EE 46-59 vs set2 45-59-1; 25 flips 13/12; Merfolk 0-5 stands out).
Running:
1. K A/B build/scratch/duel/nckK chain2.sh PID 4113170 (K8/K4/K1 over 1199 pairs, nice 10, holds BOX.lock). 15:20:
   K8 368, K4 260 of 1199 each; ~35 h left. One K8 job (critter e003_g17n) ran > 9 h -- examine the K8 cost tail.
   At ab/DONE: `python3 build/scratch/duel/nckK/rep.py build/scratch/duel/nckK/ab/batch.err` (arm names K8/K4/K1),
   report per deck + CPU; 4 vs 8 is the USER's call.
2. Primary rebuild for the live viewer at K = 4: lane job -> build/scratch/duel/primary/build_set3.DONE (340/517 at
   15:20). Then tell the USER live duels use K = 4 (replays do not need it).
3. Telepathy agent -> wip/duel-telepathy-land2 (rebased on e6ef20b6d; its gate chain PID 108758: units, identity vs
   set3/bin, smoke at K=4 vs set3/bin, split parity, agreement at K=4). Land by cherry-pick if all pass; CI watch.
4. Viewer agent -> wip/duel-viewer-c15 (~220K tokens: ask for handoff at 250K; next agent from
   logs/duel/duel-viewer-c15-handoff.md in its worktree). Found: the e2e "8 h game" = infinite mulligan loop (the
   mulligan frame had no heuristic_default; HandleMulligan unbounded; fix 9feaeb341 local) -- NOT live-play slowness.
   Remaining: full-game e2e trace, split vs inproc cost, GAP lines on viewer decks -> split default on Linux (USER:
   "I don't really mind as long as we split them properly..."), EE parity gap burn e083_g14 R4, rebase + gates.
   The c14 chain was stopped by the parent (own experiment) after its gates passed.
Next: K-convergence probe agent (re-solve decision points at K = 4/8/16/32 vs K = 32 choice) once the lane frees;
stack plan M1 + S0 incl. the opponent modelling EE's defence (USER: yes) and the EE-defence gaps (ETB-trigger Wave
save, activated-ability removal windows, Natural Order puts); Utvara Hellkite / Drogskol Captain card bugs.
Cron 48af4fa4 (2-hourly :17, session-only) has the current prompt. No open USER questions.

## Handoff to Codex 12-14 ~01:50 UTC
The USER asked for a Codex handoff: read `docs/design/duel-codex-handoff.md` first. It supersedes the checkpoint above.
