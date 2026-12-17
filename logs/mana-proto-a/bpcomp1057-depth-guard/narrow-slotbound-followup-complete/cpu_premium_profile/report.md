# Prototype A CPU premium: function-level attribution (2026-12-17)

Source: slim sidecar `be7f67573` (`HEAD:src` `5d68a43dfaac`). Release and Profile (`./build.sh profile`, -O3 + symbols)
binaries. Small-lane runs (at most 2 cores) were contended by a 32-worker big run, so ratios are compared on
**instruction counts** and subset totals, never on single jobs (single-job ratios moved ±0.05–0.08 under contention).
Every subset job reproduced the published digests in both arms on both binaries: play is identical and only CPU differs.
Raw perf data stays on the build volume at `build/scratch/mana-proto-a/cpu-premium-profile/` (2.4 GB). This directory
holds the manifests, environments, per-run counters and log tails.

## Subsets

| run | jobs | A/orig CPU | A/orig units | published ratio, same jobs |
|---|---|---:|---:|---:|
| subA, Release, no perf | 15 jobs (Snow, UnpredictableCyclone, EDF, Gods, AccomplishedAlchemist, MeliraPod, FiveColour) | 1.138 | 1.0018 | 1.157 |
| subA, hardware counters | same | cycles +11.2%, **instructions +9.0%** | 1.0018 | 1.157 |
| subB, Profile, call graph | Gods c46, Snow c25, UnpredictableCyclone c21, EDF c48, AccomplishedAlchemist c26, MeliraPod c99 | 1.121 (23.5 s excess) | 1.0012 | 1.142 |
| BloodSun c48, call graph | 1 job, both arms run side by side | 1.016 (4.1 s excess) | 1.0007 | 1.015 |

Instructions rise 9% while units rise only 0.18%, so this is real extra work, not contention. The archived run's memo
statistics are about the same in both arms, so memo misses are not the cause either.

## Ranked excess (subB call graph, 23.5 s = 100%)

| # | Where | Excess | Share |
|---|---|---:|---:|
| 1 | `EnumeratePlansCore → ResourceAugmentWalkExtra` (walk-widening estimate). Of this: `AugBuild` board context (BoardFingerprint, BoardPart, BuildBoardPart, string hashing) 3.48 s; `AugBuildCand` per-candidate summary (MakeStep, Action copy, StepKey, map lookup, 512-byte summary copy) 4.13 s | 7.71 s | **32.8%** |
| 2 | `AugmentAdmits → AskImpl` (A's per-subset asks). Of this: memo-key assembly (`AugProbeWith`) and string-keyed memo ~0.9 s; solver (SolveModel, RunFlow, IdealOrder) ~0.8 s; prefilter 0.33 s; timing clock reads 0.24 s | 4.10 s | **17.4%** |
| 3 | Original mana-check chain on the extra subsets A exposes (`SubsetPayableSequential*` +64%, `SubsetPayableWithFilters*` +32%) | ~2.8 s | ~12% |
| 4 | Applying and paying the extra lines A admits (`ApplyPlanDirectBody`, `TapForCost*`, `RefinePayment`, `PayEnum`) | ~2.3 s | ~10% |
| 5 | More odometer positions walked (`PlainOdometerDfs`) | ~0.6 s | ~3% |
| 6 | A's inline scans in `EnumeratePlansCore` (TurnSolver.cpp:95625-95674, 98900-98924) | ~0.3 s | ~1% |
| 7 | Spread across the engine, partly sampling noise | ~5 s | ~20% |

On subA instruction counts: A's solver code is 34.5% of the excess, allocation/string/hashing 25.5% (mostly called from
A's string keys), and engine code 40%. BloodSun shows the same picture: WalkExtra is 33% of its excess, asks only 4%,
the rest at noise level.

## Cross-check against all 69,000 published games (excess 7,969 s), from A's own per-game counters

- Asks: 1,465 s (18.4%), matching the profile's 17%.
- Plan-repair probes: 343 s (4.3%), mostly EDF, AccomplishedAlchemist and FiveColour.
- Plan certificate: 70 s (0.9%).
- WalkExtra board rebuilds: about 245M at roughly 11.6 µs each in subB, so about 2,840 s (~36%).
- Gods is the clean case: 61.7M rebuilds and only 1.3 s of asks explain its whole 668 s excess.

## Candidate cuts (not implemented)

1. **WalkExtra recomputes everything on every enumeration (~33–36% of the premium; likely more than half removable
   with no play change).** Its cache key changes per enumeration and holds one entry (`t_augpre`,
   ResourceSolver.cpp:4596), so `AugBuild` (4646) reruns each time. Each run builds a string fingerprint (1720), hashes a
   second long key in `t_aug_parts.find(P.part)` (4699) and copies the 540-byte board summary; `AugBuildCand` (4745)
   then runs for every candidate.
   - (a) Hang A's board summary off the existing board-part cache entry or a 64-bit id; keep a pointer, not a copy.
   - (b) Memoise the final result per (board part, candidate list). The engine already opens a per-(state, candidates)
     scope beside A's (TurnSolver.cpp:94617-94618).
   - (c) Skip building `o.frag` on this path.
   - (d) Measure how often the result matters. The existing skip (`MTG_AUGMENT_NONBINDING_BOUND`, TurnSolver.cpp:98908)
     is bypassed whenever the selection gate is eligible, and widening disables that gate's index (99020). Skipping
     there would therefore change play.
2. **Asks (~17%).** Use 64-bit hashed memo keys instead of strings. Read the two clocks per ask (Play.cpp:176-177)
   only when stats are on (~1%). The "solved, then refused" route costs 560 s in the published run, yet the refusal
   memo aimed at it never hit in subB.
3. **Possible exact fold (~12%).** Above the base mana bound, the gate (TurnSolver.cpp:97380-97400) runs the whole
   original chain before asking A. If the base bound truly limits what that chain can admit, asking A directly is
   play-identical. A counter showing zero admits there across the 69,000 games would prove it.
4. **Inherent to A (~10%, plus the spread remainder).** This is the cost of paying for the extra lines A finds. One
   lever would pay A-added plans from the certificate's payment script instead of re-searching; that changes the play
   path and would need measuring.
5. **Plan-repair probes (4.3%).** Not profiled in detail.

Rough estimate: cuts 1(a–c) and 2 might remove 20–25% of the premium, and 1(d) plus cut 3 another 10–25% if the
counters support them. That gives a plausible path from ~8.3% to ~4–5% without changing what A finds.

## Surprises

- **Units hide real work.** `MTG_AUGMENT_NO_PLAN_PRICE` credits back A-added positions that produce no plan: 95M visits
  over the run, 63M of them in UnpredictableCyclone. "Units +0.2%" does not mean the same search width.
- **Gods, MeliraPod, Landfall and PreventDamage pay 8–16% with almost no asks.** That is pure per-enumeration
  WalkExtra overhead.
- **About 5 rebuilds per enumeration-memo miss** (245M vs 45.9M), because WalkExtra runs on every caller of
  `EnumeratePlansCore`, not just the memoised one.

## Not done

- Single-deck profiles of Snow, MeliraPod and Landfall to explain their large unexplained remainders (433, 215 and
  228 s). Manifests `subSN`/`subMP`/`subLF` and the runner `tools/pair.sh` are ready.
- Counters for cut 1(d) and for the cut 3 legacy-admit check.
- Profiles of the plan-repair probes for EDF and AccomplishedAlchemist.
