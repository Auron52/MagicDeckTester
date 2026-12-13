# Orchard recovery -- handoff 9 (Claude agent #10, 2026-12-13 ~20:50 UTC)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude`, branch `wip/orchard-recover-claude`.
Scratch `S=/workspaces/MagicDeckTester/build/scratch/claude-orchard`. Previous state: `logs/orchard-recover/handoff8.md`
(every USER ruling verbatim, parent rulings, standing rules -- ALL still apply; read it first, it is not repeated here).

## Done this session

| commit | what |
|---|---|
| da68c1225 | `MTG_UNTAP_RITUAL_COLOR` (HeuristicArm slot `UNTAP_RITUAL_COLOR`, DEFAULT ON): colour-presence gate rescue for subsets casting Reality Spasm, in `Solve::consider` AND the `EnumeratePlans` twin. **Validation pending** (below). |

## Finding: root cause of the gi350 class (handoff8 item 2)

* b18 (PROMOTE off) gi350: T5 Soulfire with 6 targets (no Orchard pre-tap -> 4 opp Spirits, pre-Coin had 5), the
  6 exiles miss Crackle -> T6. With `MTG_GREEDY_ORCHARD_PROMOTE=1` (= b15) the Orchard IS pre-tapped (7 targets, same
  7 exiles as pre-Coin, Crackle exiled), but the post-Soulfire re-solve casts Preordain + Ornithopter -> still T6.
* Instrumented (temporary prints, reverted): at the post-Soulfire re-solve (T5 sc=1) the Hinata combo-line
  short-circuit builds [Spasm x5, Spasm x5, Crackle x3 dd=15] (lethal vs 12 life); `consider` rejects it at the
  colour-PRESENCE gate (`SubsetPayable(have_eff_c, ...)`): `have=01000` (only the two Islands untapped: Orchard spent
  on the pre-tap {R}, Mountain fed Cascade Bluffs for {R}{R}). The flat gate already credits Spasm's untap as wild
  mana (`eff ... w10`, mana_ok=1); only the presence gate is blind to the colours Spasm's untap returns.
  Pre-Coin (same code, instrumented in `orchard-old-claude`, reverted) passes with `have=11111` ONLY because its
  Orchard was never tapped before Soulfire (an untapped five-colour source). So it is a completeness defect of the
  greedy gate that the legal pre-tap exposes, not a justified loss.
* Same pattern in the held-out games PROMOTE makes slower (b18, PROMOTE on vs off, d0): s7007 gi696 (6 vs 5), gi764
  (6 vs 5), s9009 gi276 (6 vs 5): each pre-taps Orchards before Soulfire and then the re-solve misses the
  Spasm/Irencrag + Crackle kill that exists. Hypothesis: this defect is WHY PROMOTE measured d0 31 slower / 18
  faster; with the fix, PROMOTE should be re-measured (arm `pu` in the pending batch).
* Fix (da68c1225): when the presence gate rejects a subset that casts an untap ritual (`untap_x_mana_sources`,
  chosen_x > 0), re-ask it with ComputeAvailableColors of a copy of the board with every own permanent untapped
  (lazily, once per walk). Rescue-only: accepted subsets untouched; decks without Reality Spasm byte-identical
  (only Hinata holds Spasm; EDF's Peregrine Drake / Cloud of Faeries `etb_untap_lands` are NOT covered -- possible
  twin, unmeasured; EnumeratePlans has a default-ON SeqEtbUntap rescue for those, Solve::consider may not).
  The aura_exact board twin (`have_colors_board`) was NOT changed (Hinata has no land Auras).

## Running jobs (mine; may die when this session stops)

* PID 3756332 `bash $S/chain19.sh` (holds `build/scratch/claude_box.lock` since 20:33 UTC). Stages, status in
  `$S/chain19.status` (`built`, `batch rc=...`, `unit rc=...`, `DONE`):
  1. `MTG_BUILD_JOBS=6 ./build.sh` (done: mtg) + `--target mtg-test` (in progress at handoff) -> `$S/mtg-b19b`,
     `$S/mtg-test-b19b` (= da68c1225 src).
  2. pooled batch `$S/d19/big.json` (34 jobs, 9,543 games) at nproc threads, `MTG_RSS_CAP_GB=18`, out
     `$S/tier_b19/{out,err}.txt`, wins `$S/tier_b19/w`. Contents: hs_tier Hinata rows (11 jobs, vs pre-Coin GT),
     held-out Hinata d0 s7007/s9009 x arms `base` (defaults: fix ON, PROMOTE OFF) / `nu` (UNTAP_RITUAL_COLOR off =
     b18 play) / `pu` (PROMOTE on + fix), held-out searched d3/d5/2HG d5 s7007 x same arms, and 8 diag games
     (`diag_g{350,696,764,276}_p{0,1}`, PROMOTE off/on).
  3. `UNIT_PAR_DIR=$S/unit19 bash scripts/unit_par.sh $S/mtg-test-b19b $(nproc)` -> `$S/unit19.log`.
  Relaunch if dead: `bash $S/chain19.sh > $S/chain19.log 2>&1` (run_in_background; it re-takes the lock and
  rebuilds incrementally). Waiter: `while kill -0 <pid> 2>/dev/null; do sleep 60; done` or marker `DONE` in
  `$S/chain19.status`.
