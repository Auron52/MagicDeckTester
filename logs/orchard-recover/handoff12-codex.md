# H/S Orchard recovery: active continuity checkpoint12, 2026-12-14

CURRENT LIVE STATE (06:41 UTC; supersedes historical IDs/hold claims below):

- Owner H/S2 ACTIVE; objective unfinished. Source428a91ec7 /
  HEAD:src407fe5c34a3f380e7aff756bad08d78589b62728 remains FROZEN.
  Source hold removed after root narrow-domain review; testing only, no adoption.
- Release PASS27/27; unit build PASS410/410/link06:23:54. Immutable binaries
  S/mtg-codex22-release and S/mtg-test-codex22 preserved. Focused FAILED rc1
  06:23:55:8cases/832assertions, only greedy payer-prefix partial-prefix case
  failed2assertions (orderedbanks1 vsold1; library10 vs10). All new common
  proof/frame/outcome/cache/lazy cases passed. Full suite never started.
  Root authorized narrow demonstrated-cause repair, then focused and full.
  No source edit yet; source407 and failed evidence retained.
  Test-only corrections d1181f09a +8f28a7d9d compiled before RFX TU read;
  current testSHA256d7f4c647d7f1c1392f9214db06236f12399624f397a3ff6bbb1b17d28ffb7073.
- Source4009313 and PGO4010567 EXITED normally. PGO saw SOURCE_FAILED and
  exitedrc2 06:23:59 without training. Completion cells190/194 drained/CLOSED,
  sessions20917/6375 completed, watcherPIDs4009555/4010754 gone normally.
  No current build/training. Next: targeted one-test cause investigation;
  preserve proof guards/defaultOFF, incremental build through ./build.sh.
- Demonstrated failure cause: TEST fixture assumed the second Orchard pays, but
  actual RRR payer used both Reflecting Pools19001/19004 and left Orchard19006
  untapped. Trial correctly declines. Diagnostic4087161 DONErc1 06:36:24,
  waiter4087216/session29970 drained/CLOSED. Preserved S/codex22-paydiag.out and
  mtg-test-codex22-paydiag. Temporary diagnostic removed, production407 unchanged.
  Root explicitly approved fixture-only repair: original board now a decline
  subcase; second subcase taps bird19003/pool19004 so remaining RR MUST use the
  second Orchard, requiring completion and extra target/exile. Replay checks kept.
  New test SHA256815c172ad583c00844d411dd71d115651d6dcbcff9b2e369ac5f4ca9a25a0a92.
  Official incremental one-slot cap3GiB unit/focused/full codex23-unit4090508
  launched, PPID1/selfSID/selfPGID verified; completion4090566/session86353 live.
  S/codex23-unit.sh/status/build.out/focused.out/all.out; immutable target
  S/mtg-test-codex23. Source/test freeze S/codex23-freeze.json; commit5a2af9f48.
  Incremental unit build4actions PASS06:39:57; focused11/11cases1043/1043
  assertions PASS, including both required-payer/decline subcases. Full suite
  running one slot via unit_par.sh; all4shards expected4913cases total.
  No PGO queued until fresh UNIT_PASS.
- OldHO3974924 remains queued BIG; NEVER duplicate. Old build3974925 RETIRED
  before work, not the current build. Old waiters20/32 monitor oldHO only now.
- Inherited b17 d8 engine3596487 still active; DO NOT cancel/duplicate.
  Its waiter10/session10047 lives. g23 is absent from b21 residual set.
- Global refs PASS209 and safe single-tree scan PASS; obsolete orchard-verify
  removed rc0. Baseline orchard-old-claude preserved and required by oldHO.
- Primary detached owner30m4034568 / separate owner2h4034569 armed04:32:51,
  both5sec heartbeats verified; actual30m STATUS_FIRE05:02:56/05:32:56/06:02:56/06:32:56 observed through
  session89988. Allfour owners running, goalACTIVE, exact completion watcher
  PID3973550 live; source/PGO completed with focused failure above. Next30m07:02:56,
  separate2h08:32:56 (first actual2h fire06:32:56 verified). Log observer session89988 live. Prior tool timers
  6/9 remain secondary live handles. Shared standby /root/continuity_backup
  now uses timer118: actual2sec selftest, recurring25min ownership checks and
  separate2h status. Old70 expected05:04notification was unseen despite a live
  handle, so standby conservatively replaced/verified it and retired70 afterward.
  Actual118 fires~05:32 AND05:57 confirmed allowners running; next~06:22.
  All owners active, no takeover. No closed-host continuation proof.
