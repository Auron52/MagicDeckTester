# DRAFT: Shrines cleanup-discard buckets (also the mulligan-bottom order)

**Status: BUILT and ADOPTED for mulligan bottoming 2026-12-28 (no loss in the confounded comparison, `../bucket-bottoming-test-lever.md`); the ladder is still the USER's to settle** (section 7 has the open calls).
USER 2026-12-28: *"We should try doing what the other agent has done for Cantrips and enabling the discard heuristic for mulligan
bottoming."* Code: `ShrinesProvider::CleanupDiscardCandidates` (`MTG_SHRINES_BUCKET_DISCARD`) and `ShipsBucketBottoming`
(`MTG_SHRINES_BUCKET_BOTTOM`), both default ON. It ranks cleanup, the mulligan bottom before a keep table, and the order of Calm Waters'
discard menu. **Not built:** section 6b (`kSpare` keeps its own order). Card facts are from `src/cards/data/cards.json`.

Where the code settles something the draft left open: a fetchland counts as green plus one missing colour, taken in the order white, blue,
black, red among equals; a vivid land counts as its own colour plus two missing ones. In worked hand 4 this sheds Island, Forest, Rage and
Overgrown Tomb in some order, and the last three kept are the same as in the table. The unit tests check the last three of all 14 hands in
every rotation, and the first three to go on boards A to E.

Short names: All, Fangs (Stone Fangs), Harvest (Fruitful Harvest), Calm (Calm Waters), Tranquil, Heights (Shattered Heights) are the
Sanctums. Rage, Night's Reach, Web (Life's Web) and Cleansing are the Hondens. Haze = Paradox Haze, Grove = Sterling Grove,
Sphere = Sphere of Safety. **Aura** = Utopia Sprawl or Wild Growth. **Source** = a land or an Aura (in play, a Harvest too).

## 1. How the deck wins, and what it needs when
- Only three cards take life: **Fangs** ({1}{B}, X each first main), **Rage** ({2}{R}, X each upkeep), **Web** ({4}{G}, X Spirits each upkeep
  that attack a turn later). X = Shrines in play, so every other Shrine is +1 to each of them.
- **All** ({W}{U}{B}{R}{G}) puts one Shrine into play each upkeep and doubles the other Shrines' triggers at six. **Haze** ({2}{U}) repeats the upkeep.
- **Grove** ({G}{W}, then {1}) finds any enchantment, so it is the spare copy of All. 65% of random seven-card hands hold All or a Grove
  (200,000 deals, counting script).
- Pace: the ledger's best case, worked by hand, is a turn-5 kill. The last cost batch (24 games, d5 b20, `logs/shrines/cost.out`) won on average on turn 6.75:
  one on T5, ten on T6, eight on T7, four on T8, one on T9.
- So: green on turn 1 (19 of the 36 nonlands need it: both Auras, Grove, Harvest, Web and All); a Shrine or Grove on turn 2; about five sources and
  all five colours by turn 4; a damage Shrine and All by turns 4-5.
- Mana: 24 lands and 8 Auras. A fetchland finds green plus any other colour (four Forest duals), so it is the best land. The best Aura is Sprawl
  (any colour, needs a Forest). Serra's Sanctum makes nothing on an empty board.
- Four of the 24 games had free turns, which the opponent gives when locked. Night's Reach is this list's lock card, so it is not blank.

**Today's rule is the wrong way round.** `ShrinesProvider` has no cleanup override, so it uses the generic one: highest mana value first, never a land.
That sheds All, Web and Sphere first. Beyond the search horizon Calm Waters' discard uses the same ranking
(`ShrineLootDiscardOrder`, SpellEffects.h), so the lookahead throws All away there too. The policy below fixes both.

