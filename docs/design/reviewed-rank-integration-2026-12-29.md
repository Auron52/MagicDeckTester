# Reviewed rank integration: White Knights and Prevent Damage

The USER approved White Knights' conditional Silverblade rank and its
attack-ready partner tie, and Prevent Damage's Green Sun's Zenith and
Vito/Dina cast positions. This integration starts at shared tip
`65d037567` and carries those two deck-local amendments with their
default-ON switches. The separate White Knights pair-search option and
Prevent Damage all-main-2 experiment are absent.

The Release binary built from this integration source ran the paired
manifest `logs/reviewed-rank-batch-20261229/paired.json` with 32 workers;
the completed batch output is beside it.
Each comparison changed only its deck's reviewed-order flag. The
standard seeds begin at 12600001 for White Knights and 12620001 for
Prevent Damage; 2HG uses each base plus 100000. Each format has the
same seed and game index in both arms, split into 50-game jobs.

| Deck | Format | Pairs | Faster / slower with approved order | Work ratio | CPU ratio |
|---|---|---:|---:|---:|---:|
| White Knights | standard | 1,000 | 0 / 0 | 1.000 | 0.988 |
| White Knights | 2HG | 500 | 0 / 0 | 1.000 | 0.995 |
| Prevent Damage | standard | 1,000 | 0 / 0 | 1.002 | 1.056 |
| Prevent Damage | 2HG | 500 | 0 / 0 | 1.003 | 1.018 |

All 120 jobs exited successfully. Several play digests changed, but no
game changed win turn. The Prevent Damage CPU increase comes with
almost unchanged work, so this check supports correctness and outcome
neutrality rather than a speed claim. The built unit target passed both
White Knights cases (16 assertions) and the Prevent Damage reviewed-order
case (28 assertions). The full smoke gate remains before landing.
