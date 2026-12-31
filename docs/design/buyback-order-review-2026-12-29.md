# Buyback: complete current-list action order for review

**Status (2026-12-30):** The USER approved this complete order; a deck-only
default-OFF implementation is staged. Held-out play improves on average but
has 20 slower games, so line review and exact replays remain. The current
60-card list has ten distinct nonland names. This table orders selected
actions within a turn; it does not require casting a card merely because
the card is payable. The provider's existing search of buyback, convoke,
Brainstorm put-backs, Anvil imprint, fetches and land bounce remains in
place.

| Position | Action | Reason and condition |
|---:|---|---|
| Land | Play a land | Prefer the land first when it supplies this turn's spell or a Forest host for Sprawl. The searched plan may hold the drop or use Brainstorm first to see more choices. If Exploration is already payable and a second land is in hand, it may precede the first drop. |
| 1 | Cast Exploration | Makes an additional land drop possible this turn. Prefer it before Sprawl on turn one when a second land is ready. |
| 2 | Cast Utopia Sprawl | Develops a Forest host and can provide mana immediately when another source pays for it. It may precede Exploration when it is net-zero on an untapped host and no additional land is available for Exploration. Keep the searched host and colour choices. |
| 3 | Cast Birds of Paradise | Development for a later turn; summoning sickness makes it less urgent than Exploration or Sprawl this turn. |
| 4 | Cast Memory Crystal | Reduces buyback costs before a bought-back spell. |
| 5 | Cast Semblance Anvil | Its imprint may reduce the later instant casts; the imprint choice remains searched. |
| 6 | Cast Brainstorm | Draw three and choose two put-backs; reopen the plan for drawn cards. After an instant-imprinting Anvil, Brainstorm can cost less. |
| 7 | Cast Sprout Swarm, with or without buyback | Make a token after reducers are online. Convoke and repeated bought-back casts are separate searched choices. Do not impose a once-per-turn limit. |
| 8 | Cast Whispers of the Muse, with or without buyback | Draw after the immediate token setup when both compete for mana; its draw opens a new planning breakpoint. |
| 9 | Cast Capsize, with or without buyback | The autonomous goldfish currently suppresses this cast except for the Anvil-reimprint case. Keep its full target choice in human play. |
| 10 | Cast Spell Burst, with or without buyback | The passive opponent casts no spell, so the autonomous goldfish currently omits it. Keep the self-counter and buyback options in human play. |

Activate Windswept Heath or Polluted Delta when a fetched land is needed
for mana or a Sprawl host; the search chooses the target. A Simic Growth
Chamber entry uses the provider's reviewed bounce rule. Mana taps occur
when paying costs, not at a fixed card rank. The two cards excluded from
autonomous casting still occupy distinct trailing positions so the full
current list can be reviewed.

The USER's correction limits spell-position switching within the preferred
order to Exploration and Utopia Sprawl. Birds follows both. A draw
breakpoint still makes newly drawn actions available for a new plan.
The trial bypasses the older `MTG_BUYBACK_BIRDS_OVER_SPRAWL` cast prune:
that rule could remove Sprawl when its host pays for it, even though this
approved order puts Sprawl ahead of Birds. The control arm keeps the prune.
The approved positions include Memory Crystal before Semblance Anvil and
Sprout Swarm before Whispers. Stage a
Buyback-only default-OFF order, pin payable and draw-breakpoint cases,
and measure paired standard and 2HG play with exact slower-game replays.


## Current-list name audit (2026-12-29)

The current main-deck land names covered by the land-drop row are **Simic Growth Chamber**, **Island**, **Breeding Pool**, **Forest**, **Windswept Heath**, and **Polluted Delta**. The land drop, fetch activation, and Growth Chamber bounce remain separate actions under the existing deck rules.

## Paired pilot (2026-12-30)

With the approved order on versus off on identical seeds, 300 standard
games had 11 earlier and 7 later wins, saving four net turns. The 150
2HG games had 5 earlier and 1 later wins, saving six net turns. Work and
CPU ratios (on/off) were 0.9529/0.9939 in standard and 1.0503/1.0311
in 2HG. The eight slower pilot games were sent to higher-budget replay,
and a disjoint 1,000-standard/500-2HG held-out check followed. The
trial remains default off pending review of the slower lines.

At 4× the shipped budget (80 ms), four standard and the one 2HG pilot
slowdown still lose a turn; the other three standard slowdowns tie.
A 16× run completed its four standard control games, but the 2HG
control game remained unfinished after more than fifteen minutes and
was stopped so the queued Walls build and Buyback turn traces could
proceed. No 16× paired verdict is claimed. The five persistent 4×
games have shipped-budget turn-by-turn traces for line review.

The disjoint 1,000-standard/500-2HG held-out set saved 22 net turns in
standard (28 faster, 15 slower) and eight in 2HG (13 faster, five
slower). Work fell to 0.9784x / 0.9806x, and CPU to 0.9692x /
0.9781x. The 20 slower games require line review and exact-depth
classification before this order can become the default.

An attempted non-clairvoyant exact replay of standard pilot game 290
(`seed=13503291`, depth 8, unlimited budget, order OFF) did not finish
after 15 minutes of single-worker CPU on 2026-12-30. It was stopped
without a verdict; no ON arm was run. This is not evidence that the
slowdown is clairvoyance. Future classification needs a narrower turn
scenario or a bounded-depth trace before another unlimited whole-game
replay.

A five-game non-clairvoyant shipped-depth batch for the persistent pilot
slowdowns was also stopped on 2026-12-30 after five minutes with no
completed game. No paired non-clairvoyant verdict is claimed. The
shipped-depth traces point to Brainstorm, fetch, and reducer timing as
the first divergences; a bounded turn scenario is preferable to another
whole-game replay for classifying these cases.

