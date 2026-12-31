# Check of TurnSolver_cpp_10.md

Line numbers are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named. Read and grep only; nothing was built or run.
All 17 findings were checked. One recommendation is refuted (14, `MTG_LABEL_WAVES`). Two others would lead to a wrong
decision as written (7 and 15).

| Id | Verdict | In one line |
|---|---|---|
| 1 | confirmed | the match table holds; two more differences to carry over |
| 2 | confirmed | "clean" tests differ on purpose; keep them as separate names |
| 3 | corrected | true, but "high" is not justified: 600 of about 172,000 lines |
| 4 | corrected | deletable, but for a different reason than given; also state the sound-collapse rule |
| 5 | corrected | the "unsound instrument" claim is out of date; the rest holds |
| 6 | corrected | a fourth document records it as lossless on two decks; deletion still reasonable |
| 7 | corrected | the USER already decided on 2026-08-15: keep it, default off |
| 8 | corrected | split is sound; the `StepOnce` helper fits three of the four sites |
| 9 | confirmed | and the code already contains evidence that reuse is safe |
| 10 | confirmed | the fifth census is for suspended tutors, not Stoneforge |
| 11 | corrected | a unit test calls the hook with the three booleans |
| 12 | confirmed | counts match (20 and 5) |
| 13 | corrected | `MTG_NONCONV_TRACE_SEED` is documented standing tooling: delete the witness, not the flag |
| 14 | refuted | OFF is the lossy side and it ships; the flag is the way back to exact |
| 15 | corrected | several of the switches are neither bug hatches nor identical paths; the list has 18 flags, not 16 |
| 16 | confirmed | |
| 17 | corrected | `PlanCopySig` is census-only, so there is nothing to speed up |

## Corrections with evidence

### 14. `MTG_LABEL_WAVES` (refuted)
- The report reads "is lossy and stays OFF" as "the flag turns on something lossy". It is the reverse. Comment at 141216-141235: OFF
  (shipped) makes a residual go-off edge node **skip** its wave phases and answer from the capped enumeration; `=1` restores them.
  `label-goff-tractability.md:144` is headed "Cut 3 (LOSSY) ... default OFF (waves suppressed)".
- "No measurable wall" is one game (900255). The same comment gives the other: seed 900264, 363,631 -> 165,735 applies, 1,474 s -> 341 s.
- `label-goff-tractability.md:171-173`: "the one judgement call in this work that is worth a second opinion; `MTG_LABEL_WAVES=1` reverses it".
- So deleting the flag makes a lossy cut permanent on the unlimited-budget label path and removes its only separate control
  (`MTG_LABEL_GOFF_DOM=0` also restores the waves, but drops the width cut with them). **Keep it.** `analysis-Snow.md:490` words this
  misleadingly; correct that line.
- If anything goes to the USER here, it is whether this cut fits the "findable at large budget" rule. It affects labels, not play directly.
- The rest of finding 14 (keep `MTG_LABEL_HORIZON`; ask about `MTG_LAZY_LEAF_BUDGETED` and `fit_gate`) stands. Two additions:
  `fit_gate` is a documented sidecar key with its own unit test (`test/unit/test_fit_gate.cpp`), and
  `hydras-shapes-vs-heuristic-ladder.md:4` and `:165` say its fate is a USER decision. It is awaited, not abandoned.

### 7. End-of-turn dominance
- **Missed:** `eot-dominance-pruning.md`, "THE DECISION (user, 2026-08-15): NOT ADOPTED -- keep flag-gated, default OFF". It says
  `Dominance.h` "stays as validated dormant code, and the census stays available". So this is a recorded ruling to keep. Asking again is
  fair only with new evidence, such as the maintenance cost.
- "The evidence closed it again" (`snow-intractable-games.md:1088`) is about Snow only: "Do not re-open it for this deck".
- The question should quote the recorded reasons: the evaluator is not monotone, so the risk cannot be removed, and the gain exists only at an unlimited budget.
- **`Dominance.h` cannot simply go.** `dominance::ModelFeatureMask` is used by the engine (`AIEngine.cpp:1547, 2696`), and `Build`, `Covers` or
  `AtCleanBoundary` are called in unit tests (Courser, delve, Forge Anew, Beasts, Boars, Searing, double strike, among others). Those tests pin
  real state-key facts. The realistic deletion is the call sites and `namespace domin`, not the header.

