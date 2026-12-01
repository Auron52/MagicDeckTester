# Mana-chain fix queue: handoff ledger (Claude session 9ae25e19 -> Codex), 2026-11-29

**This is a current-state snapshot, updated in place.** The older append-only log is
`docs/design/handoff-mana-chain-to-claude-2026-11-17.md` (2000 lines; its 11-22 "CODEX TAKEOVER" section is stale).
Both live on branch `wip/batch-1120b` (worktree `.claude/worktrees/batch-1120b`). A copy of this ledger rides each landing
onto `phase-1-2-deck-analyzer`.

**Last updated: 15:20 UTC 11-29.**

## 2026-12-01 Worldfire tutor-order pickup

The `wip/wf-residual` follow-up adds a searched tutor-to-top-before-draw plan variant (`MTG_TOP_TUTOR_DRAW_ORDER`, default on) while retaining draw-before-tutor. The six original tutor oracle seeds now clear in five cases; seed 33001048 still emits a report whose dropped `Seething Song` is not in the printed `{Ponder, Personal Tutor}` plan, requiring oracle/apply-path investigation. Full smoke changed only Worldfire/2HG (one slower game recovered at depth 8/unlimited budget); full regression changed only those decks (two faster, zero slower). Fresh A/B: standard Worldfire 2,000 games net 23 turns faster, 2HG 500 games net 1 turn slower, with all 21 individual slower games recovered at depth 8/unlimited budget. The full measurements and remaining order seeds are in `docs/design/worldfire-residual-cpu-2026-11-30.md`. Smoke/regression GT and the 1,527-key consistency check are complete; the code/GT batch is pending queue landing. Other Worldfire ritual/cantrip orders and the wider line-lever CPU premium remain open.

## 2026-11-30 Codex Worldfire pickup (newer than the 11-29 snapshot below)

The Worldfire residual CPU follow-up is committed as `c098b66d6` on `wip/wf-residual`, rebased onto `3f23609e0` and ready to land through the push queue. It adds a sound converter-spent proof to the continuation walk; `MTG_LINE_KEEP_SEQ_WALK_CONV_GATE=0` restores the old fallback. Direct Release A/B on the final code is play-identical for 100 Worldfire and 50 Cyclone games; Cyclone instructions fall 0.416%, Worldfire is flat (+0.001%). Full units pass (4,408 cases, 3,761,820 assertions). Post-rebase smoke passes 263/263 configurations and 82,212 games with no changed game or digest; `check_gt_logs.py` reports 1,527 consistent keys. Both before- and after-rebase reference scans passed for all 323 worktrees. The detailed proof, measurements and exact open order seeds are in `docs/design/worldfire-residual-cpu-2026-11-30.md`.

Worldfire remains **issues** in `mana_clean`: the prior 2,000-game oracle sample has 14 APPLY-DROP-ORDER events. Tutor-before-draw, Ponder-before-Brainstorm and ritual reorder cases need separate payable-order rescue without changing the user-owned cast ranks. The wider line-lever CPU premium remains about +1.6% Worldfire and +1.4% Cyclone on the short diagnostic blocks; the new guard only cuts the converter strand. A full smoke+regression attempt was stopped after finding four Five Colour differences that reproduce on clean-source Release and PGO binaries with this guard both on and off; they are existing regression GT drift, not this patch. The smoke tier is clean.

## If you are Codex picking this up
Claude stops when its usage runs out. When it does, its subagents and `run_in_background` waiters stop too. Detached
(`nohup`/setsid) chains keep running, but **nothing reacts when one finishes unless you look**. The standing program is the
USER's *"Please continue autonomously overnight."*: run the mana_clean gates and the fix queue, and keep the box busy.

1. **Verify first:** `free -g`; `fuser build/scratch/claude_box.lock build/scratch/claude_build.lock` (then
   `ps -o pid,etime,args -p <pid>`); `cat build/scratch/<job>/*.pid` with `kill -0`; then
   `python3 scripts/push_queue.py status`, run from `.claude/worktrees/land-1202`.
2. **Push queue identity:** Claude's entry is `839667a3a15d:wip/land-1202`. Set
   `MDT_PUSH_QUEUE_ID=839667a3a15d:wip/land-1202` to act as it (`land`, `requeue`, `leave`). If Claude stopped while head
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

