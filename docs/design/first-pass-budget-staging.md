# Staging the first search pass under a finite budget

Status: **prototype measured and rejected; default OFF.** Section 6 records the paired quality and cost results.
The original design was written 2026-12-27 by the Last Stand analysis (S11) from S9/S10's unit census.
Standalone: everything it needs is below or in the files it names.

## 1. The problem, in numbers (Last Stand, d5 b20)

Budget b20 = 18,000 work units per decision (900 units/ms). Measured on HEAD play (`docs/design/analysis-Last
Stand.md`, "Where a Last Stand decision's units go" and the S10 census):

- **The first pass is the cost unit.** In 43 of 103 searched decisions (seed 29002 gi 1..8) the ladder's FIRST pass
  (depth 1) alone exceeds the 18,000-unit budget. Those 43 decisions hold 1.45M of 2.16M units (67%); one completed
  d1 pass cost 139,645 units (7.8x the budget). Deepest completed pass: d1 in 84 decisions, d2 in 16, d3 in 3.
- **44% of all units (956,659 of 2,155,117) are spent after the decision's budget is already spent** -- the first
  pass running on to completion. Pass 0 always stands and is never armed by `CrossingPassCeiling`
  (`src/ai/TurnSolver.cpp`); only the 25x overrun ceiling bounds it.
- **Why the first pass is so dear** (seed 29003 gi2, T3, 139,645 units): the root offers one main-1 candidate
  (`<pass>`; Last Stand plays everything in main 2), and the main-2 scan enumerates ~120-200 candidates (646 plans
  enumerated, 598 scanned over 5 decisions). Each candidate is scored by one horizon rollout of ~650 units, and each
  rollout's NEXT turn is a `SolveWithLookahead` list (fidelity 1) of ~285 candidates, each scored by a greedy
  playout (cand-census: 323 lists, 91,956 candidates in the game; the T3 root alone 213 lists / 70,458 candidates).
- Unit sites over the game (217,869 units): `la_cand` 42% (one unit per rollout-list candidate), `rollout_step` 33%,
  `la_bp_wave` 22%, `fs_main2` 0.3%. Post-apply duplicates in rollout lists are 21.9% of candidates but already
  served by the TT (`MTG_CAND_DEDUP=1` is inert); the tutor unread-pin fold (S10) removes at most ~4.6%.
- The gate: Last Stand 132,162 real units/game vs Hinata 51,455 (2.568x; bar 0.65x, `suite_gate.py`). Nothing
  per-node closes a ~4x gap; the shape is root breadth (~150 main-2 candidates) x per-rollout cost (~285-candidate
  playout lists).

## 2. Constraints any design must meet (USER rules, verbatim where they are quoted)

1. **Completeness at large budget.** "everything should be findable at unlimited or large budgets. Adding more budget
   should fill in more of these lines proportionally." A budget may re-price work; it may not make a line unfindable.
2. **Convergence, no special case.** "Unlimited budget is not a special case, it is just the limit to which increasing
   budget converge toward." The staging must be a function of the remaining budget whose limit at infinite budget is
   today's full first pass -- not an `if (Unlimited())` branch. (`docs/design/anytime-search-budget-prediction.md`.)
3. **Graceful loss.** "A truncation may stop the search EXPLORING; it must not make it FORGET something it already
   proved." A proven win found in any wave is kept.
4. **Searched-with-heuristics, no greedy pick inside the window.** "I still want to retain searched-with-heuristics no
   matter the approach." Every admitted option is scored by the search; a stage may ORDER and RE-PRICE, it may never
   collapse the decision to one option it did not score. "Do nothing" (the idle pass) is always an option at every
   root.
5. **Turn-complete preference.** "I prefer solutions that fully complete a turn before going to the next" -- "(when
   restricted by a budget)". A binding budget should cover the CURRENT turn's options before it spends on the next
   turn's depth; a cut bounds work WITHIN each frame rather than dropping frames.
