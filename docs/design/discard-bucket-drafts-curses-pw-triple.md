# DRAFT cleanup-discard bucket policies: Curses, Planeswalkers, Triple Triad

**Status: DRAFT, 2026-12-27. USER-owned; every rule here needs the USER's review.** Nothing is built.
**Revision 1 (USER answers to Q1-Q7, 2026-12-27) is at the end and SUPERSEDES the sections above where they differ.**

Why: USER 2026-12-27, *"It is true that we would need to design a discard heuristic for each deck, but we should be
doing that anyway."* The same buckets are meant to drive the test-only bottoming lever
(`docs/design/bucket-bottoming-test-lever.md`): bottoming N = discarding down to 7-N with an empty board. Doctrine:
analyze-deck 5i. The keep set is built quota-first, permanent quotas are netted against our board, only the overflow
is shed, and the overflow is shed by distance-to-playable. It is never a flat order.

Calibration (USER 2026-12-27): *"The purpose of doing this stage early is to cover us prior to having a mulligan
profile with a sensible set of rules. We don't expect it to be perfect."* and *"Only actual discards or other
heuristics that hook into this policy need it to be very high quality."* So each section starts by classifying where
the deck really discards.

Every state rule reads visible information only: our hand, our board, our graveyard, and the opponent's public board
and life. None reads library order or the opponent's hand (USER: no gates on hidden opponent information).

Terms. **Sources** = our lands on the battlefield plus our untapped-capable mana permanents (dorks, land Auras count
+1 each). **Distance** of a spell = missing colours (board + hand coverage) + max(0, MV - (sources + 1)). "Shed first"
lists run from the first card to go to the last.

---

## Curses

**Classification.** Discarding matters **low-moderately** in goldfish. Where the deck really discards:
* The hand-size cleanup. This is plausible but uncommon. The deck draws one card a turn and has no card draw.
  The hand backs up mainly after our own Jokulhaups or Wildfire takes our mana, or when Kodama's Reach adds a land
  while the hand holds 5-7 MV spells.
* **Curse of Fool's Wisdom madness.** This is the one discard where the choice has real value. When Fool's Wisdom is
  shed at cleanup, it can be cast for {3}{B}. Its card note says "The cleanup shed ORDER does not prefer discarding
  this card to cast it for madness"; the USER signed that deferral off on 2026-12-26 ("4. Yes, those work.").
* Brainspoil's transmute discards Brainspoil itself as a cost. That is not a choice.
* No put-back, scry or Brainstorm ranking reads this policy.
* Otherwise the policy's main job is pre-profile bottoming. Bottoming is 86% of Curses' cost (ledger, 5f).
* **1v1:** opponent discard effects and longer post-Jokulhaups games would make cleanup and madness sheds more common.

**Buckets and quotas (keep set, built in this order):**
1. **Mana: colour coverage.** Black is needed for every Curse except Bloodletting. Red is needed for Jokulhaups,
   Wildfire, Bloodletting and Bolt. Green is needed for Birds, Sprawl and Reach. Keep the minimal set that, with the
   board, covers B, plus R when a red card is kept. Fetches count as wild. Savage Lands covers B/R/G. Birds counts as
   any colour.
2. **Mana: land drops.** Keep lands until board lands + hand lands >= 5 (a Curse is MV 5), and keep 2 in hand while
   the board has fewer than 3 lands.
3. **Mana: acceleration.** Keep up to 2 of Birds, Utopia Sprawl and Kodama's Reach while sources < 6 (Jokulhaups is
   MV 6). Sub-quotas are fungible upward: a hand with no accelerants keeps a sixth land.
4. **Engine: 1 Curse of Misfortunes, net of board** (USER: *"Curse of Misfortunes which is the standard go to"*). If
   none is held or attached, keep **1 Brainspoil as its proxy**. Brainspoil's cast is pruned and its transmute finds
   Misfortunes (USER 12-27).
5. **Threat floor: 2 Curse cards in hand** while fewer than 3 Curses are attached to the opponent; 1 Curse after that.
   Value rank: Thirst > Cruel Reality > Fool's Wisdom > Bloodletting. A second Misfortunes ranks after Thirst while one
   is attached. Quotes behind the rank:
   * Thirst: *"They add up super quickly"*.
   * Cruel Reality: *"perfectly able of killing in 4 turns on their own"*.
   * Fool's Wisdom: *"Fool's Wisdom and Curse of Thirst are a bit lacking on their own"*.
   * Bloodletting: *"usually only a better play when it sets up lethal with lightning bolt"*.
6. **1 Jokulhaups** when a Curse is attached or kept. The USER calls Misfortunes -> Jokulhaups the deck's core line:
   *"It is very rare that the opponent(s) can handle Curse of Misfortunes -> Jokulhaups"*.
7. The rest follows the shed list below.

