# Duel horizon-miss census (2026-12-22, wip/duel-horizon)

Task design: `docs/design/duel-horizon-and-win-probability.md` section 3, under the USER's two-prong direction (section 0).
Status: **part 1 (static, all traced losses) DONE; part 2 (counterfactual arms on 52 sampled losses, 8 arms incl. forecast length at shipped settings) QUEUED** as a big
job behind the duel-int census (see "Part 2" below and `horizon-handoff.md`).

## 0. Section 1 of the design doc, checked against the code (duel-int 6420afa82)

| Claim in section 1 | Verdict | What the code does |
|---|---|---|
| Per sample a line scores its win turn; no win = max_turns + 1; K = 8 aggregate = samples won, then mean win turn, then sample 0 order | **correct** | `AIEngine.cpp` "K JOINT SAMPLES", `nck::Pick`; plus an exact-tie land key (`MTG_NCK_LAND_TIE`, default on) |
| "A few of its turns are played once beforehand ... EE example: 3 turns at depth 5 / 20 ms" | **imprecise** | `develop_turns = 3` for every side (`SideConfig`, manifest `develop_turns`, both sides alike). The forecast is made **once per own turn per joint sample: K = 8 forecasts**, each the other side's next 3 turns played by a copy of the other side's engine at ITS MODEL settings (`ModelDepth/ModelBudgetMs` = its play depth and `budget_ms`, NOT its 100 ms turn budget), against our board held passive. Plus lazy counterfactual forecasts (one per removable noncreature permanent, played on first read). A forecast stops early when its game ends (the opponent kills our passive board). |
| Depth / budget per deck | **corrected** | From the `[play]` lines of the castorder / threat-tiers batches: **EE d5** (no value_play: `source=default`), **Merfolk d5** (default depth), **Stompy d6**, **Cyclone d6**, **Burn d5 / 30 ms** (not in the set any more), **Midrange Burn d5** (no target_depth in its value_play: default). Model budget 20 ms (Burn 30); own-turn budget 100 ms (`a_/b_turn_budget_ms` in every duel manifest). Depth counts ROUNDS. |
| "Each notional opponent turn applies the forecast's burn and attacks; beyond the forecast only its board attacks" | **correct** | `LookaheadOpponentCombat`: turn k <= forecast length applies that turn's burn, then DevelopTo its combat board, attacks with everything untapped, our blocks SEARCHED (Wave response too); then DevelopTo its end board. k > forecast: the board as last developed attacks; no burn, no new cards. |
| "Counterfactual alternatives when our line removes one of its starting permanents" | **correct, with limits** | noncreature nonland permanents always; nontoken creatures only when the forecast burns us; several removed = the one whose forecast burns least (not combined). |
| "It does not react to our line beyond the counterfactual switch; cards drawn after the forecast are invisible" | **correct** | also: instants the opponent casts on OUR turn (end-step Bolt, Vial, flash) are never in a forecast (ForecastTurn covers its turns only). |
| "Beyond our horizon the leaf is goldfish-shaped: the opponent's value sidecar / rollouts estimate OUR turns to win and price no opponent" | **WRONG on both halves** | (1) No small-set deck uses a learned value leaf: EE has no `.value.json`; Stompy, Merfolk, Cyclone and Midrange Burn set `value_play.leaf = "none"` (`MulliganProfileIO.h` AttachValueSidecar: the Constant stand-in, trust depth 0), so the leaf is the **horizon rollout** (a one-sided greedy playout of our turns). Only Burn (left the set) has a live leaf table. (2) The rollout DOES price the opponent partly: its notional opponent turn calls the same race hook (`GameEngine.cpp` ~414, `InRolloutForCtrlInject`; TurnSolver `SimulateEndAndStartNextTurn`), so beyond the horizon the opponent's board still attacks every turn (and the forecast's burn/development applies while turn k <= 3). What it does not price: the opponent's development and burn after the forecast's 3 turns, its reactions, and its hidden cards beyond one determinisation per sample. A line that dies in the rollout scores no-win, so "low life" is visible exactly when the frozen board + the first 3 forecast turns kill us before our own rollout wins. |

So the correction to the doc's summary: *the danger of low life is visible when the opponent's board as of the end of
its 3rd forecast turn, attacking every turn into our greedy rollout's blocks, or the burn of those 3 turns, kills us
before our rollout wins; it is invisible when the kill needs the opponent's cards from turn 4 on, or cards the
determinisation did not deal it.*

