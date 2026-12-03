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

## Done since (commit bcda32d8c, pushed on wip/beasts-cost)
* ef-total's COLOUR half deleted too (the enriched print: board pool `{C} + 1 any`, {C} floating, member Sprawl bonus
  as wild -> 2 green units vs `combined` {G}{G}{G}; the walk pays). Total bound kept. Beasts smoke-job verify batch on
  this build (`build/scratch/beasts-cost/vsm/f11.err`): ef-total 615,285 eligible / 43,186 refused / 0 mismatch; spwf
  8.77M / 6.82M proved short / 0 mismatch.
* Bench f11 (`runs/f11_s600`): 788.8G -> 722.4G instructions (-8.4%), CPU ms/rollout 461 -> 411, both digests and every
  rollout's win turn + units identical. Projection x0.916: ~42.6 h FAST without the probe carry, ~37.3 h with it.

## Running
* NOTHING. heavy3 (`build/scratch/beasts-cost/heavy3/chain.sh`: build -> smoke -> verify smoke) was queued on
  `build/heavy.lock` behind another agent and was STOPPED at handoff (it was a child of this session); never ran.

## Remaining, in order
1. Relaunch heavy3, harness-tracked: `flock /workspaces/MagicDeckTester/build/heavy.lock bash
   /workspaces/MagicDeckTester/build/scratch/beasts-cost/heavy3/chain.sh` (run_in_background; status in heavy3/status).
   Need smoke 267/267 PASS and verify smoke 267/267 with heavy3/verify_mismatches.txt holding only the benign
   "...MISMATCH=0" summary lines of other diagnostics (pb-xbase, pb-lazy-cands, pb-fold-x, pb-exact-width).
2. Fill `VERIFY_SMOKE_RESULT` in the doc with that result; commit; push wip/beasts-cost.
3. OWED (not a cut): a single-game `MTG_DBG_SEQ` repro of the walk on the mismatch board -- on the visible board
   {Utopia Sprawl -> Stomping Ground, Harbinger {G}{G}} looks unpayable (Sprawl's {G} can only come off Stomping Ground,
   whose Sprawl bonus then never arrives), so the walk's "payable" may itself be lenient (an engine payer question).
   The game is in the Beasts smoke jobs (`vsm/manifest.json`; d3/d5/2hg, T4); `mtg-dbgcol` in bin/ reproduces the
   print if the SPWF colour check is wanted to route the subset there.

## Second-pass findings (no further cut built): see the doc's "Second pass" table. No candidate is both sound and
>= ~2%; the large play-changing ones (skip refine in walks ~3%) break walk/executor agreement.
