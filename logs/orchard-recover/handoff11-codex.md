# H/S Orchard recovery: Codex handoff11, 2026-12-14

## Objective and ownership

**UNFINISHED.** Complete Hinata/Stuffy Orchard recovery; no extra search branches
versus pre-Coin, every slower searched game recovers at d8/budget0, each deck's
held-out net <=0. Never accept GT to conceal a slowdown. Keep sound folds ON and
lossy/greedy trial settings OFF pending the user's decision. Active Codex goal
has exactly this objective; do not mark it complete on a queued build or handoff.

Exclusive tree: `/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude`,
branch `wip/orchard-recover-claude`. Parent `/root` owns orchestration/Triple;
`/root/orchard_creature_giving` owns `cg-orchard-claude`. Do not edit either tree.
Shared standby `/root/continuity_backup` acknowledged access and monitoring;
its live 30-minute timer is cell35. Parent will arrange replacement owner after
this context handoff. Only one owner may write or launch H/S work at a time.

Read root AGENTS.md/CLAUDE.md and authoritative `.claude/skills/mtg-rules.md`,
`mtg-ai.md`, `coding-conventions.md`, `regression-testing.md`,
`heuristic-optimization.md`. Parent ledger is in the Triple tree at
`docs/design/triple-orchard-codex-handoff.md`. H/S tracked evidence ledger:
`docs/design/orchard-deck-slowdown-recovery.md`. Prior handoff10 has full user
rulings and older b21 mechanics; its pending unit/census/tier work is superseded
by the exact stages below, not discarded.

## Host constraints and continuity

Scratch root **S=/workspaces/MagicDeckTester/build/scratch/claude-orchard**.
Big lock `/workspaces/MagicDeckTester/build/scratch/claude_box.lock`; ONE big
process. Small jobs use `bash scripts/box_lane.sh --slots <=2`. Engine cap18GiB,
always <=20GiB. Check available memory before compilation/runs. Never timeout
or cancel inherited/user processes. Never touch PRIMARY or protected Codex
PID2688203 or Coin launchers2760531,2761584,2775190,2805337.

Owner has live recurring30-minute/two-hour timer cell3; completion waiters cell6
(inherited b17 tail), cell53 (old heldout, session68963), cell69 (build/unit/PGO,
session89382). These exist in the active conversation only. Host exposes no
automation CREATE and cannot guarantee wakeup after a closed session. Parent
knows and keeps its turn open. Replacement must arm/verify its own timer and
waiters and reconfirm backup before launching long work. Do not claim detached
shells guarantee overnight continuation. All long commands below are already
launched; inspect first, never duplicate.

## Exact live jobs at 02:21 UTC

* Inherited b17 final d8 game: engine **3596487**, parent3593345, elapsed10h21m,
  reserves2 small-lane slots despite one active game. Command `$S/mtg-b17 --batch
  $S/val/new_d8b0.json --threads 2 --game-log-dir $S/val/newd8w`; stdout
  `$S/val/new_d8b0.out`. g23 pending; completed 2HGg72 T5 and smokeg22 T5.
  DO NOT kill/duplicate. g23 is absent from the newer b21 slower set.
* Root big-lock holder now Triple/Hinata cost batch engine **3962919**, parent
  3962915, started02:15:51, active12cores. Root no-topgate diagnostic build
  session88125 queued next. Triple lazy VERIFY finished rc0, 81,455 lists /
  21,425,557 entries, zero mismatches, T8. Coordinate with root; do not steal lock.
* CG frozen endstep build18 shell **3953777**,2 small slots, many shared-header
  objects (426). CG will report focused/full verdict. Their source remains frozen.
* Our pre-Coin heldout launcher **3953692**, session68963, waiter53:
  `bash $S/codex22-old-ho.sh`. Marker `$S/codex22-old-ho.status` WAITING.
* Our frozen build launcher **3959681**, session89382, waiter69:
  `bash $S/codex22-build.sh`. Marker `$S/codex22-build.status` WAITING.

Old heldout script acquires big lock FD9, runs `$S/mtg-old` from
`/workspaces/MagicDeckTester/.claude/worktrees/orchard-old-claude` (HEAD8513f5506),
MTG_PGO=0, RSS18, nproc32, manifest `$S/codex22-old-ho.json`, wins
`$S/codex22-old-ho/w`, out/err.txt in that directory. 10jobs/4,575games:
Hinata+Stuffy d0seeds7007/9009, searched/2HGseed7007. The child closesFD9;
parent may release its own lock once last heartbeat shows only1–2 workers and
keeps the tail alive. No external unlock of inherited open-file descriptions.

