# Duel speed: is there a place for a trained model in 1v1 play? (spd-model, 2027-01-02)

Speed fan-out agent `spd-model` (brief `logs/duel/ideas/SPEED-BRIEF.md`, rules of `IDEAS-BRIEF.md`). Branch
`wip/spd-model` off `wip/ctl-int13kf` (6fa7ac7463). Offline analysis of the recorded traces plus one log-only trace.
No build and no games were run.

USER (verbatim, 01-02): *"Another thing we may have to consider is whether there is any place for a trained model in 1v1
play to help reduce the thinking time. Previously I had difficulty getting AI to make a model for goldfishing, but maybe
there is more potential to do so even if not 100% perfect?"*

Constraints this works within (USER rulings, verbatim in SPEED-BRIEF / IDEAS-BRIEF): a model may ORDER or RESTRICT options
in a DecisionProvider, GATE the adaptive world count, decide WHEN a confounder-gated prune is safe, or value positions
BEYOND the horizon. It may not replace forecast games or shorten forecasts or counterfactuals (*"I would rather not cut the
counterfactuals in any significant manner"*; *"I don't think cutting the forecast games or turns is a particularly good
idea because it misses too much"*). Optimise win %. Any lossy use needs an A/B, a large-budget check and the USER's OK.

## 0. Summary

**Short answer: yes, but only as a modest lever. No trained model found here gets near the 20-40x cut the speed target
needs.** The cost a model is allowed to touch is small. Counterfactual forecast games are 53% of decision CPU, and main
forecasts another 10%. Those games are off-limits. The rest is the K world searches (15%) and the stage-2 vote (21%).

| rank | use | soundness class | measured offline (held out, 5 decks, 6,497 decisions, 624 CPU-h) | verdict |
|---|---|---|---|---|
| 1 | **(c) world-agreement predictor for the adaptive futures**: after m of the 8 worlds, predict whether their plan is the plan the full K = 8 vote would play | lossy (plays without worlds m..7); USER-proposed rule shape, adoption needs A/B + DPE + USER | the rule "the first 4 worlds agree" fires on 33% of decisions and matches the K = 8 pick exactly 93.1%, or on worlds won / non-land cards 98.1%. It would save about **13.6% of decision CPU**. A per-deck m (EE 4, Cyclone 4, Stompy 5, Merfolk 5, MBurn 6) saves **12.6% at 98.6%** on held-out deals. A logistic model (AUC 0.92) reaches **24.6% at 97.0%** or **10.8% at 97.7%**, and nothing useful at 99% | **the one use that works**, as a predictor handed to spd-adaptk (which owns the stop rule) |
| 2 | (e) value at the horizon leaf (winprob's W2b: cut our own rollout where the opponent stops being modelled) | valuation + structural cut; USER | not measurable from current logs (no rollout-turn counter); own search = 36% of decision CPU is the ceiling | design owned by the winprob idea; the trace it needs is specified there |
| 3 | (a)/(f) stage-2 ORDER: a learned bound leader / per-candidate world order | lossless re-price | oracle leader saves 0.9% of first-pass cells and an oracle world order 9.1%, i.e. about 0.2% / 1.9% of decision CPU. The learned leader was WORSE than "most proposed" (1.028x cells) | **not worth building** |
| 4 | (b) "obvious decision" classifier before any world is searched (to gate provider prunes or start at K = 4) | gate for lossy prunes | AUC 0.82 (set 11), but no threshold reaches 98% precision; at 95% it marks 3% of decisions, all with a one-option menu | **does not work** with public-state features |
| 5 | (d) learned opponent policy in place of the forecast opponent's own search | **a forecast change: needs a USER ruling** | not attempted (section 4.5) | not recommended now |

**Code on this branch:**
- The offline pipeline (`scripts/duel_model_*.py`). It is pure Python: there is no numpy or sklearn on the box, so it
  includes its own logistic regression.
- A log-only trace, `MTG_DUEL_MODEL_TRACE`, that prints each world's exact cost and proposal hash (section 5), with a
  unit test. The pipeline's CPU-saving numbers are estimates because per-world cost is not logged today; set 12 with this
  trace makes them exact.

**No model plumbing is written.** The one use that works is a stop rule for adaptive K, and spd-adaptk owns that rule. The
model adds little over the plain unanimity rule at the safety level that matters (section 3.1). Writing a model loader
into the provider before the USER picks the safety criterion (Q1) would be premature.

## 1. History: why the goldfish models struggled, and what carries over

Sources: `.claude/skills/value-leaf.md`, `value-leaf-quality-floor.md`, `value-leaf-ab-never-measures-the-benefit.md`,
`value-leaf-matrix-has-no-signal-when-the-deck-proves.md`, `value-leaf-cost-erosion-2026-10-17.md`,
`lfe-valueleaf-costs-more.md`, `niv-rollout-ladder-vs-leafless-shapes.md`, `keep-argmin-winners-curse.md`; duel:
`duel-winprob.md`, `duel-idea-winprob.md`, `duel-horizon-and-win-probability.md`.

1. **The goldfish value leaf REPLACED search work, so every weakness became a quality or config problem.** The leaf
   proposes a line cheaply and the heuristic verifies it. The benefit was real (Mirrorwing 41% faster at equal quality;
   Creature Giving 30% faster). But:
   - The A/B never ran a bare arm, so a cost lever was judged on quality and rejected.
   - The depth matrix had zero signal on decks that prove wins inside the horizon: 1,600/1,600 identical games, and the
     trust fit then read "always trust".
   - The trust and fallback knobs invert easily, so a bad configuration cost quality rather than time.
2. **The models went stale against a moving engine.** The 10-15 strict child cut made no-leaf play 2-3.5x cheaper and
   0.11 turns better. Leaves fitted to older play fell behind (Knights' leaf went from 0.07x to 0.30x of no-leaf cost;
   Hinata2 from -0.048 to +0.041 turns). Each regeneration is days of compute on a frozen commit.
3. **Measure at equal cost.** Landfall's and Niv's leaves looked 1.3-2x dearer only because they spent the budget. On
   budget curves the model dominated.
4. **Winner's curse and label noise.** Keep tables chose the argmin over noisy per-hand estimates. In duel, one binary
   game result per kept hand is too noisy: hand content added nothing held out (keep AUC 0.762 -> 0.748).
5. **Duel positions are learnable, but the labels learn today's engine.** The 22-feature logistic reaches AUC 0.80 on
   game outcome. Defects in the program's own play are in the labels. Train/serve skew appears unless the C++ featurizer
   is the one that produced the rows.

**What carries over to thinking time.** A model that REPLACES search inherits every one of those problems. A model that
GATES search (how many worlds, which prunes) has a much easier learning problem. Its label is the search's own answer,
which every logged decision already carries for free. That label is low-noise and needs no game outcome. That is why the
agreement predictor (3.1) trains well (AUC 0.92 with 6,500 rows) while the keep model did not. Its safety can also be
audited decision by decision against the full search, which the value leaf never could be.

## 2. Data and method

- **Extractor** `scripts/duel_model_extract.py`: one row per NC-K root decision from the replay traces (`*_duel.json`,
  `why` lines). A row holds, per world, the own-search proposal, its win turn and the pass/depth record. It also holds the
  vote table (every candidate's per-world win turn, bound/absent flags, the played index), the stage-2 restricted searches
  actually run ("NC-K score:" lines), the public board plus own-hand features at the step, and the game result.
  - Sets: set9 (100 games), abd1 (100), set10 (111), set11 (345 incl. the AB arms), bigq/winprob_int12 (234).
  - Extracts: `build/scratch/spd-model/dec_<set>.jsonl`; 11,166 decisions, of which 6,497 are K = 8 decisions among the 5
    decks after dedup.
  - The dedup drops 54-63x repeats of one vote in one step: the MBurn main-2 re-entry loop, timectl's I2 defect.
- **World -> candidate mapping:**
  - A world's own proposal is the candidate whose cell on that world is known without a restricted search, and equals
    the world's own win turn.
  - Mapping failures: 0.
  - The vote table prints unscored cells past a bound cut as `nw`/`-`. `duel_model_lib.mask_unscored` keeps only cells
    that were scored or own.
  - Check: the played candidate is fully known on all 8 worlds in 100% of votes.
- **Cost join** (`scripts/duel_move_cost.py --csv`, timectl's script): the half-turn's CPU split into worlds / stage 2 /
  main forecasts / counterfactuals, attributed to its decisions.
  - Worlds and forecasts are split equally across the half-turn's decisions; stage 2 by restricted searches.
  - Decision CPU of the pool: worlds 15%, stage 2 21%, main forecasts 10%, **counterfactual games 53%**. Set 11 alone: 12
    / 18 / 9 / 61.
- **Models:** pure-Python ridge logistic (`duel_model_lib.fit_logit`, IRLS), 5-fold CV grouped by deal (AB arms of one
  deal share a group), AUC, Brier and a calibration table.
- **Saving estimate for an early stop at m worlds:** (8 - m)/8 of the decision's world searches, main forecasts and
  counterfactual games, plus its whole stage 2.
  - It assumes forecasts and counterfactual games are per world. They are: one forecast per determinisation, and the
    counterfactual cache is keyed on that forecast (`duel-idea-worlds.md` section 1).
  - Section 5's trace replaces the estimate with exact per-world cost.

## 3. Offline experiments

### 3.1 World-agreement predictor (use c): the one that works

`scripts/duel_model_agree.py`, `scripts/duel_model_deckgate.py`. Output: `build/scratch/spd-model/agree_all.txt`,
`agree_set11.txt`, `deckgate_all.txt`.

**Reference.** Everything is graded against the K = 8 vote's played candidate, under three readings of "agree":
- exact: the same candidate;
- material: the same non-land cards (a land or fetch-target variant of the same play);
- win-equal: no fewer worlds won in the K = 8 table, i.e. the same value on the win% key (USER 12-26). These differ from
  the pick only on the summed turn or a later tie-break.

**Rule U(m): worlds 0..m-1 all found a win with the same plan.** This is the USER's own "if they generally agree maybe we
don't need to do more futures".

| m | fires on | exact | material or win-equal | est. CPU saved (of all decision CPU) |
|---|---|---|---|---|
| 4 | 33.0% | 93.09% | 98.09% | 13.6% |
| 5 | 30.1% | 95.71% | 98.72% | 8.9% |
| 6 | 28.0% | 98.07% | 99.39% | 5.1% |

Of the 6,497 decisions, 877 have no world with a win. These are the K fallback or plateau, where an early stop does not
apply.

Per deck, U(4): fires / exact / material-or-win-equal / CPU saved:

| deck | fires | exact | mat or win-eq | CPU saved |
|---|---|---|---|---|
| EE | 36% | 97.8% | 99.4% | 6.3% |
| Stompy | 45% | 94.6% | 99.4% | 1.9% |
| Merfolk | 55% | 91.7% | 97.6% | 3.1% |
| Cyclone | 11% | 91.8% | 100% | 1.4% |
| MBurn | 26% | 84.6% | 91.9% | 1.0% |

MBurn is the unsafe deck: a later world often surfaces a different burn plan that wins more worlds. EE holds most of the
saving because its decisions are the expensive ones.

**Why the disagreements happen (inspected, set9 + set11).** Almost always a world past m proposes a NEW candidate. Scored
on every world, that candidate wins the same worlds with a lower turn sum, or one more world. Examples:
- R13__Merfolk__EE__00 seq 83: Aether Vial loses to the kicked Tide Shaper that world 5 found.
- R13__MBurn__EE__02 seq 42: Price of Progress + Chain Lightning is the 4-world majority, but world 4 shows it losing, and
  the land-only line wins all 8.
- R13__EE__Stompy__01 seq 28: O-Ring vs Parallax Wave, found by world 6.

The first m worlds cannot see such a candidate, so no feature of them predicts it well. This caps any model.

**Per-deck gate (the simplest model: one m per deck).** The m is fitted on half the deals at a 99% material-or-win-equal
target and reported on the other half: EE 4, Stompy 5, Merfolk 5, Cyclone 4, MBurn 6. **Held out: fires on 1,046
decisions, exact 94.6%, material or win-equal 98.6%, 12.6% of decision CPU saved.** At a 99.5% target the gate differs only
on Stompy (m = 6) and saves 12.0%.

**Logistic model M(m).**
- Target: P(the first-m majority plan is the K = 8 pick).
- Features (30): the first m worlds' agreement share, no-win share, distinct plans, win-turn spread and mean, round,
  phase, life and hand sizes, castables, creatures and power both sides, and matchup one-hots.
- Held out:

| m | target | AUC | at 97% precision | at 98% | at 99% |
|---|---|---|---|---|---|
| 4 | material or win-equal | 0.918 | fires 46.3%, saves 24.6% | fires 25.6%, saves 10.8% | 0.5% / 0.1% |
| 5 | material or win-equal | 0.917 | 44.2% / 17.0% | 23.6% / 7.3% | 18.7% / 5.3% |
| 6 | material or win-equal | 0.920 | 48.8% / 14.9% | 36.3% / 8.1% | 29.7% / 5.6% |
| 4 | exact | 0.901 | 14.0% / 6.7% | 7.8% / 3.1% | 7.4% / 3.0% |

Calibration is good up to about 0.96. Above that the model cannot separate safe from unsafe: the missing new candidate
again.

**Reading.**
- At ~97% win-equal agreement, the model doubles the rule's saving (24.6% vs 13.6%): it also stops on confident 3-of-4
  agreements.
- At >= 99% nothing beats a per-deck unanimity gate (~12%) or U(6) (5%).
- **For the USER's "4-6 futures, stop if they agree", the data says:**
  - unanimity at 4 is enough for EE and Cyclone;
  - 5 for Stompy and Merfolk;
  - MBurn needs 6 or more;
  - the ceiling of this lever is about **12-25% of decision CPU**, depending on the safety level chosen (Q1).
- It is not the 20-40x the speed target needs: the counterfactual games dominate.

**How it would plug in (for spd-adaptk, not built here):**
- The NC-K stage-1 loop already runs worlds in order (AIEngine.cpp, the sequential `for (int k = 1; k < K && !pw; ++k)`
  loop; world 0 runs before it).
- A stop check after world m-1 would call a pure `nck::EarlyStopOk(keys[0..m-1], wins[0..m-1], deck, features)`.
  Today's shortcut (no vote when every world agrees) then plays the agreed line.
- The gate is data: a per-deck m table (no model file needed), or the logistic's 31 weights in fixed point.
- Under parallel lanes (the viewer), the check runs on the first m completed worlds in index order, so the outcome stays
  deterministic.
- Soundness class: **lossy** (worlds m..7 unplayed), USER-proposed. It needs a held-out A/B on the 5 decks, a DPE or
  d8 b0 recovery check on every worse game, and the USER's agreement. "Do nothing more" is untouched: the idle pass is in
  every world's own root menu.

**Validation plan.**
1. Set 12 with `MTG_DUEL_MODEL_TRACE=1` (section 5) gives exact per-world cost; re-run `duel_model_agree.py` on it.
2. Replay the disagreement repros listed above at K = 8 vs gated, and check the game result.
3. Run a paired duel A/B of the per-deck gate against control on held-out deals (~24 per pairing, as the vADK arm did);
   measure win% per deck and CPU.
4. Every lost game recovers under DPE / d8 b0, or is shown clairvoyant.

**Risks.**
- The reference is itself noisy: the K = 8 pick flips when one world is removed (`duel-kcensus.md`). An early stop
  measured against K = 8 inherits that noise in both directions.
- Stale fit: refit per review set (seconds); the per-deck table moves slowly.
- Interaction with adaptive escalation: stopping early and escalating on disagreement must share one consensus test
  (spd-adaptk).

### 3.2 Stage-2 order (uses a / f): not worth building

`scripts/duel_model_lead.py` replays the sound bound (`nck::CannotBeat`, leader first, then world-major) on every recorded
vote table (pooled output `build/scratch/spd-model/lead_all.txt`; set 11 `lead_set11.txt`). The pick is unchanged by
construction: the played candidate was never dropped in any replayed arm. On the faithful subset (1,600 of 1,861 set 11
votes, where today's rule replays with no missing cell):

| leader / world order | first-pass cells vs today |
|---|---|
| today: most-proposed leader, table order | 1.000 |
| learned leader (per-candidate logistic, AUC 0.877; picks the played candidate 48.4% vs 46.8%) | 1.028 (worse) |
| oracle leader (the played candidate) | 0.991 |
| model-free "worst stage-1 world first" | 1.021 |
| oracle leader + oracle per-candidate world order | 0.909 |

Set9 replays the same way: oracle leader 0.988, oracle order 0.895.

The bound already trips on what it can. The leader choice barely matters because the played plan and the most-proposed
plan usually tie or nearly tie on worlds won. Even a perfect world order saves 9% of first-pass cells, about **2% of
decision CPU**. A model only reaches part of that. Drop it. (The winprob idea's W4, "model-free world order", measures
no better here: 1.021x.)

### 3.3 "Obvious decision" classifier (use b): does not work

`scripts/duel_model_obvious.py`:
- Target: all 8 worlds proposed the same plan (no vote).
- Features: only what a provider can read at the decision point (public board, own hand, round, phase, matchup, root menu
  size).
- Results:
  - Set 11: AUC 0.824, Brier 0.167 (constant 0.244); per deck 0.74-0.82.
  - No threshold reaches 98% precision. At 95%, it marks 3.2% of decisions, all with a one-option menu.
  - Set9 is weaker: AUC 0.73.
- Even one-option-menu decisions are unanimous only 66-78% of the time: the plan is the whole turn, and its later casts
  differ by world.

So "this decision is obvious" is not visible from the state. It shows up only after searching some worlds, which is
exactly use (c). **A provider prune must therefore be gated by explicit confounder rules (spd-prunefw/cyc/aggro), not by
a learned obviousness score.**

### 3.4 Use (e), value beyond the horizon: not separable in these logs

The winprob idea's W2b (stop our own rollout at the end of the modelled window and return P-hat) is the only model use
that removes search work the rulings allow. The forecast stays whole, only our playout past it is cut. The logs do not
count rollout turns past the window. The ceiling is our own search (worlds + stage 2 = 36% of decision CPU); the share
spent past the window is unknown. It also changes values (USER adoption), and the winprob agent owns it, with
`MTG_DUEL_WP_ROLLSTATS` as its first counter. Nothing is added here.

### 3.5 Use (d), a learned forecast opponent: not attempted

A cheap learned policy for the opponent inside forecast and counterfactual games would attack the 63% that is forecasts.
But it **changes what the forecasts play**, so it is a forecast change and **needs a USER ruling** (Q2). Reasons not to
propose it now:
1. The biggest known forecast defect is BIAS: the forecast under-plays the hidden hand (`duel-idea-worlds.md` 2.1:
   S11__Merfolk__Stompy__01 seq 39, 0 of 8 worlds show the lethal). A policy fitted to the engine's own opponent play
   would copy that bias.
2. The only labels are the engine's own forecast choices.
3. An error in a forecast moves every line that reads it, unlike a gate, which can be audited decision by decision.

## 4. Ranking by thinking time saved for the current 5 decks

1. (c) agreement predictor / per-deck unanimity gate: 12-25% of decision CPU (EE carries about half of it). Hand the
   numbers to spd-adaptk.
2. (e) horizon value cut: unknown, at most part of 36%. Owned by winprob W2b.
3. (a)/(f) stage-2 order: about 2% ceiling. Drop.
4. (b) obviousness gate: does not reach safety. Drop.
5. (d) learned forecast opponent: large in principle, but a forecast change. Not now (Q2).

**The response windows are not in these numbers.** 26% of response half-turns exceed 60 s; each leaf is a `FovForecast`
game. A per-window version of (c) fits there too: the window's 8 determinisations agree or not. Its data needs the
window's per-leaf option choice, which `[duel-resp]` prints only as totals. Extending section 5's trace to windows is the
next step if (c) is adopted.

## 5. Code: the model-data trace (log only, default off)

**`MTG_DUEL_MODEL_TRACE=1`** (`src/duel/DuelModelTrace.h`; hooks in `src/ai/AIEngine.cpp`). For each real NC-K root
decision of a duel side it prints:

```
[mdl-w]   job= T= pre= k= units= cpu_ms= fc_ms= fc_g= fc_u= win= depth= key=<16 hex>    one per world's own search
[mdl-dec] job= T= pre= K= voted= played=<16 hex> cells= s2_units= s2_cpu_ms= s2_fc_ms= s2_fc_g=
```

- World 0's cost runs from the decision's start to the vote's entry (a local snapshot `mdl_dec0`, taken in `TakeTurn`
  beside `_dcost`; a local so that a nested TakeTurn on the same thread cannot move it).
- Worlds 1..K-1 are measured around their own search in the sequential stage-1 loop. The parallel lanes print -1 because
  their scratch threads are not traced.
- `key` is the FNV-1a 64 hash of the world's `nck::RootKey` ("<none>" = no win) and `played` is the played plan's hash,
  so agreement joins without parsing replay prose.
- The stage-2 span is measured from the end of stage 1 to the pick.
- It reads the same per-thread accumulators as `[duel-dcost]` (`duelcost::t_acc`, `gamework::Used`,
  `duelcost::ThreadCpuUs`). Nothing reads them back, so play is byte-identical with the flag on or off.
- Unit test: `test/unit/test_duel_model_trace.cpp` (FNV reference vector, snapshot delta, both line shapes, accumulator
  sum).

**What it buys:**
- exact savings for every early-stop rule (per-world cost instead of the equal split);
- world-level features for (c) that the replay prose only approximates: the per-world depth reached and the
  counterfactual games each world triggered;
- a cheap machine-readable agreement label in every future set, so the gate can be refitted per set in seconds.

**Turn it on in set 12** together with `MTG_DUEL_DCOST=1` (timectl I1).

**Syntax check:** one lane job was queued at the end (`build/scratch/spd-model/syntax.out`, marker `syntax.DONE`) for
`src/ai/AIEngine.cpp` and the new test. See the final report for whether it ran.

## 6. Files

- `scripts/duel_model_extract.py`: trace -> decision rows.
- `scripts/duel_model_lib.py`: loader, world mapping, unscored-cell mask, material key, pure-Python logistic, grouped CV,
  AUC, calibration.
- `scripts/duel_model_agree.py` (3.1), `scripts/duel_model_deckgate.py` (3.1 per-deck gate), `scripts/duel_model_lead.py`
  (3.2), `scripts/duel_model_obvious.py` (3.3).
- `src/duel/DuelModelTrace.h`, `src/ai/AIEngine.cpp` (trace hooks, log only), `test/unit/test_duel_model_trace.cpp`,
  `CMakeLists.txt` (test registered).
- Data and outputs: `build/scratch/spd-model/` (volume): `dec_*.jsonl`, `cost_*.csv`, `agree_all.txt`,
  `deckgate_all.txt`, `lead_*.txt`, `obvious_*.txt`.

Reproduce (each under a minute except the pooled agree run, which goes through the lane):

```
python3 scripts/duel_model_extract.py build/scratch/spd-model/dec_set11.jsonl set11=build/scratch/duel/set11/trace --cards build/scratch/duel/set11/cards.json
python3 scripts/duel_move_cost.py build/scratch/duel/set11 --csv build/scratch/spd-model/cost_set11.csv
python3 scripts/duel_model_agree.py build/scratch/spd-model build/scratch/spd-model/dec_set11.jsonl
```

## 7. Questions for the USER

**Q1. What safety level should an early stop of the futures meet, and against which reference?** Your scaling-futures
rule ("test 4-6 futures, stop if they agree") measures here as follows:
- Stopping when the first 4 of 8 worlds agree: fires on 33% of decisions and saves about 13.6% of decision CPU.
- It plays exactly the K = 8 pick 93.1% of the time.
- 98.1% of the time it plays a plan with the same worlds won or the same non-land cards. The other ~2% are cases where a
  later world found a new, better plan.
- A per-deck gate (4 worlds for EE and Cyclone, 5 for Stompy and Merfolk, 6 for Midrange Burn) keeps 98.6% at 12.6%
  saved on held-out deals.
- A trained model can double the saving (~25%), but only at ~97%. At 99% nothing does better than the per-deck gate.

I recommend judging a stop by "same value on the win% key as the full vote" (the objective you set) rather than "the
identical plan", with a 98.5-99% held-out bar and the per-deck gate as the first candidate. The A/B and recovery checks
would then decide it. spd-adaptk owns the rule itself; this only asks which bar to use. Default until you answer: the
per-deck gate at the 99% win-equal bar, default OFF, measured only.

**Q2. Should a learned opponent policy inside the forecasts ever be explored?** It is the only model use that touches the
63% of decision CPU spent in forecast and counterfactual games. It changes what the forecasts play, which your rulings
reserve to you. I recommend no for now: it would learn the forecast's known under-playing of the hidden hand, and its
errors cannot be audited decision by decision. Default: not explored.
