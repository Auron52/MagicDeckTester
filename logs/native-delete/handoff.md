# native-delete handoff (2026-12-27)

Worktree: `/workspaces/MagicDeckTester/.claude/worktrees/native-delete`, branch `wip/native-delete-20261227`
(from origin/phase-1-2-deck-analyzer @ 2c4e0f781, which contains edc05f5e1).
Baseline worktree (detached at 2c4e0f781, for the OLD binary): `/workspaces/MagicDeckTester/.claude/worktrees/native-delete-base`.
Its Release mtg is built and copied to `build/scratch/native-delete/bin/mtg.base` -- NOTE the binary loads
`heuristic_defaults.env` from the base worktree's src path, so keep the base worktree until the old-vs-new runs are
done; then remove it with `scripts/safe_worktree_remove.sh` (run `python3 scripts/check_references_safe.py` first).

## Done (WIP commit: see `git log -1` on the branch; hash also in the parent's report)
src (9 files, ~ -3,600 lines) and test/unit (21 files, ~ -1,800 lines):
* `MTG_LINE_PAYER` switch gone: `linepay::LiveOn`, `t_live_force`, `LiveForce`, `RungsRetired`, `linepay::On()`
  removed; every `LiveOn()` gate made unconditional (LinePayProbe.{h,cpp}, TurnSolver.cpp ApplyPlanDirect restart
  loop off-path deleted, walks `_lp_walk`, demand walk `wf`, atkrel::On, the cast-site `if (linepay::On())`).
  `LiveFrameWhy` no longer returns 1. CtxDigest's `Mix(RungsRetired)` term dropped (memo key only).
