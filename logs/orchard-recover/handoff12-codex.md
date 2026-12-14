# H/S Orchard recovery: active continuity checkpoint12, 2026-12-14

CURRENT HANDOFF: [handoff13-codex.md](handoff13-codex.md), 2026-12-14 12:04 UTC.
All live-state assertions below are historical; R3 guard-stopped, b17 UNKNOWN after IDE reload.

CURRENT LIVE STATE (11:50 UTC; supersedes all historical IDs below):

- H/S2 ACTIVE, SAME concrete Codex goal unfinished. Exclusive worktree/branch
  orchard-recover-claude / wip/orchard-recover-claude. Parent root owns Triple,
  integration/landing; CG owns CG. No shared landing or GT acceptance.
- Root's combined landing MUST extend the proof guards for its new Triple
  upkeep-response/native-priority contexts and audit all additional physical
  cast-source flags (native exile/OWM). Those symbols are absent here; isolated
  H/S PASS does not certify the combined domain. Root owns that integration and
  fresh combined tests; never add undefined Triple symbols to this branch.
- Production428a91ec7, HEAD:src407fe5c34a3f380e7aff756bad08d78589b62728 remains
  FROZEN; no production fix needed for focused failure. Release27/27 PASS,
  immutable S/mtg-codex22-release. Common proof guards/defaultOFF trial unchanged.
- Fresh codex23 units PASS4913/4913cases,3,861,832assertions06:42:41;
  focused11/11cases1043/1043assertions PASS06:39:57. All4fullshards rc0,
  unit_par.sh one-slot execution. Immutable S/mtg-test-codex23 SHA256
  bfdfdda9e9e5f3a3e197a73c84c77c9b6fdef6d41bb88ca8866af77c2470d46d.
  Source/unit4090508 and watcher4090566/session86353 EXITED/drained normally.
- Fixture-only repair5a2af9f48 demonstrated by preserved codex22-paydiag.out:
  original board RRR payer uses Pools19001/19004, leaves Orchard19006 untapped;
  trial correctly declines. Original board now explicit decline subcase. Positive
  subcase marks bird19003/pool19004 tapped, leaving2Orchards+1Pool and forcing
  second Orchard payment; completion/extra exile/full real replay assertions PASS.
  Temporary diagnostic removed. Test SHA256815c172ad583c00844d411dd71d115651d6dcbcff9b2e369ac5f4ca9a25a0a92.
  Earlier root-approved SoulWarden/no-dredge fixture corrections remain.
  Failed codex22 binary/focused logs and diagnostic binary/logs retained immutable.
- Fresh detached PGO4092991 completed all3 stages PASS/DONE rc0 at10:58:14.
  Instrumented37/37 PASS; official96-game training4185282 completed normally;
  profile-use/LTO and final analyzer builds PASS. Completion4093093/session38879
  exited0/drained. Immutable S/mtg-codex23-pgo SHA256
  5d7b6af5bbdb21a4fa785d49c9906081b9aca2cab2d56cab381420e72c7e9eb7,
  25,280,952bytes; source407 unchanged. Wrapper4092991/build4178967 exited
  normally; moved to timer completed history. Training is not quality evidence.
  S/codex23-freeze.json records actual stage/unit/source/test/binary hashes.
  Old source4009313/PGO4010567 failed chain EXITED normally; no old training ran.
- Original final validation engine4194135 self-aborted on existing18GiB guard
  at11:10:29 rc137: rss18.03G, plan961M/1003M. Coordinator4094768/runner4193215
  exited137; completion4094802/session6649 drained normally. No external kill,
  source change, cap increase or quality verdict. Entire S/codex22-ho preserved;
  original artifact hashes in S/codex23-validation-r1/preflight.json.
- Exactly two completed jobs fully audited: Hinata2HG base/nr75games each,
  unique indices0..74; both digest7467bc6bede118fc/units4,664,242 and identical
  .wins SHA547da413204c89b554c966f816010a7c6ca1c23ed7c7ead7263d15911d0439ec.
  Remaining60jobs23,395games retain EXACT original job objects/settings. Resume
  manifest SHA9f2513f956a9837fa6573006687bc2be44edeba64e8059ef99e7bfa7c02c6c96.
  Original62job23,545game manifest unchanged, SHA
  ab2b60e420e274cc2238cc95033bc457a19c4701fd7d9a4bd6a2b4f4d4cf16af.
