# Counterspells: cast-order draft (2026-12-24, agent draft, USER to review)

**Status: (D) no order exists.** No provider names this deck. By the routing code (read, not run) nothing in the list
trips an archetype signature, so it would play on GenericProvider's tiers. Those put Sapphire Medallion at 16 and every
other spell at 20, and the ties fall to hand order. Card facts: `cards.json` for Counterspell / Memory Lapse / Island,
the research drafts `logs/control-decks/Counterspells/*.json` for the rest.

**Mechanism proposed.** The EE duel precedent (`wip/duel-castorder`, `eecastorder::Table()`):
* one table of (name, position), rank = 10 x position, in a new `CounterspellsProvider`;
* `CastOrderTotalByName()` and `OrderOpaqueCastsByRank()` true, so FoF, Charm, Cryptic and the cycle are ranked and
  not left in hand order;
* abilities are rows of their own, through `CastOrderActionRank` (USER: *"We should include abilities in the list"*);
* `CounterspellsDuel : DuelBase<CounterspellsProvider>` inherits the table;
* main-phase classification through `MainPhaseOverride`.

**The order is not the hold decision.** This list orders only the spells the search has already chosen to cast on our
own turn. In this deck almost every card belongs on the opponent's turn (USER Q15: *"Essentially the entire deck plays
on the opponent's turn"*). Holding versus deploying is decided by WP-C6 (`duel-hold-vs-deploy.md`, H0-H6) and the
end-step own-instant window (plan §6). Until those exist, the duel lookahead gives held mana no value, so a main-phase
FoF or Charm weakly dominates holding it. No cast order can fix that, and this draft does not try to.

## Proposed order (own turn)

| Pos | Item | Main (goldfish / duel) | Why |
|---:|---|---|---|
| 1 | Land drop (Island, or Mystic Sanctuary with its recur-to-top trigger) | m1 / m2 | All 24 lands make {U}, so which land to play is rarely worth a draw first. An untapped Sanctuary puts an instant from the graveyard on top, and the draws below then pick it up (the FoF reveal, the Charm or Cryptic draw). If the drop came after the draws, that pickup would be impossible. See Q1. |
| 2 | Miscalculation: cycling {2} (ability) | m1 / m2 | The cheapest look. It is an ability, so Medallion does not discount it, and looking first costs nothing. In a duel its home is the opponent's end step. |
| 3 | Archmage's Charm (draw-two mode) | m1 / m2 | {U}{U}{U} has no generic part, so Medallion does not reduce it. Draw before committing to the Medallion. |
| 4 | Sapphire Medallion | m1 / m2 | The cost reducer goes ahead of every blue spell it discounts (FoF, Cryptic, Snapcaster, Gearhulk, Sublime). It is the only sorcery-speed permanent. |
| 5 | Fact or Fiction | m1 / m2 | The cheapest discounted draw ({2}{U} with one Medallion). It goes before the creatures so that it is in the graveyard as a recast target. |
| 6 | Cryptic Command (draw + bounce / draw + tap) | m1 / m2 | A draw after FoF. Tapping the opponent's creatures before our combat lets Gearhulk attack past blockers, so in a duel it is m1 when that is the line. |
| 7 | Snapcaster Mage | m2 / m2 | It flashes back an instant already in the graveyard, so it comes after the draws that put one there. In goldfish, with no target, it is a vanilla 2/1. |
| 8 | Snapcaster Mage: flashback cast of the granted card (ability) | m2 / m2 | Immediately after its source (USER: abilities are rows of the list). |
| 9 | Torrential Gearhulk (+ its searched ETB recast) | m2 / m2 | Same reason as Snapcaster. It is the deck's goldfish clock (5/6). It has no haste, so main 2. |
| 10 | Sublime Epiphany | m2 / m2 | Its token-copy mode needs Gearhulk or Snapcaster already on the battlefield, and a Gearhulk copy recasts another instant. |
| 11 | Dismiss | (rider) | The counters below are never main-phase casts of their own. In goldfish they exist only as the self-target counter rider (they ride the host spell's position). In a duel they are responses (AfterCast / AnswerOptions), which the menus search. These positions only make the list total. |
| 12 | Counterspell | (rider) | as 11 |
| 13 | Memory Lapse | (rider) | as 11. goldfish_inert. |
| 14 | Spell Snare | (rider) | as 11 |
| 15 | Miscalculation (cast) | (rider) | as 11. goldfish_inert as a cast. |
| 16 | Force of Will | (rider) | as 11. Last, so that it keeps its pitch fodder. |

## Goldfish vs duel

* **Goldfish:** the order above applies as written. Only Medallion, the draws, Snapcaster, Gearhulk and Sublime ever
  cast. Plan Q2 proposes making this deck **duel-only**. If the USER agrees, the goldfish column is moot.
* **Duel, main 2 for everything on our own turn.** Nothing here gains from main 1: Gearhulk and Snapcaster have no
  haste, and Medallion buys no tempo there. Casting in main 2 keeps counter mana open through our own main 1 and combat,
  where the opponent's responses (burn at Gearhulk, Remand) would land. The one exception is Cryptic's tap mode on a
  Gearhulk attack turn.
* **Cards that live outside this order in a duel:** every counter (11-16 and Cryptic's counter modes) and Charm's
  counter mode. Charm's draw, FoF, Cryptic's draw, Miscalculation's cycle, and the flashed Snapcaster / Gearhulk belong
  at the opponent's end step once the shared EndStep own-instant window exists (W3 §5 / WP-C4).

## Not yet implemented (positions provisional)

* Not on `feature/control-mode`. **I1** (done on `wip/counterspells-cards`, `ad2b0ea62`): Dismiss, Spell Snare,
  Miscalculation, Sapphire Medallion, Mystic Sanctuary, Force of Will.
* **Wave 2:** Cryptic Command, Archmage's Charm, Sublime Epiphany (P4 modal); Snapcaster Mage, Torrential Gearhulk (P5
  graveyard casts); Fact or Fiction (P8 piles).
* **Implemented:** Counterspell, Memory Lapse, Island.

## Questions for the USER

1. **Land drop before the draws** (position 1). This departs from agreed principle 1, "draw before the land drop". The
   reasons: every land makes {U}, and an untapped Mystic Sanctuary's top-set is only reachable if the land comes before
   the draws. At depth > 0 the search folds the drop timing anyway (`fold_land`), so this mainly fixes the d0 / playout
   order. **Default: land first.**
2. **Draws that Medallion does not discount (the Miscalculation cycle, Archmage's Charm) go before Medallion.** The
   alternative is Medallion first, always. **Default: those two draws first, Medallion before every discounted spell.**
3. **Duel: every own-turn cast in main 2**, except Cryptic's tap-before-combat line. **Default: yes.**
