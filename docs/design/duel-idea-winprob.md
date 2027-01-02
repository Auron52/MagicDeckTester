# Idea: a learned duel win-probability model (keep model, calibrated leaf, plateau grade) (2027-01-02)

Idea agent `winprob` (brief `logs/duel/ideas/IDEAS-BRIEF.md`). Branch `wip/idea-winprob` off `wip/ctl-int13ke`
(9e201dfc89). Design plus data tooling; the only engine code is a manifest field for generating keep counterfactuals
(section 6.2), inert unless a job sets it. Numbers come from the traces already on disk. No build and no games were run.

## 0. Summary and ranking (by value for the current 5 decks)

| rank | idea | what it buys | soundness class | first decks |
|---|---|---|---|---|
| 1 | **W1 learned duel keep model** (opening-hand win%) | quality: 4 of 5 decks mulligan 0.5-1.1 times per game on goldfish keep tables that score interaction as blanks | USER-owned keep policy (valuation): shadow mode first, adoption by USER | MBurn, Cyclone, Merfolk, then Stompy |
| 2 | **W3 plateau grade**: P(win) as the no-win value | quality where no world wins (365 such decisions in set11's ~3,000 half-turns) ("stabilise, clear their board") | valuation lever, default OFF, USER adopts | Cyclone, EE, MBurn |
| 3 | **W2 calibrated leaf at the end of the modelled window** (W2a grade, W2b cut) | quality: the per-world "win" is badly optimistic (8/8 worlds -> 62% of games won). CPU: W2b stops rollouts where the opponent stops being modelled | valuation lever, default OFF, USER adopts. Re-prices; removes no line | Cyclone, EE, Merfolk |
| 4 | W4 world order in stage 2 (model-free first) | CPU: the sound bound trips sooner | lossless re-price (digest identity) | all |
| 5 | W5 graded values for adaptive K (USER item 14) | fewer escalations to 12/16 worlds | follows W2/W3 | all |

The data needed for W2-W3 already exists as a by-product of the review sets and A/Bs: 782 recent small-set games
(15,048 labelled positions, 1,420 final keeps, 4,569 vote tables). A first held-out fit with 22 public features reaches
AUC 0.80 on positions. The keep data does not teach hand quality by itself: hand content adds nothing held out (2c).
So W1 needs strong priors, a bootstrapped target and paired counterfactuals, not a bigger logistic. **No generation
batch is needed to start.** The only CPU job proposed is W1's optional keep-counterfactual batch (6.2), and only for the
hands where the model and the current policy disagree.

## 1. The USER rulings this is designed within (verbatim)

- 2026-12-22: *"But certainly we may still want to try a value-leaf or maybe even some kind of smarter learned evaluator
  to handle depths beyond what we can handle reasonably."* / *"These evaluators will not be accurate enough to make up
  for a serious lack of depth."* / *"5-6 turns ahead for ourselves is pretty reasonable, but forecasting the opponent 3
  turns is almost certainly an issue."* / *"5-6 turns everywhere might be good enough along with a good evaluator at the
  leaves."*
- 2026-12-26: *"We should be optimizing for win% not win turn."*
- 2026-12-26 (keep): *"I don't want to waste time on hand written rules unless they also help with something else like
  the discard heuristic."* / *"Having rules just for mulligans is not."* / *"I would like an eventual approach as well"*.
  The keep-policy proposal records that approach as a learned opening-hand win% model or a duel table
  (`duel-keep-policy-proposal.md` section 9).
- 2026-12-31: *"Even if none find the win the longer you can survive the better chance you have of turning things around.
  We should try to stabilize by clearing their board, removing their combo etc. even if we are unlikely the win in the
  long term."*
- 2026-12-31: *"I don't think cutting the forecast games or turns is a particularly good idea because it misses too
  much."* So every idea here leaves forecasts as they are. W2b shortens only our own playout past the modelled window.
- 2026-12-31 (item 14): *"Even if we want to do 16 futures some of the time we could only do that when we can't come to a
  reliable consensus."*
- 2026-12-22: *"Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling."* This
  design proposes no prune. Every lever re-prices (valuation or order), and "do nothing more" stays scored everywhere.
- 2027-01-02: *"We can enable any reuse that is truly lossless and not redoing playouts we have already done is one of
  those."*

## 2. Data inventory (what is on disk, what is missing)

Tool: `scripts/duel_winprob_extract.py` (this branch). Pure Python; reads `<job>_gi<N>_duel.json` traces. Outputs
`build/scratch/idea-winprob/{positions_recent.csv, keeps_recent.jsonl, votes_recent.jsonl, inventory_recent2.txt,
fit_recent.txt, vote_vs_model.txt}`.

**What a trace records (format `duel-replay-1`).** Every step carries BOTH sides' full zones: battlefield (name, tapped,
`pt`, attachments), hand, library in order, graveyard, exile, and life. It also records the result (winner, round, lives),
each mulligan decision (the 7 seen, attempt, kept, and the bottoms in the text), and per-decision `why` lines. Those lines
hold the NC-K vote table: each candidate's per-world win turn, the played candidate, completeness rounds and re-scores.
This is an omniscient state trajectory with its outcome, plus the engine's own K-world estimate at each decision.

