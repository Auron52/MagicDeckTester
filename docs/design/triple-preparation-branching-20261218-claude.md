# Triple Triad: the preparation cross product (memory AND branching)

Owner: Claude session of 2026-12-18 (Triple+Coin takeover). Branch `wip/triple-prep-branching-20261218-claude`
(from b76b95801, the tutor tip the landing batch carries). Checkpoint for this work stream.

## USER direction (2026-12-18, verbatim)

> "4.3 GB is nowhere near the limit and the first few GB is expected. The real question is where the rest is coming from."
> "Are there heavy branches for Triple Triad? We might want to tackle those if so."
> "We especially need some good heuristics to cover our tutor branches. My experience is that often branching causes high memory usage, so what you said makes sense."
> "Though we should perhaps have a more general answer that handles this memory problem since we won't always be able to rely on heavy prunes in say 1v1 mode."
> "But, if anything, I'm just saying we should do both, because we need the additional prunes for performance reasons even if memory is under control."

> "For (a) not being byte identical is okay. However, I'm a bit leery of your comment about unlimited depth. I very much want any changes to retain the quality and use the budget effectively. This means that a high finite budget is going to the same as unlimited and a highish finite budget will explore most of the same lines. We don't want to cut any lines except those that are relatively low value and hence don't reduce the average to skip even under budgeted play. Also, I don't get why elf untaps are searched. Those should be treated as part of the mana engine and not searched."

> "Yes, fetch activations should also not be hitting us hard. In fact in this deck I would only consider holding if we have a topdeck setup that we don't want to disturb."
> "And fetch searches shouldn't be too difficult to prune either."
> "Although the fetch choices are not 100% obvious because there are 4 relevant colours. That said, they are usually not too difficult, since we only need 2 forests, 3 red, 2 blue and 1 white in the ideal situation. The forests are usually a priority up front. At the start landing Triple Triad and sometimes One with the Multiverse is the priority, so we would target whatever we are likely to drop first. If we have the option there we would also get white while doing so. Only rarely do we target blue for One with the Multiverse early. I more often find myself using an Enlightened Tutor with Triple Triad already out."
> "White is a good thing to get as the second priority or when we have the option to get it as well as the Red or occasionally Blue mana."
> "Forests are important up front, though, as we are heavily reliant on Green acceleration. So unless we already have the forests we need that is the place to start."
> "As a side note, the land enchantments should be stacked on a forest (preferably a stomping ground or the like) to get the best use of untaps."

