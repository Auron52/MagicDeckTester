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

Forecast-length direction (USER, 2026-12-22, verbatim): *"5-6 turns ahead for ourselves is pretty reasonable, but
forecasting the opponent 3 turns is almost certainly an issue."* / *"5-6 turns everywhere might be good enough along
with a good evaluator at the leaves."* / *"(but I agree that we still need more depth than what we are using
currently)"* / *"These evaluators will not be accurate enough to make up for a serious lack of depth."*

**Structure (per the USER): 1. symmetric depth -- the opponent forecast as long as our own search; 2. its cost; 3. the
prunes that make it affordable; 4. the forecast gaps length alone does not fix; 5. only then the leaf evaluator for
what lies beyond.**

Evidence: `census.md` (Part 1 static census of 2,526 decided traced duels; Part 2 queued, now with the forecast-length
arms Fd / Fdb at shipped settings), the cost split below, the
value-function data probe below. Every number names its source.

## 1. Symmetric depth first: forecast = own depth (5-6 turns everywhere)

Today every side searches 5-6 rounds (EE d5, Merfolk d5, Burn d5, Midrange Burn d5, Stompy d6, Cyclone d6) but models
the other side for only 3 turns (`develop_turns = 3`): in rounds 4-6 of our own lookahead the opponent plays no new
creature, no burn and no development, and only attacks with the board it had. The proposal to measure first is
**`develop_turns` = the side's own play depth** (5 or 6) at the shipped depth and budget, on both sides.

* **Evidence it is the gap (static, Part 1):** the kill first appears in the loser's 3-turn forecast only 1 round before
  death in 36-60% of losses (within 2 rounds in 80-94%; EE vs Cyclone 3+ rounds). EE vs Stompy dies to development in
  the kill turn (151/258), EE vs Burn to burn in the kill turn (101/136): exactly what a 3-turn forecast stops modelling.
