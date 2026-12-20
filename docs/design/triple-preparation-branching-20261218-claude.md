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

### (A) implementation plan (2026-12-18, branch `wip/triple-prep-ply-20261218`, flag `MTG_PREP_PLY`, default OFF)

Settled after reading the code:
* **Emission (`MainPreparationPlans`).** The root's own no-preparation list (empty-stack root) is emitted
  first and unchanged, so "do nothing more" and every ordinary plan stay listed. Each surviving endpoint
  (after the DFS, the unspent-tap / mana-run / pool-dominance folds and the emit cut, all unchanged)
  becomes ONE stub plan: `main_preparation = script_e`, no actions, `land_decided`, and
  `prep_ply_depth = the enumerating host's remaining depth` (new int8 in Plan's tail padding; >0 marks a
  stub). Terminal endpoints (a script that wins or loses) keep their old terminal plan. Only searched
  hosts get stubs: `greedywindow::t_depth > 0`, `t_main_continuation` live, not while a breakpoint
  continuation list is being built (`g_bp_enum_depth > 0`: those plans are applied by
  `apply_continuation_plan`, which has no stub hook yet), and not from the greedy `Solve` (depth <= 0,
  the permitted horizon policy, which already keeps one plan per endpoint).
* **Cheap read for ORDER only.** Each endpoint's base list is enumerated once, transiently, and the stub
  takes `value` / `wins_this_turn` of that list's first plan under `MoveOrderLess` (the order the hosts
  already sort by), then the list is dropped. FSLine hosts therefore place a stub where its best plan
  sorted in the old union; SolveWithLookahead keeps emission order (as before). Memory per call becomes
  O(one endpoint's list), not the sum.
* **Evaluation (`ApplyPlanDirect`).** A stub is applied as: discard the armed pre-plan share; on a copy,
  apply `script_e`; run `SolveWithLookahead` at `board_e` with preparation CLOSED for that window
  (`PrepClosedScope`: `EnumeratePlansWithLand` / `EnumeratePlansM2Memoized` return the base list for
  exactly that board+phase key, as the old endpoint enumeration did); then apply the merged plan
  `script_e + chosen` through the ordinary `ApplyPlanDirect` -- byte-for-byte the apply path the old
  union's entry took. Nested depth = `min(stub.prep_ply_depth, current host pass depth)`, so pass k of a
  SolveWithLookahead host evaluates a stub at the same fidelity it scores its own candidates (k+1), and a
  stub returned to a rollout is evaluated at the depth of the host that chose it. Breakpoint report
  channels are cleared after a stub apply (the nested search already fanned the endpoint's breakpoints;
  the host must not make bp variants of a stub).
* **`RunNativeMainContinuation`** (mid-plan priority, stack non-empty, no root list) gets the same
  treatment: a returned stub is resolved by a closed nested solve on a copy, and the merged plan is
  handed to the existing `apply` callback.
* **Executor:** unchanged. It already commits only the FIRST choice of a chosen script
  (`MainPreparationRestart`) and re-solves on the actual board, so a chosen stub plays out as before.
* **Unlimited budget:** the candidate set of a node is base(root) + {stubs}; a stub's value is the best
  of the full search of base(board_e) at the same depth, i.e. max over endpoints of max over plans --
  the same lines. Finite budget: the root list is scored first, then stubs in the old order; a stub's
  nested search spends the shared decision budget like the old in-list entries did.
* **Known differences / forks (USER-visible):** (1) the nested evaluator is SolveWithLookahead even under
  an FSLine host (the `RunNativeMainContinuation` precedent); (2) the host's branch-and-bound cutoff is
  not passed into the nested search; (3) the endpoint base is enumerated twice when the stub is scored
  (cheap read + nested root). None changes what is findable at an unlimited budget.

### (A) results (2026-12-18, binary d79e53d4e + test-only change, `build/scratch/prepply/`)

Compiled clean (sizeof(Plan) pin unchanged). `mtg-test` 5245/5245 with `MTG_PREP_PLY` unset and with `=1`.
The three "prep ply:" cases pass; the unlimited-budget case now also asserts that the fixture's kill needs the
preparation (Thalia-taxed Bolt via the Satyr's Foundry untap), so the stub path is what finds it. 8-game smoke
(flag on, seed 2215001, d5 b20 T8, 2 threads): no logic_error, avg 5.50, 6:49, peak 1.43 GB.

A/B, both arms in one heavy.lock slot, same binary, 64 g, seed 2215001, d5 b20 T8, 32 threads, census on:

| arm | avg win turn | unwon | wall | peak RSS | listed tails (endpoint plans) | stubs / stub searches | prep children | base calls |
|---|---|---|---|---|---|---|---|---|
| off (`MTG_PREP_PLY=0`) | 5.2969 | 3 (gi 24, 39, 63) | 779 s | 16.98 GB | 89.37M | 0 / 0 | 4.94M | 925K |
| on  (`MTG_PREP_PLY=1`) | 5.2969 | 3 (gi 24, 39, 63) | 758 s | 14.84 GB | 0.63M | 568K / 646K | 3.17M | 610K |

* The off arm reproduces the combined A/B's "all" row exactly (5.2969, same unwon).
* **Per game: all 61 won games win on the same turn in both arms.** No game is slower, so the d8 b0 recovery
  check has nothing to recover. Internals did move (units per game differ, e.g. gi21 8.07M -> 9.75M,
  gi52 1.01M -> 1.57M, gi6 3.72M -> 2.40M, gi18 4.36M -> 3.16M). Slow-game (>30 s) CPU 3945 s -> 3703 s.
* **Memory:** the listed preparation union fell 142x (89.4M -> 0.63M entries), but peak RSS fell only
  2.1 GB (-13%). So the union was no longer the dominant peak-RSS holder on this binary: most of the
  remaining ~14.8 GB is elsewhere (next step: per-game RSS / heap profile of the slowest games gi21, gi10).
* Default stays OFF in the code. Recommendation: ON. At an unlimited budget it finds the same lines (see the
  plan above), and on this sample it is outcome-identical with less memory and wall time. Flipping it is a
  play change: accept smoke/regression GT for Triple.

### (A) memory: where the remaining ~14.8 GB peak goes (2026-12-19, flag ON)

Instruments (scratch `build/scratch/prepply/mem/`): single-game repros at 1 thread with RSS sampled every 2 s;
the 64-game batch with jemalloc preloaded (RSS sampled); the same batch on the Profile binary with a jemalloc heap
profile dumped at every new peak (`prof_gdump`, 1 MB sampling), read with `jeprof`; `MTG_AXIS_TRACE=250000` on gi10
and gi21.

* **It is a concurrent spike, not the tail, not caches, not the allocator.** The batch peak comes at ~140-200 s, while
  most of the 32 games are in flight. The rest of the run sits at 2-4 GB and the tail at 1.6 GB. jemalloc peaks at
  15.0 GB against glibc's 14.8 GB, so retained free memory is not the cause.
* **Single games:** gi21 peaks at 3.57 GB and gi10 at 3.91 GB (1 thread). Each peak is a spike of a few seconds over
  a 0.4-1.3 GB baseline, and RSS drops back as soon as one candidate list is freed.
* **Holders at the batch peak** (jemalloc live total 15.05 GB; inclusive bytes):

  | holder | bytes | bounded? |
  |---|---|---|
  | `AppendSubdecisionAxes` axis clones (Plan member copies 4.29 GB + list growth/realloc 3.82 GB) | 8.16 GB | no: scales with the list |
  | core enumeration lists (`EnumeratePlansWithLandUncachedBody` copies 1.85 GB, `EnumeratePlansCoreOnBoard` reserve 1.18 GB, emplace 0.62 GB) | ~3.7 GB | no |
  | preparation prepared-action prototypes (`PbLazyCompactPreparedActions` / `PbPlanPrototypes::push_back`) | 2.04 GB | no |
  | TT, FSL pool, plan cache, tier-1/2, memos, interning | < 0.5 GB | yes (MemBudget) |

  86% of the peak sits under `MainPreparationPlans` -> base enumeration. That is mostly the stubs' cheap ORDER read,
  which enumerates each endpoint's base list in turn, plus the nested stub roots. Each one is a single board's list.
* **The big lists** (`MTG_AXIS_TRACE`) are 260K-475K plans at turn-6/8 boards with up to 9-10 actions per plan:
  One with the Multiverse x2 plus three Triple Triads, or Triad-stolen permanents (Emiel the Blessed, Kitchen, a Clue).
  On the turn-8 tutor boards 236K of 357K plans are tutor-axis clones (`tutor_choice`). The 475K turn-6 list has no
  tutor clones: it is the core cast/activation enumeration itself.
* **Ruled out:** the legend-keep turn twin. A fetchland plus an Ulamog paired as an "entry route", but that twin is
  rarely live in Triple. Scoping land-only routes to legendary lands (`MTG_LEGEND_KEEP_LAND_ROUTE_SCOPE`, a sound
  identity fold, committed separately) left the peak at 14.97 GB and every game's turn unchanged.

**Proposed fix (not implemented; exact, budget-independent):** build axis clones as LAZY FANS when they are created,
not as materialised plans. `PbLazyLayout` already holds a tutor run as one prototype plus a pin list
(`kFanTutorRun`). But `PbLazyCompactTutorRuns` runs only after every axis has cloned the materialised list ("compress
only FINAL tutor clones"), so the transient peak still holds every clone. Emitting the tutor axis (and the other
pin-only axes) as fans at the source keeps the list identical through `CandSeq`, checked by
`MTG_PB_LAZY_CANDS_VERIFY`, and cuts no line. Every later axis must then treat a fan prototype the way the legend
twin and the soulbond twins already do. Second target: the core lists of 300-475K plans, by streaming the
enumeration or interning action sequences instead of holding a vector of actions per plan.

### (A) memory: lazy tutor fans at the source (2026-12-19, commits 9c3e91390 + b700bfa6c)

**What changed.** The tutor index axis now emits one `kFanTutorRun` fan per tutored plan (prototype + pick codes)
whenever the caller requests a lazy layout, instead of copying one full Plan per pick and compacting at the end
(`MTG_PB_LAZY_TUTOR_FAN`, default ON; `=0` restores the eager clones). Every later axis whose base-only filter does not
skip `tutor_choice` calls a barrier first, inside its own gates. The barrier materialises the layout only when some
tutor fan's prototype passes that axis's filter. A clone passes exactly when its prototype does, because they differ
only in `tutor_choice`, which none of those filters read. Mid-axes materialisation remaps the put-back and dig-twin
stamp lists through `FullOf`.

**Identity.** The lists were compared with `MTG_PB_LAZY_CANDS_VERIFY`: 17 decks x 6 games plus Triple Triad's 8, and
two new unit fixtures (plain tutor plans, and a tutor x Ponder cross product). The Triple 64-game arms are per-game
identical (same `[win] gi wt` lines) across lazy fans on, lazy fans off, and the pre-change baseline, in both
preparation modes. `mtg-test` passed 5249/5249 with `MTG_PREP_PLY` unset, with `=1`, and with VERIFY on.

| arm (64 games, seed 2215001, d5 b20 T8, 32 thr) | avg | unwon | wall | peak RSS |
|---|---|---|---|---|
| baseline PREP_PLY=1 (binary 946b27076) | 5.2969 | 24/39/63 | 758 s | 14.84 GB |
| PREP_PLY=1, lazy tutor fans | 5.2969 | 24/39/63 | 839 s* | 15.20 GB |
| PREP_PLY=1, `MTG_PB_LAZY_TUTOR_FAN=0` | 5.2969 | 24/39/63 | 848 s* | 15.00 GB |
| baseline PREP_PLY=0 | 5.2969 | same | 779 s | 16.98 GB |
| PREP_PLY=0, lazy tutor fans | 5.2969 | same | 832 s* | 16.60 GB |

\* Contended: 2-slot unit-test runs and builds ran beside these arms, so wall time does not compare with the
baselines.

**The peak did not move, and the data says why.** Over the whole run only about 2.7M tutor clones stayed lazy, against
about 520M cast-trigger and other clones that were already lazy. The turn-6 lists of 260K-475K plans hold no tutor
clones at all, and the turn-8 tutor lists were already compacted by `PbLazyCompactTutorRuns` before the next axis
copied them. So the change is an identity-preserving clean-up of the turn-8 transient, not the peak fix. It is kept
(sound, default ON) per the collapse rule.

**A defect predating this branch (fixed in b700bfa6c).** VERIFY flagged Triple Triad seed 2215001 gi0 T5: the eager
list had 398 entries and the lazy list 208. It reproduces with tutor fans off. The cause: the dig axis's base-only
filter does not read `cast_trigger_target_choice`, so the EAGER list gives every cast-trigger target clone its own
no-dig twin, while the lazily held cast-trigger fan (`MTG_TRIPLE_LAZY_CTT`) was invisible to it. Shipped play was
therefore missing the no-dig world of every target clone whenever a dig source met an Ulamog fan. The fix materialises
before the dig axis when a fan's prototype is covered, with a unit fixture (Ulamog board plus Horizon Canopy). It can
move Triple Triad play where that happens. In the 64-game arm it materialised 246 times and moved no game: avg
5.2969, the same per-game turns, 14.91 GB peak, 864 s contended. Blood Sun has no dig source and is unaffected. With the fix, VERIFY over Triple Triad's 8 games (seed 2215001) reads MISMATCH=0 (169,478 lists, 37.3M entries). The
other 16 decks were already at 0 before it (6 games each, seed 4410001).

**Where the peak goes now** (jemalloc heap profile at the run's last new peak, `prof_gdump`, 15.16 GB live, binary
9c3e91390 without the dig fix; `build/scratch/claude-lazy-fans/peak_{flat,cum}.txt`):

| holder (inclusive) | bytes |
|---|---|
| `MainPreparationPlans` -> base enumeration (`EnumeratePlansWithLandUncachedBody`) | 12.2 GB |
| ... of it `PbAxesAndTwins` / `AppendSubdecisionAxes` | 7.9 GB (Plan copies 4.2 GB) |
| ... `PrepPlyMerge` / `PbLazyCompactPreparedActions` (prepared-action prototypes) | 1.9-2.0 GB |
| ... core enumeration (`EnumeratePlansCoreOnBoard`, `PlainOdometerDfs`) | ~2.5 GB |
| `AIEngine::BottomCards` mulligan rollouts (under the same stacks) | 2.7 GB |

**The doubling, located.** `MTG_AXIS_TRACE=150000` on gi10 shows each big turn-6 list arriving at the axes at about
HALF its size and doubling between the `pre-vial` and `pre-sweep` trace points: 237,840 -> 475,581,
183,264 -> 366,429, 169,512 -> 338,925 (each n -> 2n - 99). The earlier reading ("the 475K list is the core
enumeration itself") was wrong: the core list is 238K. The doubler is the OPTIONAL ETB COUNTER axis (confirmed with
`MTG_TRACE=etbcounter`: `etb-counter axis -> 237741 variants` on the 237,840 list, 183,165 on the 183,264 one;
`build/scratch/claude-lazy-fans/g10etb.txt`). With a Triad-stolen Emiel the Blessed on the battlefield (`watcher`),
it gives EVERY plan with a non-empty action list a twin (`etbcounter_choice` = the opposite answer), including plans
where no creature enters, whose twin is inert.

**Proposed next cut (not implemented).** (1) a sound identity fold, twinning only plans in which a
creature can enter under the active player (an inert twin reaches its base's state, so dropping it loses no line);
the hard part is a conservative "can a creature enter" test (casts, puts, tokens, reanimation, flicker, Triad's stolen
cards). (2) Independently, a lazy EDIT TWIN: an entry that is "base i with one field set", held as an index, not a
Plan copy. Per-base fans of n=1 (today's prototypes) save nothing, because the prototype is itself a full Plan. Either
way it is exact through `CandSeq` and checked by VERIFY.

### (A) memory: the ETB-counter twin (2026-12-19, branch `wip/triple-prep-ply-20261218`)

**The doubling.** With a Triad-stolen Emiel the Blessed on our battlefield, the optional ETB counter axis gives every
base plan with an action one twin (`etbcounter_choice` = the provider default's opposite): 237,840 -> 475,581 on the
gi10 turn-6 list. Two changes, both default ON:

**(a) The inertness test (`MTG_ETBC_TWIN_INERT`, a sound identity fold).** The pin's only reader is FireEtbWatchers'
optional-counter loop, which runs only when a creature enters under the payer's controller. A plan inside whose apply
no creature can enter gets no twin. The test is a proof that fails toward keeping the twin: reviewed per-definition
bytes (`CardDefinition::etbc_*`, `EtbcInertBytesFromJson`, JSON key/template/type/keyword whitelists) for the board
(battlefield, every graveyard, the library's lands), and per plan only casts and land plays of noncreature cards that
neither draw nor put anything onto the battlefield; a preparation stub, an unknown Action kind, a creature, a draw or a
definition-less permanent keeps the twin. A top-play permission (One with the Multiverse) is admitted only for a plan
that leaves the library top alone, since a changed top can be a castable creature whose breakpoint continuation runs
under the pin. `MTG_ETBC_TWIN_INERT_VERIFY=1` keeps each would-be-dropped twin marked (pin + 2) and counts any read of a
marked pin as a MISMATCH.

**Census (gi10, seed 2215011 gi 10, PREP_PLY=1).** The test is sound but finds almost nothing to drop where it
matters. On the turn-6 lists it called 34 of 49,425 and 34 of 76,029 twins inert. The 237,741-twin list keeps every
twin: a Clue token (no definition) is on the board, and even without it the plans cast creatures (the commonest
reasons: Terastodon, Platinum Emperion). The turn-7 rollout lists play a land from the top under One with the
Multiverse (genuinely live: the next top can be a creature). So (a) is not the peak fix.

**(b) The twins as compacted action rows (`MTG_PB_LAZY_ETBC_TWINS`, identity-preserving).** The twins were held as
full Plans for the whole life of the list, because `PbLazyCompactPreparedActions` refused any plan with
`etbcounter_choice >= 0`. The refusal protected SolveWithLookahead's arming check for the ETB-counter fold, which looked
for a twin in the real vector only (FSLineWin already read the prototypes). That check now reads the prototypes too,
so a twin is compacted like any other plan: an interned shell plus a row of pooled action indices that shares its
base's pool entries. The materialised list is unchanged at every index, and both hosts arm (and materialise for) the
fold exactly when they did.

**Results** (64 games, seed 2215001, d5 b20 T8, 32 threads, `MTG_RSS_CAP_GB=17`, each run alone under heavy.lock;
`build/scratch/claude-etb-twin/ab/`; base = binary of a2bb11964, new = ba0f286ab). All six arms are per-game identical
(the same `[win] gi wt` lines; avg 5.2969 everywhere). `mtg-test` 5252/5252.

| arm | PREP_PLY | avg | wall | peak RSS |
|---|---|---|---|---|
| base | 1 | 5.2969 | 826 s | 15.16 GB |
| (b) only (`MTG_ETBC_TWIN_INERT=0`) | 1 | 5.2969 | 820 s | 15.01 GB |
| (a)+(b) (defaults) | 1 | 5.2969 | 813 s | 15.29 GB |
| base | 0 | 5.2969 | 837 s | 16.56 GB |
| (b) only | 0 | 5.2969 | 836 s | 16.49 GB |
| (a)+(b) | 0 | 5.2969 | 830 s | 15.70 GB |

**VERIFY** (`MTG_ETBC_TWIN_INERT_VERIFY=1`, the same 64 games, PREP_PLY=1): 616 twins called inert and kept marked,
**MISMATCH 0** (no marked pin was ever read); 3,342,291 kept. The kept reasons over the whole run: a Clue token on the
board 841,814; a fetch land drop (Wooded Foothills) 732,458; Terastodon cast 697,440; casting Triple Triad from the top
under One with the Multiverse 506,880; Emrakul cast 420,096; Arbor Elf 65,028. So (a) is sound and nearly idle here.

**Reading.** Identity holds, but the peak barely moves (within the run-to-run spread of a single peak sample; the
(a)+(b) PREP_PLY=0 arm's 0.86 GB drop is one sample, not established). So the twins held whole in the compacted lists
were NOT what sets the peak. The likely reason: both hosts MATERIALISE the whole list whenever it holds an ETB-counter
twin (the EtbcFold arming checks), so the list being searched is full-size, twins included, whatever its storage; and
the transient during the axis (base + full twin copies, before the end-of-preparation compaction) is unchanged. The
next step is a heap profile of the new binary at its peak to see whether the twin copies are still the holder and in
which frame; making EtbcFold work on the lazy view (no materialisation) would be the change if so.

#### Follow-up: where the twin memory actually is (2026-12-19, same branch)

**The 64-game peak is not a twin measurement.** The ETB-counter twins exist in ONE of the 64 games: gi10 (seed
2215011), the only game with a Triad-stolen Emiel (EDF is the only pool deck holding Emiel). The single-game census and
the whole 64-game VERIFY count the same 3.55M twins. A jemalloc heap profile of the 64-game run at its high-water mark
(15.5 GB, `build/scratch/claude-etb-twin/prof/`) holds lists of every game: the bulk is base plans' action vectors and
prepared-row prototypes under MainPreparationPlans / PrepPlyMerge, not twins. So no twin change can move that number much,
and the table above shows exactly that.

**gi10's own peak IS the twin step.** Heap profile of gi10 alone (`prof10a/`, --threads 1): 3,223 MB live at the high-water
mark, of which 1,397 MB the base plans' action vectors, 988 MB the twin copies (`TurnSolver::Plan v = p` in the axis),
224 MB the axis's side vector of twin shells (which exists only while the axis runs) and 224 MB the list's own buffer,
all under PrepPlyMerge's nested search (a stub's endpoint list, which MainPreparationPlans never compacts). The side
vector being live proves the high-water mark is taken inside the twin step on the biggest list.

Three identity-preserving changes, all default ON:

* **`MTG_ETBC_FOLD_VIEW`: EtbcFold over the lazy view.** Both hosts materialised the whole candidate list for the fold
  whenever it held a twin. `EtbcFold::BuildView` builds the same index (same multimap, same insert order, same probe) by
  reading entries through the `CandSeq`; the pin is read off the prototype, so non-twins are never synthesised. The
  materialisation trace (`MTG_PB_LAZY_MAT_TRACE`) on the 64-game run now shows no large materialisation at all (the
  largest is a ~6.7K-entry dig barrier).
* **`MTG_PB_LAZY_ETBC_TWINS_EARLY`: twin rows at the twin step.** `PbAxesAndTwins` compacts the twin runs (only them,
  each run's first twin kept real) once every axis has run, for every lazy Triad list, so the lists outside a main
  preparation (the stub's nested lists, rollouts) stop holding full twins for their lifetime. A list MainPreparationPlans
  later compacts carries the rows through.
* **`MTG_ETBC_TWIN_INPLACE`: no side vector.** The twins are copied straight onto `all` after one reserve to exactly the
  capacity the old insert gave (libstdc++: size + max(size, n)), which removes the side vector's shells and the moment the
  insert held old buffer, new buffer and side vector at once.

**gi10 single game** (seed 2215011 gi 10, PREP_PLY=1, d5 b20 T8, one thread, `MTG_RSS_CAP_GB=17`, same Release binary,
glibc; every arm `[win] gi=0 wt=6`, identical fold stats `la_cand=140, read_pin=160, hit_bp=20`):

| arm | peak RSS | wall |
|---|---|---|
| all three off (the (a)+(b) behaviour) | 3.92 GB | 9:43 |
| `INPLACE` only | 3.50 GB | 9:42 |
| all three on (defaults) | 3.55 GB | 9:56 |

So INPLACE takes ~0.4 GB (~11%) off the game's peak; VIEW and EARLY leave the PEAK where it is (it is the twin step itself,
before either acts) and cut what the lists hold afterwards. The 50 MB between the last two rows is within glibc's
run-to-run spread for one peak sample. `MTG_PB_LAZY_CANDS_VERIFY=1` on gi10: 10,634 lists, 62.0M entries, MISMATCH 0.

**64 games** (the recipe above, binary of 5c8e23346, defaults; each run alone under heavy.lock): PREP_PLY=1 828 s,
15.49 GB; PREP_PLY=0 837 s, 15.33 GB. Both per-game identical to every earlier arm (avg 5.2969); `mtg-test` 5253/5253, and as expected (twins in
one game of 64) within the spread of the table above.

**What would take the rest (the 988 MB of twin actions).** The twins would have to be born as rows (or as a marker on the
base) inside the axis. That is the tutor-fan shape (a lazy block at the list end) and it inherits that shape's audit:
every axis that runs after the ETB-counter axis and does not skip `etbcounter_choice` (or edits entries in place: the
wave-0 clear, the no-dig base mark) must either handle the block or materialise it first, or the lazy list stops being
the eager list. Most later axes skip twins (`PlanIsAxisVariantExceptOrder` includes `etbcounter_choice`), but not all.
"Resolve the pin at apply time" (a twin only when its base's apply reads the pin) would be smaller but changes the
candidate ORDER, so it is a play change that needs the held-out A/B and the d8 b0 recovery bar. Both would buy at most
~1 GB in a game that has a stolen Emiel (1 in 64 here) and nothing at the 64-game peak, so neither is started.

### (A) the stub is scored by the HOST's own search; default ON (2026-12-19, branch `wip/triple-prep-ply-host-20261219`)

**The defect** (root-caused on held-out seed 2216002 gi1, T5 off / T6 on at d5 b20). PrepPlyMerge resolved a stub
with a nested `SolveWithLookahead` that ignored the host scoring it: `enforce_budget=false`, so no start gate and
every iterative-deepening pass from 0 up to the stub's depth; no branch-and-bound cutoff from the host; the depth cap
reset; no cache (23,948 nested searches for 12,225 stubs). At the T2 FullSearchLine root the depth-2 pass hit the
overrun ceiling (450,093 units against 119,326 off) and the P18 ladder rolled back to the depth-1 line. The extra
spend also truncated later enumerations (93% of preparation DFS calls at b20), which blocked memo stores.

**The fix (option 1 of the brief, done in the hosts' own code).** Every host frame pushes a `PrepPlyHost` (innermost
wins), and PrepPlyMerge searches the endpoint with THAT host's machinery:
* **FullSearchLine hosts** (`FSLineWin` main 1, `FSLineTail` main 2): the endpoint is the host's own kind of node
  (`PrepPlyNestedFs`): `FSLineWin` / `FSLineTail` at the endpoint board, at the host's depth, line cache, TT and
  budget, with the host's CHILD cut (the node cutoff tightened by the incumbent through `FsChildCut`). Each endpoint
  plan is therefore scored exactly as the old union entry was: apply, then `FSLineTail(depth - 1)` under the same
  cut, with the same budget exits and unit charging. No line under the cut means every endpoint plan is a no-win
  there; the stub then takes the "do nothing more" plan, which the host's own tail scores the same.
* **SolveWithLookahead hosts:** ONE pass at the scoring pass's fidelity (`t_prep_first_pass`; kill-only keeps pass 0),
  not passes 0..k again, under the host pass's budget gate (`t_prep_inherit_gate`: the overrun guard of an enforcing
  root's pass applies inside the endpoint's pass too). Results are memoised per decision epoch (`prepplymemo`),
  keyed on the endpoint's priority key, phase, fidelity, horizon and the narrow/rollout context. A result is stored
  unless the overrun ceiling or a void game cut the pass: a search that a spent budget merely truncated is still what
  the host scored the stub with, so a re-apply or the native continuation's merge re-reads it rather than searching
  again with less budget (inert at an unlimited budget, where nothing truncates).
* **RunNativeMainContinuation** resolves a stub its solve returned at that solve's committed fidelity
  (`out_committed_sub_depth + 1`), i.e. the same search the pass ran: a memo hit when it completed.
* **Cache hygiene:** `BuildSimKeyBase` folds a tag on the closed window's board (`PrepClosedSimKeyTag`, cheap witnesses
  first), so no line cache, game line cache or TT entry computed with preparation closed can answer the same board
  with preparation open (a later root on an endpoint board, for example).

Unlimited budget: the FullSearchLine node at the endpoint searches every endpoint plan under the same cut the host
used, and the single pass scores every endpoint plan at the host's fidelity, so the set of lines is the union's.
Nothing here reads the budget except through the hosts' existing gates, so a finite budget only re-prices.

Also fixed (side bug): `MTG_FD_TRACE`'s line replay applied the committed line outside any search frame and threw
"native main continuation has no current search horizon" on Triple Triad. It now opens the search's own context
(`MainContinuationScope` + a greedy-window frame at the search depth).

**Default ON**: `EnvOn("MTG_PREP_PLY", true)`; `MTG_PREP_PLY=0` restores the union list. **USER 2026-12-20: "Okay, let's keep MTG_PREP_PLY on."** (given the held-out A/B below: results slightly better, wall -6% to -10%, peak RSS not shown lower.)

**Measured** (binary 55693401a for gi1, the final source for gi20; scratch `build/scratch/claude-prepply-host/`; single
games at 1 thread):

| game (d5 b20 T8) | off | old on (946b27076 era) | new on |
|---|---|---|---|
| s2216002 gi1 | T5, 65 s, T2 root 119,048 units (depth 2), T3 118,966 (depth 1) | T6, 70 s, T2 450,093 (rolled back to depth 1) | **T5**, 11.7 s, T2 18,066 units (depth 2), T3 5,449 (depth 3) |
| s2216021 gi20 | T7, 22 s, 606k units | T6 (luck: ceiling aborts) | **T6**, 209 s, 1.04M units, 1.2 GB |

gi20 diverges at T1: both arms commit a depth-1 line, and the stub arm's endpoint search sees Enlightened Tutor for
One with the Multiverse (predicted win T6 against T7 off) and plays it. The win is one turn earlier, but the
trajectory's T3-T5 boards are expensive: ~320-330k units and ~40 s each. A diagnostic run (uncommitted hack: stubs
only under roots before T3, the union list after) played the same T6 line, and the OFF path on those same T3/T4/T5
boards hit the 450k overrun ceiling (28-29 s each). So the cost belongs to the board, which the off arm never reaches,
not to the ply; on those boards the ply spends fewer units than the union (it stays under the ceiling). Its wall per
unit was higher (~124 us against ~64 us off); the next subsection finds where that came from and removes it.

The gi1 game as a whole: 892,879 units off, 192,659 new on; preparation DFS truncations 11,269 -> 0; nested endpoint
searches 23,948 -> 2,442. Most of the drop is real: an endpoint searched as its own node gets that node's own proofs
and caches (last-ply fold, winless certificates, line-cache hits), which the union entries never had.

64 games, seed 2215001, d5 b20 T8, 32 threads, each arm alone in the heavy slot (the off row of mine is 55693401a with
`=0`; "final" is the committed source with the store-unless-overrun memo rule; the a2bb11964 rows are the base binary,
run by the ETB-twin session the same morning on the same box):

| arm | avg | unwon | per-game turns | wall | peak RSS | listed endpoint plans | stubs / endpoint searches |
|---|---|---|---|---|---|---|---|
| off, a2bb11964 | 5.2969 | 24/39/63 | (reference) | 837 s | 16.56 GB | | |
| old on, a2bb11964 | 5.2969 | 24/39/63 | identical | 826 s | 15.16 GB | | |
| off (`MTG_PREP_PLY=0`), 55693401a | 5.2969 | 24/39/63 | identical (inert) | 837 s | 15.83 GB | 113.8M | 0 / 0 |
| new on (default), 55693401a | 5.2969 | 24/39/63 | identical, all 61 won games | 759 s | 15.01 GB | 0.76M | 707,820 / 79,089 |
| **new on (default), final** | **5.2969** | 24/39/63 | **identical, all 61 won games** | **750 s** | **15.17 GB** | | 911,542 / 1,091,366 applies: 46 FS nodes, 192,000 solves, 899,320 memo hits (24,333 stored), 825,117 from native continuations |

Wall -9% / -10% against off. The peak is the concurrent spike described above (axis clones and base enumerations), which this
change does not touch; the union's share of it was already gone in the old on arm. Two off runs of the same binary
read 15.83 and 16.56 GB, so read the RSS column to about +-0.7 GB.

`mtg-test` 5249/5249 with `MTG_PREP_PLY` unset (now ON) and with `=0`, on 55693401a and again on eb4314642; the unlimited-budget prep-ply case now also
checks a FullSearchLine host (the stub path finds the preparation-only kill, the same turn as the union).

### (A) follow-up: where the stub path's unpriced work went (2026-12-19)

Decomposition on gi20 (s2216021, d5 b20 T8), from the prep census, the turn census and perf:

* **Memo misses: negligible.** 549 endpoint solves for 171,024 memo hits.
* **Double enumeration (the stub's ORDER pass): real but small.** Every window enumerated its endpoint's base list to
  read two keys (85,850 enumerations of ~92 plans). Now memoised per decision (`prepplymemo::Order`, keyed like the
  solve memo plus the base enumerator; stored only from an uncut enumeration): base enumerations 85,850 -> 572. Wall
  moved ~1.5%: the freed budget bought more windows.
* **The bulk: a full search of a forced choice.** A native continuation window must answer priority, so its list is
  the stub ALONE (no pass beside it), yet `RunNativeMainContinuation` ran an un-gated iterative-deepening solve over
  it: passes 0..d-1 each scored the one stub (a nested endpoint search at fidelity k+1, then a lookahead past it
  that enumerated a deep list and scored ~4 of its ~77 plans), only for the merge to re-read the depth-d endpoint
  search. The window cost the budget ~1 unit, so a decision bought ~34k of them (the off path: ~3.3k windows of ~93
  plans each). Fixed: a lone stub in that window is returned unscored at committed depth-1 (`t_prep_lone_window`,
  set only by `RunNativeMainContinuation`, consumed at the solve's entry), so only the deciding endpoint search runs.
  Sound: one candidate, the same endpoint search, inert in what is findable.
* **Not the ply: the One with the Multiverse boards themselves.** On the T3-T6 boards of the on trajectory the OFF
  path (the diagnostic run, union list from T3) costs the same or more: T3-T5 28-29 s each at the 450k ceiling, and
  the three T6 decisions 23.8 / 13.3 / 34.6 s on 5k / 10k / 2k units (4M plans emitted, 7M payment checks), the same
  as the on arm's 22.4 / 13.2 / 34.8 s. That is the plan enumerator's cost on those boards (priced per scored
  candidate, not per enumerated plan), in every arm.
* **Still open: the T1 root (pre, empty stack, two Enlightened Tutors).** 16 s for 18k units on (the diagnostic arm
  likewise), against 8 s for 287k units off. Its unpriced work is enumeration under the endpoint searches (3.0M
  payment checks, 2.4M sim keys, 240k plans emitted against off's 224k / 386k / 7k). Not resolved here.

Tried and rejected: listing a lone endpoint's base plans directly (the old union entry for a one-endpoint window).
It made both games the off arm again (gi20 T7, 22 s, units identical to off; gi1 T5 but 71 s and 974k units against
11.5 s and 193k), because the stub's per-board memo is what shares one endpoint's search across the many host lines
that reach it. The forced-choice collapse above keeps that and removes the waste instead.

| gi20 (d5 b20 T8) | off | stub, 3de1cf76a | + order memo | + lone-window collapse |
|---|---|---|---|---|
| result | T7 | T6 | T6 | T6 |
| wall | 22 s | 209 s | 206 s | **153 s** |
| units | 606,658 | 1,036,746 | 1,151,682 | 236,308 |
| T3 / T4 / T5 decision | (other boards) | 40 / 40 / 40 s, ~320-330k units | 40 / 39 / 39 s, ~366k | **22 / 22 / 22 s, ~61k** |
| native windows / base enumerations | 1,719 / 1,719 | 85,850 / 85,850 | 101,832 / 572 | 9,320 / 611 |

gi1 (s2216002): T5, 11.4 s, 213,605 units (192,659 before the collapse; same 34 decisions).

64 games (seed 2215001, d5 b20 T8, 32 threads), 104d74cf4: avg 5.3125 against 5.2969 off and on-before (unwon
24/39/63 as before), wall 765 s (off 837 s, 3de1cf76a 750 s), peak RSS 16.23 GB (off reads 15.83-16.56 GB). NOT
per-game identical: gi15 T4 -> T6 and gi41 T7 -> T6 (net +1 turn). gi15 single-game (s2215016): 3de1cf76a and the
order-memo-only build win T4 in ~20 s; with the collapse T6 in 4 s. It diverges at T1: before, the root's deepening
passes spent 2.7M units on lone-window searches (idwaste_passes=16) and rolled back to the 2,107-unit warm rung;
with the collapse a deeper rung completes inside the budget (21,407 units committed, a fill-in pass), and that deeper
pick (Temple Garden + Arbor Elf instead of the fetch for Jetmir's Garden) loses two turns here. The change re-prices
(the same lines are findable at an unlimited budget), so its quality is a held-out A/B question.

**gi15 recovery at d5 b0 (2026-12-19, binary e843f60fe):** `MTG_PREP_PLY=1` and `=0` both win **T4** (2:21:22 vs
2:21:08 wall, 73 / 76 MB peak RSS, one thread each). So the T4 -> T6 slip is a budget re-pricing, recovered at an
unlimited budget, as the no-greedy adoption bar requires. Held-out 256-game A/B (seed 2216001; chunks 0, 1, 3 =
192 games, chunk 2 killed by the gi162 memory outlier in both arms): won 185 / 185, avg_won 5.3568 off vs 5.3459
on, 9 games differ (on better in 5, worse in 4), wall equal or lower, peak RSS higher in 2 of 3 chunks.

### (A) memory: the 11.2 GB single game (s2216163 gi162) -- the dredge probe materialised a lazy list (2026-12-19, branch `wip/triple-mem162-20261219`)

**The game.** `--seed 2216163 --game-index 162` (d5 b20 T8, one thread, base binary e843f60fe): T6, 6:00, peak RSS
11.25 GB. With s2216180 gi179 and s2216192 gi191 it never finished inside the 256-game A/B's chunk 2 (24 and 16
threads, both MTG_PREP_PLY arms killed near 18 GB after ~5 min).

**Where the 11 GB lives** (RSS sampled every 2 s; jemalloc heap dumped at each new 512 MB RSS level by an
LD_PRELOAD shim, `build/scratch/claude-mem162/shim/peakdump.c` -- `prof_gdump` wrote ~10K dumps/s and is unusable here;
`MTG_PB_LAZY_MAT_TRACE`): RSS sits at ~0.3 GB, jumps to 9.25 GB within 8 s at ~70 s, stays above 9 GB for ~220 s and
drops back. The heap at 10.1 GB: 98.7% under `AppendSubdecisionAxes`, of which 8.98 GB under `PbLazyMaterialize`
(Plan copies 7.16 GB + the full vector's reserve 1.79 GB), called from the DREDGE axis
(`axes_materialize` before its probe loop). The list: a post-combat main-2 enumeration inside a combat simulation
(`ChooseDeclaredAttackResponses -> ScoreAfterCurrentCombat -> EnumeratePlansWithLand`), 18,528 stored plans plus
1,909,976 lazily held cast-trigger fan entries (Ulamog's target ranks). The slow ~8 MB/s growth that follows is the
probe loop's `expanded` vector: one `ApplyPlanDirect` per entry (~110 us each, ~210 s for 1.93M entries), each probe
silent.

**Why it fires in Triple Triad.** `deck_has_dredge` is OR-ed from the dealt opponent pool (Triad casts opponents'
cards), so the axis is live although our deck has no dredger. Its probe offers a menu only when the drawing player's
graveyard holds a dredge card at a draw; in this game none ever does. The axis then returns the list unchanged, but
it had already materialised every lazily held clone to probe it.

**The fix (exact, default ON).**
* `MTG_PB_LAZY_DREDGE`: the probe runs over the FULL list through the lazy layout (each synthesised entry built in
  one scratch Plan, the same `ApplyPlanDirect` as before, in list order). While every probe is silent the list is
  unchanged and stays lazy. At the first answering entry the layout is materialised and the eager loop resumes after
  the silent prefix, reusing that entry's answer, so every entry is still applied exactly once and in the same order.
  Both branches (the Gods singleton record and the adaptive probe) change a plan only when its probe answers, which
  is what makes the silent prefix safe to keep as is. `=0` materialises first, as before.
* `MTG_PB_LAZY_IDLE_PASS`: SolveWithLookahead's idle-pass append (a post-combat main with something castable) no longer
  materialises a lazy list. The pass pushed onto the stored vector already follows every clone block (a block sits
  before the stored entry at its `blk_at`, which is at most the stored size), and the helpers after it read and
  extend only the stored tail. Without this the dredge fix would have moved the same 1.9M materialisation here.
* `MTG_PB_LAZY_MAT_TRACE` now prints each materialised layout's fan kinds, and at exit a `[pb-lazy-dredge]` census
  (lazy scans, entries probed, lists kept lazy, lazy idle-pass appends).

Not changed: the CPU. The probe still applies every entry (~210 s of gi162's 5.5 min). A sound gate that skips it
would need "no dredger can reach the graveyard of a player who draws during the plan"; the dealt opponent owns
dredgers here, so an ownership gate would not fire, and per-entry probing is what an Ulamog target choice needs anyway
(exiling a permanent with an Aura puts the Aura in a graveyard).

**Results** (one thread unless stated, d5 b20 T8, `MTG_RSS_CAP_GB=17`; before = base e843f60fe, after = 5c7ce935b):

| game | before: result, wall, peak RSS | after: result, wall, peak RSS |
|---|---|---|
| s2216163 gi162 | T6, 6:00, 11.25 GB | T6, 5:37, **0.69 GB** (units 5,198,983 both arms) |
| s2216180 gi179 | T7, 4:34, 6.00 GB | T7, 4:15, 6.00 GB (unchanged: a different mechanism, below) |
| s2216192 gi191 | T8, 35:45, 4.22 GB | T8, 34:43, 4.17 GB (unchanged: a CPU problem, below) |

gi162's census after the fix: 45 lazy dredge scans, 3,702,067 entries probed, all 45 lists kept lazy (3,668,597
entries never materialised), 28 lazy idle-pass appends.

**gi179 (6.0 GB, not fixed).** No dredge scan and no materialisation. The heap at its peak (5.66 GB, under
`PrepPlyMerge -> FSLineTail -> ScoreAfterCurrentCombat -> EnumeratePlansWithLand`) is a 599,448-plan turn-7 CORE list
(up to 9 casts per plan): its action vectors 2.39 GB (an exact `reserve(sel.size())`), ~510K full Plan copies made as
Ulamog cast-trigger fan PROTOTYPES (`Plan::Plan` 1.74 GB + `AddFan` 0.45 GB), outer-list growth 0.91 GB. An exact
remedy would be a cast-trigger fan that references its base plan instead of copying it into a prototype, or a smaller
Action (480 B) / Plan (880 B); both are representation work, not attempted here. Nothing in it is a lossy cut to make.

**gi191 (35 min, not a memory problem).** User 651 s against system 1,432 s: 946M minor page faults. A page-fault
profile (`perf record -e page-faults --call-graph dwarf`) puts 42% under `vector<UpkeepResponseChoice>::emplace_back`
in `CollectUpkeepResponses <- ApplyUpkeepResponsePrefix <- ChooseDeclaredAttackResponses`, 20.5% in `EmitRipplePins`,
16% in Action moves and 15% in `CollectActions`' `vector<Action>::emplace_back`. The board holds a Thrumming Stone
taken through Triad (ripple for every spell), so very large ripple-pin action vectors are built and freed on every
upkeep-response collection, each large enough to be mmapped and returned to the kernel. A reuse buffer or reserve
there is the likely CPU fix; it is wall, not peak, and is left as a finding.

**gi191 FIXED (wip/triple-gi191-20261219, exact).** The root cause was quadratic, not the allocator. jemalloc 5.3 is
linked (the binaries were checked with `ldd`). `ChooseDeclaredAttackResponses` collected a node's response menu (M
choices) and then applied EVERY child through a one-choice `ApplyUpkeepResponsePrefix`. That runner re-collects the
whole menu to check `menu[rank] == choice`, so each node cost M+1 collections. With the stolen Thrumming Stone, M holds
every ripple-pin spell variant. Each collection rebuilds the CollectActions/EmitRipplePins vectors and a menu of
UpkeepResponseChoice entries large enough to churn pages. The child is an exact copy of the node's board, under the same
context scope, so the check is always true. The new `ApplyDrawnUpkeepResponse` (UpkeepPriority.h) applies the step
that runner would take; the main-preparation search already did this. `ApplyMainPreparation`'s current-choice path,
which had just validated its choice, uses it too. `MTG_UPKEEP_DRAWN_VERIFY=1` re-collects and throws on a mismatch.

| s2216192 gi191, 1 thread, box lane | wall | user | sys | minor faults | peak RSS | result / units |
|---|---|---|---|---|---|---|
| before (5c7ce935b src; contended rerun) | 45:01 | 962 s | 1,727 s | 946.6M | 4.07 GB | T8 / 264,778 |
| before (prior clean runs) | 34:43-35:45 | 651 s | 1,432 s | 946M | 4.2 GB | T8 / 264,778 |
| after (d779b6177) | **2:18.7** | 119 s | 19.6 s | 10.6M | 4.17 GB | T8 / 264,778 |

Peak RSS is unchanged: the peak is a different structure. Identity: 64 games, seed 2215001 (d5 b20 T8, 32 threads):
all 64 per-game `[win]` lines are IDENTICAL old vs new (avg 5.3125 both). Unit counts are identical on the 22 games that
both arms reported as SLOW-GAME. Wall on that set: 12:35 new vs 12:17 old. The set has no ripple-heavy declaration
window, and the box was shared, so the difference is noise. Unit tests: 5258/5258, including the new "a drawn response
applies exactly as its one-choice prefix" case (173 assertions, both controls, root plus one level down).
`MTG_UPKEEP_DRAWN_VERIFY=1` on 8 of those games (8 threads) ran clean, with no mismatch throw and all 8 `[win]` lines
equal to the old binary's. Those games were not instrumented to confirm that they reach the declaration-priority path;
the unit test exercises it directly.

**gi179 (6.0 GB): proposed exact storage change, not implemented.** Each Ulamog cast-trigger fan
(`kFanCastTrigger`, ~510K in gi179) stores a full prototype `Plan v = all[f.pi]`, about 2.2 GB in all. The prototype
differs from its base L entry only in `cast_trigger_target_choice`, and `PbLazyLayout::Edit` rewrites that field for
every k. A BORROWED fan would store no Plan: `Synth` would copy `L[fan_base[f]]` and then `Edit`. To stay exact, two
things are required:
(1) `fan_base` must stay correct through every L mutation while the layout is live. It is maintained through the
axes and remapped at line ~122227, but it is documented as NOT maintained by the final preparation and bp
compaction (~127203); those paths must remap it or materialise borrowed prototypes first.
(2) The price must be unchanged. `MTG_PLAN_CACHE_STORED_PRICE` (default ON) charges `ApproxPlansBytes(lz.protos)`, and
plan-pool admission reads that charge. A borrowed fan must therefore be charged `ApproxPlanBytes(L[fan_base])`.
That equals the prototype's charge, because both are copy-constructed from the same plan, as `EntryHeapBytes` already
assumes.
With both in place, play and units are byte-identical, and about 2.2 GB of the 6.0 GB peak goes away. The remaining
2.39 GB of action vectors and 0.91 GB of list growth would need a smaller Action/Plan.

**Identity.** 64 games, seed 2215001 (d5 b20 T8, 24 threads, `MTG_DUMP_WINS=1`), MTG_PREP_PLY on: per-game `[win]`
lines IDENTICAL between base and fix (avg 5.3125; wall 12:50 base vs 13:18 fix; peak 16.0 vs 16.4 GB for the whole
24-thread process). The fix's census on those 64 games: 196 dredge scans kept lazy, 935 lazy idle-pass appends
(383,357 entries never materialised). gi162 alone: same result and same unit count. Unit tests (Release mtg-test at
5c7ce935b + the two new cases at 915e9ee54): 5255/5255 with MTG_PREP_PLY on and off; the two new cases pass, and the
silent-dredge case FAILS with `MTG_PB_LAZY_DREDGE=0` as intended. Windows CI (run 50527707501): green.

The same 64 games with MTG_PREP_PLY=0: per-game `[win]` lines IDENTICAL (base 13:59 / 16.5 GB, fix 14:16 / 16.9 GB). Chunk 2 of the 256-game A/B (seed 2216129, gi 128-191, 24 threads) on the fix: all 64 games completed, 38:02, peak RSS 9.17 GB for the whole process (before the fix both arms were killed near 18 GB after ~5 min); its tail is gi191 alone (2,220 s). Census: 115 dredge scans, all kept lazy (3,669,745 entries never materialised), 322 lazy idle-pass appends.

Verification (2026-12-19, after the landing): `MTG_PB_LAZY_CANDS_VERIFY=1` on 8 games of the 64-game set: 129,500 lists /
25.17M entries checked, MISMATCH=0 (bp-cache 409 lists, MISMATCH=0); 8.70M clones never materialised, 37,496 on demand.
Gods 32 games (seed 4410001, the deck's value_play profile, max-turns 8): base mtg2 vs fix mtg-b per-game IDENTICAL
(avg 5.1250 both; 1:06 wall, 0.47 GB both). Gods verify 8 games: 57,500 lists / 4.62M entries, MISMATCH=0 (Gods builds
no lazy lists, so the dredge path is inert there; the run checks the eager path is untouched).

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

## Mana taps into the payer (2026-12-20, branch `wip/triple-mana-payer-20261220`, scratch `build/scratch/claude-triple-mana/`)

USER: "In general, my rule is that we should not be branching on mana. Handling any complexity this brings is the
mana solver's job."

**Default: ON (USER ruling, 2026-12-20).** USER: "Okay, we'll keep the mana-choice change on." So
`MTG_TRIAD_PREP_LAND_PAYER` ships default ON. The recovery checks still run and are reported, but landing does not wait
on them. `MTG_ENUM_CHARGE` (default OFF) stays an open USER question; the 64-game A/B is under "Wall regression: root cause".

**Re-census first** (shared head 5984ba1fa, MTG_PREP_PLY on; 32 games, seed 2215001, d5 b20 T8, 32 threads,
MTG_PREP_CENSUS=1): Mana = 4,618,347 of 8,757,070 preparation children (53%), zero endpoints. Aura'd Forests were
NOT the cause: they were already bankable (`CanBankNativePreparationLand`). The earlier cut for this item
(bf76fc68f/6308d5139 + 61fa81e0d, 2026-12-18, entry below) had never reached the shared branch; it is cherry-picked
here (092fd5ef0, 1857cef11): counter-cost lands (Vivid, Remote Farm), lands beside an OPPOSING filter/Omnath, a sole
{C} or multi-unit face, goldfish Forbidden Orchard, and Fertile Ground's any-colour extra become payer-owned.

**What remained, per source** (new census rows `MANA -> <name>`, flag on, 32 games): City of Brass (an opponent's,
played through Triad) 2,550,775 of 2,553,282 (99.9%); Ornithopter of Paradise 2.4k, Snow-Covered Island 62, Fiery
Islet 16, Secluded Courtyard 4. City was refused because every tap pings us. c456bfbef: in the payer-owned MENU
test (never a bank) a land whose every tap deals the same damage is the payer's (`TapForCostShared` taps it and
takes the ping when it spends the mana), EXCEPT while a spell or ability whose source destroys our own permanents is
on the stack (`NativePreparationOwnDestroyPending`, Terastodon): the drain does not bank it, so "one more mana for
one life" stays a searched choice there. Exact in outcome space under the model the native bank already uses (the
drain is its only destruction window; no UntapLand reaches the autonomous stack): an unspent preparation tap of
City only loses life.

All of it is behind `MTG_TRIAD_PREP_LAND_PAYER` (DEFAULT ON; =0 restores every earlier refusal; fd079281a). The =0
arm reproduces the shared head game for game (32/32 identical). Human/literal play keeps every tap. mtg-test
5310/5310 with the flag on and with =0 (new tests: Aura'd Forest under a red Utopia Sprawl leaves the menu and the
payer pays {R}{G} from it but not {R}{R}; City of Brass off the menu, back on with Terastodon on the stack, payer
takes the ping).

**64 games, seed 2215001** (same binary c456bfbef, arm off = `MTG_TRIAD_PREP_LAND_PAYER=0`):

| arm | avg win turn | unwon | wall | peak RSS | prep children | Mana children | units |
|---|---|---|---|---|---|---|---|
| off | 5.3125 | 3 | 771 s | 16.24 GB | 9,434,833 | 4,633,711 | 30.0M |
| on | 5.2344 | 2 | 767 s | 16.68 GB | 5,165,467 | 3,993 | 24.6M |

3 games differ, all better (gi3 7 -> 5, gi19 6 -> 5, gi63 unwon -> 7). Wall is gi21 in both arms (identical
6.02M units, ~766 s): untouched by this cut. One game is slower in wall: gi19 50 s -> 113 s (units 282k -> 76k,
T6 -> T5); recovery check below.

**Held-out A/B** (seed 2216001, 192 games in 3 chunks of 64, each arm alone under heavy.lock, same binary and
recipe; `build/scratch/claude-triple-mana/heldout/`, `heldagg.py`):

| arm | avg win turn | unwon | sum of chunk walls | peak RSS c0 / c1 / c2 | units | prep children |
|---|---|---|---|---|---|---|
| off | 5.5990 | 8 | 2131 s (1030 / 552 / 549) | 15.45 / 12.89 / 8.89 GB | 143.9M | 19.59M |
| on | 5.5573 | 5 | 4420 s (1572 / 2300 / 548) | 14.40 / 13.62 / 8.79 GB | 154.2M | 18.82M |

8 games differ: 7 better (gi3 8->7, gi14 8->7, gi15 unwon->6, gi19 5->4, gi53 unwon->8, gi69 unwon->8, gi153 5->4),
1 worse (gi164 5->6); net -8 turns. Quality bar met. WALL IS NOT: the sum doubles, all from tails. Slower games
(game ms off -> on, units): gi103 228 -> 2297 s (3.1M -> 15.3M, T8 both), gi3 1029 -> 1571 s (T8 -> T7), gi13
119 -> 407 s, gi4 148 -> 389 s (units 3.0M -> 0.36M), gi69 46 -> 188 s, gi87 28 -> 107 s, gi119, gi136, gi165.
Single-game census of gi87 (one thread; unwon both arms): off 300 preparation children (Pass only), 26k ply units;
on 32,885 children (TutorResolve 17k, Spell 4k), 6.49M ply units. The trajectory changes (different board, tutors
live in later windows), so the extra cost is the new game's, not payer overhead per node. Not yet root-caused: why
the on arm's line costs 5-10x in gi103 / gi87, and gi4's ms-per-unit jump (3.0M -> 0.36M units but 2.6x the ms).

Recovery (single games, one thread, `rec*/trace`, final 2026-12-20 ~12:20 UTC). Each was tried at d8 b0 first and
then at d5 b0 where d8 b0 did not finish. "Stopped" means the agent's 2 h driver limit, or the coordinator's 1 h rule
for d5 b0 (killed by PID and recorded as intractable at that setting). A stopped run is not a result.

| game | why checked | on | off | verdict |
|---|---|---|---|---|
| gi164 | the one worse game (5 -> 6) | d8b0 T5 | d8b0 T5 | recovers |
| gi165 | slower | d8b0 T5 (9 s) | d8b0 T5 (836 s) | recovers |
| gi119 | slower | d8b0 T5 | d8b0 T5 (identical units) | recovers |
| gi136 | slower | d8b0 T5 (124 s); d5b0 T5 (60 s) | d8b0 stopped 2 h; d5b0 stopped 1 h | on recovers; off intractable |
| 64g gi19 | slower | d8b0 T5 (108 s); d5b0 T5 (263 s) | d8b0 stopped (7553 s); d5b0 stopped 2 h | on recovers; off intractable |
| gi3, gi4, gi13 | slower | d8b0 stopped 2 h; d5b0 stopped 2 h | same | intractable both arms |
| gi69 | slower | d8b0 out of memory at 4 GB; d5b0 stopped 1 h | d8b0 stopped 2 h; d5b0 stopped 1 h | intractable both arms |
| gi87, gi103 | slower | d8b0 stopped 2 h; d5b0 stopped 1 h | same | intractable both arms |

Every game that finishes recovers: the on arm wins no later than the off arm. Seven slower games do not finish at
unlimited budget on either arm. Unbudgeted Triple Triad search is intractable on those boards whatever the cut does,
so the bar cannot be read there.

Status: NOT ready to land. Quality is better (net -8 held-out, -5 on the 64), Mana branching is gone (99.9%),
peak RSS is flat, but held-out wall doubled on two tail games and the recovery checks are incomplete. Remaining
zero-endpoint menu in the census: Spell (991,738 children in the 64-game on arm, 19% of preparation children;
Spell is never an endpoint's last choice); TutorResolve 1.16M children has 142k endpoints.

### Wall regression: root cause (2026-12-20, second agent; scratch `div/`, `tm/`, `refst/`, `rec*/`)

**Where the arms diverge.** Per-game logs (`--log-dir`) and `MTG_DECISION_PROGRESS=1` per-decision traces, single
thread, d5 b20, held-out seeds:

* gi103: the games are IDENTICAL through T6 (same board, same actions); they part at T7 (off casts Terastodon, on
  casts Emrakul and takes the extra turn); both win T8. Yet on identical boards the on arm spends far more per
  decision: T4 off 9.8 s / 450k units, on 166 s / 450k units; T6 off 78 s (units 200k, game-work 219k), on 2,043 s
  (units 55k, game-work 7.18M). The cost is not a different game.
* gi69: identical through T7 (on finds the T8 Emrakul win, off does not). T3 and T4: off ~2 s each at 294k-450k units,
  on 99 s and 107 s at 66k units each (1.5 ms per unit) -- two decisions that chose the same play in both arms.
* gi87: a near-tie at T2 (off fetches with Windswept Heath, on plays Breeding Pool); the fetch shuffles, so the games
  differ from T3 on. Both unwon; the cost difference is a different game.
* gi4: identical real play; 129 s -> 504 s is the mulligan BOTTOMING playouts (2.96M -> 0.35M units).

**Why units FALL while wall RISES.** Off: the 53k Mana children (opponent City of Brass taps) made every preparation
call end truncated (h103: trunc 5131 of 5131 calls) and the decisions ran the escalated budget to its 450k cap on
cheap billed rollouts (gi69 T1: off 294k units in 1.9 s, on 18k units in 1.2 s). On: the preparation DFS completes,
its endpoints run base enumerations (EnumeratePlans, AppendSubdecisionAxes) and the payer does real work, and none of
that is billed to the decision budget, so the budget stops bounding the wall. Over the 51 held-out games whose units
changed, units went DOWN in 43; wall went UP in 31.

**Three unbilled costs, measured** (user seconds, box shared, same conditions per row):

| held-out gi | off | on (c456bfbef) | on + legend fix | on, MTG_ENUM_CHARGE=1 | off, MTG_ENUM_CHARGE=1 |
|---|---|---|---|---|---|
| 69 | 60 s unwon | 238 s T8 | 164 s T8 | **7 s T8** | 43 s unwon |
| 13 | 138 s T5 | 752 s T5 | 775 s T5 | 678 s **T6** | 107 s T5 |
| 4 | 175 s T6 | 670 s T6 | 646 s T6 | | |
| 87 | 36 s | 148 s | 126 s | | |
| 119 | 369 s T8 | 549 s T8 | 479 s T8 | | |
| 136 | 32 s T8 | 73 s T8 | 70 s T8 | | |
| 165 | 110 s T5 | 146 s T5 | 138 s T5 | | |

1. **Plan enumeration is unbilled** (`MTG_ENUM_CHARGE`, default OFF, an open USER lever for other decks too). gi69 on:
   164 s -> 7 s with the charge, and it still wins T8. This is the bulk of the regression.
2. **A whole-CardParams copy per action** in `LegendAnyEntryRouteParams` (legend-keep fan): ~30% of gi69 on's flat
   profile. FIXED, exact (0846b5559): 238 -> 164 s on gi69, 148 -> 126 s gi87, 549 -> 479 s gi119; units identical.
3. **The payment refine** (`PayRefineAfter` -> `manaoracle::RefinePayment`), unbilled: gi4 on 236 s of 646 s
   (427,783 refines, 0 found; off 45k refines, 2 s). All are the SURPLUS trigger (>= 2 taps, float grew) on Jetmir's
   Garden under Utopia Sprawl / Fertile Ground + shocklands + a Voyaging Satyr untap; MTG_PAY_REFINE_TRACE: 72% of
   them enumerate NO payment of the bill from the payment's own sources (opts=0, mostly Triple Triad's {3}{R}{R}{R}),
   i.e. the oracle table cannot reproduce the payer's payment, so the refine cannot succeed. OPEN (a sound skip needs
   that gap explained first). A City-of-Brass life-trigger skip was built (54107d9ff) and reverted (7d472d6fa): exact,
   but eligible 0 times in every measured game.

4. **The untapper host computation** (Elf/Satyr payer, 54e3e6216): gi13 on's flat profile is LandHasShroud 7.6%,
   OwnedUntapHostBaseMask 5.5%, LandAuraAddToPoolOfLand 4.9%, OwnedUntapHostsBuild 4.2% (gi4's call graph:
   UntapLandHostsOfUncached 7.7% inclusive). MTG_ENUM_CHARGE does not touch it: gi13 on with the charge is 678 s and
   loses a turn (T5 -> T6). Likely an exact memo target (the hosts depend on the board, not the node). OPEN.

So `MTG_ENUM_CHARGE=1` is not a blanket answer: it fixes gi69 outright and costs gi13 a turn. The 64-game probe
(seed 2215001, mtg-flag3, `ec64/` against `ab64/`, `cmp64.py`; an unwon game counts as 9) bears that out on both arms:

| arm | avg win turn, charge off -> on | unwon | games worse / better | batch wall |
|---|---|---|---|---|
| payer on | 5.2344 -> 5.3750 | 2 -> 2 | 8 / 2 (worse: gi1, 3, 12, 22, 26, 41, 45, 50; better: gi30, 43) | 767 -> 299 s |
| payer off | 5.3125 -> 5.4375 | 3 -> 3 | 7 / 2 (the same games without gi3) | 771 -> 289 s |

The charge buys a 2.6x wall cut and gives up about 0.13 turns. Every changed game changes the same way on both arms.
Pricing enumeration at today's unit rate leaves less budget for search. The default stays OFF, and it is the USER's
call. If it is wanted, it needs a lower per-plan price, not this one.

Separate open lead: gi103 on T6 charged 7.18M units to the GAME meter but only 55k to the decision budget (off: 219k
vs 200k), so some nested search there runs on its own budget, 130x the decision's. Not yet located.

### Two exact per-node fixes (2026-12-20, second agent; scratch `prof/`, `idt/`, `idtb/`, `upk/`)

Call-graph profiles (`perf record --call-graph dwarf`, a 60 s window mid-game, mtg-flag3) located two hot spots that
the cut exposes but did not create. Both fixes are exact: units and win turns are identical game by game.

* **Untapper host lists built four times per backtracker node (5f293380c).** For a payer-owned untapper (Voyaging
  Satyr, Arbor Elf) `TapForCostBacktrackWorker` asked `LandAuraBonus`, `LandAuraAddToPool`, `UntapLandHostCount` and
  `UntapLandHostsOf`. Each one rebuilt the host list (every land x every permanent: `LandHasShroud`,
  `OwnedUntapHostBaseMask`, `LandAuraAddToPoolOfLand`), and the owned-untapper branch then overwrote the first three
  answers. These builds were ~33% of gi13 on's CPU. Each node now builds the list once.
* **The playout's upkeep menu built in full to read entry 0 (ef88a9ccb).** This was the gi103 T6 lead above. The
  T6 window is not a nested search. 70% of it is the playouts' `SimulateEndAndStartNextTurn -> RunUpkeepResponses`,
  and 59% is `CollectUpkeepResponses`, which builds a pre-tap token for every source x face x Aura colour (strings,
  then a parse). It ran twice per upkeep step: once for the provider default (`DefaultUpkeepResponse` answers 0) and
  once for the rank-0 validation. Rank 0 is always a tutor pin, a land search or the pass, so `first_only` cuts the
  menu before the spell, activation and mana sections. A provider that overrides `DefaultUpkeepResponse` must answer
  false to `DefaultUpkeepResponseTakesFirst()`.

User seconds, single thread, d5 b20, held-out seeds, run two at a time in the small-job lane. Columns are under the
same conditions only. The `tm/` numbers above came from a contended box and are not comparable.

| gi | arm | before (mtg-flag3) | + untapper fix | + upkeep menu fix |
|---|---|---|---|---|
| 13 | on | 317 | 239 | 215 |
| 4 | on | 270 | 246 | 240 |
| 119 | on | 222 | 222 | 164 |
| 69 | on | 76 | 71 | 79 |
| 87 | on | 51 | 48 | 45 |
| 165 | on | 53 | 53 | 42 |
| 136 | on | 27 | 26 | 21 |
| 4 | off | 73 | 71 | 50 |
| 13 | off | 56 | 52 | 45 |
| 165 | off | 45 | 43 | 34 |
| 69 | off | 25 | 24 | 20 |
| 87 | off | 13 | 13 | 9 |
| 136 | off | 17 | 12 | 12 |
| 103 | on | | 2547 | 1882 (off arm: 145) |

After both fixes the gi103 T6 window still goes to the playout upkeep (68%). `CollectUpkeepResponses` is now 54%:
the playout's upkeep crosses Triple Triad's own trigger, where rank 0 is a tutor pin and the scripted (searched)
prefixes validate ranks other than 0. Inside it, `CollectActions` is 22% and `HumanPreTapOfferFor` 22%.

**The pay-refine "oracle gap", re-read.** The 72% of surplus refines that enumerate no payment are cheap: they make
677 verifies in total. The cost is the other refines (gi4: 14.6M verifies, mostly the {6}{G}{G} and {8} bills). Nearly
all of their candidates are rejected by the no-trade cover. This deck has a same-phase untapper, so a candidate must
keep the engine's float outright. Over 183,426 traced refines (diag build `mtg-rdiag`), the table's whole-tap
ceiling `suffix_max[0]` was never above E, the mana the engine's payment made. It equalled E in 55% of the refines
(those carry 14.6M verifies) and was below E in 45%. So no candidate can make more than the engine did, and 0 refines
found a payment.
`MTG_PAY_REFINE_NOTRADE_BOUND` (1dfd2bbd4, DEFAULT OFF) skips a no-trade refine when ceiling <= E and no face gains
life or energy. It is not proven exact, because the table's measured `net` can under-credit a source. With `_DIAG=1`,
gi4 had 210,824 eligible refines and 0 of them found a payment. With the lever on, gi4's refine time fell from 99.5 s
to 7.6 s and the game from 249 s to 214 s (still T6), but **units changed** (361,016 to 449,792). The refine's
verifies are priced work, so skipping them moves the search: this is a play change. gi13 is identical
(2,877,732 units). The default is the USER's call and would need an A/B.

### The gi35 runaway: an overrun FSLineWin kept applying (2026-12-20, second agent; scratch `g35/`, `ovr/`)

s2037 gi35 (d5 b20, payer off) spent 627,500,942 units and 12,676 s on one T8 decision (T7: 8.39M units, 182 s).
Neither the 25x overrun guard nor the 45 s priced ceiling stopped it. **Where:** stacks taken under gdb in T8
(`g35/gdb/gdb.log`) all read `FullSearchLine -> FSLineWin -> ApplyPlanDirect -> ApplyPlanDirectBody -> (PrepPlyMerge
or a breakpoint) SolveWithLookahead -> EnumeratePlansWithLand -> MainPreparationPlans`. The T8 root list held
33,567,992 candidates (206,008 real, the rest lazy put-back clones). The guards did fire: `Overrun()` was true. But
FSLineWin's candidate loop never read it. Every child FSLineWin returned at its entry guard, but each candidate's
APPLY runs first, and a Triple Triad apply re-solves its preparation stub. That cost 12.5M preparation children
charged past the budget, in millions of small preparation calls (each under 200 children).

**Fix (70bc4b492, `MTG_FS_OVERRUN_CUT`, default ON, `=0` restores the full scan):** the loop stops on
`budget->Overrun()` beside its existing `gamework::Abandoned()` stop. It applies only when the budget is finite, and
`Overrun()` never holds at an unlimited budget. The ladder rolls the overrun pass back anyway. The only thing lost is a
later candidate whose apply alone wins (the ladder's anytime rescue). So this re-prices the search and leaves every
line findable at unlimited budget.

**A preparation-local cut was tried and dropped.** That cut stopped the DFS on overrun with no completed endpoint and
returned an empty list. With only that cut active, gi35 died with SIGSEGV: `SolveWithLookahead` copies `cands[0]`,
and a window opened on a non-empty stack must answer priority with a stub. Ending the DFS on one default endpoint
instead would pick one option from several. So no such cut ships. The comment at `MainPreparationPlans`' frontier cut
records why. With the FSLineWin cut on, units are identical whether or not the preparation cut is also on (gi35
both arms).

| game | arm | before | after |
|---|---|---|---|
| s2037 gi35 | off | T8 decision alone 12,676 s (intractable) | wt 8, 279,768 units, 49 s |
| s2037 gi35 | on | wt 6, 123,003 units, 57 s | wt 6, 122,731 units, 58 s |
| s2216104 gi103 | off | wt 8, 3,111,373 units, 145 s | wt 8, 3,075,431 units, 138 s |
| s2216104 gi103 | on | wt 8, 15,281,484 units, 1,882 s | wt 8, 15,255,181 units, 1,855 s |

**64-game set (seed 2215001, `ab64/`, `cmp64.py`, one binary, the cut on and `=0`).** With the cut off (payer-on arm), every
game matches the earlier `on2` arm (units and win turn). With it on, 49 of 64 games are unit-identical. The other 15
change units only, and every change is a decrease (gi1 16,953 -> 16,937; gi10 581,937 -> 580,901; gi25 78,231 ->
77,759; ...). No win turn moves. Average win turn: on 5.2344 -> 5.2344, off 5.3125 -> 5.3125. The cut reads nothing
until `Overrun()` holds, so the 49 identical games are the ones where it never fired. On this set the cut buys no wall.
The pooled batch wall fell 767 -> 563 s with the cut OFF, which is the two exact per-node fixes (untapper hosts,
upkeep menu). With the cut on it was 586 s. The per-game ms sums are 4.40M (on2), 3.41M (cut off) and 3.67M (cut on);
that difference is pooled-batch timing noise, since units only fall. Payer-off arm with the cut: 771 -> 571 s.

**After the rebase onto 51bd617fd** (batch 3: the tail agent's exact cuts, with the upkeep-menu change re-applied over
its drawn-response runner): both 64-game arms are unit-identical to the pre-rebase cut-on arms (64/64 each; batch
wall 534 s on, 505 s off). gi35 (both arms) and gi103 (both arms) are unit-identical too. gi103 on now takes 1,315 user s (1,855 before the
rebase); the batch-3 cuts account for that. mtg-test passes 5311/5311 with the
cut on and with `MTG_FS_OVERRUN_CUT=0`.

gi103's on-arm cost is not an overrun scan. Its T6 window (7.18M game-work units against 55k decision units, 922 s)
is unchanged. Units move a little even on gi35's on arm and gi103's off arm. Overruns also fire inside nested passes (gi35 off T6:
52,219 to 51,947 units), where the loop used to run on to the end of its list. The cost left at gi35 T8 is unpriced:
20 s at 0 units. 60% is `PbLazyOrderFs -> PbLazyIndexOrder` stable-sorting the 33.5M-entry root index, and 25% is
enumerating it. That is the size of the put-back fan, not a budget leak.

### The overrun cut gets an allowance (2026-12-20, batch 4 smoke)

Batch 4's full smoke (rebased on b4e368a4e) failed 3 Extra Turns rows: 4 searched games T4 -> T5 (extraturns d5 s1001
gi13, gi80; extraturns2hg d5 s1001 gi13, gi24), none faster, 16 play-changed at the same score. With
`MTG_FS_OVERRUN_CUT=0` gi13 wins T4 again; the payer is not involved. Extra Turns finds its kills in a candidate whose
APPLY alone wins after the pass has overrun -- exactly the anytime rescue the immediate stop gave up.

Fix: after the loop's first `Overrun()` read it keeps scanning for a further `MTG_FS_OVERRUN_CUT_K` x the budget's
limit in decision units (default 25, the overrun guard's own factor; `=0` is the old immediate stop), then stops.
The allowance scales with the budget, so it is a re-price and nothing is unfindable at a larger budget.

| probe | K=0 | K=5 | K=25 | K=100 |
|---|---|---|---|---|
| Extra Turns 4 slower games | all T5 | all T4 | all T4 | all T4 |
| Triple s2037 gi35 payer off | wt 8, 49 s | | wt 8, 1,180,041 units, 84 user s | wt 8, 3,880,047 units, 112 user s |

(gi35 payer off took 12,676 s for its T8 decision uncut. The payer is ON by default, where gi35 was 57 s uncut.)

### Deferred (2026-12-20, second agent; not being worked on)

* **Pay-refine oracle gap.** No-trade refines enumerate 14.6M verifies on gi4 and find nothing, because the table's
  ceiling never beats E. `MTG_PAY_REFINE_NOTRADE_BOUND` (DEFAULT OFF) skips them, but it moves units (a play change),
  so it needs a held-out A/B and the USER's call. An exact version needs `net` to be proven never to under-credit a
  source.
* **Untap-host memo.** 5f293380c builds the host list once per backtracker node instead of four times. A memo across
  nodes (keyed on the board, since the hosts depend on the board and not the node) is not built and is not proven
  exact.
* **Spell menu.** Spell children are never an endpoint's last choice: 991,738 children in the 64-game on arm, 19% of
  preparation children. Not started.
* **Census tutor-name labels.** `prepcensus::PrintTutors` printed garbage bytes for row names in one run. This is a
  diagnostic only and was not investigated.
* **gi35 T8 root ordering.** 20 s of unpriced work: a stable sort of a 33.5M-entry lazy put-back index
  (`PbLazyIndexOrder`) and its enumeration.
* **gi103 playout upkeep.** `CollectUpkeepResponses` under Triple Triad's trigger tutor pins: `CollectActions` 22%,
  `HumanPreTapOfferFor` 22%. The 7.18M game-work units in the T6 window are unchanged by every fix so far.
* **MTG_ENUM_CHARGE.** It is a USER question; the 64-game A/B is above.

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
* [x] Mana-choice cut (wip/triple-aura-payer-20261218; never reached the shared branch; carried onto wip/triple-mana-payer-20261220 on 2026-12-20, see "Mana taps into the payer" above). MEASURED (temporary per-source census, 64 g, seed 2215001,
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

## Landing readiness (2026-12-19, branch `wip/triple-landing-20261219`, scratch `build/scratch/claude-landing/`)

### Reference play-drift fix (e46794f47)
`Accomplished_Alchemist/claude_s12345681_gi12345680` replayed to a loss. Cause: ae57f73e7 made the DrawX enumerator
count the floating reserve once (AvailableManaPool already credits it), but `DecisionProvider::DrawXCandidates`'
human-play branch still subtracted `floating_mana.Total()` to undo the old double count, so it removed the float
twice; after the Crab Umbra loop (54 floating) the lethal Stroke representative fell to X = 0. Fix: the human branch
uses `max_affordable` as is (human play only; GT cannot move). Bisect: replays up to 805aec5a1, drifts from ae57f73e7.
VPC after the fix: all 11 Accomplished_Alchemist references and all Coin_Flip references pass. Unit test
"Stroke of Genius: a FLOATING pool funds the opponent's lethal X once" passes normal and under MTG_HUMAN_PLAY=1.
613ef6ddc cherry-picks the MSVC capacity CHECK guard (95880654d).

The same double count in `JumboCactuarProvider::PutTargetPolicy` (put mask sized from
`AvailableManaPool(s).Total() + floating_mana.Total()`) is fixed in 2222c81f9 with a unit test (4 Forests + 4 floating
green keeps both Cactuar and Surrak; the old code read 12 and kept Cactuar alone). Jumbo play change: 8 of 2,140
regression games change play, all on the same turn, every aggregate unchanged; digests move in jumbo_regression
d0_s2002 / d3_s2002 / d5_s2002 / d5_s3003 and in jumbo_smoke_d5_s1001 (1 game, gi172, T4 both). Other sites with the
same `AvailableManaPool(..).Total() + floating_mana.Total()` shape, left alone: AIEngine.cpp ~12801 (audit-only
counter), TurnSolver.cpp ~16879 (census), ~44530 `OptimisticTurnMana` (an upper bound: an over-count only loosens
it), ~163902 (argmax over TapTutorPut candidate names: the doubled float is a common offset unless a candidate changes the float),
SpellEffects.h ~55913 `UntapLoopBootOp` P (an abstract loop model whose ops the real payments validate). The last
can over-credit a boot op when mana floats; flagged, not changed.

### Regression tier (cdc0d76a8 + e46794f47 source, MTG_PGO=0, `reg.out`, logs `reg-logs/`)
451 pass, 50 FAIL vs committed GT (GT not accepted). Searched: slower 12, faster 297, play-changed 1183. d0: slower
59, faster 98. Every fingerprint equals the predecessor run (61fa81e0d line + PREP_PLY on) except
galadriel_regression_d3_s2002 4.68 -> 4.64 (the legend-route fold, below).

Per-deck net (loss-penalized, unwon = 9, tier vs GT; `deckdelta.txt`); negative = faster:

| deck | d0 | d3 | play depth | 2HG play |
|---|---|---|---|---|
| alchemist | 0 | | 0 | |
| breaching | | | 0 | |
| buyback | | | 0 | |
| coinflip | +13 | 0 | -1 | |
| creature_giving | -40 | -29 | -293 | |
| dragonstorm | 0 | | 0 | |
| edf | -1 | 0 | 0 | |
| extraturns | +21 | 0 | 0 | 0 |
| galadriel | | -2 | | |
| hinata | -5 | -6 | -17 | -3 |
| merfolkturns | +1 | 0 | -1 | |
| stuffy | -13 | -2 | -5 | -3 |

Every deck's searched net is <= 0. d0 net worse: coinflip +13, extraturns +21 (explained below), merfolkturns +1.

All 12 searched slower games recover at depth 8, budget 0 (turn <= the GT turn; `attrib/d8b0/`):
coinflip d5 s3003 gi12 4->5 (d8b0 T3); creature_giving d5 s2002 gi306 5->6 (T5), gi397 4->5 (T4), d5 s3003 gi258
4->5 (T4), gi408 4->5 (T4); extraturns d5 s3003 gi41 5->6 (T5); hinata d3 s2002 gi9 5->6 (T5), gi73 5->6 (T5); hinata
d5 s2002 gi109 5->6 (T5); hinata d5 s3003 gi37 6->7 (T6), gi91 6->7 (T6), gi110 7->8 (T7).

### Legend-route fold 787315f17 (MTG_LEGEND_KEEP_LAND_ROUTE_SCOPE, default ON)
Flag 0 vs the tier (flag 1), all 95 regression jobs of the 14 fetch/land-route + legend decks (cmcburn beasts cyclone
fivecolour minotaur landfall galadriel gods hydras spirits boars sea keepmana walls, with 2HG rows; 20,585 games,
`attrib/legend-off/`): every per-game digest identical except galadriel_regression_d3_s2002 gi2 (T5 both, play
differs), gi5 5->4 and gi9 5->4 (faster with the fold). No slower game. At depth 3, budget 0 the three games
finish T5 / T4 / T4 with the flag on AND off (`galb0/`), so the fold changes nothing a large budget can find; the
d3 b10 gains are budget freed from inert twins. Verdict: sound, keep default ON.

### Attribution (one-game jobs across prebuilt binaries; `attrib/pred.json`, `attrib.py rep`)
Numbering is the first-parent order from 3e8e42649; b017 = ab6793322 reproduces GT on all 117 sampled games.

| interval | decks moved | cause |
|---|---|---|
| #18..#24 (cfa974dae, 0c5875bdc, 9a9997988, ec8b45634, d5f730171, 192476787) | buyback, dragonstorm, edf, extraturns (+2hg), merfolkturns | split with a #24 build: every sampled game of these decks already moves at 192476787, none moves in #25..#56 (2546e7584 etc.) |
| #57..#153 (Orchard series) | hinata (+2hg), stuffy (+2hg), creature_giving, coinflip, breaching | the four Orchard decks; Breaching: a Sakashima's Protege copying the opponent's Forbidden Orchard is now tapped (pure upside) in the killing main phase, same turn; commit inside the series not split |
| #153..#165 (incl. ae57f73e7) | alchemist (same turn), more coinflip d0 (Braingeyser) | |
| after #165 | only galadriel d3 (legend fold) | |

* Extra Turns d0 (+21): gi72, gi315, gi322, gi457, gi859 won -> unwon, gi688 5 -> 6. Every old win cast Walk the
  Aeons with buyback more often than it sacrificed three Islands each (gi72: two buybacks for 3 Islands; gi457: four
  for 3), i.e. the old GT wins rested on an unpaid additional cost. cfa974dae ("Validate mandatory cast victims
  before mana payment", CR 601.2h) makes the cast illegal when the Islands are not there. Correctness fix, not a
  defect. (The handoff's "Myriad Landscape instead of an Island" reading of gi72 was wrong: both arms play the
  same lands; the old arm reaches Ulamog off a buyback it never paid.)
* EDF d0 gi594 7 -> 6: in #19..#24; the d0 runner now casts an Overgrowth drawn mid-turn before the second Trace of
  Abundance instead of after. Not split further.
* Buyback d5 gi22 (unwon both): in #19..#24. The new line plays NOTHING on turn 1 (hand: Exploration, two Simic
  Growth Chambers, Forest, Island, two Utopia Sprawls) and plays the old turn-1 lands on turn 2. The game is unwon
  either way, so the search's evaluation cannot tell the lines apart. A turn-1 idle with a land in hand is an odd
  tie break; flagged for a look, no aggregate effect.

### Open
* GT acceptance (smoke/regression) is the landing's; with 2222c81f9 add the Jumbo keys above.
* Buyback gi22 turn-1 idle tie break (above).
* `UntapLoopBootOp` float over-credit (above).
