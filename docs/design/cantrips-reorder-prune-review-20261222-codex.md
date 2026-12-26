# Cantrips reorder prune — bounded adversarial design review

2026-12-22 15:45 UTC. Reviewer: Codex `/root/cantrips_reorder_prune_review`.
ROOT is the same-type backup and sole source/test/run owner. This review owns
only this report; no source/test edits, builds, simulations, viewer or reference
operations were performed. Concrete review goal is active through delivery.
Verified status timer: functions cell2, first deadline16:07UTC (25 minutes).
The timer requires the active turn; no host-failure continuation is claimed.

Reviewed PRIVATE source `2a006367dbccf774989f446e46f6a41efa801c7f`, test
`c5c203d8357ef5391b0332cd62d305b12b28f46f` (documentation HEAD760eddd4b).
Read CLAUDE.md, coding-conventions, mtg-ai, applicable analyze-deck review/prune
requirements, mtg-rules review checklist, analysis ledger, continuation and
private whole-look scry proposal. These are static findings and recommendations,
not executed negative tests or an adoption verdict.

## Recommendation

An isolated DEFAULT OFF, per-job `MTG_CANTRIPS_REORDER_PRUNE` is a reasonable
experiment. Reuse the existing `ReorderSingleCandidate` API: its documented
meaning already is precisely one provider-owned `TopDispositionPick`, including
keep versus shuffle. Keep the decision in CantripsProvider, with the existing
cantrip-prune, human/unpruned and own-library gates. Append the HeuristicArm
entry/name and use EnvOn plus heurarm::Flag; do not add a generic deck-name test
or an engine choice among several candidates.

Two host changes are necessary together. Merely adding the Cantrips override
would leave owned resolution unpruned and would remove opponent-library options
in the legacy host. The second issue is a concrete static control-flow defect
exposed by the proposed override; it has not been executed in this review.

The existing strict-floor Ring missed kill remains unresolved. Preserve its
four original assertions and `all_checks_passed=false`; this experiment neither
authorizes the pending lethal exception nor establishes quality parity.

## Minimal host wiring and affected providers

| Site in PRIVATE tree | Current behavior | Recommended scope |
|---|---|---|
| DecisionProvider.h:896 | ReorderSingleCandidate explicitly promises one provider disposition; default false | Reuse contract; no second API needed |
| SpellEffects.h:61328, TopDispositionCandidates | Owned Reorder honors KeepShuffleOnly but ignores SingleCandidate | Before the two-option/scored paths, honor SingleCandidate only for `LookKind::Reorder`, owned `stack_rules_observable`, and neither human nor unpruned; return the provider pick |
| AIEngine.cpp:2221, BlindChooseDrawSpell | SingleCandidate already returns -1, so resolution uses provider default | Preserve; its ReorderScope already sets actual library owner and draw_after before the query |
| TurnSolver.cpp:115862, legacy Ponder fan | Queries SingleCandidate once, before per-action owner scope; true skips the WHOLE block | Remove this global provider test. For ordinary cast_reorder, query after the per-action ReorderOwnerScope at115947; a true result leaves that first look at its base/provider disposition |
| SpellEffects.h:61672, ReorderTopOrShuffle | Actual resolution scopes owner and draw_after, and consumes the same indexed menu | Preserve scoped context and index agreement; do not add a separate executor heuristic |

The legacy outer test is unsafe for target-sensitive providers. With the new
own-library hook true in ordinary outer scope, a hand containing Portent loses
the entire fan for BOTH its self-target and opponent-target plans. The later
`OwnLook()` check cannot rescue the opponent plans because their owner scope is
never reached. That block also carries ExileThenReorder/Machinations; keep its
existing full branch outside the new ordinary-reorder check.

Preserve the existing **vary one first look per plan** convention. Do not simply
continue past a pruned first reorder and emit a global `ponder_choice` for a
later reorder: the first resolution consumes that pin and clamps it to its own
one-entry menu. Supporting later-look selection would require an independently
addressed pin, outside this experiment. Materialized/vector and lazy sequence
bindings must still agree for mixed self/opponent Portent plans.

