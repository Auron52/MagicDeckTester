# Swamps: discard buckets (AGENT DRAFT for USER review, 2026-12-25)

**Status: proposal only. Nothing is built or adopted.** Discard buckets are USER-owned. Card facts are from `cards.json`
on `wip/ctl-premerge`. The plan comes from `wip/castorder-b:docs/design/cast-order-drafts-2026-12-24/Swamps.md`.

List (60): 4 Korlash, Heir to Blackblade, 1 Nightmare, 4 Lashwrithe, 2 Loxodon Warhammer, 1 Sorin the Mirthless, 1 Ob
Nixilis Reignited, 3 Phyrexian Arena; 4 Hymn to Tourach, 1 Mind Twist, 4 Inquisition of Kozilek, 1 Thoughtseize; 4
Consuming Corruption, 1 Go for the Throat, 2 Toxic Deluge, 1 Mutilate; 1 Worldfire; 1 Sol Ring; 21 Swamp, 3 Witch's
Cottage.

## 1. The deck's plan, and why it discards

* **Every Swamp is a pump.** Korlash and Nightmare are */* equal to our Swamps. Lashwrithe gives +1/+1 per Swamp.
  Consuming Corruption's X and Mutilate's -N/-N count Swamps. **A land is rarely the right discard here**: unlike most
  decks, the 7th and 8th land still grow every threat.
* **Korlash's grandeur**: *"Discard another card named Korlash, Heir to Blackblade: Search your library for up to two
  Swamp cards, put them onto the battlefield tapped."* With a Korlash ours, a spare Korlash in hand is two Swamps (and
  Korlash is legendary, so a second one on the battlefield would die to the legend rule anyway).
* **Witch's Cottage**, entering untapped (3+ other Swamps), puts a creature card from our graveyard on top. A discarded
  Korlash or Nightmare is therefore partly recoverable.
* **Discard spells** (Hymn, Mind Twist, Inquisition, Thoughtseize) strip the opponent. They are strong early and dead
  once the opponent's hand is empty.
* **Worldfire costs {6}{R}{R}{R} and the list has no red source.** It can never be cast (cast-order draft Q1).
* **Goldfish:** Toxic Deluge is `goldfish_inert`. Mutilate kills only our own creatures. Go for the Throat and Consuming
  Corruption meet only the passive opponent's tokens. The discard spells matter only for the free-turn fairness
  question (plan Q6).

## 2. Engine discard sites this applies to

| Site | Hook | What the buckets do there |
|---|---|---|
| Cleanup (hand over 7) | `CleanupDiscardCandidates` / `CleanupDiscardShedOrder` | Decide the shed. |
| Owner-picks forced discard by an opponent | the discarding side's cleanup ranking | Same order (W3 duel wiring). |
| Korlash grandeur | its own searched activation (the cost names the card) | **No choice of card.** The buckets only say that a spare Korlash is worth keeping for it. |

Provider: none names the deck. The generic max-MV shed would throw away Worldfire first (right, by accident), then
Nightmare and the walkers (wrong). The rule belongs in the proposed `SwampsProvider` (+ `SwampsDuel`), behind
`MTG_SWAMPS_BUCKET_DISCARD`, **default OFF until the USER approves**.

## 3. Buckets, DUEL

Quotas count the battlefield as well as the hand. Keep priority, highest first:

| # | Bucket | Members | Quota (hand + battlefield) |
|---:|---|---|---|
| K1 | MANA-1 | lands (Swamp vs Witch's Cottage rule below) | 4 |
| K2 | THREATS | Korlash, Lashwrithe, Sorin, Ob Nixilis, Nightmare (this order) | 2 |
| K3 | DISRUPTION | Thoughtseize, Hymn to Tourach, Inquisition of Kozilek, Mind Twist (this order), each only while the opponent's hand is non-empty (Hymn and Mind Twist best at 2+ cards) | 2 |
| K4 | GRANDEUR FUEL | a spare Korlash while a Korlash is ours | 1 |
| K5 | REMOVAL | Go for the Throat, Consuming Corruption, Toxic Deluge, Mutilate (this order); the sweepers rank ahead of the spot removal while the opponent controls 3+ creatures | 2 |
| K6 | CARD ENGINE | Phyrexian Arena | 1, while none is ours |
| K7 | LANDS | every further land | no cap |
| K8 | SECOND-LINE | Loxodon Warhammer, extra threats, extra removal, extra disruption | no cap |
| K9 | DEAD | Worldfire; disruption once the opponent's hand is empty; Sol Ring once 5+ lands are ours | shed first |

Note K7 sits **above** K8: a further Swamp outranks a Warhammer or a third removal spell, because it pumps every threat
we have. This is the main departure from the usual "lands to the curve, then spells" shape.

**Shed order, most expendable first:** K9 (Worldfire, then dead disruption: Mind Twist, Hymn, Inquisition,
Thoughtseize; then Sol Ring) -> K8 (Loxodon Warhammer, then extra removal by the K5 order worst first, extra
disruption, extra threats worst first: Nightmare, Ob Nixilis, Sorin, Lashwrithe, Korlash) -> K7 -> K6 -> K5 -> K4 -> K3
-> K2 -> K1.

## 4. Buckets, GOLDFISH

Shed order, most expendable first, one bucket per position:
1. **DEAD:** Worldfire, Toxic Deluge, Mutilate, Mind Twist, Hymn to Tourach, Inquisition of Kozilek, Thoughtseize (this
   order; Thoughtseize last only because it costs life and is the most likely to be cast for the free-turn rule).
2. **NEAR-DEAD:** Go for the Throat, Consuming Corruption.
3. **SOL RING** once 5+ lands are ours.
4. **LOXODON WARHAMMER** beyond the first.
5. **PHYREXIAN ARENA** beyond the first (each copy draws and costs 1 life a turn).
6. **LOXODON WARHAMMER** (the first).
7. **NIGHTMARE** (a 6-drop flier that only matters against blockers).
8. **OB NIXILIS REIGNITED.**
9. **SORIN THE MIRTHLESS.**
10. **LANDS** (every land: each pumps the threats).
11. **PHYREXIAN ARENA** (the first).
12. **LASHWRITHE.**
13. **KORLASH, HEIR TO BLACKBLADE**: the best threat, and its spares are grandeur fuel. Kept last.

## 5. Deck-specific exceptions

* **Worldfire is always the first discard**, in every mode, until the list gets a red source.
* **Never shed a spare Korlash while a Korlash is ours** unless the hand is all Korlashes and lands. It is two Swamps
  of ramp for no mana. (The search activates grandeur in the main phase when it pays. A spare still in hand at the
  cleanup is one the search chose to hold, and the next turn can still use it.)
* **Swamp vs Witch's Cottage:** keep the Cottage over a Swamp while we control 3+ other Swamps and a creature card is in
  our graveyard (it enters untapped and rebuys that creature). Otherwise keep the Swamp, since the Cottage enters tapped.
* **Disruption is dead once the opponent's hand is empty** (a public count), in both modes.

## 6. Open USER questions (each with the default the draft takes)

1. **Worldfire.** It is uncastable in a mono-black list. Is it a placeholder for another card, or meant to be in the
   list? **Default: treat it as a dead card and shed it first.** (If it stands for a castable card, this draft needs
   that card's slot.)
2. **Lands above second-line spells** (K7 over K8). **Default: yes.**
3. **Spare Korlash protected as grandeur fuel** (K4 and section 5). **Default: yes.**
4. **Duel disruption core of 2** ahead of removal and grandeur fuel. **Default: 2.**
5. **Goldfish discard spells are dead**, pending plan Q6's free-turn fairness ruling. **Default: dead.**
6. **One index or a searched bucket at the cleanup?** **Default: one index.**
