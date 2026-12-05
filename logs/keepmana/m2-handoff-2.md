# Keep Mana m2 deferral -- HANDOFF 2 (2026-12-05)

Worktree `.claude/worktrees/keepmana-m2`, LOCAL branch `keepmana-m2`. NEVER push (subagents never push).
Previous handoff: `logs/keepmana/m2-handoff.md` (design, Chamber rule, root cause of the old +0-17% units). Brief:
`logs/keepmana/m2-brief.md` (+ addendum). CPU: cores 0,4,5 only (`taskset -c 0,4,5`, `--threads 3`,
`MTG_BUILD_JOBS=3`); a sibling on `keepmana-search` holds 1,2,3 (general TurnSolver search folds) -- keep edits to the
deferral / bank code. Scratch: `/workspaces/MagicDeckTester2/build/scratch/kmm2/` (= `$S`).

## Commits (keepmana-m2, local)
- `aaa0df2c5` WIP: the one-plan post-combat tail + split-tap (Chamber) bank rule (handoff 1).
- `7a827ac9e` WIP: the three unit-failure fixes below + design doc section 2 updated (section 5 still empty).

## The three unit failures -- fixes (status: see UNIT STATUS at the bottom)
1. `test_keep_mana.cpp` "pre-combat green fold ... a main 2 holds only a needed split-tap land": the old
   pure-{G}-only test rewritten to the USER ruling -- with `uses_second_main` and nothing in hand, Pool AND Chamber
   bank (G4 U1 -> G4 after the boundary); with Kruphix {3}{G}{U} in hand the Chamber is held (Pool still banks, G3).
2. Chamber "tail needs it": a real bug in `PreCombatHoldSplitTapLands` (ManaPayment.cpp). `AvailableManaPool`
   already credits `floating_mana` (FloatLeftoverManaEnabled), and the probe added the floating green AGAIN, so both
   pools paid Kozilek {10} and the Chamber banked. Fix: the probe copies clear floating / floating_creature /
   floating_bigspell, then add back only the retained {G}. (Verified passing in an intermediate build.)
3. Emrakul loop, variant A (search T6, executor T5) -- MECHANISM: `SplitPostCombatTail` cleared the breakpoint pins
   on the tail. In the rollout the Eye's tutor (a breakpoint) in the tail resolved EMPTY ("done acting"), so the
   Eye -> Emrakul turn was scored "tutor, cast nothing" (no extra turn); the executor's main 2 re-solved there and cast
   Emrakul. Played != scored; every Kozilek/Eye tail was under-valued. FIX (both worlds):
   - the tail KEEPS bp_choice/bp_at/bp_all/bp_pre (only land + recorded `breakpoint_actions` cleared);
   - breakpoints numbered ACROSS head and tail: `M2DeferredTail::bp_seen0` = head's count, written at the head's end
     (rollout: `ApplyPlanDirect` is now a wrapper around `ApplyPlanDirectBody`, which outputs its final `bp_seen`;
     executor: an RAII guard on `bp_seen_exec` in `AIEngine::TakeTurn`), read by the tail's apply
     (`t_m2_tail_seen0_in`, set in `SimulateCombat`) / the executor's main 2 (`exec_tail_seen0`);
   - the tail key (`M2TailKeyCompute`) folds pins + bp_seen0 (else post-apply dedup skips a tail-targeting variant);
   - a resumed apply (bp_resume) swaps the snapshot's tail segment for its own pins (`AttachPostCombatTail(..., true)`);
   - REPORTING PROBE: the search loops read an apply's breakpoint channels right after it returns (g_bp_any_last /
     g_bp_classon_last for the wave-0 collapse, g_bp_cands_last for the rank skip, g_bp_seen_last for walker slots),
     but the tail's breakpoints fire after combat. So when `PlanOpensBreakpoint(tail)` the wrapper runs
     `SimulateCombat` on a COPY after the body has unwound (skipped for a node's pending partition apply). This is
     the deferral's one added cost; the A/B units measure it. If units come back above base, the next idea is to
     reuse the probe's post-combat state in the real `SimulateCombat` (needs a safe "state unchanged" check), or to
     restrict the probe to the search loops that read the channels.
   - Residual to disclose: none known beyond handoff 1's (a deferred action inside a mid-plan continuation runs in
     main 1).

