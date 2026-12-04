# Duel S1 experiment report (/workspaces/MagicDeckTester/build/scratch/duel/exp2)

## Solo games vs the control-mode cache
* EE solo: 199 / 200 games, W equal to the cache's 199, digest equal to the S0 trace run's 199
* stompy           solo 20 games, digest equal to baseline40-v4: 20
* burn             solo 20 games, digest equal to baseline40-v4: 20
* dragons          solo 20 games, digest equal to baseline40-v4: 20
* critter          solo 20 games, digest equal to baseline40-v4: 20
* creature_giving  solo 20 games, digest equal to baseline40-v4: 20
* antilife         solo 20 games, digest equal to baseline40-v4: 20
* mill             solo 20 games, digest equal to baseline40-v4: 20
* spirits          solo 20 games, digest equal to baseline40-v4: 20
* merfolk          solo 20 games, digest equal to baseline40-v4: 20
* giants           solo 20 games, digest equal to baseline40-v4: 20
* elementals       solo 19 games, digest equal to baseline40-v4: 19
* pd               solo 20 games, digest equal to baseline40-v4: 20
* breaching        solo 20 games, digest equal to baseline40-v4: 20
* kept hand in the duel vs the solo game's opening hand (S0 trace): {'A same': 5850, 'B same': 5850}

## (a) Cost: CPU per duel vs the solo goldfish games
* EE solo goldfish (its control game, d5 b20): 69.0 s CPU per game

| arm | duels | CPU s / duel (mean) | median | p90 | max | EE side | gauntlet side | x (EE solo + gauntlet solo) |
|---|---|---|---|---|---|---|---|---|
| A | 1300 | 58.6 | 9.3 | 149.2 | 1434.9 | 56.8 | 1.9 | 0.88 |
| B | 1300 | 59.8 | 10.6 | 152.3 | 1762.2 | 57.9 | 1.9 | 0.90 |
| Bnb | 1300 | 58.6 | 8.8 | 144.9 | 1547.7 | 56.9 | 1.8 | 0.88 |
| Bnr | 1300 | 59.5 | 10.2 | 150.7 | 1420.4 | 57.7 | 1.9 | 0.90 |
| Brule | 650 | 62.1 | 11.0 | 137.3 | 1504.7 | 60.4 | 1.7 | 0.87 |

Where the duel's CPU goes (per duel, mean; units = search work units). FRESH = a turn with no queued plan (a goldfish game searches it too); LIVE = a turn whose queued line was dropped because the other side acted (a goldfish game would have replayed it: the duel's EXTRA re-solve); SKIPPABLE = the LIVE turns where provably nothing the line assumed changed; blocks = the defender's searched declarations. S1 has NO mid-turn re-solve: channel messages apply between turns (sorcery speed).

| arm | side | setup s | fresh n / s / Munits | live n / s / Munits | skippable n / s | blocks calls / cands / s |
|---|---|---|---|---|---|---|
| A | EE | 51.2 | 4.0 / 5.5 / 0.05 | 0.6 / 0.0 / 0.00 | 0.07 / 0.0 | 2.4 / 0 / 0.00 |
| A | gauntlet | 0.0 | 1.7 / 1.7 / 0.04 | 3.1 / 0.1 / 0.00 | 0.11 / 0.0 | 1.1 / 0 / 0.00 |
| B | EE | 51.7 | 4.0 / 6.1 / 0.05 | 0.7 / 0.1 / 0.00 | 0.11 / 0.0 | 2.3 / 4 / 0.00 |
| B | gauntlet | 0.0 | 1.7 / 1.7 / 0.04 | 3.2 / 0.2 / 0.00 | 0.09 / 0.0 | 1.1 / 3 / 0.00 |
| Bnb | EE | 51.9 | 3.8 / 4.9 / 0.05 | 0.7 / 0.0 / 0.00 | 0.07 / 0.0 | 2.2 / 3 / 0.00 |
| Bnb | gauntlet | 0.0 | 1.7 / 1.7 / 0.04 | 3.0 / 0.1 / 0.00 | 0.09 / 0.0 | 1.1 / 0 / 0.00 |
| Bnr | EE | 51.5 | 4.0 / 6.1 / 0.05 | 0.7 / 0.1 / 0.00 | 0.11 / 0.0 | 2.3 / 4 / 0.00 |
| Bnr | gauntlet | 0.0 | 1.7 / 1.7 / 0.04 | 3.2 / 0.2 / 0.00 | 0.08 / 0.0 | 1.1 / 3 / 0.00 |
| Brule | EE | 55.4 | 3.9 / 4.9 / 0.05 | 0.7 / 0.1 / 0.00 | 0.12 / 0.0 | 2.3 / 0 / 0.00 |
| Brule | gauntlet | 0.0 | 1.7 / 1.6 / 0.04 | 3.1 / 0.1 / 0.00 | 0.07 / 0.0 | 1.0 / 0 / 0.00 |