* Deleted native rungs (ManaPayment.cpp unless noted): line-keep `LineReducerKeepHold` + `LineKeepPlan`,
  `MakeLineKeepOption` (the payer's last `manaoracle::MinimalPayments` use), `LineKeepCritGate` & host-float helpers,
  LKR float-exit, seq-walk bound, all line-keep stats (`g_lrk/lka/lkr/lk_*`, `LkxBump`, `MTG_LKX_TRACE`,
  `MTG_LINE_REDUCER_KEEP_STATS` printer); line-spare generic-first + `LineSpareSourceMask` (tight/depletion/filter-feed)
  + `spare_take`; ramp-feed route (`RampFeedRouteRepay`, `t_ramp_route`, `RampRouteScope`, the greedy's routed-feed
  block, `RampFeedRoutePrecheck`, `RampFilterStranded`, `RampFeederLive`); servant haste keep payment rung
  (`HasteKeepUnits`, `HasteUnitsAside`); any-colour filter feed route (`AnyFilterFeedRouteHold` + stats); exact line
  float (`ExactLineFloatAfter`); owed-float keep (`KeepOwedFloatPay`, `LineSeqKeepOwed`, `LineSeqPayOn`,
  `LineSeqRestPays(On)`, `LineSeqPayingIndex`, `LineSeqRestMakesMana`); leftover line swap (`SwapLeftoverForLine`);
  unseen keep scarce (`UnseenScarceNamedMask` + its SpellEffects.h SpendFloatingTowardCost block); on-demand keep-colour
  and lump keep-owed; scarce colour hold mask (`ScarceColorHoldMask`, `ScarceHeldOnlyScope`/`t_scarce_held_only` incl.
  AIEngine.cpp + TurnSolver.cpp scopes); TurnSolver.cpp: prepay float pool (float now always declines PP_FLOAT_NZ; the
  dead `float_in` branches simplified), ramp-filter {C} feed relabel + `RampFilterCFeedOn` + the dead
  `fresh-ramp-filter` admit (in EnumeratePlans' flat test -- overlaps the step2 agent's area only by deleting dead lines).
* LinePayProbe probe hook B (`HookB`, `GapAt`, `NoteLrkFire`, `t_lrk_fires`, `Rec::lrk_fired/lrk0`, and now-unused
  `PayerFirst`, `CKey`, `EnumerateGeneric`, `PoolStr`) -- it only measured the line-keep rung. The probe's Stats
  counters `lrk_fires_*`/`b_*` and their report line are LEFT (print zeros) -- optional cleanup.
* EngineFlags.h readers deleted: LeftoverLineSwapOn, UnseenKeepScarceOn, UnseenScarceRitualNetOn,
  LineSpareGenericFirstOn, LineSpareTightOn, LineSpareDepletionOn, LineKeepCritMultiOn, LineKeepCritFilterOn,
  LeftoverSwapWideOn, OnDemandLumpKeepOwedOn, LineKeepSeqWalkOn, LineSeqKeepMakerOn, LineSpareFilterFeedOn,
  ScarceColorMaskOn, ScarceCounterMaskOn, PrepayFloatPoolOn, RampFeedRouteOn. 23 heurarm slots removed (list:
  `build/scratch/native-delete/dead_slots.txt`; enum/kNames alignment verified identical to base).
* Tests: a subagent edited 21 test files (deleted ~33 TEST_CASEs that only tested deleted rungs; native-vs-line-payer
  comparisons keep only the line-payer checks). Its report: every file `-fsyntax-only` clean; NOT yet built/run.
  Most likely to fail: test_angels_cast_order.cpp (Remote Farm case converted to expect empty hand),
  test_mana_oracle.cpp (EDF seed 3000 T4 now expects engine_full), test_bruna.cpp (native pin removed).
  `test/pay_line_color_check.py` comment still names MTG_PREPAY_FLOAT_POOL as the default route (stale comment only;
  behaviour was already line-payer-on).

## KEPT (reachable with shipped defaults) -- list in the report
* `g_line_haste_takers` / `LineHasteTakerCount` / `MTG_SERVANT_HASTE_KEEP` reader, `g_line_keep_bound`,
  `g_line_noncreature_mv`, the TurnSolver line-keep binders and `LineReducerKeepOn/LineKeepAll/Rock/CritOn`: still
  read by the native upkeep-priority fold guard (TurnSolver.cpp `CanFoldUpkeepOffer`) and `g_line_reducer_credit`
  has live readers (SpellEffects.h, DecisionProviders.cpp, ManaPayment.cpp). Deleting them would move play.
* Scaled-land feed route (`ScaledLandRouteHold`), `MTG_LINE_FLOAT_TAP_FIRST`, human line-float hold
  (`line_float_bypass`), `t_suppress_lrk` (used by one-cast demand + attack release), `MTG_LINEPAY_PROBE`,
  `MTG_LINE_PAYER_ATTACK_ROLLOUT`, `MTG_LINE_PAYER_ATTACK_MEMO_VERIFY`, `MTG_LINE_PAYER_ROLLOUT`/WALKS/DEMAND/ONECAST
  readers (live-behaviour selectors / diagnostics).
* `src/ai/ManaOracle.*` untouched.

## Running job at handoff
* (none) -- `new-build2` (mtg + mtg-test, Release) finished rc=0; log `build/scratch/native-delete/new-build2.log`. Binaries: `build/Release/mtg`, `build/Release/mtg-test` in this worktree (not yet run).

## Remaining, in order
1. DONE: Release mtg + mtg-test build (rc=0). Still run `./build.sh` once for mtg-analyze. (Helpers: `build/scratch/native-delete/tools/unused.sh <file>` = clang unused check
   filtered against base-preexisting warnings; `tools/delfn.py FILE NAME...` deletes top-level defs + leading comment).
   Also run `./build.sh` once so `mtg-analyze` builds too.
2. Run mtg-test through the lane (`bash scripts/box_lane.sh --slots 2 -- build/Release/mtg-test` from the worktree; the
   worktree's build/ is a symlink to /workspaces/MagicDeckTester/build/wt/native-delete). All must pass; failures that
   assert deleted native behaviour -> fix/delete the test; real behaviour changes -> investigate src.
3. Smoke play identity: `MTG_PGO=0 bash test/regression.sh --smoke` must be ALL PASS vs committed GT (scenarios run
   beside the batch). It is a big run: `flock /workspaces/MagicDeckTester/build/scratch/line-payer/bigrun.lock env
   MTG_PGO=0 bash test/regression.sh --smoke` (wait for the lock; another session's census holds it ~2 h from 11:33 UTC).
4. NC identity old vs new: manifest `build/scratch/native-delete/nc_manifest.json` (bruna, selesnya v2, stompy, elves;
   4 games each, d3 b10, seed 1001). Run each binary with `MTG_NC_SEARCH=1 <bin> --batch nc_manifest.json --threads 2`
   from the worktree root via the lane (old = `bin/mtg.base`, run from the BASE worktree root so deck paths resolve);
   compare per-game results (wins/turns/digests, not timings).
5. CPU: compare smoke batch wall/CPU vs a base run or the NC batch user-times (MTG_PGO=0 both arms).
6. Line counts: `git diff --shortstat origin/phase-1-2-deck-analyzer -- src test`.
7. Commit (attribution `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`), push `wip/native-delete-20261227`
   ONLY (never phase-1-2-deck-analyzer), write `logs/native-delete/report.md` (`git add -f`).

## The brief's binding rules (verbatim)
- Another agent is concurrently scoping enumerator payability gates/walks/order decider on `wip/step2-scope-20261227` — do not refactor those sites; stick to the retired rungs and the `MTG_LINE_PAYER` switch.
- Builds and engine runs go through `bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 -- <cmd>` (threads <= 2 per job) while the big run holds the box. Never wrap commands in `timeout`; never `pkill -f`/`pgrep -f`; wait ~200 s after edits before building (9p clock lag). Scratch under `/workspaces/MagicDeckTester/build/scratch/native-delete/`. `test/regression.sh` must be run with `bash`.
- Never touch anything under `references/`.
- Context: past ~250K tokens, finish the current step, commit WIP, write `logs/native-delete/handoff.md` (done with hashes, what remains, running jobs with PIDs) and stop. Never exceed 400K.
- Task step 2 detail: "Also delete line-payer sub-flags whose OFF state only existed to compare against native, IF their off-path is pure dead native code — but KEEP diagnostics explicitly labelled DIAGNOSTIC (e.g. `MTG_LINE_PAYER_ATTACK_MEMO_VERIFY`) and keep any flag that still selects between two live line-payer behaviours (e.g. `MTG_LINE_PAYER_ATTACK_ROLLOUT`, default off by USER ruling). Do NOT touch `src/ai/ManaOracle.*` beyond removing a call site that only the deleted code used; the oracle must stay independent and must not start calling payer code." / "Be careful: some rungs may ALSO run where the line payer has no line ... Only delete code that is actually unreachable with the shipped defaults; read each gate. If something is reachable, leave it and list it." (Every deleted gate was a conjunct of `!RungsRetired()` == `!LiveOn()`, i.e. dead whenever MTG_LINE_PAYER was on, line or no line.)
- Not yet reviewed: line-payer sub-flags (ONECAST/DEMAND/WALKS/HASTE/MEMO) whose OFF arm might now be pure dead code -- they select between line-payer behaviours, so they were left; decide per flag.
