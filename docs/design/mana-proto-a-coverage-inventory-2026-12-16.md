# Mana prototype A: coverage inventory (2026-12-16)

This inventory separates *observed payment coverage* from finite-budget play
quality. The [current-source rerun](../../logs/mana-proto-a/bpcomp1057-depth-guard/current-source-coverage-conv896-complete/report.md)
completed all 140 jobs and 1,126 games from report §149's 66-deck `conv896`
cohort on combined branch `c02173b86`. The original census on canonical i115
is archived in `logs/mana-proto-a/diagnostics885-901/evidence.tar.gz`.
Accomplished Alchemist, Eldrazi Displacer Flicker and Galadriel were omitted
from that broad cohort and sampled separately.

The current-source `ENUM-GAP`, `APPLY-DROP`, `ORACLE-GAP`,
`APPLY-DROP-ORDER`, `DOMINATED-CREATURE` and `DOMINATED-HASTE` counts are
**exactly unchanged** in both arms. `CAPPED` rises from 14 to 21 per arm,
entirely seven repeated reports of one Blood Sun T4 decision hitting the
oracle's 768 MiB board budget. Thus the bounded cohort has 53/66 decks
without a selected report, down from 54/66. This is one newly observed
oracle cap in both arms, with no candidate-only quality verdict. The older
selected-class table below remains the per-deck starting inventory; add the
Blood Sun cap to its current disposition.

| Selected class in `conv896` | Original / A | Decks carrying the reports | Current disposition |
|---|---:|---|---|
| `ENUM-GAP` | 20 / 18 | Mirrorwing Dragon 18 / 18; Beasts 2 / 0 | Beasts' two are A coverage gains. Mirrorwing's 18 shared reports span four games; every omitted decision precedes its native win, so an earlier win remains possible but unproven. An [ablation](../../logs/mana-proto-a/bpcomp1057-depth-guard/mirrorwing-fresh-hold-cause-complete/report.md) pins all 18 to the existing fresh Treasure hold: disabling that policy removes the reports but changes no win turn or digest in the four games at shipped settings **or at exact depth 8/budget 0**. Disabling total-mana pruning alone changes neither reports nor game rows. |
| `APPLY-DROP` | 243 / 243 | Beasts 236 / 236; Unpredictable Cyclone 6 / 6; Merfolk Turns 1 / 1 | Beasts' six exact roots retain their native T5 win despite dropped-fee alternatives; payment legality and pump-checker discrepancy remain open. Cyclone's six T5 alternatives were evaluated as same-turn in the older §60 check. Merfolk's one T4 drop has **no earlier objective gain in the sampled position**: the current T4 board matches the archived eight-damage upper bound against 17 life. The apply disagreement remains. [Current-source T4 replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/merfolk-current-t4-objective/report.md). |
| `ORACLE-GAP` | 63 / 63 | Merfolk Turns 52 / 52; Mirrorwing Dragon 6 / 6; Beasts 5 / 5 | The Beasts roots retain their T5 objective, but the payment/pump comparison is unresolved. Mirrorwing's six reports are all T4 decisions in a game that already wins T4: no earlier objective gain in that sampled game, though the oracle disagreement remains. In Merfolk, 48/52 reports are T5 decisions in an already-T5 game, while the four T4 reports have **no earlier objective gain in that sampled position** under its matched eight-damage upper bound. The oracle disagreement remains. [Current-source T4 replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/merfolk-current-t4-objective/report.md). |
| `CAPPED` | 14 / 14, now 21 / 21 | Jumbo 6, Modern RW Burn 3, Stompy Surprise 2, Goblins 1, Melira Pod 1, Mazes End 1 per arm; now Blood Sun 7 repeated reports of one decision per arm | Removing only the gate limit in the five non-Maze decks left native wins/digests/units exact and no selected issue in §150; it does not prove unrestricted coverage. The two witnessed Maze T6 roots already retain T6 lethal (§151), while the raw cap remains. Blood Sun's seven reports are all at the same T4 decision in seed 30000001, which already wins T4 in both arms: **no earlier win can come from this decision in that game**. The raw cap remains. |

The separate heavy discovery (§60.1, six games) found two opaque Alchemist
combo macros per arm and 98 original / 68 A capped decisions; Galadriel
had 236 `UNMODELED` observations per arm because payment enumeration was
capped; EDF had three `PHANTOM` and seven `DOMINATED-LAND` reports per arm.
One-game samples cannot close those families. The older Alchemist 1523401
exact depth-8/unlimited replay has repeatedly reached memory caps without a
win row, so its recovery verdict remains inconclusive. The new combined-
source Alchemist 1536753 replay [completed at T5](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-candidate-combined-1536000-recover-all-six-complete/report.md)
under its 8 GiB process RSS cap, matching the original play arm.

There is concrete evidence that coverage can buy a useful line: report
§152–§153's funded Cyclone T6 fixture is T7 in the original at depth
8/unlimited and T6 after A carries the verified continuation payment.
The candidate contains that repair. The six-block EDF mirror control also
preserves the A depth-8 gains in its matching original comparison. Those
are **closed source examples**, not a count of remaining useful gaps.

The earlier combined-source 69-deck play batch had 13 forecast-divergence
seeds in both arms and none A-only. Its six A-later play games were search
quality observations, not by themselves payment coverage gaps; all six
recovered at exact depth 8/unlimited. That source had Dragonstorm, Goblins,
fresh Alchemist, Hinata and Mazes End net-worse, and a +9.45% A/original
CPU premium with partial co-load. These are historical measurements of that
source. The [latest alpha/Bloom fresh block](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-alpha-bloom-1541000-complete/report.md)
is 7 decks better / 61 tied / **Hydras alone worse (+1)**; Goblins ties
there but remains +1 in the published pool. All five latest A-later games
recover at exact depth 8/unlimited, and A's fresh CPU premium is 8.36%.
The selected coverage-family counts above were not rerun on this later
source, so they remain a bounded inventory rather than a closure claim.

Before an adoption recommendation, test whether any of the 18 shared
Mirrorwing `ENUM-GAP` lines improves an outcome under a selective fresh-hold
release. Merfolk's five T4 reports have a no-earlier-gain call for their
sampled position; their underlying oracle/apply disagreement still needs a
correctness disposition. Make
an explicit useful/no-objective-gain/unknown call on the remaining heavy and capped
families. Blood Sun's sampled T4 decision is now classified as no earlier
objective gain; this does not remove its cap or classify other seeds.
Preserve the raw classes and the original payer control.
No report here changes a default, ground truth, profile or clean-deck ledger.
