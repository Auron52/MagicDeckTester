# duel-cand11-fix handoff (agent #4 for parent session 9343bb0f; 2026-12-11 ~06:05 UTC)

Branch wip/duel-cand11-fix (worktree .claude/worktrees/duel-cand11-fix), REBASED onto origin/feature/control-mode
7c4c598f3 (NC landed). Pre-rebase tip 1f6511d98 = backup/2026-12-11/duel-cand11-fix-pre-nc (pushed; holds agents
#1-#3's history and the old handoff). Rebased tip pushed as wip/duel-cand11-fix-nc (b15500157; CI 48724794304, watch
log build/scratch/duel/c11fix4/ci_48724794304.log). wip/duel-cand11-fix itself is NOT force-pushed (still c687660d5).
Scratch: build/scratch/duel/c11fix4/ (step 4), build/scratch/duel/c11fix3/rc2, rc3 (flip traces).

## Commits on the rebased branch
* 40294e6dc: WM2 UNCONDITIONAL -- the WP10e own-turn loop macro is never offered when g_rollout_nest > 0 or
  g_greedy_solve_nest > 0 (leaf estimator); lever MTG_DUEL_MACRO_SEARCH_ONLY deleted. Every searched node still offers
  the macro, the single activations and pass. LANDING CANDIDATE (wip/duel-cand11-fix-land = up to this commit +
  handoff docs, NOT the lever below).
* b15500157: TEMPORARY lever MTG_DUEL_ROLLOUT_PRECOMBAT_SWEEP (default OFF): TurnSolver SimulateEndAndStartNextTurn's
  opponent_turn also runs PerformWaveOpalSweep BEFORE duelhook::t_opp_combat (duel lookahead only). Not for landing
  unless measured and the USER agrees (always-sweep area).

## Results
* ID4: 6/6 digest-IDENTICAL to cand11.
* WM2 vs cand11 (850): +0.009 (se 0.005), 14 ->EE / 6 ->opp. dragons 0 | hydras +1 (1/0) | landfall -1 (1/2) |
  merfolk +1 (4/3) | merfolkturns +5 (5/0) | mill 0 | snow -1 (0/1) | stompy +3 (3/0). Gauntlet EE 46.6 -> 46.9.
* WM2 ->opp flips root-caused by EE action logs (rc2/{A,B}/trace/*_A.txt, digests reproduce cand11 / WM2 exactly):
  landfall e016_g15 T4: cand11 Grove fetches Opalescence (cast T5); WM2 casts Wave first, Grove fetches Enchanted
  Evening, no Opalescence. e124_g01 T3: cand11 casts Wave T3 and Opalescence T5; WM2 never assembles Opalescence.
  snow e144_g05 T3: cand11 Grove fetches Opalescence; WM2 skips it, T4 Idyllic Tutor fetches Enchanted Evening.
  Common mechanism (hypothesis, not trace-confirmed): without the own-turn macro, the lookahead's only Wave+Opal sweep
  is the opponent's END STEP (USER ruling 7; TurnSolver opponent_turn runs it after t_opp_combat), so vs creature decks
  the lock is charged one opponent attack the real duel need not take (it offers the sweep at begin-combat and
  after-cast windows). The rc3 FSW trace did not isolate EE's real T4 search (FSW lines are the forecast's).
* HX3 (MTG_DUEL_HEX_SEARCH=1) vs cand11, 150 Merfolk: -0.020 (se 0.029), 8/11. HEX v1: +0.007, 11/10. Default OFF.
* Rebased build 40294e6dc (c11fix4/bin): units 4650/4650; goldfish/control identity 23/23 vs nc/landid (binland).
* ab4 (bin5) == binland on 8 overlap keys (digest-identical), so the binland arm reuses ab4 for 300 keys.

## Running
* c11fix4/chain.sh (PID chain.pid), BOX.lock since 04:44 UTC: A/B abF (fix 40294e6dc, NC, 850 duels, 15 threads) +
  abL (binland, NC, 550 keys, 10 threads). ~2 duels/min -> ETA ~12:00 UTC. Markers abF/DONE abL/DONE ALL.DONE.
  Interim/final table: `python3 build/scratch/duel/c11fix4/pair4.py abF` (reads batch.err.iter* while running).
* c11fix4/buildG.sh: lane build of b15500157 -> c11fix4/binG (marker buildG.DONE).
* c11fix4/chainG.sh (PID chainG.pid): after buildG, queues on BOX.lock: NG arm (binG, lever ON, same 850, full cores).
  Markers abG/DONE, G.ALL.DONE. Table: `pair4.py abF abG`.

## Remaining
1. ALL.DONE: pair4.py abF. If per-deck net >= 0: push wip/duel-cand11-fix-land = 40294e6dc + docs (rebased on current
   origin/feature/control-mode, no merges; drop b15500157 via `git rebase --onto 40294e6dc b15500157`-style replay of
   only doc commits, or branch from 40294e6dc). CI watch. Report per-deck EE win % (goal >50% overall, ~60% vs creature
   decks; ab4 EE 41.2% overall).
2. G.ALL.DONE: pair4.py abF abG; if NG recovers landfall/snow without losing merfolkturns, report to USER as a
   proposed rollout-model fix (it touches always-sweep / ruling-7 timing -> USER question, default stays OFF).
3. Always-sweep (USER decision; default OFF): proposals (a) race-key tie -> opponent life before board (giants
   e033_g12); (b) sweep vs hold on common draws with K > 1. Note: SearchResponse ALREADY scores every option on the same
   K seeds (FovDetSeed(seed, d), common random numbers); the e095_g05n divergence was K=1 plus branch-dependent hidden
   order pre-NC. NC's sampled-copy shuffle (RekeySalts / NcBlind keyed on FovDetSeed) may already remove it:
   re-examine e095_g05n on the NC binary before implementing anything.

## USER rulings carried (verbatim from the briefs)
* TP "is NOT rules-correct ... and must never ship."
* Always-sweep "is a USER decision (do not settle it)". Do NOT change its default.
* "removing the macro is not an option; it was a diagnostic". "Delete, don't lever."