## A. Landing in flight: wip/land-1202 (worktree .claude/worktrees/land-1202)
**Done before it:** land-1201 LANDED e1d70e7a4 at 10:53 (GT accepted: Beasts + DS round 5 play moves; alchemist d0
gi241 moved by MTG_VISIBLE_CLOSER_KEEP, same T6 win). Shared CI 46254537710 PASSED. wip/ds-slow CI 46252135690 PASSED.

**State at 14:45: REQUEUED 14:14** (back of the queue; no `wait` armed until the finding below is settled).
Validation on origin 6354c5ebd (head a4d305aad): units 4405/4405 PASS; tiers moved 29 cases / 46 games, wider than
expected. Bisect (`build/scratch/land-1202/bis/`, 5 arms over the 46 games): 43 games move from the WF line levers
(MTG_CONT_LINE_KEEP / _SEQ, MTG_LINE_KEEP_SEQ_WALK(_BOUND), MTG_LINE_SEQ_KEEP_MAKER, MTG_LINE_SEQ_ORDER), 3 Extra Turns
games (same score) from MTG_MANA_CACHE_LENS_KEY, 0 from the UO memo/wide. Decks moved by WF levers: Blood Sun (20
games, the only searched SLOWER: d5 s2002 gi93 T6->T7, d5 s3003 gi62 T5->T6, smoke d5 gi5 T4->T5), Alchemist, Niv,
EDF, Selesnya v2, Snow, Dragons, Beasts 2HG, Extra Turns; d0 slower: Bruna gi249, Cyclone gi17 (T6->T9). Blood Sun was
not in the wf-fix A/B. SETTLED 14:50: all 3 slower Blood Sun games RECOVER at d8 b0 (gi93 T5, gi62 T5, gi5 T4; same with
levers on and off) -> budget variance, accept. All 20 Blood Sun moves are MTG_CONT_LINE_KEEP alone (per-flag bisect).
`push_queue.py wait` re-armed (log `build/scratch/land-1202/wait.log`). At the lease: re-run validate.sh as before, then
accept GT with a note naming: WF line levers (MTG_CONT_LINE_KEEP moves Blood Sun; slower games recover at d8 b0) +
MTG_MANA_CACHE_LENS_KEY (Extra Turns, same score); UO memo/wide play-identical.

Contents on origin e1d70e7a4:
- `b2c2dee6d` wip/wf-fix squashed (7743a7a8d..094c59494; Worldfire line levers + walk bound + MTG_MANA_CACHE_LENS_KEY).
  Conflicts with DS round 5 resolved as unions (EngineFlags.h, HeuristicArm.h). Play change (Extra Turns, WF): GT.
- `7c7db07ee` = ds-slow 06d80ad38 (MTG_UO_DFS_MEMO + MTG_UO_DFS_WIDE, exact; units move only via the priced ceiling).
- `7320f35aa` gate 1129a record.
- `e39bcb75a` = ds-slow 3's 08596925e (MTG_LIB_SEAL, exact, play+units identical; DS200 366G -> 331G; Dominance.h
  size-guard conflict resolved to 1776 with both notes). Rebuild + full units in the lane: `build/scratch/land-1202/
  prebuild2.sh` (PID `prebuild2.pid`, marker `PREBUILD2.DONE`); validate.sh now waits for it before building.

**At the lease:** `MDT_PUSH_QUEUE_ID=839667a3a15d:wip/land-1202 python3 scripts/push_queue.py hold -- bash
build/scratch/land-1202/validate.sh` (nohup; same steps as 1201's), then accept GT with a note naming the WF/Extra Turns
play change, `check_gt_logs`, refs, `land`, CI watch, pull primary. Unexpected regressions: `requeue`.

## B. After that
- **wip/ds-slow** next (agent "ds-slow 4", not launched): `logs/ds-slow/ds-slow-handoff3.md` -- rebuild, test and
  verify the parked `logs/ds-slow/uo-memo-nearest.patch` (MTG_UO_DFS_MEMO_NEAREST, memo at the apply site's
  nearest-order search, 4,693 failing searches walked in full), then re-profile. Note: binaries under build/ read
  cards.json from the PRIMARY checkout, so run units in a tree on the current origin. ds-slow CI 46277657733 running.
- **wip/gal-oracle**: agent "gal 2" running (brief `build/scratch/gal_oracle_brief2.txt`; handoff
  `logs/gal-oracle/gal-oracle-handoff2.md`).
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
