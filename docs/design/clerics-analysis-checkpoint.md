# Clerics analysis — orchestration checkpoint

Ledger: `docs/design/analysis-Clerics.md`. Research drafts (gitignored): `logs/clerics/research/{A..F}.md`.
Handoffs: `logs/clerics/integrator*-handoff.md`. Box: 12-thread / 10 GB — every build
`MTG_BUILD_JOBS=4 flock build/.heavy.lock ./build.sh ...`; one build/batch at a time (a -j12 build reloaded VSCode
2026-12-02 ~02:00 UTC).

## Stage status (2026-12-02 ~02:30 UTC)
- Stage 1 coverage: done (9 missing + Cavern type gap + stale Speaker note).
- Stage 2 research: done for all groups (A small cards, B Fiend Hunter/Relic-Warder, C Prophet+Speaker,
  D Well of Lost Dreams, E Westvale Abbey, F Cavern type).
- Groups A+B+F: committed in primary checkout (`f27953bba`, `207bda680`); agent **1b** verifying (build, unit
  tests, audits, SMOKE byte-identity, reference replay). Uncommitted EE O-Ring test edits are 1b's.
  Expected smoke mover: Merfolk Turns (Cavern can't pay Seahunter's {U} — rules fix).
- Group C + ClericsProvider: worktree `.claude/worktrees/agent-a7e1f6f86d893b739` (branch
  `worktree-agent-a7e1f6f86d893b739`, checkpoint `7072460b7` on base `207bda680`); agent **2b** building/testing.
  Provider routed first (above soldiers/critter), derived from base DeckProvider; restricted M2 lever
  `MTG_CLERICS_PROPHET_M2` default ON (provisional).

## Update 2026-12-02 ~04:10 UTC
- 1b DONE: A/B/F verified (4439/4439 unit, audits rc 0, 143 refs replay clean). Smoke 261/263 identical; Merfolk
  Turns movers all = Cavern-type rules fix (Seahunter {U}); smoke GT accepted `247a3ef5a` (with-regressions note).
- Group C branch tip `2ea422b95` (split commits); 2b still building/testing mtg-test.
- Group E (Westvale) agent launched in worktree `.claude/worktrees/clerics-E` (branch `clerics-E` on `2ea422b95`);
  brief `logs/clerics/integratorE-brief.md`; handoff would be `logs/clerics/integratorE-handoff.md`.

## Next steps (orchestrator)
1. When 1b reports: review smoke movers; accept smoke GT only after every mover is explained (Merfolk Turns).
2. When 2b reports: rebase the worktree commits onto the primary branch (never merge), rebuild, smoke
   (Vampires / Colossus Hammer / Martyr Lifegain must be byte-identical).
3. Integrate group E (Westvale Abbey, `research/E.md`) then group D (Well, `research/D.md`), serially, each by a
   fresh Opus agent briefed with MTG_BUILD_JOBS=4 + heavy lock + 250K handoff rule.
4. Then Stage 3 (coverage re-run), Stage 4 (profile via analyze_deck.py, provider_audit), 4-bis/5j suite
   membership (cost gate vs Hinata, all three tiers), Stage 5 (verify_deck.py, nonconv/fd-diverge, multi-depth,
   leaf tie-break check, claude-play sweep ~15-20 Opus/Claude agents, viewer audit), Stage 6 report.
5. Push via `scripts/push_queue.py` (slow box: join at most once per 4 h), one batch.

## Update ~08:00 UTC
- Group C replayed onto primary (`b4ec29281`, `6cb5ecebb`), ledger `4b6d27069`; Release build + smoke: 263/263
  byte-identical (Vampires / Colossus Hammer / Martyr Lifegain included). No GT change.
- Group E: second agent (E2, from `logs/clerics/integratorE-handoff.md`) running in `.claude/worktrees/clerics-E`,
  rebased onto primary (`git rebase --onto phase-1-2-deck-analyzer 2ea422b95`); building mtg-test / testing. If it
  hands off: `logs/clerics/integratorE3-handoff.md`. When it reports: cherry-pick its commits onto primary, build,
  smoke, ledger rows, then launch group D (Well, `research/D.md`) the same way (new worktree on primary HEAD).
- Status cron (every 2 h at :07, session-only) is active; delete when the analysis is done.

## USER request (2026-12-02 ~06:40 UTC)
"let me know when we have it running in the viewer" -- tell the user as soon as decks/Clerics loads and plays in the
viewer (needs Well of Lost Dreams + Westvale in the primary checkout, built; check the running viewer serves the new
binary/cards -- restart it from the primary checkout only after checking for uncommitted references).

## Open USER questions (defaults taken, keep repeating in reports)
- Provisional deferrals: Master Apothecary activation, Battletide Alchemist prevention, Soltari Visionary
  enchantment trigger, Hunter/Relic-Warder ETB/LTB stack race.
- Cavern of Souls names Cleric in Clerics (God would let Cavern colour pay Heliod) — provider one-option pick.
- Prophet in restricted main 2 (`MTG_CLERICS_PROPHET_M2`, default ON); Prophet in-combat activation window not
  modelled (disclosed gap).
- Westvale: restricted main 2 (default ON, provisional); opponent end-step window (not built); any "weakest five"
  prune (lossy, OFF).
- Well: does the Visionary playout ruling ("if nothing else uses the mana, draw") extend to Well? Default yes in
  main/combat, decline at upkeep.
