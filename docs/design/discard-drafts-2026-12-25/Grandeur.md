# Grandeur: drafted discard buckets (2026-12-25, awaiting the USER's review)

## Status

**Agent draft. Discard buckets are USER-owned. Nothing here is adopted or built.** No deck provider exists, so the
deck sheds by the generic rule (highest mana value first, never a land). That rule discards Soul of Innistrad first,
which is right only when a reanimation spell is available, and it never sheds a surplus land. Card text comes from
`cards.json` (Birds of Paradise, Sol Ring) and otherwise from `logs/control-decks/scryfall-oracle.json` and the drafts
in `logs/control-decks/Grandeur/`. Reanimation (P7), Intuition and Gifts (P8), Linessa and Oriss (P10/P11), and Pack
Hunt and Creeping Renaissance (W1-3) are not built, so these positions are provisional.

## The deck, from the card text

60: 23 lands (2 Dimir Aqueduct and 1 Azorius Chancery among them), 4 Birds of Paradise, Sol Ring. Graveyard fillers: 4
Buried Alive (up to three creature cards from library to graveyard), 4 Intuition (three cards; the opponent picks one
for our hand, the rest go to the graveyard), 2 Gifts Ungiven (up to four names; the opponent puts two in the
graveyard, the rest come to hand). Reanimation: 2 Reanimate ({B}, from either graveyard, lose life equal to the mana
value), 1 Animate Dead, 1 Dance of the Dead (the creature enters tapped and untaps only for {1}{B} in upkeep), 1
Unburial Rites ({4}{B}; **flashback {3}{W}**). Creatures: 4 Soul of Innistrad (6/6 deathtouch; {3}{B}{B}: return up
to three creature cards from the graveyard to hand, from the battlefield, or **from the graveyard by exiling
itself**), 4 Linessa, Zephyr Mage and 4 Oriss, Samite Guardian (both **legendary**; **Grandeur: discard another card
with the same name**). Refill: 3 Pack Hunt (up to three cards with the same name as a target creature), 2 Creeping
Renaissance (return every card of one type from our graveyard to hand; **flashback {5}{G}{G}**).

