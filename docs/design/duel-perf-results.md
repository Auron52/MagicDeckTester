# Duel perf: where Enchanted Evening's RDW turn budget goes (duel perf agent, 2026-12-05)

Branch `wip/duel-perf` (from `wip/duel-s1` 3faefc1f0). Scratch `build/scratch/duel-perf/` (run.sh, e071/, samp/).
Frozen baseline binary `build/frozen/duel/606a03097dc9/mtg` (= HEAD:src of 3faefc1f0).

## 1. Where the units go (elementals e071, EE on the play, race + develop + respond)

Instruments: `MTG_TURN_CENSUS` (per-decision unit sites), `MTG_P16_TRACE` (per-decision ladder passes),
`MTG_FS_ROOT_DUMP=1` + `MTG_FS_ROOT_DUMP_SIM=1` (every root plan of turn 1, its tail, every rollout under it).
Runs: `build/scratch/duel-perf/e071/c1..c4`, one thread, frozen binary.

The census rows include the mulligan's bottoming games and the other side's forecasts of EE (same seed). The real
EE turns are the rows whose board is the real game's (T1: hand Forest, Sprawl, 2 Foothills, FoV, Grove, empty bf);
their units sum to the `[duel-cost]` fresh total exactly (12,782 + 38,431 + 21,680 + 3,378 + 3,702 = 79,973).

| real EE turn | units | ladder passes (P16: units / win) | committed depth |
|---|---|---|---|
| T1 | 12,782 | H1 12,782 / win 7 | 1 |
| T2 | 38,431 | H1 2,679 / none, H2 35,752 / win 10 | 2 |
| T3 | 21,680 | H1 21,680 / win 9 | 1 |
| T4 | 7,080 | H1 3,378 (+ second-main root 3,702) | 1 |

* **99.8% of every pass is horizon-leaf work** (P16 leaf units: T1 12,762 of 12,782). By site (T1): rollout_step
  4,760, greedy_fallback 4,639, la_cand 2,069, la_bp_wave 1,294; 1,144 rollout calls for 20 root plans.
* **The Parallax Wave response search is NOT in the units at all.** `LookaheadOpponentCombat` (SearchWaveBlocks,
  SearchBlocks, DefenderLeaf) charges no budget unit: it is CPU only. It cannot make the budget bind. Its CPU
  cost: EE's fresh turns cost 61 us/unit under RDW against 38 us/unit with race off and 43 with develop off (~1.6x).
* **Why a pass is expensive:** each root plan's tail is a DEPTH-1 rollout: at every simulated turn the rollout
  policy runs a 1-ply lookahead (each candidate plan of that turn followed by a d0 greedy rollout to the cutoff),
  so a tail costs ~turns x candidates x remaining turns. Under RDW many tails never win inside the 15-turn horizon
  ("win 16"), and until a root plan has a win there is no cutoff, so those tails run to turn 15.
* **The pass-1 cost is the floor:** pass 1 is always admitted (no start gate before it) and once admitted any pass
  may run to the overrun ceiling, 25 x budget (`kOverrunBudgetMult`). T2's pass 2 ran 35.8k (2x the budget) to
  completion. In the 48-duel sample (section 4) single EE turns reach 168k units (antilife e138: 3 turns, 503k).
* With develop off (same pair) T1 is ALSO a single depth-1 pass (11,269 units, committed depth 1): the binding
  start gate is not specific to RDW. What differs is the size of the passes (RDW tails without a win run long).

### e071 T1: why the idle pass was chosen (it is not a cut)

Pass 1 completed (12,782 < 18,000) over all 20 root plans; the root's options were all scored before anything else.
Root dump (`e071/c3/batch.err` lines 834-873):

| root plan | tail win |
|---|---|
| Foothills -> Temple Garden (pay), Sprawl naming W | 8 |
| the same with Sprawl naming U, B, R, G | none (16) |
| Foothills -> Forest / Forest, Sprawl (any colour) | none |
| land only (4 variants) | none |
| pass (defer) -- enumerated LAST | **7** |

So the idle line won outright, 7 against 8, in the depth-1 rollouts: rollout noise of the d1 playout under the
forecast, not a tie broken toward doing nothing and not a budget cut inside the turn. The ladder could not afford
pass 2 (estimate 12.8k x growth against 5.2k left); at 100 ms pass 2 runs (H2 137k units there) and picks a land.
(The handoff's "at 100 / 500 ms it plays Foothills + Sprawl" is confounded: the top-level `budget_ms` also changes
the MULLIGAN, which kept a different card -- hand 47,16,36,57,58,6 vs 47,17,16,36,57,58. See section 4 for the clean
in-duel-only budget knob.)

## 2. Sound collapses made

### 2a. Utopia Sprawl's colour fan -> {W, G} (EnchantedEveningProvider::EtbChoiceCandidates, default ON)

Every root and in-window Sprawl cast was fanned over five colours. Every coloured pip in EE's list is W or G (EE's
hybrids are {W/G}) and nothing in it reads the colour of mana spent, so a U / B / R Sprawl's extra mana pays only
generic costs, which W or G mana also pays: U, B and R are each dominated by W (and G) on every line, and identical
to each other. A dominance fold (the JumboCactuar / Hydras / Sea Creatures precedent), nothing unfindable at any
budget; proof re-checked at runtime over EE's hand, library, graveyard and battlefield (any U / B / R or colourless
nonland card -> the full fan). `MTG_UNPRUNE=etbcolor` opens the full fan.

Measured on e071 T1 (`e071/c4`, steps per root plan): the U / B / R root plans and their tails were 1,496 of 4,728
simulated turn-steps (32%); the same copies appear at every Sprawl cast inside the d1 rollout policy.

### 2b. Lazy counterfactual forecasts (ForecastAlt::Turns, MTG_DUEL_ALT_LAZY, default ON)

(see section 3)

## 3. CPU, not units: the other side's forecast of EE

## 4. How many RDW duels the binding budget affects

## 5. Budget ordering verdict and proposal

## 6. Open USER questions