Tutor prune questions (Q1-Q3, asked 2026-12-18 ~11:40 UTC):
> Q1 (fail-to-find when a legal target exists): "Yes, that sounds good. The find nothing option is worse than not casting except because of clairvoyance. Arguably you could say because of cards you know about on top, but this deck doesn't run Brainstorm or other cards that like to stick junk on top."
> Q2 (Enlightened with Triad held, not out -> the mana Aura that most advances Triad, plus One with the Multiverse): "That makes sense. One with the multiverse search is probably not great, though, unless you can cast it more easily than the Triple Triad."
> Q2 follow-up: "The ease of casting is more about colours than anything else. The bigger thing is that Triple Triad into Enlightened tutor for One with the Multiverse is an easier way to get out One with the Multiverse. That said, if you can actually cast one after the other (and start dropping threats instead of more enablers) I could see a use for having both in hand."
> "But most redundant search-to-top effects should just be used to drop something for free with Triple Triad."
> "I also just realized that the opponents have cards. I suppose those should be castable."
> "All that said, Enlightened Tutor is the weakest of the search-to-top effects. If we use it early, but have any other effects available (especially Congregation at Dawn) we don't need to retain it."
> "With Worldly Tutor it might still be helpful as one Emrakul will not lethal on its own and the One with the Multiverse can cash any Emrakul (or other tough eldrazi in hand) into a card on the field."
> "Yeah, it should always get something powerful that will end the game earlier if we can drop something for free. The whole creature list would be a poor choice."
> "I would skip Platinum Emperion unless nothing else is available."
> "No, that applies to the creature searching tutors. Enlightened Tutor should consider its only creature unless it has an Emrakul deployment from hand with One with the Multiverse kind of plan."
> "And, to be clear, if you have one with the Multiverse already out, you would probably want the Emperion as you can already cast something for free."
> "If you have no Triple Triad or One with the Multiverse you should get one."
> Congregation (Q3): "That's a good question on Congregation. I essentially always hold it, but I could see an argument in the situation where you know you can bring the engine online in the next couple of turns. Potentially you could even get an Arbor Elf to play next turn and enable it the turn after. So you obviously want emrakul to be dropped by Triad or One with the Multiverse. The question would be which other creatures you want in hand. If you are dropping One with the Multiverse (or have a plan to do so) extra Emrakuls are the obvious choice. If Triple Triad you would prefer something you can actually cast on the turn when Emrakul drops, to go for lethal."
> "So it would be a hold unless you have a setup in mind."
> On searching the package order: "We don't want to search it. That makes no sense. The Elf should always go first if we need it. If we don't need it don't get an elf."
> "The threats should always come later, unless we would draw them rather than Triad cast them into play. So Emrakul we need to be a bit careful that it ends up on top after we play triad. So really the "threat to draw" is the one we need to place correctly."
> "But with One with the Multiverse you can just spam Emrakuls after we believe it will be active." / "Because they are castable no matter where they are."
> "Naturally, you might still need the Elf first if we are casting One with the Multiverse and need the mana."
> "In the One with the Multiverse play we might even want to consider the 3-turn horizon. i.e. Draw Elf, Elf, Emrakul and play one with the multiverse."
> "Keep in mind it is not 2 mana short. It is two untaps short."

So: (A) a GENERAL memory fix that does not rely on prunes, and (B) provider tutor prunes for speed.

## Where the memory is (measured)

Standard1000 recipe (`mtg-analyze "Triple Triad.cod" --seed 2215001`, d5 b20 max_turns 8), 32 workers.
glibc: RSS 19 GB at 4 min, host swapping; MemReport pools held only ~154 MB.

jemalloc heap profile (`build/scratch/claude-triple/memprof-32w/`, `jeprof --inuse_space`), 10.2 GB live:
* 93% under `MainPreparationPlans` (via `EnumeratePlansWithLand`);
* 52% of the total inside rollouts (`SimulateToEnd -> RolloutPreCombatSolve -> SolveWithLookahead`), 38% in
  `ApplyPlanDirect -> RunNativeMainContinuation`; each nested level holds its own list.
* Top self sites: base enumeration emission (2.2 GB), vector insert/copy (3 GB), `PbLazyAppend` (0.9 GB).

It is not cache, fragmentation or a leak: it is live candidate lists.

## Why: the list is a SUM over preparation endpoints

`MainPreparationLive` holds in almost every Triple main phase: an untapped Arbor Elf (untap a land), an
uncracked fetch, or anything on the stack. `MainPreparationPlans` then DFS-explores every response script
(taps, Elf untaps, fetch cracks with target pins, tutor resolutions with target pins, spells), and at
EACH completed endpoint runs the full base enumeration, concatenating all of them into ONE candidate list:

    candidates(node) = U_e { script_e + p : p in base(board_e) }

Every nested search level does the same, so memory ~ depth x endpoints x |base|. Codex's ~20 storage
compactions (lazy fans, compact tutor runs, pooled prepared-action rows, shared prototypes) shrink the
bytes per plan; none changes the product, which is why each fixed one game and the next one failed.

`MTG_PREP_CENSUS=4` run (`build/scratch/claude-triple/prepcensus-32w/`, ~2 min, 32 games, stopped at 11 GB):
* 13,485 preparation calls with >200 DFS children; endpoints per call p50 33, p90 198, p99 1,597, max 8,475;
  1.44M endpoints in total, each one a full base enumeration.
* Endpoint scripts' last choice: Pass 1.37M, TutorResolve 884k, LandSearch 125k. DFS children: Pass 11.8M,
  Activation (Elf untap / fetch) 9.05M, TutorResolve 6.86M, LandSearch 2.0M, Spell 1.66M, Mana 0.85M.
