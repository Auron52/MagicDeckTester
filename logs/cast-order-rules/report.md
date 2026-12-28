# Cast-order rules (a)(b)(c)(e) + AA Wild Growth first + (d) diagnosis -- report (2026-12-28)

Branch `wip/cast-order-rules-20261228` (worktree `.claude/worktrees/cast-order-rules`), base origin/phase-1-2-deck-analyzer
1c03cf1c4. Scratch: `/workspaces/MagicDeckTester/build/scratch/cast-order-rules/`. Engine binary for every measurement:
`mtg.ab` = the branch Release build of e4fcc281e (`MTG_PGO=0`).

COMMITS_PLACEHOLDER

## 1. What was implemented

* `TurnSolver::ApplyManaCastOrderRules` (src/ai/TurnSolver.cpp), one deterministic permutation of the plan's own casts,
  run first in `ApplyPayableCastOrder` (src/ai/ManaPayment.cpp), i.e. before the payable-order decider
  (`PayableCastOrderCoreImpl`). No search, no fallback of its own; the decider still runs after it exactly as before.
  Flag `MTG_CAST_ORDER_RULES` (heurarm `CAST_ORDER_RULES`, DEFAULT ON; =0 -> byte-identical to the base). Keyed on card
  data only:
  * (a) grow the count before tapping it: creature casts a count-scaled dork counts (`ScaledDorkCountsCard`) go to the
    front, cheapest first, when such a dork can tap this turn (board, untapped and able to tap; or cast with haste).
  * (c) a `land_tap_bonus` cast (Gauntlet of Power, Vernal Bloom, Mirari's Wake) goes to the front when an untapped land
    of ours matches the bonus.
  * (b) a same-turn reducer (`CountSameTurnReducers`: subtype / colour / chosen type / buyback / Anvil) goes just before
    the first earlier cast it discounts; it does not pass a ritual or a reducer that discounts it back.
  * (e) an X spell goes just after the last same-turn producer cast (`rock_mana`). RULE_E_PLACEHOLDER
* `AaWildGrowthFirst` (src/ai/DecisionProviders.cpp, top of `AccomplishedAlchemistProvider::ArrangeCastOrder`), flag
  `MTG_AA_WG_FIRST` (heurarm `AA_WG_FIRST`, DEFAULT ON). When the AA list puts Utopia Sprawl before a plain land Aura
  (Wild Growth): Wild Growth moves ahead of Sprawl when that order pays sequentially (`OrderPaysSequentially`, the chain
  "Wild Growth, then Sprawl on a still-untapped host"); if it does not pay and the Sprawl-first order does, Sprawl stays
  first (the USER's two-condition fallback: the Sprawl colour is needed AND the chain cannot be afforded); if neither
  pays, Wild Growth first. The USER's words are in the code comment.
* Diagnostics (default off, no play effect): `MTG_CAST_ORDER_RULES_STATS` (moves per rule, strict-rank conflicts per
  provider, the both-Auras census), `MTG_AA_WG_FIRST_STATS`, `MTG_ORDER_INVENTORY` (every order-moving stage, per provider,
  with before -> after), `MTG_PO_TRACE` (the decider's outcome per call).

## 2. Census cases (single-game repros, `MTG_MANA_ORACLE=3`, rules off vs on, same binary)

| case | rule that moves | APPLY-DROP-ORDER off -> on |
|---|---|---|
| Elves 7310004 gi3 T3 | (a) | 2 -> 0 |
| Elves 7310007 gi6 T3 | (a) | 5 -> 0 (the (e) board is no longer reached at this base; see (e)) |
| Elves 7310018 gi17 T3 | (a) | 8 -> 0 |
| Elves 7310023 gi22 T3 | (a) | 1 -> 0 |
| Elves 7310026 gi25 T3 | (a) | 1 -> 0 |
| Selesnya 7310009 gi8 T3 | (a) | 1 -> 0 |
| Selesnya 7310038 gi37 T3 | (a) | 2 -> 0 (the game diverges earlier with the rules on) |
| Walls 7310019 gi18 T3 | (a) | 14 -> 0 |
| Buyback 7310012 gi11 T4 | (b) Memory Crystal | 2 -> 0 |
| Beasts 7310032 gi31 T4 | (b) Urza's Incubator | 2 -> 0 |
| Shades 7310014 gi13 T5 | (c) Gauntlet of Power | 18 -> 0 |
| Cyclone 7310040 / 7310002 / 7310013 | none ((d), not implemented) | unchanged |

Outputs: `build/scratch/cast-order-rules/rep/<Deck>-<seed>-{off,on}.txt`.

## 3. Census of the affected decks (`scripts/mana_oracle.py`, seed 7310001, rules off vs on)

* Light (elves, selesnya, beasts, cyclone, stompy, wellwisher; 40 games): APPLY-DROP-ORDER elves 17 -> 0, selesnya 3 -> 0,
  beasts 2 -> 0, cyclone 8 -> 8 ((d)). Reports `logs/mana_oracle/cor-light-{off,on}`.
  NEW: elves APPLY-DROP 0 -> 21, ELVES_7310033_PLACEHOLDER Also selesnya PHANTOM 9 -> 13, elves ORACLE-GAP +1 (game drift).
* Heavy (buyback, shades, walls, hydras, accomplished_alchemist; 20 games): APPLY-DROP-ORDER 34 -> 0 (buyback 2, shades 18,
  walls 14), PHANTOM 129 -> 53 (shades 90 -> 15), no new class, no new APPLY-DROP. AA identical in every class.
  Reports `logs/mana_oracle/cor-heavy-{off,on}`.

## 4. Play A/B (ONE pooled `mtg --batch`, 25 decks x 300 games per arm, seed 7340001, play settings, `MTG_PGO=0`)

`build/scratch/cast-order-rules/ab1.cmp.txt`. Arms: rules + AA-WG-first both off vs both on (per-job heurarm flags).

| deck | faster | slower | net turns | units | cpu | digest |
|---|---|---|---|---|---|---|
| elves | 4 | 0 | -4 | +2.37% | -0.06% | moved |
| selesnya_lifegain | 3 | 0 | -3 | -1.81% | -3.50% | moved |
| shades | 1 | 0 | -1 | -1.91% | -3.49% | moved |
| accomplished_alchemist | 0 | 0 | 0 | +0.06% | -0.56% | moved |
| beasts | 0 | 0 | 0 | -0.01% | -1.73% | moved |
| buyback | 0 | 0 | 0 | +0.18% | +1.48% | moved |
| dragonstorm | 0 | 0 | 0 | +0.03% | -0.22% | moved |
| panglacial_ramp | 0 | 0 | 0 | +0.01% | -3.22% | moved |
| stompy_surprise | 0 | 0 | 0 | +0.01% | -0.47% | moved |
| walls | 0 | 0 | 0 | +0.67% | -1.25% | moved |
| 15 other decks | 0 | 0 | 0 | 0.00% | (noise) | identical |
| **TOTAL** | **8** | **0** | **-8** | **+0.03%** | **-0.66%** | |

**Slower-game recovery:** there are NO slower games, so the d8 b0 replay set is empty (`d8.gen.txt`: 0 jobs).

## 5. Does the decider's fallback run less? (USER ruling 1) -- `MTG_PAYABLE_ORDER_STATS` + `MTG_ORDER_INVENTORY`

8 decks (elves, shades, walls, beasts, buyback, selesnya, wellwisher, hydras) x 30 games, seed 7360001, one process per arm
(`build/scratch/cast-order-rules/po2_{off,enf,short}.err`). Apply site of the payable-order decider, plus the
order-moving picks of every existing order search:

| arm | decider entered | default order pays | perm rescue | hoist rescue | unlock-order picks | all fallback picks | rule moves |
|---|---|---|---|---|---|---|---|
| rules off | 379,480 | 313,154 | 23,747 | 26 | 6,260 | 30,033 | 0 |
| rules ENFORCED (e4fcc281e) | 379,492 | 311,017 | 24,702 (+4%) | 1,083 (x42) | 382 | 26,167 | 43,068 |
| rules ONLY-SHORT (7c33dcc11 default) | 379,613 | 313,240 | 23,669 (-0.3%) | 26 | 382 | 24,077 (-20%) | 12,300 |

* The decider is ENTERED as often in every arm (its domain test reads the plan, not the order). What changes is how often
  its fallback has to move an order.
* ENFORCED: the unlock-order searches almost vanish (6,260 -> 382: rule (b) puts Beasts' reducers first, so
  `unlock:spell-reducer` 5,070 -> 0 and `unlock:devotion` 873 -> 130), but the decider's own rescues GROW. Rule (c) moved an
  amplifier ahead of the cast that pays for it, and the decider put it back: Shades "Dark Ritual, Gauntlet -> Gauntlet,
  Dark Ritual" x783, then the decider "Gauntlet, Dark Ritual -> Dark Ritual, Gauntlet" x653; "Sol Ring, Crypt Ghast"
  x301 then reverted x175; Hydras "Nature's Lore, Vernal Bloom -> Vernal Bloom, Nature's Lore" x482, then reverted
  (maker/reveal hoist) x482.
* ONLY-SHORT keeps the unlock-order saving and removes the churn: fallback picks -20% overall, decider rescues back at the
  off level. 30,768 of the 43,068 enforced moves were on an order that already paid (kept-given a=12,890 c=3,986
  b=13,565).

BODY2_PLACEHOLDER

## 9. (d) "Seething Song before Curator / Brainstorm" -- diagnosis only (full text: `report-d.md`)

* **7310040 gi39 T4 -- a real ordering defect on an EVALUATED, unplayed plan; zero play impact.** (i) Not played: the
  game played Bluffs, Song, Ponder, Cyclone, cycle Street Wraith x2 and won T4. (ii) In the evaluated {Song, Curator,
  cycle} plan the generic rank puts Curator (tier 10) before Song (tier 15); the decider's walk pools Cascade Bluffs as one
  wild unit and cannot model the filter CONVERTING floating ritual red into {U}{U}, so both orders read unpayable, the
  given order is kept and Song is dropped. The plan is UNDER-valued (never over-valued). Song -> Cyclone -> cycle Curator
  is moot here: Song -> Ponder -> Cyclone -> cycle Wraith x2 was found and played and beats it.
  **Proposed (USER decision, not adopted):** the decider's walk credits a filter land converting one floating unit into
  two of its colours (a modelling fix, no new order or search). Alternative: turn the drafted Cyclone order
  (`MTG_CYCLONE_CAST_ORDER`, Song 60 before Curator 84, written and default OFF) ON -- a USER cast-order call.
  Oracle note: the 2-cast {Song, Curator} plan is flagged PHANTOM in the same run although Song-first pays it.
* **7310002 gi1 T4 -- benign.** The dropped Song's net mana is unspent by the plan; the realised board equals the smaller
  plan {Curator, cycle Wraith}, which is on the menu. Proposal (USER): generalise `MTG_SL_RITUAL_SPEND_PRUNE` into a sound
  dominance fold (refuse a plan holding a ritual whose float none of its casts spends).
* **7310013 gi12 T4 -- oracle false positive.** The plan declares no land drop and is unpayable in every order; the
  oracle's "payable order" uses Island#20 from hand (the drop of a different plan), most likely via a post-Brainstorm
  continuation (mechanism B). A PHANTOM, for the oracle owner.


## 7. Conflicts with a deck's own (hand-written) order -- every deck/card pair the ENFORCED rules placed against it

From `MTG_CAST_ORDER_RULES_STATS` over the ab1 A/B (counts are realised orders, 300 games per deck):

| deck (provider) | pair the rules placed first | x | whose order it overrides |
|---|---|---|---|
| Stompy Surprise | Priest of Titania before Sol Ring | 2895 | **USER list** (`MTG_STOMPY_ORDER`, 2026-10-14: [1] 1-drop elves, [2] Sol Ring, [3-4] scaling elves) -- rule (a) |
| Stompy Surprise | Elvish Archdruid before Sol Ring | 2454 | **USER list**, as above -- rule (a) |
| Panglacial Ramp | Mirari's Wake before Exploration | 562730 | **USER-approved list** (2026-12-26: "Technically Mirari's Wake before Exploration might make sense in some rare cases ... Usually you want the other order for cost reasons.") -- rule (c) |
| Beasts | Krosan Warchief before Kaheera (Packleader out) | 640 | Beasts provider rank 7 (agent fix 8e0f4e1f4, 2026-11-22: Kaheera first so a later Warchief enters 3/3 and Packleader draws) -- rule (b) |
| Beasts | Urza's Incubator before 13 Beasts (Krosan Warchief x68636, Questing Beast x7538, Herald of Ilharg x7329, ...) | -- | generic tier (creatures before artifacts) -- rule (b) |
| Shades | Gauntlet of Power before Dark Ritual / Sol Ring; Crypt Ghast / Nirkana Revenant before Sol Ring | 14438 / 2432 / 6640 / 2976 | generic tier (no Shades list) -- rules (c), (b) |
| Wellwisher Elves | the Elves ladder (`MTG_ELVES_CAST_ORDER`, ON for this deck, USER list) | -- | rule (a) reordered the ladder's own pay trials (3 unit tests); fixed by the CastOrderPin, see section 8 |

The Stompy, Panglacial and Beasts decks moved with net 0 turns in the A/B: the override bought them nothing.

