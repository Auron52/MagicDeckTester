# Wellwisher Elves sweep fixes: handoff (2026-12-06)

Branch: `wip/wwelves-sweepfix` (based on `origin/wip/wellwisher-elves` 423915fcd). Worktree
`.claude/worktrees/agent-a11692b3b746f4f4b`. Push only this branch. Never push the shared branch.

## Done
- **30b4726bd**: Defect 1 (display only). `SummarizePlan` printed the kick tag twice. The generic `a.kicked` block is
  now the only writer: `RepeatKickSummaryTag` when non-empty, else the plain-kicker text. Fixture
  `test/scenarios/wwelves_warcaller_kick_tag_once.json` fails on the pre-fix binary with "(kicked x1) (kicked)" and
  passes now. `node test/viewer_client_check.js`: 39 checks pass and 1 fails, "no silent revert" (Bruna s13 T5,
  "an order that cannot pay was committed"). The Bruna deck holds no Lodge and no kicker, so I judge this
  PRE-EXISTING, but I did not confirm it on the base binary.
- **cffdb0c12**: Defect 2. Root cause: `AddSourceToPool` credited the Lodge's untap BURST
  (`UntapLandBurstNet` = tapped 4-Elf Archdruid's yield 4 − 1 = 3 {G}, REPLACING its {C}) on a board where nothing
  could make the {G} that starts the burst. MTG_POOL_AUDIT on gi8 reads `pool G3 | cr/G:3->0 cr/generic:3->1`. The
  subset gate priced the {G} correctly, but against phantom {G}. Fix: the pool credits via `UntapLandBurstNetFed`,
  which is 0 with no outside seed (floating feed/wild mana, or an untapped non-Lodge permanent that can tap now and
  has the feed colour in its produce set). Flag `MTG_UNTAP_BURST_SEED` (default on, `=0` = old behaviour).
  Fixtures `wwelves_lodge_burst_no_feed_seed.json` (fails pre-fix with exactly the two sweep rows) and
  `wwelves_lodge_burst_with_feed_seed.json` (positive control). The doc gets a dated correction section in
  `docs/design/enumerated-but-unplayable-activations.md`.
- A FIRST version put the check in `UntapBurstBestYield` (the planner form). That function is also the backtracker's
  RELAXATION bound, so it broke `TapForCostDirect` on the float-fed burst (`test_elves.cpp:941`). It also lost a real
  T4 kill: Wellwisher Elves d3 b10 seed 5005 gi37 (repro seed 5042), T4 → T5, still T5 at **d8 b0 and d10 b0** on
  that version. I restricted the check to the pool claim before committing. On the committed version
  `logs/wwelves/g37_t2.json` and `g37_t3s.json` (d8 b0 sub-boards) win T4 in both arms.
- Tests on the committed binary: Lodge/Elves/burst unit tests (`-tc="*Lodge*,*Elves*,*elves*,*burst*,*Burst*,
  *dork growth*,*X sizing*"`): 79/79 pass with the flag on AND with `=0`. Every `wwelves_*` and `stompy_lodge_*`
  scenario passes.

## Autonomous play: does it move?
Yes. The pool is shared, so the autonomous search enumerated the same phantom plans. Pre-fix MTG_POOL_AUDIT over
90 d3 b10 games (Wellwisher, Elves, Selesnya; seed 2002) found 81 gaps in 115,982 probes, all `Wirewood Lodge[y1]`.
- FIRST (reverted) version, flag on vs `=0` on one binary: 7 of 600 Lodge-deck games changed their per-game digest.
  Only one changed its win turn, ww_d3 gi37, 4 → 5. That loss is the bug described above. Stompy Surprise (no Lodge)
  was byte-identical (`52e2d6320a132504`).
- COMMITTED version, identity A/B DONE: of 600 Lodge-deck games, **1 changed its per-game digest** (elves_play,
  seed 4004). **0 changed their win turn.** Every job avg is identical (ww_d3 4.59, ww_play 4.6933, elves_d3 4.23,
  elves_play 4.2333, sel_play 4.56). The job digest differs only for elves_play (`639ee1d6052aac71` vs
  `f360d84e1a47c4f7`). Search units moved slightly, e.g. ww_play 2,500,096 vs 2,524,215 (−1%). No slower game, so
  there is no d8 b0 owed.

## Remaining, in order
1. DONE (see above). The identity A/B of the committed version was read. Logs are `build/scratch/a1169/v2/on.log` and `off.log`, with
   per-game `.wins` in `v2/on/` and `v2/off/`; `v2/DONE` marks completion. The jobs are ww_d3/elves_d3 (seed
   5005 x100), ww_play/elves_play (seed 4004 x150) and sel_play (seed 4004 x100). Compare per game with
   `join <(sort -k1,1 on/X.wins) <(sort -k1,1 off/X.wins)` (columns: gi, turn, digest). Reproduce every slower
   game at d8 b0 (`--games 1 --seed <base+gi> --game-index <gi> --depth 8 --budget-ms 0 --ignore-play-profile`).
   It must recover. A real loss means another bound site still reads the planner credit.
2. DONE. Replaced the "Autonomous play" paragraph in the doc's Correction 2026-12-06 with those numbers. Commit and push.
3. Optional: confirm the viewer "no silent revert" failure on the base binary.
4. Run smoke/regression GT acceptance as a normal play change when this lands. That is the coordinator's call.

## Jobs running
- None.

## Dead Lodge untaps in autonomous search (Stage 5f, 21.9M unfired)
My fix does NOT touch them. It only removes credit where nothing can make {G}. Their cause is different: the plan's
own casts tap the Lodge for {C}, so its {T} is gone. **Shape of a sound fix:** add an identity fold in plan
enumeration, so a subset holding the Lodge's UntapCreature action is admitted only if its casts plus the untap's
{G} are payable from the pool WITHOUT that Lodge's own credit (the Lodge's {T} is reserved for the activation).
Otherwise the variant can never fire and duplicates the same subset without the untap, which stays enumerated. Do
it as a subset-pricing exclusion, not a gate at the emission (the emission sees the pre-cast board). It changes
Elves, Wellwisher and Selesnya play (Stompy Surprise's current list has no Lodge), so it needs its own identity
A/B plus d8 b0 checks on slower games.

## USER rulings received (verbatim)
None in this brief beyond repo rules.
