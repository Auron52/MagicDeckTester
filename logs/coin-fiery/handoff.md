# Bounded round3 validation complete — 2026-12-28 22:37 UTC

Owner `/root/coin_round3` completed the numerical validation and four causal traces; final archive/push
closes this goal. Candidate HELD: standard+2 turns, HG0, no faster; both slower games recover d8b0.
No adoption, shared push, further A/B or Fiery-target heuristic change. Dominance OFF remains user-owned.
Root inherits remaining Windows CI and broader Coin backlog. Source and binary hashes stayed frozen.

First differences: gi49 T6 MAIN_1 Scoundrel-first/MAIN_2 Stitch versus B MAIN_1 Stitch/MAIN_2 Encounter;
gi240 T2 Sulfur Falls/hold Thumb versus Reef+Thumb. Fiery targets agree. Four trace turns/digests/units
exactly match recorded500 results; prior logged states are identical. Evidence and exact commands/hashes:
`docs/design/coin-fiery-round3-continuity-20261228.md`, final section in `analysis-Coin Flip.md`, and
`logs/coin-fiery/round3-*`. All Coin local engines ended; replacement trace waiter154 ended rc0.
Final status timer163 remains active through final push/goal completion. Root + continuity_backup provided
backup; no host-closure survival guarantee was available, and owner kept its turn active.

Corrected Windows CI52383382674/head2d55415e4 is running, watcher1257955/wrapper1257953/cell63,
`<r3>/ci-current-watch.out`. Root inherits watch. Older52378328304 failed on already-fixed test derefs;
failed log archived. Earlier history follows.

# Coin Flip Fiery Gambit searched-target fix -- handoff (2026-12-28 ~20:10 UTC)

Branch `wip/coin-fiery-target-20261228`, worktree `.claude/worktrees/coin-fiery-target-20261228`.
Pushed head: **addd7992d**. Base for every A/B: origin `phase-1-2-deck-analyzer` **149964dc3** (still origin head
at handoff), built in `.claude/worktrees/coin-fiery-base-20261228` (detached). Note: the coordinator's round-3 brief
names base 1c03cf1c4, which is OLDER than 149964dc3 (an ancestor); 149964dc3 is the right base.
Never push `phase-1-2-deck-analyzer` from this work; the parent lands it with a GT accept.

## Done (commits, oldest first)
- **04d6cde80** -- the fix: Fiery Gambit's target, its Krark copy's target and the stop count are searched (keyed
  `#FG stop/target/copy`), replacing the greedy pick (base dedup collapsed stops to the best static eval).
- **8f08ef3a7** -- round 2 cost work: narrowed tail rollout does not fan target/copy/stop (keeps the base's stop);
  `MTG_FIERY_FLIP_FOLD` (ON, identity fold: a stop holding a lost flip folds the target/copy fan); copy-retarget
  completeness (copy can hit the original's identical twin); `MTG_FIERY_OPPOSING_DOMINANCE` (OFF, USER's call).
- **989c54f64** -- `docs/design/analysis-Coin Flip.md` section "Fiery Gambit searched target: cost work".
- **addd7992d** -- round 3 (all sound identity folds, default ON, inert in human play):
  - `MTG_FIERY_OPP_AGE_FOLD` (CoinFlipProvider::FieryTargetCandidates): opponent creatures differing only in
    entered/gained-control-this-turn are one target (CR 302.6). `LegendCopiesInterchangeable` gained
    `ignore_entry_age` (default false) in `src/core/SpellEffects.h`.
  - `MTG_FIERY_COPY_SWAP_FOLD` (TurnSolver FieryCopySwapFold): (orig X, copy Y) == (orig Y, copy X) when copy and
    original have the same result at every reachable thumb count; never when either creature is flip-sensitive
    (coin_win_luck / coin_win_treasure / coin_flip_double, e.g. Tavern Scoundrel).
  - `MTG_FIERY_STOP_FOLD` (FieryStopFoldArmed): no win trigger / Krark on our battlefield or in hand -> an all-won
    (at zero thumbs) stop > 3 is the stop-3 cast.
  - Fiery playout narrowing extended from `t_rollout_narrow` to `InBeyondHorizonRollout()` (also rollout turns at
    depth <= 0) via `FieryPlayoutBeyondHorizon()`.
  - Unit tests: 3 new TEST_CASEs in `test/unit/test_coin_route.cpp`; Krark fan counts 17 -> 14.
  - Built (Release mtg + mtg-test, build/wt/coin-fiery-target-20261228): Fiery/coin tests 21/21 pass (1451
    assertions). The FULL mtg-test run has NOT been done on addd7992d (it was 5698/5698 on 8f08ef3a7).

## Round-3 diagnosis (done)
- gi240: only two real decisions (T1, T2; the rest is a committed line). T2 budget binds (18,000 units; base used
  18,057). Base pass 3 finds Sulfur Falls -> T4 win and stops; the fix's pass 3 scores Sulfur Falls T5 (the T4
  line is not reached inside the budget) and picks Shivan Reef + Thumb. No Fiery in hand at T2: the dilution is
  in-window Fiery fans at T4/T5 frames under the T2 search (census: 254 window calls, 2,144 variants, 4.0 stops
  and 2.1 pins per call, no copy fan). Tools: `MTG_FS_ROOT_DUMP=2`, `MTG_TURN_CENSUS=<path>`, `MTG_PLAN_DUMP=2`;
  logs in `build/scratch/coin-fiery-ab/r3/g240/`.
