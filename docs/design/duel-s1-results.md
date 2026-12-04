# Duel S1: experiment results, cost anatomy, and how to make 1v1 affordable

Status: 2026-12-04. Branch `wip/duel-s1`. Plan: `docs/design/duel-s1-plan.md`. Spec:
`docs/design/true-1v1-scoping.md` (branch `wip/true-1v1-scoping`) section 3.1. Driver: `scripts/duel_compare.py`
(`make` / `report`; the report logic is `scripts/duel_report.py`). Raw report of the run below:
`logs/duel/exp2-report.md`.

The USER, 2026-12-04, verbatim (the full set is in `logs/duel/duel-s1-handoff.md`):

> "For 1v1 we need to be careful about adding lossy heuristics but at the same time try to find ways to get a fully
> accurate result without it being extremely slow. [...] We'll need to find an option that is performant enough
> (though it won't be fast) while being relatively accurate. This is definitely a tricky task."

> "it would be nice to have a mode that can work for control decks that doesn't require expensive 1v1 games in the
> mulligan profile."

> "it should beat most creature decks, except insane ones like Breaching Dragonstorm. I would expect an over 50% winrate
> at least against the decklists we currently have. Probably higher like 60% or so. Its weakness is decks that don't
> need a board beyond lands to win, have significant removal for enchantments or counterspells."

> "One thing I should note, though, is that without a mulligan profile it is somewhat expected that the other decks
> would win out more often. So EE will be punished by its lack of a profile."

## 0. Summary

SUMMARY_PENDING

## 1. What ran (exp2)

* ONE pooled `mtg --batch` on 24 threads (`build/scratch/duel/exp2`, 6,308 jobs, binary
  `build/frozen/duel/2343bbe4705e/mtg`): 13 gauntlet decks x 100 pairs (50 per EE parity, sampling seed 20261204)
  drawn from the control-mode cache (v2 arm (d), `ee-v2-d-results.json`: EE's 200 control games x each deck's 10
  opposite-parity baseline seeds). Arms A, B, Bnb, Bnr on all 1,300 pairs; Brule on the first 50 pairs of each deck
  (650). Plus the 458 solo goldfish games the pairs are made of, one job per game. exp2 differs from exp1 in one
  thing: each side's mulligan runs on the GOLDFISH state (the pairing contract), so the kept hands equal the cached
  games' (checked: 5,850 / 5,850 duels, both sides).
* It ran in SEGMENTS: the duel binary's RSS grows ~3 GB per 10 minutes (section 5), so the parent ran it under
  `MTG_RSS_CAP_GB=34` in a `--resume` loop (`build/scratch/duel/exp2_loop.sh`: run2 + iter1-4, each killed by the
  cap after ~1.5 h, iter4 finished rc 0). Per-game stderr lines were merged across the segments with
  `scripts/duel_merge_segments.py` (5,850 `[duel]` lines, 11,700 `[duel-cost]` lines, no game printed twice). A
  resumed run prints `cpu=0` for every REUSED job (the partial records carry ms / units / digest, not CPU), so the
  merged `batch.out` takes each job's line from the segment that played it (ms / units / digest checked equal on all
  6,308).
