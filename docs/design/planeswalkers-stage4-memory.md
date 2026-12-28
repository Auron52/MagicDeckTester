# Planeswalkers Stage 4: why the card-score phase hits the RSS cap (2026-12-27)

`scripts/analyze_deck.py decks/Planeswalkers/Planeswalkers.cod` (mtg-analyze, "Card scores (1000 games,
depth=5)") died at the engine's RSS watchdog four times: cap 12 G at 127/1000 games dispatched (32
threads), cap 15 G at 363, cap 17 G at 190 (32 threads), and cap 17 G at 110 (taskset to 20 CPUs: 13.8 G
at 72 dispatched, 17.7 G at 110). The tracked pools were small (`fsl=0M`, `plan=~600M`).

## What holds the memory: one searched main's candidate list, per in-flight game

Not a leak, and nothing accumulates across games. Every jemalloc heap profile (Profile build,
`MALLOC_CONF=prof:true,prof_gdump:true`) puts 93-98% of the live heap in ONE kind of object: the plan list
of a searched main (`EnumeratePlansWithLand` -> `EnumeratePlansCoreOnBoard` / `PlainOdometerDfs` ->
`consider()`'s `plan.actions`, plus `AppendSubdecisionAxes`' clones), reached through
`SolveSecondMainInSearch` inside `SimulateToEnd` rollouts. In the analyzer, 88-93% of it sits under
`AIEngine::BottomCards` -- the mulligan bottoming that plays every bottom candidate out as a full game,
which Stage 4 runs on every mulligan because no keep table exists yet.

The list is the full cross product of the walkers' loyalty options. `MTG_AXES_MEM_TRACE=2` (a diagnostic
added with this note: the list's skeleton histogram, hand and battlefield, once per process for a list of
100,000+) on single game `--seed 5000005 --game-index 5 --depth 5 --budget-ms 20` (no profile):

```
[axes-shape] pre_combat=1 hand=[Vivid Grove,Garruk, Primal Hunter,Vivid Crag,Reflecting Pool,Interplanar Beacon,...]
             bf=[...,Doubling Season,Teferi, Time Raveler,Ral Zarek,Doubling Season,Oath of Nissa,Nissa, Voice of Zendikar,
                 Birds of Paradise,Oko, Thief of Crowns,Kaya, Orzhov Usurper,Food Token x4]
[axes-shape] plans=190608 actions=1151874 distinct_skeletons=10449 distinct_actions=20 sizeof(Plan)=880 sizeof(Action)=680
  act 23838 k16:Oko, Thief of Crowns@1 t1000 / t1001 / t1002 / t1003   <- four IDENTICAL Food tokens as Elk targets
  act 23814 k16:Oko, Thief of Crowns@1 t3 / t5                          <- two Birds of Paradise
  act 31752 k16:Teferi, Time Raveler@1 t3 / t8 / t35 / (none)
  act 63600 k16:Ral Zarek@0 / @1, Nissa @0 / @1, Kaya @0 / @2 ...
```

Five walkers on the battlefield (Teferi 6 options counting "not now", Ral 3, Nissa 3, Oko 8, Kaya 3) times
Garruk's cast, the Food activations and the land choice: 190,608 plans, 1.15M Actions at 680 bytes =
~1.4 GB for one list, rebuilt 66 times in that game alone (`MTG_AXES_MEM_TRACE=1`). That game peaks at
2.0 GB alone (`/usr/bin/time`), 4 of 12 sampled games exceed 1.3 GB, and the long games -- the ones in
flight at any moment of a pooled run -- are exactly these boards. The pool allocator's retention cap (64
MB/thread) and the tier-1 TT (8 MB/thread) are bounded and small.

## Fixed (result-neutral): memory-aware admission in the card-score loop

