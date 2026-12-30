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

Before enabling the default, measure paired standard and 2HG play, inspect
every slower game at depth eight with unlimited budget, verify the rank
report and scoped viewer references, and obtain the USER's full-order review.
