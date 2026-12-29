# Active deck workflow: Codex continuation

Updated 2026-12-29 08:30 UTC. This is the short current-state index for
[the original handoff](claude-to-codex-handoff-20261228.md), whose historical evidence
and unresolved requirements remain authoritative. This workflow is **not complete**.

## Owner and goal

ROOT is the sole global owner. The replacement goal created 04:30:48 UTC is ACTIVE
in thread `01a2be46-8058-7091-9a4a-e610d6d5c9d0`: finish current-source PGO, final
profiles, verification/quality/cost/recovery/Codex-play/GT/viewer gates and land
Planeswalkers, Curses and Triple Triad, preserving inherited user work. Resume this
same objective on takeover. Coin/bucket/keep work and Donate K17 generation remain
ordered after all five required deck landings; do not start exhaustive generation early.

Same-Codex `continuity_backup` is the first standby, `curses_resume` the fallback.
Both acknowledge repository access and active ownership. Triple seed3 agent is on
engine HOLD after completing development play/replay; its formal gate remains open.
No duplicate global owner, engine launch or shared push. ROOT holds the push lease.

## Running work and exact next transition

Frozen worktree: `.claude/worktrees/decks-linear-20261229-codex`.
Production source tree: `4e60c49202a12901a51f7b82d4be8912ef720cee`.
PGO scratch: `build/scratch/codex-decks-linear-20261229-pgo-r4/`.
Canonical command: `./build.sh pgo`, launched by `python3 -u launch.py` through
`run.sh`; exact environment/activation/source/recipe/asset receipts are in that
scratch directory. Do not change frozen source, inputs, manifests or recipes.

PGO has 424 canonical jobs / 11,068 games, with manifest SHA256
`47fdf2cca7b0ca7f4b31698044eaefcedc47a461846c8783c7abeee66344f96f`.
The measured RAM exception uses two actual training workers, 3 GiB RSS cap,
2048 MiB soft budget, and one compiler/LTO worker while the inherited PW run lives.
Training exited naturally at06:49 after all11,068 outcomes. Canonical profile-use/LTO
completed at07:13 with strict integer `DONE {build:0,verification:0}`. ROOT independently
checked complete424-job/11,068-game coverage, receipt.py check, frozen assets/source,
both binary hashes, SRC_TREE/TRAINED_ON, both jemalloc links and profile-data presence.
`ROOT-ACCEPTED.json` binds receipts/profile-data hashes; this is bootstrap PGO only.
Final-profile asset changes still require ordinary canonical retraining.
Before future rebuild/input adoption, ROOT copied and hash-checked705 worktree files
(including148 physical source files, frozen decks, installed binaries, train logs/manifest,
profdata, actual pgo-work CMakeCache/build.ninja and stamps) plus54 r4 files into
`build/scratch/codex-pgo-r4-provenance-archive-20261229/`;950,183,323bytes.
ARCHIVE.json SHA7f743bcda9a86605dde01ba92c6faaa5a1f940342d794b19a3ddbe6fd04785e9.
Initial preparation only created empty destination then failed on nonexistent installed
PGO/CMakeCache; correction retained, actual pgo-work cache archived. No inputs changed.
Do not overwrite this archive when new ordinary PGO replaces live train/profdata/binaries.
PGO mtg SHA53144163aaeaea9e91328af8c55a4ad1dd0c60b19535d3e0eaa81d8a99c1ebe2;
analyzer93bcdaf2fd6321ab29578590cd652ef88b162483329bb226d554ed6befdee9e3.
Wrapper/controller/guard/training naturally closed. No abort or guard-death marker.
Never adopt r3: preserved as an explicitly superseded zero-game failed attempt.

ROOT ownership timer1526885/start16718807 and global backup timer1477214/start15462477
remain live. Latest ROOT08:03:33 and global08:04:11 were audited with fresh ACTIVE
goal and exact critical identities. Next ROOT08:33:33 ownership and separate2h;
global08:24:11 ownership/separate09:04:11. Backup ACK08:10 verifies repository access
and file-only relay645; no closed-host continuation claim.

