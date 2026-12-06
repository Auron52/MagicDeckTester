# Lodge dead-untap fold: handoff (2026-12-06)

Branch `wip/wwelves-lodgefold` (base `origin/wip/wellwisher-elves` 7bb04e982). Worktree
`/workspaces/MagicDeckTester/.claude/worktrees/wwelves-lodgefold`. Push only this branch. Never push the shared branch
or use `push_queue.py`. Never touch `references/`.

**Tip:** never Read `src/ai/TurnSolver.cpp` whole (154k lines). Grep it, then read narrow ranges.

## Status (UPDATED 2026-12-06, second agent): ALL "Remaining" steps DONE
- d1590f33e fire-control fixture `wwelves_lodge_untap_fires_lethal.json`; dead fixture FAILS at `=0` (2 untap rows),
  live control 2 rows both arms; full scenario suite 706/706 PASS with the fold ON.
- Unit tests (`-tc="*Lodge*,*Elves*,*elves*,*burst*,*Burst*,*dork growth*,*X sizing*"`): 80/80 pass, ON and `=0`.
- d1f684c17 census + pooled identity A/B + doc section (`docs/design/enumerated-but-unplayable-activations.md`
  §1 "2026-12-06: the dead-untap fold") + emission-comment pointer. Summaries: `logs/wwelves/lodgefold/ab_summary.txt`,
  `census.*.txt`, `ab.out`.
- A/B: 0 win-turn changes in 4200 Lodge games (41 digest changes), units -0.3..-1.1%, Stompy byte-identical. No slower
  game, so no d8 b0 repro was owed. Elves/Selesnya/Stompy ran at their enabled value_play d6 b20 (explicit depth is
  refused by the engine for them).
- Constructed (sat_bypass) lines never hold an UntapCreature (go-off: casts+SacForMana; eroute: ComboRoute; hold line:
  equip forced members), so no `!sat_bypass` guard is needed.

## Original status (first agent)
- The code is committed as WIP (998105718) and **COMPILES**: the Release build finished with rc=0 and no errors
  (`build/Release/mtg` in this worktree; log `/workspaces/MagicDeckTester/build/scratch/lodgefold/build1.log`). It has
  NOT been run or tested yet.
- No measurements yet.

## The defect (from the brief)
Stage 5f census: 21.9M silently dropped trailing activations vs 11.5M fired, about 97% Wirewood Lodge `UntapCreature`.
By reason for the Lodge (10-game level-2 sample): tapped 6,298, noTap 2,717, unpaid 649.
- **This fold targets `tapped` and `unpaid`.**
- **`noTap` is NOT foldable soundly.** The Lodge is untapped but no Elf is tapped at trailing time. Whether the payer
  taps an Elf cannot be proven, so the fold leaves these. Report this in the doc.

## Design
The fold is a subset-pricing exclusion in `EnumeratePlansCore`'s per-selection body (`eval_and_push_body`). It runs in
autonomous search only, so the human menu is unchanged.

Take a selection holding an `UntapCreature` of Lodge L.
- DEMAND = the sum of `a.cost.ManaValue()` over the selection's `CastFromHand` members. This is the same `cand_mv` the
  odometer sums. Add the untap's own MV (1) only when no other trailing activation is selected and exactly one untap is
  selected.
- SUPPLY = `mana_bound − growth_bound − land_growth_bound`, plus the selection's own growth, minus L's pool credit.
  - The selection's own growth is Σ over `DorkGrowthGroup` of `per_feeder` × the matching creature casts in the
    selection, plus the selection's `lg_w`.
  - L's pool credit is `AvailableManaPool(state).Total() − AvailableManaPool(state, &L).Total()`.
- Fold (drop) when DEMAND > SUPPLY.

### Soundness
`mana_bound` (`ManaPruneBound` plus its addends) is the odometer's documented upper bound on the turn's mana. Every
addend over-counts. It bails to INT_MAX on per-subset discounts (affinity, reducers, Hollow One, Hinata), and the fold
stands down at INT_MAX.

