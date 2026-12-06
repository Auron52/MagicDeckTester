# Elves cast order -- handoff (2026-12-06)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/elves-castorder`, branch `wip/elves-castorder` (from
origin/wip/wellwisher-elves e3cf78dd4). Push ONLY this branch; never the shared branch, never push_queue, never references/.
Ledger sections: "Elves cast order -- the USER's rule, built and measured" at the end of BOTH
`docs/design/analysis-Wellwisher Elves.md` and `docs/design/analysis-Elves.md`.

## USER rulings (VERBATIM)
* 2026-12-06: "But yes, cheap elves should go first typically. Though, in the other elf deck we need to think about
  whether they have haste as, in that case, we may want to play more scaling elves before we run out of mana. That said,
  even in that case you want to play cheapest first if you can."
* 2026-12-06 (relayed by the coordinator): "That said, I would like you to make a cast (and ability, but not mana ones)
  order with one item on each line." / "And I will review it." -> the coordinator drafts the per-item list; build the
  mechanism to encode it (done: ElvesExplicitOrder), encode the stated rule until it arrives, do NOT settle the final
  default until the reviewed list arrives.
* 2026-11-27 (tap order): "on earlier turns when we are setting up, you usually want to use the scaling elf mana last,
  to get more on board before you tap it."
* Provider ruling: "Maybe it would be preferable to have some shared baseline code rather than just inheriting one from
  the other. That way it would be obvious if you are changing both." (a both-decks rule goes in ElvesBaseProvider)
* Brief: ship DEFAULT ON if not-worse; if worse, root-cause the losing games and amend, do not leave it off / fall back
  to generic. Sink-last (MTG_ELVES_SINK_LAST) stays a pending USER decision, default OFF.

## Done (see the commit on wip/elves-castorder that carries this file)
* `MTG_ELVES_CAST_ORDER` (heurarm ELVES_CAST_ORDER, replaces the retired WWELVES_FEEDER_CHEAP_FIRST slot, the last one):
  ElvesBaseProvider::ArrangeCastOrder + ElvesOrderKey + ElvesOrderPays (DecisionProviders.cpp, "THE ELVES CAST ORDER").
  DEFAULT OFF. ActivationOrderRankForAction reads ability items of the (empty) explicit list.
* `MTG_ELVES_ORDER_PROBE=1` (diagnostic): one stderr line per arrangement (rung, casts, board).
* 4 unit tests in test/unit/test_elves.cpp ("Elves cast order: ..."): pass (run via logs/wwelves/castorder/unit_quick.sh,
  which compiles test_elves.cpp alone against the worktree's libmtg-core.a). The FULL mtg-test target is NOT built yet.
* A/B AB1 (logs/wwelves/castorder/AB1.summary.txt; scratch build/scratch/castorder/AB1.*): net better on all four
  blocks (Elves std 22/5, 2HG 20/2; WW std 15/0, 2HG 8/2); `both` == `on` game for game.
* d8 b0 (build/scratch/castorder/d8a.json, D8A.*, traces D8A_tr/; logs/wwelves/castorder/D8A.wins.txt): recover Elves
  2HG 132, WW 2HG 240; NOT recovered Elves std 46 181 580 1290 1659, Elves 2HG 290, WW 2HG 359.

## Findings to build on
* The 5e lost games: std 1287, 2HG 287 / 666 / 879 = Leaf-Crowned Visionary cast after a 1-drop (lost draw) -> the
  watcher-first key. std 60 = Crossroads haste T3: scenario logs/wwelves/castorder/g60t3_scenario.json (d8 b0, expect T3).
  With a temporary per-name order env (removed) only Clancaller -> Priest -> Taunting Elf wins; Taunting-first,
  Priest-first, Clancaller-Taunting-Priest all fail -- yet ElvesOrderPays (and hand arithmetic) say cheapest-first pays
  with MORE mana. The off line's Genesis Wave X=3 is NOT in the T3 menu (X<=2 in both arms): it comes from a mid-line
  re-solve. So the loss is an engine-realisation / breakpoint mechanism, not payability. Root-cause it with the scenario
  (MTG_BP_TRACE prints [bp-pay] exec lines; the order is what changes which continuation re-sizes the Wave).
* std 46 / 181: Crossroads lines, diverge at T1 (the off arm wins T3 casting hasted Priests early). WW 359 (no haste)
  also diverges at T1: off T2 {Priest, Llanowar}, T3 {Perfect, Warcaller K2}, T4 win; on arm never plays that line.
  At d8 b0 the whole game is in the window, so these are lines the new order makes unreachable (coverage), not rollout
  noise. First step: re-play the off arm's winning turn as a scenario under the new order and see what realises.

## Remaining, in order
1. Root-cause the 7 non-recovered games (above), amend the rule, rebuild, re-run AB (gen_ab.py -> run_batch.sh ->
   summarize.py) and the d8 b0 repros (gen_d8.py) until every slower game recovers and each deck is net <= 0.
2. Then set the default (ON if the bar is met; the final default waits for the USER's reviewed list -- report it).
3. Build the full unit target (`bash scripts/box_lane.sh --slots 2 --cap-gb 4 -- ./build.sh release -- --target
   mtg-test`), run `-tc="Elves*"`, and the `wwelves_*` / `elves_*` scenarios (`build/Release/mtg --scenario <f>`).
4. Final ledger numbers in both ledgers; commit; push wip/elves-castorder; report.

## Box notes
* Never `pkill -f` a pattern (it matched another agent's build command line once here; that build had already finished).
* Builds: `bash scripts/box_lane.sh --slots 2 --cap-gb 4 -- ./build.sh` (cap 6 waits for 14 GB free).
* Running at handoff: nothing of mine. The rule-miner (PID 3839766) belongs to the wellwisher-elves session.
