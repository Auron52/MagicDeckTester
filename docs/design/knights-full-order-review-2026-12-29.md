# Knights: reviewed current-list cast order

**Status (2026-12-30):** USER approved the full order with one conditional
Acclaimed Contender position. The default-off paired game gate tied every
win turn, and the focused conditional-position test passed 22 assertions.
The reviewed order is staged default on. Its current-source paired gate
and full shared smoke gate passed the per-game win-turn audit.
The current `MTG_KNIGHTS_ORDER` is
USER-reviewed and default ON, but eight different creatures still tie at
rank 10. This order gives every distinct main-deck card its own row.
`MTG_KNIGHTS_FULL_ORDER=0` restores the earlier ranks.

The current main deck has 11 distinct nonland cards. The deck is
single-main, so every action below happens before combat. Aether Vial
puts use the position of the creature put; a put does not trigger Worthy
Knight's *cast* watcher. A Vial put of Worthy Knight still occupies its
reviewed position before Contender.
The mana analyzer can test another legal sequence, but this reviewed
order asserts that none of those sequences plays better for the same
selected actions. A counterexample needs its specific cause reviewed.

| Position | Card/action | Reason |
|---:|---|---|
| Land | Play the land | No draw in the deck; the searched plan may choose the payable drop. |
| 1 | Cast Worthy Knight | Its cast watcher makes a token from every later Knight cast. |
| 2 | Cast Dauntless Bodyguard | First of the previously tied bodies; same-turn combat effect is static or inert in the goldfish model. |
| 3 | Cast Venerable Knight | One-mana body before costlier tied bodies. |
| 4 | Cast Inspiring Veteran | Lord before the remaining bodies as a stable tie-break. |
| 5 | Cast Marshal of Zhalfir | Lord before the remaining bodies. |
| 6 | Cast Adeline, Resplendent Cathar | Attacker/count payoff; static result by combat. |
| 7 | Cast Benalish Marshal | Lord; its triple-white cost remains subject to the payable fallback. |
| 8 | Cast Knight Exemplar | Lord; its protection is inert against the goldfish opponent. |
| 9 | Cast Haytham Kenway | Last of the previously tied bodies. |
| Conditional after Worthy Knight | Cast Acclaimed Contender | Insert once after the selected earlier casts or Vial puts establish at least one other Knight on the board in goldfish; prefer two in 1v1/nonclairvoyant play to protect the dig against removal. Then place it before the remaining Knights to maximize the live ETB dig. If no selected earlier action can establish the gate, leave it after the other Knights. |
| 11 | Cast Aether Vial | A newly cast Vial cannot put a creature until it gets a charge counter. |

The first, conditional Contender and last positions
preserve the adopted Knights rule from 2026-08-19. Positions 2–9 follow
the explicit order in the 2026-10-14 draft. That draft argued their
entry order has no same-turn board effect, but hand-order ties can still
change finite-budget search behavior. Full unique ranks need a scoped
default-OFF implementation and paired standard/2HG validation. The existing
Contender rank reads only the board at the main's start; the reviewed condition
also reads the selected casts or Vial puts, so a plan-level placement is required.
Do not broaden the Knights clause in the
shared `VialProvider` while implementing the unique ranks.


## Current-list name audit (2026-12-29)

The current main-deck land names covered by the land-drop row are **Plains**, **Unclaimed Territory**, **Secluded Courtyard**, **Tournament Grounds**. The land drop and each land activation remain separate actions under the existing deck rules.

## Current-source paired gate, 2026-12-30

The first default-off `MTG_KNIGHTS_FULL_ORDER` arm tied all win turns in
1,000 standard and 500 2HG paired games. Play digests changed in 280
standard and 165 2HG games. Standard work units were 938,336 before
versus 941,415 reviewed; 2HG units were 1,771,988 versus 1,770,702.
The full-order arm is visibly exercised without a slower paired game.
The focused test for Contender's selected-cast position passed all 22
assertions. Artifacts:
`/workspaces/MagicDeckTester/build/scratch/knights-full-order-20261230/`.

After rebasing only the Knights changes onto shared commit `6945812c6`
and enabling the reviewed order by default, a fresh 1,000-standard /
500-2HG paired gate again tied **every win turn**. Play digests changed
in 276 standard and 165 2HG games. Standard work units were 938,336
old versus 938,322 reviewed; 2HG units were 1,771,988 versus
1,771,913. CPU was 30,313 versus 30,772 ms in standard and 73,603
versus 75,017 ms in 2HG.
Artifacts: `/workspaces/MagicDeckTester/build/scratch/knights-current-20261230/`.

The full shared smoke gate completed on 2026-12-31: 330 unchanged
configurations and four expected Knights fingerprint changes. The 138
searched and 243 d0 changed games all kept their win turns; every searched
change belongs to a Knights row (95 standard d5, 21 standard d3, 22 2HG d5).
No other deck changed play. The four Knights ground-truth rows and their
per-game logs were promoted after the audit.