**Overflow shed order (shed first):**
1. Toxic Deluge (MV 3, but in goldfish only a lock tool: *"the Deluge is only used to work toward a lock"*).
2. Jokulhaups past the first; Wildfire while a Jokulhaups is kept (*"Wildfire is a poor man's version of Jokulhaups"*).
3. Lightning Bolt past the first (all Bolts beyond one go before mana).
4. Mana past the quotas, in this order:
   1. Utopia Sprawl with no Forest-typed land on the board or in hand (it cannot be cast).
   2. Birds or Reach from turn 5 on (a Birds cast then is sick and dies to our own wipe).
   3. Surplus basics that add no new colour.
   4. Duals and fetches.
5. Brainspoil past the proxy.
6. Curses past the floor, in reverse value order: Bloodletting, Fool's Wisdom, a second Misfortunes, Cruel Reality,
   Thirst. Inside this tier, distance breaks ties toward shedding the farther card. Cruel Reality ({5}{B}{B}) is
   usually the farthest.
7. The kept set, in reverse build order.

**State promotions (visible only):**
* **Madness:** at a cleanup where our untapped sources can pay {3}{B}, Curse of Fool's Wisdom is shed **first**. It
  is cast rather than lost, and the card we would otherwise have shed stays in hand. *(USER question 1.)*
* **Bloodletting lethal:** when 6 x Bolts in hand (12 for two) + next upkeep's projected Curse damage, doubled, >=
  the opponent's life, Bloodletting and the Bolts join the floor.
* **Cruel Reality** moves ahead of Thirst while the opponent controls no creature and no Thirst is attached (USER:
  *"prioritize Cruel Reality higher if they have no creatures and we have no Curse of Thirst followup"*).
* **Toxic Deluge** moves up to Wildfire's tier when the opponent has a creature and a Curse is attached (it serves the
  lock).

**Examples.**
* *Bottom 1 (empty board):* Forest, Swamp, Wooded Foothills, Birds, Misfortunes, Thirst, Toxic Deluge.
  Bottom: **Toxic Deluge**.
* *Bottom 2:* Overgrown Tomb, Savage Lands, Utopia Sprawl, Jokulhaups, Jokulhaups, Lightning Bolt, Bloodletting.
  Quotas: 2 lands + Sprawl (Overgrown Tomb is a Forest host), floor = Bloodletting, 1 Jokulhaups.
  Bottom: **Jokulhaups #2, then Bolt**.
* *Bottom 1:* Forest, Stomping Ground, Mountain, Kodama's Reach, Birds, Utopia Sprawl, Cruel Reality. All quotas are
  full, so the last-kept card goes. Early on, accelerants beat a land that adds no colour.
  Bottom: **Mountain**.
* *Cleanup, mid-game (T6):*
  * Board: 5 lands, all tapped. Misfortunes and Thirst are attached to the opponent, who is at 11 with no creature.
  * Hand (8): Jokulhaups, Fool's Wisdom, Thirst, Bolt, Bolt, Wooded Foothills, Forest, Toxic Deluge.
  * Shed: **Toxic Deluge**. With 4 untapped sources including B, the shed would be **Fool's Wisdom** instead
    (madness).

---

## Planeswalkers

**Classification.** Discarding matters **moderately**: two loyalty abilities hook into this policy. Where the deck
really discards:
* **Liliana of the Veil +1.** Inside the search window our discard is one searched variant per hand name. Beyond the
  horizon, in the rollout and in the d0 runner it is `ChooseNonCleanupDiscardIndex`, which takes the **front of this
  policy**.
* **Jace, the Mind Sculptor 0.** Its put-back default (candidate 0 of the searched axis) is this deck's shed order
  (`PutBackRanking` defaults to it).
* The hand-size cleanup is possible after Sorin +1, Jace 0, Teferi -3, Nissa -7, Garruk -3 or the Oath of Nissa digs,
  but the deck casts walkers steadily, so it is uncommon.
* Pre-profile bottoming is the volume: 71% of cost (ledger, 5f).
* **1v1:** an opponent's discard effects arrive, and longer games give more walker draws. Liliana +1 also costs the
  opponent a card, so it gets used more.

**Buckets and quotas:**
1. **Mana.**
   * Lands: board + hand lands >= 5 (walkers cost 3-6; Doubling Season is MV 5). Keep 2 in hand while the board has
     fewer than 3.
   * Birds: up to 2 while sources < 6.
   * Reflecting Pool counts only beside a non-Pool land (board or hand). Alone it makes nothing.
   * Selesnya Sanctuary counts only beside another land.
   * Colour coverage is checked against the kept walkers' pips. An Oath of Nissa on our board, or kept, makes walker
     mana any colour, which erases colour distance for walkers. Interplanar Beacon covers two colours for walkers.
