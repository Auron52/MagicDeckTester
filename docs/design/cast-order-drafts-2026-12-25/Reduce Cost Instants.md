# Reduce Cost Instants: cast-order draft (2026-12-25, agent draft, USER to review)

**Status: (D) no order exists.** No provider names this deck. Card facts: `cards.json` on `wip/ctl-premerge` for Semblance
Anvil, Memory Lapse, Enlightened Tutor, Fact or Fiction, Nexus of Fate, Surgical Extraction and the karoo lands. The research
drafts `logs/control-decks/Reduce Cost Instants/*.json` (README-F counters, README-G spells) cover the rest. Cyclonic Rift
and Sphinx's Revelation are in `logs/control-decks/Braid of Fire/`. Dig Through Time is in `logs/control-decks/Atemsis/`
({6}{U}{U}, delve, look at seven and take two).

List (60): 4 Semblance Anvil, 4 Cunning Wish, 4 Mystical Teachings, 4 Waterlogged Teachings, 2 Whir of Invention, 4
Enlightened Tutor, 1 Sprout Swarm, 3 Sphinx's Revelation, 1 Dig Through Time, 3 Rewind, 4 Memory Lapse, 1 Unwind, 1 Perplex, 1
Arcane Denial, 1 Cyclonic Rift, 1 Curtains' Call, 21 lands (10 fetchlands, shocks, two karoos, Raffine's Tower, Spara's
Headquarters, Islands). The sideboard (15, all instants) is Cunning Wish's toolbox (README-G Q1 default): Rewind, Cyclonic
Rift, Exclude, Whir of Invention, Nexus of Fate, Sphinx's Revelation, Unwind, Frantic Search, Evacuation, Fact or Fiction,
Snap, Surgical Extraction, Curtains' Call, Sprout Swarm, Veil of Summer.

**Mechanism proposed.** This follows the EE precedent: one (name, position) table in a new `ReduceCostInstantsProvider`,
behind `MTG_RCI_CAST_ORDER`, **default OFF until the USER approves**; `CastOrderTotalByName()` true; ability, face and
graveyard rows through `CastOrderActionRank`; inherited by `ReduceCostInstantsDuel : DuelBase<...>`. **Routing hazard:**
Enlightened Tutor, Cunning Wish and both Teachings (`tutor_to_hand`) plus ten fetchlands are the `anti` inputs that misrouted
Reduce Cost Sorceries. Batch 5 was not in the `wip/ctl-routing` scan. Check `--cast-order-report`.

## The kill, and what it asks of the order

**The two-Anvil Sprout Swarm loop** (README-G Q4 default; card text checked):
* Each Semblance Anvil that imprinted an instant makes our instants cost {2} less, generic only, never below the coloured
  pips. Sprout Swarm with buyback is {1}{G} + {3} = {4}{G}, so two Anvils bring it to **{G}**.
* Convoke lets a creature we control pay {G}, if it is green, and the Saproling is a green 1/1. Convoke is not a {T}
  ability, so a summoning-sick Saproling can pay.
* Each buyback cast therefore taps one Saproling, makes a new untapped one, and returns Swarm to hand. That is unbounded,
  for free.
* **The first iteration needs {G} from a land.** Only Breeding Pool, Simic Growth Chamber and Spara's Headquarters make
  {G} (Misty Rainforest can fetch Breeding Pool). That scarcity feeds the discard draft's land keep.
* With ONE Anvil, buyback Swarm costs {2}{G}. That is a token a turn, not a loop.

What follows for the order:
1. **Anvil before every instant.** Whir of Invention (X = 3) puts the second Anvil straight onto the battlefield. Improvise
   taps the first Anvil to pay {1} (a tapped Anvil still reduces). README-G E1: a put Anvil imprints nothing until its
   imprint pin exists.
2. **Tutors before Sprout Swarm:**
   * the Teachings find the main-deck Swarm (and Whir and Enlightened Tutor);
   * Cunning Wish finds the side Swarm, Frantic Search, Veil, Nexus.
3. **Sprout Swarm in MAIN 2, after combat.** The Saprolings that attack are tapped and cannot convoke afterwards. A loop
   started in main 1 would tap the very creatures that should attack. The loop never needs an untapped attacker: its first
   iteration is paid with {G} from a land. `DeckUsesSecondMain` is true here because the deck runs convoke (README-G), so
   main-2 placement is live.
4. **Nexus of Fate after the Swarm.** The extra turn lets this turn's Saprolings attack.

## Proposed order (own turn)

