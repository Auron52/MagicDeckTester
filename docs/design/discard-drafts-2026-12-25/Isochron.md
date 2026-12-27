# Isochron: discard buckets (AGENT DRAFT for USER review, 2026-12-25)

**Status: proposal only. Nothing is built or adopted.** Discard buckets are USER-owned. Card facts are from `cards.json`
on `wip/ctl-premerge`. The plan comes from `wip/castorder-b:docs/design/cast-order-drafts-2026-12-24/Isochron.md`
(imprint order: Helix first in goldfish; Orim's Chant, then Helix, in the duel).

List (60): 4 Isochron Scepter, 3 Copy Artifact, 4 Enlightened Tutor, 4 Muddle the Mixture; 4 Lightning Helix, 3 Orim's
Chant, 4 Counterspell, 4 Memory Lapse, 1 Dawn Charm, 4 Unexpectedly Absent, 2 Boomerang. Lands (23): 4 Reflecting Pool,
4 Azorius Chancery, 4 Raugrin Triome, 2 Hallowed Fountain, 1 Steam Vents, 2 Flooded Strand, 1 Scalding Tarn, 3 Island,
1 Mountain, 1 Plains.

## 1. The deck's plan, and why it discards

* **Isochron Scepter** imprints an instant with mana value 2 or less, then copies it for {2} each turn.
  * **Duel:** Scepter + Orim's Chant, activated in the opponent's upkeep, means they cast no spells that turn (kicked:
    no attacks either). That is the lock. Counters protect it.
  * **Goldfish:** Scepter + Lightning Helix is 3 damage and 3 life for {2} a turn. That is the clock.
* **Engine pieces and stand-ins:**
  * Copy Artifact enters as a copy of an artifact. A copy of a Scepter is a new Scepter, whose imprint triggers again
    and needs ANOTHER instant from hand.
  * Enlightened Tutor puts an artifact or enchantment ON TOP of the library (Scepter or Copy Artifact).
  * Muddle the Mixture's transmute ({1}{U}{U}, sorcery speed, discard it) finds a mana-value-2 card: Scepter, Helix,
    Copy Artifact, Counterspell, Memory Lapse, Boomerang, Dawn Charm, Unexpectedly Absent. **So Muddle is a live tutor
    even in goldfish.**
* **No discard outlet in the list.** Muddle's transmute and Raugrin Triome's cycling discard themselves. The decision
  is the cleanup.
* **Goldfish:** Memory Lapse and Dawn Charm are `goldfish_inert`. Counterspell has only the self-target rider. Orim's
  Chant locks a passive opponent that casts nothing anyway. Boomerang and Unexpectedly Absent meet only tokens.

## 2. Engine discard sites this applies to

| Site | Hook | What the buckets do there |
|---|---|---|
| Cleanup (hand over 7) | `CleanupDiscardCandidates` / `CleanupDiscardShedOrder` | Decide the shed. |
| Owner-picks forced discard by an opponent | the discarding side's cleanup ranking | Same order (W3 duel wiring). |
| Scepter imprint | searched ETB variant (exile) | **Not this rule.** |

Provider: none names the deck. The generic max-MV shed would throw away the Scepter and Helix as readily as a dead
Memory Lapse (all MV 2). The rule belongs in the proposed `IsochronProvider` (+ `IsochronDuel`), behind
`MTG_ISOCHRON_BUCKET_DISCARD`, **default OFF until the USER approves**.

## 3. Buckets, DUEL

Quotas count the battlefield as well as the hand. Keep priority, highest first:

| # | Bucket | Members | Quota (hand + battlefield) |
|---:|---|---|---|
| K1 | MANA-1 | lands (colour rule below) | 4 |
| K2 | LOCK | one Isochron Scepter (or a stand-in: Muddle the Mixture, then Enlightened Tutor) + one Orim's Chant | the pair, while no Scepter imprinted with Chant is ours |
| K3 | PROTECTION | Counterspell, Memory Lapse, Muddle the Mixture (counter mode: instants and sorceries only) | 2, in this order |
| K4 | WIN / REMOVAL | Lightning Helix | 2 |
| K5 | ANSWERS | Unexpectedly Absent, Boomerang, Dawn Charm (this order) | 1 |
| K6 | SECOND ENGINE | Copy Artifact while a Scepter is ours (plus an instant to imprint), then a 2nd Scepter, then Enlightened Tutor | 1 |
| K7 | MANA-2 | lands | 5 |
| K8 | OVERFLOW | extra Chant once a Chant-Scepter is ours, extra counters, extra answers, extra tutors, lands beyond K7 | shed first |

**Shed order, most expendable first:** K8 (lands beyond K7; then extra Orim's Chant; extra tutors: Enlightened Tutor,
then Muddle; extra answers by the K5 order, worst first; extra counters by the K3 order, worst first) -> K7 -> K6 -> K5
-> K4 -> K3 -> K2 -> K1.

## 4. Buckets, GOLDFISH

Shed order, most expendable first, one bucket per position:
1. **DEAD:** Memory Lapse, Dawn Charm, Counterspell, Orim's Chant (this order).
2. **NEAR-DEAD:** Boomerang, Unexpectedly Absent.
3. **SURPLUS LANDS** beyond 5 total.
4. **SURPLUS TUTORS:** Enlightened Tutor, then Muddle the Mixture, once a Scepter imprinted with Helix is ours.
5. **SURPLUS SCEPTERS / COPY ARTIFACT** beyond the Helixes kept to imprint them (each needs its own Helix).
6. **ENLIGHTENED TUTOR** (a stand-in: it puts the piece on top, a turn slower than Muddle).
7. **MUDDLE THE MIXTURE** (a stand-in: transmute finds Scepter or Helix to hand).
8. **COPY ARTIFACT** (a second Scepter once one is ours).
9. **LANDS** within 5.
10. **ISOCHRON SCEPTER** (one).
11. **LIGHTNING HELIX**: the imprint, the burn and the win. Kept last.

## 5. Deck-specific exceptions

* **A Scepter (or Copy Artifact) needs an imprint.** Each Scepter kept in hand, and each Copy Artifact kept for a
  Scepter, keeps one instant with mana value 2 or less to imprint (duel: Orim's Chant, then Helix; goldfish: Helix),
  unless one is already reserved for it.
* **Colours:** keep a {W} source for Chant and Helix, an {R} source for Helix, and {U}{U} for the counters, counting the
  battlefield. **Reflecting Pool makes only what our other lands make**, so it never satisfies a colour by itself and
  is the first land shed when it would be our only land.
* **Lands to 5, not 6.** Nothing in the list costs more than 3 except a kicked Chant plus an activation in the same
  turn, and Azorius Chancery makes two.

## 6. Open USER questions (each with the default the draft takes)

1. **Duel lock pair (Scepter + Chant) above everything but 4 lands.** **Default: yes.**
2. **Muddle as a Scepter stand-in ahead of Enlightened Tutor** (to hand vs to top). **Default: Muddle first.**
3. **Copy Artifact as the second engine** (a copied Scepter imprints a second instant). **Default: yes.**
4. **Land quota of 5.** **Default: 5.**
5. **One index or a searched bucket at the cleanup?** **Default: one index.**