**Current transition:** ROOT independently reviewed and activates the isolated Curses
next-big long-tail overlap after PGO PASS. Review receipt:
`build/scratch/codex-curses-overlap-review-20261229/ROOT-REVIEW.json`.
Twenty-one guard and16 continuity cases independently PASS, zero engine invocations.
Frozen H PREPARATION SHA e8c7ef36055b9bb7927df7da03dd74ffc7ff5f2d144b5105c3270dc9b1473d68.
H=`build/scratch/codex-decks-baselines-20261229/curses-overlap-proposal/`.
ROOT owns H activation/launch/runtime; curses_resume authored frozen helpers and is
read-only fallback. No source/helper/recipe edits during run. Other high-cap work held.

H watches are armed: watch1564110/start17682669/native54887 and
completion1564111/start17682669/native41258, ROOT sole native-consumer relay935,
verified yielded/waited. H watch checks ownership every30min and independently2h;
next08:14:11/separate09:14:11. Same-Codex continuity_backup acknowledges backup.
`watchers.verified.json` records identities. Active-session mechanisms only.

Exact next command from absolute H cwd:
`python3 /workspaces/MagicDeckTester/build/scratch/codex-decks-baselines-20261229/curses-overlap-proposal/run_one.candidate.py Curses`.
ROOT first invocation mistakenly added interpreter `-u`, rejected by exact argv assertion
before process registration/STARTED/activation read or any engine. Preserved
LAUNCH.INTENT.preflight-argv-failure and PREFLIGHT-ARGV-FAILURE.json; reviewed retry
uses exact no-flag argv above with all recipe/activation bytes unchanged.
H activation pins source/PGO/parent11recipe/H6recipe hashes and reviewed allocation:
actual CPUs20,21;2 workers;cap3GiB/soft2048MiB/admit35;fresh+continuous6GiB floor;
owned swap forbidden/host swap growth64MiB versus ONE baseline shared by both phases;
RSS+swap per-process and aggregate session3GiB, PSI checks, exact-owned-only signals.
Canonical1000/d5/seed20261229/all diagnostics unchanged; no false small-lane claim.
H runner1564562/start17694290/native50468 is live; ROOT relay945 is sole native
consumer, verified yielded/waited. STARTED07:16:18, staged provider command0/guard0;
canonical analysis since07:16:19. Actual analyzer1564654 inherited CPUs20,21;
scoring1000/1000 complete by07:23; all400 evidence outcomes emitted. At07:34
the required40-game shed census remains active, ownswap0/noabort; latestguard4197
records tree656216KiB/free15.55GiB. No baseline DONE/profile adoption yet.
File-only public progress relay976 emits actual sampled facts every45sec, verified.
ROOT source/refsafe audit07:17 PASS; no unprotected new references.
Measure exception rationale in activation: old8/cap4 success,12/cap4 failures and
nominal cache424MiB vs1408MiB; current completion unproven. No inherited PW changes.
Retain any partial products; on failure inspect before next launch, no blind retry.
After strict allzero driver/product/identity DONE inspect bound full diagnostics,
source/PGO/binaries/assets/guard/resource evidence before any profile adoption.
H outputs stay isolated; successful Curses integration into the parent serial plan
requires explicit receipt/product transfer, not a duplicate Curses run.
Concrete unapplied integration:
`build/scratch/codex-curses-postbaseline-integration-20261229/`.
ROOT reviewed full importer/helper and runner/watcher patches;30 Python-only cases PASS.
Fixed lexical-vs-physical /proc/exe comparison for symlinked build path. Frozen PREPARED
SHA955b28e3a92817c85b38d0b5906e67cc74cb20763fde90e151b7d90368a1a978,
helperdd48827df28e072d20c115a0242dfef966044e519a7c022052d883ce0d02a5f9.
After strict H completion and watcher/runner natural exits, run read-only import plan,
review full actual proofs, bind tool/plan hashes and apply once. Copies exact completed
H run recursively preserving actual H argv/cwd, archives original11 parent recipes,
atomically transfers ONLY Curses profile and seals separate import receipt/hashguard.
Partial import gates shut/no blind retry. No live plan/import has run yet.

Inherited USER PW Stage4 is in `.claude/worktrees/planeswalkers-20261224-claude`,
launched by `build/scratch/claude-planeswalkers/stage4_f7.sh`; outputs stage4.err,
stage4.json and stage4.done there. **Do not cancel, pause, restart or retune it.**
Its eventual old-source profile is bootstrap/historical evidence, not a current
profile. No stage4.done exists at this checkpoint. Its measured peak is14.716 GiB.

## Prepared dependent stages

