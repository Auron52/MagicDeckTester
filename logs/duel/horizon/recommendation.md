# Duel horizon: recommendation (PRELIMINARY, 2026-12-22; finalised after census Part 2 and the cost probe)

USER direction (verbatim, 2026-12-22): *"So it seems to me like we need to take a two-pronged approach. 1. Have deep
enough search to find most ideal lines. Prune useless lines using heuristics to make this efficient enough. 2. Where the
line is very far ahead use helpful leaf evaluations and heuristics to mitigate any quality problems. 1 is still our main
tool, but sometimes (when games run very long and complicated) we don't have a choice but to rely on 2."*
Prune rulings (verbatim): *"Prunes can definitely remove lines if the data shows them to be safe and I agree with the
ruling."* / *"If the prune is lossy on a non-clairvoyant scale then we would need to figure out why that is the case and
address it, either by fixing a bug or fixing the prune itself."* / *"Of course, also noting that our sample might have
variance and that we might need to try a separate set of seeds if we are just running into that, but I imagine there
might also be some weird cases where the other side acts incorrectly in response to what we do. The bug is not always
for the current player."*

Evidence: `census.md` (Part 1 static census of 2,526 decided traced duels; Part 2 queued), the cost split below, the
value-function data probe below. Every number names its source.

## A. Where the duel CPU goes today (prong 1 has to pay for depth out of this)

From the `[duel]` / `[duel-cost]` lines of castorder/ab + threat-tiers/ab (both 2026-12-20/21, shipped settings):

| side vs opp | games | side CPU-s/game mean (median) | mulligan | own-turn search | forecasts of the other side | other |
|---|---|---|---|---|---|---|
| Cyclone vs EE | 78 | 1192 (1122) | 0% | 69% | 30% | 1% |
| EE vs Cyclone | 78 | 628 (455) | 5% | 87% | 2% | 6% |
| EE vs Stompy | 80 | 557 (380) | 5% | 89% | 1% | 5% |
| EE vs Merfolk | 480 | 485 (360) | 5% | 82% | 3% | 10% |
| EE vs Burn | 76 | 366 (270) | 8% | 89% | 2% | 1% |
| Merfolk vs EE | 480 | 327 (252) | 0% | 15% | 78% | 8% |
| Stompy vs EE | 80 | 268 (185) | 0% | 2% | 98% | 0% |
| Burn vs EE | 76 | 219 (150) | 0% | 5% | 91% | 4% |

* EE's own-turn search is ~90 CPU-s per turn (K = 8 samples, proposals + cross-scoring + completeness rounds).
* **Every opponent spends 78-98% of its CPU forecasting EE** (K = 8 forecasts x 3 EE turns per own turn, each EE turn a
  d5 search). Its own search is cheap.
* So the price of a longer opponent model is very asymmetric: EE forecasting an opponent for 8 turns instead of 3
  costs EE about +3-5% (forecasts are 1-3% of its CPU); an opponent forecasting EE for 8 turns costs it about x2.5.

## B. Prong 1: depth and opponent-model depth per matchup

Static census (Part 1, `census.md` 1b): with the shipped 3-turn forecast the kill first appears in the loser's
forecast only 1 round before death in 36-60% of losses, and within 2 rounds in 80-94% (EE vs Cyclone excepted: 3+
rounds). What kills differs by matchup, so the needed reach differs:

| matchup (loser vs opp) | what kills (Part 1) | what has to reach further | proposed first setting to measure |
|---|---|---|---|
| EE vs Merfolk | the visible board (596/616) | our own horizon / choice inside it | EE d5 -> d6-7 at the same budget, forecast 3 -> 5 (cheap for EE) |
| EE vs Stompy | development in the kill turn (151/258: Natural Order / Hoof) | the forecast's SAMPLES (and length) | forecast 3 -> 5; K forecasts already sample the hand; Part 2's C arm sizes the sampling share |
| EE vs Burn | burn in the kill turn (101/136); forecast under-states burn in 32% of decisions | forecast length AND burn the sample did not deal; instants on our turn are never forecast | forecast 3 -> 6 (cheap for EE); a burn-reach term per opponent card pool (see C) |
| EE vs Cyclone | development (72/96), kill visible 3+ rounds ahead | mostly beyond our search (long games) | prong 2 (leaf) |
| Merfolk / Stompy / Burn / Cyclone vs EE | Opalescence board kills, visible 1-2 rounds ahead | their own horizon; their model of EE is the cost | prunes first (section C), then forecast 3 -> 4 |
| Midrange Burn (either seat) | never played a duel | - | from the duel-int census |

These are the arms Part 2 measures directly (B4 / D8 / F8 / C on the loser); the table is replaced by its counts.

## C. Prunes that make that depth affordable (each default OFF until the A/B + large-budget check + USER agreement)

