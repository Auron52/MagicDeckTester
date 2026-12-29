# Active deck workflow: Codex continuation

Updated 2026-12-29 15:57 UTC. This is the current handoff; work is **not complete**.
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

## Current source and completed builds; units next

W3 = `/workspaces/MagicDeckTester/.claude/worktrees/triple-dig-lazy-20261229-codex`.
Clean/pushed branch `codex/triple-dig-lazy-20261229`, HEAD
`cbdff374e55179cc3d7c7ca7d1c51e19bc072c1f`, source
`b1540783e7d142b2ad1a3c38c81ec9b5973a4667` unchanged from fe42.
Both reviewed Python native-exit fixes applied only after old build closure.
Eight actual W3 mocked tests PASS; PYTHON-TESTS receipt
`e55b2e005e735c474a596bb0f2be92b96aa016bba408659ebcb17d47f558f0b3`.
Commit modifies only scripts/provider_audit.py, scripts/verify_deck.py and their
new test/test_provider_audit_exit.py and test/test_verify_deck_provider_policy.py.
No card/engine change or formal adoption. Keep W3 frozen through current verification.

Original four-target build `codex-triple-dig-pooled-arm-build-20261229` closedPASS:
native42387/completioncell1876 actually collected0; command0/guard0/all3IDs absent.
ROOT-CLOSURE `fe4b47587c2e21a2f8aee23501ef439887575502c6435e4d966ec2a13c211326`:
965 inputs/four recipes rehashed,11494samples/peak8,086,980KiB/minfree13,310,988/
owned swap0; no engines/units executed. Historical fe42 HEAD; source b154.

NEW canonical five-target incremental build
`codex-triple-verification-fixes-build-20261229` is fully closedPASS:
`bash ./build.sh release -- --target mtg mtg-analyze mtg-triple-dig-lazy-test mtg-triple-gi67-diagnostic mtg-test`.
Proposal37cb8683c829fa39d436b30b18f643271e7989185cfb69e99cea44d63b02eb0c;
977 inputs/four recipes independently rehashed before ROOT release
c63ad38cce5135faee42607214484fb0981c6e579f6b4be39f9528cfce60f766.
Same measured RAM-limited j2/CPU20,21/lane2×4=8GiB/fresh14/floor6/R3 guard.
Native87318/completioncell1974 actually collected0; runner1701730/start20749437,
root1701765 and guard1701766/start20749961 now all absent; no session members.
ROOT-CLOSURE `1a31b6d422ea1b76f49f970c7c5d8b31f3feeffa0c156aa3d1e7b33e56cf820e`:
184samples/peak1,511,596KiB/minfree19,918,584/owned swap0; all977 inputs stable.
Five binaries published; four previous binaries unchanged. Release/analyze newly
built SHA3334440d20a2e5ec2de1b1df7b1ff515203fb02cb425d4af6502472ff29290e7.
No mtg/unit/diagnostic runtime yet. Native/cells above are CLOSED; do not consume again.

Five UNIT_ONLY proposals independently ACKed;982 inputs each:
`codex-triple-verified-source-unit{,-eager,-unsearched,-on,-full}-20261229`.
Default c4f9a37381bca85e8b004eb09a1cc2720dca38505c70592f71e7dc4a6f27cf34;
eagerf3263a18f93eeee8763bf952317931964ead6b3c83e501e68a831c477aff5552;
unsearchedb3540df8b81db23b6e2cdc61aba1dcd22a201e51be6b40997c788968b15a9939;
ON28f8043f5764b1855a4bb2548b732fe897aa2f72ddc90268bcd1f05456a4b5b5;
full23e100a54d710e09b7c25aa0e51bddf014134b9a0fea57f4b8ed6ba6cee5bb61.
Backup caught missing variant labels before execution; ROOT preserved originals,
corrected eager/unsearched/on and checked actual runner AST contracts (positive,
missing-ACK negative, wrong-variant negative) before final independent ACK.
Each CPU20/lane1/cap8/fresh14/floor6/soft2048; sanitized explicit arm only.

**Actual default unit FAILED; all dependent runtime HOLD for source diagnosis.**
ROOT release e43ada45bab3dac6df1ed465f6602466884a5257d4bbaff39c5e4e8ad420c1e8.
Native23259 actually collected1; engineexit1/supervisor125.169cases/161PASS/8FAIL;
13216assertions/19FAIL, all LazySubdecisionStorageMatchesForTest predicates.
ROOT-CLOSURE d3b734d54c6942a125054815266fbbabcb1090b549614f497398c3e9fae42760:
all982 inputs stable,7samples/peak79756KiB/minfree21339580/owned swap0/no resource
abort. Runner1703716/start20810792/root1703729/guard1703730/start20811278 all
verified absent. Preserve failure; no blind retry. Triple investigates read-only and
proposes NEW scratch patch if justified; source remains frozen. Other4 units unrun.
Backup file-only relay908 covers builds/units/gi67 markers/global/inheritedPW.

