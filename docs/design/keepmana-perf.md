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
- *"Sure, dropping for just Emrakul and then testing to make sure we don't lose any lines seems good."* (2026-12-04,
  on the Eye cast exception: its two-option menu never applied to any of the 21 executed activations.)

## What was built

The code lives in `KeepManaProvider` (provider hooks only: they restrict or order options, and the search still
branches over what is left). There are two HeuristicArm levers (a third, the Eye cast exception, was deleted), both default ON and usable as per-job manifest flags:

| lever | effect |
|---|---|
| `MTG_KEEPMANA_LAND_PRUNE` | Every land search keeps one pick. A search that can find Breeding Pool (Nature's Lore, Misty Rainforest) takes the Pool, else a Forest. Every other search takes a Forest. Myriad Landscape takes its full count of two. |
| `MTG_KEEPMANA_EYE_PRUNE` | Eye of Ugin fetches Emrakul. With no Emrakul in the library it fetches Kozilek, then Ulamog. The fail-to-find is withheld, because it is dominated by not activating. |
| ~~`MTG_KEEPMANA_EYE_CAST_EXCEPTION`~~ | DELETED 2026-12-04 (code and flag; "delete, don't lever"). It kept Kozilek (else Ulamog) beside Emrakul when only the former was castable after the {7}. USER: *"Sure, dropping for just Emrakul and then testing to make sure we don't lose any lines seems good."* The lines check is below. |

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
- After the Eye exception deletion (src of `5b77c8159`): `mtg-test` 4575/4575 pass (3,773,001 assertions), scenarios
  698/698. Smoke was not re-run: the change since `d37765765` is KeepManaProvider only (plus the removed heurarm slot),
  and Keep Mana is not in the suite. The horizon lever stays OFF, so no other deck's play moves.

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

## Emrakul-only: do we lose any lines? (USER: *"... testing to make sure we don't lose any lines"*)

After deleting the cast exception (the tree is the Eye prune = one option: Emrakul, else Kozilek, else Ulamog), one
pooled batch on fresh held-out seeds (`emr/emr.json`, binary `bin/mtg.emr`, 4 threads, `MTG_EYE_TUTOR_TRACE=1`):
Emrakul-only (shipped) vs the unpruned tutor (per-job `MTG_KEEPMANA_EYE_PRUNE=0`, everything else as shipped). The
per-job flag routes to the same base menu as `MTG_UNPRUNE=tutor` (the deck's only tutor is the Eye); checked on the
two moved games: `MTG_UNPRUNE=tutor` and the flag give identical output.

| shape | avg unpruned -> Emrakul-only | units | play moved | slower | faster |
|---|---|---|---|---|---|
| d5 s7007 (120) | 6.1667 -> 6.1667 | 0.955 | 3 | 0 | 0 |
| 2HG d5 s7007 (60) | 6.4000 -> 6.4167 | 0.979 | 3 | 1 (gi50 6->7) | 0 |
| d3 b10 s8008 (30) | 6.1000 -> 6.0667 | 0.873 | 3 | 0 | 1 (gi17 8->7) |

- **Net 0 over 210 games** (1 slower, 1 faster).
- **The slower game recovers at d8 b0:** 2HG gi50 (seed 7057) is 6 in both arms at d8 b0. At d5 b20 the arms diverge
  from turn 2 (a Forest vs Breeding Pool land drop) and see different draws. In the unpruned game Emrakul is cast from
  hand on T6, and in its extra turn the Eye fetches Ulamog with 9 mana left after the {7} (Emrakul would need 13), so
  Ulamog joins the attack. That is exactly the deleted exception's case (it would have offered Kozilek, the USER's
  choice, beside Emrakul). At d8 b0 the Emrakul-only game reaches the Eye with 21 mana, fetches Emrakul, casts it and
  wins on T6 too. No salt test was needed.
- **Executed Eye activations where the unpruned search did NOT take Emrakul (`[eyetrace]`):** 5 of 34; every one took
  Ulamog, never Kozilek, never the fail-to-find.

  | game | turn | mana before the {7} | after | Emrakul castable? | win turn unpruned / Emrakul-only |
  |---|---|---|---|---|---|
  | 2HG gi50 (7057) | 6 | 16 | 9 | no (13), Ulamog yes (8) | 6 / 7 (recovers at d8 b0) |
  | 2HG gi51 (7058) | 7 | 8 | 1 | no; neither this turn (Ulamog is the cheaper cast next turn) | 8 / 8 |
  | d5 gi51 (7058) | 8 | 18 | 11 | no (13), Ulamog yes (8) | 8 / 8 |
  | d3 gi7 (8015) | 7 | 15 | 8 | no (13), Ulamog yes (8) | 7 / 7 |
  | d3 gi12 (8020) | 6 | 41 | 34 | yes, both (the winning turn: a tie) | 6 / 6 |

  The reason in every case but the last is the one the exception was built for: Emrakul is not castable after the
  {7} while Ulamog is (or is the cheaper one next turn). The unpruned search took Ulamog over Kozilek all five times,
  and not by menu position (Kozilek was listed first in d3 gi7). Both cost 8 with the Eye and neither has haste.
  Kozilek's cast trigger draws four; Ulamog's exiles two target permanents. Why the search prefers Ulamog was not
  investigated, because no win turn depends on it here: in gi50 Kozilek is castable too, so the deleted exception
  (Emrakul or Kozilek) would have reached the same T6 kill. The prune follows the USER's order (Kozilek, then Ulamog)
  when Emrakul is gone. Only one of the five activations changed a win turn, and that game recovers at d8 b0.
- **Verdict: no line lost.** Emrakul-only keeps the deleted code's quality (net 0) and does slightly less work
  (units -2% to -13%).

## Smoke

`THREADS=5 MTG_PGO=0`, Release `92494f04b`, makespan 72m51s. Scenarios 698/698 pass. Rows: 266 pass, 5 fail. The 5
failures are exactly the expected pre-existing movers: the 4 Gods rows (gods d0/d3/d5, gods2hg d5) and Cyclone d5
s1001. Keep Mana is not in the suite, and every other row is byte-identical. No GT was accepted.

## Shuffle luck: the slower (and faster) games move with the post-fetch shuffle, not with a lost option

Base's Misty Rainforest crack was ALREADY a single forced pick (the on-play fetch width was 1 before the prune, at the
base order's top pick, Forest). On Misty the prune swaps one fixed pick for another (Forest -> Breeding Pool); it does
not remove a searched option. Nature's Lore ({Pool, Forest} -> Pool) and Myriad's count ({2, 1, 0} -> 2) are the
real narrowings.

**The draws after the fetch.** A fetch shuffles. With the same RNG and a library of the same size, the shuffle puts
every card in the same place except the one that was swapped (base leaves a Pool where on leaves a Forest). gi20:
identical draws T1-T5, the swapped card is not drawn, but the boards differ by a Pool vs a Forest and the T4 search
then chooses differently (base casts Omnath; on casts Search for Tomorrow, whose own shuffle changes T6 onwards: base
draws Pool, on draws Omnath then Kruphix). gi12: identical T1-T3 draws, T4 is the swapped card (base Pool, on
Forest). The next shuffle (Myriad's) removes different physical Forests, and from there the draws diverge wholesale.
Each fetch outcome is a different future. The games are deterministic but chaotic in the fetched card.

**The test (`build/scratch/kmperf2/luck/`, one pooled batch, 3 threads, Release `92494f04b`).** A luck effect is
symmetric and a lost option is one-sided, so the same base/on pairs were replayed under different real-shuffle salts
(`shuffle_salt`; the opening hand and mulligans stay fixed, every mid-game shuffle changes, in the real game and in
every bottom trial):

| game (A/B result at salt 0) | salt 0 base/on | salts 1-6 base/on |
|---|---|---|
| d5 s3003 gi12 (slower) | 6/7 | 8/8 7/7 7/7 8/8 7/7 7/7 |
| d5 s3003 gi20 (slower) | 6/7 | 6/6 6/6 7/7 7/7 7/7 7/7 |
| d5 s3003 gi40 (slower) | 7/8 | 7/7 8/8 6/6 8/8 6/6 8/8 |
| 2HG gi7 (slower) | 7/8 | 6/6 5/5 6/6 6/6 6/6 6/6 |
| 2HG gi12 (slower, Eye) | 7/8 | 6/6 6/6 7/7 7/7 6/6 7/7 |
| d5 s3003 gi22 (faster) | 6/5 | 5/5 6/6 5/5 6/6 6/6 5/5 |
| 2HG gi28 (faster) | 8/7 | 8/8 8/8 7/7 7/7 6/6 7/7 |
| d5 s2002 gi19 (faster) | 6/5 | 6/6 6/6 6/6 6/6 6/6 6/6 |
| d3 s2002 gi6 (faster) | 7/6 | 5/5 5/5 6/6 6/6 6/6 6/6 |

- Salt 0 reproduces all 9 moved games of the A/B (as single-game batch jobs).
- **Salts 1-6: 54 pairs, 54 ties.** The 5 slowdowns and the 4 speedups all vanish under any other shuffle.
- Whole rows at salt 1: d5 s3003 (60 games) **3 faster, 3 slower, net 0** (avg 6.0667 both); 2HG s2002 (30 games)
  **1 faster, 1 slower, net 0** (6.2333 both). Units on/base at salt 1: d5 s3003 0.659, 2HG 0.746.

**Verdict: shuffle luck.** The moved games are specific to one shuffle realisation and are symmetric in sign.

### Why gi12 and gi40 do not recover at d8 b0, and why that is still luck

| game | base d5 b20 | on d5 b20 | base d8 b0 | on d8 b0 | landonly d8 b0 | eyeonly d8 b0 |
|---|---|---|---|---|---|---|
| d5 s3003 gi20 | 6 | 7 | 6 | **6** | -- | -- |
| 2HG gi7 | 7 | 8 | 7 | **7** | -- | -- |
| 2HG gi12 | 7 | 8 | 7 | **7** | -- | -- |
| d5 s3003 gi12 | 6 | 7 | 6 | 7 | 7 | 6 |
| d5 s3003 gi40 | 7 | 8 | 7 | 8 | 8 | 7 |

(Single-game runs, `rep/run2.sh <arm> <shape> <gi> 8 0`. Each took seconds to a few minutes, including the bottom trials
at d8 b0.)

- gi20, 2HG gi7 (the same kept hand in both arms) and 2HG gi12 **recover**: the on arm reaches base's win turn at
  d8 b0. At d5 b20 base found the faster line through shuffle luck (above), not because the prune removed it.
- gi12 and gi40 do **not** recover. The LAND prune causes both (landonly == on, eyeonly == base, at d8 b0 too). At
  d8 b0 the bottom trials and the game are exhaustive and **clairvoyant**: the search sees the real library order
  through every shuffle. Choosing a fetch target therefore chooses which future follows, and base's Forest pick on
  these two seeds happens to lead to a faster future (gi12: base keeps Eye and wins T6 off the Eye discount; under
  the prune the Eye hand's trials lose a turn after the Pool fetch, so on bottoms the Eye). The salt table shows the
  same two games tie under six other shuffles. The "option" lost is the choice of shuffle outcome, which only a
  clairvoyant goldfish can exercise.
- One-sided by construction: base keeps MORE land-search options (Nature's Lore's second target, Myriad's partial
  counts), and in a clairvoyant search every extra option is an extra draw at the shuffle lottery. So the unpruned
  search should be very slightly optimistic on average. The salted rows bound the size: net 0 over 90 games, and
  0 of 54 targeted pairs moved. See the blind-search A/B below for the non-clairvoyant check.
- No corrected rule is proposed: nothing in the prune loses a line a non-clairvoyant player could choose.

### Blind-search A/B: does the land prune cost anything when the search cannot see the shuffle?

`blind/blind.json`, binary `92494f04b`, `blind_salt=1` (the search cannot see through a shuffle), base (both prunes
off) vs on, d5 s3003 60 games + 2HG s2002 30 games, one pooled batch.

| shape | avg base -> on | units on/base | play moved | faster | slower |
|---|---|---|---|---|---|
| d5 s3003 | 6.9667 -> 6.9667 | 0.856 | 23/60 | 4 | 4 |
| 2HG s2002 | 7.2667 -> 7.2333 | 0.896 | 14/30 | 3 | 2 |

- d5: faster gi2 7->6, gi20 7->6, gi10 no-win->7, gi21 no-win->8; slower gi26 6->7, gi28 6->7, gi47 5->6, gi54 7->no-win
  (no-wins: base 2, on 1).
- 2HG: faster gi13 8->7, gi24 7->6, gi27 8->7; slower gi9 7->8, gi22 6->7.
- **Verdict: no loss.** Without clairvoyance the moves are symmetric (7 faster, 6 slower over 90 games, d5 avg
  identical, 2HG 0.033 turns faster), the same lottery the salted luck rows showed. The prune keeps its unit cut
  (-14% / -10%).
- **Blind-search A/B (the non-clairvoyant check, `blind/blind.json`, `blind_salt=1`):** the search sees an honest
  re-randomised library (known positions kept), in the game and in the bottom trials. d5 s3003 (60 g): base 6.9667,
  on 6.9667, **4 faster, 4 slower, net 0**; 2HG (30 g): 7.2667 -> 7.2333, **3 faster, 2 slower, net -1**. Units on/base
  0.856 / 0.896. With clairvoyance removed, the prune costs nothing and is symmetric.


## Step 2: where the bottom-trial units go, and the trial horizon clip (EXPERIMENT, default OFF)

**Trial cost by turn** (`MTG_BOTTOM_TRIAL_TRACE`, salt-1 rows of the luck batch, `luck/btrial.py`). Losing trials are
86-92% of trial units, and their units are front-loaded: turn 1 ~23-34%, turn 2 ~18-22%, turn 3 ~12-19%, while the
trial's final turn (the strict stop S) is only 5-9%. A won trial's late turns cost ~0 (its line is committed).

**Winless certificate: not worth building.** It could end a losing trial only near S, where the units are not. The
upper bound on its prize was the final-turn share (5-9%). Under the horizon clip below the last two turns of losing
trials are 4-5%, so the bound is lower still. A sound bound for Omnath's retained-mana power was never going to be
cheap.

**Why 2HG costs more.** On the same seeds (s2002, salt 1, on arm) 2HG and standard d5 run the SAME trials: 234, with
the same 29 won / 205 lost split. 2HG costs 1.52x the units (8.00M vs 5.25M). The 30 life pushes the incumbents later
(more trials capped at 6-7 vs 4-5, avg trial 5.64 vs 5.25 turns), and every turn costs more (losing-trial T3 7K vs
4K units, T5 5K vs 1K), because fewer lines win inside the horizon, so fewer searches finish early.

**The clip (v1): `MTG_BOTTOM_TRIAL_HORIZON` (HeuristicArm, default OFF).** A trial capped at S plays with search
horizon S (`AIEngine::RolloutWinTurnFrom`). This is complete at unlimited budget and a play change under a budget.
Release default path is byte-identical (d3 on-arm digest and units match ab1).
- Regression rows, units hz/on: 2HG 0.652, d5 s3003 0.688, d5 s2002 0.741, d3 0.679. Paired: 3 slower
  (s2002 gi12 7->8, gi21 7->8, s3003 gi18 6->7), 0 faster.
- Held-out (s5005 d5 120 g, 2HG s5005 60 g, d3 s6006 30 g; `hz/ho.json`): units 0.772 / 0.709 / 0.780; **11 slower,
  0 faster, net +11 turns over 210 games** (d5 +6, 2HG +5, d3 0). FAILS the adoption bar.
- The three regression slowdowns recover at d8 b0 (hz == on at d8 b0: 7, 6, 6).
- **Root cause: train/serve mismatch, not a lost line.** Every slower game kept a different hand. The clipped trial of
  the chosen bottom DID win where it predicted (T7, T6, T6), often earlier than on's trial (gi21: T6 vs T7). But the
  real game plays horizon 8, not the trial's horizon S, so it does not replay the trial and lands at 8, 8, 7. In the
  unclipped arm the trial and the real game run the same policy, so the prediction comes true.
- **v2 (built, A/B pending):** BottomCards records each trial's stop; when the chosen bottom's trial won inside its
  horizon S, the real game plays with horizon S through round S (`AIEngine::m_real_horizon_cap`,
  `GameEngine::RunGame` / `PlayOutFrom`), then max_turns. Still complete at unlimited budget. Same lever, default OFF.

**v2 A/B (`hz/hz2.json`, binary `d37765765`, one pooled batch, 4 threads; on arm = `ho.out` / `ab1.out`).** The
`ho_on_d3_s6006` row reproduced byte-identically in the same batch (digest 5b33dabae54dbc03, units 3105020), so the
default path is unchanged.

| shape | avg on -> hz2 | units hz2/on | slower | faster |
|---|---|---|---|---|
| held-out d5 s5005 (120) | 5.9917 -> 5.9667 | 0.765 | 0 | 3 (gi3, gi59, gi87: 7->6) |
| held-out 2HG s5005 (60) | 6.2000 -> 6.1667 | 0.699 | 0 | 2 (gi10, gi24: 7->6) |
| held-out d3 s6006 (30) | 6.1333 -> 6.1333 | 0.775 | 0 | 0 (same digest) |
| regression d5 s2002 (60) | 6.1000 -> 6.0833 | 0.734 | 0 | 1 (gi21 7->6) |
| regression d5 s3003 (60) | 6.0500 -> 6.0333 | 0.691 | 0 | 1 (gi28 6->5) |
| regression 2HG s2002 (30) | 6.5667 -> 6.5333 | 0.645 | 0 | 1 (gi12 8->7) |

- **0 slower, 8 faster over 360 games** (held-out: 0 / 5 over 210, net -5 turns), with units -23% to -36%. No slower
  game, so the d8 b0 recovery check has nothing to check. v1's three slower regression games (s2002 gi12, gi21, s3003
  gi18) are all equal or faster under v2.
- The predictions now come true: of 258 games with a winning chosen-bottom trial, the real game won on the trial's
  predicted turn in 257 (best trial res vs the game's win turn, from `[btrial]`). The one miss, 2HG s2002 gi7 (7 predicted,
  8 played), is 8 in the on arm too.
- **Verdict: passes the adoption bar on Keep Mana.** It stays default OFF. It is engine-generic (every deck with bottom
  trials), so turning it on needs the USER, a smoke run and a held-out A/B across the decks with bottom trials.

## Clean gate re-measure (prunes only, Emrakul-only Eye), with a v2 arm

`gate2.json`, binary `5b77c8159` src (`bin/mtg.gate`), one pooled batch, 4 threads (cores 1-3,5), `MTG_PGO=0`. It holds
Keep Mana as shipped, Keep Mana with `MTG_BOTTOM_TRIAL_HORIZON` (v2), and Hinata's rows (weighted first), all in the
same run. It is the "prunes only" reading. The sibling's discard buckets and main-2 deferral are not in this tree.

| ms/game (pooled per depth/format) | std d3 | std d5 | 2HG d5 | worst | / Hinata worst |
|---|---|---|---|---|---|
| Hinata | 4,680 | 9,808 | 9,248 | 9,808 | 1.00x |
| Keep Mana (shipped) | 9,725 | 13,226 | 29,650 | 29,650 (2HG) | **3.02x** |
| Keep Mana + v2 horizon | 6,306 | 7,034 | 18,318 | 18,318 (2HG) | **1.87x** |

- CPU-time ratios agree (3.03x / 1.87x).
- **The shipped arm's ratio is noisy across runs.** ab1 measured 2.59x for the same prunes. Units per game match ab1
  (d5 s2002 even has the identical digest e42282d5e788f50d), so the play is the same and the move is wall noise. The
  host load average was 27-32 on 24 cores through the run (other sessions), and the identical-digest d5 s2002 row ran
  in 0.54x of its ab1 wall while d5 s3003 ran in 1.14x. Read the shipped prunes as **~2.6-3.0x Hinata**, at the line
  either way.
- **v2 against shipped in the same run** (the fair comparison): worst shape 0.62x wall, and 0.64-0.74x units on every
  row. Paired win turns over 165 games: 2 faster (d5 s3003 6.0500 -> 6.0333, d5 s2002 6.1000 -> 6.0833), none slower.
  The 2HG avg is the same.
- Only v2 brings Keep Mana clearly under 3x (1.87x). It is engine-generic and default OFF. Adopting it is the USER's
  call, and it needs a smoke run plus a held-out A/B on the other decks with bottom trials first.
