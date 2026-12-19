# Duel K16 stall: one payment that never finished (performance item)

Status: FIXED (2026-12-18): `7bd6b9eaf` validated and landed on `feature/control-mode`. The K16 run was stopped as a
proven infinite loop (USER: a known infinite loop is stopped without asking) and K16 was reported on 419 pairs. The USER asked for this game to
be tracked: *"I would like to keep an eye on it as an extremely slow game is something we want to address in future
performance work."*

## The game

* Job `E315H__prevent_damage__01` of the K8-vs-K16 extension (`build/scratch/duel/k16_extension/manifest.json`):
  Enchanted Evening (side A, seed 8200015, game_index 14, `a_nc_k` 16) vs Prevent Damage (side B, seed 8100002,
  game_index 1, `b_nc_k` 8), 100 ms turn budgets, 20 ms search budget, max 15 turns.
* Binary `build/scratch/duel/k16_independent/mtg.run` (sha256 `77c10bf0...`), cards
  `build/scratch/duel/tpland2/cards_wt.json`. It also stalls on the landed tip `68e259575` (agent repro, 2+ h at round 2).
* Its K8 twin `E315B__prevent_damage__01` (same seeds) finished in 87 min (A won round 6, A CPU 3879 s). That twin is
  itself one of the slowest duel games and is worth its own look.
* The K16 run (PID 2768539) has sat on this game since ~2026-12-17 08:00 UTC, logging nothing after round 2, side A's
  develop step.

## Where the time went

perf of the stuck thread (`build/scratch/duel/k16_stuck/perf*.data`): ~98% under `TurnSolver::SolveWithLookahead ->
ApplyPlanDirect -> TapForCostDirect -> TapForCostShared... -> dmgev::PainAwarePay -> TapForCostSharedOnceImpl`, about
half also under `SimulateToEnd` (a horizon playout).

## Root cause (agent, commit message of `7bd6b9eaf`)

A horizon playout paid {2}{W} under the pain-aware policy (`dmgev::PainAwarePay`, harmful mode, non-exact floor). Its
descending retry set cap = 1 (best 2), and the per-cast backtracker's payable-mana cache answered with a stored solve
that tapped Temple Garden + Utopia Sprawl + Wild Growth for 2 damage, over the cap. So `best` never fell and the
identical retry repeated forever. A budget does not bound it: the loop never reaches a budget check.

`PaymentCapKey` folded the damage ROOM into the cache key but not what a land tap costs (`t_pay_cap.barb_total`, the
opponent's Manabarbs count, which the cache's source scan cannot see). A solve stored on a one-Manabarbs NC sample was
replayed on a two-Manabarbs sample. K16's extra opponent samples produced that pair; K8's did not.

Fix: `barb_total` joins `PaymentCapKey`, and the descending loop stops when an attempt does not lower the damage (it
keeps `best_post`, a valid payment at `best`), counted as `[pd-pay-stats] desc_no_progress`. A unit test fails on the old
code and passes on the new.

## Validation (passed 2026-12-18)

`logs/duel/k16-stall-fix/chain.sh` -> `gate.sh`, markers in `build/scratch/duel/k16_stall_fix/`: clean rebuild at
`7bd6b9eaf`, units, the fixed-build single-game repro (`build/scratch/duel/k16_stuck/repro/fix`; an earlier run on the
agent's build passed round 2 and was in round 4 when the session ended), 23-game identity, smoke + `check_gt_logs`
(Prevent Damage goldfish has its own Manabarbs, so smoke may move), and a paired 60-game K8 EE-vs-Prevent Damage A/B
against the landed tip (Manabarbs is only in Prevent Damage).

Results: clean rebuild + units 4790/4790; identity 23/23 exact; smoke 255/255, 0 configs changed (Prevent Damage
goldfish unmoved); `check_gt_logs` consistent; A/B 60/60 games byte-identical (EE 36/36, CPU 0.99x). So K8 duels never
hit the stale entry; only K16's extra samples did. The fixed-build repro of the stalled game passed round 2 (where the
old code hangs) but did NOT finish: see the memory blowup below.

## Second defect in the same game: a memory blowup (FIXED, landed 2026-12-19)

The fixed-build repro (`build/scratch/duel/k16_stuck/repro/fix/batch.err`) ran rounds 1-5 at 0.2-1.0 GB RSS for ~40 min,
then in round 5 (side A's turn search) went 0.7 GB -> 10 GB in under 10 minutes and its own `MTG_RSS_CAP_GB=10` guard
aborted it. The engine's tracked pools stayed small (plan cache 78 MB, fsl/t2 empty), so the growth is in an untracked
structure. Reached only via K16's extra opponent samples (the K8 A/B was identical). A root-cause agent is on it;
findings go to `logs/duel/k16-stuck/mem-findings.md`, any fix to `wip/duel-k16-mem`.


**Root cause** (`logs/duel/k16-stuck/mem-findings.md`): one plan list built in a single step of the tail rollout
(beyond the horizon). On round 5's board it reached 3.4M plans / >10 GB; the budget is checked only between nodes. The
fan was Force of Vigor's target sets (~465 per Force under Enchanted Evening, side A held two), plus a duplicate
held-fetch crack-first pass (61% of plans).

**Fixes (landed together with the GT rebaseline):**
* `88d65f5a3` deletes the held-fetch crack-first pass: the crack-first roots already emit every line it added (identity
  fold; root option counts unchanged in every A/B divergence).
* `dcc2f7581` gates the target-set fan (`dv_space`) off in the tail rollout, so past the horizon Force of Vigor /
  Calming Verse cast unpinned, as the code's own design comment intended (a permitted beyond-horizon playout policy).
* `60bb703b9` rebaselines regression GT: candidate and control (`8d329e15f`) produced byte-identical regression output
  on all 413 `.wins` files, so the 39 changed configs were stale GT from earlier smoke-only landings (0 slower, 0 faster).

**Validation:** build, unit, identity, smoke (0 changed), regression (as above), `check_gt_logs` (1483 consistent).
60-game paired EE-vs-Prevent Damage duel A/B (`build/scratch/duel/dvfix/ab/result.txt`): EE wins 35 vs 36, delta
-1.67pp, paired 95% CI [-7.36, +4.02]pp, flips 1 to EE / 2 to the opponent, duel CPU 0.90x.

**The 8 changed games** (`logs/duel/dvspace-ab-flips/findings.md`): each first diverges at EE's own main-1 land/fetch/aura
decision in the K=8 root aggregate. Both commits make sampled searches cheaper, so a sample finishes one more depth pass
in the same budget (same root option count). Attribution: dv_space 5, dedup 2, both 1. Verdicts: the 2 flips to the
opponent are chaos (at 4x budget both binaries choose the candidate's line or neither keeps control's); the 3 real
misplays (control twice, candidate once) are all the known open land-drop tie defect (`duel-nc.md` 6.4: the aggregate
can prefer "do nothing" over a free land drop), which neither commit touches. `--depth 8 --budget-ms 0` was impractical
(round 1 unfinished after ~22 CPU-min), so the recovery check used 4x budget.

## Still open for future performance work

* Any other retry loop in payment that can repeat without progress and without a budget check. This one was found only
  because it never ended; a loop that ends after many identical attempts would just look slow.
* The land-drop tie in the K=8 root aggregate (`duel-nc.md` 6.4), seen in 3 of the 8 changed A/B games.
* The K8 twin's 87 min: profile it once the fix lands, to see whether the same payment path dominates.