Build script takes big lock, checks available memory and records maximum safe
compile workers (4GiB/engine frontend,1.4GiB/unit frontend,2GiBreserve,nproc cap).
Builds `./build.sh` Release -> `$S/mtg-codex22-release`; explicitly builds current
`./build.sh release -- --target mtg-test` -> `$S/mtg-test-codex22`; runs focused
four mechanism tests -> `codex22-unit-focused.out`; full sharded suite via
`UNIT_PAR_DIR=$S/codex22-unit-all bash scripts/unit_par.sh ... $(nproc)` ->
`codex22-unit-all.out`; then PGO+LTO via `./build.sh pgo decks/Hinata
'decks/Stuffy Doll'`, PGO_THREADS=nproc -> `$S/mtg-codex22-pgo`. Logs named
`codex22-{release-build,unit-build,pgo-build}.out`. `set -e` stops on failure.
Inspect before proceeding. Unit parser occasionally rc3 with all shard rc0 due
interleaved duration output; examine exact shards/counts, do not assume PASS.

## Frozen source and changes

At queueing source commit **ef726cc59**, latest doc HEAD **1a3e798d2**.
Source clean; do not mutate during build. Local coherent commits after prior
owner:10ff1bb9a takeover ledger;2b3537897 crossroute identity fold/unit;
6187b39b0 greedy payer-prefix trial OFF;1a1432475 observer guards;
28be069e6 exact tap/no-tap fold;9a2cd0ef7 checkpoint;ef726cc59 endstep;
1a3e798d2 frozen-build ledger. They are verification-pending work, not acceptance.

`src/ai/TurnSolver.cpp` new default-ON `MTG_ORCHARD_ROUTE_DEDUP`:
normalize Orchard taps first preserving order, ignore value/prefix provenance
only if prefix hand_numbers==root HandCardNumbers, normalize tap equivalence
tags and DB-entry cached def only; compare all other plan/action fields. Drop
collected copy only after **production ApplyPlanDirect of BOTH original plans
and full boardid::BoardsEqual**. Keep ordinary copy. This guard handles owned
prefix taps preceding early puts/convoke/etc whereas selected taps run later.
Diagnostics `MTG_ORCHARD_ROUTE_DEDUP_VERIFY`. No unsupported timing assumption.

Default-ON `MTG_ORCHARD_TAP_SAME_STATE`, ported CG e00161624: remove explicit
Orchard taps, exact normalized rest, ApplyPlanDirect pair, clear only permanent
scratch mana_flex then BoardsEqual. Drop tappedcopy, retainbare. Both folds skip
human, manaoracle hook, deferredOrchard observer; RevealLogPause avoids replay
pollution. New outcome-set unit toggles each separately and checks complete
applied-state set equality in both directions. Watch runtime/branch effects.

Default-OFF `MTG_GREEDY_ORCHARD_READER_PAY_FIRST` lives inside GreedyPermit only.
For chosen first Soulfire, applies selectedbanks/land to scratch, demands real
bill is pureR, probes TapForCostDirect, identifies actually-used plain untapped
1yield Orchard IDs. Requires an existing collected candidate with same literal
casts/subdecisions/owncount and prior banks, adds only neededR banks, never
replaces winning with nonwinning. Handles partialprefix which old PROMOTE did
not. It is an orderheuristic, NOT sound dominance, and must remain OFF unless
user approves after heldout data. Legacy PROMOTE stays OFF too. HeuristicArm.h
enum/name table includes all3newslots.

Soulfire defect: targets declared before payerOrchard creates Spirits. In b21
~30/39 slower d0 games exile1–3 fewer. s1001gi516 sameT4 board: preCoin7exiles
winT4, b21 partialprefix6exiles winT5. Declaration currently includes ALL opposing
creatures; extra pre-tap Spirit also shifts positional damage onto own targets.
Thus arbitrary pre-taps are NOT exact twins or universal dominance. Do not
"fix" by greedy searched payer or blanket allOrchard prefix.

Endstep **ef726cc59** cherry-picks CG63c3d239c, reviewed by root but newtests
pending. Shared ManaPayment::PerformOrchardEndStepTaps snapshots unused IDs,
uses real HumanPreTapOfferFor/ApplyKruphixBankTap, choosesG ifoffered; preserves
Kruphix/Omnath retained mana. GameEngineEndStep after all triggers/finalResolve
callshelper+ResolveStack. Rollout after endsteptriggers/LegendSBA callshelper
and credits immediate lethal tocurrentturn. Old next-own-untap backstop remains.
Conflict resolution retained existing H/S OrchardPreTapForCreatureCost helper.
Only newCGtest was imported, using local equivalent fixture; no unrelatedCGtests.
Unit covers2unused+1spentOrchard nonlethal2tokens, no doublemintbackstop,
Reclamation latelethal T4, Kruphix retention. CG shared-reader consolidation
request can wait until source must change; do not gratuitously rebuild now.

## Completed evidence

