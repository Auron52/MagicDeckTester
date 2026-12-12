# Mana redesign checkpoint — 2026-12-12

Worktree `.claude/worktrees/mana-proto-a`, branch
`wip/mana-proto-a-20261210`. Goal ACTIVE; private prototype. No adoption,
ground truth, defaults or mana-clean ledger changes.

## Last completed stage

- whole651 COMPLETE: engine own exit0; 17,700 ten-game jobs /177,000 games,
  87 groups. Frozen i91 PGO, source98179ab7a, src tree
  fb18ab50ddd361b49c4938f94a7524a75787c9e6. All71,000 historical original
  outcomes/digests exact;26 work-only differences retained. With Hollow policy
  held equal, main69:8 better/58 tied/3 worse (Gods, Maze’s End, Cyclone).
  Balanced same-pool CPU +10.5%. Timing rows are ten-game chunks; divide
  absolute printed times by10, not ratios. Adoption bar FAILS.
- Fresh AA standard/2HG improve in mean but each has3 slower games. EDF
  standard/2HG worsen; Jumbo standard worsens. All later cases retained in
  whole651/all-later.json. No lost wins. Individual d8 recovery does not settle
  finite losses or deck means. Fixed-policy attribution separates Hollow policy.
- EDF565 COMPLETE, old i79 PGO only: actuald8/b0 seed1040818 winsT7 with
  holdOFF andON. About8.5h wall per game. Full two-job completion footer and
  results retained; engine-own-exit receipt unavailable, never fabricate it.
  No current-source or cross-run CPU claim.
- Source fixes committed locally:9f0cc88c8 fee-drop reporting, cd9a5f991
  pump/oil diagnostics,78c8c71d0 canonical playable-exile audit normalization.
  Normalization i94 SHA256c72a0ec7405de4b38ad2dfc727b579dc0db4b89976cf33ee50457213ee45b269.
  Explicit build688 own0;4,849 unit cases/3,858,133assertions pass except the
  intentional Grove skip. Normal690:680 control outcomes/digests/work exact;
  two prior Fluctuator FD unchanged. Normalization changes no native play.
- Goblins691 normalized audit COMPLETE own0, original T3 native wins and
  digest/work exact old686. Effective hand11 includes7 parked cards.835plans
  per arm;400 checked,1,246 gate checks skipped per arm. No reported selected
  gap is NOT clean evidence: limits must be made explicit. Initial689 own137
  at3GB/default pool preserved;691 uses64MB physical plan cache.
- Grove670 COMPLETE,2,000 affected controls outcomes/digests/finalFP exact;
 82 work changes,2 prior FD unchanged. Grove665 staged data removes the8
  literal-C gaps and2 continuation differences per payer. Actual cards.json
  correction now applied only after651/670/690 COMPLETE. Still needs fresh
  focused green and full no-skip units before publication.
- Retained native utility evaluations and legal-audit findings remain distinct:
  reports106–114; artifacts recovery661-663,grove665,grove670,
  companion669,followup673-679,chunks681,pool682,useful683. No universal prune
  or legal-payment waiver inferred from a witness that cannot win sooner.
- Actuald8/b0 restores AA1060761/0958, Gods1060172, Cyclone1060419;
  fresh standard AA1199101/9728/9914 and Jumbo1199785. Standard is not2HG proof.
- Historical unchanged-source work differences persist in681; forced cache
  pressure682 did not reproduce a change. No speculative cache fix justified.
- Last pushed ca1383a85; Windows48940967495 verified SUCCESS. Later commits
  still local. Reference scan all145trees SAFE; no references modified.

## Latest validated source and findings

- d9a80366d applies actual Grove C-after-R/G data after frozen runs completed.
  Explicit build694/i95, focused1case/18assertions; full696 passes4,850cases /
  3,858,151assertions,0skips. Exact dirty-source patch/hashes retained in grove696.
- f1c611952 commits observer cap reports.697 gate probe emits1CAPPED/arm with
  1,246skips each;700menu limit10 emits both menu and gate caps. All native
  wins/digests/work remain exact691. No Goblins clean claim. Staged688-697
  archive verifies380members, capped70011; whole65135,595members verified.
