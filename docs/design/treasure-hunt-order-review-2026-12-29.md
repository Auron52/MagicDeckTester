# Treasure Hunt cast order: current-list proposal (2026-12-29)

**Status:** the USER reviewed the complete action list and clarified that
draw and land decisions can reopen at breakpoints. The cast portion is
implemented behind default-OFF `MTG_TH_CAST_ORDER` for measurement; the
full order has not yet been adopted.
This replaces the cast portion of the 2026-10-14 draft, whose land-drop
repair has since shipped separately.

The current main deck has 53 lands and exactly three distinct nonland cards:
four Treasure Hunt, two Land's Edge and one Throes of Chaos. Copies of a card
share a rank. All casts are in the deck's single main phase.

| Order | Action | Reason |
|---:|---|---|
| 1 | Cast Land's Edge from hand | Establish the land-discard damage outlet before a draw reveals more lands. |
| 2 | Cast Treasure Hunt from hand | Draw before committing four mana to Throes; choose the continuation using the new information. |
| 3 | Cast Throes of Chaos from hand | Cascade can then use the remaining library and mana after the cheaper draw. |
| 4 | Retrace Throes of Chaos | The engine already runs graveyard casts after hand casts. |
| 5 | Cycle or sacrifice a draw land | The existing dig gate spends surplus after casts. |
| 6 | Activate Land's Edge for damage | The existing main-phase model fires the outlet after casts and digs. |

The land drop remains a separate search decision. The USER's preferred
play draws before the land drop when payable, but also permits a land-first
static order because the draw breakpoint reconsiders the remaining drop.
The depth-zero held-drop replay and provider hook mentioned as pending
in the October draft are now implemented (`MTG_DRAW_HELD_DROP_REPLAY`,
`TreasureHuntProvider::LandDropAfterDrawEngine`). The cast arm does not
change either rule. When the proposed full cast order cannot be paid,
the existing payable-order fallback may choose another legal order;
the table is the preferred order, not a ban on those casts.

The shipped depth-zero hold hook recognizes a payable Treasure Hunt,
but not a Throes-only hand. The searched strict-flood gate handles
Throes at depth above zero. The separate trial below covers this gap.

An isolated current-source trial now exposes that missing depth-zero case
as `MTG_TH_HOLD_THROES`, default OFF. When no outlet or no-max-hand-size
permanent is out and Throes is payable without this turn's land, the hook
holds the drop until after the cast. A blue-starved Treasure Hunt does not
hide a payable Throes. The existing Treasure Hunt hold remains independent
of this flag.

The current static `--cast-order-report` prints a generic "land first"
line for this deck because Treasure Hunt is not classified as an ideal
cantrip. That line does not describe the provider's payable-draw hold
condition. The focused play check below must establish the actual land
timing; the report wording is a separate display gap.

Treasure Hunt and Throes are opaque breakpoint spells, so ranking alone
would do nothing. The proposed arm also opts this provider into
`OrderOpaqueCastsByRank` in both apply paths. The October probes found
one known clairvoyant Throes-first win that the blind Treasure Hunt-first
order may lose; it is a search-order tradeoff to measure, not a proven
dominance claim. No generic cast-order rule is part of this proposal.

**Validation before approval:** focused order and payable-fallback cases;
paired held-out standard and 2HG games with the shipped profile and
sidecars; depth-8/unlimited replay of every slower game; CPU and work-unit
comparison; and the oracle census for this deck. Keep the arm OFF until
the exact list and measured tradeoffs have been reviewed by the USER.

A first 200-pair standard / 200-pair 2HG pilot at shipped depth 5 / 40 ms
found no win-turn differences in either format. Twenty same-turn digests
changed in each. An independent 1,000-standard / 500-2HG paired run found
no standard win-turn changes and one faster / one slower 2HG game; work
and CPU changed less than half a percent. The slower game recovers at
exact depth 8 with unlimited budget; the faster game also ties there.
Both shipped-setting differences start with earlier searched land/plan
choices. That older trial predated the landed batch-11 continuation
repair. The default-OFF arm is now present in the current CAST source. Its
disjoint 1,000-standard / 500-2HG paired check in
`build/scratch/treasure-hunt-order-current-20261229/` tied every win turn in
both formats. Work units were 0.3% lower in standard and 0.6% lower in 2HG;
measured CPU was 0.7% and 3.3% lower, respectively. Different play digests
show the arm ran, but no slower game needs an exact-depth replay. At that
point, full USER review, focused ordering/fallback checks and an oracle
census remained before adoption.

### Current-source combined depth-zero trial (2026-12-30)

The isolated branch `wip/treasure-hunt-current-20261230` stages both the
opaque cast order and the Throes-only held-drop extension, each default OFF.
The current-source Release build passed. On fresh paired seeds with both
flags OFF versus both ON, an unwon game counts as turn 9 after the eight-turn
horizon:

| Format | Pairs | Faster / slower | Net win turns | CPU ON / OFF |
|---|---:|---:|---:|---:|
| Standard | 1,000 | 20 / 6 | -26 | 0.878 |
| 2HG | 500 | 9 / 2 | -11 | 1.000 |

All eight slower seeds tied their OFF win turn in paired depth-8,
unlimited-budget replays; two of those exact pairs differed in their
same-turn play digest. The ON arm's 20-game mana-oracle census reported
MISS=0 and ORACLE-GAP=0 across 136 decisions and 2,390 plans; it found 54
DROP-COVERED entries, all backed by another menu entry with the same
actions. Artifacts are under `build/scratch/treasure-hunt-current/`, and
the oracle report is `logs/mana_oracle/th-reviewed-20261230/report.md` in
the trial worktree. The freshly built `mtg-test` passed all five Treasure
Hunt cases (262 assertions) and both held-drop cases (162 assertions).
These measurements do not yet adopt either default; the shipped-setting
combined check and regression gate remain.


## Current-list name audit (2026-12-29)

The current main-deck land names covered by the land-drop row are **Reliquary Tower**, **Island**, **Saprazzan Skerry**, **Sandstone Needle**, **Cascade Bluffs**, **Fiery Islet**, **Temple of Epiphany**, **Frostboil Snarl**, **Steam Vents**, **Ferrous Lake**, **Lonely Sandbar**, **Forgotten Cave**, **Thundering Falls**, **Remote Isle**. Cycling lands retain their separate cycling actions; the land drop remains a distinct choice.
