# duel-cand11-fix handoff (agent #3 for parent session 9343bb0f; 2026-12-11 ~02:00 UTC; stopped at ~220K to avoid
# idling through a ~3.5 h A/B)

Branch wip/duel-cand11-fix (worktree .claude/worktrees/duel-cand11-fix), PUSHED at c687660d5. Agent #3 scratch:
build/scratch/duel/c11fix3/ (agent #2's: build/scratch/duel/c11fix/).

## Commits
* f6023416a, 74cabbdb2 (agent #2: levers, HEX search model, projection-name fix); handoffs 47da3b77c eb07ff145 c19620edf.
* c93c580ec: DELETED MTG_DUEL_TAX_PREPAY and MTG_DUEL_LOOP_MACRO. MTG_DUEL_HEX_SEARCH (default OFF) reads only a
  Hexcatcher on the REAL board (forecast-developed ones counted in GameState::duel_fc_hex by duel::DevelopTo;
  DuelOtherSideShowsHexcatcher needs more than that). DuelIsHexcatcher helper; unit test in test_duel_wp10d.cpp.
* c687660d5: TEMPORARY A/B lever MTG_DUEL_MACRO_SEARCH_ONLY (default OFF = cand11 play), TurnSolver.cpp CollectActions
  Parallax Wave block: the WP10e own-turn loop macro is not offered when g_rollout_nest > 0 (the rollout = leaf
  estimator) or g_greedy_solve_nest > 0 (greedy picker). Every root-tree node still offers it.
* Units (c93c580ec + lever source): 4640/4640 pass (c11fix3/units.log). Windows CI on c687660d5: run 48694176585
  (in progress at 01:56 UTC; the two previous runs on this branch were green).

## WP10e root cause (CONFIRMED by trace, merfolkturns e014_g11, EE's real T2; FD/FSW traces in c11fix3/tr/)
* EE's T2 search completes depth 1 only (budget-bound): every plan is ranked by its ROLLOUT tail.
* Tutor breakpoint children at T2: macro ON (tr/F0): Plains+Wild Growth+Idyllic Tutor->Opal tail 9; Tutor only->Opal 8
  -> chooses Tutor WITHOUT the ramp (102,486 units). Macro OFF (tr/FM): Tutor+WG->Opal 7 (chosen), Tutor only 16
  (no win) (52,578 units). Same plan, tail 9 vs 7.
* Macro out of the greedy picker only (tr/FL): tails unchanged (9/8, 102,486) -> the greedy never takes it.
* Macro out of the rollout + greedy (tr/FL2, bin2): tails == macro-off EXACTLY (7 chosen, 52,578 units).
* So the defect is the leaf estimator: the rollout's per-turn shallow searches take the loop macro, which (likely
  mechanism, not separately traced) blinks the Wave and its Grove -- new objects, summoning-sick under Opalescence --
  so the rollout's attack is lost, while the opponent-end-step sweep (USER ruling 7) does the same exile for free.
  The rollout then under-rates the ramp line by two turns.
* Rules check: it is a restriction of the playout policy beyond the horizon (allowed); the macro stays searched at every
  root-tree node, so nothing is unfindable at any budget; pass still offered.
* e122_g11 (cand11 loss): diverges at T4 -- base casts Sterling Grove -> Sprawl, no Opal, dies at B5 to 14; macro-off
  casts Opal T4 (animated blockers) and wins R7. WM2 partial already flips it.

## RUNNING: chain6 (c11fix3/chain6.sh, PID in c11fix3/chain6.pid), ONE BOX.lock hold since 01:06 UTC, ETA ~05:30 UTC
* ab/ID4: bin/mtg, no env, 6 ID keys -> must equal cand11 digests (Task 1 identity).
* ab/HX3: bin/mtg, MTG_DUEL_HEX_SEARCH=1, 150 Merfolk (4 threads).
* ab/WM2: bin2/mtg, MTG_DUEL_MACRO_SEARCH_ONLY=1, 850 duels: MT/Merfolk/Mill/Stompy full + 75 each of
  dragons/snow/landfall/hydras (19 threads).
* Markers ab/ID4/DONE, ab/HX3/DONE, ab/WM2/DONE, ab/ALL6.DONE. Tables: `python3 build/scratch/duel/c11fix3/pair3.py ID4
  HX3 WM2` (pairs vs cand11/ab/batch.err, lists flips, prints ID4 IDENTICAL/DIFF per key and the gauntlet EE win% with
  the arm substituted).
* Partial WM2 at 102 MT duels: +0.029 (se 0.017), 3 ->EE (e014_g11, e017_g12, e122_g11), 0 ->opp, 92 identical.
* Killed (own, superseded): ID3/HX2/WM on bin (WM there was the greedy-only gate = a no-op).

## Remaining, in order
1. When ab/ALL6.DONE: run pair3.py. ID4 must be 6/6 IDENTICAL.
2. WM2: if net >= 0 per deck (every deck, "0 is neutral"): make the gate UNCONDITIONAL (delete the
   MTG_DUEL_MACRO_SEARCH_ONLY lever; keep the comment's evidence), ./build.sh (lane, 2 slots: only TurnSolver.cpp
   rebuilds), units, commit. If a deck is net < 0: root-cause its flips (per the adoption bar) before adopting.
3. HX3: report per-deck vs cand11 and vs agent #2's HEX v1 (+0.007, 11/10). Default stays OFF unless it is net >= 0 and
   sound; the default of a lossy lever is the USER's.
4. Push wip/duel-cand11-fix; background `gh run watch <id> --interval 60 --exit-status`; report Windows.
5. Per-deck EE win% vs the anchor (EE goal >50% overall, ~60% vs creature decks): cand11 gauntlet EE = 46.6%.

## Always-sweep (Task 4, investigation only; default NOT changed)
* giants e033_g12 (cand11 loss, AS win): EE held at B5 begin-combat and at B6's end step. At B6 end both options tied
  on the race keys (tier 2, clock -2: both "win in 2"), so the BOARD tiebreak (P+T diff, 21 vs 15) chose hold although
  the sweep line ended with Giants at 12 life vs 20. Giants then killed EE with a Surtland Flinger fling (8 noncombat)
  that the forecast's S0 attack model does not see. Proposal: when race keys tie, rank opponent life (progress)
  before board, or model the fling; needs a measured A/B.
* creature_giving e095_g05n: at EE's own end step the sweep branch's forecast had EE dead (life -30, a Massacre Wurm in
  that branch's determinisation) while the hold branch won; in the real game hold died to the Wurm. Single-
  determinisation variance between the two branches (K=1); proposal: score sweep vs hold on the SAME determinisation
  set / K>1 in that window.
* merfolk e115_g04: not examined.

## USER rulings carried (verbatim from the briefs)
* TP "is NOT rules-correct (it charges {1} extra; MTG has no prepaying of 'counter unless you pay' taxes) and must
  never ship." Real fix: "the own-turn search must see the opponent's public/likely counter (Hexcatcher / Sink-style
  'unless you pay') and keep {1} up."
* Always-sweep "is a USER decision (do not settle it)". Do NOT change its default.
* "removing the macro is not an option; it was a diagnostic". "Delete, don't lever."

## Earlier results (agent #2)
* Bisect of 37 cand10-win -> cand11-loss flips: WP10d 17, WP10e 13, WP9b 4, WP10b 2, WP9 1.
* AS: +3 ->EE / 0 ->opp over 172 affected duels. MO (macro off everywhere, 30 MT): +6/30, 0 ->opp.
* HEX v1 (forecast Hexcatchers included): Merfolk +0.007 (se 0.031), 11/10. TPF (deleted): -0.060 (se 0.030).
