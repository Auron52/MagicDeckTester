# Cantrips bucket bounded correctness repair — 2026-12-22

Owner: Codex `/root/cantrips_bucket_correctness`; same-type backup: parent
`/root`, explicit access/takeover ACK received. Goal `01a29e11-6488-7681-ac95-f52a268b110a`.

Objective: repair physical one-card discard retention and target-aware legacy /
blind Portent menus, with focused regressions and immutable followup exports.
The strict three-mana floor and original four-assertion Ring regression stay
unchanged and remain an open quality issue.

Stage: regressions added; queued old-source focused target build. Base HEAD `db8e35bacb22f32f6b6ce15e8f4492a981a9c855`;
tested code base `d866c51d095f6a9a5d049df96076d27bf327f702`.

Continuity: active-turn 25-minute notifier cell `3` armed and observed running.
Host-termination wakeup is unavailable; parent remains active and owns takeover.
Old-source build command: `bash scripts/box_lane.sh --slots 2 --cap-gb 3 -- env
MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg-cantrips-test`; PID `129312`,
PTY session `34213`, log `build/scratch/cantrips-correctness-repair/old-build.log`.
Completion observer and separate two-hour status notifier cell `23` verified.
Initial default-cap unstarted queue PID `128669` was retired (rc130, empty log)
before any compiler launched, to lower admission from 14 to 8 GiB; old observer
cell `16` saw termination. Builds use `./build.sh` and small lane <=2 slots,
compile jobs <=2. No server, PGO training, or large measurement is authorized here.

Owned files: private `src/ai/DecisionProviders.cpp`, Portent block in
`src/ai/TurnSolver.cpp`, `src/ai/AIEngine.cpp`, focused Cantrips unit tests, this
handoff and followup receipt. Other agent owns separate TurnSolver/ManaOracle
validation exception/RAII edits. Parent owns PRIMARY, frozen studies, integration,
all cards/defaults/decks/scripts/profile/matrix/GT and existing exports.

Completed evidence: read review doc, CLAUDE and applicable authoritative skills;
confirmed source defects and M3 mixed materialized/lazy invariant. No new test
results yet. Tests added cover staged/large physical hands, physical-index
legality and next-shed recomputation, same-menu vector/sequence Portent ordinal
bindings and all opponent outcomes, and the actual blind chooser's counted /
resolved library for both controllers and explicit-target override. Sanctioned
test seam adds direct access to the private blind chooser.

Next action: add focused cleanup/staged/large-hand and same-menu self/opponent
Portent vector/sequence regressions; show failures against old code, then make
separate cleanup and Portent behavior commits and verify exact binary pins.
