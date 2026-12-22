# Cantrips validation boundary follow-up (Codex)

Objective: contain human main-priority boundaries inside copied-state validation, restore scratch global state on every exit, and verify real CLI validation preserves the original pending main frame and actual commitment.

Owner `/root/cantrips_validation_repair`; same-type backup `/root` ACKed repository/tool access. Concrete goal thread `01a29dff-1f86-72f0-8e7b-38b216266880` ACTIVE. Private branch `codex/cantrips-priority-replay-20261222`, base `2855fec9d2811ace41efde49b77f12bce3758401` (source `c8e2f7e0c8f619c405a4c42d3e8b5e8bcd0f26c9`, test `e0cf2b7172a3f21aae8f7817e3542221b322dc54`). First-human repair `3f3fa8d88` and root driver `35a60aee2` remain separate.

Stage: instructions and source review. Status timer functions cell5 is verified running every25min during active turn. Closed-host continuation is unavailable; keep active through completion. Long build/test will receive PID completion observer and separate recurring2h status timer. No owned process yet.

Authorized edits: private `src/ai/TurnSolver.cpp`, `src/ai/ManaOracle.cpp`, focused `test/` and this handoff only. Root owns PRIMARY source/runtime, prototype provider hooks, scripts/cards/defaults/deck/profile/matrix/GT and references; no edits there, no viewer launch or PGO. Build through `./build.sh` with <=2jobs and small lane <=2slots/job; audits occupy other lane slots.

Approved sequence: CheckLine plan_pays catches only HumanMainPriorityBoundary and returns advisory false (never an acceptance filter); EngineApply RAII restores cast/activation sinks, route tape, sweep sink/target and debug-counter increment; AuditLine catches only HumanMainPriorityBoundary across diagnostic work and returns fresh partial `requires actual priority decisions` without certificates/deeper trials; CLI single-prefix and authored two-spell validations return validation blocks, preserve original frame/state/choices, and allow later actual chosen commit. Run7existing CLIgroups plus new validation, focused human/Cantrips and triadpreview. Export separate follow-up behavior commit/patch plus exact source/test/binary/card pins.

Repro already preserved under `build/scratch/cantrips-viewer-miss-triage/validation-before-argv.json` and `before-full-prefix.log`: full60Cantrips seed96930001 gi0 prefix1,0,1,0,-1,0. Prior diagnostic handoff in PRIMARY `docs/design/cantrips-viewer-miss-triage-20261222-codex.md` (feca41c79) is authoritative historical evidence. All223trees reference safety scanner passed at13:39UTC; root authorized reuse unless newreference events.

Next: inspect exact sites, implement narrow repair and CLI tests, build/tests in small lane, durable receipt, commit/export to root.

## Implementation and build launched

Private edits now contain the advisory CheckLine boundary catch, EngineApply RAII, and fresh AuditLine partial on the expected boundary. Focused human unit checks repeated partial audits preserve external cast/activation sinks, tape, sweep sink/target, hooks and root state. CLI test exercises stateless both lines, repeated interactive both lines on the same parked child, original-frame equality, then actual original Island/Bolt commitment.

Build `bash scripts/box_lane.sh --slots 2 --cap-gb 5 -- env MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg mtg-cantrips-test mtg-regression-test`, wrapper PID118903, lanePID118941, session40986. Scratch `build/scratch/cantrips-validation-boundary/build.log` and `build.rc`. Completion observer and separate2h status timer cell21 verified running, status cell5 remains active. Free memory13GiB before launch, nproc32; 2slots explicitly authorized beside root32worker study and other small audits.

Preserved baseline CLI958 regression `python3 test/cantrips_protocol_check.py --case validation --bin /workspaces/MagicDeckTester/build/scratch/cantrips-viewer-miss-triage/proposal-repair/mtg` fails rc1 as expected before any validation block (`validation-before.log/.rc`). Historical failing argv/logs in PRIMARY scratch remain untouched.

The dedicated separate2h timer is cell33 (verified running), independent of completion observer21 and ownership timer5. CLI success exit code is71; original leak exits70 with targetframe6. Both exact authored single-spell and original authored two-spell argv fail the preserved958 binary; second output `validation-before-authored.log/.rc` preserves that additional negative control. No behavior commit has been made pending current-source build/tests.

Verification dependency chain is armed: wrapper PID124928/session31098, child124932, command `bash build/scratch/cantrips-validation-boundary/verify.sh` (script preserves exact test argv). It waits specifically for buildPID118903, requires build.rc0, then obtains lane2 and runs all8CLIgroups, all3Cantrips human cases, debug-enabled validation case, full focused autonomous Cantrips suite, all native-human-priority Triad cases, and autonomous full mana-oracle source tests. Logs: `verify.log/.rc`, `protocol.log`, `human-unit.log`, `human-debug-unit.log`, `cantrips-unit.log`, `triad-human-unit.log`, `oracle-unit.log`. Completion observer41 and separate2h timer42 verified running; no test has started before the build finishes.

## Build complete; verification active

Build wrapper118903/session40986 finished0; all40tasks completed, including current source, Cantrips test and regression/Triad target. Observer21 completed; separate build timer33 retired. Ownership timer5 fired at25min: owner active, root backup ACK valid, objective active, no takeover. At the size check goal reported154,548tokens, below250K trigger.

Immutable rebuilt CLI copied to `build/scratch/cantrips-validation-boundary/proposal-repair/mtg` with its cards.json. Verification wrapper124928 remains active under completion41/separate2h42, starting after successful build. No edits were made during/after link.

