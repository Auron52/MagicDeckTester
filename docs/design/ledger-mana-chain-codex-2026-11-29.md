# Mana-chain fix queue: handoff ledger (Claude session 9ae25e19 -> Codex), 2026-11-29

**This is a current-state snapshot, updated in place.** The older append-only log is
`docs/design/handoff-mana-chain-to-claude-2026-11-17.md` (2000 lines; its 11-22 "CODEX TAKEOVER" section is stale).
Both live on branch `wip/batch-1120b` (worktree `.claude/worktrees/batch-1120b`). A copy of this ledger rides each landing
onto `phase-1-2-deck-analyzer`.

**Last updated: 21:30 UTC 11-29. Claude is at ~1% usage: expect Codex to take over from here.**

## If you are Codex picking this up
**Live jobs at handoff (21:30):** gate 1129b chain (`build/scratch/claude_gate_1129b/chain.pid`, elves tail, ~2 games
left; on DONE write its record per section C, from worktree land-1201); land-1203 prebuild in the lane
(`build/scratch/land-1203/prebuild2.pid`, `PREBUILD2.DONE`). Not in the push queue. Then: cherry-pick the 1129b record
into land-1203, `push_queue.py join` (as `MDT_PUSH_QUEUE_ID=839667a3a15d:wip/land-1203`), `wait`, validate under
`hold`, accept GT, land, CI watch, pull primary (section A). Galadriel + Dragonstorm CPU lines are PARKED (section B).
Claude stops when its usage runs out. When it does, its subagents and `run_in_background` waiters stop too. Detached
(`nohup`/setsid) chains keep running, but **nothing reacts when one finishes unless you look**. The standing program is the
USER's *"Please continue autonomously overnight."*: run the mana_clean gates and the fix queue, and keep the box busy.

1. **Verify first:** `free -g`; `fuser build/scratch/claude_box.lock build/scratch/claude_build.lock` (then
   `ps -o pid,etime,args -p <pid>`); `cat build/scratch/<job>/*.pid` with `kill -0`; then
   `python3 scripts/push_queue.py status`, run from any worktree.
2. **Push queue identity:** Claude's entries are `839667a3a15d:wip/<branch>` (set `MDT_PUSH_QUEUE_ID` to act as one:
   `land`, `requeue`, `leave`). If Claude stopped while head of the queue, either finish the landing (section A) or
   `leave`. A silent head is reaped after 45 min.

## Box rules (USER rulings, all in CLAUDE.md)
- **One big engine process at a time** under `flock build/scratch/claude_box.lock`, with `MTG_RSS_CAP_GB=38..40`, and
  `MTG_PGO=0` for A/B and timing.
- **Small jobs** go through `scripts/box_lane.sh --slots N` with N <= 2.
- **Agent builds:** `flock build/scratch/claude_build.lock bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- env MTG_BUILD_JOBS=2 ./build.sh`.
  A single target needs the mode first: `./build.sh release -- --target mtg`. Wait ~200 s after edits (the 9p clock
  lags).
- **Prebuild trick:** `flock build/scratch/claude_box.lock env MTG_BUILD_JOBS=12 ./build.sh` in a tree makes the later
  validation build nearly a no-op.
- **Never:** `timeout`, merges, `pgrep -f` waiters. Waiters use `kill -0 <pid from a .pid file>` or a DONE file.
- **References** are commit-only; run `python3 scripts/check_references_safe.py` before any push or worktree removal.
- **Filler gates** (`build/scratch/claude_gate_*/chain.sh`) run only while nobody else waits on the box lock. They yield,
  killing their in-flight attempt; `mana_clean.py run --resume` keeps finished chunks.
- **Play and adoption rulings:**
  - NO GREEDY PICK INSIDE THE SEARCH WINDOW.
  - "Do nothing more" is always an option at every search root.
  - A sound collapse defaults ON; a lossy narrowing needs its A/B; everything must stay findable at unlimited budget.
  - "cut CPU": suite headroom never justifies CPU.
  - Cast order is USER-owned: never change ranks; use an order rescue instead.
  - GT goes with every default-ON play change.
  - Adoption bar: the average at play settings. Adopt if many decks gain, mitigate the few that get worse, ignore seed
    noise and clairvoyant losses; d0 barely counts.
  - Check every slower game at `--depth 8 --budget-ms 0`.
