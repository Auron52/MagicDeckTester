# Counterspells: discard buckets (AGENT DRAFT for USER review, 2026-12-25)

**Status: proposal only. Nothing is built or adopted.** Discard buckets are USER-owned (USER 2026-08-21 bucket doctrine;
USER 2026-11-26: *"the bucketing approach is what we should be using. In other words dividing cards into buckets by
function"*). Card facts are from `cards.json` on `wip/ctl-premerge` (the integrated card data; most of this list is not
on `feature/control-mode` yet). The plan comes from the cast-order draft
(`wip/castorder-a:docs/design/cast-order-drafts-2026-12-24/Counterspells.md`).

List (60): 4 Counterspell, 4 Cryptic Command, 4 Dismiss, 4 Memory Lapse, 2 Force of Will, 2 Miscalculation, 1 Spell
Snare, 2 Archmage's Charm, 2 Fact or Fiction, 2 Sublime Epiphany, 4 Torrential Gearhulk, 2 Snapcaster Mage, 3 Sapphire
Medallion, 20 Island, 4 Mystic Sanctuary.

## 1. The deck's plan, and why it discards

* **Draw-go.** USER Q15: *"Essentially the entire deck plays on the opponent's turn."* In a duel it passes with mana
  and cards up, so it reaches the cleanup over 7 cards far more often than a proactive deck. **The cleanup discard is
  a real, frequent decision here in the duel.**
* **The win:** Torrential Gearhulk (5/6), copied by Sublime Epiphany, plus Snapcaster beats.
* **The graveyard is a resource.** A discarded instant is not fully lost: Gearhulk recasts an instant from the
  graveyard for free, Snapcaster gives an instant or sorcery flashback, and an untapped Mystic Sanctuary puts one back
  on top. Every nonland, noncreature card in the list except Sapphire Medallion is an instant.
* **No discard outlet in the list.** Miscalculation's cycling discards itself (no choice). Force of Will's pitch is an
  EXILE of a blue card, searched by the duel driver, and not a discard.
* **Goldfish:** every counter is dead (Memory Lapse and Miscalculation's cast are `goldfish_inert`; Counterspell,
  Dismiss, Spell Snare and Force of Will have only the dominated self-target rider). Plan Q2 proposes making this deck
  **duel-only**. If the USER agrees, section 4 (goldfish) is moot.

## 2. Engine discard sites this applies to

