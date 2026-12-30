# Niv-Mizzet Combo: current reviewed order and open validation

**Status (2026-12-30):** The USER reviewed the full cast sequence on
2026-10-31, with Brainstorm first among the draws. `MTG_NIV_CAST_ORDER`
enables it by default. The current-source paired check failed the slower-game
gate, so the order needs diagnosis before this deck is called validated.
This note records the existing order; it proposes no new positions.

| Position | Cast or action | Timing |
|---:|---|---|
| Land | Play a land | The land and whether to hold the drop remain searched. A land may fund any later cast. |
| 1 | Sol Ring | Its colourless mana can pay for Izzet Signet. |
| 2 | Izzet Signet | Fixes blue and red for the combo. |
| 3 | Niv-Mizzet, the Firemind / Niv-Mizzet, Parun | Name breaks the tie. Prefer either payoff before the later draw spells. |
| 4 | Curiosity, when its host is a Niv | Attach after its selected host enters. Otherwise it is delayed to position 11. |
| 5 | Tandem Lookout, when a Niv is present or earlier in the cast set | Soulbond partner remains selected by the current policy. Otherwise it is delayed to position 12. |
| 6 | Brainstorm | First draw spell, per the USER's change. Its putbacks stay searched. |
| 7 | Ponder | Look and reorder choices remain searched. |
| 8 | Preordain | Scry choices remain searched. |
| 9 | Gitaxian Probe | Life payment remains a separate payer choice. |
| 10 | Remand attached to a draw cast | The rider ranks as the last draw. On a nondraw target it retains that cast's rank. |
| 11–12 | Curiosity, then Tandem Lookout, without a Niv | Defer these when they cannot yet serve the combo. |
| 13 | Generator Servant cast | Its later sacrifice for mana and haste is a separate action. |

Firemind's tap-to-draw is a separate activation after relevant casts. Generator
Servant's sacrifice is a payment/precast action, not its cast position. The
Niv, Curiosity and Lookout main-1 classification is advisory in this deck;
the two main phases are searched. A cantrip draw opens a new planning window.
The current rank source is `NivMizzetComboProvider` in
`src/ai/DecisionProviders.cpp`; the original review is in
`docs/design/cast-order-draft-NivMizzetCombo-2026-10-31.md`.

## Current paired check

The frozen `mtg.ph4` comparison at shipped settings is in
`build/scratch/niv-order-current/paired.*`, with per-game files in `games/`.
The arms differ only in `MTG_NIV_CAST_ORDER`. In 1,000 standard pairs the
order was 10 faster and 16 slower, net six turns slower. In 500 2HG pairs it
was three faster and 14 slower, net 15 turns slower. An unwon game counts as
max-turns plus one. The order therefore fails adoption despite being reviewed.

The exact depth-8/unlimited replays already completed for standard index 98
and 2HG index 97: both recover to ties (turn four and turn five respectively).
The other 28 slower paired cases have not had exact replays. Their game indices
are standard 129, 258, 297, 384, 389, 475, 665, 697, 703, 795, 815, 879,
912, 938, 964; 2HG 53, 60, 125, 201, 203, 233, 319, 336, 372, 428, 452,
486, 494. The 2HG index 97 shipped arm was unwon at max turn eight; its exact
replay tied at turn five.

The two exact pairs were very expensive (one 2HG order replay recorded over
31 million elapsed milliseconds and 28 million CPU milliseconds). The next
diagnostic step is bounded-budget classification and turn traces of persistent
losses. Do not claim exact recovery for the remaining cases from the paired
totals.

## Four-times-budget follow-up

The other 28 slower paired games were replayed on the same frozen binary at
depth 5 with an 80 ms search budget (4× shipped). Every job completed.
Seventeen pairs tied their control win turn. Five standard pairs and six 2HG
pairs remained slower; none became faster:

| Format | Still-slower indices and control → order win turns |
|---|---|
| Standard | 129 4→5; 297 4→5; 384 4→5; 815 6→7; 879 4→5 |
| 2HG | 203 5→6; 233 4→5; 319 3→4; 336 5→6; 372 4→5; 494 4→6 |

Manifest and outcomes: `build/scratch/niv-order-current/slower-b80.*`.
This budget increase resolves some search churn but leaves eleven concrete
slower games. Three representative shipped-budget traces plus the two-turn
2HG case 494 are queued to identify their first substantive choices. A
targeted 16× check can follow if the traces point to budget churn; it is not
a substitute for an exact replay. The reviewed order remains enabled in the
source but does not yet pass the current-source validation gate.

## Shipped-budget turn traces

Four paired traces identify changed selected plans and timing. Standard
index 129 changes from turn-two Preordain → Brainstorm and a turn-four
Firemind win to turn-two Brainstorm → Generator Servant and a turn-five
Parun win. In 2HG index 319, control holds Izzet Signet until main two on
turn one, then deploys Tandem Lookout and wins turn three; the order arm
casts Signet in main one, plays Generator Servants on turn two, and wins
turn four. In 2HG index 494, control casts Tandem Lookout before Izzet
Signet and Ponder on turn three and wins turn four; the order arm casts
Signet and Brainstorm first, delays Ponder until turn four, and wins turn
six. These are changed selected plans, rather than simple reversals of
the same two casts. The traces are under
`build/scratch/niv-order-current/persistent-plays20/`.
