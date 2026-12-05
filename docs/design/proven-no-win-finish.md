# Proven no-win: finish the game (2026-10-02)

Status: **unlimited budgets DONE.** Budgeted: the site audit below was done on 2026-12-04 for the
horizon-clipped bottom-trial twin (`MTG_BOTTOM_TRIAL_REFUTE`, default OFF, USER decision); the budgeted
finish in the REAL game is still not built.

## Rule (USER)

> "There is no need to re-search once we have finished evaluating the whole set of turns our model
> considers ... At that point we are done and can finish." -- "it needs to be fully finished
> searching, not have some lines pruned."

When a real-play full-line decision (`AIEngine::TakeTurn` -> `FullSearchLineHybrid`) is a complete
search through `max_turns` and finds no win, the game cannot be won within the model's horizon.
`GameState::proven_no_win` is set; the rest of that turn plays the empty plan (no FALLBACK
lookahead), and `GameEngine::PlayOutFrom` ends the game as a no-win after the turn. A win that
happens anyway is still counted (the win check runs first) -- and would be a search/executor
divergence worth root-causing.

Companion changes (every budget): the hybrid never escalates an exhaustive commit (above), and
`FullSearchLine` clamps its ladder at `max_turns - turn + 1` on every budget. A
deeper rung re-walks the identical tree under different cache keys (`BuildSimKey` folds the raw
remaining depth); the label path (`EnumerateEarliestWins`) always clamped, play did not.

## What counts as "fully finished" today

