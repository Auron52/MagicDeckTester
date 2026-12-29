# Elves and Wellwisher Elves: complete cast-order review draft

Status: **proposal, not adopted**. The existing 2026-12-06 USER-reviewed
Elves list is default OFF for `decks/Elves` and ON for Wellwisher Elves.
This document makes every named cast and non-mana activation's place
distinct, and puts the two measured amendments in front of a fresh review.
The live table and ladder are `ElvesBaseProvider::ElvesExplicitOrder` and
`ElvesBaseProvider::ArrangeCastOrder` in `DecisionProviders.cpp`.

## Preferred order

`E` means decks/Elves, `W` means Wellwisher Elves; `B` means both. Every
rank below is distinct. A land drop is decided separately by the search;
Wirewood Lodge's untap is a **mana-payment** action and stays under the
mana engine, as the USER directed on 2026-12-06. Copies of the same card
share their card's position.

| rank | decks | cast or non-mana ability | reason |
|---:|:---:|---|---|
| 0 | E | Cast Marwyn, the Nurturer | First when payable; otherwise as soon as the ladder can pay her. |
| 10 | E | Cast Concordant Crossroads | Haste enabler; see the conditional placement below. |
| 20 | B | Cast Llanowar Elves | First one-mana mana Elf. |
| 21 | B | Cast Elvish Mystic | Same output as Llanowar; fixed tie break. |
| 22 | W | Cast Fyndhorn Elves | Same output; fixed tie break. |
| 30 | W | Cast Pelt Collector | Before the other one-mana bodies it watches. |
| 40 | B | Cast Taunting Elf | Existing reviewed first position of this group. |
| 41 | B | Cast Joraga Warcaller without kicks | One-mana body; kicked form is later. |
| 42 | B | Cast Allosaurus Shepherd | One-mana body; its 5/5 ability is later. |
| 50 | W | Activate Imperious Perfect to make an Elf | Non-mana activation; creates a body for later scaling. |
| 60 | E | Cast Leaf-Crowned Visionary | Retain the reviewed position after the one-mana Elves. |
| 70 | B | Cast Priest of Titania | Scaled dork before the lords and dearer bodies. |
| 80 | B | Cast Elvish Clancaller | Lord grows a Priest or Archdruid already on the board before its tap. |
| 90 | W | Cast Wellwisher | Life activation is later. |
| 100 | B | Cast Elvish Archdruid | Scaled dork and lord. |
| 110 | W | Cast Imperious Perfect | Lord; token activation has its own position. |
| 120 | B | Cast Ezuri, Renegade Leader | Pump activation has its own position. |
| 130 | E | Cast Galadhrim Brigade without squad | Squad form is later. |
| 140 | W | Cast Reclamation Sage | Existing reviewed position. |
| 150 | W | Cast Dwynen, Gilt-Leaf Daen | Existing reviewed position. |
| 160 | E | Cast Immaculate Magistrate | After cheaper Elves, including Clancaller. |
| 170 | B | Activate Elvish Clancaller to fetch another | Non-mana activation. |
| 180 | B | Cast Genesis Wave | X uses mana left after setup casts. |
| 190 | B | Cast Joraga Warcaller with kicks | Mana sink, after ordinary setup. |
| 191 | E | Cast Galadhrim Brigade with squad | Mana sink, after ordinary setup. |
| 200 | E | Activate Immaculate Magistrate for counters | After Elf entry. |
| 210 | B | Activate Allosaurus Shepherd for 5/5 Elves | After Elf entry. |
| 220 | B | Activate Ezuri for +3/+3 and trample | Combat pump after Elf entry. |
| 230 | W | Activate Wellwisher for life | Non-attacker after combat. |

Ranks 21, 22, 41, 42 and 191 split old ties. They are **new proposed
details**, not part of the previous USER review. The rest preserve the
old table's relative order. This table covers every main-deck cast and
non-mana activation in both lists. Wellwisher's sideboard has Gladecover
Scout and Elvish Visionary, but its main deck has no wish; the runner
does not make a wishless sideboard available to cast. Those two cards
therefore need no cast position for the current goldfish deck. If a wish
is added, review their positions as part of that deck update.

## Conditional placement and payment ladder

1. Prefer the table order. If the same line casts Concordant Crossroads
   **without** a mana creature that could use its haste in that line,
   place Crossroads after the listed casts. This is the measured
   `MTG_ELVES_ORDER_XROADS_LATE` proposal. If the line casts a mana dork,
   keep Crossroads early so the dork can tap this turn.
2. If that ideal order cannot pay the whole line, try the existing haste
   rungs: move the cheapest scaled mana dorks ahead of the other bodies,
   first one, then more as needed.
3. If Marwyn-first still cannot pay, delay her one position at a time,
   taking the first payable candidate.
4. The current implementation then tries the legacy comparator order and
   chooses the candidate with the fewest dropped actions if none pays in
   full. This **fallback is part of the review request**; it must not be
   silently treated as an approved generic override.

The unconditional `MTG_ELVES_ORDER_VIS_FIRST` proposal is excluded. On the
current engine it changes 2HG seed `9462001+191` from Priest on T2 to a
second Warcaller and loses T4 to T5, including at depth 8 with unlimited
budget. `listX` without that hoist wins T4.

## Evidence and validation still needed

On PHANTOM source `1d37e0e50`, `listX` (the existing list plus the
Crossroads condition) ties the current generic order in all seven
historical depth-8 Elves losses, both at shipped d6/b20 and exact d8/b0.
See `logs/cast-order-rules/report.md` section 16 on branch
`wip/cast-order-rules-20261228` and the manifests in
`build/scratch/cast-order-rules/`. This targeted recheck does not establish
that the complete order is ready to enable.

A new 2,000-standard / 1,000-2HG paired sample on the same binary found
24 faster / 2 slower standard games and 19 faster / 8 slower 2HG games.
Nine of those ten slower games still lose a turn at exact depth 8 with no
budget limit. The existing list without Crossroads-late gives the same
result in all ten, so the present proposal **fails the adoption bar**.
In representative traces the listed Visionary-before-Priest priority
leads the search to choose a weaker early mana plan; a separate payment
trial accounts for one more loss. See the cast-order report section 19.
The full sample of unconditional Visionary-first has 21 faster / 0 slower
standard games and 19 faster / 3 slower 2HG games, compared with the
generic order. Its exact-depth loss at historical 2HG seed `9462001+191`
still rules it out. Moving Visionary after Priest (prototype rank 75)
leaves all nine unrecovered `listX` losses at T5 in the exact replay, so
that prototype has been reverted. The table above remains the previously
reviewed list, not an adopted amendment.

Before a USER default decision: repair or remove every remaining
unrecovered slowdown. Repeat the full
paired A/B on disjoint standard and 2HG seeds and measure CPU and work.
Then implement and measure the unique ranks against the validated
amended baseline. Check the oracle census
and focused provider tests. Bring the exact table, ladder, outcome deltas
and remaining losses to the USER for approval; until then Elves stays OFF
and Wellwisher keeps its current reviewed order.
