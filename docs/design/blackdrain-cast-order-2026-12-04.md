# Black Drain: the drafted cast order (2026-12-04) -- AWAITING THE USER

**Status: DRAFT, not implemented, not measured.** Cast order is a USER-owned decision. The USER asked for
it on 2026-12-04: *"We should write up a full cast order. I agree with the orderings you mentioned, but I
want to review an entire order with one item on each line."* The orderings agreed: Sanguine Bond, Exquisite
Blood and Tourach go before the cards that feed them.

**What plays today** (`--cast-order-report`, provider BlackDrain): the generic tiers.
- Every creature ranks 12 and they tie.
- Every noncreature ranks 20 and they tie, so creatures go before Sol Ring, Dark Ritual and both watchers.
- Within a tier the hand order decides.

Every card below was read from `src/cards/data/cards.json`.

## The order (revision 2; one item per line; earlier = first)

USER feedback on revision 1 (2026-12-04, verbatim): *"For the cast order: I think that our kill spells could at
the end and arguably second main? That way if there is any benefit to killing or shrinking our own creatures it
doesn't affect combat. I guess the only exception would be a Consuming Vapors to gain life which could put
Divinity of Pride above its threshold or to avoid losing floating mana. We should also place the abilities in the
cast order. As a side note, I would probably argue Dark Ritual above Sol Ring. The reason being that Dark Ritual ->
Sol Ring -> 4 drop is a workable line, but it doesn't work the other way around. Most of the rest looks good."*

### Main 1

1. The land drop -- nothing in the deck draws, so nothing wants to come before it (caveat A).
2. Dark Ritual -- {B}{B}{B} floats; one {B} can then pay Sol Ring's {1}. Ritual -> Sol Ring -> a 4-drop works off one Swamp; the reverse order does not.
3. Sol Ring -- its {C}{C} pays generic costs later in the turn.
4. Sanguine Bond -- watcher: every life gain after it drains the opponent.
5. Vito, Thorn of the Dusk Rose -- the same watcher on a body.
6. Exquisite Blood -- watcher: every opponent life loss after it gains us life. With Bond or Vito out, that is the loop.
7. Tourach, Dread Cantor (kicked when affordable) -- watcher: every opponent discard after it adds a counter; a kicked Tourach's own ETB discard counts.
8. Hymn to Tourach -- feeds Tourach.
9. Thoughtseize -- feeds Tourach.
10. Phyrexian Arena -- order-free (an upkeep trigger); {B}{B} devotion before Gray Merchant.
11. Liliana of the Dark Realms (cast) -- {B}{B} devotion before Gray Merchant.
12. Liliana -6 (emblem: Swamps tap for {B}{B}{B}{B}) -- as early as it can be activated: every Swamp still untapped then pays four times over for the rest of the turn.
13. Liliana +1 (Swamp to hand) -- order-free once the land drop is spent (caveat A covers the case where it is not).
14. Liliana -3 +X/+X on one of our attackers -- main 1, before combat (it pumps the attack).
15. Vampire Nighthawk -- order-free body; devotion.
16. Divinity of Pride -- order-free body: its +4/+4 applies only while we have 25 or more life, checked continuously whenever it was cast; its hybrid pips count toward devotion.
17. Phyrexian Obliterator -- order-free body; {B}{B}{B}{B} devotion.
18. Geralf's Messenger -- after the watchers: its "loses 2" sets off Exquisite Blood, which sets off Bond or Vito.
19. Massacre Wurm -- after the watchers: each opponent creature it kills is 2 more life loss for Exquisite Blood.
20. Nykthos, Shrine to Nyx activation ({2},{T}: {B} x devotion) -- the last mana source tapped in main 1, after every permanent above has raised devotion; it pays for Gray Merchant.
21. Gray Merchant of Asphodel -- after every other permanent (its drain = devotion, itself included) and after the watchers (its gain drains through Bond or Vito).
22. Consuming Vapors, main-1 EXCEPTION only -- when its life gain lifts us to 25 or more before combat (Divinity of Pride attacks as an 8/8), or when it would otherwise waste floating mana (a Dark Ritual's {B} left at the end of main 1). Otherwise it waits for main 2 (item 27).
23. Vito's activation ({3}{B}{B}: creatures gain lifelink until end of turn) -- last in main 1, just before combat: it uses whatever mana is left, and only attackers benefit.

### Combat

### Main 2

24. Go for the Throat -- after combat, so killing our own creature (a counterless Geralf's Messenger's undying re-drain) never costs an attacker; at the opponent's creatures only with Massacre Wurm out (the removal prune).
25. Doom Blade -- same reasoning as Go for the Throat (it can only hit the opponent's nonblack creatures here).
26. Bloodchief's Thirst (kicked when affordable) -- same reasoning as Go for the Throat.
27. Liliana -3 -X/-X -- after combat for the same reason (our counterless Messenger, or the opponent's creature with Wurm out).
28. Consuming Vapors -- after combat and after Gray Merchant: sacrificing our creature before combat would cost an attacker and, before Merchant, devotion. Merchant itself is a fine victim (gain 4, drained by Bond or Vito).
29. Toxic Deluge -- last (once implemented): with Massacre Wurm out and an opponent creature, the only case where it helps.

## Caveats (set-level; the table cannot show them)

- **A. Liliana before the land drop** when we hold no land and have a land drop left: her +1 finds the
  Swamp we then play. In that case items 11 and 13 move ahead of item 1.
- **B. Mana abilities other than Nykthos** (Swamps, Sol Ring) are not ordered: they are tapped as costs are paid.
  Nykthos is listed because WHEN it is tapped changes how much it makes.
- **C. Removal aimed at the opponent's creatures** is nearly inert (the opponent never blocks). It is offered only
  with Massacre Wurm out (the removal prune).
- **D. Ties**: none. Every card or ability has its own line, so hand order never decides.

## Main 1 vs main 2

Today every card may be cast in either main phase: the deck searches both (`uses_second_main=yes`, because removal
can target our own undying creatures). Revision 2 places kill spells, Liliana -X/-X and Consuming Vapors in MAIN 2
(Vapors keeps its main-1 exception); everything else stays as searched today. That placement is a main-phase
restriction to be built with the order, once the USER signs it off.
