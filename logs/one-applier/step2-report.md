# One applier, step 2: the `MTG_ONE_APPLIER` lever

Branch `wip/one-applier-20261221` (worktree `.claude/worktrees/one-applier`), started at `532603ef5`.
All runs are Release (`MTG_PGO=0`), `MTG_RSS_CAP_GB=30`, the full `test/regression.sh --smoke`.

## Commits

| commit | what |
|---|---|
| `b7b24caef` | `MTG_ONE_APPLIER` (default OFF, `EnvOn`, transition lever deleted in step 4). `TakeTurn` hands a plan with no breakpoint to `TurnSolver::ApplyPlan` on the real state, under `ApplyLogScope` (the reveal logger is bound as before). Continuation probe `TurnSolver::ApplyReachesContinuation`: applies on an isolated copy and stops at the first breakpoint, dig step or cycle-seed chain step, so the gate is no longer `PlanOpensBreakpoint` alone. The census records the lever's verdict per phase (`one`). |
| `aec8324f4` | The lever applies on a phase's FIRST `TakeTurn` entry only (the census vouches only for first entries). The census names the GameState members that differ on a fingerprint-equal phase (`full_ne`, generated member-wise diff `src/ai/OneApplyStateDiff.inc`). Analysis script `logs/one-applier/step2_moves.py` and its outputs. |
| `2917dda68`, `d92802859` | Step 2b `apply_one` fixes: CR 601.2c, so a Targeting::Creature / Multi spell with no legal target is refused before payment (the applier paid for it). The Garth One-Eye log line is mirrored (fivecolour2hg searched log-only move). |

### The lever's gate (`AIEngine::TakeTurn`, `one_applier_verdict`)

The verdicts are checked in order, and the first that applies is recorded:

| verdict | the executor keeps the phase because |
|---|---|
| `scope` | it is a rollout, a non-real resolution, a shared TT, an external chooser, or human play |
| `entry2` | it is a later `TakeTurn` entry of the same phase (the d0 second pass, the M2 fixpoint) |
| `observed` | a play observer is attached |
| `pinned` | it is a pinned breakpoint choice or a recorded breakpoint script |
| `combo` | the plan holds an `Action::Kind::ComboRoute` |
| `bp` | `PlanOpensBreakpoint` is non-zero |
| `cont` | the probe reached a breakpoint, dig, self-return or cycling continuation on a copy (the gaps in the old gate) |
| `threw` | the probe threw |
| `apply` | none of the above: the one applier runs it |

After an applied phase, `TakeTurn` clears `m_le_fire_pin`, runs `ReturnStagedFromHand`, and returns false, which ends the phase exactly as the executor's own end does.

## Lever coverage (census of the lever-OFF smoke, every phase including scenarios)

| | apply | bp | cont | pinned | combo | entry2 (any) |
|---|---:|---:|---:|---:|---:|---:|
| searched | 86,392 | 7,690 | 3,140 | 8,119 | 443 | 41 |
| d0 | 468,125 | 36,897 | 10,338 | 0 | 1,754 | 64,583 |

The applier already takes 82% of searched phases and 75% of d0 phases. The `cont` column is what the tightened gate adds over `PlanOpensBreakpoint`.

## Smoke results

| run | binary | lever | census | result |
|---|---|---|---|---|
| A | `aec8324f4` | OFF | off | **ALL PASS 311/311, 0 configs changed, 0 play-changed, scenarios 796/796** (byte-identical; makespan 11m7s) |
| B2 | `aec8324f4` | OFF | ON | ALL PASS 311/311, 0 changed, scenarios 796/796. The probe and census are play-neutral |
| C2 | `aec8324f4` | **ON** | off | 38 configs changed. Searched: 19 games play-changed, 0 slower, 0 faster. d0: 1,142 play-changed, 390 slower, 57 faster. Scenarios 796/796 pass. 1,608 moved games, **0 unexplained** |
| D | `2917dda68` target fix | OFF | ON | ALL PASS 311/311, 0 changed, scenarios 796/796. The census on the fixed applier: fingerprint-different lever phases 2,354 -> 2,346, and four C2-moved games (antilife d5 gi177, burn d0 gi566 / gi875, creaturelessburn d0 gi565) are census-equal in every phase, so their GT digest is the forecast with the lever ON |
| E | `2917dda68` | **ON** | off | 36 configs changed. Searched: 17 play-changed, 0 slower, 0 faster. d0: 1,135 play-changed, 390 slower, 57 faster. Scenarios 796/796. **1,599 moved games, 0 unexplained.** Against C2: 9 games return to GT (the 4 forecast plus antilife d0 gi177 / gi605 / gi896 and burn d0 / d5 gi366), 0 new moves |
| A2 | `2917dda68` | OFF | off | **ALL PASS 311/311, 0 configs changed, 0 play-changed, scenarios 796/796** (byte-identical; makespan 10m59s) |
| F | `d92802859` | ON / OFF | off | `--deck=fivecolour2hg` lever ON: ALL PASS (gi10 back on GT). `--deck=fivecolour2hg,fivecolour` lever OFF: ALL PASS 4/4, 0 changed. The last commit only adds a log line through `g_apply_logger`, which is null with the lever off |