Only three existing providers override SingleCandidate:

| Provider | Enabling condition | Default |
|---|---|---|
| Worldfire, DecisionProviders.cpp:49681 | Ponder rule and `MTG_WORLDFIRE_PONDER_SINGLE`, not unpruned | Single OFF; ordinary rule/pair ON |
| NivMizzetCombo, cpp:77724 | Cantrip rules and `MTG_NIV_PONDER_SINGLE` | Single OFF; keep/shuffle pair ON |
| Donate, cpp:89186 | Keep buckets and bucket restriction, neither human nor unpruned | Keep buckets OFF; restriction ON only under buckets |

Thus adding the owned-host interpretation does not change these providers'
default single-choice behavior in the reviewed source/defaults. It DOES change
their explicitly enabled single arms from an owned full/pair fan to the already
documented single fan; cover those arms. Human/unpruned guards belong at the host
as well because not every existing override explicitly checks HumanPlayActive.
Cyclone and current Cantrips implement only KeepShuffleOnly and remain pairs
unless the new Cantrips single lever is enabled. Give SingleCandidate precedence
if both hooks are true. Restrict the new path to Reorder, leaving
ReorderNoShuffle, ExileThenReorder, scry and surveil untouched.

## Policy details that must be explicit

Latest USER direction, verbatim:

> But we always make sure that we have 3 mana and a threat. It is only when we already have these out and have already spent our land drop that we start freeing up all of the space for more cantrips and bolts. Importantly here, we want to use this rule for Brainstorm and such, so it needs to function well even when we have a smaller hand. That is where it becomes crucial that we keep very few lands and other threats.

Earlier three-bucket clarification, verbatim:

> So it is 3 buckets: Up to 1 threat, 0-3 mana, (depending on whether we have played a land drop) and 3-7 cantrips/bolt filling in the rest of the space if possible. If there aren't enough available then we keep the second threat and then more mana.

Full original preference/near-lethal direction is preserved verbatim in
`analysis-Cantrips.md`. Do not turn three total mana into three held lands, or
reuse a seven-card capacity for Brainstorm's smaller retained hand.

1. **Ponder cannot bottom the unwanted cards.** The existing full `plan.keep`
   supplies an order of every looked card; keeping means all three stay on top.
   Scry's prefix of core plus fallback cards is not a legal removal of the rest
   for Ponder. ApplyTopDisposition correctly restores any omitted reorder cards
   beneath the explicitly ordered ones. Prefer a complete ordered permutation
   so receipt/test interpretation is unambiguous.
2. **Define “wanted” by allocator fields, not `plan.keep.empty()`.** Retain always
   completes the ranking, so that vector is nonempty for any nonempty look,
   including three surplus lands. Current reorder default shuffles when
   `plan.core == 0`. That excludes a permitted `extra_payoffs == 1` fallback:
   board payoff plus three or more mana/drop spent, fixed Probe, look second
   Guttersnipe plus two surplus lands gives core0/extra1. The experimental
   branch should explicitly decide whether this fallback counts as wanted.
   To implement the same stated fallback as the repaired firm scry, use
   core-plus-extra-payoffs for the NEW arm only; preserve old arms' default
   behavior. Optional surplus mana must not make every all-land look a keep.
   This is a policy/menu observation, not an executed slower-turn proof.
3. **Immediate versus delayed draw.** Ponder scopes `g_reorder_draw_after=1`;
   Portent scopes0 and adds a next-turn draw receipt. Retain currently does not
   read that flag. Sharing its rank is a testable policy, not a proof that the
   same order is optimal at both timings. Preserve the actual draw timing and
   pending receipt; never give Portent an immediate card as an optimization.