## 1. Part 1: static census of every traced loss (no engine run)

Data: 2,699 traced duels (`build/scratch/duel/{castorder,review-set1,threat-tiers,fetch-defer,landdrop,stompy-st3,
ee-lockmana,kcensus,landtie,terastodon,plansig,life}`, 2026-12-14..21 binaries, d5/d6 shipped settings, K = 8);
2,526 decided games; the small-set rows below. Only EE's four pairings have ever been played (Midrange Burn has never
played a duel; the duel-int census will add it, see Part 2). Losses are counted on both seats: "EE vs X" = EE lost,
"X vs EE" = X lost. A/B arms of one deal are counted separately (they are different games after the first divergence).

Scripts: `build/scratch/duel/horizon/{inventory,census_static,agg_static}.py` (copies in `logs/duel/horizon/scripts/`).

### 1a. How the loser died

| loser vs opp | n | death rnd | final life | dmg: opp combat / opp noncombat / opp instant on our turn / own turn | kill turn: board-visible only / new attackers / burn in kill turn | fc saw kill at dist 1 | fc saw kill at dist 2 | burn under-forecast (dist <= 3) |
|---|---|---|---|---|---|---|---|---|
| EE vs Merfolk | 616 | 4.9 | -8.7 | 92 / 0 / 0 / 7 % | 596 / 20 / 7 | 574/614 | 365/614 | 41/2119 |
| Merfolk vs EE | 297 | 7.2 | -3.0 | 87 / 0 / 0 / 13 % | 297 / 0 / 0 | 275/296 | 158/296 | 13/1007 |
| Cyclone vs EE | 292 | 6.9 | -3.1 | 71 / 0 / 0 / 29 % | 292 / 0 / 0 | 235/292 | 133/292 | 37/1019 |
| EE vs Stompy | 258 | 4.4 | -9.0 | 91 / 0 / 0 / 8 % | 106 / 151 / 0 | 184/253 | 80/253 | 0/833 |
| EE vs Burn | 136 | 4.4 | -1.5 | 66 / 20 / 1 / 13 % | 23 / 14 / 101 | 107/136 | 62/136 | 144/444 |
| Stompy vs EE | 130 | 7.3 | -2.7 | 90 / 0 / 0 / 10 % | 130 / 0 / 0 | 112/130 | 65/130 | 0/454 |
| EE vs Cyclone | 96 | 6.3 | -10.6 | 92 / 0 / 0 / 6 % | 23 / 72 / 0 | 96/96 | 93/96 | 0/345 |
| Burn vs EE | 53 | 7.2 | -1.9 | 92 / 3 / 0 / 5 % | 53 / 0 / 0 | 50/53 | 21/53 | 4/175 |

"dist" = death round minus the loser's decision round. "fc saw kill" = the forecast made at that decision (sample 0, the
`[duel-dev] by=<loser>` line) ended early, i.e. the opponent killed our PASSIVE board inside its 3 forecast turns.
"own turn" damage = life lost during the loser's own turn: fetches, shocks and pain lands, and punisher triggers
(Eidolon of the Great Revel) -- these traces cannot separate the two.

### 1b. How early the forecast first showed the kill (largest dist at which the passive forecast already killed us)

| loser vs opp | n | dist <= 1 | 2 | 3 | >= 4 | never | life <= 5 at the last own turn |
|---|---|---|---|---|---|---|---|
| EE vs Merfolk | 616 | 220 (36%) | 271 (44%) | 61 (10%) | 62 (10%) | 2 (0%) | 70 (11%) |
| Merfolk vs EE | 297 | 131 (44%) | 138 (46%) | 21 (7%) | 6 (2%) | 1 (0%) | 72 (24%) |
| Cyclone vs EE | 292 | 154 (53%) | 118 (40%) | 10 (3%) | 10 (3%) | 0 (0%) | 75 (26%) |
| EE vs Stompy | 258 | 147 (57%) | 58 (22%) | 25 (10%) | 15 (6%) | 13 (5%) | 21 (8%) |
| EE vs Burn | 136 | 71 (52%) | 39 (29%) | 18 (13%) | 8 (6%) | 0 (0%) | 52 (38%) |
| Stompy vs EE | 130 | 65 (50%) | 57 (44%) | 8 (6%) | 0 (0%) | 0 (0%) | 29 (22%) |
| EE vs Cyclone | 96 | 3 (3%) | 7 (7%) | 25 (26%) | 61 (64%) | 0 (0%) | 5 (5%) |
| Burn vs EE | 53 | 32 (60%) | 13 (25%) | 6 (11%) | 2 (4%) | 0 (0%) | 14 (26%) |

