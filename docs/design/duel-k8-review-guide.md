# First K8 1v1 log-viewer review

The primary viewer serves the 105-game **set4: 1v1 K8, review set** first at
<http://localhost:8080/duel-replay>. In these links, A is Enchanted Evening
and B is the named opponent. The games use the same 105 seed pairs as set3,
across 21 opponents (five each), so they can be compared visually with the
earlier set. K8 is the selected review and current default sample count.

Start with these games. The descriptions identify visible events to inspect;
they do not claim that the decisions are correct.

| Game | Outcome | Visible interaction |
| --- | --- | --- |
| [Spirits](http://localhost:8080/duel-replay?file=set4_child_human%2Ftrace%2FB9__spirits__e059_g12_gi59_duel.json) | B wins, round 6 | A pitches Force of Vigor twice, against Aether Vial and Metallic Mimic at end steps. |
| [Boars](http://localhost:8080/duel-replay?file=set4_child_human%2Ftrace%2FB9__boars__e046_g11_gi46_duel.json) | B wins, round 10 | A uses Force of Vigor at declare attackers, then three Parallax Wave responses. |
| [Unpredictable Cyclone](http://localhost:8080/duel-replay?file=set4_child_human%2Ftrace%2FB9__cyclone__e105_g16_gi105_duel.json) | B wins, round 11 | A uses Force of Vigor at a cycle point and an end step; later annihilator choices appear. |
| [Dragons](http://localhost:8080/duel-replay?file=set4_child_human%2Ftrace%2FB9__dragons__e132_g08n_gi132_duel.json) | A wins, round 7 | A pitches Force of Vigor on Mind Stone, then uses Parallax Wave with Opalescence. |
| [Snow](http://localhost:8080/duel-replay?file=set4_child_human%2Ftrace%2FB9__snow__e174_g07_gi174_duel.json) | A wins, round 8 | A pays mana for Force of Vigor on Ice-Fang Coatl and Jorn at declare attackers. |
| [Merfolk Turns](http://localhost:8080/duel-replay?file=set4_child_human%2Ftrace%2FB9__merfolkturns__e161_g02n_gi161_duel.json) | A wins, round 9 | A pitches Force of Vigor on Lightning Greaves at an end step. |
| [Merfolk](http://localhost:8080/duel-replay?file=set4_child_human%2Ftrace%2FB9__merfolk__e096_g17_gi96_duel.json) | B wins, round 6 | A uses Parallax Wave twice on Merfolk creatures. |

All seven direct replay API requests returned HTTP 200. The full set passed
the headless checker at 105/105 with zero errors. That checker also emitted
929 nonfatal notes: 888 card-count differences, 24 unnamed hand moves and
17 live-zone overlaps. Their causes have not all been individually audited,
so the check does not prove every zone transition. S1 InlineTrigger responder
menus are still WIP, so these games show the current response surface rather
than the planned full stack.

Spot checks explain two prominent note patterns. An expired Light Up the Stage
card is deliberately dropped from the engine's playable zones and carried as
`limbo` in the split protocol; this leaves a persistent one-card count deficit
in some Burn and Giants frames. In three Landfall games, 14–17 permanents
disappear from B's live battlefield during Enchanted Evening and Opalescence
interactions, before B's own zones catch up at `SYNC`. An Elementals game shows
the same timing after Calming Verse removes 11 permanents. The intermediate
frames report those card-count deficits; the cards appear in B's graveyard at
the next `SYNC`. These are trace timing and zone-model limitations, not
evidence that those cards stayed in play. The remaining notes have not all been
traced individually.

All 24 unnamed hand-move notes were checked. Thirteen occur on a `HOLD` frame
immediately after the card's named cast or land-play frame, when the board
snapshot catches up. The other eleven are repeated overlap notes in Mill
games: Tasha's Hideous Laughter or Surgical Extraction changes the active
side's sampled view of the opponent's exile, while the opponent's own hand
snapshot remains authoritative until `SYNC`. The owner's real library and hand
receive those effects at synchronization. These notes identify checker
attribution limits; they do not establish that a real hand card moved at the
listed frame.

All 17 live-zone overlap notes were also checked. Six are the same Master of
the Pearl Trident shown in both B's exile and stale graveyard across one A
turn; eleven are the Mill hand/exile overlaps above. Each overlap ends at the
next owner `SYNC`.

As a cross-check, 555 of 565 owner `SYNC` snapshots conserve all 60 deck
cards. The other ten are each one card short, all in Burn or Giants games with
staged exile effects. Larger card-count gaps occur between synchronization
points, when the active side's live board has advanced ahead of the owner's
hidden zones.
