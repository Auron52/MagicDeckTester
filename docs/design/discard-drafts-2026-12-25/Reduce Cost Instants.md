# Reduce Cost Instants: discard buckets (AGENT DRAFT for USER review, 2026-12-25)

**Status: proposal only. Nothing is built or adopted.** Discard buckets are USER-owned (USER 2026-08-21 bucket doctrine;
USER 2026-11-26: *"the bucketing approach is what we should be using. In other words dividing cards into buckets by
function"*). README-G Q5 noted this deck's buckets were not drafted yet; this is that draft. Card facts: `cards.json` on
`wip/ctl-premerge` (Semblance Anvil, Memory Lapse, Enlightened Tutor, Fact or Fiction, Nexus of Fate, Surgical Extraction, the
karoos) and the research drafts in `logs/control-decks/Reduce Cost Instants/` (README-F, README-G). The plan comes from the
cast-order draft (`docs/design/cast-order-drafts-2026-12-25/Reduce Cost Instants.md`).

List (60): 4 Semblance Anvil, 4 Cunning Wish, 4 Mystical Teachings, 4 Waterlogged Teachings, 2 Whir of Invention, 4
Enlightened Tutor, 1 Sprout Swarm, 3 Sphinx's Revelation, 1 Dig Through Time, 3 Rewind, 4 Memory Lapse, 1 Unwind, 1 Perplex, 1
Arcane Denial, 1 Cyclonic Rift, 1 Curtains' Call, 21 lands. Sideboard: Cunning Wish's toolbox (README-G Q1 default). A wished
card is bucketed by the role named below.

## 1. The deck's plan, and why it discards

* **The kill:** two Semblance Anvils that imprinted instants make buyback Sprout Swarm cost {G}, which a convoked green
  Saproling pays. That is an unbounded loop. The first iteration needs {G} from a land, and only Breeding Pool, Simic
  Growth Chamber and Spara's Headquarters make it (Misty Rainforest can fetch Breeding Pool).
* **So the hand must protect four things:**
  * the Anvils;
  * Sprout Swarm;
  * **one imprintable instant per Anvil not yet cast:** the imprint exiles a nonland card from hand, and an Anvil cast with
    no instant to imprint discounts nothing;
  * **a green source.**
* **Where the order is read:**
  * the cleanup: a draw-go deck in the duel, plus Revelation, Dig, Fact or Fiction and Arcane Denial's delayed draw;
  * **Frantic Search's discard two** (wished): the searched put-back fan, ordered by `PutBackRanking`, which defaults to the
    shed order;
  * the cast-order draft proposes that the **Anvil imprint ORDER** also reads this shed order (its Q4).
* **A discarded Mystical Teachings is not fully lost:** it keeps flashback {5}{B} from the graveyard, reduced by the Anvils
  to {3}{B} or {1}{B}.
* **Goldfish:** dead are every counter (Memory Lapse and Perplex's cast are `goldfish_inert`; Rewind, Unwind and Arcane
  Denial have only the self-target rider), Exclude, Curtains' Call, Rift, Evacuation and Veil. Perplex's TRANSMUTE is live:
  it finds an Anvil or a Cunning Wish (mana value 3).

## 2. Engine discard sites this applies to

| Site | Hook | What the buckets do there |
|---|---|---|
| Cleanup (hand over 7), executor and rollout | `CleanupDiscardCandidates` / `CleanupDiscardShedOrder` | Decide the shed. |
| Frantic Search: discard two (wished) | `PutBackRanking` (default = the shed order) over the searched pair fan | ORDERS the pairs; the pair stays searched. |
| Semblance Anvil imprint (proposed) | the cast-order draft's imprint order | Orders the searched imprint variants (exile, not discard: see exceptions). |
| Owner-picks forced discard by an opponent | the discarding side's cleanup ranking | Same order, once W3 hidden information is wired. |
| Perplex answered by "discard your hand" | the whole hand | No choice. |
| Perplex's transmute | a self-discard COST | Not reached. |

Provider: none names this deck. On `GenericProvider`'s max-MV shed, the deck would shed Dig Through Time (8), Mystical
Teachings, Sphinx's Revelation and Whir first. It would keep Memory Lapse, dead in goldfish. The rule belongs in the
`ReduceCostInstantsProvider` the cast-order draft proposes, behind `MTG_RCI_BUCKET_DISCARD`, **default OFF until the USER
approves**.

## 3. Buckets, GOLDFISH

Every quota counts the **battlefield as well as the hand**. Keep priority, highest first. Only the overflow of each quota is
shed. A card fills the highest bucket with room.

| # | Bucket | Members | Quota (hand + battlefield) |
|---:|---|---|---|
| K1 | MANA-1 | lands, **at least one of them a {G} source** (Breeding Pool, Simic Growth Chamber, Spara's Headquarters, Misty Rainforest) | up to 4 lands |
| K2 | ANVILS | Semblance Anvil | up to 2 |
| K3 | SWARM | Sprout Swarm | 1 |
| K4 | IMPRINT FODDER | the most expendable instant in hand (dead-card order below) | 1 per Anvil in hand |
| K5 | ASSEMBLY | tutor order below | 2 in hand |
| K6 | MANA-2 | lands | up to 6 (Whir at X = 3 and Teachings' flashback both cost 6 before reductions) |
| K7 | DIG | Dig Through Time, Sphinx's Revelation, Fact or Fiction, Frantic Search (this order) | 1 in hand |
| K8 | ASSEMBLY OVERFLOW | tutors beyond K5, same order | no cap |
| K9 | EXTRA TURN | Nexus of Fate (wished) | 1 |
| K10 | DIG OVERFLOW | dig beyond K7, same order | no cap |
| K11 | DEAD / SURPLUS | the dead-card order below, then lands beyond K6, then Whir and Enlightened Tutor once two Anvils are ours (their only target is an Anvil) | shed first |

**Tutor order** (K5, K8; best first, one card per position):
1. Mystical Teachings: finds Sprout Swarm, Whir or Enlightened Tutor; flashback later.
2. Waterlogged Teachings: the same, without flashback; a land in a pinch.
3. Cunning Wish: the side Sprout Swarm, Frantic Search, Nexus.
4. Whir of Invention: puts an Anvil straight onto the battlefield (X = 3; improvise taps our artifacts).
5. Enlightened Tutor: an Anvil, to the top.
6. Perplex: transmute for an Anvil or a Cunning Wish.

**Dead-card order, goldfish** (K4 picks its top; K11 sheds in this order; one card per position):
1. Memory Lapse.
2. Exclude.
3. Arcane Denial.
4. Rewind.
5. Unwind.
6. Evacuation.
7. Curtains' Call.
8. Cyclonic Rift.
9. Surgical Extraction.
10. Veil of Summer.
11. Snap (it can untap two lands off our own Saproling, so it is the least dead).

**Shed order, most expendable first:** K11 (the dead-card order, except the copies K4 keeps as fodder; then surplus lands in
the land order below; then Whir and Enlightened Tutor beyond need) -> K10 -> K9 -> K8 (Perplex, Enlightened Tutor, Whir,
Cunning Wish, Waterlogged, Mystical) -> K7 -> K6 -> K5 -> K4 -> K3 -> K2 -> K1.

**Land order among surplus lands** (shed first, one per position):
1. a basic Island;
2. Hallowed Fountain;
3. Watery Grave;
4. Dimir Aqueduct;
5. Raffine's Tower;
6. a fetchland that cannot reach a {G} source (Polluted Delta, Flooded Strand);
7. Misty Rainforest;
8. Spara's Headquarters;
9. Simic Growth Chamber;
10. Breeding Pool.

The last {G} source is never surplus (section 5).

## 4. Buckets, DUEL (changes from the goldfish table)

* **K1a COUNTER CORE, inserted after K1:** 2 in hand, counter order (best first, one card per position):
  1. Rewind: hard, and untaps four lands (free under an Anvil).
  2. Memory Lapse: anything, for 2.
  3. Arcane Denial: hard for 2, but they draw up to two.
  4. Unwind: noncreature only; untaps three.
  5. Exclude: creature spells only; draws a card.
  6. Perplex: only against a controller with cards in hand.
* **K4 IMPRINT FODDER:** a counter beyond K1a serves, the worst first.
* **K7a REMOVAL, inserted after K7:** 1 in hand. Order: Curtains' Call, Cyclonic Rift, Snap, Evacuation (Evacuation also
  bounces our Saprolings).
* **Sphinx's Revelation** heads K7 (the life gain against Burn).
* **Veil of Summer** leaves the dead list: keep 1 while the opponent is blue or black (Merfolk) and the combo is being
  assembled. Otherwise it stays in K11.
* **Counter overflow** sits in K10, above surplus lands.

**Duel shed order, most expendable first:** K11 (Surgical Extraction, Veil when not live, surplus lands, Whir and
Enlightened Tutor beyond need) -> K10 (counter overflow, worst first: Perplex, Exclude, Unwind, Arcane Denial, Memory Lapse,
Rewind) -> K9 -> K8 -> K7a -> K7 -> K6 -> K5 -> K4 -> K3 -> K2 -> K1a -> K1.

## 5. Deck-specific exceptions

* **Never shed the last {G} source** while the loop is unassembled. A {G} source on the battlefield satisfies this.
* **Imprint fodder:** while an Anvil is in hand, the most expendable instant is kept (K4), not shed. The imprint needs a
  nonland card in hand.
* **Mystical Teachings at a real discard** (cleanup, Frantic Search): shed it before Waterlogged Teachings, because from the
  graveyard it is still a flashback tutor. This tie-break does NOT apply to the imprint, which exiles.
* **Sprout Swarm is never shed** while it is the only copy in reach (the side copy needs a Cunning Wish). It is also last in
  the imprint order.
* **Two Anvils ours:** Whir and Enlightened Tutor have no useful target left (the Anvil is the deck's only artifact or
  enchantment), so they drop to K11.

## 6. Open USER questions (each with the default the draft takes)

1. **The combo core (two Anvils, Sprout Swarm, a {G} source, imprint fodder) above everything but 4 lands.** This rests on
   README-G Q4 (the kill is the loop). **Default: yes.**
2. **Imprint fodder kept** (K4): one dead instant per uncast Anvil. **Default: yes.**
3. **Tutor order** Mystical > Waterlogged > Cunning Wish > Whir > Enlightened Tutor > Perplex. **Default: as listed.**
4. **Duel counter order and core size 2** (section 4). **Default: as listed.**
5. **Mystical Teachings first at a real discard** (the flashback tie-break). **Default: yes.**
6. **Veil of Summer kept only against a blue or black opponent** in the duel. **Default: yes.**
7. **One index or a searched bucket?** **Default: one index.** Frantic Search's pair fan stays searched either way.
