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

Every root and in-window Sprawl cast was fanned over five colours. Every coloured pip in EE's list is W or G except
Enchanted Evening's two {W/U} hybrids, and nothing in it reads the colour of mana spent, so a U / B / R Sprawl's extra
mana pays only generic costs and {W/U} pips, all of which W mana also pays: U, B and R are each dominated by W on
every line. (The first build's proof check treated Enchanted Evening as blue and silently disabled the fold; fixed
in a5133ea6d -- the proof now reads the pips, hybrids included.) A dominance fold (the JumboCactuar / Hydras / Sea Creatures precedent), nothing unfindable at any
budget; proof re-checked at runtime over EE's hand, library, graveyard and battlefield (any U / B / R or colourless
nonland card -> the full fan). `MTG_UNPRUNE=etbcolor` opens the full fan.

Measured on e071 T1 (`e071/c4`, steps per root plan): the U / B / R root plans and their tails were 1,496 of 4,728
simulated turn-steps (32%); the same copies appear at every Sprawl cast inside the d1 rollout policy.

**Measured (48-duel RDW sample, section 4; `samp/fold_b20` vs `samp/frozen_b20`, same manifest, b20).** First 14
duels: 13 / 14 byte-identical (both digests), EE fresh-turn units on the first 8 702,034 -> 409,734 (-42%; antilife
e138 503k -> 258k, breaching e070 25.4k -> 10.0k). The one differing duel (creature giving e002) flips loss -> EE win:
the cheaper passes let the ladder go deeper there (a budget re-pricing, as the fold intends). All 48 duels (final):
**44 / 48 byte-identical, 1 winner flip (creature giving e002, EE loss -> win), 0 the other way**; EE fresh-turn units
on 45 matched duels 3,396,572 -> 2,672,050 (**-21%**; 15.7k -> 12.6k per turn); the 4 non-identical duels are where
cheaper passes changed what the b20 ladder reached.

### 2b. Lazy counterfactual forecasts (ForecastAlt::Turns, MTG_DUEL_ALT_LAZY, default ON)

`develop_alt` plays, for every noncreature nonland permanent of the forecast side, a second 3-turn game of that side
without it -- every round, up front. For B forecasting EE that is one extra 3-turn EE game per EE enchantment per
round, read only by a B lookahead line in which that enchantment is gone. Now each alternative is a frozen closure
(Y's engine copy, the alt state, the seed) played on a fresh scratch thread the first time a line reads it (the
lowest-burn choice reads every absent one, as before). Pure function of its inputs, so byte-identical by
construction; `=0` restores the eager loop. CPU only: forecasts charge no search unit.

Measured: `samp/new_lazy` b20 arm vs `samp/frozen_b20`: **46 / 46 duels byte-identical**; the other side's forecast
CPU over those 46 duels **4,169 s -> 1,745 s (-58%)**. (`samp/new_eager`, the same binary with `=0`: 12 / 12
identical to frozen before it was stopped.)

## 3. CPU, not units: the other side's forecast of EE

Frozen sample, 48 RDW duels at b20 (`samp/frozen_b20`): EE's own fresh turns 230 x 2.24 s = 516 s CPU at 16.3k units
per turn; EE's forecasts of the opponents 351 s; **the opponents' forecasts of EE 4,333 s** -- 8x EE's own turns and
most of a duel's CPU (one 3-turn EE game per forecast, plus one per EE enchantment with develop_alt). Lazy alts cut
it 58% (2b). What is left is the main forecast: 3 EE turns at EE's full b20 search per round. A cheaper model of EE
for the OPPONENT's forecast (e.g. EE's forecast turns at a smaller budget) would be a modelling change -- USER call.

## 4. How many RDW duels the binding budget affects

