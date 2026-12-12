# Mana redesign checkpoint — 2026-12-12 15:11 UTC

Worktree `.claude/worktrees/mana-proto-a`, branch `wip/mana-proto-a-20261210`.
Goal ACTIVE. No adoption/default/GT/tier/mana-clean ledger changes.
Scratch `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8` (S8).
User expects exclusions to be evaluated, not assumed; verbatim rulings in handoff.

## Source and validated artifacts

Published **1b05d4c21**, source tree **20e72b128f62a0ed40a05cf092beed9f1229f502**.
Reports122–129 retain captured SAFE payment, actual FIT proof horizon, per-game
aspiration and current-round crossing/end-step corrections. Maze884 actual8
recoversT6; Soulstoke/Awakening authored actual8 misses recoverT3. Focused
crossing census0searched gaps. Inwin verifier0hits is not general cache clearance.

- i105 Release `mtg-i105-endstep-ready` SHA
  `3dbea06c628bc699342309fc11c8dd1ea2498715276c345694ef4cdf2fa81b41`.
  Fresh full792:4856cases/3858295assertions/0skips;680controls791 exact
  play/work/finalFP versusi104; noFD/board/enabler mismatch.
- Canonical PGO796 COMPLETE own0,360trainingjobs/9526games. i106
  `mtg-i106-pgo` SHA `0cedd23746154d83c40034ccb708c0ebb4837ef4f1d6a5d4b53e78df788d5bf3`.
  Compiler7971360games and native79928games exact play/work/finalFP.
  Coverage80012actual8 games retain four useful original misses:
  Elves1060003 4→3;AA1060196 5→4;EDF1060774 4→3;Merfolk1060546 6→5.
  Same-policy AA/EDF held controls preserve their differences. NoFD/mismatch.
- Grove i107 is now **validated, awaiting this checkpoint's commit/push**:
  gain × OpponentHeads; original-payer fixture with ScriptedSweep/setup/value/
  heurarm RAII. No new branch. Focused20assertions; fresh full8134857cases/
  3858315assertions/0skips. Engine SHA
  `c711e5279fa32408e65be2b1c20476a7ec4410d96110b6ca8510d2a885c31f0f`.
  i107-source.{json,patch},green807.json record exact source/base/build hashes.
  All807/813/827/828 drivers terminal0, owners6154/6177/6265 collected.
  Population stays immutablei106. No local build remains active.

## Live jobs — one owner per tool session

| Stage | State / tool owner | Actual process / receipt |
|---|---|---|
| whole798 | LIVE unified58222, ONLY functions6091 | driver3515841 /launch3515977 /engine3515988;whole798/meta.json |
| finish814 | waits798 engine then analyze798.py;unified81373, ONLY functions6180 | driver3595860;finish814.json/analyze798.log |
| recover825 | waits completed798analysis then all-regret actual8;unified56395, ONLY functions6249 | driver3632032;recover825/meta.json |

798 passed12300/17700chunks; still live, no complete means/CPU/FD claim.
Do not restart/cancel or launch duplicate dependent stages. Collect every real
terminal exit; none of the pending outcomes is assumed. Binaries freeze after build.

whole798:177000games/17700jobs/87groups, exact651manifest and balanced10game
arm ordering. All cohorts reused; fresh_* labels are historical, not newheldout.
Fresh nproc32, measured16worker memory exception (prior32worker RSSguard137),
RSS28GB. Whole651177000games/+10.5%CPU describes historicali91, noti106.
Current per-deck means, every later/lost/FD and canonical ab_wall CPU are pending.

recover825 derives **all** later/lost comparisons including holding/fixedHollow;
runs both arms actual8/b0, deduplicates exact jobs and records both normal-old
and original8 recovery.2smallslots/16GB process cap: priorEDF8 used~6GB/game,
fresh nproc recorded at launch. This backstop never waives per-deck means.

## Completed checks / evaluations beyond published source

- Grove red802: manual coloured tap winsT3;2HG sweep leaves1life/search8T4.
  One-head passes. Build/test exits0/1. Required scaling fix builds807.
  Targeted affected811320before/after games complete, all win turns fixed;
  heads1 exact play/work/finalFP. Four2HG AntiLife seeds differ only in
  opponent life per trace828, both payers;09work -184/arm. NoFD/mismatches.
  Scope803 reads all17700provider banners: eight2HG providers inherit false
  OpponentLifegainUseful; affected AntiLife/ModernRW absent there; heads1×1.
  Statement reachability is not patched population or CPU equivalence.