| Site | Hook | What the buckets do there |
|---|---|---|
| Cleanup (hand over 7), executor and rollout | `CleanupDiscardCandidates` / `CleanupDiscardShedOrder` | Decide the shed. |
| Owner-picks forced discard by an opponent ("each other player discards a card", `each_other_player_discards`) | the discarding side's own cleanup ranking | Same order. No small-set opponent casts one today; it matters once duel hidden information (W3) is wired. |
| Random discard (Hymn, Mind Twist), caster-picks (Thoughtseize, Inquisition) | none | Not our choice. |
| Force of Will pitch (exile) | duel `SearchPitch` route | **Not reached.** The pitch card is searched over every blue card. |
| `PutBackRanking` (default = the deck's shed order) | | No put-back card in the list, so this does not apply. |

Provider: none names this deck today. Nothing in the list trips an archetype signature (cast-order draft), so it would
play on `GenericProvider`'s max-MV shed. That rule sheds Gearhulk and Sublime first, which is the reverse of what the
deck wants. The rule would live in the new `CounterspellsProvider` that the cast-order draft proposes.
`CounterspellsDuel : DuelBase<CounterspellsProvider>` would inherit it. It would sit behind a
`MTG_COUNTERSPELLS_BUCKET_DISCARD` flag, **default OFF until the USER approves** (the EE precedent).

## 3. Buckets, DUEL (the deck's real mode)

Every quota counts the **battlefield as well as the hand**. Lands already in play fill the mana quota, so a late hand
keeps only spells. Buckets are listed in **keep priority, highest first**. Only the overflow of each quota is shed.

| # | Bucket | Members | Quota (hand + battlefield) |
|---:|---|---|---|
| K1 | MANA-1 | lands | up to 4 lands |
| K2 | COUNTER CORE | counters, best first by the order below | 3 in hand |
| K3 | CLOCK | Torrential Gearhulk | 1 in hand, when no Gearhulk is ours |
| K4 | MANA-2 | lands | up to 6 lands while a 6-drop (Gearhulk, Sublime) is kept, else 5 |
| K5 | DRAW | Fact or Fiction, then Archmage's Charm (if not already kept in K2) | 1 |
| K6 | COUNTER OVERFLOW | counters beyond K2, same order | no cap |
| K7 | SECOND THREAT | Sublime Epiphany, a 2nd Gearhulk, Snapcaster Mage | no cap, in that order |
| K8 | MEDALLION | Sapphire Medallion | 1, and only while we control 3 or fewer lands and no Medallion |
| K9 | SURPLUS | lands beyond K4, Medallions beyond K8, a 2nd draw spell | shed first |

**Counter order** (used in K2 and K6; best first, one card per position):
1. Counterspell: {U}{U}, hard, no condition.
2. Cryptic Command: counter plus a second mode (draw, bounce, tap). The most flexible card in the deck.
3. Force of Will: the only answer while we are tapped out. It costs a card plus a pitch.
4. Memory Lapse: answers anything for 2, but the spell comes back on top (tempo, not a card).
5. Dismiss: a hard counter plus a card, at 4 mana.
6. Archmage's Charm: {U}{U}{U}. Counter or draw two, both live.
7. Miscalculation: a tax counter that weakens as the opponent's mana grows. Cycling keeps it from being dead.
8. Spell Snare: only hits mana value 2.

**Shed order, most expendable first** (the reverse of the keep priority; within a bucket the overflow goes first, and
inside a bucket the stated order decides): K9 (surplus lands first, then spare Medallions, then a 2nd draw spell) -> K8
-> K7 (Snapcaster, then a 2nd Gearhulk, then Sublime) -> K6 (worst counter first: Spell Snare, Miscalculation, Charm,
Dismiss, Memory Lapse, Force of Will, Cryptic, Counterspell) -> K5 -> K4 -> K3 -> K2 -> K1.

Within the land buckets, **Island vs Mystic Sanctuary**: keep the Sanctuary over an Island while we control 3 or more
other Islands and an instant is in our graveyard (it enters untapped and rebuys that instant). Otherwise keep the Island
over the Sanctuary, since the Sanctuary enters tapped.

## 4. Buckets, GOLDFISH (only if the deck stays goldfish-enabled)

Shed order, most expendable first, one bucket per position:
1. **DEAD:** Memory Lapse, Spell Snare, Counterspell, Force of Will, Dismiss (this order; every one is a dead draw).
2. **CYCLER:** Miscalculation (cycling {2} still digs).
3. **SURPLUS LANDS:** beyond 6 total (beyond 5 if no 6-drop is held).
4. **SURPLUS MEDALLION:** any Medallion once we control 4 lands, or a 2nd Medallion.
5. **SNAPCASTER MAGE:** a 2/1. Its flashback target in goldfish is a draw spell.
6. **ARCHMAGE'S CHARM:** draw two for {U}{U}{U}.
7. **FACT OR FICTION.**
8. **CRYPTIC COMMAND:** draw plus bounce or tap, for 4.
9. **SUBLIME EPIPHANY:** a Gearhulk copy plus a draw.
10. **LANDS within 6.**
11. **TORRENTIAL GEARHULK:** the clock. Kept last.

## 5. Deck-specific exceptions

* **Force of Will needs a pitch.** While a Force of Will is kept, keep at least one other blue card in hand. Islands,
  Mystic Sanctuary and Medallion are colourless and do not count.
* **Graveyard rebuy tie-break (proposed, see Q3).** When a Gearhulk is held or on the battlefield, a discarded instant
  is a free recast later. This could shade the shed toward the instant the Gearhulk would most like to recast
  (Cryptic, FoF). It is not in the draft order by default.
* **Never shed the last land when we control fewer than 4.** This is already implied by K1 and stated for safety.

## 6. Open USER questions (each with the default the draft takes)

1. **Duel counter order** (K2/K6): Counterspell > Cryptic > Force of Will > Memory Lapse > Dismiss > Charm >
   Miscalculation > Spell Snare. **Default: as listed.**
2. **Counter core size**: 3 counters kept ahead of the first Gearhulk and the 5th/6th land. **Default: 3.** The
   alternative is 2, which keeps the clock and the land drops ahead sooner.
3. **Graveyard rebuy tie-break** (section 5): shed a Gearhulk-recastable instant before an equal card that cannot be
   recast. **Default: off.** It needs measurement before it earns a place.
4. **Goldfish table**: only needed if plan Q2 (duel-only) is answered "no". **Default: keep the goldfish table, used
   only if the deck stays goldfish-enabled.**
5. **One index or a searched bucket?** The provider can return ONE index (the stated order decides; the house
   precedent, which skips the executor's trial fan) or the whole lowest bucket (the executor's searched cleanup trials
   each). **Default: one index.**