* Lists over 100k: all at depth 1 (rollout solves), largest 1,006,822 candidates from 118 endpoints
  (~8.5k plans per endpoint); 4 of the 10 were built with the node's budget ALREADY EXHAUSTED.
* 9,190 of the calls are greedy (`Solve`, depth 0) rollout calls: those keep one plan per endpoint, so
  they cost CPU (the DFS) but little memory.

## (A) General fix: make preparation a search PLY, not a list prefix

Proposal: when preparation is live, the host's candidate list is the ENDPOINTS (plus the no-preparation
branch), not their union of base lists. Searching an endpoint = apply its script, then run the ordinary
main-phase search at `board_e` (same turn, same depth; preparation closed for that window), and drop
that list before the next endpoint. The endpoint's value is the best of its own search, so the node's
value at unlimited budget is max over endpoints of max over plans: the same set of lines, nothing
unfindable (USER budget rule). Memory per level becomes O(#endpoints + one endpoint's list), i.e.
depth x width instead of depth x width^2, at every budget including b0, and independent of any prune.
It is also the shape a 1v1 priority window needs: each priority decision is a node, never a prefix
fanned into the next node's list.

Second effect (performance): base enumeration then runs only for endpoints the budget actually
visits. Today every endpoint is enumerated even where the budget is already exhausted.

Costs and open design points:
* It changes budgeted play (endpoint order and the per-endpoint budget share decide what a finite budget
  reaches). Validate as a play change: smoke/regression GT accept plus a Triple held-out A/B, and the
  slower-game recovery at d8 b0. Endpoint ORDER is the lever: rank by a cheap static read of board_e
  (or by budget-staged waves, the sanctioned shape: wave 0 = no-preparation branch plus best-ranked
  endpoints). The search over endpoints is a real search, so no greedy pick is introduced.
* The executor follows the chosen endpoint's script and then RE-SOLVES at board_e (a real decision with
  its own budget), as breakpoints already do.
* Exact alternative considered and NOT recommended: keep the union list but hold each endpoint as a
  regenerable block (compact order keys + re-run base on access). Exact, but every whole-list
  consumer (several `PbLazyMaterialize` sites, the idle-pass appenders, ordering) would need auditing.
  It keeps the CPU cost of enumerating every endpoint and reproduces the per-case work Codex did.

## (B) Tutor prunes (provider, for speed)

Tutor menus inside the preparation DFS come from `GameEngine::UpkeepTutorResolutionOptions`, which is
`RankedTutorCandidates` (provider-pruned: `TripleTriadProvider::TutorCandidates`) or, for Congregation,
`OrderedTutorTopPackages`, plus a fail-to-find option for every typed search. The provider narrows only
a few states (Triad not held, enabler live, the Emrakul-X-Emrakul package); otherwise every legal name.
A per-(tutor, pin) census (`MTG_PREP_CENSUS>=1`, `TUTOR` lines, added on this branch) measures which
tutors and pins create the endpoints. Prune proposals follow from it and are a USER sign-off (deck policy).

### Tutor-pin census (MTG_PREP_CENSUS=1, `build/scratch/claude-triple/tutorcensus-32w/`, 32 games, ~3 min)

3,407,872 endpoints; 2,678,951 (79%) hold a tutor resolution. Per tutor (endpoints / DFS children):
* Congregation at Dawn 2,416,628 / 5,705,700. Emrakul-Elf-Emrakul alone 257,418; the EMPTY package 136,104;
  the long tail is ordered Elf/Satyr/Emrakul triples (10-18k each).
* Enlightened Tutor 1,008,709 / 1,989,709. FAIL-TO-FIND 433,959 (43% of its endpoints); Utopia Sprawl 185,931;
  Triple Triad 125,948; One with the Multiverse 116,602; Wild Growth 56,985; Overgrowth 45,879; Emperion 43,405.
