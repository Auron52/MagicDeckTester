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

## Syntax status
See the last section. The lane queue was long, and the checks of AIEngine.cpp, TurnSolver.cpp and test_idea_nck.cpp
were queued at handoff time (`build/scratch/idea-nck/syntax.py`, logs in `build/scratch/idea-nck/logs{,2}`).

## Remaining, in order
1. If the syntax check failed, fix it.
2. Parent integration build, then `mtg-test -tc="idea-nck*"`.
3. N1 identity check: replay the traced repros with `MTG_NCK_DIG_TWIN_FOLD_VERIFY=1 MTG_NCK_TRACE=1` and expect
   `same=1` on every `digfold verify` line. Suggested repros: s11fix-repro r2/r3, int13k/rep/b2, one EE-Merfolk and
   one Stompy-Merfolk deal. If every line reads `same=1`, flip N1 to ON as a play change.
4. Build N4 (P5 / slow-merfolk a2: the exclusion round applies what it excludes) in TurnSolver.cpp.
5. Build the N3 verify instrument (complete-world bound) before any lever.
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
