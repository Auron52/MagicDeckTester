# Grandeur: drafted cast order (2026-12-24, awaiting the USER's review)

## Status

**(D) Generic tiers only. No deck provider exists, and no order has been reviewed.** This is an agent draft. Card
text comes from `cards.json` (Birds of Paradise, Sol Ring) and otherwise from
`logs/control-decks/scryfall-oracle.json` plus the drafts in `logs/control-decks/Grandeur/`.

**Mechanism.** A new `GrandeurProvider::CastOrderRank` gives one rank per card, keyed on params (graveyard tutor,
reanimate, mass graveyard return, name-tutor), with `CastOrderTotalByName() = true` behind
`MTG_GRANDEUR_CAST_ORDER`. The duel class inherits it, so one order serves both worlds. Graveyard casts (Unburial
Rites and Creeping Renaissance flashback) ride the cast sequence at their card's rank (`MTG_GY_CAST_IN_SEQUENCE`,
default ON).

**The deck's plan, from the card text.** Fill the graveyard (Buried Alive, Intuition, Gifts Ungiven), reanimate
(Reanimate, Animate Dead, Dance of the Dead, Unburial Rites): Soul of Innistrad, a 6/6 deathtouch, is the goldfish
clock. Then refill the hand with copies (Pack Hunt by name, Soul's "return up to three creature cards", Creeping
Renaissance) so Linessa's and Oriss's **grandeur** (discard another copy) can fire. Every one of those dependencies
is a cast-order dependency: the graveyard filler before the reanimation, the reanimation before the spell that
targets or empties it.

**What the generic tiers would do.** Sol Ring would be at 5 and the creatures (Birds, Oriss, Linessa, Soul) at 10.
Buried Alive, every reanimation spell, Pack Hunt and Creeping Renaissance all tie at 20 and fall to hand order. So
Reanimate can come **before** Buried Alive, leaving it with no target and the line unfindable, and Creeping
Renaissance can empty the graveyard before a reanimation spell takes from it.

## Proposed order: the full list

| # | Card | MV | Main | Why (card text) |
|---:|---|---:|---|---|
| 0 | Land drop (Dimir Aqueduct / Azorius Chancery keep their karoo defer) | -- | -- | No declared slot, so the default applies (first). |
| 1 | Sol Ring | 1 | m1 | "{T}: Add {C}{C}". Same-turn mana. |
| 2 | Birds of Paradise | 1 | m1 | The cheapest accelerant. Summoning-sick, so its place is free, and it follows the rock by convention. |
| 3 | Intuition | 3 | m1 | Search three; the opponent picks one for our hand, the rest go to the graveyard. It fills the graveyard **and** gives information, so it comes before any commitment. It can bin Unburial Rites (flashback) or a reanimation target. |
| 4 | Gifts Ungiven | 4 | m1 | Up to four different names. The opponent puts two into the graveyard and the rest come to hand. The same role as Intuition, more expensive. |
| 5 | Buried Alive | 3 | m1 | Up to three creature cards from the library to the graveyard. It must come before every reanimation spell (#6-#9), which need a creature card in a graveyard when cast. After #3/#4, whose result may make it unnecessary. |
| 6 | Reanimate | 1 | m1 | From **either** graveyard to the battlefield; lose life equal to the MV. The cheapest reanimation, first. |
| 7 | Animate Dead | 2 | m1 | A reanimation Aura (-1/-0). |
| 8 | Dance of the Dead | 2 | m1 | A reanimation Aura (+1/+1). The creature enters **tapped** and does not untap unless we pay {1}{B} in upkeep. Last of the cheap ones: it is the only one whose creature cannot attack, block or {T} next turn without the extra mana. |
| 9 | Unburial Rites | 5 | m1 | Reanimates from our graveyard. Flashback {3}{W} from the graveyard (after Intuition or Gifts binned it), at this same slot. The most expensive reanimation. |
| 10 | Oriss, Samite Guardian | 3 | m1 | A 1/3 hard-cast. Its grandeur is an activation (the cast lock below). Cheaper creature first. |
| 11 | Linessa, Zephyr Mage | 4 | m1 | A 3/3 hard-cast. Her grandeur bounces a creature, an artifact, an enchantment and a land. Her {T} bounce cannot be used the turn she enters. |
| 12 | Soul of Innistrad | 6 | m1 | A 6/6 deathtouch hard-cast. Its return-three activation (no {T}) refills the hand with grandeur copies. Last creature (most expensive). |
| 13 | Pack Hunt | 4 | m1 | "Up to three cards with the same name as **target creature**". The creature has to be on the battlefield when Pack Hunt is cast, so it goes after every reanimation and creature cast. Pointed at Linessa or Oriss, it is three grandeur discards. |
| 14 | Creeping Renaissance | 5 | m1 | Return **all** cards of a chosen type from our graveyard to hand (flashback {5}{G}{G} at this same slot). Last: cast earlier, it empties the graveyard the reanimation spells take from. |

## Duel reading

* **Oriss's grandeur is the duel's key line, and it is an activation, not a cast.** "Target player can't cast
  spells this turn, and creatures that player controls can't attack this turn". Off-turn (their upkeep) it is a
  near Time Walk. On our turn, activated before our key casts, it shuts off their instant-speed answers. Both need
  the activation in the response and priority menus (P10 + P11, W3), not in the order.
* **Intuition and Gifts** are instants. In the duel the end-step cast is a hold-vs-deploy question (H stages).
  #3-#4 only govern an own-main cast. The opponent's pick in a duel is the P8 package model.
* **Targets** (separate from the order): Reanimate can take from the **opponent's** graveyard too (the target is
  searched over both graveyards, P7). Pack Hunt can legally target an opposing creature, but it only fetches names
  we run. Linessa's grandeur victim choice belongs to the opponent ("target player returns a creature they
  control"). This draft proposes no target order.
* No goldfish/duel split is proposed.

## Not yet implemented (provisional positions)

**P7** (reanimation): Reanimate, Animate Dead, Dance of the Dead (plus W1-2's "doesn't untap" flag), Unburial
Rites, Buried Alive, Soul of Innistrad (on top of P3). **P8:** Intuition, Gifts Ungiven. **P10:** Linessa.
**P10 + P11:** Oriss. **W1-3:** Pack Hunt, Creeping Renaissance. **W0** (landed): Dimir Aqueduct, Indatha Triome.
Implemented today: Birds of Paradise, Sol Ring and the other lands. P7's own design requires that a reanimation
target can see a card put into the graveyard **earlier in the same plan**, which is what makes #5 before #6
expressible at all.

## Questions for the USER (each has a default; the work does not wait on them)

1. **Intuition and Gifts before Buried Alive** (information first; their binned cards may make Buried Alive
   unnecessary)? The alternative is Buried Alive first. Default: **Intuition and Gifts first**.
2. **Dance of the Dead last among the cheap reanimation spells** (its creature enters tapped and does not untap
   without {1}{B})? The alternative is pure mana-value and name order. Default: **last**.
