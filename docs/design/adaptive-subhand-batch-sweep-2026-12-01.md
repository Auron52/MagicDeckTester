# Adaptive subhand batch-size sweep across saved deck profiles (2026-12-01)

## Result

The general generator default is **R30 / r_batch=8** for new runs. Batch 8 saved 8.4% process CPU in one controlled full Burn generation and tied batch 16 in the paired play comparison. The broad simulated screen found no meaningful loss signal, so this is the best supported default among the tested values. The direct policy check is limited to one deck and does not prove equal quality on every deck. The offline screen covers **all 77 saved raw-profile directories**: 65 current decks and 12 historical variants. Of 69 current deck directories, **Beasts, Blood Sun, Enchanted Evening, and Storage Lands** have no finished raw reference and cannot be included. Blood Sun has a separate small direct-rollout check below.

The table shows equal-deck averages over the 65 current profiles, sampling physical opening hands. Positive quality deltas mean slower wins than batch 16. Intervals for the cross-deck mean use decks as the unit; all estimates are model outputs, not measured game A/Bs.

| Batch | Local rollouts vs 16 | Different bottom choice | Extra bottom-choice regret | Game-weighted quality delta |
|---:|---:|---:|---:|---:|
| 1 | 67.5% | 3.36% | +1.611 mturn/choice | +0.281 ± 0.129 mturn/game |
| 2 | 70.4% | 2.59% | +0.971 mturn/choice | +0.201 ± 0.110 mturn/game |
| 4 | 75.2% | 1.67% | +0.397 mturn/choice | +0.118 ± 0.091 mturn/game |
| 8 | 83.8% | 0.77% | -0.009 mturn/choice | +0.023 ± 0.054 mturn/game |
| 16 | 100% | baseline | baseline | baseline |
| 30 | 125.8% | 0.39% | +0.250 mturn/choice | +0.107 ± 0.075 mturn/game |

Batch 8 used 81.7–87.3% as many local rollouts as batch 16 across current decks. No current deck showed a nominal 95% game-weighted loss for batch 8 in this first screen. Batch 4 used 72.1–80.1%, but changed more bottom choices and had a higher modeled quality cost. Batches 1 and 2 showed clearer quality risk. Batch 30 added roughly 26% local rollouts with no demonstrated benefit. These local ratios **must not be used as full-generator runtime estimates**.

**Reference quality:** 22 current profiles have R≥40 and at least 30 samples on every smaller-hand cell side. The remaining 43 have some sparse cells, often only two rolls. The full-reference group averaged batch-8 game delta +0.021 mturn/game; the sparse group averaged +0.025. Sparse-profile quality estimates are exploratory.

## Larger independent-seed check

Eleven decks with the largest modeled losses or good full references were rerun with 200 opening hands per stratum and 12 paired streams per hand (the broad sweep used 60 and 6). These are physical-hand-weighted results; ± is a nominal hand-clustered 95% interval.

| Deck | Reference | Batch 4 Δgame | Batch 8 Δgame | Batch 4 Δchoice | Batch 8 Δchoice |
|---|---:|---:|---:|---:|---:|
| Dragonstorm | R40; 100% n≥30 | +0.092 ± 0.472 | +0.118 ± 0.407 | +0.340 ± 0.995 | +0.109 ± 0.685 |
| Treasure Hunt | R40; 100% n≥30 | -0.175 ± 0.232 | -0.029 ± 0.159 | -0.075 ± 1.046 | -0.335 ± 0.710 |
| Colossus Hammer | R40; 100% n≥30 | +0.112 ± 0.297 | -0.007 ± 0.251 | +0.535 ± 0.636 | +0.137 ± 0.438 |
| Galadriel | R40; 100% n≥30 | +0.214 ± 0.162 | +0.078 ± 0.094 | +1.559 ± 0.845 | +0.480 ± 0.535 |
| Giants | R40; 100% n≥30 | -0.010 ± 0.421 | -0.150 ± 0.244 | +0.442 ± 0.462 | +0.069 ± 0.331 |
| Fluctuator | R40; 100% n≥30 | +0.029 ± 0.162 | -0.040 ± 0.103 | +0.573 ± 0.651 | -0.203 ± 0.455 |
| Slivers | R60; 100% n≥30 | +0.032 ± 0.093 | -0.018 ± 0.052 | -0.028 ± 0.363 | -0.187 ± 0.222 |
| Burn | R60; 100% n≥30 | +0.038 ± 0.263 | -0.046 ± 0.188 | +0.204 ± 0.422 | -0.110 ± 0.307 |
| Bruna | R30; 52% n≥30 | +0.245 ± 0.414 | +0.181 ± 0.261 | +0.939 ± 0.482 | +0.494 ± 0.319 |
| Gods | R30; 66% n≥30 | +0.037 ± 0.475 | +0.192 ± 0.326 | +0.482 ± 0.440 | +0.260 ± 0.325 |
| Stuffy Doll | R30; 44% n≥30 | +0.082 ± 0.490 | +0.008 ± 0.286 | +0.231 ± 0.637 | +0.019 ± 0.461 |