- Prepared only: S/codex22-validation.json62jobs23545games (40heldout+22existing
  tier); S/codex22-ho-run.py under BIG; S/codex22-census-run.py eight attributed
  BIG partitions; strict compare_codex22*.py; prepare_codex22_d8.py requires all
  fresh comparison outputs before building unique current-source d8 proofs.
  Fresh d8 runner S/codex22-d8-run.py and strict compare_codex22_d8.py are also
  prepared/py_compile PASS, NOT launched. Runner takes BIG/full affinity and refuses
  the inherited still-live Hinata seed2025/globalgi23 physical game. Wait for that
  inherited process before any fresh-source replay of the same case; its old-binary
  result does not replace final-source proof. Comparator requires exactly one win
  per manifest job, no abandonment, and a positive turn <= every alias target.
  None of those simulations launched. One historical unscored tier gi1 explicitly
  accounted; scored missing/abandoned cells fail. No matrix/GT changes.
- Read-only input audit S/codex22-input-file-audit.json confirms both decks and
  both named profile files are byte-identical between old/candidate checkouts.
  Tracked diff from baseline8513f5506 has no changes under either deck or cards.json.

Historical record follows; later checkpoints supersede earlier snapshots.

UNFINISHED. Owner `/root/orchard_hinata_stuffy_2` remains active on the SAME
objective as handoff11. Exclusive tree
`/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude`, branch
`wip/orchard-recover-claude`. Parent `/root` owns Triple/integration; sibling
`/root/orchard_creature_giving` owns CG. Do not edit those trees or PRIMARY.
Read handoff11 FULLY for inherited evidence and downstream commands; this file
supersedes its live IDs, source-freeze status and proof claims. Tracked main
ledger: `docs/design/orchard-deck-slowdown-recovery.md`.

Objective: recover every slower searched game at d8/budget0, each deck held-out
net <=0 (games AND turn sum; +1 is not neutral), target zero extra search branches
versus pre-Coin. No GT acceptance hides a regression. Sound folds ON; lossy and
new greedy payer-prefix trials OFF/user-owned. No generators or scope creep.
Concrete Codex goal is active; do not complete it on a handoff/running job.

## Continuity guarantees and live waiters

Owner timer cell6 checks every30min, separate2h reminder cell9; both verified
live. Inherited b17 waiter cell10/session10047 remains live. Detached queue
per-stage waiter cell32/session97198 is verified live; combined final-PID waiter
cell20/session34985 also exists. Use literal IDs: cross-exec store/load was not
shared. Shared same-type standby `/root/continuity_backup` reverified access and
all owners active at03:04UTC; latest standby recurring30min/2h timer cell70.
No recursive backup spawn (four-slot team). Keep one active owner.

Parent verified actual agent-interruption survival for detached
`Popen(start_new_session=True, stdin=DEVNULL, stdout/stderr=file)` using a
45second disposable process: it remained PPID1/selfSID/selfPGID and wrote DONE
following standby interruption. This does NOT prove closed-host/conversation
wakeup or continuation. Keep the active turn open with live waiters. Interrupting
an agent can terminate tool-attached foreground queues; never interrupt a
running user simulation to transfer ownership.

## Exact processes and queue admission

S=`/workspaces/MagicDeckTester/build/scratch/claude-orchard`.
Big lock `/workspaces/MagicDeckTester/build/scratch/claude_box.lock`.
One big process; small jobs via box_lane <=2 slots. RSS18GiB/engine (never >20).
Maximum CPU concurrency from nproc subject to actual memory safety.

* Inherited b17 engine3596487, parent3593345, elapsed11h15 at03:14UTC,
  `$S/mtg-b17 --batch $S/val/new_d8b0.json --threads 2 --game-log-dir
  $S/val/newd8w`. Stdout `$S/val/new_d8b0.out`. Final Hinata g23 remains running;
  completed HGg72 and smokeg22 bothT5. DO NOT CANCEL/DUPLICATE. Reserves2 small
  slots. g23 is absent from newer b21 slower set.
* Parent big-lock cost engine3962919, parent3962915, started02:15:51UTC,
  elapsed58min22 at03:14, RSS~16GiB. Triple cost7 manifest,12workers. Parent
  owns monitoring and next no-topgate diagnostic build. Do not touch.
