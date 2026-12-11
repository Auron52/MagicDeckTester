# duel-cand11-fix handoff (agent #3 for parent session 9343bb0f; 2026-12-10 ~21:50 UTC)

Branch wip/duel-cand11-fix (worktree .claude/worktrees/duel-cand11-fix). Agent #3 scratch: build/scratch/duel/c11fix3/
(agent #2's: build/scratch/duel/c11fix/). Pairing tables: build/scratch/duel/c11fix/pair_arms.py (agent #2's).

## Commits
* f6023416a, 74cabbdb2 (agent #2: levers, HEX search model, projection-name fix); handoffs 47da3b77c eb07ff145 c19620edf.
* c93c580ec (agent #3): DELETED MTG_DUEL_TAX_PREPAY and MTG_DUEL_LOOP_MACRO; MTG_DUEL_HEX_SEARCH (default OFF) now reads
  only a Hexcatcher on the REAL board (forecast-developed ones counted in GameState::duel_fc_hex by duel::DevelopTo;
  DuelOtherSideShowsHexcatcher needs more than that). New DuelIsHexcatcher; unit test in test_duel_wp10d.cpp.
  Syntax-checked (DuelChannel, OpponentResponses, ManaPayment, TurnSolver all rc=0).
* UNCOMMITTED in the worktree: TurnSolver.cpp CollectActions Parallax Wave block, TEMPORARY A/B lever
  MTG_DUEL_MACRO_SEARCH_ONLY (default OFF): the WP10e own-turn macro is not offered inside the ROLLOUT (g_rollout_nest > 0)
  or to the greedy picker (g_greedy_solve_nest > 0); every root-tree node still offers it. If the A/B is net >= 0 per
  deck: make it unconditional (delete the lever), rebuild, units, commit.
* Units on c93c580ec+lever: 4640/4640 pass (c11fix3/units.log).

## WP10e root cause (trace merfolkturns e014_g11; build/scratch/duel/c11fix3/tr/{F0,FM}/batch.err, MTG_FD_TRACE +
## MTG_FSW_TRACE MTG_FSW_TURN=2, agent #2's binary c11fix/hex/bin/mtg with/without MTG_DUEL_LOOP_MACRO=0)
* EE's real T2 search completes depth 1 only (budget-bound), so every plan is decided by its PLAYOUT tail.
* Tails at T2 (tutor breakpoint children): macro ON: Tutor+Wild Growth->Opal 9, Tutor only->Opal 8 (chosen; no ramp).
  Macro OFF: Tutor+WG->Opal 7 (chosen), Tutor only->Opal 16 (no win). Same plan, playout tail 9 vs 7: the only
  difference is the macro in the playout's (greedy) action menu; it is never offered at T2 itself (no Wave/Opal on board).
  Units: 102,486 vs 52,578 for the same depth.
* e122_g11 diverges at T4: base casts Sterling Grove -> Sprawl (no Opal), dies at B5 to 14 damage; MO casts Opal T4
  (animated blockers), wins R7.

## Root cause CONFIRMED (01:05 UTC 12-11)
* Greedy-only gate (bin/, tr/FL): T2 tails unchanged (9/8, used 102,486) -> the greedy never takes the macro.
* Rollout + greedy gate (bin2/, tr/FL2): T2 tails == macro-off exactly (Tutor+WG 7 chosen, used 52,578).
  So the macro taken by the rollout's per-turn searches (the leaf estimator) is what distorts the tails.

## Running (chain6: c11fix3/chain6.sh, PID chain6.pid; ONE BOX.lock hold from 01:06 UTC)
ab/ID4 (bin, no env, 6 keys, must == cand11), ab/HX3 (bin, HEX=1, 150 Merfolk), ab/WM2 (bin2, MACRO_SEARCH_ONLY=1, 850:
MT/Merfolk/Mill/Stompy full + 75 each dragons/snow/landfall/hydras). Markers ab/<arm>/DONE, ab/ALL6.DONE.
Tables: python3 c11fix3/pair3.py ID4 HX3 WM2 (pairs vs cand11/ab/batch.err). ID3/HX2/WM (killed) are superseded.

## Remaining, in order
1. When bin/ exists: lane trace e014_g11 with MTG_DUEL_MACRO_SEARCH_ONLY=1 + FD/FSW trace (T2 tails should equal FM's).
2. Read ID3 (identity), HX2, WM; per-deck tables + flips.
3. If WM net >= 0 per deck: lever -> unconditional, rebuild, units, commit. HEX: keep default OFF unless sound + >= 0.
4. Always-sweep 3 losses (giants e033, creature_giving e095, merfolk e115): only if time allows.
5. Push wip/duel-cand11-fix; `gh run watch <id> --interval 60 --exit-status` in the background.

## USER rulings carried (verbatim from the briefs)
* TP "is NOT rules-correct (it charges {1} extra; MTG has no prepaying of 'counter unless you pay' taxes) and must
  never ship." Real fix: "the own-turn search must see the opponent's public/likely counter (Hexcatcher / Sink-style
  'unless you pay') and keep {1} up."
* Always-sweep "is a USER decision (do not settle it)". Do NOT change its default.
* "removing the macro is not an option; it was a diagnostic". "Delete, don't lever."

## Earlier results (agent #2)
* Identity f6023416a/74cabbdb2 == cand11 6/6. Bisect of 37 flips: WP10d 17, WP10e 13, WP9b 4, WP10b 2, WP9 1.
* AS (always-sweep): +3 ->EE / 0 ->opp over 172 affected duels. MO (macro off, 30 MT): +6/30, 0 ->opp.
* HEX v1 (forecast Hexcatchers included): Merfolk +0.007 (se 0.031), 11/10. TPF (deleted lever): -0.060.
