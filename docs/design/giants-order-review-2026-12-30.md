# Giants: complete current-list action order

**Status:** proposed for USER review, with a default-OFF implementation under
`MTG_GIANTS_FULL_ORDER`. No adoption decision has been made. The October
analysis is in `docs/design/cast-order-drafts-2026-10-14/Giants.md`.

| Position | Action | Timing |
|---:|---|---|
| Land | Play Mountain | Prefer before casts; the searched plan may hold it for a later land choice. |
| 1 | Cast Sol Ring | Its mana can pay later casts this turn. |
| 2 | Cast Pyroclasm | Prefer before our creatures because it damages them too. |
| 3 | Cast Stinkdrinker Daredevil | Its Giant discount funds later Giants. |
| 4 | Cast Hamletback Goliath | It gains counters from each later creature entry. |
| 5 | Cast Sunrise Sovereign | Its anthem increases later Giants' power as Goliath sees them. |
| 6 | Cast Giant Harbinger | Its tutor-to-top choice stays searched. |
| 7 | Cast Inferno Titan | Its entering damage targets stay searched. |
| 8 | Cast Tectonic Giant | Its attack-mode choice stays searched. |
| 9 | Cast Surtland Flinger | Its attack sacrifice and damage choices stay searched. |
| 10 | Cast Borderland Behemoth | It enters after the other Giants so its power is largest for Goliath. |
| 11 | Cast Lightning Greaves | Equip is a separate action before the useful attack window. |
| 12 | Cast Lightning Bolt | Its legal target remains a searched choice. |
| 13 | Cast Fire Diamond | It enters tapped, so it supplies no mana on its cast turn. |

The current 60-card main deck has these thirteen distinct nonland names and
Mountain as its only land. The tie among Harbinger, Titan, Tectonic, and
Flinger in the October draft is resolved in the displayed order for a fully
reviewable list. The provider retains its existing main-phase policy and
searches the creature, attack, tutor, damage, equipment, and mana-payment
choices. A funding fallback can move a cast when the preferred order cannot
pay the line. The flag also ranks any order-opaque cast set, so the displayed
order applies to every cast on the current list.

## Isolated trial, 2026-12-30

The optimized Release build passed. With `MTG_GIANTS_FULL_ORDER=1`, the
engine's cast-order report listed all thirteen names in the table's strict
order. On a turn-five board with six Mountains, two ready Daredevils and
Greaves already in play, hand-ordered Behemoth before Goliath left the
opponent at 14 under the inherited order. The trial cast Goliath before
Behemoth, equipped Greaves, and won that turn against an opponent at 16.
This is the concrete hand-order loss described in the October draft.

A 100-standard / 50-2HG paired screen moved no win turn. A disjoint
1,000-standard / 500-2HG held-out set also moved **no win turn**: the
standard arms had the same 24 unwon games and the 2HG arms the same 20.
The order changed 93 standard and 71 2HG per-game play digests, so it was
active. On/off work ratios were 0.9998 standard and 0.9989 2HG; CPU ratios
were 1.0042 and 1.0061. There are no slower games to replay at exact
depth. The complete sequence remains default OFF while the USER reviews
it. If approved for adoption, the scoped viewer/reference and regression
gates remain to be run on the landing source.
