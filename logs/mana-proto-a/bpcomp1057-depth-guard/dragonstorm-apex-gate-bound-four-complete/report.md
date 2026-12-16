# Dragonstorm: single-Apex credit in the exact mana gate

2026-12-16. A private, comparison-only source commit
`17cec0dad8a292f3e962aab34ab6e775640fc71e` (source tree
`222a0b8d0dd07b6ec11cb93b207eb4ea9b52d459`, Release binary SHA-256
`e2d39a2d460cf9833e5b56652ad3798442ab2ab6b52daf9168fa8ce97d15820c`)
credits the visible resolution float from a **single** hand-cast Apex in
`BuildManaGateIndex`. The scalar odometer retains its prior two-copy bound.
The change targets the exact gate's known false refusals on seed 1534607;
it is not in the combined candidate or any shared default.

The four-seed runner uses the archived one-game jobs, shipped 20 ms
Dragonstorm profile, one worker, a 4 GiB cap, and the combined candidate's
flags in both arms. Every job exits 0 with no forecast divergence.

| Seed | Published original / A | New original / A | Result |
| ---: | --- | --- | --- |
| 1525305 | T4 / T5 | T4 / T4 | A deficit repaired |
| 1525413 | T4 / T5 | T5 / T5 | Original turn-4 line lost |
| 1534607 | T5 / T4 | T4 / T4 | Useful turn-4 line retained |
| 1534904 | T7 / loss | loss / loss | Original turn-7 line lost |

The new source makes both arms agree on all four seeds, but that agreement
is **not** a quality closure. The two lost original wins are finite-budget
search regressions. The 1525413 rows spend roughly 59,500 units, and the
1534904 rows spend 36,969 units before losing. An upper bound that admits
more selections is insufficient to preserve the best searched line under
the shipped budget. This probe is rejected before a population or CPU run.
The earlier [Apex exception probe](../dragonstorm-apex-gate-four-complete/report.md)
kept the two original lines on these seeds; its pooled cost and quality
remain unmeasured. Neither result closes the published Dragonstorm deck
deficit or changes the adoption hold.

`meta.json`, both manifests, game rows, and engine output are the raw
receipt. `run.py` is the exact runner, and `source.patch` is the isolated
source diff. No profile, ground truth or reference was changed.
