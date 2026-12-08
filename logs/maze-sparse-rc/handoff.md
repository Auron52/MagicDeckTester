# Maze's End sparse-ladder residual losers: root-cause handoff (2026-12-08)

Branch `wip/maze-sparse-rootcause` (worktree `.claude/worktrees/maze-sparse-rc`, based on the frozen commit
eb49117a7, src tree e6f7c8f451d3). Scratch: `/workspaces/MagicDeckTester/build/scratch/maze-sparse-rc/`.
Reference binary (frozen, read only): `.claude/worktrees/maze-leaf/build/PGO/mtg`. Variant dirs:
`.claude/worktrees/maze-leaf/logs/vlq_maze_s_end/sparse/variants/maze_s_end/{live,sparse}`.
Seed mapping (verified): block seed S, game gi -> `--seed S+gi --game-index gi`. Shipped play = d5 b20.

## Rules from the brief (verbatim where given)
- USER 2026-11-17: "a deck where the sparse ladder loses to the ladder is investigated, not accepted".
- Every engine job through `scripts/box_lane.sh --slots 1|2 --cap-gb 6 -- <cmd>` with MTG_RSS_CAP_GB set; never
  heavy.lock, never a full-core batch, never PGO (a 32-core Keep Mana measurement holds the heavy slot ~8 h).
- Do not touch km-tb / km-gen / maze-land / maze-leaf queue state. Never touch references/. No timeout, no pkill -f /
  pgrep -f waiters. Do NOT land anything; push only `wip/maze-sparse-rootcause`. Never push phase-1-2-deck-analyzer.
- Do not re-run the capped gi74 d8 b0 without a cheap bounded reason.

## Findings

### s7775000 gi433 (ladder T3 -> sparse T4; d8 b0 T4) -- a SEARCH COMPLETENESS DEFECT, not clairvoyance
- Reproduced: live T3, sparse T4 (digest of sparse = the d8 b0 recovery digest 5971281a858ea875).
- Visible logs identical through T3 main 2. Live wins in T3's END STEP: Manabond trigger, Maze's End activated in
  response (P6 respond), both Maze's Ends redeployed, then a bank activation and the off-main alt win (10 Gates).
- The decision that differs is T1 (MTG_P16_TRACE): live `H1:.../4 H2:.../4 H3:.../3` commits pass 3 (win T3) and replays
  it; sparse `Z0 win4 -> W1 9, W2 9, W3 9, W4 4` commits T4. Leafless pass 3 does not see the T3 win; rollout pass 3 does.
- Depth/budget sweep (`dsweep.txt`): live finds T3 at every depth at b20, and at d2/d3 b0; live ALSO plays T4 at d4..d8 b0.
  At b0 the LAZY LEAF (leafless ladder 1..depth before the ladder, unlimited budgets) misses pass 3 and commits pass 4.
  So the d8 b0 recovery bar cannot recover this game for EITHER arm.
- Mechanism: `EchoEdgeFoldHere` (TurnSolver.cpp ~90311) makes `CrossingLandUncoveredPending` skip the Manabond /
  Burgeoning crossing fan at a constant-leaf edge ("that leaf cannot tell two crossings apart; a deeper pass searches the
  crossing"). Not an identity here: a crossing choice (respond + bank) WINS in the end step of the edge turn. The leafless
  pass k scores it "no win"; pass k+1's FsHorizonExit (TurnSolver.cpp ~126880, and the boundary-fan "First VERIFIED win"
  break ~130650) then trusts that false refutation and exits on its first edge win (T4) before reaching the T3 branch.
  FSW trace (MTG_FSW_TRACE=1 MTG_FSW_TURN=3, `fsw_live_d3.err` vs `fsw_live_d4.err`): same T3 node/plan
  `Thran Portal; Maze's End>Baldur's Gate x2` = tail 3 under the rollout pass at d1, tail 9 leafless at d1, tail 4 at d2.