| source (recent engines) | games | decided | positions (x2 sides) | keep decisions | vote tables |
|---|---|---|---|---|---|
| set9 (int13c) | 100 | 100 | 2,016 | 344 | 621 |
| abd1 (int13d1) | 100 | 100 | 2,216 | 345 | 683 |
| set10 (int13h; many `stop_after_round` partials) | 111 | 40 | 1,446 | 382 | 455 |
| set11 (int13j; still running) | 237 | 236 | 5,472 | 788 | 1,820 |
| bigq/winprob_int12 | 234 | 234 | 4,538 | 859 | 1,213 |

Per pairing (both seats): Cyclone-EE 113, Cyclone-Stompy 134, EE-Stompy 116, Merfolk-Stompy 89, EE-Merfolk 79,
MBurn-Stompy 58, EE-MBurn 57, Cyclone-Merfolk 47, Cyclone-MBurn 46, MBurn-Merfolk 43. Older traces add roughly 3,000
games (set1-8, the S1 census/kab, stage3, threat-tiers, life, fetch-defer and horizon A/Bs). They come from older engines
and some other decks, and are usable with an engine-set intercept.

**Caveats.** (1) A/B arms replay the SAME deal, so rows are correlated: every held-out split below groups by deal (the
seed pair), 287 deals. (2) The labels are the program's own play on both sides, so the model learns today's engine,
defects included. It is refitted per review set (seconds). (3) set10's partials have no winner and are excluded.

**What is missing.**
- The side's information state. The trace is omniscient. Features can be restricted to public facts plus own hand, but
  which opposing hand cards were KNOWN (revealed) is only implicit (REVEAL steps). The `[fc-trace] y_hand=[... *]` marks
  exist only under a trace flag.
- In-search states. The leaf (W2/W3) is evaluated on HYPOTHETICAL states at the end of a search line, which real games
  never visit exactly. No such rows exist. A C++ row dump at the window end closes this gap (section 6.1).
- Counterfactual outcomes. Mulliganed 7s are never played: 311 distinct first-decision mulliganed 7s across the 5 decks
  have no outcome. Section 6.2 adds a forced-keep field to generate paired labels for them.
- Rollout-outcome labels (to distil the rollout itself) are not logged anywhere.
- The C++ feature values. The Python featurizer is a prototype. A model the engine evaluates must be fitted on rows the
  C++ featurizer produced, or pinned equal by a unit test (6.1).

### 2a. The current per-world value is badly calibrated (the case for W2/W3)

The vote's PLAYED candidate, share of worlds whose line won inside the rollout (to the game's turn cap), against whether
that side went on to win the game. 4,569 decisions (`inventory_recent2.txt`):

| worlds won | 1/8 | 2/8 | 3/8 | 4/8 | 5/8 | 6/8 | 7/8 | **8/8** |
|---|---|---|---|---|---|---|---|---|
| decisions | 242 | 316 | 282 | 293 | 285 | 497 | 524 | 2,129 |
| game won | 0.12 | 0.10 | 0.17 | 0.24 | 0.27 | 0.36 | 0.46 | **0.62** |

All worlds won: rounds 1-2 0.52, rounds 3-4 0.67, rounds 5+ 0.73. By deck: Cyclone 0.56, Stompy 0.60, MBurn 0.61,
EE 0.68, Merfolk 0.70. As a probability, the share of worlds won has Brier **0.328**. A constant scores 0.25. The share
does order positions (AUC 0.716), but as a value it says "certain win" about a coin flip.

