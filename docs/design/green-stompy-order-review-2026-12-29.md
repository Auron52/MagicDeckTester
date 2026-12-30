# Green Stompy: complete action-order draft

**Status (2026-12-30):** The USER approved this complete order. Paired
standard and 2HG held-out validation passed with no slower game; it is DEFAULT ON,
with `MTG_GREEN_STOMPY_FULL_ORDER=0` restoring the prior order. The scoped
smoke and regression gate has been accepted. It covers all eighteen nonland names in the current list,
both lands, and the available activated actions. The previously reviewed
rule that Overwhelming Stampede follows creatures and Rancor remains in
force. Wild Growth precedes Utopia Sprawl, as the USER requested.

| Position | Action | Reason and condition |
|---:|---|---|
| Land | Play Forest or Mosswort Bridge | Play a Forest before a land Aura if no Forest is already a legal host, or before a cast it funds. If Exploration is already payable, prefer it before the drop to leave both land plays available. Bridge enters tapped and its hideaway choice remains searched; prefer a Forest when the immediate mana or Aura host matters. The search may hold a land when the drop is not useful. |
| 1 | Cast Exploration | Give this turn an additional land drop. A land needed to pay for Exploration moves before it. |
| 2 | Cast Wild Growth | One-mana acceleration on a searched land host; prefer it to Utopia Sprawl when both are otherwise equivalent. |
| 3 | Cast Utopia Sprawl | One-mana acceleration on a Forest. The chosen colour stays searched under the existing mono-green fold; move it ahead of Wild Growth if only its mana unlocks the intended line. |
| 4 | Cast Arbor Elf | Start the untap engine. Its activation can exploit an enchanted Forest once it is able to tap. |
| 5 | Cast Lightning Greaves | Make haste and protection available for a later creature. Equipping is a separate action below. |
| 6 | Cast Garruk, Caller of Beasts | Prefer an early +1 draw or -3 creature deployment before the later bodies if Garruk is payable. Its loyalty action remains searched. |
| 7 | Cast Forgotten Ancient | Its counters grow from subsequent spells, so establish it before other casts in the same plan. |
| 8 | Cast Kalonian Tusker | First ordinary two-mana body. |
| 9 | Cast Kitchen Finks | Next small body; its life gain and persist resolve normally. |
| 10 | Cast Leatherback Baloth | Efficient three-mana body. |
| 11 | Cast Thrun, the Last Troll | Four-mana body. Regeneration has no relevant target against the passive goldfish. |
| 12 | Cast Primordial Hydra | Choose X through the existing search. Earlier deployment gives it more upkeeps to double. |
| 13 | Cast Gigantosaurus | Large body raises the greatest-power value for Stampede. |
| 14 | Cast Primalcrux | Its live power reads green devotion after all relevant permanents enter. Put it before Stampede. |
| 15 | Cast Silvos, Rogue Elemental | Another large body before Stampede. Regeneration is inert in the goldfish. |
| 16 | Cast Indrik Stomphowler | Its mandatory artifact/enchantment target remains searched; defer it until earlier owned permanents have done their work when that is useful. Move it earlier when the chosen target unlocks a line. |
| 17 | Cast Rancor | Attach to a legal creature after the desired body is present; the host stays searched. It increases power before Stampede. Move it earlier when the existing creature attacks this turn and a later body is not affordable. |
| 18 | Cast Overwhelming Stampede | Last cast in the same main after creatures and Rancor, preserving the USER-reviewed rule that it reads the greatest final power and pumps creatures already present. |

**Activated actions.** Tap Arbor Elf to untap the selected Forest when
its mana funds a later cast; the payment search decides the tap and
host. Equip Lightning Greaves after the chosen creature enters and
before combat when haste matters; its target stays searched. At upkeep,
Forgotten Ancient's searched counter move happens before Primordial
Hydra's doubling when the chosen transfer would raise its counters.
Garruk's +1 reveal, -3 put-a-creature, and -7 emblem are alternative loyalty
actions; take a chosen +1 or -3 before a later cast or draw continuation
that uses its result. The emblem's free creature casts follow the
creature slots where applicable. Mosswort Bridge's free-play activation
stays after other activations once ten power makes it legal, as already
reviewed; its hidden card and subsequent play remain searched.

**Implementation points.** The numeric
positions are preferred sequencing of selected actions, not a command
to cast every payable card. The land, Garruk, Bridge, equip, and Elf
exceptions above must be represented in a complete implementation.
After approval, test the realised action order and run paired standard
and 2HG batches, with depth-8/unlimited replay of every slower game.

## Paired pilot (2026-12-30)

With the full-order flag on versus off on identical seeds, 300 standard
and 150 2HG games had **zero changed win turns**. Work was 1.0015x in
both formats; CPU was 1.0023x standard and 0.9813x 2HG. The disjoint
1,000-standard/500-2HG held-out check tied **every win turn** in both
formats. Work was 1.0036x standard and 1.0126x 2HG; CPU was 0.9481x
standard and 0.9555x 2HG. No slower game needs an exact replay. The
USER-approved order was then advanced to the scoped gate below.

## Scoped gate and exact slow-game replay (2026-12-30)

Against the prior committed ground truth, the scoped smoke and regression
batch changed Green Stompy play digests without changing any searched win
turn. Its regression depth-zero row had two turn-4-to-turn-5 games (seed
2002, game indices 335 and 947), with no slower depth-zero smoke game.
Both slower games tied at turn 4 with the order off and on when replayed
at depth 8 with no budget limit. The approved rank can therefore become
the default without a persistent search regression. The disjoint paired
pilot and held-out sets above also had no changed win turns.

The joint Green Stompy and Sea Creatures gate passed 860 scenario checks,
1163 strict viewer references with zero play drift or enumeration gap, and
both required-beat references. Smoke and regression ground truth were
accepted only for the four affected deck keys; `check_gt_logs.py` reported
1948 consistent logs, zero stale and zero missing.
