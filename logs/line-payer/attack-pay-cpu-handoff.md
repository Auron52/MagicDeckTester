# Attack release CPU cut: handoff (2026-12-26, ~04:00 UTC)

The goal is to cut the attack release's CPU (round 3: about +8.5% on the dork decks) without changing any play decision.
The brief, the USER rulings and the repo rules are below. The mechanism and the previous A/Bs are in
`logs/line-payer/attack-pay-report.md`.

## Branches and commits

- `wip/attack-pay-20261225` (worktree `.claude/worktrees/attack-pay`): code = `48ac93c0e`. Commits: report `34d1cd4cf`,
  Windows CI green `3f783eb62` (run 51881809145, by the previous agent), and this handoff.
- `wip/attack-pay-cut-20261226` (scratch worktree `.claude/worktrees/attack-pay-cut`, pushed): **WIP `e4bb18aba`** on
  `34d1cd4cf`. This holds the cut. It is **NOT exact yet** (see below), so it is not on the main wip branch. Once it is
  exact, cherry-pick it onto `wip/attack-pay-20261225` and remove the scratch worktree with
  `scripts/safe_worktree_remove.sh` after `python3 scripts/check_references_safe.py`.
- Baseline binary: `build/scratch/attack-pay/mtg.c0base`, built from `48ac93c0e`. It is **byte-identical to `mtg.ab3`**,
  so the round-3 digests in `build/scratch/attack-pay/r3_ab.out` (base/rel/relnr, 18 decks) and `r2_ab.out` (base/rel,
  22 decks; rel digests are equal to round 3's) are valid 48ac93c0e references. Seed 9450001, 500 games.

## What the WIP cut does (e4bb18aba)

- New header `src/ai/AttackPayCut.h`. I added it so that `ManaPayment.h`, which 155 TUs include, is unchanged.
- **Record.** The payer's own apply runs with `atkpay::t_rec` armed (`ApplyPlanDirect`). Every outermost payment on the
  apply's board (`TapForCostShared` and `BatchPrepayMainCasts`, the same sites as `HoldHere`, via `RecHere`/`RecPay`)
  stores a footprint `Sig`. The footprint holds: our permanents tapped or used up (sorted), the floating pools, both
  life totals, the battlefield size and `ok`. It also stores a work-witness snapshot `Ctr`.
- `last` = the last recorded payment that tapped an intended attacker. With `last < 0`, the re-apply is skipped
  (`cut0`).
- **Compare.** `atkpay::HoldPay` computes the same footprint for each held payment and compares it with the record.
  A mismatch, or a line-payer restart (`NoteRestart` in the restart loop), marks the re-apply diverged, and it runs as
  before. If payment `last` matches, HoldPay throws `atkpay::Cut`. `ApplyPlanDirect` catches it, swaps the payer's
  end board back in, restores the outputs (`ApplyRewind::RestoreOutputs`), and restores `AtkRelOuts` (the
  publish-on-exit globals: `g_apd_last_dug`, `g_apd_last_putback_w/i`, `pbfan::t_last_top/second/t_last`).
  The cut is armed only when `snap_ok` holds (the search, not the real game).
- **Exact by construction (no play change expected):** the swap instead of copying the end board (on reject too);
  HoldPay's `pre` in a warm thread-local buffer; `ApplyRewind` split into `Restore` = board + `RestoreOutputs`.
- **Work replay.** On a cut, `Ctr::Replay(rec.Before(last), rec.end)` adds the payer's remainder deltas onto
  `workctr::t_n/t_priced/t_replayed`, `budgetbind::t_reads/t_binds/t_preads`, `combatpin::t_reads`, `gamework::t_used`
  and `decisionwork::t_used`.
- **Temporary flags (delete before finishing):**
  - `MTG_LINE_PAYER_ATTACK_CUT_VERIFY=1`: never throws; runs the full re-apply and classifies it. Counters:
    `v_same/v_rej/v_acc` (acc = a violation), `v_outdiff`, `v_boarddiff`, `v_after`, `v_ctr_nz/dif/gw`.
  - `MTG_LINE_PAYER_ATTACK_CUT_DUMP=1`: prints the per-counter remainder deltas, held/orig.
- Stats: `cut`, `cut0` and the `v_*` counters are on the `[atk-release]` line (`MTG_LINE_PAYER_ATTACK_STATS=1`).

## The exactness mismatch being chased

- **The 40-game check, Selesnya rel arm, seed 9450001, 2 threads** (`build/scratch/attack-pay/q40_*.{out,err}`):

  | binary | digest | units | scans | cpu (ms) |
  |---|---|---|---|---|
  | `mtg.c0base` | 53491127c2644ecb | 133478 | 99820 | 4714 |
  | verify mode | 53491127c2644ecb | 133478 | 99820 | 4850 |
  | cut (`mtg.cut1`, no replay) | 53491127c2644ecb | 132288 | 96505 | 5158 |
  | cut (`mtg.cut2`, with replay) | 53491127c2644ecb | 132288 | 96505 | 5154 |

  - Verify: `cut=17374` of 30897 armed (same fell from 24467 to 704); `v_same=23816 v_rej=0 v_acc=0 v_outdiff=0
    v_boarddiff=0 v_after=0`. So the footprint test predicted correctly on every event, and no violation occurred.
  - The work replay did not change units (cut1 = cut2). **Units and scans still move**, so the search path differs
    even though the digest is equal. That is not exact.
  - The cut's cpu is not lower in this tiny 2-thread sample. The box may have been contended; re-measure in the real
    A/B.
- **Per game** (`q40s_*.out`, one game per job): 6 of 40 games differ in units: gi 5, 18, 24, 29, 34, 36. **gi 34** is
  the smallest (203 vs 191 units; scans 146 vs 134, so 12 fewer top-level applies). Files: `g34_c0base.err`,
  `g34_cut2.err`, `g34.json`.
- **The last diagnostic** (`mtg.cut3`, verify + dump on gi 34): `v_ctr_dif=3` of 46.
  - The held re-apply's remainder does LESS counted work than the payer's own remainder: enum 0/1, simkey 1/2, pay 3/9,
    combat-pin reads 1/2.
  - The likely cause: the payer's apply warms caches (enumeration memo, mana caches) that the held remainder then hits.
  - So replaying the orig remainder over-counts relative to a full held re-apply, and the held remainder's own work
    cannot be known without running it. In 6% of events (1413/23816 on 40 games) the witness deltas differ.
  - **Unresolved:** this does NOT explain the unit drift, since replay vs no replay gave identical units. Another
    channel must change the search path.
- **Candidates for that channel, untested:**
  1. Cache stores the held remainder makes (plan / mana / enum caches, the linepay memo: `[linepay-live]` drops 2 vs 1
     on gi 34) that later applies hit.
  2. A thread-local the unwinding leaves different (a scope that skips its effect under `AnyUnwinding`).
  3. `combatpin::t_reads` across the WHOLE `ApplyPlanDirect` call. SolveWithLookahead's main-phase share compares it,
     so any change moves which applies are shared, which fits fewer scans.
- **Suggested next step:** compare the gi 34 game between `c0base` and `cut2` decision by decision. Find the first
  search where the units differ, and diff that search's apply count and which applies were shared. Check (3) first:
  log `combatpin::t_reads` before and after each top-level ApplyPlanDirect in both binaries.
- **If unit-exact cannot be reached,** the fallback design is to cut only where the remainder provably does no
  witness-visible work, or to report to the coordinator that the cut is decision-equal on digests but not
  units-equal. That would be a coordinator/USER call. Do not decide it alone.

## What remains, in order

1. Resolve the unit drift above (or escalate it), then remove the VERIFY/DUMP flags and the `v_*` counters.
2. Build with `MTG_PGO=0 ./build.sh` under `flock build/scratch/line-payer/bigrun.lock`. The lock is free: batch 5
   landed as `aa321bbd5`. Wait about 200 s after edits (9p lag).
3. **Verify batch** (`build/scratch/attack-pay/c1_verify.json`: rel arm, 22 decks × 500, seed 9450001) with
   `MTG_LINE_PAYER_ATTACK_CUT_VERIFY=1 MTG_LINE_PAYER_ATTACK_STATS=1 MTG_DUMP_WINS=1 MTG_RSS_CAP_GB=24`. Expect
   `v_acc=0`, and digests equal to `r2_ab.out` rel.
4. **The A/B** (`build/scratch/attack-pay/c1_ab.json`: base/rel/relnr, 22 decks × 500, interleaved per deck), one
   pooled batch, 32 threads, `MTG_PGO=0`.
   - Digests: base and rel vs `r2_ab.out`; relnr vs `r3_ab.out` (18 decks).
   - CPU: rel vs base and relnr vs base. Use `logs/line-payer/attack_pay_compare.py PREFIX --arms base rel`; the 18-deck
     ALL row is the "dork decks" figure (round 3 rel +8.52%, relnr +4.04%).
   - Report the play delta of relnr vs rel.
5. Thread invariance: `build/scratch/attack-pay/th.json` (Boars, Stompy, Selesnya, 24 games) at 1 and 4 threads.
6. Scenarios: `bash scripts/box_lane.sh --slots 2 -- env SCEN_JOBS=2 MTG_BIN=<bin> bash test/scenarios.sh`
   (797 expected).
7. Unit tests: `./build.sh release -- --target mtg-test` under the lock, then run the 3 `attack release:*` cases.
8. Add a new section to the report (numbers, commits); commit; push `wip/attack-pay-20261225`. Do not rebase.

## Running jobs

None. All my background jobs have finished. Scratch is in `build/scratch/attack-pay/` (binaries `mtg.c0base`,
`mtg.cut1/2/3`; manifests `c1_verify.json`, `c1_ab.json`, `q40.json`, `q40s.json`, `g34.json`; the draft patch is in
`draft/`).

## Measurements so far

- The base profile (`perf_c0.data`, Selesnya rel, 200 games): HoldPay 1.9% inclusive, SimulateCombat 2.1%, GameState
  copies about 3.6%. Stats: copies 398K, armed 158K, same 119K (75%), accepted 9.8K. Frame-pointer stacks are
  truncated; use `--call-graph dwarf` for a reliable split.
- Round 3 reference (report §8): rel +8.52% and relnr +4.04% CPU on the 18-deck set.

## USER rulings (verbatim, from the brief)

- "The mana system NEVER adds branches."
- "I don't want searches to generally be a part of the mana engine ... So essentially it would not be that the mana
  system searches, but that the search informs the mana system."
- "Remember that we still need to be careful about the non-clairvoyant case, but otherwise I tend to agree with this
  route. We can try to see if there is additional headroom to optimize, but I do expect to pay some cost for this no
  matter what we do and 15% is not totally out of the realm of expectation." (Said about the line payer, whose cost is
  already about +14%. The release adds to that, so cut what you exactly can.)
- "Similarily in 1v1 the search chooses what attacks and not." "This might actually be a case where the payer should
  specify what it can leave untapped and then let the search choose what it wants to keep." (1v1 is out of scope here.
  The release keeps standing down under 1v1 rules, human play and NC hidden information.)

## The brief's constraints, carried over

- The cut must be EXACT: identical decisions and digests.
- Delete, don't lever: at most a temporary verify flag, removed before finishing.
- The `MTG_LINE_PAYER_ATTACK_ROLLOUT` default does not change; the coordinator decides it.
- Never push `phase-1-2-deck-analyzer`; no push queue; never touch `references/`; no `timeout`; no `pkill -f`.
- One big process at a time under the lock; small jobs through `scripts/box_lane.sh --slots 2`.
