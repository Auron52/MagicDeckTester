# Braid of Fire: discard buckets (AGENT DRAFT for USER review, 2026-12-25)

**Status: proposal only. Nothing is built or adopted.** Discard buckets are USER-owned (USER 2026-08-21 bucket doctrine;
USER 2026-11-26: *"the bucketing approach is what we should be using. In other words dividing cards into buckets by
function"*). This refines the one-list draft in `logs/control-decks/Braid of Fire/README-A.md` Q4 into buckets. Card facts:
`cards.json` on `wip/ctl-premerge` and the research drafts in `logs/control-decks/Braid of Fire/`. The plan comes from the
cast-order draft (`docs/design/cast-order-drafts-2026-12-25/Braid of Fire.md`).

List (60, no creatures): 4 Braid of Fire, 3 Paradox Haze, 4 Starstorm, 3 Comet Storm, 2 Expansion // Explosion, 3 Impulse,
4 Sphinx's Revelation, 1 Drown in Dreams, 2 Cyclonic Rift, 1 Muddle the Mixture, 3 Enlightened Tutor, 4 Lightning Bolt,
1 Semblance Anvil, 25 lands (including 1 Reliquary Tower, 1 Karn's Bastion, 4 Raugrin Triome).

## 1. The deck's plan, and why it discards

* **Engine:** Braid of Fire adds {R} per age counter in every upkeep step. Paradox Haze adds a step, and copies stack. Karn's
  Bastion proliferates the counters. Semblance Anvil discounts the instants.
* **Kill:** X burn (Explosion, Comet Storm) and Lightning Bolt to the face.
* **When the cleanup happens:** the X draws (Explosion's "target player draws X", Sphinx's Revelation, Drown in Dreams)
  can fill the hand past 7 in one cast. In a duel the deck also passes with instants up. **Reliquary Tower** (one copy)
  removes the cleanup entirely once it is on the battlefield.
* **Lands are the X.** Every land beyond the curve still adds 1 to an X spell, so this deck keeps lands longer than a
  normal control deck.
* **A second Braid or Haze is NOT dead.** README-A ranked "extra Braids" near the bottom. By the card text, a second Braid
  is a second mana source that counts up from 1. Each Haze gives its own extra upkeep step ("that player gets an
  additional upkeep step"), so two Hazes mean three steps. This draft ranks both as a second-engine bucket (Q1).

## 2. Engine discard sites this applies to

| Site | Hook | What the buckets do there |
|---|---|---|
| Cleanup (hand over 7, no Reliquary Tower of ours), executor and rollout | `CleanupDiscardCandidates` / `CleanupDiscardShedOrder` | Decide the shed. |
| Owner-picks forced discard by an opponent | the discarding side's own cleanup ranking | Same order, once duel hidden information (W3) is wired. |
| Cycling (Starstorm, Raugrin Triome), Muddle's transmute | self-discard COSTS | Not reached: the card discards itself. |
| Impulse's bottom three | not a discard (folded to look order, README-A) | Not reached. |
| `PutBackRanking` | | No put-back card in the list. |

Provider: none names this deck. On `GenericProvider`'s max-MV shed, the deck would shed Expansion // Explosion (MV 6) and
Sphinx's Revelation first, which are its finisher and its best draw. The rule belongs in the `BraidOfFireProvider` the
cast-order draft proposes, behind `MTG_BRAID_BUCKET_DISCARD`, **default OFF until the USER approves**.

## 3. Buckets, GOLDFISH

Every quota counts the **battlefield as well as the hand**. Buckets are in **keep priority, highest first**. Only the
overflow of each quota is shed.

| # | Bucket | Members | Quota (hand + battlefield) |
|---:|---|---|---|
| K1 | MANA-1 | lands | up to 4 lands |
| K2 | ENGINE | Braid of Fire | 1, while we control no Braid |
| K3 | FINISHER CORE | Explosion, Comet Storm, Lightning Bolt (finisher order below) | 2 in hand |
| K4 | HAZE | Paradox Haze | 1, while we control no Haze |
| K5 | MANA-2 | lands | up to 7 lands (every land is +1 to X) |
| K6 | DIG | Sphinx's Revelation, Impulse, Enlightened Tutor (only while Braid, Haze or Anvil is missing), Drown in Dreams (this order) | 2 in hand |
| K7 | ANVIL | Semblance Anvil | 1, while we control no Anvil |
| K8 | SECOND ENGINE | Paradox Haze, then Braid of Fire (copies beyond K2 / K4) | no cap |
| K9 | FINISHER OVERFLOW | finishers beyond K3, same order | no cap |
| K10 | TUTOR / DIG OVERFLOW | Muddle the Mixture (transmute finds Braid, Impulse or Rift), then dig beyond K6 | no cap |
| K11 | CYCLER | Starstorm (cycling {3}; the sweeper is dead in goldfish) | no cap |
| K12 | DEAD / SURPLUS | Cyclonic Rift (dead: the passive opponent has no nonland permanents), lands beyond K5 | shed first |

**Finisher order** (K3 and K9; best first, one card per position):
1. Explosion: X damage plus draw X.
2. Comet Storm: X damage (the kick only matters in 2HG).
3. Lightning Bolt: a fixed 3. It is the most efficient early, and the weakest once the upkeep pools are large.

**Shed order, most expendable first:** K12 (Cyclonic Rift, then the surplus lands in the land order below) -> K11 -> K10
(Muddle, then Drown, Enlightened Tutor, Impulse, Revelation overflow) -> K9 (Lightning Bolt, Comet Storm, Explosion) -> K8
(Braid of Fire, then Paradox Haze) -> K7 -> K6 -> K5 -> K4 -> K3 -> K2 -> K1.

**Land order among surplus lands** (shed first, one per position):
1. a basic Plains;
2. a basic Island;
3. a shockland;
4. a checkland (Sulfur Falls, Glacial Fortress);
5. a fetchland;
6. Raugrin Triome (it cycles for {3}, often with Braid mana);
7. Karn's Bastion (proliferate; never shed while a Braid is ours);
8. Reliquary Tower (see exceptions).

## 4. Buckets, DUEL (changes from the goldfish table)

The engine and the finishers stay. The interaction rises:
* **K2a ANSWERS, inserted between K1 and K2:** 2 in hand, duel answer order (best first, one card per position):
  1. Lightning Bolt;
  2. Comet Storm;
  3. Starstorm (a one-sided instant sweeper);
  4. Muddle the Mixture (counter);
  5. Cyclonic Rift (overload at the opponent's end step);
  6. Expansion // Explosion (Expansion copies or counters their spell).
* **Sphinx's Revelation** moves up to K3 against Burn (the life gain). As a default for every matchup, it stays in K6.
* **Cyclonic Rift and Starstorm** leave K12 / K11 and join the answer order. Their surplus copies go in K9.
* The rest as in goldfish.
* **A card that qualifies for two buckets fills the highest one with room.** Explosion and Comet Storm are both answers and
  finishers: a copy fills K2a first, and the next copy fills K3.

**Duel shed order, most expendable first:** K12 (surplus lands, land order above) -> K10 -> K9 (surplus answers in reverse
answer order: Expansion // Explosion, Cyclonic Rift, Muddle, Starstorm, Comet Storm, Lightning Bolt) -> K8 -> K7 -> K6 -> K5
-> K4 -> K3 -> K2 -> K2a -> K1.

## 5. Deck-specific exceptions

* **Never shed a Reliquary Tower while we control none** (the Blue Lifegain precedent). Played, it removes every future
  cleanup. While a Tower is in hand, keep it inside K1 ahead of a basic.
* **Karn's Bastion** counts as an engine land while a Braid is ours. It is shed only after every other surplus land.
* **Enlightened Tutor** is near-dead once Braid, Haze and Anvil are all ours (its targets are artifacts and enchantments
  only). It then drops to K10.

## 6. Open USER questions (each with the default the draft takes)

1. **A second Braid or Haze is a live second engine (K8), not "extra Braids" near the bottom** as README-A had it. By the
   card text both stack. **Default: K8, above finisher and dig overflow.** Haze is ranked above Braid in K8, because a
   second Haze adds a whole step for every Braid.
2. **Finisher core of 2 and the finisher order** Explosion > Comet Storm > Bolt. **Default: as listed.**
3. **Land quota 7 in goldfish** (every land is +1 to X). **Default: 7.** The alternative is 6, the usual control quota.
4. **Duel answer order and core size of 2** (section 4). **Default: as listed.**
5. **Reliquary Tower protection** (section 5). **Default: on.**
6. **One index or a searched bucket?** The provider can return ONE index (the stated order decides; the house precedent)
   or the whole lowest bucket (the executor's searched cleanup trials each). **Default: one index.**