(>= 4 can occur only where a forecast ended early for another reason, e.g. Cyclone's extra turns / Emrakul lines.)

### 1c. Reading (static; to be confirmed by Part 2)

* **Most kills are inside the 3-turn forecast window when they land, but they come into view LATE.** In 36-60% of the
  losses (every pairing but EE vs Cyclone) the passive forecast first shows the kill at the decision one round before
  death; in 80-94% by two rounds before. A 3-turn forecast cannot show a kill earlier than three opponent turns ahead,
  and our search scores a line by its own win turn, so a position that is lost in 4+ rounds looks like a no-win at best.
  Whether those games were already lost when the kill came into view is exactly what Part 2's arms measure.
* **Burn is a forecast-ACCURACY problem, not only a length problem.** EE vs Burn: the kill turn contained burn in 101 of
  136 losses; at the decisions within 3 rounds of death the sample-0 forecast under-stated the burn actually dealt in
  144 of 444 (32%) (every other pairing <= 4%). Final life is -1.5 on average (EE dies at 0..-5: the life it paid to its
  own lands is decisive in 77 of 136 -- 13% of all damage EE took was own-turn damage). 38% of these losses had EE at
  <= 5 life at its last turn. The forecast also never contains the opponent's instants on our turn (end-step Bolt).
  This is the USER's "going low on life is dangerous" case: the danger is in cards the forecast's one determinisation
  per sample did not deal Burn, and in Burn's turns 4+.
* **Stompy and Cyclone kill with DEVELOPMENT the board did not show** (EE vs Stompy: new attackers in the kill turn in
  151 of 258 -- Natural Order / Craterhoof; EE vs Cyclone: 72 of 96). That is the forecast's sampling (class d) or
  length (class c), never our own depth.
* **Merfolk kills with the board** (596 of 616 board-visible in the kill turn): the threat is visible to the
  lookahead's board attack at any depth, so losses there are either decided earlier (our horizon, class b) or a bad
  choice inside the horizon (class a). Part 2 separates the two.
* **The opponents' losses to EE** are board kills by Opalescence-animated enchantments (all board-visible); their
  forecast of EE shows the kill 1-2 rounds ahead.

### 1d. The duel-int census pairings incl. Midrange Burn (static, added 2026-12-23)

Source: the duel-int census (`build/scratch/duel/int/census`, binary 44e12994f, 200 `CEN__` jobs = 10 pairings of
{EE, Stompy, Merfolk, Cyclone, Midrange Burn} x both seats x 10 deals; the 80 `CNR` lever jobs excluded), run through
the same `inventory.py` -> `census_static.py` -> `agg_static.py` (+ `fix_sentinel.py`, below). Every decided game
(200/200). **Small n: 1-20 losses per row** -- these rows extend the coverage, they do not replace Part 1's EE rows.

| loser vs opp | n | death rnd | final life | dmg: opp combat / opp noncombat / opp instant on our turn / own turn | kill turn: board-visible only / new attackers / burn in kill turn | fc saw kill at dist 1 | fc saw kill at dist 2 | burn under-forecast (3-turn window, dist<=3) |
|---|---|---|---|---|---|---|---|---|
| Cyclone vs Stompy | 20 | 4.3 | -11.7 | 91 / 0 / 0 / 8 % | 8 / 12 / 0 | 17/20 | 7/20 | 0/68 |
| EE vs MidBurn | 19 | 4.1 | -0.9 | 45 / 42 / 1 / 11 % | 2 / 0 / 17 | 14/19 | 10/19 | 23/62 |
| Cyclone vs MidBurn | 18 | 3.6 | -1.2 | 54 / 34 / 0 / 12 % | 3 / 0 / 14 | 13/18 | 4/18 | 10/54 |
| Cyclone vs Merfolk | 16 | 4.2 | -7.1 | 85 / 0 / 0 / 14 % | 16 / 0 / 1 | 13/16 | 9/16 | 3/56 |
| EE vs Stompy | 16 | 4.1 | -11.7 | 92 / 0 / 0 / 7 % | 10 / 6 / 0 | 15/16 | 6/16 | 0/54 |
| MidBurn vs Merfolk | 15 | 4.9 | -9.3 | 98 / 0 / 0 / 2 % | 15 / 0 / 0 | 14/15 | 6/15 | 0/52 |
| EE vs Merfolk | 15 | 5.1 | -8.7 | 92 / 0 / 0 / 7 % | 15 / 0 / 0 | 13/15 | 13/15 | 0/51 |
| Cyclone vs EE | 14 | 6.6 | -2.4 | 75 / 0 / 1 / 23 % | 14 / 0 / 0 | 9/14 | 6/14 | 3/50 |
| MidBurn vs Stompy | 14 | 4.4 | -12.6 | 94 / 0 / 0 / 6 % | 8 / 5 / 0 | 10/14 | 5/14 | 0/47 |
| Stompy vs Merfolk | 12 | 5.2 | -11.3 | 96 / 0 / 0 / 4 % | 12 / 0 / 0 | 12/12 | 10/12 | 0/40 |
| Merfolk vs Stompy | 8 | 4.4 | -22.8 | 96 / 0 / 0 / 4 % | 5 / 3 / 0 | 7/8 | 5/8 | 0/26 |
| Stompy vs MidBurn | 6 | 4.0 | -1.5 | 60 / 37 / 0 / 2 % | 2 / 0 / 4 | 3/6 | 3/6 | 5/19 |
| EE vs Cyclone | 6 | 5.0 | -10.7 | 92 / 0 / 0 / 8 % | 4 / 2 / 0 | 6/6 | 6/6 | 0/22 |
| Merfolk vs MidBurn | 5 | 5.2 | -0.6 | 48 / 48 / 0 / 5 % | 0 / 0 / 5 | 5/5 | 3/5 | 4/17 |
| Merfolk vs EE | 5 | 8.2 | -5.0 | 91 / 0 / 0 / 9 % | 5 / 0 / 0 | 5/5 | 4/5 | 0/16 |
| Merfolk vs Cyclone | 4 | 4.0 | -9.0 | 86 / 0 / 0 / 14 % | 0 / 4 / 0 | 4/4 | 4/4 | 0/14 |
| Stompy vs EE | 4 | 8.5 | -4.2 | 91 / 0 / 0 / 9 % | 4 / 0 / 0 | 4/4 | 2/4 | 0/15 |
| MidBurn vs Cyclone | 2 | 6.5 | -13.5 | 91 / 0 / 0 / 9 % | 0 / 2 / 0 | 2/2 | 2/2 | 0/7 |
| MidBurn vs EE | 1 | 7.0 | -5.0 | 92 / 0 / 0 / 8 % | 1 / 0 / 0 | 1/1 | 1/1 | 0/3 |

* **Midrange Burn as the killer repeats the Burn pattern on every deck:** burn in the kill turn EE 17/19, Cyclone
  14/18, Stompy 4/6, Merfolk 5/5; noncombat damage 34-48% of what the loser took; final life -0.6 to -1.5 (dies by
  inches); and **the 3-turn forecast under-stated the burn actually dealt in 42 of 152 decisions within 3 rounds of
  death (28%: EE 23/62, Cyclone 10/54, Stompy 5/19, Merfolk 4/17)** -- the same gap as EE vs Burn (144/444, 32%), now
  shown to be general to burn opponents, not EE-specific (recommendation G2).
* **Midrange Burn as the loser dies to boards:** vs Merfolk 15/15 board-visible, vs Stompy 8 visible / 5 new attackers.
* Non-EE pairings: Cyclone vs Stompy 12/20 new attackers in the kill turn (Stompy's development, as for EE vs Stompy);
  Cyclone / Stompy / Midrange Burn vs Merfolk all board-visible.
* **Sentinel.** `CEN__Stompy__MBurn__08` gi 7068 ended with Midrange Burn's life at -268435456 =
  `dmgev::kLostLife` (`src/core/DamageEvents.h`: the sticky own-death sentinel), which wrecked the row mean
  (-19.2 M). Midrange Burn, at 1 life facing Worldspine Wurm with no blockers, cast Monastery Swiftspear in round 7 paying
  its last life point; the board was lethal next turn anyway, so the outcome does not change. `fix_sentinel.py` maps the
  sentinel to life 0 (own-turn damage 7, as in the trace). Part 1's 9 sentinel rows are all Prevent Damage (outside the
  small-set table), so Part 1's tables are unchanged (re-aggregated: identical).

## 2. Part 2: counterfactual arms (QUEUED; reshaped 2026-12-22 05:00Z before launch)

52 deals sampled with a fixed seed (`mkman.py`, seed 20261222): set 1 = 40 castorder `CO_generic` deals (per EE
matchup 7 EE losses + 3 opponent losses), set 2 = 12 fetch-defer `FDOFF` deals (2 + 1 per matchup) -- a separate seed
set, per the USER's caution. The predicted loser L (from the original run) gets the arms below; everything else (both
mulligans, the opponent, its model of L) is unchanged except in Fdb (new diagnostic levers, default off:
`a_/b_turn_depth`, `a_/b_develop_turns`, `a_/b_fc_real`). **8 arms x 52 deals = 416 jobs** (v1 had 6 arms / 312 jobs;
the deal sample is identical, `hz_manifest_v1*.json` kept beside it).