`AnalyzerEngine::RunForRecords` no longer starts a new game while the process RSS is at or above
`MTG_ANALYZE_ADMIT_PCT` percent of the RSS cap (default 50; 0 = off) and another game is in flight; held
workers re-admit one per 2 s. Game `gi` is seeded by `gi` alone and written to `records[gi]`, so the
schedule cannot change a record: Burn, `MTG_ANALYZE_SCALE=10 --seed 4242`, 4 threads, admission forced
(`MTG_ANALYZE_ADMIT_PCT=3`, holds engaged) produced a byte-identical profile JSON to the pre-change binary.
Measured on Planeswalkers: see the table below.

| run (Profile build, seed 777, `taskset -c 0-13` = 14 workers, `MTG_RSS_CAP_GB=4`) | result |
|---|---|
| before (no admission) | **died at the cap** (4.03 G) after 1,008 s, 45/1000 dispatched; 3.00 G max by 666 s |
| after (admission at 50% = 2.00 G) | 2.74 G max over 666 s, admission engaged, under the cap -- the window was cut at 666 s by a box-wide OOM reboot (06:07 UTC), so this is NOT a completed comparison |

No accumulation across games: 12 games run sequentially in ONE `mtg` process (`--games 12 --seed 5000000
--threads 1`, d5 b20, 46 min sampled every 2 s) return to 0.12-0.5 G between heavy turns and never exceed
1.6 G, the same as the games' standalone peaks (1.33 G / 2.0 G for gi 3 / 5 run alone). An 8-worker
analyzer heap profile at minute 5 and minute 25 has the same composition (plan lists 93-94%; TT, game
caches, memos and the pool together < 2%).

What cap Stage 4 needs: admission bounds how many games START while memory is high; it does not bound a
game already in flight. Expect the process to sit near the admit line (cap/2) plus the growth of the games
in flight when it was crossed -- a single game here peaks at 1.3-2.0 G. With the default 50%, `MTG_RSS_CAP_GB=17`
holds new games at 8.5 G and leaves ~8.5 G of headroom for in-flight excursions (four or more games peaking at
the same instant). If it still trips, lower `MTG_ANALYZE_ADMIT_PCT` (e.g. 35) rather than the thread count:
the admission line throttles only while memory is actually high, a thread cap throttles all the time.
Stage 4 will be slower than an unthrottled run while held (it was already ~100-900 s per game).

## Shrinking the list: F6, the Oko +1 identity fold (2026-12-28, DONE, default ON)

`PlaneswalkersProvider` fold **F6** (`MTG_PW_ELK_IDENTITY_FOLD`, `EnvOn(..., true)`; `=0` is the unfolded A/B arm; full
proof in the "PLANESWALKERS COST FOLDS" block of `src/ai/DecisionProviders.cpp`): an own Oko +1 is offered at ONE member
per identity class of Elk candidates (our permanents with equal `RemovalSelfTargetFoldKey`), the YOUNGEST (last in
battlefield order), plus the OLDEST of a noncreature class while a Nicol Bolas, Planeswalker that could +3 it is ours.
Run-time guard: token classes and mana-dork classes only. Why the youngest, and why the plan's own Food sacrifices are
safe: the only other actions that name a member are each Food's own activation (one per Food -- token activations never
take the equiv-tag source fold), a borrowed Oko +1 (never folded) and the identity-folded own-target options (Teferi -3,
Bolas, Planeswalker +3), which name the OLDEST member; so swapping a dropped member with the kept youngest maps every plan
onto a kept one, sacrifices of the Elked Food included. The one plan with no exact twin -- Teferi -3 and Oko +1 at the
same oldest Bird -- is dominated by the same plan with Oko +2. Bolas +3 at an Elked Food destroys nothing (a free +3),
which is why the oldest Food stays while he is around. Unit tests: `test/unit/test_planeswalkers_cost_folds.cpp` (F6
cases).

Measured (Release, single game, d5 b20, no profile, `MTG_AXES_MEM_TRACE=2`, box lane, `MTG_RSS_CAP_GB=6`):

