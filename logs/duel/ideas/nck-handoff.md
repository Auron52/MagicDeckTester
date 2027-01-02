# idea agent `nck` handoff (2027-01-02)

Topic: cut the NC-K vote's stage 2 (39% of set9 duel CPU) with lossless reuse, sound folds and budget re-prices.
The current 5 decks only. No fewer or shorter forecasts, no cuts to the counterfactuals.

## Done
- Worktree `.claude/worktrees/idea-nck`, branch `wip/idea-nck` (base `wip/ctl-int13ke` 9e201dfc89), pushed.
- **0eb9221f74**: the design doc `docs/design/duel-idea-nck-stage2.md` (ideas N1-N6, ranked, with numbers, validation
  plans and risks), plus code:
  - **N1, the dig-twin cell fold**. `MTG_NCK_DIG_TWIN_FOLD` is DEFAULT OFF; `MTG_NCK_DIG_TWIN_FOLD_VERIFY` is a
    diagnostic. Files: NcK.h (the RootFilter dig census, `NoteDigApply`, `ArmDigCensus`, `DigCensusClean`,
    `DigTwinFoldCell`, `DigBaseOf`), TurnSolver.cpp (one line after `dig_fold.Record` in FSLineWin's root loop), and
    AIEngine.cpp (`CellRes::dig_clean`, the `digc` table, the `dig_fold` lambda before `eval`, fidelity
    invalidation, and a `digfold=` field in the `[nc-k]` summary line).
  - **N2, the round proposer's own value**. `MTG_NCK_ROUND_OWN`, DEFAULT OFF. Files: AIEngine.cpp (`round_own`) and
    NcK.h (`RoundOwnOn`).
  - The unit test `test/unit/test_idea_nck.cpp` (5 cases), registered in CMakeLists.txt.
- The analysis parsers are in `build/scratch/idea-nck/*.py` (s11.py, cells.py, twins.py, digtw.py, lb.py, lb2.py,
  phase_tw.py).

## Done by the second agent (2027-01-02, new commits on top of f3fa12dcd5; nothing amended)
- **N4, the exclusion fold** (`MTG_NCK_EXCL_FOLD`, DEFAULT OFF; `MTG_NCK_EXCL_FOLD_VERIFY` diagnostic). TurnSolver.cpp:
  FSLineWin's pass root under an EXCLUDE filter pre-applies every excluded plan on a scratch copy (budget saved/restored,
  recorded only if the apply ran to the end and spent no unit) and, after the post-apply dedup block, skips an admitted
  PlanDupSkippable plan whose post-apply key is an excluded plan's (`nck-excl-fold`). AIEngine.cpp `excl_fold_after`
  books the twin's K cells (base's 1x units, `DigCell::used1`) once per candidate; verify prints `exclfold verify` lines.
  `[nc-k]` summary gains `exclfold=` / `exclbook=`. NcK.h: `RootFilter::Excluded`, `excl_*` record, `ExclStateSet`,
  `ExclFoldAct`, `ExclFoldBookTarget`. Doc section 5a.
- **N3 check** (`MTG_NCK_COMPLETE_BOUND_CHECK`, log only; forces the sequential vote path like MTG_NCK_TRACE).
  `[nc-k-bound] VIOLATION ...` per cell beating a world whose own search reads complete at its reached depth, with both
  searches' evidence (trunc/binds/strict, cell mode 1-5), plus a per-vote summary. NcK.h `SearchRec`, `BeatsWorld`,
  `t_run_used/_limit`. Doc section 4a: the 44/1,358 figure had NO completeness filter (traces lacked the world's budget),
  and six code-read mechanisms (RescoreSameSearch ignores truncation; bound-tainted TT/memo entries under a different
  cutoff; world 0's fd_tt when MTG_LEAF_CACHE / m_shared_tt is live; re-priced cells; root holds; budget-bound worlds).
- Unit tests: 5 new cases in test/unit/test_idea_nck.cpp (N4 x4, N3 x1).

## Syntax status
**Second agent's N4/N3 code: PASS** (box lane, 1 slot, 4 GB; AIEngine.cpp, TurnSolver.cpp, test_idea_nck.cpp rc=0
errors=0; `build/scratch/idea-nck/logs3`, `syntax3.out`). Not built or run: the parent's integration build owes that.

**PASS.** `g++ -fsyntax-only` through the box lane, 1 slot, 4 GB, with ctl-int13k's Release flags: AIEngine.cpp,
TurnSolver.cpp and test_idea_nck.cpp all report rc=0 errors=0 (`build/scratch/idea-nck/logs{,2}`).

## Remaining, in order
2. Parent integration build, then `mtg-test -tc="idea-nck*"`.
3. N1 identity check: replay the traced repros with `MTG_NCK_DIG_TWIN_FOLD_VERIFY=1 MTG_NCK_TRACE=1` and expect
   `same=1` on every `digfold verify` line. Suggested repros: s11fix-repro r2/r3, int13k/rep/b2, one EE-Merfolk and
   one Stompy-Merfolk deal. If every line reads `same=1`, flip N1 to ON as a play change.
4. N4 identity check: replay round-heavy repros (slow-merfolk R13 deals, s11fix-repro r2/r3, int13k/rep/b2) with
   `MTG_NCK_EXCL_FOLD_VERIFY=1 MTG_NCK_TRACE=1`; then `MTG_NCK_EXCL_FOLD=1` (doc 5a). Sound fold: ON as a play change after.
5. N3 check run: the same repros + a few set11 deals per pairing with `MTG_NCK_COMPLETE_BOUND_CHECK=1`; read doc 4a's
   decision table (strict=0 only -> fix the completeness reading; mode-1 on strict=1 -> attribute with MTG_TT_CAP=1).
6. Run the N2 A/B on the round-heavy pairings.

## USER rulings that bind this work (verbatim where quoted)
- "We can enable any reuse that is truly lossless and not redoing playouts we have already done is one of those."
- "I would rather not cut the counterfactuals in any significant manner."
- "If these give us the same decisions with less time then sure." (calibration/FIT flags)
- Never fewer or shorter forecasts as a speed lever; K >= 8; optimise win %; "do nothing more" is never prunable.
- "Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling."

## Numbers
- set11 (4,239 NC-K decisions): 2,060 ran stage-2 work, 2,387 M units in total. By vote class: plain 42%,
  re-score only 18%, round only 21%, round + re-score 18%. In 1,532 of the 2,060 votes (74%), the pick was not world
  0's own proposal. The four Cyclone pairings hold 66% of the stage-2 units.
- 140 traced votes: stage-2 cells 63.7% of stage-2 units, exclusion searches 15.5%, 4x re-scores 10.5%, round cells
  10.0%.
- N1: dig-twin cells are 6.2% of cell units (4.7 M of 75.3 M); 96% of them are equal-valued to their base.
- N4: 47% of round candidates are twins (84 dig and 83 axis twins of 356).
- N3: cells on no-win worlds that stayed no-win are 15.3% of cell units, but 44 of 1,358 such cells won. 50 cells
  beat their world's own best, almost all of them budget-bound.
