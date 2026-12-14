# Fresh1059 Alchemist A-only depth-8 recovery targets

The sequential retry uses frozen i137, `--depth 8 --budget-ms 0`, and only
the six A-arm jobs in `S8/recover1019-f1059b-trial30/manifest.json`. A
field-by-field comparison with the COMPLETE fresh1059 manifest found no
differences outside job name, games=1, seed/game index, depth, budget and
ignore-play-profile. The seed/game-index fields select exactly the published
fresh1059 game in each ten-game chunk; all A flags, deck/profile paths,
starting life, opponent settings and max turn are unchanged.

The archived `fresh1059-complete/all-games.json.gz` supplies these targets:

| Seed | Original play win | A play win | A depth-8 recovery requires |
|---:|---:|---:|---:|
| 1523401 | T4 | T5 | T4 or earlier |
| 1523453 | T4 | T5 | T4 or earlier |
| 1523669 | T5 | T6 | T5 or earlier |
| 1523850 | T5 | T6 | T5 or earlier |
| 1523885 | T4 | T5 | T4 or earlier |
| 1523948 | T5 | T6 | T5 or earlier |

The two-worker attempt exited 137 at 16 GiB with zero game verdicts. Its
receipt is in `f1059b-2worker-cap16/`. The A-only retry has one worker and a
30 GiB cap. Its script is archived as `f1059b-trial30-run.py`; a cap exit is
an inconclusive recovery check, not an A loss.