On Galadriel, batch 4 raised modeled per-choice regret by **+1.56 ± 0.84 mturn** and game-weighted loss by **+0.214 ± 0.162 mturn** in the larger independent seed. Batch 8 was **+0.48 ± 0.53** and **+0.078 ± 0.094** respectively. The smaller first sample estimated **−0.069 ± 0.557 mturn/game** for batch 4, so the loss is a risk signal, not a replicated regression. Batch 8 is the safer trial candidate. Bruna, Gods, and Stuffy Doll have sparse R30 references; larger hand samples do not repair their reference precision. These per-deck intervals are not adjusted for multiple comparisons.

## Larger full-reference sample

A further independent seed sampled **600 physical opening hands × 16 paired rollout streams** on each of the **22 current decks** whose smaller-hand reference cell sides all have at least 30 rolls (R40 or R60). This is 13,200 sampled openings and 1,973,664 paired bottom-choice simulations. It excludes sparse R30 references from the principal quality estimate. Each deck has equal weight in the aggregate; intervals use deck variation, while the per-deck intervals below cluster by opening hand. Positive deltas mean slower wins than batch 16.

| Batch | Local rollouts vs 16 | Different bottom choice | Extra bottom-choice regret | Game-weighted quality delta |
|---:|---:|---:|---:|---:|
| 1 | 67.4% | 2.88% | +1.480 mturn/choice | +0.137 ± 0.072 mturn/game |
| 2 | 70.2% | 2.19% | +0.818 mturn/choice | +0.046 ± 0.045 mturn/game |
| 4 | 75.0% | 1.41% | +0.272 mturn/choice | −0.011 ± 0.028 mturn/game |
| 8 | 83.6% | 0.66% | +0.006 mturn/choice | −0.037 ± 0.019 mturn/game |
| 16 | 100% | baseline | baseline | baseline |
| 30 | 126.4% | 0.34% | +0.192 mturn/choice | +0.034 ± 0.018 mturn/game |

The batch-8 modeled delta is below one ten-thousandth of a turn per game and its sign is not evidence of a real improvement. The simulation omits shared-cell refinement and keep/mull changes, and the stored reference means are noisy. No individual deck shows a nominal 95% game-weighted loss from batch 8. Batch 4's apparent Galadriel loss in the 200-hand sample disappeared here (+0.018 ± 0.102 mturn/game), reinforcing the need for the larger sample and a real generated-policy trial.