Inherited chain21 DONE rc0 Dec14 01:56:07,5884sec,42jobs14,194games. Binary
`$S/mtg-b21`, frozen f3fd0c213. Full comparison preCoin GT a92f296d1~1
(fa578a6cb), nonwin9, via `python3 $S/deckagg.py $S/tier_b21`:

| group | games | slower | faster | netgames | summedturns |
|---|---:|---:|---:|---:|---:|
| Hinata d0 |2000|39|25|+14|+17|
| Hinata searched+2HG |634|17|28|-11|-8|
| Stuffy d0 |2000|2|8|-6|-11|
| Stuffy searched+2HG |610|2|0|+2|+2|

Perdeck total turns Hinata+9, Stuffy-9. Still unacceptable Hinata slowdown.
Heldout b21 (`$S/ho/abcmp.py $S/tier_b21/w`): EDF rescueOFF nue identical2175;
Soulfire countOFF nos Hinata d0same2000, searched2257slower5faster,
HG753slower0faster. Exactrescue vs b19b widen-only searched0slower2faster.
LegacyPROMOTEON b19b heldout d0 31slower21faster, searched0/2,HG1/0;
tierb21 ON34/24 versusOFF39/25. Do not switch from this incomplete evidence.

Census b21 completed same17Hinata/13Stuffy manifests,1lane, BF_CENSUS and
ROLLOUT_STATS ON. Compare oldRelease to candidateRelease (not walltime across
compilers). `python3 $S/census/ccmp.py hold hb18 hb21` and `... old sb18 sb21`:

| deck | preCoin units | b18 | b21 | preCoin candidates | b21 candidates |
|---|---:|---:|---:|---:|---:|
| Hinata |1340828|2070151|1583885|514625|639383|
| Stuffy |215430|341084|341084|55282|74440|

Hinata b21 decisions47448 mean13.4754 max4236, greedySubsets3586786,
searchSubsets905398. Stuffy decisions14373 mean5.17916 max156,
greedy172710/search131707. No-extra target not met (1.181x/1.583x units).

## Required next actions

1. Inspect status/PIDs/waiter output; do not duplicate queued builds or oldbatch.
   On build completion inspect focused and full units, fix any real failure,
   rebuild affected targets. Current pending owncount unit from handoff10 is now
   included in focused pattern. Source changes require new frozen compiler/PGO.
2. After PGO launch prepared `$S/codex22-ho.json` (40jobs18,300games) under
   sharedlock. Base bothsoundON/greedyOFF, pay trialON, nr bothsoundOFF,
   ns tapSameOFF/routeON. Inputs `$S/codex22-ho-spec.json` and `$S/ho/mkho.py`.
   Both decks d0seeds7007/9009 and searched/2HG7007. Compare baseagainst oldho
   matchingnamedrows forperdeck net<=0 (games AND turns), nrvsns isolatesroute,
   nsvsbase isolatesSameState, payvsbase greedytrial. Existing abcmp labels
   lever-off signs; build explicit old/new comparator ifnamesrequiremapping.
3. Re-run census on frozen Release with soundfold ON/OFF and VERIFY; compare
   units/candidates preCoin. Record proofcounts/mismatch0, not just means. Chase
   residual extra branches soundly; never collapse real Soulfire owncounts.
4. Final b21 slower set has19rows/16unique literal games. `$S/mkd8.py
   $S/tier_b21 $S/d8b21.json`; use prepared `$S/d8b21-unique.json` and aliasmap
   `$S/d8b21-aliases.json`, avoid duplicate expensive d3/d5samegame. FinalPGO
   d8/budget0 everyrow<=preCoin. Do not duplicate inheritedb17g23. Dedupaliases:
   smoke1001g4d3+d5, smokeg22d3+d5, reg2002g72d3+d5.
5. Record exact evidence and decisions in tracked slowdownledger; coordinate
   commonfunctions with CG/root, commitcoherent batches and push ONLY ownwip
   branch. No sharedpush/queue, no rewriting pushedcommits. Keepgoalactive until
   allcriteria actuallypass or authorizeduserchangesobjective.

## Cleanup checkpoint

Old handoff10 explicitly requests removal of obsolete orchard-verify-claude.
Audit02:21 (minage0 for explicitcleanup) proves clean, no processcwd,0unpushed,
allpatcheslanded. Currentglobal reference scan session26757/PID3965478 is
running, output `$S/codex22-global-reference-check.out`; waitrc0 then use ONLY
`bash scripts/safe_worktree_remove.sh /workspaces/MagicDeckTester/.claude/worktrees/orchard-verify-claude`.
Never remove orchard-old-claude: queued reference batch uses it. Parent's prior
all209scan also passedrc0, no cleanupperformed. Complete this smallcheckpoint,
update this section and ledger, commit/push theverificationpendingbatch, notify
parent exact newHEAD and transferownership explicitly before endingownerturn.
