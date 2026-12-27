# DRAFT cast orders: Cantrips, Planeswalkers, Triple Triad

**Status: USER-REVIEWED 2026-12-27 (answers at the end: Cantrips and Triple orders OK as drafted, PW table adopted as
the one-per-line order).** Nothing is built yet.

Why: USER 2026-12-27, *"Same with Cast Order. Realistically these both should be part of the process. A candidate
should be recommended by AI and I review it + provide feedback."* Today none of these three providers overrides
`CastOrderRank`. Each uses the generic order (creatures 10, noncreature spells 20), so cards of the same tier fall
back to hand order.

Format (USER 2026-12-26): *"we should make the order full with one item per line. I don't like unlisted orders
because they act different based on hand order."*

How to read these orders:
* Every nonland card in the main deck has its own rank. Lower ranks are cast earlier.
* The order only sequences the casts a plan has already chosen. It never selects the cards, so nothing becomes
  unfindable.
* Lands are not listed: their position is the searched land-slot axis.
* Exceptions read visible information only.
* Engine fact behind several reasons: inside one plan, every loyalty or board activation runs in a trailing pass after
  all of the plan's casts (`TurnSolver::OrderTrailingActivations`). The exception is an activation carried by its own
  cast (a walker cast together with its ability), which resolves at that cast's position.

---

## Cantrips (12 nonland names)

| # | Card | Reason |
|---:|---|---|
| 1 | Guttersnipe | Payoff first, so every later instant or sorcery deals 2 damage. It is also a body before Fiery Inscription's Ring temptation. |
| 2 | Talrand, Sky Summoner | Second payoff, cast before the spells (a Drake for each). It is placed before Fiery Inscription so the Ring has every creature to choose from as bearer. |
| 3 | Fiery Inscription | Last payoff. Its enter trigger (the Ring tempts you) then sees the bodies above. Today this card ties with the spells at generic rank 20. |
| 4 | Manamorphose | Free: it refunds its 2 mana and draws, so it digs before any mana is committed. Its any-colour mana also fixes the casts after it. USER: *"I recommend prioritizing "free" cantrips like Manamorphose and Gitaxian Probe"*. |
| 5 | Gitaxian Probe | Free when paid with life. It draws before the selection spells. |
| 6 | Brainstorm | Before the scry and shuffle cantrips, so they can clear the two cards it puts back. Preordain's scry 2 sees exactly those two. |
| 7 | Preordain | Scry 2 right after Brainstorm can bottom both put-back cards, then draws a fresh one. |
| 8 | Ponder | Its shuffle option can also clear put-back cards. It looks at 3. |
| 9 | Sleight of Hand | It takes one of the top two, so it is weaker as a cleaner (it would take a put-back card). Placed after the scry/shuffle spells. |
| 10 | Opt | Scry 1. The weakest selection, and an instant, so it is the most flexible to hold. |
| 11 | Lightning Bolt | Draws nothing, so it goes after every draw spell. The chain digs for fuel first, and Bolt spends what is left. |
| 12 | Portent | Its draw comes next upkeep and it arranges next turn's top 3. Casting it last means the cards it looks at really are next turn's. |

Exceptions: none proposed.

---

## Planeswalkers (21 nonland names)

