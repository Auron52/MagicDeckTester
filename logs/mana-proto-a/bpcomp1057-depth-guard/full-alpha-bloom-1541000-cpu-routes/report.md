# Fresh-block A CPU routes: the gate is only part of the premium

2026-12-16. This is a read-only analysis of the [verified 69-deck fresh block](../full-alpha-bloom-1541000-complete/report.md), source `6385e446b`, PGO+LTO binary SHA-256 `83a3cfa12ac0b1be0d77e1e06829033dd8d0be4a0a9e4e253de229f8f1343e39`. `audit.py` parses all **69,000 A `[mana-play]` game lines** from that archive's `batch.err.gz` and checks exactly 1,000 per deck against its `result.json`. The engine labels `gate` as asks/pay/refuse/nover/memo/**nanoseconds**; `pf` counts prefilter asks/refusals/rebuilds/candidate builds. The CPU premiums are paired-arm thread-CPU totals from `result.json`.

| Deck | A CPU premium (s) | Measured gate time (s) | Gate asks | A gate pays | Prefilter rebuilds |
|---|---:|---:|---:|---:|---:|
| Eldrazi Displacer Flicker | 552.4 | 307.1 | 54.67M | 154,146 | 2.58M |
| Unpredictable Cyclone | 527.5 | 168.3 | 167.40M | 11,630 | 12.88M |
| Gods | 520.6 | 1.7 | 2.19M | 0 | 61.77M |
| Snow | 435.9 | 129.2 | 21.16M | 0 | 11.60M |
| Accomplished Alchemist | 430.3 | 226.5 | 72.09M | 3,703,397 | 2.63M |
| Blood Sun | 421.2 | 41.9 | 19.97M | 302 | 37.82M |

These six account for 50.1% of the block's 5,759.4-second premium. Across **all** decks, the measured A gate took 1,590.4 seconds. In a purely accounting counterfactual where all that gate time vanished and every other cost stayed fixed, A would still cost **6.05% more CPU** than original (73,061.4 versus 68,892.4 seconds). Removing real gate work would change search, so this only caps the saving available from code timed *inside* that gate when other work stays fixed; it is not a proposed implementation.

The four zero-win-turn-change decks in this table (Cyclone, Gods, Snow, Blood Sun) contribute 1,905.1 seconds of premium, but only 341.0 seconds of measured gate time. They log **124.07 million prefilter rebuilds** in total. Rebuild count is not elapsed time and does not prove each rebuild is avoidable. It identifies prefilter/walk setup as the next computation target, especially Gods and Blood Sun; optimizing only work timed inside the gate cannot close their CPU gap. EDF and Alchemist have substantial gate time but also useful A gains, so suppressing those queries by deck or by outcome would not establish preservation of useful lines.

Hydras is separate: its fresh premium is 78.9 seconds, with 23.9 seconds in the gate, while the [losing seed's census](../hydras1541284-wave-budget-probe/report.md) pins its quality loss to 8,324 extra turn-six enumeration-charge units before the breakpoint wave. A CPU-only improvement does not count as a Hydras repair unless that finite-budget witness and the wider deck block improve without losing known A gains.

Run `python3 audit.py` here to reproduce the raw totals. This analysis changes no engine source, defaults, profile, ground truth, reference or adoption status.