The bound on the board with L skipped is `bound − credit(L)`, because the addends do not shrink when L is tapped.
- The growth `per_feeder` still counts L's burst, so it over-counts further, which is the safe direction.
- Re-taking growth on the selection is sound: only creatures the selection casts can enter before the casts are paid.

The hand casts are paid before the trailing pass, so U fires only if the casts are paid without L's mana and L is still
untapped. U's {G} must also be paid by then, unless another trailing activation before U could make mana. That is why
the {G} is excluded whenever another trailing activation is selected.

The fold stands down (returns false) when the selection holds any of these:
- a member that is neither a hand cast nor a trailing activation;
- a convoke or phyrexian-life cast;
- anything that can untap a land: `etb_untap_lands`, `untap_x_mana_sources`, `UntapLandActionBoundCredit > 0`,
  `ActivateUntap`, or `ActivatePermAbility` with `UntapLand` mode;
- casts that open a breakpoint. The check is `PlanOpensBreakpoint` on a Plan holding only the casts. A breakpoint
  truncates the remaining casts, so they would not all be paid before U, and the variant would differ from its twin.

It also stands down under `HumanPlayActive()`, so the viewer offers are unchanged.

The variant differs from its twin only in the payer's act-line hold (`PlanTraits::act_src_nums` asks the payer to keep
L untapped, which it cannot). No searched choice differs.

`Solve::consider` (the greedy beyond the horizon) is NOT folded. Decide this after the census. If most census drops come
from greedy playouts, the EnumeratePlans fold will barely move the census. Report that rather than silently widening
the fold.

Flag: `MTG_LODGE_DEAD_UNTAP_FOLD`, read with `EnvOn(..., true)` through the heurarm slot `LODGE_DEAD_UNTAP_FOLD`, so a
per-job `"flags"` block works in one pooled batch. `MTG_LODGE_DEAD_UNTAP_VERIFY=1` prints
`[lodge-fold] tested= folded= stood_down_breakpoint=` at exit.

## Code sites (compiled, untested)
- `src/ai/HeuristicArm.h:1201`: new enum slot `LODGE_DEAD_UNTAP_FOLD`, before `COUNT`. Its kNames entry is at `:2344`.
- `src/ai/TurnSolver.cpp:93376-93505`: the doc comment, `LodgeDeadUntapFoldOn()`, `namespace lodgefold` (verify
  counters), `struct LodgeFoldCtx`, and `LodgeUntapDeadInSelection(...)`. These sit just before `EnumeratePlansCore`.
  - It uses `DorkGrowthGroup` (:22356), `UntapLandActionBoundCredit` (~:63385), the forward declaration of
    `PlanOpensBreakpoint` (:33670, default arg), `TurnSolver::IsTrailingActivation`, and `heurarm::Flag`.
- `TurnSolver.cpp:94479`: `LodgeFoldCtx lodge_fold;` plus `std::vector<int> lodge_fold_lg_w;`, declared before the
  `eval_and_push_body` lambda.
- `TurnSolver.cpp:94772`: the call `if (lodge_fold.live && LodgeUntapDeadInSelection(...)) { return; }`, right after
  `SubsetHasStrandedEquip`.
  - It captures `dork_growth`, which is declared at about :93770 in the same function, before the lambda.
- `TurnSolver.cpp:97615`: the context fill, right after `mana_bound` is computed (before `lg_refine`). Every
  `eval_and_push` call comes after this point.
- Possible compile issues: the `Action` field names `convoke_green`, `convoke_other`, `phyrexian_life`, `ability_mode`;
  `AbilityMode::UntapLand`; and whether `Plan` default-constructs.