* Worldly Tutor 174,346 / 659,339. Emrakul 59,420; FAIL-TO-FIND 56,212; Satyr 14,060; Elf 13,742.
Obvious first candidates (USER sign-off): fail-to-find for a tutor-to-top when a legal target exists;
Congregation ordered packages beyond the provider's current single package; mana-piece pins (Sprawl /
Wild Growth / Overgrowth / Elf / Satyr) when the mana is not needed.

### Arbor Elf untaps (USER: should be the mana engine's, not searched)
Census: Activation (Elf untap / fetch) 9.05M DFS children. WHY they are searched: the Triple integration
(192476787, 12-15) made `NativeUntapPreparationRequired` (SpellEffects.h) true for every untapper in a
`triad_rules_observable` game. That zeroes the payer's projection for Arbor Elf / Voyaging Satyr
(`EffectiveProducesFor`, `AddSourceToPool`, `UntapLandSourceDef` all return nothing), so their mana exists
only as literal preparation scripts (untap activation, host taps, banking pass) -- per host, per order.
Codex's reason (analysis-Triple Triad.md "Untappers -- confirmed gaps"): the legacy projection is printed
{G} + the best host's Aura bonus, so it misses host base colours (Elf on Breeding Pool = U), unenchanted
hosts, and Satyr's any-land target (cards.json gives Satyr `mana_requires_land_subtype: Forest`).
Fix direction: the payer owns untapper mana, exactly -- an untapper = one more tap of ONE legal host, host
recipe = base colours + Aura output (`UntapLandManaModesFor` / `LandManaModeRecipesFor` already exist), the
payer choosing the host. State-exact: tap host / untap / re-tap leaves the host's tapped flag as it was;
only the untapper taps. Then UntapLand leaves the PaymentOwned preparation menu and an untapped untapper
no longer makes `MainPreparationLive` true. Human play keeps the literal activation.

### Fetches (USER: crack unless a topdeck setup; targets prunable)
Default policy already cracks on play (`ConsiderFetchHold` false). What branches is the land-search
resolution: target x entry x shock pay. Provider rules to build from the USER's guidance above: hold only
with a known library top a shuffle would destroy; target order = Forests first (2), then the colour of the
first likely drop (Triple Triad: red, picking up white when a land offers both), blue rarely early.

## State / next (2026-12-18 ~11:30 UTC)

* [x] Census build + 32-worker census runs; (B) tutor data above.
* [x] f967ef752: Triple provider fetch hold (stacked top only), USER fetch target order (width 1, 2 when the
  top pick enters tapped), Aura stacking host (Jumbo shape). Flags MTG_TRIPLE_FETCH_HOLD_TOP /
  MTG_TRIPLE_FETCH_RANK / MTG_TRIPLE_AURA_STACK (default on).
* [x] Fetch A/B `build/scratch/claude-triple/fetchab/` (same binary f967ef752, arm off = the three flags 0;
  64 g, seed 2215001, d5 b20 T8, 32 threads, census on):

  | arm | avg win turn | unwon | wall | peak RSS | slow-game (>30 s) CPU | units in slow games |
  |---|---|---|---|---|---|---|
  | on  | 6.9375 | 17 | 2869 s | 10.4 GB | 16113 s | 143.8M |
  | off | 7.2031 | 20 | 1451 s | 11.2 GB | 10641 s | 89.7M |

  Better play, +51% CPU, concentrated in four games: gi54 (T5 both arms, 22.6M vs 1.2M units, 18x),
  gi36 (T5 vs T7, 17.8M vs 2.7M), gi5 (T8 vs T7, 17.9M vs 6.8M), gi21 (T5 vs T7, 31.0M vs 12.8M). Wall =
  the slowest single game (gi54 2819 s). The census also shows the opponent's Eladamri's Call cast through
  Triad (opponent cards confirmed castable).
