# Beasts: complete action-order draft

**Status (2026-12-31):** Full order USER approved with Urza's Incubator
immediately after Utopia Sprawl. The default-off implementation remains
under validation: the two slower paired games disappear under
non-clairvoyant play. This covers the current main deck's seventeen distinct nonland
names and nine land names. The existing Kaheera/Packleader exception and
payable-order rescue remain binding.

| Position | Action | Preferred condition |
|---:|---|---|
| Land | Play a chosen land | Prefer before the casts it funds. Keep fetch, Nykthos devotion, Gruul Turf bounce, Cavern type, and Contested Cliffs activation as separate decisions. |
| 1 | Cast Wild Growth | First repayable land Aura, on an untapped host when possible. |
| 2 | Cast Utopia Sprawl | After Wild Growth; keep the existing green/red colour choice and legal Forest host search. |
| 3 | Cast Urza's Incubator | Choose Beast; its discount benefits every later Beast and it does not benefit from those casts. |
| 4 | Cast Kaheera, the Orphanguard | **Only when Garruk's Packleader is already watching and Warchief can follow:** Kaheera's boost lets Warchief enter as a 3/3 and draw. Otherwise use its ordinary position 7. Warchief may precede this special slot only when its discount makes the pair payable. |
| 5 | Cast Krosan Warchief | Cost reduction before the Beasts it discounts. |
| 6 | Cast Garruk's Packleader | Draw watcher before later power-three creature entries; a later cast draw reopens planning. |
| 7 | Cast Kaheera, the Orphanguard | Ordinary slot when the special Packleader/Warchief interaction is absent. |
| 8 | Cast Herald of Ilharg | Future combat puts a creature from hand onto the battlefield; keep that put/return action separate. |
| 9 | Cast Garruk's Harbinger | Combat-damage dig on later attacks; its searched reveal choice remains separate. |
| 10 | Cast Bloated Contaminator | Efficient body and poison/proliferate combat payoff. |
| 11 | Cast Migloz, Maze Crusher | Body before its oil-counter activated abilities; preserve those ability choices. |
| 12 | Cast Questing Beast | Hasty damage when it is the best current-turn line; later rank does not delay a payable lethal attack. |
| 13 | Cast Elder Gargaroth | Attack/block choice belongs to combat; with Packleader watching, entry draws. |
| 14 | Cast Thragtusk | Life and later leave-behind token resolve through their own events. |
| 15 | Cast Woodland Bellower | Its entry put targets the existing legal nonlegendary green creature menu. A put Warchief may fund a later Beast cast. |
| 16 | Cast Cragplate Baloth | Fixed body or kicker line, as selected by the search. |
| 17 | Cast Garruk, Primal Hunter | Loyalty actions follow the cast; +1 can create a Beast, and -3 draws from the live greatest power. |
| 18 | Cast Craterhoof Behemoth | Finisher after chosen creature casts and Bellower's put. |

The land row covers Contested Cliffs, Forest, Gruul Turf, Mountain,
Stomping Ground, Wooded Foothills, Nykthos, Shrine to Nyx, Windswept
Heath, and Cavern of Souls. Kaheera's sideboard companion copy is the
same name and uses the same rank when it is cast. The table offers a
preferred order among selected casts; it does not require every cast.
The mana analyzer may test another legal sequence, but the reviewed order
asserts that no other sequence of those selected casts plays better. A
counterexample calls for review of its specific cause.
The searched land-Aura and devotion unlock domains, Packleader draws,
Bellower put, Herald combat put, walker loyalty, and Contested Cliffs
fight must remain searchable.

**Validation plan.** Implement this deck-only total order and validate
paired standard and 2HG games, including the existing Kaheera draw
scenario and Bellower→Warchief continuation.

## Current-source paired gate, 2026-12-30

The default-off reviewed arm moved 5 standard games earlier and 1 later
across 1,000 pairs (net four turns faster), with 152 changed play
digests. In 500 2HG pairs, 1 game moved earlier and 1 later (net tied),
with 88 changed digests. Work units fell from 23,387,564 to 23,305,106
in standard and 18,726,409 to 18,689,951 in 2HG. The two slower seeds
are standard game 993 (turn 4 → 5) and 2HG game 487 (turn 5 → 6).

Exact logs show the first difference in each slower seed at turn one.
In standard game 993, both arms cast Utopia Sprawl, but the previous arm
plays Forest and the reviewed arm plays Wooded Foothills, which shuffles
the library and changes subsequent draws. In 2HG game 487, the previous
arm plays Forest → Wild Growth while the reviewed arm plays Wooded
Foothills → Utopia Sprawl. These are land-selection and selected-cast
divergences, not evidence that another order of the same selected casts
beats the reviewed sequence. This paired binary predates Beasts'
`LandDropCastOrderRank` declaration, so that declaration did not cause
either divergence. Standard game 993
still loses a turn at depth eight with no time budget. The 2HG
unbudgeted old arm finished at turn five in 75 seconds of CPU; the
reviewed arm was stopped after more than five minutes without a result.
The 2HG replay therefore does not establish recovery, and the complete
arm remains default off. Artifacts:
`/workspaces/MagicDeckTester/build/scratch/reviewed-giants-beasts-gods-20261230/`.

