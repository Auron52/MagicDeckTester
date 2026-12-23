# Handoff: make `MTG_PAY_REFINE_NOTRADE_BOUND` safe to ship (START HERE, 2026-12-22)

**USER default decision (2026-12-23 06:56 UTC):** adopt guarded ON for
goldfishing, retain life guard ON, at the next natural integration point. The
USER explicitly says not to interrupt anything for it. Interacting 1v1 remains
OFF pending separate validation, as recommended. Current frozen Cantrips build
and runs continue unchanged; ROOT queues the default integration and its
required verification. Historical pending-choice statements below predate this
approval. See the active continuation for exact stage ownership.

**PRIMARY integration 2026-12-23:** own source-only commit9ebc48cb8 enables the guarded default, life guard remains ON. PRIVATE timed Cantrips source/binary are independently frozen and byte-verified unchanged. Local build/fullunits/default-vs-explicitON/OFF/smoke/regression remain pending until that timed cohort completes; no new local engine/build launched. Interacting1v1/control-mode untouched. See active continuation for exact source/test identities and pending checks.

**Latest22:09 UTC:** final three-arm life-policy study completed1,024 jobs /
18,944 outcomes; strict report passed. All5,120 physical seed triplets preserve
win turn/outcome, mean4.6279296875. Balanced wall/CPU strict0.987/0.987,
relaxed0.988/0.988: no demonstrated extra gain from removing the life guard.
Relaxed DIAG found63,115 exact life-only choices plus45 other classifications.
All45 reproduced in eight EDF/Selesnya games with original WT/digest/work/DIAG
counts, traceOFF/ON. Complete GameState equality after only life plus
battlefield/player-zone Card.m_def restoration classifies45/45 as life plus
definition-cache differences; no further resource difference remains. Fresh
official build passed987 regression/90Cantrips cases traceOFF/ON. A broader
individual-process attribution stopped on an unrelated Wellwisher work-count
mismatch (sameWT/digest); preserve its negative receipt. Experimental boundOFF,
life guardON, USER-owned final default unchanged. Published complete study:
logs/notrade-life-study-20261222-codex. Earlier progress paragraphs below are
historical; use the linked continuation and results for current evidence.


**Codex continuation (07:12 UTC):** the original5,120-pair held-out A/B
had no slower win turns and saved3.4% thread wall time. Executed counterexamples
show spent energy can prevent a later blue payment, and a zero-net converter
can remain needlessly tapped. Both have practical guards: retain refinement
when energy was spent or any source class has max_net<=0. A conservative life
guard was included in the first repaired measurement. All986 global-boundON
unit cases pass; constructed converter OFF/ON/DIAG all retain later blue.

The final guarded PGO study is COMPLETE:5,120 physical pairs, all identical
outcomes/turns and per-game play digests; zero diagnosed better payments.
Balanced thread wall and CPU ratios are both0.995 (about0.5% saved). Work rose
0.009%. The4,262,773 aggregate eligible counter includes ON skip calls, and
must not be described as that many full DIAG checks. Frozen evidence is under
build/scratch/notrade-resource-guard-20261222 and the results document below.

USER says life preservation is not a goldfish objective. Root is isolating its
cost before a default recommendation: independent default-ON life guard lever
9e53dc447; energy/converter guards stay in both ON arms. New DIAG distinguishes
life-only improvements using full outcome-board equality after normalizing
only life, and separately counts full diagnostic checks. Root private focused
and full global-boundON units passed (987cases/3,404,959assertions);
PRIMARY combined Cantrips/life-policy PGO build is active.
Next three-arm study has5,120 physical seeds shared by OFF/strict/relaxed-life,
plus two-policy DIAG. No final default ruling yet; experimental bound remains
OFF while investigation proceeds. Cantrips Stage2/3 is integrated, but root
found unconditional census-array overflow with its new response kinds.
Private repair19b41c4bc and executable constructed life-only win consequence
test490639d26 now pass, with full focused39cases/94,892assertions including the
lossless label refactor. Full shared-core units are compiling on that repaired
source. The life fixture loses a current-turn kill after the supplied legal
painful payment; default PAINLESS_AURA_PIP already avoids that exact allocation,
so this is not a demonstrated normal-payer full-game regression. Pre-repair
Cantrips evidence cannot certify admission. The eight no-trade study decks have no enablers of those response
kinds, so that independent study remains eligible to proceed. Root owns the
remaining full analysis. Actual pre-profile human protocol audit found a fatal
unpayable-proposal priority handoff; exactseed96930004/CSV captured and separate
private convergence repair is active. Original frozen run preserved.

Results: [`notrade-bound-results-20261222-codex.md`](notrade-bound-results-20261222-codex.md).
Exact ownership, commands, processes and next stage:
[`notrade-cantrips-codex-continuation-20261222.md`](notrade-cantrips-codex-continuation-20261222.md).

Written for the next agent (Codex). This is the first task, ahead of the new deck. Claude closed its
session on 2026-12-22. The Donate K17 mulligan generation is paused, and its worktree
`.claude/worktrees/donate-k17-20261219-claude` must not be touched (see
`donate-k17-paused-20261222-claude.md`).

## USER rulings (verbatim)