## Running jobs (all mine)
- `$S/build4.sh` (setsid, PID 1362130): `./build.sh release -- --target mtg-test` then `./build.sh release` ->
  `$S/build4.log`, `$S/build4.DONE` (rc).
- `$S/chain2.sh` (setsid, PID 1362553, log `$S/chain2.log`): waits build4.DONE==0 -> copies `build/Release/mtg` to
  `$S/bin/mtg-new2` -> `mtg-test -tc='*Keep Mana*'` -> `$S/unit_km2.out`, `$S/UNIT_KM2_DONE` (stops with
  `$S/CHAIN2_DONE` "unit rc=..." if it fails) -> PILOT (base vs A, 24 games/shape, `$S/pilot/pilot.json` ->
  `$S/pilot/pilot.out`, logs `$S/pilot/logs`, `$S/pilot/PILOT_DONE`) -> full five-arm A/B (`$S/ab/ab.json`, 150
  g/shape x base/a/b/au/bu x d3 b10 s84001 / d5 b20 s85001 / 2HG d5 b20 s86001, ~4 h+) -> `$S/ab/ab.out`,
  `$S/ab/ab.err` (heartbeat), logs `$S/ab/logs`, `$S/ab/AB_DONE` -> base check on the PRE-CHANGE binary `$S/bin/mtg-pre`
  (`$S/pre/pre.json`, 30 g/shape) -> `$S/pre/pre.out`, `$S/pre/PRE_DONE` -> `$S/CHAIN2_DONE` "ok".
  (Marker names are UNIT_KM2_DONE / CHAIN2_DONE -- the chain was already running when the coordinator named
  UNIT_KM_DONE / CHAIN_DONE; ab/AB_DONE and pre/PRE_DONE are as named.)
- Wait with a `run_in_background` waiter on the marker files only (never pgrep -f the chain).

## Pairing
`python3 $S/pair5.py <logsdir> <out> [arms...]` -- per shape vs base: paired avg win turn (unwon = 9), faster /
slower, play-moved count, units/g and ms/g with ratio vs base, every turn-moved game listed (SLOWER flagged).
- Pilot: `python3 $S/pair5.py $S/pilot/logs $S/pilot/pilot.out a`
- A/B: `python3 $S/pair5.py $S/ab/logs $S/ab/ab.out a b au bu`
- Base vs pre: the first 30 games per shape must be identical -- compare `$S/pre/logs/km_base_<sh>.wins` against the
  first 30 lines of `$S/ab/logs/km_base_<sh>.wins` (gi, wt, digest).

## What remains, in order
1. Check UNIT_KM2_DONE. If red, the chain stopped: fix, rebuild (build.sh release -- --target mtg-test, then
   build.sh release), relaunch `setsid nohup $S/chain2.sh > $S/chain2.log 2>&1 &` (remove build4.DONE handling or
   rewrite the wait to the new build marker).
2. Pilot (~15-20 min): units/g of A vs base. If A is well above base, it is our own run -- stop the A/B, attack the
   probe cost (see fix 3), rebuild, relaunch. Else let the A/B run (watch `ab.err` heartbeat near 3/3 in its first
   10 min).
3. When AB_DONE: pair5 for a/b/au/bu vs base. Base vs pre identity check when PRE_DONE.
4. Every slower game: single-game repro at `--depth 8 --budget-ms 0`, both arms (`seed = base+gi`, `--game-index gi`,
   same flags as the arm).
