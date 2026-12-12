# Donate: keep buckets and control-spell prune

Status: Original bucket proposal dated 2026-12-09; updated with the measured
2026-12-12 defaults. The historical proposal text below records the decisions
that were tested; `analysis-Donate.md` contains the A/B and blind results.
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
| Thoughtseize | 4 | never (pruned) |
| Memory Lapse | 1 | never (pruned) |
| Innocent Blood | 2 | only while we control an Abyssal Persecutor |
| Toxic Deluge | 3 | only while we control an Abyssal Persecutor (already the Q5 default) |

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

## 3. Proposed bucket uses (original 2026-12-09 design)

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

**USER 2026-12-10 on points 1-5:** *"Seems reasonable"*. On point 2, the delve threshold (when a delve spell fills
bucket 5 instead of being fodder):

> Is that when we consider keeping th delve spells? They are better than the other cantrips if we can max delve and
> potentially a bit worse with only 4 or 5 cards to delve. That said, you can cast other cantrips and then the delve
> spell in the same turn. Your choice of 4 might be okay, given that.

- **Decision:** the threshold stays at 4, counting graveyard + cantrips in hand (+ fetches, section 9). Cantrips cast
  earlier in the same turn add to the graveyard before the delve spell.
- **Variant to measure; the default is unchanged:** *"better than the other cantrips if we can max delve."* When the
  delve count reaches the spell's maximum, rank the delve spell AHEAD of the cantrip bucket instead of after it. Dig
  Through Time is {6}{U}{U} and Treasure Cruise is {7}{U}, so "max delve" means generic fully paid, with only the
  coloured part left to pay.
- Measure it as one extra arm in the joint A/B, under the known-top blind. Report it to the USER before adopting:
  it reorders the USER's own buckets.

## USER ruling: put-back / take buckets (verbatim, 2026-12-10)

> "Yes, Brainstorm put-back and Dig Through Time would be best taking advantage of the discard buckets. We should test it
> non-clairvoyantly, though, and address any issues we run into."

