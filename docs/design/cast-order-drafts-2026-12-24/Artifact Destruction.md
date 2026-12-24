# Artifact Destruction: drafted cast order (2026-12-24, awaiting the USER's review)

## Status

**(D) Generic tiers only. No deck provider exists, and no order has been reviewed.** This is an agent draft and
nothing here gets adopted until the USER answers. Card text comes from `cards.json` (Birds of Paradise only) and
otherwise from `logs/control-decks/scryfall-oracle.json` plus the drafts in `logs/control-decks/Artifact
Destruction/`.

**Mechanism.** A new `ArtifactDestructionProvider::CastOrderRank` gives one rank per card, keyed on params, with
`CastOrderTotalByName() = true`. Adoption would sit behind `MTG_AD_CAST_ORDER`, default ON once approved. The duel
class `ArtifactDestructionDuel : DuelBase<ArtifactDestructionProvider>` inherits it, so one order serves goldfish
and duel. Smash draws a card (`draw > 0`), which makes any cast set containing it **order-opaque**
(`OrderingOpaque`, ManaPayment.cpp), and that set keeps plan order. So the provider should also opt into
`OrderOpaqueCastsByRank` (the USER's "order everything" doctrine, Mirrorwing 2026-08-18).

**The two worlds read the same list differently.** The goldfish opponent has no artifacts, so every removal spell
has no target there. The Ancient Grudge draft withholds own-target and spawn-only casts (the S13 own-target prune).
Positions 14-20 below therefore never fire in goldfish, and the goldfish order effectively reads Torque, Birds,
Coating, Gorilla Shaman, Copy Artifact, Karn, then the creatures. In the duel the removal is live (Merfolk's Aether
Vial, Stompy's Sol Ring and Vaultborn token copy), and Coating can make anything a target, lands included.
Integration plan Q2 proposes the deck as duel-only. That is a separate USER question.

**What the generic tiers would do.** Torque would be at rock 5 (if `mana_rock` is set). The creatures (Birds,
Gorilla, Shieldbreaker, Trygon) would be at 10, ahead of Coating, Copy Artifact, Karn and every removal spell, which
all tie at 20 and fall to hand order. So Copy Artifact can come after the removal that destroyed the artifact it
wanted to copy.

## Proposed order: the full list (main deck plus Karn's wish pool)

Positions 7-14 exist only if the side zone is Karn's wish toolbox (plan Q4, default yes). Those cards reach the
hand only through Karn's -2, so they always come after Karn.

| # | Card | MV | Main | Why (card text) |
|---:|---|---:|---|---|
| 0 | Land drop (fetches crack on play; Izzet Boilerworks keeps its karoo defer) | -- | -- | No declared slot, so the default applies (first). The only draws are Smash (it needs a target) and the Muddle transmute (an activation). |
| 1 | Liquimetal Torque | 2 | m1 | "{T}: Add {C}". Same-turn mana for everything after it. |
| 2 | Birds of Paradise | 1 | m1 | The cheapest accelerant. It is summoning-sick, so its place is free, and it follows the rock by convention. |
| 3 | Liquimetal Coating | 2 | m1 | "{T}: target permanent becomes an artifact". A noncreature artifact taps the turn it enters, so it creates the target for every destroy below (Coating plus Grudge or Gorilla Shaman is the deck's land destruction). |
| 4 | Gorilla Shaman | 1 | m1 | "{X}{X}{1}: destroy target noncreature artifact with MV X". It has no {T}, so it works while summoning-sick. With Coating it is {1} per land (MV 0). It is an enabler, so it goes before the spells. |
| 5 | Copy Artifact | 2 | m1 | "Enter as a copy of any artifact". It goes after #1/#3, which it may copy (a second Torque or Coating), and **before** the removal, so it can copy an opposing Sol Ring or Vial that the removal then destroys. A Torque copy also helps pay for Karn. |
| 6 | Karn, the Great Creator | 4 | m1 | Static: the opponents' artifact activations are off (Vial, Sol Ring). +1 animates a noncreature artifact already in play. -2 wishes a sideboard artifact, which positions 7-14 then cast. |
| 7 | Mycosynth Lattice (wish) | 6 | m1 | Karn plus Lattice: every opposing land is an artifact, so its mana abilities are off. This is the lock. It is the first wish target cast. |
| 8 | Isochron Scepter (wish) | 2 | m1 | "Imprint an instant MV<=2 from your hand". It must come before Grudge, Pulse and Muddle leave the hand. |
| 9 | Sculpting Steel (wish) | 3 | m1 | Enter as a copy of an artifact, so it goes after the artifacts above. |
| 10 | Pithing Needle (wish) | 1 | m1 | It names an opposing source. No ordering dependency, so the slot is name order. |
| 11 | Ratchet Bomb (wish) | 2 | m1 | It ticks up by activation. No dependency. |
| 12 | Tormod's Crypt (wish) | 0 | m1 | A sacrifice activation. No dependency. |
| 13 | Sword of Sinew and Steel (wish) | 3 | m1 | Equip {2} is an activation onto any creature already in play, so its cast order is free. |
| 14 | Sylvok Replica (wish) | 3 | m1 | A creature with "{G}, sacrifice: destroy artifact or enchantment". With the wish cards. |
| 15 | Smash | 3 | m1 | "Destroy target artifact. Draw a card." The draw gives information before the other removal commits. |
| 16 | Battle Display (Embereth Shieldbreaker's adventure) | 1 | m1 | "Destroy target artifact", then the card goes to exile. It must precede #20 when both happen in one main (the creature is cast from exile). |
| 17 | Shattering Spree | 1 | m1 | Replicate {R}. The copy count is searched. After the fixed-cost removal, so the spare red goes into copies. |
| 18 | Ancient Grudge | 2 | m1 | Instant. Its flashback {G} rides the graveyard-cast sequence at the same rank. |
| 19 | Shattering Pulse | 2 | m1 | Buyback {3}. It is the removal that comes back, so it goes last among the removal, when the remaining mana is known. |
| 20 | Embereth Shieldbreaker (creature, from hand or exile) | 2 | m1 | A 2/1 body. After its adventure (#16). |
| 21 | Trygon Predator | 3 | m1 | A 2/3 flyer whose combat-damage trigger destroys an artifact or enchantment. No cast trigger. Last creature (most expensive). |
| 22 | Muddle the Mixture | 2 | -- | A counter: never an own-main cast in practice (it targets an opposing instant or sorcery). Transmute ({1}{U}{U}, sorcery speed) is an **activation from hand**, so it is not in this order. It tutors MV 2 (Coating, Torque, Copy Artifact, Grudge, Pulse, Embereth). |

Removal all goes in m1 in the duel, because killing an artifact creature (Vaultborn's token, a Karn-animated
artifact) clears a blocker before combat.

## Duel reading, and the TARGET question (kept separate)

* **Instant-speed use is a response-window matter, not cast order.** The classic play is Coating on their best land
  at their upkeep, then Grudge or Gorilla Shaman. It lives in the Coating draft's response builder (and Karn needs
  the wire, W3).
* **Removal target order (USER-owned ORDER, nothing removed).** Proposed: **(1)** Aether Vial (Merfolk's tempo
  engine), **(2)** an opposing mana artifact (Sol Ring), **(3)** an artifact creature that blocks or attacks
  (Vaultborn's token copy), **(4)** a Coating'd land following the RLD target order (the only colour source first),
  **(5)** a Coating'd enchantment (EE's Parallax Wave, Opalescence). Trygon's trigger uses the same order and adds
  enchantments.

## Not yet implemented (provisional positions)

Everything except Birds and the basic and shock lands. **P1:** Grudge, Pulse, Smash, Embereth, Gorilla Shaman,
Trygon, Sylvok Replica, Sword, and Spree (also **P12** for replicate). **P15:** Coating, Torque, Lattice. **P16:**
Karn (with P15) and Pithing Needle. **P13:** Scepter. **W1-4:** Copy Artifact, Sculpting Steel, Ratchet Bomb,
Tormod's Crypt. **W1-5:** Muddle. Ketria Triome is W0 (landed on `wip/control-w0`).

## Questions for the USER (each has a default; the work does not wait on them)

1. **Is the side zone Karn's wish toolbox?** (Plan Q4.) It decides whether positions 7-14 exist. Default: **yes,
   singletons**.
2. **Copy Artifact before the removal** (copy their Sol Ring or Vial, then destroy theirs)? Default: **yes**.
3. **Smash first among the removal** (draw first)? The alternative is name or MV order. Default: **yes**.
4. **The removal target order above** (Vial > mana artifact > artifact creature > Coating'd land > Coating'd
   enchantment), as a provider ORDER? Default: **as written**.
