# duel-cand11-fix handoff (agent #5 -> #6, parent session 9343bb0f; 2026-12-11 ~11:15 UTC; handing off at ~250K)

Worktree .claude/worktrees/duel-cand11-fix, branch wip/duel-cand11-fix-nc (local), REBASED on origin/feature/control-mode
f4149272b..21fa320a8 (docs only since NC; no src change upstream). Pushed as **wip/duel-cand11-fix-as** (this file's
commit). Older history: backup/2026-12-11/duel-cand11-fix-pre-nc, wip/duel-cand11-fix-nc (b15500157, pre-rebase).

## Commits made by agent #5 (on top of agent #4's handoff commits)
* 32f7641f5 ALWAYS-SWEEP DEFAULT (USER Q2) + lookahead sweep timing + WM2 reverted:
  - DecisionProvider::DuelAlwaysSweepsCreatures() (default false; EnchantedEveningDuel true). Trigger checked EXPLICITLY at
    each site with SpellEffects.h OpponentHasWaveTargetCreature(state, sweeper) (an opponent creature our Wave can
    TARGET: hexproof/shroud do not force -- surface this choice to the USER as information).
  - DuelRunner GenericWindow: loop-sweep option (wins_ties) taken UNSEARCHED (hold pruned), never for HumanResponder.
  - DuelRunner SweepWindow (both end steps): sweep UNSEARCHED; a human side is still asked.
  - DuelChannel LookaheadOpponentCombat: after burn + hasty development, BEFORE the attack, PerformWaveOpalSweep when the
    provider says so and a target creature exists. t_opp_combat is installed for the whole side thread (DuelRunner ~3485),
    so this covers EE's OWN-turn search projection of the opponent's turn (forensics M1) and both rollout twins
    (TurnSolver SimulateEndAndStartNextTurn, GameEngine RunTurnFrom). Counters now have value there implicitly: the loop
    needs fade_counters >= enablers + 1 before the attack. No separate counter-value term was added (see Remaining 4).
  - Deleted MTG_DUEL_LOOP_ALWAYS_SWEEP and MTG_DUEL_ROLLOUT_PRECOMBAT_SWEEP; TurnSolver macro gate back to cand11
    (`!HumanPlayActive() && WaveLoopSweepOffered(...)`). Remaining src diff vs origin: the HEX_SEARCH model (default off,
    agents #1-#4) + the above.
  - Unit tests (test_duel_wp10e.cpp): provider hook (EE duel true, EE goldfish/default false); trigger (land, own
    animated, hexproof Bogle, Goblin Guide, Opalescence-animated opposing Sterling Grove); lookahead sweeps before attack
    (EE duel provider: life 20, Guide exiled, Wave back at 5; goldfish provider / no Opalescence: life 18).
* b4bba2e3b FORENSICS M2: PerformWaveOpalSweep top-up releases a Wave whose linked cards are all opponent-owned creature
  cards (blink at any count; next cycle exiles them for good). Own-card links keep the old rule. Unit test added.
  Syntax-checked (DuelChannel, DuelRunner, EnchantedEveningDuel, test_duel_wp10e: -fsyntax-only rc 0). NOT yet compiled.

## RUNNING (started by agent #5; yours to manage)
Chain `build/scratch/duel/c11fix5/chain.sh`, PID 3442916 (status: c11fix5/status.txt), HEAD b4bba2e3b, HEAD:src 282a1ca5e:
1. lane build (box_lane --slots 2 --cap-gb 4, ./build.sh release mtg mtg-test; FULL rebuild, 501 steps, ~1.5-2.5 h)
   -> c11fix5/bin/{mtg,mtg-test,SHA.txt}; marker build.DONE.
2. lane units -> units.log, units.DONE.   3. lane identity (wp9/identity, 23 games, 2 threads) vs nc/landid ->
   id/identity_result.txt (needs "compared=23 identical=23 "), id/DONE. Any failed gate -> c11fix5/STOPPED + ALL.DONE.
4. then in parallel: `c11fix5/ab.sh` (A/B arm AS under `flock build/scratch/control-mode/BOX.lock`, --threads nproc,
   MTG_RSS_CAP_GB=34, resumable retry loop; markers ab/DONE | ab/STOPPED; loop.log) AND the memory probes in the lane
   (probe/probe.sh new = c11fix5/bin, then land = nc/binland/mtg; NF__merfolk__e153_g06 alone, VmRSS every 15 s in
   probe/<tag>/rss.txt, cap 10 GB; markers probe/<tag>/DONE). ALL.DONE at the end.
Wait with a run_in_background waiter on `kill -0 3442916` / the markers (never pgrep -f). No CronCreate was available
to agent #5; the A/B (~3 h) spans 12:30-20:00 UTC, so the parent's cron a1b68fd0 is the 2-hourly check.

A/B design (c11fix5/ab/manifest.json, 1257 duels, prefix AS__): ab4's 1199 NC keys minus the 2 with no binland result
(landfall__e081_g04, critter__e081_g16n) + 60 mill keys from abL (ab4's set has 20 decks, no mill) = 21 decks x ~60.
Binland arm = nc/ab4/batch.err (bin5 == binland) + c11fix4/abL (binland). No binland games need running.
Report: `python3 build/scratch/duel/c11fix5/pair5.py` (ALL(21) first, non-burn(18), burn(3), per deck with se, ident,
cpu, flips). Baseline ab4: ALL 41.2%, non-burn 46.9%, burn 8.9%.

## Remaining, in order
0. (coordinator, VERBATIM, owed to the forensics findings) "M1 (fix #1, est. +5-8 pp vs creature decks): EE's own-turn
   search projects the opponent's turn as an attack with the loop run only at the end step. The begin-combat loop the
   real duel uses is not modelled, so lines that assemble the lock get no value, and remaining Wave counters are not
   valued either. Example: stompy gi72 T4 cast Enchantress's Presence over Opalescence; the probe trace is in
   build/scratch/duel/forensics/probe. This is your task 2, the precombat/at-availability sweep in the lookahead. Make
   sure it covers EE's OWN-turn projection of the opponent's next turn, not only the opponent's own lookahead. Also give
   a remaining counter its value there." / "M2 (fix #2, cheap, a modelling bug): PerformWaveOpalSweep will not refresh
   a Wave that holds exiled creatures when no opposing creature is on the battlefield. The Wave fades and they return
   (stompy gi2 R7). Fix it so the loop can release and re-exile, with a unit test."
   STATUS: M1 sweep timing = 32f7641f5 (covers own-turn projection, see above); M2 = b4bba2e3b. To VERIFY once bin is
   built: replay stompy gi72 (B9__stompy__e072_g05, forensics/probe pattern, MTG_FD_TRACE=1) and stompy gi2 on c11fix5/bin
   in the lane; check T4 now casts Opalescence and gi2's Wave no longer fades with Wurm linked. "Remaining counter value"
   beyond the implicit loop-legality effect is NOT built: if gi72 still picks Presence, that is the next fix (e.g. the
   horizon leaf valuing Wave counters while Opalescence is live), measured, no lever.
1. Wait for the chain. If build/units/identity fails: fix, recommit, rerun chain.sh (it is idempotent; clear STOPPED and
   build.DONE first; write a .new and mv if you edit a script).
2. A/B result: ALL first (target >= 50%), non-burn, burn, per deck with se; ROOT-CAUSE every deck net negative (flip
   traces: rerun the flipped key on both binaries in the lane with MTG_FD_TRACE / "log": true).
3. Memory (task 4): compare probe/new/rss.txt vs probe/land/rss.txt. Under the WM2 binary e153_g06 ran past round 8
   at 10+ GB (binland: round 5, 335 s CPU). If the new binary still balloons: leak vs one runaway search -- check
   whether RSS falls between rounds (leak = monotone across rounds; runaway = one round's search), heartbeat
   plan/fsl pools, then massif on a short repro if needed.
4. Push the landing branch: `git fetch`; rebase on origin/feature/control-mode (linear, no merges); push as
   wip/duel-cand11-fix-land; give the parent the tip; `gh run watch <id> --interval 60` in the background.
   NEVER push feature/control-mode or phase-1-2-deck-analyzer.
5. abF tail (moot, WM2): agent #5 killed the QUEUED c11fix4/tail.sh (never admitted: it needed 34 GB free and blocked
   the lane head). If wanted, rerun it when memory is free; final WM2 table = `python3 c11fix4/pair4.py abF`
   (844/850 so far: -0.002, se 0.004, 5 ->EE / 7 ->opp).

## USER rulings (VERBATIM)
* "Always sweep makes sense for any opponent creatures." Earlier (12-09): "always sweeping creatures immediately upon
  combo availability and when new creatures enter is possibly the best option."
* Anchor: "I'm more thinking the full set of decks ... I think it should be at least even and probably better than
  even as it is considered strong." Report the full 21-deck ALL group first (target >= 50%).
* "removing the macro is not an option; it was a diagnostic". "Delete, don't lever."
* Q7 (WM2) unanswered -> cand11 behaviour stands (WM2 reverted).
* Q2 addendum: the rollout's sweep timing follows the always-sweep ruling; landed with the default, no lever.

## For the USER (information, not a question)
* The trigger is "an opponent creature our Wave can target": an opposing hexproof/shroud-only board does not force a
  sweep (the sweep could not remove it); that window stays searched.
