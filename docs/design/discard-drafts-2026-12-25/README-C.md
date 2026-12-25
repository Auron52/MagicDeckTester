# Discard-bucket drafts, batch C (2026-12-25): the four batch-5 control decks

**These are AGENT DRAFTS for the USER to review. Discard buckets are USER-owned: nothing here is built or adopted.** Batches
A and B (`README-A.md`, `README-B.md`) cover the first sixteen control decks. This batch covers the four the USER added on
2026-12-25: Braid of Fire, Confusion, Esper Curse Control, Reduce Cost Instants. Each file proposes:
* buckets in keep priority, with the full shed order (one bucket per position; every in-bucket order is a full list);
* the reasoning for each bucket;
* deck-specific exceptions;
* the engine sites the rule reaches;
* open USER questions, each with the default the draft takes.

Card facts come from `cards.json` on `wip/ctl-premerge` and, for the new cards, the research drafts in
`logs/control-decks/<Deck>/*.json`. The plans come from the matching cast-order drafts in
`docs/design/cast-order-drafts-2026-12-25/`.

## Shared mechanism (all 4)

* **No provider names any of these decks today.** On `GenericProvider`'s max-MV shed, each would shed its finisher or its
  engine first:
  * Braid: Expansion // Explosion, Sphinx's Revelation;
  * Confusion: Lattice, Confusion;
  * Esper: Splendor, Cruel Reality, Unbinding;
  * RCI: Dig Through Time, the Teachings, Whir.
* **Where each rule lives.** It belongs in the per-deck provider the cast-order draft proposes, behind a flag that is
  **default OFF until the USER approves** (the EE precedent): `MTG_BRAID_BUCKET_DISCARD`, `MTG_CONFUSION_BUCKET_DISCARD`,
  `MTG_ECC_BUCKET_DISCARD`, `MTG_RCI_BUCKET_DISCARD`.
* **Routing hazard (all four).** Each list has the `anti` inputs (Enlightened Tutor, `tutor_to_hand`, fetchlands). A misroute
  to AntiLifegainProvider would apply ANOTHER deck's USER buckets. These lists were not in the `wip/ctl-routing` scan, so
  check `--cast-order-report` before building.
* **Sites:**
  * the **cleanup**, in every deck;
  * through `PutBackRanking` (default = the shed order), the same order also ORDERS Esper's Brainstorm put-back and RCI's
    Frantic Search discard pair (both stay searched);
  * the RCI cast-order draft proposes reading this order for the Anvil imprint too.
* **Not reached:** self-discard costs (cycling, channel, transmute); random or caster-picks discard; Perplex's "discard your
  hand" (no choice).
* **Every quota counts the battlefield as well as the hand** (the bucket doctrine). **A card that qualifies for two buckets
  fills the highest one with room.**
* **A common question for every deck (asked in each file):** return ONE index, or the whole lowest bucket for the executor's
  searched cleanup trials? **Default: one index.**

## Per deck: the one thing that matters most

| Deck | Mode | The finding | First shed |
|---|---|---|---|
| [Braid of Fire](Braid%20of%20Fire.md) | goldfish + duel changes | **Lands are the X:** the land quota is 7. **A second Braid or Haze is a live second engine**, which revises README-A's "extra Braids" near the bottom: by the card text both stack. Reliquary Tower is protected, since it removes the cleanup. In the duel an answer core of 2 comes first. | Cyclonic Rift (goldfish) / surplus lands |
| [Confusion](Confusion.md) | duel (+ goldfish contingency) | **The cleanup is frequent here.** Glitterfang returns to hand at every end step, Effigy and Ronin at ours, before the cleanup. The returners are fuel, not spares, so surplus lands and ramp go first. Dead duplicates: a second Confusion (its trigger on the same entrant is voided), a second Karn or Norin (legendary). A second Genesis Chamber is live. Lattice is kept only with Karn. | surplus lands / a second Confusion |
| [Esper Curse Control](Esper%20Curse%20Control.md) | duel + goldfish | **Misfortunes puts curses from the LIBRARY**, so a curse in hand is worth less once Misfortunes is out. **Fool's Wisdom is the first discard when {3}{B} is open** (madness casts it), but never at Brainstorm's put-back. Brainstorm is the most frequent reader of the order. | Fool's Wisdom (payable) / dead answers (goldfish) |
| [Reduce Cost Instants](Reduce%20Cost%20Instants.md) | goldfish + duel changes | **The combo core is protected:** two Anvils, Sprout Swarm, a {G} source (only three lands make it), and one imprintable instant per uncast Anvil. A discarded Mystical Teachings keeps flashback, so it is the first tutor shed at a real discard. Whir and Enlightened Tutor go dead once two Anvils are ours. | dead counters (goldfish) / counter overflow (duel) |

## Questions that need the USER, collected (details and defaults in each file)

* **Braid of Fire:**
  1. A second Braid or Haze is a live second engine (revising README-A Q4).
  2. Finisher core of 2: Explosion > Comet Storm > Bolt.
  3. Land quota 7.
  4. Duel answer order and core of 2.
  5. Reliquary Tower protection.
  6. One index.
* **Confusion:**
  1. Duel-only (README-C CF-C1).
  2. Steal fodder above the 5th mana source.
  3. Lattice only with Karn.
  4. A second Chamber is live.
  5. One index.
* **Esper Curse Control:**
  1. Fool's Wisdom first when its madness is payable (real discards only).
  2. Duel answer order and core of 2.
  3. Curses in hand worth less once Misfortunes is out.
  4. The put-back reads the same order.
  5. Late discard spells to surplus.
  6. One index.
* **Reduce Cost Instants:**
  1. The combo core above everything but 4 lands (rests on README-G Q4).
  2. Imprint fodder kept.
  3. Tutor order.
  4. Duel counter order and core of 2.
  5. The Mystical Teachings flashback tie-break.
  6. Veil only against blue or black.
  7. One index.

## Next steps once the USER answers

1. Build each rule in its deck provider behind its flag (default per the USER's answer), once the deck's cards are
   integrated.
2. Validate it like any discard policy (`docs/design/per-deck-discard-analysis-phase.md`): searched-label regret where real
   cleanups occur. For duel behaviour, a paired duel A/B on the small set (Confusion only after S3).
