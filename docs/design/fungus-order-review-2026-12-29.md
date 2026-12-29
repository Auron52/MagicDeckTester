# Fungus v3 cast order: review draft

Status: **unreviewed, unimplemented, unvalidated**. This supersedes the
2026-10-14 draft, which describes the retired Fungus v1 list. It covers the
current `decks/Fungus/Fungus.cod` main deck (v3, adopted 2026-10-16) and
the two cast faces available from Brightcap Badger. The existing provider
has no deck-specific `CastOrderRank` or `ArrangeCastOrder` hook.

The earlier USER direction in `fungus-second-main-and-devour.md` puts
Wild Growth's mana first, then Doubling Season before token and counter
events, Beastmaster Ascension before combat, Sporecrown before combat,
and spore-to-Saproling activations after Season. That document used a
deck with Mycoloth; v3 has no Mycoloth and has several new payoffs.

## Proposed preferred order

Each row is a distinct priority. The land drop and all mana abilities
(Sol Ring's tap, Myconid's tap, Utopia Mycon's sacrifice, and Badger's
granted tap) remain payment decisions, outside this cast list. The
ability rows are non-mana activations, after casts but before combat when
their tokens can attack under Crossroads. Copies of a card share its row.

| priority | cast or non-mana activation | purpose |
|---:|---|---|
| 0 | Wild Growth | Mana for later casts; choose its host separately. |
| 10 | Sol Ring | Colourless mana for later generic costs. |
| 20 | Concordant Crossroads | Haste for creatures cast in this line; delay it when none can use haste this turn. |
| 30 | Doubling Season | Double later token creation, Burst's entry counters, and Ascension counters. |
| 40 | Beastmaster Ascension | Must be present when attackers are declared. |
| 50 | Sporecrown Thallid | Anthem for the ensuing combat. |
| 60 | Brightcap Badger creature face | Its mana grant can fund later casts from Fungus and Saprolings. Season also doubles its end-step token. |
| 70 | Shroofus Sproutsire | Combat-damage token trigger needs to be present before combat. |
| 80 | Undercellar Myconid | Season doubles its entry Saproling; Crossroads or Badger can make the new body produce mana. |
| 90 | Utopia Mycon | One-mana body; its sacrifice-for-mana is handled by the payer. |
| 100 | Thallid | One-mana body and future spore source. |
| 110 | Saproling Burst | Season doubles its seven entry fade counters; its token activations trail casts. |
| 120 | Saproling Migration, without kicker | Season doubles the two tokens. |
| 130 | Fungus Frolic, Brightcap Badger's adventure face | Season doubles the two tokens; the Badger can be cast later from exile. |
| 140 | Saproling Migration, kicked | Larger token sink after setup when its {5}{G} is payable. |
| 200 | Utopia Mycon, remove three spore counters for a Saproling | Token event after Season. |
| 210 | Thallid, remove three spore counters for a Saproling | Token event after Season. |
| 220 | Saproling Burst, remove a fade counter for a Saproling | Token event after Season; before combat if haste makes the token an attacker. |

The order of priorities 60–140, the relative position of the three
token activations, and the placement of the adventure face are **new
proposals**, not part of the earlier USER review. The table names every
nonland main-deck card and every available non-mana activation. The
kicked Migration and the Badger adventure are distinct cast variants,
not extra deck cards.

## Payment and timing fallbacks to review

1. Try the preferred order only if the whole line is payable. The
   mana engine may still choose which source pays each pip; no payment
   branch is added by this list.
2. If no creature can tap or attack this turn, place Crossroads after the
   useful setup casts. Sol Ring may move ahead of Wild Growth when the
   chosen land-Aura host or land-play timing makes that order payable;
   its {C}{C} never pays Wild Growth's {G}.
3. If Season-first makes the line unaffordable, move only sources that
   actually add usable mana this turn ahead of it: Badger when existing
   Fungus/Saprolings can tap; Crossroads before newly cast Myconid or
   other mana-granted bodies; then the cheapest enabling body or token
   source needed for that grant. This loses some doubled events but keeps
   the cast line payable. Try the smallest such move first.
4. If the line remains unaffordable, use the engine's existing comparator
   order and report any dropped cast. This fallback, including its CPU
   cost, must be reviewed along with the preferred list.

The existing search chooses whether a kicked Migration, adventure,
spore pop, or Burst activation belongs in the plan. This proposal only
orders actions already selected. It does not alter the user-approved
deck list or the order of mana-source taps.

## Validation required before adoption

Implement behind a Fungus-only per-job arm with the default OFF. Check
focused cases for (a) Wild Growth/Sol Ring affordability, (b) Season
before Burst counters and token spells, (c) the Badger/Crossroads mana
fallback, and (d) token activations before combat. Compare held-out
standard and 2HG games, work and CPU against the shipped provider;
replay every slower searched game at depth 8 with unlimited budget and
check non-clairvoyant cases. Then present the exact table and fallbacks
with the results for USER review. No default changes before that review.


## Current-list name audit (2026-12-29)

The current main-deck land names covered by the land-drop row are **Forest**, **Hickory Woodlot**, **Ancient Tomb**. The land drop and each land activation remain separate actions under the existing deck rules.
