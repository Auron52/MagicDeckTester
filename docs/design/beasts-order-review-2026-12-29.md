# Beasts: complete action-order draft

**Status (2026-12-30):** Full order USER approved with Urza's Incubator
immediately after Utopia Sprawl; implementation and validation pending. This covers the current main deck's seventeen distinct nonland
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
