# Mana-chain fix queue: handoff ledger (Claude session 9ae25e19 -> Codex), 2026-11-29

**This is a current-state snapshot, updated in place.** The older append-only log is
`docs/design/handoff-mana-chain-to-claude-2026-11-17.md` (2000 lines; its 11-22 "CODEX TAKEOVER" section is stale).
Both live on branch `wip/batch-1120b` (worktree `.claude/worktrees/batch-1120b`). A copy of this ledger rides each landing
onto `phase-1-2-deck-analyzer`.

**Last updated: 10:35 UTC 11-29.**

## If you are Codex picking this up
Claude stops when its usage runs out. When it does, its subagents and `run_in_background` waiters stop too. Detached
(`nohup`/setsid) chains keep running, but **nothing reacts when one finishes unless you look**. The standing program is the
USER's *"Please continue autonomously overnight."*: run the mana_clean gates and the fix queue, and keep the box busy.

1. **Verify first:** `free -g`; `fuser build/scratch/claude_box.lock build/scratch/claude_build.lock` (then
   `ps -o pid,etime,args -p <pid>`); `cat build/scratch/<job>/*.pid` with `kill -0`; then
   `python3 scripts/push_queue.py status`, run from `.claude/worktrees/land-1201`.
2. **Push queue identity:** Claude's entry is `839667a3a15d:wip/land-1201`. Set
   `MDT_PUSH_QUEUE_ID=839667a3a15d:wip/land-1201` to act as it (`land`, `requeue`, `leave`). If Claude stopped while head
   of the queue, either finish the landing (section A) or `leave`. A silent head is reaped after 45 min.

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

## A. Landing in flight: wip/land-1201 (worktree .claude/worktrees/land-1201)
**State at 10:35:** HOLDS THE LEASE since 09:18. Units PASSED (UNIT.DONE rc=0, 10:01); tiers running. The validation, `push_queue.py hold -- bash
build/scratch/land-1201/validate.sh` (PID in `build/scratch/land-1201/validate.pid`, log `validate.log`), rebased onto
origin `1d7708cc5` (head `a2624d714`). Its steps:
1. src changed, so it settles for 200 s, then builds under both locks;
2. runs units (`UNIT.DONE`) and `MTG_PGO=0 test/regression.sh --both` (`TIERS.DONE`, `tiers.log`).

Contents (oldest first):
- the 1128a, 1128b and 1128c gate records;
- BS leftover fold (MTG_ORACLE_LEFTOVER_FOLD);
- Beasts (MTG_REDUCER_ORDER_DOMAIN, Nykthos payer route, devotion growth bound);
- DS round 5 (MTG_VISIBLE_CLOSER_KEEP, play change);
- Knights/DS oracle gap (MTG_ORACLE_DIG_PIN_COVER, MTG_ORACLE_FEED_COLOR, oracle-only);
- BS oracle CPU (MTG_ORACLE_PARETO_FAST, MTG_ORACLE_BP_RETAIN, MTG_ORACLE_BACKSTOP_UNITS, oracle-only; capped sample
  passed 09:17: play 7/7 identical, 0 flag diffs);
- DS unlock-order tree (MTG_UO_DFS_REDUCER, exact; Windows CI passed on wip/ds-slow).

The prebuild before the rebase passed 4362/4362 units.

**To finish it:**
1. When `TIERS.DONE` and `UNIT.DONE` show rc=0, or the tiers report only expected play moves (Beasts, DS round 5; the
   Beasts levers and DS round 5 change play), accept GT:
   `MTG_PGO=0 bash test/regression.sh --both --accept-with-regressions="Beasts reducer-order/Nykthos + DS round 5 visible-closer play changes; DS unlock-order tree + oracle-only changes are play-identical"`.
   Then commit GT (`git add test/regression_gt.txt test/gt_logs`).
