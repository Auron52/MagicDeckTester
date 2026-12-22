# Cantrips bucket bounded correctness repair — 2026-12-22

Owner: Codex `/root/cantrips_bucket_correctness`; same-type backup: parent
`/root`, explicit access/takeover ACK received. Goal `01a29e11-6488-7681-ac95-f52a268b110a`.

Objective: repair physical one-card discard retention and target-aware legacy /
blind Portent menus, with focused regressions and immutable followup exports.
The strict three-mana floor and original four-assertion Ring regression stay
unchanged and remain an open quality issue.

Stage: DELIVERED; bounded correctness repairs verified/exported/pushed. CPP/test
ownership released to ROOT; one open Ring quality regression remains excluded.
Base HEAD `db8e35bacb22f32f6b6ce15e8f4492a981a9c855`;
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
confirmed source defects and M3 mixed materialized/lazy invariant. Tests cover staged/large physical hands, physical-index
legality and next-shed recomputation, same-menu vector/sequence Portent ordinal
bindings and all opponent outcomes, and the actual blind chooser's counted /
resolved library for both controllers and explicit-target override. Sanctioned
test seam adds direct access to the private blind chooser.

Old-source focused build normal0. Immutable binary
`build/scratch/cantrips-correctness-repair/mtg-cantrips-test.old-source`, SHA256
`b7735d8cbb8ee0bc0a3799891fecc2350e991df856ab0905818ed79fb68712b8`.
Run with `MTG_SEARCH_BLIND_UNKNOWN=1 MTG_SEARCH_BLIND_SALT=0 MTG_BLIND_TRACE=1`
and `--test-case='Cantrips repair:*'`: normal1, 3 cases / 684 assertions / 33
failures, all intended. Staged/large cleanup selects Island; narrowed legacy
opponent orders1 (expected6); blind chooser traces count2, looks at own601
(expected target701/count7). Logs and exact test patch preserved under the same
scratch directory, `old-failures.log/.rc`, `old-source-regressions.patch`.

Cleanup behavior commit `a0de970b8`, source tree
`426fe42d9be73dcc31bf8bbbb6b295fad57a0408`: physical eligible count minus one.
Its commit contains only the cleanup test; remaining Portent tests / seam are
still uncommitted in working tree. Intermediate focused target build PID
`131993`, session `15519`, log `cleanup-build.log`, completion + separate two-hour
status notifier cell `41` verified. Build command is the same cap3 lane2 command
above. No source/header edits during this build; handoff-only update is safe.

Cleanup intermediate build normal0, focused cleanup check normal0 / 1 case /
204 assertions PASS. Immutable `mtg-cantrips-test.cleanup` SHA256
`c924e97ced50f07f5b8c9231aea8f861679bd9dfeb205c4b253439b50450335f`;
source `426fe42d9be73dcc31bf8bbbb6b295fad57a0408`, tests
`d7e82867767e9c99a979b4ecf215a6aca0053f28` (the working Portent regressions remain
in this intermediate binary, intentionally not run as a passing claim).

Portent behavior commit `48c9c3c6f`: target-scoped provider queries in legacy
fan, whole M3 block materialized whenever either owner scope can use keep/shuffle
pairs, and blind count uses controller / relative target / explicit Player target
with RAII owner/draw restoration. Remaining regression tests and seam committed.
Final build command: cap3 lane2 as above, targets `mtg-cantrips-test mtg`; PID
`134350`, session `73492`, log `final-build.log`, completion + separate two-hour
observer cell `58` verified; distinct recurring two-hour notifier cell `79`
also armed and verified. Source and headers frozen through this build.
25-minute status timer cell `3` fired at about 14:30 UTC; owner checked active
goal, tracked handoff, build PID and compiler CPU/RSS. AIEngine compiled; remaining
TurnSolver compiler was active at about 3.7 GiB RSS. Parent backup ACK remains in
force; no takeover or duplicate run needed.

## Final bounded verification and immutable followups

