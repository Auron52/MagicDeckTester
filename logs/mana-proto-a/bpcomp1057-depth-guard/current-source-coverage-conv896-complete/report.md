# Current-source mana coverage census (2026-12-16)

**Complete, comparison-only.** The exact `conv896` seed/deck cohort was rerun on
combined candidate `c02173b86` (source tree `8b8debb6`, PGO SHA256
`427ae0c3ae757e313d3347a4f5f9be35370f133c255e4b3c7340e1748109659f`).
All 140 jobs and 1,126 games completed with engine exit 0. The two arms use
the original and candidate payment switches, with the candidate's three
nonbinding/no-plan/lazy switches on in its arm. The composite depth guard,
haste split and EDF mirror were on globally in both arms, as in the fresh
combined-source play batch. Oracle mode 2 and resource-board checking were on.
The batch used 32 workers and a 28 GiB process RSS cap. The manifest,
driver, analyzer, raw streams, source receipt and result are in this directory.

| Selected observation | Old original | Current original | Old A | Current A |
|---|---:|---:|---:|---:|
| `ENUM-GAP` | 20 | 20 | 18 | 18 |
| `APPLY-DROP` | 243 | 243 | 243 | 243 |
| `ORACLE-GAP` | 63 | 63 | 63 | 63 |
| `APPLY-DROP-ORDER` | 4 | 4 | 4 | 4 |
| `DOMINATED-CREATURE` | 3 | 3 | 3 | 3 |
| `DOMINATED-HASTE` | 4 | 4 | 4 | 4 |
| `CAPPED` | 14 | 21 | 14 | 21 |
| Decks without a selected observation | 54/66 | 53/66 | 54/66 | 53/66 |

The only selected-class change is seven `CAPPED` reports per arm in Blood Sun
seed 30000001. All seven per arm are repeated reports of the same T4 main-1
`cast:Blood Sun` decision, capped by the oracle's 768 MiB board budget. The
game's win turn remains T4 in both arms; its digest and search units changed
from the older source in both arms. This is an unresolved oracle coverage cap,
not evidence that the candidate alone regressed play. The prior Goblins cap
remains one per arm. The 18 A-side Mirrorwing enumeration gaps and the
Merfolk/Mirrorwing oracle gaps remain exactly flat on this cohort.

This census measures selected payment coverage on an older, deliberately
bounded 66-deck cohort. It excludes the heavy Alchemist, EDF and Galadriel
families and does not classify whether each gap would produce an earlier win.
It does not establish quality, CPU cost or adoption readiness. The current
source has closed the separate Jumbo play-quality deficit, but the old
coverage list has not shrunk; useful-gap disposition is still required.