| # | Card | Reason |
|---:|---|---|
| 1 | Oath of Nissa (the first copy) | Its static lets mana of any colour cast walkers, which fixes every walker cast after it. Its dig adds a card this main. USER: *"Essentially extra Oath of Nissa go after Bolas' ability whereas the first goes before."* |
| 2 | Birds of Paradise | Cheap and order-neutral (sick this turn). Fixed early to keep the order total. |
| 3 | Doubling Season | Before EVERY walker: it doubles the loyalty a walker enters with, and the tokens. |
| 4 | Oath of Liliana | Its end-step Zombie counts any walker that entered this turn, so its position does not matter. Before the walkers for a stable order. |
| 5 | Ral Zarek | When cast together with his +1, the +1 untaps one of our mana permanents, which gives more mana for the casts after him. |
| 6 | Jace, the Mind Sculptor | Card flow early: when cast with his 0, the 3 cards drawn are in hand while the turn is still being decided. |
| 7 | Narset, Parter of Veils | -2 digs for a noncreature, nonland card (a walker, Doubling Season or an Oath), before the walkers that card might join. |
| 8 | Teferi, Time Raveler | -3 draws a card. |
| 9 | Sorin, Grim Nemesis | +1 puts a card into hand (and drains). Placed with the card-flow walkers. |
| 10 | Chandra Nalaar | Damage. Order-neutral among the damage walkers; fixed here. |
| 11 | Ajani Vengeant | Damage or lock. Order-neutral; fixed here. |
| 12 | Nicol Bolas, Planeswalker | Order-neutral; fixed here. The extra-Oath exception below anchors on his ability. |
| 13 | Karn Liberated | Exile. Order-neutral; fixed here. |
| 14 | Kaya, Orzhov Usurper | Order-neutral; fixed here. |
| 15 | Gideon, Ally of Zendikar | Token maker (a 2/2 Knight). Before Garruk and Nissa, which read or pump creatures. |
| 16 | Elspeth, Sun's Champion | Token maker (three 1/1s). |
| 17 | Oko, Thief of Crowns | Food, or a 3/3 Elk. A body before Garruk and Nissa. |
| 18 | Vraska the Unseen | With Doubling Season, -7 makes Assassin tokens. A token maker. |
| 19 | Garruk, Primal Hunter | -3 draws equal to the greatest power among our creatures, so he goes after every body maker. His +1 Beast is also counted by Nissa's -2. |
| 20 | Nissa, Voice of Zendikar | -2 puts a counter on each creature we control, so she goes after every token maker. |
| 21 | Liliana of the Veil | LAST: when cast with her +1, each player discards. Casting her last means we have already cast everything we wanted, so the discard takes only what is left. |

Exceptions (visible only):
* **The extra Oath of Nissa.** USER-RULED and already built (batch G, `CastFollowsActivation`, `MTG_PW_EXTRA_OATH_LATE`).
  When an Oath of Nissa of ours is already on the battlefield, the Oath cast from hand runs after Nicol Bolas,
  Planeswalker's activation in that plan.

---

## Triple Triad (15 nonland names)

| # | Card | Reason |
|---:|---|---|
| 1 | Utopia Sprawl | A 1-mana land Aura on an untapped Forest gives its mana back the same turn, so it pays for the rest of the turn. USER: *"the land enchantments should be stacked on a forest (preferably a stomping ground or the like)"*. |
| 2 | Wild Growth | Same reason (+{G}). |
| 3 | Overgrowth | Net -1 mana the turn it lands. After the 1-mana Auras, before the bigger spells it helps pay for. |
| 4 | Arbor Elf | Sick this turn, so its position does not matter; fixed with the mana pieces. |
| 5 | Voyaging Satyr | Same. |
| 6 | One with the Multiverse | Before every spell it can make free. Its once-per-turn free cast is live the turn it lands, so a later Triad or Eldrazi in the same main can be that cast. |
| 7 | Triple Triad | Before the tutors, so each card they stack is what Triad exiles at our next upkeep. |
| 8 | Kozilek, Butcher of Truth | Its cast trigger draws 4. As the first creature, those cards are in hand for the rest of the turn. |
| 9 | Emrakul, the Aeons Torn | Its extra-turn trigger does not depend on position. Fixed here. |
| 10 | Ulamog, the Ceaseless Hunger | Its cast trigger exiles two permanents (the opponent's first). Fixed here. |
| 11 | Platinum Emperion | "Your life total can't change", so it goes after anything this turn that pays life. |
| 12 | Terastodon | Last creature. It destroys up to three of OUR noncreature permanents, so they have already been tapped for this turn's other casts. |
| 13 | Enlightened Tutor | The tutors go last. Each one stacks a card on top for Triad's upkeep flip or next draw, and anything after it (Kozilek's draw, a shuffle) would disturb that card. Enlightened Tutor is first of the three: USER *"Enlightened Tutor is the weakest of the search-to-top effects"*. |
| 14 | Worldly Tutor | Before Congregation, so it does not bury Congregation's ordered package. |
| 15 | Congregation at Dawn | LAST: its 3-card package is ordered as a unit, so nothing cast after it should disturb it. USER: *"I essentially always hold it"*. |

