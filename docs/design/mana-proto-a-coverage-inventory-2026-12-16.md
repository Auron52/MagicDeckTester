# Mana prototype A: coverage inventory (2026-12-16)

This inventory separates *observed payment coverage* from finite-budget play
quality. The latest broad raw census is report §149's 66-deck, 1,126-game
`conv896` on canonical i115, archived in
`logs/mana-proto-a/diagnostics885-901/evidence.tar.gz`. It is **not** a
current-source census for fixed candidate `841e0598e` or combined branch
`c02173b86`. Accomplished Alchemist, Eldrazi Displacer Flicker and
Galadriel were omitted from that broad census and sampled separately.

| Selected class in `conv896` | Original / A | Decks carrying the reports | Current disposition |
|---|---:|---|---|
| `ENUM-GAP` | 20 / 18 | Mirrorwing Dragon 18 / 18; Beasts 2 / 0 | Beasts' two are A coverage gains; the 18 shared Mirrorwing reports have no current-source usefulness verdict. |
| `APPLY-DROP` | 243 / 243 | Beasts 236 / 236; Unpredictable Cyclone 6 / 6; Merfolk Turns 1 / 1 | Beasts' six exact roots retain their native T5 win despite dropped-fee alternatives; payment legality and pump-checker discrepancy remain open. Cyclone's six T5 alternatives were evaluated as same-turn in the older §60 check. Merfolk Turns remains unclassified here. |
| `ORACLE-GAP` | 63 / 63 | Merfolk Turns 52 / 52; Mirrorwing Dragon 6 / 6; Beasts 5 / 5 | The Beasts roots retain their T5 objective, but the payment/pump comparison is unresolved. The Merfolk and Mirrorwing reports need utility review. |
| `CAPPED` | 14 / 14 | Jumbo 6, Modern RW Burn 3, Stompy Surprise 2, Goblins 1, Melira Pod 1, Mazes End 1 per arm | Removing only the gate limit in the five non-Maze decks left native wins/digests/units exact and no selected issue in §150; it does not prove unrestricted coverage. The two witnessed Maze T6 roots already retain T6 lethal (§151), while the raw cap remains. |

The separate heavy discovery (§60.1, six games) found two opaque Alchemist
combo macros per arm and 98 original / 68 A capped decisions; Galadriel
had 236 `UNMODELED` observations per arm because payment enumeration was
capped; EDF had three `PHANTOM` and seven `DOMINATED-LAND` reports per arm.
One-game samples cannot close those families. The older Alchemist 1523401
exact depth-8/unlimited replay has repeatedly reached memory caps without a
win row, so its recovery verdict remains inconclusive. The new combined-
source Alchemist 1536753 replay is also still running; its current 8 GiB cap
has not been reached.

There is concrete evidence that coverage can buy a useful line: report
§152–§153's funded Cyclone T6 fixture is T7 in the original at depth
8/unlimited and T6 after A carries the verified continuation payment.
The candidate contains that repair. The six-block EDF mirror control also
preserves the A depth-8 gains in its matching original comparison. Those
are **closed source examples**, not a count of remaining useful gaps.

The fresh combined-source 69-deck play batch has 13 forecast-divergence
seeds in both arms and none A-only. Its six A-later play games are search
quality observations, not by themselves payment coverage gaps; five
recover at exact depth 8/unlimited, and Alchemist 1536753 is unresolved.
Dragonstorm, Goblins, fresh Hinata and fresh Mazes End remain net-worse
quality work. The candidate's +9.45% A/original CPU in that fresh block
is a separate cost issue with partial co-load.

Before an adoption recommendation, refresh the selected census on the
combined source, review the 18 shared Mirrorwing `ENUM-GAP` and the
Merfolk/Mirrorwing oracle reports for an earlier feasible win, and make
an explicit useful/no-objective-gain/unknown call on the heavy and capped
families. Preserve the raw classes and the original payer control.
No report here changes a default, ground truth, profile or clean-deck ledger.