**Why the reshape.** USER, 2026-12-22, verbatim: *"5-6 turns ahead for ourselves is pretty reasonable, but forecasting
the opponent 3 turns is almost certainly an issue."* and *"5-6 turns everywhere might be good enough along with a good
evaluator at the leaves."* v1's only forecast-length arm (F8) stacked on depth 8 and a 4x budget, so it could not say
whether extending the forecast at the SHIPPED depth and budget fixes the losses. Fd and Fdb answer exactly that.
Today: own depth EE d5, Merfolk d5, Stompy d6, Cyclone d6, Burn d5 (Midrange Burn d5); forecast `develop_turns` = 3.

| arm | L's settings | if L now survives / wins first here (class order below), the loss was ... |
|---|---|---|
| S | shipped (the baseline on this binary) | (the loss is re-measured; a deal S wins is reported apart) |
| S2 | turn budget 101 ms | the churn base rate: a 1% perturbation |
| **Fd** | forecast `develop_turns` = L's own play depth (EE/Merfolk/Burn 5, Stompy/Cyclone 6); shipped depth + budget | **(f) the 3-turn forecast: fixed by forecast length alone, at shipped settings** |
| **Fdb** | BOTH sides' forecasts = their own depth (the symmetric setting) | read apart: does the symmetric setting move the matchup balance (both sides see further), and its CPU cost |
| B4 | turn budget 400 ms | (a) visible inside the horizon, chosen badly at the shipped budget |
| D8 | B4 + depth 8 | (b) beyond our horizon |
| F8 | D8 + forecast 8 turns | (c) beyond the opponent forecast (at depth 8) |
| C | F8 + forecasts on the opponent's REAL hand + library | (d) hidden information / sampling |
| none | - | unavoidable from the deal, or (e) opponent-side defect (trace review) |

