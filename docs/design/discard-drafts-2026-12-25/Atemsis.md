# Atemsis: discard buckets (AGENT DRAFT for USER review, 2026-12-25)

**Status: proposal only. Nothing is built or adopted.** Discard buckets are USER-owned. This draft supersedes the
narrower plan question Q5 (`docs/design/control-decks-integration-plan.md`), whose default was *"no special bucket; the
searched discard fan decides"*. Q5's two halves (Commit // Memory as a preferred discard; mana-value diversity) are
folded in below as concrete proposals and re-asked in section 6. Card facts are from `cards.json` on `wip/ctl-premerge`.
Teferi and Dig Through Time are not in it yet, so their facts come from `logs/control-decks/Atemsis/*.json`.

List (60): 2 Atemsis, All-Seeing; 4 Cryptic Command, 4 Counterspell, 1 Dismiss, 4 Memory Lapse, 1 Archmage's Charm, 1
Jwari Disruption; 4 Ponder, 1 Slip Through Space, 3 Lórien Revealed, 4 Flow of Knowledge, 1 Silundi Vision, 1 Treasure
Cruise, 1 Dig Through Time, 3 Commit // Memory; 2 Narset, Parter of Veils, 1 Teferi, Mage of Zhalfir; 1 Sapphire
Medallion, 1 Sol Ring; 16 Island, 2 Myriad Landscape, 2 Mystic Sanctuary.

## 1. The deck's plan, and why it discards

* **The win is the hand.** Atemsis: *"Whenever Atemsis deals damage to an opponent, you may reveal your hand. If cards
  with at least six different mana values are revealed this way, that player loses the game."* Counted on each combat
  damage event (`damage_to_opp_hand_distinct_mv_lose 6`).
* **The mana-value classes in this list:**

  | MV | Cards |
  |---:|---|
  | 0 | lands (Island, Mystic Sanctuary, Myriad Landscape) |
  | 1 | Ponder, Slip Through Space, Sol Ring |
  | 2 | Counterspell, Memory Lapse, Jwari Disruption (front face in hand), Sapphire Medallion |
  | 3 | Narset, Archmage's Charm, Silundi Vision (front face in hand) |
  | 4 | Cryptic Command, Dismiss |
  | 5 | Flow of Knowledge, Lórien Revealed, Teferi |
  | 6 | Atemsis (a spare copy: Atemsis is legendary) |
  | 8 | Treasure Cruise, Dig Through Time |
  | 10 | Commit // Memory (off the stack its MV is 10, `split_combined_mana_value`, read by Atemsis) |

  Nine classes exist, and six are needed. **A duplicate inside a class adds nothing to the reveal.**
* **The discards here are mostly the deck's OWN choices,** not hand size: the Atemsis loot (draw two, discard one),
  Flow of Knowledge (draw one per Island, discard two), and the cleanup.
* **The graveyard is a resource:**
  * Treasure Cruise and Dig Through Time delve it.
  * An untapped Mystic Sanctuary puts an instant or sorcery back on top.
  * **Commit // Memory in the graveyard is a refill engine.** Memory ({4}{U}{U}, aftermath, cast from the graveyard):
    *"Each player shuffles their hand and graveyard into their library, then draws seven cards."*
* **Narset + Memory.** Narset: *"Each opponent can't draw more than one card each turn."* Under Narset, Memory leaves
  the opponent with ONE card while we draw seven. Without Narset, Memory refills the opponent to seven as well.
* **Goldfish:** Memory Lapse and Jwari Disruption's front face are `goldfish_inert`. Counterspell and Dismiss have only
  the self-target rider. They are dead as spells **but still fill a mana-value class** (2 and 4). A card we would
  never cast is the safest class holder, because a cast removes the class from the hand.

## 2. Engine discard sites this applies to