2. **Threat floor: 2 walkers** (best by value rank after distance).
3. **Doubling Season: 1, net of board.** It doubles entry loyalty, so many walkers ultimate on the turn they land.
   Examples: Chandra 12 -> -8 (10 damage); Ral 8 -> -7; Elspeth 8 -> -7; Garruk 6 -> -6; Vraska 10 -> -7; Bolas 10 ->
   -9. It also doubles the tokens.
4. **Oath of Nissa: 1, net of board** (legendary; cheap fixing plus a walker dig).
5. **The rest:** walkers (catch-all), then a second Doubling Season (ranked at Oko's level), then mana, then Oath of
   Liliana.

**Walker value rank (AGENT DRAFT, the USER's to amend).** The rank follows goldfish kill speed with Doubling Season:
Chandra Nalaar > Garruk > Elspeth > Gideon > Vraska > Ral Zarek > Sorin > Ajani > Nicol Bolas > Oko > Nissa > Jace >
Teferi > Narset > Liliana > Kaya > Karn.

**Overflow shed order (shed first):**
1. **Dead cards.** A legendary walker, or an Oath of Nissa, whose same-name copy is on our battlefield. Shed in hand
   order.
2. Oath of Liliana.
3. Mana past the quotas, in this order:
   1. A stranded Reflecting Pool.
   2. Sanctuary.
   3. Beacons past the first.
   4. Basics that add no needed colour.
   5. Vivid lands.
   6. Birds (from turn 5 on).
4. Walkers past the floor, in reverse rank. Distance demotes in classes (missing colours + MV shortfall, as in
   FiveColour), so a stranded 6-8 drop sheds before a castable weaker walker. A second copy of a legend held in hand
   ranks just behind every unique walker of the same class.
5. The kept set, in reverse.

**State promotions:**
* **Doubling Season on board** (or castable this turn alongside the walker): walkers that ultimate on entry move to the
  front, in this order: Chandra, Vraska, Ral, Garruk, Elspeth.
* **Lethal next turn:** Chandra with a Doubling Season and the opponent at <= 10 goes to the very front.

**Examples.**
* *Bottom 1:* Forest, Reflecting Pool, Vivid Creek, Birds, Doubling Season, Chandra Nalaar, Oath of Liliana.
  Bottom: **Oath of Liliana**.
* *Bottom 2:* Interplanar Beacon, Island, Oath of Nissa, Oko, Oko, Teferi, Karn Liberated.
  Keep: 2 lands, the Oath, a floor of Oko + Teferi. The overflow is Karn (distance 5) and Oko #2.
  Bottom: **Karn, then Oko #2**.
* *Liliana +1 mid-game (beyond the horizon, so the policy's front decides):*
  * Board: 5 lands, Doubling Season, Oko.
  * Hand: Oko, Gideon, Plains.
  * Discard: **Oko** (dead: a copy is on board).
  * Without it in hand, the discard would be the Plains: 5 lands are on board and Gideon is MV 4.

---

## Triple Triad

**Classification.** Discarding matters **low** in goldfish; the policy is **mostly pre-profile bottoming**. Where the
deck really discards:
* The hand-size cleanup is rare: Kozilek's cast draws 4, or the hand stalls on Eldrazi it cannot cast.
* Jetmir's Garden cycling discards the Garden itself (a cost, not a choice).
* Discarding Emrakul or Kozilek shuffles the graveyard, them included, back into the library. A shed Emrakul is
  therefore not lost: Triple Triad can still flip it. The shuffle does break a known stacked top, though.
* No put-back or scry ranking reads this policy.
* **1v1:** opponent discard effects would hit a hand that hoards Eldrazi and tutors, so the Eldrazi rule below matters
  more there.

**Buckets and quotas:**
1. **Mana.**
   * Lands: board + hand lands >= 3, with at least one Forest-typed land and one red source. Fetches count for both.
     USER: *"we only need 2 forests, 3 red, 2 blue and 1 white in the ideal situation"*, *"Forests are important up
     front, though, as we are heavily reliant on Green acceleration."*
   * Keep 2 lands in hand while the board has fewer than 2.
   * Acceleration: up to 3 of Arbor Elf, Voyaging Satyr, Wild Growth, Utopia Sprawl and Overgrowth while sources < 6
     (Triple Triad is {3}{R}{R}{R}).
   * Sprawl and Arbor Elf count only with a Forest-typed land on the board or in hand.
2. **Engine: 1 Triple Triad, net of board.** If none is held or on board, keep **1 Enlightened Tutor as its proxy**
   (USER: *"If you have no Triple Triad or One with the Multiverse you should get one."*).
3. **Congregation at Dawn: 1** (USER: *"I essentially always hold it"*).
4. **The rest:** mana up to 6 sources, then One with the Multiverse, a second Triad, Worldly Tutor, Terastodon, then
   the Eldrazi.

**Overflow shed order (shed first):**
1. Platinum Emperion, unless One with the Multiverse is on our board (USER: *"I would skip Platinum Emperion unless
   nothing else is available"*).
2. **Eldrazi in hand while no One with the Multiverse is on board or kept-and-castable.** From hand they are
   15/10/10-mana cards; Triad casts from exile, not from hand. Shed Emrakul first (its shuffle returns it to the
   library), then Kozilek (shuffles), then Ulamog (no shuffle).
3. Enlightened Tutor past the proxy (USER: *"Enlightened Tutor is the weakest of the search-to-top effects"*), then a
   second Worldly Tutor or Congregation.
4. Mana past the quotas, in this order:
   1. Sprawl or Arbor Elf with no Forest-typed host.
   2. Jetmir's Garden.
   3. Surplus basics.
   4. Shocks.
   5. Fetches.
   6. Accelerants past 3.
   Keep the best land in hand for next turn's drop when any mana card is kept (the Elves land floor).
5. One with the Multiverse while its UU is uncovered and Triad is kept. Then a second Triad.
6. Terastodon.
7. The kept set, in reverse.

**State promotions:**
* **One with the Multiverse on board** (or kept and castable next turn): the Eldrazi become the top threats, in the
  order Emrakul > Kozilek > Ulamog > Terastodon > Emperion. USER: *"One with the Multiverse can cash any Emrakul (or
  other tough eldrazi in hand) into a card on the field"*.
* **A deliberately stacked library top** (known to us): Emrakul and Kozilek lose their "cheap shed" status, because
  their shuffle would destroy the stack.

**Examples.**
* *Bottom 1:* Stomping Ground, Windswept Heath, Arbor Elf, Utopia Sprawl, Triple Triad, Emrakul, Congregation.
  Bottom: **Emrakul**.
* *Bottom 2:* Forest, Sacred Foundry, Wild Growth, Overgrowth, Enlightened Tutor, Enlightened Tutor, Platinum
  Emperion. Keep: 2 lands, 2 accelerants, Enlightened Tutor as the Triad proxy.
  Bottom: **Emperion, then Enlightened Tutor #2**.
* *Cleanup, mid-game (T5, after a free Kozilek drew 4):*
  * Board: Triple Triad, 4 lands, Overgrowth, Arbor Elf (8+ sources).
  * Hand (9): Emrakul, Ulamog, Forest, Jetmir's Garden, Congregation, Worldly Tutor, Wild Growth, One with the
    Multiverse, Enlightened Tutor.
  * One with the Multiverse is kept and castable next turn, so the Eldrazi stay.
  * Shed: **Jetmir's Garden, then Wild Growth** (the Forest is kept as the land floor).

---

## Open questions for the USER (deck knowledge only you can supply)

1. **Curses, madness:** should a castable Curse of Fool's Wisdom be shed first at cleanup? This would reverse the
   signed-off "the shed does not prefer madness" deferral.
2. **Curses:** is the threat floor right (2 Curses in hand until 3 are attached)? And is one Jokulhaups always kept
   over the third Curse?
3. **Curses:** when a hand already holds a Misfortunes, is Brainspoil (a transmute for Thirst) worth more than a
   second Bolt or an extra land?
4. **Planeswalkers:** please amend the walker value rank. It is an agent judgement of goldfish speed with Doubling
   Season.
5. **Planeswalkers:** should a second Doubling Season (x4 loyalty) rank above mid walkers such as Oko or Nissa?
6. **Planeswalkers, Liliana +1:** with nothing dead in hand, would you discard a surplus land or the weakest walker?
   The draft drops the land once 5 are on board.
7. **Triple Triad:** is shedding Eldrazi from hand without One with the Multiverse right? Emrakul's shuffle returns
   it to the library. Or do you hold one for a later One with the Multiverse?
8. **Triple Triad:** what are the mana quotas before Triad? The draft uses 3 lands and up to 3 accelerants, with
   sources up to 6.

---

## Revision 1: USER answers to Q1-Q7 (2026-12-27), verbatim, and the revised rules

> 1. I think it's fine, but honestly this is very rare in real games because we don't usually have 8 cards in the cleanup step.
> 2. I would keep Misfortunes and maybe one other, preferably Curse of Thirst.
> 3. If we are missing Curse of Thirst it might be worth it, but I agree it is not crucial with Misfortunes in hand. It is
> not a bad option, though, as a follow-up. I would keep it over the 6th mana. Frankly, though, I would like to review the
> whole order, so please print that here when it is ready.
> 4. Ral is actually insane and usually an auto-win that doesn't require waiting a turn. I would rank it the highest.
> Chandra is good, but only if it kills this turn in which case it does end up ahead of Ral. Otherwise I would rank Chandra
> lower than Vraska, Sorin and Garruk, who kill easily next turn. Keep in mind that with doubling season out what matters
> the most is the ultimate effectiveness and reachability. I agree that Elspeth is still a good option if we have none of
> these others as she can dump out 6 tokens a turn. Maybe Narset is also decent if you have a fair amount of mana as well
> because she can find one of these auto-win planeswalkers.
> 5. A second season is pretty middling because most relevant ultimates are around 2x starting loyalty. I would usually
> prefer to have more planeswalkers, but we can play with it. (a side note is that I find Oko being weak funny even though
> it is technically true in goldfishing. The card is insane in actual play because of how good it is to turn dangerous
> threats into 3/3 elks and occasionally build a board on your own end all from a 3 mana walker that is super difficult to
> kill)
> 6. I'm not sure Liliana's +1 is at all worth it if we have to discard an important card. Either way, we should define the
> discard heuristic in a way that handles this case as well. As you say dead cards first and then low impact. Note that
> duplicate Oath is not a dead card as it gets us a new card. It is still helpful and probably better than a low-impact
> walker.
> 7. If we have no way to get it then perhaps. If we have Enlightened Tutor to put One with the Multiverse on top for Triple
> Triad certainly not.

### Curses: revision 1 (for USER review)

USER 2026-12-27: *"When I say I want a full order I mean a full cast order, not for the discard heuristic. The discard
heuristic is usually bucketing and, while we sometimes want to separate the buckets it doesn't require one item per
line."* The bucket form below is the policy; the numbered list after it is the same policy unrolled, kept only as a
worked reference.

Keep buckets (quota-first, net of board):
* **Mana:** B coverage (plus R when a red card is kept); lands to 5 (2 in hand while the board has fewer than 3);
  accelerants up to 2 while sources < 6. The 6th source ranks below Brainspoil #1.
* **Core Curses:** Curse of Misfortunes x1 (Brainspoil as its proxy when none is held or attached) plus ONE other Curse,
  preferably Curse of Thirst (else Curse of Bloodletting > Cruel Reality > Fool's Wisdom; revision 2).
* **Finisher:** Jokulhaups x1 once a Curse is attached or kept.
* **Follow-up:** Brainspoil x1, kept over the 6th mana.

Overflow, shed first to last: Toxic Deluge; Jokulhaups #2+ (and Wildfire beside a kept Jokulhaups); Bolt #2+;
Brainspoil #2+; mana beyond 6 (dead Sprawl, then Birds/Reach from T5, then basics adding no colour, duals/fetches
last); Curses beyond the first extra; Wildfire (no Jokulhaups kept); Bolt #1; the first extra Curse (Thirst >
Misfortunes #2 > Bloodletting > Cruel Reality > Fool's Wisdom; revision 2); then the keep buckets from the bottom.

Unrolled reference:

One card per line. **Top = kept longest; a discard or bottom sheds from the BOTTOM of this list up.** "Net of board" means
the line is skipped when the card is already attached or on our battlefield. Lands and accelerants count toward the
mana lines in the order shown.

1. Black source #1 (a land that makes B, or a fetch that finds one), unless our board already has B.
2. Land #2 (the next missing colour: red when a red card is kept, else green for the accelerants).
3. Curse of Misfortunes #1, net of board. If none is held or attached: Brainspoil #1 as its proxy (transmute finds Misfortunes).
4. Land #3.
5. Curse of Thirst #1, the "one other" (USER Q2). With no Thirst held: the next Curse by rank (Cruel Reality > Curse of Fool's Wisdom > Curse of Bloodletting).
6. Jokulhaups #1, while a Curse is attached or kept.
7. Accelerant #1 (Birds of Paradise; Utopia Sprawl only with a Forest-typed land on board or in hand; Kodama's Reach), while sources < 6.
8. Land #4.
9. Mana source #5 (land or accelerant; a Curse is MV 5).
10. Brainspoil #1 as a follow-up (USER Q3: kept over the 6th mana; its transmute finds Thirst when Thirst is missing).
11. Mana source #6 (Jokulhaups is MV 6).
12. Extra Curse #1, by rank: Curse of Thirst > Curse of Misfortunes #2 > Cruel Reality > Curse of Fool's Wisdom > Curse of Bloodletting.
13. Lightning Bolt #1.
14. Wildfire, only while no Jokulhaups is kept (otherwise it sits at line 19).
15. Extra Curses #2 and up, same rank.
16. Mana beyond 6 sources. Within it, shed first: Utopia Sprawl with no Forest-typed host; Birds of Paradise or Kodama's Reach from turn 5 on; basics that add no new colour; then duals and fetches last.
17. Brainspoil #2 and up.
18. Lightning Bolt #2 and up.
19. Jokulhaups #2 and up; Wildfire while a Jokulhaups is kept.
20. Toxic Deluge.

State rules (visible information only):
* **Madness** (USER Q1: fine, rare): at a cleanup where our untapped sources pay {3}{B}, Curse of Fool's Wisdom is shed
  FIRST (it is cast, not lost).
* **Bloodletting lethal** (USER 12-27 exception): when burn x 2 + next upkeep's Curse damage x 2 >= the opponent's life,
  Curse of Bloodletting and the Bolts move to the top.
* **Cruel Reality ahead of Thirst** in lines 5 and 12 while the opponent controls no creature and no Thirst is attached.
* **Toxic Deluge up to line 14** while the opponent controls a creature and a Curse is attached (it serves the lock).

### Planeswalkers: revised walker rank (revision 1)

Tuned for Doubling Season, where ultimate effectiveness and reachability decide (USER Q4). One per line, best first:

1. Chandra Nalaar, ONLY when her ultimate kills this turn (state promotion).
2. Ral Zarek.
3. Vraska the Unseen.
4. Sorin, Grim Nemesis.
5. Garruk, Primal Hunter.
6. Chandra Nalaar (no kill this turn).
7. Narset, Parter of Veils, while sources >= 6 (enough to cast her and then a walker her -2 finds). PROPOSED threshold.
8. Elspeth, Sun's Champion.
9. Gideon, Ally of Zendikar.
10. Duplicate Oath of Nissa (not dead: it digs a card; USER Q6 "probably better than a low-impact walker"). PROPOSED slot.
11. Ajani Vengeant.
12. Nicol Bolas, Planeswalker.
13. Oko, Thief of Crowns (goldfish rank only; USER: insane in real play, so revisit for 1v1).
14. Nissa, Voice of Zendikar.
15. Jace, the Mind Sculptor.
16. Teferi, Time Raveler.
17. Narset, Parter of Veils, with fewer than 6 sources.
18. Liliana of the Veil.
19. Kaya, Orzhov Usurper.
20. Karn Liberated.
21. Doubling Season #2 (USER Q5: middling; prefer more walkers. "we can play with it": a variant for later).

Discard (Liliana +1, cleanup): dead cards first, then the bottom of the rank above (USER Q6). Dead = a legendary walker
whose same-name copy is on our battlefield (OPEN: see the question below). A duplicate Oath of Nissa is NOT dead.
Note on Q6's first sentence: whether to +1 Liliana at all is the search's choice (it compares her +1 line against her
other options and our other plays); this policy only picks what the +1 discards. Beyond the horizon the rollout uses this
policy's front, so a policy that keeps important cards makes the rollout's +1 cheap.

### Triple Triad: Eldrazi rule (revision 1)

Shed Eldrazi from hand only when we have NO way to get One with the Multiverse (USER Q7): none on our board, none in hand,
and no Enlightened Tutor in hand. With an Enlightened Tutor held, the Eldrazi stay (it stacks One with the Multiverse for
Triad or the next draw), and that Enlightened Tutor is kept even past the Triad-proxy quota.

### Triple Triad: mana quotas (USER Q8, 2026-12-27)

> 8. If we don't have Triple Triad or a route to it we should try our best to get mana for it nonetheless while attempting
> to work toward the mana for One with the Multiverse as a backup plan. So we aim for Triple Triad first, (3RRR) but still
> try to get the mana for One with the Multiverse (6UU) if hand space permits.

Revised mana lines (replacing "3 lands + up to 3 accelerants, sources to 6"), in keep order:
1. Mana toward Triple Triad: sources to 6 with RRR covered (lands, then accelerants; Sprawl / Arbor Elf only with a
   Forest-typed host). This applies whether or not a Triad or a route to it is held (answer 8).
2. Then, as hand space permits (after the engine, Congregation and the threat lines), mana toward One with the
   Multiverse: sources to 8 with UU covered.

### Still open after revision 1
* The cast-order questions are answered (see the cast-order doc).
* NEW: is a second copy of an on-board legendary walker really dead? It can be cast after the first copy's ability, keeping
  the fresh copy (one more activation at full, doubled loyalty) -- the same reason a duplicate Oath is not dead. Default
  until answered: treat it as dead only when it cannot be cast this turn; otherwise rank it with its walker, below every
  unique walker of its class.

### Revision 2: Curse of Bloodletting moves up (USER 2026-12-27, verbatim)

> Bloodletting is arguably above Fool's Wisdom or Cruel Reality when I think about it. The reason is that you can search
> for a Bloodletting and play Bloodletting in the same turn causing damage x4. So I probably should mention that option for
> the prune as well. If we have a damage source already or want to play Bloodletting this turn for some reason getting
> Bloodletting with Curse of Misfortunes is pretty good.
> (and 5 mana is easier than 6 or 7 as long as we have the 2 red)
> It is still worse than curse of thirst because that sets up the kill next turn with Bloodletting, but still a good option.

Curse rank in the discard policy is now Thirst > Misfortunes #2 > Bloodletting > Cruel Reality > Fool's Wisdom (the core
"other Curse" fallback: Bloodletting > Cruel Reality > Fool's Wisdom). The unrolled reference list above still shows the
old rank in lines 5 and 12; the bucket form is authoritative. The Misfortunes tutor ORDER gets the matching change on
wip/curses-20261224-claude (lever MTG_CURSES_TUTOR_BLOOD_PROMOTE, in progress). The Brainspoil transmute prune is NOT
changed. USER follow-ups (verbatim): "The problem with the Bloodletting is that if you search and play it this turn you get
no damage. However, it still hits for quite a lot on the next turn when Curse of Thirst drops." / "But typically you would
prefer to drop Curse of Thirst first and then get bloodletting and play the extra one next turn." / "I don't think
Bloodletting is a better choice than Curse of Thirst for Brainspoil. I was talking about what you search with Curse of
Misfortunes. That is the case where, if you knew you were playing Bloodletting this turn, you might search for Bloodletting
to have 2 for a subsequent turn. (because you cannot do this later)"
NOTE for this discard policy: the USER's Bloodletting point is about the Misfortunes fetch, so whether Bloodletting really
outranks Cruel Reality / Fool's Wisdom IN HAND is the agent's reading of "Bloodletting is arguably above Fool's Wisdom or
Cruel Reality" plus "5 mana is easier than 6 or 7"; flagged for the USER's review with the rest of this draft.

USER summary (2026-12-27, verbatim): "Essentially Bloodletting is playable as a extra to help damage, but generally worse
than Curse of Thirst because the timing and lack of damage is a pain." -> consistent with revision 2 (Thirst above
Bloodletting; Bloodletting a useful extra Curse).

### Revision 3: Brainspoil (USER 2026-12-27, verbatim)

> If we are missing Curse of Misfortunes Brainspoil is definitely worth keeping. Otherwise it ranks below some of the
> other curses.

* No Misfortunes held or attached: Brainspoil #1 is the Misfortunes proxy in the Core Curses bucket (unchanged).
* Misfortunes held or attached: Brainspoil #1 leaves the keep buckets and joins the extra-Curse tier. PROPOSED slot:
  Thirst > Misfortunes #2 > **Brainspoil** > Bloodletting > Cruel Reality > Fool's Wisdom (it transmutes for a MV-5 Curse,
  i.e. Thirst when Thirst is missing, so it sits just below the Curses it would fetch). Still kept over the 6th mana
  (revision 1). For USER review.

USER refinement (2026-12-27, verbatim): "With some of them only ranking above if they are castable."
Revised slot (Misfortunes held or attached): Thirst and Misfortunes #2 always rank above Brainspoil; Bloodletting, Cruel
Reality and Fool's Wisdom rank above Brainspoil only while castable (PROPOSED reading: castable this turn from our
sources plus this turn's land drop, the same reading as open question 16); otherwise they rank below it, keeping their
order Bloodletting > Cruel Reality > Fool's Wisdom.
USER confirmation (2026-12-27, verbatim): "Essentially if you can pay the 6 or 7 or RR for Bloodletting you keep that
curse. If not, you keep the tutor that can get a different curse but likely takes 2 turns to do it." -> the castable
condition above is CONFIRMED for Bloodletting (5 with RR), Fool's Wisdom (6) and Cruel Reality (7).
USER (2026-12-27, verbatim): "Yes, it counts the land drop because that is part of what we use to cast. For Cruel Reality
we might even want to keep it if we need to wait an extra turn, but only if they have no creatures."
-> "castable" = castable this turn from our sources PLUS this turn's land drop (also answers open question 16 for the
Curses code, which already counts it). Cruel Reality exception: while the opponent controls NO creature, Cruel Reality
ranks above Brainspoil when castable this turn OR next turn (one more land drop / source).
USER (2026-12-27, verbatim): "(but we must have the lands in hand or board)" -> a land drop counts only for a land we
actually hold; the Cruel Reality next-turn wait counts only lands (and mana sources) already in hand or on board, never a
hoped-for draw.