* CG frozen build18 shell3953777/Ninja3954270, paused by CG at parent's request
  at145/426 for memory pressure; wrapper/waiters intact, compiler children done.
  No current final unit verdict. CG controls resumption.
* Detached H/S old-heldout shell3974924, PPID1/selfSID/selfPGID, WAITING.
* Detached H/S build shell3974925, PPID1/selfSID/selfPGID, WAITING.
  Their scripts `$S/codex22-{old-ho,build}.sh`, PID/status files, launcher stdout
  `$S/codex22-{old-ho,build}-launcher.out`. DO NOT relaunch.

Old owner attached queues3953692/session68963 and3959681/session89382 plus
scanner3965478/session26757 died after explicit owner interruption. Exact audit
found WAITING markers only, no child simulation/build. Replacement attached
queues3973863/3973864 were replaced while still flock-only by the detached pair
above. No simulation was canceled or duplicated. Parent confirmed this history.

Build script was safely edited ONLY in unread tail: verified shell3974925
fd255 byte308 immediately after `flock 9`, kept consumed prefix/inode and passed
bash-n. `compile_jobs` now waits until one frontend PLUS2GiB reserve actually
fits (no forced1 when computed0). Engine per-job4096MiB; unit1400MiB; nproc cap.
Focused tests now explicitly include every-Reclamation in addition to prior four.

CRITICAL SOURCE HOLD: `$S/codex22-source.hold` exists for required proof repair.
After flock, if held, script RELEASES shared lock while reporting SOURCE_HOLD,
waits, then rejoins flock when hold removed. Same PID/queue. Do not remove hold
until reviewed common repair is ported/committed and source stamp updated.
No unrelated owner's queue is blocked by H/S proof work.

## Source and required soundness repair BEFORE final build

Current source commit438c8a8cf, `HEAD:src`
4b9bc33bf019fc60ee084e1c514bc2e516c880ad, PROVISIONAL. Latest tracked ledger
checkpoint db2f83c1a; subsequent docs checkpoint may supersede it. Prior binaries
immutable. Parent approved required CG381b350f9 body fix, ported as438c8a8cf:
after retained-mana BankFoldTapAll and before EACH Reclamation untap, real
Orchard sweep and stop on lethal, preserving final sweep. Without retainer this
fixes missing legal two-tap Priest kill. Tests1/2 Reclamations N+1Spirits/T4win
in executor+rollout and no backstop double mint. Runtime verification PENDING.

Current default-ON Orchard route and tap-same-state folds have an identified
proof gap. Final APD BoardsEqual alone does NOT prove equal intermediate BP
menus; APD proof trials also pollute caller receipts beyond old BpChannels.
Never claim zero route diagnostic mismatches proves soundness: its mismatch
counter is not incremented. Parent agrees hardening required before nextfreeze.

CG prepares shared patch; H/S independently audits/reviews/ports, no duplicate
common source edits. Proposed conservative scope: ordinary top-level enumeration
only, no APD/BP derivation/rollout or armed observers/requests, static and runtime
noBP checks, scoped output receipts, real work counters remain charged. Each
proof must start from same HandEntry seq; rejected/lethal early exits restore
as well. Entry-neutral trigger queues do not guarantee exit-neutrality.
No exhaustive generic APD-isolation guarantee claimed. Broader applicability
needs its own complete prefix/context proof later.

Audited missing channels sent CG/root: consumed M2-tail/PPS; APD last-dug and
putback w/i; pbfan request/table/top/second; BP any/classon/latent9/trunc/epoch,
basecanon/base-lens/dlen/searchonly/canon/devseq; HandEntry seq; Summit count and
last avail/n/pinned/epoch; putback resolved w/i; bounded dies-counter LKI;
cast mana-spent and dmgrx last-drain diagnostics; conservative paysac crack flag.
Observers include dredge offer/singleton, Keranos/Loam/Harvest, convoke, line
order, attach/bounce, put-bounce, incinerator, mana oracle, main setup, tutors'
read witness and effect/payment frames. Existing ObservedResolutionContext at
TS125080 and MainSetupForeignContext at69065 are guard checklists, not a complete
new proof. Pending effect queues must restore on every exit. No new source
patch for this repair yet. Remeasure savings/heldout after narrowing; prior
arm's performance cannot be projected onto repaired source.

## Memory, references, prepared downstream work

