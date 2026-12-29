# Giants: complete current-list cast-order proposal

**Status:** unreviewed draft; unimplemented and unvalidated. The current
main deck has thirteen distinct nonland names. The 2026-10-14 Giants
draft identified the important reducer, enter-watcher, lord and
Behemoth dependencies, but left four mid-cost Giants and two spells
tied. This table gives each current name one position. The sideboard
Dragon Breath is outside this goldfish order.

| Position | Action | Reason |
|---:|---|---|
| Land | Play a land | Default before casts when it funds them. A postcombat Tectonic Giant impulse draw can still open a searched land decision if the drop is available. |
| 1 | Cast Sol Ring | It makes two mana immediately and can fund later casts. |
| 2 | Cast Lightning Greaves | Put the haste enabler on the battlefield before the Giant it may equip. Equipment attachment remains a separate searched action. |
| 3 | Cast Pyroclasm, if chosen | Its two damage also hits our new creatures; resolve it before this main's bodies. Whether to cast it is still searched. |
| 4 | Cast Stinkdrinker Daredevil | Its Giant cost reduction must resolve before the Giants it funds. |
| 5 | Cast Hamletback Goliath | Its counters count the power of every later entrant; with a Daredevil already out, same-turn Giant casts can still be affordable. |
| 6 | Cast Sunrise Sovereign | The lord raises later Giants' entry power, increasing Hamletback's counters; its trample also benefits attackers. |
| 7 | Cast Tectonic Giant | Four-mana body, first in the otherwise independent mid-cost block. Its attack trigger remains a searched mode and can use a Giant tutored this same main by Harbinger even when Tectonic was cast first. |
| 8 | Cast Giant Harbinger | Five-mana body and top-of-library tutor; the chosen Giant and subsequent impulse draw remain searched. |
| 9 | Cast Surtland Flinger | Five-mana body after Harbinger by a distinct name tie-break. Its attack sacrifice, including a large Behemoth, remains searched. |
| 10 | Cast Inferno Titan | Six-mana body, with its entry damage after the watcher and lord are deployed. Its divided targets and firebreathing remain searched. |
| 11 | Cast Borderland Behemoth | Each earlier Giant raises its entry power, which Hamletback counts; it is last among the Giant creatures. |
| 12 | Cast Lightning Bolt | Direct damage after creature investment, usually for the remaining life. A searched payable line can still choose Bolt before combat when needed. |
| 13 | Cast Fire Diamond | It enters tapped and supplies no mana this turn, so it follows immediate damage when a plan overcommits. Its future mana value remains in the search's plan choice. |

The mid-cost bodies at positions 7–10 are cheapest first, then by name
for the equal five-mana cards. The explicit dependency slots take
precedence over that tie-break. A Giant Harbinger cast after a Tectonic
Giant cast still resolves before combat, so it can put a Giant on top
before Tectonic attacks; the attack mode is a separate decision. The
table is an execution order for a chosen payable cast set, not a rule
that every listed card must be cast. The existing payable-order
fallback must retain a legal funded subset.

Before USER review, implement all thirteen positions behind a
default-OFF Giants flag. Pin the Hamletback-before-Behemoth kill,
Daredevil-before-Giant payment, Pyroclasm-before-new-body, Harbinger
then Tectonic attack, and Greaves equip/haste cases from the October
draft. Measure paired standard and 2HG with only the order flag
varied, replay every slower game at depth 8/unlimited budget, and run
the oracle and viewer checks. Keep the arm off if the full proposal
loses at the shipped setting.


## Current-list name audit (2026-12-29)

The current main-deck land names covered by the land-drop row are **Mountain**. The land drop and each land activation remain separate actions under the existing deck rules.