| Site | Hook | What the buckets do there |
|---|---|---|
| Atemsis loot (`tap_post_draw_discard 1`) | searched put-back/discard fan, ORDERED by `PutBackRanking` (default = the deck's shed order) | Order the fan. Index 0 is the beyond-horizon default. Every candidate is still searched. |
| Flow of Knowledge (`post_draw_discard 2`) | same fan (`PutBackCandidates`, provider-ordered, not width-capped) | same |
| Cleanup (hand over 7) | `CleanupDiscardCandidates` / `CleanupDiscardShedOrder` | Decide the shed. |
| Owner-picks forced discard by an opponent | the discarding side's cleanup ranking | Same order (W3 duel wiring). |
| Lórien Revealed islandcycling | cost discards itself | No choice. |
| Memory | shuffles the whole hand away | No choice. |

Provider: none names this deck. Nothing trips an archetype signature (cast-order draft), so it would play on the
generic max-MV shed. That rule throws away Commit // Memory (MV 10 in hand) and Treasure Cruise / Dig (8) first, which
are exactly the unique high classes. The rule would live in the proposed `AtemsisProvider`, with `AtemsisDuel`
inheriting it, behind `MTG_ATEMSIS_BUCKET_DISCARD`, **default OFF until the USER approves**.

## 3. Two regimes

**REVEAL regime:** an Atemsis is ours on the battlefield. The hand IS the win condition.
**DIG regime:** everything else. The deck is a draw-go control deck digging for Atemsis.

### 3a. Class representative order (used by both regimes)

For each class present in hand, ONE card is the class's representative. Pick it by this order (best first, one card per
position):

| MV | Goldfish | Duel |
|---:|---|---|
| 0 | Island, Mystic Sanctuary, Myriad Landscape | same |
| 1 | Ponder, Sol Ring, Slip Through Space | Ponder, Sol Ring, Slip Through Space |
| 2 | Memory Lapse, Counterspell, Jwari Disruption, Sapphire Medallion | Counterspell, Memory Lapse, Jwari Disruption, Sapphire Medallion |
| 3 | Narset, Silundi Vision, Archmage's Charm | Archmage's Charm, Narset, Silundi Vision |
| 4 | Dismiss, Cryptic Command | Cryptic Command, Dismiss |
| 5 | Lórien Revealed, Flow of Knowledge, Teferi | Teferi, Flow of Knowledge, Lórien Revealed |
| 6 | Atemsis | Atemsis |
| 8 | Dig Through Time, Treasure Cruise | Dig Through Time, Treasure Cruise |
| 10 | Commit // Memory | Commit // Memory |

Goldfish puts the never-cast cards first in a class, because the representative must survive to combat damage. The
duel puts the live interaction first, because there the representative is also our protection.

### 3b. REVEAL regime: keep order (highest first)

