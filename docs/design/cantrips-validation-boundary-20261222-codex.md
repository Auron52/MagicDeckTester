# Cantrips validation boundary follow-up (Codex)

Objective: contain human main-priority boundaries inside copied-state validation, restore scratch global state on every exit, and verify real CLI validation preserves the original pending main frame and actual commitment.

Owner `/root/cantrips_validation_repair`; same-type backup `/root` ACKed repository/tool access. Concrete goal thread `01a29dff-1f86-72f0-8e7b-38b216266880` ACTIVE. Private branch `codex/cantrips-priority-replay-20261222`, base `2855fec9d2811ace41efde49b77f12bce3758401` (source `c8e2f7e0c8f619c405a4c42d3e8b5e8bcd0f26c9`, test `e0cf2b7172a3f21aae8f7817e3542221b322dc54`). First-human repair `3f3fa8d88` and root driver `35a60aee2` remain separate.

Stage: instructions and source review. Status timer functions cell5 is verified running every25min during active turn. Closed-host continuation is unavailable; keep active through completion. Long build/test will receive PID completion observer and separate recurring2h status timer. No owned process yet.

Authorized edits: private `src/ai/TurnSolver.cpp`, `src/ai/ManaOracle.cpp`, focused `test/` and this handoff only. Root owns PRIMARY source/runtime, prototype provider hooks, scripts/cards/defaults/deck/profile/matrix/GT and references; no edits there, no viewer launch or PGO. Build through `./build.sh` with <=2jobs and small lane <=2slots/job; audits occupy other lane slots.

Approved sequence: CheckLine plan_pays catches only HumanMainPriorityBoundary and returns advisory false (never an acceptance filter); EngineApply RAII restores cast/activation sinks, route tape, sweep sink/target and debug-counter increment; AuditLine catches only HumanMainPriorityBoundary across diagnostic work and returns fresh partial `requires actual priority decisions` without certificates/deeper trials; CLI single-prefix and authored two-spell validations return validation blocks, preserve original frame/state/choices, and allow later actual chosen commit. Run7existing CLIgroups plus new validation, focused human/Cantrips and triadpreview. Export separate follow-up behavior commit/patch plus exact source/test/binary/card pins.

Repro already preserved under `build/scratch/cantrips-viewer-miss-triage/validation-before-argv.json` and `before-full-prefix.log`: full60Cantrips seed96930001 gi0 prefix1,0,1,0,-1,0. Prior diagnostic handoff in PRIMARY `docs/design/cantrips-viewer-miss-triage-20261222-codex.md` (feca41c79) is authoritative historical evidence. All223trees reference safety scanner passed at13:39UTC; root authorized reuse unless newreference events.

Next: inspect exact sites, implement narrow repair and CLI tests, build/tests in small lane, durable receipt, commit/export to root.