- 29-game sample census (temporary diag, removed): in-window 116,612 Gambit enumerations, 743,244 variants
  (6.4/call), 1.86 stops, 2.9 target pins per call, 230,225 copy variants (31%); swap-fold eligible 10,252
  (1.4%), stop-fold eligible 15,626 (2%); beyond-horizon non-narrow 6,965 calls / 22,278 variants.
  The pin count was mostly this turn's Orchard Spirit vs older Spirits (not folded: `entered_this_turn`
  differs) -> the opposing age fold.
- Quick check of the 4 r2-slower games on addd7992d (d5 b20, `build/scratch/coin-fiery-ab/r3/slow4.out`):
  gi304 T6 and gi369 T5 now play the BASE's exact game (digests 24429e81a8906faf, 9f196d2616848a23);
  gi240 still T5 (base T4, digest 67c1be696081f41e, units 43,263) and gi49 still T7 (base T6, digest
  4c464ee0db07617d) -- both unchanged from r2's fix arm.

## Remaining, in order
1. Full mtg-test on addd7992d (`./build/Release/mtg-test` in the worktree; expect 5698 + 3 new = 5701).
2. Round-3 500-game A/B, B arm only (A = `build/scratch/coin-fiery-ab/r2/A.out`, base 149964dc3, same manifest;
   determinism was verified 16/16 across thread counts in r2). Runner ready, NOT started:
   `bash /workspaces/MagicDeckTester/build/scratch/coin-fiery-ab/r3/run_b.sh` (flock claude-side.lock,
   taskset 20-31, 2 x 6 threads, cap 4 GB, MTG_PGO=0; writes owner line, `r3/b.STARTED`, `r3/B1.out`/`B2.out`,
   `B1.time`/`B2.time`, DONE marker `r3/b.DONE`). Rebuild nothing in the worktree while it runs.
   Analyse: `python3 /tmp/parse_ab.py r2/A.out r3/B1.out,r3/B2.out` (std/2hg split: grep `^std`/`^2hg`).
   NOTE /tmp/parse_ab.py may not survive; it parses `name: played=1 avg= digest= ms= units= ... bottom_msec= bottom_work=`.
3. Recovery ladder for every slower game (b80, b320, then d8 b0; `r2/mkladder.py` builds manifests from
   r2/manifest_B.json). r2 results: gi240 recovers at d5 b80 (T4); gi49 only at d8 b0 (T6, 6.6M units).
4. If net is still > 0: the remaining in-window cost is the stop key (1.86 stops/call) and own-creature target pins;
   no further identity fold is known for those. Options for the USER: the default-OFF dominance prune, or a
   budget-staged wave (deferred Fiery variants walked after the base-equivalent one, cf. RootPutBackWaveW at
   TurnSolver.cpp ~149638) -- a wave is lossy at a finite budget and needs its own A/B.
5. Update the Coin Flip ledger section, push wip branch, report to the parent.

## Running jobs at handoff
- None of mine. The round-3 B runner (pid 1192463) was queued on claude-side.lock (held by curses-land) and was
  STOPPED before it started (no b.STARTED, no output). The slow-4 lane job finished (`r3/slow4.out`).

