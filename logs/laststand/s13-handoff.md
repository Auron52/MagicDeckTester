# Last Stand Stage 12/13 -- handoff to CODEX (2026-12-28 ~19:50 UTC; USER ended the Claude session)

Addressed to a Codex agent. Codex gets NO Claude task notifications: wait on the runs yourself with the kill -0
commands below (a yielded cell with a PID waiter, per CLAUDE.md "Codex IDE equivalent"; never pgrep -f).

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/laststand`, branch `laststand-analysis` (LOCAL; never push,
never join the push queue; the parent lands). Ledger: `docs/design/analysis-Last Stand.md` (Stage 12 section STARTED).
Scratch: `/workspaces/MagicDeckTester2/build/scratch/claude/laststand_s12/` (call it `$S12`) and `.../laststand_s11/`
(`$S11`). Predecessors: `logs/laststand/s12-handoff.md`, `logs/laststand/s11-handoff.md`.

## S13 (Claude) did, 2026-12-28 18:43-19:50 UTC
- Codex 00:54 UTC 2026-12-29: full source scenario suite finished `scenarios.DONE=rc=0`, **810 passed, 0 failed, 0 errors**, stderr empty, default-off staging Release binary. Stage 15 ledger records this correctness check. Wrapper PID 2279827 exited; two-hour timer cell 1520 stopped and completion waiter cell 1519 remains to close after its sleep. Core 23 is free. The decklist still fails the wall cost gate and is withheld from integration.
- Codex 00:45 UTC 2026-12-29: started the full scenario suite against source Last Stand default-off staging Release binary (`build/scratch/claude/laststand_s12/mtg_fps`) on spare core 23, one scenario worker. Wrapper PID **2279827**, `build/scratch/codex/laststand-viewer/run_scenarios.sh`, outputs `scenarios.{out,err,DONE}` and `.pid`; completion waiter exec cell **1519** and separate two-hour timer cell **1520** verified, PID and `.pid` verified. This is correctness coverage while the cost gate remains blocked; inspect failures before claiming readiness. No source or running engine batch was changed.
- Codex 00:14 UTC 2026-12-29: dynamic source viewer audit finished `audit.DONE=rc=0` with no HARD MISS or self-guard failure. The two-game sweep surfaced `keep_land/land_entry/target/tutor_etb`; targeted escalation verified Last Stand `discard` and Bring to Light `free_cast`. Urborg `legend_keep` was unforced (in hand 27/40 games, never cast into a duplicate); the source Release unit binary's generic human legend tests passed 5/5 cases, 550/550 assertions (`-tc='*legend keep*'`). Stage 14 ledger records the residual live Urborg duplicate gap. Cost 1.355x Hinata wall and quality +6 for staging still block landing. Core 23 is free after this audit.
- Codex 00:02 UTC 2026-12-29: Last Stand static viewer audit passed on its source `.cod` and `.profile.json` (31 card definitions, expected `discard/free_cast/keep_land/land_entry/legend_keep/target/tutor_etb`). The Last Stand oracle-text target advisory is modeled by `per_land_type_damage_target_creature_subtype` and the manifest; no new missing choice was found statically. Launched the dynamic two-game sweep plus targeted escalation from seed 23001 on core 23: wrapper PID **2242404**, child **2242406**, script `/workspaces/MagicDeckTester2/build/scratch/codex/laststand-viewer/run.sh`, outputs `audit.{out,err}`, marker `audit.DONE`; completion waiter exec cell **1258** and separate two-hour timer cell **1259** verified running. Read result and repair any genuine wiring gap. This is source viewer verification only; cost gate still blocks integration/viewer listing.
- Codex 00:00 UTC 2026-12-29: one-game `perf record` on the default-off source binary, seed 29003 gi2 d5 b20, finished T5 in ~21 s. Data `build/scratch/codex/laststand-profile-29003.data`, 2,000+ samples/0 lost. Top exclusive symbols: CollectActions 3.58%, memmove 2.88%, ApplyPlanDirectBody 2.74% + 1.79%, BuildSimKeyBase 2.22%, operator new 2.17%, BatchPrepayMainCasts 2.08%. No small isolated hotspot; the next cost candidate must reduce repeated next-turn candidate work without the staging arm's quality loss. Recorded in ledger Stage 13. Core 23 is free again.
- Codex 23:52 UTC: corrected the stale title/status of `docs/design/first-pass-budget-staging.md` in local commit `78308278be`. Section 6 already held the full A/B and failed 0.65x cost verdict; the document now leads with "prototype measured and rejected; default OFF." No engine or deck files changed.
- Confirmed all PIDs alive and pinned (A/B 2110606/2110607 on core 19; chain1t 1864849 -> run_fix1.sh 2104973 ->
  mtg_fix1 2104974 on core 23). Killed nothing.
- Wrote `$S12/mkgate.py` (step 2 below): `python3 $S12/mkgate.py $S12/ab <ls_arm on|off> <hin_arm on|off> <prefix>`
  writes `<prefix>_m.json`, `<prefix>_out`, `<prefix>_err` holding only that arm's Last Stand rows + Hinata rows (smoke
  rows dropped), Last Stand already re-pathed `../laststand/...` for the costbar-sanity suite_gate (no gatefix.py
  needed on its output). Untested against a finished batch: check the job count it prints (20 = 10 ls + 10 hin).
- No commits besides this handoff.

## State at 19:48 UTC
- A/B: 24 of 74 job lines in `$S12/ab/out` (smoke rows run first in completion order; on/off digests identical so
  far on Elves d5 and Zombies d5). Still ~8-9 h to go on one thread.
- chain1t: `CHAIN_G4HEAD_DONE` written; now on the fix1 arm, 4 of 10 jobs in `$S11/g4s/fix1/out`. `CHAIN_DONE`
  (does not exist yet) is written when the fix1 arm ends. Head arm finished 18:21 UTC.

## Codex continuation (2026-12-28 20:42 UTC)
- 23:38 UTC: stopped **our own** staging recovery batch after Buyback d8 b0 consumed ~11 minutes without finishing (`recover_slower.DONE=rc=143`). The full staging A/B already failed the per-deck net-quality bar (+6 LS turns, plus two other slower decks) and the wall gate (1.139x vs 0.65x), so this default-off prototype is rejected and its remaining unlimited classifications are not an adoption dependency. The separate LS b3 gi33 ON/OFF unlimited replay did finish and was byte-identical T6. Core 23 is now assigned to Grozoth viewer verification. The g4 head arm also failed its 200-game net-quality sign check (+2 turns), so it likewise remains unadopted; its three slower replays can be deferred unless a corrected candidate is proposed.
- 23:25 UTC: the `chain1t.sh` marker is `CHAIN_DONE=all_done`. Its earlier Release `mtg-test` build passed, and the dork hold fixture passed 4/4 cases, 93/93 assertions (`laststand_s11/unit_dork.log`). The T2 Claude-line recovery at d8 b0 was T7 (`laststand_s11/cl/results.txt`). The g4 sign-check compares `g4s/fix1` (base) to `g4s/head` (new) over 200 paired Last Stand games: 191 identical, nine moved, **+2 net turns** for head, real units 0.951x, three slower games (gi48 T5->T6, gi124 T5->T6, gi131 T5->T6). This fails the no-slower-net quality bar; recover all three at d8 b0, then keep the experimental head lever unadopted unless a correction passes. Core 23 is free after chain completion.
- 23:24 UTC: the full staging A/B finished `ab/DONE=0`. `$S12/abcmp2.py` reports Last Stand 100 pairs, 91 identical, nine moved, net **+6 turns** (six slower, three faster); real units 115,086 -> 83,309/game (0.724x), real wall 26,695 -> 22,445 ms/game (0.841x), real CPU 26,250 -> 22,126 ms/game (0.843x). Hinata 100/100 pairs byte-identical. The 17 other smoke rows have two slower games (Buyback +2 turns, Shadowborn Apostle +1); other rows have no moved wins. `$S12/mkgate.py` produced 20 jobs/arm. Gate v6 on the same pooled batch: OFF wall **1.355x** Hinata, ON wall **1.139x** Hinata, both FAIL the 0.65x limit, with wall/CPU ~1.01 on both decks (little descheduling). Keep `MTG_FIRST_PASS_STAGE` default OFF; do not land the flag as a performance fix. Recover all eight slower games and the 29003 gi2 sanity case at d8 b0 when a core is free. Core 19 went to the combined Recursion/Flicker cost probe; core 23 then freed from `chain1t.sh` for the staging replays.
- 23:26 UTC: launched the eight staging slower-game replays in one d8 b0 batch on core 23, wrapper PID **2218221**, `build/scratch/claude/laststand_s12/run_recover_slower.sh`, marker `recover_slower.DONE`, completion waiter exec cell **1062**, two-hour timer cell **1063**. A prior single-game replay of LS b3 gi33 returned T6 in both the ON and OFF arms at d8 b0 (same digest/units), whereas OFF d5 b20 was T5. This is the budget-luck pattern documented in `regression-testing.md`: compare both unlimited arms before calling the staged slowdown a real regression. It does not rescue the failed net-quality or cost verdict.
- The scratch reader `$S12/abcmp2.py` previously required `bottom_msec` immediately after `cpu`; Last Stand lines also print `free_avg` and `extra_avg`, so it silently reported **zero** Last Stand cost. It now parses named fields in any order. In the first completed Last Stand block, 10/10 pairs have the same win turn/digest; real units 751,011 -> 557,177 (0.742x), real wall 192,402 -> 147,912 ms (0.769x), real CPU 191,515 -> 147,249 ms (0.769x). This is an **interim** block only; read the full A/B before any verdict. The 74-job wrapper remains running, and no new engine job was started.

## Running jobs (yours to manage; do NOT kill)
1. **Staging A/B**: run.sh PID **2110606**, mtg_fps PID **2110607**, core 19.
   Wait: `while kill -0 2110606 2>/dev/null; do sleep 60; done`
   Marker: `$S12/ab/DONE` (holds the rc). Output: `$S12/ab/out`, `$S12/ab/err`, per-game `$S12/ab/wins/`.
2. **chain1t** PID **1864849** (child run_fix1.sh 2104973, engine mtg_fix1 2104974), core 23.
   Wait: `while kill -0 1864849 2>/dev/null; do sleep 60; done`
   Markers: `$S11/CHAIN_G4HEAD_DONE` (done), `$S11/CHAIN_DONE` (written last). Outputs: `$S11/g4s/head/`,
   `$S11/g4s/fix1/` (out, err, wins/); log `$S11/chain1t.log`.

## Done (commits, all local)
- **ea15e94a35** batch line `bottom_cpu_msec=` (the src part of costbar-sanity 3a71e25b2d, print-only), so this
  batch gives v6's `--contended` time sanity check real thread CPU.
- **8a2a1dfabf** ledger Stage 12: v6 wall gate on S11's batch. **a2b7cbaf01** ledger: 52004 gi4 k=4 at d8 b0 = T7.
- **eede551972** PROTOTYPE `MTG_FIRST_PASS_STAGE` (heurarm slot FIRST_PASS_STAGE, DEFAULT OFF). TurnSolver.cpp:
  `FirstPassStageOn`, `FpsWave0Scope`, `t_fps_wave0` (EffectiveFdLeafDepth -> 0 in wave 0), wave 0 / wave-1 ceiling /
  cut commit in FullSearchLine's pass loop (search "FIRST-PASS STAGING"), counters `g_fps_*` printed as
  `[rollout-stats] first_pass_stage ...` (MTG_ROLLOUT_STATS=1), test seam `FirstPassStageCountsForTest`, unit test
  `test/unit/test_first_pass_stage.cpp` (registered in CMakeLists; NOT YET BUILT OR RUN -- HeuristicArm.h is in the
  test PCH, so mtg-test rebuilds all ~377 TUs: hours at 1 job). `mtg`/`mtg-analyze` built (Release, 58 min at 1 job);
  snapshot `laststand_s12/mtg_fps`.
  Scope (stated in the code comment): rollout-leaf ladder only (no value leaf, no forced heuristic/constant/value
  leaf, no sampled-gate/oracle/skip-leaves pass), decision root, budget != nullptr. Wave 1 upgrades in PROVIDER order
  (the note's best-first-by-wave-0 order is NOT built: reordering the root m2 scan breaks its order-dependent folds
  and changes the root tie-break). SolveWithLookahead's first pass not staged. Hinata (value leaf) never stages.
- 52004 gi4 k=4 (T2, Claude's hold + Prismatic Omen) at **d8 b0 = T7** (Claude's turn): the d5 b20 T8 is
  budget-bound, not a completeness gap. In the ledger.

## Measurements so far
- Codex interim at 22:38 UTC: 70/100 paired Last Stand games, five digests moved, four slower and one faster, net **+4 turns**. Real units ON/OFF 0.706x and real wall ON/OFF 0.741x. The same batch's Hinata OFF control has 100/100 pairs with identical play across arms: LS ON 22.84 s/game versus Hinata OFF 19.70 s/game, preliminary **1.16x Hinata** on wall (bar 0.65x). Avoid multiplying the older 0.924x gate by this arm ratio; that older batch had different contention. Full 100-game result and v6 gate still pending, so keep the flag OFF.
- v6 gate on S11's batch (`laststand_s12/gate_s11_{wall,cont}.txt`; Last Stand rows re-pathed by
  `laststand_s12/gatefix.py` because suite_gate's ROOT is the costbar-sanity worktree): **wall 0.924x FAIL**;
  --contended units 1.803x FAIL (time sanity 0.924x = re-measure flag); thread CPU 1.445x (info); wall/cpu Last
  Stand 1.12, Hinata 1.76 (Hinata descheduled far more, so wall flatters Last Stand). v6 pools all 200 Hinata d5 b30
  rows; the coordinator's 0.903x / 2.469x was v5 on the 100 gate rows. In the ledger.
- Prototype sanity, Last Stand seed 29003 gi2 d5 b20 (`laststand_s12/q/`): units 210,363 -> 90,982 (-57%), win
  **T5 -> T6** (slower). Cause (MTG_TRACE=search, `q/t0`, `q/t1`): at T2 the unstaged pass 1 cost 43,388 units
  (2.4x the 18,000 budget) and found T5; staged, wave 0 cost ~116 units and read T6, wave 1 was cut at 18,026 with
  partial = T6 -> committed the partial (Prismatic Omen on T2 instead of land + hold). The T5 line sits past the
  budget in provider order; wave 0's greedy leaf did not see it either. That is the lossy side the A/B measures.
  Needs a d8 b0 recovery check like every other slower game.

## Running (as described by S12; current PIDs above)
1. **A/B batch** `laststand_s12/ab/run.sh`: run.sh PID **2110606**, mtg_fps PID **2110607** (the coordinator re-pinned
   both to **core 19** with taskset; affinity does not change results). Manifest `laststand_s12/ab_m.json`
   (`mkab.py`): 74 jobs / 3,750 games, every block twice (on_ = flags MTG_FIRST_PASS_STAGE true, off_ = false),
   interleaved: Last Stand d5 b20 100 games (seeds 34001+10b, gi 10b, held-out), Hinata d5 b30 100 (same seeds,
   profile owns depth), and 17 smoke rows (no-VL decks Hydras, Creatureless Burn, Shades, Green Stompy, Mill d5;
   Modern Auras, Buyback, Shadowborn d3; VL decks' d3 rows Vampires, Burn, Merfolk, Goblins, Angels; d5 Zombies,
   Elves, White Knights, Burn). Output `ab/out`, `ab/err`, per-game `ab/wins/`; marker `ab/DONE` (holds rc).
   Started 18:48 UTC; expect ~10 h on one thread. Waiter: `while kill -0 2110606 2>/dev/null; do sleep 60; done`
   (run_in_background; re-arm before 2 h; never pgrep -f).
2. **chain1t.sh** (S11's, PID **1864849**, core 23): now on the g4 sign check head arm (`laststand_s11/g4s/head/`,
   7 of 20 jobs at 17:26), then fix1 arm (`g4s/fix1/`); markers `CHAIN_G4HEAD_DONE`, `CHAIN_DONE`.

## Remaining, in order
1. When `ab/DONE` appears: `python3 laststand_s12/abcmp2.py laststand_s12/ab` (per deck: moved digests, net turns,
   slower/faster games, real units / real wall / real CPU off vs on). Hinata on/off must be byte-identical (it never
   stages); any Hinata move is a bug. Every SLOWER game: recover it at `--depth 8 --budget-ms 0` (single game:
   `--seed <s> --game-index <gi> --games 1`, MTG_FIRST_PASS_STAGE=1, MTG_RSS_CAP_GB=4), the 29003 gi2 game too.
2. v6 gate for the flag-ON arm: write a filtered out/manifest holding only on_ls_* and off_hin_* (+ off Hinata smoke
   none here) rows, re-path Last Stand with `gatefix.py`, then from the costbar-sanity worktree:
   `python3 scripts/suite_gate.py --cost "../laststand/decks/Last Stand" --probe <out> <manifest> --probe-err <err>`
   and again with `--contended`. Same for the off arm (the control).
3. Build + run the unit test: `MTG_PGO=0 MTG_BUILD_JOBS=1 taskset -c <19|23> ./build.sh release -- --target mtg-test`
   then `build/Release/mtg-test -sf="*first_pass_stage*"`. Only on a free Last Stand core (19 or 23).
4. Write the result into `docs/design/first-pass-budget-staging.md` (a "Prototype and measurement" section: what was
   built, the scope limits above, the A/B, the gate) and the ledger Stage 12; commit locally.
5. g4 sign check when `CHAIN_DONE`: `python3 laststand_s11/abcmp.py laststand_s11/g4s/fix1 laststand_s11/g4s/head`
   (A = old); every slower game in the head arm needs a d8 b0 recovery; net <= 0. Ledger.
6. Report via the parent. USER items: adopt staging or not (with the A/B numbers; recommend, do not decide); the
   gate verdict in wall terms with the CPU caveat (a quiet-box wall measurement is what the rule asks for).

## CPU / process rules (coordinator, 2026-12-28)
- **Last Stand may use cores 19 and 23 ONLY** (coordinator 2026-12-28 ~18:55: Recursion is pinned to 20-22, Last
  Stand's chain to 23, the A/B moved to 19). Never more than 2 threads in total; builds MTG_BUILD_JOBS=1.
- MTG_RSS_CAP_GB on EVERY engine run (12 batch, 4 single), MTG_PGO=0, ./build.sh only, no timeouts, long runs
  detached (setsid nohup; the inner script writes its own PID: `$!` of setsid is NOT the run), DONE marker, waiter on
  the real PID. Never pgrep/pkill by name. Binaries run from build/ or scratch; scratch under build/scratch/claude/.
- Earlier (2026-12-28 ~08:00, VERBATIM): "a fleet-wide A/B the USER asked for needs 2 of the box's 8 threads from
  about 08:00-10:00 UTC for ~12 h. Last Stand's share drops from 2 threads to 1 for NEW work ... from then on keep to
  1 thread in total (builds included: MTG_BUILD_JOBS=1)." The fleet finished (pbs-fleet/fleet.DONE, 17:38) and the
  S12 brief allowed a SECOND thread once fleet.DONE existed, never more than 2 in total.

## USER rulings (verbatim)
- Cost gate, 2026-12-28: "I think I already answered this. The real gate is wall time, but we give some leeway on
  those numbers if there is contention. We may use units or some other measure (CPU time?) for the situation where
  there is contention." / "the sanity check is not guaranteed to be 0.65 because of contention, but I think we'll
  assume that it should not be above some other number like 0.8 or 0.9 without there being an issue at least worthy
  of a re-measure." / "So, essentially, the expectation would be that the deck will still be faster than Hinata even
  in the worst case." / "But, to be clear, this is only when running under contention. If we can get more accurate
  wall numbers and find they pass the 0.65 bar we just stop." (suite_gate v6, costbar-sanity 6fcf1d44dc, not
  landed: default gates wall ms <= 0.65x; --contended gates units <= 0.65x with time sanity >= 1.0x fail, >= 0.8x
  re-measure. Run it from the costbar-sanity worktree; do not copy it into laststand.)
- Cost bar: "<= 0.65x Hinata per REAL game (the new deck's own mulligan bottoming excluded)." "comparing play
  settings of the deck to play settings on Hinata is the primary thing. They don't need to be the same settings, but
  what we ship for the deck."
- Currency (2026-12-26): "The 0.65 is preferably wall time, but on this box we should use work units because of
  contention." (superseded by the 12-28 wall-gate rulings above.)
- "I'm the only one who decides when an exception is required." "To be clear, I don't want to make an exception for
  the suite entry without a lot more effort. Exceptions should be very rare as my goal is to have almost all decks
  notably faster than Hinata after the keep table is active." Never get under the bar by changing mulligan/keep
  policy or play settings; only search and per-node performance.
- LOCK_ONLY / BTL_POLICY (2026-12-26): "If I'm not misreading anything these seem like improvements even if LOCK_ONLY
  is somewhat minor. In that case we'll keep them on."
- USER 12-26: "I consider it a bug if we have to open main 2 just to reconsider options."
- USER 2026-12-24 (in code): "do not use the first main" (Last Stand plays everything in main 2).
- Design-note constraints (verbatim in docs/design/first-pass-budget-staging.md section 2): "everything should be
  findable at unlimited or large budgets. Adding more budget should fill in more of these lines proportionally." /
  "Unlimited budget is not a special case, it is just the limit to which increasing budget converge toward." / "A
  truncation may stop the search EXPLORING; it must not make it FORGET something it already proved." / "I still want
  to retain searched-with-heuristics no matter the approach." / "I prefer solutions that fully complete a turn before
  going to the next" -- "(when restricted by a budget)". "+1 is not neutral. 0 is neutral."
- First-pass staging adoption is the USER's decision (coordinator surfaced it and took the recommendation: build
  behind a per-job flag, default OFF, and measure).
- All earlier Last Stand rulings are verbatim in the ledger's "USER rulings" / "USER answers" sections and in
  logs/laststand/s11-handoff.md. Standing rules: no greedy pick in the search window; "do nothing" is always an option
  at every search root; a budget may re-price work but never make a line unfindable at unlimited budget; no
  unbudgeted-only changes; never change mulligan/keep policy or play settings to pass the gate; never propose a cost
  exception; a second search or extra main that helps only by reconsidering options is a defect in the first search;
  lossy narrowing = A/B + USER decision, reported, never blocking; sound folds default ON.
- From the parent (not to re-litigate): MTG_LAZY_LEAF_BUDGETED stays OFF.

## Open USER decision
- Adopt first-pass staging (`MTG_FIRST_PASS_STAGE`, default OFF) or not: report the A/B (per deck net turns,
  faster/slower counts, real units / wall / thread CPU, d8 b0 recovery of every slower game incl. 29003 gi2) and the
  v6 gate in both modes; RECOMMEND, do not decide. Also report the gate verdict in wall terms with the CPU caveat.