- Native finite805 Gods1060172 exactly matches live pair:old6/A7 inclwork/play.
  Actual8 recovery804 both5/digest e4bb269dc8446c67/83547units.810Cyclone1060419
  both4 and Jumbo1199785 both3, matching paired play; noFD/mismatch.
- Codex replay806 is a bounded utility review, not sweep/signoff. EarlyT2Magus
  default handback stopsT2 with explicit old-payer PROVEN NO-WIN throughT8,
  searched8/17184244units. Decline optionalT3upkeep then auto8 wins6; existing
  MAGUS_UPKEEP=0 searched-main diagnostic wins5. Do not call it wasteful.
  Root original/A already8→T5, not a new unrecoverable root game. Loot-prefix
  auto8 gives7 bothpayers;holdT2 gives6. Full CSVs/limits in standalone review.
- GDB815/corrected817 identify life535 extra1 as **Canyon reactive sacrifice
  dig**, not Staff ability. Actual board:threeCanyons+Mountain, noMystic.
  Wargear/Canyon retains ScriptShort;Staff/City passes; all817engine exits0.
  No useful offensive route in exact Mountain-only state. No compoundStaff
  development justified solely for it; genuine paid continuations stay open.
  Failed816 third control uses absent ManaConfluence, driver1/engine exit
  unretained;no result claimed. Standalone frontier review preserves limits.
- FD_TRACE819 engine0/checker1: exact finite wins/digests, Awork146427 vs
  untraced146481(-54). Analysis820 records observer perturbation, not exactwork.
  Native805A has1872all-prefilter refusals,0paid admits/certificates; zero
  admits is not identical-menu proof or evidence newplayablebranches caused loss.
- Scope822 actual6/b0 old/A both5/same804digest/83547units. Full-tail finite6
  originaldigest but95174units;323positive consider answers, not purecache
  attribution. All3games/driver0;noFD/mismatch. No policy change adopted.

## Exact next steps

1. Grove807/813/827/828 validation complete. Commit/push its code, fixture,
   updated docs and six evidence archives to the private branch; watch new
   Windows run, recording own exit. No source-pending or red-only push.
2. Prepared `tag823-{test,source}.patch`/tag823-prepared.json are **not applied**.
   After Grove checkpoint, apply test-only and record intended red after an
   explicit unit build. Source trial tags AugmentGenerationOn at BuildSimKeyBase,
   retaining original/native keys and unchanged numeric tag; diagnostic native
   bit stays unchanged. Nested-domain test uses existing MidTurn/Dedup interfaces.
   Build/green then selected finite/actual8 controls first. Keep only if useful;
   no automatic cosmetic hash change. If promising:fullunits/680controls and
   full per-deck PGO means/CPU. No new strategic site/flag. Scope in budget doc.
3. Collect798/814/825, inspect complete means, all later/lost/FD and CPU, archive
   full raw. Keep exact frozen-binary attribution after Grove/key trial changes.
4. Next uncapped coverage case needs actual usefulness and original8/b0 check.
   Caps/unmodelled stay open, not clean. Deferred state-level retained-kill audit
   idea is in strategic-exclusions; no implementation or oracle waiver.

## Evidence / safety

Uncommitted archives: pgo796-800778verifiedmembers;utility802-810145;
frontier815-81726;trace819-82016;scope82214;grove807-82887. Read actual receipt before citing.
Reports130–135 and standalone reviews retain failures/limits.
Reference808 COMPLETE own0,145trees safe at14:19:55;functions6160collected.
No viewer or references edited. Run safety scan again before session close.
Windows1b05 run48975290885 GREEN/watchown0 at14:16:48,6060collected.
5106run48967822539green;superseded55d7cancellation is not sourcefailure.


partial826 named complete1000pair blocks:Gods5.541→5.542 (only0172later,
0earlier);Cyclone4.737→4.738 (only0419later,0earlier). Their finite means
still fail. Maze0outcomes yet/not dispatched; no Maze mean. This is scoped
outcome-only data, not completed whole798/CPU/FD. Canonical key trial has
concrete current targets but still needs controls/whole-deck validation.
