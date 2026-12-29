# Active deck workflow: Codex continuation

Updated 2026-12-29 15:17 UTC. This is the current handoff; work is **not complete**.
The [original handoff](claude-to-codex-handoff-20261228.md) and the preserved
[full dated history](codex-active-state-history-20261229-1502.md) retain all prior
evidence and rulings. Historical PASS is never current-source PASS.

## Objective and ownership

Resume the same ACTIVE goal in thread `01a2be46-8058-7091-9a4a-e610d6d5c9d0`:
finish current-source PGO/final profiles/quality-cost/recovery/Codex-play/GT/viewer
and land Planeswalkers, Curses and Triple Triad. Cantrips/WildPair are already landed.
Then continue authorized Coin/bucket/keep work; Donate K17 requires all five landings,
repaired full order and USER acceptance. No early exhaustive keep/value generation.

ROOT alone owns global source integration, runtime releases and pushes.
`continuity_backup` is first same-Codex standby; `curses_resume` fallback/reviewer;
`triple_play_s10510003` owns Triple formal verification and scratch source proposals.
All four have active goals/timers/acknowledged backups. Standbys take over the SAME
objective only when ROOT ends/inactive; no simultaneous source/runtime owner.
The host schedule was tested and lacks repository access, so remains paused.
Only active-session timers/waiters/backup are verified; closed-host recovery is unavailable.
Keep the turn active through all dependent stages. Never end merely because a job started.

## Current sole owned build (ACTIVE)

W3 = `/workspaces/MagicDeckTester/.claude/worktrees/triple-dig-lazy-20261229-codex`.
Clean/pushed branch `codex/triple-dig-lazy-20261229`, HEAD
`fe42f900de762c10e683900067ed72f7737e2b07`, source
`b1540783e7d142b2ad1a3c38c81ec9b5973a4667`.
Current cpp SHA f5b7c9ccbc9301e5ad05a4c2388cfba3607308082ce52a4241e42f9d7b667dfd;
HeuristicArm.h d565fe3cdc3c928af10751bf871dcebf3aeb3cc6f0a2a97980f85dc6ed87ac3c;
bloodsun unit e101e32d9e624c5bc873d84fabcd4e8e82e966b088d72e937468fa9700b316fc.
Keep all W3/build inputs frozen while build is active.

Build directory `build/scratch/codex-triple-dig-pooled-arm-build-20261229/`:
proposal a15cf34b9f6d05d47ee8075e853b2d2149fb6ca9ba95188be838f7431ebaa08b,
965 inputs/four recipes independently rehashed by backup before ROOT release
094a90422dbdfa9d4d72c5326c71f28423ce973fd221c30e58b594c8029a0030.
Fresh21,178,812KiB; measured RAM-limited j2/CPU20,21/lane2×4=8GiB,
fresh14/floor6/owned swap0/host growth64MiB/R3 PSI/own-new-session-only guard.
Exact command, cwd W3:
`bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb 4 -- taskset -c 20,21 python3 -u /workspaces/MagicDeckTester/build/scratch/codex-triple-dig-pooled-arm-build-20261229/build.py`
Canonical inner `bash ./build.sh release -- --target mtg mtg-triple-dig-lazy-test mtg-triple-gi67-diagnostic mtg-test`.
Native42387, completioncell1876 actually yielded/wait-verified; ROOT sole native consumer.
Runner1688203/start20415189; ownedroot1688239/start20415717;
guard1688240/start20415717; actual GUARD.ARMED verified.
Backup file-only relay872 watches these exact identities/markers and global/PW.
At15:15 build203/486, mtg linked, full-unit TUs compiling; no abort/errors/engine execution.
The two large compiler jobs stayed under8GiB, then RSS fell substantially.
Collect actual DONE/build binaries, source/input stability and exact closure before edits.

**New next change, SCRATCH ONLY while build runs:** ROOT/Triple read
`scripts/verify_deck.py:571` gate_provider_policy: nonzero rc plus a [play] line can
return PASS. Triple prepared minimal condition fix (all rc!=0 => ERROR) and four passing
mocked tests, keeping BIN/command unchanged. Proposal
`codex-provider-policy-exit-fix-proposal-20261229/`, patchd6292a00f70874daabe35310176e3a1ddf8f835af29f81e7bc87cbc8de27ba09,
receipt3b21f801f585556c5050b4e99d51a4afecbd34d844fb0e9d982ef2554af73634;
ROOT and backup independently read/rehashed the full patch and tests; static PASS.
Apply only after current965-pin build
closes, then a NEW quick canonical incremental four-target build with updated script
pins (src tree remains b154 if no engine edit). Do not execute current prepared units
against changed script pins or falsely claim the gate's PASS proves native rc0.
ROOT also confirmed provider_audit.py ignores its native subprocess returncode;
the separate minimal fail-closed return2 fix and mocked tests at
test/test_provider_audit_exit.py are ROOT-read and independently static-reviewed.
Patchb3146b3e4758a164d10ad5fff39587d3d8d031d25eb86c37d45b7048feb3f393;
author receiptb43e3b08ad407c4f6595e95b56310faf3ea3085276121cc14fa212ebbb2e58f7;
backup review207fb0a7057188b591391c0719de64747abfa90bc2f1be95bc92490c041f6d55.
Four mocked cases reportedPASS. Integrate both verification-only Python fixes
after current build closure and before final-F/PGO; BIN/argv/manifest stay unchanged.