Exceptions (visible only):
* **Fetchland cracks and the stacked top.** Cracking a fetchland shuffles the library. Any same-main crack must run
  before a tutor-to-top, never after it. This is the activation order, not a cast rank, so it needs a check that the
  trailing pass already respects it. USER: *"in this deck I would only consider holding if we have a topdeck setup
  that we don't want to disturb."*

---

## Open questions for the USER

1. **Cantrips:** is the Brainstorm-then-cleaner sequence right (Brainstorm, then Preordain or Ponder clears the
   put-backs)? Or do you prefer Brainstorm late in the chain?
2. **Cantrips:** should Lightning Bolt go after the draw spells? You noted an even number of Bolts saves casts.
3. **Planeswalkers:** walker-vs-walker order mostly does not matter, because their abilities run after every cast. Is
   there a sequencing you use? For example: Ral first for the untap, Liliana last for the discard, and the token
   makers before Garruk and Nissa.
4. **Triple Triad:** One with the Multiverse before Triple Triad, so Triad can be its free cast when both are in hand.
   Or would you rather save the free cast for an Eldrazi?
5. **Triple Triad:** the tutor order is Enlightened, then Worldly, then Congregation last. The last one cast ends up on
   top, where Triad flips it. Does that match how you stack them?

---

## USER answers (2026-12-27), verbatim, and what follows from them

> 9. That seems okay to me. Though if we want to be really smart about it you would Brainstorm, ponder or preordain and try
> to use single draws when the cards on top are good and cards that allow us to get rid of them when they are bad. This
> might be a bit too tricky for how our cast order is designed, though.
> 10. Bolts going at the end (particularly trying to finish off the opponent) seems okay.
> 11. Let's make a order with one per line, but yes you are right that most of the time it doesn't matter that much. Your
> idea seems reasonable.
> 12. I think that order is reasonable, since we might choose to free cast the Triple Triad if nothing else good shows up.
> Though that also relies on us actually handling this case that way. If we don't apply the free cast there it might not
> work.
> 13. The order shouldn't matter much here because they all mess each other up. Incidentally a potential prune case, since
> casting multiple of these without casting or drawing the top card is going to be dominated by holding the one that was
> wasted, except maybe due to clairvoyance.

* **Cantrips:** the 12-line order stands as drafted, Bolt late. The "smart" sequencing in answer 9 (after a Brainstorm,
  pick a single-draw spell when the top is good and a scry/shuffle spell when it is bad) depends on what the top cards
  are, so it is not a fixed rank. It belongs to the search, which sees the revealed top after each cantrip resolves and
  can branch on the next spell; the order only breaks ties. Noted, not built.
* **Planeswalkers:** the 21-line table above is the order.
* **Triple Triad:** the 15-line order stands; tutor order is a don't-care (answer 13).
* **OWED before Triple adoption (answer 12):** prove the same-main line "cast One with the Multiverse, then free-cast
  Triple Triad from hand" is findable. The engine offers the free cast generically for any hand spell once One with the
  Multiverse is on our battlefield (TurnSolver cast sources, `free_mana_source_number`), but no unit test or scenario
  covers a plan that casts One with the Multiverse and uses its free cast LATER IN THE SAME MAIN. Add a scenario; if it
  fails, it is a completeness bug to fix, not a reason to reorder.
