# Mana prototype A: running-work checkpoint (December 20, 12:15 UTC)

Owner: the mana-redesign Claude session. Evidence worktree `.claude/worktrees/mana-proto-a` (branch `wip/mana-proto-a-20261210`).
Scratch `/workspaces/MagicDeckTester/build/scratch/mana-proto-a` (`$L`). Evidence dir
`logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete` (`$E`). Results so far are in
`mana-proto-a-integration-rethink-2026-12-16.md` (sections from "Pooled screen of the split-lists candidate" on, incl. the USER
rulings of 18 Dec on the rollout split and the two-way design, the full-suite paired blocks, the identity leak and its fix, and
the wall/units root cause).

Source: inner worktree `.claude/worktrees/mana-proto-a-allowance-inner` (branch `wip/mana-proto-a-allowance-inner-20261218`) at
`b1eb7d349` (`HEAD:src 7e5d6e78`) = inner5 (`623e2715c`, `59c871ca4d2e`, the native-tail key fix) + `fd0f1d451` (priced allowance,
`MTG_AUG_ALLOWANCE_PRICED_NS`, default off) + `b1eb7d349` (observer-scope work billed to it). Binaries: `$L/inner/mtg.inner5`
(S), `$L/inner/mtg.inner6` (fd0f1d451), `$L/inner/mtg.inner7` (b1eb7d349; Q), each with `.SRC_TREE`. **Do not edit the inner
worktree's src until Q has launched** (its runner asserts a clean `HEAD:src 7e5d6e78`). Diagnostic-only binaries (never for
measurement): `mtg.spsctx`, `mtg.pcx`, `mtg.pcpost` (patches in `$L/wallunits-repro/*.patch`).

## Running
0. **CROSS-JOB LEAK FOUND AND FIXED (11:40 UTC).** `augview::Split()` (TurnSolver.cpp) latched the per-job
   `MTG_MANA_SOLVER_AUGMENT` in a process-wide `static const`, so in a MIXED batch every original game after an A game took
   the split enumeration. Shown by: S's 1542000 original arm drifted on 90/69,000 games (`$L/drift1542000`: all 90 reproduce the
   archive alone); a 1-thread repro (`$L/leak1542000`, 4/4 leak); a flag bisection (`$L/leakbisect`: leak needs AUGMENT + AUG_ALLOWANCE;
   one preceding A game is enough). Introduced in `3ba6348d8`, so **inner3 has it**: the original arms of the full-suite blocks
   1550000/1551000 (`inner3_paired_full`) are contaminated, and so are S's/Q's same-batch 1542000 original arm (use the archived
   original there). m2 does not have it. Fix `d949dcdaa` (`HEAD:src 9e21ce99`, pushed); build → `$L/inner/mtg.inner8`
   (sha `13bc5d5d…`). **Verified (`$L/leak8`):** on inner8 the 1-thread repro's original game is back to the archive
   (`ea6225f3…`, T4) and the A games are unchanged (`686481…`). **Clean originals chained after Q** (`$L/big-chain-1219c.sh`, pid
   `$L/big-chain-1219c.pid`): waits for Q's chain (pid 2265502), then `$E/run-clean-orig.py` (dry-run to the engine launch passed:
   13,800 jobs / 138,000 games, A off, 32 workers) → `$L/clean-orig-1550-1551`, DONE `$L/clean-orig-1550-1551.DONE`. NEXT after it:
   recompute RS and S for 1550000/1551000 against the clean originals; Q's checker uses the archived 1542000 original.
USER ruling 18 Dec: split the rollouts (`MTG_AUG_SPLIT_PLAYOUT=1`); the candidate is both split components on, p100.
1. **S: DONE (10:52 UTC), archived `$E/psplit_p100_pooled`.** S equals RS (S−O −219 vs RS−O −216 over six blocks), so R is not
   triggered. Doc: "Rollouts-split screen S: result". Open: the original-arm drift on 1542000 (90 games), being tested by
   `$L/drift1542000` (lane, pid `$L/drift1542000/lane.pid`, DONE marker `$L/drift1542000/DONE`, expectations in `expected.json`).
1b. **Big slot NOW: priced-allowance screen Q** (launched 10:53 UTC; 12:18 UTC 11,761/55,200 jobs, ETA ~17:30 UTC) (`$L/big-chain-1219b.sh`, pid `$L/big-chain-1219b.pid`): waits for S's chain
   (pid 2229301) to exit, then `run-priced-pooled.py` (dry asserts passed) → `$L/priced-p100-pooled`, DONE
   `$L/priced-p100-pooled.DONE`, chain marker `$L/big-chain-1219b.DONE`. Same jobs as S plus `MTG_AUG_ALLOWANCE_PRICED_NS=28300` on
   `mtg.inner7`. Checker: adapt `check-psplit-pooled.py` (run dir + output dir), adding a Q-vs-S column. Single-game results already in
   (doc, "Priced allowance"): every outlier keeps the original's digest; EDF 1551110 271 s → 26.5 s once the observer work is billed.
2. **Lane: rest of the lsplit d8/b0 replay.** `recover-lsplit-later.py rest` (2 workers), relaunched 06:35 UTC, pid
   `$L/lsplit-recover-rest.pid`, output `$L/lsplit-p100-pooled-recover-rest`; binary = the `-leak` worktree's `build/Release/mtg`
   (sha `a898670a…`, intact). Five games: Hinata 1541439/1545657, Gods 1544095/1545377/1545677. AA 1544185 and EDF 1545011 are
   left out as DEFERRED (item 3). Waits for 30 GB free while S runs.
3. **m2 block recoveries: DONE / DEFERRED (06:25 UTC).** 10 of 12 recovered at d8/b0 to the original's turn or better (AA 1545067
   one turn better). AA 1544185 (original T7, budgeted A loss) and EDF 1545011 (original T8, budgeted A loss) ran ~31 h and ~29 h
   as one game each without finishing. The agent stopped them under the stuck-run rule. They are DEFERRED d8/b0 tractability bugs, not R
   triggers. Archived: `$E/block154{4,5}000_allowance_p50/d8b0_recover/` (`recovery.json`).