2. `python3 test/check_gt_logs.py` and `python3 scripts/check_references_safe.py`.
3. `python3 scripts/push_queue.py land`.
4. Background `gh run watch <id> --interval 60 --exit-status` (from `gh run list --branch phase-1-2-deck-analyzer
   --limit 1`).
5. `git -C /workspaces/MagicDeckTester pull -q --rebase`.
6. **If the tiers show unexpected regressions:** `push_queue.py requeue`, investigate, and never hold the lease while
   debugging (2 h maximum).

## B. Next landing (build it on the new origin after A lands)
Cherry-pick, rebuild, units, then join the queue:
- **wip/wf-fix** (worktree wf-fix): Worldfire walk bound + `MTG_MANA_CACHE_LENS_KEY`, commits through `094c59494`. Report
  in `logs/wf-fix/cut4_results.txt`.
  - The cache-key fix changes Extra Turns play, so it needs GT.
  - CPU vs levers-off is +1.84% total (Cyclone +1.9%, Worldfire +1.8%).
  - A/B over 6,900 games: all shapes net 0, Cyclone +1 (it recovers at d8 b0).
  - Units 4356/4356.
  - Expect a ManaPayment.cpp conflict with DS round 5. Windows CI run 46247553366 was in progress at 09:35.
- **wip/ds-slow** cut 2 DONE (agent finished 10:30): `06d80ad38` (MTG_UO_DFS_MEMO transposition memo + MTG_UO_DFS_WIDE
  wide tree, exact, default ON; Patrician Geist folded into MTG_UO_DFS_REDUCER) + handoff `2b6b59deb`. DS200 583G -> 366G
  instructions (pre-regression 181G); digests identical; VERIFY 0 mismatches over 79K tree searches. Units move only via
  the priced ceiling on the repro block (play-identical; needs GT units accept). Cherry-pick 06d80ad38 only (sits on
  cd9a5e0b1 = a2624d714 in A). Full units: lane job `build/scratch/ds-slow/units2.sh` (PID `units2.pid`, marker
  `UNITS2.DONE`). Windows CI 46252135690. Next DS step (agent "ds-slow 3", not launched): cheaper memo equality (library
  mutation stamp, est. -15-20% repro), then re-profile apply-site blocks; read `logs/ds-slow/ds-slow-handoff2.md`.
- **wip/gal-oracle** (agent launched 09:24, brief `build/scratch/gal_oracle_brief.txt`): Galadriel oracle-on cost (~180
  core-s/game vs 1.9 s estimated), oracle-only exact cuts. It branches off land-1201 (pre-rebase), so cherry-pick its new
  commits. Handoff `logs/gal-oracle/gal-oracle-handoff.md`.
- **Gate 1129a record** (section C) when it finishes.

## C. Filler gate 1129a
- **Chain:** `build/scratch/claude_gate_1129a/chain.sh`, PID in `chain.pid`; files `status`, `gate.log`, `DONE`.
- **Run:** name `claude-queue-20261129a`, worktree `.claude/worktrees/gate-1129` (tree = origin c24ed0f05 + earlier land
  work). It covers 15 decks x 5000 games in chunks of 20: angels, dragons, dragonstorm, mill, sea_creatures, stuffy_doll,
  morph, stompy_surprise, selesnya_lifegain, midrange_burn, creature_giving, mirrorwing_dragon, merfolk_turns,
  unpredictable_cyclone, beasts.
- **History:** it really started at 07:14 (earlier attempts lost their in-gate PGO build at each yield). It yields to the
  land-1201 validation.
- **On DONE:** in gate-1129, run `python3 scripts/mana_clean.py status` and read the report in
  `logs/mana_clean/claude-queue-20261129a/`. Write a commit like the 1128c record (`git add -f` the report), then
  cherry-pick it into the next landing.
- **If the chain died without DONE:** relaunch `nohup bash build/scratch/claude_gate_1129a/chain.sh &`. It resumes,
  because run.json exists.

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