- Recovery695 COMPLETE own0:18 exact normal controls,9 actuald8/b0 A games.
  Eight recover: AA0994holdOFF, three fresh AA2HG, four EDF standard/2HG.
  Maze1060884 staysT7 vs original normalT6.699 COMPLETE own0: originald8 also
  T7 with exact A digest/work; three CPU opts off/each off and tailOFF do not
  restoreT6. This remains a useful earlier line and depth-dependent quality
  defect, not a proved payment refusal. Four normal EDF FD match651, none deep.
- Native684/685 COMPLETE with12 root/class/arm groups matched; initial wrong
  Elvesg0 pair retained/excluded. Goblins old hand4prefix and canonical11cards
  verified. ElvesT3 bound4netmana/10readypower vs20; Mirror003T3 lacks haste
  funding. Scoped review only. Archives useful684-685 and recovery695-699.
- EDF565 archived with nine verified raw members; launch proves FD enabled,
  zero observed. Both oldi79d8/b0 gamesT7. Own-engine-exit receipt unavailable
  explicitly; complete footer/results are verified. Do not infer exit0.
- Trace704 COMPLETE own0 with four exact native controls.239 adds earlyCall,
  forecastsT4, but direct returned-line replay has noT4kill and native winsT7.
  Isolation706 COMPLETE own0: BP_NODE0 restores239T4/exact original digest;
  992stillT7.705parser rejected a process-global prefix-cache flag in a job
  before a game; failed attempt retained. edf704-706 verifies39members.
- Hypothesis to TEST: node-capable ApplyPlanDirect skips payment repair when
  PlanOpensBreakpoint matches hosted sites. Its ordinary prefix may dropCall,
  while complete returned replay uses a strict/SAFE certificate and castsCall,
  changing hand/library. Do not pruneCall or disableBP_NODE generally. Compare
  exact captured and complete outcomes before any implementation.

## Running — captured owner

Scratch `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8`.

- **PGO703 LIVE**, canonical `scripts/heavy_run.sh ./build.sh pgo`, freshnproc32,
  clean src a06a7cfdf15aed33b86ff0ca639757ed352ef6e9 at f1c611952.
  Driver3276953 /build3276994; unified83822 owned ONLY by functions5643.
  Metadata pgo703.json/log. Instrumented build complete, whole-suite training
  360jobs/9,526games running, followed by optimized rebuild. No C++ edits until
  the full build ends. Freeze this version even if a later fix supersedes it.
- All694/695/696/697/698/699/700/704/706 engines and earlier monitors terminal.
  Original695lane launch126 failed before engine; corrected bash launch measured.
  New long continuations require owned waits, not detached assumptions.

## Next

1. Finish703 and freeze i96/source receipts; inspect actual own exits/training,
   run focused current Release/PGO parity. No C++ edits while build live.
2. Reduce239 to captured-vs-complete state equality. Existing test hook only
   fills outcomes when pending: a nonpending capture can also differ from a
   complete apply, so cover that case. Test candidate rule: if an added plan
   needs a verified whole-line payment repair, use complete apply rather than
   capture an ordinary-payment prefix. No new branches or general host disable.
   Prove red/green, inspect cost and broad controls; hypothesis may be wrong.
3. Independently diagnose EDF992’s one-turn FD and Maze1060884’s retainedT6.
   Verify strict identical holding flags for every claimed deep recovery;
   earlier AA0761/0958 recoveries used holdON, whereas main651 is holdOFF.
4. Keep every raw selected/capped finding visible. Extend coverage only for
   useful unrecoverable lines with measured cost. No assumed exclusions.
5. Push the validated private batch and watch Windows; no adoption/default/GT/
   mana-clean ledger change. Last published ca1383a85, Windows48940967495green.

Detailed evidence `docs/design/mana-proto-a-report.md` through §120;
`logs/mana-proto-a/`. Active goal remains incomplete.