* **Measurement (Part 2):** arm **Fd** (the loser's forecast = its own depth, everything else shipped) gives the
  recoveries from forecast length alone, read before budget and depth (class (f)); arm **Fdb** (both sides) gives the
  matchup-balance shift of the symmetric setting. D8 is then the check whether more OWN depth adds anything once the
  forecast matches. **Result: pending (`hz/hz.DONE`).**

## 2. What symmetric depth costs

* **Asymmetric by design of today's search (section A below):** EE forecasts for 1-3% of its CPU, so EE at
  `develop_turns` 5 costs EE ~+2-4%. Every opponent spends 78-98% of its CPU forecasting EE (K = 8 forecasts x 3 EE
  turns per own turn, each EE turn a d5 search at the model budget), so an opponent at 5-6 turns costs that side
  ~x1.6-2 IF a forecast turn cost the same at turn 4-6 as at turn 1-3 (the prior guess; the probe below shows it does
  not, because forecasts stop when the passive board dies).
* Per-forecast CPU today (fetch-defer/ab, 25 games per row, `fc_cost_read.py`): Burn forecasting EE 6.8 CPU-s per
  forecast, ~41 forecasts per game (93% of Burn's CPU); EE forecasting Burn 0.19, Merfolk 0.63, Stompy 0.14,
  Cyclone 0.29 CPU-s per forecast.
* **Measured (forecast cost probe, 2026-12-23, `fcost/`, 8 set-1 deals, both sides 3 turns vs own depth 5/6, shipped
  depth + budget, frozen bin/mtg.hz, lane 2 slots): symmetric depth costs ~+1-8%, not x1.6-2.**
  | arm | games | rounds | CPU-s total (A EE / B opp) | CPU-s per round | forecasts (A / B) | forecast CPU-s (A / B) | CPU-s per forecast (A / B) |
  |---|---|---|---|---|---|---|---|
  | HF3 (3 turns) | 8 | 47 | 9,881 (4,513 / 5,368) | 210 | 352 / 392 | 1,228 / 2,684 | 3.49 / 6.85 |
  | HFd (5/6 turns) | 8 | 44 | 10,016 (4,440 / 5,577) | 228 | 328 / 336 | 1,021 / 2,516 | 3.11 / 7.49 |
  Per side, paired medians (n = 2 per row): the opponents' CPU per forecast of EE x1.30 (Burn, 5 turns), x1.36 (Stompy,
  6), x1.01 (Merfolk, 5), x1.07 (Cyclone, 6). **Why it is cheap:** a forecast stops when the opponent kills our
  PASSIVE board, which in these matchups mostly happens by turn 3-5, so turns 4-6 are rarely played out. **Caveats:**
  n = 8 deals; 4 of 8 games took a different path (digests differ), so totals mix forecast cost with game length;
  forecast CPU is heavy-tailed (EE forecasting Merfolk in `merfolk__07`: 1,189 CPU-s in one game at 3 turns, 804 at
  5; EE forecasting Stompy in `stompy__02`: 5.5 -> 188 CPU-s); per-game CPU in the shared lane varies (HBI repeats of
  identical games read 33 vs 182 CPU-s for EE). Part 2's S vs Fdb over 52 deals is the confirming number
  (`fc_cost_read.py hz/batch.err hz_manifest.json S Fd Fdb`).
  Outcomes, same 8 deals: the winner changed in 1 (`cyclone__27`: EE lost at 3 turns, won at 5/6); 4 games were
  byte-identical (short games, rounds 3-4).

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

## 3. Prunes and design options that make it affordable (each default OFF until the A/B + large-budget check + USER agreement)


Evidence plan for every prune: (1) held-out paired A/B on the pairings it touches (a separate seed set from the one it
was designed on), (2) the large-budget check on every game it moved (d8 b0 where tractable, else 4x budget, or DPE at
the divergence once `wip/duel-dpe` lands), (3) every removed winning line classified as **clairvoyant only** (it wins
only with knowledge of hidden cards: acceptable) or **non-clairvoyant** (a player without that knowledge would play it
and win: root-cause it as a bug or narrow / re-rank the prune), and (4) for every flip, a check that the OTHER side
responded correctly (its model, provider, forecast and card handling), since the defect is not always the deciding
player's.

| candidate | where the work goes | why it may be safe | kind |
|---|---|---|---|
| P1. Forecast reuse across the K samples | opponents forecasting EE: 78-98% of their CPU (x1.6-2 more at 5-6 turns) | two samples whose determinisations deal the same cards to the forecast's 3 turns (same hand + same top draws) give the same forecast: an identity fold, sound | sound fold: default ON once proved byte-identical |
| P2. Forecast-model depth below the play depth (forecast EE at d3) | same | the forecast is a model, not a decision; depth 3 may predict EE's board as well as depth 5 | LOSSY model change: A/B on the forecast's agreement with EE's real turns (`MTG_DUEL_AGREE` already measures it) + win-rate A/B |
| P3. H4: futile attack frames vs a visible Wave loop ordered last (budget wave) | Merfolk / Stompy no-win searches, 5-16x CPU (WP-A) | ordering only | order: safe by construction at large budget |
| P4. H1: EE land-drop prune | EE own search (CPU 0.82x measured) | -1.2 pp [-5.3, +2.9] so far | lossy: USER Q already open |
| P5. Cross-scoring rounds of NC-K: stop when the leader is ahead on every sample | EE own search | stopping rule over a finished set: lossy only if a later candidate could win more samples | budget-staged (a price), inert at unlimited budget |
| P6. (design option, not implemented) Forecast carried across our own turns | the opponent side's forecasts (5-6 turns re-forecast every own turn) | the forecast made at our turn t covers the opponent's turns t..t+N; at turn t+1 the first N-1 of them are re-forecast from a state that differs only by what happened since. Reusing them is sound only when the opponent's state AND our passive board are unchanged (identity, a cache keyed on both); otherwise it is a stale model | sound when keyed on full state (likely few hits); keyed on less it is LOSSY: agreement A/B (`MTG_DUEL_AGREE`) + win-rate A/B |
| P7. (design option, not implemented) Per-turn forecast budget taper (turns 1-3 at the model budget, 4-6 at less) | same; the extra turns are the new cost | the late forecast turns matter less to the current decision; a price, not a gate | LOSSY model change (forecast is a model): agreement + win-rate A/B; must stay inert at unlimited budget to count as a price |

## 4. Forecast gaps that length alone does not fix (separate items)

* **G1. The opponent's instants on OUR turn are never forecast.** The forecast plays the other side's own turns against
  our passive board; a burn spell or trick cast in our turn (end of turn, in combat) never appears in it, at any
  `develop_turns`. Measured size so far is small: in EE vs Burn, opponent instants on EE's turn were 1% of the damage
  EE took (Part 1, `census.md` 1a; 0% in the other pairings), but the traced decks hold few instant-speed threats and
  the share is of damage, not of decisive points. Needs a model change (an opponent-response window inside the
  forecast / our lookahead), not a longer forecast. (Distinct from EE's OWN-turn life loss -- fetches, shocks, pain
  lands, Eidolon triggers: 13% of EE's damage vs Burn, decisive in 77/136 -- which the forecast does not cause.)
* **G2. The forecast under-stated burn in 144/444 EE-vs-Burn decisions** within 3 rounds of death, and it is general to
  burn opponents: against Midrange Burn (duel-int census, `census.md` 1d) 42/152 (28%) across EE 23/62, Cyclone 10/54,
  Stompy 5/19, Merfolk 4/17 (non-burn opponents: 0-6%). Part 2's C arm
  (forecasts on the real hand + library) sizes the sampling share; the rest is the forecast model (what the opponent
  is modelled to cast and when). A burn-reach term per opponent card pool is a prong-2 mitigation, not a fix.

## 5. Prong 2: the leaf, only for what lies beyond symmetric depth

The USER: *"These evaluators will not be accurate enough to make up for a serious lack of depth."* So the leaf is
sized AFTER sections 1-3, for the positions still past 5-6 turns (long games: EE vs Cyclone first).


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
* **Two-sided playout leaf: cost probe DONE (2026-12-23, `cost/`, 160 games, frozen bin/mtg.hz, lane 2 slots; v1 died on
  Burn's depth lock and v2 on a lane-script swap, both relaunched unchanged in substance).** 10 castorder deals per EE
  matchup, whole games from the deal at depth 0 on both sides through the duel channel (P0 responses on, P0r off), vs
  each deck's one-sided depth-0 goldfish game (today's rollout-leaf shape). CPU from `[duel] a_cpu_ms + b_cpu_ms`
  (ms resolution: the numbers are a few ms, so read them as orders of magnitude); mulligan CPU was 0 at depth 0.
  | arm | vs | rounds | CPU-ms/game (both sides) | CPU-ms per round (2 side-turns) | EE wins / 10 |
  |---|---|---|---|---|---|
  | P0 | Burn | 4.8 | 7 | 1.5 | 2 |
  | P0 | Cyclone | 8.5 | 22 | 2.6 | 9 |
  | P0 | Merfolk | 4.9 | 12 | 2.4 | 1 |
  | P0 | Stompy | 4.6 | 4 | 0.9 | 0 |
  | P0r | Burn / Cyclone / Merfolk / Stompy | 4.8 / 8.5 / 4.4 / 4.6 | 5 / 21 / 10 / 4 | 1.0 / 2.4 / 2.3 / 0.8 | 2 / 9 / 0 / 0 |
  Goldfish depth 0, CPU-ms per own turn: EE 0.16-0.20; Burn 0.29, Merfolk 0.39, Cyclone 0.59, Stompy 0.70.
  * **Per side-turn the two-sided playout costs ~0.5-1.3 ms, about 2-4x a one-sided rollout turn**; responses on (P0
    vs P0r) add 5-50%.
  * **Per leaf:** remaining rounds (~5) x ~2 ms x 25-100 playouts = **~0.25-1 CPU-s per leaf**. That is far too dear
    per search-tree leaf (today's EE turn is ~90 CPU-s over many leaves), but affordable at the ROOT: K = 8 samples x
    ~20 candidates x 25 playouts ~= 40 CPU-s per turn, the same order as today's own-turn search. So the two-sided
    playout fits as a root / candidate-level evaluator, or as the label generator for a learned value (cheap data:
    ~10 ms per labelled game), not as an in-tree leaf.
  * **Bias caveat:** depth-0 vs depth-0 outcomes are skewed (EE wins 0-2 / 10 vs Burn, Merfolk, Stompy, 9 / 10 vs
    Cyclone), not a calibrated win probability; it would need calibration against shipped-play outcomes (or the
    learned value, trained on shipped-play outcomes, instead).
* **Objective.** Per-sample value = estimated win probability (from either leaf), aggregate = mean over the K samples,
  win turn only as a tie-break: a play change the USER adopts after a DPE measurement.

## 6. Prong 1 detail: depth and opponent-model depth per matchup (replaced by Part 2's counts)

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

## E. Order of work (preliminary)

1. Finish the census: Part 2's Fd (forecast = own depth, shipped settings) recoveries per matchup first, then B4 / D8 /
   F8 / C, set-2 confirmation; the forecast cost probe and Part 2's S vs Fd vs Fdb CPU -> sections 1-2 with numbers.
2. If Fd recovers losses above churn: symmetric depth (`develop_turns` = own depth, both sides) is the proposed setting,
   a USER-owned default change, put to the USER with its win-rate and CPU numbers.
3. P1 (forecast reuse across samples, sound) and P3 (ordering) to pay for it on the opponents' side; P2 / P6 / P7 only
   as measured, USER-agreed options.
4. G1 (opponent instants on our turn) and G2 (burn under-forecast) as their own model items.
5. Own depth beyond 5-6 (D8) only if Part 2 shows recoveries D8 adds over Fd.
6. Learned value as the prong-2 leaf for what remains beyond 5-6 turns (richer features: card identities in hand/board,
   burn reach), behind a default-OFF lever, objective change measured with DPE; the two-sided playout only if the cost
   probe shows it affordable.

## Open questions for the USER (with my defaults; nothing waits on them)

* None yet that block: the settings and prunes above are proposals whose data is still running.