All of:
* the decision budget is **unlimited**;
* NOT gated on `TurnSolver::TruncEvents()` or the order-free memo end (USER 2026-10-03: "No win found
  by search in d8 b0 means we should be done ... We should not search again"). At an unlimited budget
  the only remaining events are the search's own design prunes (condemnation, group-wave drops) -- the
  same search whose wins are committed and played, so its no-win is equally final. The first version
  gated on them and left Snow d8 b0 games in a depth-8 nested FALLBACK lookahead for hours;
* `turn + searched_depth - 1 >= max_turns` (the rung that deep never reaches a leaf, so no rollout or
  value estimate enters the proof);
* (no beam can be involved: the escalation beam lives only in `FullSearchLineHybrid`'s escalation,
  and an EXHAUSTIVE commit -- `turn + committed - 1 >= max_turns` -- now counts as verified and never
  escalates, on every budget: the escalation re-searched the same tree with a leaf it cannot reach);
* no external chooser (human / claude-play sessions play on).

## Budgeted refutation: the site audit (2026-12-04)

> **2026-12-05: the counter is GONE.** `MTG_BOTTOM_TRIAL_REFUTE` and `budgetbind::t_silent` were deleted per the USER
> (the lever only cheapened pre-keep-table bottom trials). The site audit below is kept: it is still the list of the
> quiet budget-dependent drops any future budgeted no-win refutation must account for. Still OWED to the USER: silent
> cut 3 -- the go-off seeds run only UNBUDGETED (`seed_scope`), a NO UNBUDGETED-ONLY item with no stated structural
> reason.

The list this section used to hold (twin reuse, tranche bound, m2-fix skip, greedy walk) was stale: twin reuse
books `g_fs_trunc_events`, the tranche bound books `budgetbind::t_binds` (TurnSolver.cpp ~62202), and the m2-fix
skip and greedy walk stop through `Exhausted()`/`Overrun()`, which book a bind. The audit re-read EVERY
budget-dependent read reachable from a budgeted decision's line search (`Remaining()`, `Used()`, `Limit()`,
`EffectiveLimit()`, `Unlimited()`/`budget == nullptr` branches, `ExhaustedQuiet`/`OverrunQuiet`, `BudgetSpentQuiet`,
`decisionwork::PricedExceeded*`/`Exceeded`, `budget_ms`-scaled choices) in `TurnSolver.cpp` (~380 sites),
`DecisionProviders.cpp`, `SpellEffects.h`, `AIEngine.cpp`, `EngineFlags.h`, `HeuristicArm.h`. The question per
read: can it drop a candidate / frame / continuation / leaf, or substitute a cut answer, WITHOUT `line.truncated`,
`TurnSolver::TruncEvents()` or `budgetbind::t_binds` moving? The reference is the same decision at an unlimited
budget (the finish above treats that search's no-win as final, its design prunes included).

Classified table rows (a row groups identical reads): **RECORDS 43, HARMLESS 95, SILENT 3 mechanisms (+1 latent,
+1 cache carry)**. HARMLESS covers: prices and charges; start gates that only decide whether a deeper rung,
probe or escalation STARTS (the test demands the rung through S); diagnostics; lookaheads that commit only a win
and are refunded on a miss (P18 walk, leafless `ll` lookahead, root rollout); sound skips that run only UNBUDGETED
(so a budgeted search does more work); and code not reachable from the S rung (the executor's crossing passes,
`SolveWithLookahead` and its `esc_k = 3` condemn pool, the rollout memos, the escalation of a non-exhaustive commit,
label paths). Line numbers below are at 6a79c1a0e.

**Silent cuts, now counted in `budgetbind::t_silent` (DecisionWorkMeter.h):**
1. **Priced-ceiling stops.** `MTG_DECISION_PRICED_X` (default 100) is armed at every budgeted hybrid root
   (TurnSolver.cpp 136115). Once it trips, the top-level enumeration returns a partial list (93745, 97353-97356,
   97382, 97444, 97468: `g_bp_enum_depth == 0 && decisionwork::PricedExceeded()`), and a bp derivation is
   interrupted and served EMPTY (93805 -> 144680). None books a bind; the trip was recorded only if some later
   `Overrun()` poll happened. Counted in `PricedExceeded()` itself when it answers true.
2. **Dev-seq pass 2 shallower** (`BpDevSeqOn`, default ON; 133458). Pass 1 (no compound waves) completes the
   rung through S; pass 2 (the full tree) is run at `c1` but its ladder can stop at `c2 < c1` on a quiet start gate
   (`Remaining()` 135134, the priced start gate 135173, P18 / emulated gates). The orchestrator then returned line1
   with `*out_committed_depth = c1`: the compound-wave tree was never walked through S. Counted at that return when
   `c2 < c1 || line2.truncated`.
3. **Go-off seeds are unlimited-only** (`seed_scope`, 129696/129773). A finite-budget node never runs the
   constructed cast seeds or Gods' Replenish seed, which can return a this-turn kill the provider's menu need not
   hold. (The NULL seed is the apply-empty plan every list carries, `IdlePassMissing`, applied by the same route,
   so it is covered.) Counted, over-inclusively, whenever a finite-budget node has a seed's piece in hand
   (`blink_cost` / `etb_untap_lands` card, or Replenish under the Gods provider). This is also a NO
   UNBUDGETED-ONLY item owed to the USER (the comment at 129688 says tightening it was never measured).
4. *Latent:* the unit meter (`MTG_DECISION_WORK_X`, default 0 = disarmed) stops the greedy walk on
   `decisionwork::Exceeded()` (68916/68923) without a bind. Counted in `Exceeded()` when it answers true.
5. *Cache carry:* the FS no-win store (132661), the game-line cache (132445) and the in-window cache (132560)
   guard their stores on the truncation / bind watermarks and `Exceeded()`, but not on the priced trip, and they
   live for the whole GAME (in-game bottom trials do not clear them). So a no-win derived under a silent cut in an
   earlier decision or trial can be served later with nothing moving. Hence the refutation compares `t_silent`
   against `t_silent_game0`, the value at the game's `ClearPerGameCaches`, not against the decision start.

`t_silent` is read ONLY by the refutation test, so play is byte-identical with the lever off. Checked on the
pooled held-out A/B (`bottom-trial-horizon-crossdeck.md` section 6, "After the audit"): every off row and every
lever-off v2 row reproduces its digest and units exactly. The counter withdrew 39 of 2,870 strict refutations
(Walls 34, Keep Mana 5; none on Clerics or Storage Lands). The withdrawn trials played on, and none of them won
(each row's clipped-win count is unchanged).

**Verdict.** With the silent-cut counter in the test, a budgeted clipped-trial refutation fires only where the
budgeted search walked what the unlimited search would have walked through S: it is a SOUND fold relative to the
unlimited search (the same standard the unlimited finish above is held to). Residual assumptions, stated: the
dev-seq pass-1/pass-2 split and the FS-cache depth/cutoff keys behave identically at every budget (they are the
search's own design, not budget reads), and any NEW budget-dependent drop must book a bind, a truncation, or
`t_silent` -- a new quiet cut silently breaks this.

To extend to the real game's budgeted play: drop the `m_trial_clip_active` term (the same test), then A/B the tiers
(the finish changes digests of lost games and frees nothing in won ones).

## Historical: structural truncation events at an unlimited budget (no longer gate the finish)

Hinata2 smoke s1001 gi5 at d3 b0: T1-T3 decisions record 54 / 72 / 132 `g_fs_trunc_events` with the
budget unlimited -- some non-budget drop in the search bumps the watermark. Those decisions were not
exhaustive at d3, but at d8 the T1 decision is, and it will (correctly) refuse to count as a proof
while anything was dropped. Identify the bumping sites; each is either a real prune (keep refusing)
or a mis-classified bump.
