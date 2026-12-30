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

An additional default-OFF arm, `MTG_WALLS_GSZ_FUNDING`, tests the
game-600 funding case. With an untapped ready Battlement already on the
board, if the ranked set cannot pay, it moves the smallest subset of
later defenders before Zenith only when the exact sequential payer
confirms the moved set can pay. Arcades remains before those defenders
when Arcades is part of the set. Its depth-8, unlimited-budget replay
recovers all three previously persistent standard losses: 513 and 600
return from turn 5 to turn 4, and 846 from turn 7 to turn 6. In game 600,
Shield Sphere and Wall of Denial now precede Zenith on turn 3, growing
the ready Battlement enough to pay for Zenith.

On the disjoint 1,000-standard / 500-2HG held-out seeds, this full arm
was 8 faster / 4 slower / net 4 turns faster standard, and 4 faster /
4 slower / even 2HG. Work ratios were 0.9946 in both formats; CPU ratios
were 1.139 standard and 1.280 2HG. All four slower standard games tied
the control in exact depth-8 unlimited-budget replays, including the
newly changed game 326. Of the four slower 2HG games, exact depth-8
unlimited-budget replays recover 158 and 410. Game 172 remains one turn
slower, but its first divergence is a turn-2 land choice with the same
hand: the control plays Plains, while the order arm plays and cracks
Flooded Strand. The shuffle changes the turn-3 draw from Overgrown
Battlement to Arcades; the later win-turn difference comes from that
future draw. Game 146's exact replay did not finish after eight minutes
on two small-job cores and was stopped. Its shipped-depth trace has the
same turn-1 and turn-2 actions, turn-3 hand, and library draws in both
arms. The control casts Wall of Omens first, drawing Arcades, then Wall
of Blossoms, drawing Zenith; it can still cast a second Battlement and
wins turn 4. The reviewed rank puts Wall of Blossoms before Wall of
Omens. It draws the same two cards in the opposite cantrip order, but
cannot cast that second Battlement on turn 3 and wins turn 5. This is a
concrete colored-payment and draw-breakpoint cost of the approved
Blossoms-before-Omens tie-break, with no exact-depth recovery verdict.
Because CPU cost is high, the source now uses the payer's failure index
to skip candidate orders when the first failed cast is before Zenith.
The 200-standard / 100-2HG screen had identical play digests and work
with and without that sound prefix optimization. CPU changed from
139,103 to 134,746 ms standard and from 94,547 to 96,042 ms 2HG; this
does not materially remove the cost. The order remains default OFF.

A temporary Omens-before-Blossoms rank swap did **not** recover game 146:
it still won turn 5. Shield Sphere and Perimeter Captain remained before
the draw wall, and the resulting line still missed the turn-3 second
Battlement. The one-card swap was removed without a paired batch.

The next default-OFF draw-first trial (`df7a50b42`) ranked both Omens and
Blossoms before Shield Sphere and Perimeter Captain. At shipped depth,
2HG game 146 still won turn 5. The ready Battlement paid for Blossoms
before those cheap defenders enlarged its output, leaving the second
Battlement in hand. The control won turn 4 with Omens, Shield Sphere,
Perimeter Captain, Blossoms, then the second Battlement.

A narrower Omens-window trial (`fdff0efa2`) ranked Omens first, then
Shield Sphere/Jaddi Offshoot/Perimeter Captain, then Blossoms. It built
and replayed the same game at shipped settings. This time the turn-three
cast sequence matched control through the Blossoms draw, but the search
chose Assault Formation rather than the second Battlement after that
draw and again won turn 5. The trial was reverted without a paired batch:
changing that tie-break does not resolve the selected-action difference.
An unbudgeted depth-five replay of the same seed returned the control's
turn-four win in under a second. The Omens-window arm had not completed
after five minutes of single-game CPU and was stopped, so no exact
recovery verdict can be inferred from it. The full reviewed order and its
funding fallback remain default OFF.
