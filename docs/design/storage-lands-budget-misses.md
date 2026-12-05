# Storage Lands -- the shipped-budget (d5 b20) misses

Status: FOLDS VALIDATED, NOT LANDED (2026-12-04, branch `wip/storage-lands-resume`, on 86685e82e; commits 5ab4d0f7a,
b62522adb, aa5497ff5). Ledger: `docs/design/analysis-Storage Lands.md` (Claude-play sweep). The 2026-11-29 table
below is the old base (d2409c02f); the 2026-12-04 measurements are further down.

## The repro set on d2409c02f (before this branch)

`--seed S --game-index g --games 1 --depth 5`, one pooled batch per budget (build/scratch/slb/rep/).

| game | seed gi | b20 | b100 | b1000 | Claude |
|---|---|---|---|---|---|
| r1 g2 | 50503 2 | 5 | 5 | 5 | 5 (fixed upstream: the F1-F4 / A-B fixes) |
| r1 g4 | 50505 4 | 6 | 6 | 6 | 6 (fixed upstream) |
| r1 g6 | 50507 6 | 7 | 6 | 6 | 6 |
| r1 g7 | 50508 7 | 6 | 6 | 6 | 5 from a DIFFERENT mulligan (Claude kept 6, the engine went to 5) |
| r1 g8 | 50509 8 | 6 | 6 | 5 | 5 |
| r2 g0 | 50601 0 | 6 | 6 | 5 | 5 |
| r2 g2 | 50603 2 | 6 | 5 | 5 | 5 |
| slow  | 77008 7 | 7 (1.65M units) | 7 | 7 | -- |

## Where b20 spends its units (MTG_TRACE=search + MTG_TURN_CENSUS + MTG_FSW_TRACE)

* The root host is FullSearchLineHybrid. On the early turns (T1-T3) the b20 ladder commits **pass 1 only**: the
  start gate admits pass 2 only when `pass1 x 6 (kDefaultGrowth) <= 1.10 x remaining`, i.e. pass 1 <= ~2,790 units
  of the 18,000. Pass 1 costs 3,220-6,955 at T1 in the miss games, so 60-80% of the budget is left unspent and the
  T1 land / Lotus Bloom suspend decision is a pass-1 (one rollout per root plan) tie-break.
* The lines Claude found are pass-2 / pass-3 finds at T1: r2g2 T1 pass 2 = 51,956 units (b100 commits it, win 5);
  r1g6 T1 pass 2 = 29,087; r2g0 T1 pass 3 = 162,788 (b1000). Measured pass-2/pass-1 growth: 5.3x-9x.
* A pass's cost is root plans x leaf cost; a leaf is the 1-ply rollout (every simulated turn enumerates its
  candidates and plays each out greedily: units ~41% rollout_step, ~40% greedy_fallback, ~17% la_cand).
* WASTED SEARCH FOUND: plan subsets that cast a ritual or crack a mana ability and spend the mana on nothing.
  r2g0 T2 root (pass 1): 20 of 40 plans were "Seething Song + crack Tinder Farm" (the Song cannot be paid off two
  mana -- apply realises "crack Tinder Farm for nothing"), "crack Tinder Farm" alone, or those + the {0} Lotus
  suspend. Across the d5 b1000 search's turn-2 nodes: 60 of 246 scored plans. In the 1-ply leaf's turn-3
  candidate lists (r2g2): 108 of 630 were "Seething Song" alone.
* The slow game (77008 gi7) is a mull-to-5: almost all of its 1.65M units are the bottoming TRIAL games (each
  candidate bottom played out as a full game -- no keep table yet). The keep table removes that cost.

## Change 1 -- the spend-nothing fold (StorageLandsProvider::PrunesRitualWithoutSpend)

