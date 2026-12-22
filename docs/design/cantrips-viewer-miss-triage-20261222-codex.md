# Cantrips viewer miss triage — 2026-12-22 Codex

Objective: diagnose full-deck Stage 5h Fiery Inscription HARD_MISS / nonprogress in seed 96930001, identify exact source cause and minimal concrete repro, and repair the confirmed human-only protocol defects in the authorized private tree. No changes to primary source or the live audit.

## Handoff and ownership

Owner: `/root/cantrips_viewer_miss_triage` (active). Same-type backup: root explicitly acknowledged repository and tool access, and checks ownership via root timer 303 (due 13:03 UTC). Active-turn status timer is being armed; timers cannot wake a closed host, so this owner keeps the turn active until the bounded diagnosis finishes.

Current stage: instructions read; inspecting preserved replay and repaired source read-only. No launched engine process.

Owned paths: this document and `build/scratch/cantrips-viewer-miss-triage/`. Root owns the private-tree Python driver, all source/runtime/profile/matrix/reference files, and live viewer audit PID 39064; none may be edited or stopped. Primary source a7bb is frozen for the no-trade study. Repaired source: `.claude/worktrees/cantrips-priority-replay-20261222-codex` HEAD 35a60aee2. Executed CLI: `build/scratch/cantrips-analysis-20261222/priority-repair/mtg`, SHA256 abd28fda6d254474064e7b205febb01159fdf9e519403399b4f6ccedcb0f5265.

Next action: inspect `build/scratch/cantrips-analysis-20261222/viewer-miss-seed96930001.json`, trace emitted plan index versus executed plan construction, and run at most a bounded one-slot replay if needed. Any replay uses `bash scripts/box_lane.sh --slots 1 --cap-gb 2 -- ...`. Long processes, if any, require a completion waiter and separate two-hour timer.

Commands completed: `cat CLAUDE.md && cat AGENTS.md`; read authoritative `.claude/skills/{analyze-deck,mtg-rules,mtg-ai,coding-conventions}.md`. No engine evidence yet.

## Confirmed diagnosis and authorized repair

Root approved private-tree source/test repair on 2026-12-22 after the bounded diagnosis. Two mechanisms are connected: (1) `PrepareHumanCommit` marks ordinary unpinned proposals unpayable when their first spell opens native priority and has a forecast suffix; (2) rejection assigns a default `Plan{}`, whose `land_decided=false` enters the unsearched greedy-land fallback in `ApplyPlanDirect`. This accounts for both no spell progress and an unchosen Izzet Boilerworks. Repeated six-choice menus and the fully consumed frame-6 trace are byte-equal, so the evidence rules out plan-index drift for this repro.

Source-only patch in private tree: suffix atomic rejection is limited to authored whole sequences (`pv.sequence`); rejected sequences immediately continue the human menu loop instead of applying a default plan. Actual announcement still uses `CastMainSpell`, and real priority still drops the stale forecast suffix visibly.

Evidence: `build/scratch/cantrips-viewer-miss-triage/replay_probe.py` ran through one smalllane slot (PID 88559, completed exit 0); its frame6a/frame6b JSON and consumed6 JSON show identical menus, and frame7 shows actual Boilerworks bounce. Full trace is scratch output (149,916,381 bytes), not a reference.

Current stage: focused build started in private tree with `bash scripts/box_lane.sh --slots 2 --cap-gb 3 -- env MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg-cantrips-test mtg` (session 47980); available memory before launch was 14 GiB. Private source edits owned here are `src/ai/AIEngine.cpp` and `test/unit/test_cantrips.cpp`; root owns all Python driver edits and primary runtime. Next action: run focused human-priority and normal Cantrips tests, add full-deck CLI regression, verify existing protocol cases, commit the independent behavior repair in the private tree and send exact receipt to root.

Active-turn timer cell 4 exists and checks every 25 minutes. No timer or backup guarantees continuation after a closed host; owner keeps turn active.

## Minimal preserved-binary repro

Run the preserved `priority-repair/mtg` against `decks/Cantrips/Cantrips.cod` with `--profile - --claude-play --seed 96930001 --game-index 0 --max-turns 12 --reveal 6 --jitte-prompt --firebreathe-prompt` and `MTG_PLAY_PLANS_CAP=0`. Choices `1,0,1,0,-1,0` emit T2 main decision 6; index 3 is `land=Island; cast: Lightning Bolt → opponent, Sleight of Hand`. Appending `,3` instead emits decision 7 `bounce`, source `Izzet Boilerworks`; the chosen Island remains in hand and the Boilerworks is tapped in play. `before-receipt.json` records the preserved binary and canonical menu SHA256.

