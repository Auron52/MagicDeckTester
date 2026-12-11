# Creature Giving causal and Defense snapshot review

**NO CASES CAUSALLY CLOSED. No blanket Creature Giving acceptance.**

This archives the completed read-only review of 12 exact old finite traces and the source-only review of the Defense snapshot patch. The seven legal reconstructions below are proposals, not executed proofs. The five timing-cost candidates explain lost lethal on the observed old prefix, not each entire measured current slowdown.

Evidence: `build/scratch/codex-coin/cg-old-finite-causal-probe-25c/{index.json,score.json,traces/}`. The old run reproduced all 12 old finite win turns and physical digests, with 102,338 signature comparisons.

**INFERRED ID WARNING:** final free Spirit IDs below are reconstructed from the preceding snapshot next token number and old per-Orchard turn-start loop. The intermediate upkeep board before the sweep is not directly logged.

## Source revisions

| Arm | HEAD | HEAD:src |
|---|---|---|
| old_exact_finite | `25c36677aaf42735254dce1996b73c4e6e7b53db` | `65e5928f85604f7b8117173f2295d62e1fe25bd8` |
| current_finite_and_higher_budget_evidence | `350a4e24514de4c30d13e1e4a8c2c1cd5e99b456` | `24a50160031bf80ac78a1d76aec496159cbafc8e` |
| latest_root_patch_unbuilt | `c477c195a06ccb8942b4db63e804d8f1bf25afdc` | `2bbdcde56f140fc16cb06d7c133ebd43623d2ee8` |

The latest root patch is unbuilt at this review. Root has now added the pending-pin fold and `SimulationKeyForTest`; these edits were observed in source only.

## Per-case verdicts

All rows use `creature_giving2hg_smoke_d5_s1001`. C/L means opposing creatures/lands at the preceding main 2. Physical card numbers identify the Defense, Wurms, and Orchards. All cases remain open.

| gi | Old→current | Defense; Wurms | C/L | Orchards | Final free Spirits, INFERRED | Verdict and evidence |
|---:|---:|---|---:|---|---|---|
| 2 | 6→7 | none; 33 | 15/8 | 26,27,24 | 1009,1010,1011 | **Open legal reconstruction.** No Defense: hard-cast Wurm 33 at T6. Its payment can tap Orchards 26/27/24 and create the three Spirits before the Wurm enters; old T6 lethal remains plausible. |
| 3 | 4→5 | 14; 35,33 | 6/4 | 27,24 | 1003,1004 | **Timing-cost candidate.** Removing two final pre-sweep Spirits changes post-upkeep opponent life from -2 to 6. Defense still triggers legally. This explains lost lethal on the observed prefix, not the entire current slowdown. |
| 4 | 4→6 | 16; 33,35 | 6/6 | 27,24 | 1005,1006 | **Timing-cost candidate.** Removing two final pre-sweep Spirits changes post-upkeep opponent life from -2 to 6. Defense still triggers legally. Current finite 6 versus higher-budget 5 also needs attribution. |
| 6 | 4→5 | 13; 35,33 | 7/5 | 25,26 | 1006,1007 | **Open legal reconstruction.** Removing both final pre-sweep Spirits changes post-upkeep life from -9 to -1. The same double-Wurm T4 sweep remains arithmetically lethal; requires legal reconstruction. |
| 7 | 5→6 | none; none | 19/6 | 24,26,27,25 | 1018,1019,1020,1021 | **Open legal reconstruction.** No Defense or Wurm. Suture Priest 45 is present at T5. Tapping all four Orchards in T5 main restores the four missing drain points; the observed combat deals 11 and can remain lethal. Earlier tap ordering also needs faithful reconstruction. |
| 8 | 4→5 | 16; 33 | 5/5 | 25 | 1003 | **Timing-cost candidate.** Defense puts Phantasm 30 and Wurm 33. Missing Spirit costs one Priest drain plus two Wurm damage. Cast Priest 44 with Birds/Tomb and tap Orchard 25 after it enters: two-Priest drain still leaves opponent at 1 after the observed combat. This is a fixed-prefix timing-cost candidate. |
| 13 | 4→6 | 13; 34,33 | 9/4 | 24,27,26 | 1006,1007,1008 | **Open legal reconstruction.** Removing three final pre-sweep Spirits changes post-upkeep life from -18 to -6. The same double-Wurm T4 sweep remains arithmetically lethal; requires legal reconstruction. |
| 18 | 4→5 | 16; 35,34 | 6/4 | 27,26 | 1004,1005 | **Timing-cost candidate.** Removing two final pre-sweep Spirits changes post-upkeep life from 0 to 8. Existing Essence Warden combat cannot recover lethal. This explains lost lethal on the observed prefix, not the entire current slowdown. |
| 24 | 4→5 | 13; 35 | 4/4 | 24 | 1003 | **Open legal reconstruction.** Defense puts Phantasm 29 and Wurm 35. Proposed T4 repair: cast Priest 46 first using Birds 5 for white and another source for generic; then cast Soul Warden 41 using Orchard 24. Its Spirit drains through both Priests. The two existing attackers then deal two; proposed final life 0. Reordering is required because there are not two non-Orchard white sources. |
| 35 | 4→5 | 14; 33,35 | 5/4 | 27,26 | 1004,1005 | **Timing-cost candidate.** Removing two final pre-sweep Spirits changes post-upkeep life from -1 to 7. Existing combat does not recover lethal. This explains lost lethal on the observed prefix, not the entire current slowdown. |
| 43 | 5→6 | 16; 35,33 | 12/5 | 25,26 | 1009,1010 | **Open legal reconstruction.** Removing two final pre-sweep Spirits changes post-upkeep life from -33 to -25. The same double-Wurm T5 sweep remains arithmetically lethal; requires legal reconstruction. |
| 44 | 4→6 | 15; 34,35 | 9/6 | 24 | 1008 | **Open legal reconstruction.** Removing one final pre-sweep Spirit changes post-upkeep life from -15 to -11. The same double-Wurm T4 sweep remains arithmetically lethal; requires legal reconstruction. |