Shared memory pressure severe: MemAvailable603MiB at03:09; swap heavily used.
Own targeted write-inventory Python (~146MiBRSS) naturally failed ENOMEM; no
runtime touched. Avoid broad/expensive scans until parent clears pressure.
Reference scan rerun session87266/PID3973738 completedrc2 on transient
maze-batch2 bad-tree-object. Immediate direct read-only HEAD/log/status recheck
passed. Parent says defer retry, do not infer damage. No tree removed.
Global check must pass before ONLY wrapper cleanup of orchard-verify:
`bash scripts/safe_worktree_remove.sh /workspaces/MagicDeckTester/.claude/worktrees/orchard-verify-claude`.
NEVER remove orchard-old: old heldout depends on it. Parent prior209-tree scan
passed. Session-end reference safety still required.

Prepared manifests/comparator unchanged from handoff11:
`codex22-old-ho.json`10jobs4575games, `codex22-ho.json`40jobs18300games across
base/pay/nr/ns, literal settings/IDs matched; compare_codex22.py strictly rejects
partial/missing wins and prints candidate-minus-reference (positive slower),
NW=max_turns+1. Outputs totals and every slower detail JSON. Candidate outputs
not yet present. `codex22-census.json`90jobs pools same17Hinata+13Stuffy cases
acrossbase/nr/ns; counters acrossallarms may need per-arm pooled process for
attribution. `codex22-freeze.json` now explicitly provisional/source-hold.
B21 d8 unique manifest19rows/16games with aliases; do not duplicate b17g23.
Final slower set must be recomputed after new measurements. Build stages and
all inherited b21 residual evidence are in handoff11/main ledger. Next actions:
complete/review proof repair, refreeze/release source hold, current full units
and PGO, paired heldout+census, every slower d8/b0, sound branch reduction until
strict perdeck quality and zero-extra target are met. No GT accepted, no landing.

## Live checkpoint 03:33 UTC: H/S-owned proof repair under review

CG explicitly delegated common helper/tests to H/S while its frozen build18 runs;
CG has no competing patch. Current UNCOMMITTED src/ai/TurnSolver.cpp and
 test/unit/test_rfx_pipeline.cpp are review draft only, not verified source.
Exact full diff: build/scratch/claude-orchard/codex22-proof-draft.patch.
Both identity folds moved out of EnumeratePlansCore to completed M1 wrapper and
M2 body AFTER axes, Miracle and MainSetup. Base equality before later axes was
not sufficient. Whole list declines any BP pin/index metadata and all seven
lazy families: active layout OR eager clone field witness. kFanCount assertion
requires reviewing any new family. Test seam exercises actual Edit and
PbLazyMaterialize for each family and zero-fan retirement. Provider uniform lazy
filter rebuilds CloseBlock (P=0 clears active); nonuniform filter materializes.

Common proof now stands down for top-level foreign contexts/observers, inherited
pointer streams (including Dredge/Keranos and all observed scripted pin vectors),
PPS/M2/putback inputs. Individual RAII output receipt restoration includes hand
entry seq, BP/APD/pbfan/Summit/putback/header diagnostics and pending queues.
Static AND runtime noBP guard; incoming searchonly-suppressed=true is saved then
cleared so a new true cannot be hidden, restored on exit. Actual work remains
charged. Tests cover ordinary/lethal acceptance, static/runtime rejection,
armed pbfan/PPS/M2 and receipt restoration. No runtime result claimed. CG/root
have exact diff for review. SOURCE HOLD remains, freeze provisional.

Owner timer6, two-hour timer9 and queue stage waiter32 polled live. At03:33
b17 engine3596487 still11h33; detached queue3974924/25 alive PPID1. No duplicate
jobs/process cancellation. Root owns cost and CG owns its resumed build18.

## Live checkpoint: cache delivery boundary repair

Further review found per-caller foreign-context eligibility cannot safely be
stored in a positional enum memo whose key does not carry every observer.
CG/root agree the smaller fix: M1 EnumeratePlansWithLandMemoBody and M2
EnumeratePlansM2MemoizedBody store UNFOLDED completed families. Thin original-
name wrappers run the fold on the returned by-value list after every cache
hit/miss. Proof work remains charged on every delivery. Raw cache verifier and
its full/lazy lists remain unchanged. Actual promotion regression added:
foreign-observer warm -> ordinary, then ordinary warm -> foreign; raw stored
family must remain full in both orders. Higher positional BPDeriveCands sets
bp_enum_depth before enumeration and therefore always stands down. Remaining
direct raw calls are M2HostForTest and derivation-only UntapLoopKillPlansFor.