* Side A = Enchanted Evening at its shipped setting (d5 b20, default route, NO keep table: its mulligan plays out
  every bottom). Side B = the gauntlet deck at its baseline setting. **All 13 gauntlet decks ship a keep table; EE
  does not** (the asymmetry the USER flagged; every comparison below carries it). max_turns 15; a pair is an EE WIN
  iff EE wins by round 12 (control mode's horizon). No duel reached round 12 undecided, so "by 12" = "by 15".
* Arms: A = control mode made explicit (no blocks, the gauntlet's effects reach EE as damage only, both sides lose
  only to the other side's damage); B = the two-way S1 duel (searched blocks, full channel); Bnb = B without the
  gauntlet's blocks; Bnr = B without the gauntlet's removal / bounce / tap on EE; Brule = B with RulePlan blocks.
* Identity: every solo game's digest equals the control-mode cache (EE 199/199 resolved; each deck 20/20, elementals
  19/19).

## 2. (a) Cost

| arm | duels | CPU s / duel mean | median | p90 | max | EE side | gauntlet side | x (EE solo + gauntlet solo) |
|---|---|---|---|---|---|---|---|---|
| A | 1300 | 58.6 | 9.3 | 149.2 | 1434.9 | 56.8 | 1.9 | 0.88 |
| B | 1300 | 59.8 | 10.6 | 152.3 | 1762.2 | 57.9 | 1.9 | 0.90 |
| Bnb | 1300 | 58.6 | 8.8 | 144.9 | 1547.7 | 56.9 | 1.8 | 0.88 |
| Bnr | 1300 | 59.5 | 10.2 | 150.7 | 1420.4 | 57.7 | 1.9 | 0.90 |
| Brule | 650 | 62.1 | 11.0 | 137.3 | 1504.7 | 60.4 | 1.7 | 0.87 |

EE's solo goldfish game (its control game, d5 b20) costs 69.0 s CPU. A duel costs ~0.9x (EE solo + gauntlet solo):
cheaper than EE's own solo game because the duel ends on round 4-6 while EE's solo game runs to its kill turn 6-7.
Per deck (B): 0.43x (breaching, round 3) to 1.19x (creature_giving, round 6); the gauntlet side is 0.0-14.4 s (mill).

**Where it goes (share of all duel CPU, both sides; `[duel-cost]`):**

| arm | setup (= the mulligan) | FRESH turns | LIVE turns (the duel's extra re-solves) | of which SKIPPABLE | block search |
|---|---|---|---|---|---|
| A | 87.4% | 12.3% | 0.2% | 0.0% | < 0.1% |
| B | 86.6% | 13.0% | 0.5% | 0.0% | < 0.1% |
| Brule | 89.3% | 10.4% | 0.3% | 0.0% | 0 |

* **The duel's cost IS EE's mulligan** (no keep table: every candidate bottom is played out as a full goldfish game).
  The interaction itself (LIVE re-solves + block search) is under 1% of a duel at S1 fidelity (no mid-turn windows).
* **L1, the shared mulligan (built in this slice, measured in section 6):** the mulligan is a pure function of the
  side's seed and play settings, and exp2 ran ~30 duels per EE seed (5,850 duels over 196 EE seeds), so sharing it
  removes ~29/30 of 86.6%: a projected ~84% of all duel CPU, i.e. a duel at ~10 s instead of ~60 s.
* **L3 (skip a provably unchanged re-solve) is worth nothing here** (0.0%): drop it from the plan.
* The cost section's model-based options (two-sided value leaf; race-aware objective; learned policies) stand as
  written in the plan; with L1 in place the next cost is FRESH turns (13%), i.e. ordinary search, which only a
  cheaper search or leaf can cut.

## 3. (b) Control mode's per-pair error, and EE against the USER's anchor

Share of pairs EE wins (by round 12 = by 15 here). `cm` = control mode's race_win on the same pair (chain E, v2
arm (d)); `B-cm` = paired difference (se); `disc` = discordant pairs (cm win & duel loss / cm loss & duel win).
Keep-table asymmetry on every row: the opponent has a keep table, EE has none.

| deck | cm | A | B | B-cm (se) | disc | duel median round | USER anchor | verdict |
|---|---|---|---|---|---|---|---|---|
| stompy | 21% | 8% | 11% | -10.0 (4.8) | 17 / 7 | 4 | creature deck: EE favoured | large miss |
| burn | 29% | 8% | 5% | -24.0 (4.5) | 25 / 1 | 4 | among EE's worst, sometimes winnable | worse than "sometimes" |
| dragons | 56% | 34% | 29% | -27.0 (4.7) | 28 / 1 | 5 | creature deck: EE favoured | large miss |
| critter | 26% | 9% | 11% | -15.0 (5.0) | 21 / 6 | 4 | creature deck: EE favoured | large miss |
| creature_giving | 13% | 28% | 56% | +43.0 (5.2) | 1 / 44 | 6 | -- | CHANNEL GAP: its gifted creatures never reach EE (plan 6.2) |
| antilife | 18% | 11% | 18% | +0.0 (4.7) | 11 / 11 | 4 | creature deck: EE favoured | large miss |
| mill | 33% | 100% | 100% | +67.0 (4.7) | 0 / 67 | 7 | boardless: EE's weakness | CHANNEL GAP: mill never reaches EE's library (plan 6.2) |
| spirits | 29% | 14% | 19% | -10.0 (4.6) | 16 / 6 | 5 | creature deck: EE favoured | large miss |
| merfolk | 30% | 8% | 9% | -21.0 (4.8) | 24 / 3 | 4 | creature deck: EE favoured | large miss |
| giants | 65% | 50% | 53% | -12.0 (4.1) | 15 / 3 | 6 | creature deck: EE favoured | near 50%, below 60% |
| elementals | 29% | 8% | 13% | -16.0 (5.1) | 22 / 6 | 4 | creature deck: EE favoured | large miss |
| pd | 69% | 61% | 51% | -18.0 (5.6) | 26 / 8 | 6 | -- | near 50% |
| breaching | 2% | 0% | 0% | -2.0 (1.4) | 2 / 0 | 3 | "insane": a loss | consistent |
| ALL (equal weight) | 32.3% | 26.1% | 28.8% | -3.5 (1.3) | 208 / 163 | | > 50%, ~60% | LARGE MISS |

* **EE's duel win share is 28.8% overall (B), and 19.9% over the 11 decks without a channel gap** (mill and
  creature_giving win or lose for reasons the channel does not carry yet). The USER expects > 50% and ~60%. By the
  USER's rule this is a model defect, not a finding about the deck.