| Deck | Batch 4 Δgame (mturn) | Batch 8 Δgame (mturn) | Batch 8 local work |
|---|---:|---:|---:|
| Accomplished Alchemist | −0.013 ± 0.188 | −0.076 ± 0.133 | 83.3% |
| Angels | −0.022 ± 0.090 | −0.016 ± 0.048 | 83.0% |
| Anti-Lifegain | +0.055 ± 0.077 | +0.023 ± 0.060 | 82.8% |
| Auras | −0.013 ± 0.043 | −0.017 ± 0.029 | 83.2% |
| Breaching Dragonstorm | −0.066 ± 0.047 | −0.035 ± 0.037 | 83.1% |
| Burn | −0.050 ± 0.107 | −0.074 ± 0.089 | 84.3% |
| Colossus Hammer | −0.086 ± 0.201 | −0.154 ± 0.142 | 81.7% |
| Critter Lifegain | −0.029 ± 0.069 | −0.018 ± 0.047 | 83.4% |
| Dragons | −0.138 ± 0.138 | −0.118 ± 0.102 | 83.7% |
| Dragonstorm | +0.053 ± 0.198 | −0.095 ± 0.137 | 81.6% |
| Fluctuator | +0.053 ± 0.088 | +0.003 ± 0.050 | 85.0% |
| Fungus | +0.058 ± 0.069 | +0.023 ± 0.047 | 83.1% |
| Galadriel | +0.018 ± 0.102 | −0.013 ± 0.060 | 86.4% |
| Giants | +0.135 ± 0.165 | −0.058 ± 0.117 | 84.9% |
| Knights | +0.000 ± 0.068 | −0.034 ± 0.041 | 83.2% |
| Minotaur | +0.027 ± 0.063 | −0.011 ± 0.048 | 83.9% |
| Mirrorwing Dragon | −0.135 ± 0.114 | −0.045 ± 0.079 | 82.4% |
| Slivers | +0.005 ± 0.043 | −0.002 ± 0.020 | 84.9% |
| Stompy Surprise | −0.025 ± 0.068 | −0.044 ± 0.051 | 83.5% |
| Treasure Hunt | −0.091 ± 0.116 | −0.052 ± 0.086 | 85.3% |
| Vampires | +0.029 ± 0.055 | −0.005 ± 0.031 | 83.4% |
| White Knights | −0.001 ± 0.031 | +0.005 ± 0.020 | 84.1% |

## Shared-cell cross-check

The large screen models each bottom choice independently. A separate simulation sampled 100 physical opening hands and six paired streams on each of Galadriel, Burn, Slivers, and Dragonstorm. It reused one synthetic rollout stream and one refinement count whenever sampled hands shared a subhand cell. Batch 8 used **90.0%, 86.9%, 86.4%, and 83.1%** of batch 16's sampled subhand rollouts, respectively, compared with 86.4%, 84.3%, 84.9%, and 81.6% in the large independent-choice model. Thus shared-cell reuse narrows the apparent saving on these decks. This cross-check keeps the saved keep/mull choices fixed, samples only a subset of all H7 hands, and does not recompute the global gate; its small quality deltas are not a policy-quality result. Reproduce with `python3 scripts/keep_rbatch_shared_screen.py --hands 100 --replicates 6 --seed 20261205`; output is `logs/bloodsun_sunday/rbatch_shared_2026-12-01.txt`.

## Doubled-variance sensitivity

An independent 200-hand × 12-stream run on all 22 full-reference decks doubled each synthetic rollout standard deviation and the corresponding variance prior. Batch 8 used **85.9%** of batch 16's local rollouts, changed **0.91%** of bottom choices, and had an equal-deck modeled game delta of **−0.127 ± 0.081 milli-turn/game**. No individual deck had a nominal 95% loss. Batches 1, 2, and 4 also showed negative aggregate deltas (−0.435, −0.354, and −0.159 milli-turn/game), despite making more different choices. This result is a sensitivity check, not evidence that less sampling improves play: the synthetic truth is fixed to noisy stored means, the global keep gate is omitted, and the differences are tiny beside those model limitations. Reproduce with `--hands 200 --replicates 12 --strata physical --noise-scale 2 --seed 20261204` and the 22 deck names in the table; output is `logs/bloodsun_sunday/rbatch_fullref_noise2_2026-12-01.{jsonl,txt}`.

## One complete generated-policy check: Burn

An isolated same-source, same-seed R30 fast generation compared batch 16 and batch 8 on Burn. Both used the same K10 buckets, d1/b3 mulligan labels, d5/b30 discovery, PGO binary, and seed 20261201. No live deck artifact was modified.

