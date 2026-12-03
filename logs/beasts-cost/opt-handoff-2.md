# Beasts keep-gen CPU cuts: HANDOFF 2 (2026-12-03, from the second optimization agent)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/beasts-cost`, branch `wip/beasts-cost`. Previous handoff:
`logs/beasts-cost/opt-handoff.md`. Summary doc: `docs/design/beasts-keepgen-cpu-cuts-2026-12-02.md` (updated in the
working tree / commit below: final numbers, deleted colour check, second-pass candidate table).

## USER rulings (verbatim, 2026-12-02)
* "So, let's cancel the mulligan profile and finish all of the optimization and fix work first. Then we can decide what to do." / "And yes, we should optimize beasts if we can."
* "No, I don't agree with that on Beasts. We should look at all optimization options and plan to ship all of the ones that are good. Only if there is very negative impact from a change or changes toward completion do we consider leaving it until after. But we should also count what we can retain across versions in the comparisons. So if we have say 1 complete set of rollouts, we can keep that and have the newer engine generate the rest. I believe this functionality already exists."
* Earlier brief: never propose an R cut; other gen settings only with proof of minimal impact; cap "a loose ~3 days (72 h)".

## Done
* Validation chain at a1faeb6a3 (code = aa3ce538e): Release build, smoke 267/267 PASS, verify smoke 267/267 PASS
  (`build/scratch/beasts-cost/heavy2/`). BUT the verify smoke reported soundness mismatches, all on ONE Beasts game
  (T4: Forest(T), Contested Cliffs(T), Stomping Ground untapped, 2x Utopia Sprawl + 2x Wild Growth on board, 1 floating;
  subsets {Garruk's Harbinger {G}{G}} and {Utopia Sprawl, Harbinger}): `[spwf-supply]` 3,686 and `[ef-total]` 34.
* Bench f8 (= aa3ce538e): 788.8G -> 720.9G instr (-8.6%), play/bench digests + every rollout identical. With
  `MTG_SPWF_SUPPLY_COLOUR=0`: 719.2G (colour check costs +0.24%, adds only ~28K proofs of 8.19M).
* SPWF colour check (`SpwfProvablyColourShort`, `MTG_SPWF_SUPPLY_COLOUR`) DELETED in the working tree (unsound AND a net
  cost). Beasts-only verify batch on that build (`build/scratch/beasts-cost/vsm/f10.err`, 2 threads): ef-total
  615,285 eligible / 68,710 refused / 0 mismatch; spwf 8.77M / 6.82M proved short / 0 mismatch.
* The ef-total mismatches vanish with the colour check gone because SPWF then rescues those subsets before the exec-feas
  rescue runs; ef-total's own COLOUR test (same unit model: pool + float + member Aura bonus as wild) is presumably the
  same latent gap -- DIAGNOSIS IN PROGRESS (see Running).
* ef-total MISMATCH print enriched (pool / float colours, costs, enchant targets, battlefield with attachments) --
  diagnostic only, in the working tree.

## Running
* `build/scratch/beasts-cost/vsm/run.sh build/scratch/beasts-cost/bin/mtg-dbgcol dbgcol` (lane, 2 threads): a binary
  with the colour check TEMPORARILY restored + the enriched print, so the ef-total mismatch board prints in full.
  Output `build/scratch/beasts-cost/vsm/dbgcol.err` (grep "ef-total\] MISMATCH t"). The source was restored to the
  f10 state (deletion + enriched print) right after that build; `git diff` should show TurnSolver.cpp +29/-...

## Remaining, in order
1. Read the dbgcol ef-total MISMATCH line; find why ef-total's colour test calls a payable subset short; fix the
   model (or delete ef-total's colour half if no sound fix; its total half is the main cut). Verify-batch Beasts
   (`vsm/run.sh`) must show 0 for both gates.
2. Full smoke + verify smoke under `flock build/heavy.lock` (heavy2/chain.sh pattern): 267/267 and 0 mismatches.
3. Bench (`ibench.sh`, 600) -> doc table; fill VERIFY_SMOKE_RESULT in the doc; commit; push wip/beasts-cost.
4. Report. Projected FAST: ~42.4 h without the probe carry, ~37.1 h with it (median; p90 ~52 / ~46 h), using
   x0.912 (719.2/788.8) -- recompute if the ef-total fix changes the bench.

## Second-pass findings (no further cut built): see the doc's "Second pass" table. No candidate is both sound and
>= ~2%; the large play-changing ones (skip refine in walks ~3%) break walk/executor agreement.
