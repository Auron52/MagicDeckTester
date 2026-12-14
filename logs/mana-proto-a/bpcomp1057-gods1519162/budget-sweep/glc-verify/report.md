# Gods 1519162: game line cache verification on the composite candidate

The frozen `bpc1` binary (`7b9a54c5`, source tree `52a5f8be`) ran the
published original-arm Gods 1519162 play-setting job at depth 6, budget
20 ms. The `off` and `on` jobs differ only in `MTG_BP_DEV_SEQ_ALL=0/1`;
both set `MTG_GAME_LINE_CACHE_VERIFY=1`, `MTG_DUMP_UNITS=1`, and
`MTG_FD_ORACLE=1`. The verifier recomputes game line cache hits and uses
the fresh answer where it reaches one. Each engine exited zero with one
CLI depth/budget banner, a win/unit pair, and no forecast divergence.

| Composite | Win | Digest | Units | Verified hits | Disagreements | Material disagreements | Early returns not verified |
|---|---:|---|---:|---:|---:|---:|---:|
| Off | T7 | `acc05fecc262009e` | 66,142 | 620 | 154 | 0 | 1,583 |
| On | T7 | `acc05fecc262009e` | 75,682 | 798 | 213 | 0 | 1,965 |

With the cache operating normally, the composite-on control wins T8
(`79,930` units); disabling that cache restores T7 (`73,342` units).
Verification also restores T7 in this seed. None of its completed
rechecks found a disagreement that changes the queried cutoff result.
The disagreement counts include answers beyond the cutoff, and the
early-return counts limit verifier coverage. Verification changes the
work schedule, so these jobs establish neither a cache defect nor a
production fix. The candidate still fails its shipped-budget quality
check and remains unmerged.

`on/` and `off/` hold the complete manifests, batch streams, metadata,
and win/unit receipts. `run.py` reconstructs the two jobs from the
frozen candidate and source manifest using a fresh scratch directory.