`build/scratch/codex-decks-baselines-20261229/` contains reviewed, **unactivated**
canonical baseline runners and strict artifact checks. No activation, allocation,
engine or generated profile exists. After verified bootstrap PGO and inherited PW
natural completion, review fresh RAM, live timers/backup and explicit CPU IDs,
then run serial Curses → Triple Triad → PW. Resource proposals: Curses all fresh
CPUs; Triple actual24; PW actual20; cap18 GiB/soft10240 MiB/admit35/fresh20 GiB.
These are proposals, not proof that the complete current run fits or finishes.
Reviewed affinity reaches analyzer/provider/diagnostics and explicit discard workers.
Pin all eleven required recipe/proof files, including affinity.synthetic.json and
RESOURCE-PROPOSALS.json. Do not bypass fail-closed verification or auto-adopt.

The Curses overlap was independently reviewed as above; ROOT replaces ONLY its
old-PW-natural-end prerequisite under CLAUDE.md's next-big long-tail exception.
Default parent recipes/allocation remain unactivated; current defaults still require oldPW
natural completion and fresh resource review. To avoid another long-tail wait after H
closes, ROOT reviewed an additional UNAPPLIED Triple-only S runner delta in
`build/scratch/codex-triple-baseline-overlap-proposal-20261229/`. PREPARATION
SHA77a6f646aed1a897da4eb168c4b51f41b5de0d53378421082f4a51eae4c03add;54
engine-free cases PASS. All3ORDER/seeds/Spaths retained; Triple uses2CPUs20,21,
soft2048/cap8/fresh14GiB/continuous6GiB, same mutual-supervision/ownedSwap0/one
hostswap baseline64MiB/PSI checks. Resource note compares current storage fixes to
historical corrected native96 peak~7.04GiB; two heavy games can still exceed8GiB.
No full1000/current2worker fit claim. PW keeps old-PW-end+box-lock/defaultreview.
ROOT-REVIEW.json permits consideration only after accepted H+sealed Curses import,
fresh admission/timers/backup/15recipe activation. No T deployment/activation/engine.
Future S continuity commands MUST use python3 with no interpreter -u flag and absolute
S/continuity.py paths from S cwd, matching exact watcher argv validator. Tier1Ledger.h and MemBudget.cpp match
old Curses1e2d98227 success; no Tier1 increase since that8/cap4 success.

After validated final profiles are adopted, ordinary canonical PGO must be retrained
against the changed assets. `build/scratch/codex-decks-formal-quality-20261228/`
contains an **uninvoked** 10,050-game quality/cost pool (9,600 quality +450 cost),
one Hinata cost arm and complete-inventory checks. Cost must be <=0.65 Hinata,
every slower case recovered at b80/b320/d8b0, and per-deck aggregate net<=0.
New UNACTIVATED shared-pool wrapper/inventory proposal:
`build/scratch/codex-formal-pool-runner-proposal-20261229/HANDOFF.md`.
Independent literal9612/10050 inventory contract has10 engine-free checks PASS,
including coordinated trimming/field drift. Source148 physical files and26 template
references pinned. Capture rejects missing/fake ordinary final-profile PGO.
Runtime launch.draft.py is explicitly NOT ACCEPTED pending ROOT guard integration:
its inline observer lacks ownedRSS+swap/ownedSwap/PSI and mutual-liveness/arm-before-exec.
No generator, positive profile capture, pool engine, release or adoption occurred.
Final profile-backed Codex sweeps, per-deck 24K5c2, miner/labels/GT/viewer gates,
registration/PGO lineage, landing/push and PRIMARY viewer verification remain owed.
FiveColour existing apparatus stays pinned unless a demonstrated defect requires work.

Formal-pool read-only review found and corrected a stdout parser hole in the
ROOT-owned verify_pool.py: indented duplicate/foreign rows, partial digests and
missing accounting tails now fail. Thirty engine-free cases PASS; immutable2338
component verifier is unchanged and prior pool verifier is archived. At activation,
pin updated verifier plus imported verifier and complete intended inventories.
Generated component reports require verified links/copies of the SAME whole-pool
out.txt into PW/Triple directories; their local manifests remain filtered. Curses
summaries instead receive the absolute shared-pool directory argument. Do not
launch separate component batches. Prepared settings match historical jobs.
Independent read-only recheck matched the frozen main.cpp grammar and all30
acceptance/rejection outcomes and reasons. Pool verifier SHA256:
`968637a1018aee25e1ff9c3a10ca1497767df5edf7b73fd0afc3e379a2c1fafe`.
ROOT06:03:33/global06:04:11 timer events inspected; ownership stays ACTIVE.
Training reached969 records by06:09:13 with two busy workers/no guard reasons.