So `MTG_DONATE_PUTBACK_BUCKETS` is USER-approved in principle; it goes default ON only after a NON-CLAIRVOYANT test (the
known-library-top blind, manifest `blind_salt`: only the unknown library positions are re-randomised, the seen top is
kept), paired against the same arm without it on top of the adopted prune + buckets, held-out seeds, d3 and d5, in ONE
pooled batch. Every game where the put-back / take choice looks wrong or comes out slower under the blind is read, the
bucket rule that caused it named and amended (amendments reported to the USER: the buckets are the USER's heuristic),
and re-measured. Default ON once better or equal under the blind, cheaper, and with no unexplained slower game.

## 7. Implementation (branch `donate-buckets`, 2026-12-09; all levers per-job `heurarm` slots)

| Lever | Default | What it does |
|---|---|---|
| `MTG_DONATE_CONTROL_PRUNE` | ON after ab2/rc1; `=0` restores offers | `DonateProvider::OffersCastNow`: Thoughtseize and Memory Lapse never offered; Innocent Blood only while we control an Abyssal Persecutor. Toxic Deluge keeps its existing unflagged rule. Never in human play or under `MTG_UNPRUNED`. |
| `MTG_DONATE_KEEP_BUCKETS` | OFF | `donatebuckets::DonateBucketRank` drives the cleanup discard's shed order, Ponder's default (keep in bucket order iff a looked card fills an open bucket, else shuffle) and Preordain's default (bucket fillers on top in bucket order, the rest bottomed). |
| `MTG_DONATE_BUCKET_RESTRICT` | ON under the buckets | The buckets RESTRICT: the cleanup discard is one candidate; Ponder's searched fan is the bucket disposition alone (`ReorderSingleCandidate`); Preordain's per-card verdicts and kept order are firm (`ScryVerdict` / `ScryKeptOrder`). `=0`: ordering only (the bucket pick is candidate 0 of every fan, all still searched). |
| `MTG_DONATE_PUTBACK_BUCKETS` | OFF (superseded by the two rows below) | Earlier combined ordering-only proposal for Brainstorm put-backs and Dig takes. The separate measured levers now provide their active rules. |
| `MTG_DONATE_BRAINSTORM_DISCARD`, `MTG_DONATE_BRAINSTORM_SINGLE` | ON after paired and blind checks | Rank Brainstorm put-backs by the same bucket model and search only the best ordered pair. Human and unpruned play see all pairs. |
| `MTG_DONATE_DIG_TWO_PAIRS` | ON after paired and blind checks | Rank Dig's distinct take pairs by the bucket model and search the first two. Human and unpruned play see all legal pairs. |
| `MTG_DONATE_KNOWN_TOP_FETCH`, `MTG_DONATE_BRAINSTORM_NEXT_DRAW` | ON after paired and blind checks | Preserve a non-clairvoyantly known useful top card when another suitable land is in hand; allow a fetch hold when no suitable nonfetch land exists; defer a nonfetch drop until after Brainstorm when an existing blue source pays for it. |
| `MTG_DONATE_FETCH_FIRST` | ON after paired d3/d5 A/B; `=0` restores hand order | Within a land bucket, rank held fetches before held nonfetch lands; a fetch contributes one expected graveyard card to the delve-fuel test. Inert while `MTG_DONATE_KEEP_BUCKETS=0`. |
| `MTG_DONATE_ILLUSIONS_PAY` | ON by USER ruling; `=0` offers decline | On our own Illusions upkeep, offer payment while affordable; an earlier Puca exchange avoids the obligation. Never restrict human play or `MTG_UNPRUNED`. |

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

The following was the original fetch proposal. The later known-top refinement
below supersedes its no-hold assumption.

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

**Later user refinement and current default (2026-12-11):** A fetch may be held
when there is no suitable nonfetch land and a useful top card is known without
clairvoyance. Crack it when its mana is needed or no awaited useful card
remains. Brainstorm or another cantrip can first replace the useful top with
junk, making the shuffle valuable. The provider implements this with
`LandPlayOffered` and `ConsiderFetchHold`; the PGO and blind checks in
`analysis-Donate.md` support the default-on search caps above.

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

## 8. Measurement ab2 (2026-12-10; pooled batch `ab2`, 2 threads, no profile)

Arms (per-job flags): A base; P prune; B buckets (restrict on); PB prune+buckets; PBO prune+buckets ordering-only
(`MTG_DONATE_BUCKET_RESTRICT=false`); PBT prune+buckets+put-back ordering. Shapes d3 b10 / d5 b20; train s2002 x10,
held-out s7007 x25. Complete (420/420 games), all games won:

| arm | ho d3 avg wt | ho d3 units (x A) | ho d5 avg wt | ho d5 units (x A) | tr d3 / d5 avg wt |
|---|---|---|---|---|---|
| A | 5.520 | 1.00 | 5.400 | 1.00 | 5.500 / 5.500 |
| P | 5.400 | 0.70 | 5.320 | 0.68 | 5.400 / 5.400 |
| B | 5.320 | 0.68 | 5.360 | 0.74 | 5.400 / 5.400 |
| PB | 5.400 | 0.52 | 5.320 | 0.51 | 5.500 / 5.500 |
| PBO | 5.400 | 0.75 | 5.240 | 0.75 | 5.500 / 5.500 |
| PBT | 5.280 | 0.49 | 5.240 | 0.46 | 5.500 / 5.500 |

The control prune P is adopted DEFAULT ON. Its only slower held-out game at normal budget, gi24, wins T6 versus
base T7 at 10x budget at both depths; no held-out game remains slower after recovery. This meets the USER's
adoption bar while cutting units about 30%. Bucket and put-back arms retain unresolved ho gi18 and tr gi0 losses;
the recovery/blind evidence and first divergent actions are in `logs/donate/buckets-status.md`.

The fresh known-top blind put-back test (`blind_putback.*`, seed 85008 x8, three
salts per hand, d3 b10 and d5 b20) compares bucket ordering to generic
ordering on top of prune, keep buckets, fetch-first, and ordering-only cantrip
choices. Bucket put-backs improve average win turn 7.292→6.792 at d3 and
7.000→6.625 at d5; units are 1.035x/0.940x. Six d3 and five d5 paired salts
are slower, including a traced T4 Brainstorm pair that changes Treasure Cruise
versus Thoughtseize on top. The lever remains DEFAULT OFF while those blind
losses and the d3 cost are addressed. The USER's put-back heuristic itself
has not been amended.

## 9. Sections 5 and 6: what was built (2026-12-10)

### Section 5 (fetch lands): the land-after-cantrip position ALREADY EXISTS; only the ranking was added

How the engine sequences the land drop against the casts in Donate's main 1 (checked before adding anything):
`LandOrderMatters` is false (no landfall, no scry watcher, no land-ability loss), so every LAND plan plays its land
first and no `land_slot` clone is made. But the no-land ("defer") family is enumerated beside the land plans
(`EnumeratePlansWithLandUncached`, `add_for_land("", "")`; Donate does not override `NoLandPlanDominated`,
`OffersLandDeferral` or `Main1PlanFoldLive`), and a Brainstorm / Ponder draw opens the hand-entry breakpoint whose
continuation re-solves the rest of the main with the drop still open. So "Brainstorm (drop open), then play the fetch
and crack it" is a searched line today, as is "land first, then Brainstorm"; neither is forced. Evidence: the PERF part 2
census saw the node-level children "(b,a)+fetch" under exactly this continuation (577,884 child dupes), and the unit test
"Donate section 5: the land drop AFTER Brainstorm / Ponder is already a searched position" pins the root half (each
cantrip offered both after a land and with the drop open). **So no new axis was added**: one would duplicate a line the
search already reaches (and the USER's "no fetch holding" stands: `ConsiderFetchHold` stays false).

What WAS added is the ranking half, `MTG_DONATE_FETCH_FIRST` (heurarm `DONATE_FETCH_FIRST`, under the buckets):
- a fetch land takes a land-bucket slot before a non-fetch land of the same group (hand cards still before looked
  ones, so a looked fetch never displaces a held land), and keys one above a non-fetch land in the same bucket, so a
  non-fetch land is shed first (cleanup discard, Brainstorm put-back under the put-back lever, Ponder / Preordain);
- a fetch in the pool counts toward the delve fuel test (graveyard + cantrips + fetches >= 4).
It is inert without `MTG_DONATE_KEEP_BUCKETS`.

### Section 6 (our own Illusions' cumulative upkeep): PAY only

The searched echo axis (cumulative upkeep rides it) offers, per new obligation, the provider's answer ("follow":
`PayEchoToKeep`, which pays a non-self-token permanent) and its inverse. A new provider RESTRICTION hook pair,
`DecisionProvider::EchoInvertRestrictLive` / `EchoInvertOffered`, is read at both fan sites (`AppendEchoAxisRange`, the
enumeration-time fan, and `EchoBoundaryPins`, the boundary fan) through `EchoInvertAllowedMask`, which maps each new
ordinal to its obligation (pending battlefield obligations in battlefield order, then the plan's echo casts) with its
age at that upkeep and the copies left in hand. "Follow" is never removed. Default: no restriction (every other deck
byte-identical).

Donate (`MTG_DONATE_ILLUSIONS_PAY`, heurarm `DONATE_ILLUSIONS_PAY`, DEFAULT ON): our Illusions is offered PAY only. The
USER's control-change exception needs no branch: both worlds resolve the Puca's Mischief upkeep exchange BEFORE the
echo obligations (TurnSolver's upkeep block / `GameEngine::UpkeepTail`), so an Illusions it moved owes nothing (CR
702.24a / 701.17a). An unaffordable cost still sacrifices. `MTG_DONATE_ILLUSIONS_DECLINE_FIRST` (DEFAULT OFF) is the
USER's fallback: decline stays offered at the FIRST upkeep (one age counter) while another Illusions is still in hand
after the plan. Never in human play (the axis is not live there) or under `MTG_UNPRUNED`.
