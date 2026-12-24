# Isochron: cast-order draft (2026-12-24, agent draft awaiting the USER's review)

**Status: (D) generic tiers only. No provider exists.** Every nonland card except Isochron Scepter and Copy Artifact is
an instant, so the generic order puts nearly the whole deck in one tier (20), with ties going to hand order. Card facts
come from `cards.json` (Lightning Helix, Memory Lapse, Enlightened Tutor, Unexpectedly Absent, Counterspell) and from
the research drafts (`logs/control-decks/Isochron/`, `Boros Control/isochron-scepter.json`, `Boros
Control/orims-chant.json`, `Artifact Destruction/copy-artifact.json`).

**This deck needs two orders.**

* **The cast order** sequences the casts a plan chooses for our own main phase. It is `CastOrderRank` plus
  `CastOrderTotalByName` on a new `IsochronProvider`, behind `MTG_ISOCHRON_CAST_ORDER`, and the duel side
  (`IsochronDuel`) inherits it.
* **The imprint order** ranks the Scepter's searched imprint variants. Ordering a searched variant is permitted;
  every name plus "decline" stays offered. It differs between goldfish and the duel. Proposed shape: a provider hook
  (for example `ImprintCandidateOrder`) that `IsochronDuel` overrides.

Two actions in this deck are activations, not casts: Muddle the Mixture's transmute ({1}{U}{U}, discard: find a card
with mana value 2, sorcery speed) and Raugrin Triome's cycling. So is the Scepter's {2},{T}.

## Cast order (one card per position; copies are consecutive)

| # | Card | Main | Why |
|---:|---|---|---|
| 0 | Land drop | m1 | First, except Azorius Chancery: tap the other lands for this main's casts first. The existing Karoo handling then returns a tapped land. Reflecting Pool needs another land to make mana. |
| 1 | Muddle the Mixture (transmute) | m1 | An activation, listed because it puts a chosen card into hand: Scepter, Copy Artifact, Helix, Counterspell or another 2-drop. It goes first so the card it finds can join this main. Its cast as a counter sits at position 10. |
| 2 | Orim's Chant | m1 | **Duel: cast first in a main where it targets the opponent.** "Target player can't cast spells this turn", so it shuts off the opponent's counters and instant removal before our Scepter or Copy Artifact resolves. Kicked, it also stops our attacks, which costs nothing here because the list has no creatures. In goldfish it has no effect and is folded out. |
| 3 | Boomerang | m1 | Its own-turn line is bouncing our own Scepter, whose imprint is useless in this matchup or dead in goldfish, so it can be recast with a new imprint. That needs Boomerang before the Scepter cast. Its other own-turn use, bouncing an opponent's land or blocker, does not depend on its position. |
| 4 | Isochron Scepter | both | It must come **before every instant the plan casts from hand this main**. The imprint is chosen from the hand when it enters, so an instant cast first is no longer a candidate. The {2},{T} can be used the same turn (a noncreature artifact). |
| 5 | Copy Artifact | both | It needs an artifact on the battlefield, so it goes after the Scepter. Its own imprint trigger fires as the copied Scepter enters, so it also comes before the hand instants. |
| 6 | Unexpectedly Absent | both | Own-turn removal of a nonland permanent before the burn and tutor. |
| 7 | Lightning Helix | m2 | The deck's goldfish damage. It goes after the Scepter and Copy Artifact so either can imprint it instead. With no creatures and no prowess, main 2 costs nothing. |
| 8 | Enlightened Tutor | m2 | It puts the card on top, not into hand, so nothing this turn uses it. The exception is a Raugrin Triome cycle after it, which draws the card this turn. In the duel it is mostly cast at the opponent's end step. |
| 9 | Dawn Charm | m2 | There is no own-turn use: no creatures, and the fog has nothing to prevent on our turn. Listed for completeness. |
| 10 | Muddle the Mixture (cast) | -- | Positions 10-12 are counters. During our turn they are cast only as answers to an opponent's response, which the AnswerOptions window handles, not the plan. Their relative order is nominal. The order runs from the narrowest target type (instant or sorcery only) to the widest. |
| 11 | Counterspell | -- | Nominal; see position 10. |
| 12 | Memory Lapse | -- | Nominal; see position 10. `goldfish_inert`. |

**Activations after the casts:** Scepter copies (each Scepter once), then Triome cycling.

## Imprint order (searched variants, ordered; decline is always offered)

| # | Goldfish | Duel |
|---:|---|---|
| 1 | Lightning Helix (3 damage a turn) | **Orim's Chant.** The lock: at their draw step for {2}, or {2}{W} kicked, which also stops attacks |
| 2 | Unexpectedly Absent (X = 0, so the card goes on top) | Lightning Helix (the clock and removal, +3 life against Burn) |
| 3 | Boomerang | Counterspell |
| 4 | Enlightened Tutor | Memory Lapse |
| 5 | Counterspell | Muddle the Mixture |
| 6 | Memory Lapse | Unexpectedly Absent |
| 7 | Muddle the Mixture | Boomerang |
| 8 | Orim's Chant | Dawn Charm |
| 9 | Dawn Charm | Enlightened Tutor |

**On a second Scepter** (a second copy, or Copy Artifact copying the first), the first name **not already imprinted
on a Scepter we control** goes first. Chant plus Helix is the lock and the kill. Two Chants are redundant.
In goldfish, ranks 2-9 are all close to blank, and their order there only keeps the list total.

## Goldfish vs duel

In goldfish the deck can win only through Helix, from hand and from the Scepter (plan Q2 already asks whether it is
duel-only). In the duel almost everything happens on the opponent's turn. Holding {2} or {2}{W} for the Scepter, and
{U}{U} for a counter, is a hold-vs-deploy decision (`duel-hold-vs-deploy.md`), not a matter of order. The order adds
only two duel points: Chant goes first in our own main, and the imprint ranking.

## Not yet implemented (positions provisional)

| Wave | Cards |
|---|---|
| W0a | Raugrin Triome |
| W1-1 | Boomerang |
| W1-4 | Copy Artifact |
| W1-5 | Muddle the Mixture |
| P11 | Orim's Chant |
| P13 / P12 | Isochron Scepter: imprint and cast-a-copy, so the imprint order waits on P13 |
| P4 + P9 | Dawn Charm |

## Questions for the USER

1. **The duel imprint order** above: Chant, Helix, Counterspell, Memory Lapse, Muddle, Absent, Boomerang, Dawn Charm,
   Tutor, with "first name not already imprinted" for a second Scepter. *Default: as drafted.* Should it vary by
   opponent (for example Helix first against Midrange Burn)? *Default: one duel order for all five opponents.*
2. **Orim's Chant first in our own main** (before Scepter and Copy Artifact) when it targets the opponent. *Default:
   yes.*