prepare.py now includes the remaining Curses2,800 jobs but is still **uninvoked**.
It requires all final profiles/PGO, verifies immutable2338 hashes, rebinds only
deck/profile paths and creates a NEW scoped component/report receipt without old
cost/dependency claims. Its actual rebind loop preserves all2,800 names/settings
in engine-free AST validation; independent integration review found no blocker.
SHA256 `34220934c73dc7dccbb6cdc4594516300a29306a2bb911afce3807c6def88774`.
Later prepare all9,600 quality jobs plus12 canonical cost jobs, then assemble the
exact9,612-job/10,050-game full manifest and freeze its intended union. Oracle
shares existing Curses bucket rows; do not duplicate400 baseline games or import
the historical cost recipe. No formal pool, generator or diagnostic was launched.

## Completed evidence and limits

Combined frozen candidate Release build and explicit unit target PASS:
5,934 tests /4,109,020 assertions; 21 positive diagnostics and expected negative PASS;
all scenarios/source/recipe/binary checks PASS. Windows52427856236 at00c515c19 GREEN.
PW positive fork gap is closed by1618be10d. Current native crash seed10510013 PASS.
No need to repeat these unless new source or evidence warrants it.

Triple seed10510003 development play wins T5 and exact51-decision replay is
byte-identical. Archive/client physical-identity check is recorded in
`build/scratch/codex-triple-archive-review-20261229/physical-identity.json`.
This was Release/profile ABSENT and does not satisfy the formal final-profile sweep.
Historical HARD_MISS and earlier failures remain failures; do not relabel them.

PRIMARY optimized build/current fresh-session pin PASS at05:29:43, receipt
`build/scratch/codex-primary-shared-refresh-20261229/DONE` build0/identity_http0.
Source d072ca25ba9a017ff468842d17dd4bc83e3cdea0. Viewer749450/start10229910 remains
in PRIMARY; no live user game was changed. This ordinary build adds no new unit verdict.

## User files and continuation limits

Preserve modified test/ref_bench.json and untracked decks/Curses/, decks/Planeswalkers/,
build.lock and run4.pid. Exact raw user deck/benchmark originals were copied with
metadata under `build/scratch/codex-primary-shared-refresh-20261229/user-originals/`,
receipt user-originals.json. Originals remain unchanged. Curses/PW list contents match
candidates after CRLF normalization, but check for new edits before landing.
07:21 fresh scan found benchmark SHA changed to
`c3881193ecb4f7d70ab178b974dcd797c24064254fac0d4a05f1ca8b28403ebb`;
source left untouched and new metadata-preserving snapshot added under user-originals,
receipt preservation-updates.jsonl. All three raw user deck hashes remain unchanged.
Shared remote still65d037567f at07:21.
Reference files are commit-only; promptly protect any new viewer references on origin.

Native ownership timers check at most30 minutes, with independent two-hour timers
and completion waiters. ROOT07:33:33 event audited07:34:05 with fresh ACTIVEgoal,
all9 exact ROOT/global/oldPW/H runner/watch/completion/supervisor/guard IDs live;
all4agents running. Independent backup relay delivered same ROOT event07:33:54.
Latest global07:24:11 event audited07:24:28. Next ROOT08:03:33/separate08:33:33;
global08:04:11/separate09:04:11; H08:14:11/separate09:14:11.
H07:44:11 event delivered by935 and ROOT audited07:44:34 with freshACTIVEgoal,
all9 critical IDs live, guard6684/ownSwap0/noabort; backup event audited07:44:56.
Latest census39/40 is a live one-core tail (PID1566346/start17743854); no DONE.
Backup file-only645 is verified running; ROOT935/945 remain sole H native consumers,
public file-only relay976 replaced948, showing actual400/400 evidence and39/40census
outcome counters every45sec; no engine/native-consumer change. Ended PGO relays735/846/909 were collected;
no stale training process is expected live. ROOT timer695 remains active.
These and the acknowledged standby are **active-session mechanisms only**.

