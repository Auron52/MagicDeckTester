# The greedy chooser's hard-coded turn-6 horizon (a cross-deck d0 / playout defect)

Status: levers BUILT, DEFAULT OFF, held-out A/B pending (Claude, branch `wip/cg-orchard-claude`, 2026-12-13). Every
adoption here is the USER's call: these are greedy-policy changes beyond the search horizon (a permitted greedy site),
so they earn adoption only through a held-out A/B, and they move every deck's d0 play.

## The defect

`TurnSolver.cpp` `ExpectedAttacks(state)` estimates how many attacks a creature placed now will make before the game
ends:

```
int remaining = 6 - state.turn_number + 1;
return std::max(1, std::min(remaining, 5));
```

`EvalCard`'s creature branch then credits `power x attacks x DMG`, one attack fewer without haste. From turn 6 on
`ExpectedAttacks` is 1, so **every non-haste creature scores 0**. The greedy chooser (`TurnSolver::Solve`: the depth-0
runner and every horizon playout) ranks a subset by the sum of its actions' evals and breaks an equal rank toward the
SMALLER action mask. A 0-eval cast therefore beats only "do nothing" (-1); beside any other positive action it ties
the same subset without the cast, and the smaller mask drops it.

Consumers of `ExpectedAttacks`: `EvalCard` (creatures, the mana-dork ramp credit, token spells under
`MTG_EVAL_CAST_TOKENS`), `EatenBodyValue` (bodies a payment eats), and a few attack projections. The searched host
also sorts its plans by the same evals (an ordering, not a pick), so searched play sees a leaf-value bias rather than a
root mis-pick.

## Why the horizon is hard-coded (root cause)

`git log -S` traces the constant to the first TurnSolver commit, a88e7096f (2026-06-02, "Replace greedy spell selection
with exhaustive TurnSolver subset enumeration"): *"Creatures: power * ExpectedAttacks * 100, where ExpectedAttacks
decreases with turn number (5 on turn 1, 1 on turn 5+) so late creatures are valued below burn."* It was a tempo
heuristic written for the aggro/burn decks of that time, with an assumed 6-turn game. It was never revisited. It has
been noticed three times since, each time out of scope:
- `docs/design/analysis-Keep Mana.md` (d0's blind spot: Eldrazi skipped late; "Generic late-turn creature value
  (`ExpectedAttacks` fixed at turn 6, ignores max_turns): a cross-deck generic issue; out of scope").
- `docs/design/boars-greedy-self-haste.md` (2HG d0 gi39 / gi388: a summoning-sick creature at `power x
  (ExpectedAttacks - 1) = 0` tied a smaller subset and was not cast).
- `docs/design/creature-giving-orchard-slowdown.md` ("Why the d0 rows lose games with the holds OFF"): CG d0 gi53 T6
  `{Forbidden Orchard} rank=2` chosen over `{Massacre Wurm; Forbidden Orchard} rank=2`; gi730 / gi913 the same with
  Hunted Phantasm; and with no Orchard at all, gi53 T7 drops Phantasm beside Enlightened Tutor (MAIN has this too).

The assumption the constant encodes is false whenever the subset under evaluation does not win this turn: the game then
goes on at least one more turn, so a creature cast now attacks at least once. Decks that win late (Creature Giving,
Keep Mana, control lists) live entirely past turn 6.

## The levers (all DEFAULT OFF; per-job manifest `flags` overridable, `src/ai/HeuristicArm.h`)

| lever | what it changes | scope |
|---|---|---|
| `MTG_GREEDY_HORIZON_FLOOR` | **the principled fix**: `ExpectedAttacks` never returns less than 2 (this turn + the next), because a plan that does not win now leaves a game that continues. Non-haste creatures keep one attack, haste creatures two, dorks / eaten bodies their next-turn value. | every `ExpectedAttacks` consumer, every deck |
| `MTG_GREEDY_CREATURE_ATTACK_FLOOR` (B) | `EvalCard` credits a cast creature at least one attack (`power x DMG`). Narrower than the horizon floor: creatures only. | every deck's creature evals |
| `MTG_GREEDY_TIE_CASTS_MORE` (A) | in `Solve`'s argmax, an equal-rank subset that casts more beats the smaller mask. | greedy argmax ties, every deck |
| `MTG_GREEDY_SWEEP_DRAIN_PROJ` (C) | `Solve`'s this-turn win projection credits an ETB opposing-creature sweep (`etb_opp_creatures_debuff`) x the death-drain watchers (`opp_dies_life_loss`), the `SacTutorBurstScorer` model. | decks holding Massacre Wurm (the only card with the param) |

None removes an option or changes what the search can find; they change the greedy policy beyond the horizon and the
evals the searched host orders by. Adoption bar: held-out A/B per deck that moves, net <= 0 on every deck.

## Measurements

### Creature Giving d0, one pooled batch (2026-12-13, `build/scratch/claude-cg-orchard/g/lv`, arm CGF7d = 3d54dce98)

Levers per job (manifest `flags`), holds OFF. The levers-off rows are byte-identical to CGF6 (57b81e3b0) on every
row run (smoke d0 / d3 / d5 / 2HG d5, regression d0, held-out d0), so the build is inert when off.
Rows: smoke d0 s1001 (1000 games), regression d0 s2002 (1000), HELD-OUT d0 s7007 (1000). slower / faster / summed
turns (unwon = 99), unwon counts:

| arm vs levers-off | smoke d0 | regression d0 | held-out d0 s7007 |
|---|---|---|---|
| A `TIE_CASTS_MORE` | 1 / 9 / -552, 23 -> 17 | 0 / 13 / -739, 22 -> 14 | **0 / 13 / -376, 18 -> 14** |
| B `CREATURE_ATTACK_FLOOR` | 3 / 10 / -642, 23 -> 16 | 1 / 21 / -748, 22 -> 14 | 4 / 19 / -378, 18 -> 14 |
| C `SWEEP_DRAIN_PROJ` | 0 / 3 / -187, 23 -> 21 | 0 / 11 / -197, 22 -> 20 | 0 / 6 / -8, 18 -> 18 |
| H `HORIZON_FLOOR` | 3 / 10 / -642, 23 -> 16 | 1 / 20 / -747, 22 -> 14 | 4 / 19 / -378, 18 -> 14 |
| A+B+C | 4 / 11 / -642 | 1 / 21 / -748 | 4 / 19 / -378 |
| H+A+C | 4 / 11 / -642 | 1 / 20 / -747 | 4 / 19 / -378 |

Against MAIN (b1fec9f78, which has the same tie defect but no Orchard bare tap): levers off +474 / +758 / +392
(unwon 18->23, 14->22, 14->18); A -78 / +19 / +16 (unwon back to MAIN's); B and H -168 / +10 / +14. About 20 slower
games per 1000 remain against MAIN with every lever: that residue is the d0 bare Orchard tap itself, which the
sibling's MTG_GREEDY_ORCHARD_PROMOTE (wip/orchard-recover-claude) and the hold switches address.

Reading: A is the cleanest (no slower game on the held-out row); B and H are equivalent here (every CG creature is
non-haste, so the creature floor and the horizon floor coincide) and gain a little more but cost 4 slower held-out
games; C alone is small (it fires only on Massacre Wurm turns) and adds nothing on top of A or B. These are CG
results only. Every lever moves every deck's d0 play, so adoption needs a held-out cross-deck d0 A/B (not yet run)
and the USER's decision.