This is the known mechanism, now sized. Past the opponent's forecast (3 turns) the lookahead opponent only attacks with
its current board: it never casts, develops or burns (DuelChannel.cpp `one_turn`, "nothing happens beyond the
forecast"). So a rollout that runs to turn 15 "wins" against a frozen opponent. The set11 reviews hit it directly:
FIX-QUEUE #9 (*"all 8 worlds read an EE win in the turn it dies"*), #11 (*"Merfolk's forecast is optimistic too: 8/8
wins one turn before EE's Opalescence lock"*), #2 (Stompy passes holding Forest + Archdruid + Mystic, because 8/8 worlds
won either way and the win-turn sum picked the pass).

### 2b. A first learned model, and what it adds to the vote

Held-out logistic regression (`fit_recent.txt`; ridge, 5 folds grouped by deal). One row per half-turn start and side,
22 features knowable to that side: life both, lands both, creatures / power / toughness both, nonland permanents both,
hand sizes both (the opponent's contents never used), own hand lands / castable / burn, library sizes, round, active,
on the play, and two clocks (turns to kill with the board plus burn in hand, and the opponent's board clock on us).

| model | rows | AUC | log loss | Brier |
|---|---|---|---|---|
| constant | 15,048 | 0.500 | 0.693 | 0.250 |
| 22 features | 15,048 | **0.801** | 0.547 | 0.183 |
| + deck one-hots (both seats) | 15,048 | 0.806 | 0.545 | 0.180 |

AUC by round (with deck one-hots): r1 0.771, r2 0.775, r3 0.783, r4 0.815, r5 0.802, r6 0.864, r7+ 0.92-0.93. By deck:
EE 0.795, Stompy 0.774, MBurn 0.762, Merfolk 0.737, Cyclone 0.731. The census probe of 12-22 reached 0.75 overall and
0.64-0.69 in rounds 1-4 (`duel-horizon-and-win-probability.md`), so these features are clearly better early.

**Complementarity with the vote** (`vote_vs_model.txt`, `scripts/duel_winprob_vote_vs_model.py`). Joined on game, round
and side: 4,569 vote decisions (contested positions, so harder than the average row). Each arm is a held-out logistic:

| predictor of the game result | AUC | Brier | AUC r1 / r2 / r3 / r4 / r5+ |
|---|---|---|---|
| vote share alone (calibrated) | 0.699 | 0.210 | 0.647 / 0.655 / 0.693 / 0.772 / 0.742 |
| position model alone | 0.708 | 0.220 | 0.744 / 0.733 / 0.703 / 0.686 / 0.655 |
| **both** | **0.772** | **0.196** | 0.767 / 0.748 / 0.751 / 0.788 / 0.784 |

The two carry different information. The model is stronger early, when the rollout's frozen-opponent bias is largest.
The vote is stronger later, when its lines reach real kills. The combination is what W2 builds: keep the search's wins
inside the modelled window, and value what lies beyond it with the model.

### 2c. The keep data (the case for W1)

Final keeps in the recent sets (1,420 side-games), with win rate by cards kept:

| deck | keeps 7 | won at 7 | won at 6 | won at 5 | mulligans per game (set9 / set10 / set11) |
|---|---|---|---|---|---|
| EE | 69% | 0.52 (225) | 0.18 (93) | 0.00 (7) | 0.34 / 0.38 / 0.20 (bucket keep stopgap) |
| Stompy | 54% | 0.67 (190) | 0.70 (113) | 0.31 (49) | 0.71 / 0.76 / 0.55 |
| Merfolk | 40% | 0.85 (99) | 0.73 (104) | 0.65 (43) | 0.88 / 0.74 / 0.71 |
| Cyclone | 35% | 0.41 (111) | 0.09 (101) | 0.18 (105) | 0.85 / 0.56 / 1.04 |
| MBurn | 38% | 0.68 (69) | 0.53 (51) | 0.30 (60) | 0.84 / 1.25 / 1.08 |

The per-card-count win rates are confounded (weak 7s get mulliganed), but the mulligan RATES are not plausible for
duel play. Cyclone reaches 5 cards in a third of its games. Set11 hands mulliganed at 7 include **MBurn: Searing Blaze,
Mountain, Lightning Bolt, Mountain, Price of Progress, Mountain, Chain Lightning**, and **Merfolk: Spreading Seas,
Silvergill Adept, 2 Waterlogged Grove, 2 Vodalian Hexcatcher, Lord of Atlantis**. Both are ordinary duel keeps. The four
table decks decide keeps on goldfish WIN TURN, where Blaze, Price of Progress, Spreading Seas and Remand are blanks
(`duel-keep-policy-proposal.md` section 1). FIX-QUEUE #7 flags the same for Stompy (*"mulligans strong 7s (to 4 in
S11__Stompy__EE__01)"*).

**The logged keeps alone cannot teach hand quality** (`scripts/duel_winprob_keepfit.py`, `keepfit.txt`). A held-out
logistic on the 1,420 final keeps (287 deals), predicting the game result:

| features | AUC | Brier | AUC per deck (EE / Stompy / Merfolk / Cyclone / MBurn) |
|---|---|---|---|
| matchup + cards kept + play/draw | **0.762** | 0.197 | 0.75 / 0.65 / 0.60 / 0.52 / 0.75 |
| + crude hand content (lands, curve, creatures, burn, instants) | 0.748 | 0.207 | 0.74 / 0.64 / 0.50 / 0.51 / 0.72 |

Hand content adds nothing at this sample size. One binary game result per hand is too noisy against roughly 300 hands
per deck, and the crude features overfit. This decides W1's shape (section 4). The hand signal has to come from (a)
strong priors with few free parameters: the goldfish keep table's own per-hand value and the deck's bucket fill, plus a
small duel correction; (b) lower-variance labels: the position model's P(win) at the start of round 3 instead of the 0/1
result (a bootstrapped target: it sees the early development the keep produced, at AUC 0.78); and (c) paired
counterfactuals on common deals (6.2). Each of these removes deal noise the observational fit cannot.

## 3. The model

**Features** (`duelwp::Features`, one vector per (state, perspective side)). Every feature is public, or the side's own
hidden information. The opponent's hand contents are never used, inside a determinised world either. This matches the
training rows and keeps the leaf free of clairvoyance.
- Race: life both; board power / toughness both; evasive power (flying, unblockable, islandwalk against an Island) both;
  clock each way; burn in own hand; own untapped mana at the next turn.
- Development: lands, mana sources (creatures and auras included), nonland permanents both; own hand lands, castable
  spells next turn, hand size; opponent hand size; library sizes.
- Deck-key flags from the duel providers, which already name them: EE lock pieces on board (Evening, Opalescence, Wave
  with counters); Cyclone on board and fuel in hand; Stompy Ghalta / Craterhoof in hand; Merfolk lords; MBurn damage in
  hand. These are data the providers expose (DuelBase hooks), not rules.
- Interaction x opponent: `eehand::CardAnswerTerm` / `InteractionValue` (already callable on any card against any
  opponent decklist) summed over own hand.
- Context: round, active side, on the play, deck-me and deck-opp one-hots (one pooled model: 43-124 side-games per
  ordered pairing is too few for per-matchup models).

**Model class.** Start with ridge logistic regression, evaluated in fixed point (integer logit, integer sigmoid table) so
a decision stays a pure, platform-independent function (USER 12-31: *"It does need to maintain determinism"*). If the
logistic saturates, move to a small GBDT (depth 3-4, 50-150 trees) on the existing fixed-point tree machinery
(`KeepModel.h` `MidGameTreeNode` / `FlatTrees`, byte-identical traversal). Use monotone constraints on life and power
(the census probe's own-life weight came out negative; a constrained fit cannot do that). Calibrate with an isotonic map
on held-out folds.

**Labels.** (a) Game outcome from real positions (available now; W1, W2, W3). (b) Outcome of the in-search states the
leaf sees. Proxy: real positions at the same round. Target: the row dump at the window end, with the game outcome of
the game it came from as a noisy label (6.1). (c) Not proposed: distilling the rollout's own outcome, which would copy
the frozen-opponent bias that section 2a measures.

**Where it lives.** `src/ai/duel/WinProb.{h,cpp}` (featurizer, fixed-point evaluator, loader). The model file is
`data/duel/winprob.<date>.json` (NOT under `decks/`, whose every directory is a viewer deck entry). It is loaded only when
the lever is on: **presence never activates it** (the goldfish value leaf's trap: sidecar presence activated play). It
records its feature list, fit date, training sets (binary HEAD:src per set) and held-out metrics.

## 4. The ideas

### W1. Learned duel keep model (rank 1)

**Mechanism.** At the mulligan, P(win | kept hand, m, play/draw, opponent) from a keep-specific fit. Its features: the
deck's bucket fill, where its discard heuristic is bucket-shaped (EE today, the others as their duel buckets land), so
the discard heuristic and the keep share one value system as the USER asked; land and colour counts; role counts (the
providers' quota roles); interaction x opponent (`CardAnswerTerm`); cards in hand; play/draw; mulligan count; and the
goldfish keep table's own expected win turn for the hand where a table exists. That last feature carries 10^5 goldfish
games, so the duel fit only learns the correction: interaction against this opponent, speed against its clock.
Decision: keep iff P(keep) >= W[m+1], where W[m] = E over fresh 7s of max(P(best bottom of the 7 at m), W[m+1]). This is
the `bucketkeep::Decide` recursion with the model in place of the fill value (Monte Carlo over the deck, seeded, pure).
Bottoms stay the deck's discard-heuristic shed (USER: *"Determine what to bottom (this is probably easier, since the
discard heuristic itself usually encodes this)"*).

**Plug point.** `DuelBase<...>::KeepFloorState` (DecisionProvider.h:4397; EE overrides it at
EnchantedEveningDuel.cpp:2063). It returns ForceKeep / ForceMulligan only when |margin| > 2 SE of the model, else
Undecided (the current keep table / bucket keep decides). Flag `MTG_DUEL_WP_KEEP`, default OFF. The USER's "opponent
adjustment layer over a future general profile" (keep proposal section 9) is the same seam: the model's margin is the
margin that layer shifts.

**Stages.**
- K0, shadow (no play change). Fit on the logged keeps plus each new review set (about 240 side-games per set), with the
  target the round-3 position P(win) (2c: raw results are too noisy), and the goldfish table value and bucket fill as
  features (the engine writes both into a `[duel-keep]` line, keep proposal section 9). An offline script lists, per
  set, the hands where the model and the actual policy DISAGREE, with the margin, for the agent reviews. No game cost.
  Bar before K1: the shadow model must beat "matchup + cards kept + play" held out (today 0.762). The crude prototype
  does not (0.748).
- K1, paired counterfactuals on disagreement hands only (6.2): the same deal with the 7 force-kept, against the logged
  game as the control arm. Label = outcome difference on common deals.
- K2, adoption via `KeepFloorState`, on the USER's call.

**Expected effect.** Unknown until K1. What sets the size: 60-65% of MBurn / Cyclone / Merfolk games begin with a
mulligan, and the data show large win-rate drops per card lost (Cyclone 0.41 at 7 vs 0.09 at 6; confounded). If a third
of those mulligans are wrong duel keeps, the fix touches roughly 20% of those decks' games. This is a quality change
with ~0 CPU cost: at most a few thousand model evaluations per mulligan, microseconds each.

**Soundness class.** The keep policy is USER-owned. Default OFF, shadow first. It adds no hand-written rule: thresholds
come from W[m+1], and the features are the discard heuristic's own buckets plus data.

**Validation.** Offline: grouped-by-deal CV on kept hands. K1's paired deltas on disagreement hands (sign test, and a
per-deck net win% of at least 0). An adoption A/B on held-out deals per deck, whole games, paired by deal. Keep
differences happen before the first decision, so DPE's setup divergence does not apply: it is a plain paired duel A/B.
Repros: the set11 hands above (MBurn Blaze/PoP 7, Merfolk Lord 7, S11__Stompy__EE__01 to 4).

**Risks.** Selection bias: only kept hands have outcomes. This is mitigated by 6-card keeps (the same cards appear after
bottoming), by K1, and by the keep proposal's exploration rate (10% flips within the margin) in non-measured runs only.
Drift as play changes: refit per review set. A model fitted on bad play may learn "mulligan into Cyclone": engine-set
intercepts, recent sets only.

### W3. Plateau grade: P(win) as the value of a no-win world (rank 2)

**Mechanism.** When no world's search finds a win (the K fallback, `nck::SvPick` under `MTG_NCK_NOWIN_SURVIVAL`, and
`WpPick` under `MTG_DUEL_WINPROB`), each sample's no-win value is today a survival key: alive share, survival turn,
`kWpNoWinScale` = 0.05. W3 replaces it with P-hat(win) of the state the line's rollout reaches at its natural horizon
exit. It is published beside the survival key at TurnSolver.cpp ~129630 (the `WinProbOn` branch), and at the
opponent-death exit P-hat = 0. A cleared board, a removed combo piece or a stabilised life total then scores what it is
worth (USER: *"We should try to stabilize by clearing their board, removing their combo"*), instead of "alive at the cap"
treating all of them alike.

**Where.** `leafeval::Publish` gets a second channel `t_wp` (fixed-point P-hat). `nck::WpValue` and `SvAggregate` read
it under `MTG_DUEL_WP_PLATEAU` (default OFF). Keys order: samples won first (unchanged), then mean P-hat over no-win
samples, then the old survival keys as tie-breaks.

**Expected effect.** 365 plateau decisions in set11's ~3,000 half-turns (about one in eight); the K fallback changed sample 0's pick 41
times. CPU: one feature extraction per natural-exit leaf (microseconds, versus milliseconds per rollout).

**Soundness class.** A valuation on decisions where every line is currently a no-win tie. It removes nothing: every
candidate stays scored on every sample, the idle pass included. USER adopts after an A/B.

**Validation.** Digest identity with the flag off (unit test: `WpValue` unchanged; smoke). DPE paired A/B on the decks
whose plateau picks change (Cyclone vs Stompy/EE, EE vs Stompy, MBurn). Every game that goes slower or is lost must
recover at d8 b0 or under DPE. Repros: S10__Merfolk__EE__01 seq 62 (Presence + Grove over the 4/4 Opalescence blocker at
3 life), S10r__Stompy__EE__01 seq 110's lock state, and Cyclone__Stompy__00 round 3 (all candidates 0.0036 on all 8
samples: P-hat breaks the tie on board state rather than sample 0).