| Measure | Batch 16 | Batch 8 | Change |
|---|---:|---:|---:|
| Total generator rollouts | 406,705 | 371,654 | −8.62% |
| Process user CPU | 9,665.24 s | 8,854.80 s | −8.38% |
| Wall time | 7:03.73 | 6:29.36 | −8.11% |
| Adaptive subhand waves | 5 | 9 | +4 |

At the initial keep decision, the generated policies differ on eight draw-side bucket hands (0.0145% of physical H7 hands) and seven play-side bucket hands (0.3137% of physical H7 hands). Later bottom decisions differ on similarly small or smaller physical mass. A first paired play round of 12 seeds × 500 games per arm gave batch 8 −0.0008 turn/game. Two fresh, equal-sized rounds of 16 seeds × 1,000 games per arm pooled to **−0.000062 ± 0.000457 turn/game** (95% interval from per-seed SE 0.000233). Negative favors batch 8. The result is a tie at this precision; it does not demonstrate an improvement or a quality loss. The rounds are not pooled with the first because it used a different games-per-seed count. Logs and scratch policies are under `logs/bloodsun_sunday/rbatch_trial/`.

The 8.4% CPU saving is real for Burn and smaller than the independent-choice model's subhand-only saving because fixed floor/discovery/size-seven work and shared cells dilute it. Blood Sun has different bucket geometry and much higher per-rollout cost, so this cannot be converted into a Blood Sun full-profile ETA. On 2026-12-01 the user asked to settle the setting; we adopted batch 8 as the general default for new generations, retaining the R30 cap and all play/bottoming search settings. This modest saving does not solve the Blood Sun cost problem, which still needs separate, validated search or bucket changes. Existing journals record their refinement schedule: resume a batch-16 journal with `MTG_KEEP_R_BATCH=16`, not the new default, or the resume gate will reject it. Already generated policies are unaffected.

## Method and limits

`scripts/keep_rbatch_screen.py` draws paired Gaussian R30 rollout streams from each saved raw profile’s per-cell means and variances, with the generator’s variance prior. It applies the R2 floor, play/draw-specific pooled variance, epsilon 0.10 contender test, batch increments, R30 cap, and final refined-only bottom filter. It tests batches 1, 2, 4, 8, 16, and 30. It samples seven-card bucket compositions both uniformly and by their exact physical opening-hand probability; tables below use physical sampling. A game-weighted delta multiplies each kept bottom choice by its probability of reaching that mulligan level under the stored profile. The stored reference mean scores each chosen bottom; positive means worse than batch 16.

The raw profiles store sums, squares, and counts rather than individual rollout sequences, so Gaussian outcomes are synthetic. Bottom choices are modeled independently in the large screen: real generation shares each subhand cell across many opening hands, recomputes global mulligan thresholds, and can change keep/mull decisions. The separate shared-cell cross-check still fixes keep/mull decisions. Neither model measures actual CPU/wall time or in-game policy outcomes. Reference means themselves have sampling error, especially in R30 adaptive profiles. We used the simulation as the main screen and one minimal controlled generated-policy comparison on an existing deck before choosing batch 8; this evidence does not justify a Blood Sun full run.

**Real cost cross-check:** A same-source Burn R30 adaptive-subtable pilot measured batch 4 at 235,196 versus 285,708 subhand rollouts (−17.7%) and 3,845.8 versus 4,285.6 process user CPU seconds (−10.3%), with 13 versus 5 waves. It measured cost only and stopped before H7 refinement. The saved Blood Sun R30 direct-rollout sample covers 64 play/draw bottom decisions: batches 4, 8, and 16 chose the same bottom in all 64; batch 8 scheduled 7,116 versus 7,716 local rollouts (−7.8%). These Blood Sun hands were selected for a different cap screen and are not representative policy evidence. A Galadriel batch-16 R30 generation was started as a planned full-policy comparison, then stopped during its first adaptive subhand wave when the user clarified that most testing should use simulation. Its partial journal is preserved under `logs/bloodsun_sunday/rbatch_trial/galadriel_b16/`; no batch-8 generation or in-game A/B ran.

