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
case (28 assertions). A corrected full smoke gate remains before landing.

## Full smoke audit and correction (2026-12-30)

The first 334-job full smoke completed in 23 minutes. Nine keys changed:
four White Knights digests, four Prevent Damage keys, and one Black Drain
2HG digest. The searched-depth Prevent Damage gi45 went T5 to T6 at the
shipped budget and persisted at 4x, 16x, and depth 8 with unlimited budget.
White Knights depth-zero gi39 went T4 to T5, offset by gi617 T6 to T5;
gi39 recovered T4 at depth 8. No ground truth was accepted.

Black Drain inherits `PreventDamageProvider`, so the reviewed-order flag
had changed its search as well. The amendment now checks the provider name;
the reproduced Black Drain 2HG gi1 is byte-identical with that flag off
and on. The Prevent Damage exact trace showed the rank alone kept the
old T5 Zenith plus Wish line. The added Vito/Dina ordering search caused
the T6 choice even when the plan held no such pair. Its candidate hook
now returns no alternatives for those plans, preserving the ordinary
plan path; it still emits both orders when Vito and Dina occur in the
chosen cast set. On the corrected binary, Prevent Damage gi45 is T5
with either arm, and White Knights gi39 is T4 with either arm at depth 8.
The focused unit passed 32 assertions. The corrected full smoke rerun
completed all 334 jobs in 21 minutes: 326 keys matched committed ground
truth and eight changed only in the two reviewed decks. Its per-game audit
found zero searched slower or faster games, 20 searched equal-turn play
changes, and the same one slower / one faster White Knights depth-zero
pair. A 68-job trace batch replayed every one of the 34 changed games
with the flag off and on; all 68 turn/digest records matched the old and
new per-game logs. Each first changed action was the reviewed Silverblade
or Zenith ordering, except the same-turn card-selection changes those
orders induced. Black Drain matched its old fingerprint. The smoke results
were accepted with the depth-zero exception recorded, and
`test/check_gt_logs.py` reported 1,948 consistent logs, zero stale or
missing. Evidence is under `build/scratch/reviewed-rank-batch/`.