* [x] Elf/Satyr untaps as exact payer-owned mana (subagent, `wip/triple-elf-payer-20261218`, 54e3e6216 +
  363dfea74; cherry-picked here): an untapper = one more tap of ONE legal host chosen by the payer (base colour
  + Aura + land-tap bonus from the same host; non-plain-land hosts get no credit); UntapLand out of the
  autonomous upkeep menu; an untapped untapper no longer makes `MainPreparationLive`; human/viewer keep the
  literal activation (`LiteralUntapModelActive`). Triad-only (every path needs the Triad flag). mtg-test
  5242/5242. 8-game smoke (seed 2215001, d5 b20 T8, 2 threads) before -> after: avg 6.25 (1 unwon) -> 6.125;
  wall 9:49 -> 4:33; peak 3.94 -> 2.36 GB; preparation children 15.33M -> 0.668M; Activation 4.42M -> 25k;
  TutorResolve 3.44M -> 154k. gi2 T5 -> T6 (Satyr no longer attacks for 1 on T3: attack choice, not payment).
* [x] (superseded) the tutor-only census was stopped; the combined binary was measured instead.
* [x] Quadratic intern walk (35a5eb61c, exact): the combined A/B's first arm stalled three times (>2 h, one
  core) in `PbPlanPrototypes::InternLast` (perf: InternLast 58%, memcmp 37%, Plan== 3%). Two guessed hash fixes
  (pin vectors; the scripts' tutor targets, 2e17a6624) did not clear it; `MTG_INTERN_DIAG` (new, default off)
  did: one bucket of 26,001 distinct same-byte prototypes differing only in `bounce_choice` / `bounce_group`,
  which `MaskedHash` (the put/bounce fold's hash) omits by design. The intern hash now mixes them and the other
  per-plan choice pins. Equality decides, so play is byte-identical (same per-game units before and after).
  OPEN: `UpkeepResponseScriptKeyOf` omits each choice's `action.tutor_target`, and it is used as an identity in
  the state key (CardOrigins.h) and `ActionFoldSig` -> two preparation lines differing only in a Congregation
  package can collide there. Fix = fold it into the key (moves play; validate as a play change).
* [x] Combined A/B (`build/scratch/claude-triple/diag/`, binary 35a5eb61c = fetch rules + tutor prunes +
  Congregation plan + Elf payer + intern fix; same recipe as fetchab; arm notutor = the six tutor flags 0):

  | arm | avg win turn | unwon | wall | peak RSS | prep children | tails (endpoint x base plans) | Mana | TutorResolve |
  |---|---|---|---|---|---|---|---|---|
  | fetchab on (earlier binary) | 6.9375 | 17 | 2869 s | 10.4 GB | ~94M | | | 16.7M |
  | all | 5.2969 | 3 | 767 s | 17.1 GB | 4.94M | 89.4M | 2.04M | 651K |
  | notutor | 5.6250 | 3 | 683 s | 14.2 GB | 3.22M | 166.7M | 113K | 1.55M |

  The tutor prunes buy 0.33 turns over notutor; the Elf payer + intern fix buy most of the rest. Slowest
  games (all): gi21 767 s (8.1M units), gi10 647 s, gi6 357 s. Peak RSS is the concern (17.1 GB, host 23 GB).
* [x] Mana-choice cut (wip/triple-aura-payer-20261218). MEASURED (temporary per-source census, 64 g, seed 2215001,
  d5 b20 T8): the 2.04M Mana children were NOT Aura'd Forests (locked Sprawl / Overgrowth hosts were already
  bankable): Vivid Creek (an opponent land played through Triad; charge-counter faces) 2,004,250 = 98%, all on one
  board shape (Emrakul on the stack, main 1); then lands refused because an OPPONENT's filter (Ferrous Lake) was on
  the battlefield (Stomping Ground 11,032, Remote Farm 7,241, Sacred Foundry 2,973, Breeding Pool 2,518, Jetmir's
  Garden 867, ...); Myriad Landscape ({C}) 7,074; Forbidden Orchard 3,200; pain lands / dorks / snow small.
  Change: (1) filters and Omnath block banking only when WE control them (Manabarbs still any controller);
  (2) counter-cost faces (Vivid charge, Remote Farm depletion) are payer-owned in the autonomous menu
  (NativePreparationLandPayerOwned) and banked exactly when doomed (Terastodon drain), never for a surviving land;
  (3) a land's sole face may be {C} or n > 1 units (literal, no flex). Literal untap model (human / test) keeps
  the old menu. Left searched: Forbidden Orchard (bank would gift a Spirit), pain lands, creatures, snow.
  8-game smoke: avg 5.500 -> 5.375 (gi3 T7 -> T6, the Ferrous Lake game), Mana children 25,659 -> 3,293
  (residual = Orchard 3,200 + 93 L20301 rows), prep children 862,007 -> 824,718, peak RSS 1.51 -> 1.51 GB.
* [ ] Census printer: `TOTAL TUTOR` labels print freed memory (dangling c_str); cosmetic.
* [x] Q1 implemented: `TutorFailToFindSearched` provider hook (DecisionProvider.h), applied in
  `CollectUpkeepResponses` under PaymentOwned (human / MTG_UNPRUNE=tutor bypass); Triple returns false under
  MTG_TRIPLE_TUTOR_NO_WHIFF (default on): drops "(decline search)" AND Congregation's empty package (same
  argument: a whiff is worse than not casting) whenever another pick exists.
