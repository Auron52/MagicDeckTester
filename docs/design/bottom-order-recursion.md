# Recursion: the London bottom order (USER, 2027-01-02)

`MTG_RECURSION_BUCKET_BOTTOM`, default ON; `=0` plays trial games. Code: `RecursionProvider::BottomShedOrder` in `src/ai/DiscardKeepLines.cpp`.
Tests: `mtg-keepline-test`, "Recursion bottom*". Recursion has no keep table, so without this order every mulligan plays each candidate bottom out as a
full game.

**Bottoming only.** The cleanup discard, Faithless Looting, Cathartic Reunion, Firestorm, Conflagrate and Cavalier of Flame still follow the discard buckets in
`analysis-Recursion.md`, which throw Squee, Krovikan Horror and Master of Death first. A bottomed card goes to the library and does not come back.

## Keep order, first kept first
1. Land 1, never Rakdos Carnarium.
2. Draw/discard 1. Cathartic Reunion, then Faithless Looting, when the hand casts Reunion on turn two: two lands other than Carnarium, or one and Sol Ring, one of them
   red. Otherwise Looting, then Reunion. Neither in hand: Fateful Showdown, Collective Defiance, Cavalier of Flame.
3. Recurring 1. Buried Alive, unless four or more of Squee, Master of Death and Krovikan Horror are in hand; then or without one: Squee, Master, Horror.
4. Mana to three: Sol Ring first. Reliquary Tower only to reach two.
5. Recurring 2. Squee; then Horror before Master when a Squee or Master is already kept, else Master before Horror.
6. Draw/discard 2. Showdown, Defiance, Cavalier, then whichever of Reunion and Looting is left.
7. Mana to four, without Reliquary Tower.
8. Mana to six, with it.

Sol Ring and Carnarium count two mana. From the second land on a black source comes first while we have none; then Carnarium once two lands are kept; then Bloodstained Mire, Arid Mesa, Mountain,
Blood Crypt, Dragonskull Summit, Steam Vents. The USER's discard buckets keep a fetchland last; keeping it first here measured better (below).
Cards that got no place go first, in this order:
<!-- order:Recursion -->
1. Ivory Tower
2. Firestorm
3. Reliquary Tower
4. Conflagrate
5. Cavalier of Flame
6. Collective Defiance
7. Krovikan Horror
8. Rakdos Carnarium
9. Dragonskull Summit
10. Fateful Showdown
11. Mountain
12. Steam Vents
13. Blood Crypt
14. Arid Mesa
15. Bloodstained Mire
16. Cathartic Reunion
17. Buried Alive
18. Master of Death
19. Squee, Goblin Nabob
20. Faithless Looting
21. Sol Ring
<!-- end -->
This last list is the agent's. The USER's discard buckets also shed Ivory Tower first, but spare copies of Buried Alive and spare cyclers before Firestorm.

## The USER's rulings (2027-01-02, verbatim)
- *"Ideally we probably would keep even two recurring creatures prioritizing keeping Squee or Master of Death to put above Krovikans. ... Also, this should only apply for
  bottoming not for discard where we do want to discard our recurring creatures."*
- *"Technically Buried Alive takes a recurring spot in the starting hand."*
- *"You need the three buckets Recurring, land and draw/discard cards."*
- *"We should definitely not prioritize all 4 lands over other effects."* / *"Particularly as the draw/discard itself tends to draw lands."*
- *"If we are tight on land looting is indeed better in the first draw/discard spot. Your idea seems pretty good, but we might want 1 or 2 lands before the other two buckets
  jump in. We don't often go to 2, but holding Buried Alive and Reunion with no lands seems pretty weak."* / *"Maybe 1 land and try to keep looting."*
- *"For Recurring 2 Krovikan is totally fine if we already have a Squee or such. It is probably better than Master of Death particularly in that case."*
- *"Tight on land for me is more about whether we can cast Reunion on curve. If we have 2 lands that can cast it on turn 2 I would keep it first."* / *"If we have one mountain
  and a bounceland I would keep looting."*
- *"Basically the Reunion is a stronger early play to get us out of a potentially light hand by drawing the extra card. Beyond the bounceland situation the deck doesn't do much
  on T2 either. But Faithless Looting is still a good alternative if the Reunion doesn't work out."*

## Measurement (play settings, draws hidden by `MTG_CONFOUND_BOTTOM3`, each hand played in Standard and 2HG; negative = faster)
Against trial games, 500 mulligan hands: **-0.103 turns (se 0.022)**; Standard -0.086 (0.029), 2HG -0.120 (0.031). CPU per mulligan game 41.9 s -> 3.8 s, 2HG 76.7 s -> 7.4 s.

Each variation against this order, on those of 4,230 hands where the two bottom differently:

| Variation | Hands | Turns per hand |
|---|---|---|
| the order before these rulings (the discard buckets, creatures after the mana, Showdown and the Tower behind the first) | 503 | +0.083 (0.028) |
| second draw/discard card before the second recurring card | 236 | +0.112 (0.039) |
| both second cards before the third mana | 404 | +0.067 (0.032) |
| second recurring card before the third mana | 87 | +0.121 (0.080) |
| Reunion first even when it is not castable on turn two | 71 | +0.120 (0.066) |
| Master of Death ahead of Krovikan Horror | 30 | 0.000 (0.063) |
| a third land before Carnarium (the trial's order) | 121 | +0.017 (0.060) |

Fetchlands first against the USER's fetchlands last, everything else equal, on those of 9,765 fresh hands where the two differ: 392 hands, **-0.125 turns (se 0.032)**;
Standard -0.115 (0.037), 2HG -0.135 (0.041). The first sample had suggested it (+0.145, se 0.063, for a fetchland bottomed first, 76 hands). The trial-game comparison
above was played with a third land before Carnarium; against this order that is +0.023 (0.025), 389 hands.

Data: `build/scratch/claude-recbottom/` (`x0`, `x1`, `z2`, `f0`, `fx1`).