`MTG_SL_RITUAL_SPEND_PRUNE` (DEFAULT ON; =0 disables). Opts the deck into the existing SPEND-form prune
(TurnSolver SubsetRitualSpendsNothing; first user Shadowborn) as a sound dominance fold: the soundness argument for
this deck is in the code comment (no storm / prowess / cast trigger; surge matched by casting the ritual in the
surge's main; no card cares about the sacrificed land). Viewer and MTG_UNPRUNED keep the full menu.
Unit tests: test_storage_lands.cpp ("a ritual or Tinder Farm crack that nothing spends is folded ...").

## Change 2 -- the phantom-ritual fold and the no-land family fold (b62522adb)

`MTG_SL_RITUAL_PHANTOM_PRUNE` (StorageLandsProvider::PrunesUnfundableRitual; TurnSolver SubsetRitualUnfundable) and
`MTG_SL_NO_LAND_FOLD` (StorageLandsProvider::NoLandPlanDominated), both DEFAULT ON. All three fold flags are per-job
heurarm slots since aa5497ff5 (one pooled batch carries the before arm).

### Soundness review (2026-12-04) -- all three judged SOUND, arguments in the code comments

* **No-land family.** Coupling: from "land L played now" mimic any line of "L held"; wherever the held line plays L
  (a later drop, an Exploration drop, a Burgeoning put) the played line declines that optional drop / put, and until
  then the states differ only by L on the battlefield vs in hand. Burgeoning fires on the opponent's turn and only
  ever puts the land in LATER than playing it now (holding it for Burgeoning just wastes this turn's drop);
  Exploration is an extra drop; Emrakul's extra turn has its own drop. Nothing reads hand size except the cleanup
  discard. No main-deck card draws mid-turn (the defer family's other job, playing a land drawn later in the phase,
  has no input), no card has landfall (LandOrderMatters false, so the land-after-casts clones that copy the defer
  family are never built), and life is not a resource here (Stomping Ground's shock is free). The idle pass survives
  (IdlePassMissing; unit-checked).
* **Spend-nothing.** Surge (the only spells-cast reader), Irencrag Feat's cap (a Feat cast for nothing only removes
  casts), the sacrificed Tinder Farm (nothing reads it), and the new case: a LATER spend this turn (a breakpoint
  continuation, or a main-2 surge Fall riding the count) can be moved into the ritual's own segment, where it also
  gets the float, so "ritual now, spend later" is always dominated. No storm / prowess / cast trigger in the list.
* **Phantom ritual.** The ritual is uncastable in every order (upper bound on mana: post-land pool incl. storage
  counters and Lotus Bloom on-demand, every float, the nets of the other rituals and cracks; colour ignored); it
  declines for any member that could add mana or lower a cost. Both worlds realise one of the subset's own
  sub-subsets. Surge cannot be enabled by an uncast ritual.

### Unit

storage lands 12/12; full suite 4567/4567 (3,772,743 assertions) at aa5497ff5.

## Measurements (2026-12-04, worktree binary at aa5497ff5; arm B = the three folds off = the base, verified: s6
reproduces the shipped 31,022 units / digest 871bfc44; arm F = defaults)

Repro set (d5, win turn / units):

| game | B b20 | F b20 | B b100 | F b100 | B b1000 | F b1000 |
|---|---|---|---|---|---|---|
| 50503 g2 | 5 / 32,283 | 5 / 27,938 | 5 / 55,865 | 5 / 91,427 | 5 / 169,432 | 5 / 90,817 |
| 50505 g4 | 6 / 34,113 | 6 / 27,358 | 6 / 75,457 | 6 / 84,985 | 6 / 242,228 | 6 / 92,488 |
| 50507 g6 | 7 / 17,899 | 7 / 39,804 | 6 / 62,807 | 6 / 41,851 | 6 / 707,961 | 6 / 483,034 |
| 50508 g7 | 6 / 469,380 | 6 / 359,498 | 6 / 1,130,672 | 6 / 789,354 | 6 / 2,013,603 | 6 / 1,275,577 |
| 50509 g8 | 6 / 158,457 | **5** / 23,669 | 6 / 439,526 | **5** / 143,062 | 5 / 436,716 | 5 / 123,260 |
| 50601 g0 | 6 / 22,824 | 6 / 46,405 | 6 / 168,416 | 6 / 64,695 | 5 / 265,023 | 5 / 219,856 |
| 50603 g2 | 6 / 44,509 | 6 / 54,239 | 5 / 96,539 | 5 / 52,476 | 5 / 321,338 | 5 / 267,263 |
| 77008 g7 | 7 / 1,647,395 | 7 / 1,177,022 | 7 / 5,045,692 | 7 / 3,721,729 | 7 / 25,401,610 | 7 / 14,508,637 |

Reference s6 gi5 (USER T5), d5 b20: B T6 / 31,022 -> **F T5 / 14,039**. With the turn-1 land order on top (FA/FAS)
T5 / 12,527; with MTG_LAZY_LEAF_BUDGETED T5 / 4,141. `ref_bench.py --deck Storage_Lands` with F: **6.000 vs human
6.100, 0/10 short** (s2 gi1 one turn faster than the USER).

Census (paired, no-win = 9; seed 79001 / held-out 81001):

| cell | B | F | faster / slower | units B -> F |
|---|---|---|---|---|
| d0 (1000) | 8.528 / 8.523 | identical | 0 / 0 | -- |
| d3 b10 (150) | 6.500 / 6.753 | 6.473 / 6.713 | 6/2, 10/5 | -28% / -29% |
| d5 b20 (300) | 6.493 / 6.553 | 6.457 / 6.510 | 11/2, 17/5 | -26% / -24% |
| 2hg d5 b20 (150) | 5.787 / 6.160 | 5.733 / 6.127 | 8/1, 7/2 | -25% / -26% |

Every slower searched game (17) checked at **d8 b0: all 17 reach the base's turn or better** (81001 d3 gi11 7 -> 6;
the rest equal). List: 79001 d3 gi0, gi12; d5 gi36, gi217; 2hg gi88; 81001 d3 gi11, 40, 63, 102, 124; d5 gi61, 102,
124, 195, 287; 2hg gi98, 124 (`build/scratch/sl-budget/d8b0.out`).