**Class order (first arm where L survives): S2 (churn) < Fd < B4 < D8 < F8 < C.** Forecast length at shipped settings
is read BEFORE budget and depth, so a loss that the longer forecast alone recovers is class (f), never (a) or (b). Fd
is not nested with B4/D8 (each is a single-factor change from S; D8/F8/C stay cumulative), so the readout also gives
each arm's own recovery count, and the cross-table Fd x B4 (recovered by both / only one) says whether forecast length
and budget fix the same losses. Fdb is outside the class order: it changes the opponent too, so it is read per
matchup as the win-rate shift and the per-side CPU (`fc_cost_read.py ... S Fd Fdb`), against S2's churn.

**Cost (estimate).** S re-measured from the original runs of the 52 deals: 54.3 K CPU-s (both sides). Fd: EE losers
(36 deals) forecast for 1-3% of EE's CPU, so ~+2-4%; opponent losers (16) forecast for 78-98% of their CPU, so their
side ~x1.7-2 -> Fd ~60-65 K. Fdb: every opponent side forecasts longer (opponent CPU 29.3 K over the 52 deals) ->
~75-85 K. Together +135-150 K over v1's 0.8-1.1 M CPU-s, i.e. **~0.94-1.25 M CPU-s (+13-16%), ~11-15 h on 24 threads**:
under the 1.5x limit, so every v1 arm is kept.

