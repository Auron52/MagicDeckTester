# Pirates: current-source validation of the reviewed cast order

The USER reviewed the full Pirates order on 2026-09-27; it ships through
`MTG_PIRATES_CAST_ORDER`, default ON. The current decklist has thirteen
distinct nonland names and the current `--cast-order-report` gives each
a distinct rank. Daring Buccaneer's rank moves with its live reveal
condition, as the reviewed rule specifies. The payable-order fallback
remains enabled in both arms of this check. The original adoption and
measurement record is in `docs/design/analysis-Pirates.md` under
"Cast order (USER review 2026-09-27)".

## Fresh paired play

Binary `build/scratch/phantom/mtg.ph4` uses guarded source `1d37e0e50`.
The shipped profile and value play were used at depth 5 / 20 ms. The
arms differ only in `MTG_PIRATES_CAST_ORDER`; all other current defaults
are the same. Standard has 1,000 pairs from seed 9780001. 2HG has
500 pairs from seed 9790001, 30 starting life and two opponent heads.
Each pair shares its seed and game index.

| Format | Pairs | Order faster | Order slower | Changed play digest | Search units on/off | CPU on/off |
|---|---:|---:|---:|---:|---:|---:|
| Standard | 1,000 | 10 | 0 | 474 | 0.97050 | 0.97392 |
| 2HG | 500 | 4 | 0 | 262 | 0.99261 | 0.99854 |

Every faster game gains one turn. There is no slower game to replay at
depth 8. The manifest, summary and per-game `.wins` files are in
`build/scratch/pirates-order-current/`.

**Verdict:** the complete USER-reviewed cast order remains enabled and
passes current-source validation. No amendment is proposed.
