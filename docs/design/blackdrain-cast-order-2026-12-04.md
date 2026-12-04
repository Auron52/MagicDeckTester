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

## The order (one item per line; earlier = cast first)

1. The land drop -- nothing in the deck draws, so nothing wants to come before it (caveat A).
2. Sol Ring -- mana first: its {C}{C} pays generic costs later in the turn.
3. Dark Ritual -- its {B}{B}{B} floats for the rest of the main phase.
4. Sanguine Bond -- watcher: every life gain after it drains the opponent.
5. Vito, Thorn of the Dusk Rose -- the same watcher on a body.
6. Exquisite Blood -- watcher: every opponent life loss after it gains us life. With Bond or Vito out, that is the loop.
7. Tourach, Dread Cantor -- watcher: every opponent discard after it adds a counter; a kicked Tourach's own ETB discard counts.
8. Hymn to Tourach -- feeds Tourach.
9. Thoughtseize -- feeds Tourach.
10. Phyrexian Arena -- order-free (an upkeep trigger); {B}{B} devotion before Gray Merchant.
11. Liliana of the Dark Realms -- +1 is order-free; {B}{B} devotion before Gray Merchant (caveats A and B).
12. Vampire Nighthawk -- order-free body; devotion.
13. Divinity of Pride -- order-free body (the +4/+4 is static); its hybrid pips count toward devotion.
14. Phyrexian Obliterator -- order-free body; {B}{B}{B}{B} devotion.
15. Geralf's Messenger -- after the watchers: its "loses 2" triggers Exquisite Blood, which triggers Bond or Vito.
16. Massacre Wurm -- after the watchers: each opponent creature it kills is 2 more life loss for Exquisite Blood.
17. Go for the Throat -- after Wurm (a creature Wurm kills is worth 2 life; destroying it first throws that away); after Messenger (an undying re-drain needs it on the battlefield).
18. Doom Blade -- the same reasoning as Go for the Throat.
19. Bloodchief's Thirst -- the same reasoning as Go for the Throat.
20. Gray Merchant of Asphodel -- after every other permanent (its drain = devotion, itself included) and after the watchers (its gain drains through Bond or Vito).
21. Consuming Vapors -- after Gray Merchant: sacrificing our own creature earlier would lower Merchant's devotion. Merchant itself is a fine victim (gain 4, drained by Bond or Vito).
22. Toxic Deluge -- last: it shrinks our own creatures too. After Merchant so devotion is counted first, and after the Messengers so their undying re-drains happen.

## Caveats (set-level; the table cannot show them)

- **A. Liliana before the land drop** when we hold no land and have a land drop left: her +1 finds the
  Swamp we then play.
- **B. Liliana's -3 on our own creature** (-X/-X on a counterless Messenger for an undying re-drain) needs
  that creature on the battlefield: Liliana moves after Geralf's Messenger in that line.
- **C. Nykthos** is a land, so it is not cast and not in the list. It adds mana equal to our devotion, so
  every permanent cast before the spell it pays for raises its output. Items 10-16 before Gray Merchant
  already give that shape.
- **D. Removal aimed at the opponent's creatures** is nearly inert (the opponent never blocks). Its only
  goldfish value is the Massacre Wurm drain, hence items 17-19 after the Wurm.
- **E. Ties**: none. Every card has its own line, so hand order never decides.

## Main 1 vs main 2

Today all of these may be cast in either main phase: the deck searches both (`uses_second_main=yes`,
because removal can target our own undying creatures). This draft does not change that.