- First recovery attempt24workers also self-aborted rc137 at11:22:06 on same
  18GiB guard (rss18.00G, plan992M/1003M). Wrapper4722/engine4798 and
  completion4769/session86953 exited/drained. Entire S/codex23-validation-r1
  preserved; one additional75game Hinata2HG ns job completed, exact same full
  .wins SHA/digest/units as base/nr. Three complete jobs225games now audited.
  At24workers4m43 actual RSS15.75GiB+swap3.48GiB=19.23GiB committed; prior
  RSS-only projection was insufficient, no same-concurrency retry/cap increase.
- Second recovery attempt16workers8386/8388 ran11:23:35-11:35:59. Actual10min
  heartbeat16/16busy100%, no sparse tail. Memory still grew to27.36GiB committed
  observed peak (RSS+VmSwap), while RSS-only18GiB guard did not trip after paging.
  Root explicitly invoked existing USER resource-management authority ("I give
  you authority to do what is most appropriate here") and ordered stop ONLY8388
  to prevent measured host/swap exhaustion. Owner exactpidfd SIGTERM11:35:59.869232
  after exact fullargv verification; RSS17,134,972KiB+swap11,350,764KiB,
  MemAvailable450,140KiB/SwapFree6,136,364KiB. Receipt r2/termination.json.
  Protected3596487/unrelated2688203 untouched/reverified alive. Wrapper recorded
  DONE rc=-15 at11:36:03; completion8443/session40241 drained. Memory watcher
  9702/session6872 exited1 on terminal /proc missingVmRSS race; prior15s samples
  in r2/memory.jsonl intact. No engine or failed attempt restarted.
- Strict completed physical coverage now4jobs375games: previous3x75 plus Hinata
  base150, unique0..149/digesteb040be9a9921125/units15,343,054, .wins SHA
  b48920cab976523f51086cebc55758ef0683cc79f3506c7ad947e92a6d33fa60.
  S/codex23-validation-next-review/coverage-audit.json inventories ALL3attempts,
  full artifact hashes/receipts and exact unchanged remaining58jobs23,170games;
  remaining manifest SHA4b056b26e5c6f4cc03f661f9323ada9513daeb481eb56b50079d1c05f8c4ba26.
  Source407/binary5d7b6af unchanged; quality UNDETERMINED/incomplete, not PASS.
- Root reviewed/approved bounded strategy S/codex23-validation-next-review/
  strategy.md:8workers/full32CPUaffinity, samebinary/gameflags/18GiB RSS guard;
  --resume from FIRSTlaunch banks checksum per-game partials. Prior3commands
  omitted --resume, so only their4wholejobs375games are recoverable. Future
  partials are COPIED into new attempt directories, originals/hashes preserved;
  engine verifies identity/globalgi/seed/ceiling before reuse. No-progress hold
  after a guarded attempt banks no further games; no blind unchanged retry.
- New wrapper script next-review/run_guarded.py includes external exactCHILDpidfd
  SIGTERM guard: childRSS+VmSwap>=14GiB OR hostSwapFree<8GiB OR MemAvailable<1GiB
  twice. Admission>=16GiB available(14+2reserve)/10GiBswapfree, releases BIG when
  memory unavailable and rejoins. Missing/zombie process handled; monitor error
  fails closed on own child. Pure guard boundary/reset selftests PASS; actual
  disposablePython15259 pidfdSIGTERM rc-15/zombie+reapedmissing PASS11:42:02;
  protectedPIDs unchanged. Receipt next-review/guard-selftest.json. NO engine
  was used for that probe; source407 unchanged.
- Authorized detached recoveryR3 wrapper15371/selfSID launched11:42:21;
  completion15430/session40228 verified LIVE. Admitted11:48:06 after memorywait,
  engine17654 RUNNING8workers/full32CPUaffinity. Admissionavailable17,392,004KiB/
  swapfree18,666,152KiB; actualargv includes --resume fromfirstlaunch. Immutable
  source/binary/58jobmanifest and375game archive pins verified. At11:48:36 one
  checksum partialfile already held57records (provisional count, not a verdict);
  processRSS3,010,840KiB/swap0. Guard samples every2s, logs r3/memory.jsonl;
  r3/guard-provenance.json pins actualscript/selftest hashes. Timer tracks engine
  along withR3wrapper/waiter/b17/waiter/observer (six live jobs). Next actual10min
  memory/utilisation11:58:06, owner12:02:56. Strict62jobunion before heldout/tier
  verdict; census/d8 unlaunched. Partial records persist turn/digest/units/ms,
  NOT CPU or providerdiagnostics: no fullCPU/census proof from prefills alone.
- Bounded source audit found concrete retained-list paths, not heap attribution:
  function-local thread_local BpEnumEntry scratch153152 reset only before a new
  derivation/repopulated uncached153623; it survives cachehits/game boundaries
  because ClearPerGameCaches cannot reach it. Full lazy materialized t_ref150817
  also survives until next lazy call. Charged global planpool~1GiB/FSL0 cannot
  explain27GiB total alone; small freelist cap64MiB/thread likewise insufficient.
  Maps are cleared pergame but buckets/transient recursive lists and allocator
  retention are not equivalent to charged cache bytes. NO source/cacheflag change
  or proven allocation attribution claimed. Existing assembler r2/assemble.py
  requires updating to future successful host before use; tier comparator has
  optional uniondirectory argument, py_compile PASS. No comparison run yet.
- Old referenceHO3974924 DONE rc0 at10:24:10 (engine4177991); strict complete
  unique coverage10jobs/4575games PASS, S/codex23-old-ho-coverage.json. Old
  waiters3975053/3979153 exited and tool sessions34985/97198 are now reaped.
  Preserve immutable outputs; do not restart. Old cells20/32 are obsolete. Inherited b17 d8 engine3596487 still alive, finalHinata
  seed2025/globalgi23; DO NOT cancel/duplicate. Exact completion waiter3973550/
  session10047 remains completion coverage; old cell10 is secondary.
  Completed oldHO tool handles are reaped; no restart.
- Primary detached timers4093355(owner30m)/4093356(separate2h), PPID1/selfSID,
  actual heartbeat06:44:24. Observer4093438/session44897 LIVE. Actual30m fire
 11:32:56.054782 verified log+observer, all7then-trackedjobs alive. After stop,
  allr2jobs retired to completedhistory; R3wrapper/waiter now tracked alongside
  b17/waiter/observer, engine added only after verified admission.
  Separate2h actual08:32:56/10:32:56 verified; next30m12:02:56/next2h12:32:56.
  Dynamic config read on each fire; no timerrestart. Old4034568/69/89988 and6/9
  remain retired/secondary. No verified closed-host continuation.
- Shared same-type standby /root/continuity_backup acknowledged ownership/access;
  now detached timer4095203, actual06:48:59 selftest/heartbeat; observer265/
  session17949/PID4162976 via verified replacement cell265 (09:45; old212 retired). Prior118 retired
  after replacement verification. Actual ownership checks07:13:59/07:38:59/08:03:59/
  08:28:59/08:53:59/09:18:59/09:43:59/10:08:59/10:33:59/10:59:01 verified all4
  owners running; actual11:24:00 also verified; next11:48:57. Separate2h actual07:07:04/09:07:04/11:07:01
  verified; next2h13:07. No takeover.
  All4owners running at06:32. No recursive spawning, no closed-host continuation
  proof. Detached launch pattern survived actual agent-interruption probe only.
- Prepared ONLY: unchanged codex22-validation.json62jobs23545games, strict
  heldout/tier comparators; eight attributed census partitions and comparator;
  fresh slower->d8 preparation/runner/comparator. All candidate runners now require
  codex23-pgo.status and immutable mtg-codex23-pgo (py_compile PASS). Output/input
  series remains codex22. Validation now running as above; census/d8 unlaunched.
  Before d8 check exact inherited physical game to avoid duplicate. Every slower requires current-source
  d8/b0 recovery; per-deck heldout netANDturnsum<=0, +1 unacceptable; zeroextra
  branches target. No prior savings claim carried forward.
- Prepared census preflight found old job names lacked __old suffix and would
  make comparator drop their __gN game suffix. Corrected30unstarted old names
  ONLY, no physical settings/matrix change; S/codex23-census-preflight.json records
  exact rename audit. Census runner now checks arm suffix/full physical geometry
  before taking BIG, py_compile PASS. Verified30physicalgames x4arms have identical settings
  excluding name/flags; heldout10groups x5arms likewise PASS. Model-less omitted
  depth intentionally resolves builtin d5; old/new deck/profile inputs identical.
- Global reference scan PASS209; safe obsolete orchard-verify cleanup DONErc0.
  Baseline orchard-old-claude preserved and required by oldHO/census. Deck/profile
  inputs byte-identical old/new, no deck/cards.json tracked changes.
- Targeted read-only review of root02e39e1bc combat-budget repair completed:
  inspected DeadCrossMeter, native BoundaryFan::Cross and added scorer tests.
  No concrete blocker found in inspected paths: incomplete native crossings
  remain unscored, finite budgets charge them, null/unlimited meter stays inactive.
  Not an exhaustive certification; root owns source/tests/landing. No H/S edit.
- Targeted read-only CG overhead reviews:80d3983d2 moves existing ForeignContext
  decline before completed-list scan;0834f0c34 caches exactly the state-only
  graveyard-damage-source predicate in two stack-local classification hosts with
  no apply/callback changing state between reads. No concrete narrow blocker
  found; root owns integration. CG subsequently REVERTED0834 on measured CPU
  regressions in both run orders; guardhoist80d retained with full4918 PASS.
  Neither ported here; semantic review is not a performance/adoption claim.
  S/codex23-freeze.json records focused/full/PGO PASS, failed validation and resume;
  performance/recovery pending. Failed codex22 evidence remains intact.
- Read-only queued-training environment audit: CG pins TWIN_FOLD_SELECTED=0,
  ORCHARD_GREEDY_HOLD=0 and CG_ORCHARD_HOLD_EVAL=0 are absent from H/S source407.
  H/S base/tier flags{} match defaults and PGO4092991 has no inherited Orchard
  overrides. Own GREEDY_ORCHARD_READER_PAY_FIRST reader defaultsfalse; pay arm
  alone opts in per job. No mismatch found and no queued-script/source change.
- Two-hour progress audit08:34: exact goal still ACTIVE. Source407 clean/frozen;
  fresh unit PASS unchanged. PGO/oldHO/validation still gated, all ten tracked
  job/waiter PIDs alive in BOTH actual timer snapshots. b17 latest16.50h heartbeat
  one worker/plan673M of1003M; root cost latest6.17h heartbeat12/12busy/plan189M
  of277M, CPU advances/RSS2GiB. No final new result, no process touched and no
  duplicate work. Unit pass/queued work never completes the recovery objective.
- Root-assigned bounded READ-ONLY review of Triple f048c1ee priority collector:
  candidate nonspell span Suspend53875-53902, actual sac emitter53912 and
  activation/channel block53915-61185 precedes retained cast transforms61193+.
  Companion build48457-48489/append63939 separate. All inspected emitted kinds
  are non-CastFromHand; no edit of an existing spell action found in that span.
  Unconditional skip NOT certified: FinalizeFoldTags25200+ counts discarded
  source-key collisions; aura-host fold31865+ reads other actions' named targets;
  Chandra55811/55817 nests collect and a real payer probe. Root received exact
  boundaries, conservative native-domain/fallback obligations and an analytic
  Orchard-number1/Bolt-hand-slot1 tag-collision witness (NOT run). Keep top/free/
  exile source emitter48624+, lazy spell sac_x_credits48529+ and later spell
  transforms. No source edit/test/simulation; root owns any follow-up.

- Follow-up bounded READ-ONLY negative priority-menu review09:10: exact
  ActionHasInstantTiming(h1197) declines face_down, otherwise base Instant/Flash
  or adventure_face_name Instant/Flash when adventure=true; it does not choose
  Kicked/Bestowed faces. CollectedActionDef47565/61279 uses source base DB def.
  All returned CastFromHand sources are current hand, library.front, waived
  exile; later fresh Remand bases63155+ use current hand, other passes clone.
  Graveyard casts/pending flashback and companion retain different kinds and
  are erased. Scan all hand/top/exile base+adventure definitions therefore proves
  empty output (extra graveyard/sideboard scan only conservative false positives).
  Unconditional early return still NOT certified: nonspell Chandra55811/55817,
  matching-creature put affordability56423 and human activation57694 can invoke
  shared payer despite no eligible instant source. Payer reaches workctr::kPay,
  inherited line/payment context, audit, damage flush and trigger settlement.
  No demonstrated semantic receipt reproducer; no universal purity assumption.
  CollectMemoScope restores local TLS, but that alone does not close helpers.
  Exact findings sent root; no source edit/run/extra simulation. H/S source407,
  PGO4092991 WAITING_BIG and gate4094768 WAITING_PGO unchanged09:10; both timers
  and protected inherited engines alive. Goal reverified ACTIVE, unfinished.

- Root/user steering09:14: STOP speculative optimization investigations;
  source407 stays frozen. Preserve existing protected jobs/verified continuation
  and run only explicit existing correctness/performance/quality gates. Read-only
  closure list sent root: no demonstrated new-source correctness failure;
  units PASS, but fresh heldout/tier, branch census and all searched-slower d8/b0
  proof remain unmet. A batch PASS alone does not close census/recovery or certify
  combined Triple guards. Obsolete b17 gi23 is NOT new-source407 verification.
- Root intentionally retired obsolete cost7 PID3962919 at09:15:35 under its
  existing user batch-management authority via exact pidfd SIGTERM. Root reports
  rc143, 77 receipts/logs/hash/manifest preserved in its rb/cost7/
  retired-20261214T091535Z, gate UNDETERMINED/nonresumable. This is not PASS and
  no H/S process was touched. Original CG3949367 admitted BIG; H/S PGO4092991
  remains queued, root reports next after its existing comparator. Keep automatic
  validation4094768 and all immutable inputs/waiters intact; never duplicate.
  Protected b17 PID3596487 remains alive. Root/standby reported and acknowledged
  this ownership/resource event; H/S source407 and clean WIP are unchanged.

- Actual owner30m09:32:56.296654 observed through session44897: all ten
  tracked job/waiter/observer PIDs alive, unit rc0, PGO4092991 WAITING_BIG,
  oldHO3974924 WAITING and validation4094768 WAITING_PGO. Direct process/source
  audit09:33 preserves clean source407 and protected b17. No fresh result or
  admission, no extra run/edit beyond required continuity ledger. Next owner
  check10:02:56; independent two-hour10:32:56. Shared standby actual09:18:59
  separately verified, no takeover; next09:43:57/11:07.

- Actual owner30m10:02:56.003892 observed through44897: all ten tracked
  jobs/waiters alive, unit rc0, PGO/oldHO still WAITING_BIG and validation still
  WAITING_PGO. Direct source/process audit10:03: clean frozen407, protected old
  b17 remains alive. Next owner30m AND separate2h10:32:56. No new simulation.
  Shared actual09:43:59 verified all4 owners09:45; standby timer4095203 unchanged,
  verified read-only observer265/session17949/PID4162976 replaces212; next shared
  check10:08:57/separate11:07. Root considering an isolated combined-source
  candidate, not landing/adoption; exact closure list and integration constraints
  resent09:57. Preserve completed-serving-wrapper/raw-unfolded-cache proof domain
  and every standdown; root must add new Triple guards/source audit and run fresh
  combined tests. H/S remains explicit-final-gates-only with frozen sources.

- Fresh PGO ADMITTED10:24:47: PID4092991 acquired BIG and asserted source
  407fe5c34a3f380e7aff756bad08d78589b62728; child4178967 in detached SID4092991
  runs scripts/build_pgo.sh decks/Hinata 'decks/Stuffy Doll'. Stage1/3 instrumented
  build active, no training/PGO-use result yet. Compile2/32 CPUs (MemAvailable
  11872MiB,4GiB/compiler plus2GiB reserve), recorded memory exception; eventual
  training PGO_THREADS=nproc32/full affinity. Existing completion4093093/session
  38879 covers whole build/training/use chain; no duplicate/restart. Added child
  to dynamic timer config atomically10:26, preserving other ten jobs/waiters.
  Automatic validation4094768/session6649 remains WAITING_PGO and unchanged.
  Source407 frozen; root/standby informed. Required gate stage only, no source
  edit/new simulation. Next owner30m AND separate2h10:32:56.

- Required two-hour audit10:34: BOTH owner30m10:32:56.047617 and separate2h
  10:32:56.034047 ACTUALLY observed through44897. Same concrete goal ACTIVE;
  source407 frozen and correctness PASS unchanged. PGO instrumented stage7/37;
  wrappers4092991/4178967, cmake4179621/ninja4179622 -j2 active. New training,
  PGO-use build, heldout/tier comparison, census and fresh d8 remain pending.
  Next primary11:02:56/separate12:32:56. No adoption/completion claim.
- Old reference heldout completed: locked10:22:40, engine4177991, DONE rc0
  10:24:10, stdout BATCH done10jobs4575games. Strict all-ten wins-file audit
  found exact expected unique game indices4575/4575; report/hashes at
  S/codex23-old-ho-coverage.json. Manifest SHA256bdf85e51cd47239e2a3e5ce00bcfb02
  c3130a0e07f749bf3592157c2e391df42, immutable mtg-old SHA2562040d163cd88c25e
  18310cade0e4a634e8e81b915f6c96ef3a2ad6c67c49f472. Reference coverage PASS
  only; fresh candidate comparison still pending. Waiter PIDs3975053/3979153
  are gone and sessions34985/97198 reaped (separate final waiter rc unavailable;
  reference engine/status/full wins prove batch completion). Removed these
  completed three jobs atomically from live timer config, preserving exact IDs
  in completed history; eight live jobs remain. Never restart old reference.
  Protected old b17 untouched, not current-source proof. Root/standby informed.

- PGO phase transition10:43: instrumented build37/37 PASS. Training2/3
  PID4185282 (parent4178967, detached SID4092991) started about10:40:09:
  build/pgo-work/mtg --batch build/pgo-work/train.manifest.json --threads32.
  Actual CPU affinity32 verified. Manifest2jobs/96games: Hinata48 andStuffy48,
  seed7001/depth1/budget3 each. No Orchard env overrides; configured ordinary
  base defaults (greedy payer-prefix OFF), MTG_RSS_CAP_GB18. These are scheduled
  compiler training games, NOT heldout validation or quality evidence. Added
  trainingPID atomically to timerconfig10:43 (9livejobs). Existing full-chain
  waiter4093093/session38879 covers build/training/use; script starts next stage
  synchronously. Automatic validation4094768 remains gated. Source407 frozen,
  no duplicate/restart/new validation run. Root/standby informed. Shared standby
  actual10:33:59 checked all4 owners and build/protectedb17 live; next10:58:57.

- PGO phase3/3 verified10:48: official script advanced from training into
  profile-use+LTO; training4185282 gone, wrapper4092991/4178967 still active.
  Final build30/31 at10:48, no PGO_BUILT yet. Retired trainingPID to completed
  timer history atomically10:49; eight live jobs remain. Existing chain waiter
  covers final completion; automatic validation4094768 remains WAITING_PGO.
  Source407 frozen; no new run/source edit. Do not treat training as heldout.
  Root independently reports combined frozen candidate preserves H/S route slot,
  heurarm::Flag reader and direct CG seam; LAST_PRIORITY readers both defaultON,
  no conflicting defaults. Header reminder resolved as integration constraint,
  not demonstrated correctness blocker. No header change during either freeze;
  root owns combined validation and any eventual acceptance.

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