## Fixtures (drafted, counts NOT yet verified)
- `test/scenarios/wwelves_lodge_dead_untap_folded.json`. Autonomous `expect_menu`. Board: 2 Forest, Lodge, Llanowar
  Elves (pool 4). Hand: Elvish Archdruid (3).
  - {Archdruid, untap} = 4 passes the gate, but 4 > 4 − 1, so it is dead.
  - Expected rows with "Wirewood Lodge: untap an Elf": 1 when ON. With `MTG_LODGE_DEAD_UNTAP_FOLD=0` it must be 2.
  - The expected "Elvish Archdruid" count of 1 is a guess. Run the fixture and adjust it to the real menu, so that it
    FAILS at `=0`. Test `=0` by setting env `MTG_LODGE_DEAD_UNTAP_FOLD=0` on the command line.
  - The summary text "Wirewood Lodge: untap an Elf" is taken from the existing `wwelves_lodge_burst_*` fixtures.
- `test/scenarios/wwelves_lodge_live_untap_kept.json`. Positive control: the same board plus a third Forest. Both
  variants stay. Expect 2 rows ON and OFF. The JSON is `indent=1`-expanded; reformat it if wanted.
- Still owed: a win or fire control where the untap actually FIRES. At minimum, the census `fired` count must not drop.
  The existing `stompy_lodge_*` and `wwelves_*` fixtures must stay green.

## Remaining, in order
1. (DONE) Build: rc=0. Rebuild after any change with `bash scripts/box_lane.sh --slots 2 -- ./build.sh`.
2. Fixtures: run `./build/Release/mtg --scenario <f>` ON and with env `=0`. Fix the counts. Run every
   `stompy_lodge_*` and `wwelves_*` fixture.
3. Unit tests: `./build.sh release -- --target mtg-test` (through box_lane, 2 slots; slow), then
   `-tc="*Lodge*,*Elves*,*elves*,*burst*,*Burst*,*dork growth*,*X sizing*"`, ON and `=0`.
4. Census: two processes (ON and `=0`) on the same games, d5 b20, with `MTG_ACT_DROP_AUDIT=2` (one `ACT_DROP` line per
   drop; the `ACT_DROP_AUDIT DEFECTS tapped= unpaid= ... fired=` summary at exit). Run per deck: Wellwisher about
   100 std, plus Elves and Selesnya. Add `MTG_LODGE_DEAD_UNTAP_VERIFY=1`. Grep `Wirewood Lodge` by reason.
   Use MTG_RSS_CAP_GB=16.
5. Identity A/B: `python3 logs/wwelves/lodgefold/gen_ab.py <scratch>/ab.json` writes a one-manifest pooled batch, with
   arms adjacent per block:
   - Wellwisher Elves 1000 std + 500 2HG; Elves 1000 + 500; Selesnya 1000 std; Stompy Surprise 200 std (must be
     byte-identical);
   - seeds 9421001 std / 9422001 2HG; d5 b20.
   Run it like `logs/wwelves/s5/run_batch.sh`: a frozen binary copy, `MTG_DUMP_WINS=1`, `--game-log-dir`,
   `--threads $(nproc)`, MTG_RSS_CAP_GB=16, and NO flock on claude_box.lock. The rule-miner PID 3839766 holds that
   lock; do not wait on it, do not kill it. Check that `free -g` shows at least 12 GB available.
   - Wait with a `run_in_background` waiter on the PID or a DONE marker.
   - Pair per game with `join` on `off.X.wins` / `on.X.wins` (columns: gi, turn, digest), or with
     `logs/wwelves/s5/pairdiff.py`.
   - Report digest changes, win-turn changes and units per job.
6. Reproduce every slower game at d8 b0: `--games 1 --seed <base+gi> --game-index <gi> --depth 8 --budget-ms 0`, plus
   the deck and profile. It must recover. A real loss means the fold is unsound: fix it, do not lever it off.
7. Write a dated section in `docs/design/enumerated-but-unplayable-activations.md` §1 (after "Correction 2026-12-06")
   with the numbers and the noTap caveat. Update the emission comment at about `TurnSolver.cpp:55020` to point at the
   fold. Commit and push wip.

## Running jobs at handoff
- None of ours. (The build finished: rc=0.)
- The rule-miner PID 3839766 is NOT ours. Leave it alone.

## USER rulings received (verbatim)
None in this brief beyond the repo rules in CLAUDE.md.
