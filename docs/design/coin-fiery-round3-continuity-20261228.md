# Coin Fiery round3 completion — 2026-12-28

The bounded round3 validation and causal archive are complete. Candidate remains **HELD**: standard net +2
turns, 2HG net 0, zero faster, so the standing net <= 0 adoption gate fails. No shared landing, GT accept,
new A/B or target-heuristic change. `MTG_FIERY_OPPOSING_DOMINANCE=0`; its disposition remains user-owned.

Owner: Codex `/root/coin_round3`. Root `/root` inherits the remaining Windows CI watch and broader Coin
backlog. Root and `/root/continuity_backup` explicitly provided backup coverage. No host-closure-surviving
continuation guarantee was available; the owner kept its turn active through completion. Root owns primary,
PW and global workflow; Curses owns its tree. Their files and runs were preserved; no viewer work occurred.

## Completed evidence

- Frozen engine: `addd7992d`, source tree `ca8d46b373cf73073058cda1c4e133f1b4e0f50a`.
  Historical A is **149964dc3**, not older1c03cf1c4. Deck, profile, card data and complete deck-folder bytes
  match A. Source trees and both binaries were checked again after the final traces and remain unchanged.
- B binary SHA256: `06efac14b234b11b84a736c56371546d316ade6a7b746f9c8dce7d8d48b1cd1d`.
  A binary SHA256: `9c729239586c6cb6f432fb845e877f58269d669e8812d88ef300c0c400c25240`.
- Canonical current-source build `./build.sh release -- --target mtg mtg-test`: rc0, 28.82s,
  1625844KiB peak. Parent approved bounded overlap only after Ninja dry-run proved one owned test TU + links.
- Full units: **5701/5701 cases, 4097767 assertions, zero failures**; 523.11s, 1585096KiB peak.
- Held-out B: **500/500**, rc0 at22:07:48UTC. Standard +2 (gi49 6→7, gi240 4→5), 2HG0, no faster,
  480/500 identical digests. Overall work ratio1.0676196556, std1.0435984494, HG1.2235022280;
  excluding bottoming overall1.0846554775. Observed B3731.76s/3407524KiB, two threads/cap4GiB.
  Historical A3022.50s/2079512KiB has different threading/load; no comparative wall claim.
- All six recovery jobs: gi240 d5b80/d5b320/d8b0 allT4; gi49 T7/T7/T6. **Both recover at d8 unlimited**.
  Work: gi24072049/78580/5946 units; gi492919268/3671089/6603164. Recovery rc0 at22:16:09UTC,
  478.43s/2158496KiB, two threads/cap4GiB. Budget sensitivity for gi240; horizon sensitivity at tested
  budgets for gi49.
- Four causal trace rows exactly match original A/B win turns, digests **and units**. Prior logged states
  and actions are identical through 21 phases for gi49 and five for gi240.
  - gi49 first differs T6 MAIN_1: A activates Scoundrel by sacrificing the played Mountain, then casts
    Stitch in MAIN_2; B casts Stitch in MAIN_1 and spends its Treasures on Chance Encounter in MAIN_2.
    A has six Treasures for the extra turn; B has zero, delaying the Braingeyser chain toT7.
  - gi240 first differs T2 MAIN_1: A Sulfur Falls/hold Thumb; B Shivan Reef+Thumb. Muddle transmute for
    Scoundrel moves from A's T3 to B's T4.
  - Actual Fiery targets agree in both pairs. These separate setup/phase divergences do not justify a
    shared bad-target explanation or Fiery-target heuristic change.
- Reference safety: `python3 scripts/check_references_safe.py` rc0 across116 worktrees at22:14UTC.
  `git diff --check` and frozen identity checks passed before final commit.

Main ledger: `docs/design/analysis-Coin Flip.md`, final round3 section. Durable evidence under
`logs/coin-fiery/round3-*`: full unit output/error archives, A/B500 output, resource records, exact manifests,
strict comparisons, recovery classifications, four full traces, first differing states and queue proof.
Scratch `<r3>`: `/workspaces/MagicDeckTester/build/scratch/coin-fiery-ab/r3`.
B500 manifest SHA256: `255aadc2d3e34e42a408fd470bfefb4c54fc19601f67342b6b33e69a83ec4117`.
Comparator command:
`python3 logs/coin-fiery/round3_compare.py <r3>/../r2/A.out <r3>/B.out <r3>/manifest_B.json`.

## Trace resource coordination and process closure

A two-game pool completed rc0 at22:23:16UTC:87.09s/544336KiB, two threads/cap4GiB. Curses acquired the side
lock between the two immutable binary pools. Root authorized a B-only exception after proof that B had
never launched: no B STARTED/stdout or exact-manifest engine, descendants only waiting shell/flock.
Original chain1316324/subshell1345034/flock1345035 were the only processes terminated; waiter95 ended143.
Proof and queued markers remain in `<r3>/trace-queued-cancelled-for-lane1/` and the tracked proof JSON.

Replacement `bash logs/coin-fiery/round3_trace_b_lane1.sh` used normal shared lane1, cap3GiB, CPU2, threads1,
fresh available>=6GiB, explicitly bypassing side beside Curses. Wrapper1357987/native93320 and engine1371561
completed rc0; waiter154 ended normally. B admitted22:31:37UTC with11133364KiB available and finished22:33:22:
105.17s/302240KiB. One-CPU affinity changed automatic cache sizing, but exact original turns/digests/units
validate the traces. No performance claim is made across these resource conditions.

All Coin build/unit/B/recovery/trace engines have ended. Completion waiter59 ended after recovery.
Ownership checks ran throughout;22:14UTC check handled the separate two-hour status. Timer3's due notification
was not delivered, so it was replaced by verified124;124 ended normally at trace completion. Verified final
status timer163 covers archive, final push and goal completion, then exits on `<r3>/final-goal.DONE`.
The concrete Codex goal is marked complete only after the final wip commit/push and root handoff.

## Remaining CI owned by root

Corrected Windows run **52383382674**, head2d55415e4, job162085634618: RUNNING Build Release as of22:35UTC.
Exact watcher: `gh run watch 52383382674 --interval 60 --exit-status`.
Wrapper PID1257953, gh PID1257955, completion waiter cell63.
Log: `<r3>/ci-current-watch.out`. Root explicitly inherits this nonblocking watch and later result reporting.
No Windows pass is claimed.

Old run52378328304/head89a8bbe96 failed only on stale unary* uses of Action at test_coin_route.cpp448/451.
Those were already fixed by52443a05f and covered by all current Linux units. Failed log is preserved as
`logs/coin-fiery/round3-ci-old-failed.log.gz`; scratch `<r3>/ci-old-failed.log`. Old watcher34 ended normally.

## Validation-only repair and launch history

`GambitCasts` returned pointers into temporary CollectActionsForTest vectors; it now owns Action values.
Final repair52443a05f was compiled and all units passed. Engine stayed unchanged. Two failed launch attempts
ran no units/games: direct invocation of non-executable box_lane.sh (rc126), then compiler caught two missed
unary* helper users (rc1). Wrappers now invoke Bash. Failed artifacts remain in `<r3>/launch-failure-2040`
and `test-compile-failure-2051`; a parent-authorized never-started queued wrapper cancellation is preserved in
`queued-cancelled-for-incremental`. Detailed inherited history remains in `logs/coin-fiery/handoff.md`.
No numerical play settings or card rankings were changed; any future drafted ranks must remain full,
distinct per card and one card per line.
