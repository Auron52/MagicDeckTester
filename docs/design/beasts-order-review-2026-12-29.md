# Beasts: complete action-order draft

**Status (2026-12-31):** Full order USER approved with Urza's Incubator
immediately after Utopia Sprawl. This default-off implementation is superseded
by the newly approved Herald/Kaheera exceptions on the separate Beasts branch.
The previously observed two slower paired games disappear
under non-clairvoyant play; a disjoint paired sample after the selected-action
Kaheera correction has no slower games. This covers the current main deck's seventeen distinct nonland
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

The provider currently does not opt `OrderOpaqueCastsByRank` in. The
search therefore keeps plan order when a selected cast set contains a
draw or reveal breakpoint, even though the static report lists the
approved ranks. A separate paired trial forced opaque rank ordering in
the reviewed arm: all 1,000 standard and 500 2HG games were byte-identical
to the reviewed arm without it, including each game's play digest and
work units. Artifacts are in `beasts-opaque-games/` under the batch path
above. No measured case calls for the extra hook.

## Selected-action correction, 2026-12-31

The early Kaheera rank previously tested for Packleader on board and
Warchief **in hand**. The revised provider keeps Kaheera in her ordinary
slot until the selected cast order contains both her and Warchief. With
Packleader already on the battlefield, it moves Kaheera just before
Warchief only if the shared whole-turn prepay or sequential payer can
pay the resulting selected line. An unaffordable Warchief, a Warchief
left in hand, or no Packleader leaves the ordinary position. The
reviewed rank now also binds in draw/reveal sets through
`OrderOpaqueCastsByRank`; the earlier 1,500-pair opaque-only trial was
play-identical to the reviewed arm.

On a disjoint same-binary play check (standard 300 pairs at seed
15190001, 2HG 150 pairs at seed 15290001), the corrected reviewed arm
won three standard games one turn earlier and no game later. 2HG had
no win-turn changes. Standard work units were 7,201,782 → 7,190,918
and CPU ms 280,815 → 275,038; 2HG work was 5,425,172 → 5,422,949
and CPU ms 277,352 → 277,197. Play digests changed in 48 standard
and 29 2HG games. The focused Beasts test target passed its selected-line
case (56 assertions); the broader paired and full regression gates are
still pending. Artifacts:
`/workspaces/MagicDeckTester/build/scratch/reviewed-beasts-final-20261231/`.

The larger replay on the corrected binary repeated the earlier 1,000
standard and 500 2HG pairs. All 60 `.wins` files were byte-identical
to the earlier binary's files. Standard had five faster and one slower
game (993); 2HG had one faster and one slower game (487). Both slower
games retained their earlier play digests, so the non-clairvoyant
classification above applies to this exact implementation. Standard
work units were 22,594,235 → 22,493,533 and CPU ms 939,020 → 927,577;
2HG work units were 18,297,998 → 18,265,353 and CPU ms 828,472 →
817,855. The new selected-action condition and opaque binding did not
alter these sampled games. A 40-game mana-oracle run at seed 15300001
had zero MISS, verified play identity, and two ORACLE-GAP flags from
Migloz pump/green-float outcomes. The same two flags, with identical
plan and detail text, occur with the reviewed order off. They are an
oracle modeling issue independent of this order. The full
regression gate remains open for the superseding implementation.