Source chain (private pre-fix baseline 35a60aee2): `src/ai/AIEngine.cpp:444` rejects any pending requested suffix; `:4939` substitutes default `Plan{}`; `src/ai/TurnSolver.cpp:85740` sees `land_decided=false` and `:85877` runs `SimulateLandPlayHeld`. These are distinct defects: over-rejection blocks actual spell progress, then default-plan application changes the rejected state.

Audit interpretation limit: `scripts/audit_viewer_decisions.py` counts selected proposal actions as casts (`cast_text`), including proposals rejected before announcement. Its HARD_MISS cast predicate is therefore not evidence of actual resolution. In seed 96930001 one FI really resolves on T3, but the state has no creature eligible as ring bearer (Guttersnipe is already in the graveyard), so that single FI cannot surface the bearer chooser. This is not a sweep-wide STATE_GATED exemption; a repaired forward sweep and actual creature+FI evidence remain required.

Build scheduling update at 13:04 UTC: original two-slot launcher PID 89378 was still queued and was cancelled with SIGTERM (exit 143; no build began). Prototype clean build occupies two lane slots and the live viewer audit occupies one, so the replacement incremental build uses the available one core immediately: `bash scripts/box_lane.sh --slots 1 --cap-gb 5 -- env MTG_BUILD_JOBS=1 ./build.sh release -- --target mtg-cantrips-test mtg`, wrapper PID 91557, lane PID 91561, session 85642. Durable output: `build/scratch/cantrips-viewer-miss-triage/build.log`, completion `build.rc`. Replacement completion waiter / recurring two-hour status cell 43 is verified running; status cell 4 remains open. Root was informed before this one-core scheduling exception. A one-slot preserved-binary regression was already queued (PID 89990/session 72177) and will run first; its expected failure is written to `before-full-prefix.log`.

## OPEN: validation preview exception reaches the actual host

A separate baseline reproduction emerged while testing explicit authored validation. Exact argv/environment are saved in `build/scratch/cantrips-viewer-miss-triage/validation-before-argv.json`; full failing output is `before-full-prefix.log`. The six-choice prefix normally emits main decision 6. Adding `--validate-line "land=Island;cast=Lightning Bolt;cast=Sleight of Hand;seq=land=Island|cast=Lightning Bolt|cast=Sleight of Hand"` emits a live `target` decision 6 for Lightning Bolt against the original pre-land state, rather than a validation verdict.

Attribution: `TurnSolver::CheckLine`'s `plan_pays` probe (`src/ai/TurnSolver.cpp:165083`) applies a copied state inside `RevealLogPause`, but does not catch `HumanMainPriorityBoundary`. The exception escapes WriteValidation / the external chooser to `AIEngine::TakeTurn`'s real outer handler (`src/ai/AIEngine.cpp:11164`), after the quiet scope restored live hooks. That handler calls `CastMainSpell` against the actual game, so its target chooser consumes/emits a live decision. This is not positional replay drift or an unsilenced chooser during an otherwise-contained trial.

Proposed separate follow-up after the current fix settles: catch this boundary inside the CheckLine candidate-payment probe and return false (the complete forecast cannot be certified across priority). The later authored-sequence preview already owns the precise rejection. Preserve a regression demanding the validation block and unchanged actual state. Root explicitly keeps this OPEN under Stage 5h convergence; do not call the deck PASS or defer it to the user.

Verification stage at 13:14 UTC: source build PID 91557 completed exit 0 (`build.rc=0`). Preserved-binary full-deck regression now fails at the intended condition: after replying index 3, next main has no Lightning Bolt in the graveyard, opponent life stays 20, and the unchosen Boilerworks is in play (`before-actual-prefix.rc=1`, complete `before-actual-prefix.log`). The first focused-unit run had 161/165 assertions pass and failed because the test driver assumed every response menu has Pass; FI's mandatory no-creature RingTemptation menu has only RingResolve. Corrected the driver to select that sole mandatory resolution. Test-only rebuild wrapper PID 94462/session 59633 is active (`build-test-driver.log/.rc`); protocol run wrapper PID 94512/session 48884 is queued (`protocol.log/.rc`). Completion waiter / recurring two-hour status cell 63 verifies both; status cell 4 remains active. Normal Cantrips unit run has not yet run because the first combined wrapper stopped on the driver failure. No source behavior commit exists yet.

Further follow-up review: `WriteValidation` next calls `manaoracle::AuditLine`, whose EngineApply also allows the same boundary to escape and manually restores scratch sinks only after ApplyPlan. Root has been sent a precise proposed extension (exception-safe restoration plus explicit partial audit at actual-priority boundaries); no such follow-up source edit has been made while the first receipt is settling.
