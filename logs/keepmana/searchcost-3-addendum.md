# Addendum for search-cost agent #3: the Ulamog target heuristic (parent, 2026-12-05)

USER rulings, verbatim, binding:
- *"1. Yes, that makes sense to me. There is nothing on our end that we want to remove. Also, I don't believe we really care what it hits on the opponent's side so we should just choose 2 permanents and call it a day."*
- On the forced own-side case (CR 603.3d: the opponent has too few permanents, so the mandatory trigger must take ours):
  *"2. Fixed seems fine as well, but we should work on a good heuristic for this. We might need to be careful of exiling too many lands as that greatly decreases our ability to store mana. Preferably we would target useless effects like extra store mana cards first."*

## Task
Turn `DecisionProvider::CastTriggerTargetOrder`, for Keep Mana's provider, into a ONE-option restriction. The provider supplies a fixed ranked list, and the trigger takes the first N legal targets. This applies to both Ulamog, the Ceaseless Hunger (exile 2) and Ulamog, the Infinite Gyre (destroy 1).

Rank (first = targeted first):
1. Opponent permanents, in a fixed deterministic order.
2. Our "useless effects". Use generic predicates by params where the code allows. Parent's draft, for the USER to amend:
   - a. A mana-retention permanent whose effect another permanent of ours already covers. Examples: a 2nd or later Horizon Stone; a Horizon Stone while a Kruphix of ours is in play (Kruphix converts ALL unspent mana, so the Stone adds nothing). Omnath is never "covered", since it attacks.
   - b. Exploration while we hold no land in hand.
3. Lands, as late as possible (USER: exiling lands cuts how much mana the untappers can store).
   - Among lands, the least mana per untap first: a single-mana land before Breeding Pool and before Simic Growth Chamber (2 mana).
   - A tapped land before an untapped one this turn.
   - Eye of Ugin and an unused Myriad Landscape last among lands.
4. Last, and only if forced: the sole retention permanent, Omnath, untappers, our Eldrazi.

## Also
- Report how often the forced own-side case happens: the goldfish opponent's permanents at Ulamog cast time, from your predecessor's probe.
- A/B the restriction (Keep Mana only moves): units and avg win turn, with every slower game at d8 b0.
- Unit cases.
- It is a USER-approved lossy provider prune, so it is default ON once validated. Report the ranking used, so the USER can amend it.

## USER, on the ranking above (verbatim)
*"That order is probably okay. Realistically we won't need to exile most of those essentially ever, especially as we should never cast the second Ulamog."*

So:
- The ranking above is approved as drafted.
- **New USER prune: never cast a second Ulamog while we control one.** The legend rule keeps one anyway, and its cast trigger can only cost us.
  - Build it as a provider restriction on Keep Mana's cast menu.
  - Keep it generic in its predicate where possible: a legendary permanent spell with the same name as one we control, whose only cast-time effect is removal (exile/destroy targets).
  - It must NOT catch Emrakul. A second Emrakul cast still takes an extra turn, which is the deck's loop.
  - Unit case: Ulamog in play + Ulamog in hand with enough mana -> not offered. Emrakul in the same spot -> still offered.
  - A/B it together with the target prune.