Source/test commit `48c9c3c6fcd95811da77828747d76414c1138e56`;
source `b71da0048de8a80ef2363bb302980c5caefc681e`, tests
`d7e82867767e9c99a979b4ecf215a6aca0053f28`. Final build normal0; completion
observer `58` fired and distinct two-hour notifier `79` retired after completion.
Verification PID `139725`, session `79497`, observer `82` all ended normally0;
it was a short run. Exact argv, env, log hashes and normal rc are recorded in
`verification-receipt.json` under the immutable export directory below.

| Check | Result |
| --- | --- |
| New repair cases | 3 cases / 792 assertions PASS; four actual blind traces count7 |
| Focused `Cantrips buckets:*` literal filter | 12 cases / 1,574 assertions PASS; all remaining bucket/menu cases also covered by full run |
| Full flags0 baseline | 60 cases / 97,614 assertions PASS |
| Full default | 59/60 cases PASS; 97,502/97,506 assertions PASS; original Ring case / four failures |
| Dedicated CSV0/1 restoration | 1 case / 23 assertions PASS |
| Human menus + repair cases | 6 cases / 769 assertions PASS |
| Unpruned menus + repair cases | 6 cases / 1,225 assertions PASS |

Original Ring test body remains byte-identical to d866; SHA256
`b283307925a647287403ed2000178a25780636224271d10de894d1f35393d323`.
Default failures are exactly `OpponentHasLost(native)`, `OpponentHasLost(rollout)`
and the two `spells_cast_this_turn==2` assertions at original lines685/687.
No lethal override or baseline pin was added. Status is
`COMPLETE_WITH_ONE_OPEN_QUALITY_REGRESSION`, `all_checks_passed=false`,
`bounded_correctness_checks_passed=true`. This is not adoption or a quality A/B.

Immutable followups:
`/workspaces/MagicDeckTester/build/scratch/cantrips-bucket-prototype/followup-correctness-20261222/`.

* `cleanup-followup.patch`: db8e -> a0de, SHA256 `c261e436debf180411d9f6db14f4a57d92c972c49166240600d61535783be74b`.
* `portent-followup.patch`: a0de -> 48c9, SHA256 `d71b2065701157dc4b13489b26ed024a62f0d8a9c402961f47ea448bc876b214`.
* `combined-followup.patch`: db8e -> 48c9, SHA256 `eefd5838aec4d9f85e369a8f90a2f76997152d8d1a43736cb9a80e07170280c2`.
* Unit SHA256 `5ca080c2cec683f2aaf7b4d3b3e94c7ee4d9d8beab184634590000f24f7d9a67`.
* CLI SHA256 `14777e71941b0237c753ed489733924119efac8628b861965ff0010b56b87ab4`.

`integration-preview.json` verifies separate sequential and combined patches at
db8e, plus combined at d866, each matching the exact tested source/test trees.
Export normal0. Original prototype mechanical/policy/combined patches, receipts
and binaries remain immutable. Local detailed logs / intermediate binaries remain
under this worktree's `build/scratch/cantrips-correctness-repair/`. Root's all-223
reference-safety receipt is the accepted current scan; no reference work occurred
here and no duplicate global scanner was launched.

Private push normal0: documentary HEAD
`9de42a99de78f15d739ae75c09d4f1a1d0876238` (exact source/test above).
Windows run [51086039325](https://github.com/Auron52/MagicDeckTester/actions/runs/51086039325)
was pending for that head at delivery; no Windows PASS claimed. ROOT explicitly
took over the actual `gh run watch --interval60` process, session `10865`,
completion observer `584` and distinct two-hour notifier `585` verified (due
16:45 UTC). ROOT owns CI and continuation; child has no CI watcher to disappear
on closure. Local owner timer `3` will be retired when this bounded goal closes.

No remaining work belongs to this bounded owner. Parent owns the Windows result,
pending strict floor question, full convergence / studies / integration / next
pruning experiment. Source/test ownership is released; do not resume this owner
or any completed prototype/review owner for those new tasks.