The five shipped-depth pilot traces identify distinct first choices:

| Case | Control first useful line | Reviewed-order line | Win turns |
|---|---|---|---|
| Standard 14 | Brainstorm, then a fetched land, Whispers, and Birds | Birds before Brainstorm; the same draw cannot fund Whispers that turn | 7 / 8 |
| Standard 82 | Forest, Sprawl, Memory Crystal | Sprawl, Brainstorm, then a fetched land | 5 / 6 |
| Standard 152 | Whispers draws a Forest, then Brainstorm and Exploration | Brainstorm first, then Whispers after the land and Exploration | 6 / 7 |
| Standard 290 | Brainstorm before land and Sprawl | land and Sprawl before Brainstorm | 6 / 7 |
| 2HG 148 | Brainstorm puts Simic Growth Chamber above Forest for the next draw | Brainstorm puts Forest above Chamber; the turn-two line then diverges | 6 / 8 |

These are actual play differences, not claims that a cast is illegal or
that unlimited search would retain the loss. In particular, 2HG 148
diverges in Brainstorm's **known put-back order** on turn one despite
identical turn-one casts. The reviewed cast order changes the valuation
of that choice; it does not directly reorder the turn-one spells. A
bounded turn-three scenario for standard 14 reproduced Birds before
Brainstorm under the order, but did not reproduce the complete game's
land and draw line, so it is only a local timing diagnostic. The full
order remains default OFF pending a reliable recovery verdict.

## Held-out slower-game follow-up (2026-12-30)

The 20 slower held-out games were paired again at depth 5 with an 80 ms
budget (4× shipped), using the same hands and draws. Thirteen recovered
their control win turn. Four standard cases (indices 41, 176, 963, 986)
and three 2HG cases (21, 202, 296) remained one turn slower. The 2HG
case 459, which was two turns slower at shipped settings, tied at turn
seven in this check. Manifests and outcomes are in
`build/scratch/approved-orders-20261230/buyback-held-slower-b80-{off,on}.*`.

The shipped-budget trace of 2HG case 459 shows a concrete budget-sensitive
choice. Both arms cast Exploration on turn one and Memory Crystal on turn
two. On turn three the control casts a second Memory Crystal; the order
arm instead casts Semblance Anvil and imprints its only Whispers of the
Muse. With no draw spell in hand, it stalls through turn eight, while
the control draws into a Sprout Swarm loop and wins on turn seven. The
reviewed rank itself places Crystal before Anvil, but the search selects
a different action set. At 80 ms both arms win on turn seven. This is a
search and imprint-choice interaction, not an illegal payment.

The seven games still slower at 80 ms were traced at shipped settings.
Their first action differences vary; they do not reduce to reversing one
pair in the approved cast list:

| Case | First divergent control action | First divergent order-arm action |
|---|---|---|
| Standard 41, turn 2 | Brainstorm | Exploration |
| Standard 176, turn 1 | Utopia Sprawl | Brainstorm |
| Standard 963, turn 3 | Forest land drop | Windswept Heath land drop |
| Standard 986, turn 1 | Forest land drop | Windswept Heath land drop |
| 2HG 21, turn 1 | Forest land drop | Windswept Heath land drop |
| 2HG 202, turn 2 | Breeding Pool land drop | Sprout Swarm |
| 2HG 296, turn 2 main 2 | Brainstorm | Whispers of the Muse in main 1 |

The land-choice divergences can change later draws by shuffling. These
rows identify the first observed choices, not a proof that those choices
alone cause the slower win.

At 320 ms (16× shipped budget), six of the seven remaining cases completed
in both arms. Four recovered: standard 41 (turn eight), 963 (turn eight),
986 (turn five), and 2HG 21 (turn seven). Standard 176 stayed turn seven
control versus turn eight order; 2HG 202 stayed turn eight control versus
turn nine order. The seventh case, 2HG 296, did not complete in either arm
after fifteen minutes per arm and was stopped. It has no paired 320 ms
verdict. The manifests and partial outcomes are in
`build/scratch/approved-orders-20261230/buyback-held-slower-b320-{off,on}.*`.
This is bounded-budget evidence, not an exact/unlimited proof. The two
persistent cases now have 320 ms turn traces. The reviewed order remains
default OFF: its slower-game gate is not met.

At 320 ms, standard index 176 control enchants Breeding Pool with Utopia
Sprawl on turn one and wins turn seven; the order arm casts Brainstorm on
turn one, delays the first Sprawl until turn two, and wins turn eight.
Both branches start from the same hand. This is a different selected subset
on turn one, rather than a reversal of the order between two selected casts.
In 2HG index 202, control plays Breeding Pool and Sprout Swarm on turn two;
the order arm casts Sprout Swarm and plays the tapped Simic Growth Chamber,
then reaches the nine-turn scoring horizon unwon versus control's turn eight.
The next-turn mana difference is a concrete consequence of that land choice.
These traces show how finite-budget plan selection changed; they do not
establish that the approved within-plan cast order is intrinsically worse.

On 2026-12-31, an exact depth-eight, zero-budget replay of standard
held-out game 176 was attempted on the current source with the full
order **off**. It used seed 13803177, game index 176, the current
Buyback profile ignored, one worker, and a ten-minute wall cap. It
completed no game before the cap, so no on arm was run and no recovery
verdict follows. The manifest and log are in
`build/scratch/approved-orders-20261230/buyback_std_held_gi176_d8b0_off.json`
and `buyback-176-d8b0-off.out`. A turn-one scenario using the same
named hand chose only a land in both arms and did not reproduce the
whole-game first choice; it is not evidence about game 176. A more
faithful bounded-turn fixture is still needed if this case is pursued.