4. **Lane: depth/budget ladder for the two deferred games** (USER 19 Dec: *"try increasing budget and depth gradually to see if
   we can find a setting that recovers it without going all of the way. Though, that said, it running for over a day at d8 b0 is
   still suspect."*). The first ladder (`$L/ladder-1219`) was scheduled most-expensive-first by the batch LPT order: EDF 1545011
   recovered at d8 b10000 (T8 = original, 2,619 s, 73.3 M units). I stopped it at 12:00 UTC (AA's d8 b10000 / b3000 rungs at
   3.7 h / 2.9 h). AA's fd looks like an executor payment defect that no budget fixes, so AA is re-laddered after the fix.
   `$L/ladder-cheap` (cheapest first via manifest `weight`, inner5, S flags) ran 20 rungs, then I stopped it at 12:18 UTC to free
   the lane for the payment fix. Archived `$E/ladder_1219/`. **EDF 1545011 recovers at d5 b160** (T8 = original, digest `d39d0e5c…`,
   125 s, 1.9 M units; same digest at d5 b320/b1000, d6 b160/b320/b1000 and d8 b10000); it fails at b40/b80 (d5 and d6). d6 rungs
   spend exactly d5's units, so depth 6 adds nothing here. **AA 1544185 recovers nowhere** (d5 b40..b1000, d6 b40..b320, d7 b40; one
   digest `56204f74…` throughout), consistent with the executor payment defect (item 5). Re-ladder AA after the fix.
   **Lane now: `$L/d8b0-offcheck`** (2 slots, inner8, DONE `$L/d8b0-offcheck/DONE`): both deferred games at d8 b0 with A OFF. If the
   original finishes where A ran ~30 h, A has a d8 b0 tractability blowup to find; if not, it is inherent d8 b0 cost.
   **AA 1544185 A-OFF at d8 b0: T7 after 33.5 h** (120,452 s wall, 104k CPU-s, 761 M units, digest `ce60903430d5279a`;
   finished 19:43 UTC 20 Dec; archived `$E/d8b0_offcheck/`). The original needs more than a day on this game too, so the
   A-on run stopped at ~31 h is not evidence of an A blowup (it was stopped before the A-off finishing time, so A-vs-off
   cost here is unmeasured). The game is no longer an A-later game anyway (payfix: A realises T7 = original at play
   settings). The >1-day d8 b0 cost is a NATIVE tractability issue for the USER's "still suspect" list. **EDF 1545011 A-off at d8 b0: no result after 39 h** -- the process hit its
   14 GB RSS cap (lane cap 16 GB) at 140,632 s and aborted by design (01:13 UTC 21 Dec). The A-on run was stopped
   unfinished at ~29 h. So d8 b0 is intractable on BOTH arms for this game; it recovers at d5 b160 (USER gradual-budget
   ruling). Not relaunched. Both offcheck games show >1-day native d8 b0 costs: a native tractability issue, not A's.
5. **A-only fds: FIXED (payfix agent, 12:50 UTC).** Branch `wip/mana-proto-a-payfix-20261219` (worktree
   `.claude/worktrees/mana-proto-a-payfix`), fix `b8e0c1e0c` (`HEAD:src 9880817b`), report `45148547d`
   (`logs/mana-proto-a/payfix-1544185.md` there). Binary `$L/inner/mtg.inner9` (sha `456b6bcd…`). Two root causes, one class (the
   executor did not follow the payment script the search scored):
   (a) AA 1544185: the certificate labels Stroke's bill `{X}{4}{U}` (search keeps the X flag after folding X), the executor clears it
   (AIEngine.cpp:11772) and the safe-script hook matched bills by exact string (ManaPayment.cpp:17778), so the executor dropped the
   certificate at Stroke and spent the stashed U on generic. Fix: `SafeScriptBillMatches` compares with the X display flag cleared.
   (b) Niv 1541369: `AddedPlanPaymentScript`'s ordinary probe re-solved the breakpoint child (one Servant vs two recorded) and called
   the plan complete, so no certificate was installed. Fix: a recorded plan is ordinary-complete only if the ordinary apply
   reproduces exactly its records (`OrdinaryApplyKeepsRecords`, Certificate.cpp).
   After: AA 1544185 realises T7 (was T9; = original), Niv 1541369 T4 (was T5; = original); A-off digests byte-identical on 7 games.
   EDF 1550546 / Snow 1551632 were NOT A-only (artefacts of the contaminated originals; `$L/fdtriage/report.md`). Agent's open note:
   the native payer's `ExactLineFloatAfter` vs `ScaledFedFloatAfter` split keys on the X flag too, so search and executor can take
   different paths even with A off; moved no checked game; fixing it moves default play (USER-facing, not done).
   **Next big run: S9 = S on inner9** (`$E/run-payfix-pooled.py`, dry-run passed both ways; `PRICED=1` = Q9 with the priced allowance),
   chained after the clean originals. Pick S9 vs Q9 from Q's result.
5b. **A's outright play-setting losses: ROOT CAUSE FOUND (`$L/losses/report.md`).** Hinata 1543458 (orig T5), BloodSun 1545533
   (orig T5), Hinata 1544019 (orig T8) are unwon under A at play settings. All three: A's delta walk inside `AugAllowanceScope` charges no
   units but its work lands in `workctr::t_priced`; the scope does not restore the priced meter (ObserverIsolationScope does), so the
   base search's per-decision priced ceiling (`MTG_DECISION_PRICED_X=100`) trips mid rollout pass, the pass is rolled back and a worse
   line is committed. `MTG_DECISION_PRICED_X=0`, `MTG_AUG_ALLOWANCE=0` and `PCT=0` each give the original game exactly. This is an
   accounting bug (the allowance is meant to leave the base budget untouched), and likely behind many of A's later games.
   **FIXED: `d0fa9cb20`** (payfix branch, `HEAD:src 59f53dff`, report `12aa7c849` = `logs/mana-proto-a/pricedfix.md` there): the
   outermost A region (AugAllowanceScope / delta walk / compound-sidecar probe) snapshots and restores `workctr::t_n/t_replayed/t_priced`;
   the moved work goes to `augprice::t_aug` (billable by `MTG_AUG_ALLOWANCE_PRICED_NS`). The three games now equal the A-off digests;
   AA 1544185 T7 and Niv 1541369 T4 kept; A-off byte-identical on 10 games. Cost: A-on wall 1.15-1.83x A-off at identical units on the
   three games (the priced lever brings it back to ~1.0x by refusing most delta walks; quality cost unmeasured). Binary
   `$L/inner/mtg.inner10` (sha `043d80b2…`).
   Consequence: the inner9 later list and its d8/b0 replays are superseded; I stopped the d8/b0 loop (`$L/s-later-d8b0-loop/STOPPED`;
   it had finished AA 1541948 T4 and BloodSun 1545533 T4 at d8/b0 before). **S10 = S on inner10, PRICED off** (`$E/run-s10-pooled.py`,
   dry-run passed) is chained after the clean originals: `$L/big-chain-1219d.sh` (pid `$L/big-chain-1219d.pid`), out `$L/s10-p100-pooled`,
   DONE `$L/s10-p100-pooled.DONE`. Then d8/b0 replays of S10's later games. (`run-payfix-pooled.py` = S9 is superseded, never launched.)