| Pos | Item | Main (goldfish / duel) | Why |
|---:|---|---|---|
| 1 | Land drop (fetch cracked on play; a karoo returns a land; Waterlogged Teachings' back face Inundated Archive) | m1 / m1 | The fetch's shuffle comes before Enlightened Tutor's top placement (12). This follows the Reduce Cost Sorceries precedent and the X-5 exception: the lands carry a shuffle or a bounce. The drop timing is folded at depth > 0 (`fold_land`). |
| 2 | Perplex: transmute {1}{U}{B} (ability, sorcery speed) | m1 / m1 | It finds a mana-value-3 card: Semblance Anvil, Cunning Wish or Unwind. It goes before Anvil, so that a transmuted Anvil can be cast in the same main. Transmute is an ability, so the Anvil never reduces it. |
| 3 | Semblance Anvil | m1 / m1 | The reducer goes before every instant it discounts. The imprint is a searched variant; its ORDER is below (Q4). A second Anvil cast the same turn costs {1} only if the first imprinted an artifact (an Anvil). |
| 4 | Mystical Teachings (hand cast) | m1 / (EOT) | Tutor for an instant or a flash card: Sprout Swarm, Whir, Enlightened Tutor, a draw. {1}{U} under one Anvil. It goes ahead of Waterlogged because once in the graveyard it is a flashback tutor (8). |
| 5 | Waterlogged Teachings | m1 / (EOT) | The same tutor without flashback. It goes after Mystical, so a Waterlogged in hand keeps its land face (Inundated Archive) available. |
| 6 | Cunning Wish | m1 / (EOT) | It wishes an instant from the sideboard and exiles itself. It goes after the Teachings, so the main-deck copies are used first and the singleton side copies are kept. It goes before every side-only card below (7, 9, 11, 13, 17, 21, 22, 29). |
| 7 | Frantic Search (wished) | m1 / (EOT) | Draw two, discard two, untap three lands: mana-positive under an Anvil ({U} for three lands). It goes early, so the mana and the cards serve everything after it. Its discard pair is the searched put-back fan, ordered by the deck's shed order (discard draft). |
| 8 | Mystical Teachings: flashback {5}{B} (graveyard cast) | m1 / (EOT) | Flashback is a cast, so the Anvils reduce it: {3}{B} with one, {1}{B} with two. It goes after the hand tutors and Frantic, which supply the mana. |
| 9 | Veil of Summer (wished) | m1 / m1 | Duel: spells we control cannot be countered this turn, and we get hexproof from blue and black. It goes before Whir and the Swarm on the combo turn. Goldfish: dead (its draw needs an opponent's blue or black spell). It costs {G}, from the same scarce green sources the loop needs. |
| 10 | Whir of Invention (X = 3, improvise) | m1 / (EOT) | Puts the second Anvil onto the battlefield. After the hand Anvil, so it is discounted and can improvise by tapping that Anvil. After the Teachings, which may have found it. |
| 11 | Snap (wished; on our own Saproling) | m1 / m1 | Under an Anvil it costs {U} and untaps two lands: +1 mana when a spare Saproling exists. Before the expensive spells. Its duel removal use is a response. |
| 12 | Enlightened Tutor | m1 / (EOT, upkeep) | It puts an Anvil on top. It goes after every shuffle this turn (1, 2, 4, 5, 8, 10) and before the looks and draws (13-15), so Dig, Fact or Fiction or Revelation can pick the Anvil up this turn. Its better homes are the existing upkeep tutor window and the opponent's end step. Nexus of Fate (17) shuffles itself back in, which would bury the card (Q3). |
| 13 | Fact or Fiction (wished) | m1 / (EOT) | It reveals five and the opponent splits them. After the tutor-to-top, so the Anvil is among the five. {1}{U} under one Anvil. |
| 14 | Dig Through Time | m1 / (EOT) | Look at seven, take two. Late, so the tutors and Frantic have fed the graveyard for delve. After Whir, so the second Anvil also discounts it. |
| 15 | Sprout Swarm (buyback face; the loop) | m2 / (EOT) | The kill (above). In main 2, after combat. In a duel its home is the opponent's end step: flash blockers, and the tokens untap with us. |
| 16 | Sprout Swarm (no buyback) | m2 / (EOT) | One Saproling, when buyback is unaffordable. A face row of its own. |
| 17 | Nexus of Fate (wished) | m2 / m2 | An extra turn, after the Saprolings are made, so that they attack in it. It shuffles itself back into the library, where the Teachings find it again. |
| 18 | Cyclonic Rift (overloaded) | (dead) / m1 | Duel: clears blockers before a Saproling attack, so it goes in main 1 of the attack turn. Goldfish: dead. |
| 19 | Cyclonic Rift (single target) | (dead) / m1 | As 18. |
| 20 | Curtains' Call | (dead) / m1 | Destroys two creatures (undaunted: {1} less per opponent). Removal before our attack. Its pairing with our own Saproling against a single creature is README-G Q3. |
| 21 | Evacuation (wished) | (dead) / (EOT) | Bounces ALL creatures, our Saprolings too (tokens cease). Never on our own attack turn. A defensive instant on the opponent's turn; listed only to make the list total. |
| 22 | Surgical Extraction (wished) | (dead) / m1 | Duel: graveyard hate. Cheap ({B/P}) and late. |
| 23 | Sphinx's Revelation | m1 / (EOT) | The X sink: it takes what is left. In the duel, life against Burn. |
| 24 | Rewind (rider) | (rider) | Counters are never own-turn casts. Goldfish: the self-target counter rider. Duel: responses (untap four lands, so it is free under an Anvil). These positions only make the list total. |
| 25 | Memory Lapse (rider) | (rider) | As 24. `goldfish_inert`. |
| 26 | Arcane Denial (rider) | (rider) | As 24. |
| 27 | Unwind (rider) | (rider) | As 24 (noncreature only; untaps three lands). |
| 28 | Perplex (counter, rider) | (rider) | As 24. `goldfish_inert` as a cast (README-F Q3). |
| 29 | Exclude (wished, rider) | (rider) | As 24 (creature spells only; draws a card). Dead in goldfish. |

## The Anvil imprint ORDER (a provider order only; every imprint stays a searched variant)

Every candidate shares the Instant type except Semblance Anvil itself. Imprinting Anvil discounts only the remaining Anvils.
So the question is which instant is least needed in hand. The draft's default is **the deck's discard shed order** (the
discard draft, `docs/design/discard-drafts-2026-12-25/Reduce Cost Instants.md`), per mode, with two fixed exceptions:
* **never Sprout Swarm** while it is the only copy in reach: it is ordered last, not removed;
* **Semblance Anvil next to last.**

This is the same reuse as `PutBackRanking`, which defaults to the shed order. One list answers "least needed in hand" for
the cleanup, Frantic Search's discard and the imprint (Q4).

## Goldfish vs duel

* **Goldfish: the order applies as written,** but only part of the deck is live:
  * dead: every counter, Exclude, Evacuation, Curtains' Call, Rift and Veil;
  * the clock: two Anvils plus Sprout Swarm, so many games may run past the horizon without the loop (README-G).
  
  Whether the deck is duel-only is the integration plan's Q2 (X-2); it is not proposed there today. **Draft default:
  goldfish-enabled**, because the loop is a real goldfish kill.
  
  In goldfish, "cast at the opponent's end step" collapses to our main 2. This is a disclosed PARTIAL, as with Chord on
  2026-10-04 (README-G Q2), so main 2 is where the Swarm goes.
* **Duel:** the same table. In the duel most of these cards belong at the opponent's end step (next section).

## Main 1 vs main 2

* **Main 1:** land, transmute, Anvil, the tutors, Frantic, Whir, the draws, and the removal on an attack turn (Rift,
  Curtains' Call).
* **Main 2:** both Sprout Swarm rows and Nexus of Fate.
* **Duel:** the same, with one difference. When no attack is planned and nothing needs to resolve this turn, the tutors and
  draws wait for the opponent's end step. That is a hold decision (WP-C6), not an order.

## Held up for the opponent's turn (outside this order)

In a duel nearly the whole deck is instants:
* the counters (Rewind, Unwind, Memory Lapse, Arcane Denial, Perplex, Exclude);
* Snap, Rift's overload, Evacuation and Curtains' Call (after attackers, end step);
* the draw-go tutors (Teachings, Wish), Fact or Fiction, Dig and Revelation at the end step;
* **the loop itself at the opponent's end step.**

The hold is WP-C6 (`duel-hold-vs-deploy.md`, H0-H6) plus the end-step own-instant window. Deck-specific prerequisites
(README-G E6):
* an instant token-maker family (Sprout Swarm at EndStep and AfterAttackers) plus S-LOOP in the duel's own-action menu;
* an instant put-tutor family (Whir off-turn);
* flashback at the end step (R7, Mystical Teachings);
* SC1's X-instant option (Revelation).

Without these, the combo exists only on our own turn.

## Not yet implemented (positions provisional)

Everything except Semblance Anvil (P13 on premerge), Memory Lapse, Enlightened Tutor, Fact or Fiction, Nexus of Fate,
Surgical Extraction and the lands. Key cores: S-CONVOKE-GENERIC, S-LOOP, E1 (put-Anvil imprint), S-IMPROVISE, C1 (untap on
resolve), S-FLASH. Dig Through Time is not in `cards.json` (drafted in the Atemsis directory).

## Questions for the USER (each with the default this draft takes)

1. **Deck fact (README-G Q4): is the kill the two-Anvil Sprout Swarm loop, backed by Nexus of Fate?** The order is built on
   it. **Default: yes.**
2. **Sprout Swarm (and Nexus) in main 2**, so that existing Saprolings attack before the loop taps anything. **Default:
   yes.** The alternative, main 1, loses those attackers.
3. **Enlightened Tutor after the shuffles and before the looks** (12), so Dig, Fact or Fiction or Revelation can draw the
   tutored Anvil this turn. A Nexus of Fate cast later in the turn shuffles it away. That line is rare: Nexus and an
   unresolved tutor in the same turn. **Default: as listed.**
4. **Anvil imprint order = the discard shed order**, with Sprout Swarm last and Anvil next to last. **Default: yes.** The
   alternative is a separate imprint list.
5. **Main-deck tutors before Cunning Wish** (4, 5 before 6), to keep the singleton side copies for later. **Default: as
   listed.**
