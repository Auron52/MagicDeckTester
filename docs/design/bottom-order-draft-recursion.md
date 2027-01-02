# Recursion: a London bottom order of its own (agent draft, awaiting the USER)

Status 2027-01-02: built behind `MTG_RECURSION_BUCKET_BOTTOM`, **DEFAULT OFF**. Nothing is adopted; the order is USER-owned.
Code: `RecursionProvider::BottomShedOrder` in `src/ai/DiscardKeepLines.cpp`. Tests: `mtg-keepline-test`, "Recursion bottom*".

Recursion has no keep table, so each mulligan plays every candidate bottom out as a full game ("trial games"). Its discard
buckets cannot replace them: they throw Squee, Krovikan Horror and Master of Death first because the graveyard gives them back,
and a bottomed card goes to the library. The cleanup discard and every other discard still follow those buckets, unchanged
(`DecisionProvider::LondonBottomCandidates` is read by the London bottom only).

## Keep order, first kept first
1. Mana to two.
2. Sol Ring (two mana).
3. A cycler: Faithless Looting, then Cathartic Reunion. Neither in hand: Buried Alive takes this place.
4. A creature that returns by itself: Squee, then Master of Death. Neither in hand: Buried Alive takes this place.
5. Mana to three. No third mana in hand: the second cycler takes this place.
6. Buried Alive, one copy, unless it already took a place above.
7. The second cycler.
8. A second recurring creature: Squee, Master of Death, Krovikan Horror.
9. Mana to four.
10. A whole-hand cycler: Fateful Showdown, then Collective Defiance.

Lands: Rakdos Carnarium counts two and is never the first land. Reliquary Tower waits for a red source, except that it is the first
land of a hand whose only other land is Carnarium (or that has no other land). From the second land on, a black source comes first
while we have none; then the land nearest the end of the list below. Hidden information is never read.

Everything no line kept goes first, from the top of this list; then the keep lines from the bottom up:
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

## Against the USER's rulings
- Mana first, then one engine card of each kind, one Buried Alive, four mana, Firestorm rarely worth keeping: as in the USER's discard
  rulings of 2026-12-25 (docs/design/analysis-Recursion.md), with the recurring creatures moved from "throw first" to "keep".
- **One difference:** the USER's discard ruling prefers Cathartic Reunion to Faithless Looting. This draft keeps Looting first
  (probe below). In an opening hand Reunion needs two mana and two cards to throw away.
- There are NO saved Recursion games (working tree, every branch, the autosave branch and the local backups), so the draft could not be
  checked against the USER's own bottoms.

## Measurement (play settings d5 b20; draws hidden by `MTG_CONFOUND_BOTTOM3`; + = slower than the trial games)
Probe used to draft it: every distinct bottom of 284 one-card and 113 two-card mulligan hands played on two hidden libraries in each
format. Bottoming a card against the hand's average bottom: Ivory Tower -0.34, Firestorm -0.32, Cavalier -0.24, Reunion -0.01,
Buried Alive +0.04, Squee +0.07, Looting +0.14, Sol Ring +0.27, a land from a two-land hand +0.37. Re-ordering the middle lines changed
almost nothing, so they follow the rulings.

| Hands | Standard | 2HG | Each hand averaged over both |
|---|---|---|---|
| 200 working | -0.110 (se 0.044) | -0.120 (se 0.045) | -0.115 (se 0.031) |
| first 400 fresh | -0.142 (se 0.037) | -0.175 (se 0.036) | -0.159 (se 0.028) |
| **400 new fresh (verdict)** | **-0.133 (se 0.032)** | **-0.110 (se 0.033)** | **-0.121 (se 0.025)** |

The first version scored -0.133 (se 0.030) on the first 400 fresh hands and lost +0.65 turns (34 games) where it bottomed Reliquary Tower.
Mechanism: with Carnarium and the Tower as the only lands it kept neither as a first land. That was fixed, which is why the
verdict uses 400 further hands; on those the same split reads 0.00 (se 0.17).

CPU per mulligan game: Standard 40.0 s -> 3.7 s, 2HG 74.6 s -> 7.2 s.

Trial games are blind here: the deck's only randomness is library order and shuffles, and both are re-keyed after the bottom is chosen.
One pair with the same two cards bottomed in another order differed by a turn; forcing the trial games' bottom reproduced their game
exactly, so nothing else from the trials reaches play. Without hidden draws (how the suite runs) the trial games see the real
library; that comparison was not measured.

Residual: no card loses consistently across the three sets. Bottoming Krovikan Horror where the trial games did not reads +0.18 (se 0.12)
on the verdict hands, -0.06 and -0.04 on the other two.

Data and scripts: `build/scratch/claude-recbottom/` (hands `mulls*.json`, runs `a1 p1 p2 n1 f1 f2`).
