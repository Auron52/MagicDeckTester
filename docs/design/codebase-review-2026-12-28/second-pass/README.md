# Second review pass, 2026-12-28

The USER asked for as much feedback as possible on refactoring, dead code, style and inefficiency, to act on once landings slow down.
**Nothing here has been acted on.** 43 read-only reviewers covered snapshot `4d2dc292d` (23 took regions of the three largest files,
20 took a topic); a second agent tried to refute each report. 640 findings: 3 refuted, the others kept with the checker's corrections.
Nothing was built or run, so speed gains are estimates and bugs are not reproduced.

| Theme | Page | Findings | Main message |
|---|---|---|---|
| Deletions | [merged-dead-code.md](merged-dead-code.md) | 130 | About 32,000 lines can go without a decision: 21,300 of finished scripts (counted), 11,000 of engine code and comments (estimated) |
| Refactoring | [merged-refactor.md](merged-refactor.md) | 200 | Rules are written two or more times and the copies drift. Joining them is worth more than splitting files |
| Style and docs | [merged-style.md](merged-style.md) | 109 | Layout is fine. 52 switches have comments giving the wrong default; several skills give outdated instructions |
| Inefficiency | [merged-inefficiency.md](merged-inefficiency.md) | 84 | A few percent in the engine from many small edits; larger sure savings in the unit tests and the viewer |
| Suspected bugs | [merged-bugs.md](merged-bugs.md) | 88 | Six decks' rules ask name-only hand cards for their type, so lands are never recognised |
| Tests and tooling | [merged-tests-tooling.md](merged-tests-tooling.md) | 26 | 11 self-tests nobody runs; one exception in a worker loses a whole batch |

In those pages `out/<name>.md` means [reports/](reports/)`<name>.md`; `<name>.check.md` beside it holds the checker's corrections and takes precedence.

Corrections to the first pass: `MTG_PB_STRAND_FOLD` is an open USER question, not a settled switch, and the emulated ladder is live on eight decks.
Each page ends with, or contains, its own list of decisions for the USER.
