# Storage Lands -- the shipped-budget (d5 b20) misses

Status: IN PROGRESS (2026-11-29, branch `wip/storage-lands-budget`, from d2409c02f). Brief:
`logs/storage-lands/budget-brief.md`. Ledger: `docs/design/analysis-Storage Lands.md` (Claude-play sweep).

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

Measurements: (pending build)

## Next

1. Build, unit, re-measure the repro set at b20 (win turns + units), census vs base (seed 79001, d0 / d3 / play /
   2hg play), d8 b0 for every slower searched game.
2. Look for the next unreasonable shape in the node lists once the fold is in.
