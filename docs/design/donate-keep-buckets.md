# Donate: keep buckets and control-spell prune (DRAFT for the USER)

Status: DRAFT, 2026-12-09. Built behind flags and measured before any default changes.
Deck: `decks/Donate/Donate.cod`. Ledger: `docs/design/analysis-Donate.md`.

## USER ruling (verbatim, 2026-12-09 ~22:10 UTC)

> We can heuristically prune a lot of the control spells in donate, though Toxic Deluge and Innocent Blood should be
> available when we have an Abyssal Persecutor out. For Ponder and Preordain we should make a discard heuristic and
> then use what we keep there to inform it. The Heuristic is pretty simple: Keep Illusions of Grandeur (Abyssal
> Persecutor backup) + Donate (Puca's Mischief backup if the opponent has targets), lands to get to 5 followed by
> cantrips. For the cantrips keeping one delve spell is a good idea as long as we can drop a number of spells.
> Arguably we could keep a kill spell as well if we are relying on or have an Abyssal Persecutor out. So with the
> cantrips we would attempt to have the discussed cards in hand, particularly trying to get Illusions. If we are
> lacking in these pieces we would prioritize cantrips over lands beyond the next 2, since we are highly likely to draw
> them later.

## 1. Control-spell prune (DonateProvider restriction; never in human play or under `MTG_UNPRUNED`)

| Card | Copies | Cast offered when |
|---|---|---|
| Thoughtseize | 2 | never (pruned) |
| Memory Lapse | 1 | never (pruned) |
| Innocent Blood | 3 | only while we control an Abyssal Persecutor |
| Toxic Deluge | 1 | only while we control an Abyssal Persecutor (already the Q5 default) |

## 2. Keep buckets (role slots, caps count the battlefield; fodder = anything that fills no bucket)

Priority from highest; a card fills the first open slot it qualifies for.

| # | Bucket | Cap | Fills it | Substitute when the primary is missing |
|---|---|---|---|---|
| 1 | Win piece | 1 (an Illusions we control counts) | Illusions of Grandeur | Abyssal Persecutor |
| 2 | Exchange piece | 1 | Donate | Puca's Mischief, only if the opponent has a legal target |
| 3 | Lands, first part | up to (lands on battlefield + 2), max 5 | any land | -- |
| 4 | Cantrips | no cap | Brainstorm, Ponder, Preordain, Gitaxian Probe | -- |
| 5 | Delve | 1 | Dig Through Time / Treasure Cruise, when enough cards can be delved | -- |
| 6 | Kill spell | 1 | Innocent Blood / Toxic Deluge, only if we control a Persecutor or Persecutor holds bucket 1 | -- |
| 7 | Lands, rest | up to 5 total | any land | -- |

- **Lands vs cantrips:** when buckets 1 and 2 are both filled, lands up to 5 rank as one bucket ahead of cantrips
  (bucket 7 merges into bucket 3). When either piece is missing (Illusions above all), cantrips rank ahead of lands
  beyond the next 2, which is the order in the table.
- **Fodder** (shed first): Thoughtseize, Memory Lapse, copies beyond a cap, a kill spell without a Persecutor, a
  second delve spell, lands beyond 5.

## 3. Where the buckets are used

- Cleanup discard: shed fodder first, then the lowest bucket.
- Ponder: keep the top three in bucket order if any fills an open bucket; otherwise shuffle.
- Preordain: keep on top the cards that fill an open bucket (in bucket order); bottom the rest.
- Proposed, pending the USER: Brainstorm put-back ranking and Dig Through Time's take ranking.
- Shape: a provider ORDER/RESTRICTION, flag default OFF, measured on held-out seeds (avg win turn, units, wall).

## 4. Interpretation choices (defaults in force; the USER may correct any)

1. "X (Y backup)" read as: keep X; Y stands in for X only when no X is in hand or on the battlefield.
2. "As long as we can drop a number of spells" read as: graveyard + cantrips in hand >= 4 (Dig at 4 mana or less).
3. Order within the cantrip bucket: Brainstorm, Ponder, Preordain, Gitaxian Probe.
4. Thoughtseize is pruned even as a self-discard for delve fuel.
5. Lands are not split by colour or by Dimir Aqueduct vs basics.