6. **Budgeted and unbudgeted alike** (no unbudgeted-only change), and it is a play change: held-out A/B on the decks
   that move, every slower game recovering at `--depth 8 --budget-ms 0`, each deck net <= 0 ("+1 is not neutral. 0
   is neutral."), then GT accepted normally.

## 3. The proposal: a two-fidelity first pass, turn-complete waves

The rollout under each root candidate has two parts: (a) playing out the candidate's own turn, and (b) the NEXT
turn's `SolveWithLookahead` list (~285 candidates, each a greedy playout) that scores the leaf. Part (b) is the next
turn; it is where 42% (`la_cand`) plus most of `rollout_step` go.

**Wave 0 -- this turn, every option, cheap leaf.** Score EVERY root candidate (every main-1/main-2 plan the menu
offers today, the idle pass included, in the provider's order) with the rollout at leaf fidelity 0: the candidate's
own turn played out, then the horizon policy beyond it WITHOUT enumerating the next turn's candidate list (one
greedy continuation, the same policy the depth-0 runner uses beyond the horizon -- the permitted greedy, since it is
past the horizon). This completes the current turn first: every option of this turn has a score before any unit is
spent on the next turn. A wave-0 win is proven and kept (constraint 3).

**Wave 1..n -- upgrade leaves, best first, while budget remains.** Re-score candidates at full fidelity (today's
fidelity-1 rollout with the next-turn list) in wave-0 score order (ties: provider order), until the decision budget
is spent. Each upgrade replaces that candidate's wave-0 score. The decision's answer is the best candidate under its
highest-fidelity score; a candidate never upgraded competes with its wave-0 score (it was SCORED, so this is a
re-price, not a greedy pick). Deeper passes (d2+) begin only after every candidate is upgraded -- unchanged from
today.

**Convergence by construction.** Wave admission is a pure function of the remaining budget: at a budget large enough
for the full pass, every candidate is upgraded and the result is today's first pass exactly (the wave-0 scores are
all overwritten). No branch reads `Unlimited()`. More budget upgrades proportionally more candidates. The one cost
at unlimited budget is wave 0 itself (see 4); if that matters it can be skipped when the measured per-candidate
upgrade estimate times the candidate count fits the remaining budget -- a prediction, still not a special case.

**Bounding the upgrade that crosses the limit.** Arm the overrun limit at the budget's own limit for upgrades (the
`CrossingPassCeiling` mechanism), so an upgrade begun just under the limit is abandoned at the first unit past it and
that candidate keeps its wave-0 score. The overshoot is then at most the polling granularity, not a whole pass.

