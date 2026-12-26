# Duel objective and horizon: score lines by win probability, see far enough ahead (2026-12-22)

USER rulings (verbatim) are in `duel-open-questions-2026-12-22.md`, "Answered", Q3. Short form: in 1v1 a line's value
is its win %, a mix of thwarting the opponent's plan and developing our own; if the search cannot see that going low on
life is dangerous, it is not looking far enough ahead, and a heuristic term only mitigates that.

## 0. USER direction: two prongs (2026-12-22, verbatim)

*"So it seems to me like we need to take a two-pronged approach. 1. Have deep enough search to find most ideal lines.
Prune useless lines using heuristics to make this efficient enough. 2. Where the line is very far ahead use helpful leaf
evaluations and heuristics to mitigate any quality problems. 1 is still our main tool, but sometimes (when games run very
long and complicated) we don't have a choice but to rely on 2."*

What it means for this work:
* **Prong 1 is primary: depth.** The duel search (our horizon AND the opponent's modelled turns) should reach far enough
  to find most ideal lines, including the opponent's later burn, attacks and development. It is made affordable by
  heuristic prunes of USELESS lines (sound folds default ON; lossy prunes are the USER's to adopt). USER, verbatim:
  *"Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling."* So a prune may
  remove lines outright (not only re-order them as a wave/price) once data shows it safe and the USER agrees (CLAUDE.md,
  completeness rule). The horizon-miss census (section 3) sizes this: how deep is deep enough per
  matchup, and which useless lines cost the most (the H-list in `duel-small-set-stages.md` is the first prune set).
* **Prong 2 is the fallback: the leaf.** Where a line runs past what the search can reach (long, complicated games),
  a win-probability leaf (two-sided playout or learned value, section 2) plus mitigating heuristics (the life-danger
  term, `duel-colour-need-life-danger.md` section 4) price what is beyond the horizon.
* **Prong 2 includes learned evaluators (USER, 2026-12-22, verbatim):** *"But certainly we may still want to try a
  value-leaf or maybe even some kind of smarter learned evaluator to handle depths beyond what we can handle
  reasonably."* So a duel value leaf (two-sided, per matchup or per opponent) and a smarter learned evaluator stay on
  the plan for what lies beyond a reasonable depth; the census's first logistic probe (AUC 0.75 overall, weak in rounds
  1-4) is the starting point, not the verdict.
  And, same message thread, verbatim: *"(but I agree that we still need more depth than what we are using currently)"*
  -> more depth than today's (EE d5, Merfolk d5, Stompy d6, Cyclone d6, Midrange Burn d5; 3-turn opponent forecasts)
  is agreed; the horizon re-run census sizes how much per matchup.
  And, verbatim: *"These evaluators will not be accurate enough to make up for a serious lack of depth."* -> a learned
  evaluator is never offered as a substitute for depth; depth comes first, evaluators only cover what lies beyond it.
* **Forecast length is the gap, not our own depth (USER, 2026-12-22, verbatim):** *"5-6 turns ahead for ourselves is
  pretty reasonable, but forecasting the opponent 3 turns is almost certainly an issue."* And, verbatim: *"5-6 turns
  everywhere might be good enough along with a good evaluator at the leaves."*
  -> The first target is **symmetric depth**: the opponent's modelled turns (`develop_turns`, today 3) should cover the
  same 5-6 turns as our own search (d5/d6), so turns 4-6 of our lookahead stop facing an opponent that only attacks with
  its current board (no new creatures, no burn, no development). Beyond that, a good leaf evaluator. Depth 8 (the D8
  arm) becomes a check of whether more own depth adds anything once the forecast matches, not the lead option.
  Measured needs: a forecast-length arm at the SHIPPED depth and budget (`develop_turns` = own depth), its CPU cost
  (opponents already spend 78-98% of their CPU forecasting), and the known forecast gaps that length alone does not fix
  (the opponent's instants on our own turn are never forecast; the forecast under-stated burn in 144/444 decisions).
* The recommendation must therefore say, per matchup: the depth (and opponent-model depth) needed, the prunes that make
  it affordable and their cost, and only then which leaf covers the rest.

## 0b. USER restatement (2026-12-26, verbatim) -- after the set6 full-game agent review

*"Yes, what we are optimizing for here is not the same as goldfishing. We should be optimizing for win% not win turn."*

Context: the ten set6 reviews (`logs/duel/set6-review/*.md`) found the same root in most losses: per-sample scoring by
win turn inside the horizon, a flat "no win" plateau broken by spells-cast / board value, and an opponent forecast that
under-states its development (Cyclone forecast 1-5 damage/turn from Stompy vs 7-34 actual, even with Craterhoof and
Ghalta publicly known in Stompy's hand). This makes option 4 (section 2) the objective, not a candidate: a line's value
is its estimated win probability; win turn is at most a tie-break. It applies to the duel keep policy too (the goldfish
keep tables optimise win turn and score interaction such as Toxic Deluge / Remand as blanks); the keep policy stays a
USER decision, now to be proposed on a win% basis.

## 1. What the duel search does today (duel-int, 2026-12-22)

* **Per sample, a line scores its win turn** inside the horizon (no win = max_turns + 1). The NC-K aggregate over K = 8
  hidden-info samples orders candidates by samples won, then mean win turn, then sample 0's order (`duel-nc.md`, "The
  aggregate"). A line that neither wins nor dies inside the horizon is a plain no-win: 20 life and 3 life score the same.
* **The opponent in our lookahead is a FORECAST, not a player** (`DuelChannel.cpp` `LookaheadOpponentCombat`): a few
  of its turns are played once beforehand by a copy of its engine (EE example: 3 turns at depth 5 / 20 ms), with
  counterfactual alternatives when our line removes one of its starting permanents. Each notional opponent turn applies
  that forecast's burn and attacks; beyond the forecast only its board attacks. It does not react to our line beyond
  the counterfactual switch, and cards it would draw after the forecast are invisible.
* **Beyond our horizon the leaf is the horizon ROLLOUT** (corrected 2026-12-22 by the horizon census): no small-set
  deck uses a value sidecar in duels (EE has none; the other four run `leaf: "none"`), and the rollout faces the
  opponent's board attacking each turn. Depths: EE d5, Merfolk d5, Stompy d6, Cyclone d6, Midrange Burn d5. Each side
  builds 8 forecasts (K samples) of 3 opponent turns per own turn, at the opponent's 20 ms model budget.

So the danger of low life is visible only when the forecast's own burn or attacks kill us within the horizon.

## 2. Root-fix options (to be measured, not yet chosen)

1. **Win-probability leaf by two-sided playouts.** At the horizon, play the game OUT to the end with both sides on
   cheap policies (each side's permitted beyond-horizon playout policy, through the duel channel), several times per
   sample; the leaf is the fraction won. This sees low life, late burn and the opponent's development, at a large CPU
   cost per leaf. The no-greedy rule allows a playout policy beyond the horizon only.
2. **Learned duel value function** (per matchup or per opponent): win % from features of both sides (life, boards,
   hands, library composition, mana, clock), trained on duel games (the census and every A/B produce them). O(1) at the
   leaf. The life-danger curve (`duel-colour-need-life-danger.md` section 3) is its one-feature special case.
3. **Deeper / reactive opponent model**: a longer forecast, or forecasts re-made per candidate class (aggressive vs
   defensive line), so the opponent's later burn and attacks are inside the horizon.
4. **Objective change on its own**: per-sample value = estimated win probability (from 1 or 2) instead of win turn;
   the aggregate becomes the mean win probability over samples, with win turn only as a tie-break.

These combine: 4 is the objective, 1/2 provide the number, 3 extends what is searched exactly.

## 3. First step: measure the horizon gap before choosing

* **Horizon-miss census** (no engine change): over the existing duel games (census, A/Bs, the cast-order and WP-A
  pairs), for every loss find the decision where it became lost (DPE's divergence machinery, or a d8 b0 replay that
  finds a surviving line), and ask whether the cause was visible inside the searching side's horizon and forecast.
  Classify: (a) inside horizon, search chose badly; (b) beyond our horizon; (c) beyond the forecast (opponent
  development or burn we never modelled); (d) hidden info / sampling. Per matchup.
* **Cost probe for option 1**: CPU of a two-sided playout leaf at the shipped depth/budget, and how many playouts the
  win-probability estimate needs.
* **Data probe for option 2**: how many duel positions with outcomes we already have, and a first fit (logistic) of
  win % against simple features, validated on held-out games.

Then a recommendation to the USER with numbers; any change to the objective is a play change measured with DPE.
