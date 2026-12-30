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
position. `MTG_WALLS_ORDER_FALLBACK=0` isolates the rank without the
payability exception for diagnosis. Validation and a default decision
remain pending.

The first 200-standard/100-2HG paired screen gave standard one faster,
four slower (net +3 turns) and 2HG no changed win turn. Work ON/OFF was
0.9879 standard and 1.0254 2HG; CPU was 1.1227 and 1.0909. The four
slower standard seeds are indices 28, 80, 96 and 181 of 19000001. The
depth-8/no-budget replay recovered all four slower games to the control
win turn. The shipped-depth traces diverge early: game 28 skips a turn-one
Jaddi; game 80 moves a Wall of Omens draw to turn two and delays the
Formation pump; game 96 delays Zenith; game 181 plays Formation rather
than Battlement on turn two. These are budget-sensitive plan choices,
not failed payments. This screen does not justify enabling the order.

The same-seed three-arm isolation (200 standard / 100 2HG) found that
the rank alone has the same standard one-faster/four-slower result and
uses 0.9793x control work. The full funding fallback also has the same
standard win turns but uses 0.9879x work. In 2HG, ranks alone make game
24 one turn slower (control turn 4, rank turn 5); the funding fallback
recovers the turn-4 win. Its 2HG work is 1.0254x control, versus
1.0449x for rank alone. In the depth-8/no-budget replay of 2HG game 24,
control and full fallback both won on turn 4 in about 15-19 CPU seconds.
Rank-only had not completed after more than ten minutes of CPU, so that
replay was stopped once the disjoint rank-only held-out batch failed the
adoption bar. The order remains default OFF.

The disjoint rank-only held-out batch completed on 1,000 standard and
500 2HG pairs. It was 8 faster / 10 slower standard (net +2 turns) and
3 faster / 7 slower 2HG (net +4 turns). That does not support adopting
rank-only. The full-fallback arm on the same seeds was 8 faster / 9
slower standard (net +1 turn) and 3 faster / 7 slower 2HG (net +4 turns).
Work was 1.0070x / 0.9870x control and CPU 1.0707x / 1.1471x.
The funding exception recovered one held-out standard slowdown but did
not change the 2HG win turns. The full order therefore remains default
OFF. Exact-depth replays of the slower held-out standard cases separate
search-budget effects from persistent line losses.

The nine slower held-out standard cases were replayed at depth 8 without
a budget. Six recovered; three persisted: index 513 (control turn 4,
full order turn 5), index 600 (4 versus 5), and index 846 (6 versus 7).
These are not merely shipped-budget timing noise. The full order stays
default OFF while their first decision divergences are examined.

The exact play traces show three distinct early choices. In game 600,
control casts Shield Sphere, Wall of Denial, then Zenith on turn 3,
growing the already-ready Battlement before paying for Zenith; the
reviewed rank casts Zenith before the Wall and wins on turn 5. In game
513, control develops Battlement on turn 2 and casts two defenders plus
Zenith on turn 3; the order arm instead casts Wall of Denial on turn 2
and Arcades on turn 3. In game 846, control develops Battlement on turn
4 and reaches Arcades on turn 6; the order arm chooses Assault Formation
on turn 4 and wins on turn 7. The last two are different selected sets,
not merely a permutation of the same cast set. Non-clairvoyant replays
were attempted at depth 8 without a budget; the six-game batch did not
complete a game after five minutes on two small-job cores and was
stopped. No clairvoyance classification is claimed. A bounded turn
scenario would be more useful than another full-game replay.