* **What the losses look like:** EE's solo kill turn W is 6-7 in 82% of the pairs (5: 7%, 8+: 11%); the gauntlet
  decks kill EE on round 4 (median; 5-6 for dragons, giants, pd, creature_giving; 3 for breaching). Every one of the
  925 B losses is a pair whose solo EE game wins by 12. EE on the play wins 32.2%, on the draw 25.5%.
* **The likeliest root cause (plan 6.1):** each side's search keeps the goldfish objective (earliest own win) and its
  lookahead's opponent is PASSIVE: it never attacks inside the search. So EE never sees a line that dies on round 4,
  and has no reason to spend Parallax Wave / Oblivion Ring / Opalescence on attackers before they kill it. The race
  lookahead (arm R, built in this slice, default off) is the test of that; the re-run measures it.
* **The keep-table asymmetry is real but cannot explain a 30-40 pp miss on its own.** Its size is what the Bnk arm
  (the opponent's keep table detached) measures in the re-run.
* **Arms that isolate a duel feature:** Bnb (gauntlet never blocks) 28.5% vs B 28.8%: the gauntlet's blocks are
  worth ~0.3 pp to it. Bnr (no gauntlet removal / bounce / tap on EE) 29.9%: its interaction costs EE ~1.1 pp. A
  (control mode made explicit: no blocks, damage only, one-way life) 26.1%; A vs cm -6.2 pp (se 1.2): the gap
  between control mode's closed-form race and a played-out one-way race on the same pair.
* **Blocks searched (B) vs RulePlan (Brule)** on the 650 pairs that ran both: EE win share 26.3% vs 26.0%, paired
  +0.3 pp (se 0.8), 30 pairs differ (creature_giving 9, merfolk 4, pd 4, spirits 3, others 0-2); CPU per duel 62.4 s
  vs 62.1 s (x1.01; 3.4 searched block declarations per duel, block search CPU < 0.1% of a duel). Searched blocks
  cost nothing measurable and move little at S1's fidelity; that is consistent with the USER's ruling (search them,
  prune the obvious cases) and is no argument against it.

## 4. (c) Predictability from EE's solo game, and the cheap score

Target: arm B's EE win (by 12) per pair; models fitted offline and scored HELD OUT by EE game (10 folds).

| model | log loss | Brier | accuracy | AUC | max per-deck abs bias | mean per-deck abs bias |
|---|---|---|---|---|---|---|
| control mode race_win (no fit) | 1.972 | 0.285 | 71.5% | 0.670 | 67.0 pp | 20.4 pp |
| S0 LOWER race_win (no fit) | 2.057 | 0.297 | 70.2% | 0.632 | 71.0 pp | 17.8 pp |
| constant (base rate) | 0.601 | 0.205 | 71.2% | 0.500 | 71.2 pp | 22.3 pp |
| logit: control mode (cm_win, K-E, play) | 0.511 | 0.169 | 76.3% | 0.737 | 68.2 pp | 17.7 pp |
| logit: control mode + S0 LOWER | 0.506 | 0.166 | 77.1% | 0.755 | 68.0 pp | 17.4 pp |
| logit: EE solo features + gauntlet K / board | 0.470 | 0.155 | 77.8% | 0.803 | 50.4 pp | 12.8 pp |
| logit: all of the above | 0.456 | 0.149 | 79.3% | 0.817 | 50.2 pp | 12.6 pp |
| logit: all + deck (the CHEAP SCORE) | 0.319 | 0.103 | 85.8% | 0.917 | 0.9 pp | 0.3 pp |

* Control mode's raw race_win is worse than a constant on log loss (it is confidently wrong on the channel-gap decks
  and on the creature decks). Fitted, it reaches AUC 0.74.