CG reviewed final placement, all-seven Edit witnesses, inherited stream guards,
per-trial suppressed isolation and found no new concrete blocker. Additional
Spirit-trigger lethal and armed line-order observer tests added. Root narrow
review confirms APD scripted value pins/payment scopes restore and BP epoch
increments on actual events; broader integration remains root-owned. Root's
future combined source has NEW Triple g_upkeep_response_probe/native priority
contexts absent from this isolated tree: root MUST add their foreign-context
neutral guards before final combined tests. Never add undefined symbols here.
Free seam OrchardCompletedIdentityPlansForTest supports CG body-only unit port.
No compile/runtime verdict, no source hold release yet.

## Live checkpoint 03:48 UTC: final review domain narrowing

Common repair first committed17190838e (uncompiled). Pending review follow-up
adds BOTH M1/M2 actual promotion tests, not only M1; declines cast_from_top,
land_from_top, invalid hand indices and staged exile sources for the hand-cast
proof domain. Added corresponding top/staged zero-work tests.

Root/standby targeted audit found caller-owned DVS dirty vector/meta/key/hard-key
containers could be mutated by an unexpected runtime continuation before reject.
All four now stand down, separately tested with sentinels. Later-installed
lc_handoff/cd_defer/p18_dvs/probe/oo/idh/profile frames similarly stand down;
late-defined SearchFramesInstalled avoids adding forward-incomplete globals.
Separate test seam checks all seven individually: rejected, zero APD work,
unchanged pointers/maps. Active revwave collector, CollectMemo, attack intent
and boundary/tutor-width probes also decline. Root explicitly preferred these
conservative standdowns over a new exception abort through APD destructors:
DrawTriggerFlush and others can resolve effects during unwinding. No abort added.
This can substantially reduce savings; no previous-arm performance claim carries
forward. Actual units/PGO/heldout/census/d8 remain pending. Build hold remains.

## Live checkpoint 03:51 UTC: source frozen; compile/unit and PGO queues split

Root reviewed17190838e +428a91ec765f6a4176fa6024c6ee105dcd08088c and found
no further source blocker WITHIN the narrowed domain. Authorized testing only,
not adoption/proof. Frozen src407fe5c34a3f380e7aff756bad08d78589b62728;
source hold REMOVED. Do not edit source/test files while this chain owns them.
Freeze metadata S/codex22-freeze.json records source and queues.

Moved ONLY unstarted build3974925 from BIG to small lane after exact audit:
sole child3974928 flock9, original source hold prevented any build from starting.
Old WAITING pair is not current: oldHO3974924 remains BIG and untouched, while
build3974925 terminated before work; status says MOVED_UNSTARTED_BIG_TO_ONE_SLOT.
New detached lanePID4009313, PPID1/selfSID/selfPGID, sole child4009319 flock10 at
03:50, queued AFTER existing lane jobs. Script S/codex22-build-lane.sh;
launcher stdout S/codex22-build-lane-launcher.out. One admitted slot/cap6GiB;
Release + unit compilation and focused/full execution ONLY. All compile/test
concurrency1 is lane-bounded, not deliberate simulation throttling. Trap appends
SOURCE_DONE rc; UNIT_PASS and DONE_SOURCE_UNITS on success. Verified source
completion/stage waiter cell190/session20917.

FULL PGO TRAINING IS A SEPARATE BIG STAGE (root correction). Detached
PGOqueue4010567, PPID1/selfSID/selfPGID, S/codex22-pgo.sh/status/pid and
-launcher.out. Waits UNIT_PASS without holding any lock, exits if source chain
fails, then flocks shared BIG. nproc training, memory-adaptive max compiler
concurrency, RSS18. Assert frozen src before either stage. Verified PGO stage/
completion waiter cell194/session6375. No duplicate build or simulation started.

MemAvailable13GiB/swapfree16GiB recovered. No scanner was alive; deferred
GLOBAL read-only reference scan retried detachedPID4009804, script
S/codex22-refscan.py (runs python3 scripts/check_references_safe.py), log/status/
pid under same stem. Verified completion waiter cell192/session84016. No
worktree cleanup until pass; only obsolete orchard-verify via safe wrapper;
NEVER orchard-old (oldHO depends on it). Owner timers6/9, inherited b17 waiter10
still live. Old combined queue waiters20/32 reference superseded buildPID and
must never be mistaken for new build completion. Shared standby acknowledged.