### The turn-1 land order (s6 diagnosis Fix A; USER-OWNED default, ships OFF)

FA = MTG_SL_T1_TAPPED_FIRST, FAS = + MTG_SL_T1_STORAGE_FIRST, both on top of F:

| cell | F | FA | FAS |
|---|---|---|---|
| d5 b20 79001 / 81001 | 6.457 / 6.510 | 6.453 / 6.503 (1/0, 2/0 faster/slower) | same as FA |
| d3 b10 | 6.473 / 6.713 | 6.467 / 6.713 (1/0, 0/0) | same as FA |
| 2hg d5 b20 | 5.733 / 6.127 | identical | identical |
| d0 (greedy executor) | 8.528 / 8.523 | 8.520 / 8.530 (10/4, 2/6) | 8.523 / 8.526 (10/8, 5/6) |

Searched cells: small gain, no slower game. d0 mixed (net -8 / +7). Units unchanged (wall in a
pooled batch is contention noise, not quoted). With the folds in, s6 is already T5 without it.

### Ladder economics (shared code, NOT changed)

b20 -> b100 recovers 50507 g6 and 50603 g2; 50601 g0 needs b1000. MTG_LAZY_LEAF_BUDGETED (FL) on the 81001 d5 cell:
6.513 vs F 6.510 (16 faster / 16 slower) -- no aggregate gain although it fixes s6 and 50603 g2.
(relaxed-alpha arm: see below)

## Next

1. The USER's call on MTG_SL_T1_TAPPED_FIRST / _STORAGE_FIRST (numbers above).
2. Land the folds: pooled smoke + regression (storagelands GT moves), accept.
3. Ladder shape for this deck at its value-leaf run (rollout_from / sampled_gate screen), not a shared-gate change.

## 2026-12-05: Fix A deleted (USER)

The turn-1 land order (MTG_SL_T1_TAPPED_FIRST / MTG_SL_T1_STORAGE_FIRST, and the DecisionProvider::PreferOpeningTappedLand
hook it added to the land ranker) is DELETED on the USER's ruling ("Sure, let's delete Fix A."). The budget folds already
reach s6 gi5's T5 without it, and its held-out effect was within noise. The measurements above are kept as history.