Per deck, arm B: CPU s per duel / (EE solo + that deck's solo game):

| deck | gauntlet solo s | B duel s | ratio |
|---|---|---|---|
| stompy | 0.14 | 62.5 | 0.90 |
| burn | 0.23 | 48.4 | 0.70 |
| dragons | 0.07 | 61.0 | 0.88 |
| critter | 0.04 | 62.0 | 0.90 |
| creature_giving | 1.11 | 83.4 | 1.19 |
| antilife | 0.16 | 50.6 | 0.73 |
| mill | 1.73 | 83.2 | 1.18 |
| spirits | 0.18 | 48.2 | 0.70 |
| merfolk | 0.41 | 61.7 | 0.89 |
| giants | 0.18 | 67.0 | 0.97 |
| elementals | 2.36 | 42.5 | 0.59 |
| pd | 3.56 | 77.1 | 1.06 |
| breaching | 0.00 | 29.4 | 0.43 |

## (b) Control mode's per-pair prediction vs the duel (EE race win by round 12)

Per deck: share of pairs EE wins. `cm` = control mode (chain E, v2 arm (d)); `none` = control mode with no control credit (W vs K); `S0lo` / `S0up` = the S0 open-loop block replay on control mode; arms = the duel. `B-cm` = the paired difference (se in brackets); `disc` = McNemar discordant pairs (cm win & duel loss / cm loss & duel win).

| deck | n | none | cm | S0lo | S0up | A | B | Bnb | Bnr | Brule | A-cm | B-cm | disc B |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| stompy | 100 |   0.0% |  21.0% |  19.0% |  18.0% |   8.0% |  11.0% |  10.0% |  11.0% |  12.0% | -13.0 (4.2) | -10.0 (4.8) | 17 / 7 |
| burn | 100 |   1.0% |  29.0% |  26.0% |  26.0% |   8.0% |   5.0% |   5.0% |   5.0% |   4.0% | -21.0 (4.3) | -24.0 (4.5) | 25 / 1 |
| dragons | 100 |  11.0% |  56.0% |  42.0% |  34.0% |  34.0% |  29.0% |  34.0% |  29.0% |  32.0% | -22.0 (4.2) | -27.0 (4.7) | 28 / 1 |
| critter | 100 |   1.0% |  26.0% |  23.0% |  23.0% |   9.0% |  11.0% |  11.0% |  10.0% |  10.0% | -17.0 (4.5) | -15.0 (5.0) | 21 / 6 |
| creature_giving | 100 |   3.0% |  13.0% |   7.0% |   7.0% |  28.0% |  56.0% |  48.0% |  56.0% |  54.0% | +15.0 (5.0) | +43.0 (5.2) | 1 / 44 |
| antilife | 100 |   1.0% |  18.0% |  16.0% |  16.0% |  11.0% |  18.0% |  11.0% |  21.0% |  12.0% | -7.0 (3.3) | +0.0 (4.7) | 11 / 11 |
| mill | 100 |  15.0% |  33.0% |  29.0% |  28.0% | 100.0% | 100.0% | 100.0% | 100.0% | 100.0% | +67.0 (4.7) | +67.0 (4.7) | 0 / 67 |
| spirits | 100 |   2.0% |  29.0% |  27.0% |  27.0% |  14.0% |  19.0% |  18.0% |  23.0% |   6.0% | -15.0 (4.1) | -10.0 (4.6) | 16 / 6 |
| merfolk | 100 |   0.0% |  30.0% |  28.0% |  28.0% |   8.0% |   9.0% |   8.0% |  12.0% |  10.0% | -22.0 (4.4) | -21.0 (4.8) | 24 / 3 |
| giants | 100 |  26.0% |  65.0% |  57.0% |  51.0% |  50.0% |  53.0% |  53.0% |  57.0% |  54.0% | -15.0 (4.1) | -12.0 (4.1) | 15 / 3 |
| elementals | 100 |   0.0% |  29.0% |  29.0% |  29.0% |   8.0% |  13.0% |  13.0% |  13.0% |   8.0% | -21.0 (4.3) | -16.0 (5.1) | 22 / 6 |
| pd | 100 |  15.0% |  69.0% |  57.0% |  52.0% |  61.0% |  51.0% |  59.0% |  52.0% |  36.0% | -8.0 (4.9) | -18.0 (5.6) | 26 / 8 |
| breaching | 100 |   0.0% |   2.0% |   2.0% |   2.0% |   0.0% |   0.0% |   0.0% |   0.0% |   0.0% | -2.0 (1.4) | -2.0 (1.4) | 2 / 0 |
| ALL (equal weight) | 1300 |   5.8% |  32.3% |  27.8% |  26.2% |  26.1% |  28.8% |  28.5% |  29.9% |  26.0% | -6.2 (1.2) | -3.5 (1.3) | 208 / 163 |

Decks with |B - cm| past 2.5 se: burn, dragons, critter, creature_giving, mill, merfolk, giants, elementals, pd

EE duel win share by round 15 (the duel horizon) beside by 12: A  26.1%/ 26.1%, B  28.8%/ 28.8%, Bnb  28.5%/ 28.5%, Bnr  29.9%/ 29.9%, Brule  26.0%/ 26.0%

### Blocks: searched (B) vs RulePlan (Brule), on the 650 pairs that ran both
* EE win share: searched  26.3%, rule  26.0%, paired diff +0.3 pp (se 0.8); pairs that differ: 30
* CPU per duel: searched 62.4 s, rule 62.1 s (x1.01); blocks searched per duel 3.4
* cm agreement: searched  71.2%, rule  72.8% (share of pairs where the duel equals control mode)

## (c) Can EE's SOLO game predict the duel? (target: arm B win by 12; held-out by EE game)

| model | held-out log loss | Brier | accuracy | AUC | max per-deck |bias| | mean per-deck |bias| |
|---|---|---|---|---|---|---|
| control mode race_win (no fit) | 1.972 | 0.285 |  71.5% | 0.670 | 67.0 pp | 20.4 pp |
| S0 LOWER race_win (no fit) | 2.057 | 0.297 |  70.2% | 0.632 | 71.0 pp | 17.8 pp |
| constant (the base rate) | 0.601 | 0.205 |  71.2% | 0.500 | 71.2 pp | 22.3 pp |
| logit: control mode (cm_win, K-E, play) | 0.511 | 0.169 |  76.3% | 0.737 | 68.2 pp | 17.7 pp |
| logit: control mode + S0 LOWER | 0.506 | 0.166 |  77.1% | 0.755 | 68.0 pp | 17.4 pp |
| logit: EE solo features + gauntlet K / board | 0.470 | 0.155 |  77.8% | 0.803 | 50.4 pp | 12.8 pp |
| logit: all of the above | 0.456 | 0.149 |  79.3% | 0.817 | 50.2 pp | 12.6 pp |
| logit: all + deck | 0.319 | 0.103 |  85.8% | 0.917 | 0.9 pp | 0.3 pp |

Per-deck bias (predicted share - duel share), control mode vs the best cheap fit (`logit: all + deck`):

| deck | duel B | cm bias | best-fit bias |
|---|---|---|---|
| stompy |  11.0% | +10.0 pp | +0.2 pp |
| burn |   5.0% | +24.0 pp | +0.5 pp |
| dragons |  29.0% | +27.0 pp | +0.9 pp |
| critter |  11.0% | +15.0 pp | +0.2 pp |
| creature_giving |  56.0% | -43.0 pp | +0.1 pp |
| antilife |  18.0% | +0.0 pp | +0.4 pp |
| mill | 100.0% | -67.0 pp | -0.7 pp |
| spirits |  19.0% | +10.0 pp | +0.0 pp |
| merfolk |   9.0% | +21.0 pp | +0.0 pp |
| giants |  53.0% | +12.0 pp | +0.3 pp |
| elementals |  13.0% | +16.0 pp | +0.2 pp |
| pd |  51.0% | +18.0 pp | -0.2 pp |
| breaching |   0.0% | +2.0 pp | +0.2 pp |

### What the cheap score buys a mulligan generator
* per EE game (196 games with >= 3 sampled pairs, mean 6.6 pairs): corr(cheap score, duel share) = 0.75, corr(control mode, duel share) = 0.41
* per-pair residual sd of the cheap score 0.320 (a Bernoulli duel outcome: 0.453); held-out pairs 1300
* cheap score per EE game: MSE vs the duel share 0.0244, of which duel sampling noise ~0.0319 -> model error sd 0.000; a duel estimate matches that precision with ~inf duels per EE game
* control mode per EE game: MSE vs the duel share 0.0923, of which duel sampling noise ~0.0319 -> model error sd 0.246; a duel estimate matches that precision with ~3 duels per EE game
* a mulligan generator scores each candidate hand by S_g (no duel): its se over n hands is the score's own spread, sd(S_g) = 0.188 over EE games, / sqrt(n); the duel route needs ~n_eq duels per hand for the same per-hand precision.
