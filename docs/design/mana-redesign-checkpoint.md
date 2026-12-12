# Mana redesign checkpoint — 2026-12-12

Worktree: `.claude/worktrees/mana-proto-a`, branch
`wip/mana-proto-a-20261210`. Goal ACTIVE; prototype only. No adoption,
ground truth, defaults or mana-clean ledger changes.

## Completed

- Source98179ab7a, src treefb18ab50ddd361b49c4938f94a7524a75787c9e6.
  Bound/price/lazy-reset flags remain defaultOFF. Full645:4,848cases /
  3,858,055assertions,0skips; test-only fortification646:1case/29assertions.
- PGO648 build exit0, training360jobs/9,526games. Frozeni91 SHA256
  abd384d656d572bf78a0fccb4323475dcd22f9217ed50a5129825e6204df5755.
- Parity649:2,724games exact outcomes/work/finalFP/price;0BOARD/ENABLER
  mismatch. Engine0, original checker1 (optional original walk_price),
  repaired analysis6540, no engine replay. Retains9known cyclingOFF FD.
- Diagnostic650:46games/control files exact638,0FD. Holding+price restores
  AA1060994. AA0761/0958 remain later; between-decision cache isolation
  alone does not fix Gods/Cyclone. Full-tail retains known adverse seeds.
- Merfolk658: exact retainedT4 board replay. Ready damage bounded8 vs17life;
  library Banneret→Vial blocks further access. Original and trial normal
  search both achieve earliest possibleT5. Evaluated for this witness only;
  raw payment reports retained, no universal prune or mana-clean claim.
- Recovery661/663: current-source full-game actuald8/b0 restores AA0761T3,
  AA0958T5, Gods0172T5 and Cyclone0419T4. Both drivers/engines0,0FD.
  Alchemist holdingON; native-tailON throughout. Normal finite losses still
  open. Cold human handoff660 is not native finite-result attribution.
- Published before this checkpoint: ca1383a85 (source98179). Windows run
  48940967495 SUCCESS verified by gh run view; watch98044/5300 own0 CLOSED.
  Previous95bed run48935815240 SUCCESS verified; queued94550 cancelled by
  replacement normally. No red verdict currently observed.

## Pending data correction

New test in test_mana_oracle.cpp intentionally reproduces Grove's missing C
mode. Build6640 /focused test1 (three failures); not yet a passing test.
Production/cards inputs unchanged. Staged-data oracle665 COMPLETE: all8gaps
and2continuation differences per payer disappear,20wins/digests exact, no665FD
check. Affected670 COMPLETE2000, engine/analyzer own0, owner5422 terminal:
all2,000outcomes/digests/finalFP exact,82work changes (41/arm), total work
3,706,983→3,704,532 perarm.2FD1060984 exactly match original-data651 controls;
0BOARD/ENABLER mismatch. Initial preflight failure before any engine is retained.
Archivegrove670/ byte-verifies411rawmembers.
Root data still cannot change until651analysis COMPLETE. Then apply verified
C-after-R/G correction, rebuild focused green and full no-skip units. Do not
publish the existing intentional red test without its correction. See Grove doc.

Companion fee reporting is local commit9f0cc88c8. Red667 and green668
retained;4,849unit cases/3,858,133assertions pass with one intentional Grove
skip. Source/control669 COMPLETE: all680 controls exact, two prior cyclingOFF
FD observations unchanged. Per payer:43ORACLE-GAP→5,236APPLY-DROP now visible,
90CONTINUATION-DIFFERS→4; every class retained. Archivecompanion669/.

Affected Beasts673 COMPLETE, engine/analyzer own0 (5446/5448 terminal):
all2,000outcomes/digests/finalFP exact,0FD/cache mismatch. Work differs in
3original/71trial games; totals+198/+2549, not cross-poolCPU evidence.
Work679 six selected source/compiler/check pools COMPLETE own0: oldRelease
andPGO agree, checkOFF/ON agrees; original3differences and A0350decrease
also occur on unchanged binary. A0008+104 follows the fee fix. CheckScript
consumes dropped-action reports, so do not call the fix universally
work-neutral. Historical/main-pool work accounting remains open. Same-source681 repeats
the exact five ten-game chunks with2workers:50outcomes/digests exact, four
work differences persist. Chunk size alone is not the explanation.681own0
collected5826/functions5526; archivechunks681/ retains all raw records.
Forced-pool682 also COMPLETE own0:1KB versus unbounded gives identical
selected outcomes/digests/work, no basis for a cache fix. Archivepool682/. In main651,
three original Beasts work counts already differ from whole553; do not
claim all71000 original work controls exact before final analysis.

Forensic674 COMPLETE own0,5455 terminal. Six exactT5 roots match669 board
IDs/taps/attachments, hand names and life, retaining originalT5 wins. The
236 dropped-fee and five003pump alternatives cannot beat those same-turn
wins. Scoped usefulness evaluated; no universal prune or raw-report waiver.
Five003checker gaps remain independently open. Diagnostics675/676 print
enginepump0/0/oil5 versus oracle+2/+2/oil3, Forest13 tapped by oracle;
continuation identity needs proof before reclassification.