## Live checkpoint 04:04 UTC: global reference pass and obsolete cleanup complete

Detached global reference scan4009804/4009805 completed rc0: all209 checkouts
passed. Completion waiter192/session84016 closed successfully. Fresh targeted
audit found orchard-verify HEAD72f896d4 clean, no live PIDs, unpushed0/unlanded0,
all commits on origin. Used ONLY scripts/safe_worktree_remove.sh on obsolete
/workspaces/MagicDeckTester/.claude/worktrees/orchard-verify-claude; wrapper's
single-tree reference check also passed, removal rc0 session54250. Verified
path absent and removed from worktree list. Baseline orchard-old-claude EXISTS
and remains required by queued oldHO3974924. No other checkout removed.

Source/unit lane4009313 admitted04:02:15 UTC, child4021171. Release build
incremental27 actions active; no compiled verdict yet. PGO4010567 remains gated
on UNIT_PASS, then full-affinity BIG. Standby observed second30m fire04:04 and
all owners active; next04:34. Owner timers6/9 and waiters190/194 remain live.

Prepared S/codex22-census-run.py ONLY, not launched. It takes BIG after PGO_BUILT,
runs each of8 deck/arm partitions in a distinct process at nproc current affinity
(including fresh old references), records binary SHA256/source provenance and
strict per-partition rc, refuses duplicate output directories. This makes global
BF counters attributable to one deck/arm. No projected savings claimed.
Comparison replay-seed field corrected to job.seed + global_gi - game_index;
current heldout starts0 so no measured cells changed.

## Live checkpoint 04:20 UTC: compiled core and fresh validation preparation

Frozen source428/src407 unchanged. TurnSolver and DecisionProviders compiled
successfully; Release reached8/27, still live source chain4009313. Existing DP
enum arithmetic warning only; no compile errors. Unit and PGO verdict pending.
H/S has NO CG orchtwinverify/TWINVERIFY direct-APD wrapper; only guarded route
VERIFY counter path. CG's planned diagnostic-only followup is CG-owned, not an
H/S source change. CG18 focused PASS37cases1699assertions, full pending; that
source predates required Reclamation/common repair, not final shared validation.

Prepared downstream scripts ONLY, none launched:
- S/codex22-ho-run.py now uses S/codex22-validation.json: existing40heldout
  jobs18300games PLUS unchanged22tier rows5245games from d20/big.json, one BIG
  pooled batch62jobs23545games. Final-source tier rerun is necessary to regenerate
  slower d8 cases after the common repair; old b21's19rows are not a final list.
  BIG/full nproc affinity, RSS18, immutable PGO binary SHA256/source provenance.
- S/compare_codex22_tier.py compares tracked pre-Coin a92f296d1~1 wins with
  exact output accounting. One known unscored cell: hinata_regression_d3_s30001
  gi1, historically abandoned at existing2M-unit cap; GT contains0/2/3/4 only.
  Matrix and caps unchanged. Parser explicitly reports it; any newly missing or
  abandoned SCORED reference fails. No GT write/accept. Scores5244 known cells.
- S/compare_codex22.py now also emits per-deck base-old heldout net/turn gate;
  independent seeds/rows remain distinct from tier. Branch/d8 gates separate.
- S/compare_codex22_census.py requires full per-partition wins/counter footers,
  reports attributed decisions/candidates/work and all slower cases. Census runner
  also enables same-state CENSUS and guarded route VERIFY counters; zero mismatch
  receipt alone is NOT an independent equivalence proof. All scripts pycompile.

Next: finish current Release/unit chain, inspect focused/full actual verdicts;
PGO4010567 waits UNIT_PASS then BIG. Only after PGO success launch prepared pooled
validation and eight-partition census under BIG, derive final unique d8 proofs.
No new simulation/duplicate launched and inherited b17 g23 remains untouched.

## Timer observability checkpoint04:33 UTC