| # | Bucket | Quota |
|---:|---|---|
| K1 | CLASS SET: every class representative (3a), including one land as the MV-0 representative | one per class, all classes held |
| K2 | MANA: lands beyond the MV-0 representative | only while we control fewer than 5 mana sources (the loot's {2}{U} plus a counter) |
| K3 | PROTECTION (duel only): extra counters, by the Counterspells counter order: Counterspell, Cryptic Command, Memory Lapse, Dismiss, Archmage's Charm, Jwari Disruption | 2 |
| K4 | EVASION (duel only): an extra Slip Through Space (unblockable for the hit; it draws a replacement) | 1 |
| K5 | EXTRAS: every other duplicate of a held class | none |

**Shed order:** K5 first, by the DIG-regime shed order below. Then K4, K3 and K2, then the class representatives. A
representative is shed only when every card in hand is the only card of its class (for example 8 cards in 8 of the
nine classes at the cleanup, or a large Flow draw). Then shed the representative that the DIG-regime shed order ranks
lowest, but never one that would take the hand below six classes. The loot and Flow find a duplicate first whenever one
exists.

### 3c. DIG regime: keep order (highest first)

| # | Bucket | Members | Quota (hand + battlefield) |
|---:|---|---|---|
| K1 | ATEMSIS | Atemsis | 1 |
| K2 | MANA-1 | lands (Island > Mystic Sanctuary > Myriad Landscape), then the MDFC land faces if short (Jwari Ruins, Silundi Isle) | 4 |
| K3 | COUNTER CORE (duel only) | by the K3 order above | 2 |
| K4 | MANA-2 | lands | 6 while an Atemsis is kept, else 5 |
| K5 | RAW DRAW (can find a creature) | Flow of Knowledge, Dig Through Time, Lórien Revealed, Treasure Cruise, Ponder, Cryptic Command (if not in K3), Archmage's Charm (if not in K3) | 3, in this order |
| K6 | DUEL LOCK PIECES | duel: Teferi, then Narset. Goldfish: Narset, then Teferi | 1 each |
| K7 | NONCREATURE DIG | Silundi Vision (instant/sorcery only) and Narset's -2 cannot find Atemsis | 1 |
| K8 | COMMIT // MEMORY | see the exception below | 1 |
| K9 | EARLY MANA | Sol Ring, then Sapphire Medallion | only while we control 3 or fewer lands |
| K10 | OVERFLOW | everything beyond the quotas, then the goldfish-DEAD cards | shed first |

**Shed order, most expendable first** (reverse of the above; overflow first):
1. Goldfish only, DEAD: Memory Lapse, Counterspell, Dismiss, Jwari Disruption (Jwari last, for its land face). This
   order applies to whichever of them is NOT its class's representative.
2. OVERFLOW (counters beyond K3 in the duel; spare copies beyond each quota), worst first by each bucket's order.
3. Lands beyond K4.
4. K9, K8, K7, K6, K5 (the last raw draw kept goes last), K4, K3, K2, K1.

**MANA-VALUE TIE-BREAK (stated rule, both regimes, every site):** between two cards that the order above ranks equal,
or inside an overflow bucket, shed the one whose mana-value class is already represented in the kept hand. This is free
in the DIG regime and is what lets the hand become a REVEAL hand the turn Atemsis lands.

## 4. Deck-specific exceptions

* **Commit // Memory as the first non-dead discard (the plan's Q5, first half).** Promote one Commit // Memory to the
  front of the shed order (after DEAD) when all of these hold:
  * no Commit // Memory is in our graveyard;
  * we control 5 or more lands, so Memory ({4}{U}{U}) is castable next turn;
  * **goldfish:** always; **duel:** only while we control Narset, since otherwise Memory refills the opponent too;
  * **REVEAL regime:** only a SPARE copy. One Commit // Memory stays in hand as the MV-10 representative.
  This is aimed at the Flow of Knowledge and loot discards, where the card goes straight to the graveyard.
* **Never shed the last land below 4 lands controlled** (K2). Jwari Disruption and Silundi Vision are lands only when
  the land face is played. In hand they count as MV 2 / MV 3 spells, so they are not land substitutes for the MV-0
  class.
* **Spare Atemsis with one on the battlefield** is not dead: it is the MV-6 representative.
* **Delve and Mystic Sanctuary** make every discard partly recoverable. No rule is proposed for that.

## 5. Notes for the builder

* The loot and Flow sites are already searched fans. This order only ORDERS them (index 0 = the beyond-horizon pick),
  so it cannot make a line unfindable.
* The REVEAL test needs the same class reader Atemsis's trigger uses (`ZoneManaValue` with the split-card helper), so
  Commit // Memory counts as 10. Do not use the printed MV of the Commit half (4).

## 6. Open USER questions (each with the default the draft takes)

1. **Mana-value classes as the backbone (plan Q5, second half).** The plan's default was "no special bucket". This
   draft proposes the class set as the top bucket in the REVEAL regime and a tie-break in the DIG regime. **Default:
   the class buckets as drafted.**
2. **Commit // Memory promotion** (section 4), including the duel condition "only under Narset". **Default: as drafted.**
3. **Goldfish class representatives prefer never-cast cards** (Memory Lapse over Counterspell, Dismiss over Cryptic,
   Lórien over Flow). The alternative is to keep the strongest card and accept that casting it breaks the class.
   **Default: never-cast first in goldfish, live interaction first in the duel.**
4. **Duel REVEAL regime protection**: 2 extra counters plus a Slip Through Space beyond the class set. **Default: 2 + 1.**
5. **Duel DIG regime**: Teferi above Narset (he makes the opponent sorcery-speed and lets Atemsis flash in at the end
   step). **Default: Teferi first in the duel, Narset first in goldfish.**
6. **One index or a searched bucket at the cleanup?** The loot and Flow sites stay searched either way. **Default: one
   index at the cleanup.**