Clean knob: manifest duel key `a_turn_budget_ms` (SideConfig::turn_budget_ms) sets EE's search budget AFTER its
mulligan (its own turns and response searches; the opponent's forecast of EE keeps budget_ms), and the duel block is
outside the shared-mulligan key, so both arms keep the SAME hand. Sample: 48 exp5 RDW pairs (3 per deck, 16 decks,
`samp/m_new.json`), arms b20 and b100 pooled in one batch (`samp/new_lazy`, binary bin1 = lazy alts, fold inert).
Frozen b20 baseline: EE wins 23 / 48.

FINAL (48 / 48, read by the twelfth duel agent 2026-12-05; `cmp.py` vs frozen b20):

| arm | EE wins | fresh EE turns | units / turn | CPU ms / turn | B's forecast of EE, CPU s | identical to frozen | flips |
|---|---|---|---|---|---|---|---|
| frozen b20 | 23 / 48 | 230 | 16.3k | 2,244 | 4,333 | -- | -- |
| lazy b20 | 23 / 48 | 230 | 16.3k | 2,662 | 1,832 | 48 / 48 | 0 |
| lazy b100 | 25 / 48 | 200 | 55.5k | 7,433 | 2,010 | 31 / 48 | 4 (3 to EE, 1 against) |

Flips at b100: cyclone e136, elementals e131, spirits e066 -> EE wins; elementals e066 EE win -> loss. So EE's
budget binds in about 1 duel in 3 (17 / 48 differ) and changes the result in 4 / 48 (net +2 EE wins, +4.2 pp, far
inside sampling noise at n = 48), at 3.3x EE's CPU per turn. The B-side budget and the 50 ms point are measured in
the duel branch's exp7 (USER Q3, 2026-12-05: "Duels should probably have a higher budget than Goldfishing").

e071 after the fold (`e071/n2`, bin2, census + root dump): EE's T1 root offers 4 plans: Foothills + Sprawl
(white, #43), Foothills + Sprawl (green), Foothills alone, defer (the idle pass is still offered); the colour fan
of the other three Sprawl colours is gone. The duel is still not an EE win (wins record -1, avg 16), as before.

## 5. Budget ordering verdict and proposal

**Verdict: the ordering is not the defect.** Nothing from the lookahead or the forecast is charged before the
root's own options: the forecast is played before the turn on a scratch thread and charges EE no unit, the Wave
response search charges none, and the ladder's first pass is the whole current turn (every root plan, every
breakpoint continuation, each with its horizon tail) before any deeper work -- already the turn-complete order
CLAUDE.md prefers. On e071 T1 pass 1 FINISHED inside the budget (12,782 of 18,000) and scored all 20 root plans;
the idle line won on its depth-1 rollout (7 vs 8). What binds is the start gate before pass 2: one turn-complete
pass costs 70-100%+ of b20 for EE under RDW, so the ladder commits depth 1 on most turns and EE's play rests on
depth-1 rollout values, which under the race + forecast model are noisy. (And the budget does not bound the cost
of a turn: once admitted, a pass runs to 25 x budget, `kOverrunBudgetMult`; T2 ran 35.8k, antilife e138 503k over
3 turns.)

**Proposed budget-staged fix (NOT implemented; a play change for the USER): the leftover wave.** When the start gate
refuses pass k+1, the remaining budget is today discarded (T1: 5.2k units, 29%). Instead run pass k+1 as a wave over
the ROOT plans in pass-k score order (best first), under an overrun ceiling of the remaining budget only, and keep
its result only through the existing anytime rule (a strictly better PROVEN win than pass k's line, `MTG_ID_ANYTIME`).
* Findable at unlimited / large budget: identical -- there the gate never refuses, so the wave never runs and the
  full pass k+1 runs as now. At a finite budget it only adds work that today is not done; it never removes a line.
* It is ordering by the search's own pass-k values (iterative-deepening move ordering), not a provider heuristic,
  and it never picks: a root plan not reached keeps its pass-k value; "pass" stays a root plan.
* Turn-complete: the wave deepens the current turn's root plans, never the next turn's.
* Expected reach on e071 T1: a pass-2 root plan costs ~7k units there (b100 H2: 137k / 20 plans), so 5.2k does not
  reach the first plan; with the colour fold pass 1 is ~32% cheaper (~8.7k), leaving ~9k: about one root plan. So
  on its own it would not have saved e071; it helps where pass k+1's per-root cost is near the leftover.
* The real levers for e071-type turns are therefore (a) a cheaper horizon leaf for the duel (the d1 rollout policy
  inside every tail is what makes one pass cost 12-20k; a d0 tail is LOSSY and needs an A/B), or (b) EE's duel
  budget. Both USER calls (section 6).

## 6. Open USER questions

1. **EE's in-duel budget / horizon leaf under RDW.** At b20 one turn-complete pass costs 70-100%+ of the budget, so
   EE commits depth 1 on most turns, and once admitted a pass runs to 25x the budget anyway (16.3k units per fresh
   turn on average, single turns 168k). Options: (a) raise EE's duel budget, (b) a cheaper duel horizon leaf (LOSSY,
   needs an A/B), (c) the leftover-wave (section 5; findable at unlimited, adds work only where the gate refuses).
   Default taken: none changed. The b20-vs-b100 sample (section 4) gives the size of the stake.
2. **The opponents' forecast of EE** is still ~1,750 s per 46 duels after lazy alts (3 full-budget EE turns per
   round). A cheaper EE model for the opponent's forecast is a modelling change. Default: unchanged.
3. **Sprawl colour fold is a dominance fold, default ON** (sound; MTG_UNPRUNE=etbcolor opens it). Stated as
   information, not a question, per the standing rules; it changes budgeted play only through re-pricing (1 of 14
   duels moved, toward an EE win).
