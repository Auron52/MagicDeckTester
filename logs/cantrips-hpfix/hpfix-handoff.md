# Cantrips human-play fixes: handoff (2026-12-27, ~06:35 UTC)

Worktree `.claude/worktrees/cantrips-hpfix-20261227`, branch `wip/cantrips-hpfix-20261227` (pushed).
Base `d23e6d021` (wip/cantrips-land2-20261226). WIP commit **3d8b79382**, which contains all four fixes plus the tests. None of it has run on a correct build yet (see "Build trap").

## The brief (from the coordinator, verbatim essentials)
Fix the 4 flags in docs/design/analysis-Cantrips.md "## Claude-play sweep". The NO-GREEDY and DO-NOT-BRANCH-ON-MANA rules apply. The --batch path must stay byte-identical: check 20 Cantrips games plus 10 each of two other decks, digests equal before and after, with the land2 Release binary as BEFORE (copied, never rebuild land2). Add protocol or unit tests for 1, 2 (and 3 if it is a real bug). Re-run each repro. Commit and push only the wip branch. Final report per bug: root cause, fix commit, test, repro result, byte-identity evidence.
Box rules (coordinator, after the 06:07 OOM reboot):
- Every build runs as `flock /workspaces/MagicDeckTester/build/claude-build.lock env MTG_BUILD_JOBS=4 ./build.sh ...`.
- Every engine run goes through `bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb 4 -- <cmd>` with at most 2 threads. The script is not executable, so call it with `bash`.
- Wait with run_in_background waiters on DONE markers, never polling.
- No timeouts. Never touch references/. Never push the shared branch.

## Per-flag status
1. **Unpayable instants in priority menus (CONFIRMED bug).** Root cause: CollectUpkeepResponses' Spell section comes from `GameEngine::UpkeepSpellOptions`, which checks payment only for Comet Storm. Choosing an unpayable entry made the real step Invalid, and the replay threw.
   Fix: `HumanPriorityChoiceAnnounceable` / `HumanPriorityOffer` (src/core/UpkeepPriority.h). They trial-apply each Spell/Activation entry with `ApplyUpkeepResponseStep` on a quiet copy (RevealLogPause, ComboOffApplyPause, a dredge guard, a drop sink, and a scratch `AIEngine caster(DefaultProfile,0)` + `GameEngine`). Entries that come back Invalid are dropped, and the survivors keep their full-menu `menu_rank`. The filter is applied ONLY where `g_play_upkeep_response_chooser` is set: RunUpkeepResponses (the first offer plus each re-collect) and GameEngine.cpp's declared-attack window. The scenario `expect_upkeep_menu` path applies it under HumanPlayActive.
   NOT YET VERIFIED. On the stale binary `build/scratch/cantrips-hpfix/mtg.mid`, Bolt was still offered at seed 97250001 `--choices 1`, and gdb showed the trial never ran. Cause: stale objects (see "Build trap"). After the clean rebuild, re-check it.
