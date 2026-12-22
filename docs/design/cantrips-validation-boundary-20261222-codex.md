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
