# Treasure Hunt cast order: current-list proposal (2026-12-29)

**Status:** complete draft for USER review; the cast portion is implemented
behind default-OFF `MTG_TH_CAST_ORDER` for measurement. The full action
order has not been validated or approved.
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

The land drop remains a separate search decision. The USER-reviewed rule
holds it until after Treasure Hunt or Throes when those can be cast without
it. The depth-zero held-drop replay and provider hook mentioned as pending
in the October draft are now implemented (`MTG_DRAW_HELD_DROP_REPLAY`,
`TreasureHuntProvider::LandDropAfterDrawEngine`). The cast arm does not
change either rule. When the proposed full cast order cannot be paid,
the existing payable-order fallback may choose another legal order;
the table is the preferred order, not a ban on those casts.

The depth-zero hold hook currently recognizes a payable Treasure Hunt,
but not a Throes-only hand. The searched strict-flood gate handles
Throes at depth above zero. Extend the depth-zero hook before calling
the full land-and-cast action order implemented.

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
show the arm ran, but no slower game needs an exact-depth replay. The USER's
full-order review, focused ordering/fallback checks and an oracle census
remain before adoption.

The separate payable-Throes depth-zero held-drop hook passed its
focused scenario (39 assertions). A later four-arm 300-standard /
150-2HG pilot compared inherited, held-drop, cast-order and both.
Every paired win turn tied. The held-drop arm's wins files were
byte-identical to inherited in all nine blocks, so the sample did not
exercise a play change from that hook. The cast-order arm changed play
digests with no win-turn change; its CPU ratios were 1.013 / 0.976.
The combined arm's CPU ratios were 1.026 / 0.940. Both trial levers
stay default OFF pending USER review and the remaining focused and
oracle checks.


## Current-list name audit (2026-12-29)

The current main-deck land names covered by the land-drop row are **Reliquary Tower**, **Island**, **Saprazzan Skerry**, **Sandstone Needle**, **Cascade Bluffs**, **Fiery Islet**, **Temple of Epiphany**, **Frostboil Snarl**, **Steam Vents**, **Ferrous Lake**, **Lonely Sandbar**, **Forgotten Cave**, **Thundering Falls**, **Remote Isle**. Cycling lands retain their separate cycling actions; the land drop remains a distinct choice.