2. **Phantom Manamorphose colour prompts (CONFIRMED).** Root cause, confirmed with gdb: `linepay::CastPost -> LinePayDemandWalk -> LinePayWalkRest -> SeqWalkFixedOrderImpl -> ApplyRitualFloat -> AddAnyCombinationRitualMana`. That is a scratch payment walk inside the real ApplyPlan, and it called the live `g_play_etb_color_chooser` (an instrumented build printed spec=0 real=1 with an empty stack and Manamorphose #34 still in hand).
   Fix: `const RevealLogPause quiet;` at the top of `LinePayWalkRest` and `LinePayWalkStated` (src/ai/TurnSolver.cpp). It is inert in autonomous play because no hooks are installed. The temporary MTG_TMP_MMDBG print was removed, and ManaPayment.cpp is unmodified. NOT YET VERIFIED.
3. **{U} paid from an {R}-only pool (NOT a payment bug; display).** MTG_PREPAY_WILD_DEFER (SpellEffects.h ~2023) keeps the unit behind a generic pip re-assignable. Guttersnipe's generic pip took a {U}, so Brainstorm takes that {U} back and the generic moves to the floating {R} (CR 106.1b, a legal assignment). The menu already offered Brainstorm consistently, and flag 1's trial (the real payer) will keep offering it.
   Fix: the board JSON (src/main.cpp, after `wild_c`) emits `"floating_reassignable": {"U":1}` from `PrepayWildTrueLoad(s,0,rec)`, capped at the float total. NOT YET VERIFIED. I believe the field lands inside `me`; the test assumes `d['me']['floating_reassignable']`, so check that.
4. **`{G/P}` label (cosmetic).** TurnSolver.cpp ~167423 now builds the label from the printed cost's `phyrexian_color[]` (Pod: `pod_activation_cost`). NOT YET VERIFIED. Check with `--validate-line` on a Probe line (expect "Gitaxian Probe {U/P}").

Tests were added to test/cantrips_protocol_check.py: cases `unpayable`, `manamorphose`, `reassign` (run as `--case <name> --bin <mtg>`). Two of them rest on guesses that need checking: (a) the prefix `[1,0,2,1,0]` of seed 97250001 opens a main-window upkeep_priority; (b) in `manamorphose`, answering 0 in non-colour frames walks through to the real prompts. Adjust them if the real frames differ. Also run test/upkeep_priority_protocol_check.py, which must still pass with the scenario filter.
The claude-play skill got an `upkeep_priority` paragraph (.claude/skills/claude-play.md). Correct it if verification contradicts it.

## Build trap (important)
The first build started before my header edits, and ninja treated objects that finished compiling after the edit as up to date. So `build/Release/mtg` (05:59) has a STALE inline RunUpkeepResponses. I touched UpkeepPriority.h, GameEngine.cpp, main.cpp, TurnSolver.cpp and ManaPayment.cpp at 06:31:51, so a full recompile is forced.

## Running jobs (my own; the new agent may keep or kill them)
- **build2:** `flock .../claude-build.lock env MTG_BUILD_JOBS=4 ./build.sh` in the worktree. Log: `build/scratch/cantrips-hpfix/build2.log` (empty while waiting on the lock). Marker: `build2.DONE` (`rc=N`). It runs after the touch, so it should recompile everything that includes UpkeepPriority.h. If its log shows only a few steps, touch the headers again and rebuild.
- **BEFORE batch:** `box_lane --slots 2 --cap-gb 4 -- build/scratch/cantrips-hpfix/mtg.before --batch build/scratch/cantrips-hpfix/manifest.json --threads 2`. Output: `before.out` / `before.err`. Marker: `before.DONE`.
  The manifest has cantrips d5 b20 x20 at seed 97300001, firebreathing d5 b20 x10 at 97300101, and hinata d5 b30 x10 at 97300201, all `ignore_play_profile`. The pre-reboot run had already given hinata `digest=860bce97bfa18838 avg=5.5000`.
- `mtg.before` is a copy of the land2 Release binary (byte-identical to the sweep snapshot build/scratch/cantrips-land2/d8/mtg). `mtg.mid` is the stale intermediate build. Ignore it.

## Remaining, in order
1. Wait for build2.DONE, and confirm a large recompile happened in build2.log.
2. Re-run the repros with the new binary, from the worktree, using `--profile decks/Cantrips/Cantrips.profile.json --claude-play --max-turns 8 --reveal 6`:
   - flag 1: seed 97250001 gi0 `--choices 1` (menu shows pass only), `1,1,0`, and the main-window repro.
   - flag 2: seed 97250007 gi6 with P from the ledger. The decision at P must not be choose_color, and there must be exactly one colour pair, at the real resolution.
   - flag 3: seed 97250006 gi5, prefix from the ledger. Decision 38 should show floating_reassignable and offer Brainstorm.
   - flag 4: the validate-line label.
   Helper: `build/scratch/cantrips-hpfix/tools/dec.py` pretty-prints one decision (pipe stdout in).
3. Run `test/cantrips_protocol_check.py --bin build/Release/mtg --case unpayable|manamorphose|reassign` and `test/upkeep_priority_protocol_check.py --bin build/Release/mtg`. If an existing case such as `priority` / `full-prefix` / `validation` is cheap, run it too.
4. Byte identity: run the AFTER batch on the same manifest with the new binary (box_lane, 2 threads). Every job's digest/avg must equal before.out.
5. Firebreathing references use upkeep_priority (references/Firebreathing/*.json chose spells and Bauble activations). Replay them with `test/viewer_protocol_check.py`, restricted to Firebreathing if the script allows it, to confirm the filter does not break intent replay. Do not modify references.
6. Amend or add a commit, push the wip branch, and send the final report to the coordinator.

## Update: BEFORE batch finished (rc=0), so the byte-identity baseline is ready
`build/scratch/cantrips-hpfix/before.out`:
- hinata_d5_b30: played=10 avg=5.5000 digest=860bce97bfa18838. This matches the pre-reboot run.
- cantrips_d5_b20: played=20 avg=5.1500 digest=d8cc342f1a017c24. Expect about 3,200 CPU-s; 1,990 s of it is bottoming.
- firebreathing_d5_b20: played=10 avg=6.2000 digest=aa9785c149ad1a79

The AFTER run must reproduce all three digests. With 2 threads, the Cantrips job takes about 27 min of wall time.

## Update: build2 finished (rc=0, 12 steps, no errors)
It recompiled AIEngine.cpp, GameEngine.cpp, ManaPayment.cpp, main.cpp, TurnSolver.cpp and ExhaustiveKeep.cpp. Those are every TU that includes UpkeepPriority.h, plus the edited sources. So `build/Release/mtg` now contains all of commit 3d8b79382. Steps 1 and the build half of "Remaining" are done; start at step 2 (repros).

## DONE (2026-12-27 ~09:30 UTC, second agent)
All remaining steps completed on build2 (all four UpkeepPriority.h includers recompiled; binary snapshot
`build/scratch/cantrips-hpfix/mtg.after`). Byte identity: AFTER digests equal BEFORE on all three jobs. Repros:
flags 1-4 verified. Protocol checks: unpayable (rewritten against real frames: `[1,0,2,1,0]` is Portent's reorder,
the main window is `[1,0,2,1,0,3]`), manamorphose, reassign, priority, validation, and
upkeep_priority_protocol_check all PASS. Firebreathing refs: identical classification on both binaries. The
ledger records the resolution (flags: 0 unresolved).
