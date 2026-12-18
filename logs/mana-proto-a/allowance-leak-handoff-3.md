# Allowance leak, pass 3 (attribution of the split): handoff (2026-12-18)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-leak`, branch
`wip/mana-proto-a-allowance-leak-20261217`. Predecessors: `allowance-leak-handoff-2.md`, `allowance-leak-handoff.md`
(same directory). All scratch output is under `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/`.

## Done (commits)

- `5e84c3489` (HEAD:src `ed69428e6e`): the split's two components as independent sub-flags, read with
  `EnvOn(..., true)` (both DEFAULT ON):
  - **(L) `MTG_AUG_SPLIT_LISTS`**: plan lists built by construction (`EnumeratePlansCore`: the original walk in kOld,
    then A's delta under the allowance). Off = fix8's single A walk, with leak-5's widened-visit pricing restored
    (`EnumChargeScope::aug_mode`, `AugBillAllowance`; `augview::t_whole_walk` marks the walk).
  - **(P) `MTG_AUG_SPLIT_PLAYOUT`**: base generation outside plan-list walks (the Solve consider chain = base
    playouts) is the original's. Off = base playouts generate with A. kOld is always A-off, kDelta always A-on.
  - The gate is `augview::GenerationGatedOff()` (replaces `OldOnly` as the generation gate; views still use
    `OldOnly`).
  - Checked: both on = split1 byte-identical on all 46 focused games (allow arm: wt, digest, units, allow, base,
    scopes, refused). Both off = fix8 byte-identical on all 46.
- `59df06d40` (HEAD:src `298d050c8b`): **A's delta = A walk less the original walk.** The split kept only tagged
  (`mana_solver_added`) plans from the delta walk. The A walk also emits UNTAGGED plans that only A's generation reaches
  (a subset past the original mana bound, a haste chain, a scaled source) which the original chain then accepts.
  The original walk never visits them, so split1 dropped them from both sides (fix8 had served them to the base for
  free, with no scope). They are now tagged and appended, so they are scored and billed under the allowance.
  Also adds `MTG_AUG_EXEC_TRACE` (print-only, default off): `[augx]` = the executed plan per real decision with its
  A tag; `[augx-bp]` = the executor's breakpoint continuation (not reached when a committed segment is replayed).
- `79951d95c` (HEAD:src `79b3384327ef5a9750a03dfcb64a517550de7e0b`, binary `build/scratch/mana-proto-a/leak/mtg.rv1`):
  **revwave running channels restored after the delta walk.** These are `revwave::g_state` (wave, pending, admitted:
  the package wave's price is the host's emitted count) and the innermost `ContPendScope::n`. Evidence: BloodSun
  1541874 under L had its first base divergence at decision unit 228. There the base priced 38 Revelation packages
  (`RevWaveTranche` → `ChargeDecisionUnits`, site 14) where the original priced 10: the delta walk's emissions were
  added to the host's counter. After the fix, BloodSun 1541874 base = 262,458 = the original's, T6.
- This handoff commit: tools `sub_chain.sh`, `merge_arms.py`, `delta_chain.sh`, `rv_chain.sh`, `axtrace_chain.sh`;
  `focus_arms.py -j KEY=VAL` (job-field override, e.g. `-j depth=8 -j budget_ms=0 -j ignore_play_profile=true`).

## Attribution (focused 46, p50; "lost" = allow arm worse than sidecar)

The 2x2 is on `mtg.sub1` (before the delta and revwave fixes). The corners are anchored: none = fix8 and both = split1,
byte-identical.

| Arm | Gains kept | Lost gains | Control changes | Same-result drift (games, exact, sum) |
|---|---|---|---|---|
| none (= fix8) | 33/34 | Niv 1542367 | none | 9, 6, 18,109 |
| P only | 32/34 | BloodSun 1542373, Niv | BloodSun c37 T6->T7, Hydras 1541284 T6->T7 | 10, 9, 9,243 |
| L only | 30/34 | Beasts 1542528, BloodSun 1542373, Elves 1542447, Niv | BloodSun c37 T6->T7, BloodSun 1541874 T6->no win | 12, 8, 3,124 |
| both (= split1) | 30/34 | same 4 | same 2 | 12, 9, 2,367 |
| L only + delta fix (`59df06d40`) | 31/34 | BloodSun 1542373, Elves, Niv | c37, 1541874 no win | 11, 7, 5,201 |
| both + delta fix | 31/34 | same 3 | same 2 | 11, 8, 4,444 |
| **L only + delta + revwave (`79951d95c`)** | **32/34** | **Elves 1542447, Niv** | none worse (Goblins 1526322 T4->T3 better) | **10, 8, 2,845** |
| both + delta + revwave | 31/34 | BloodSun 1542373, Elves, Niv | BloodSun c37 T6->T7 | 12, 11, 2,088 |

Per item:
- **Beasts 1542528 = L, by the split dropping untagged delta plans.** fix8 had 0 scopes there: the gain came from an
  untagged widened-walk plan in the base list. The delta fix recovers it (T5, base 15,012, allow 1).
- **BloodSun 1541874 control (no win) = L, by the revwave channel leak.** Fixed: T6, base = the original.
- **BloodSun 1542373 = P plus the L leaks.** fix8 had 0 scopes: the base T1 search already differs (Fastbond T1),
  through A in base playouts. Losing it needs P on (P-only loses it, and so does both after every fix). With P off and
  the fixes it is kept: T6, digest 42fd91dd = sidecar's.
- **Hydras 1541284 control = P** (P only: T6->T7). It holds under L-only.
- **Elves 1542447 = the allowance cap (budget only, not structural).** The root A plan IS found and executed at T3
  (`[augx] T3 aug=1 Genesis Wave, Concordant Crossroads, Elvish Mystic`, identical to sidecar). The T3 win sits in that
  committed line's breakpoint continuation. At p50, 200 delta walks are refused. At p100 it is T3 (allow 8,900, base
  1,593 = fix8's). The split's delta walks spend allowance that fix8 did not.
  NOTE: `augallow::Cap` CLAMPS the percentage to 100, so a "p200/p1000" run is p100.
- **Niv 1542367 = structural, independent of the split (lost on all four corners, as on fix8).**
  - d8 b0 under prior A: T3, digest 58f4ea5d. That is exactly the sidecar's play digest, so A has the line.
  - Where it sits: NOT at the root. The sidecar's T2 decision (1,984 units) commits T3 = root plan "Preordain"
    (aug=0, an OLD plan). The A part is below the root, in Preordain's breakpoint continuation: an inner continuation
    list, where the base view caps A entries out, and the walker hands A tails out only at the FSLineWin main wave
    and the m2 wave. At the real T3 root, the allowance arms choose "Niv-Mizzet, Preordain".
  - Budget ladder (d5, L only): 20/40/80/160 ms all give T4, at p50 and at p100. Allowance spend grows to 261,256 at
    160 ms p100 and does not find it. Original: T4 at every budget. Sidecar: T3 at 20k units at every budget.
  - So more budget does not fill this line in. That is a completeness-at-large-budget concern for the allowance route
    (not for A), and the next thing to fix: hand out A continuation entries under OLD root plans at inner nodes.

## Best arm and its gates: L only (P off) + delta + revwave = `79951d95c`, `MTG_AUG_SPLIT_PLAYOUT=0`

Result: `build/scratch/mana-proto-a/allowance/focused-rv1-lonly/result.json` (allow arm only; original/off/sidecar
merged from `focused-sub-lonly`, which are inert to the sub-flags; gate 1 re-checked on `sub-lonly`).

- **Gate 1: PASS.** original, off and sidecar are 46/46 identical to `focused-m2p50`.
- **Gate 2: FAIL on 2.** Bruna 1543641 T5 (base 39,229 = original). Gains 32/34; lost Elves 1542447 (cap, recovers at
  p100) and Niv 1542367 (structural, above). Controls: none worse; Goblins 1526322 improved T4->T3. AA 1543088 T4.
- **Drift:** 10 same-result games, 8 exact, sum |base - original| = 2,845. Compound Cyclone 1542744 is -757 (a P-off
  effect: with P on it is exact). Niv 1542367 is -2,088.
- **Witnesses (`build/scratch/mana-proto-a/leak/wit-rv1`), base vs original:**
  - AA 1543088: 17,750 vs 17,748 (+2; T4 b4eb0609).
  - Bruna 1543641: 39,229 exact.
  - AA 1543259 / 1543267: 37,566 / 38,383, both exact.
  - 1DropBurn 1543353 / 1543709 / 1543738: 56,845 / 27,932 / 38,407, all exact.
  - EDF 1543574: 91,329 vs 91,410 (-81; fix8 was -259); T7.
  - A-later games:
    - AA 1543227: T4 ee051e03, base 10,365, exact.
    - AA 1541749: T4 9780a67e, base 2,422, exact.
    - EDF 1541798: T5 b8977e4e = the original's turn and digest (fix8: T6 8c5402bb), base 13,599 vs 13,381
      (+218, allow 17,311).
- **CPU (2 threads, a contended box: noisy):**

  | Arm | cpu_ms |
  |---|---|
  | rv1 L-only | 125,880 |
  | rv1 both | 100,877 |
  | fix8 | 105,774 |
  | original | 102,067 |
  | sidecar | 100,933 |
  | sub L-only (pre-fix) | 96,682 |
  | split1 | 98,914 |

  The rv1 L-only excess is spread over many games, and the same P-off contrast before the fixes showed none. A paired
  CPU run (original and allow interleaved in one window) is owed before any CPU claim.

## Playout budget-drawdown answer (P off = A kept in base playouts)

With L on, P changes the base UNITS in 1 of 46 games, and only by a small amount. Compare sub L-only against split1
(the same code except P): allow-arm rows differ in 6 games; in 5 of them base is identical and only the allowance
units and values move.
- The one base change is Compound Cyclone 1542744: 46,494 vs 47,251, i.e. 757 FEWER base units than the original. That
  is a different trajectory, not a drawdown.
- Totals: base 1,093,919 (P off) vs 1,094,676 (P on).
- Mechanism: the decks run `MTG_MANA_NATIVE_TAIL=1`, so horizon rollouts are already native (A off) in both settings.
  P touches only the remaining base Solve consider-chain calls. A's admission solver bills no units, so keeping A there
  changes playout VALUES, not the budget the base spends.

So P off does not draw down the base budget. It is needed to keep the BloodSun 1542373 gain and the Hydras 1541284
control. The coordinator's default (P off, L on) is now also the best gate-2 arm.

## Sites ledger (updated)

| Site | Status |
|---|---|
| Plan generation (`EnumeratePlansCore`) | **CONVERTED** (L). The delta is now the true set difference (A walk less original walk, untagged widened-walk plans adopted as A's). |
| Widened-walk pricing (leak 5) | **CONVERTED** under L (deleted); restored only when L is off. |
| Base playouts (Solve consider chain) | **SWITCHABLE** (P). Default candidate: P off (A kept). No base-budget drawdown measured. |
| Gen-dependent memos (Solve, rollout-m1, searched-m2) | **PATCHED** (3 bypass predicates on `NoSharedStore`). |
| Running channels dirtied by the delta walk | **PATCHED**, and the list grew: 4 globals plus `revwave::g_state` and `ContPendScope::n`. **New entanglement evidence:** the revwave OUT channels were a host-level price, i.e. a base charge, computed from a counter that any walk in the host's enumeration increments. A hand-kept restore list keeps finding members one leak at a time. A structural fix would give the delta walk its own copy of every thread-local OUT channel (run it in a saved/restored "channel frame"), or run the delta first and the original last. |
| Scoring loops (A plans in the shared list, per-site scopes) | **PATCHED** (predecessor; unchanged). The biggest entanglement. |
| Continuation lists (A behind old, views, walker A tails at the main and m2 waves) | Kept. **Gap confirmed by Niv:** an A continuation under an OLD root plan at an inner node is unreachable at any tested budget (8x). |

## What remains, in order

1. Niv 1542367: make A continuation entries under old plans reachable at inner nodes (walker A tails at the nested
   slots / node lists, billed to the allowance). It is lost under every arm, fix8 included, so it is the route's
   completeness gap.
2. Elves 1542447: the delta walks' allowance cost. Price or cache the delta walk, e.g. memo the delta per list key, so
   p50 keeps the A plan. Also decide whether the 100% clamp in `augallow::Cap` should stay.
3. Paired CPU measurement of rv1 L-only against the original (same window).
4. Ready for population screens? **Conditionally.** Gate 2 still fails on Elves (budget) and Niv (structural, and also
   lost by fix8, which the parent already screened). The base == original witnesses hold, all 11 controls hold, and
   base drift is the lowest measured. The parent decides. If screened, use `79951d95c` with `MTG_AUG_SPLIT_PLAYOUT=0`.
   Before screening, the default of `MTG_AUG_SPLIT_PLAYOUT` should flip to off in code (it is default ON only so that
   both-on reproduces split1).

## USER rulings (verbatim, as given in the brief)

- *"I think I would rather cost CPU than quality"*
- *"the augment route must leave the play budget essentially untouched"* and *"(part of the issue with them being
  searched is that the budget kicks in and quality degrades, in addition to the CPU hit)"*
- *"It has to show a signficantly accelerated development effort and that we can converge toward a solution."*
- *"the biggest concern is that we struggle to support the new case without breaking something else ... The point is
  to keep things moving forward and not constantly churn on changes."*
- From handoff-2 (earlier briefs):
  - *"For the average test you can feel free to try additional seeds and add them together. ... I would focus on play
    settings if you can, since those are the most important. I don't particularly care to prioritize only the
    regression seeds."*
  - *"I'm not talking about unrecoverable games in the d8 b0 sense. If they cannot be recovered there that is a bug to
    fix. This is just for variance in the averages."*
  - *"6% is potentially okay if it solves our problem. My bigger concern is that A might not meet our other needs. It
    has to show a signficantly accelerated development effort and that we can converge toward a solution."*

Brief constraints:
- Experimental only. Never touch `phase-1-2-deck-analyzer`, shared defaults, profiles, GT or `references/`. Push only
  the `wip/*` branch.
- Build only with `./build.sh`, waiting about 200 s after editing.
- No timeouts. No `pkill -f`.
- Run every engine job and build through `box_lane.sh --slots 2 --cap-gb 12`.
- No greedy pick in the search window. Completeness at unlimited budget is the invariant.
- Do NOT launch population screens.

## Running jobs

None. My d8 b0 run of BloodSun 1542373 was stopped by me after 27 min (my own probe) to free lane slots. The other
four d8 b0 results under prior A are in `build/scratch/mana-proto-a/leak/d8b0-lost`:
- Niv 1542367: T3.
- Beasts 1542528: T5.
- Elves 1542447: T3.
- BloodSun 1541874: T7 (play settings give T6 for both the original and the sidecar).
