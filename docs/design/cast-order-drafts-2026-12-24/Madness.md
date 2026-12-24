# Madness: cast-order draft (2026-12-24, agent draft awaiting the USER's review)

**Status: (D) generic tiers only. No provider exists.** Under the generic order, Mind Stone ranks 5 and the creatures
(Imperial Recruiter, Jaya, Squee, Plargg) rank 10. Everything else ranks 20, so Monument, Rings, Greaves, Chandra and
all the burn tie on hand order. Card facts come from `cards.json` (Mind Stone, Lightning Bolt, Magma Jet, Lightning
Greaves) and from the research drafts in `logs/control-decks/Madness/`.

**Mechanism.** A new `MadnessProvider` would carry `CastOrderRank` (keyed by params), `CastOrderTotalByName` and
`MainPhaseOverride`, behind `MTG_MADNESS_CAST_ORDER`, and `MadnessDuel` inherits it. Madness casts are not in this
order: they happen when the card is discarded, paid from the mana still open. Every discard in this deck comes from an
activation or the cleanup step: Plargg's rummage, Jaya's three modes, Chandra's +1 and -2. Activations run after the
casts (`ActivationOrderRankFor`), so every cast below happens before the first discard. This draft depends on that.

## Proposed order (one card per position; copies are consecutive)

| # | Card | Main | Why |
|---:|---|---|---|
| 0 | Land drop | m1 | First. A Rakdos Carnarium drop comes after the other lands are tapped (the existing Karoo handling returns a tapped land). |
| 1 | Mind Stone | m1 | Mana rock; its {C} is available for the rest of the line. |
| 2 | Monument to Endurance | m1 | **Enabler before every discard.** "Whenever you discard a card": each discard this turn (outlet, Chandra, cleanup) then picks a mode: draw, Treasure, or the opponent loses 3. |
| 3 | Rings of Brighthearth | m1 | Must be on the battlefield before the activations it copies for {2}: Jaya's ping, Plargg's rummage and reveal, Chandra's loyalty abilities, the Mind Stone cash-in. Not mana abilities. |
| 4 | Lightning Greaves | m1 | Equip {0} gives haste, so a Jaya or Plargg cast this turn can use {T} now. It goes before the creatures so its {2} is paid from lands first (the Boars precedent). Shroud does not hurt: Jaya and Plargg never target themselves. |
| 5 | Imperial Recruiter | both | It puts a creature with power 2 or less into hand (Jaya, Squee, Plargg, or a Recruiter). It comes before those creatures so the card it finds can be cast this main. **It also shuffles, so it must come before Magma Jet's scry.** |
| 6 | Plargg, Dean of Chaos | both | The cheapest outlet ({1}{R}, "{T}, discard: draw"). Augusta, the back face, is a separate cast variant in the same slot (plan Q8). |
| 7 | Jaya Ballard, Task Mage | both | The main outlet and the clock ({1}{R}, {T}, discard: 3 damage). |
| 8 | Squee, Goblin Nabob | both | Squee is worth most as fodder that comes back each upkeep. A cast from hand is mostly a blocker play in the duel, so it is the last creature. |
| 9 | Chandra Ablaze | both | {4}{R}{R}. Its +1 (discard a red card: 4 damage) and its -2 (each player discards their hand and draws three) run after every other cast, so the -2 never throws away a card that could have been cast. Main 1 when the +1's 4 damage clears a blocker. |
| 10 | Magma Jet | m2 | The first burn spell. Scry 2 comes after Recruiter's shuffle and before the turn's draws (Plargg, Monument, the Mind Stone cash-in), which all happen after the casts. |
| 11 | Lightning Bolt | m2 | Hard-cast burn. In goldfish it all goes to the face, and with no prowess, main 2 costs nothing. |
| 12 | Fiery Temper | m2 | Hard cast ({1}{R}{R}) only when it will not be discarded for madness ({R}). It goes after Bolt because it costs more for the same 3 damage, so the plan should prefer keeping it as madness fodder. |
| 13 | Violent Eruption | m2 | Hard cast ({1}{R}{R}{R}, 4 divided) last, for the same reason. Its madness cost is {1}{R}{R}. |

**Activations, after the casts:** Plargg rummage, then Jaya ping, then Chandra +1 or -2, then Plargg's {4}{R} reveal,
then the Mind Stone cash-in. Discards come before draws, so the madness mana is spent and Monument's "draw" mode can
draw the scried card. Squee is the default discard whenever Chandra or Jaya needs fodder: it is red and comes back
each upkeep. The searched discard fan decides that, not this order.

## Goldfish vs duel

One order serves both. The duel differences are about timing, not order:
* **Instant-speed outlets on the opponent's turn.** Plargg's rummage and Jaya at the end step or after attackers
  discard Fiery Temper for {R} to kill an attacker. Keeping {R} and an untapped outlet is a hold-vs-deploy decision
  (`duel-hold-vs-deploy.md`, the P18 duel AfterCast routing).
* **Burn as removal.** Positions 10-13 cover an own-turn cast. Main 1 applies only when the burn kills a blocker
  before Jaya or Plargg attacks, which is rare with 2/2s. Otherwise the burn is held for the opponent's turn.
* Against Merfolk, Jaya's mode 1 (destroy target blue permanent) makes main-1 Greaves plus Jaya a real line.

## Not yet implemented (positions provisional)

| Wave | Cards |
|---|---|
| W1-3 | Imperial Recruiter |
| W1-4 | Squee |
| P18 | Fiery Temper, Violent Eruption, Jaya, Plargg // Augusta, Monument to Endurance |
| P18 + P5 | Chandra Ablaze (its -7 needs P5) |
| P18 + P12 | Rings of Brighthearth |

So positions 2, 3 and 6-13 are all provisional until P18.

## Questions for the USER

1. **Hard-cast Fiery Temper and Violent Eruption ranked after Lightning Bolt and Magma Jet**, so a plan that hard-casts
   burn spends the cards that have no madness first. *Default: yes.*
2. **Squee as the last creature** (rather than with the outlets), since casting it from hand is mostly a duel blocker
   play. *Default: as drafted.*