* [x] Q2 implemented in `TripleTriadProvider::TutorCandidates` (MTG_TRIPLE_ET_HELD, default on): Triad held
  and not out -> Utopia Sprawl / Overgrowth / Wild Growth (legal ones, all searched) + One with the
  Multiverse only when (a) its COLOUR shortfall against AvailableManaPool is smaller than Triad's, or (b) Triad
  is castable now and One with the Multiverse's colours are covered with MV <= pool + 1 (back to back).
  Redundant-tutor follow-up: once Triad is castable the Auras are dropped; an empty list HOLDS the tutor
  (Triple `TutorNeedsCandidate` true under the same flag; the priority-window announcement path in
  TurnSolver now honours TutorNeedsCandidate too, single-target tutors, never human play). Not applied with
  One with the Multiverse out (Triad casts free there).
  The hold applies only when this is our LAST tutor-to-top effect (another Congregation / Worldly /
  Enlightened in hand, or our own on the stack besides this one, releases it).
* Worldly with Triad/OwtM out: Emrakul first (already, even with one out); no Emrakul left -> Kozilek /
  Ulamog / Terastodon (+ Emperion while no threat out) instead of the full list. MTG_TRIPLE_WORLDLY_ELDRAZI (default on).
* Same doctrine for Congregation with an enabler out: new hook `OrderedTutorTopCandidateFilter` (restriction
  only, validated against the legal census, human/unpruned bypass); Triple keeps Emrakul/Kozilek/Ulamog/
  Terastodon (+ Emperion while no threat out), every ordered package of those still searched. Same flag.
* Emperion last resort for the CREATURE tutors (MTG_TRIPLE_EMPERION_LAST, default on): Worldly -> Emperion only when no Emrakul/Kozilek/Ulamog/Terastodon is left;
  Congregation keeps Emperion only when no other threat copy remains.
* Enlightened with Triad out (MTG_TRIPLE_ET_EMPERION, default on): One with the Multiverse + Emperion; One
  with the Multiverse alone when an Emrakul/Kozilek/Ulamog in hand waits for it.
  One with the Multiverse already out -> Emperion alone. Neither enabler held nor out -> Triple Triad, plus One
  with the Multiverse when its colour shortfall is smaller (alone if no Triad is left). Same flag.
* Opponent cards: already castable. Every game deals the opponent a pool list (GoldFishRunner Deal);
  `ResolveTriadUpkeepTrigger` exiles every head's top and permits opposing cards with lower MV; the cast
  emitter offers every permitted exile card regardless of owner (TurnSolver ~49252). To confirm in a log.
