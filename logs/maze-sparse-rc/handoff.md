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
- Release build of the fix: box_lane PID 780082 (2 slots), log `build/scratch/maze-sparse-rc/build.log`, DONE marker
  `build/scratch/maze-sparse-rc/build.rc` (exit code). Was at [12/31] when handed off. Binary will be
  `.claude/worktrees/maze-sparse-rc/build/Release/mtg`.

## Remaining, in order
1. Wait for build.rc == 0.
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