New construction-only future recipes are in
codex-triple-verification-fixes-build-20261229 (CONSTRUCTION c5531d9c0146c7faa0b809ba8b4e9cca2e118725d25a649ee131f71ff7c77d1f),
codex-triple-verified-source-unit{,-eager,-unsearched,-on,-full}-20261229,
and codex-triple-gi67-verified-source-20261229. They rebind build/unit paths and
explicitly require both new test inputs. No final source pins, releases or execution.

## Exact next stages

1. Close current build; review/apply the verification-script patch after independent
   review, commit clean, rebind a new incremental build as needed. No repeat full-test
   compilation should be needed for a Python-only fix; inspect actual build behavior.
2. Fresh canonical focused unit binary: full default suite, separate PB_LAZY_DIG=0,
   separate DIG_SEARCHED_CHOICE=0, explicit PB_LAZY_DIG=1; broad current mtg-test.
   All five processes are prepared only in
   `codex-triple-dig-pooled-arm-unit{,-eager,-unsearched,-on,-full}-20261229/`.
   Their build pins must be rebound if the Python patch changes inputs.
   The unsearched filter is only Lazy dig rows*, excluding old live Canopy fixture.
3. One bounded fresh-AI diagnostic seed23261297/gi67/T8/d5b20/defaultTwoDrop,
   CPU20/cap8/fresh14/floor6, jemalloc+existing print trace. Prepared
   `codex-triple-gi67-pooled-arm-20261229/` requires all five closed unit processes;
   unactivated, no engine yet. Preserve complete actual memory/result/closure.
4. Accepted final-F -> NEW ordinary source-bootstrap `./build.sh pgo`, no args/resume.
   NEW no-argument preview must match actual complete canonical training inventory;
   never substitute historical424jobs/11068games. Actual maximum-affinity training
   allocation is UNSET and needs ROOT fresh review; no32-worker memory-fit claim.
5. NEW serial canonical Stage4 Curses/Triple/PW, seeds20261229/30/31, full default
   1000/d5/b20 scoring/full diagnostics/static keep. Fresh whole stem assets; no H import.
   Maximum fresh affinity unless measured exception, explicit discard-ab-threads.
   Strict complete products/diagnostics, actual engine exe/argv/manifest/role evidence,
   exact closure and profile-only asset mutation. Terminal provider-policy probe uses
   same-source Release by current canonical script; observe and review it explicitly.
6. Adopt exactly the three reviewed profiles; SECOND ordinary final-profile PGO with
   fresh full assets/preview/complete training. Bootstrap adapter cannot become final.
7. ONE amended formal quality/cost pool, recovery, 24K5c2/deck, Codex-play/viewer,
   order/unpruned/miner/discard, GT/all-tier membership and landing. Every searched
   slower case gets b80/b320/d8b0 recovery; every deck net<=0, no cross-deck offset.
   Same-pool canonicalcost-only <=.65Hinata gate remains. No automatic order disabling.

## Reviewed preparation (UNACTIVATED)

Bootstrap revision2 `codex-w3-source-bootstrap-pgo-revision2-proposal-20261229/`
PREPARATION01003789ab13c05de4eef4751a9e8ac326e538a03e33122f7c53c688f6753959:
22 artifacts; ROOT and Triple independently reviewed/rehashed. Complete prepared
AND actual compiled dependency sources are physically resolved/hashed, emitted and
merged into flat training_inputs.17 engine-free synthetic cases/11 ASTs reportedPASS.
Original17 artifacts unchanged; protected1669191 added. Old a75 provisional pins
are intentionally ineligible, never relabel them. Final-F acceptance/capture/config/
allocation/watchers/release still required. ROOT runtime construction
`codex-w3-source-bootstrap-pgo-20261229/CONSTRUCTION.json`
109bc61dbb3b1cf2b8676a93d35705a9ed10eb43da9eb30320a745f7e939398a copies10 reviewed
runtime recipes exactly; all final inputs/activation/preview remain ABSENT.

Stage4 interface `codex-w3-stage4-proposal-20261229/INTERFACE.md`
e2c32deb9a2db0d171604c4802932307260f8747e48cc1de4b59955f5f5db47f,
receipt7222b2183b8b715c41a5cba75a2038d1c9e95b679b81ccb92ebe26b4ee323dc9.
Triple prepares new guarded implementation; no staging/runtime. Existing inspector
alone leaves per-game diagnostics NotAssessed; strict validator is required.