### 15. Default-on switches
- The premise, "each is default ON with an `=0` that restores a known bug or a slower identical path", is false for these:
  - `MTG_PREP_EMIT_CUT`: its comment (135324) calls it "a re-pricing, inert at an unlimited budget". `=0` changes budgeted play.
  - `MTG_ET_FORCE_EARLY_LAND`: a policy restriction for one deck. "`=0` restores the full search menu" (130905). It removes options, so
    `=0` is the only way to check what it hides.
  - `MTG_ET_CHAIN_TRUE_D0`, `MTG_ET_ROLLOUT_TRUE_D0` (138827-138835) set the turn's search depth; `MTG_ET_ROLLOUT_PRELAND` plays a
    land before the solve; `MTG_ET_CHAIN_WALK` turns the chain trial on. All change play.
  - `MTG_PLAN_CACHE_STORED_PRICE` changes which lists fit in the pool. That is meant to move wall time only; it is not a bug hatch.
- Removing them is byte-identical at the defaults, but for the Extra Turns ones the decision is "is this policy settled", not tidying.
- The list has 18 flags (3 + 6 + 4 + 5), not 16.
- **Sites missed:** `MTG_ENUM_MEMO_HOSTTAG` has a third reader at 163843 (searched second-main memo), and `MTG_ET_ROLLOUT_PRELAND` a second at 156527.
- Safe first batch: the three key-hole flags, and the preparation folds other than `EMIT_CUT`.

### 5. Suffix probe
- "Known to be unsound as an instrument ... cause not found" is superseded. The comment at 138420 says it is "unit-neutral since 2026-11-11 -- its boundary
  keys used to bill the priced meter ..., now muted: regression tier probe on vs off 295/295 digests and units identical". The muting is in the
  code at 138633-138640. `cross-turn-cache-experiments.md:92` is the 2026-11-10 entry and was not updated.
- The deletion case still holds: the question is answered and the cache shipped. The warning that `rgc` runs on `sfxprobe`'s variables is right and
  is the useful part. `SfxProbeCtx` (148482) is also part of the shipped key.
- When editing, keep the `!t_collect` test in `rgc_on` (139789): it stops nested recording. The per-game save, swap and digest
  code at 173970-174059 and 174308 must keep the pending vectors and the collect flag.

### 4. `MTG_FSW_EOT_DEDUP`
- References confirmed: three source mentions, two documents, no test or script.
- It is an identity collapse, and the project keeps sound collapses even when they save no wall time. So "refuted as a lever" is not enough by itself.
  What justifies deletion is that it removed **no work**: `units_total` 2,910,912 in both arms on Fungus
  (`fungus-token-search-cost.md`, Lever 2), and on Snow the same document says every duplicate boundary was one the recursion refuses at once.
- It is also gated to unlimited-budget work (`Armed()`, 143577), which the 2026-10-14 rule discourages.
- Evidence covers two decks and one 8-game run. State that when proposing it.
- Further cleanup: with `general` gone, `Visit` no longer needs `next`, `eff_cutoff`, `depth` or `max_turns`. At its call (147778) that also
  drops `FsChildCut` and `DepthAcrossTurn` arguments; check both are free of side effects first.

### 6. `MTG_ROLLOUT_HORIZON`
- The report cites three documents against it and omits `escalation-and-rollout-cost.md:48-59`: "SHIPPED (gated), lossless, modest,
  deck-dependent", K=2 lossless on Treasure Hunt and burn, about 23% and 9% fewer rollout steps, "adopt per-deck". `escalation-interior-reuse.md:207` also lists it as a
  usable lever.
- The later results (Five Colour rejected; Bruna +0.159) and the large-budget rule still outweigh that. Deletion is reasonable; update both documents.
- `roll_start` (138602) must stay: 138631, 138831 and 138833-138835 use it.
- The attic script is also listed at `escalation-and-rollout-cost.md:116`.

### 13. One-off instruments
- **`MTG_NONCONV_TRACE_SEED` must stay.** `.claude/skills/regression-testing.md:575` and `rollout-executor-lockstep.md:18` prescribe it as the standard way to
  trace one game (`AIEngine.cpp:1403, 6556`), and the observed-suffix trace near 138251 uses the same test. The report's grep did not cover `.claude` or the skills.
  Only the `NonconvWitness*` helpers and their uses are removable (14623-14663 on, 138570-138593, the `nonconv_note` calls, 161668-161673).