## Exact next stages

1. Diagnose actual default-unit failure above; source/fixture contract repair must
   have concrete evidence and independent review before mutation/rebuild. No
   diagnostic/PGO/other-unit release while this failure remains unexplained.
2. Fresh canonical focused unit binary: full default suite, separate PB_LAZY_DIG=0,
   separate DIG_SEARCHED_CHOICE=0, explicit PB_LAZY_DIG=1; broad current mtg-test.
   All five processes are prepared only in
   `codex-triple-verified-source-unit{,-eager,-unsearched,-on,-full}-20261229/`.
   Their pins already bind the closed new five-target build and both Python fixes.
   The unsearched filter is only Lazy dig rows*, excluding old live Canopy fixture.
3. One bounded fresh-AI diagnostic seed23261297/gi67/T8/d5b20/defaultTwoDrop,
   CPU20/cap8/fresh14/floor6, jemalloc+existing print trace. Prepared
   `codex-triple-gi67-verified-source-20261229/` requires all five closed unit processes;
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
Sealed draft PREPARATION6ee2c856c90c741bd5af72f0b30071b86a843e7ae35c60bb8bcf06447f0bedee:
all26 artifacts ROOT/backup rehashed; ROOT read common/runner/supervisor/verifier/
diagnostics/continuity/inspector/allocation.26 component tests reportedPASS. ROOT
found serial global provider-manifest collision and short-probe sampling risk;
Triple prepares NEW revision preserving all26 originals: archive-match predecessor
manifest before canonical overwrite; separately label only unsampled short provider
checks PINNED_DISPATCH_AND_CHECKED_RC0 / native PID NotObserved, requiring exact
fixed-source/guarded parent rc0/argv/env/binary hashes/typed raw manifest/routing PASS.
Scoring and diagnostics remain sampled-required. No hooks/wrappers/source changes.
Seven actual Python-only three-phase guard lifecycle/failure fixtures reportedPASS
and all descendants collected; final revision seal/full ROOT review still owed.

G integration DELTA70cd6f96ff175fbd6cac70b9a538ebb6a98ff0ea05cb4384620858225f66b36e,
receipt4b59884da889a2ba9e30da7acda202a131a530d64add907bfa8a5140d22b3476
in codex-amended-formal-pool-g-integration-delta-20261229 fully ROOT-read.
Curses now constructs NEW unactivated G revision: separate BASE/NEW, six-prefix
whole verification and shared reports/canonicalcost, explicit PB1, final-source
ordinary final-profile PGO only, full continuous three-watcher runtime callback.
ROOT explicitly chose unchanged reviewed R3 duration/gap policy for prepared code;
actual final F/allocation/resources/protected-ID snapshot/capture/release remain UNSET.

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

PRIMARY branch primary/phase-1-2-20261228, last pushede18ec7be7e to existing
origin/wip/cantrips-ckpt-20261228. Root owns push. Preserve user test/ref_bench.json
SHA c3881193ecb4f7d70ab178b974dcd797c24064254fac0d4a05f1ca8b28403ebb,
untracked build.lock/run4.pid/decks/Curses/decks/Planeswalkers. Never stage userfiles.
New/modified references must be committed+pushed immediately; PRIMARY scanner --fetch
native83546 collected0 around14:52, all references protected on origin/autosave.
Fresh PRIMARY --fetch scanner native1077 collected0 around15:20; all protected.
Triple-owned tracked docs/design/triple-codex-play-s10510003-20261229.md handoff
delta was ROOT-read and checkpointed/pushed in e4475e844b.

## Timers and continuity

ROOT1526885/start16718807:15:33:32 fire audited15:33:54; ACTIVE goal/all4 agents/
all9 exact identities live, buildRSS2,420,300KiB/free19,063,544KiB/owned swap0,
oldPW evidence CPU735493ticks advancing, stage4.done absent. Next16:03:32,
separate2h16:33:32.
Backup1477214/start15462477:15:44:11 owner audited15:44:25;
all4running/currentexactIDs live. Next16:04:11, separate2h17:04:11.
Curses1316224/start14370717:15:42:15 owner audited15:42:30; next16:02:15.
Independent2h14:59:41 audited15:00:17, next16:59:41. Triple timercell3 acknowledged live.
Audit every fire: active goal/all owners/exact PID+start identities, real progress/
resources/markers, inheritedPW/viewer and source ownership; record audit, advance
finished next stage. Build completioncells1876/1974 are closed/collected; backup file relay908 active.
Never call a running process, prepared proposal, parsed output or handoff completion.
