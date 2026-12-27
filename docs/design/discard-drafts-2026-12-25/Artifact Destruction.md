# Artifact Destruction: drafted discard buckets (2026-12-25, awaiting the USER's review)

## Status

**Agent draft. Discard buckets are USER-owned. Nothing here is adopted or built.** No deck provider exists, so today
the deck sheds by the generic rule (highest mana value first, never a land). Under that rule Karn is the first card
discarded from any hand that holds him. Card text comes from `logs/control-decks/scryfall-oracle.json` and the
research drafts in `logs/control-decks/Artifact Destruction/`, because Birds of Paradise is the only card of this
list in `cards.json` yet. The positions of the unimplemented cards are provisional until their packages land (P1,
P13, P15, P16).

## The deck, from the card text

Main 60: 21 lands (Boseiju, Who Endures and Ketria Triome among them, plus 3 Izzet Boilerworks), 4 Birds of
Paradise and 4 Liquimetal Torque (a {C} rock whose other {T} makes a nonland permanent an artifact). Type-changers:
4 Liquimetal Coating, plus the 4 Torque. Artifact removal: 4 Ancient Grudge (flashback {G}), 2 Shattering Pulse
(buyback {3}), 4 Shattering Spree (replicate {R}), 2 Smash (draws a card), 2 Embereth Shieldbreaker (a 2/1, with
Battle Display {R}: destroy target artifact), 3 Gorilla Shaman ({X}{X}{1}: destroy a noncreature artifact with mana
value X, no {T}). Also 4 Muddle the Mixture (counter an instant or sorcery; transmute {1}{U}{U} finds a card with
mana value 2), 2 Copy Artifact, 2 Trygon Predator and 2 Karn, the Great Creator. The side zone (10) is Karn's -2
wish pool: Mycosynth Lattice x2, Sword of Sinew and Steel, Pithing Needle, Ratchet Bomb, Isochron Scepter, Tormod's
Crypt, Sculpting Steel x2, Sylvok Replica.

**Goldfish.** The opponent controls no artifact, and the S13 own-target prune withholds casts at our own permanents,
so every removal spell is a dead card. The clock is small: Trygon (a 2/3 flier), Shieldbreaker (a 2/1), Gorilla
Shaman (a 1/1), and Karn's +1 turning a Coating or Torque into a 2/2 (a wished Lattice into a 6/6). Muddle's
transmute is its only goldfish use. It finds Torque, Coating or Shieldbreaker.

**Duel.** The removal is live against Merfolk's Aether Vials and Stompy's Sol Ring. With a Coating or Torque, every
removal spell kills any permanent, lands included (Coating + Gorilla Shaman costs {1} per land). Karn's static shuts
off the opponent's artifact abilities, and with a Lattice that covers everything. Integration plan Q2 proposes this
deck as duel-only. This draft covers both worlds, so it holds if the deck stays goldfish-enabled.

## Discard sites this applies to

| site | applies? | note |
|---|---|---|
| Cleanup shed: executor `AIEngine::ChooseDiscard` (trials the returned indices) and the rollout's `CleanupDiscardShedSet` (index 0) | **yes, the main site** | Card flow is low (Smash, Ketria cycling, Karn's wish), so cleanup discards come from a stalled hand: Karn plus removal with no target in goldfish, or a removal glut in the duel |
| Non-cleanup chosen discard, `ChooseNonCleanupDiscardIndex` (the front of the same ranking) | only in the duel, if an opponent's "each other player discards" reaches us | The small set has no hand disruption |
| Activation discard-cost axis, `ActivationDiscardCandidates` | no | No "discard a card:" cost in the list |
| Self-discard costs (Muddle transmute, Boseiju channel, Ketria cycling) | **not a victim choice** | The discarded card is the source itself. Whether to use them is searched |
| Opponent-chosen or random discard | the ranking is not read | |

Implementation shape: `ArtifactDestructionProvider::CleanupDiscardCandidates` returns the full shed order, routed
through `CleanupDiscardRankingWithOrder` (staged-card and required-piece protection stay engine-enforced).
`CleanupDiscardShedStable() = false`, because the quotas change as cards leave. It sits behind
`MTG_AD_BUCKET_DISCARD`, DEFAULT OFF until the USER approves. Two virtual predicates (the `GiantsProvider::SweeperLive`
precedent) answer `false` in goldfish, and `ArtifactDestructionDuel` answers them from the board and the opponent
profile:
* `RemovalLive(s)`: an opposing artifact is on the battlefield, or a type-changer (Coating or Torque) is ours or in
  hand, or the opponent profile lists artifacts.