6. **S re-scored with the v2 checker (`$E/check-pooled-v2.py`, `$E/psplit_p100_pooled_v2check/`)**: 1542000 against the
   ARCHIVED original (the same-batch original is latch-contaminated); 1550000/1551000 still against the contaminated inner3 originals
   until the clean run lands. Pooled: 22 better / 43 tie / 4 worse: Hinata +6, Snow +4 (1542000 now +2), BloodSun +1 (1545000 +4),
   FiveColour +1. Earlier 285, later 38. 33 of 34 gains kept (lost BloodSun 1542373). Re-run with `CLEAN_ORIG=$L/clean-orig-1550-1551`
   once it lands; Q with `CHECK_OUT=$L/priced-p100-pooled LABEL=Q PREV=$E/psplit_p100_pooled/all-games.json.gz CLEAN_ORIG=...`.

7. **S's 38 later games replayed on inner10 at play settings (`$E/later_inner10/`, 17:20 UTC): 20 of 38 recover** (net -31 turns
   vs S on those games). Of the 18 left, **15 are artefacts of the contaminated 1550000/1551000 originals**: A-off on inner10 gives
   the identical digest on all 15 (`$E/later_inner10/aoff_contaminated_blocks/aoff-vs-aon.txt`). **Three are genuinely A-later**:
   AA 1541948 (orig 4, A 5; recovers T4 at d8/b0 on inner10 too, 2.5 s, `$E/later_inner10/aa_1541948/`), EDF 1545011 (orig 8, A unwon; recovers at d5 b160 on inner5), and
   Bruna 1544959 (orig 5, A 6 on inner9 and inner10). Bruna diverges on turn 1 (A-off: tapped Seaside Citadel; A-on: Botanical
   Sanctum, Sol Ring, Lightning Greaves off the Ring), a search line choice at the shipped budget, not a payment defect; it
   **recovers T5 at every rung from d5 b40 up, and at d8/b0** (same digest `d017e825`; `$E/later_inner10/bruna_1544959/`).
   So all three real A-later games recover above play settings.
   Windows CI on the payfix branch (`12aa7c849`): success.

8. **Q DONE (20:14 UTC), scored with v2 (`$E/priced_p100_pooled/`; 1550000/1551000 still vs contaminated originals).** Q = S +
   `MTG_AUG_ALLOWANCE_PRICED_NS=28300` on inner7 (before the augmeter fix): pooled 26 better / 43 tie / 0 worse; earlier 261, later 27;
   31 of 34 gains kept (lost AA 1542196, BloodSun 1542373, EDF 1542264); same-batch 1542000 CPU +7.39%, units +7.79%. Q vs S per deck
   (turns, + = Q later): AA +12, Gods +14, EDF +5, Elves +1, Hinata -8, Snow -5, BloodSun -2, others ±1; total +14. Reading: refusing
   most delta walks avoids the priced-meter leak (Hinata) but gives back A's gains (AA, Gods). Superseded by inner10, which removes
   the leak and keeps the walks; S10 measures that. **Clean originals launched 20:15 UTC** (engine pid 2423371, `$L/clean-orig-1550-1551`),
   S10 chained after.

9. **Clean originals DONE (22:07 UTC, 1.9 h; `$E/clean_orig_1550_1551/`).** S and Q re-scored against them
   (`$E/psplit_p100_pooled_clean/`, `$E/priced_p100_pooled_clean/`). The contaminated originals had flattered A a lot:
   - **S (inner5, split rollouts):** pooled **10 better / 53 tie / 6 worse**; total -193 turns over 483,000 trial games (7 blocks x 69,000; 1,000 games per deck per block).
     Gains: Elves -119, AA -44, EDF -21, Gods -13, Bruna -4, Niv -4, Beasts -3, Fungus/StorageLands/TreasureHunt -1.
     **Worse: Hinata +9, Snow +5, BloodSun/FiveColour/Landfall/LandfallElementals +1.** Earlier 223, later 31; 33 of 34 gains kept;
     units +9.4-9.9% per block, same-batch CPU +13.4%.
   - **Q (inner7, priced allowance):** **10 better / 57 tie / 2 worse (Gods +1, Hinata +1)**; total -179; later 11; 31 of 34 kept.
   - Most of S's later games (Hinata, Snow, BloodSun) are among the 20 that recover on inner10 (item 7), so **S10 is the decisive
     run**: it started 22:07 UTC (`$L/s10-p100-pooled`, DONE `$L/s10-p100-pooled.DONE`), ETA ~08:00 UTC Dec 20. Score with
     `CHECK_OUT=$L/s10-p100-pooled LABEL=S10 PREV=$E/psplit_p100_pooled/all-games.json.gz CLEAN_ORIG=$L/clean-orig-1550-1551`.