## USER answers 2026-12-27: duplicate walkers (Planeswalkers), Cruel Reality tutor restriction (Curses Q15)

> Second copy of a walker that's already on our board is not dead, you are correct. Duplicates should be played after
> the first ones have used their ability. Even better if there is a Doubling Season out as we may be able to ultimate
> with the new one. However, they typically aren't high value compared to other non-dead cards unless we have the
> ability to use their ultimate upon landing.

> (duplicate walkers still likely beat unnecessary lands and that kind of thing, because at least they do something)

-> PW discard: a duplicate walker is a live card. It ranks low among live cards (shed before the other live cards, after
the dead ones) but ABOVE surplus mana (lands/sources beyond what the hand needs), EXCEPT a duplicate that can ultimate on landing (Doubling Season on board, entry loyalty >= its ultimate
cost), which keeps its normal walker rank.

> 15. Sure that makes sense. Naturally we should not skip it if we run out of other curses to search. Any curse is better
> than no curse, but it should be skipped if we have options that help our clock.

-> Curses: `MTG_CURSES_TUTOR_CR_NEEDS_SWEEPER` stays DEFAULT ON. Cruel Reality is taken off the Misfortunes tutor menu
(head has a creature, no castable sweeper) only when another option on the menu helps the clock; when no other Curse is
left to search, Cruel Reality is offered (any Curse beats no Curse).