Print-only ManaOracle.cpp change is DIRTY, source-specific build675 own0,
focused1case74assertions0. Frozeni93SHA256
 dee6a55b3157902f69efbdae973360f5925285b38c251e81400d9acd3bcbe835.
Diagnostic676 corrected own0, all retained play/work/FP exact,0FD/cache.
Initial676 CLI argument order failed before a game; preserved attempt0.
Old owner5487 was stopped before any tool/engine launch because cross-cell
load/store is snapshot based; replacement5495 correctly stopped on676's
first failure. Corrected676 owner98017/functions5499 terminal0.

Recovery678 COMPLETE own0,8957/functions5503 terminal. Eight exact normal
replays plus four full-game actuald8/b0 A checks. FreshAA1199101/1199728/
1199914 restore5/4/4; Jumbo1199785 restores3. All deep digests match original
normal wins; AA1199101 finalFP differs (retained), other3 match.0FD/cache.
These and selected earlier recoveries do not settle finite losses or means.
Archivefollowup673-679/ byte-verifies568rawmembers; reports111–112.

Native683 COMPLETE own0: four normal full games, both payers, Merfolk001T5
andMirrorwing006T4. Six printed root/arm matches verify IDs/taps/attachments,
hand names/life;0FD/cache. All48MerfolkT5 and sixMirrorwingT4 reports cannot
beat retained same-turn wins; fourMerfolkT4 reports use report106 bound.
Historical109ORACLE-GAP/arm now have scoped evaluated dispositions in
report114, not a new census/clean-ledger/legal-payment closure. Archiveuseful683/.

## Running — captured owners, do not duplicate or cancel

Scratch root `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8`.

- **whole651**:17700ten-game jobs/177000games, one matchedPGO pool;
  69reused standard decks+AA/EDF hold controls; fresh1000/arm standard and
  actual30life/2heads across8affected families. Fluctuator also has separate
  original-Hollow arm. Seed1199000–1199999 fresh; reused1060000–1060999.
  Driver3081422 /engine3081534, unified owner92614 ONLYfunctions5285.
  `whole651/{meta.json,manifest.json,batch.out,batch.err,wins/}`.
  Freshnproc32;16workers/RSS28 is recorded exception after actual32worker
  RSS137 failures on whole553/614. Actual16busy verified, not assumed.
- Analysis waiter: unified owner11357 ONLYfunctions5290, `finish651.py`
  waits captured driver PID, requires engine0/ENGINE_COMPLETE, then invokes
  `analyze651.py`. Requires all177000 records, all87groups and71000 reused
  original controls; computes same-pool balancedCPU and retains every
  later/lost result. Final meta COMPLETE only after analysis. No partial
  means are final evidence. Analyzer now also computes paired mean SE and fixed-Hollow-policy payer
  attribution via explicit raw-job aliases (original bytes unchanged); current
  analyzer enhancement is syntaxchecked. whole651-prep archive refreshed; previous analyzer/receipt preserved.
- **EDF565**: actuald8/b0 seed1040818, A-only hold0/1 on OLD frozeni79PGO.
  Engine2680249 /unified37184 ONLYfunctions4806. Two small slots;
  last heartbeat7h,2/2busy,~12GB, neither game complete. Do not infer a
  negative result from runtime or call it a currenti91 result.
- Reference safety scan COMPLETE, own0,74267/functions5519 terminal:
  all145checkouts/worktrees safe. No references modified by this work.
- Independent session-only two-hour status655: owner8112 ONLYfunctions5286,
  captured main/EDF PIDs. Handles overnight window too. Both waits verified
  live after compaction. Never replace this with a self-matching pgrep loop.

## Next

1. Collect whole651 engine and analysis OWN exits from their existing
   owners; repair analysis only if necessary, preserving failed receipts.
2. Inspect every deck mean, every later/lost game, all71000 original controls,
   fresh standard/2HG results and balancedCPU before recommending changes.
   Fluctuator payer gains must be separated from Hollow policy gains.
3. Root-cause remaining useful gaps and normal losses. Actuald8/b0 is
   required for claimed unrecoverability; no model refusal alone proves an
   engine impossibility. Evaluate usefulness before excluding a report.
4. Windowsca138 is verified green. Collect EDF565 and timer; retain source/version scope.
   Preserve all historical original control differences; separate work-only
   from outcome/digest changes. Correct actual Grove data only after651 and
   670 analyses are terminal, then rebuild focused/full no-skip units.
5. Archive final results, update report/checkpoint, push validated prototype
   batch to its private branch. Do not adopt or change defaults/GT/ledger.

Detailed evidence: `docs/design/mana-proto-a-report.md` §§104–114;
`logs/mana-proto-a/{pgo649,diagnostic650,merfolk658,whole651-prep}/`.
