# Dragonstorm: exact-gate suspension under widened walk

2026-12-15. A comparison-only private source commit `f1cff500a244c5199ddd3bdd872a54b6a95dc407` (source tree `543be4c494e372b66a52d8c6b5f6d7d7406610f2`, Release binary SHA-256 `f28327ccfc4030c407c6a3c7e775dc364ed6e174dffb329200fc91667d92af77`) adds `MTG_AUGMENT_WIDEN_SUSPEND_GATE=0`. It keeps the old selection-exact mana gate active while leaving A's optimistic walk widening on. The default and explicit `=1` retain the fixed candidate's behavior. This is a diagnostic: the gate can reject A's newly reachable subsets, so `=0` is not a proposed fix.

The [four-seed runner](../run-dragonstorm-walk-gate-four.py) replays all four Dragonstorm win-turn changes from the six published held-out populations, using exact A job flags, the shipped 20 ms profile, one worker, and `MTG_MANA_SOLVER_PLAY_STATS=1`. Every arm exits 0 with no forecast divergence and exact published default rows.

| Seed | Original | A default and explicit on | A with exact gate kept | A with walk widening off |
| ---: | ---: | ---: | ---: | ---: |
| 1525305 | T4 | T5 | T4 | T4 |
| 1525413 | T4 | T5 | T4 | T4 |
| 1534607 | T5 | **T4** | T5 | T5 |
| 1534904 | T7 | loss | T7 | T7 |

For every seed, the exact-gate-kept and walk-off arms match the published original digest and unit row, while default and explicit-on match the published A digest and unit row. The per-game payment stats show **zero A pay admits in all 16 new game rows**; every A gate query refuses. This separates the two consequences of widening on these seeds: the changed rows come through **suspending the selection-exact gate**, rather than from widening the odometer alone or from a positive A payment verdict. The earlier [walk-off tradeoff](../dragonstorm-walk-extra-four-changed-complete/report.md) showed that either broad switch discards the useful turn-4 line at 1534607. Neither switch is an adoption candidate.

The next source investigation is to identify which selection-exact refusal hides the useful 1534607 line, and which gate-suppressed positions buy only work on the deficit seeds. A selective gate or sound bound must preserve the first without retaining unnecessary work from the second. The independent verifier checks every raw game and payment-stat row against the published populations, flag masks and source receipt; `SHA256SUMS` checks all archived files. No fixed candidate source, shipped profile, shared default, ground truth, reference game or adoption verdict changed.