**Where it lives.** The pass-0 loops of `FullSearchLine` (main-2 scan, `fs_main2`) and of `SolveWithLookahead`'s
first candidate pass, i.e. the ladder's root. The same shape could later apply one level down (a rollout's own
next-turn list), but nested solves run with `enforce_budget = false` today, and staging them changes the leaf value
the search reads -- a separate, lossier decision. Prior art in the tree: `MTG_ROOT_PUTBACK_WAVE` (a budget-staged
admission order in FullSearchLine's pre-combat loop, default OFF) and the bp-node wave
(`docs/design/bp-node-wave-drop-in-lookahead-host.md`).

## 4. Estimated unit cut on Last Stand (from the census; to be measured)

- Wave 0 cost per candidate: the candidate's own turn plus a single greedy continuation, roughly one playout of the
  kind each next-turn list entry gets -- on the order of a few units against ~650 for a full rollout. 150-200 root
  candidates -> about 1-2K units per decision, well inside the 18,000 budget.
- The 43 overshooting decisions: today 1.45M units (33.7K mean). Staged: wave 0 (~1.5K) + upgrades up to the limit
  (18K) + one abandoned upgrade at most (~0.65K) -> about 20K each, 0.86M total (-0.59M).
- The other 60 decisions are budget-bound or finish under budget today; their completing passes account for the
  rest of the 0.96M units-past-limit only if armed the same way, which this design does not change (they are d2+
  passes, already under `CrossingPassCeiling`). Estimate them unchanged (0.71M).
- **Total: 2.16M -> about 1.57M units (-27%).** Applied to the gate's 132,162 real units/game: about 96K/game, or
  about **1.9x Hinata** if Hinata does not move (Hinata's first passes rarely bind: 5 of 28 decisions bound, so its
  saving is small and the ratio could tighten a little). If the cap also removed the d2+ overshoot (the full 44%
  units-past-limit), the floor is 2.16M -> 1.21M (-44%), about 74K/game, **~1.4x Hinata**.
- So staging the first pass alone does NOT reach the 0.65x bar; it removes the work done past the budget. Reaching
  the bar would additionally need the per-rollout cost (the ~285-candidate next-turn lists) to fall, which is the
  nested-level question above.
- Quality risk: under b20, ~25 of ~150 candidates would get the full-fidelity leaf (18K / ~650), chosen by the
  wave-0 order. Today all 150 are scored at full fidelity in the decisions that overshoot (at 7.8x the budget). The
  A/B decides whether wave-0 ordering finds the same winners; the d8 b0 recovery bar covers every slower game.

## 5. How to evaluate it (if the USER wants it built)

1. Build behind a per-job heurarm flag (so both arms pool into one batch), default OFF until the A/B.
2. Units and turns: Last Stand 100+ held-out games d5 b20, both arms pooled; the fleet's regression tier jobs
   (every deck moves, since every deck has a first pass), net <= 0 per deck.
3. Recovery: every slower game at `--depth 8 --budget-ms 0`.
4. Convergence check: a few dear decisions at budgets b20, b80, b320 and b0 -- the chosen action must converge to the
   b0 choice as the budget grows, and at b0 the staged arm must make the same choices as the unstaged one (ties broken in provider order in both).
5. Report to the USER with numbers; the default is theirs.

## 6. Prototype and paired measurement (2026-12-28)

The prototype is `MTG_FIRST_PASS_STAGE`, a per-job heuristic arm that defaults OFF. It stages the decision-root rollout-leaf first pass of `FullSearchLine`: wave 0 uses a greedy horizon leaf, then wave 1 upgrades candidates in provider order until the first-pass budget ceiling. It does not stage value leaves, nested `SolveWithLookahead`, forced heuristic/constant leaves, or sampled-gate/oracle/skip-leaves passes. This is a narrower implementation than the wave-0-score ordering proposed above, because changing provider order also changes root folds and tie breaks. The A/B used one pooled Release batch, both arms pinned to the same core, with identical seeds and profiles (`build/scratch/claude/laststand_s12/ab/`).

In 100 held-out Last Stand pairs at d5 b20, nine play digests moved: six games became slower and three became faster, for **+6 turns** overall. Real search units fell from 115,086 to 83,309 per game (0.724x); real wall time fell from 26,695 to 22,445 ms/game (0.841x). The contemporaneous Hinata control was byte-identical in all 100 pairs. The v6 gate on the same batch reports Last Stand/Hinata wall time **1.355x OFF** and **1.139x ON**, both above the 0.65x limit; both decks' wall/CPU ratio was ~1.01, so descheduling does not explain the failure. Of the other 17 smoke rows, Buyback had one slower game (+2 turns) and Shadowborn Apostle had one (+1); the remaining rows had no moved win turns. Eight slower games and the earlier 29003 gi2 sanity case still need d8 b0 recoveries.

The prototype is not an adoption candidate on this evidence. Keep the default OFF. A cost change that reaches the bar must cut work inside the expensive next-turn rollouts while preserving enough full-fidelity candidate coverage to avoid these losses. The unit fixture remains to be built and run outside the push-queue lease.
