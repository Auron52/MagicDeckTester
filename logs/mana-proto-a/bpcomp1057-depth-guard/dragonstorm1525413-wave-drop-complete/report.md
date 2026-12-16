# Dragonstorm 1525413: breakpoint-wave duplicate cause

An isolated print-only diagnostic at source commit `857017db4` (Release binary SHA-256 `ab39753622410b49e267f279c64220a5ebec0e6d86c919136f393c6452f32fa5`) counts failed cast payments during each breakpoint-wave apply, including nested continuation casts, then crosses that with the existing post-apply state dedup result. Each arm is a separate one-game process with `MTG_BP_WAVE_SHAPES=1`, `MTG_DUMP_WINS=1`, and `MTG_DUMP_UNITS=1`; its manifest contains the published seed, profile and flags. Both exit 0 and reproduce the published original T4/digest `e6dd84a21e861709`/15,026 units and A T5/digest `0d8c92ca96709aba`/58,705 units. No forecast divergence appears.

| Turn-four, depth-one wave outcome | Original | A | A minus original |
| --- | ---: | ---: | ---: |
| Duplicate state, no failed cast | 4,141 | 12,628 | +8,487 |
| Duplicate state, failed cast | 979 | 3,036 | +2,057 |
| Fresh state, no failed cast | 3,475 | 3,869 | +394 |
| Fresh state, failed cast | 736 | 1,070 | +334 |

The duplicate counts are **whole-game diagnostic totals** for turn-four depth-one nodes, not solely the aborted turn-one depth-four pass. They show that failed cast payments explain only 2,057 of the 10,544 extra duplicate states in this trace. The earlier [P17 ledger](../dragonstorm1525413-budget-path-complete/report.md) directly measures the turn-one pass and establishes that extra breakpoint-wave work consumes its budget. This split does not identify a lossless pre-apply test for the larger no-failure group. A proposed payment-only prune would therefore target a minority of the observed extra duplicates; it is not yet a source repair.

The fixed composite candidate and HOLD verdict remain unchanged. `verify-archive.py` checks exact raw receipts and the four diagnostic counts; `SHA256SUMS` pins the archive files.