- Spawns exiled by O-Ring/Hunter now cease to exist (follows the engine's token convention; changes O-Ring play).

## Update ~08:20 UTC
- Group E DONE: cherry-picked onto primary (`b760abb13` tap-token own-mana debit, `fe4e6fcdf` Scryfall, `2b6751d12`
  Westvale, `b503d9128` provider M2 + tests), ledger `87bf74c80`. Agent: mtg-test 4466/4466, scenarios pass.
- RUNNING (pid 327744, holds build/.heavy.lock): Release build -> smoke. Logs `logs/clerics/E-primary-build.log`,
  `logs/clerics/E-smoke.log`, marker `logs/clerics/E-smoke.DONE`. Watch movers: Slivers (Sliver Hive tap-token debit
  fix), Vampires, Shadowborn, Speaker decks.
- Group D (Well) agent launched in `.claude/worktrees/clerics-D` (branch `clerics-D` on `b503d9128`); brief
  `logs/clerics/integratorD-brief.md`; handoff would be `logs/clerics/integratorD-handoff.md`.
- New open USER question (E): viewer-audit INERT classification of `tap_token_life_cost`,
  `tap_sac_transform_back_name`, `tap_sac_transform_untap`.

## Update ~09:40 UTC
- Smoke on E (2e78a8ca6 src): 261/263 byte-identical; Slivers d0/d5 play-changed only (0 slower, averages unchanged;
  attributed to the tap-token own-mana debit, the only E change Slivers reaches via Sliver Hive -- not proven by an
  off-switch replay). Accepted filtered (`--deck=slivers`, note) `46f8343d1`; check_gt_logs clean.
- D2 agent (Well) now has the heavy lock for its first build; handoff would be `logs/clerics/integratorD3-handoff.md`.

## Update ~14:30 UTC (pre-compaction)
- Group D (Well) landed squashed `2f508a2ef`, ledger `62df45c88` (Stage 2 COMPLETE). Smoke on D: 263/263
  byte-identical (no GT change). Stage 3 coverage clean (19/19 full). Stage 4 profile `ce3a13f29`
  (NO_COST_INTERACTIONS, discard STATUS_QUO_OK); provider_audit: Clerics -> ClericsProvider cert=NotAssessed
  (audit FAILs are pre-existing Landfall/Selesnya).
- VIEWER: running from primary (started ~11:10 UTC, `logs/play/server.log`, backup dir set). USER TOLD it runs.
- USER played references seeds 1-10: pushed alone on origin tip `5136aa8f5` (references-only commit), local copy
  `fdb0dca54`. Protocol replay --strict 10/10 ok; ref_bench human 5.2 / search 5.1, 0 short; s7 search T6 vs
  human T7 = human passed the offered T5 main-2 Speaker Angel (vigilance+lifelink lifted life to 27) -- not a bug.
  Bench row committed `6360d0c80` (merged clerics row only: a --json run drops 13 other decks' rows as orphans --
  deck_registry key drift e.g. critterlifegain vs critter_lifegain; pre-existing, not ours; tell USER).
- 4-bis: rows added to test/regression_cases.sh (UNCOMMITTED): clerics smoke/regression/overnight (lhc shape) +
  clerics2hg smoke + backstop rows. RUNNING: `suite_gate.py --cost decks/Clerics` under heavy lock, log
  `logs/clerics/S4bis-cost.log`, marker `logs/clerics/S4bis-cost.DONE`.
- NEXT: if <=3x Hinata: run each tier for clerics alone (`regression.sh --<tier> --deck=clerics,clerics2hg`),
  accept with the SAME filter, check_gt_logs, commit. Then Stage 5: claude-play sweep (brief
  `logs/clerics/sweep-brief.md`, ~16 Opus agents, seeds 50001.., launch only when no timing run is going; check
  the --claude-play command once first), verify_deck.py, nonconv/fd-diverge, multi-depth, leaf tie-break 5c2,
  viewer audit 5h, discard 5i, site-10 canon-audit root cause (75 untestable at apply@129826 without Well).
  Then Stage 6 report, push batch via push_queue (join once), then USER: "when all of those are finished, start
  the mulligan profile" (`mullgen.sh run decks/Clerics`, alone on the box, after suite membership).

## Update ~13:40 UTC
- 4-bis cost gate PASS: clerics 6559 ms/game vs hinata 30332 = 0.22x (`test/suite_cost.json` row, uncommitted, with the
  `test/regression_cases.sh` rows).
- canon site-10 agent (brief `logs/clerics/canon10-brief.md`, handoff `logs/clerics/canon10-handoff.md`): has a TEMP
  DIAG hunk in primary `src/ai/TurnSolver.cpp` + a primary Release build under the lock; told to revert it after its
  diag batch and move fix work to worktree `.claude/worktrees/canon10`. After the revert: rebuild primary Release at
  HEAD, then run the three tiers `--deck=clerics,clerics2hg` and accept filtered.
- claude-play sweep RUNNING: 16 Opus agents, seeds 50001-50016, frozen binary `build/scratch/clerics-sweep/mtg`
  (= HEAD src build of 11:04), results `logs/clerics/sweep/s<S>.json`.

## Update ~14:20 UTC
- claude-play sweep DONE (16 Opus, seeds 50001-50016, `logs/clerics/sweep/`): search avg 5.625 = Claude avg 5.625;
  14 ties, 50015 search faster (agent's bottom), 50014 Claude T5 vs search T6 at d5/d8 b0 -> ROOT-CAUSED: cast order
  (no Clerics CastOrderRank; plan order kept on a tie; Champion-before-Speaker unfindable). Fix a68c6f021
  (`MTG_CLERICS_WATCHER_ORDER`, watcher-first, default ON, PROVISIONAL, USER owns the cast order).
- canon site 10 ROOT-CAUSED: Orzhov Basilica (Karoo) bounce arms site 10 with no PlanOpensBreakpoint clause -> canon
  front casts declined cards ("play Karoo and hold" unfindable). Fix 4ef022b22 (moves EVERY Karoo deck). Handoff
  `logs/clerics/canon10-handoff.md` (design alternative: exact fold at the arming, USER question).
- Speaker cards.json note scoped to the Hammer list: 27b9a1bea.
- RUNNING: `logs/clerics/fix-chain.sh` under heavy lock (build, unit, canon audit, s50014 on/off, FULL smoke) ->
  `logs/clerics/fix/`, marker `logs/clerics/fix/DONE`. Baseline binary for A/B: build/scratch/clerics-sweep/mtg (pre-fix).
- NEXT: smoke movers -> held-out A/B (old vs new binary) on moving Karoo decks + d8 b0 recovery of slower games;
  Clerics watcher-order A/B (lever on/off); then accept smoke GT (all movers), regression (+clerics rows), clerics
  overnight rows; commit rows + GT; Stage 6 report; push_queue join; then mullgen.

## Update ~22:25 UTC
- Held-out A/B done (`logs/clerics/ab/`): watcher order net -16 (17 faster / 1 slower, recovers at d8 b0) -> kept ON
  (PROVISIONAL). Karoo site-10 fix net +1 on Elementals / Landfall / Martyr / Martyr 2HG (all recover at d8 b0) ->
  FAILS the per-deck bar; dropped from the branch (saved `wip/karoo-site10-variants`), write-up
  `docs/design/karoo-site10-canon.md`. Moves no Clerics game.
- Suite membership DONE: smoke 263/263 identical + 4 clerics keys, regression 6, overnight 11 -- all accepted
  (filtered), check_gt_logs clean, refs 1022 replay (0 drift). Committed with the rows + suite_cost.
- 5b multi-depth OK (d3 = d5 on co-won games; d5 losses are Westvale-only colourless keeps -> mulligan profile).
- NEXT: rebase onto origin (98 commits, Worldfire src), Release build + full smoke BEFORE joining the queue, re-accept
  clerics keys if the rebase moves them; verify_deck.py, leaf_tiebreak_check.py, discard evidence (5i) on the rebased
  binary; push_queue join -> land; then `mullgen.sh run decks/Clerics` alone (new 2-hourly cron + waiter).

## Update ~23:05 UTC (post-rebase)
- Rebased the 33 local commits onto origin (98 upstream commits, Worldfire/Walls/Treefolk). Conflicts were all unions:
  cards.json appends (resolver `logs/clerics/union_cards.py`), enum appends (Keyword Shadow; PermAbilityMode
  TapSubtypeLifegain/TapSacTransform after GrantAttackDespiteDefender/ExchangeLifeToughness, name table to match),
  HeuristicArm (Walls + Clerics arms), provider routing (walls then clerics), main.cpp fixture fields, GT note lines
  (`union_gt.py`; numbers merged cleanly), suite_cost (upstream's hinata row 7006 ms/game; clerics 6559 = 0.94x OK).
  `sizeof(GameState)` set to 1800 PROVISIONALLY (upstream 1792 + Well +8) -- confirm at build.
- RUNNING: `logs/clerics/gt2-chain.sh` (heavy lock): Release build, mtg-test build + run, full smoke, clerics regression
  -> `logs/clerics/gt2/`, marker `logs/clerics/gt2/DONE`. Accept smoke/regression movers (clerics rows may move under
  upstream's engine), then re-run the clerics overnight rows if regression moved.
- Status cron 7233e38a (2-hourly :07, session-only).

### Update 2026-12-03 01:20 UTC -- post-rebase validation PASSED
- `logs/clerics/gt2/chain.log`: build/unit-build/unit rc=0 (`sizeof(GameState)==1800` confirmed), smoke ALL PASS
  byte-identical to GT (every key incl. clerics/merfolk/slivers), clerics regression 6/6 byte-identical,
  references 1032 (423 ok, 608 repaired, 1 beaten, 0 drift), REQUIRE-BEAT 2/2. No GT accept needed.
- Next: push_queue join; Stage 5 remainder (verify_deck --write-ledger, leaf_tiebreak_check, 5i discard
  evidence); land; then `mullgen.sh run decks/Clerics` alone.

### Update 2026-12-03 01:50 UTC -- landing
- verify_deck.py --write-ledger: GATE PASS (ledger committed). claude_sweep was SKIP only because the sweep record sat
  under a `###` heading; a `## Claude-play sweep` record (commit/seeds/games/flags: 0 unresolved) is now added --
  re-run verify_deck --write-ledger after landing to refresh the table.
- Push queue: at HEAD 01:35 UTC; rebased onto origin (14 Worldfire commits, ManaPayment/TurnSolver), validating under
  `push_queue.py hold` (`logs/clerics/land/chain.log`: build, unit, smoke, check_gt_logs), then `land`.
- leaf_tiebreak_check + discard evidence were stopped to free the box; re-run them on the landed binary
  (`logs/clerics/s5final/`), then `mullgen.sh run decks/Clerics` alone.

### Update 2026-12-03 02:35 UTC -- requeued (lease would exceed 2 h)
- The 01:35 rebase rewrote every file our 35 commits touch (new mtimes), so build took 50 min and unit-build is
  recompiling widely; projected lease ~2h40 > the 2 h limit with wip/walls-fix waiting -> `requeue`d.
- `logs/clerics/land/validate.sh` keeps running as a PRE-validation of our tree on the current origin tip.
- NEXT TURN, rebase WITHOUT touching our files: rebase in a scratch worktree (`git worktree add
  .claude/worktrees/clerics-rebase -b clerics-rebase HEAD`, rebase there), then in the primary
  `git reset --keep clerics-rebase` (only files that differ between the two trees are rewritten), incremental
  build + unit + smoke under `push_queue.py hold`, land. Remove the scratch worktree with scripts/safe_worktree_remove.sh.

### Update 2026-12-03 05:50 UTC -- LANDED 74d1b181d; overnight chain running
- Landing validation (lease 03:07-05:45): build/unit-build/unit rc=0, smoke 271/271 byte-identical, 692 scenarios,
  check_gt_logs consistent. Rebase resolutions: kActTeamPumpFloat=226 (Walls), kActTapSubtypeLive=227,
  kActTapSacTransform=228; HeuristicArm union (WALLS_GSZ_AMENDED then CLERICS_*); GT header = upstream + the Clerics
  Cavern accept line; job_cost.tsv = upstream.
- CI: run 47044967673 watched in background -> `logs/clerics/land/ci.log`.
- Chain `logs/clerics/s5final/overnight.sh` (pid file overnight.pid, MTG_BUILD_JOBS=4, heavy lock per step):
  leaf_tiebreak_check (12x1000 at play settings) -> --discard-analysis -> verify_deck --write-ledger -> DONE ->
  suite_gate --require -> `mullgen.sh run decks/Clerics` (fast, R=30; builds PGO itself) -> MULLGEN.DONE.
- Status cron d8b721fc (session-only, 2-hourly :07). Next: write up leaf + discard evidence and the discard bucket
  proposal (USER decision, report only) when DONE lands.

### Update 2026-12-03 07:12 UTC -- chain restarted after VSCode reload
- The reload (~07:04) killed the chain during the leaf check's PGO rebuild (pgo 1/3, [30/37]). Cause of the memory
  pressure: scripts/build_pgo.sh read PGO_COMPILE_JOBS (default nproc) and ignored MTG_BUILD_JOBS, so the
  instrumented compile ran -j12 on the 10 GB box. Fixed in 8a8dbf688 (MTG_BUILD_JOBS honoured; local, rides the next
  landing). Chain relaunched with MTG_BUILD_JOBS=2 (ninja -j 2 confirmed), pid 3451 (setsid).

### Update 2026-12-03 07:25 UTC -- Windows CI RED on 74d1b181d; urgent fix queued
- CI run 47044967673 failed: test_ancestors_prophet (life 20 vs 30, 5 asserts) + test_westvale_abbey SIGSEGV.
  Cause: SoleGain/Sole(EnumerateMainPlans(...)) returned a pointer into a TEMPORARY vector (UB; Linux lucky).
  Fix 0b11ab6e8 (call sites name the vector; rvalue overloads deleted). 22 cases/3123 asserts pass locally.
  Scanned all test/unit for the same pattern: only these files dereference (3 others compare to nullptr in-expression).
- `push_queue.py join --urgent` at 07:22; background `wait` armed. Local unpushed: 8a8dbf688 build_pgo.sh honours
  MTG_BUILD_JOBS, 0b11ab6e8 CI fix, checkpoint docs. NONE touch src/.
- AT THE TURN: (1) stop the overnight chain (`kill -- -$(cat logs/clerics/s5final/overnight.pid)` = 3451's group;
  pkill -x ninja; kill any mtg --batch) -- it compiles PGO from the working tree, so never rebase under it;
  (2) mtime-preserving rebase (scratch worktree .claude/worktrees/clerics-rebase, rebase there, primary
  `git reset --keep clerics-rebase`, remove via scripts/safe_worktree_remove.sh); (3) MTG_BUILD_JOBS=4 build
  Release mtg + mtg-test under push_queue.py hold, run mtg-test, check_gt_logs; (4) land; NO smoke -- src after
  the rebase == origin tip src (my delta is test/scripts/docs only); tell the USER that judgement; (5) watch CI
  (`gh run watch <id> --interval 60 --exit-status`, background); (6) restart chain:
  `setsid nohup logs/clerics/s5final/overnight.sh &`, write the REAL bash pid (pgrep -f overnight.sh) to
  overnight.pid, arm a waiter on DONE/pid. Chain: leaf_tiebreak (builds PGO, -j2) -> discard -> verify ->
  DONE -> suite_gate -> mullgen.sh run decks/Clerics (fast) -> MULLGEN.DONE.
- Status cron d8b721fc (session-only, :07 every 2 h). Box memory is TIGHT: instrumented compile ~2 GB/job.

## Update 08:52 UTC 2026-12-03
- Another session landed the same CI fix as e77f1430f (all 6 dereferencing sites; Westvale:306 is a
  same-expression nullptr compare, safe). My 0b11ab6e8 is REDUNDANT: drop it (`git rebase` -> skip/drop)
  at the next rebase. I LEFT the push queue at 08:51 instead of stopping the chain.
- Still local, unpushed: 8a8dbf688 (build_pgo.sh honours MTG_BUILD_JOBS) + checkpoint docs. Rejoin later
  (normal, not urgent; slow-box 4 h cadence) -- NOT while the chain's PGO steps run (rebase changes src).
- Chain (pid 3451): PGO built 08:12 at -j2; leaf_tiebreak batch running (pid 16480). Then discard ->
  verify -> DONE -> suite_gate -> mullgen.
- CI watch on e77f1430f run 47069870769 -> logs/clerics/land/ci-e77f.log.

## Update 10:55 UTC 2026-12-03
- Chain: leaf rc=0 (0/12000 paired changed -> non-binding, default ON), discard rc=0 (1 shed / 400 games,
  STATUS_QUO_OK), verify rc=0 GATE PASS (ledger rewritten), DONE touched 10:50; mullgen started 10:50
  on HEAD:src 350ca4d6 (log logs/clerics/s5final/mullgen.log, MULLGEN.DONE marker).
- Written up in analysis-Clerics.md: leaf tie-break, discard evidence, discard BUCKET proposal (USER
  review; not implemented).
- NEXT: watch mullgen (heartbeat, settings screen, gen, A/B gates); report adoption. Do NOT rebase or
  build while it runs (it must be alone on the box). Rejoin the push queue after it finishes; drop
  0b11ab6e8 in that rebase (superseded by e77f1430f).

## Update 13:15 UTC 2026-12-03
- Windows CI GREEN again: run 47092749555 on 7b63174a0 (the other session's second dangling fix: the two
  range-for `&p` escapes in test_westvale_abbey). A scan of every origin unit test found no other such loop.
- mullgen: settings screen PICK d1 b1 (rho 0.9954, fidelity 1.000, 0.10x play cost), K=16, both recorded
  in Clerics.profile.json; GEN (fast, R=30) started 11:33 on PGO src 350ca4d6, gen.log
  logs/Clerics_mullgen/gen.log, phase=floor ~40 roll7/s, idle 0%. Multi-day.
- decks/Clerics/Clerics.profile.json is MODIFIED (uncommitted) by the settings screen -- leave it; commit
  with the mullgen adoption. Waiter: until MULLGEN.DONE or /proc/3451 gone. Cron d8b721fc (2-hourly).
- After MULLGEN.DONE: read the A/B gates in mullgen.log, report adoption; then rejoin the push queue
  (rebase dropping 0b11ab6e8, which e77f1430f superseded), build Release + mtg-test, run unit +
  check_gt_logs, land the batch (8a8dbf688 build_pgo.sh + docs + profile/keep table per mullgen).
- Open USER questions: see the summary list (deferrals, Cavern, PROPHET/WESTVALE/WELL_M2, watcher order,
  Karoo site-10 fold, discard BUCKET proposal in analysis-Clerics.md, slow-box lease length).

## Update 2026-12-03 20:40 UTC -- keep table generated; validation A/Bs running
* GEN done 19:23 UTC (~7 h 50 m, fast R=30, K=16, d1 b1, PGO src 350ca4d6): artifact check OK
  (91,902 entries, bottoming_enabled=True, 99,256 sub-cells). The table is in decks/Clerics/ (uncommitted).
* FIRST VERSION validation running: keep A/B (logs/keepmodel_exh_keep_Clerics_r1/, 16 seeds x 2 arms x
  1000 games, 12/12 busy; ~5.8 h CPU-projected), then the confounded bottoming A/B. First 3 seeds, exh vs
  static: 5.057/5.415, 5.068/5.388, 5.029/5.403 (about -0.35 t each).
* Next steps unchanged (see the 13:15 update): on MULLGEN.DONE read both gates, report the adoption,
  commit profile + keep table, rejoin the queue, rebase dropping 0b11ab6e8, build + unit + check_gt_logs, land.

## Update 2026-12-03 22:50 UTC -- USER: after the table is accepted, move on to the value leaf
* Keep A/B PASSED (early stop, 4 seeds: -0.3605 t, se 0.0150, 4/4). Confounded bottoming A/B running
  (6/16 seeds in: about -0.023 t, exh better 6/6).
* Overnight row floor: Clerics already exceeds Hinata in every tier (overnight d5 4x500 vs 4x425, regression
  1000 vs 300, smoke 175 vs 100), so NO resize before adoption.
* Plan after MULLGEN.DONE (in order):
  1. Read both gates + mullgen's regression (visibility) section.
  2. GT: for smoke, regression, overnight run `test/regression.sh <mode> --deck=clerics,clerics2hg`,
     then `python3 test/keep_adoption_attribution.py <mode> clerics` (0 UNEXPLAINED, or explain singly
     with MTG_EXHAUSTIVE_BOTTOM=0), then `--accept`; `test/check_gt_logs.py`.
  3. Commit profile.json + keepmodel profile/raw .gz + GT + analysis-doc note ("Adopt Clerics exhaustive
     mulligan profile").
  4. push_queue join; at turn: rebase (drop 0b11ab6e8), Release build + unit, smoke (MTG_PGO=0),
     check_gt_logs, check_references_safe, land; CI watch --interval 60 in background.
  5. THEN `bash scripts/valueleaf.sh run decks/Clerics` alone on the box (it freezes HEAD:src + play
     digest; never rebase/build while it runs). Waiter on its PID + 2-hourly session-only cron.

## Update 2026-12-04 02:25 UTC -- keep table ADOPTED; landing
* MULLGEN.DONE 01:28: keep -0.3605 t (4/4), confounded bottoming -0.0244 t (16/16) -> VALIDATION PASSED.
* GT accepted for clerics/clerics2hg in smoke, regression, overnight; every changed game attributed
  (logs/clerics/adopt/attr_*.log; one regression residue replayed singly, logs/clerics/adopt/unexpl/).
* Commit "Adopt Clerics exhaustive mulligan profile" (profile.json K16/d1b1 + keepmodel .gz + GT + doc).
* Rebased onto origin (92 commits; Worldfire search work in TurnSolver/ManaPayment, no clerics GT moved);
  0b11ab6e8 dropped; GT conflict = header notes only, resolved to origin + clerics keys/notes.
* Holding the queue lease: logs/clerics/adopt/land_validate.sh (Release build -j4, mtg-test, full smoke
  MTG_PGO=0, check_gt_logs, check_references_safe) -> log logs/clerics/adopt/land_validate.log.
* Next: `push_queue.py land`, CI watch (--interval 60, background), then `bash scripts/valueleaf.sh run
  decks/Clerics` alone on the box (log logs/clerics/vleaf/run.log), PID waiter + cron 3ff849b1.

## Update 2026-12-04 04:35 UTC -- landing DEFERRED; value leaf RUNNING
* Landing validation overran the lease: Release build 54 min (rebase replayed TurnSolver changes), unit
  4558/4558 passed, smoke at 175/271 jobs after 83 min, lease 2 h 21 m with the Worldfire session waiting
  since 02:34. Per the 1-2 h lease rule I stopped the validation and LEFT the queue (04:31).
* Value leaf launched 04:32 on HEAD 9aedf1c04 (src 902b1c9d, includes the keep table):
  `logs/clerics/vleaf/run.sh` (pid 248231) -> logs/clerics/vleaf/run.log, marker VLEAF.DONE.
  First step: PGO rebuild (-j4). `bash scripts/valueleaf.sh status decks/Clerics` (queue logs/vlq_clerics).
* UNLANDED local commits: build_pgo.sh -j cap, Clerics docs/checkpoints, "Adopt Clerics exhaustive
  mulligan profile". Land AFTER the value leaf: join, rebase, Release build (mtg + mtg-analyze only; NO mtg-test -- USER 2026-12-04) + smoke (MTG_PGO=0),
  re-run clerics attribution only if the rebase moved clerics GT, land (plus the value-leaf adoption if any).
* NEVER rebase/build while the value leaf runs.

## Update 2026-12-04 12:00 UTC -- value leaf DONE (adopted); off-lease pre-validation RUNNING
* valueleaf.sh rc=0 at 11:45. Adopted `staged_d5b20` (staged shape, trust d5, d5/20 ms): +0.00113 t (t +2.05),
  0.80x units -> `decks/Clerics/Clerics.value.json` (untracked until GT accept). Details in analysis-Clerics.md.
* Rebased onto origin 86685e82e (23 commits, Worldfire TurnSolver/ManaPayment); clean; check_gt_logs 1574/0.
* Pre-validation OFF the lease (USER 2026-12-04: lease >2 h is a problem; mtg-test never built for a landing):
  `logs/clerics/land2/run.sh` (pid 326469) -> run.log, marker DONE: Release build (mtg + mtg-analyze),
  full smoke MTG_PGO=0, regression --deck=clerics.
* Next: attribute clerics/clerics2hg smoke + clerics regression (keep_adoption_attribution.py or per-game diff),
  accept per tier, check_gt_logs, commit value.json + GT, join queue; at turn land if origin moved no gated
  path since 86685e82e, else re-validate.

## Update 2026-12-04 12:20 UTC -- leaf switched to staged_d6b30 (USER); scoped-lease work in progress
* USER chose `staged_d6b30` (+0.00000 t, 0.88x) over the script's staged_d5b20. decks/Clerics/Clerics.value.json
  now has value_play target_depth 6 / budget_ms 30 (== logs/vlq_clerics/playset/variants/clerics/staged_d6b30;
  the d5b20 install is backed up as logs/vlq_clerics/playset/Clerics.value.staged_d5b20.installed.json). Untracked
  until its GT is accepted. analysis-Clerics.md still names d5b20 as shipped -- UPDATE it.
* Clerics GT runs for the d6b30 leaf (Release, rebased src 13dd3884): logs/clerics/land2/gt.sh (pid 331865),
  gt_smoke.log (done, rc=1 = expected leaf changes), gt_regression.log (running), marker GT.DONE.
  Next: attribute (per-game diff / keep_adoption_attribution.py), `--accept --deck=clerics,clerics2hg` smoke
  and `--accept --deck=clerics` regression (with --accept-with-regressions note if any slower), check_gt_logs,
  commit value.json + GT.
* USER 2026-12-04 on the lease: NO pre-validation before the lease (it brings back the churn the lease
  prevents); hold it longer if needed but FIX the slowness; agents without the lease do other work.
  Smoke alone is ~85-90 min here (12-thread i5-1235U, ~9x the 32-core box's 6.5-11 min).
  USER approved scoping smoke to the changed decks "but we need to be really sure they are only for that
  deck"; PGO-profile reuse: "we usually cannot reuse it" (dropped).
* Built (uncommitted): scripts/landing_scope.py -> `SCOPE deck <list>` | `SCOPE full <reason>` | `SCOPE none`.
  Strict rule (deck-dir files + those decks' GT keys only; anything else FULL). Tested: adoption commit alone
  -> clerics,clerics2hg; whole batch -> FULL (scripts/build_pgo.sh).
* STILL TO DO for the scope: test/deck_scope_audit.py -- for each smoke job run a 2-game mini manifest under
  `strace -f -e trace=%file` and assert every decks/ path touched is inside the job's deck/profile dirs
  (directory listings of decks/ count as violations); run it once on the free box (heavy lock); then
  CLAUDE.md push-queue step 3 + regression-testing skill: lease smoke = `--deck=<landing_scope list>` when
  SCOPE deck. Decide whether build_pgo.sh rides along (forces FULL) or lands separately.
* Then: join queue; at turn rebase, build, smoke per landing_scope, check_gt_logs, land; CI watch.

## Update 2026-12-04 12:55 UTC -- d6b30 GT ACCEPTED; joining the queue
* Suite play rows re-tuned b20 -> b30 (every clerics/clerics2hg d5 row, all tiers) so they test what ships
  (play_rows_check warned "row b20, ships b30"). Re-ran: logs/clerics/land3/ (gt_smoke.log, gt_regression.log).
* Smoke: aggregates unchanged, 34 play-changed games, 0 slower. Regression: 1 slower game, s3003 gi263
  (seed 3266) 7->8 -- identical hand+draws; the leaf line casts Speaker T1 / Soul Warden T2 (no-leaf: Warden
  first), so Speaker's angel ability comes online a turn later. Budget-inert (4063 units at 30..1000 ms);
  d6 b0 still T8; d7 b0 and d8 b0 recover T7 (scratch: build/scratch/clerics_gi263/). Accepted with a
  --accept-with-regressions note. check_gt_logs 1574 consistent, 0 stale. Backup: logs/clerics/land3/gt_backup/.
* test/deck_scope_audit.py written and checked on one job (clerics d0: only decks/Clerics, its keep-table
  cache, and src/ shared inputs). Run it in full on the FULL smoke manifest the lease writes (after the lease).
* Batch goes FULL smoke anyway (scripts/build_pgo.sh, test/regression_cases.sh, test/deck_scope_audit.py).
* Next: join; at turn rebase, ./build.sh, full smoke MTG_PGO=0, check_gt_logs, check_references_safe, land;
  CI watch. Then deck_scope_audit full run; then the next generation (Maze's End value leaf by default --
  inventory sent to the USER for a suggestion).

## Update 2026-12-04 13:10 UTC -- LEASE HELD, validating; Storage Lands resumed (USER)
* Lease taken 12:56. Rebased onto origin c25e5d7e9 (3 Worldfire commits, TurnSolver.cpp). HEAD caea78f06.
  Validation: `push_queue.py hold -- bash logs/clerics/land4/validate.sh` -> logs/clerics/land4/run.log,
  build.log, smoke.log; marker logs/clerics/land4/DONE (hold rc appended to run.log). landing_scope = FULL
  (scripts/build_pgo.sh in the batch). On VALIDATION OK: `python3 scripts/push_queue.py land`, then
  `gh run watch <id> --interval 60` in the background. On smoke FAIL: classify; requeue if it cannot be fixed fast.
* After landing: test/deck_scope_audit.py on the full smoke manifest (test/logs/smoke/manifest.json), then
  CLAUDE.md push-queue step 3 + regression-testing skill: lease smoke = `--deck=<landing_scope list>` when SCOPE deck.
* USER 2026-12-04: no Maze's End and no Blood Sun generation. NEXT GENERATION = Storage Lands, "provided it has its
  references and meets those", after finishing its PAUSED work ("pick these up and try to get it ready for
  generation"): partial burst + storage-land selection, discard buckets + Drop of Honey prune, search-budget misses.
* Storage Lands ref_bench (10 USER refs, 2026-11-30): human 6.1 = search 6.1; ONE shortfall claude_s6_gi5 (T5 vs
  T6). Diagnosis (logs/storage-lands/s6-budget-miss.md): T1 land tie (passes 1-2 all T7) broken by the greedy land
  ranker (untapped Gemstone Mine over Hollow Trees); pass 3 refused by the start gate. Fix A (USER-owned, asked,
  default OFF until answered): StorageLandsProvider::PreferIdleTappedFirstOpeningLand (env MTG_LAND_IDLE_TAPPED_FIRST=1
  gives T5; 10 refs 6.1 -> 6.0, 0 short). Fix B = sampled_gate mode 3 at the value-leaf shape screen.
* Agents (Opus), each told to start NO build until logs/clerics/land4/DONE exists:
  - budget: worktree .claude/worktrees/sl-resume, branch wip/storage-lands-resume (cherry-picked be133eb3d ->
    5ab4d0f7a, 753420fd9 -> b62522adb); soundness review (no-land fold vs Burgeoning; spend-nothing vs Irencrag),
    build+unit, re-measure, implement + A/B fix A. Handoff if >250K: logs/storage-lands/budget-resume-handoff.md (worktree).
  - burst: worktree .claude/worktrees/sl-burst2, branch wip/storage-lands-burst-resume (0a02001fe -> 9144d435a;
    892e93188 conflicted in the ledger doc, agent resolves; then f675214b5). Handoff: burst-resume-handoff.md.
  - policy (wip/storage-lands-policy 08dbe7ea9: Drop of Honey prune + discard buckets, UNBUILT): NOT started yet --
    launch after the budget agent's build, in its own worktree or after budget in sl-resume.
* Then: integrate the three onto the landed branch, pooled smoke + regression, classify (d8 b0 per slower searched
  game), accept, land as one batch (join the queue; slow box = at most once per 4 h), then `mullgen.sh run
  "decks/Storage Lands"` (alone on the box, 2-hourly timer + PID waiter), then the value leaf.

## 2026-12-04 14:55 UTC -- LANDED
Lease validation (logs/clerics/land4): Release build 14 min, full smoke 271/271 ALL PASS (98 min makespan),
gt_logs 1574 consistent, references safe. `push_queue.py land` pushed 93cb4ca3d. No CI run: nothing in the batch
touches CI's watched paths. The Clerics value leaf (USER's d6b30) is shipped.
Next: deck_scope_audit.py on the full smoke manifest (queued on the heavy lock, logs/deck_scope_audit/);
Storage Lands three-agent resume (sl-resume budget, sl-burst2 burst+selection, sl-policy Drop/discard) -> integrate.

## 2026-12-05 ~00:30 UTC -- Storage Lands integration state
- Budget misses DONE (wip/storage-lands-resume 0ae545bac; handoff .claude/worktrees/sl-resume/logs/storage-lands/budget-handoff.md):
  three sound folds ON; ref_bench search 6.000 vs human 6.100, 0/10 short (s6 T5); census -24..-29% units, all 17
  slower games recover at d8 b0. Fix A (MTG_SL_T1_TAPPED_FIRST/_STORAGE_FIRST) not needed -- recommend delete; USER asked.
- Policy DONE (wip/storage-lands-policy-resume baee2c50f; logs/storage-lands/policy-resume-notes.md): Drop prune +
  bucket discard ON per ledger; DropPlanFits bug fixed. USER questions: _LOOSE thresholds (recommended), idle-{G}
  source rule, ladder readings, delete _LAST (rule: delete).
- Burst: Fall target-set signature fix b525d1e66; USER 2026-12-04 replaced the refund with exact-amount activation
  (Storage Lands) / burst-all (Dragonstorm; Worldfire TBD). Fresh agent working from
  .claude/worktrees/sl-burst2/logs/storage-lands/burst-handoff2.md.
- Integration worktree .claude/worktrees/sl-integrate (wip/storage-lands-integrate) = local HEAD b1a88037a + budget
  + policy cherry-picks (HeuristicArm.h conflict resolved: both slot lists). NOT BUILT: waiting for the burst redesign,
  then cherry-pick it, apply USER answers, build, unit, smoke+regression pooled, accept Storage Lands GT, ref_bench, land.

## 2026-12-05 ~01:10 UTC -- before compaction
- Integration worktree .claude/worktrees/sl-integrate (wip/storage-lands-integrate, budget + policy on b1a88037a):
  Release + mtg-test BUILT; unit 4642/4644. The 2 failures were the budget fold tests using Drop of Honey as filler
  with no opposing creature (the USER's Drop prune correctly refuses it): fixed UNCOMMITTED in
  test/unit/test_storage_lands.cpp (DropPruneOff guard in both tests). Rebuild of mtg-test queued on the heavy lock
  (background task bb29fgrtn), then rerun `-tc='storage lands*'`, commit.
- Burst D1 redesign: wip/storage-lands-burst-resume 85ec057e4 (WIP, uncompiled) + handoff
  .claude/worktrees/sl-burst2/logs/storage-lands/burst-handoff3.md; a fresh agent is building/testing it now
  (exact amount for Storage Lands, burst-all for Dragonstorm, Worldfire burst-all flagged for the USER).
- Then: cherry-pick the burst branch into sl-integrate, apply USER answers (fix A delete?, Drop _LOOSE?, idle-{G}
  rule, ladder readings; delete DROP_LAST per rule), full unit, pooled smoke+regression, accept Storage Lands GT,
  ref_bench (must meet refs), join the queue (slow box: not before ~19:00 UTC 12-05 = 4 h after the 14:55 land? -- the
  4 h counts from the last land, 2026-12-04 14:55, so any time now), land, then mullgen.
- Timer: cron e7da0897 (2-hourly :13, session-only).

## 2026-12-05 ~01:00 UTC -- Storage Lands: all three branches integrated

- `wip/storage-lands-integrate` (worktree `.claude/worktrees/sl-integrate`), head 7cbee801f: budget folds + Drop of Honey
  policy + fold-test fix (207e1058d) + the burst/exact-amount branch (wip/storage-lands-burst-resume d56309e5c, 11
  commits cherry-picked; conflicts were two-sided additions, both kept; the refund's Dominance.h note dropped).
- Burst branch alone: units 4581/4581; census vs 86685e82e: Worldfire byte-identical; Dragonstorm 0/0 searched (d0 gi70
  +1); Storage Lands searched net +1 turn over 235 games (3 faster / 4 slower), every slower game recovers at d8 b0;
  ref_bench 6.1 / 6.1 (s6 gi5 short, handled by the budget folds).
- Running: combined build (logs/storage-lands/integrate/build3.log). Next: full unit -> smoke+regression (Storage Lands,
  Dragonstorm, Worldfire move: accept GT) -> ref_bench -> push_queue join -> land -> CI -> mullgen Storage Lands.
- Open USER questions: Fix A delete; Drop _LOOSE; idle-{G} payer rule; ladder readings; Worldfire burst-all vs exact on
  Bazaar setup turns.

## 2026-12-05 ~09:10 UTC -- Storage Lands validated once; rebased onto origin; re-validating

- First pooled smoke+regression on the integrated build (pre-rebase): Storage Lands moves (searched net ~-5 turns, d0
  faster); every slower searched game replayed at d8 b0 on both binaries (build/scratch/sl_d8): all recover except
  s2002 gi53 (Drop threshold, USER Q2; LOOSE recovers) and s3003 gi39 (reshuffle variance). ref_bench 6.0 vs 6.1, 0/10.
- STALE regression GT on origin (not ours): walls/slivers/dragons/giants/merfolkturns/sea/bruna/snow regression rows --
  the unchanged base binary (b1a88037a) reproduces the new digests on 8/8 rows checked (build/scratch/basechk).
- Origin moved 45 commits (Worldfire search + payment, smoke rows resized, overnight accept). Rebased
  wip/storage-lands-integrate onto it (code clean; my GT + job_cost commits SKIPPED -- re-derive, never hand-merge).
- RUNNING: logs/storage-lands/integrate/chain2.sh (pid 687495): build mtg+mtg-test -> unit_par -> regression.sh --both;
  status file chain2.status (DONE marker). Then: analyse moves, --both --accept, ref_bench, push_queue join, land, CI,
  mullgen "decks/Storage Lands".

## 2026-12-05 ~12:45 UTC -- Storage Lands: USER rulings implemented; validation chain still running

- Branch wip/storage-lands-integrate (.claude/worktrees/sl-integrate), head 00985e417 (unbuilt; syntax-checked clean):
  5f90ac2f4 delete Drop _ANYSRC (USER confirmed idle renewable {G} payer); daee026b4 discard: Tinder Farm over 1-mana
  lands (drops to last when TurnsToPayoff==0), Burgeoning before Exploration; 0984f7936 Worldfire storage amount: All
  only when LooseManaCeiling+rituals+drop+Bloom >= 9, else PlanExact; 00985e417 delete Fix A (flags, ranker hook
  PreferOpeningTappedLand, test) + "late" = StorageLandsProvider::TurnsToPayoff (Bloom kept / storage early while >= 3
  turns to go), _LATE5 deleted. Rulings verbatim in docs/design/analysis-Storage Lands.md.
- RUNNING: chain2 (pid 687495) -- regression.sh --both on df71fc451 (units 4664/4664 PASS); status
  logs/storage-lands/integrate/chain2.status (DONE marker). Queued behind build/.heavy.lock: held-out LOOSE A/B
  (pid 723118), build/scratch/sl_loose_ho/{ab.json,ab.log,DONE}, binary = df71fc451 copy; arms ship vs
  MTG_STORAGELANDS_DROP_LOOSE, seeds 85001/86001, d0 2000 / d3 150 / d5 250 / 2hg 100 per seed.
- NEXT: (1) chain2 done -> analyse moves (expected: storagelands, dragonstorm, stale catch-up keys walls/slivers/
  dragons/giants/merfolkturns/sea/bruna/snow, Worldfire interactions; d8 b0 any new slower game) -> --both --accept ->
  check_gt_logs -> commit GT. (2) LOOSE A/B: if net <= 0 per row-set, flip DropThresholds default to LOOSE (USER: "fine
  if it measures well"), delete the _STRICT/_LOOSE arms accordingly. (3) build 00985e417(+LOOSE) mtg+mtg-test, full
  unit_par. (4) regression.sh --both scoped to storagelands, storagelands2hg, worldfire, dragonstorm decks; d8 b0 any
  slower game; accept. (5) ref_bench --deck Storage_Lands. (6) push_queue join/land, CI watch --interval 60.
  (7) mullgen.sh run "decks/Storage Lands" with 2-hourly session cron + PID waiter.
- Open USER questions: none.

## 2026-12-05 ~17:20 UTC -- Storage Lands validated on head; rebased onto origin; post-rebase chain running

- chain2 (df71fc451) full smoke+regression: only the expected moves (Storage Lands, Dragonstorm storage amount, the
  stale origin keys); accepted (since skipped in the rebase -- GT is re-derived, never merged).
- LOOSE Drop of Honey held-out A/B (s85001/s86001, 10,000 games): net +2 searched / +22 d0 turns -> did not measure
  well; the USER's 2 / turn 5 stands; LOOSE + STRICT arms deleted (92ef5ec53 after rebase).
- Head (USER-ruling commits): unit 4665/4665; scoped --both (storagelands*, worldfire*, dragonstorm*) byte-identical to
  the df71fc451 GT. d8 b0 of the 10 slower searched games on head (build/scratch/sl_d8/head.out): all recover except
  s2002 gi53 (USER Drop prune) and s3003 gi39 (reshuffle variance), as before. ref_bench 6.000 vs human 6.100, 0/10.
- Rebased onto origin fda4cb306 (Worldfire order + Beasts adoption); primary's unpushed checkpoint/deck_scope_audit
  commits carried on the branch. RUNNING: logs/storage-lands/integrate/chain4.sh (pid 799783): build mtg+mtg-test ->
  unit_par -> regression.sh --both --deck=<storage/dragonstorm/worldfire + stale-key decks>; status chain4.status.
- NEXT: analyse -> scoped --both --accept -> check_gt_logs -> commit GT -> push_queue join -> (turn) fetch/rebase,
  check_references_safe, landing_scope smoke under hold -> land -> CI watch --interval 60 -> fast-forward primary ->
  mullgen.sh run "decks/Storage Lands" (2-hourly cron + PID waiter).

## 2026-12-05 ~20:40 UTC -- Storage Lands LANDED (ac2e9369e); mulligan generation running

- Landed on phase-1-2-deck-analyzer as ac2e9369e (lease 18:55-20:35: rebase over 4 Worldfire commits, Release build,
  FULL smoke 275/275, check_gt_logs clean, check_references_safe OK). CI run 47566287204 watched in the background.
- RUNNING: `bash scripts/mullgen.sh run "decks/Storage Lands" fast` from the primary checkout, pid 868599
  (logs/storage-lands/mullgen.pid), log logs/storage-lands/mullgen.log. It builds PGO, screens mull_gen settings,
  generates, then validates (keep + confounded bottom gates) and runs the regression step.
- NEXT: on its verdict, commit the profile + GT per mulligan-profile.md (or report the quarantine), land through
  the queue, then `bash scripts/valueleaf.sh run "decks/Storage Lands"` alone on the box.

## 2026-12-05 ~22:50 UTC -- Storage Lands mulligan generation running (relaunched after an OOM)

- CI for the landing ac2e9369e: Windows GREEN (run 47566287204).
- The first `mullgen.sh run` (pid 868599) OOMed the 10 GB box in its PGO stage (harness_pgo_ensure builds at -j<nproc>
  unless MTG_BUILD_JOBS is exported; VS Code window reloaded). No journal existed; nothing lost.
- RELAUNCHED detached: logs/storage-lands/mullgen_chain.sh, pid in logs/storage-lands/mullgen.pid (2750), status
  logs/storage-lands/mullgen.status (pgo ok / mullgen rc= / DONE), log logs/storage-lands/mullgen.log. It pre-builds
  PGO (MTG_BUILD_JOBS=4, PGO_COMPILE_JOBS=4, heavy lock; src tree 40fe49206) then runs
  `mullgen.sh run "decks/Storage Lands" fast` with MTG_BUILD_JOBS=4 exported.
- Settings screen done: PICK d2 b1 (rho 0.9536, fidelity 0.9967 >= 0.990; 0.23x play cost), written to
  decks/Storage Lands/Storage Lands.profile.json (uncommitted; commit with the profile).
- Session timer cron dd71bba3 (2-hourly, owner session 77537465) + PID waiter.
- NEXT: on the run's verdict (VALIDATION PASSED/FAILED): commit profile + profile.json + any GT per
  mulligan-profile.md, push_queue join/land (CI watch --interval 60), then
  `MTG_BUILD_JOBS=4 bash scripts/valueleaf.sh run "decks/Storage Lands"` alone on the box, detached, with a waiter.
- Open USER questions: none.

### 2026-12-06 01:05 UTC -- Storage Lands mullgen ETA
Gen (chain pid 2750) in phase=floor at 7803 s: roll7 150,198 of ~1.871M size-7 floor rollouts (467,761 size-7 cells x 2 seats x R2; K=20 buckets), ~23/s
over the last hour, so the size-7 floor ends ~21-22 h after it began (~20:00-22:00 UTC 12-06). Past gens on record put the
whole generation (floor7 -> sub-tables/bottoming -> refine) at 3.5-7x the floor7 span (Clerics 3.5x, Martyr/Treefolk 5.2x,
Creature Burn 5.9x, 1 Drop Burn 7.3x; Giants 14x was bottoming-heavy): central ~5 days (~12-10), range ~12-09 to 12-12,
then the validation gates + regression. Re-estimate at the sub-table phase from its own rate.

### 2026-12-06 01:30 UTC -- Storage Lands RELAUNCHED at K=18 (USER bucket merge)
USER: "Hollow Trees and Rushwood Grove should merge and so should Mercadian Bazaar and Dwarven Hold." Discovery had split
each pair on 7/400 probes (1.75% vs the 1% threshold; mean win turn within 0.01) -- autonomous play never holds a storage
land, so the only separators were the land-dedupe signature's charge-mode tag and SlLandRank's name order. Committed as
`Storage Lands.buckets.json` + expected_buckets 18 (cff31367e, local). The K=20 run (2.5 h, floor 150k/1.87M) was stopped
and its journal/cache moved to logs/storage-lands/k20_aside/. Relaunched 01:27 UTC (chain pid 43114, no PGO rebuild --
stamp fresh): fresh discovery (~30 min), then size-7 cells 467,761 -> 228,370 (2.05x fewer; size-6 1.85x). ETA: floor7
~11 h, whole gen ~2-3 days (central ~12-08 evening UTC). Waiter btx18mid2, cron 9bc76730.

### 2026-12-08 06:50 UTC -- Storage Lands K=18 gen in its final (refine) phase
Chain pid 43114 alive since 2026-12-06 01:27 UTC. Discovery 20 raw -> force-merge 18 (K check OK). Floor7 done ~15:05 UTC
12-06 (913,480 rollouts); bottoming converged ~02:35 UTC 12-08 (3.20M sub rollouts, 12 waves); refine at 43.8% frozen
(200,380/456,740) at 06:47 UTC, ~14 roll7/s. ETA gen end ~04:00-06:00 UTC 12-09, then mullgen.sh's validation gates +
regression. On VALIDATION PASSED: commit keep table + profile per mulligan-profile.md, push_queue join/land (CI watch
--interval 60), then `MTG_BUILD_JOBS=4 bash scripts/valueleaf.sh run "decks/Storage Lands"` detached, alone on the box.
Local unpushed commits: cff31367e (buckets.json + K=18), checkpoints. Waiter btx18mid2, cron 9bc76730 (session-only).

### Storage Lands K=18 refine, 2026-12-08 12:47 UTC
Refine is 75.0% frozen (342,713/456,740); roll7 1,596,726 at 16/s; the box is full and there are no new slow rollouts.
The ETA was revised LATER because the freeze tail is back-loaded. On Creature Burn, 75% frozen was only about 31% of refine's roll7
work: 2.376M roll7 over 630,176 cell-sides, which is 3.77 per cell-side. Scaled to Storage Lands, about 1.1-1.4M roll7 remain at
about 16/s. That puts the end of refine near 08:00-14:00 UTC on 12-09; validation and regression run after that.

### Storage Lands K=18 generation COMPLETE, 2026-12-09 05:42 UTC
The artifact check passed: K=18, entries=228,370, bottoming_enabled=True, sub_cells=204,414. The profile and raw output were copied to logs/storage-lands/k18_artifacts/.
mullgen.sh is now in the FIRST VERSION validation. Step 1 is the keep A/B (16 seeds x 1000 games, budget 20 ms, logs/keepmodel_exh_keep_Storage_Lands_r1/; 12/12 workers busy).
The exh arm costs about 3x the static arm's CPU per job. The projected wall time is about 11 h, so it should end near 17:00 UTC on 12-09. Step 2, the confounded-bottom A/B, and step 3, the regression, follow.
First seed, s4004: static 6.470, exh 6.144.

### Storage Lands keep table ADOPTED locally, 2026-12-09 ~11:55 UTC
mullgen.sh reported VALIDATION PASSED at 11:11:57 UTC:
- keep -0.332t (4/4 seeds, early stop t -47)
- confounded bottoming -0.1195t (4/4 seeds, t -29)
Rebased onto origin (src b4e115767). Ran the scoped regression and smoke tiers. keep_adoption_attribution explained every changed game, with 0 unexplained:
- regression: 706 mulligan-count + 74 bottom
- smoke: 621 + 63 + 1 order-only
- 2HG: 26 + 4
Smoke and regression GT accepted with --deck=storagelands,storagelands2hg.
Overnight rows stay at the ENTRY set, and their keys are left to the periodic overnight run (slow box: overnight once per deck, USER 11-12). The FULL-set resize is surfaced to the USER.
Next: land through push_queue, then `MTG_BUILD_JOBS=4 bash scripts/valueleaf.sh run "decks/Storage Lands"`, alone on the box.

### USER 2026-12-09: do the storagelands overnight FULL-set resize AFTER the value leaf
USER: "yes, I suppose we should do that when we are done with the value-leaf."
Plan:
1. Edit the storagelands overnight rows to the FULL set: d5 4x425 b20, d3 125 b10, d0 unchanged.
2. Run `regression.sh --overnight --deck=storagelands,storagelands2hg` with the keep table AND any value sidecar moved aside, so play is as before adoption, and accept the re-defined keys.
3. Restore the artifacts, re-run the same command, run keep_adoption_attribution overnight, and accept.
Cost, measured: d5 b20 is about 3.4 core-s/game with the table, so about 10 min of games per run. The overnight tier also builds the full mtg-test, last built 12-04 and 400+ commits stale, so about 1 h at -j4 for the first build, plus the unit suite. Total about 2-3 h.

### Storage Lands value leaf, status 2026-12-09 22:30 UTC
The keep table LANDED as 60faad9b2. The value-leaf chain was launched 11:54 UTC:
- driver: logs/storage-lands/valueleaf_chain.sh, pid 724011
- status: logs/storage-lands/valueleaf.status
- queue: logs/vlq_storage_lands; frozen at 6f493b95e, src b4e115767
PGO finished at 13:01. Phase A started 13:52 and is at 1,118/2,500 games, about 155 games/h, ETA about 07:00-09:00 UTC 12-10.
Phase A labels use unbounded K=3 search, and this deck is degenerate at budget 0.
- 12 games were abandoned at the 14,400 s wall cap: jobs 00000 (seeds 900003/006/008/061/077/086/104/113 and one more) and 00250.
- 14 games ran >= 2 h. That projects to about 31/2500, under the ROWS_SLOW_FAIL_PCT 2% bar (50).
The abandoned games are a lead for later speed work.
Local commits not yet landed:
- 6f493b95e: regression.sh --deck overnight builds only mtg-regression-test (USER)
- the checkpoint commits
NEXT, after the value leaf finishes:
1. Read DECISIONS.txt (adopt or staged). If it adopted, run scoped GT, commit and land.
2. Then do the USER-approved storagelands overnight FULL-set resize (plan above), and land it with 6f493b95e.
Status cron 61caed15 is session-only, every 2 h.

### 2026-12-10 06:50 UTC -- OWED after Storage Lands phase A: machine-scaled phase-A wall cap + slow bar
USER 2026-12-10: "Realistically this machine should possibly use a different wall-clock limit for games, since it is
so much slower." / "I think we could potentially scale it less than the full difference, but it should be scaled
somewhat either way, especially if this is causing us to fail anything."
* Why: ROWS_WALL_SEC=14400 and the ROWS_SLOW_FAIL_PCT bar (games >= half the cap) were set on the 32-core box (kitty
  v3). The 12-thread laptop is ~3.3x slower per worker (overnight tier, regression-testing.md), so here the cap is
  ~1.2 reference-hours and the bar ~36 reference-min. Storage Lands' 28 capped games all ran at a healthy
  7.5-12.3K units/s when cut (big games, not the stalled-walk pathology).
* Plan (default, surfaced to USER): measure a per-box speed factor F with a short fixed all-cores benchmark vs a stored
  reference-box figure, cached per machine under build/; scale BOTH the cap and the bar by min(F, 2).
  USER 2026-12-10: "It doesn't have to be the square root. Maybe just something like double it on this machine to
  minimize the differences, but we don't need to eliminate them entirely." -> here 2x: cap 8 h, bar 4 h.
  USER: "The other machines in the fleet should be about even per core I believe, but I haven't measured it." -> treat
  F < 1.25 as 1 (benchmark noise must not move caps on even boxes); log the measured F so the fleet gets measured. Do NOT edit scripts/valueleaf.sh while phase A runs
  (bash reads scripts incrementally); the benchmark needs the box alone.
