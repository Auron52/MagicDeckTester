# Keep Mana -- perf round 2: the USER's land and Eye of Ugin prunes (2026-12-04)

Branch `keepmana-perf` (local). The parent folds this into `analysis-Keep Mana.md`.

## USER rulings (verbatim)

- *"We should optimize for performance to get down the cost of Keep Mana rather than just accepting it."*
- *"We should prune land searches to 1 option each and Eye of Ugin searches to 1 option (Emrakul) in most cases."*
- *"For lands you get Breeding Pool with anything that can get it (Nature's Lore, Misty Rainforest) and Forest with
  everything else, unless we are out of the desired target."*
- *"Let's say always take Kozilek over Ulamog in goldfish."*
- *"That makes sense. I'm not sure if the Kozilek or Ulamog being castable this turn is going to be better, but we'll
  try it out. Emrakul next turn could still be better."*

## What was built

The code lives in `KeepManaProvider` (provider hooks only: they restrict or order options, and the search still
branches over what is left). There are three HeuristicArm levers, all default ON and usable as per-job manifest flags:

| lever | effect |
|---|---|
| `MTG_KEEPMANA_LAND_PRUNE` | Every land search keeps one pick. A search that can find Breeding Pool (Nature's Lore, Misty Rainforest) takes the Pool, else a Forest. Every other search takes a Forest. Myriad Landscape takes its full count of two. |
| `MTG_KEEPMANA_EYE_PRUNE` | Eye of Ugin fetches Emrakul. With no Emrakul in the library it fetches Kozilek, then Ulamog. The fail-to-find is withheld, because it is dominated by not activating. |
| `MTG_KEEPMANA_EYE_CAST_EXCEPTION` | When the mana left after the {7} cannot cast Emrakul this turn but can cast Kozilek (else Ulamog), the menu is {Emrakul, that one}. |

- Human play (viewer, claude-play) is unchanged. `MTG_UNPRUNE=landpick` / `fetch` / `tutor` reopen the full menus.
- Myriad's count axis: the USER asked for "1 option each". Fetching fewer lands only costs mana in a list with no
  landfall or graveyard payoff, and thinning the library never decides a game by turn 8.
- Nature's Lore -> Breeding Pool gets no land-put credit (`LandSearchCreditGroups` clears credit when any pick is
  nonbasic). That was already true before the prune, so no line is lost.
- Diagnostic: `MTG_EYE_TUTOR_TRACE=1` prints one `[eyetrace]` line for each Eye activation the real game executes. The
  line has the job, seed, turn, target and the provider menu recomputed on the live state. It is play-neutral (it only
  reads).

## Validation

- Unit (`mtg-test`, full build at `92494f04b`): 4575 cases. One existing case failed:
  `Keep Mana B: Eye of Ugin's tutor` asserted the engine's full menu. It now pins the Eye prune off and adds one check
  with the prune on (Emrakul alone). After that fix, all 24 `Keep Mana*` cases pass (881 assertions), including the 6
  new ones in `test_keep_mana_search_prunes.cpp`.
- Smoke: see "Smoke" below.

## Cost and quality: one pooled batch

The batch used 5 threads on cores 1-5 with `MTG_PGO=0`, Release `92494f04b` (16 jobs, 945 games). It ran Keep Mana's
four regression rows under three arms, plus Hinata's four searched regression rows. The base arm is LAND+EYE off.
Its units and digests are identical to round 1's at `5e747118c`.

Per shape (seeds pooled per deck key, depth and budget), thread-wall ms/game and units/game:

| shape | base ms/g | on ms/g | on/base | base units/g | on units/g | on/base | avg win base -> on |
|---|---|---|---|---|---|---|---|
| keepmana 2HG d5 b20 | 31,036 | 26,807 | 0.864 | 423,784 | 357,814 | 0.844 | 6.5333 -> 6.5667 |
| keepmana d5 b20 | 21,298 | 15,379 | 0.722 | 305,583 | 216,719 | 0.709 | 6.0667 -> 6.0750 |
| keepmana d3 b10 | 11,352 | 9,548 | 0.841 | 170,502 | 134,943 | 0.791 | 6.0667 -> 6.0000 |