## Round-2 measurements (binary = 8f08ef3a7 content; 500 games: 400 std seed 61001+c gi c, 100 2HG seed 62001+c
## life 30 heads 2; d5 b20, profile, MTG_PGO=0; outputs build/scratch/coin-fiery-ab/r2/)
| Arm | net turns std / 2HG | slower | faster | units/game | x base | peak RSS |
|---|---|---|---|---|---|---|
| base 149964dc3 | -- | -- | -- | 213,367 | 1.000 | 2.08 GB |
| fix 8f08ef3a7 | +4 / 0 | gi49 6->7, gi240 4->5, gi304 6->7, gi369 5->6 | none | 226,856 | 1.063 (std 1.048, 2HG 1.165) | 3.93 GB |
| fix + OPPOSING_DOMINANCE=1 | +2 / 0 | gi49 6->7, gi240 4->5 | none | 221,990 | 1.040 | 1.89 GB |
- ms/game (same run): 31,040 -> 31,900 (1.028x); std 34,500 -> 35,975; 2HG 17,203 -> 15,601.
- Ladder: gi240 T4 at d5 b80; gi304 T5 at d5 b80; gi49 T7 at b80/b320, T6 at d8 b0; gi369 T4 at d8 b0.
- Memory: 3.93 GB peak = one game (2hg_gi57, alone in flight, 6.14M vs 4.98M units), per-decision TT fill
  bounded by a RAM-derived cap (MemBudget ignores MTG_RSS_CAP_GB). Not a leak.

## Open USER questions (defaults taken)
1. Adopt `MTG_FIERY_OPPOSING_DOMINANCE` (goldfish strategy-stealing dominance prune; r2: net +4 -> +2, units
   1.063x -> 1.040x, RSS 3.93 -> 1.89 GB)? Default OFF; the coordinator is asking the USER.
2. Land the fix if the aggregate stays net > 0 with no faster games, given every slower game recovers on the
   ladder (it removes a greedy pick, so no revert / default-off)? Default: report, USER decides.
3. Review the drafted Fiery target order (CoinFlipProvider::FieryTargetCandidates, DecisionProviders.cpp):
   opposing; ours surviving 3; ours not of this list; Imperial Recruiter; Krark; Yusri; Frenetic Efreet;
   Tavern Scoundrel; ties tapped-first then board order. Default: as drafted.
4. Memory pools size from MemTotal/2 and ignore MTG_RSS_CAP_GB (pre-existing). Default: report only.

## Rulings in force (from the briefs)
- "+1 is not neutral. 0 is neutral." Only cheaper search may close the gap: sound identity folds (default ON),
  provider ordering, budget re-pricing inert at --budget-ms 0, wave admission. No lossy narrowing without a USER
  ruling; nothing may make a target unfindable at unlimited budget. Leave MTG_FIERY_OPPOSING_DOMINANCE OFF.
