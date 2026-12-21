# One applier, step 3 (first part): payment safety, then committed breakpoint lines

Branch `wip/one-applier-20261221` (worktree `.claude/worktrees/one-applier`), started at `7800890e0`.
All runs: Release (`MTG_PGO=0`), `MTG_RSS_CAP_GB=30`, the full `test/regression.sh --smoke` (311 configs + scenarios).
Scratch: `build/scratch/one-applier/` (`s3-off-census.jsonl`, `s3-off-pa.jsonl`, `s3-on-pa.jsonl`, `s3b-on-pa.jsonl`,
`winsS3off` / `winsS3on` / `winsS3bon`, `smoke-s3*.log`).

## Commits

| commit | what |
|---|---|
| `faade3b94` | **3a.** `MTG_POST_APPLY_ORACLE` (post-apply mana-oracle check); Invigorate target picked before payment; `MTG_REAL_PAY_SCRIPT` installed on the lever path and mirrored by the census copy |
| `7bda8b4a3` | **3b.** The lever takes committed searched breakpoint lines (`apply-pinned`, `apply-combo`, `apply-bp`); the applier's cast line names the pre-payment pump target; `step2_moves.py --step3b` |
| (this report) | report, `pa_compare.py` keyed on the game seed |

## A. Payment safety

### A1. The post-apply oracle check (`MTG_POST_APPLY_ORACLE`, diagnostic, default off; `src/ai/PostApplyOracle.h`)

