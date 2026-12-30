# Recursion I16 handoff (from integrator I15, 2026-12-27)

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/recursion`, branch `recursion-analysis` (LOCAL; never push).
Ledger: `docs/design/analysis-Recursion.md`, section "I15 integration". Scratch: `build/scratch/claude/recursion/i15/`
(drivers `run.sh` / `run2.sh` (traces) / `runc.sh` (MTG_BP_MEMO_CENSUS=1); readers `scr.py` screen, `pair.py` paired
comparison with real units, `swan.py` size sweep, `xan.py` cross-deck report; manifests `mkx.py`, `mkx2.py`, `mksw*.py`;
binaries `bin2` = `6fbb156a9` src, `bin4` = `b008d799f`, `bin5` = `7fbb0a557` (LRU)). Q28 tools in `i15/q28/`.

## Done (commits)
- `b008d799f` memo size census (`MTG_BP_MEMO_CENSUS`, print-only) + per-job `bp_memo_cap` (entries) / `bp_memo_cap_kb`
  (size-based bytes; env MTG_BP_DECISION_MEMO_CAP / MTG_BP_MEMO_CAP_KB); defaults byte-identical.
- `7fbb0a557` LRU eviction under the byte cap (per-job `bp_memo_lru`, env MTG_BP_MEMO_LRU, default off).
- `3a55a96d5` ledger: Q28 mechanism at d5 b20. `0c55287a6` ledger: cross-deck screen + A/B.

## Results (details in the ledger)
- Size curve (Recursion d5 b20, 60 games): decision scope byte cap, clear-all / LRU share of the saving: 1 MB 67/75%,
  2 MB 87/88%, 4 MB 93/96%, 8 MB 100%; uncapped ~16 MB median, ~157 MB worst. Quality flat. Entry caps do not bound
  memory. Step scope alone is dominated. Hinata stores nothing.
- Cross-deck A/B (31 decks + Recursion, 4 MB LRU memo, memo+PBS): every deck net <= 0 except PD + PBS (+0.017, gi 42).
- Recursion PRIMARY 4 MB LRU + PBS = 45,221 / 69,405 = 0.652x Hinata (uncapped 0.637x).
- 1-thread vs 3-thread identity: 6 games, digests and units identical.
- Shared cache: unchanged by construction (memo stores only lists the shared cache refused; hit marks enclosing
  computations charging, as a charging miss would).

## Running at handoff
Nothing. x3 finished: PRIMARY with PBS: 8 MB clear-all 0.645x, 6 MB LRU 0.647x, 4 MB LRU 0.652x (Hinata 69,405); every
slower game recovers by 16x (ledger tables). Ledger commit `d1a19ea05`.

## USER rulings (verbatim) new in I15
- "We can't break "the hit charges what a miss would" for the shared cache. That was an intention design decision to
  keep games consistent everywhere. However, it sounds like your approach is more of a per-thread cache. In that case
  we should be evaluating what size we need. If you have already done that then let me know what size this requires."
- "That will be the big question mark, though. We cannot afford a huge per-thread cache."
- "But realistically I don't know why we need to test different numbers of threads that much. This is more of a thread
  specific size that we need to figure out."
- Box cap (relayed): 8 threads total (12 when landing); I15 runs at 3 max.
All earlier rulings: see `logs/recursion/i15-handoff.md` (carried verbatim there).

## Remaining
1. (done) x3.
2. USER decision on the memo size (recommendation in the ledger); then freeze the size formula and make it the constant.
3. Q28 proposed fix (draw-gated playout re-solve) not built.
4. If the memo is adopted: one memo (decision scope), byte cap fixed as a constant, LRU in (or clear-all at 8 MB);
   freeze the size formula (it includes sizeof the map node, so struct edits move clear points); flip defaults; delete
   the sweep knobs or keep them as diagnostics; accept GT for the decks listed in the ledger.
5. From i15-handoff: PBS-alone gi 90 non-recovery (only if PBS ever goes without the memo); plan-price calibration
   (USER question; do not change the price); cheaper H1 rollouts (optional).