**Risks.** Leaf states are hypothetical (see 2 "missing"): validate the calibration on the 6.1 dump before adoption.

### W2. Calibrated leaf at the end of the modelled window (rank 3)

**Mechanism.** Define the WINDOW of a line as our search depth plus the opponent's modelled turns: its forecast
(`develop_turns`, 3 today; symmetric depth would make it our own depth). Inside the window nothing changes: a win found
there is a win (value 1, win turn as the tie-break). Past the window the opponent is frozen, which is where section 2a's
optimism comes from.
- **W2a (grade only).** The rollout runs as today. At the first own turn past the window, the rollout extracts the
  features once (P-hat of that state) and carries on. Per-sample value = 1 if the win lands inside the window, else
  P-hat(window-end state). A win past the window counts only P-hat (it was found against a frozen opponent), and a death
  past the window scores as today (0). The aggregate's "samples won" becomes "expected samples won": `nck::Aggregate`
  already takes per-sample weights, so `wins += w_k * v_k`.
- **W2b (cut).** The same value, but the rollout STOPS at the window end and returns P-hat. It removes every own playout
  turn past the window (up to turn 15).

**Why this is not "an evaluator in place of depth".** W2 does not touch the search depth or the forecast. It replaces
only the segment the USER called *"almost certainly an issue"*: the stretch where the opponent no longer develops. With
symmetric depth the window grows, and W2 moves out with it automatically.

