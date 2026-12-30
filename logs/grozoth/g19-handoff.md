# Grozoth G19 handoff (2026-12-28 ~19:50 UTC) -- addressed to a CODEX agent

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/grozoth`, branch `grozoth-analysis` (LOCAL: never push, never
merge, never join the push queue; the parent lands). Ledger `docs/design/analysis-Grozoth.md`, section **G19** (at the
end). Scratch `S=/workspaces/MagicDeckTester2/build/scratch/claude/grozoth/` (`S/g18` = G18's, `S/g19` = mine).
Predecessor handoff: `logs/grozoth/g18-handoff.md` (read its USER rulings; they are repeated below).

## Done (commits on grozoth-analysis, on top of G18's a8e5982b6)
- Codex 23:57 UTC: second dynamic viewer audit finished `viewer_audit2.DONE=rc=0`; the two-game sweep plus 40-game targeted escalation verified Azusa `legend_keep` and Myojin `dragon`, with Terastodon `target` classified as state-gated. Focused existing Release `mtg-test -tc='*Terastodon victims (human)*'` passed 4/4 cases, 51/51 assertions. The live target JSON frame was not reached in this sweep; the unit chooser pins its conditional behavior. Stage 5h passes, while Stage 6a classification sign-off and the cost gate remain open. Core 23 is free; p4's inherited replay continues on its own core.
- Codex 23:38 UTC: second dynamic viewer audit launched from this source worktree on core 23, wrapper PID **2223850**, script `/workspaces/MagicDeckTester2/build/scratch/claude/grozoth/g19/run_viewer_audit2.sh`, outputs `viewer_audit2.{out,err}`, marker `viewer_audit2.DONE`. Completion waiter exec cell **1127** and two-hour timer cell **1128** verified. The first audit's Terastodon state-gated miss is classified in the source manifest; read this rerun and make a targeted human chooser repro before claiming viewer readiness. The separate p4 TPK replay remains on its frozen binary and core; no inputs were changed.
- Codex viewer follow-up (2026-12-28 22:34 UTC): dynamic audit `build/scratch/claude/grozoth/g19/viewer_audit.out` ended `rc=1` solely on Terastodon's `target` expectation after a 40-game targeted search. Its target frame is conditional on chosen destroy count K > 0 and more legal permanents than remaining forced picks; the count is already a cast-plan choice. The human chooser and arbitrary victim selection are pinned by `test/unit/test_terastodon_k.cpp`. Added a precise `STATE_GATED_TYPES` entry to the audit and recorded it in the ledger; static audit exits 0. Do a focused viewer-protocol repro and re-run dynamic audit after p4 releases Grozoth's one-core lane. Source branch's profile is now present (commit `aadf504846`); p4's binary and manifest remain untouched.
- Codex continuation `5e05de52b8`: static viewer audit now exits 0 after wiring Grozoth lose-defender and Myojin divinity removal to board activation and provisionally classifying seven automatic/filter params. The classifications need Stage 6a user signoff. `MTG_PGO=0 python3 scripts/analyze_deck.py decks/Grozoth/Grozoth.cod --coverage-only --offline` found 0 missing and 0 partial cards (output `build/scratch/claude/grozoth/coverage.codex.json`). `tools/play/server.js` currently marks Grozoth **unplayable**: no baseline `decks/Grozoth/Grozoth.profile.json`. Next: after a core frees, build/run the analyzer with the documented depth override for this expensive deck, commit the baseline profile, then run the dynamic viewer audit and targeted board-activation repros. No new engine job has started as of 20:20 UTC.
- `3b1b13a35` **fix(determinism): second units carrier.** `t_elves_short_memo` (DecisionProviders.cpp, thread_local,
  keyed on board + game_seed; Elves cast-order ladder's `ElvesOrderShortfall`) was never cleared per game; a hit skips a
  charged trial apply. Now cleared in `TurnSolver::ClearPerGameCaches` (declared locally in TurnSolver.cpp to avoid a
  header rebuild). Found by gdb call-path diff on the old Profile build (same game twice: 1,276 then 1,258 units).
  After the fix: same game twice 1,276/1,276; `S/g18/h/X1.json` 1,276.
- `a74a06404` **probe** `__tpkn` (job-name key; no env/HeuristicArm entry; defaults unchanged): TPK's win clause fires
  only when the cut pass reads NO win at all.
- `317d3a36b` ledger G19: invariance, carrier fix, TPK verdict + root cause, exemption verdicts.
- Binaries: `S/g19/mtg.f2` = src at 3b1b13a35 (fix only on top of b3); `S/g19/mtg.f3` = HEAD src (a74a06404; identical
  to f2 for any job whose name lacks `__tpkn`). `S/g19/mtg.prof` = old symbol build (Dec 25) used only for gdb.

## RUNNING (started by G19; do NOT kill -- let them finish)
Codex has no task notifications: wait with a PID loop, e.g.
`while kill -0 <pid> 2>/dev/null; do sleep 60; done` (never pgrep/pkill by name).
1. **p3** -- engine PID **2129682** (`S/g19/mtg.f3 --batch S/g19/p3/p3.json --threads 1`), launched 19:2x UTC.
   DONE marker `S/g19/p3/DONE` ("rc=N"), log `S/g19/p3/p3.log` (per-job lines), per-game `S/g19/p3/logs/<job>.{wins,units,gamecost}`.
   Contents (44 jobs / 395 games): the `__tpkn` arm on the Keep Mana ab/ab2 rows (1-head + 2HG), KM WW-Elves rows, the
   smoke rows TPK moved; d8 b0 (`ignore_play_profile`, budget 0) replays, NEW arm only, of every slower game of: k0->k1
   Keep Mana (17 games), old->k0 Keep Mana gi1 (1-head + 2HG), b0->bg Grozoth g00/g22/g25.
2. **p4 chain** -- script PID **2129786** (`S/g19/p4/p4.sh`): waits for 2129682 to exit, then runs
   `S/g19/mtg.f3 --batch S/g19/p4/p4.json --threads 1`. DONE marker `S/g19/p4/DONE`, log `S/g19/p4/p4.log`, logs
   `S/g19/p4/logs/`. Contents: d8 b0 replays of the TPK-slower **Gods** games (gods2hg gi22; gods gi11, gi22, gi28; gods
   and gods2hg smoke gi2). Each takes ~1-2+ h on 1 thread (gods2hg gi9 took 50 min; gi22 ran >1.8 h before I stopped p2).
   These are owed because TPK goes to the USER as an adoption decision (coordinator: queue them; only drop slower games
   of an arm nobody will propose). Wait on PID 2129786.
- Stopped by me (my own runs, partial outputs kept): `S/g19/p1` (rc=143; 7 jobs done incl. tpkn Gods/Buyback rows, CB
  gi31 and gods2hg gi9 replays) and `S/g19/p2` (rc=143; gods2hg gi11 replay done).

## Measurements (details + tables in the ledger G19 section)
- Codex interim p3 read (2026-12-28 21:21 UTC, Keep Mana `__tpkn` rows finished; p3 still running): vs k0 (NOWIN on, TPK off), Keep Mana 1-head 128 games: 1 moved faster, 0 slower, sum -91 (a no-win recovered), units 0.9818x; Keep Mana 2HG 32 games: 1 moved faster, 0 slower, sum -91, units 0.9499x. Vs broad k1 (TPK on), narrow `__tpkn` recovers 4 games / -276 in 1-head and 2 games / -93 in 2HG, at ~1.21x units. The narrow shape still fails on Gods and Gods 2HG as described below; this partial KM result does not change the default or adoption verdict. Read p3 d8 b0 rows only after its DONE marker.
- **Invariance:** `S/g18` r1 vs s0 (1,071 smoke games): 0 digest/0 turn diffs, 1 units diff = the Elves carrier. Fixed
  binary f2 default-order 1 thread (`S/g19/inv`, 1,098 games) vs b3 shuffled 2 threads (s1): 1,069/1,071 identical, the
  2 differing are the fixed carrier (WW Elves d3/d5 gi0, now their alone values 2,543 / 1,276). Alone check (`S/g19/al`):
  9/9 sampled games equal s0. Old binary vs f1 (fix 1) in a pooled tier: 1 units diff (Beasts 2HG gi0), no play diff.
- **TPK (k0 -> k1, NOWIN on both; `abcmp.py`, no-win = 99):** Gods +185 (3 slower), Gods 2HG +93, Keep Mana +185 (4
  slower), Keep Mana 2HG +467 (13 slower), Buyback units -1/-2% no turn moved, all else identical. Several wins become NO
  win. Smoke: Gods/Gods 2HG gi2 6 -> no win, KM/KM 2HG gi2 8 -> 7. Units fall (0.68-0.82) because the search stops early.
  **Root cause** (`S/g19/tr`, Gods s8008023 gi22): T1 pass 1 (d1) reads win 5, passes 2-4 read 6 and are all cut; TPK
  keeps the d1 line and the game never wins. The kept "completed" pass is SHALLOWER and its win is a horizon-leaf
  estimate, not a proof (uncut ladders also oscillate 5,6,6,5).
- **`__tpkn` probe vs k0:** Buyback identical turns; Gods +93 (gi28 6 -> none), Gods 2HG +93 (gi9 6 -> none). Fails too.
  Keep Mana `__tpkn` rows are in p3 (read with `python3 S/g19/tools/abcmpw.py S/g18/big/logs k0 S/g19/p3/logs tpkn`).
- **NOWIN (old -> k0, TPK off):** Keep Mana +91 and KM 2HG +91 (gi1 each, 8 -> none), Creatureless Burn +90 (gi31),
  CB 2HG -1. CB gi31 recovers at d8 b0 (T7, `S/g19/p1`); the KM gi1 pair recovered in G15 and is re-run in p3.
- **Exemption (g18/big, vs b0 = off):** amended `bs` (STRICT 1): 0 games moved anywhere (Grozoth 100, kc1 44, Maze's End
  and Blood Sun 1-head/2HG 32 each); units 0.9986 Grozoth / 0.9988 kc1 / ~1.0000 elsewhere. G16 shape `bg`: Grozoth +3
  (g00 5->6, g22 6->7, g25 4->5), units +0.9% / kc1 +1.8%. Neither shape moves Blood Sun or Maze's End.
- d8 b0 so far: CB gi31 (k0) T7 (recovers vs old T8); gods2hg gi9 (k1-slower, k0 6) T6 recovers; gods2hg gi11 T6 recovers.
- Cost bar: NOT re-measured this session (last gate read: Grozoth 0.934x units, 2.256x wall vs Hinata; fails both).
  Wall ratios inside `abcmpw.py` output are not comparable across runs (big ran 2 threads shared, p* 1 thread).

## Remaining, in order
1. Wait for p3 (PID 2129682 / `S/g19/p3/DONE`), then read:
   - `python3 S/g19/tools/abcmpw.py S/g18/big/logs k0 S/g19/p3/logs tpkn` and `... k1 ...` (KM tpkn rows);
   - the d8 b0 replays: `grep played= S/g19/p3/p3.log | grep _new` -- each job name is `<row>__gNN__<A><B>_new`; it
     recovers if its win turn <= arm A's turn at d5 (from `abcmp.py S/g18/big/logs A S/g18/big/logs B` "slower games").
2. Wait for p4 (PID 2129786 / `S/g19/p4/DONE`): Gods d8 b0 replays, same reading.
3. Unit target: `MTG_BUILD_JOBS=1 ./build.sh release -- --target mtg-test-g14` (only when NO engine run is going; ~10
   test TUs + FlagRegistry), run `build/Release/mtg-test-g14` (G17: 150/150).
4. Full scenarios on HEAD: `MTG_PGO=0 MTG_RSS_CAP_GB=4 MTG_BIN=S/g19/mtg.f3 SCEN_JOBS=1 bash test/scenarios.sh` (G17: 797/797).
5. Ledger G19: add the p3/p4 results, unit and scenario results; commit locally; final report to the parent.
6. Recommended follow-up for the parent (not started): delete the `__tpkn` probe if the USER rejects TPK.

## Open USER decisions (surface with data; keep current defaults; never block)
- **MTG_TRUNC_PASS_KEEP** (default ON in local b808a00f6, not on origin): fails "every deck net <= 0" on held-out (Gods,
  Keep Mana, +930 turn-sum total, wins lost). My recommendation: **OFF / delete** -- the premise fails because the kept
  pass's win is a shallower leaf estimate. Also the narrower `__tpkn` shape fails on Gods.
- **MTG_NOWIN_LINE** (G17): without TPK it is +91 KM, +91 KM 2HG, +90 CB on held-out (the three G15 games), each
  recovering at d8 b0; it still fails net <= 0 on those decks. Recommendation: do not adopt as is; the KM gi1 defect (a
  cut d6 pass overriding d5's suspend line) needs a different fix than TPK.
- **Bounced-land exemption** (`MTG_BP_BOUNCED_LAND`, default OFF) with the amended `MTG_BP_BOUNCED_STRICT`: play-neutral,
  -0.1% units on Grozoth/kc1, no help for Blood Sun / Maze's End. Recommendation: adopt only if the USER wants the
  unit saving; it does not deliver the hoped-for Blood Sun / Maze's End gain.
- Within-game charging of the Elves shortfall memo (a hit charges 0 units, not what a miss would): making it charge is
  a play change for Elves decks; USER call.
- Gate default mode (wall vs units) for the cost bar: open USER question; report both numbers.

## USER rulings (VERBATIM)
New 2026-12-28, on the cost bar:
- "As I said, wall time is preferred, but we need an approach that can work under contention as well. Regarding the reprice let's wait on that and find out how it would work after we have dealt with the current decks. I'll admit that A is kind of an issue. We probably shouldn't allow that. Potentially we could do a wall or CPU time sanity check on the bar just to make sure we aren't getting messed up by using units or something else that doesn't effectively track wall time."
- "To be clear, the sanity check is not guaranteed to be 0.65 because of contention, but I think we'll assume that it should not be above some other number like 0.8 or 0.9 without there being an issue at least worthy of a re-measure."
- "So, essentially, the expectation would be that the deck will still be faster than Hinata even in the worst case."
- "But, to be clear, this is only when running under contention. If we can get more accurate wall numbers and find they pass the 0.65 bar we just stop."
Carried from g18-handoff.md:
- 2026-12-27, on moving the breakpoint roadmap and the bounced-land exemption ahead: "3. Let's try them out."
- "Yes, that simplifies things for now. We might want to try allowing replay of any bounced land without a
  breakpoint…" / "But this is a follow-up step."
- "Yeah, I can't see a great reason for the additional breakpoints on additional lands… It would be great if it
  actually helped decks like Blood Sun and Maze's End which are difficult cases."
- Second search, 12-26: "I consider it a bug if we have to open main 2 just to reconsider options." / "Unless it is
  truly something relevant to going after combat (like the Krovikan Horror Sacrifice) it should be either considered by
  the original line or after a breakpoint. We often seem to use the second main as a crutch to fix issues with our line
  or breakpoint handling."
- Units (2026-10-30): "They should run the same statements if given the same budget and depth etc. How much cache space
  or how many other threads are running should only be able to impact performance at most." And: "If we are adding
  caches we should make sure they don't change the units."
- G12 brief: "We can't break "the hit charges what a miss would" for the shared cache. That was an intention design
  decision to keep games consistent everywhere."
- Cost bar: 0.65x Hinata real-game units at the deck's shipped play settings. "I'm the only one who decides when an
  exception is required." / "The 0.65 is preferably wall time, but on this box we should use work units because of
  contention." / "I guess comparing play settings of the deck to play settings on Hinata is the primary thing. They
  don't need to be the same settings, but what we ship for the deck." / THE GOAL: "real-game cost at most 0.65x Hinata.
  Real game means excluding the new deck's bottoming (mulligan trial) cost. Only the USER grants exceptions, and agents
  never propose one."
- Adoption bar: every slower game recovers at d8 b0; every deck net <= 0: "+1 is not neutral. 0 is neutral."
- Earlier rulings (multi-land, Karoo cycle, breakpoint minimisation): `logs/grozoth/g16-handoff.md`, verbatim there.

## Brief rules (G19)
CPU: Grozoth's share is 1 THREAD in total (p3/p4 use it; run nothing else engine-side until they finish). Builds:
`./build.sh` only, MTG_BUILD_JOBS=1, never overlapping an engine run. Every engine run: MTG_RSS_CAP_GB (12 batch / 4
single) and MTG_PGO=0. No timeouts. Long runs: setsid nohup, real PID, DONE marker, kill -0 waiter. One pooled --batch
per run. No push / no queue; commit locally. Never touch references/. Never edit a running script or a header mid-build.
No greedy in the search window; "do nothing" always an option; a budget never makes a line unfindable. USER-owned
decisions: report with data + recommendation, keep current defaults, never block on a question.