5. Validate: full `mtg-test` (already built by build4), `test/scenarios.sh`, smoke (`THREADS=3 MTG_PGO=0 taskset -c
   0,4,5 bash test/regression.sh smoke`); known pre-existing movers vs GT: the 4 Gods rows + Cyclone d5 s1001; any
   other mover needs a reason (Omnath-like pump / split-tap land under uses_second_main).
6. Fill `docs/design/keepmana-m2-defer.md` section 5 (sections 1-4 drafted; section 2 updated for fix 3); update
   `keepmana-provider.md` section 2 to point at it. Do not edit the ledger. Commit locally. Do NOT flip a default.
7. Report: fixes, the A/B table (base / A / B / A+U / B+U: paired win turn, faster/slower, units per shape vs base --
   USER goal: deferral cost AT OR BELOW base), slower-game attribution, smoke movers, and the USER decision stated
   plainly: A vs B, with or without the untappers.

## USER quotes (verbatim, from m2-brief.md + addendum)
- 2026-12-04: *"We could try just putting the Eldrazi and Eldrazi search in main 2 all of the time or exactly when
  Omnath might need it, but I guess even that has some potential issue with Omnath + Simic Growth Chamber. Still
  potentially a solid way to handle this without any significant increase in the search cost."*
- 2026-12-05: *"I think we should be doing the main 2 thing I mentioned since Omnath likes to be able to attack with
  power."* (adopt the deferral; WHICH variant -- A "all of the time" or B "exactly when Omnath might need it" -- is for
  the parent to put to the USER with the data)
- 2026-12-05: *"Arguably we could even put the untappers in main 2."*
- 2026-12-05, on the pre-combat Omnath bank: *"Simic Growth Chamber is the only difficult one because the blue will be
  wasted. If we need the mana for later and don't have lethal we should keep it up. Otherwise we can tap."*
- 2026-12-05: *"So, to be clear reducing its cost by reducing the cost of search is a great thing, because it helps
  everywhere. What I don't want to do are changes that only impact the performance before the mulligan profile."*
- 2026-12-05 (addendum): *"We just need to find a way to avoid heavy cost there, and in theory that should be possible
  if we are smart about it."*
- 2026-12-05 (addendum): *"Since we are splitting items that go in one and the other phase."*
- 2026-12-05 (relayed by the coordinator during handoff 2): *"2. Either are fine, but I think we should include the
  untappers and eldrazi there whenever we do main 2."* -> the candidates are A+U and B+U (the untapper deferral goes
  wherever the Eldrazi deferral goes); the parent picks A vs B on the A/B data (units and avg win turn). Keep base / A
  / B in the A/B as controls. The report's "USER decision" is therefore A+U vs B+U.
Coordinator's target (addendum): ONE main-phase plan, same plans as single-main; deferred actions tagged to execute
after combat; evaluation order main-1 actions -> bank -> combat (Omnath pumped by unspent green) -> deferred tail
paid from retained pool + untapped sources; Kozilek's draws open the full menu afterwards; no greedy; "do nothing
more" stays offered; report units per arm vs base, goal at or below base; say what cannot be kept inside the one plan.

## Measurements so far
None (no A/B has completed on any version of this shape).

## UNIT STATUS
(filled in below when build4 + the Keep Mana unit run land)
- build4: rc=0 (`mtg`, `mtg-analyze`, `mtg-test` all built from 7a827ac9e's sources).
- `mtg-test -tc='*Keep Mana*'` -> `$S/unit_km2.out`: **rc=0, 33/33 test cases, 1790/1790 assertions -- all three
  former failures PASS** (bank test rewritten to the USER ruling; Chamber "tail needs it"; Emrakul loop under A,
  both worlds T5).
- The chain therefore proceeded: PILOT running (`$S/pilot/`), then the five-arm A/B, then the pre check. Nothing
  measured yet at handoff time. Full `mtg-test` (all cases) not yet run -- step 5.
