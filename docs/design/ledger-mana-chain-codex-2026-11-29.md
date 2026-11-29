# Mana-chain fix queue: handoff ledger (Claude session 9ae25e19 -> Codex), 2026-11-29

**This is a current-state snapshot, updated in place.** The older append-only log is
`docs/design/handoff-mana-chain-to-claude-2026-11-17.md` (2000 lines; its 11-22 "CODEX TAKEOVER" section is stale).
Both live on branch `wip/batch-1120b` (worktree `.claude/worktrees/batch-1120b`). A copy of this ledger rides each landing
onto `phase-1-2-deck-analyzer`.

**Last updated: 17:50 UTC 11-29.**

## If you are Codex picking this up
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
- **No landing in flight.** Claude's queue entry is gone; the next landing joins fresh from a new worktree off origin.

## B. After that
- **wip/ds-slow** next (agent "ds-slow 4", not launched): `logs/ds-slow/ds-slow-handoff3.md` -- rebuild, test and
  verify the parked `logs/ds-slow/uo-memo-nearest.patch` (MTG_UO_DFS_MEMO_NEAREST, memo at the apply site's
  nearest-order search, 4,693 failing searches walked in full), then re-profile. Note: binaries under build/ read
  cards.json from the PRIMARY checkout, so run units in a tree on the current origin. ds-slow CI 46277657733 running.
- **wip/gal-oracle**: gal 2 stopped (HEAD 664930b38, handoff `logs/gal-oracle/gal-oracle-handoff2.md`): TAP_GOAL_FOLD
  deleted; MTG_ORACLE_FEED_SIM + MTG_ORACLE_FED_DUP_FOLD (check modes 0 mismatches, digests identical); FED_DOM_FOLD
  (the lever for the {1}{U}{G} probe cap) fix 4d9765c7e unbuilt. Agent "gal 3" running (brief
  `build/scratch/gal_oracle_brief3.txt`, handoff `logs/gal-oracle/gal-oracle-handoff3.md`): build + test, uncapped?,
  60-game A/B, docs, squash. It stops and reports if tables stay capped (stuck-line rule).
- **wip/gal-oracle**: agent stopped at handoff (499K, over limit). Commits 72bd1f9f4, 6f309e0c3, ad7ab42f3: three
  oracle-only folds (MTG_ORACLE_FED_ZERO_FOLD, MTG_ORACLE_PURE_FACE_FOLD, MTG_ORACLE_TAP_GOAL_FOLD), one decision 72 s ->
  45-49 s, tables still at the probe ceiling. Windows CI 46253080635 RED: 2 of its 4 new units fail
  (test_mana_oracle.cpp:2434 fed-fold table size, :2544 tap-goal fold skipped nothing); TAP_GOAL_FOLD redid 17/24
  plans in full on s30076055 (do not keep it ON until understood). 60-game measurement NOT run. NOT landable.
  Next agent should also try an exact cut of the feed-colour retry (gate 1129a: 43.6M tried, 0 paid).
  Next agent (not launched): compile/run units, run the 60-game A/B (`logs/gal-oracle/ab.sh`), then the leftover
  converter-chain case. Read `logs/gal-oracle/gal-oracle-handoff.md`.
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
  Yields to land-1202's validation. On DONE: `mana_clean.py status`, commit the record (`git add -f` the report +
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

## E. Open USER questions
None. MTG_EF_CEIL_DEVOTION was answered: it stays ON.