## Non-clairvoyant replay and remaining coverage, 2026-12-31

At the shipped depth-five, 30-ms play profile with `MTG_NC_SEARCH=1`,
standard game 993 is turn five in both arms with the **same** play digest.
2HG game 487 is turn six in both arms (different play digests). The
earlier turn-four/turn-five and turn-five/turn-six gaps therefore depend
on knowing the post-shuffle future; neither survives this
non-clairvoyant check. The paired gate's remaining net gain is real in
the clairvoyant goldfish measurement, but those two losses do not show
a better sequence of the same selected casts.
The trace makes the distinction concrete: in standard 993 both
non-clairvoyant arms choose Wooded Foothills → Utopia Sprawl on turn one
and Forest → Utopia Sprawl on turn two. The clairvoyant baseline's
turn-one Forest, which led to the earlier win, is not chosen. In 2HG
487 the non-clairvoyant baseline still starts with Forest, but chooses
Utopia Sprawl instead of the clairvoyant baseline's Wild Growth; both
non-clairvoyant arms finish on turn six.

The provider now opts `OrderOpaqueCastsByRank` in with the full-order
flag, so the approved rank is also preferred when a selected cast set
contains a draw or reveal breakpoint. A separate paired trial forced
opaque rank ordering in
the reviewed arm: all 1,000 standard and 500 2HG games were byte-identical
to the reviewed arm without it, including each game's play digest and
work units. Artifacts are in `beasts-opaque-games/` under the batch path
above. The hook makes the complete order binding in that path without
a measured play or work change in the trial.

A focused follow-up corrects the special Kaheera slot for the selected
line: when Packleader is watching and Warchief is in hand but **not
selected**, Kaheera returns to ordinary position seven. When both are
selected, the payable-order walk retains the reviewed Warchief-first
rescue if Kaheera-first cannot pay the pair.

The integrated follow-up's first 300 standard and 150 2HG paired games
move one standard win earlier and one later; no 2HG win turn changes.
Standard game 24 is the slower case (turn four to five). Both arms have
the same first two turns. On turn three, the old arm chooses Herald of
Ilharg and the reviewed arm chooses Kaheera. That is a different selected
cast, rather than a better permutation of the same selected casts. The
old arm then draws Nykthos on turn four and wins with Kaheera plus
Packleader. With `MTG_NC_SEARCH=1`, both arms choose Kaheera on turn
three and win on turn five. On turn four, the reviewed arm casts
Packleader before Herald, which draws from Herald's entry; the old arm
casts Herald before Packleader.

The complete integrated gate is 1,000 standard and 500 2HG pairs.
Standard has three earlier wins (games 57, 333, 624) and two later
(24, 822), for one net turn saved; 139 play digests change. 2HG has one
earlier win (444) and two later (194, 286), for one net turn lost; 87
play digests change. Standard work rises 22,540,332 → 22,771,871 units
(1.0103×), with CPU 948,770 → 950,954 ms (1.0023×). 2HG work rises
16,182,026 → 16,265,008 units (1.0051×), with CPU 750,259 → 748,228
ms (0.9973×). The arm remains default OFF while the three new slower
seeds are classified.

Standard game 822 is turn four in the control and turn five in the
reviewed arm. Its games first diverge on turn two in land and selected
cast choice; that paired loss alone does not isolate a cast permutation.
The control's turn-three line nevertheless casts Herald of Ilharg then
Kaheera, and the trace records two +1/+1 counters on Herald from the
Kaheera cast. The reviewed ordinary rank places Kaheera before Herald.
A controlled same-board, same-selected-casts human-sequence fixture
confirmed the interaction: Herald → Kaheera produces the two counters;
Kaheera → Herald does not. The two fixtures are in
`/workspaces/MagicDeckTester/build/scratch/beasts-kaheera-20261231/`
as `herald-pair-herald_first.json` and `herald-pair-kaheera_first.json`.
This is a concrete counterexample to the ordinary pair preference and
needs a specific user-reviewed amendment before default adoption.

