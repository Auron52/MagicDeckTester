# Madness: discard buckets (AGENT DRAFT for USER review, 2026-12-25)

**Status: proposal only. Nothing is built or adopted.** Discard buckets are USER-owned. Card facts are from `cards.json`
on `wip/ctl-premerge` and `docs/design/control-decks-p18.md` (on that branch). The plan comes from
`wip/castorder-b:docs/design/cast-order-drafts-2026-12-24/Madness.md`.

List (60): 4 Jaya Ballard, Task Mage, 3 Plargg, Dean of Chaos, 4 Squee, Goblin Nabob, 3 Imperial Recruiter, 3 Chandra
Ablaze; 4 Fiery Temper, 2 Violent Eruption, 4 Lightning Bolt, 2 Magma Jet; 2 Monument to Endurance, 1 Rings of
Brighthearth, 1 Lightning Greaves, 4 Mind Stone; 19 Mountain, 4 Rakdos Carnarium.

## 1. The deck's plan, and why it discards

**This is the deck where discarding is the plan.** The outlets:
* **Jaya Ballard** ({T} + discard, three modes): {R} destroy a blue permanent; {1}{R} 3 damage; {5}{R}{R} 6 to each
  creature and player.
* **Plargg** ({T}, discard: draw a card).
* **Chandra Ablaze** +1: discard a card; if it was red, 4 damage. Chandra's -2: each player discards their hand, then
  draws three.

**Free discards** cost nothing or gain value when discarded:
* **Fiery Temper**: madness {R} against a {1}{R}{R} cost, so 3 damage for {R}.
* **Violent Eruption**: madness {1}{R}{R} against {1}{R}{R}{R}, so 4 damage for one mana less.
* **Squee, Goblin Nabob**: returns from the graveyard to hand at our next upkeep. It is red (Chandra's +1 deals 4) and
  legendary, so spare Squees are pure fodder.

**The USER's rule from the Vampires deck applies directly** (2026-10-21, `MTG_VAMP_FREE_DISCARD`): *"when discarding
the cards with madness that we can afford to cast for that cost are the ideal. If the cost is the same or less than the
casting cost there is no reason not to discard them"* and *"Bloodghast is another very good choice for discards, since
it comes back from the graveyard whenever a land drops."* Squee is this list's Bloodghast.

**Monument to Endurance** turns every discard into a mode: draw, a Treasure, or the opponent loses 3. Each mode can be
chosen once a turn per Monument.

**Legends:** Jaya, Plargg, Squee and Chandra are all legendary. A spare copy behind one on the battlefield is surplus
(red fodder for Chandra, a backup if the first is removed).

## 2. Engine discard sites this applies to

| Site | Hook | What the buckets do there |
|---|---|---|
| Jaya Ballard's three abilities | the activation's DISCARD axis: one searched variant per distinct hand name, ORDERED by `ActivationDiscardCandidates` (default: the cleanup ranking mapped onto names) | Order the fan; the madness cast / decline, the target, Monument mode and Rings copy are searched on the same Action. A provider may RESTRICT only with a measurement (the Vampires precedent). |
| Plargg's rummage | same | same |
| Chandra Ablaze +1 | the loyalty Action's discard pin (same classes) | same; a non-red discard carries one variant (no damage) |
| Chandra Ablaze -2 | the whole hand goes | No choice of card. The first madness trigger is searched; a second takes `MadnessCastDefault` (P18 deferral 8). |
| Cleanup (hand over 7) | `CleanupDiscardCandidates` / `CleanupDiscardShedOrder`; the madness answer at the cleanup is `MadnessCastDefault`, its target `MadnessBurnTargetDefault`, the Monument mode `MonumentModeDefault` | Decide the shed. |
| Owner-picks forced discard by an opponent | the discarding side's cleanup ranking | Same order (W3 duel wiring). |

Provider: none names the deck (the cast-order draft proposes `MadnessProvider`, with `MadnessDuel` inheriting). The
generic max-MV shed would discard Chandra and Violent Eruption first and Squee late, which is close to backwards. The
rule would sit behind `MTG_MADNESS_BUCKET_DISCARD`, **default OFF until the USER approves**.

## 3. The ranking (one order serves every site)

"Payable" below means: the madness cost can be paid from the mana still untapped AFTER the outlet's own cost (Jaya {R}
or {1}{R}; Plargg and Chandra nothing; at the cleanup, whatever is untapped), plus the land drop still to come.