## Serial verification rescheduled without cancelling work

Original wrapper124928/session31098 was never admitted: lane had root correctness build129314 using2slots plus live audit1, leaving only1free. No test/engine child existed. Root ACKed serial1slot/cap3 as appropriate. Terminated only queued admission124932; original wrapper ended143, preserved in `verify.log/.rc` (not a test result); observer41 ended and timer42 retired.

Replacement wrapper130747/session13797 command `bash build/scratch/cantrips-validation-boundary/verify-one-slot.sh` runs the SAME six verification commands from `verify.sh` through lane1/cap3. Final wrapper outputs are `verify-one-slot.log/.rc`; individual protocol/unit logs unchanged. Completion observer56 and independent recurring2h timer57 verified running. Current CLI52d5 and all source/test bytes unchanged. Root separately reports first-repair-only40game forward viewer audit normalrc0/oracleclean/all10types; that does not certify this validation follow-up or prototype integration.

## Rebuilt verification results and extra broader finding

Current52d5CLI all8protocolgroups PASS (`protocol.log`): old7 plus newvalidation, including explicit single and two-spell stateless routes, both repeated twice on one parked interactive child with complete original-frame equality, then actual originalIsland/Bolt commitment. HumanCantrips3/3cases239/239assertions PASS; debug-enabled validation1/1case71/71assertions PASS; focused autonomousCantrips42/42cases94,892/94,892assertions PASS.

Broad extra native-human-priority selection4cases: 3pass, only the broader test `incomplete menu proofs preserve proposals without escaping into real play` has two `CHECK(bolt_first)` failures at test_triad_permissions.cpp3070, bothkaroo shapes. This extra test calls EnumerateMainPlans rather than the modified CheckLine/AuditLine paths. Failure log preserved in `triad-human-unit.log`, original serialchain finalrc1; not claimed PASS. Root informed and asked to route/establish exact baseline; no unrelated enum fix authorized here. All required quiet-preview/queued-suffix/actual-host cases pass in thisselection; exact scoped triadpreview is being run separately.

Original unstarted2slotqueue ended143 (not a test). Final1slotserialchain wrapper130747/session13797 finished1 at the extraTriad case; observer56 completed, timer57 retired. Separate short autonomous mana-oracle run session20612 finished0: all72cases68,820/68,820assertions PASS (`oracle-unit.log/.rc`), preserving root70e3livefixture. No engine/build/test process from these settled wrappers remains. Ownership timer5 remains active.

Scoped required Triad quiet-preview/queued-suffix/actual-host3/3cases178/178assertions PASS (`triad-preview-unit.log/.rc`, short run exited0). The broader incomplete-menu bolt_first failure is not attributed to a baseline yet; preserve this uncertainty until root provides evidence, and do not change that test or enum source as part of this repair. All required scoped validation gates pass.

## Settled bounded validation repair and exact baseline attribution

Behavior commit `a09c4aabb0bf78bdaadcf6c79933c963775b668a` contains only4ownedfiles. Source tree `39151008149b3564bbc0c9bde3db7bec66196bbe`; test tree `68b3d20d5d13887f40032c10144822b6ad83ff73`. Explicit base2855 sourcec8e2/teste0cf unchanged; firsthuman repair3f3 and rootdriver35a remain separate. Export `build/scratch/cantrips-validation-boundary/validation-followup.diff` SHA256`cfb3aa46792e33ef5e5981e14fe967d24e0aa8c41b3edbf8a0a489e2028bdf94` is source/test-only relative2855. Immutable CLI SHA256`52d5d1fa2759c080660f98a162870a2d3d9e0766ed7f5e9107d960d598f59daf`.

Root supplied exact pre-repair regression binary in disposition-labels private tree, sourcee3a012/testc6bdf, binarySHA256`00661f9a7339a7806a5b2640afe5272e17ea3dff844d38334b338b050d750407`; this agent reverified all3pins. Running ONLY MTG_HUMAN_PLAY=1 `--test-case='native human priority: incomplete menu proofs*'` from that tree in lane1/cap3 reproduces exactly the same2bolt_first=false failures at3070:1case59/61assertions, rc1. Preserved `triad-incomplete-baseline.log/.rc` establishes the extra failure already exists before this validation repair and before3f3. Root owns its independent diagnosis; neither assertion nor enumeration code was changed. Broad4case selection remains FAIL, never relabelled PASS.

All scoped gates pass: CLI8groups; humanCantrips3cases239assertions; debugvalidation1case71assertions; autonomousCantrips42cases94,892assertions; requiredTriad3cases178assertions; autonomousmanaoracle72cases68,820assertions. No full regression tier/new40gameaudit/PGO/viewerlaunch. Exact commands, source/test/blob/card/default/deck/unitbinary/export/log hashes are in tracked `docs/design/cantrips-validation-boundary-20261222-codex-receipt.json` (scratch copy `validation-followup-receipt.json`).

Every owned build/test/queue process is ended. Parent expressly owns newWindowsCIwatch after privatebranchpush and integration/broaderCantripsconvergence. Parent authorized reuse of all223-worktree referencesafetyrc0; task had no reference writes/events, PRIMARY reference status is clean. Active-turn ownershiptimer5 will be retired after delivery; no closed-host continuation is claimed. Bounded goal may be completed once receipt/export/privatepush are delivered; this does not complete root's broader goal or mark the deckPASS.