| game | before: peak RSS / biggest list | F6: peak RSS / biggest list | note |
|---|---|---|---|
| gi 5 (seed 5000005) | 2.05 G / 190,608 | **1.46 G** / 132,288 | the doc's board; won T7 in both |
| gi 3 (seed 5000003) | 1.37 G / 58,416 | 1.43 G / 58,416 | no foldable Oko board: every list identical |
| gi 6 (seed 5000006) | 1.98-2.05 G / 80,736 | 2.02 G / 80,736 | no foldable Oko board: every list identical |
| gi 7 (seed 5000007) | 1.74 G full game (no trace); traced run stopped at T8 at 1.49 G with lists to 205,824 | **3.03 G** / 235,200 (28 lists >= 100k) | play diverged (F6 changes play): F6's T8 board is wider; not an F6 cost |

On the doc's own board (four identical Foods, two identical Birds) F6 takes the list from 190,608 to 95,280 plans (-50%;
Oko 8 options -> 4, derived from the before run's per-action counts); on gi 5's F6 board (four Foods, one Bird) 218,112
-> 124,512 (-43%). `MTG_PW_ELK_IDENTITY_FOLD=0` on the new binary reproduces the before binary exactly on gi 5 (same
output, the same 175 list sizes in order).

**What F6 does NOT fix.** gi 3 and gi 6 peak at 1.4 G and 2.0 G with lists of only 58k-81k plans: their heap is several
lists alive at once (the searched main inside nested rollouts), and their boards are hand-cast x walker products
(gi 6: Ajani / Liliana cast + activate variants, two Oath of Nissa, Oath of Liliana, Birds, with Narset, Nissa, Ral,
Vraska on board) with no identical-target redundancy left. So F6 lowers the worst Oko boards but not the per-game peak
distribution as a whole.

**Stage 4 verdict after F6 (2026-12-28; unchanged after F7, below):** not yet safe at full cores under a 17-18 G cap with the default
`MTG_ANALYZE_ADMIT_PCT=50`. Single games still peak at 1.4-3.0 G (gi 3, gi 6, gi 7 above), so a pooled run admitting
to ~8.5-9 G can still be overrun by a few concurrent heavy games. Options for the next run: a lower admit fraction
(~25-35%), and the two levers below.

## Shrinking the list: F7, the Food powerset (2026-12-28, DONE, default ON)

Flag `MTG_PW_FOOD_SOURCE_FOLD` (EnvOn, **default ON**; `=0` restores the powerset and is the A/B arm). Two pieces, one lever:

* **Engine** (`TurnSolver.cpp` `ActivationEquivTag`): a new provider hook,
  `DecisionProvider::TokenActivationSourceFoldAllowed(state, token)` (default false: no token is ever folded), lets a
  provider admit a TOKEN to the interchangeable-source fold that `PermIsPlainForFold` otherwise refuses. Membership is
  then exact identity, not plainness: the tag mixes the token's full `RemovalSelfTargetFoldKey` (every per-permanent
  field, attachments, other permanents' references to it) and its controller. `FinalizeFoldTags` still applies both of
  its conditions (identical actions; one action per source) and numbers members oldest-first, so a plan eats the OLDEST
  k of n identical Foods, never "which k". A non-token never reaches the hook (byte-identical for every other deck).