## 2. Buckets and quotas
| bucket | keep | how it nets against the board |
|---|---|---|
| **MANA** (lands + Auras) | 5 sources: 2 lands and 1 Aura first, then a third land, then the rest | lands, Auras and a Harvest in play each fill one |
| **ENGINE** | 1: All, else Grove | All in play fills it. A Grove in play fills it unless All is in hand |
| **DAMAGE** | 1: Fangs, else Rage, else Web | Fangs or Rage in play fills it |
| **RAMP SHRINE** | 1 Harvest | a Harvest in play makes the hand copy dead |
| **REPEAT** | 1 Haze, with Rage or All to repeat | a Rage or All in play lifts it |
| **COUNT** (catch-all) | every other live Shrine, spare Grove, spare Haze | none needed |
| **DEAD** | 0 | a legend we control, or a second copy of a legend in hand |

Rules the ladder uses:
- **All or Grove.** All takes the engine slot only when board + hand hold three or more sources. With fewer, a Grove does (castable on turn 2, and it finds
  All), then Fangs, Rage or Harvest, and All waits at slot 9. With none of those, All takes the slot anyway.
- **Fangs or Rage.** Fangs, unless our mana (board + hand) makes red and not black. Web takes the damage slot only when neither is held or in play.
- **Which land.** The land that adds most: missing green 8, a missing colour needed by a kept piece 4, any other missing colour 2;
  +3 for a Forest or a fetch while a Sprawl is held without a Forest. A fetch counts as green plus the best missing colour. Equal scores go by the land
  order in section 4. Serra's Sanctum is the last land chosen until two enchantments are in play.
- **Which Aura.** Sprawl with a Forest or fetch, else Wild Growth. An Aura needs a green source; without one it waits at slot 20.
- **Copies of one name are identical,** so which copy goes never matters.
- **Re-rank after every card shed** (`CleanupDiscardShedStable` = false). Shedding a card can change which land or engine is kept.

## 3. The ladder, most protected first
1. Land one (green).
2. Land two (the next colours).
3. The first Aura, if none is in play and we are under five sources.
4. ENGINE: All, else Grove, else Fangs / Rage, else Harvest.
5. Land three.
6. DAMAGE: Fangs, else Rage, else Web.
7. Haze, when Rage or All is already **in play**.
8. Harvest.
9. All, when it waited for sources.
10. Serra's Sanctum, with three or more enchantments in play.
11. One live spell if nothing above is a spell and none is in play: Calm, Tranquil, Night's Reach, Heights, Haze, Cleansing, in that order.
12. The fourth source (an Aura once we have three lands, else a land).
13. The fifth source (same).
14. A land that adds a colour still missing, when we already have five sources.
15. The second damage Shrine (Rage beside Fangs, or Fangs beside Rage).
16. Haze, when Rage or All is kept from this hand.
17. Grove (the first one not used as the engine).
18. One land for the next land drop, when no land above was kept and we have fewer than eight sources.
19. Calm.
20. One Aura still waiting for a green source, under five sources.
21. Tranquil.
22. Web, once we have four or more sources **in play**.
23. Night's Reach.
24. Heights.
25. Web, before that.
26. Haze with nothing to repeat, or a second Haze.
27. Further Groves.
28. Cleansing.
29. Further Sprawls.
30. Further Wild Growths.
31. Further lands.
32. Sphere.
33. Dead legends.

