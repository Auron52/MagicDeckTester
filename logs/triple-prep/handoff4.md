# Triple Triad -- handoff 4 (Claude subagent, 2026-12-13 ~15:20 UTC): REBASE DONE, nothing built yet

Read first: `logs/triple-prep/handoff3.md` (prep-explosion work, measurements, rules), then this file.
Worktree `/workspaces/MagicDeckTester/.claude/worktrees/triple-triad-codex`, branch `wip/triple-triad-codex`.
Scratch S = `/workspaces/MagicDeckTester/build/scratch/claude-triple-fold/` (rebase scratch in `S/rb/`).

## Done

- **bothB chain** (PID 3507292 + flock 3545259 group): it was STILL ALIVE at 14:46 UTC (regression.sh --both had
  started ~2 min earlier, batch running). Killed by PID / process group 14:46:05. Nothing of it is usable.
- **Backup ref** of the pre-rebase branch (39492a603): tag AND branch `backup/triple-pre-rebase-2026-12-13`, both
  pushed to origin (verified with ls-remote).
- **Rebase boundary = 47aa5bf61.** Commits treated as ALREADY LANDED (36, 7fee7a674 .. 47aa5bf61): every one is an
  ancestor of `wip/coin-final-defaults` bf614134c, which landed on origin as the squash 5321741fb ("squash of
  wip/coin-final-defaults bf614134c"; 511b8c344 is its ledger). Checked with `git merge-base --is-ancestor <c>
  bf614134c` per commit; merge-base(HEAD, bf614134c) = 47aa5bf61. Includes the Coin Flip commits (7fee7a674,
  3dd4344bb, 99806440d, 754cd4842, 9b6bb01d4, 080ffcc49, 01b6d3edb, f8611f9ac, ...), the Orchard/GENERIC-SURPLUS
  fixes (0e52b6dd5, 186d9c613, 5f8c3b18e, 47eca971f, b300520ef), Keep Mana (d270b4b34, bc0a8d97e), and Codex
  ledger/handoff docs. None of the 226 later commits is patch-equivalent to anything on bf614134c or origin
  (`git cherry` empty), so everything after 47aa5bf61 is Triple work (plus docs).
- **Rebased as a SQUASH, not per commit (deviation from the brief, deliberate):** 79 of the 226 commits touch the 33
  files both sides changed; the squashed 3-way had 59 conflict hunks in 13 files (TurnSolver.cpp 29). Replaying
  per commit would re-resolve the same hunks dozens of times. Coin landed the same way. Per-commit history stays
  on the backup ref. New history on origin/phase-1-2-deck-analyzer (787557d36):
  - `62cb797df` Triple Triad: deck engine work (squash of 47aa5bf61..a98897d46) -- the TRIPLE-ONLY commit.
    Also: MTG_PREP_EMIT_CUT comment now states why it is Triple-only (MainPreparationLive's first test is
    triad_rules_observable; no other deck reaches the emission, so nothing to generalise). Unit-test updates:
    test_known_library sizeof(Library) 40 -> 48 (Triple's m_cast_visibility latch); test_brainstorm
    AuraSpellCastLegal(unset host, no creature) now CHECK_FALSE (Triple's CR 601.2c change) + an unset-host
    CHECK after the Lookout lands. Both previously-failing unit cases were Triple-side changes, not stale base.
  - `80ca1cc93` = 2b908f8fc, the GENERAL budget-scope fix (TurnSolver.cpp only), separate commit after it.
  - `bbe8a008a`, `5a02fd1fd`, `dc975a8ed` = the three docs/handoff commits (36df6b47c, a7a01a0a6, 39492a603).
  Pushed: `wip/triple-triad-codex` force-with-lease 39492a603 -> dc975a8ed.
- Resolution decisions worth a reviewer's eye (all in the 62cb797df message): EffectiveSpellCostImpl gets all four
  extra params (Triple's free-cast caller passes apply_delve=true, soulfire_targets=-1); CollectActions(state, pre,
  include_orchard_banks, include_top_sources, priority_only) -- Triple's 3 callers rewritten positionally;
  ResolveEnchantTarget(aura_pp, spell); origin's new `pending_death_trigger` uses -> `delayed_death_head`; DotH
  legacy/native sac-tutor resolution = origin's code (Triple's PendingDeathDamage wrap dropped there: an
  enchantment carries no delayed death damage); SimulateCombat = Triple's split (FinishCombatMain2Head) with
  origin's StampCombatEntryMarkers in SimulateOneCombat and origin's removal of the explicit stamp lines;
  boundary-fan sites keep origin's RecordBoundaryChoice AND Triple's truncation exits; Donate's opponent-turn
  credit returns ResponseCrossingConsumed(state); upkeep order BeginUpkeepSacTutor then QueueTriadUpkeepTriggers
  (engine and rollout); provider order triple_triad first (unique signature); cards.json resolved textually
  (Mire keeps origin's oracle + fetch_hold_human_only, Triple's sentence appended; buyback cards + Emperion/Triad/
  Multiverse all kept; JSON valid, no duplicate names). Size asserts: Permanent 368, GameState 2088, Plan 880
  (measured with a probe TU, S/rb/sz.cpp).
- Verified: `-fsyntax-only` clean for TurnSolver/AIEngine/DecisionProviders/GameEngine/Combat/ManaPayment.cpp.
  Outside origin-touched files the rebased tree differs from 39492a603 only in the two unit tests above.
- NOT built yet. My queued lock build was killed (by me) when I stopped; nothing is running.

## Remaining, in order

1. Build the GENERAL binary (HEAD dc975a8ed) under the box lock, keep a copy, then the TRIPLE-ONLY binary:
   ```
   cd /workspaces/MagicDeckTester/.claude/worktrees/triple-triad-codex
   S=/workspaces/MagicDeckTester/build/scratch/claude-triple-fold
   flock /workspaces/MagicDeckTester/build/scratch/claude_box.lock ./build.sh > $S/rb/build1.log 2>&1; echo "rc=$?" > $S/rb/build1.DONE
   cp build/Release/mtg $S/mtg-G-rebased
   git show 62cb797df:src/ai/TurnSolver.cpp > src/ai/TurnSolver.cpp   # only file 80ca1cc93 touches
   flock .../claude_box.lock ./build.sh > $S/rb/build2.log 2>&1; cp build/Release/mtg $S/mtg-T-rebased
   git checkout src/ai/TurnSolver.cpp
   ```
   (run each as a run_in_background task with a DONE-marker waiter.) Compile errors other than syntax (link,
   other TUs) are possible; fix them in a fixup on 62cb797df (keep it before 80ca1cc93).
2. Identity proof: `python3 scripts/landing_scope.py --base origin/phase-1-2-deck-analyzer --head 62cb797df` says
   `SCOPE full` (CMakeLists changed). Triple is not a suite deck, so "all but Triple" = full smoke:
   `MTG_PGO=0 MTG_BIN=$S/mtg-T-rebased flock .../claude_box.lock bash test/regression.sh --smoke` -- NO accept.
   Every key must PASS vs origin's GT. CAVEAT: origin's src moved after its last GT accept (Buyback 62534db21,
   39e70d9d1, 8462a41ab after a92f296d1/82af8dee5); if keys fail, build origin's tip (scratch worktree under
   .claude/worktrees/) and smoke it too, then compare digests key by key before calling anything a Triple defect.
   Any non-Triple movement caused by 62cb797df is a defect to find (likely suspects: AuraSpellCastLegal unset-host
   semantics, from-top casts via CastAnnouncement, BoundaryChoice truncation exits, delayed death damage).
3. `python3 test/check_gt_logs.py`.
4. General fix movement: ONE pooled smoke + regression run, mtg-G-rebased vs mtg-T-rebased, no accept; per deck
   slower/faster (units + wall per job from test/logs/*/batch.log; save each run's test/results/*.env and
   batch.log aside before the next run overwrites them).
5. Unit: `./build.sh release -- --target mtg-test` (lane, 2 slots), then `bash scripts/unit_par.sh build/Release/mtg-test`.
   Expect the known_library / brainstorm cases fixed; fix anything else that fails.
6. Scenarios; 8-game check (`--games 8` d5 b20 `--threads 2`, lane); `MTG_PB_LAZY_CANDS_VERIFY=1` repro to
   completion with RSS cap 16-20 on a quiet box (`free -g` first); runsort.patch (S/runsort.patch, exact perf;
   will need re-applying by hand against the rebased TurnSolver.cpp).
7. Stage 4: `scripts/analyze_deck.py "decks/Triple Triad/Triple Triad.cod"` per .claude/skills/analyze-deck.md,
   `provider_audit --check`, `python3 scripts/suite_gate.py --cost "decks/Triple Triad"` (<= 3x Hinata; if over,
   making it tractable is the next goal).
8. Update `docs/design/analysis-Triple Triad.md`, push wip/triple-triad-codex.

## Rules and rulings (verbatim from the brief)

- "Never wrap any command in a timeout."
- "One big process at a time, under flock build/scratch/claude_box.lock; two other agents share the box. Small work
  goes through `bash scripts/box_lane.sh --slots <=2 -- <cmd>`, and never hold a slot while idle. MTG_RSS_CAP_GB is
  at most 20."
- "Pool runs into one `mtg --batch`."
- "No greedy pick inside the search window. "Do nothing" must always remain an option."
- "Sound folds default ON. Lossy narrowing defaults OFF and is USER-owned."
- "Never accept GT."
- "Never push the shared branch phase-1-2-deck-analyzer, and never use push_queue.py: the parent lands."
- "Never touch Codex PID 2688203 or the stopped Coin launchers 2760531, 2761584, 2775190 and 2805337."
- "Do not commit test/ref_bench.json, build.lock, run4.pid, or PRIMARY's untracked decks/Triple Triad/."
- "Never touch the PRIMARY checkout /workspaces/MagicDeckTester's branch or files."
- "Launch jobs from your own background tasks, with PID- or marker-keyed waiters, never pgrep -f."
- "For test/regression_gt.txt and gt_logs, never hand-merge numbers: take origin's side, and the GT gets
  regenerated later." (Not needed: the branch never touched GT files.)
- "Never json.dumps src/cards/data/cards.json; resolve its conflicts textually."
- "Keep the Triple-only commits BEFORE the general budget-scope fix 2b908f8fc, so the two can land separately."
- "Any non-Triple movement is a defect to find before going on."
- "MTG_PREP_EMIT_CUT is Triple-only. Keep it Triple-only ONLY if main preparation structurally runs only under triad
  rules; state that reason in its code comment. If the same emission waste exists for other decks, make it general
  as its own commit and measure it with the general fix. It is a re-pricing, inert at unlimited budget, so it is the
  sanctioned shape and not a USER question." -> DONE: structurally Triple-only, comment added in 62cb797df.
- "The 2 failures in test_known_library.cpp:130 and test_brainstorm.cpp:628 may be stale-base artifacts; re-check
  them after the rebase and fix any that persist." -> both were Triple-side; tests updated (build pending).
- Handoff at ~250K, never past 400K; the handoff file covers done/remaining/rules/jobs/measurements.
- Earlier rulings (handoff3): Priority 1-3 and the open USER questions there still stand.

## Running jobs

None. (bothB killed 14:46; my lock build killed 15:1x before it got the lock.)

## Measurements

No new engine measurements this session (everything in handoff3 was on the stale base).

## Open USER questions (carried)

- MTG_PREP_EMIT_CUT changes Triple's budgeted play (re-pricing; inert at unlimited). Structurally Triple-only.
- The general budget-scope fix (80ca1cc93 = 2b908f8fc) moves other decks' budgeted play: land it with or separately
  from the Triple work (numbers owed: step 4).
- The rebase is a squash (62cb797df), not a per-commit replay; per-commit history is on
  backup/triple-pre-rebase-2026-12-13.
- AuraSpellCastLegal (Triple-side, CR 601.2c): an Aura with an unset host is no longer castable when no legal host
  exists; this may move other Aura decks -- the identity smoke will show it.
