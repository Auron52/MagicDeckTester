# 8 Rack: card research (Stage 2), 2026-12-28

Deck: `decks/8 Rack/8 Rack.cod` (USER list; committed on `wip/ctl-8rack-cards`). Code read on `wip/ctl-int10`
d49baa564. Drafts only: no `src/` or `cards.json` edits, no builds, no games. Oracle text, cost, type and P/T of every
card were fetched from Scryfall and are recorded in `scryfall-oracle-8rack.json` (same record shape as
`logs/control-decks/scryfall-oracle.json`). Packages and order: `logs/control-decks/8rack-integration-plan.md`.

## Main deck: the 9 missing cards

| Card | # | Tier | Reuse | New work | Package |
|---|---|---|---|---|---|
| Pack Rat | 4 | 2 | Mycotyrant CDA (`pt_equals_creatures_you_control_subtypes`), P18 TapDiscardAbility (searched discard pin), `CreateTokenCopyOfCard` | `no_tap` repeatable activation (K block, source folded), `token_copy_self`; fix `CreatureSubtypeCount` for animated Mutavault; W3-OFF end-step / after-attackers activation | R8-G |
| The Rack | 4 | 2 / 3 (duel) | P26 EPU upkeep set (Curse of Thirst damage shape, fire sites, duel victim-process rule), Stuffy Doll's `chosen_player` | `etb_choose_opponent`, PKU walk for chosen-player sources, X = 3 - hand at resolution; duel: `kZoneHand`, CrossSideCard, FC-HAND | R8-D |
| Shrieking Affliction | 4 | 2 / 3 (duel) | same as The Rack | each-opponent PKU source, intervening-if (CR 603.4), life loss | R8-D |
| Liliana of the Veil | 4 | 3 | walker framework, Chandra Ablaze's discard-bearing +1, Sorin -7 target-player axis, Portal's opponent-chooses edict, P8 piles (`SeparationOptions`, `OpponentChooses`) | three loyalty effects; `OffersEdictSelfTarget` restriction; pile split pins priced | R8-F |
| Raven's Crime | 4 | 2 / 3 (duel) | retrace (Throes of Chaos), P20 target axis, Syphon Mind owner-choice body | `target_player_discards_owner_choice`; P20 post-pass for graveyard casts; ENGINE FIX retrace land as a searched axis | R8-B, R8-C |
| Ensnaring Bridge | 4 | 3 | P11 attack-lock chokepoints | per-creature hand-size attack static at every declaration; CanAttackFull audit; race clock; duel hand-count crossing + mid-turn sync | R8-E |
| Dismember | 3 | 2 | Phyrexian pips (own turn), `ShrinkCreatureUntilEot`, W3-OFF removal menu | `spell_target_minus_*` route; Phyrexian life variants in duel response Options | R8-H |
| Dakmor Salvage | 1 | 1 | dredge (searched draw replacement), enters-tapped land params | data only (verify dredge on a land; provider routing away from GodsProvider) | R8-0 |
| Wrench Mind | 2 | 2 / 3 (duel) | owner-choice body (R8-B) | "unless they discard an artifact card" alternative; `DiscardOwner` alt field | R8-B |

Already implemented (main deck): Thoughtseize, Inquisition of Kozilek (P20; goldfish works, **duel no-op until
R8-A**), Swamp, Mutavault (attacking only; **no duel block animation**), Urborg, Tomb of Yawgmoth (P15).

No deferrals. Nothing is Tier 4.

## Sideboard (not drafted: the engine never sideboards)

The engine reads a decklist's sideboard only as a Living Wish pool (`GoldFishRunner::DealWishPool`; there are no
games 2/3), so the sideboard is never played. Notes for when it is: **Surgical Extraction** implemented;
**Duress** Tier 1-2 (Inquisition's shape with a noncreature-nonland filter: a new `reveal_hand_choose_noncreature`
param); **Darkblast** Tier 2 (R8-H shrink with N = 1 + `dredge 3`; instant); **Leyline of the Void** Tier 3 (an
opening-hand "begin the game on the battlefield" mechanic -- none exists -- and an opponent-graveyard exile
replacement; graveyard hate is duel-only value).

## Hand-size dynamics (what the search needs to value them)

8 Rack wants OUR hand empty (Ensnaring Bridge's cap; Liliana's +1 costs nothing) and the OPPONENT's hand empty (The
Rack's 3 - hand damage, Shrieking Affliction's <= 1 threshold). For the search to see either:

* **Opponent hand count in our duel state** (`kZoneHand` via `ZoneReadsOf` for the P20 cards and the PKU triggers):
  today a duel side's state holds NO opponent hand, so discard spells are folded away and The Rack / Affliction would
  read the opponent as hellbent every turn (an over-valuation of up to 3 + 3 per turn).
* **The opponent model's own-choice discard** in our lookahead (not `hand[0]` of a sample) and a **keep-conditioned
  sample** of its hidden hand (USER: mulligans must be taken into account; revealed cards are already remembered).
* **Forecast hand counterfactuals** (FC-DISCARD) so a discard now is credited with the denied card, and a **per-turn
  hand count** in the forecast (FC-HAND) so the Rack / Affliction value on later rounds is right.
* **A leaf term beyond the horizon**: a recurring non-combat clock (Rack / Affliction at the current hand count) and
  the Bridge-filtered race; optionally a card-advantage term. `LeafScore` has none today.
* **Our hand count in the OPPONENT's process** for Bridge, updated after every response that spends a hand card.

## Open questions (defaults taken; nothing waits on them)

1. **Goldfish role of 8 Rack.** Against the passive opponent the lock pieces are near-dead (its hand stays ~7: it draws
   every turn and never casts), so the goldfish win turn measures only Pack Rat / Mutavault beats. Should 8 Rack get the
   goldfish-disabled marker like Enchanted Evening (`<Name>.modes.json`) and be measured in duels only? Default: draft
   it as control-mode only; the plan agent / USER decides the marker.
2. **`OffersEdictSelfTarget`** (Liliana -2 / -6 never target ourselves): a new lossy provider prune mirroring the
   existing `OffersDiscardSelfTarget`. Default: restrict to the opponent (self is dominated in this list);
   `MTG_UNPRUNED` re-opens. Needs USER agreement to stay.
3. **Liliana -6: the opponent's pile choice** reuses P8's opponent-choice model (integration plan Q12, adversarial W0
   default). Same question, one more consumer.
4. **Wrench Mind vs the passive goldfish opponent**: default rule "discard the artifact whenever it holds one".
5. **The retrace-land fix (R8-C) moves the Throes of Chaos deck** (a play change: GT churn, held-out A/B for the decks
   that move). It is a no-greedy violation fix, so default: do it.