- `TapForCostShared` records each OUTERMOST payment made on the REAL board during a real `TakeTurn`: the board before
  and after, the bill, and the paying context (spell, ability source, creature-ability flag, sac victim). The recorder
  is keyed on the state object, so payments on copies (search, probes, the oracle's own scratch) are never recorded.
- When `TakeTurn` returns, the payments are audited on copies under the census's isolation (`CopyApplyIsolation`), with
  the oracle's own tables. The oracle is NOT asked to run the payer:
  - `UNPAYABLE`: `manaoracle::MinimalPayments` finds no payment of the bill on the board the payment found.
  - `FOREIGN-TAP`: the payment tapped a permanent the active player does not control.
  - `DOMINATED`: `manaoracle::RefinePayment` finds a payment out of a subset of the taps that gives back sources able to
    make every unit left floating (a needless tap).
  - `END-FLOAT` (information): the apply ended with more mana floating than it started with.
- The check runs on BOTH paths (`path` = `exec` for the executor, `apply` for the lever), so a lever-OFF / lever-ON pair
  names the payment differences the applier introduces (`logs/one-applier/pa_compare.py`). Output: JSON lines to
  `$MTG_POST_APPLY_ORACLE_OUT`, a `=== POST-APPLY ORACLE ===` line at exit, and a census field `pa`.

**Results:**

| run | payments audited | UNPAYABLE | FOREIGN-TAP | DOMINATED | END-FLOAT turns |
|---|---:|---:|---:|---:|---:|
| lever OFF (executor) | 744,731 | 3,762 | 0 | 964 | 24,311 |
| lever ON, 3a | 741,312 | 3,762 | 0 | 964 | 24,097 |
| lever ON, 3b | 741,541 | 3,762 | 0 | 964 | 24,098 |

**Introduced by the applier** (an applier-path finding that the lever-OFF run lacks at the same game, turn and phase;
the bill's `{X}` marker normalised, because the applier's bill keeps `has_x` after X is folded into generic):

| | 3a (lever ON) | 3b (lever ON) |
|---|---|---|
| UNPAYABLE | 0 | 14, all in MOVED searched games (alchemist Combo Off: the known Arbor Elf oracle gap, below) |
| FOREIGN-TAP | 0 | 0 |
| DOMINATED | 1, a moved d0 game (extraturns gi282, the d0 second-pass class) | the same 1 |
| END-FLOAT | 215, all in moved d0 games (195 extraturns: the executor's d0 second pass spends what the applier's single pass leaves) | 215 d0 + 37 in moved searched games |
| in games that did NOT move | **0** | **0** |

So the applier introduced no payment finding in any game it left on GT, and none of any kind in searched games under 3a.
The findings in moved games are the known structural classes (d0 second pass, Combo Off route re-derivation), not
payment errors of the applier.

**Payment findings, each listed** (they are the EXECUTOR's too, identical with the lever off; not caused by step 3):

1. `UNPAYABLE` 3,762: concentrated in jumbo (Tooth and Nail 648, Overgrowth 507, Jumbo Cactuar 255, Green Sun's Zenith
   216, Utopia Sprawl 166, Wild Growth 151, ...) and alchemist (Accomplished Alchemist 297, Stroke of Genius 180, Elvish
   Harbinger 161). Every one taps an untapper (Arbor Elf, Voyaging Satyr) or relies on an aura-boosted land: the
   oracle's `MinimalPayments` does not model "untap a Forest and tap it again" inside one payment. An ORACLE gap, not an
   illegal payment (FOREIGN-TAP is 0, and the payments pay their bills). Not fixed here.
2. `DOMINATED` 964: worldfire Irencrag Feat 107, dragonstorm Seething Song 82 / Desperate Ritual 62 / Pyretic Ritual 29 /
   Dragonstorm 25, shadowborn Thrumming Stone 35, mazesend Guild Summit 34, worldfire Seething Song 31, niv Niv-Mizzet
   57, storagelands Crackle with Power 26, sea Worn Powerstone 17, buyback Sprout Swarm 16, fivecolour Maelstrom
   Archangel 14, Two-Headed Hellkite / Jared Carthalion (fivecolour2hg: the Breeding Pool / Deathrite tap the oracle can
   drop). These are the shared payer's dominated payments (the class `MTG_PAY_REFINE` exists for, outside its
   triggers), present on both paths. Candidates for a payer fix; out of scope for the one applier.
3. The **Two-Headed Hellkite scenario over-tap** (step 2 finding 2) was NOT the payer: the scenario sets
   `MTG_REAL_PAY_SCRIPT=1`, and the executor paid with the oracle's dominating script while the lever path did not
   install it. Fixed: `install_real_pay` is shared by both paths (an abandoned script still hands combat back to the
   heuristic), and the census copy mirrors it (read before the isolation's `RevealLogPause` clears
   `g_real_resolution`). The scenario's census is equal in every phase with the lever off and on.
4. **Invigorate** (antilife d5 gi185, step 2's open kind 2): `apply_one` now picks an own-creature pump's target BEFORE
   payment (CR 601.2c), as `CastSpellFromHand` does, finds it again by identity at resolution (still a creature you
   control; tapped is fine), and logs it on the cast line. gi185 is back on GT with the lever on. The same ordering
   question was checked for the other resolution-time pickers in `apply_one`: burn / removal targets read opponent
   creatures (the payment cannot change them), the prowess self-target reads toughness, not tap state, and cantrip
   tricks pick in the SHARED resolver (`FindBestOwnAttackerForTrick` with the `FindBestOwnCreature` floor) on both
   paths. Only the pump was affected.

### A validation

| run | binary | lever | extra | result |
|---|---|---|---|---|
| OFF-3a | `faade3b94` | OFF | census + post-apply oracle | **ALL PASS 311/311, 0 configs changed, 0 play-changed (searched and d0), scenarios pass** |
| ON-3a | `faade3b94` | ON | post-apply oracle + `MTG_FD_ORACLE` | 34 configs changed; searched 16 play-changed (0 slower / 0 faster), d0 1,108 (390 slower / 57 faster); scenarios pass |
| OFF-3b | `7bda8b4a3` | OFF | none | **ALL PASS 311/311, 0 changed, scenarios pass** |

ON-3a moves (`logs/one-applier/step3a-moves-lever-on.txt`): 1,571 moved games, **0 unexplained**. Searched: 15
breaching (graveyard order in the cascade, kind 1, as in step 2) + antilife d5 gi185 log-only (the cast line's
target; fixed in 3b). No new moved class. FD oracle: 2 `[fd-diverge]` (niv d5 gi81, shades d3 gi42), both in games the
lever did not move, i.e. the executor's own.

## B. Breakpoint plans (first increment: committed searched lines resolve by index)

What the lever-OFF census says about the phases the step-2 lever left on the executor (searched, first entries;
"eq" = fingerprint-equal or both won):

| verdict | src | phases | eq | full GameState eq | digest log eq |
|---|---|---:|---:|---:|---:|
| bp, verified | commit | 6,670 | 99.6% | 91.4% | 99.0% |
| bp, unverified | commit | 865 | 99.4% | 95.4% | 99.0% |
| pinned (bp_choice, no record), verified | commit | 2,166 | 99.7% | 93.3% | 99.5% |
| pinned (bp_choice, no record), unverified | commit | 1,224 | 100.0% | 95.4% | 100.0% |
| combo, verified | commit | 443 | 99.8% | 86.0% | 87.1% |
| pinned with a RECORDED continuation | commit | 4,714 | 95.1% | 82.4% | 94.0% |
| cont (probe: dig / self-return / cycling) | commit | 3,043 | 89.2% | 54.3% | 91.1% |
| bp / pinned / cont | fresh | 266 | 83.1% | (n/a) | (n/a) |

**3b takes the first five rows** (11,368 searched phases): a committed searched line (src `commit`, depth > 0) with a
breakpoint choice and no recorded continuation, a Combo Off route, or a breakpoint opener. `ApplyPlanDirect` resolves
each occurrence by the plan's own choice (`BpChoiceAt` -> `PickBreakpointPlan`, the reader the executor's
`resolve_draw_breakpoint` uses), the Hinata mode-2 precedent. The census labels them `apply-pinned` / `apply-combo` /
`apply-bp`. Still on the executor: recorded continuations, fresh / tail / d0 breakpoint plans, the probe's
continuations.

### 3b lever-ON smoke (`logs/one-applier/step3b-moves-lever-on.txt`)

Searched: **146 play-changed, 0 slower, 1 faster**; d0 1,107 (390 slower / 57 faster, the step-2 classes). 1,701 moved
games, **0 unexplained** (every moved game has a lever-applied, census-different phase). Searched moves by class:

| class | games | win-turn effect | kind | decks |
|---|---:|---|---|---|
| log only, both won (Combo Off route: the applier re-derives the route, the executor replays it) | 75 | none | 1 (route replay = step 3 remainder) | alchemist d5 41 / d3 10 / 2hg 3, ... |
| hidden state (graveyard / hand / staged order) | 48 | none | 1 | breaching, th, cmcburn, hinata |
| which identical copy (card number only) | 14 | none | 1 | breaching, ... |
| bp_choice re-derived outside the solve context (a different land fetched / kept) | 4 | none | 4 (re-solve context) | boars, bruna, ... |
| executor re-solved at a breakpoint | 3 | none | 1 | snow |
| different card discarded / milled | 2 | none | 1 | th (Throes of Chaos) |
| log only, state equal (Whispers of the Muse buyback draw line) | 1 | none | 2 (log mirror) | buyback |

The 1 faster game is shades d3 gi42: the FD oracle's `realized 6 / predicted 5` divergence with the lever off; the
applier realises the predicted turn-5 kill. FD oracle on ON-3b: 1 `[fd-diverge]` (niv d5 gi81, executor-path, present
in ON-3a too). So the verified lines the applier now takes show **0 FD divergences**, and one fewer than the executor.

## Smoke, lever OFF on the final binary

OFF-3b (`7bda8b4a3`, no diagnostics): **ALL PASS 311/311, 0 configs changed, 0 play-changed (searched and d0), scenarios pass** (makespan 10m49s). Byte-identical to GT.

## Notes / small findings

- `escstats::t_gi` is not set on some lever paths (alchemist Combo Off games record `gi=0` under other seeds). Only a
  diagnostic label (census and oracle records); `pa_compare.py` now keys on the game seed. Worth fixing when the census
  is next touched.
- The post-apply oracle costs little: the OFF-3a smoke (census + oracle) ran in 11m43s against ~11m for plain smoke.

## Revised estimate

Still **14-20 days** for the whole refactor, lower half likely. Step 3 so far took under a day: payment safety needed two
small fixes (one was not a payer issue at all), and the committed breakpoint lines went over with 146 searched moves,
none slower. The remaining step-3 work is smaller than priced because re-derivation already matches the executor on
95.1% of recorded-continuation phases.

## What remains, in order

1. **Combo Off route replay** (75 searched both-won digest moves, alchemist): feed the executor's recorded route
   (`breakpoint_actions` / the route tape) to the applier, built once so it also serves recorded continuations (item 2).
2. **Recorded continuations as applier input** (`pinned` with `breakpoint_actions`, 4,714 searched phases, 95.1% eq by
   re-derivation alone): `ApplyPlanDirect` takes the recorded casts at each occurrence (the executor's
   `replay_recorded`) instead of re-deriving.
3. **Stop-at-breakpoint hook + re-solve loop in TakeTurn** for unverified lines (fresh / tail breakpoint plans, 266
   searched phases; the probe's `cont` phases, 3,140 searched): `ApplyReachesContinuation`'s stop (`g_apply_stop_depth`)
   on the real state at an occurrence with no choice, then the executor's re-solve with its settings (salts, site tags
   `turncensus::SiteTag`, `DecisionBudget()`, `CantripOrderScope`, `BpContinuationScope`) so d>0 re-solves do not move.
   The 4 "bp_choice re-derived outside the solve context" moves belong here too.
4. Two log mirrors: Whispers of the Muse buyback draw line (buyback d5 gi32), the step-1 leftovers (Niv draw loop, hoisted
   equips, typecycling).
5. d0 breakpoint phases (85k first + second entries): after item 3.
6. Not started, as instructed (for a later agent): the d0 second-pass replacement (834 d0 games, the largest kind-4
   item) and the Cyclone / Fluctuator / Treefolk cycling ports.
7. Payment follow-ups outside the one applier (USER call): the oracle's untapper gap (UNPAYABLE 3,762) and the shared
   payer's 964 DOMINATED payments.