## 4. The overflow order, first to go first
Every card has its own place. A card reaches this list only when no slot above claims it.
1. Cleansing, dead copy (its live copy is worth least)
2. Calm, dead copy
3. Harvest, dead copy
4. Rage, dead copy
5. Fangs, dead copy
6. All, dead copy
7. Sphere of Safety (five mana; here it only counts for Serra's Sanctum)
8. Serra's Sanctum (few enchantments in play, otherwise slot 10)
9. Mountain (red: 3 cards besides All)
10. Swamp (black: 3 cards)
11. Island (blue: 5 cards)
12. Plains (white: 10 cards)
13. Sacred Foundry (two colours, no green)
14. Watery Grave (same, and it covers Fangs)
15. Vivid Creek (enters tapped; two uses of any colour)
16. Vivid Meadow (same, but its own colour is white)
17. Forest (green, hosts a Sprawl)
18. Stomping Ground
19. Overgrown Tomb
20. Breeding Pool
21. Temple Garden
22. Verdant Catacombs
23. Wooded Foothills
24. Misty Rainforest
25. Windswept Heath (its non-Forest targets are white, the most needed second colour)
26. Wild Growth
27. Utopia Sprawl (any colour)
28. Honden of Cleansing Fire (+1 Shrine, four mana)
29. Sterling Grove, spare
30. Paradox Haze, spare or with nothing to repeat
31. Honden of Life's Web (five mana)
32. Sanctum of Shattered Heights (+1 Shrine, three mana)
33. Honden of Night's Reach (+1 Shrine, and can lock the opponent)
34. Sanctum of Tranquil Light (+1 Shrine for one mana)
35. Sanctum of Calm Waters (X cards a turn)
36. Honden of Infinite Rage
37. Sanctum of Stone Fangs
38. Sanctum of Fruitful Harvest
39. Sanctum of All

Two state changes: spare lands (8-25) go by the colour score first and this order second; Web moves above Night's Reach with four sources in play.
Night's Reach, Web, Tranquil and Heights are one-ofs, so they never have a dead copy.

## 5. Worked examples
Method: a throwaway script of the ladder produced the picks, and I read each one against the ladder. The same script on 20,000 random hands gave the same ladder
after shuffling the hand every time. That confirms nothing falls back to hand order; it says nothing about strength.

### Opening hands (empty board; the card that goes at each step)
| # | hand | 7 -> 6 | 6 -> 5 | 5 -> 4 | 4 -> 3 | the three kept |
|---|---|---|---|---|---|---|
| 1 ideal | Temple Garden, Catacombs, Watery Grave, Sprawl, All, Fangs, Harvest | Harvest | Fangs | Temple Garden | All | Catacombs, Watery Grave, Sprawl |
| 2 one land | Misty, Sprawl, Wild Growth, Grove, Fangs, Rage, All | Grove | Rage | Wild Growth | All | Misty, Sprawl, Fangs |
| 3 two lands, no Aura | Temple Garden, Swamp, Fangs, Rage, Calm, Haze, Grove | Calm | Haze | Rage | Fangs | Temple Garden, Swamp, Grove |
| 4 five lands | Forest, Island, Overgrown Tomb, Foothills, Vivid Meadow, All, Rage | Forest | Overgrown Tomb | Rage | Island | Foothills, Vivid Meadow, All |
| 5 six lands | Forest, Mountain, Plains, Breeding Pool, Heath, Catacombs, Cleansing | Plains | Forest | Breeding Pool | Cleansing | Mountain, Heath, Catacombs |
| 6 no green | Island, Mountain, Sacred Foundry, Sprawl, Wild Growth, All, Fangs | Wild Growth | Sprawl | Fangs | Mountain | Island, Sacred Foundry, All |
| 7 no green, cheap | Island, Swamp, Plains, Wild Growth, Fangs, Calm, Tranquil | Tranquil | Wild Growth | Calm | Island | Swamp, Plains, Fangs |
| 8 engine-heavy | Breeding Pool, Stomping Ground, All x3, Grove, Haze | All | All | Haze | All | Breeding Pool, Stomping Ground, Grove |
| 9 Aura-heavy | Overgrown Tomb, Temple Garden, Sprawl x2, Wild Growth x2, Harvest | Wild Growth | Wild Growth | Sprawl | Harvest | both lands, Sprawl |
| 10 weak spells | Heath, Swamp, Breeding Pool, Sphere x2, Cleansing, Web | Sphere | Sphere | Cleansing | Web | the three lands |
| 11 Serra's Sanctum | Serra's Sanctum, Forest, Wild Growth, Grove, Tranquil, Night's Reach, Harvest | Night's Reach | Tranquil | Harvest | Grove | Serra's Sanctum, Forest, Wild Growth |
| 12 clumsy | Catacombs, Misty, Plains, Haze x2, Calm, Heights | Haze | Haze | Heights | Calm | the three lands |
| 13 red, no black | Temple Garden, Stomping Ground, Plains, Fangs, Rage, Wild Growth, Calm | Calm | Fangs | Plains | Rage | Temple Garden, Stomping Ground, Wild Growth |
| 14 one land, fast | Forest, Sprawl, Wild Growth, Tranquil, Fangs, Web, Harvest | Web | Tranquil | Wild Growth | Harvest | Forest, Sprawl, Fangs |

- #1 at four is Catacombs, Watery Grave, Sprawl, All: the fetch (green + white), blue / black and a red Sprawl make every colour of All.
- The usual four is two lands, an Aura and one spell (43% of random hands), or three lands and one spell (26%).
- **Weakest result:** about 8% of random hands end at four cards as three lands and an Aura with no spell. They held no All, Grove, Fangs, Rage or Harvest, so what
  went was a minor Shrine, a Web or a Haze. I left it.

What the examples changed in the ladder:
- #2 at three first kept All on one land and one Aura; hence "All needs three sources".
- #10 and #12 at three first kept Web or Calm over the third land; hence neither can take the engine slot.
- #5 at five first kept five lands and no spell; hence slot 11.
- #14 first kept Web over Harvest; hence Web is only a backup for Fangs and Rage.

### Cleanup, eight cards down to seven (the next two to go in brackets)
- **A. All, Calm, Fangs in play;** Temple Garden, Overgrown Tomb, Breeding Pool, Heath, Sprawl. Hand: Sphere, Cleansing, Calm, All, Temple Garden, Wild Growth, Rage, Haze.
  Goes: **Calm**, dead (then the dead All, then Sphere). Haze is kept first: it repeats All.
- **B. No land in hand;** Temple Garden, Breeding Pool, Forest, Sprawl, Harvest in play. Hand: Web, Cleansing, Night's Reach, Grove, Rage, Fangs, Tranquil, Haze.
  Goes: **Cleansing** (then Night's Reach, then Web).
- **C. Mana-rich, no red;** Temple Garden, Overgrown Tomb, Breeding Pool, two Wild Growths, Fangs, Harvest, All in play. Hand: Mountain, Island, Temple Garden, Serra's
  Sanctum, Heights, Web, Sphere, Wild Growth. Goes: **Sphere** (then Island, then Temple Garden). Serra's Sanctum and the Mountain stay.
- **D. Stuck on two lands;** Temple Garden, Forest, Wild Growth in play. Hand: All, Rage, Calm, Night's Reach, Cleansing, Harvest, Web, Sprawl.
  Goes: **Cleansing** (then Web, then Night's Reach). The Sprawl is the fourth source.
- **E. Red missing;** Temple Garden, Overgrown Tomb, Breeding Pool, Forest, Wild Growth, Harvest in play. Hand: All, Mountain, Swamp, Web, Cleansing, Night's Reach, Haze, Tranquil.
  Goes: **Swamp** (then Cleansing, then Night's Reach). The Mountain is the colour All lacks.

## 6. The existing Calm Waters and Shattered Heights rules
There are three rules today, all in `ShrinesProvider`:

**a. Calm Waters' discard menu (`ShrineLootRestrict`): agrees, keep it.** With a dead legend in hand it offers only dead legends, plus any Shrine while
All is in play (All can put it back from the graveyard). Otherwise every name is searched. The new order only sets which name comes first.
Dead first is right in both places: if several cards must go, the dead one costs nothing now and the live one can be chosen later, with more known.

**b. The card held back for Calm's next draw (`kSpare` in `CastDominanceKeep`): should use this order.** It is a second hand-written order, and it disagrees:

| point | `kSpare` | this draft |
|---|---|---|
| Sprawl and Wild Growth | Sprawl goes first | Wild Growth goes first; Sprawl makes any colour |
| Sphere | kept over both Auras and all lands | goes before both |
| Shattered Heights | kept over Night's Reach and Web | goes before Night's Reach, and before Web with four sources in play |
| Web and Night's Reach | Night's Reach kept | the same, except Web is kept with four sources in play |
| Haze and Harvest | Haze kept over Harvest | the same when Rage or All is in play (slot 7), otherwise Harvest first |
| Grove and Calm | Grove kept over Calm | the same for the first Grove; further Groves go before Calm |
| All lands / all dead legends | share one rank each | one place each, as the no-ties rule asks |

That rule fires when the rest of the hand is being cast, so mana is plentiful and the Aura and land differences matter little.

**c. Shattered Heights' fodder (`ActivationDiscardCandidates`): a different question, keep it separate.** It discards a **live** Shrine so that All
can put it into play for free, and never offers a dead one, which All would gain nothing from. That is a way to cheat a Shrine into play, not a choice of the least useful card.
Heights only hits creatures and planeswalkers, so against the goldfish it does not make a dead legend useful either. Calm's discard is the only real use for one.

Notes for the build:
- One ranking function, called by cleanup, bottoming, Calm's default beyond the horizon, and (b).
- (b) runs inside the plan search, so compute the ranking once per decision.
- It changes play (Calm's default moves), so it needs a paired A/B as well as unit cases for section 5.
- The colour test is approximate: it counts colours covered, not whether five sources can pay {W}{U}{B}{R}{G} together. It should read the colour a Sprawl in play has named.

## 7. Judgement calls for the USER
1. **Three cards: two lands + an Aura, or two lands + All / Grove?** Default: the Aura. You draw either kind equally often (8 Auras, 8 All / Grove), and the Aura works from turn 1.
2. **All or Grove when short of mana (under three sources)?** Default: Grove. It costs two and finds All.
3. **Fangs and Harvest ahead of the fourth and fifth source?** Default: yes. On Panglacial you wanted mana up to five lands before Debt; here these cost two and three, and Harvest makes mana.
4. **One land drop kept ahead of the minor Shrines until eight sources?** Default: yes. This departs from your "spare lands last": at five sources a hand full of spells
   is limited by mana. Every other spare land still goes before any live Shrine.
5. **Order of the minor Shrines:** Calm, Tranquil, Night's Reach, Heights, Web, Cleansing, with Web above Night's Reach from four sources in play. Is Night's Reach worth more because of the free turns? Default: as listed.
6. **One shared order replacing `kSpare`?** Default: yes.

## 8. Two amendments under test (2026-12-28; both default OFF, the USER's to adopt)
From the three games the buckets lost in the bottoming comparison that were replayed with traces (seeds 271430024, ...061, ...086). They were
picked because they were lost, so they are a reason to test, not evidence.
- **Waiting Aura** (`MTG_SHRINES_SHED_AURA_WAITS`). ...061, down to five: Serra's Sanctum, Sprawl, Wild Growth, two Groves, Calm, Rage. The ladder bottoms
  both Auras (no green source, slot 20) and keeps both Groves. The look-ahead bottoms the Groves and wins a turn sooner. Amendment: one
  Aura that waits for green is kept right after the damage Shrine (slot 6).
- **Cheap Shrine** (`MTG_SHRINES_SHED_CHEAP_SHRINE`). ...086, down to six: Temple Garden, Vivid Meadow, Watery Grave, Wild Growth, two Groves, Calm. The ladder
  bottoms Calm; the look-ahead bottoms the Watery Grave and wins a turn sooner. Amendment: with three sources and no Shrine kept or in play,
  one of Calm, Tranquil, Night's Reach, Heights goes ahead of the fourth source. ...024 has the same shape, but the amendment does not
  change it (its third source is a land at slot 5).
Test: paired mulligan games, buckets against buckets with one amendment, Standard and 2HG. Results: pending.