- `MTG_OF_WAVE_PROBE` has more sites than listed: `OfWaveProbeOn` (141791), which also forces the order-free index to be filled; 149008;
  and the agreement block at 152598-152614.
- `MTG_FSL_PASTCUT_*` and `treereuse` are also cleared, swapped and digested per game (148497, 173948, 174031, 174303). Those edits belong to the deletion.
- `MTG_ENUM_MEMO_REFUSE_HITS`: `RefuseHit()` is called inside both hosts' hit tests, so remove it together with finding 1.
- For the other rows, no script, test, tool or skill names the flag (grep repeated with `.claude` included).

### 8. `MainPreparationPlans`
- The proposed `StepOnce(board, choice, last)` matches 135046, 135218 and 135361. It does not match 135104-135112: there one engine pair
  and one context scope cover a whole replay of several steps with `last = false`, with a menu collected in the middle.
- The level-4 dump was used for a real memory investigation and is generic. Native209 appears only in comments here (5886, 133745,
  134366, 134710), and I found no document that closes it. Say "looks finished", not "is finished".

### 9. Engine pair per step (added evidence)
- The postponement replay (135104-135125) already applies several steps with **one** `AIEngine` / `GameEngine` pair, and compares the resulting
  state key with a board built by fresh pairs. `ApplyUpkeepResponsePrefix` (`UpkeepPriority.h:456` on) also takes one engine for a whole script. Both
  suggest that the step leaves nothing in the engine that matters.
- Still check `CastPrioritySpell`, `CastUpkeepTutor` and `CastMiracleFromHand`, the `AIEngine` calls the steps reach (`GameEngine.cpp:811, 877, 1256`).
- The cost is unmeasured. Each step also copies or moves a whole board, so profile before changing anything.

### 11. Card names in the rollout
- The hook's signature is used by `test/unit/test_extra_turns_permanents.cpp:171-178`, which must change too.
- `cast_trigger_extra_turns` does single out Emrakul: one card in `cards.json` has it. The provider itself also compares the name string (9794).
- The missing `Publish` before 138942 is real. I agree it has no effect today.

### 1. Plan memo hosts (added differences)
- Main 1 counts second visits for the statistics; main 2 does not.
- Main 1's verifier compares the stored list directly, because it never stores lazily under the verifier; main 2 must materialise first.
- Main 2 chooses lazy storage from the ledger's view of the visit (`sh_found`) when the ledger is on, not from the real cache's `second_visit`.
  This is the easiest one to lose in a merge, and it can change unit counts.

### 2. `SimulateToEnd`
- The four "clean" tests are not accidental variants. The game cache also refuses condemnation drops, muted recomputes and `p18::t_nostore`,
  because it outlives the decision; the leaf table replays the drop count instead. One shared predicate would change what is stored. The
  report's separately named tests are the right form.

### 3. Test-only code
- Seven functions confirmed; each is called only from `test/unit/test_triad_permissions.cpp`. At 0.35% of the file the compile saving is negligible, so
  the benefit is readability. Medium or low. It extends item 7, seam 1, of the first search review.

### 10. Censuses
- Confirmed by reading all five. The one at 143931 is `stutcensus`, "Profane's fetch" (suspended tutor), not Stoneforge.
- A merge must keep: face-up's fan-crossing counter (used at 145236) and put-step lines, crossing-land's overflow count and backtrace
  level, and suspended tutor's different hook signature. About 100 lines saved is the upper end.

### 17. Small items
- `PlanCopySig`: its comment says "MTG_DEDUP_CENSUS only", and its two callers (161121, 161411) feed `census_names`. Not a hot path; no change needed.
- The borrowed-pass path is driven by a comparison test in `test/unit/test_cantrips.cpp:3510-3612`, so removal takes about 100 lines of test with it, not 20 lines in all.
- `FaceUpSearchedFrameUnpinnedForTest` has no caller: confirmed over `src` and `test`.

## Not checked
- The line-size estimates in findings 2, 10, 12 and 13 were judged by reading, not counted.
- Whether an open branch still uses the finding 13 instruments.