* [x] Q3 Congregation before an enabler (MTG_TRIPLE_CONG_SETUP, default on): HOLD (new hook
  `OrderedTutorTopHold`, honoured on both emission paths) unless Triad / One with the Multiverse is in hand
  within one unit of reach (colour pips, or amount after the next land drop) and an Emrakul is left. Then ONE
  package (OrderedTutorTopSinglePackage), never an order search. Triad plan: D = our draws before Triad is
  cast (0 castable this turn after paying Congregation; 1 next turn; 2 with an Elf, which is draw one and
  summoning sick); positions 1..D drawn (Elf first if needed, then the threat to draw), Emrakul at D+1 (top
  right after Triad is cast), then one more castable threat drawn on the drop turn. Two plain draws (upkeep
  cast) -> hold until after the draw. One with the Multiverse plan: up to two
  mana pieces first (2 UNTAPS short of the best Forest host's yield,
  Auras included -> [Elf, Elf, Emrakul]), then Emrakuls. Threat to
  draw = strongest the drop turn pays (Kozilek > Ulamog > Terastodon > Emperion); none -> hold. Elf only
  when needed (Satyr if no Elf is left).
* [ ] (was) Tutor prune proposals to the USER (questions: Enlightened/Worldly fail-to-find with a legal target;
  Enlightened with Triad held but not out; Congregation with no enabler -- it enumerates every ordered
  package, e.g. all 6 orders of Emperion/Ulamog/Kozilek at ~700 endpoints each).
* [ ] (A) endpoint-as-ply design, after re-census with the prunes. Note: `RunNativeMainContinuation`
  (mid-plan re-solve after a cast opens native priority) nests another union list.
* [ ] Shock pay/tapped choice on fetch resolution still branches.
* [ ] Triple Triad is NOT in test/regression_cases.sh -- required (suite_gate) before its mulligan profile.
* Landing batch (separate): e90801dc2 squash on `wip/triple-coin-landing-squash-20261218-claude`; Release +
  unit build rc=0; full unit run PASS (unit_exit=0, `build/scratch/claude-triple/landing-unit.log`). Next:
  smoke under the lease, push_queue join/land, CI watch.

## Mana taps into the payer (2026-12-18, cherry-picked bf76fc68f -> 6308d5139)

Census of the 2.04M `Mana` preparation children (64 games, seed 2215001, d5 b20 T8): the Aura'd Forests
were already the payer's. 98% were an OPPONENT's Vivid Creek played through Triad (its charge-counter tap
made the payer refuse it; one board, Emrakul on the stack in main 1, 5 colours x 400,850). ~25k were an
opponent's Ferrous Lake, whose presence blocked payer ownership of every land we control. Rest: Myriad
Landscape 7k, Forbidden Orchard 3.2k, small pain/creature/snow rows.

Change (Triad only; human/viewer keep the literal model): a filter land / Omnath blocks payer ownership only
when WE control it (Manabarbs whoever controls it); counter-cost lands (Vivid, Remote Farm) are payer-owned
(`NativePreparationLandPayerOwned`), and Terastodon's drain taps one into the pool before it dies (exact: the
counters die with it); single-output lands (colourless only, or N of one colour) are fixed-output.

| 64 games | avg | unwon | wall | peak RSS | prep children | Mana children |
|---|---|---|---|---|---|---|
| before (ea9a10c3a) | 5.2969 | 3 | 12:42 | 16.8 GB | 4.94M | 2,043,134 |
| after (bf76fc68f) | 5.2500 | 2 | 13:09 | 16.3 GB | 2.92M | 9,118 |

Unit 5245/5245 (3 new). Jumbo Cactuar (no Triad) 4 games before == after (logs identical but for runId).
Peak memory is unchanged: that is (A)'s job (MTG_PREP_PLY, wip/triple-prep-ply-20261218).
Still searched: Forbidden Orchard (payer ownership would let Terastodon's drain tap it and give the
opponent a Spirit; needs a menu-only check), pain lands / mana creatures / snow / Aether Hub (side effects or
not payer-handled), 93 Jetmir's Garden / Breeding Pool rows refused for an extra output (unidentified).

## Forbidden Orchard and Fertile Ground into the payer (2026-12-18, wip/triple-orchard-payer-20261218)