- Confirmations (`run8`): MTG_FS_HORIZON_EXIT=0 -> live d8 b0 T3, sparse d8 b0 T3, sparse b20 T3 (W4 then finds win 3);
  MTG_LAZY_LEAF=0 -> live d8 b0 T3. MTG_P18_WALK_EDGE_ROLL=0 and MTG_ET_D0_BOUND=0 change nothing.
- Affected shapes: every leafless pass that precedes a horizon-exit pass -- the sparse walk, the lazy leaf (all b0 play,
  incl. the E.8 recovery bar), and likely mode 3 / FIT / escalation probes -- on decks with an in-crossing win (Maze's End).

### s7755000 gi74 (ladder T7 -> sparse T8; d8 b0 capped) -- ASPIRATION (_pab1) x a binding budget, not the lookahead
- Reproduced (3.3 s / 3.8 s per game). T1-T3 identical. Divergence at T4 main 1: live `Maze's End (land), Guild Summit`;
  sparse `The Black Gate (land), Guild Summit`. T4 is a pass-1 decision (cd=1) whose H1 consumes the whole 18000-unit budget.
- Attribution by deck-key arms (`g74k.txt`, dirs under scratch `v/`): sparse + `_xab` (aspiration off) = T7 with live's
  exact unit counts; bare ladder + `_pab_pab1_pabc` = T8 with sparse's exact unit counts. `_xptc` alone: still T8.
- Mechanism (FSW T4 trace, `fsw74_*.err`): pass 1 is first bounded at the previous decision's win (7); every candidate
  fails (tail 9), so the pass is searched again from the root cut. In that re-search the candidate
  `Maze's End; Guild Summit` (variant 2) rolls out to 9 where the unbounded pass rolled it out to 8, so `The Black Gate;
  Guild Summit` (tail 8) is picked instead. Rollout game-cache comment (TurnSolver.cpp ~121935): "a rollout's inner
  depth-1 solves break ties by what the decision has searched before" -- the failed bounded attempt changes that history.
  Single-cache toggles (rollout game, game line, inwin, FS/TT nowin, leaf, solve, id hint, enum, plan, ...) did not
  isolate one cache.
- Budget dependence (`b74b.txt`): at b40, b100, b400 both arms (with and without aspiration) play T7. The loss exists
  only where pass 1 is budget-bound: a budget re-pricing / rollout tie-path variance, findable at larger budgets.

## Proposed fixes
1. gi433 (WIP, commit on this branch): in `CrossingLandUncoveredPending`, keep the edge fold only when no crossing can
   win (`CrossingMayWinInCrossing`: distinct Gates + 2 x Maze's End sources (battlefield + hand) < 10). Flag
   `MTG_CROSSING_EDGE_WIN` default ON (completeness, not a lever; =0 restores the old fold). UNTESTED -- build running.
2. gi74: no completeness defect; option to discuss with the USER: isolate a FAILED aspiration attempt's side effects
   (run it like the lookahead: own memo epoch / no stores), so a failed bound re-searches exactly as heur. Cost: loses
   the bounded attempt's stores that make _pab1 cheap. Not built.

## Running job
- None (2026-12-08 ~07:10 UTC). Binary `.claude/worktrees/maze-sparse-rc/build/Release/mtg` (Release of bf514e166).

## Remaining, in order
1. (done) build.rc == 0.
2. Single games with the new binary (lane, 1 slot): gi433 sparse b20 (expect T3), live/sparse d8 b0 (expect T3), and
   MTG_CROSSING_EDGE_WIN=0 (expect T4 = old).
3. Pooled batch `build/scratch/maze-sparse-rc/fix.manifest.json` (already written: sparse 8 seeds x 500 at shipped
   settings, live s7775000 x 500 as an identity check, gi433 d8 b0 recovery for both arms) with
   `mtg --batch fix.manifest.json --threads 2 --game-log-dir <scratch>/fix.wins` through box_lane --slots 2; compare to
   `maze-leaf/logs/vlq_maze_s_end/sparse/sparse.wins/*` (E.8 changed games: 7705000/493 5->4, 7715000/200 5->6,
   7715000/238 7->6, 7725000/130 6->5, 7735000/261 5->4, 7745000/392 6->5, 7745000/50 6->5, 7755000/74 7->8,
   7765000/313 6->5, 7775000/323 6->7, 7775000/433 3->4). Live at b20 should be byte-identical (rollout leaves fan the edge).
4. Report to the USER: gi433 = completeness fix (play change, needs the normal held-out A/B + GT flow on every deck with a
   crossing-land source, since the lazy leaf / d8 b0 path moves too); gi74 = aspiration budget variance (decision on 2 is
   the USER's).

## Progress (continuation agent, 2026-12-08)
- Step 2 DONE (`run20.txt`, Release binary of bf514e166, lane 1 slot): gi433 sparse b20 T3, live b20 T3 (T1 trace
  unchanged: `H1:347/342 H2:271/233 H3:4/1`), sparse b20 MTG_CROSSING_EDGE_WIN=0 T4 (old), sparse d8 b0 T3, live d8 b0 T3,
  live d8 b0 =0 T4 (old). Fix recovers gi433 in every shape; the flag cleanly restores the old play.
- INERT OUTSIDE MAZE'S END: `CrossingMayWinInCrossing` returns false unless a Maze's End-shaped source
  (`IsMazeOffMainSourceDef`: only `Maze's End` in cards.json; only decks/Maze's End holds it) is on our battlefield or in
  hand, so the predicate reduces to the old `EchoEdgeFoldHere` term. Empirical: `inert.manifest.json` (Storage Lands 40,
  Blood Sun 20, Treefolk 10 -- the non-Maze decks with Burgeoning, i.e. deck_has_crossing_land_put) old PGO vs new Release:
  all three .wins byte-identical, identical job digests AND units.
- Step 3 DONE (`fix.log`, rc 0; comparison `fixcmp.py` -> `fix-results/fixcmp.txt`; all result txt copied to
  `logs/maze-sparse-rc/fix-results/`):
  * fixed sparse vs E.8 live, 8 x 500: net -3 (mean -0.00075, t -0.90), 7 earlier / 4 later, 3874/4000 digest-identical,
    units 0.9889x -- the SAME aggregate as E.8. The fix changes 25 sparse games vs E.8 sparse: 23 same turn,
    s7775000 gi433 4->3 (recovered), s7715000 gi114 5->6 (NEW slower game).
  * live identity: s7775000 500/500 identical (job digest 99e9548cf933afcd, units 15849962 == E.8), and b20 live replays
    of all 23 other changed games identical (`follow.manifest.json`). The fix does not touch live (rollout ladder) at b20.
  * d8 b0 recoveries on the fixed binary (2M-unit cap, as E.8): gi433 3 (ok), 7715000/200 5 (ok), 7775000/323 6 (ok),
    7755000/74 CAPPED again (388 s), 7715000/114 6 (NOT recovered; live is 5).
  * VERDICT: E.8 would still NOT adopt the sparse ladder for Maze's End: 2 unrecovered slower games (gi74 capped, gi114).
- gi114 (s7715114, `run24.txt`, `run25.txt`): the fix makes it WORSE at d8 b0 for BOTH arms (live d8 b0 5 -> 6, sparse
  5 -> 6; MTG_CROSSING_EDGE_WIN=0 restores 5 in every shape; MTG_LAZY_LEAF=0 restores live d8 b0 5; game-line / inwin /
  rollout-game / solve-memo / nowin caches and FS_HORIZON_EXIT=0 do not). b20 sparse: T1/T2 identical; the T3 decision's
  W3 pass now finds its tail-5 line in 189 units (old 1358) and commits a different line (T4: Guild Summit, Maze's End
  fetch, replay Maze's End, Burgeoning; old: Guild Summit, Boros Guildgate). That line does NOT win at T5 in execution: at
  T5's end the hand is Gates Ablaze, Gond Gate x2, Archdruid's Charm, Sea Gate; 7 distinct Gates on the battlefield,
  every Gate tapped, one Maze's End untapped, so no end-step crossing reaches 10. HYPOTHESIS (unverified): the newly
  opened edge fan credits a T5 in-crossing win that the executor cannot reproduce (the tape does not pin the end-step
  crossing + Maze response, or the leafless edge models the crossing's mana differently). Next step: trace the W3
  pass's T5 edge line (MTG_FSW_TRACE=1 MTG_FSW_TURN=5 MTG_FSW_BOARD=1 on the T3 decision) and compare its T5 end-step
  state with the real one.
- PRE-EXISTING (not from the fix): MTG_CROSSING_LAND_STATS on gi114 b20 sparse reads `searched-frame=2 (must be 0)` on
  BOTH the old and the new binary (edge 188 -> 7 with the fix). An unpinned in-window crossing decision: a no-greedy census
  violation to root-cause separately (`run26.txt`).

## Remaining (updated 2026-12-08 ~07:10 UTC; supersedes the list above)
1. Root-cause gi114 (the fix's own regression), per the hypothesis above. The fix is NOT ready to land until it is gone:
   as it stands it trades one d8 b0 game for another (gi433 4->3, gi114 5->6 in both arms), so it is not a pure
   completeness gain.
2. gi74 still caps at d8 b0 (2M units) on the fixed binary; its aspiration amendment is a USER question (not built).
3. Once 1 is fixed: re-run `fix.manifest.json` + `follow.manifest.json` (regenerate with `mkfollow.py`) and check the bar.
   Landing it is a play change: held-out A/B + smoke/regression GT for Maze's End only (inert elsewhere, shown above).

## Round 2 (coordinator 2026-12-08 ~07:00 UTC): the NO-GREEDY census defect, gi114, re-run
Coordinator brief (verbatim): "FIRST the pre-existing NO-GREEDY violation ... Find which site makes the
Manabond/Burgeoning crossing choice greedily inside the window and why ... propose the fix (searched, or a sound provider
prune). Build + verify the census reads 0; do not land." "Then gi114 with the crossing-edge fix: test your hypothesis ...
It may well be the same defect as (1)". "Re-run the affected checks (gi433, gi114, gi74 untouched)". "The USER has
meanwhile ruled that Maze's End should not ship the plain heuristic ladder, so the sparse ladder is staged for adoption;
your fixes will follow as a play change with their own A/B."

### (1) The no-greedy defect -- FOUND AND FIXED (commit 1f1a23b8c, no flag: a completeness fix)
- Site (MTG_CROSSING_LAND_STATS=3 caller chain, new print-only instrument): `FSLineWin -> FSLineTail ->
  SimulateEndAndStartNextTurn -> PerformEndStepManabond -> MazeOffMainBank -> TakeCrossingLandRank` (unpinned, so rank 0 =
  decline, the front), T2 of gi114, inside FullSearchLineHybrid (nest 0, a searched frame).
- Why: `CrossingLandUncoveredPending`'s P5 shortcut (Manabond alone, provider proves the dump's yes forced, every hand card a
  land with one as-enters value) returned "no decision" so no BoundaryFan crossing-land digit was armed. But a Maze's End
  in that hand is dumped UNTAPPED and PerformEndStepManabond then offers P6's BANK ("after Manabond's dump"), a searched
  ordinal {decline, target...}. Same predicate gates the executor's ChooseRealCrossingLands, so the REAL crossing took the
  front too (census real-crossing).
- Fix: the shortcut is not taken when the hand holds a Maze's End-shaped land and the bank lever is on (conservative, like
  MazeOffMainMayAsk: a crossing that then asks nothing fans width 1).
- Census (`census_*.txt`, 100 Maze sparse + 100 Maze live b20 at seed 7715000, Storage Lands 40, Treefolk 10, Blood Sun 10):
  E.8 binary: Maze sparse searched-frame 207 (real-crossing 2), live 186 (2). Edge-fix binary: same 207/186.
  Fix: 0 / 0 (real-crossing 0 / 0). Storage Lands, Treefolk, Blood Sun: 0 before and after, identical digests (inert).
  The 100-game avg is 5.34 in all three binaries (sparse and live), but the Maze digests change: a play change in BOTH arms.
### (2) gi114 -- the same defect
- Fixed binary (`run30_single.txt`): gi114 T4 in every shape (sparse b20, live b20, sparse d8 b0, live d8 b0; was 5/5 old,
  6 with the edge fix). gi433 T3 in every shape. gi74 b20 unchanged (sparse 8, live 7). All singles read searched-frame 0.
- Separation (`run31.txt`): with the bank fix and MTG_CROSSING_EDGE_WIN=0 (edge fix OFF): gi114 T4 (sparse b20, live d8 b0)
  AND gi433 T3 (sparse b20, live d8 b0). So the bank fix ALONE recovers both; the edge-win fix may be unnecessary (it is
  measured separately below). Edge-fix binary: searched-frame 2 + real-crossing 1 on gi114 -> T6 (the "unreproducible
  T5" was the executor's real crossing taking the unpinned front, from the same shortcut).
### (3) RUNNING: the pooled re-run (started 07:56 UTC, ~3.8 h at 2 threads)
- `build/scratch/maze-sparse-rc/run32.sh` under box_lane (2 slots); chain PID 821465, lane PID 821453; DONE marker
  `run32.DONE`. Binary `bin/mtg.fix2` (= commit 1f1a23b8c's src minus a comment).
  1. `fix2.manifest.json`: live + sparse, 8 seeds x 500 (both fixes) -> fix2.log / fix2.wins / fix2.rc
  2. `fix1sparse.manifest.json`: sparse only with MTG_CROSSING_EDGE_WIN=0 (bank fix alone) -> fix1.* (live arm: fix2's;
     live is not affected by the edge fix: live census edge=0, 500/500 identity earlier)
  3. `fixcmp3.py` -> `cmp_fix2.txt`, `cmp_fix1.txt`: E.8 comparison (net/t/earlier/later/ident/units), each arm vs E.8,
     and the slower games -> `rec_fix2` / `rec_fix1` d8 b0 recoveries (2M-unit cap, as E.8) -> rec_fix*.log/.err/.wins
     (a recovery that capped shows ABANDONED in the .err; a game recovers iff its d8 turn <= the live turn).
- If this agent's exit killed the chain (check `kill -0 821465`), relaunch it the same way:
  `MTG_RSS_CAP_GB=10 bash scripts/box_lane.sh --slots 2 --cap-gb 5 -- /workspaces/MagicDeckTester/build/scratch/maze-sparse-rc/run32.sh`

### (3) DONE 10:21 UTC -- pooled re-run results (`fix-results/cmp_fix2.txt`, `cmp_fix1.txt`, `rec_fix*.log`)
- Bank fix (both arms) vs E.8, 8 x 500: live net -8 (8 earlier / 0 later, t -2.83); sparse net -9 (9 / 0, t -3.00).
  Units unchanged (0.9997x). The no-greedy fix is a strict improvement on this sample in both arms.
- E.8 comparison, sparse vs live, both with the bank fix: net -4 (mean -0.00100, t -1.27), 7 earlier / 3 later,
  3875/4000 identical, units 0.9890x. Bank fix ALONE (edge fix off): identical turns (net -4, same moved list), 3854/4000.
  The edge-win fix changes no game's turn in 4000 -> recommendation: drop it (gi433 and gi114 are both recovered by the
  bank fix alone); keep only if the USER/coordinator wants it on the completeness argument.
- Slower games and d8 b0 recovery (2M cap), identical for both variants:
  7715000/200 live 5 sparse 6 -> d8 5 RECOVERED; 7775000/323 live 6 sparse 7 -> d8 6 RECOVERED;
  7755000/74 live 7 sparse 8 -> d8 CAPPED (2M units). gi433 and gi114 are no longer slower.
- VERDICT: the sparse ladder now fails E.8 for Maze's End ONLY on gi74 (aspiration x binding budget, T7 at b40+ in both
  arms; its amendment is the USER's question).
