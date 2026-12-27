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

## Deferred: shrinking the list itself (a play change, so it needs its own validation)

1. **F6 IDENTITY fold, Oko +1 at an identical permanent.** The four Food tokens are interchangeable Elk
   targets (and the two Birds when both are untapped and equally sick); one representative per identity
   class cuts Oko from 8 options to 4-5 and the list by ~40-50% on these boards. It belongs beside F1-F5
   in `PlaneswalkersProvider` (`DecisionProviders.cpp`, "PLANESWALKERS COST FOLDS"). Check the
   interaction with the plan's own Food sacrifices (which token a sac names) before calling it sound.
2. **A lazy or index-based candidate list** (`Action` is 680 bytes and every plan owns copies of its
   cands): the general fix for every deck whose turn is a wide cross product (NivMizzetCombo, Coin Flip,
   Boars and now Planeswalkers have each hit this shape). See `niv-putback-fan-memory.md` for the one
   lazy representation that exists (put-back clones only).