USER ruling (2026-12-18, verbatim): *"Yes, orchard should definitely not be searched in goldfishing where it is
pure upside."*

Census (64 games, seed 2215001, d5 b20 T8, temporary per-land census as before): the 9,118 remaining `Mana`
preparation children were Forbidden Orchard 3,200 (an opponent's Orchard played through Triad, refused by name;
5 colour branches per preparation point), the "extra output" rows Jetmir's Garden 81 + Breeding Pool 12 (the host
carried Fertile Ground, whose "additional one mana of any color" output the bank refused), and the rest listed
below.

Change (`DescribeNativePreparationBank`, Triad only as before):
* **Orchard, goldfish only** (`GoldfishOrchardSpiritIsPureUpside()`): the Orchard is a plain any-colour land for the
  bank. It leaves the searched menu (`NativePreparationLandPayerOwned`), the untap pass banks it (Voyaging Satyr's
  tap-before-untap) and Terastodon's drain banks it before it dies. The bank IS the literal tap
  (`ApplyEnginePreTap`), so the Spirit trigger resolves once per tap, exactly as for every committed tap. That is
  exact in the goldfish: the opponent never blocks, attacks or acts, and every card reading its creatures gains from
  one more (the dominance `PerformOrchardLastPriorityTaps` already rests on), so tapping before an untap / a
  destruction weakly dominates not tapping, and an unspent banked unit costs nothing.
* **Fertile Ground's extra unit**: an extra output that is "one mana of any colour" (`choose_color_mask == 0x1f`)
  and identical for every face is credited by the literal tap as `wild` (LandAuraAddToPoolOfLand, no pick), which
  is the any-colour unit the payer spends. The colour is allocation, not a branch. A restricted or face-tied choice
  (Extraplanar Lens) still refuses.

**OWED where the opponent PLAYS (1v1 / control mode, `feature/control-mode`, signal `duelhook::t_orchard_tap`).**
There the Spirit has a price, so keep today's behaviour (Orchard refused, searched as explicit taps) until the
exact version exists: bank the Orchard unit with a deferred trigger that resolves the Spirit only when (and once
per tap that) the banked unit is actually spent -- the pool would carry a count of pending Orchard units, settled
when its `wild` units are spent (Orchard units last, since equal units are interchangeable) and dropped unspent at
the pool's emptying. A duel merge must make `GoldfishOrchardSpiritIsPureUpside()` return `!duelhook::t_orchard_tap`.

| 64 games (census binaries both arms) | avg | unwon | wall | user CPU | peak RSS | prep children | Mana children |
|---|---|---|---|---|---|---|---|
| before (5993b4984) | 5.2500 | 2 (gi24, gi39) | 12:56 | 4,139 s | 16.7 GB | 2,922,845 | 9,118 |
| after | 5.2500 | 2 (gi24, gi39) | 12:31 | 3,955 s | 16.9 GB | 2,939,019 | 5,825 |

Every game's win turn is identical. Units are identical in every slow game except gi6 (3,715,240 -> 3,684,275) and
gi10 (768,778 -> 767,186), both fewer; no game got slower in units (wall moved within noise: gi1 +5 s, gi6 +7 s,
gi19 +3 s, all at equal or fewer units). Prep children +0.6% elsewhere: the freed budget is spent on Pass / Spell /
Tutor children at the same boards (budget-ms 20). 8-game smoke (Orchard part only): Mana 3,293 -> 93.

Still searched, with the reason: Ornithopter of Paradise 2,425 / Faeburrow Elder 885 / Birds 100 (creature mana:
summoning sickness and combat use), City of Brass 1,870 / Yavimaya Coast 108 / Fiery Islet 12 / Brushland 6 (pain:
our life is a real cost -- City of Brass on every tap, the painlands on a coloured tap), Snow-Covered Island 383 (snow units),
Secluded Courtyard 30 (creature-only colour), Mind Stone 6 (nonland).
Unit tests 5248/5248 (2 Orchard tests, Fertile Ground test replacing the old refusal assertion).
