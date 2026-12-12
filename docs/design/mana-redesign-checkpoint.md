# Mana redesign checkpoint — 2026-12-12

Worktree .claude/worktrees/mana-proto-a, branchwip/mana-proto-a-20261210.
Goal ACTIVE. No adoption, defaults, GT or mana-clean ledger changes.
Scratch /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8.

## Current validated source

- Pushed through5106e083f (payment-context and FIT-horizon corrections).
  Localda33d93e6 adds game-owned aspiration reset, its native red/green test
  and print-only inwin state provenance. This commit adds the separate
  current-round crossing-land correction. Publish both only as a green batch.
- i102 build766 own0; sourceSHA
  d8734d9d67a2d692214b056d6ebd8eb59666de1ee4329fe7766a6e8bd2874b83.
  FrozenengineSHA9910d2a079ae0c654db94ae373a80585054efb2884c2c5dfbdf60d0592a9e861;
  testSHA96b184645ae2ffaf1d149d38687d4a303809d42fd3ef3e41b4ce6ebfc27ea1ab.
  i102-source.json retains exact source/build receipts. No C++ build live.
- Full769 freshly built:4,854cases/3,858,173assertions/0skips,own0.
  All680normal768win/digest/work/finalFP exacti99/746,0FD/board/enabler mismatch.
  Local766–772 checks terminal, own exits retained.

## What the fixes demonstrate

- Captured-prefix731 retains the same SAFE payment context as complete apply,
  including exhausted hooks. RealEDF239T7→T4/exactoriginaldigest bothformats.
- FIT743 reports actual returned-line depth, including partial/climbed passes.
  It removes false verified estimates; raw failures741/744 and final747green
  retained. EDF992finiteT7 versusoldT6 is not a proven execution divergence;
  actual8b0749original/A allT5 in standard/2HG.
- Same-seed games on one worker inherited prior aspiration. Native761red:
  T6/T7,26646/28690units. Reset762 and observer isolation make bothT6/26646.
  Four native764old→A/A→A controls match. No within-game aspiration disable.
- Maze884 original/A8b0 missed usefulT6, bothT7/205199. Native756red reproduces.
  CrossingLandUncoveredPending folded CURRENT-round puts because next leaf
  was constant. Those puts can enable the off-main win before that leaf.
  Restore existing choices and remove census exemption;767bothT6/8875, exact
  originalnormaldigest.772aspiration-onlyi101stillT7/205199: independent fixes.
- Verifier755/759 finds5MATERIAL false inwin no-win answers, same printed
  input zones.767now0MATERIAL but0inwinhits to recheck (earlierwinpreempts
  subtree), not a general cache-cleanclaim. Crossingsearched-frame/overflow0.
  No blanket key salt, cache disable, horizon disable or strategic exclusion.
- Finite754's apparent A recovery came from worker history, not source or an
  explicit default-equivalent first-exit override.758isolates this.760's _xab
  value_profile attempt did not change actual P16deckkey and disabled nothing.
  Every attempt retained in reports126–128 and archives below.

## Historical population / scope

- whole651:177,000games/87groups, frozeni91PGO. Fixed-Hollow main69:8better/
  58ties/3worse (Gods,Maze,Cyclone),43earlier/6later,0lost. BalancedCPU+10.5%.
  71,000old outcomes/digests exact,26work-only changes. These are historical
  source-specific results, not metrics for the corrected lifecycle/source.
- Grove actualC corrected; audit playable-exile normalization and explicit
  menu/gate caps corrected; Goblins remains capped. No legal-report waivers.
- Exact scoped utility reviews retain Cloud/Trace, Elves, Mirrorwing, Goblins,
  Merfolk, Beasts and Niv evidence. Body-only is a candidate for evaluation,
  never automatically resolved by the card name or expected verdict.
- PGO703/i96 compilerparity7121,360games exact. No currenti102PGO yet.
- Archives maze754-75567members, aspiration756-76488members,
  crossing766-772374members verified, alongside earlier complete651/etc.
  Detailed report through128; resource coverage map refreshed.

## Running / Windows

- Reference safety scan770 LIVE: unified32256 owned ONLY by functions5939;
  refs770.log. It writes no references. Collect actual ownexit before closing.
- Windowsf8f9run48959842882 SUCCESS, ownwatch0/view0, archived754-755.
  d821queuedrun cancelled normally after newerpush. Latest5106run48967822539
  watcherunified74643 owned ONLY by functions5871, ci753.json/log.
- After publishing this batch, find/watch its new run by HEAD SHA with
  gh run watch --interval60 --exit-status. Do not restart/cancel activeCI.

## Next

1. Audit adjacent current-round fold consumers before freezing next long
   measurement: docs/design/constant-leaf-boundary-fold-review.md. Their
   usefulness is unmeasured; no broad verdict follows from the Maze witness.
2. Build canonicalPGO on validated clean source, record explicit source stamp
   and freeze it. Verify compiler parity on680controls plus native Maze/EDF
   lifecycle/deep cases; no C++ edits while that build lives.
3. Run a new matched quality/CPU population on corrected source using existing
   pooled harnesses. Same-seed lifecycle bug invalidates thread-invariance
   assumptions for historical source; do not assign its+10.5% to new source.
   Preserve every later/lost/FD result and actuald8/b0recoveries.
4. Continue measured model gaps/usefulness review. New strategic branches need
   useful-line evidence; notable costs need original8b0misses and optimization.
   No adoption, default, GT or ledger change. Goal incomplete.
