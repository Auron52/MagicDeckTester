# Fresh1059: eighth held-out mana prototype population

2026-12-14. Frozen i137 Release binary, SHA-256
`9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af`,
source tree `af72a96edba169359c4d9b0ca5653be1109c6c9a`. One pooled batch
ran 69 decks, original and A, 1,000 seeds per arm per deck on the unused
1523000–1523999 block, using each deck's play settings. `meta.json` and
`result.json` are COMPLETE, engine exit and launcher final return code are 0,
and `batch-terminal.txt` records 13,800 jobs / 138,000 games. The archived
`all-games.json.gz` has exactly 1,000 matching seed keys in each arm of every
deck. `main69-table.md`, manifest, metadata, result and wall receipt are
preserved beside it. `driver.log` retains the parameterized helper's
historical `fresh1017` print label; its final line records `rc=0` for both
driver and engine, while the manifest and metadata identify this population
as fresh1059.

| Fresh1059 | Result |
|---|---:|
| Deck means better / tie / worse | 5 / 62 / 2 |
| Games earlier / later / recovered | 28 / 7 / 1 |
| A / original per-game thread CPU | 1.07536 |
| Forecast-divergence seeds | 9, all present in both arms |

The seven later A games are six Accomplished Alchemist seeds (1523401,
1523453, 1523669, 1523850, 1523885, 1523948) and Cyclone 1523884.
Cyclone's [depth-8/unlimited replay](recover/f1059a/report.md) is T5/T5;
the first six-seed Alchemist replay hit its 16 GiB memory cap without a
completed game. Its [failure receipt](recover/f1059b-2worker-cap16/report.md)
is archived; an A-only sequential retry is running in
`S8/recover1019-f1059b-trial30/`.
EDF 1523110 is the one recovered win (original unwon/A T8). Its
[depth-8/unlimited replay](recover/f1059c/report.md) stays original unwon/A
T8, a useful A-only line the original cannot recover at that backstop. The
18 raw forecast-divergence lines are retained in `fd-lines.txt`; all nine
deck/seed pairs occur in both arms.

| Nonzero fresh1059 deck | Summed A minus original turns |
|---|---:|
| Elves | −15 |
| EldraziDisplacerFlicker | −7 |
| NivMizzetCombo | −2 |
| Bruna | −1 |
| Fungus | −1 |
| UnpredictableCyclone | +1 |
| AccomplishedAlchemist | +3 |

Across all eight complete fresh populations, 8,000 paired seeds per deck,
the pooled result is **9 better / 58 tied / 2 worse decks**. JumboCactuar
remains +2 summed turns and UnpredictableCyclone is +1. NivMizzetCombo is
now −1 after fresh1059's −2. The mixed-binary pooled A/original thread CPU
ratio is 1.07131. These totals were recomputed from all eight archived
`all-games.json.gz` files, scoring an unwon game as turn 9 and checking each
population's deck deltas against its `result.json`.
`pooled-eight.json` retains every deck's exact summed delta and the CPU sums.

The user's strict no-worse-deck adoption bar still fails. The Alchemist
depth-8 recovery gate also remains unverified until its six replays finish.
No adoption, shared default, ground truth or clean-deck ledger change follows
from this population.
