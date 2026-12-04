# Black Drain: the drafted cast order (2026-12-04) -- AWAITING THE USER

**Status: REVISION 3, USER-reviewed ("Everything else in the order looks good to me"); to be built and measured.** Cast order is a USER-owned decision. The USER asked for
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

USER on revision 2 (2026-12-04, verbatim): *"Shouldn't Liliana -6 emblem not go just after the land drop? Is
nykthos actually in the list or just the sideboard? Everything else in the order looks good to me."* -> revision 3:
Liliana's activations of a Liliana ALREADY on the battlefield move to the front, and Nykthos is dropped (it is
sideboard only: main 60 holds no Nykthos). A Liliana activates once per turn, so items 1, 3, 14, 15 and 27 are
alternatives for one Liliana.

1. Liliana +1 (Swamp to hand), a Liliana already in play -- only when we hold no land and the land drop is unused: it finds the Swamp we then play.
2. The land drop -- nothing in the deck draws, so nothing else wants to come before it.
3. Liliana -6 (emblem: Swamps tap for {B}{B}{B}{B}), a Liliana already in play with 6+ loyalty -- before anything is tapped, so every Swamp (the new one included) pays four times over this turn.
4. Dark Ritual -- {B}{B}{B} floats; one {B} can then pay Sol Ring's {1}. Ritual -> Sol Ring -> a 4-drop works off one Swamp; the reverse does not.
5. Sol Ring -- its {C}{C} pays generic costs later in the turn.
6. Sanguine Bond -- watcher: every life gain after it drains the opponent.
7. Vito, Thorn of the Dusk Rose -- the same watcher on a body.
8. Exquisite Blood -- watcher: every opponent life loss after it gains us life. With Bond or Vito out, that is the loop.
9. Tourach, Dread Cantor (kicked when affordable) -- watcher: every opponent discard after it adds a counter; a kicked Tourach's own ETB discard counts.
10. Hymn to Tourach -- feeds Tourach.
11. Thoughtseize -- feeds Tourach.
12. Phyrexian Arena -- order-free (an upkeep trigger); {B}{B} devotion before Gray Merchant.
13. Liliana of the Dark Realms (cast) -- {B}{B} devotion before Gray Merchant.
14. Liliana +1 -- a Liliana that has not activated this turn (e.g. the one just cast).
15. Liliana -3 +X/+X on one of our attackers -- main 1, before combat (it pumps the attack).
16. Vampire Nighthawk -- order-free body; devotion.
17. Divinity of Pride -- order-free body: its +4/+4 applies only while we have 25 or more life, checked continuously whenever it was cast; its hybrid pips count toward devotion.
18. Phyrexian Obliterator -- order-free body; {B}{B}{B}{B} devotion.
19. Geralf's Messenger -- after the watchers: its "loses 2" sets off Exquisite Blood, which sets off Bond or Vito.
20. Massacre Wurm -- after the watchers: each opponent creature it kills is 2 more life loss for Exquisite Blood.
21. Gray Merchant of Asphodel -- after every other permanent (its drain = devotion, itself included) and after the watchers (its gain drains through Bond or Vito).
22. Consuming Vapors, main-1 EXCEPTION only -- when its life gain lifts us to 25 or more before combat (Divinity of Pride attacks as an 8/8), or when it would otherwise waste floating mana (a Dark Ritual's {B} left at the end of main 1). Otherwise it waits for main 2 (item 28).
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

- **A. A Liliana CAST this turn** whose +1 would find the land drop's Swamp: she is cast before the land drop
  (items 13-14 ahead of item 2) when we hold no land and can pay for her without it.
- **B. Mana abilities** (Swamps, Sol Ring) are not ordered: they are tapped as costs are paid.
- **C. Removal aimed at the opponent's creatures** is nearly inert (the opponent never blocks). It is offered only
  with Massacre Wurm out (the removal prune).
- **D. Ties**: none. Every card or ability has its own line, so hand order never decides.

## Main 1 vs main 2

Today every card may be cast in either main phase: the deck searches both (`uses_second_main=yes`, because removal
can target our own undying creatures). Revision 2 places kill spells, Liliana -X/-X and Consuming Vapors in MAIN 2
(Vapors keeps its main-1 exception); everything else stays as searched today. That placement is a main-phase
restriction to be built with the order, once the USER signs it off.