Five candidates: gi3/4/8/18/35. Seven open legal reconstructions: gi2/6/7/13/24/43/44. Zero accepted causal closures. Higher-budget results and exact trace hashes are in `review.json`.

## Cross-case findings

Every old Defense line already has at least three opposing creatures at the preceding main 2, and none combines Varchild with Defense. The missing beginning-upkeep eligibility snapshot is a real bug, but this pilot supplies no direct example of Varchild creating a trigger that should not exist. The relevant old advantage here is Spirits arriving before the Massacre Wurm upkeep sweep. All Orchard copies in the Defense rows are tapped at the preceding main 2, so last-priority tapping cannot add another Spirit before that upkeep.

Counts exclude every `isLand:true` permanent. In particular, these real Plains were excluded: gi7 #100037/#100039/#100028; gi8 #100048; gi24 #100023; gi43 #100012.

## Source anchors

- Old free ETB Spirit: `origin-base/src/ai/LandPlay.cpp:318–320`.
- Old free turn-start Spirits: `origin-base/src/core/GameEngine.cpp:611–614`, `SpellEffects.h:33040–33052`.
- Old live-only Defense eligibility: `origin-base/src/core/GameEngine.cpp:877–885`, `SpellEffects.h:34267–34290`.
- Frozen current legal last-priority taps: `coin-soulfire-final/src/core/SpellEffects.h:33060`, executor `GameEngine.cpp:448`.
- Frozen current Defense eligibility bug: `coin-soulfire-final/src/core/GameEngine.cpp:881–889`, `SpellEffects.h:34330–34353`.

Worktree names above are relative to `.claude/worktrees/`. The source hashes identify each reviewed tree; line numbers are from the frozen trees.

## Patch review and fixes

The explicit snapshot belongs before all beginning-upkeep resolutions: at GameEngine::UpkeepStep and the matching rollout location, not at UpkeepTail. An empty queue remains authoritative. Queue/cursor/pin survive GameState copies and Vial/suspend resumes. Original trigger ordinals survive failed resolution conditions. A departed source does not cancel its trigger, and a reentered physical card is not the original object to sacrifice. Copy-token entry helpers construct a fresh Permanent and copy Card only, so they do not copy the pending-source marker. Defaulted GameState/Permanent equality covers the new fields; dominance rejects transient queue/marker state.

The initial proposal had two cache holes, both now corrected by root:

1. Canonical BuildSimKey must associate the source marker with the marked permanent physical number; otherwise same-name copies can swap the marker while retaining an equal canonical multiset.
2. While the queue is pending, BuildSimKey must include the retained scripted_doth_put pin; otherwise different choices for a remaining trigger share the same base simulation key.

Observed latest source includes the second fold and a direct `SimulationKeyForTest` accessor. This accessor matters because a dedup-key-only test already folds the pin independently and would miss a base-simulation-key omission. Actual structure sizes and targeted runtime tests remain unverified here.

The source-removal/intervening-if assessment follows CR 113.7a, 603.4, and 609.3. [Official Comprehensive Rules, effective 2026-11-06](https://media.wizards.com/2026/downloads/MagicCompRules%2020261106.pdf).

## Minimum next evidence

After the snapshot fix is built, force legal reconstructions of the seven open cases first, including the explicit tap/reordering repairs for gi2/7/24. For the five timing-cost candidates, verify the predicted victim/drain deficit on current source before accepting an entire measured slowdown. Targeted patch tests should cover late Varchild threshold failure, resolution-time failure, removed/returned source, copied upkeep resume, stable ordinals, marked-copy key identity, and retained-pin simulation-key separation.

This review ran no engines or builds and changed no source. This report directory is the only authorized write destination; root remains the sole integrator.
