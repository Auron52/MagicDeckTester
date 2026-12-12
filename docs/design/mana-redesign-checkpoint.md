# Mana redesign checkpoint — 2026-12-12

Worktree `.claude/worktrees/mana-proto-a`, branch `wip/mana-proto-a-20261210`.
Goal ACTIVE. Private prototype; no adoption, defaults, GT or mana-clean ledger changes.
Scratch `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8`.

## Validated / published

- Pushed through **f8f9e0bfe**. Includes actual Grove C correction, source cap
  reports, completed whole651 and exact usefulness reviews. PriorWindowsca138green.
- whole651 COMPLETE own0:177,000games/87groups; source98179/i91PGO. Fixed
  Hollow-policy main69:8better/58tie/3worse (Gods, Maze, Cyclone),43earlier/
  6later,0lost. Balanced same-pool CPU +10.5%, units1.001. Timing rows are equal
  ten-game chunks.71,000historical old outcomes/digests exact,26work-only
  differences. Every mean/later/FD raw result retained; quality bar FAILS.
- Grove actual d9a80366d passes focused1/18 and full6964,850cases/3,858,151
  assertions/0skips. Its staged2,000affected games preserve all play/finalFP;
  priorFD retained. Cap-report f1c611952 makes1,246skips/arm explicit in697;
  700reports both active menu/gate limits. Native play/work exact. Corrected
  Goblins is capped, not clean. Stage normalization78c8c71d0 uses canonical
  playable-exile hand4→11; no native-state change.
- PGO703 COMPLETE own0,360training jobs/9,526games, src
  a06a7cfdf15aed33b86ff0ca639757ed352ef6e9. Frozeni96PGO SHA256
  95e157349a2c4db0addbfcc676cd5a09ae7a14f28e81bce1748891cb341aa44b.
  Compiler712:1,360games exact wins/digests/work/finalFP; both sets of2prior
  FluctuatorFD identical. pgo703-712 archive670members verified and pushed with d8215273c.
- Recovery695:8of9new exact actuald8/b0 targets recover; Maze1060884 staysT7
  vsoldnormalT6.699shows oldd8 alsoT7 with exact A play/work; CPUopts off/each
  off and tailOFF do not restoreT6. This is a real retained useful line and a
  depth-dependent quality defect, not an established payment refusal.
- Recovery710 separately verifies exact main holdingOFF AA0761T3/0958T5 at
  actuald8/b0 with original normal digest/finalFP,0FD/cache. Older661 was holdON.
  FreshAA2HG and EDFstandard/2HG recoveries preserve actual format. No finite
  loss or severe normalFD is waived by those recoveries.
- Historical EDF565 COMPLETE results: both oldi79d8/b0T7,8.5h/game,0FD(enabled
  launchverified). Own-engine-exit receipt unavailable explicitly; all9raw members
  verified. No current-source/CPU comparison claim.
- Scoped Elves/Goblins/Mirror/Merfolk/Beasts/Niv utility reviews preserve every
  raw legal finding. Same-turn native lethal or explicit resource/damage bounds
  justify only the exact reviewed witnesses. No general provider prune/waiver.
  Reports106–121 and archived raw receipts retain all boundaries.

## Latest validated fix (pushed d8215273c)

- 757fcfc52 adds print-only returned-plan metadata; explicit718/full721green.
- 0e4e8db59 adds native EDF1199239 red729: originalT4/A T7 with actual
  profile/keep/eval/value artifacts. Archive regression729-red retains failed
  setup attempts as such, never as red proofs.
- Build731/i98 fixes capturable versus complete payment context. Capturable
  added plans use the same repair; both deferred snapshot sites capture the
  remaining SAFE context, including active-empty and abandoned state. Resume
  reinstalls it. No new flags, menus, limits or strategic branches.
- Focused732green/noFD. Full735:4,851cases/3,858,156assertions/0skips,own0.
  Native733 eightgames:239 restoredT4/exactoriginaldigest in standard/2HG;
  992 remainsT7 versusoldT6 withFD in bothformats. Original wins/work exact695.
- Normal734680controls: every win/digest/finalFP exact;four Awork-only changes,
  all original work exact. Prior2FluctFD unchanged,0board/enabler mismatches.
  Archive payment731-735370members verified. i98-source.json retains exact
  source/binary hashes and build-ownexit0. No C++ build currently live.

## Latest source: validated FIT horizon correction (this commit)

- Red741 build0/test1 reproduces an estimatedT6 with onlyT5 recorded but
  reporteddepth2. Correction743 reports actual FIT depth for complete/capped/
  retried/anytime/climbing lines. Existing deferred pass keeps its own depth.
- Initial744 test wrongly required the returned estimate to remainT6; after
  the fix a valid deferred pass supersedes it withT7 atdepth2. Final747 retains
  original failing horizon check, all9assertions pass. No unreported failed test.
- Full748 freshly rebuilt:4,852cases/3,858,165assertions/0skips,own0.
  Frozenmain i99SHAfb76f45054680491f9e5e1211dffc5813571793211c0fcca6baa6e743a14aa64;
  correctedtest i99bSHA4a6bc800f086bdc296615513001f6e903cf2471552154b3169952ae9017efb2e.
  i99-source.json/unit748.json retain source/build receipts. No C++ build live.
- Native745eightgames:239T4/exactoriginaldigest bothformats;992stillT7
  versusoldT6, now0FD. Old controls695play/work exact.
- All680 normal746play/digest/finalFP exact734. Correctedanalysis750 records
  only2Fluctwork changes16969→17725;0FD/cache. Initial746mixed rawfile
  baseline is retained, analysis750 uses734throughout, no games rerun.
- Actuald8/b0original/A1199992 allT5 in standard/2HG,749own0/noFD. Useful
  full-tailT5 line already recoverable by original; no original coverage miss
  or notable new-cost justification follows from this example alone.
- Archives edf737-74054members, horizon741-750401members, all verified.
  No new strategic branch/default/GT/ledger. Goal ACTIVE, prototype unadopted.

## Running / Windows

- All local731–750 checks/builds terminal, own exits collected. Red741/744
  intentional/overconstrained failures retained explicitly; final747/748 green.
- Windows48959842882 for pushedf8f9: unified43364 owned ONLY by functions5686,
  ci708.json/log/result. Windows48965977057 for d821: unified83589 owned ONLY
  by functions5808, ci739.json/log. Do not cancel/restart either watcher.
- After pushing this source, find its newest build with gh run list on this
  branch and watch with --interval60 --exit-status; a superseded queued build
  may cancel normally. Windows remains pending, not claimed green.

## Next

1. Continue quality diagnosis: Maze1060884 usefulT6 is lost at original/A
   actuald8 (bothT7). Other main means still fail. Preserve useful lines and
   evaluate raw legal/capped findings before exclusions.
2. EDF1199992 is a finite quality loss, not the earlier claimed verified-line
   execution loss. Original/A unlimited bothT5. A full-tail population
   recommendation requires its own EDF evidence; Gods/Cyclone's §99 broader
   adverse results rule out a global switch based on this one witness.
3. Measure notable costs against useful originald8/b0 misses; retain truthful
   legal-payment answers independently of strategic usefulness. The Cloud/Trace
   comparison is a scoped resource proof, not a blanket Cloud exclusion.
4. Keep Windows result watched and archive it in the next validated batch.
   No adoption, defaults, GT or mana-clean ledger changes.

Detailed report through §125. Goal incomplete.
