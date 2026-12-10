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

## 5. Implementation (branch `donate-buckets`, 2026-12-09; all levers per-job `heurarm` slots)

| Lever | Default | What it does |
|---|---|---|
| `MTG_DONATE_CONTROL_PRUNE` | OFF (pending the A/B; the USER has ruled to prune) | `DonateProvider::OffersCastNow`: Thoughtseize and Memory Lapse never offered; Innocent Blood only while we control an Abyssal Persecutor. Toxic Deluge keeps its existing unflagged rule. Never in human play or under `MTG_UNPRUNED`. |
| `MTG_DONATE_KEEP_BUCKETS` | OFF | `donatebuckets::DonateBucketRank` drives the cleanup discard's shed order, Ponder's default (keep in bucket order iff a looked card fills an open bucket, else shuffle) and Preordain's default (bucket fillers on top in bucket order, the rest bottomed). |
| `MTG_DONATE_BUCKET_RESTRICT` | ON under the buckets | The buckets RESTRICT: the cleanup discard is one candidate; Ponder's searched fan is the bucket disposition alone (`ReorderSingleCandidate`); Preordain's per-card verdicts and kept order are firm (`ScryVerdict` / `ScryKeptOrder`). `=0`: ordering only (the bucket pick is candidate 0 of every fan, all still searched). |
| `MTG_DONATE_PUTBACK_BUCKETS` | OFF (proposed, pending the USER) | Brainstorm's put-back ranking (read per card) and Dig Through Time's take ranking follow the buckets. Ordering only. With the buckets on and this off, the put-back stays on the generic shed order. |

Implementation notes:
- The pool is the hand plus (for a look) the looked cards; hand cards take a slot before looked ones, so a looked copy
  of a held piece is fodder. "Open bucket" for Ponder / Preordain means a slot left after the hand and the battlefield
  filled theirs.
- Puca's Mischief's "legal target" is read as: an opponent controls a nonland permanent.
- Preordain's firm verdict is judged per card (the hook sees one card), so two looked copies competing for ONE open slot
  both read "keep": the fan then holds the bucket pick and the keep-both twin. Rare, never a lost line.
- Fodder sub-order (shed first): dead spell, kill spell nothing needs, land beyond 5, unfuelled / second delve spell,
  a piece copy beyond its cap.

## 5. USER ruling: fetch lands (verbatim, 2026-12-09 ~22:30 UTC)

> Fetch lands would be preferable if handled right because they allow us to ditch unimportant cards we viewed with
> Brainstorm or Ponder and also are good Dredge fodder.

USER clarification (verbatim): *"Sorry yes, I meant delve."* ("Dredge fodder" = delve fodder.)

How this changes the draft (defaults in force until the USER corrects them):

- **Lands buckets (3 and 7):** fetch lands (Polluted Delta, Flooded Strand, Bloodstained Mire) rank ahead of other
  lands, so a non-fetch land is shed first. A fetch also counts toward the delve fuel test (it ends up in the graveyard).
- **"Handled right" = play the fetch AFTER Brainstorm or Ponder in the same turn, not a battlefield hold.** USER
  (verbatim): *"I don't think we need to hold fetches in this deck as there is no landfall. We just might want to play
  the land after brainstorm or ponder."* So fetches keep cracking as they are played (the root default
  `ConsiderFetchHold = false`, USER 2026-11-14, stays). What changes is the LAND DROP's position in the turn: today a
  base plan never places the land after its casts (Donate has no `LandOrderMatters`), so "Brainstorm, then play and
  crack the fetch to shuffle away the two put-back cards" exists only as a breakpoint continuation. For Donate the land
  drop's position becomes searched (before or after a Brainstorm/Ponder cast), offered only when the hand holds a fetch
  and a Brainstorm or Ponder that existing mana can cast. Playing the land first stays an option, so nothing becomes
  unfindable. Behind a flag, measured like the buckets; it adds search, so its cost against the 3x-Hinata gate is part
  of the report.
- **Brainstorm put-back with a fetch available:** the put-back ranking should prefer putting back the cards the
  shuffle will remove (the lowest buckets), which is the existing ranking; the hold is what makes them disappear.

## 6. USER ruling: our own Illusions' cumulative upkeep (verbatim, 2026-12-10 ~06:30 UTC)

> As a side note, we can heurisitically prune our payment. We need to pay it unless we can change control of it using
> something like Puca's Mischief.

USER clarification (verbatim): *"(change control of it before the sacrifice would happen that is)"* -- the test is
a control change that resolves BEFORE the cumulative-upkeep sacrifice would (in this deck: the Puca's Mischief upkeep
exchange ordered first); Donate, a sorcery, cannot do that.

USER rationale (verbatim): *"I mean realistically its true that you could just lose the 20 life, but that is always
going to be dominated by not playing it when we did in a goldfish scenario."* -> the USER classes the decline branch
as dominated; the prune ships default ON unless the measurement shows it worse. Edge cases the measurement covers:
the sacrificed Illusions is one more delve card, and declining frees {2}xN mana that turn.

USER follow-up (verbatim): *"Yeah, I don't expect it to matter much, but if the delve does matter at all I would at
least prune doing this with our only copy of Illusions and only consider it for the first turn."* -> if the
measurement shows the decline (delve-fuel) branch matters at all, keep it only when ANOTHER Illusions is still
available to us (hand) and only at its first upkeep (one age counter). Otherwise PAY-only as below.

Plan (DonateProvider restriction on the searched pay-or-sacrifice choice that cumulative upkeep rides, the echo
axis; never in human play or under `MTG_UNPRUNED`; flag, measured like the rest):

- Offer only PAY when we control the Illusions and can pay.
- Offer DECLINE too only when an upkeep control change can take the Illusions this upkeep (a Puca's Mischief exchange
  trigger whose options include it). Order the Puca's exchange first: once it has moved, declining sacrifices nothing
  (we cannot sacrifice a permanent we no longer control), and the opponent loses 20 at its own upkeep.
- When we cannot pay, it is sacrificed as before (no choice exists).
- Context: the echo axis measured as no cost driver (1.00x units, PERF part 2), so this is a quality/fidelity prune.

## 6. Measurement (IN PROGRESS, 2026-12-10; pooled batch `ab2`, 2 threads, no profile)

Arms (per-job flags): A base; P prune; B buckets (restrict on); PB prune+buckets; PBO prune+buckets ordering-only
(`MTG_DONATE_BUCKET_RESTRICT=false`); PBT prune+buckets+put-back ordering. Shapes d3 b10 / d5 b20; train s2002 x10,
held-out s7007 x25. Partial (404/420 games; PBT held-out d3 still running), all games won:

| arm | ho d3 avg wt | ho d3 units (x A) | ho d5 avg wt | ho d5 units (x A) | tr d3 / d5 avg wt |
|---|---|---|---|---|---|
| A | 5.520 | 1.00 | 5.400 | 1.00 | 5.500 / 5.500 |
| P | 5.400 | 0.70 | 5.320 | 0.68 | 5.400 / 5.400 |
| B | 5.320 | 0.68 | 5.360 | 0.74 | 5.400 / 5.400 |
| PB | 5.400 | 0.52 | 5.320 | 0.51 | 5.500 / 5.500 |
| PBO | 5.400 | 0.75 | 5.240 | 0.75 | 5.500 / 5.500 |
| PBT | (running) | | 5.240 | 0.46 | 5.500 / 5.500 |

Owed: the final table, the per-game faster/slower lists (`cmp.py <m.err> x`), and the recovery check on the slower games.
