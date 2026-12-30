# Walls: reviewed full action order, implementation trial

The USER amended the December 29 complete-order draft on December 30:
Arcades precedes every Wall/defender when the line pays; Green Sun's Zenith
follows Arcades; Assault Formation's cast and pumps follow the other cards.
The reason is to draw from defender entries with Arcades and to grow
Overgrown Battlement's output before spending mana on Formation.

| Position | Action | Timing |
|---:|---|---|
| Land | Play the chosen land | Before a cast it funds. A payable Jaddi Offshoot may precede the entry; fetch, tapped-entry, and held-drop choices remain searched. |
| 1 | Birds of Paradise | Mana development. Its tap/attack choice remains with the payer and combat. |
| 2 | Arcades, the Strategist | Before all defenders when the set pays. |
| 3 | Green Sun's Zenith | Fetch target and X remain searched; a defender fetched now can draw with Arcades out. |
| 4 | Overgrown Battlement | Defender count and future scaled mana. |
| 5 | Shield Sphere | Zero-cost defender. |
| 6 | Jaddi Offshoot | Prefer before a payable land entry. |
| 7 | Perimeter Captain | Defender. |
| 8 | Wall of Blossoms | Entry draw and Arcades draw both reopen the plan. |
| 9 | Wall of Omens | Entry draw and Arcades draw both reopen the plan. |
| 10 | Wall of Denial | Defender attacker under Arcades or Formation. |
| 11 | Tree of Redemption | Life exchange is a separate action. |
| 12 | Assault Formation | Last cast; defender attack grants and team pumps trail the other actions. |

The only cast-order exception staged here is moving the smallest set of
defenders before Arcades when an untapped, ready Overgrown Battlement is
already on the battlefield and the canonical sequence fails the exact
sequential payment walk. Each alternate order must pass that walk. The
search still decides whether to include each card. The existing
Assault Formation activation order keeps its grants last in the trailing
pass, after other activations; its pumps are separately searched.

`MTG_WALLS_CAST_ORDER` is default OFF during paired validation. The
implementation is deck-only and reports every nonland card's reviewed
position. Validation and a default decision remain pending.