The 2HG slower games have distinct causes. Game 194 diverges on turn
two: both arms cast Wild Growth, but the reviewed arm first plays
Wooded Foothills and fetches a Forest while the control holds the
Foothills for turn three. The control then draws Gruul Turf on turn
three; the earlier fetch shuffle instead gives the reviewed arm Urza's
Incubator. The control's turn-five Bellower win depends on that
different draw path. This is a land-selection/future-draw divergence,
not a same-selected-cast permutation test; a non-clairvoyant replay has
not completed. Game 286 is a direct one. Both arms have
the same cards, draws, and selected casts through turn five. The old arm
casts Kaheera then Garruk's Packleader and wins on turn five; the
reviewed arm casts Packleader then Kaheera and leaves the opponent at
one life. A resident Herald of Ilharg gets two counters from either
cast, but only the mana-value-five Packleader cast deals its current
counter count to **each** opponent. Kaheera first makes that trigger
deal four to each head (eight total); Packleader first deals two to
each head (four total). Both arms deal thirteen combat damage. The
reviewed order draws a card from Kaheera's entry under Packleader, but
that card does not recover the turn-five win. A named Herald-aware
Kaheera/Packleader exception needs review; it cannot be silently
adopted. The 2HG per-turn traces are in `trace-2hg-plays/` under the
same scratch directory. A six-job non-clairvoyant replay of the three
newly slower seeds was stopped after more than six minutes of CPU work
without completing a game. It gives no recovery verdict; the direct
same-selected-cast counterexample already blocks default adoption.

`MTG_BEASTS_HERALD_ORDER` stages a default-OFF, Beasts-only prototype
for those two observed pairs. In a selected cast set, it moves an
ordinary Kaheera after a selected Herald, so Herald receives two
counters from Kaheera's cast. With a resident Herald, it moves Kaheera
before a selected Packleader, so the mana-value-five trigger sees the
extra counters. It preserves the user-approved early Kaheera slot for
the Packleader/Warchief draw interaction. The Release build passed.
Six targeted same-seed replays confirmed that the flag-off source matches
the reviewed arm: standard game 822 is turn five, 2HG game 194 is turn
six, and 2HG game 286 is turn six. With the prototype on, standard game
822 returns to turn four and 2HG game 286 returns to turn five; 2HG
game 194 remains turn six because its earlier fetch/draw divergence is
not one of these cast-pair issues. The 2HG game 286 trace shows the exact
Kaheera → Packleader swap; Herald has four counters when Packleader is
cast instead of two, and the opponent dies on the ensuing attack.
The complete 1,000 standard / 500 2HG same-seed gate found two faster
games and no slower game in each format against the reviewed full-order
arm. Standard games 24 and 822 both return from turn five to four;
2HG games 19 and 286 return from turn six to five. Play digests change
in 32 standard and 31 2HG games. Standard work falls from 22,771,871
to 22,610,411 units and CPU from 950,954 to 919,982 ms. 2HG work
falls from 16,265,008 to 16,195,152 units, while CPU changes from
748,228 to 755,738 ms (about 1% more).

Compared with the current generic order, the prototype is three faster
and zero slower in standard; in 2HG it is two faster and one slower.
The sole 2HG slower game is 194, the turn-two fetch/draw divergence
described above. At depth eight with no time budget and the play
profile ignored, the prototype holds Wooded Foothills on turn two,
draws Gruul Turf on turn three, and wins on turn five. The generic arm
also wins on turn five in that replay. User review of the two Herald
pair exceptions is pending, so this is not yet an approved order
amendment.

The Beasts-only smoke gate with both order flags on covered 1,000 depth-zero
standard games, 30 depth-three, 30 depth-five, and 10 depth-five 2HG.
All searched cases kept their win turns (five changed play digests).
The greedy depth-zero cell had three one-turn slowdowns (indices 414,
574, 611) and one one-turn gain (708). Targeted same-seed replays show
that all four turn changes also occur with the full reviewed order on
and the Herald exceptions off; none is caused by the proposed Herald
amendment. They change the selected spells rather than reverse a common
selected cast pair. In game 574, for example, the depth-zero full-order
line casts two Kaheeras instead of Kaheera plus Packleader on turn four.
This depth-zero cost remains to review when deciding whether to adopt
the full order, even though the searched gate above meets its turn bar.
All three depth-zero slower seeds tied the generic arm when replayed
with depth three / 10 ms and depth five / 30 ms (both order flags on).
They are greedy-only regressions in this gate, not searched losses.

The Beasts-only regression tier with both flags on covered 1,200 games
and passed all 915 scenario sanity checks. Its searched cells had zero
slower and one faster win; the depth-zero cell had one slower win
(game 309) and no faster win. The regression command exits nonzero only
because enabling the order changes the expected ground-truth fingerprint;
the per-game result was audited. Game 309's depth-zero slowdown is
recovered at depth three / 10 ms and depth five / 30 ms. On turn five,
the generic greedy line chooses and casts Kaheera then Herald, while
the reviewed greedy line chooses only Herald. A controlled human-order
fixture reconstructed the turn-five board and confirmed that both
selected spells are payable in either order; the Herald-first line also
gets Herald's two counters. Thus this observed depth-zero loss is a
selected-cast choice, not evidence that the reviewed permutation of a
fixed cast set is unaffordable. The reconstruction is not an exact
serialized game state, so it does not prove the solver offered the pair
in game 309. Artifacts are under
`/workspaces/MagicDeckTester/build/scratch/beasts-kaheera-20261231/`:
`herald-beasts-regression.out`, `herald-regression-d0-309-plays/`, and
`beasts-309-{kaheera_first,herald_first}-verified.json`.