* `CounterLive(s)`: the opponent profile holds instants or sorceries worth countering (Cyclone, Midrange Burn; and
  Enchanted Evening's Calming Verse, Idyllic Tutor and Force of Vigor).

## Keep buckets (quota first; every quota counts the battlefield as well as the hand)

| # | bucket | members | quota (hand + battlefield) |
|---|---|---|---|
| 1 | WISHED | a card Karn's -2 just put into hand | all. The search chose it this turn, and a discarded wish card is gone for good (Karn's -2 can take an artifact back from exile, not from the graveyard) |
| 2 | KARN | Karn, the Great Creator | 1. He is legendary, so a second copy is dead while the first lives |
| 3 | MANA | lands, Birds of Paradise, Liquimetal Torque | 5, with at least one red, one green and one blue source. 6 while a mana sink is held (Shattering Pulse with buyback is 5, Gorilla Shaman's X, Spree's replicate) |
| 4 | ENABLER | Liquimetal Coating (and a Torque not counted in MANA) | goldfish 1 (a Karn +1 target). Duel 2 |
| 5 | REMOVAL | Gorilla Shaman, Embereth Shieldbreaker, Shattering Pulse, Smash, Shattering Spree, Ancient Grudge | duel 3 while `RemovalLive`. Goldfish 0, except that Gorilla Shaman and Shieldbreaker still count in THREAT as bodies |
| 6 | THREAT | Trygon Predator, Copy Artifact, the creature halves above | Trygon 1 + 1. Copy Artifact 1, only while something worth copying exists (an opposing artifact, or anything once a type-changer is ours) |
| 7 | MUDDLE | Muddle the Mixture | 1 (goldfish: its transmute; duel: the counter while `CounterLive`) |

## Shed order, most expendable first

Each position is ONE step. Within a step that names several cards, the order given there is a full list, one card
per position.

### Goldfish

1. Ancient Grudge. It is dead here, and even in hand its flashback {G} would stay castable from the graveyard.
2. Shattering Spree.
3. Smash.
4. Shattering Pulse.
5. Karn beyond the first.
6. Muddle the Mixture beyond the first.
7. Surplus mana beyond the MANA quota: Birds of Paradise first, then lands by the land rule below, then Liquimetal
   Torque (it is also a Karn +1 target).
8. Gorilla Shaman (a 1/1).
9. Copy Artifact. With no artifact of ours to copy it is dead. With a Torque out it is only a second rock.
10. Liquimetal Coating beyond the first.
11. Muddle the Mixture (the first: a tutor for a two-drop).
12. Embereth Shieldbreaker (a 2/1).
13. Trygon Predator beyond the first.
14. Liquimetal Coating (the last one).
15. Trygon Predator (the last one).
16. MANA within the quota.
17. Karn.
18. A wished card.

### Duel

1. Ancient Grudge, while a green source is ours or in hand: the discard costs only the {1}{R} front half, because
   flashback {G} casts it from the graveyard. With no green source it takes its REMOVAL-ladder place instead.
2. Karn beyond the first.
3. Muddle the Mixture while `CounterLive` is false. With it true, only Muddles beyond the first.
4. Surplus mana beyond the quota: Birds of Paradise, then lands by the land rule, then Liquimetal Torque.
5. Removal beyond the quota, in this order: Shattering Spree, Smash, Shattering Pulse, Embereth Shieldbreaker,
   Gorilla Shaman.
6. Liquimetal Coating beyond the ENABLER quota.
7. Copy Artifact while there is nothing worth copying.
8. Trygon Predator beyond the first.
9. Muddle the Mixture (the first, `CounterLive`).
10. Copy Artifact.
11. Removal within the quota, in the same order as step 5.
12. Trygon Predator.
13. ENABLER within the quota.
14. MANA within the quota.
15. Karn.
16. A wished card.

**The land rule for surplus lands** (a stated rule, not a list): first a land that supplies no colour still missing
from the MANA quota, then by `ManaSourceRank`, the least flexible first. Ketria Triome (it cycles) and Boseiju, Who
Endures (its channel is removal) go last among the lands, Boseiju after the Triome while `RemovalLive`.

## Deck-specific exceptions

* **Shattering Spree against two or more opposing artifacts** (Merfolk's Vials): it moves to the end of the removal
  order, because one cast with replicate takes all of them.
* **Karn on the battlefield with no wish used yet:** a Lattice in the side zone is reachable, so the ENABLER quota
  drops to 1 (Lattice makes every permanent an artifact by itself).
* **Gorilla Shaman with a Coating on the battlefield** is repeatable land destruction at {1} a land. In the duel it
  is kept above every other removal spell (it already is, last in the step-5 order).

## Where the duel differs from goldfish

The removal turns from dead to the deck's core, which is why the two orders differ in steps 1-11. Muddle depends on
the opponent: it is near dead against Stompy and Merfolk and live against Cyclone and Midrange Burn. Copy Artifact
copies the opponent's best artifact, or with a type-changer their best permanent. No small-set deck forces a discard,
so a widened duel set (Swamps, Reduce Cost Sorceries, Crucible) is where an opponent-made discard first reaches this
ranking. The ranking must then read the discarding player's hand (see README-B, engine note E1).

## Open USER questions (each has a default; nothing waits on them)

1. **Ancient Grudge as the first discard in both worlds** (flashback {G} keeps it castable)? Default: **yes, while a
   green source is ours or in hand**.
2. **Duel removal quota and order**: keep 3, shedding Shattering Spree, Smash, Shattering Pulse, Embereth
   Shieldbreaker, Gorilla Shaman in that order? Default: **as drafted**. The alternative is to let the search choose
   within the removal bucket (return the bucket as the candidate set at the executor's cleanup).
3. **A Karn-wished card is never shed** while any other card can be? Default: **yes**.
4. **Goldfish Muddle**: keep one copy for its transmute, ranked above the 1/1 and 2/1 bodies? Default: **yes**.
5. **If the deck becomes duel-only (plan Q2)**, drop the goldfish order? Default: **keep it**. It costs nothing and
   covers goldfish rollouts if the marker is ever removed.