- **Subagents:** hand off at about 250K tokens, stop by 350K, never exceed 400K, and never push the shared branch.
- **Status timer:** every overnight run gets a session-only 2-hourly status timer (`CronCreate`, `durable: false`).

## A. Landings
- **land-1201 LANDED e1d70e7a4** (10:53). CI PASSED.
- **land-1202 LANDED 34ce87f79** (16:54): wf-fix squash (WF line levers + MTG_MANA_CACHE_LENS_KEY), ds-slow UO memo/wide
  + MTG_LIB_SEAL, gate 1129a record. GT accepted (WF levers move Blood Sun etc.; the 3 slower searched Blood Sun games
  recover at d8 b0; Lens key moves Extra Turns at the same score). Units 4406/4406. Shared CI 46286645302 watched.
- **land-1203 NOT QUEUED** (left the queue 21:22 at the head so the gate 1129b elves tail is not killed; rejoin with `push_queue.py join` from the worktree after gate DONE + record). Worktree `.claude/worktrees/land-1203`
  off origin 34ce87f79: `e6ddacfd0` = ds-slow 0c4cd8ddf (MTG_UO_DFS_MEMO_NEAREST, exact). Add the gate 1129b record
  before the lease. Prebuild in the lane (`build/scratch/land-1203/prebuild2.sh`, `PREBUILD2.DONE`); queue waiter log
  `build/scratch/land-1203/wait.log`. At the lease: nohup `push_queue.py hold -- bash build/scratch/land-1203/validate.sh`;
  expect play-identical tiers (units only via the priced ceiling, DS); accept, check_gt_logs, refs, land, CI, pull.

## B. After that
- **wip/ds-slow** (rebased on 34ce87f79): ds-slow 4 STOPPED at handoff (`logs/ds-slow/ds-slow-handoff4.md`).
  - `0c4cd8ddf` MTG_UO_DFS_MEMO_NEAREST: exact (verify 0), units 4407/4407, CI passed; DS200 356.7G -> 348.3G (-2.3%),
    repro -3.3%. READY to land.
  - `41abe7b79` MTG_UO_RITUAL_BOUND: measured DEAD (DS200 348.32G -> 348.08G, repro +0.07%, digests identical) ->
    reverted on wip/ds-slow as `b9c635b3e` (pushed). Do not cherry-pick either.
  - Profile now: enumeration-site any-mode tree 57.9% of the repro, 55,954 searches, none pays.
  - Next landing: a worktree off origin with `0c4cd8ddf` + the gate 1129b record; GT units-only (play-identical).
  - **DS CPU line PARKED 21:40** (diminishing: last two cuts -2.3% and 0%). Dragonstorm 1,826G -> 348G per 200 games
    since the regression; 181G before 945228291. The remaining cost is the enumeration-site any-mode tree proving lines
    unpayable (57.9% of the repro); a further cut needs a new idea, not another small fold.
- **wip/gal-oracle: PARKED 18:25 (stuck-line rule: three agents, tables still capped).** HEAD 448705eb0; handoffs
  `logs/gal-oracle/gal-oracle-handoff{,2}.md` + gal 3's results in `logs/gal-oracle/r2/README.txt`.
  - Kept, exact (check modes 0 mismatches, digests identical), CPU effect NOT yet measured on Galadriel: FED_ZERO_FOLD,
    PURE_FACE_FOLD, MTG_ORACLE_FEED_SIM (feed-colour retry cut), MTG_ORACLE_FED_DUP_FOLD. TAP_GOAL_FOLD deleted.
  - **MTG_ORACLE_FED_DOM_FOLD must be DELETED before anything lands** (agent's own lever: ~9x MORE oracle CPU on seed
    30076004 -- 11.4e12 vs 1.27e12 instructions -- and no verdict gained; "cut CPU"). Its _CHECK mode is also defective
    (compares only against options recorded before the folded subtree).
  - Why still capped: each {1}{U}{G} table (4 Rumble Arena + 4 Crystal Grotto converters) is genuinely wide under the
    131,072-probe ceiling; freed probes just buy more paying sets of incomparable options. Next idea (not attempted):
    Pareto admission INTO the payment table as options are recorded, scored on what the verdict reads, so tables finish.
    Crackle X=14 tables are a second, untouched family. Galadriel stays out of the gates until then.
  - Raise with the USER only if a new approach is needed beyond that idea; no successor agent without a new plan.