* **Prune proposal from answer 13 (Triple, to build and measure; the default is the USER's):** do not cast a second
  search-to-top tutor while the card a previous tutor stacked is still unconsumed on top, when that stack already holds
  as many cards as we will consume before our next decision. Caveat found while writing it: with Triple Triad on our
  battlefield the next turn consumes TWO top cards (Triad's upkeep exile, then the draw), so two stacked tutors can both
  pay off; the bound must count Triad (and Congregation's own 3-card package). It is a heuristic, not a sound fold
  (casting now can use mana that would be idle, and holding keeps the option), so: lever, held-out A/B, d8 recovery, then
  the USER decides the default.

USER clarification of the prune (2026-12-27, verbatim): *"13. Yes, the point of my prune is that it only applies to cases
where the cards on top are unused. If we draw or Triad or Multiverse them then it doesn't apply."*
So the prune's test is: a search-to-top tutor is pruned only when a card an earlier tutor stacked would be buried
UNUSED. The stacked cards count as used when they will be consumed before our next decision by any of: One with the
Multiverse's free cast from the top this turn (if its once-per-turn use is unspent), Triple Triad's upkeep exile (one
per Triad we control), or the draw step. Prune when the stacked-unused count already equals that consumption capacity.

USER follow-up (2026-12-27, verbatim) -- this turns the prune into a PLAN-SEQUENCING requirement:
*"That actually might impact how we handle these in our plan. We don't really want to stack them together which I think is
the bigger problem. It has similar issues to the complex cast order of Green Stompy where we need to be concerned about
when the cards are used. In this situation we, first of all, need to avoid doing multiple in the upkeep before Triad
(though we could do one before and one after) and multiple during the turn if no draw or Multiverse cast-from-top is
present, but we should consider the order where we do cast before and after one of these effects. Unfortunately with
things like the cast-from-top, you kind of have to consider before any card is put on top and after a card is put on top
by a tutor to get the whole picture."*

Requirements it states (Triple Triad stage):
1. Upkeep: at most one search-to-top tutor BEFORE Triple Triad's upkeep exile resolves; another may follow AFTER it.
2. Main phase: no two search-to-top tutors back to back unless a consumer (One with the Multiverse's cast-from-top) can
   use the first stacked card in between.
3. The plan must be able to INTERLEAVE: tutor, consumer, tutor (before and after a consumer), not only place all tutors
   at the end of the cast order.
4. One with the Multiverse's cast-from-top must be considered both BEFORE any tutor stacks a card (casting whatever is
   on top, or from hand) and AFTER a tutor stacks one.
Investigation of how the engine handles each today: see the Triple tutor-sequencing investigation (in progress).

## USER answers 2026-12-27 (Planeswalkers 17a/17b, duplicate walkers, Triple tutor-stack prune)

Verbatim:

> 17. I guess +3 but realistically we just always cast duplicates there in my opinion. Essentially we do most of the
> casting with the existing Oath and then replace it later in the line whether or not Bolas chooses to take advantage.
> This is important to allow because our main purpose in casting the Oath is usually to get the card, rather than for
> Bolas Fuel. (and he might have opponent targets as well)

> Second copy of a walker that's already on our board is not dead, you are correct. Duplicates should be played after
> the first ones have used their ability. Even better if there is a Doubling Season out as we may be able to ultimate
> with the new one. However, they typically aren't high value compared to other non-dead cards unless we have the
> ability to use their ultimate upon landing.

> Triple Triad default for tutor stacking: Yes, it should be on by default. As usual we should test it out, but I expect
> there to be no issues beyond the odd clairvoyance seeing different draws.

What follows for the Planeswalkers cast order:
* **Extra Oath of Nissa** (a copy cast while one of ours is on the battlefield): cast LATE in the main, after the walker
  casts that the on-board Oath's any-colour mana serves, and after Bolas' **+3** when Bolas is activating (17a: +3 only,
  not any Bolas ability). It is cast whether or not the +3 takes the old Oath: the point of the Oath is the card.
* **Bolas +3 target** (17b): the on-board Oath stays an OPTION (ordered first when a copy is in hand), never forced;
  opponent targets stay on the menu.
* **Duplicate walker** (a copy of a walker of ours on the battlefield): NOT dead. Cast after the on-board copy has
  activated this turn (legend rule then keeps the new one). With Doubling Season, a duplicate that can ultimate on
  landing is high value; otherwise it ranks low among non-dead cards (discard buckets: below the other live cards,
  above the dead ones AND above surplus lands -- USER: "(duplicate walkers still likely beat unnecessary lands and that
  kind of thing, because at least they do something)").

> But there aren't that many duplicate walkers in the deck anyway. It is just Ral, Teferi, Oko and Ajani.

(So the duplicate-walker rule touches Ral, Teferi, Oko and Ajani only; implemented generically.)

> Usually when you are replacing a walker with a new one from hand you want to use the most impactful ability you can,
> often a minus ability of some sort. This is because their counters don't matter anymore.

(So: when a duplicate will be cast, the on-board copy activates its most impactful affordable ability first -- often a
minus, its whole loyalty if need be -- then the duplicate is cast. An ORDER rule on the old copy's abilities; nothing
is pruned.)

Triple Triad: `MTG_TRIPLE_TUTOR_NO_BURY` (the tutor-stack prune) ships DEFAULT ON (USER), validated by A/B as usual.