- 2026-12-22, on the plan below: *"I agree with your recommendation. We would like to save the extra usage but
  need to be confident in it. Changing play when it is right is okay."*
- The recommendation the USER agreed to: first try to **prove the bound exact**, i.e. show that the table's
  measured `net` can never under-credit a source. If that holds, it is a sound collapse of wasted work, so ship it
  **default ON** and validate it as a play change (accept the smoke/regression GT through the push queue). If it
  cannot be proven, run a **held-out A/B on the decks with a same-phase untapper** and bring the result to the USER,
  who decides the default.
- Standing rule (CLAUDE.md, "COLLAPSE WASTED SEARCH UNCONDITIONALLY"): a sound collapse defaults ON even if it
  only moves units. A lossy narrowing needs its A/B and stays OFF until the USER rules.

## What the lever does

Code: `src/ai/ManaOracle.cpp`, `RefinePaymentImpl` (the comment block above `t_ntb_eligible`, and the
`s_ntb` / `s_ntb_diag` block after `suffix_max` is built). It was added in a1f9b720e on the shared branch (1dfd2bbd4 before rebasing), DEFAULT OFF.

- **The refine.** After the engine pays a cost, the refine looks for a different subset of the engine's own
  tapped sources that pays the same bill and leaves better sources untapped.
- **`no_trade`.** This is `pre.deck_has_mana_untapper`, set in `GoldFishRunner.cpp` from a decklist scan. With
  it set, a candidate must cover the engine's floating pools outright (`CoversBoards(c, post, ...)` instead of
  `ReachesByTapping`), so it has to make at least
  `E = (float after - float before) + cost.ManaValue()`.
- **The bound.** `suffix_max[0]` is every tapped source on its largest measured face, `Σ srcs[i].max_net * |nums|`.
  When `suffix_max[0] <= E` and no face `gains` (life or energy), the lever returns "no better payment" without
  enumerating.
- **Why it is not yet exact.** `max_net` comes from `MeasureFace` on the MASKED board (`masked`: every untapped
  source outside `taps` is marked tapped). If a source's real yield in some candidate context can exceed its
  measured `net`, the ceiling under-counts and a real improvement could be skipped. A hint that this matters:
  in 45% of the traced refines the ceiling was BELOW E, meaning the engine's payment made more than the table
  credits. Find out where that excess comes from (the untap engine re-tapping a source? a board-dependent face
  such as a creature-count or devotion producer? floating `haste_c`?) and whether a candidate could ever produce it.

## Evidence so far (Triple Triad only)

From `docs/design/triple-preparation-branching-20261218-claude.md`, sections "The pay-refine oracle gap, re-read"
and "Deferred":

- Triple Triad seed 2215001 gi4 (d5 b20 max-turns 8, payer on = default): over 183,426 traced refines,
  `suffix_max[0]` was never above E (= E 55%, < E 45%), and 0 found a payment.
  `MTG_PAY_REFINE_NOTRADE_BOUND_DIAG=1 MTG_PAY_REFINE_STATS=1` runs every refine anyway and prints
  `=== PAY REFINE (no-trade bound): eligible=N found_among_eligible=M ===`. On gi4: eligible 210,824, found 0.
  **Any nonzero `found_among_eligible` on any deck refutes the bound for that deck.**
- With the lever on, gi4's refine time fell from 99.5 s to 7.6 s and the game from 249 s to 214 s (still T6).
  Units rose from 361,016 to 449,792, because refine verifies are priced work. gi13 stayed identical (2,877,732 units).

## Suggested order

1. **Proof attempt (code reading).** Show that for every face kind `MeasureFace` admits, the measured `net` on the
   masked board is at least the face's yield in any context a candidate can create (a subset of the engine's taps,
   each tapped once). Mark each face kind proven or unproven. If the gap is narrow, an exact variant may be
   possible: apply the bound only when every source in `srcs` is of a proven kind. That is still a sound collapse
   and can default ON.
2. **Census, whatever step 1 concludes.** Run the DIAG over every regression-suite deck that sets
   `deck_has_mana_untapper` (list them from the scan in `GoldFishRunner.cpp`, or log the bit). Use one pooled
   `--batch` run under `flock build/heavy.lock` with `MTG_RSS_CAP_GB=17`. Triple Triad runs can use most of
   the box's RAM, so run nothing else beside them. `found_among_eligible` must be 0 everywhere. A nonzero count
   gives you a concrete counterexample to root-cause.
3. **Proven and census clean:** flip the default ON (`EnvOn("MTG_PAY_REFINE_NOTRADE_BOUND", true)`), update the
   comment to state the proof, and run units + smoke + regression. Accept GT as a play change and land through
   `scripts/push_queue.py`. The USER: "Changing play when it is right is okay."
4. **Not proven:** keep it OFF and run a held-out A/B on the same-phase-untapper decks, sized to the effect and
   paired by seed. Report avg win turn, wall and units per arm to the USER as a question.

## Repo rules most relevant here

- Build with `./build.sh` only, and one heavy process at a time on `build/heavy.lock`.
- No `timeout`, `pkill -f` or `pgrep -f`.
- Land through the push queue in one batch.
- Never touch `references/`.
- Do not branch the game search on mana. This lever is inside the mana solver, so it is fine.