- **Worldfire residual agent** (D1) not launched.

## C. Filler gates
- **1129a DONE 11:06** (15 decks x 5000, identity byte-identical; MISS 26821, ORACLE-GAP 7857). Record `c2582588d` on
  wip/gate-1129, carried into land-1202 as `7320f35aa`. Top: unpredictable_cyclone 39546 (CAPPED-DECISION 27497,
  APPLY-DROP 7517), mirrorwing_dragon 12218 (ENUM-GAP 9831), selesnya_lifegain 6671 (DOMINATED-CREATURE 4020), beasts 4546
  (ORACLE-GAP 3118), stompy_surprise 2931, merfolk_turns 2387. Note: "feed colours: 43.6M named feed units tried, 0 paid"
  (the 458632474 feed-colour retry) is a large oracle CPU sink worth an exact cut.
- **1129b RUNNING** (launched 11:12): `build/scratch/claude_gate_1129b/chain.sh` (PID `chain.pid`; `status`, `gate.log`,
  `DONE`), name `claude-queue-20261129b`, worktree `.claude/worktrees/land-1201` (= origin e1d70e7a4). Decks: elves,
  storage_lands (never gated), 1_drop_burn, breaching_dragonstorm, knights, shadowborn_apostle, treasure_hunt, fluctuator.
  18:50: in a long ELVES tail (oracle-on elves games take ~1.8-2 h each; SLOW-GAME lines in
  `.claude/worktrees/land-1201/build/scratch/mana_clean/claude-queue-20261129b/on.*.err`; 8/28 workers busy). Elves is a
  second oracle-cost problem like Galadriel (follow-up D). On DONE: `mana_clean.py status`, commit the record (`git add -f` the report +
  `test/mana_clean.json`) like `c2582588d`, cherry-pick into the next landing. Chain died without DONE: relaunch it (it
  resumes).

## D. Open findings and follow-ups (queue order)
1. **Worldfire residual:**
   - Cut the remaining +1.8–1.9% CPU on Worldfire and Cyclone.
   - APPLY-DROP-ORDER (14 events per 2,000 games: Brainstorm cast before Personal Tutor) needs a tutor-before-draw ORDER
     RESCUE, never a rank change.
   - The fix agent is not yet launched, waiting for lane room.
2. **Dragonstorm:**
   - Remaining unlock-order cost: 366G per 200 games vs 181G before 945228291 (next: memo compare, see B).
   - DS shared judge (Apex any-colour credit) needs an A/B.
3. **MTG_EF_CEIL_DEVOTION:** a second CPU cut (it costs ~+1.8% of Beasts instructions; it stays ON because off is an
   unsound gate).
4. **Beasts:** Nykthos ENUM-GAP, Kaheera #3, O2.
5. **1128c triage:** five_colour (CAPPED-DECISION 10974, APPLY-DROP 2038, ORACLE-GAP 1168), goblins CAPPED-DECISION
   14052, anti_lifegain ORACLE-GAP 3922, boars DOMINATED-CREATURE 1969.
6. **Other decks:** 1 Drop Burn #9, Stuffy Doll #5, Creature Giving #6 (stays on SG50, USER), Hydras capped decisions.

7. **Elves oracle cost:** oracle-on games ~1.8-2 h (gate 1129b). Same family as Galadriel? Profile one SLOW-GAME repro
   (`--seed 30002323 --game-index 2323 --games 1`) before sizing a gate again.

## E. Open USER questions
None. MTG_EF_CEIL_DEVOTION was answered: it stays ON.