Hinata in the same run (pooled): d5 b30 10,340 ms/g (the worst), 2HG 9,213, d3 4,902.

**Gate (worst Keep Mana shape vs Hinata's worst, same run): base 3.00x, on 2.59x, noexc 2.56x.**

**The ratio is noisy, so read 2.59x with caution.** The base arm does exactly the same work as round 1 (identical
units and digests), yet it read 3.00x here and 4.08x in round 1. Per unit, Keep Mana 2HG was 87.4 us/unit in round 1
and 73.2 here, while Hinata was 131.9 and 150.2. Scaling round 1's 37.05 s by the deterministic unit ratio (0.844)
gives about 31.3 s, which is 3.4x round 1's Hinata. The cut itself is solid: -16% units on the worst shape and -29%
on standard d5. The margin under 3x depends on which run's per-unit speeds you believe. A suite-wide pooled
measurement (`suite_gate.py --measure-all`) is the real gate.

### Paired win turns, base -> on (165 games; regression seeds, not held out)

| shape | turn-moved | faster | slower | net |
|---|---|---|---|---|
| d3 s2002 (15) | 1 | gi6 7->6 | -- | -1 |
| d5 s2002 (60) | 1 | gi19 6->5 | -- | -1 |
| d5 s3003 (60) | 4 | gi22 6->5 | gi12 6->7, gi20 6->7, gi40 7->8 | +2 |
| 2HG d5 s2002 (30) | 3 | gi28 8->7 | gi7 7->8, gi12 7->8 | +1 |

Net +1 turn over 165 games (+0.006 t/game). Play moved in 41 of the 165 games.

Every slower game, from single-game replays that reproduce the batch (`build/scratch/kmperf2/rep/`):

- **d5 s3003 gi20 (6->7).** Same mulligan and opening. On T2 Misty Rainforest cracks for Forest in base and for
  Breeding Pool under the USER's rule. The fetch shuffles the library, so the draws differ from there on: base draws
  Pool, Pool; on draws Omnath, Kruphix. This is shuffle luck after the USER-ruled pick, not a pruned line.
- **d5 s3003 gi12 (6->7).** The bottom choice differs. The trials now run under the prunes, so base keeps
  {Misty, Emrakul, Horizon Stone, Eye, Wilderness Reclamation} while on keeps {Misty, Forest, Emrakul, Horizon Stone,
  Wilderness Reclamation} (Eye bottomed). Then T1 Misty -> Pool vs Forest, and the shuffle again.
- **d5 s3003 gi40 (7->8).** The bottom choice differs (base keeps two Emrakuls, on keeps two Kruphix). From T3 on,
  Misty -> Pool vs Myriad.
- **2HG gi7 (7->8).** Same mulligan and opening. On T1, base suspends Search for Tomorrow off Boseiju and on does not.
  Both menus offer the suspend, so this is the search spending its d5 b20 budget differently once the prunes removed
  other branches. The T3 shuffle from Search then changes the draws. This is the clean candidate for the d8 b0
  recovery check.
- **2HG gi12 (7->8).** This one is caused by the **Eye exception**: base 7, on 8, noexc 7. The bottom choice differs
  (noexc keeps Emrakul, on keeps Kruphix, bottoming Emrakul). In the bottom trials, the exception's {Emrakul, Kozilek}
  menu makes the hands without Emrakul score better.

### Per-game attribution (USER: *"We shouldn't really be expecting things to get slower under the prune. That probably implies something is off."*)

Each slower game is replayed with one prune at a time (d5 b20, single game, `rep/summary2.txt`). landonly =
`MTG_KEEPMANA_EYE_PRUNE=0`, eyeonly = `MTG_KEEPMANA_LAND_PRUNE=0`.

| game | base | on | landonly | eyeonly | eyeonly noexc | first divergence | prune involved |
|---|---|---|---|---|---|---|---|
| d5 s3003 gi20 | 6 | 7 | 7 | 6 | -- | T2 Misty crack: Forest (base) vs Pool, shocked untapped (on). Same draws through T5, then T6 Pool (base) vs Omnath (on) after the fetch shuffle. T4: base casts Omnath, on casts Search for Tomorrow. | LAND (Misty target) |
| d5 s3003 gi12 | 6 | 7 | 7 | 6 | -- | Mulligan bottom: base keeps Eye, on bottoms Eye and keeps a Forest. Then T1 Misty Pool vs Forest. Base wins T6 off Eye's discount (two Emrakuls). | LAND (in the bottom trials; Misty) |
| d5 s3003 gi40 | 7 | 8 | 8 | 7 | -- | Mulligan bottom: base keeps 2 Emrakul, on keeps 2 Kruphix | LAND (in the bottom trials) |
| 2HG gi7 | 7 | 8 | 8 | 7 | -- | T1: base suspends Search for Tomorrow, on does not. The T3 resolution shuffles, so the T3 draws differ (Wilderness Reclamation vs Myriad). The same option is in both menus. | LAND (indirect: the T1 search, no land pick executed yet) |
| 2HG gi12 | 7 | 8 | 7 | 8 | 8 | Mulligan bottom: three different bottoms (base Stone+Emrakul, on Exploration+Emrakul, noexc Exploration+Kruphix) | EYE (prune itself, not only the exception; with LAND on and the exception off it is 7) |

Ruled out:
- **The fallback picking a target that is not in the library.** `OrderPicks` only reorders the picks the engine built
  from the library, so it cannot name a missing card.
- **Nature's Lore taking Breeding Pool tapped.** The Pool's entry is still searched. In the logs Nature's Lore's Pool
  enters shocked and untapped, and the base search took Pool for Nature's Lore as well (2HG gi7 T3).
- **Myriad's full count thinning Forests.** No slower game runs short of Forests (9 Forests, 3 Pools in the list).
- **The Eye exception.** It moved one game (2HG gi12), but eyeonly with the exception off is also 8, so the Eye prune
  itself is involved there.

Misty Rainforest's autonomous crack was already width 1 in base, at the base order's top pick (Forest). The prune
changes WHICH single land it takes (Pool) and removes no option. Structurally Pool >= Forest here: it makes G or U,
it is untapped for 2 life, and it leaves basics for Search for Tomorrow and Myriad. Pool can lose only through the
post-fetch shuffle. **This is not yet proven: the d8 b0 recovery runs are still owed** (handoff-2).

Recovery at `--depth 8 --budget-ms 0`: NOT YET RUN (owed; see `logs/keepmana/perf2-handoff-2.md`).

## The Eye exception: how often it fires, and which option the search takes

Measured from `[eyetrace]` (real games only) and the on vs noexc arms:

- The real games executed 21 Eye activations in the on arm (17 games of 165). At execution the recomputed menu was
  **always one option (Emrakul)**. The exception's two-option menu never applied to an activation the real game made,
  so the split of the search's picks is **Emrakul 21 / 0**.
- It still moved play through the search and the bottom trials: on vs noexc differ in 3 of 165 games (2 in d5 s3003
  with the same win turn, 1 in 2HG). Units are the same (1.000x).
- **Exception vs Emrakul-only (same seeds):** identical in d3 and d5 s2002. d5 s3003 has 2 games where play moved but
  the win turn did not. 2HG gi12 is 8 with the exception and 7 without. **Net: the exception is +1 turn over 165 games,
  with no win anywhere.**
- For comparison, the unpruned base search fetched Emrakul in 17 of 18 executed activations and Ulamog once. It never
  fetched Kozilek and never took the fail-to-find.

## Smoke

`THREADS=5 MTG_PGO=0`, Release `92494f04b`, makespan 72m51s. Scenarios 698/698 pass. Rows: 266 pass, 5 fail. The 5
failures are exactly the expected pre-existing movers: the 4 Gods rows (gods d0/d3/d5, gods2hg d5) and Cyclone d5
s1001. Keep Mana is not in the suite, and every other row is byte-identical. No GT was accepted.

## d8 b0 recovery

(pending)