ONEpool amendment design `codex-lazyrepair-formal-pool-amendment-20261229/`
receipt3f85f9a59583499958bc4e15add9d00355897a79041e8c3146ae70990ecc8f04:
reuse shipping400ON each PW/Curses/Triple/FiveColour, add1600OFF under lazyrepair_.
Six disjoint exhaustive ownership components; pair ledger cross-reads ON without
owning/duplicating it.11212jobs/11650games =11200quality+450cost,1600pairs.
**Correction:** original design mistakenly named FiveColour d5; its enabled value
sidecar actually ships d7/b40. ROOT independently read sidecar/resolver and approved
preserving ALL sidecars/omitted depth/exact existing jobs at actual d7/b40. No settings
change. Curses implements new scratch helpers/reporter/six-prefix verifier with
small meaningful engine-free fixtures; real preparation/manifest/runtime remain HOLD.
Keep original design and its correction. Do not omit control or force depth5.

## Preserved results and limits

W3 initial repair a75/source0d6c built PASS; focused units default168/14069,
eager5/1287, unsearched4/4185; first patched gi67 closedPASS/T7, peak7,314,500KiB,
closure17a30057ecae49dab73e9e3d02386c40fb267346736aa0e7e61ae70ed4eaa3ab.
Long-name source16/fresh30/copy16 refusal motivated exact-shell follow-up b6.
Old a75 source/binaries preserved before overwrite in
`codex-triple-a75-source-binaries-preservation-20261229/`, receipt3dfcaa9768363f938b10f607203349d957df928265fc27c3a1b5b7000d454b95.

b6/sourcee48e build was explicitly superseded by ROOT at110/466 because required
new per-job slot changes the full-unit PCH. Partial, NOTPASS; no engine/unit ran.
`codex-triple-dig-exact-shell-build-20261229/ROOT-CLOSURE.json`
8dfe794b242e7c20f4a8fe0a062026cbfea61aa9e8d2e99727ff6d3d35024779:
DONEbuild125/ownedcommand-15, all3IDs absent; protectedPW/viewer survived unchanged.
Actual linked partial mtg copied in partial-preserved/, SHA09eb2e2b7a7fe6dddfba3aa91cf169002e1e6a9ab0acfe87ba37f31c276113c6.

Exact-shell static review plus appended capacity-price oracles PASS conditionally;
pooled slot/name/reader patch c3dcb500… +unit304c74c2… independent static receipt
e054cd9e1aff8f202d7caed4c341753f4fe6cb4463c1dc24706aea89fb5bb45f.
Actual current-source tests/gi67 still pending. Stored optionB charges physical rows/
metadata and may change admission/units/play; never claim gameplay neutrality.
Preserve exact candidates/order/groups/full-view/copy capacities; no cap/prune/mana
branch/order-disable workaround. Old source4e60 W/r4/H/S/P2 remain historical only.

## Protected inherited work and PRIMARY

USER PW controller738193/start10128183 is protected, no signal/restart/retune.
Old scoring child738218/start10128340 ended naturally13:31; current evidence child
1669191/start19945512, exact400game discard manifest, threads1, still live.
`build/scratch/claude-planeswalkers/stage4.done` absent last audit. Old source Release,
not current final-baseline credit. Keep original affinity0–19/cap18/admit25 unchanged.

Viewer749450/start10229910 remains PRIMARY; never restart/reload unfinished game.
Client SHA b204f6e6ec05a5da74c306a412bdf3cbb2f63e4ff5bf94234cf363d0022c4901.
Ordinary plans cast+resolve one spell at a time; required choices remain. No automatic
self-response dialogs. Upkeep default off; deck opt-in uses board plans. Exact current
opponent_stack_pending serializer hunk is in W3. Future explicit in-response belongs
with1v1 control work, not ordinary goldfish planning. No outstanding viewer fix known.

PRIMARY branch primary/phase-1-2-20261228, last pushede4475e844b to existing
origin/wip/cantrips-ckpt-20261228. Root owns push. Preserve user test/ref_bench.json
SHA c3881193ecb4f7d70ab178b974dcd797c24064254fac0d4a05f1ca8b28403ebb,
untracked build.lock/run4.pid/decks/Curses/decks/Planeswalkers. Never stage userfiles.
New/modified references must be committed+pushed immediately; PRIMARY scanner --fetch
native83546 collected0 around14:52, all references protected on origin/autosave.
Triple-owned tracked docs/design/triple-codex-play-s10510003-20261229.md handoff
delta was ROOT-read and checkpointed/pushed in e4475e844b.

## Timers and continuity

ROOT1526885/start16718807:15:03:32 fire audited15:03:50; ACTIVE goal/all4 agents/
all9 exact identities live, buildRSS2,612,184KiB/free19,099,196KiB/owned swap0,
oldPW evidence CPU555023ticks advancing, stage4.done absent. Next15:33:32,
separate2h16:33:32.
Backup1477214/start15462477:15:04:11 ownership AND independent2h fired/audited
15:04:20; all4running/currentexactIDs live. Next15:24:11, separate2h17:04:11.
Curses1316224/start14370717:15:02:15 owner audited15:02:49; next15:22:15.
Independent2h14:59:41 audited15:00:17, next16:59:41. Triple timercell3 acknowledged live.
Audit every fire: active goal/all owners/exact PID+start identities, real progress/
resources/markers, inheritedPW/viewer and source ownership; record audit, advance
finished next stage. Keep build completioncell1876 and backuprelay872 alive.
Never call a running process, prepared proposal, parsed output or handoff completion.
