# Second and third review passes, 2026-12-28

The USER asked for as much feedback as possible on refactoring, dead code, style and inefficiency, to act on once landings slow down.
**Nothing here has been acted on**, except one crash in the unlanded Shrines code (merged-bugs.md, rank 41, the one-line half).
Second pass: 43 read-only reviewers on snapshot `4d2dc292d` (23 took regions of the three largest files, 20 took a topic).
Third pass: 46 more on the same snapshot, for the parts of those three files the second pass had not read. A second agent tried to
refute each report: 1,193 findings, 5 refuted, the others kept with the checker's corrections. Third-pass items say "(3rd pass)".
Nothing was built or run, so speed gains are estimates and bugs are not reproduced.

| Theme | Page | Findings | Main message |
|---|---|---|---|
| Deletions | [merged-dead-code.md](merged-dead-code.md) | 185 | About 35,600 lines can go without a decision: 21,300 of finished scripts (counted), the rest engine code and comments (estimated). Up to 8,000 more wait on the USER |
| Refactoring | [merged-refactor.md](merged-refactor.md) | 341 | Rules are written two or more times and the copies drift. Joining them is worth more than splitting files |
| Style and docs | [merged-style.md](merged-style.md) | 180 | 67 switches have comments giving a wrong default or value; about 107 comment blocks stand above the wrong function; several skills are outdated |
| Inefficiency | [merged-inefficiency.md](merged-inefficiency.md) | 185 | A few percent in the engine from many small edits; larger sure savings in the unit tests and the viewer |
| Suspected bugs | [merged-bugs.md](merged-bugs.md) | 260 | Eleven decks' rules ask name-only cards for their type; different lands are folded as one in eight decks; Kithkin cannot cast and upgrade Figure of Destiny in one main phase |
| Tests and tooling | [merged-tests-tooling.md](merged-tests-tooling.md) | 37 | 11 self-tests nobody runs; many unit tests build hand cards real play never has, which hid the first bug above |

In those pages `out/<name>.md` means [reports/](reports/)`<name>.md` and `out3/<name>.md` means [reports3/](reports3/)`<name>.md`; ids ending in `x` or `y`
before the number (`TurnSolver_cpp_9y-1`) are third-pass reports. `<name>.check.md` beside a report holds the checker's corrections and takes precedence.

Corrections to the first pass: `MTG_PB_STRAND_FOLD` is an open USER question, not a settled switch, and the emulated ladder is live on eight decks.
Each page ends with, or contains, its own list of decisions for the USER.