## USER 2026-12-27: Misfortunes fetch on a creatureless head -- Cruel Reality vs Thirst

> "If you have a thirst in hand you are likely to play getting it first would be better than dropping Cruel reality."
> "Otherwise Cruel Reality on a creatureless opponent would be better." "Because it does more immediately in that case."

Combined with the 12-26 ruling ("prioritize Cruel Reality higher if they have no creatures and we have no Curse of
Thirst followup"): on a creatureless head with no Thirst in hand, fetch Cruel Reality first. With a Thirst in hand that
we are likely to play, fetch Thirst first.

## USER 2026-12-27: what "helps our clock" means (Curses Q15)

> "Helps our clock is entirely about a projection. If it doesn't speed it up then we don't need to consider it. So this
> means that if we need the life loss now and will just have creatures sacrificed instead it doesn't help our clock.
> However, if we are farther out from winning, it might help even with a creature that needs to be sacrificed first."
> "But either way, when no other curses remain you still would grab cruel reality."

-> A fetch option helps the clock iff it makes the projected kill upkeep earlier (Cruel Reality included: its first
upkeeps go to sacrifices while the head has creatures). Cruel Reality comes off the Misfortunes menu only when it does
not help the clock AND another menu Curse does; it is always offered when no other Curse remains.

## Curses implementation reconciliation — Codex, 2026-12-28

The Curses policy above, including revisions 1–3 and the subsequent USER answers, is now implemented provisionally on `wip/curses-land-20261228` in CursesProvider. This supersedes the introduction's old “Nothing is built” statement for Curses only. Planeswalkers and Triple Triad are owned by other streams; their content above is preserved evidence, not a claim that this stream implemented them. No new mana-quota question is outstanding: the USER already settled it.

The unrolled keep order governs quota pressure: first two lands, core Misfortunes/proxy, third land, one other Curse (or the first Brainspoil when the USER's castability rule prefers it), first Jokulhaups, first acceleration, fourth land, mana toward five, first Brainspoil follow-up above the sixth mana, then the remaining overflow tiers. Board sources satisfy mana quotas. Castability uses the mana payment solver on visible forecast boards: held land drops and held Birds/Sprawl whose deployment cost is actually payable now; RR is enforced. A creatureless opponent allows Cruel Reality one extra held land drop and the next untap. Both land orders are tried, so Savage Lands now plus Forest next is recognized regardless of hand order. Fetch/shock life costs are included. Kodama's Reach is conservatively not credited with unseen basics. A hoped-for draw never counts. The imported USER-approved madness refinement supersedes the old “no madness preference” deferral at real cleanup only. A jointly payable Bloodletting-plus-burn lethal package promotes those cards (only the usable held Bolts receive that promotion); the shared Curse calculator keeps damage multiplication separate from life loss and respects per-head 2HG attachment.

A fully distinct final tie order, subordinate to buckets and state promotions, is pinned by a decklist unit test:

1. Curse of Misfortunes
2. Brainspoil
3. Curse of Thirst
4. Curse of Bloodletting
5. Cruel Reality
6. Curse of Fool's Wisdom
7. Jokulhaups
8. Wildfire
9. Lightning Bolt
10. Kodama's Reach
11. Utopia Sprawl
12. Birds of Paradise
13. Toxic Deluge
14. Wooded Foothills
15. Bloodstained Mire
16. Overgrown Tomb
17. Stomping Ground
18. Blood Crypt
19. Savage Lands
20. Forest
21. Swamp
22. Mountain

`MTG_CURSES_BUCKET_DISCARD` and `MTG_CURSES_BUCKET_BOTTOM` default ON provisionally under the standing direction. Setting the policy off restores the generic shed and rollout bottoming; setting only bottoming off retains the cleanup policy and restores bottom trials. The inherited exact transmute target prune, its default-off Bloodletting amendment, and the N=4/N=5 wipe clocks are unchanged. Full sourced USER answers above remain authoritative. Validation is in progress, with results to be recorded in analysis-Curses.md.