10. **S10 DONE (07:23 UTC Dec 20), scored v2 vs clean originals (`$E/s10_p100_pooled/`). DECISIVE QUALITY RESULT:**
   - Pooled per deck **9 better / 60 tie / 0 worse**; total **-201 turns** over 483,000 trial games (7 x 69,000; e.g. Elves -0.017 turns per game, steady in every block) (Elves -119, AA -46, EDF -21, Niv -5,
     Bruna -4, Beasts -3, Fungus/StorageLands/TreasureHunt -1). Earlier 203, **later 3** (AA 1541948, Bruna 1544959, EDF 1545011, all
     recovered above play settings, item 7). **No A-only fd.** 33 of 34 gains kept (lost BloodSun 1542373).
   - The same-batch A-off arm (1542000, inner10) equals the archived original digest-for-digest (drift 0): no leak.
   - S10 vs S: Hinata -9, Snow -5, others -1 (the leak losses fixed) but **Gods +13** (S's Gods gain came from the priced-meter leak
     rolling passes back; Q lost it too).
   - **COST: same-batch CPU +28.5%, units +10.1%** (clean A-off arm). Correction: S's "+13.4%" and Q's "+7.4%" were against
     contaminated original arms that themselves ran +12.6%/+13.6% CPU; vs the clean arm S was +27.7%, Q +22.0%. So refusing most delta
     walks (Q) saves only ~6 points: **most of A's cost is per-node, not the walks.** Per deck (1542000): BloodSun +15% (17% of the
     delta), AA +251% (14%), EDF +91%, Gods +18%, Hinata +35%, Snow +32%, Cyclone +36%, MeliraPod +26%; broad, not one deck.
   - Profile build of `59f53dff` done (`$L/perf-s10/mtg.profile`); lane: perf A vs O on one median AA job and one median BloodSun
     job of 1542000 (`$L/perf-s10/run.sh <deck>`, DONE `$L/perf-s10/<deck>.DONE`).
   - **Big slot: two MORE paired blocks 1552000/1553000 for S10** (`$E/run-s10-extra.py`, 07:35 UTC, 27,600 jobs, engine pid in
     `$L/s10-extra-1552-1553/meta.json`, DONE `$L/s10-extra-1552-1553.DONE`): same-batch A-off arm on both, so a second clean CPU figure
     and 138,000 more games for the per-deck averages. Then the Dec 22 recommendation.

11. **Perf (`$E/perf_s10/`, Profile build of `59f53dff`, 1 thread, identical digests A vs O):** AA c99 CPU 5.2 s -> 9.3 s (+80%),
   units +19%; A's own payment queries (`AskImpl`/`AugmentAdmits`) ~7% inclusive, the rest is the base search enumerating/applying
   the extra plans A admits (not unit-charged). BloodSun c49: +8.8% CPU, +0.9% units. **S10P** (`PRICED=1 run-s10-pooled.py`) is
   chained after the extra blocks (`$L/big-chain-1220a.sh`, pid in `.pid`, DONE `$L/s10-priced-p100-pooled.DONE`). The Dec 22
   recommendation DRAFT is `docs/design/mana-proto-a-dec22-recommendation.md`; finalize it from the extra blocks and S10P.

12. **S10 extra blocks DONE (12:07 UTC Dec 20; `$E/s10_extra_1552_1553/`, checker `$E/check-extra.py`):** same-batch A-off
   arm on both blocks. Extra blocks: 9 better / 60 tie / 0 worse, −66. **Pooled over 9 blocks (621,000 games per arm): 12
   better / 57 tie / 0 worse, −267** (Elves −155, AA −60, EDF −27, Bruna −8). **CPU +26.96%, units +10.32%** (1552000
   +28.3%, 1553000 +25.6%), which confirms S10's +28.5%. One A-later game: AA 1552515 T8 → no win. Its d8 b0 replay (A on and
   A off) is in the lane (`$L/aa-1552515-d8b0/`). No A-only fd. **S10P started 12:07 UTC** (`$L/s10-priced-p100-pooled`, DONE
   `.DONE`).
13. **Velocity and structure (USER Dec 20: discard A unless it beats the original on development speed).**
   * Replace-gap probe: `logs/mana-proto-a/replace-gap/report.md`. A does NOT beat native.
   * Class-c split: `class-c-split.md`.
   * One-applier scope: `one-applier-scope.md`.
   * Recommendation, pending the USER's decision: stop A's add-on integration, then one applier (steps 0–1 are
     byte-identical, about 1 week to go/no-go), then one line-level payer. Details are in
     `docs/design/mana-proto-a-dec22-recommendation.md`.

## Then
- After S: archive, doc, push; d8/b0-recover S's later games not already replayed (≤6 workers; d8/b0 runs no rollouts and the
  allowance is inert at unlimited budget, so it does not depend on P or PCT), plus the 16 P-off later games of 1550000/1551000.
- Wall/units defect: located and fixed behind the lever (doc, "Priced allowance"); Q measures it at population scale.
- Dec 22 recommendation: doc + report, incl. the extra-search site list. Inputs: full-suite RS (no deck worse on fresh blocks; suite
  same-batch CPU +11.9%, units +7.65%; 2 A-only fd), S, the identity result, the wall/units defect and its fix.
- p100 vs p50: the USER's "rather cost CPU than quality" points to p100; the suite same-batch CPU is +11.9% (+9.7% without the seven
  wall/units outliers), so revisit after the wall/units fix.
- Session close: `python3 scripts/check_references_safe.py`; CronDelete the session status timer.

14. **S10P DONE (21:42 UTC Dec 20)**, archived `$E/s10p_p100_pooled/` (checker `check-pooled-v2.py`, LABEL=S10P, PREV=S10).
    9 better / 60 tie / 0 worse, −183 over 7 blocks (S10 −201: keeps 91%); same-batch CPU +19.0%, units +9.7%; same 3
    later games; no A-only fd; 31 of 34 fresh gains kept. Per the Dec 22 draft's own rule (cost not near +10%) this is
    the rethink branch. **Box now free for a big run.** Running: AA 1552515 d8b0 replay (lane), EDF 1545011 A-off d8b0
    (lane), A-benefit classification agent (`logs/mana-proto-a/a-benefit/`).
15. **AA 1552515 (the extra blocks' only A-later game) recovers at d5 b40** (A T6 vs original T8; same result at every
    rung tried from d5 b40 through d7 b160). Ladder `$L/aa-1552515-ladder`, archived `$E/aa1552515_ladder/`; I stopped the
    remaining high rungs (d5 b320+, d6 b320) at 04:18 UTC 21 Dec once answered. The d8 b0 replay (both arms, lane) is
    still running. Native haste prototype held-out screen and the native-budget control: see the Dec 22 draft.