**Discard order, best discard first** (one bucket per position; inside a bucket the stated order decides):
1. **FREE-A: Fiery Temper with {R} payable.**
2. **FREE-B: a Squee.** Spare copies first, the last copy too (it returns at upkeep). The one exception: a Squee we
   need to cast this turn as a blocker in the duel. That is not a discard question, because the search casts it before
   any outlet.
3. **FREE-C: Violent Eruption with {1}{R}{R} payable.**
4. **SPARE LEGENDS** behind the same legend on our battlefield: a spare Jaya, then a spare Plargg, then a spare Chandra
   (all red, so Chandra's +1 still deals 4). Duel: keep ONE backup Jaya (Q3).
5. **SURPLUS MANA:** lands beyond the MANA quota (Mountain before Rakdos Carnarium while we control 2+ lands, Carnarium
   before Mountain below that), then Mind Stone once we control 5+ mana sources.
6. **SURPLUS EQUIPMENT / ARTIFACTS:** a Lightning Greaves when we control no creature worth hasting.
7. **MAGMA JET.**
8. **UNPAYABLE MADNESS:** Violent Eruption, then Fiery Temper, whose madness cost cannot be paid now. Discarded, they
   go to the graveyard (still a red discard for Chandra, and Chandra's -7 recasts them in goldfish). Held, they are a
   later free discard or a hard cast. Holding is usually better, so they are discarded only after Magma Jet.
9. **LIGHTNING BOLT.**
10. **IMPERIAL RECRUITER** (it finds Jaya, Squee, Plargg or another Recruiter).
11. **MANA within the quota:** 4 sources (lands + Mind Stones) while no Chandra is held, 6 while one is.
12. **ENGINES:** Rings of Brighthearth, then Monument to Endurance, then Plargg (first copy), then Chandra Ablaze
    (first copy), then Jaya Ballard (first copy). Jaya is kept last: the outlet and the clock.

**Chandra's +1 wants a RED card.** For that site only, a non-red card (a land, Mind Stone, Monument, Rings, Greaves)
is discarded only after every red card in positions 4-9, since it deals no damage (discarding a Bolt to the +1 is 4
damage for the card, more than casting it). Squee, a spare legend and the burn are red.

## 4. Goldfish vs duel

* The order is the same in both. The differences come from the conditions:
  * Jaya's blue-destroy mode and burn at creatures exist only in the duel, so Bolt and Jet are worth more there as
    removal. Positions 7 and 9 stay where they are, but Q4 asks whether the duel should hold 2 burn spells above the
    spare legends.
  * Madness instants at instant speed on the opponent's turn are deferred (W3). Until then every madness cast happens
    on our own turn.
* **Duel backup legend** (position 4): one spare Jaya is kept against removal.

## 5. Deck-specific exceptions

* **Never discard the last Jaya with no Jaya ours**, unless it is the only card that can pay the cost (a forced
  cleanup with only Jayas and lands). It is the outlet that makes every other card in the deck work.
* **The madness cast at the cleanup** is `MadnessCastDefault`: cast if payable. That default is not a bucket question,
  but the bucket order assumes it.
* **Monument's cleanup mode** (`MonumentModeDefault`: drain if lethal, else draw, else Treasure, else drain) is an open
  P18 USER question, separate from this draft.

## 6. Open USER questions (each with the default the draft takes)

1. **The Vampires free-discard rule carried over** (positions 1-3: payable Temper, Squee, payable Eruption first).
   **Default: yes, as an ORDER.**
2. **Restrict the outlet fan to the free discards** when one is in hand (the Vampires `MTG_VAMP_FREE_DISCARD` shape: a
   provider restriction, every free name still searched)? It needs a measurement before adoption. **Default: order
   only, no restriction, until an A/B is in.**
3. **Duel: keep one backup Jaya** rather than treating every spare legend as fodder. **Default: one backup Jaya in the
   duel, none in goldfish.**
4. **Duel burn floor:** keep 2 burn spells (Bolt, then Temper hard-cast) above the spare legends and surplus mana in the
   duel, as removal. **Default: no floor** (the order as listed).
5. **Unpayable madness cards kept longer than Magma Jet** (Jet at position 7 is discarded first). **Default: as
   listed.**
6. **One index or a searched bucket at the cleanup?** The outlet sites stay searched either way. **Default: one index.**