* PID 3596487 (predecessor's lane job, `$S/mtg-b17 --batch $S/val/new_d8b0.json`, out `$S/val/new_d8b0.out`):
  still on reg d3 s2002 g23 d8 b0 (pre-Coin T5). Do not kill. If it dies with no result, relaunch that one game via
  `bash scripts/box_lane.sh --slots 1 --cap-gb 4 -- $S/mtg-b17 --batch <one-job manifest> --threads 1`.
  handoff8's other pending one is DONE: smoke d5 g46 at d8 b0 = T5 (pre-Coin 5) -- write into the doc's d8 b0 line.
* A queued lane job of mine (diag games on `$S/mtg-b19`, out `$S/d19/b19/out.txt`) may also still be waiting; it
  duplicates the batch's diag rows, harmless.

## What remains, in order

1. When chain19 is DONE: `python3 $S/deckagg.py $S/tier_b19` (Hinata vs pre-Coin GT; Stuffy is byte-identical by
   construction -- confirm with one Stuffy d0 job digest if in doubt), `python3 $S/ho/abcmp.py`-style comparison of
   the held-out arms (rename pattern `<deck>_ho_d<d>_s<seed>__<arm>`; abcmp.py treats `base` as reference), diag
   games: expected gi350 p1 and gi696/764/276 p1 now T5. Unit suite must be 4,905/4,905 (rebuilt mtg-test).
   Census (`$S/census`, see handoff8 table) on b19b for Hinata subsets.
2. Bar: every slower game recovers at d8 b0, each deck net <= 0 vs pre-Coin. The fix is a completeness fix
   (sound widening of a NECESSARY condition) -> default ON is the rule, but it moves Hinata play: report the
   held-out numbers. PROMOTE default is USER-owned: report `pu` vs `base` numbers (on d0 AND searched) with this
   root cause; do not flip it unilaterally.
3. Remaining d0 slower games after the fix: re-trace the first few against pre-Coin (`$S/showlog.py`, trace dirs
   via `--game-trace-dir`), same method: instrument the greedy's combo/consider reject line (`MTG_DBG_COMBO_LINE`
   style temporary prints; the reject-line trick = tag every `return;` inside `consider` with `__LINE__`).
4. Searched-branching excess (handoff8 item 4) -- untouched this session.
5. Soulfire own_targets=1 completeness (handoff8 item 5) -- NOT root-caused. Checked: Soulfire's variant loop
   (TurnSolver.cpp, `damage_equals_top_mv` emission, K = `BranchSoulfireOwnTargets ? SoulfireOwnCreatureCount : 0`)
   does not depend on the Orchard tap; Hinata's `CollectedOrchardTailAllowed` / `SelectedPrefixActionsAllowed`
   (DecisionProviders.cpp ~7508) filter only on reader presence. Not yet checked: whether a tail dedupe / plan
   signature in the prefix walk collapses ot=0 and ot=1 when their costs are equal (on the prefix board the extra
   Spirit saturates Hinata's generic discount, so ot=1 costs the same as ot=0) -- that is the leading suspect. The
   VERIFY tooling that found it was deleted with the searched flat fold (95fade4de); re-derive a small check
   (equal-board tails with/without ot=1) rather than resurrecting the fold.
6. handoff8 items 6-7 (cg-orchard coordination; remove `.claude/worktrees/orchard-verify-claude` via
   `scripts/safe_worktree_remove.sh` after `python3 scripts/check_references_safe.py`) still open.
7. Doc: add a "Session 9" section to `docs/design/orchard-deck-slowdown-recovery.md` with the root cause above and
   the measurements once in.

## Open USER questions (surface, do not block) -- carried plus new

* handoff8's list (HOLD_EVAL / READER_GATE / READER_FOLD / CHAIN_CREDIT / GREEDY_ONLY defaults, FILTER_EXACT_FEED,
  PROMOTE delete-or-rescope, budget-only recoveries).
* NEW: PROMOTE's default, re-measured with the presence-gate fix (numbers pending in `$S/tier_b19`).