**Unit test:** `./build.sh release -- --target mtg-test` on `d92802859`, then `build/Release/mtg-test -tc='one-applier*'`: 5/5 cases, 306/306 assertions pass.

(Earlier run C, before the first-entry rule, moved 1,624 games, with 1 unexplained: keepmana d0 gi626. The lever had applied on the phase's second entry, and the difference was in `m2_tail`, a member outside the fingerprint. That motivated the first-entry rule and the `full_ne` diff.)

**"Every census-equal game keeps its digest" holds.** For each of the 1,608 games moved in C2, `step2_moves.py` finds a lever-applied (`one == apply`) phase that the lever-OFF census marks different: by fingerprint, by full GameState equality, or by log. No moved game is without one (`BUGS: 0`).

## Classification of the lever-ON moves

The table counts C2 (before the step-2b fixes). After the fixes (E plus F): 1,598 moved games. The kind-2 rows marked fixed are gone (9 games: the target-less casts and burn gi366), and so is the Garth log row. Every other row is unchanged.

Kinds: 1 = executor drift (neither is wrong, the order or timing differs); 2 = `apply_one` wrong (fix in the applier); 3 = executor wrong; 4 = executor-only action that the applier lacks (a port is needed).

| class | games | win-turn delta (sum) | kind | main decks |
|---|---:|---:|---|---|
| d0: executor re-entered the phase (2nd `TakeTurn` pass) | 834 | -143 (114 slower / 43 faster) | 4 (the d0 second pass) | extraturns 432, creature_giving 148, mazesend 57, th 39, buyback 27, stuffy 27 |
| d0: executor cast beyond the plan | 235 | +1,234 | 4 | cyclone (surplus cycling) |
| d0: executor left a planned cast in hand | 195 (192 after the fix) | +526 | mixed: 3 / 4 / 2 | gods 116 (Life from the Loam etc. dropped: kind 3), fluctuator 76 (cycling instead: kind 4), burn/antilife target-less casts (kind 2, fixed) |
| d0: executor drew more, no cast difference | 115 | +650 | 4 | fluctuator 106 (cycling draw loop), cyclone 9 |
| hidden state only (fingerprint-equal) | 112 d0 / 16 searched | ~0 | 1 | battlefield/graveyard order, d0 land timing, `m1_hand_turn` stamp (the executor does not stamp at d0), morph `p1.hand` |
| treefolk landcycling (hand+graveyard+tapped) | 56 | small | 4 | treefolk (Generous Ent forestcycling) |
| equipment/aura on a different host | 21 | small | 1 | boars 16, dragons 5 |
| depletion land at 0 counters: applier sacrificed, executor kept | 12 | small | 3 | gods 9, cyclone 2, morph 1 |
| log only | 2 | 0 | 2 / 1 | fivecolour2hg (Garth line: kind 2, fixed); creature_giving d0 gi332 (the executor casts Hunted Phantasm before its d0 land, the applier after: kind 1) |

### Searched moves (19 in C2, 16 after the fixes; all win-turn neutral)

| game(s) | what | kind |
|---|---|---|
| 15 breaching (d3/d5/2HG) | graveyard order inside the Breaching Dragonstorm cascade | 1 |
| antilife d5 gi177 | applier cast a second Swords to Plowshares with no target | 2, fixed |
| burn d5 gi366 | a second Searing Blaze with no target; `delayed_death_nodes` | 2, fixed |
| antilife d5 gi185 | Invigorate's target is chosen after payment, and Birds is tapped for the mana, so there is no pump target | 2, open (target timing) |
| fivecolour2hg d5 gi10 | the applier has no Garth One-Eye log line (the `MTG_GARTH_ORDERED` site) | 2 (log mirror), fixed |

## Payment findings (every payment difference seen)

1. **The applier paid for target-less casts** (Swords to Plowshares, Searing Blaze, Searing Blood): about 8 d0 phases and 2 searched. The executor's `CastSpellFromHand` refuses before paying. **Fixed in `apply_one`** with the executor's own finders, in its order (CR 601.2c). Smoke D/E: the class is gone from the lever phases, and all 9 affected games are back on GT with the lever ON (burn gi366's `delayed_death_nodes` difference went with it).
2. **Scenario over-tap** (seed 1, T5, Two-Headed Hellkite + Deathrite, searched, depth 7): the applier tapped Breeding Pool and left {W}{U}{R}{G} floating, where the executor tapped nothing extra. 1 phase; the scenario still passes. **Not fixed.** It is the first item for step 3's payment review, and the mana oracle should be pointed at it.
3. **d0 land timing:** the executor casts before its d0 land drop, so different sources are tapped (creature_giving 61, th 4, mazesend 2; for example Amulet of Vigor before Maze's End). Kind 1; neither payment is illegal.
4. **The executor drops payable casts** (Life from the Loam and others in gods): kind 3, executor wrong.
5. **Depletion lands at 0 counters:** the applier sacrifices, the executor keeps; kind 3 (the applier follows the card).
6. Donate / Illusions of Grandeur (3 phases) is the d0 second pass, not a payment error.

The mana oracle (`MTG_MANA_ORACLE`) audits the plan before the apply, so it cannot tell the two appliers apart and was not run for this. To audit the one applier's payments, step 3 needs an oracle check after the apply (the actual taps against the plan's mana), which keeps the oracle separate as the USER asked.

## Kind-4 list (executor-only actions the applier must gain), with size estimates

| item | where it shows | estimate |
|---|---|---|
| d0 second pass / M2 fixpoint (re-entering `TakeTurn` after the first pass to cast newly castable cards) | 834 d0 games, net -143 turns (the second pass helps) | 1.5-3 days: either a searched second solve after the apply or a fold into the d0 runner |
| Cyclone surplus cycling (cycles spare cyclers beyond the plan) | 235 + 9 d0 games, +1,234 turns slower without it | 1-1.5 days |
| Fluctuator cycling draw loop | 106 + 76 d0 games | shares the cycling port: +0.5 day |
| Treefolk Generous Ent forestcycling | 56 d0 games | 0.5 day (same family) |
| Invigorate-type target timing (target chosen before payment) | 1 searched | 0.5 day |

## Revised estimate

Still **about 14-20 days** for the whole refactor. Step 2 confirmed the census forecast: the kind-2 work is small (two fixes landed here, one open), and no rules class appeared. The kind-4 ports dominate what is left, the d0 second pass most of all. The lower half of the range is plausible if the second pass becomes a searched re-solve rather than a port of the executor's loop.

## What step 3 needs

1. **Breakpoint, continuation and combo plans** (`bp` / `cont` / `combo` verdicts: about 11k searched and 49k d0 first-entry phases), plus pinned breakpoint choices and recorded-continuation replay (8k searched). The applier already has the breakpoint machinery for search; the lever must hand it the real state and a real breakpoint resolver.
2. **The d0 second pass**, the largest kind-4 item, and the main reason d0 loses with the lever ON (390 slower vs 57 faster in C2).
3. **The cycling ports** (Cyclone, Fluctuator, Treefolk).
4. **The open kind-2 item:** Invigorate target timing.
5. **Payment:** the scenario over-tap (finding 2), and an oracle audit after the apply.
6. Rollouts and bottoming trials are still on the executor (the `scope` verdict). They are not in step 2's scope.

## Files

- `src/ai/AIEngine.cpp` (lever, verdicts, `CopyApplyIsolation`, census `one` / `full_ne`)
- `src/ai/TurnSolver.cpp` / `.h` (`ApplyReachesContinuation`, the stop hooks, the step-2b fixes)
- `src/ai/OneApplyStateDiff.inc` (generated member-wise GameState diff)
- `logs/one-applier/step2_moves.py`, `step2-moves-lever-on.txt` (C2 vs the B2 census), `step2-moves-by-deck.txt`, `step2-moves-lever-on-fixed.txt` (E vs the D census)
