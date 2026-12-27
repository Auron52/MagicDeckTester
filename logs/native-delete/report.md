# Native payer deletion: verification report (2026-12-27)

Branch `wip/native-delete-20261227` (worktree `.claude/worktrees/native-delete`), based on
`origin/phase-1-2-deck-analyzer` @ 2c4e0f781. origin had not moved at the time of the report, so no rebase.

Commits:
* 92fad51ac  delete the native payer's retired rungs and the `MTG_LINE_PAYER` switch (the line payer is unconditional)
* 3baf40aa6  probe: drop the dead hook-B counters (`lrk_fires_*`, `b_*`, `b_hist`, `lines_logged_b`); stale
  `MTG_PREPAY_FLOAT_POOL` comment in `test/pay_line_color_check.py`
* a9bbb49b4  unit tests: drop three assertions that only held with the retired rungs
* (this report)

Size vs origin: src 9 files +144 / -3,633; test 22 files +145 / -1,891.

## Verdict: a pure deletion with the shipped defaults

| check | result |
|---|---|
| `mtg-test` (Release, a9bbb49b4) | **5453 / 5453 pass** |
| smoke (`MTG_PGO=0 bash test/regression.sh --smoke`, under the big-run lock) | **ALL PASS, 326 / 326 byte-identical to committed GT**, on 92fad51ac and again on a9bbb49b4 |
| scenarios (smoke's sanity stage) | **856 / 856 pass** (both runs) |
| NC identity, old (2c4e0f781) vs new, `MTG_NC_SEARCH=1`, Bruna / Selesnya Lifegain / Stompy Surprise / Elves, 4 games each, d3 b10, seed 1001 | **identical**: every job digest and `.wins` file byte-equal |
| non-NC identity, old vs new, 8 decks (Bruna, Selesnya, Stompy, Elves, Hinata, NivMizzetCombo, Panglacial Ramp, Shadowborn), d3 b10 | **identical**: 48 games (seed 2001) x4 runs and 160 games (seed 3001) x7 runs; every digest, avg turn and work-unit count equal |

### The three unit failures, and why the tests changed (not the source)

The first `mtg-test` run on 92fad51ac failed 3 cases (5 assertions):
* `test_bruna.cpp` "a creature payment's over-produced unit stays GENERAL ..." (T3 Glittering Wish, T4 Arcanum Wings):
  the noncreature follow-up payment `CHECK(TapForCostShared(...))`.
* `test_shadowborn_lakeprof.cpp` "On-demand Lake: the searched early crack keeps the line's {R}" (red == 1, black == 3).
* `test_mana_oracle.cpp` "an undeclared continuation drop whose board another menu entry reaches is DROP-COVERED"
  (premise `REQUIRE(Has(alone, "APPLY-DROP"))`).

All three had pinned `linepay::LiveForce(0)` (line payer OFF) to exercise a rung. To tell a test that asserted the
deleted rung apart from a play change, the NEW versions of the three test files were compiled against the BASE
tree's headers and `libmtg-core.a` (2c4e0f781, shipped defaults = line payer on): **the same 5 assertions fail there**.
So base and new behave identically with the shipped defaults; the assertions held only with the line payer off.
Fix: the Bruna case keeps its creature-leftover booking checks (`floating_creature_mana.Total() == 0`, which pass) and
drops the follow-up payment; the Lake case and the oracle DROP-COVERED case are deleted.
Coverage note: `MTG_ORACLE_UNDECL_MENU_COVER` (the oracle's undeclared-drop menu cover) has no unit case now; its
only fixture's drop no longer occurs because the line payer keeps the Edge. A new fixture would need a board where the
line payer still drops.

## CPU (MTG_PGO=0, Release, both arms play identical games)

* Fairest reading, both arms **concurrently** in one 2-slot lane job (same load), `--threads 1`, 8 decks x 20 games
  d3 b10: **old 171.0 s user, new 162.9 s (-4.8%)**.
* NC batch, both arms concurrently: old 1519 s user, new 1324 s (-12.8%).
* Sequential alternating arms on the loaded shared box (o1 n1 n2 o2 o3 n3): old 449 / 437 / 358 s, new 336 / 241 / 147 s.
  Too noisy to quantify (the same binary varied 2.7x per job between runs), but every new arm was below its neighbouring
  old arm.

Verdict: neutral to faster; nothing slower.

## Line-payer sub-flags (task step 5): none deleted

Reviewed `MTG_LINE_PAYER_ONECAST`, `_DEMAND`, `_WALKS`, `_HASTE`, `_MEMO` (plus `_ROLLOUT`). None has an off-arm made of
native payer code: each off state is a one- or two-comparison gate whose effect is "the line payer without this
demand/memo" (a live line-payer behaviour, used as a measurement arm), or a count-only diagnostic mode (`_WALKS=1`,
`_DEMAND=1` count the walk-vs-apply disagreement without acting on it). Deleting them would remove no dead code, only
A/B and diagnostic levers, and unit tests pin two of them (`t_onecast_force`, `MemoForceForTest`). `_WALKS` also sits in the
step2-walks agent's area. `_MEMO=0` is the reference arm of a sound fold whose `_MEMO_VERIFY` diagnostic it
complements. So all kept. If the USER wants the default-ON feature levers gone too, that is a separate small change.

## Kept: still reachable with the shipped defaults (from the deletion pass, re-confirmed)

* `g_line_haste_takers` / `LineHasteTakerCount` / `MTG_SERVANT_HASTE_KEEP` reader, `g_line_keep_bound`,
  `g_line_noncreature_mv`, the TurnSolver line-keep binders and `LineReducerKeepOn/LineKeepAll/Rock/CritOn`: read by the
  native upkeep-priority fold guard (TurnSolver.cpp `CanFoldUpkeepOffer`); `g_line_reducer_credit` has live readers
  (SpellEffects.h, DecisionProviders.cpp, ManaPayment.cpp).
* Scaled-land feed route (`ScaledLandRouteHold`), `MTG_LINE_FLOAT_TAP_FIRST`, the human line-float hold
  (`line_float_bypass`), `t_suppress_lrk` (one-cast demand + attack release), `MTG_LINEPAY_PROBE`,
  `MTG_LINE_PAYER_ATTACK_ROLLOUT`, `MTG_LINE_PAYER_ATTACK_MEMO_VERIFY`, and the `_ROLLOUT/_WALKS/_DEMAND/_ONECAST/_HASTE/_MEMO`
  readers.
* `src/ai/ManaOracle.*` untouched.

Deleted flags are no longer read or set anywhere (no `EnvOn`, scenario, script or profile reference); only historical
comments mention some of them.

## Scratch

`/workspaces/MagicDeckTester/build/scratch/native-delete/` (smoke1.log, smoke2.log, unit.log, unit2.log, nc_*, cpu_*,
cc_*, probe/). The base worktree `.claude/worktrees/native-delete-base` was removed after the old-vs-new runs.
