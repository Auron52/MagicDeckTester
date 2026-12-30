# Recursion analysis -- I24 -> next agent (Codex) handoff (2026-12-28 19:50 UTC)

Worktree /workspaces/MagicDeckTester2/.claude/worktrees/recursion, branch recursion-analysis (LOCAL: never push, never join
the push queue; the parent session lands). Ledger: docs/design/analysis-Recursion.md, section "## I24 integration" (end of
file) plus the Stage 6a block after it. Scratch: /workspaces/MagicDeckTester2/build/scratch/claude/recursion/i24 (call it $I).
Binary: build/Release/mtg (= f24541919 src = HEAD:src; do not rebuild Release while the run below reads it).

## Done (commits, I24)
- 92a904ea27 scripts/play_invariants.py: `gy_order` and `rummage` wired (KNOWN_TYPES + per-type HARD frame checks
  FRAME_CHECKS; rummage replied with its `def` flags), unit test test/play_invariants_test.py (OK). Ledger: verify_deck
  record, sweep `commit:/seeds:/games:/flags: 0 unresolved` lines, cost gate v6 both modes, the stale "units IS the gate"
  wording replaced by a dated note. play_invariants re-run alone: PASS 8 games / 347 decisions / 0 hard / 0 advisories.
- bb860abeb0 ledger Stage 6a (I21 draft + I22 fixes J/K/C/B/L table, fetch-hold disclosure, INERT sign-off, D-1 closed).
- Stray untracked file `1` at the worktree root removed (a units dump from 2026-12-27, junk).
- NOT committed (working tree): test/regression_cases.sh, the Recursion suite rows (DECK_FILE/DECK_PROF; smoke d0 1001x1000,
  d3 1001x50 b10, d5 1001x25 b20; regression d0 2002x1000, d3 2002x50 b10, d5 2002x100 + 3003x100 b20, b0 backstop 30051x3
  at d3 and d5; overnight ENTRY d0 4004/6006/8008/10010 x2000, d3 4004x125 b10, d5 4004/5005/6006/7007 x300 b20, b0
  backstops 30031x1 and 30011x1 at d3 and d5). Commit it TOGETHER with the accepted GT (step 1 below).

## RUNNING (do NOT kill; started by I24)
Pooled tier run: `THREADS=3 MTG_PGO=0 MTG_RSS_CAP_GB=12 MTG_BUILD_JOBS=3 taskset -c 20-22 bash test/regression.sh --smoke
--regression --overnight --deck=recursion`
- PID 2079197 (setsid'd bash; its child harness bash 2079198; the engine batch PID is in test/logs/combined/side/batch.pid,
  currently 2081649).
- Wait: `while kill -0 2079197 2>/dev/null; do sleep 30; done; cat $I/tiers.DONE`
- DONE marker: $I/tiers.DONE (contains rc=N). Console log: $I/tiers.log. Harness logs: test/logs/combined/ (batch.log,
  batch.err, manifest.json, wins/), test/logs/{smoke,regression,overnight}/ result files after the compare.
- State at 19:49 UTC: side stages (scenarios, viewer protocol check, subopt) all rc=0; 11 of 22 jobs finished (smoke d5,
  regression d5 x2, overnight d5 4004/5005, all b0 backstops); remaining overnight d5 6006/7007, the d3 and d0 jobs. Batch
  CPU 23,512 s so far, ~22 CPU-s per d5 game; expect DONE around 21:00-21:30 UTC. Heartbeat 3/3 busy.
- b0 backstops reproduced the screen exactly (30011 d5 198,285 units; 30031 d3 23,116).
- rc is EXPECTED to be non-zero: new keys have no GT yet.

## Remaining, in order
1. When tiers.DONE exists: read each tier's result (tiers.log tail, test/logs/<mode>/). Every Recursion key is NEW. Check
   for crashes/abandoned games (an abandoned b0 game = a FAIL to root-cause, not to re-screen). Then accept with the SAME
   filter, one tier at a time (or all three in one call):
   `bash test/regression.sh --smoke --regression --overnight --accept --deck=recursion`
   Then `python3 test/check_gt_logs.py`, and `git diff test/regression_gt.txt`: ONLY recursion_* keys plus header lines may
   change. Commit test/regression_cases.sh + test/regression_gt.txt + test/gt_logs/recursion_* + test/job_cost.tsv
   in ONE commit. (Optional: Green Stompy also added its row to test/suite_cost.json via suite_gate --measure.)
2. Re-run `python3 scripts/verify_deck.py decks/Recursion/Recursion.cod` pinned (`taskset -c 20-22`, MTG_RSS_CAP_GB=4):
   regression_tiers and suite should now PASS; claude_sweep should PASS (flags: 0 unresolved). Record in the I24 section.
3. Ledger: add the suite-entry result (keys, avg win turns, per-tier CPU) to the I24 section; commit.
4. Final report to the parent (do NOT push or land).