16. **December 21 (USER direction: one applier + one payer, the mana oracle stays a separate checker; verbatim in the
    Dec 22 draft).** Done and pushed: twin-applier breakdown (`logs/mana-proto-a/twin-applier-breakdown/report.md`,
    `88b774554`: 13-18 days, 2-day census go/no-go); A partial-line/1v1 study
    (`logs/mana-proto-a/a-partial-line-study/report.md`, `08b01ea6b`: A has no flexibility objective today; scenarios +
    priced flow; ~3-day experiment, deferred until the payer is chosen); `MTG_BP_DEPTH=2` screen (`$E/bp_depth2/`,
    `cca708c6c`: worse, AA +14, population +66; recommend not adopting).
    **Running:** the one-applier census, step 0, on worktree `.claude/worktrees/one-applier`, branch
    `wip/one-applier-20261221` (from `origin/phase-1-2-deck-analyzer` `c38d98e1f`). Code `MTG_ONE_APPLY_CENSUS` (default off),
    WIP `a30f24a47`, then `aeaf2a44b`; handoff `logs/one-applier/census-handoff.md`; second agent near its 250K handoff,
    running the flag-off smoke; report goes to `logs/one-applier/census-report.md` (or the agent's final message if the
    harness refuses the write; then save it from the parent). Interim: no confirmed rules-mismatch class; two unpriced
    items: executor-only actions (Cyclone surplus cycling, Fluctuator draws, landcycling, suspend) and mid-phase
    continuations `PlanOpensBreakpoint` does not flag (dig, self-return/buyback, cycling). AA 1552515 d8b0 replay still in
    the lane (`$L/aa-1552515-d8b0/`, DONE `d8b0.DONE`).
    **Open USER questions:** (1) land the native fixes now (Elves prototype, then AA L1 lifegain, Baldur's Gate) or keep
    the pause; (2) where the flexibility price sits in the payer objective (only once the payer is chosen); (3) agree the
    held-mana interface with the 1v1 branch now; (4) Niv budget 40 (-245 for +80% CPU).
17. **One-applier census (step 0) DONE** (`wip/one-applier-20261221`: census `aeaf2a44b`, report `06018fc56`,
    `logs/one-applier/census-report.md`, classifier `census_classify.py`; raw 311 MB at
    `build/scratch/one-applier/smoke-on.jsonl`). Census ON and OFF: full smoke ALL PASS 311/311, 0 play-changed, 796/796
    scenarios (no play change). 687,522 main phases: searched 99.29% equal (99.54% ignoring identical-copy swaps; every
    searched deck >= 94.6%); d0 96.93% (cyclone 74.4%, mazesend 75.1% -- 57-60% of their d0 phases are the executor's
    second pass; single-entry phases 90.6% / 99.7%). Rules classes (apply_one wrong): 0 confirmed. Executor-wrong classes
    (depletion lands left on the battlefield; payable planned casts dropped) are fixed by construction. Kill rule: rules
    half passes; the "<80% on any deck" half fails at d0 only -- under the standing USER rulings (judge play settings;
    d0 barely counts) not a stop. Estimate revised 14-20 days: +2-4 for executor-only actions to port (Cyclone surplus
    cycling, landcycling, Fluctuator draw loop, suspend, the d0 second pass); `PlanOpensBreakpoint` misses dig /
    return-to-hand / cycling sources (step 2 lever will move d0 GT unless flagged); step 3 needs a recorded-continuation
    input to the applier (+~1 day if the combo route needs it too); `Combo Off(x999)` bare applies re-run the combo
    route unbudgeted (up to 92.6 s on the copy). Step 1 (in-apply logger, byte-identical) STARTED by an agent on the same
    branch; handoff file if it stops early: `logs/one-applier/step1-handoff.md`.
18. **Step 1 (in-apply logger) in progress** on `wip/one-applier-20261221`. First agent handed off at `f31dac17d`
    (`logs/one-applier/step1-handoff.md`): `g_apply_logger` (null by default, nulled in every search scope) + applier log
    sites (`1ff5c6d62`, `d300fa2ef`), census log comparison (`log_eq`/`dlog_eq`, `log_classify.py`), unit golden test
    `test/unit/test_one_applier_log.cpp` (not yet built). Measured on the first build: smoke with census + capture ON ALL
    PASS 311/311, 0 play-changed; log streams equal on 88.5% of state-equal searched phases, 91.7% d0 (gaps: missing
    ability / cycling / sacrifice-draw lines, mostly covered by `d300fa2ef`). `d300fa2ef` failed to compile
    (`TapTargetPumpPaidLabel` static in AIEngine.cpp). A successor agent is continuing (fix build, null-logger and
    capture-on smoke vs GT, re-run the log comparison, unit test); its report goes to `logs/one-applier/step1-report.md`,
    or `step1-handoff-2.md` if it stops at 250K. Estimate unchanged (14-20 days). AA 1552515 d8b0 replay still in the lane.
19. **Step 1 DONE** (`wip/one-applier-20261221` `a88256a38`, report `532603ef5` `logs/one-applier/step1-report.md`):
    build fixed (`214031254`); three rounds of log mirrors. Smoke vs GT with the logger null AND with census + capture on:
    ALL PASS 311/311, 0 play-changed, scenarios 796/796. Log streams equal on 99.88% of state-equal searched phases (127
    left), d0 99.77% (single-entry 99.96%; multi-entry = executor's second d0 pass 97.87%, removed by steps 2-3). Golden
    unit test 5/5 (306 assertions). Leftovers listed in the report (Niv reshuffle draws, hoisted equips, some cycling
    discards, Dragonstorm cascade order; ~0.5 day). Estimate 14-20 days, lower half more likely. Next: step 2
    (`MTG_ONE_APPLIER` lever, executor calls `ApplyPlan` for no-breakpoint plans; tighten `PlanOpensBreakpoint` for
    dig/self-return/cycling sites).
20. **Step 2 DONE** (`wip/one-applier-20261221` `b7b24caef`..`d92802859`, report `7800890e0`
    `logs/one-applier/step2-report.md`): `MTG_ONE_APPLIER` (default off, transition lever deleted in step 4) runs
    `ApplyPlan` on the real state for a phase's first entry when the new `ApplyReachesContinuation` probe finds no
    breakpoint/dig/cycling step. Lever OFF: smoke ALL PASS 311/311, 0 changed. Lever ON: ~1,598 games move, 0 without a
    census difference; searched 16 moves, all win-turn neutral. Applier already takes 82% of searched / 75% of d0 phases.
    Moves: executor-only d0 second pass 834 games (net 143 turns better WITH it), Cyclone surplus cycling 235 (+1,234
    turns without it), Fluctuator cycling 106+76, Treefolk landcycling 56; executor-wrong classes fixed by construction
    (gods dropped casts 116, depletion lands 12). Two `apply_one` bugs fixed (no-legal-target spells paid before refusal,
    CR 601.2c; Garth log). Open: Invigorate picks target after paying (taps its only target); one over-tap in the Two-Headed
    Hellkite T5 scenario. The mana oracle checks the plan pre-apply so cannot see applier/executor payment differences:
    step 3 adds a post-apply oracle check (keeps the oracle independent). Estimate 14-20 days unchanged.
21. **Step 3 part 1 DONE** (`faade3b94` 3a, `7bda8b4a3` 3b, report `0f4e527d4` `logs/one-applier/step3-report.md`).
    3a payment safety: `MTG_POST_APPLY_ORACLE` (default off) re-checks every outermost payment after `TakeTurn` with the
    oracle's own tables (never calls the payer). Applier-introduced findings in unmoved games: 0 of every kind. Executor
    baseline (lever off): 744,731 payments, 3,762 "unpayable" (oracle gap: lands untapped and re-tapped inside one
    payment, Arbor Elf / Voyaging Satyr) and 964 needless taps (rituals; shared payer, both paths) -- outside this work,
    USER's call. Invigorate now targets before paying (CR 601.2c); the Hellkite over-tap was the real-pay script not
    installed on the lever path (fixed). 3b: committed searched breakpoint lines resolve by index inside the apply
    (11,368 phases). Lever OFF smoke ALL PASS 311/311, 0 changed. Lever ON: searched 146 moved, 0 slower, 1 faster
    (shades d3 gi42 realises the forecast T5); 1,701 moves all census-explained; FD oracle 0 divergences on applier
    lines. Remaining: Combo Off route replay, recorded continuations as applier input (4,714 searched phases),
    stop-at-breakpoint + re-solve loop (266 + 3,140 phases), log mirrors, d0 breakpoint phases; then d0 second pass and
    cycling ports. Estimate 14-20 days, lower half likely. Successor agent launched for the remaining step-3 items.
22. **Step 3 part 2** (`7e1b35aeb`..`7e2d7ee74`, report `logs/one-applier/step3-report-2.md`, design
    `step3-design-notes.md`, handoff `step3-handoff.md`). Combo Off: no route replay needed (the 92 s/phase was the census
    copy clearing the route memo; the 75 moves are log-only after a won route, kind 1). Whispers buyback log line fixed;
    `escstats::t_gi` set. Lever OFF smoke ALL PASS 311/311; lever ON searched 145 moved, 0 slower, 1 faster; post-apply
    oracle 0 applier-introduced findings. Items 2 (recorded continuations as applier input, 230/4,711 searched phases
    differ; ~1.5-2 days) and 3 (re-solve hook, ~1-1.5 days) designed, not built. Estimate 14-20 days, now upper half
    likely. Successor launched from the handoff.
23. **Step 3 items 2-3** (`c868c01b4` item 2, `a91fc9335` item 2 fix + item 3 re-solve hook, HEAD `8284f77f3`, handoff
    `logs/one-applier/step3-handoff.md`). Item 2 needed no record playback: the applier re-applies the plan the way the
    search did when it wrote the records (4,706/4,714 reproduce); census state-differing phases 232 -> 45. Lever OFF smoke
    ALL PASS 311/311. Lever ON: 216 searched moved, 2 slower (hydras/hydras2hg gi3, records not reproduced), 2 faster,
    0 unexplained; payment comparison not yet run. `a91fc9335` routes non-reproducing plans back to the executor and adds
    the re-solve hook; built, NOT validated. Successor agent launched to validate (both smokes, pa_compare), fix, and
    write `step3-report-3.md`.
24. **Step 3 items 2-3 validated** (`7aa079b59` narrowing, report `46e2f50f5` `logs/one-applier/step3-report-3.md`).
    `a91fc9335` as handed over failed the bar (5 slower searched, 1 unexplained): the hook re-solved on committed lines
    where the executor replays, and `apply-cont` phases did not converge. Narrowed: applier canon on committed lines;
    `apply-cont` phases back on the executor. Lever OFF smoke 311/311, 0 changed. Lever ON searched: 230 moved, 0
    slower, 3 faster (niv d5 gi81, shades d3 gi42, th2hg d5 gi47 unwon -> T8), 0 unexplained; d0 unchanged (1,107).
    Payments: 0 applier-introduced findings in unmoved configs; one scenario record floats G vs C (since 3c, unnamed).
    Lever covers ~103k of 106k searched first entries. Estimate ~12-17 days left. Next: port the `cont` phases (3,155;
    2-3 days); repro mirrorwing d5 gi15 T7 (executor may lose a land drop after a fresh tutor/exile-draw plan) and buyback
    d5 gi6 T2 (Karoo + cantrip re-solve); step-1 log leftovers; d0 breakpoint phases.
25. **Step 3 `cont` phases on the applier** (`0a30455ef`, report `logs/one-applier/step3-report-4.md`, handoff
    `step3-handoff.md`). The executor's inaction at dig/self-return/cycling points was judged executor-wrong (end-of-main
    re-solve off on committed lines and an empty recorded fallback when the real draw differs; drops the rest of the plan,
    e.g. extraturns d5 gi72 never casts Horn of Greed; a returned Sprout Swarm is not a new card). Lever OFF 311/311;
    lever ON searched 450 moved, 0 slower, 4 faster, 1 unexplained (breaching d5 gi118 T3, win turn unchanged).
    Payments: 0 applier findings in unmoved configs. Repros: mirrorwing d5 gi15 T7 = executor skips its land drop
    (legal, play defect; applier right); buyback d5 gi6 T2 = executor plays Breeding Pool instead of the scored Chamber
    (cause untraced). Estimate ~10-15 days left. Successor: breaching gi118, name the float scenario, buyback trace,
    log leftovers, then d0 breakpoint phases.
26. **Step 3 report 5** (`1ddeacb95`, `logs/one-applier/step3-report-5.md`, handoff rewritten). Searched: lever ON 486
    moved, 0 slower, 4 faster, 0 unexplained; 0 applier payment findings in unmoved searched games. Breaching gi118 =
    shared model defects (opponent's Gemstone Mine counted as entered this turn; 0-counter land removal timing), left for
    a separate play change. Umbra-loop float = play after the game was won, fixed (live apply stops once the game ends).
    Buyback gi6 = an executor greedy land fallback (hand > 7) that ignores the Karoo-reserved drop, in a searched turn
    (no-greedy rule violation; removed by the one applier). d0: dig/self-return/cycling/Combo Off phases on the applier;
    d0 breakpoint phases held back (Breaching fixture T7 vs T6). d0 lever ON 643 slower / 636 faster; 54 new END-FLOAT
    findings in unmoved d0 games (jumbo 48) not yet root-caused; mazesend d0 +86 turns. Estimate ~10-15 days.
    Successor: jumbo floats, mazesend d0, d0 breakpoint phases.
27. **Step 3 report 6** (`3812b9b45`, `15b3ab5af`, `logs/one-applier/step3-report-6.md`). Applier-introduced payment
    findings in unmoved games: 0, searched AND d0 (the 54 d0 END-FLOATs were the oracle measuring per TakeTurn call
    while the executor plays some d0 phases in two calls; now measured per phase). Searched lever ON: 486 moved, 0
    slower, 4 faster, 0 unexplained. Breaching fixture T6 both ways. mazesend d0 +86 -> +16. d0 breakpoint inline mode
    built but parked OFF (`MTG_ONE_APPLIER_D0_BP`): +98 net / 417 wins lost vs +15 / 175 on the executor (executor's
    second pass after a mid-turn draw not mirrored). d0 vs GT: net +20 turns. Estimate ~10-15 days. Next agent:
    searched leftovers (rec-miss 5, pinned 3, cont 1, bp+entry2 23), the cycling ports, then the d0 second-pass
    replacement with d0 breakpoints.
28. **Step 3 report 7** (`ef1c12242`, `5f98f9bd5`, `logs/one-applier/step3-report-7.md`). Every searched phase now goes
    through the applier (lever-OFF census: 0 searched phases left on the executor): rec-miss replays recorded
    continuations, keepmana post-combat tails keep breakpoint numbering. Lever OFF 311/311; lever ON searched 486 moved,
    0 slower, 4 faster, 0 unexplained; 0 applier payment findings in unmoved games. d0 cycling fixed (playout dig policy,
    deliberate land skip respected, dig-then-second-pass shape): d0 vs GT net -233 turns, 44 wins lost / 238 gained
    (report 6: +20 / 175 lost). Parked OFF: d0 second pass on the applier (`MTG_ONE_APPLIER_D0_ENTRY2`; cyclone dig
    cycles away Cyclone itself) and d0 breakpoint phases (`MTG_ONE_APPLIER_D0_BP`, third attempt +232 wins lost; one
    cause traced: Exploration's extra land not played in the same main). Estimate ~8-12 days. Step 4 needs: d0 second
    pass + d0 breakpoints on the applier, human-play/rollout/bottoming scopes, one GT acceptance of log/hidden-state moves.
29. **Step 3 report 8** (`a86e87e29`, `c9978a5ed`, `logs/one-applier/step3-report-8.md`). Scopes: horizon playouts never
    call TakeTurn; trial games (London bottoming, cleanup-discard trials, keep generator, viewer samples) moved onto the
    applier with no searched digest change; autonomous `MTG_HUMAN_PLAY` phases moved (`MTG_ONE_APPLIER_HUMAN`). Lever OFF
    311/311; lever ON searched identical to report 7 (0 slower, 4 faster). 0 applier payment findings in unmoved games
    and in trial games. d0 fixes: Cyclone second-pass stops after the cycle seed; Exploration's extra drop asks for the
    second pass. `MTG_ONE_APPLIER_D0_ENTRY2` turned ON under the lever (d0 net -248, 35 lost / 238 gained).
    `MTG_ONE_APPLIER_D0_BP` stays OFF: net -263 but 239 wins lost / 471 gained; one traced shape (the d0 greedy re-solve
    at a draw never plays the drawn land: cyclone gi2, kittyv3 gi4, worldfire gi10, snow gi13). Estimate 5-8 days.
    Next agent: fix that shape (one attempt), then D0_BP on if d0 averages beat the executor (standing "d0 barely counts,
    judge by averages"), then step 4 deletion validated byte-identical to the lever-ON binary.
30. **Dec 22: hand-off to Codex planned (USER).** USER: "Let's plan to hand off to codex. In the meantime I will answer
    your questions to include in the handoff. (not for immediate implementation)". Answers so far, verbatim:
    - Q1 (land the native fixes: Elves same-plan haste `04ceda0c8`, then AA L1 lifegain, then Baldur's Gate): "Okay, I
      guess those would be fine to land although only if they help our future implementation. It sounds like you are
      saying that they would." My answer to the USER: they survive the one-applier refactor (TurnSolver is the shared
      search/applier, so nothing is thrown away) and they remove A's main measured advantage, so the later payer
      comparison (native vs A core) measures payment quality without the Elves/AA model-gap confound; they do NOT shorten
      the one-applier work itself, and the haste prototype touches TurnSolver.cpp so it needs one rebase onto
      `wip/one-applier-20261221`. Not for immediate implementation: goes into the Codex handoff.
    - Q2 (where flexibility ranks in the payer), USER verbatim: "We need to satisfy the demands of the current line
      first and then keep things as flexible as we can for after, prioritizing needs of our hand and in the deck. So,
      for example, if it seems like we will likely be playing a card from hand after the draw then we should keep mana
      up for it. On the other hand if there is nothing relevant to play and are depending on the draw we should try to
      keep mana that is the most useful on average to play what we draw. What we are essentially looking for is our
      best approximation of what humans do. Sometimes they plan out the whole line ahead of time and figure out how to
      pay it. (note that this works well with tutors especially where you know what you are getting) Other times they
      keep mana up based on what is in their hand, but change the plan if something better is drawn and lastly they
      sometimes hold mana up based on what is in the deck hoping to draw either something relatively common (like
      keeping up Blue for a cantrip) or something high-impact. (like keeping up the mana for a Hinata you might draw
      off a cantrip) In some ways the \"hold mana up\" idea is something that we end up searching when we don't
      truncate the line. It actually makes sense to include that option in some fashion and I think we already do that
      to some degree by planning out turns that go beyond the cantrip? In the viewer we just have to choose an option,
      but in 1v1 you would want to choose based on the best expected value of a particular option. That said, it is
      important that we don't search the mana allocation, but just deciding what we want to do with it. So for
      example, in 1v1 you might choose to hold up mana for a memory lapse. To some degree it is part of the plan, but
      may or may not be cast."
      My reading, given to the USER: the payer ranks lexicographically: legality, then the current line's demands
      (hard), then soft demands weighted by expected use: planned holds first (a searched intent such as "hold for
      Memory Lapse" or "cast X after the draw"), then hand cards likely to be cast after the breakpoint, then the deck
      (draw likelihood x impact: blue for a cantrip, Hinata's mana). This is option (b) behind a strict line-first
      tier. The SEARCH chooses intents (which card to hold for, or nothing); it never branches on sources or colours
      (also the standing no-branch-per-colour ruling). Today: yes, partly. Base plans run past the cantrip's breakpoint
      and each distinct tail acts as a hand-based reservation hypothesis that the tap layer reads
      (`docs/design/breakpoint-truncation-via-reservation-axis.md`, deferred). Deck-based holds do not exist: the
      default search is clairvoyant and sees the real draw; only `MTG_NC_SEARCH` (ReshuffleAvgChoosePlan, averaging
      over reshuffles) chooses by expected value the way 1v1 needs. Consequence for that deferred doc: its axis must
      be keyed by intent (a card or cost shape to hold for), not by "which sources", to fit this answer. The same
      intent list is the natural held-mana interface for the 1v1 branch (Q3): reservation = {card or cost shape,
      class: line | planned hold | hand | deck, weight}.
    - Q2 follow-up, USER verbatim: "I think it does replan after the cantrip, but I think we also decide on mana
      allocation based on a longer plan. I may be wrong on that, though." (Correct on both: re-solve after the draw;
      the tap layer reads the tail past the breakpoint.) Then: "In clairvoyant play we could technically cheat a bit in
      the mana holding logic by using only those cards available. I have mixed feelings about that idea. In clairvoyant
      search it would probably be okay. In the viewer it is probably not great because it would start doing things
      with mana allocation that the user couldn't plan for, though maybe that isn't the end of the world when we are
      comparing against a real clairvoyant. In 1v1 it needs to do this fully non-clairvoyantly." So the payer's
      deck tier takes a draw-knowledge mode: clairvoyant search may use the known draws; 1v1 is fully
      non-clairvoyant (deck-weighted); the viewer defaults to non-clairvoyant (deck-weighted) holds, my default from
      the USER's "probably not great", reported to the USER.
    - Q3 (1v1 held-mana interface): NOT answered ("Fair enough, yes" was about Q2; I misread it). USER asked for the
      concern in detail: feature/control-mode's turn search "never holds mana for its own answer"
      (`docs/design/duel-stack-priority.md` 1.5 there); its next work (M1 menus: draw-go, Ice-Fang flash, Skred,
      counters) will need holds. Risk: a duel-side hold mechanism choosing sources (like `HoldManaSourceForCollapsedMain`)
      beside the redesigned payer = a third payer and later churn. Proposal: a short interface doc only (holds =
      {card or cost shape, class, weight}; the search picks holds, only the payer picks sources). Pending.
    - Q4 (Niv budget), USER: "Can you give me the numbers against Hinata and against budget 30?" Given: suite cost per
      game (test/suite_cost.json, worst case row) Niv d5 b20 1,753 ms = 0.28x Hinata (6,251 ms at its shipped b30).
      Scaling by the measured same-batch CPU (+45.7% b30, +80.4% b40): b30 ~2,550 ms = 0.41x Hinata, b40 ~3,160 ms =
      0.51x. Quality over 7,000 held-out games vs b20: b30 -155 turns (169 earlier / 15 later), b40 -245 (262 / 20).
      b40 over b30: a further -90 turns for ~+24% CPU over b30. Turns per CPU point: b30 3.4, b40's step 2.6. Hinata
      itself already ships b30. Decision pending.
    - Q5 (executor payment findings), USER: "If they are bugs in the oracle we should fix them. I just don't want to
      spend time on a mana engine that we are working to replace." So: the untapper UNPAYABLE gap (3,762 findings,
      Arbor Elf / Voyaging Satyr) is an oracle bug, to fix; the 964 DOMINATED ritual taps are the payer being
      replaced, left alone (re-check them on the new payer). Goes into the Codex handoff as an independent task.
    - Step-4 agent (d0 bp drawn-land fix, then executor-twin deletion) still running; Codex handoff doc
      `docs/design/handoff-one-applier-to-codex-2026-12-22.md` to be written after it reports.
31. **Dec 22 ~01:00 UTC: handed off to Codex.** The step-4 agent handed off at 322K (`c7be777e5` 4a: D0_BP ON under the
    lever, d0 vs GT -405 turns / +255 wins vs -248 / +203 off; `177dd78d2` 4b: no plan = do nothing, unverified;
    deletion on `wip/one-applier-s4-del-20261222` `660000692`, -6,484 lines, d0 byte-identical to the 4a reference;
    `logs/one-applier/step4-handoff.md`). The Codex hand-off is `docs/design/handoff-one-applier-to-codex-2026-12-22.md`
    on `wip/one-applier-20261221` (step 4 remainder, the running chain-s4b PID 4039391, step 5, the payer ranking, the
    oracle untapper fix, every USER answer verbatim). USER: "No don't start the oracle work. That is part of the handoff
    for Codex." (an oracle agent I had started was stopped at once; it had made no commits). Q4 averages (7,000 games,
    unwon = 9): b20 4.4937, b30 4.4716, b40 4.4587; avg win turn 4.4853 / 4.4631 / 4.4516. Open: Q3, Q4.
32. **USER final answers (Dec 22):** Q3 "Sure, that is fine." (Codex drafts the hold-list interface doc, no code). Q4
    "Maybe b30? 40 is almost worth it, but it is starting to get costly at that point." (target b30 after the 15 slower
    games are checked at d8 b0; land as a play change). Viewer holds non-clairvoyant: "Yes, that would be fine." All
    recorded in `docs/design/handoff-one-applier-to-codex-2026-12-22.md` on `wip/one-applier-20261221`. No open USER
    questions left in this work. Ownership is with Codex from here.