Added two detached primary timer processes using the parent-tested surviving
Popen(start_new_session=True, stdin=DEVNULL, stdout/stderr=file) pattern.
S/codex22-owner-timer.py:1800sec owner30m PID4034568; separate7200sec owner2h
PID4034569. Verified both PPID1/selfSID/selfPGID and actual5second
VERIFIED_HEARTBEAT at04:32:56, not merely a live tool handle. Read-only checks
record own job PIDs/states and build/PGO/oldHO stage status to S/codex22-
owner30m.jsonl and owner2h.jsonl; PID/launcher files alongside. Next actual status
fires05:02:56 /06:32:56 UTC. Active observer session89988 polls logs and owner
checks runs on each fire; attached observer may require replacement on handoff.
Prior tool timer handles6/9 left intact as secondary, no user process touched.
Detached timer process survival follows the verified interruption launch pattern,
NOT a closed-host/conversation wakeup guarantee. Shared standby remains required.
No simulation launched. Release saved; units16/410 at04:33, still1slot; no test
verdict. prepare_codex22_d8.py only prepares after fresh outputs, retaining arm
flags, deduplicating literal games and removing ordinary abandonment caps for
unbounded d8/b0 proofs. Before any launch check inherited g23 PID to avoid
duplicating the active old recovery.

## Short activation diagnostic04:35 UTC: complete, no activation claim

S/codex22-activation/manifest.json clones exactly Hinata smoke d5 s1001 gi39
from census base. Detached1small-slot queue4035715, engine wrapper4035734;
explicit one-thread/RSS3GiB cap for a SHORT diagnostic only, not a full pooled
comparison or PGO training. Canonical frozen Release SHA256
315b8ca3193771228842e6480171ac9d3d682e640e2e788294ce112ece5e7360.
Started04:35:28/DONE rc0 at04:35:32. Completion waiter checked actual exit,
logs/status/out/err under activation directory. T5,35,534units, BF218decisions/
3735candidates. Route compared0/dropped0/verified0; same-state compared0/drop0.
Thus NO fold activation or savings claim from this case; no further diagnostic
queued. Root+CG informed. Full compiled units and PGO/pooled/census/d8 gates remain.
Unit build23/410 after this run; source unchanged/frozen.

## Root-approved test-only freeze exception04:42 UTC

CG20 shared proof tests passed44cases2364assertions, including actual pinned
route/SS folds and both cache hosts. Its fixture correction exposed H/S's same
nonexistent card: new outcome fixture used Ornithopter, absent from cards.json.
Root approved ONLY changing it to implemented Soul Warden IF RFX TU not begun.
Verified: current unit log has no RFX action; RFX object and Ninja log timestamp
1797195287258860793 predate unit start04:29; no own cc1plus/c++/g++/as process
for RFX. Changed only test/unit/test_rfx_pipeline.cpp4354, creature23902.
Test SHA256e0697a8c6b99705727c8a6119c22bf4ba23f3008738955faf72596ac1191ec0f.
Production git diff--src EMPTY; HEAD:src remains407fe5c3. Frozen Release binary
unchanged. Freeze JSON records approved exception and file hash. No build or
inherited process restarted/canceled. Existing unit build will read corrected
RFX source when that still-pending action starts; other test/source files retain
their frozen contents. This is mixed build TIMING only, not mixed production
source: Release predates a test-only correction. Focused outcome assertions and
full tests MUST still pass; no current H/S test verdict.

## Accurate no-dredge proof fixtures, 2026-12-14 05:33 UTC

CG/root identified GameState::deck_has_dredge defaults true. ArmedState intentionally
retains general defaults for its many unrelated fixtures; the three new proof
fixtures contain only Bolt/Ponder/Loran's Escape, Orchard, Soul Warden/Priest and
Mountains, so their inherited true is inaccurate and declines Context before
the intended proof/frame assertions. Root reviewed the concrete three-line diff
and pools, approving ONLY explicit initial.deck_has_dredge=false in those three
fixtures. No production eligibility or assertion was broadened/weakened.

Immediate pre-write audit05:33:26: no RFX action in current unit log, no active
cc1plus/c++/g++/as for RFX in this checkout, object/Ninja lastmtime
1797195287258860793 predates current build. Current test hash matched the prior
approved exception. Applied exactly three lines without restarting the build.
New test SHA256d7f4c647d7f1c1392f9214db06236f12399624f397a3ff6bbb1b17d28ffb7073;
S/codex22-freeze.json preserves time/approval/audit/hash. HEAD:src407fe5c3 and
git diff--src EMPTY; immutable Release unchanged. Unit build216/410; focused/full
remain pending and MUST pass. Second actual primary timer fire05:32:56 verified,
all four owners running, queued jobs and completion watchers live, no next stage
ready to advance. Shared standby118 also actually fired~05:32, no takeover.