* **Provider** (`PlaneswalkersProvider`): admits our own non-Elked Food tokens, except while a Nicol Bolas,
  Planeswalker of ours is on the battlefield or in hand; and opts the deck into `FoldSearchOdometerOptIn`. That second
  part is load-bearing: the canonical prefix is applied on the SEARCH's own subset walk only for an opted-in deck (the
  greedy walk always applies it). Without it the Foods were tagged (verified in a plan dump: `e<tag>.0` .. `.3`) but the
  searched main still enumerated all 16 subsets. The opt-in also folds the list's other exact classes in the search;
  walkers rarely fold there (a walker's cast + activate variants share its hand slot, which fails condition 2).

**Soundness** (full argument at `PlaneswalkersProvider::TokenActivationSourceFoldAllowed`): every autonomous reader of
WHICH Food a plan eats in this list --
(1) each Food's own activation (condition 2);
(2) Oko +1: under F6 it names the YOUNGEST member y. A dropped {Elk y, eat S}: if y is not in S, k <= n-1 so the oldest
k exclude y, an exact relabelled twin; if y is in S, the Elk resolves first, so "eating" y is no sacrifice (sick: skipped;
else the Elk is tapped and {2} paid for nothing), weakly dominated by {Elk y, eat the oldest k-1}, which is kept. With F6
off, a borrowed +1, or a cast variant, every Food is a target, so any {Elk x, eat S} relabels exactly;
(3) Bolas, Planeswalker +3 names the OLDEST member of a noncreature class, which the prefix always spends, so the fold is
OFF while he is ours on the battlefield or in hand;
(4) Teferi -3 never targets our tokens; every other own-target option is human-only or creature-only;
(5) everything else is symmetric in identical Foods (the sacrifice, LKI death damage, life gained, artifact / token
counts, and later decisions on a board equal up to which identical Foods remain).
Human play is never folded.

Measured: flag ON vs `=0` on the SAME binary, paired, single games, d5 b20, no profile, `MTG_AXES_MEM_TRACE=2`, box lane
`MTG_RSS_CAP_GB=6` (lists >= 10k plans, post-breakpoint):

| game | `=0`: peak RSS / lists / sum of plans / max (>= 100k) | ON: peak RSS / lists / sum / max (>= 100k) | note |
|---|---|---|---|
| gi 5 | 1.18 G / 266 / 9,437,046 / 132,288 (14) | **1.08 G** / 384 / 7,822,800 / 132,288 (2) | every Food-board list shrinks ~3.2x: the twelve 122,878-124,512 lists -> <= 38,976; early ones 39,696 -> 12,480, 95,352 -> 27,960. The two 132,288 lists left are a NON-Food board (Sorin's Vampire tokens, Jace / Garruk / Nissa, Elspeth in hand), in both arms. Same result (won T7). |
| gi 3 | 1.36 G / 284 / 7,977,632 / 58,416 (0) | 1.43 G / identical lists | no Food board; RSS difference is run-to-run noise |
| gi 6 | 1.94 G / 600 / 17,447,850 / 80,736 (0) | 2.02 G / identical lists | no Food board |
| gi 7 | 2.98 G / 326 / 11,975,238 / 190,176 (28) | 3.00 G / 325 / 11,948,478 / 190,176 (28) | three Foods on board, but no plan of the 190k list activates one (the mana goes to casts): its width is hand casts (2 Oath of Liliana, 2 Doubling Season, Ajani) x seven walkers |

Unit tests: 5 F7 cases (`Cost fold F7*`: class + oldest-first ords with the provider, untagged without it; composes with
F6 -- the Elk target is the LAST ord; differing Foods split; OFF with Bolas in hand / on the battlefield; the hook admits
only our Food tokens) plus the opt-in; `Cost fold*` 20 / 20. Full `mtg-test` 5510 / 5512, the same two pre-existing
failures (fixed on origin by d462dbb24). `MTG_FOLD_VERIFY` (the twin-recoverability verifier) could not be run: with its
census it passes 6 G on gi 5 even at d3 and the lane cap aborts it.

**What F7 does not fix:** the same as F6 -- gi 3, gi 6 and gi 7 peak on lists that are walker x hand-cast products with
no identical sources, so their per-game peaks (1.4 / 2.0 / 3.0 G) are unchanged. The Food powerset was the biggest
REDUNDANT axis on the measured boards; what is left is real choice, which only a cheaper representation (item 2 below)
or the admission fraction addresses.

## Still open

1. ~~Identical Food tokens' activations are a full powerset.~~ DONE as F7 (section above).
2. **A lazy or index-based candidate list** (`Action` is 680 bytes and every plan owns copies of its
   cands): the general fix for every deck whose turn is a wide cross product (NivMizzetCombo, Coin Flip,
   Boars and now Planeswalkers have each hit this shape), and the only one that reaches gi 3 / gi 6. See
   `niv-putback-fan-memory.md` for the one lazy representation that exists (put-back clones only).