## Measurements (I24)
- Cost gate, suite_gate v6 (`6fcf1d44dc`, branch costbar-sanity), staged at $I/gate (this worktree's decks/; run straight
  from the costbar-sanity tree it resolves the manifest's RELATIVE deck paths against THAT tree and silently drops
  rec_play / rec_d3b10 -- a v6 defect worth reporting). Probe = i22/abL.{out,json,err}, binL, contended box.
  * DEFAULT (wall, the gate): PASS, real wall 16,842.9 / 29,351.8 ms/game = 0.574x (final).
  * --contended: FAIL, units 46,791 / 58,071 = 0.806x > 0.65x; time sanity on wall 0.574x (binL has no bottom_cpu_msec=).
  * CPU estimate 0.445x; wall/CPU Recursion 2.37 vs Hinata 1.83 (contention hit Recursion harder, so quiet wall would be lower).
  * Same seeds only (rec_play vs hin_play, seed 72000, 100 each): wall 0.484x, units 0.780x. Secondary d3 b10: units 0.766x,
    wall 0.446x. I18 v1: 0.621x units / 0.355x CPU.
  * USER-facing: units over-charge Recursion ~1.8x vs time (plan-list price, issue "A"); repricing deferred by the USER.
- Suite run: smoke d5 25 games avg 5.84, 401 CPU-s (16 s/game).

## CPU / process rules
Recursion cores 20-22 (`taskset -c 20-22`; NOT 23: Last Stand's chain is pinned there). At most 3 threads total.
MTG_RSS_CAP_GB on every engine run (12 batch, 4 single). MTG_PGO=0. ./build.sh only, MTG_BUILD_JOBS<=3. No timeouts.
Long runs detached (setsid nohup), wait on `kill -0 <pid>`, never pgrep/pkill by name, never poll a marker of a run you did
not launch (confirm kill -0 first). Free memory is tight (~6-10 GB available): check `free -g` before a big batch.
Never kill a run you did not start.

## USER RULINGS (VERBATIM)
From the I22/I23 handoff:
## USER RULINGS (verbatim)
- Krovikan cover: "...the point is that we try our best to put creatures on top and, if we can't do that, we try our best to have it be the top card in the graveyard so there is some chance of recovering it... So if there is a faithless looting for example we try to discard Krovikan and then Squee or Master of Death on top..." and "Of course the one cover per krovikan is just when you discard 2 cards. If there are more we just go back to the more general order mentioned."
- Q24: "The only order that matters when the whole hand or a set of cards go into the graveyard is creatures above Krovikan..." (adopted variant: non-creatures at the bottom, then Krovikans, then other creatures).
- Second main: "I consider it a bug if we have to open main 2 just to reconsider options." and "Unless it is truly something relevant to going after combat (like the Krovikan Horror Sacrifice) it should be either considered by the original line or after a breakpoint. We often seem to use the second main as a crutch to fix issues with our line or breakpoint handling."
- Caches: "We can't break "the hit charges what a miss would" for the shared cache. That was an intention design decision to keep games consistent everywhere." / "We cannot afford a huge per-thread cache."
- Memo: "In that case I think it is potentially fine. Does it help any other decks?"
- Cost bar: "I'm the only one who decides when an exception is required" and "Exceptions should be very rare as my goal is to have almost all decks notably faster than Hinata after the keep table is active." Compare "play settings of the deck to play settings on Hinata ... what we ship for the deck."
- Q29: "Let's test further, but if it is consistently an improvement then I suppose so." Q37: "Sure, let's turn it on and perhaps validate a bit more just to be sure."
- Open USER questions (do not settle): PASS_BUDGET_STOP Recursion-only vs generic; the cost measure (units vs CPU/instructions).
2026-12-28 (relayed by the coordinator):
- Viewer INERT params: "6. Those sound fine." (signed off)
- Conflagrate D-1: "5. Face is fine in my opinion. It's unlikely targeting Cavalier is worth it." (closed)
- Cost measure: "As I said, wall time is preferred, but we need an approach that can work under contention as well.
  Regarding the reprice let's wait on that and find out how it would work after we have dealt with the current decks. I'll
  admit that A is kind of an issue. We probably shouldn't allow that. Potentially we could do a wall or CPU time sanity check
  on the bar just to make sure we aren't getting messed up by using units or something else that doesn't effectively track
  wall time."
- "To be clear, the sanity check is not guaranteed to be 0.65 because of contention, but I think we'll assume that it should
  not be above some other number like 0.8 or 0.9 without there being an issue at least worthy of a re-measure."
- "So, essentially, the expectation would be that the deck will still be faster than Hinata even in the worst case."
- "But, to be clear, this is only when running under contention. If we can get more accurate wall numbers and find they
  pass the 0.65 bar we just stop."
- LATEST: "I think I already answered this. The real gate is wall time, but we give some leeway on those numbers if there
  is contention. We may use units or some other measure (CPU time?) for the situation where there is contention."

## Open USER items (carry into the final report; do not settle)
PASS_BUDGET_STOP Recursion-only vs generic; the units-vs-time gap (0.806x units vs 0.574x wall; repricing deferred);
discard analysis UN-RUN (report-only); carried: plan-price calibration, two-card cover, Q42/45/46, Q28 playout breakpoint
rule OFF (failed held-out), Gods Loam fan, Mill fetch fan. Info: suite_gate v6 relative-path defect (above).
