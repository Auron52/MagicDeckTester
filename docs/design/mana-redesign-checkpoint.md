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
Production/cards inputs unchanged. Staged-data oracle665 is COMPLETE, driver/engine exits0. Eight oracle gaps
and two continuation differences per payer disappear; all20wins/digests
exact, one work count falls65units. No665FD check. Staged full-deck670 is
queued/running, owner53562 ONLYfunctions5411,2000games total/2small slots,
compared to complete Anti-Lifegain651 chunks; FD enabled, noCPUcomparison. See
mana-grove-colorless-mode.md. Apply data correction only after whole651
analysis finishes and the staged result is inspected; then green focused
test and validate affected quality. Do not publish a red unit test alone.

Companion fee reporting: red test667 reproduces an unpaid fee with zero
drop reports (build6670/test1). Initial build666 failed on CAPTURE macro
arity and was corrected. Two source sites now report the unpaid fee without
changing payment/application. Build668 is LIVE, owner77871 ONLYfunctions5406
(build plus focused green test). NO C++ EDITS until build terminal.
Source production is DIRTY in AIEngine.cpp/TurnSolver.cpp, and new Beasts
test is uncommitted; no passing new-source claim yet. Full unit suite still
contains the intentional Grove red test pending actual data correction.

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
  means are final evidence. Scripts archived under whole651-prep/.
- **EDF565**: actuald8/b0 seed1040818, A-only hold0/1 on OLD frozeni79PGO.
  Engine2680249 /unified37184 ONLYfunctions4806. Two small slots;
  last heartbeat6.5h,2/2busy,~10GB, neither game complete. Do not infer a
  negative result from runtime or call it a currenti91 result.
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
4. Collect Windows CI, EDF565 and timer; retain source/version scope.
5. Archive final results, update report/checkpoint, push validated prototype
   batch to its private branch. Do not adopt or change defaults/GT/ledger.

Detailed evidence: `docs/design/mana-proto-a-report.md` §§104–107;
`logs/mana-proto-a/{pgo649,diagnostic650,merfolk658,whole651-prep}/`.