Reproduce the all-deck screen from the `bloodsun-ship` worktree: `python3 scripts/keep_rbatch_screen.py --all-decks --hands 60 --replicates 6 --seed 20261201 --jsonl <output.jsonl>`. The large full-reference run uses `--hands 600 --replicates 16 --strata physical --seed 20261203` and the 22 deck names above. Primary raw outputs: `rbatch_all_decks_v5_2026-12-01.{jsonl,txt}`, `rbatch_targeted_v5_2026-12-01.{jsonl,txt}`, and `rbatch_fullref_large_2026-12-01.{jsonl,txt}` in `logs/bloodsun_sunday/`. The original R30 Burn pilot and Blood Sun replay are described in `progress.md`; the latest direct replay is `replay_bloodsun_rbatch_v5_2026-12-01.txt`.

## Per-deck physical-hand screen

Quality columns are estimated **milli-turns per game** relative to batch 16, with nominal 95% hand-clustered intervals. Work columns are local rollout counts relative to batch 16. The `n≥30` column is the fraction of smaller-hand cell sides with at least 30 reference rolls.

### Current decks

| Deck | Raw R | n≥30 | B4 work | B4 Δgame | B8 work | B8 Δgame |
|---|---:|---:|---:|---:|---:|---:|
| 1 Drop Burn | 30 | 50% | 78.3% | -0.014 ± 0.344 | 85.8% | -0.082 ± 0.133 |
| Accomplished Alchemist | 40 | 100% | 74.1% | -1.285 ± 0.944 | 83.2% | -0.149 ± 0.540 |
| Angels | 40 | 100% | 74.0% | -0.216 ± 0.373 | 83.0% | -0.185 ± 0.383 |
| Anti-Lifegain | 40 | 100% | 74.5% | -0.009 ± 0.338 | 83.3% | -0.117 ± 0.302 |
| Auras | 40 | 100% | 74.3% | -0.109 ± 0.204 | 82.9% | +0.004 ± 0.031 |
| Boars | 30 | 47% | 75.4% | -0.203 ± 0.484 | 84.1% | -0.469 ± 0.506 |
| Breaching Dragonstorm | 40 | 100% | 73.7% | -0.350 ± 0.376 | 82.7% | -0.058 ± 0.104 |
| Bruna | 30 | 52% | 73.0% | +0.881 ± 1.231 | 82.6% | +0.576 ± 0.949 |
| Burn | 60 | 100% | 76.1% | +0.070 ± 0.276 | 84.4% | -0.191 ± 0.497 |
| Colossus Hammer | 40 | 100% | 72.1% | +0.212 ± 1.013 | 81.7% | +0.319 ± 0.507 |
| Creature Burn | 30 | 30% | 75.7% | -0.025 ± 0.627 | 84.2% | +0.012 ± 0.255 |
| Creature Giving | 30 | 51% | 74.0% | +0.584 ± 0.894 | 83.1% | +0.265 ± 0.831 |
| Critter Lifegain | 40 | 100% | 75.4% | -0.179 ± 0.359 | 83.9% | -0.162 ± 0.356 |
| Dragons | 40 | 100% | 75.8% | +0.171 ± 0.448 | 84.5% | -0.116 ± 0.132 |
| Dragonstorm | 40 | 100% | 72.3% | -0.037 ± 1.213 | 81.8% | +0.669 ± 1.217 |
| Eldrazi Displacer Flicker | 30 | 64% | 73.8% | +0.256 ± 0.323 | 83.0% | +0.010 ± 0.176 |
| Elves | 30 | 30% | 75.9% | -0.051 ± 0.132 | 84.2% | -0.051 ± 0.126 |
| Extra Turns | 30 | 29% | 78.7% | +0.142 ± 1.042 | 86.1% | -0.367 ± 0.368 |
| Five Colour | 30 | 30% | 73.3% | +0.302 ± 0.376 | 82.8% | -0.062 ± 0.086 |
| Fluctuator | 40 | 100% | 76.5% | -0.285 ± 0.531 | 85.0% | -0.198 ± 0.255 |
| Fungus | 40 | 100% | 74.4% | +0.163 ± 0.284 | 83.2% | -0.043 ± 0.108 |
| Galadriel | 40 | 100% | 79.9% | -0.069 ± 0.557 | 87.3% | -0.070 ± 0.509 |
| Giants | 40 | 100% | 76.6% | +0.192 ± 0.609 | 84.8% | -0.048 ± 0.475 |
| Goblins | 30 | 20% | 77.3% | -0.090 ± 0.879 | 85.4% | -0.036 ± 0.476 |
| Gods | 30 | 66% | 74.5% | +1.275 ± 1.287 | 83.5% | +0.309 ± 0.978 |
| Hinata | 30 | 66% | 72.9% | +0.607 ± 0.712 | 82.3% | +0.097 ± 0.341 |
| Hydras | 30 | 13% | 78.7% | +0.400 ± 0.457 | 86.3% | -0.006 ± 0.092 |
| Jumbo Cactuar | 30 | 26% | 76.1% | -0.060 ± 0.351 | 84.6% | +0.094 ± 0.490 |
| Kithkin | 30 | 29% | 77.1% | +0.155 ± 0.402 | 85.3% | -0.025 ± 0.034 |
| Kitty Equipment | 30 | 34% | 80.1% | +0.160 ± 0.320 | 87.3% | +0.166 ± 0.199 |
| Knights | 60 | 100% | 74.2% | +0.267 ± 0.537 | 83.2% | +0.118 ± 0.514 |
| Landfall | 30 | 87% | 75.0% | -0.055 ± 0.468 | 83.7% | -0.096 ± 0.445 |
| Landfall Elementals | 30 | 43% | 72.5% | +0.393 ± 0.615 | 82.0% | +0.134 ± 0.457 |
| Lifegain Heliod Combo | 30 | 27% | 76.9% | +0.159 ± 0.441 | 85.1% | +0.114 ± 0.303 |
| Martyr Lifegain | 30 | 25% | 75.7% | +0.281 ± 0.303 | 84.1% | +0.029 ± 0.091 |
| Maze's End | 30 | 68% | 72.4% | +0.214 ± 0.443 | 82.1% | +0.189 ± 0.400 |
| Melira Pod | 30 | 36% | 74.0% | -0.009 ± 0.477 | 83.2% | -0.147 ± 0.436 |
| Merfolk | 30 | 44% | 75.5% | +0.098 ± 0.143 | 84.2% | -0.056 ± 0.093 |
| Merfolk Turns | 30 | 39% | 75.1% | +0.009 ± 0.651 | 83.9% | -0.213 ± 0.275 |
| Midrange Burn | 30 | 45% | 76.7% | +0.033 ± 0.503 | 84.8% | +0.063 ± 0.177 |
| Mill | 30 | 68% | 73.3% | +0.283 ± 0.570 | 82.7% | +0.097 ± 0.495 |
| Minotaur | 40 | 100% | 74.9% | +0.095 ± 0.477 | 83.6% | -0.125 ± 0.216 |
| Mirrorwing Dragon | 40 | 100% | 72.4% | +0.247 ± 0.397 | 82.1% | +0.262 ± 0.395 |
| Modern RW Burn | 30 | 45% | 76.6% | +0.112 ± 0.188 | 84.7% | +0.066 ± 0.129 |
| Morph | 30 | 50% | 73.1% | -0.367 ± 0.719 | 82.5% | +0.256 ± 0.472 |
| NivMizzetCombo | 30 | 65% | 73.7% | -0.113 ± 0.433 | 83.2% | -0.117 ± 0.286 |
| Pirates | 30 | 63% | 74.4% | -0.013 ± 0.273 | 83.2% | -0.010 ± 0.273 |
| Prevent Damage | 30 | 63% | 72.7% | -0.457 ± 1.022 | 82.2% | -0.616 ± 0.934 |
| Red Elementals | 30 | 29% | 75.7% | -0.022 ± 0.460 | 84.3% | -0.170 ± 0.393 |
| Sea Creatures | 30 | 46% | 74.8% | +0.803 ± 0.851 | 83.6% | +0.436 ± 0.563 |
| Selesnya Lifegain | 30 | 39% | 74.8% | +0.036 ± 0.828 | 83.4% | +0.001 ± 0.298 |
| Shadowborn Apostle | 30 | 51% | 75.6% | -0.028 ± 1.221 | 84.2% | -0.190 ± 0.736 |
| Slivers | 60 | 100% | 77.5% | +0.101 ± 0.162 | 85.5% | -0.031 ± 0.043 |
| Snow | 30 | 44% | 73.5% | +0.218 ± 0.595 | 82.8% | +0.176 ± 0.537 |
| Soldiers | 30 | 40% | 75.3% | +0.009 ± 0.225 | 84.0% | +0.185 ± 0.272 |
| Spirits | 30 | 52% | 74.5% | -0.232 ± 0.589 | 83.2% | -0.183 ± 0.568 |
| Stompy Surprise | 40 | 100% | 75.1% | -0.037 ± 0.139 | 83.6% | +0.015 ± 0.029 |
| Stuffy Doll | 30 | 44% | 74.3% | +1.307 ± 1.316 | 83.3% | +0.395 ± 0.699 |
| Treasure Hunt | 40 | 100% | 77.3% | +0.741 ± 1.012 | 85.3% | +0.540 ± 0.635 |
| Treefolk | 30 | 18% | 78.5% | -0.061 ± 0.183 | 85.9% | +0.030 ± 0.104 |
| Unpredictable Cyclone | 30 | 62% | 73.3% | +0.304 ± 0.729 | 82.8% | +0.163 ± 0.393 |
| Vampires | 40 | 100% | 74.7% | +0.256 ± 0.397 | 83.4% | +0.005 ± 0.139 |
| White Knights | 40 | 100% | 75.9% | +0.100 ± 0.133 | 84.2% | +0.032 ± 0.058 |
| Worldfire | 30 | 59% | 73.4% | +0.295 ± 0.608 | 82.8% | +0.095 ± 0.456 |
| Zombies | 30 | 37% | 77.7% | +0.120 ± 0.372 | 85.4% | -0.004 ± 0.013 |

