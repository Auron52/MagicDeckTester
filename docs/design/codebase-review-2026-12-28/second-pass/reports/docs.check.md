# Check of docs.md

Every finding (docs-1 to docs-19) and lists A-E were checked against the snapshot by reading the quoted lines and by a script over all
2,410 text files (`TurnSolver.cpp` included). The snapshot is an export and omits files git tracks (`AGENTS.md`, `test/TIMINGS.md`,
`test/regression_gt.txt`, `test/scenarios`, `test/gt_logs`, 1,823 files under `logs/`), so I also searched most of those in the
`shrines-rb` worktree (not `decks/`, `references/`, `test/gt_logs`, `test/scenarios`).

**Result:** no finding is refuted. 12 confirmed, 7 need a correction before anyone acts.

## Corrections that change what to do

**docs-1 (contradiction real; proposed rule (b) too strong).** The table says engine levers that hide a line are "never". `CLAUDE.md:576-588`
leaves a way out: "we may have no choice but to accept something lossier if results point that way", which "is the user's call to make, never an
agent's". Write "(b) never by an agent; only the USER may accept one". `heuristic-optimization.md:36-65` also allows "reasoned dominance prunes"
with USER sign-off, which fits (a). The rest is as quoted.

**docs-2 (stale text real; the gate is only partly gone).** R was dropped from the **journal** gate (`ExhaustiveKeep.cpp:4137-4146`, carry
message `:4156`). It is **still compared** when the run resumes from a finished raw sidecar with no journal: `ExhaustiveKeep.cpp:4432`,
`rm.value("R", -1LL) == cfg.rollouts`. New text must say "a journal carries across recipes; a finished raw does not".
Three stale copies the report missed:
- `mulligan-profile.md:313-317`: "The recipe is pinned by the journal's R at launch, so the choice is only cheap to fix in the first minutes". This is the one most likely to mislead.
- `scripts/mullgen.sh:573-588`: the comment still lists R among the fields the preflight checks.
- `ExhaustiveKeep.cpp:4125-4134`: the comment says R is compared "two links EARLIER in this chain" (gated file; fix when next edited).
The unreachable R branch in `mullgen.sh` is confirmed: `want` only ever receives `depth` and `budget_ms`.

**docs-7 (index stale: confirmed; two of six rows are weak).** 115 linked, 866 not, 26 cited but unindexed, 434 files without "Status": all reproduced.
- `same-turn-cost-reduction-fidelity.md`: the index defines OPEN as "fix not yet shipped". The fix is default OFF and unadopted, so OPEN is right; only its one-line summary is stale.
- `bottomcards-undercount-beyond-maxmull.md`: the document says "confirmed ... deferred" and "largely mooted". OPEN is defensible.
So four of the nine rows checked are clearly wrong, not six.

**docs-9 (archive lists: do not run as written).** All names exist and no code, script or skill in the snapshot names a file in A-D. But:
- **C is wrong for 4 of 10.** `mullgen-play-settings-vs-d1b3.md` opens "STILL OPEN, never run". `suite-entry-for-list-transitions.md` holds a
  practice that is not a written rule anywhere and says "Whether to codify it is the USER's call". `play-digest-and-pooling-gate.md` is "BUILT":
  it describes the current mechanism. `searched-second-main-adoptability.md` says only the global flip is off; per-deck adoption is live. Keep all four.
- **A:** `handoff-then-auto-fidelity.md` is "OPEN ... not investigated" and `mid-turn-rollout-resume.md` documents the live
  `GameEngine::PlayOutFrom` ("Read this before making any new decision searched by rolling the game out"). The report warned about both; take them off the list.
- **B:** `early-merge-resume-refinement.md` is a "deferred idea, user-flagged ... Captured here so it isn't lost". It is a deferral, not a
  run record. `cmc-burn-mulligan-adoption-20261215-codex.md` and `cmc-burn-valueleaf-adoption-20261215-codex.md` are named by provenance
  notes in `test/regression_gt.txt` (lines 8-9), which the export omits. Moving them breaks those links or needs a gated edit; leave them.
- **D:** the two `suite-rows.patch` files are safe to drop: `niv` and `vampires` are both in `test/regression_cases.sh` now. Their ledgers still
  tell the reader to `git apply` them (`analysis-NivMizzetCombo.md:133`, `analysis-Vampires.md:181`), so fix those lines in the same commit.
- **E:** 9 of the 18 directories have no README, so "keep the README" removes them whole. Every directory is cited by a Cantrips or no-trade document, mostly
  `notrade-cantrips-codex-continuation-20261222.md` and `analysis-Cantrips.md`. Give each a line in the ledger first.