Evidence plan for every prune: (1) held-out paired A/B on the pairings it touches (a separate seed set from the one it
was designed on), (2) the large-budget check on every game it moved (d8 b0 where tractable, else 4x budget, or DPE at
the divergence once `wip/duel-dpe` lands), (3) every removed winning line classified as **clairvoyant only** (it wins
only with knowledge of hidden cards: acceptable) or **non-clairvoyant** (a player without that knowledge would play it
and win: root-cause it as a bug or narrow / re-rank the prune), and (4) for every flip, a check that the OTHER side
responded correctly (its model, provider, forecast and card handling), since the defect is not always the deciding
player's.

| candidate | where the work goes | why it may be safe | kind |
|---|---|---|---|
| P1. Forecast reuse across the K samples | opponents forecasting EE: 78-98% of their CPU | two samples whose determinisations deal the same cards to the forecast's 3 turns (same hand + same top draws) give the same forecast: an identity fold, sound | sound fold: default ON once proved byte-identical |
| P2. Forecast-model depth below the play depth (forecast EE at d3) | same | the forecast is a model, not a decision; depth 3 may predict EE's board as well as depth 5 | LOSSY model change: A/B on the forecast's agreement with EE's real turns (`MTG_DUEL_AGREE` already measures it) + win-rate A/B |
| P3. H4: futile attack frames vs a visible Wave loop ordered last (budget wave) | Merfolk / Stompy no-win searches, 5-16x CPU (WP-A) | ordering only | order: safe by construction at large budget |
| P4. H1: EE land-drop prune | EE own search (CPU 0.82x measured) | -1.2 pp [-5.3, +2.9] so far | lossy: USER Q already open |
| P5. Cross-scoring rounds of NC-K: stop when the leader is ahead on every sample | EE own search | stopping rule over a finished set: lossy only if a later candidate could win more samples | budget-staged (a price), inert at unlimited budget |

## D. Prong 2: the leaf for what depth cannot reach

* **Learned duel value (data probe, `value_probe_small.json`).** Positions: every side's turn start in the traced duels:
  **20,700 positions / 1,701 games / 576 deals** in the small set's four EE pairings (27,561 with all decks).
  Held-out by DEAL (151 deals, 5,771 positions). Logistic regression:
  | model | log loss | Brier | AUC | AUC by round 1-2 / 3-4 / 5-6 / 7-9 |
  |---|---|---|---|---|
  | matchup prior only | 0.705 | 0.255 | 0.58 | 0.62 / 0.60 / 0.53 / 0.59 |
  | + life both sides | 0.705 | 0.255 | 0.58 | 0.60 / 0.59 / 0.54 / 0.61 |
  | + board P/T, creatures, hand, lands, round, play, both clocks | **0.602** | **0.206** | **0.75** | 0.64 / 0.69 / 0.89 / 0.96 |
  Calibration of the full model (bin mean p -> observed): 0.07 -> 0.15, 0.16 -> 0.21, 0.25 -> 0.32, 0.35 -> 0.43,
  0.45 -> 0.49, 0.54 -> 0.50, 0.65 -> 0.66, 0.76 -> 0.66, 0.84 -> 0.73, 0.95 -> 0.95: usable mid-range, overconfident
  at the low end. **Life alone carries no signal at turn start** (the life-only model equals the prior): life matters
  only through the opponent's clock, which the board features carry. The early rounds (where the life-for-mana
  decisions are made) are the weak part (AUC 0.64-0.69): crude features, no card identity, no hand content.
  Data is cheap: every traced A/B adds ~10 positions per game; logging every searched leaf position with its game's
  outcome would add orders of magnitude more.
* **Two-sided playout leaf (cost probe running, `cost/`).** Measures a depth-0 vs depth-0 duel through the channel
  (both sides' beyond-horizon policy) against a one-sided depth-0 goldfish game (today's rollout leaf), per turn.
  Binomial: a win% to +-0.10 (1 se) needs ~25 playouts per leaf, +-0.05 needs ~100.
* **Objective.** Per-sample value = estimated win probability (from either leaf), aggregate = mean over the K samples,
  win turn only as a tie-break: a play change the USER adopts after a DPE measurement.

## E. Order of work (preliminary)

1. Finish the census (Part 2 counts per class and matchup, set-2 confirmation) -> fixes section B's settings.
2. P1 (forecast reuse, sound) and P3 (ordering): they pay for a longer forecast on the opponents' side.
3. Measure the section-B settings per matchup (forecast 5-6 for EE, d6-7) with DPE.
4. Learned value as the prong-2 leaf (cheap; richer features: card identities in hand/board, burn reach), behind a
   default-OFF lever, objective change measured with DPE; the two-sided playout only if the probe shows it affordable.

## Open questions for the USER (with my defaults; nothing waits on them)

* None yet that block: the settings and prunes above are proposals whose data is still running.