4. **Own library is relative to active player.** Actual ReorderTopOrShuffle and
   blind count/trials already scope the effective target, including explicit
   player targets. Reuse that owner context; do not infer it from the spell
   name, controller alone or a stale outer flag. Nested owner/draw scopes must
   restore on every exit.

## Quality risks and smallest decisive tests

The following are **unexecuted counterexample sketches**, not new proved losses:

- A useful first draw plus two lands can make Ponder keep while forcing two dead
  later draws; searching shuffle can instead reach several usable chain cards.
  Construct the actual deterministic shuffle suffix and replay both legal
  choices before claiming a slower turn. Same immediate win turns do not prove
  the two later library states interchangeable.
- With a deployed Guttersnipe, fixed life-paid Probe, four board mana (one spent
  on Ponder), and second Guttersnipe plus two lands revealed, keeping/drawing the
  second creature can permit cast-creature then Probe for four trigger damage.
  The core0 rule instead shuffles. Set post-Ponder opponent life4, legal Probe
  life payment, and a verified nonwinning shuffle draw before claiming a loss.
  Casting Guttersnipe itself does not produce its instant/sorcery trigger.
- Portent's delayed draw can make a land needed next turn more urgent than an
  apparently stronger cantrip; Ponder can draw/cast that cantrip now. Test paired
  timing fixtures rather than assuming the whole-look rank handles both.

Before measuring the new prune, execute this bounded matrix:

- OFF/ON/OFF in the same process/thread, explicit per-job flag0/1 with buckets
  and ordinary prune enabled; original two-entry own Ponder menu restores
  exactly, including order, physical IDs and shuffle search_count. Document and
  test behavior when buckets0 or cantrip-prune0, rather than leaving stale
  provider ranking active accidentally.
- Own Ponder and own Portent in BOTH stack hosts: one experimental menu entry,
  count equals consumed ordinal, real resolution matches whole provider pick;
  forced keep1/shuffle0 remain internally coherent, duplicates and short/empty
  libraries conserve every physical card. Ponder draws exactly one; Portent
  draws none now and consumes exactly its legal next-upkeep receipt later.
- Threat/mana absent versus held versus deployed, open versus spent land drop,
  actual small fixed hands, one missing mana, red fixing, all-fuel, all-surplus
  land, and core0/second-payoff fallback. Assert full permutation on keep.
- Opponent Portent remains SIX keep permutations plus shuffle for distinct
  three-card looks, with both controllers, relative and explicit player target,
  and both nested outer-owner flags. Compare actual physical libraries, not
  just menu width; self library unchanged. Repeat legacy vector/sequence
  agreement with the new flag ON to catch the outer-scope defect.
- Human and unpruned retain all SEVEN reorder choices even with the lever ON;
  non-Cantrips provider remains unchanged. Explicit single-arm tests for Niv,
  Worldfire and Donate cover the shared-host interpretation without adopting
  their experiments or modifying their defaults. ExileThenReorder stays full.
- Blind count/trials of opponent Portent still use its actual library, draw0,
  full seven entries and restored scopes. Own single path returns to exactly
  the provider resolution. Fresh actual CLI authored/menu validation must
  preserve the full human choices.

After correctness, measure a separate reorder0/1 arm against the same frozen
source/binary and other flag values. Keep baseline, bucket-prune, firm-scry and
reorder attribution explicit. ROOT reports the prior one-seed development
census as T5 in every arm:319083 baseline,397522 bucket-prune,354354 firm-scry
work units; identical executed prototype/scry turn records. That is motivation
for another measured prune, not quality or adoption evidence. Full unpruned
quality/cost comparison and slower-game investigation remain required. Preserve
the original Ring negative throughout.

## Delivery and next action

No review-owned processes or source files remain. ROOT should commit this
report through its coordinated PRIMARY index, then implement only if it accepts
the scoped recommendation, run the matrix above, and update the analysis ledger.
The bounded reviewer will retire timer2 and mark ONLY its review goal complete
after ROOT acknowledges the report. The overall no-trade/Cantrips goal remains
ROOT-owned and active.