**Plug points.** TurnSolver.cpp: the rollout's per-turn loop (the `SimulateEndAndStartNextTurn` block ~129595) gets the
window test (`duelhook::t_window_end_turn`, set by DuelChannel from the forecast length). It publishes
`leafeval::t_wp` and returns early under W2b. AIEngine.cpp NC-K (the vote loop ~8283, `Aggregate` / `Better` /
`BestCase`) reads fractional values under `MTG_DUEL_WP_LEAF`. The sound bound `CannotBeat` stays sound: its best case
for an unscored sample is still 1.0. Flags `MTG_DUEL_WP_LEAF` (W2a) and `MTG_DUEL_WP_LEAF_CUT` (W2b), both default OFF.
Scope: the side's own search only. Inside forecast games the forecast side keeps its own settings (no change to what a
forecast plays, per the 12-31 ruling).

**Expected effect.** Quality: the 2,129 "8/8" decisions won 62% of games. W2 separates candidates that all read 8/8
today by how well placed they are when the modelled window ends. FIX-QUEUE #2 (Stompy's pass vs land + creatures, both
8/8) is the clean repro. CPU (W2b): unmeasured. The own search is 60% of duel CPU (set9 ledger: stage 1 21% + stage 2
39%), and every rollout past round r + depth + 3 runs to turn 15. The first step is a counter,
`MTG_DUEL_WP_ROLLSTATS`: rollout turns past the window and their units, from one repro panel. That number decides
whether W2b is worth its risk.