**docs-12 (mostly right; deletion needs one more step).** The identifiers have 0 hits in `src/`. Only `:177-342` is proposed, but the mulligan
section above it (`:86-167`, `minPlayable`, `keepHand`, "when the first two-colour deck is added") is the same generation of text. X-value and
"hold the tap ability" advice (`:255-310`) is heuristic guidance a provider author might still use, so move any part wanted rather than delete it
unread. `landDropsAvailable()` is also defined as pseudocode in `mtg-rules.md:466-469`; change both together.

**docs-17 (one claim wrong).** `test/TIMINGS.md` **is** committed; the export left it out. The real defect is age: it opens "Measured ... on the
dev box, 2026-06-13" and was last changed 2026-09-03, yet `regression-testing.md:785` says to size new rows from it. Point that step at
`test/tier_cost.py` or `suite_gate.py --report`, and delete or refresh the file. Also, `bruna-line-critical-levers.md` exists in a commit on
another branch (`ccb9fec3c`), so recover it rather than drop the citation. The 36 missing names and 13 cited from code are reproduced; `logs/viewer-issues-plan.md` is indeed ignored.

**docs-19 (facts right; two cautions).** `RESUME-cyclone-int.txt` is still cited as the source of commands by step 4 of
`cyclone-branches-and-next-steps.md:123`; confirm Cyclone is finished or move the commands there. Untracking `.claude/settings.local.json` with
`git rm --cached` **deletes it from every other checkout on their next pull**, removing those sessions' allowed commands. Announce it, and add
it to `.gitignore` in the same commit.

**List F (label wrong).** It says "No other file names these". 25 of the 144 are named by another file, 16 of them by the index itself
(for example `card-numbering-affects-play.md`, `hinata-gate-sweep-audit.md`, `pump-enemy-swords-line.md`). Do not use F as a list of orphans.
My count of wholly unnamed documents is 215 against the report's 204; the difference is matching rules and does not matter.

## Confirmed as written
- **docs-3**: `analyze-deck.md:352-369` against `CLAUDE.md:689-697`. The same claim recurs at `analyze-deck.md:384` and `:687`; fix those too. Asking the USER who starts the run is right.
- **docs-4**: the 4x1000 b20 / 4x500 b40 shape is at `:395-399`; the entry set is at `regression-testing.md:805-833`.
- **docs-5**: all five passages read. `:92-94` ("just run it") is the most harmful.
- **docs-6**: the loop, `/tmp` and raw `getenv` are at `:117-125`. The skill calls the selector "uncommitted scaffolding", so the `getenv` point is minor; the serial loop is the real defect.
- **docs-8**: section sizes reproduced exactly (10,200; 7,075; 4,832; 4,349; 4,334; 3,397; 3,296; 3,209; 3,134; skills 16,159). The outline covers every existing rule; none is dropped. My pattern found 94 complete quotations against 97, so build the checklist from the opening marks.
- **docs-10**: the copies are where stated.
- **docs-11**: the pin is at all four places. `CLAUDE.md:203-207` still recommends Sonnet for "mechanical protocol-following", so when the override goes, keep that model guidance and say Opus verifies the flags.
- **docs-13**: `mtg-rules.md:636-712` is TypeScript-shaped, one class per card.
- **docs-14**: the contradictions are as quoted; code at `ExhaustiveKeep.cpp:7528-7535` gates on the play digest with commit as fallback. The correction to `tooling.md` item 12 is right.
- **docs-15**: both texts read as quoted.
- **docs-16**: all four are present. `CMakeLists.txt:791-822` lists 30 sources, not six.
- **docs-18**: sizes right. `verify_deck.py` parses `## Approved deferrals`, `## Claude-play sweep` / `## Codex-play sweep` and the generated block, so those must stay in the ledger file.

(docs-16 and docs-18 stand as written; docs-3 and docs-11 only gain extra places or wording.)

## Missed, worth adding
**1,823 files (35.7 MB) under `logs/` are tracked in git**, more than all of `docs/design/`, though `CLAUDE.md` describes `logs/` as ignored.
Counted with `git ls-files logs` in `shrines-rb`. The largest groups are the Cantrips and no-trade evidence runs of 12-23 (144, 93, 87, 83, 71, 65,
61 and 55 files) and `logs/one-applier` (107). They are the companions of list E and belong in the same decision. The export omits them, which is
why the report could not see them. Before removing any, check for the only copy of a result: some documents cite them as evidence.
