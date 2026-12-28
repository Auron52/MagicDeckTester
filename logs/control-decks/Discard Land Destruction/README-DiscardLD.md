# Discard Land Destruction: card research (Stage 2) and implementation, 2026-12-28

Deck: `decks/Discard Land Destruction/Discard Land Destruction.cod` (USER list, copied from `wip/new-decks-20261228`).
Branch `wip/ctl-discardld` (base origin/feature/control-mode 964e04b20). Oracle text of the nine missing cards fetched
from Scryfall on 2026-12-28 (generic client). One draft per card in this directory; `draft-index-entries.json` holds
this deck's rows for `logs/control-decks/draft-index.json` (kept separate so it does not collide with the 8 Rack
branch, which commits the whole index; the integrator appends these rows).

Ledger (deck plan, routing, provider drafts, matchups, gaps): `docs/design/analysis-Discard Land Destruction.md`.
USER questions: `docs/design/control-decks-user-questions.md`, section "Discard Land Destruction" (DLD-0 .. DLD-7).

## The nine missing cards

| Card | # | Tier | Reuse | New work | Impl. branch |
|---|---|---|---|---|---|
| Sinkhole | 4 | 1 | P1a typed destroy-target route (Stone Rain) | data only | -a |
| Rain of Tears | 1 | 1 | same | data only | -a |
| Rancid Earth | 4 | 2 | P1a route + `PerformDamageEachCreatureAndPlayer` (Pyrohemia) | `destroy_target_threshold_damage_each` rider; graveyard-size search-key bit `GyR_SelfSize`; sweeper lists | -a |
| Helldozer | 2 | 2 | Strip Mine's P1b destroy-land activation family | `PermAbilityMode::TapDestroyLand` (mana cost, {T}, untap if nonbasic, re-search after untap); off-turn activation (plus Strip Mine / Wasteland off-turn) | -a |
| Victim of Night | 2 | 1-2 | Go for the Throat / Rend Flesh route | `destroy_target_non_subtype` widened to a list | -a |
| Hypnotic Specter | 4 | 2 | combat-damage-to-player hook; Hymn's random resolver | `damage_to_opp_discard_random`; `oppdiscard::ResolveTriggeredRandomDiscard` | -b |
| Tourach, Dread Cantor | 4 | 2-3 | "(Kicked)" face; random resolver | kicked ETB discard 2; `FireOpponentDiscardWatchers` in `DiscardCardFromHand` (+ cleanup, 2HG, duel crossing); protection from white in blocking / combat damage / O-Ring / Parallax Wave targeting | -b (+ Wave fix on the integration branch) |
| Liliana Vess | 2 | 3 | walker framework; Syphon Mind owner-choice body; tutor; reanimate pieces | `target_player_discards_owner_choice` (`oppdiscard::OwnerChoiceDiscard`, R8-B shape); -2 hidden tutor to top; -8 mass reanimate | -c |
| Consuming Vapors | 1 | 3 | Portal to Phyrexia's opponent-chooses sacrifice; suspend's upkeep cast stream | `target_player_sacrifices_creature` (R8-F shape) + `OffersEdictSelfTarget`; LKI toughness life gain; REBOUND (new) | -d |

Already implemented: Hymn to Tourach, Mind Twist, Go for the Throat, Dark Ritual, Phyrexian Arena, Dimir Aqueduct,
Strip Mine, Swamp. Nothing is Tier 4; nothing deferred.

## Duel no-ops until the hidden-hand route lands (`origin/wip/duel-hiddenhand`)

Every discard effect of the deck (4 Hymn, Mind Twist, 4 Specter, Tourach's kicked ETB, Liliana +1) acts on the
opponent's HAND, which a duel side's state does not hold today. The cards are registered with
`oppdiscard::IsOpponentDiscardCard` (Specter's and Tourach's params and the loyalty discards), so that route's
`ZoneReadsOf` hand bit picks them up with no further change. Until then: Hymn / Mind Twist are folded away (empty
target hand), Specter's trigger and Tourach's ETB discard nothing, Tourach's kicked cast is folded (empty hand), and
Liliana's +1 gains loyalty only. Land destruction IS live in the duel (W3-LDF land counterfactuals are merged).

## Shared with other decks

- Owner-choice discard (`target_player_discards_owner_choice`) and the targeted edict (`target_player_sacrifices_creature`,
  `OffersEdictSelfTarget`): same names / shapes as 8 Rack's R8-B / R8-F drafts (`wip/ctl-8rack-cards`), so either
  implementation can win the merge.
- `IsOpponentDiscardCard`: extended here (loyalty discards incl. Liliana of the Veil's `each_player_discards`, Specter,
  Tourach); the hidden-hand branch reads it.
- Protection-from-white fixes move Auriok Champion / Goblin Piledriver / Progenitus decks in duels only.
- `OpponentProfile::hand_disruption` fix (counts discard cards): EE's land-drop exception now fires against Swamps,
  Crucible, Esper Curse Control, Reduce Cost Sorceries and this deck.