**Soundness class.** Valuation (W2a) plus re-price (W2b's removed turns). It removes no candidate and no line: every root
option stays scored. It changes what a line is worth, so it is the USER's to adopt after DPE and large-budget checks.
The completeness invariant holds in the sense that matters (nothing unfindable), but W2b is NOT inert at unlimited
budget: the cut is structural. Say so to the USER rather than call it a budget re-price.

**Validation.** Identity with flags off. W2a first: a DPE A/B on Cyclone, EE and Merfolk. Every slower or lost game is
replayed at d8 b0 and must recover. The large-budget check runs the SAME W2 value, so it isolates budget effects.
Separately, compare W2a against the rollout at d8 b0 on the repros. W2b only after W2a, measured on units (not wall)
with `MTG_PGO=0` on both arms. Repros: FIX-QUEUE #2, #9 (S11__EE__Merfolk__01 seq 45 / 76), #11
(S10r__Merfolk__EE__00 seq 46), set9 MBurn-Stompy seq 36-39 (land-only vs the elf kill).

**Risks.** P-hat on hypothetical states (6.1 dump first). A miscalibrated model shifts choices systematically: isotonic
calibration, refit per set. Interaction with the plateau (W3 shares the channel: build W3 first, W2a on top).

### W4. Stage-2 world order (model-free first; rank 4)

Stage 2 scores each candidate on every world, and the sound bound drops a candidate once its best case cannot beat the
leader. Set11: 8,204 of 20,816 candidates dropped by the bound, and stage 2 is 39% of set9 CPU. Scoring first the
worlds where the candidate is most likely to lose makes `CannotBeat` trip after fewer searches. The order can come from
stage 1 (worlds whose own best line was weakest first) before any model exists, and later from P-hat. Pick is
order-independent: dropped candidates are strictly worse on (1) and (2), and ties fall to candidate order. So this is a
**lossless re-price**, default ON once a digest-identity test on the repro panel passes. Saving unknown: it needs a
cells-scored-before-drop counter. This is not really a win-probability idea; it is listed because the same prior serves
it.

### W5. Graded values for adaptive K (rank 5)

USER item 14: K = 8 floor, escalate to 12/16 only without a reliable consensus. With binary per-world values, "reliable"
is a test on 8 coin flips. With W2/W3's graded values, the top-two difference has a lower variance per world, so fewer
escalations are needed for the same confidence. It depends on W2/W3 and adds no code of its own beyond the test.

## 5. Which of the current decks benefit first

- **MBurn**: W1. It keeps 7 in 38% of games, and its goldfish table calls Searing Blaze / Price of Progress dead.
- **Cyclone**: W1 (35% keep-7, a third of games at 5 cards), W2/W3 (the most optimistic worlds: all-8 -> 56% won), and
  the largest CPU share (Cyclone-EE 28% of set9).
- **Merfolk**: W1 (40% keep-7, Spreading Seas scored as a blank); W2 (FIX-QUEUE #11).
- **EE**: W2/W3 (FIX-QUEUE #9; plateau picks at low life). W1 last: the bucket stopgap already keeps 69%, and its
  buckets become a W1 feature.
- **Stompy**: W2 (FIX-QUEUE #2), W1 (FIX-QUEUE #7).

## 6. Generation pipeline

No generation batch is needed for the first fit. Review sets and A/Bs produce the rows. What is needed:

### 6.1 The C++ row dump (engine logging, digest-identical)

`MTG_DUEL_WP_ROWS=1`: DuelRunner prints one `[wp-row] job= gi= round= side= f=<comma list>` line per half-turn start
and side, with the C++ featurizer. Under W2/W3 it also prints one `[wp-leaf]` per K-fallback decision: the features of
the window-end states of the played candidate's lines (hypothetical states) and their P-hat. Logging only: byte-identical
digests, unit-tested. It is turned ON in the next review set at no play cost, and joined with the `[duel]` result line by
job/gi. It removes train/serve skew (the model is fitted on exactly what the engine computes). A unit test pins the C++
featurizer to `duel_winprob_extract.py` on a fixture board.

### 6.2 Keep counterfactuals (W1 stage K1; the one CPU job)

**Code on this branch:** duel manifest fields `"a_force_mulligan"` / `"b_force_mulligan"` (`"<count>:<n1,n2,...>"`, the
goldfish `force_mulligan` spec and parser). The side keeps at exactly that count and bottoms exactly those cards. A
forced side's shared-mulligan key carries the spec, so it never shares a cached mulligan with an unforced job. Inert when
absent (every existing manifest). The generator copies each disagreement deal's job from the set manifest and adds
`"a_force_mulligan": "0:"` (keep the 7) for the side in question. The logged game is the control arm (same binary
required: replay the control too if the binary changed). Cost: one duel game per hand, ~2,100 CPU-s median at set11
cost (p90 15,000). 100 disagreement hands = ~60 CPU-h, about 3 h of the full box. It is ONE pooled `--batch` (never a
loop), holds BOX.lock, and runs alone (one big process at a time). Better after the speed work lands (target median
<= 900 CPU-s).

### 6.3 Frozen commit and serialisation

The model is a fit to a play digest, like the goldfish leaf, but it is cheap. Each refit records the training sets'
binaries, and the model file is versioned by date. A refit is seconds of Python, not a generation stage, so it
serialises with nothing. The K1 batch is a big process and follows the one-big-process rule. An A/B that measures a
W-lever freezes its model file in the manifest, so both arms and all games read one model.

## 7. Files and functions (implementation plan, in order)

1. `scripts/duel_winprob_extract.py`, `scripts/duel_winprob_vote_vs_model.py`, `scripts/duel_winprob_keepfit.py`: done
   (this branch). Next: the K0 shadow report on the round-3 target, and isotonic calibration output.
2. `src/runner/BatchRunner.cpp` (duel spec `a_/b_force_mulligan`, share-key suffix), `src/duel/DuelRunner.h`
   (`SideConfig::fm_count / fm_bottom`), `src/duel/DuelRunner.cpp` (`ComputeMulligan` and the side-thread mulligan call
   `SetForcedMulligan`): done (this branch), unit test `test/unit/test_duel_force_mulligan.cpp`.
3. `src/ai/duel/WinProb.{h,cpp}`: `duelwp::Features(const GameState&, int me, const DecisionProvider&)`, fixed-point
   `Model::Logit`, `Prob`, loader (`MTG_DUEL_WP_MODEL=<path>`). Unit tests: features on fixture boards; fixed-point
   determinism; sigmoid table monotone.
4. `src/duel/DuelRunner.cpp`: `[wp-row]` dump (`MTG_DUEL_WP_ROWS`), and the `[duel-keep]` line after each side's
   mulligan (every 7 seen, the bottoms, the goldfish keep table's value of each, the deck's bucket fill, play/draw,
   opponent). Both are logging only and digest-identical.
5. W3: `leafeval::t_wp` publish (TurnSolver.cpp ~129595 / ~129630), `nck::WpValue` / `SvAggregate` under
   `MTG_DUEL_WP_PLATEAU`.
6. W1: `duelwp::KeepDecide` (the W recursion over the model), `DuelBase::KeepFloorState` under `MTG_DUEL_WP_KEEP`.
7. W2a/W2b: the window test in the rollout loop, fractional `nck::Aggregate`, `MTG_DUEL_WP_LEAF(_CUT)`;
   `MTG_DUEL_WP_ROLLSTATS`.
8. W4: world order in AIEngine's stage 2, with a digest-identity test.

## 8. Open questions for the USER

1. **Keep model path (W1; keep policy is yours).** Proposed: K0 shadow reports on every review set (no play change),
   then K1, a ~60 CPU-h paired batch forcing the 7 on about 100 hands where the model and the current policy disagree,
   then an adoption A/B per deck. It would go MBurn, Cyclone, Merfolk, Stompy first (keep-7 rates 38/35/40/54%), with EE
   last. It returns ForceKeep / ForceMulligan only outside 2 SE of the model and leaves the current policy in charge
   otherwise. *Default taken: K0 is built and runs; K1 waits for a CPU slot after the speed work; nothing is adopted
   without you.*
2. **Leaf scope (W2/W3; valuations are yours).** W3 grades only the no-win plateau (365 decisions in set11's ~3,000 half-turns). W2a also values
   every world at the end of the modelled window (search depth + forecast turns), so a win found only against the
   frozen, non-developing opponent counts as P-hat rather than 1. W2b also stops our rollout there, which saves CPU, but
   the cut is structural (not inert at unlimited budget). Which of these do you want built and A/B'd, and is W2b
   acceptable in principle given that it shortens only our own playout past the modelled opponent, never a forecast?
   *Default taken: build W3 and W2a default OFF, A/B W3 first; W2b only after the rollout-stats counter sizes it and you
   agree.*
