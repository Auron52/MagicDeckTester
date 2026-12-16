# Lookahead alpha 1.26: 210 known changed A games

2026-12-16. Private default-off source `5c27fd44b` (tree
`611e3d8f859c8ad13cded74672fc009a8b79adf3`) was built with
PGO+LTO after full-suite training. Binary SHA-256:
`80851d4d3b6e3da382ecc88ff18d85994ddfa13b765004ac60640eba8cbc58b6`.
The exact [210 changed A jobs](../once-price-changed210/report.md)
from the six published 69-deck populations were run at the shipped
deck profiles and current combined flags. Both batches used 32 workers,
the same binary and a 30 GiB process cap. All 420 games completed with
zero forecast divergences.

The default alpha `110` reproduces the [archived combined-candidate
control](../once-price-changed210/combined-off.out) exactly on all 210
job win turns, digests and deterministic units. With alpha `126`,
**one game wins earlier, none win later, and no same-turn digest changes**:

| A game | 1.10 | 1.26 |
|---|---|---|
| Dragonstorm 1534904 | loss, 36,908 units | **T7**, original digest, 50,556 units |
| Bruna 1525724 | T6, 43,516 units | T6, same digest, **51,869 units** |

Bruna is the only other unit change. Its +8,353 units show that this
search-schedule lever can spend more work without changing the play;
this screen does not establish a CPU saving. The [four-seed two-arm
control](../la-alpha-four-complete/report.md) also verifies that alpha
1.26 leaves the original Dragonstorm rows unchanged while repairing
the A loss and preserving A's known gain. The 210-game result is a
selected witness screen, not a held-out 69-deck population or proof of
Dragonstorm deck closure. A matched pooled Dragonstorm screen and a
cost measurement are still required. The combined adoption candidate
remains `c02173b86`; **HOLD** adoption and shared defaults unchanged.

This archive retains the exact manifest, runner, per-game win/unit
receipts, batch streams and checker. Run `python3 verify-archive.py`
and `sha256sum -c SHA256SUMS` here.