Closed-conversation continuation was tested and **is unavailable on this host**.
The supplemental hourly task actually ran05:52:29–05:53:26 in a separate ChatGPT
environment without this repository, then paused itself. Do not resume or rely on it.
Receipt: `build/scratch/codex-root-resume-20261229/HOST-SCHEDULE.json`.
Read-only local Codex doctor found an ephemeral app server, no running persistent
daemon and no systemd-run/at/crontab. CLI help is not proof of durable continuation;
no daemon or duplicate CLI agent was started. **Keep the current turn active and
advance dependent stages; never describe a background process as autonomous completion.**

## Latest tail diagnosis and prepared review (08:11 UTC)

Curses remains39/40 census at08:10, pendinggi29, engine1566346/start17743854
using about one CPU; ownswap0/noabort/guard heartbeat live. No DONE/import/activation.
A non-stopping5sec perf sample at08:02 recorded248 user-cycle samples/0lost;
flat samples include breakpoint plan lookup17.64%, plan enumeration9.52% and
action collection3.93%, plus mana enumeration. This is active search evidence,
not proof of termination or a specific bug. No signals/settings/new engine. Receipt:
`build/scratch/codex-curses-tail-profile-20261229/RECEIPT.json`, SHA256
9bef17271ef6587417607268de12caa0740e7584edf54eb5645173d59df64c31.

ROOT reviewed new formal-pool guard integration at
`build/scratch/codex-formal-pool-guard-integration-proposal-20261229/`.
PREPARATION SHA c6f6faeba6c7db380b5883dc2eac16b6784d79323788648a110e72f6d14df47a;
47artifact hashes match.75 Python-only checks reported. New normalized allocation,
private blocked child, independent resource/mutual-liveness guard and stable launcher
identity replace the rejected inline observer. LAUNCH.DONE follows all reports;
engine DONE alone is insufficient. CODE_REVIEW_PASS is conditional: independent
review by curses_resume and isolated actual3-watcher handshake fixture by Triple
author are pending. No real positive capture/generator/engine/activation.

ROOT reviewed post-profile ordinary PGO proposal at
`build/scratch/codex-postprofiles-pgo-proposal-20261229/`. PREPARED SHA
8d2494f008018f4bbe7b631a9da5d3ede961caff6aafbe498e839f7d679b4ba1;
15artifact hashes match,34 Python-only checks reported. It requires exact original
archive, unchanged4294 physical code/test/scripts/build files plus dependencies,
ROOT-reviewed3 closed baselines and one committed exact3-profile asset adoption.
Historical validation scope stays explicit; fresh no-deck-args preview determines
canonical counts, then ordinary ./build.sh pgo (never resume-use) verifies all
training/per-game/source/allocator/profdata evidence and emits the formal adapter.
Concrete resource supervision/continuity and actual adopted prerequisites remain
absent; code review does not authorize a launch. Existing r4 prerequisite helper
cannot be reused after adoption because it pins original assets/Triple absence.

ROOT sole runtime owner/native consumers935/945; all agents remain active on their
existing goals/timers and do not duplicate H. Next actual transition stays strict
H full closure -> read-only N plan/ROOT acceptance -> sealed import -> fresh
resource/continuity15recipe T activation -> canonical Triple baseline.

Independent G review found a concrete unresolved gap: exact watcher identities are
checked before reports but not again before final LAUNCH.DONE after potentially
long report work. ROOT changed its review status to BLOCKED_CODE_REVIEW_FINDING;
author is preparing a separate delta and harmless watcher-death-during-report
fixture, preserving original47 artifacts. No runtime acceptance/activation.

08:18 update: separate D continuity fix is code-reviewed, not deployed:
`build/scratch/codex-formal-pool-continuity-delta-proposal-20261229/`, PREPARATION
SHAcfc2df1bf0b87e7142fe05adb189ffb5702103c880a527fc1d190d14ee764596.
Exact watcher checks now wrap every report and immediately precede final publication.
Four actual harmless-process handshake cases PASS (12 exact-source continuity.main
processes); watcher death during report retains partial output/ABORT and denies DONE.
ROOT verified47G+5D+10fixture hashes and all16 watcher/launcher identities ended;
independent FOLLOWUP-D closes the finding. Accept only combined G+D, not G alone.
No real pool/engine/positive final-profile capture/activation.

