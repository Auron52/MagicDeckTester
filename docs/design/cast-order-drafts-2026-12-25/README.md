# Cast-order drafts, batch 5 (2026-12-25): Braid of Fire, Confusion, Esper Curse Control, Reduce Cost Instants

These are agent drafts for the USER to review. Cast order and main-1 / main-2 placement are USER-owned: nothing here is
adopted, and nothing is built. Each draft proposes:
* a full order with **one item per position**, abilities, faces and graveyard casts included (USER rulings 2026-12-20);
* a main-1 / main-2 column for goldfish and for the duel;
* what must be held up for the opponent's turn (which a cast order cannot express);
* open USER questions, each with the default the draft takes.

The four drafts use the same mechanism as batch A-D (`wip/castorder-a..d`, `docs/design/cast-order-drafts-2026-12-24/`),
which is the EE duel precedent (`wip/duel-castorder`):
* one per-deck table in a new provider (rank = 10 x position, `CastOrderTotalByName`, ability and mode rows through
  `CastOrderActionRank`), inherited by `<Deck>Duel : DuelBase<...>`;
* each table sits behind a per-deck flag, **default OFF until the USER approves**: `MTG_BRAID_CAST_ORDER`,
  `MTG_CONFUSION_CAST_ORDER`, `MTG_ECC_CAST_ORDER`, `MTG_RCI_CAST_ORDER`.

Card facts come from `cards.json` on `wip/ctl-premerge` and, for the new cards, the research drafts in
`logs/control-decks/<Deck>/*.json` (oracle text Scryfall-checked by the research agents). No draft has been measured.

## Common points

* **A cast order is not the hold decision.** It ranks only what the search already chose to cast on our own turn. Holding
  counters and instants for the opponent's turn is WP-C6 (`duel-hold-vs-deploy.md`, H0-H6) plus the end-step own-instant
  window.
* **Routing hazard, all four.** Each list has the `anti` inputs that misrouted Crucible, Boros Control and Reduce Cost
  Sorceries to `AntiLifegainProvider`: Enlightened Tutor, `tutor_to_hand` cards, fetchlands. The `wip/ctl-routing` static scan
  covered the sixteen earlier lists, not these four. Check `--cast-order-report` before building.
* **Main 2** is searched only where `DeckUsesSecondMain` is true (X-1). Of these four, only Reduce Cost Instants has it (it
  runs convoke). Esper's one main-2 rule is therefore inert until X-1 is answered. Braid and Confusion want main 1 for
  everything anyway.
* **Land drop position.**
  * Braid, Confusion and RCI put the land early. In Braid and RCI the reason is that a fetch's shuffle has to come before
    the tutor-to-top (the X-5 exception). Confusion's only own-turn draw, Ronin's channel, goes first, then the land.
  * Esper keeps principle 1 ("draw first"): Ponder and Brainstorm, then the land, then the fetch crack, which shuffles away
    the two cards Brainstorm put back.
  * At depth > 0 the drop timing is folded (`fold_land`), so this mostly fixes d0 and the playout.
* **Enlightened Tutor** (three of the four lists) goes after every shuffle of the turn. Its better homes are the existing
  upkeep tutor-to-top window and the opponent's end step.

## Per deck: the one thing that matters most

* **Braid of Fire:**
  * The order is also the canonical order of the P21 own-upkeep plan, where Braid's {R} must be spent.
  * Muddle's transmute (finds Braid) goes first, then Braid, Haze, Anvil.
  * The tutor goes before the draws (a tutored card can be drawn this turn), then the draws, Karn's Bastion, and the X burn
    last.
  * A revised upkeep playout order puts Bastion before non-lethal burn and never holds floating {R}.
  * Until SC1-extended and P21 exist, the deck has no engine and no off-turn X spells.
* **Confusion:**
  * What enters, and in which order, decides what is stolen. Genesis Chamber goes before Confusion, which goes before the
    creatures. Norin goes first among the 1-drops (it re-enters after any later cast), then Glitterfang (it returns every
    end step).
  * Karn goes before Chamber and Lattice, so a −2 wish of either can be cast the same main.
  * Duel-only is recommended (README-C CF-C1). Nothing works in a duel until S3, the duel control-change core.
* **Esper Curse Control:**
  * Ponder, Brainstorm, land, then the fetch crack (the Brainstorm + shuffle line).
  * Inquisition, then Thoughtseize, then a madness row for Fool's Wisdom (self-Thoughtseize).
  * Verdict goes before Swords, and waits for main 2 while we control an attacker (an Unbinding steal).
  * Misfortunes goes first among the curses; the hard-cast curse order equals README-E Q3's put order.
* **Reduce Cost Instants:**
  * The two-Anvil Sprout Swarm loop. Two Anvils make buyback Swarm cost {G}, which a convoked green Saproling pays.
  * The order runs Anvil, tutors, Whir (the second Anvil), then Swarm in MAIN 2, after combat, so existing Saprolings
    attack before the loop taps anything. The first iteration needs {G} from one of only three green lands.
  * The Anvil imprint order defaults to the deck's discard shed order.
  * In the duel the loop belongs at the opponent's end step, which needs an instant token-maker family plus S-LOOP in the
    duel menus.

## Questions that need the USER, collected (details and defaults in each file)

* **Braid of Fire:**
  1. Land first (X-5 exception).
  2. Enlightened Tutor before the draws.
  3. The revised upkeep playout order (Bastion first, never hold {R}).
  4. Main 1 for everything (README-A Q3).
  5. Rift overload above single target.
* **Confusion:**
  1. Duel-only (README-C CF-C1).
  2. Genesis Chamber before Confusion.
  3. Norin, then Glitterfang, then Effigy and Ronin.
  4. Ronin's channel before the land drop.
  5. Karn −2 listed above +1.
  6. Sideboard (wish) card positions.
* **Esper Curse Control:**
  1. Ponder, Brainstorm, land, crack.
  2. Inquisition before Thoughtseize.
  3. Verdict in main 2 while we control an attacker (needs X-1).
  4. Hard-cast curse order = README-E Q3.
  5. The madness row after Thoughtseize.
* **Reduce Cost Instants:**
  1. Deck fact: the kill is the two-Anvil loop plus Nexus (README-G Q4).
  2. Swarm and Nexus in main 2.
  3. Tutor after the shuffles and before the looks.
  4. Imprint order = the shed order.
  5. Main-deck tutors before Cunning Wish.

## Next steps once the USER answers

1. Build each table in its deck provider behind its flag (default per the USER's answer), once the deck's cards are
   integrated.
2. Validate as a play change: a held-out goldfish A/B for the goldfish-enabled decks, and a paired duel A/B on the small set
   for duel behaviour (Confusion only after S3).