* The cheap score (EE solo-game features + the gauntlet game's K and board + a per-deck intercept) reaches AUC 0.92
  held out, and per EE game it correlates 0.75 with the duel share (control mode 0.41; 196 EE games with >= 3 pairs,
  6.6 pairs on average). Its per-EE-game MSE vs the duel share (0.0244) is BELOW the duel's own sampling noise
  (~0.032), i.e. the model error is not separable from duel noise at 6.6 pairs per game; control mode's per-game
  model error sd is 0.246, which a duel estimate matches with ~3 duels per EE game.
* **Caveat that decides how much this is worth:** the cheap score is fitted to THIS duel model, which misses the
  USER's anchor by 30-40 pp (section 3). It predicts S1's duel well; whether it predicts real play is exactly as good
  as S1 is. Refit it after the race lookahead (and the channel gaps) move the duel toward the anchor. The per-deck
  intercept carries most of the gain (AUC 0.82 -> 0.92), so on a new deck it needs that deck's duels first.

## 5. The RSS growth

INVESTIGATION IN PROGRESS (2026-12-04 ~20:45 UTC; state and next steps in `logs/duel/duel-s1-handoff.md`).
* The allocator is **jemalloc** (linked by CMake), so glibc arena retention is ruled out. jemalloc's own stats on a
  24-thread duel batch (`build/scratch/duel/rss1/noshare`) at 7 min: allocated 9.2 GB, resident 10.2 GB: the growth
  is LIVE allocations, not fragmentation.
* jemalloc heap-profile diff t=150 s -> t=600 s (`build/scratch/duel/rss1/heap`, +295 duels, +4.8 GB): all on the
  duel SIDE threads' search path: the payable-mana cache (`McTier1Insert` 2.4 GB), manaoracle pay structures
  (`SnapPayFields`, `PayOption`, `BuildSources`, a map) ~1.5 GB, plan enumeration, TT stores.
* Reproduced on ONE thread by a standalone probe (`build/scratch/duel/tlsprobe/duelleak.cpp`, links libmtg-core.a):
  Merfolk vs Goblins d3 b20, jemalloc stats.allocated 18.9 -> 149.8 MB over 20 duels. Unchanged with
  `MTG_TIER2_OVERFLOW=0`, `MTG_LEGACY_MANA_CACHE_ACROSS_GAMES=0`, `MALLOC_CONF=tcache:false`.
* Valgrind memcheck (jemalloc intercepted, 2 duels d2, `tlsprobe/vg.txt`): NO leak at exit beyond the card DB load
  (0 still reachable, 29 KB definitely lost). So the memory is released by process exit, while jemalloc reports it
  live mid-run: the owner is freed at thread exit or static destruction, or jemalloc mis-accounts frees made by C++
  TLS destructors after its own per-thread state was torn down. Not resolved yet.

## 6. Gates on the second slice (shared mulligan, race lookahead)

Binary `build/frozen/duel/46072c4bd2af/mtg` (HEAD:src of ceba1cfdf; first build of the second slice, clean, no
compile fixes needed).

* **Unit suite:** 4424 / 4424 (`scripts/unit_par.sh`, 96 shards, 24 cores), Duel* 10 / 10 included.
* **Goldfish identity** vs the frozen v4 binary (`build/scratch/duel/identity/{base,new_s5}`): 12 / 12 jobs, 62 games,
  identical digest / avg / units. The two hooks (GameEngine's rollout opponent turn, TurnSolver's
  SimulateEndAndStartNextTurn) are inert outside a duel side thread.
* **Shared-mulligan identity** (`build/scratch/duel/s4/ident`, 54 mini duels + 13 solo games, `scripts/duel_ident.py`):
  old binary vs new with `share_mulligan: false`: 0 differences (54 duels, 67 jobs); new unshared vs new shared:
  **0 differences** -- not even the cold-cache change (the duel's turns no longer inherit the bottoming playouts'
  warm per-game caches) moved a line. Mulligan routes: 23 computed, 85 shared. CPU: duel sides 448.8 s -> 176.3 s
  (0.39x), all jobs 0.41x, on a set with only 2.3 duels per EE seed; exp2-sized runs (~30 duels per seed) save more
  (projection in section 2).
* **Race lookahead, EE game 72 vs stompy gi 3** (`build/scratch/duel/s4/race72/run`, arms B and R, logged): R does
  NOT change the game: EE's digest is identical in B and R and EE dies on round 4 either way, from 14 life to -13 in
  ONE attack (27 damage). Stompy Surprise is an elf-ramp deck into Natural Order / Craterhoof Behemoth / Ghalta; it
  dealt no damage in rounds 1-3, so at EE's round-3 turn the projected board's "attack with everything" clock was
  nowhere near lethal and no Wave line could look better. This is the known gap of the opponent model (it never
  develops: no haste, no pump, no tutor from hand), not a lookahead defect. The lookahead ran (`la=4787/5792`:
  4,787 opponent combats, 5,792 block declarations scored) and was CHEAPER than B here (EE side 1.2 s vs 1.5 s, 36k
  vs 46k units): lines that die are cut early. No need to drop the lookahead's blocks to RulePlan.

## 7. Next

NEXT_PENDING
