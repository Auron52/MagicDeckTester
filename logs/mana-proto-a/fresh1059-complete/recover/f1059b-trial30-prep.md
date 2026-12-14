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

If the 30 GiB retry ends without completing seed 1523401, the guarded
`f1059b-profile36-run.py` can retry that exact A job under a 36 GiB cap while
capturing periodic jemalloc heap profiles. `--preflight` checks the frozen
binary, source tree, template, predecessor status and absence of a completed
win/unit pair for seed 1523401 without launching. The normal invocation
refuses to overlap a still-running 30 GiB retry or rerun a completed seed. Profiling
uses `lg_prof_interval:36` (64 GiB cumulative allocation per interval),
`prof_final:true` and `prof_gdump:false`; monitor scratch disk use during the
run. The exact same binary and profiling configuration reproduced the
published T5/digest/units on this seed at play settings (see
`profiling-smoke/aa1523401/`). A profile is diagnostic evidence about memory
ownership; the depth-8 win/unit pair is the recovery verdict. The 30 GiB run
exited 137 with no completed seed. The profiled retry then passed preflight
and started under a one-slot 36 GiB lane at 12:41 UTC; its result is pending.
After a terminal retry, `check_f1059b_profile36.py` validates the frozen
source/binary, exact template, depth-8 CLI banner and any complete win/unit
pair, then archives the streams, trace, all periodic profiles, a per-profile
hash/index and a symbolized report for the largest sampled live heap. Its
profile selector was checked against the 19-file play-setting control; the
largest interval is earlier than the final dump.