**Forecast cost probe (lane, before Part 2).** `fcost_manifest.json` (`mkfcost.py`): 8 set-1 deals (per EE matchup the
first EE loss and the first opponent loss) at shipped settings, `HF3` (forecast 3) vs `HFd` (both sides at own depth,
= Fdb), plus 2 `HBI` jobs (Burn + Stompy EE-loss deals) with every lever SET EXPLICITLY to its default (turn_depth =
play depth, develop_turns 3, fc_real false), whose digests must equal HF3's: the lever byte-identity check. Read with
`fc_cost_read.py fcost/batch.err fcost_manifest.json HF3 HFd`: per side CPU per game, per round, forecasts made, CPU
per forecast, and the paired ratio. Marker `fcost.DONE`.
**Ran 2026-12-23 (rc=0, 18 games).** Lever byte-identity: **PASS** -- `HBI__CO_generic__burn__28` and
`HBI__CO_generic__stompy__20` (every lever set explicitly to its default) give the same a/b digests as HF3
(31919369db83292d / 9541f514642f6b40 and 7e9efe041723e4d5 / 29ef342699da9514). Forecast cost: recommendation.md
section 2 (symmetric depth ~+1% total CPU, ~+8% per round on 8 deals).

**Run log.** Started 2026-12-23 18:55Z (24 threads, cap 20 GB, 24/24 busy). **Aborted itself at 01:51Z on the RSS cap**
(rss 20.08 GB > `MTG_RSS_CAP_GB`=20 with 24 long duels in flight; rc=137; 206/416 jobs streamed, ~24 in-flight games
lost, the longest D8/F8 Merfolk games 4.8-5.6 h in). Resumed by `run_hz_resume.sh` (queued 01:52Z, 16 threads to stay
under the cap, `--resume`, marker `hz/hz2.DONE`).

**INTERIM counts (206/416 jobs, 22 deals complete; no Cyclone and no set-2 deal finished yet -- NOT a result):** among
the S arm's losses, non-losses per arm: S2 0/23, **Fd 0/23**, B4 2/22, D8 2/22, F8 0/21, C 2/22, Fdb 1/23 (all
recoveries in Merfolk deals; Burn 0/8 and Stompy 0/5 in every arm). 18 of 22 classified S losses are lost in EVERY
arm ("none"); S reproduced the original loss in 23 of 27 deals. Fd x B4: only B4 recovered 2, neither 20. EE wins
S / Fd / Fdb: Burn 3 / 2 / 2 of 10, Merfolk 3 / 3 / 4 of 10, Stompy 1 / 1 / 0 of 7. Full per-deal table:
`data/hz_read_partial_206.md`.

A flip counts only above the S2 churn rate; set 2 confirms the set-1 class mix. Class (e) (the opponent's model,
provider, forecast or card handling responded wrongly) is judged from the traces of the S arm and of any arm whose
result flips. Every flip will be listed with its repro (manifest job name in `build/scratch/duel/horizon/hz_manifest.json`).
Per-decision beliefs: the run sets `MTG_NCK_TRACE=1`, and this branch tags each candidate line with job, turn and pick,
so the turn at which L's search first saw every candidate lose (`nw` on all samples) is read per arm.

**Caveat on arm design.** These are whole-game re-runs from the same deal, the repo's recovery-check shape: once L's
first decision differs, the rest of the game (draws through shuffles, the opponent's responses) differs too, so a single
flip is weak evidence; the class COUNTS are read against S2's flip rate, and DPE (`wip/duel-dpe`) is the
decision-level instrument when it lands. d8 b0 was not used: an EE turn costs ~90 CPU-s at the shipped 100 ms budget
(Part 1 cost table), so an unlimited d8 search is not tractable for 52 x 8 games; 4x budget is the large-budget arm.

**Two forecast gaps that length alone does not fix** (Fd cannot recover them; they stay in the residual): the
opponent's instants on OUR turn are never forecast (the forecast plays the opponent's own turns against our passive
board), and the forecast under-stated burn in 144/444 EE-vs-Burn decisions within 3 rounds of death (cause not yet
split between the sampled hand and the forecast model). C (real hand/library) sizes the sampling share of the second;
the first needs a model change.