**The plan.** Bin a Soul, reanimate it on turn 3-4 (the goldfish clock), then refill the hand with copies (Pack
Hunt, Soul's return-three, Creeping Renaissance) for grandeur. Oriss's grandeur ("target player can't cast spells
this turn, and creatures that player controls can't attack this turn") is the duel lock. Linessa's grandeur bounces
a creature, an artifact, an enchantment and a land.

**Discard is a resource here, more than in any other deck in this batch:**
* **A discarded Soul of Innistrad is a reanimation target**, and its graveyard ability later returns three creature
  cards to hand. The cleanup discard is a free Entomb.
* **Unburial Rites in the graveyard is cheaper than in hand**: flashback {3}{W} against a {4}{B} hand cast.
* **Creeping Renaissance in the graveyard keeps its flashback**, so the discard costs only 2 more mana later.
* **Legend duplicates are never cast while the first is on the battlefield.** They are grandeur fuel or nothing.
* **With a Soul on the battlefield**, every creature card discarded can be bought back ({3}{B}{B}, no {T}).

**Goldfish versus duel.** Against the passive opponent both grandeur abilities do nothing: it casts no spells and
never attacks, and bouncing its permanents changes no clock. So in goldfish the legend duplicates are dead. In the
duel each Oriss duplicate is a turn in which the opponent cannot cast or attack, and each Linessa duplicate is a
four-permanent bounce.

## Discard sites this applies to

| site | applies? | note |
|---|---|---|
| Cleanup shed (executor `ChooseDiscard` + rollout `CleanupDiscardShedSet`) | **yes**, and it is a plan step (the Soul discard) | Pack Hunt (+2 net cards), Soul's return-three (+3), Creeping Renaissance and the Intuition/Gifts hand cards fill the hand |
| Grandeur activation cost (`ActivationDiscardCandidates`) | **yes, but there is no victim choice** | the cost names the card. All copies of a name are one identity class, so the axis has one entry per name. The ranking only orders the axis |
| Non-cleanup chosen discard (`ChooseNonCleanupDiscardIndex`) | only in the duel, against an opponent's forced discard | none in the small set |
| Intuition / Gifts piles | **not ours**: the opponent picks (P8) | the ranking is not read |
| Zagoth / Indatha Triome cycling | self-discard, not a victim choice | |

Shape: `GrandeurProvider::CleanupDiscardCandidates` returns the full order (via `CleanupDiscardRankingWithOrder`),
`CleanupDiscardShedStable() = false` (the Soul rule turns off once a Soul is in the graveyard). It sits behind
`MTG_GRANDEUR_BUCKET_DISCARD`, DEFAULT OFF until approved. One virtual predicate, `GrandeurLive(s)`, answers false in
goldfish and true in `GrandeurDuel`.

**Definitions used below.**
* **REANIMATION AVAILABLE**: a reanimation spell is in hand (Reanimate, Animate Dead, Dance of the Dead, or Unburial
  Rites with {4}{B} reachable within two turns), or Unburial Rites is in our graveyard with a white source ours.
* **LINE COMPLETE**: REANIMATION AVAILABLE, and a Soul is in our graveyard or one will be discarded by this cleanup.

## Keep buckets (quota first, counting the battlefield and, where stated, the graveyard)

| # | bucket | members | quota |
|---|---|---|---|
| 1 | REANIMATOR | Reanimate, Animate Dead, Dance of the Dead, Unburial Rites (hand or graveyard with W) | 1. Duel: 2 (a second answers removal on the first target) |
| 2 | MANA | lands, Birds of Paradise, Sol Ring | 4 (Buried Alive + Reanimate in one turn), then 5 once a reanimation has happened (Soul's ability is {3}{B}{B}, Pack Hunt is 4). At least one black source, plus one white source while Unburial Rites is ours |
| 3 | TARGET | a Soul in our graveyard, else one enabler (Buried Alive, then Intuition, then Gifts Ungiven), else a Soul in hand to discard | 1 route |
| 4 | LEGEND | the first Linessa, the first Oriss (casters) | 1 each (hand + battlefield) |
| 5 | FUEL | further Oriss / Linessa copies | goldfish 0. Duel: every Oriss copy; Linessa 1 |
| 6 | REFILL | Pack Hunt, Creeping Renaissance | 1 |

## Shed order, most expendable first (one step per position)

### Goldfish

1. Soul of Innistrad, while REANIMATION AVAILABLE and no Soul is in our graveyard yet: the discard is the Entomb.
2. Unburial Rites, while a white source is ours: the flashback is cheaper than the hand cast.
3. Oriss beyond the first: grandeur is inert and the legend rule kills a second cast.
4. Linessa beyond the first (same reason).
5. Soul of Innistrad beyond one in hand, while a Soul is already in our graveyard (a spare body: the graveyard has
   its target).
6. Surplus mana beyond the quota: Birds of Paradise, then lands by the land rule below, then Sol Ring.
7. Creeping Renaissance (its flashback survives the discard).
8. Gifts Ungiven while LINE COMPLETE.
9. Intuition while LINE COMPLETE.
10. Buried Alive while LINE COMPLETE.
11. Soul of Innistrad with no REANIMATION AVAILABLE. Today it is only a 6-drop, but discarded it waits for the next
    reanimation spell.
12. Pack Hunt.
13. Oriss (the first: a 1/3).
14. Reanimation spells beyond the REANIMATOR quota, in this order: Unburial Rites (in hand, no white source),
    Dance of the Dead, Animate Dead, Reanimate.
15. Linessa (the first: a 3/3).
16. The TARGET route when it is the only one, in this order: Gifts Ungiven, Intuition, Buried Alive.
17. MANA within the quota.
18. The kept reanimation spell.

### Duel

1. Soul of Innistrad, while REANIMATION AVAILABLE and no Soul is in our graveyard yet.
2. Unburial Rites, while a white source is ours.
3. Surplus mana beyond the quota (the goldfish step-6 order).
4. Soul of Innistrad beyond one in hand, while a Soul is in our graveyard.
5. Creeping Renaissance (flashback survives).
6. Gifts Ungiven while LINE COMPLETE.
7. Intuition while LINE COMPLETE.
8. Buried Alive while LINE COMPLETE.
9. Linessa beyond the caster plus one fuel copy.
10. Pack Hunt while neither Oriss nor Linessa is ours on the battlefield (it would fetch only Souls or Birds).
11. Reanimation spells beyond the duel quota of 2, in this order: Unburial Rites (in hand, no white source), Dance
    of the Dead, Reanimate, Animate Dead. Reanimate sheds before Animate Dead in the duel because its life loss (6
    for a Soul) is a real cost against Midrange Burn.
12. Soul of Innistrad with no REANIMATION AVAILABLE.
13. Pack Hunt (with a legend to target: three fuel copies).
14. Linessa (the fuel copy).
15. Linessa (the caster).
16. The TARGET route when it is the only one (Gifts Ungiven, Intuition, Buried Alive).
17. Oriss fuel copies (each one is a turn without casts or attacks for the opponent).
18. MANA within the quota.
19. The kept reanimation spells.
20. Oriss (the caster: on the battlefield it is what turns every copy into a lock turn).

**The land rule for surplus lands:** first a land that supplies no colour still missing (black first, white while
Unburial Rites is ours), then by `ManaSourceRank`, least flexible first. A karoo (Dimir Aqueduct, Azorius Chancery)
is shed before a basic while only one other land is ours (it would bounce that land).

## Deck-specific exceptions

* **A Soul on the battlefield** (its return-three repeats each turn): Oriss and Linessa copies move up two steps
  each, since they can be bought back. The Soul-in-hand rules are unchanged.
* **Hellbent lines do not exist here**: nothing rewards an empty hand, so the order never sheds a kept card early.
* **Dance of the Dead with fewer than two spare mana a turn** (the {1}{B} untap) sheds before Animate Dead in both
  worlds.

## Where the duel differs from goldfish

Grandeur goes from inert to the deck's lock, so the Oriss copies go from the head of the goldfish order to the tail
of the duel order, and Oriss on the battlefield is kept last. The reanimator quota rises to 2, because the opponent
can remove the first target. Reanimate's life loss counts against Burn. In the duel, Intuition and Gifts piles are
the opponent's pick, so a Soul or Unburial Rites reaching our graveyard through them is a gift the ranking does not
control.

## Open USER questions (each has a default; nothing waits on them)

1. **Soul of Innistrad as the first discard while a reanimation spell is available** (the free Entomb)? Default:
   **yes, until one Soul is in the graveyard**.
2. **Soul of Innistrad with no reanimation available**: shed mid-order (step 11 goldfish, step 12 duel), so it waits
   in the graveyard? The alternative is to keep it for a 6-mana hard cast. Default: **mid-order**.
3. **Unburial Rites shed while a white source is ours** (the flashback is cheaper)? Default: **yes**.
4. **Goldfish legend duplicates are dead** (grandeur inert against the passive opponent)? Default: **yes, shed
   right after the two resource discards**.
5. **Duel fuel quota**: every Oriss copy, but only one Linessa copy beyond the caster? Default: **as drafted**.