Read-only ordinary-PGO runtime review at
`build/scratch/codex-postprofiles-pgo-runtime-review-20261229/REVIEW.json`
SHA390080700cc553f9490fa6c9b0aa2d22cbc657460c78a9558af55a87b5fd26cc.
Canonical wrapper preserves owned session through compile/train/LTO. Minimal proposed
reuse is G private blocked-child whole-build guard, no new daemon. Future default
maxfresh training/compile1/soft10240/cap18/fresh20/floor6 remains unproven for fit;
r4two-worker peak2,683,128KiB does not prove32 final-profile workers or compiler RSS.
Curses agent is preparing a NEW isolated runtime integration with harmless fixtures;
all prior proposals/source/S/H/r4/archive unchanged, no build/preview/engine.

H08:14:11 ownership event audited08:14:37: freshACTIVEgoal/all4agents/10exactIDs,
engine0.999CPU/ownswap0/PSI0/noabort/noDONE. Next H08:44:11/separate09:14:11.
Actual batch line confirms census depth3/budget0;39/40 pendinggi29. Backup replacement
file relay647 verified08:15:12. ROOT file progress1015 replaced976 and emits actual
facts every45sec;935/945 retain sole H native consumption. Checkpoint a4503bffb pushed.

## Latest open review findings (08:30 UTC)

No H completion/import/Triple activation yet. ROOT reviewed new ordinary-PGO runtime
integration PREPARATION61a6e26040538f507eca1d572f3606914bb22176444cb01d75895e190531f7d7
at `build/scratch/codex-postprofiles-pgo-runtime-integration-proposal-20261229/`.
All25artifact hashes and6actual/14pure harmless cases reviewed. Core whole-build
blocked-session guard and final publication gates are sound, but three concrete
preparation findings BLOCK acceptance: three generic watcher rows are not bound
to distinct named mode/script/cwd/activation/registration; fixture SHA callback
is stronger than production's ongoing callback; adapter flat receipt maps omit
some recipe/pins/toolchain/dependency bytes represented only by nested hashes.
Independent review SHA42d80eae55b513682d5d5f568e820f98b08753e1019b668c5aab75be0728dcf5.
Curses author is preparing a NEW revision with shared runtime checking, exact
mode registrations and flat provenance maps; original25 preserved/no actual run.

The generic watcher-row gap also affects G+D formal-pool admission. ROOT changed
D review to PENDING_DISTINCT_MODE_BOUND_CONTINUITY_REGISTRATION; G+D alone may NOT
be activated. Triple author prepares a separate small capture/launcher delta with
exact mode binding and harmless startup/death fixtures. Original G47/D5 preserved.
The earlier post-report finding is closed by D, but this later finding still blocks.
No real generator/pool/engine/build/adoption/activation occurred.

Fresh formal Triple plan (only):
`build/scratch/codex-triple-final-profile-sweep-plan-20261229/PLAN.md`, SHA256
650d46419017a5ab6d232a36d2586cf0c6bc16c68dfee6b5045997e68c08d8f8.
16fresh seeds10610001..16 split8Std/8HG,gi0/T8; one matching autonomous pool plus
separate old16-seed crash-repair partition unless independently closed. Fresh
blind same-Codex player per game; accepted final profiles/ordinary PGO required.
Batch life/heads fields versus external env axes are correctly distinguished.
Historical aggregation header now explicitly identifies3 development games and
UN-RUN formal sweep; no history is promoted or erased.

Backup's bounded PW resource review SHA838d638be6297eaeb5b1e8193f0907d72ea7ad788208516d834fbf3d8bec307a
at `build/scratch/codex-pw-overlap-resource-review-20261229/RECOMMENDATION.md`
distinguishes older PW7 compact/cutoff measurements from current4e60. Future
2actualCPU/cap8/fresh14 PW overlap could be reviewed after Triple if necessary;
no current-source fit/speed proof and no change to current S old-end/defaultrule.
Protected inherited PW advanced togi933 at08:22. Never cancel/retune it.

Global08:24:11 event audited08:25:30: freshACTIVEgoal/all4agents/exact10IDs,
ownswap0/PSI0/noHabort/DONE. Backup file relay659 verified08:24:53; ROOT1015
public file progress remains active. Next ROOT08:33:33 ownership+separate2h,
global08:44:11/separate09:04:11,H08:44:11/separate09:14:11.