- Push wip/* only; never the shared branch; never start the viewer; no timeouts; no SIGSTOP.

## Codex takeover — 2026-12-28 20:18 UTC

Active owner `/root/coin_round3`, same objective resumed. First backup `/root`; named standby `/root/continuity_backup`, acknowledged by parent. Authoritative live tracked continuity: `docs/design/coin-fiery-round3-continuity-20261228.md`. Goal active. Status30min and separate2h timers functions cell3 verified; build completion waiter cell12, units→B completion waiter cell19 verified. Host/session closure survival is unavailable; active turn stays open.

Build PID1206845 (session71629) queued behind PW on primary `build/claude-build.lock`, then2-slot lane cap3GB/slot. Targets mtg+mtg-test via canonical build.sh. Units→B chain PID1210083 (session72711) waits build.DONE. Full units take side lock +2-slot lane cap2GB/slot, then B takes same side lock anew. Curses retains priority. B resource adjustment approved by parent: one pooled500-job manifest,2threads lane2slots cap4GB/process; MTG_PGO=0 and opposing dominance0; all numerical play settings unchanged. Original inherited2x6runner preserved at r3/run_b.inherited.sh. No simulation has begun at20:18UTC.

Scratch markers under primary build/scratch/coin-fiery-ab/r3: build.{pid,STARTED,log,time,DONE}, units.{STARTED,out,err,time,DONE}, b.{pid,STARTED,DONE}, B.{out,err,time}, chain.{pid,DONE}. Guards reject failed build/units, duplicate b.STARTED or changedsrc.500unique paired jobs checked; A/B deck/profile bytes identical. Comparator and runner snapshots tracked under logs/coin-fiery/round3_*. Never interpret oldA vs newB wall as comparative speed: different run times/load. Report observed wall and RSS explicitly; turns and units are deterministic comparison.

Next: monitor guardedchain, full units→B500→pooled recovery5b80/5b320/8b0 for EVERY slower result→ledger→commit/push wip only. Parent owns shared landing, PW and global workflow; Curses owns its tree. Do not cancel inherited run, turn on dominance, land net>0, start viewer, or alter numerical play settings.

2026-12-28 20:41 UTC: corrected live chain: buildPID1247267/native48801 queued behind Curses common build lock; units→B1247549/native21192; recovery1247550/native58934. One verified completion waiter cell43 covers all3and reports full-unit completion separately. Timer cell3 still live. All lane invocations now explicitly use Bash. No simulations ran in the failed attempt.

2026-12-28 20:50 UTC: parent approved bounded second-worktree-build exception after root PW full-unit lane release. Read-only Ninja dry-run7steps: fingerprint/flag-registry generators, tiny1.9KB FlagRegistry.cpp, owned test_coin_route.cpp, archive+mtg+mtg-test links; no broad/PCH/TurnSolver/DecisionProviders rebuild. Confirmed old wrapper never STARTED; cancelled only queuedPID1247267 and its flock child1247339, preserved queued pid/reason under r3/queued-cancelled-for-incremental. New incremental buildPID1254299/native90609, completionwaiter52 verified. It uses Bash lane2slots cap3GB/slot without common buildlock for this explicitly approved bounded overlap with Curses. Existing units→B1247549/native21192 and recovery1247550/native58934 remain live via waiter43. Engine hash still ca8d46b373cf73073058cda1c4e133f1b4e0f50a. At20:50 available14GB; no Coin engine yet.

2026-12-28 20:52 UTC: bounded incremental attempt compiled only test_coin_route.cpp (generated steps restated away), peak816700KB,17.84s. Compiler caught two leftover unary* dereferences in the test helper adaptation, now corrected at448/451. Full units/B/recovery never ran; all guardedchains ended, waiters43/52 finished. Failed attempt preserved under r3/test-compile-failure-2051. Relaunch same bounded2slot build; no sourceenginechanges.

2026-12-28 20:53 UTC: live replacement chain for corrected test commit52443a05f: incrementalbuildPID1256644/native46640; units→BPID1256961/native86316; recoveryPID1256962/native57306. Completionwaiter59 verified live, owner30min/separate2h timer3 live. Build admitted lane2cap3 via approvedboundedoverlap with Curses, only testTU needs compiling. Next remains fullunits→500B→all slower recoveries→final ledger/wip push.

20:53UTC: current-source canonical build PASSED rc0 at20:53:02 (actual only test_coin_route.cpp + mtg-test link;28.82s,1625844KB maxRSS). Full units PID1257461 began20:53:10 under common side lock/lane2slots cap4GB; unit→B wrapper1256961 and recovery1256962 monitored by waiter59. Wip checkpoint2d55415e4 pushed; current CI run52383382674 pending, watcher63 verified (--interval60). Older89a8bbe96 run52378328304 is alreadyrunning and contains the since-fixed test compile mistake; current2d55415e4 includes52443a05f correction. Engine src remains exactlyaddd7992d.

2026-12-28 21:03 UTC: full current-source units PASSED5701/5701,4097767assertions,0failures, completed21:01:53;523.11s wall,1585096KB maxRSS. Full stdout/stderr compressed under logs/coin-fiery/round3-units.{out,err}.gz plus units.time. BwrapperPID1264140 queuedoncommon side lock after Cursesapprovedbackstoptail; b.STARTEDabsent at21:03. Current sourcehash identicaladdd7992d. Unit→B1256961 and recovery1256962 still monitored59; owner timer3live.

21:08UTC: B started21:05:36 after Cursesbackstoptail side release. EnginePID1266858,wrapper1264140,manifest r3/manifest_B.json,2threads cap4GB; at21:07:52 CPU190%,RSS403376KB (both workers active). Actualplay log confirms depth5budget20sourcecli/providerCoinFlip. Owner/waiter remain3/59; recovery1256962 waits B. No rebuild while B runs. Fullunit checkpoint703b16b46 committed; latestcode checkpoint2d55415e4 remote.

21:30 UTC ownership/progress check: B has completed 253/500 games. PID 1266858 is at 199% CPU, RSS 593,200 KiB, elapsed 24m48s; 14 GiB available. Expected shipped-setting slowdowns reproduced: gi49 T7 versus A T6; gi240 T5 versus A T4. No aggregate verdict until all 500 rows complete. The ten-minute heartbeat reported 2/2 workers busy. cards.json and the entire deck-folder file set were verified byte-identical between base and target (only the .cod and .profile.json exist). Wip head 5d165f5bb is pushed; full units remain 5701/5701 PASS. Completion waiter 59, minute progress reporter 79, ownership/separate two-hour timer 3 are active. Recovery follows B without a new build.

22:00 UTC: all 400 standard games completed: net +2 turns (gi49 6→7, gi240 4→5), zero faster, 384 identical digests. Units/game 231096.98→241172.45, ratio 1.0435984494; excluding bottoming 1.0529719654. At 22:00:53, 464/500 total rows (64/100 2HG); engine 1266858 remains active. No adoption under net<=0 bar. Parent requests common causal target/order analysis of gi49/240 without source/binary changes; existing gi240 traces/census are available, gi49 needs bounded diagnostic replay after recovery. No comparative wall claim.

22:03 UTC: parent approved four exact-setting trace replays after recovery (A/B each pooled gi49+gi240, d5 b20). trace_chain native session 37726 and completion waiter cell95 are live; PID is in r3/trace_chain.pid. Guarded runner logs/coin-fiery/round3_trace_after_recovery.sh waits recovery_chain.DONE, validates frozen src trees and SHA256 binaries against r3/trace_identity.json, then serializes through common side lock and lane2 cap4GB. A binary SHA256 9c729239586c6cb6f432fb845e877f58269d669e8812d88ef300c0c400c25240; B 06efac14b234b11b84a736c56371546d316ade6a7b746f9c8dce7d8d48b1cd1d. Numerical manifests copied verbatim for those jobs with only A file paths remapped. B500/recovery unchanged.

22:09 UTC: held-out B finished all500 rc0 at22:07:48. Net std+2/2HG0; two slower gi49 6→7 and gi240 4→5, none faster;480/500 identical digests. Overall units/game213366.866→227794.66 (1.0676196556×), std1.0435984494×,2HG1.2235022280×; excluding bottom overall1.0846554775×. B observed wall3731.76s, peak3407524KiB (2threads/cap4GB); historical A wall3022.50s,peak2079512KiB, not comparable timing conditions. Candidate HELD under net<=0; dominance stays OFF pending user choice. Recovery six-job pool started22:08:10, engine1321878, wrapper1256962, completionwaiter59. Trace wrapper1316324/waiter95 follows recovery. Strict comparison and compressed A/B output now copied to tracked evidence paths.

22:14 UTC ownership/separate two-hour status: owner remains active, goal active; root/continuity_backup retain backup coverage. Both slower games recover at d8 b0 (gi49 T6,6603164 units; gi240 T4,5946 units). Gi240 d5b80 and d5b320 also T4. Recovery1321878 still active for gi49 d5 budgets, ~1.15GiB RSS/199%CPU. Reference-safety scan rc0 across116 trees. Prior timer cell3 remained running but due notification was not delivered; replaced only that timer with verified cell124 (30-minute ownership + separate recurring2h). Completion waiters59/95 remain live. No host-closure survival guarantee; turn stays active.

22:17 UTC: recovery rc0 at22:16:09, all six expected rows verified. Gi240 d5b80/b320/d8b0 allT4; gi49 T7/T7/T6, so both slower cases recover at unlimited. Recovery wall478.43s,peak2158496KiB. Full rows/manifest/stderr/classification archived under logs/coin-fiery/round3-recovery*. TraceA wrapper1333421 acquired side22:16:19 and awaits lane2 slots behind Curses; no engine at22:16:29. Chain1316324/waiter95 active; timer124 verified.

22:29 UTC root-authorized B-only coordination exception: proved original B never started (no trace_B.STARTED/stdout, no engine using exact manifest; descendants only bash1345034/flock1345035). Proof preserved at r3/trace-queued-cancelled-for-lane1/proof.json; preserved prior chain.pid/STARTED. Terminated only original chain1316324 and waiting1345034/1345035, waiter95 ended143. Replacement command bash logs/coin-fiery/round3_trace_b_lane1.sh, wrapper1357987/native93320, completion waiter154 verified. It preserves exact B manifest/binary/source guards, uses shared lane1 cap3GB, taskset CPU2, threads1, requires fresh available>=6GiB and explicitly bypasses side while Curses spine retains it. No overcommit; normal shared four-slot lane admission applies. Timer124 remains active. Must match exact two B500 turns/digests before causal comparison.
