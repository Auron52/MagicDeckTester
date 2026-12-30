# Burn order follow-up: Blood and main-two Light Up

The USER asked whether unconditional Searing Blood before Searing Blaze
works, and why the stricter reading of "played off" a main-two Light Up
the Stage measured worse. Both questions remain USER-owned order
decisions. The shipped order retains conditional Blood-first and the
broad main-two reading while reviewed.

## Straight Blood first

`wip/burn-blood-unconditional-20261229` exposes
`MTG_BURN_BLOOD_STRAIGHT` as a per-job arm on top of the conditional
order. Two disjoint paired runs, each with 1,000 standard and 500 2HG
games, moved **no win turn** between conditional and straight Blood
first. The historical 2HG 1/1-creature seed 11671355 gi1354 also won on
turn 6 in both arms on that newer source, though the play digest changed.
An older Burn trial had lost a turn with straight Blood first in that
shape: Blood killed the only opposing creature and left Blaze without
a legal opposing-creature target. That targeting risk still explains
the conditional rule; the newer runs do not show a current win-turn
cost for the simpler straight order. Manifests, per-game outcomes, and
the historical check are under
`build/scratch/burn-blood-straight-20261229/`.

## Main-two Light Up: strict exiled-card reading

A matched trial on the already-conditional Blood and kill-trigger
defaults compared only `MTG_BURN_M2_NARROW` across 1,000 standard and
500 2HG pairs. The narrow arm was one turn slower in standard gi504
and 2HG gi153, with no earlier games. Both losses persist at depth 8
with unlimited budget. The traces under
`build/scratch/burn-narrow-matched/trace/turns/` show the same mechanism:

* Standard gi504: a main-two Light Up exiles a Mountain. The broad
  line plays it and pays for a **held Skullcrack**, then wins turn 4.
  Strict exiled-cards-only refuses that hand spell and wins turn 5.
* 2HG gi153: a main-two Light Up exiles a Mountain. The broad line
  plays it and pays for a **held Lightning Bolt**, then wins turn 5.
  Strict exiled-cards-only refuses the Bolt and wins turn 6.

The hand spells are legal under game rules; the choice is what the
USER's order phrase "played off main-two Light Up" means. If it means
cards from Light Up's exile zone only, the narrow rule implements that
reading and accepts the measured cost. If it includes spells enabled
by the land Light Up exiled, retain the broad rule. An asynchronous
review question is pending.