### Historical variants

| Deck | Raw R | n≥30 | B4 work | B4 Δgame | B8 work | B8 Δgame |
|---|---:|---:|---:|---:|---:|---:|
| Angels/v1-thune4-chancery | 40 | 100% | 75.4% | -0.200 ± 0.336 | 83.9% | -0.022 ± 0.080 |
| Critter Lifegain/v1-thune4-basilica | 40 | 100% | 76.2% | +0.435 ± 0.979 | 84.5% | +0.151 ± 0.481 |
| Fungus/candidate-b-2026-09 | 30 | 52% | 73.2% | -0.341 ± 0.441 | 82.6% | -0.076 ± 0.256 |
| Fungus/v1-sporesower-shelldweller | 30 | 39% | 76.2% | -0.005 ± 0.458 | 84.4% | +0.030 ± 0.617 |
| Kitty Equipment/v1-kemba-balan | 40 | 100% | 74.6% | -0.292 ± 0.894 | 83.4% | -0.486 ± 0.658 |
| Kitty Equipment/v2-puresteel-hammer | 30 | 50% | 77.4% | +0.443 ± 0.957 | 85.4% | -0.284 ± 0.346 |
| Mirrorwing Dragon/v1-twinflame-anger | 40 | 100% | 72.7% | +0.211 ± 0.821 | 82.3% | +0.358 ± 0.534 |
| Mirrorwing Dragon/v2-instigator-entrance | 60 | 58% | 73.6% | -0.046 ± 0.907 | 83.0% | +0.063 ± 0.663 |
| Selesnya Lifegain/v1-avatar-alchemist | 30 | 63% | 73.8% | -0.437 ± 0.631 | 82.7% | -0.204 ± 0.352 |
| Stompy Surprise/v1-arborelf-worldspine4 | 40 | 100% | 75.5% | -0.086 ± 0.157 | 84.1% | -0.116 ± 0.170 |
| White Knights/v1-contender-vial | 40 | 100% | 76.4% | +0.155 ± 0.265 | 84.5% | +0.022 ± 0.040 |
| White Knights/v2-kinsbaile-cavalier | 40 | 100% | 76.3% | -0.041 ± 0.069 | 84.6% | -0.036 ± 0.068 |
