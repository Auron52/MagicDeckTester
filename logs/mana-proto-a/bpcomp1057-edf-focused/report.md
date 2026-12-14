# Composite breakpoint candidate: focused EDF outcomes

2026-12-14. Baseline: validated i137 binary, SHA-256
`9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af`.
Candidate: `S8/bpcomp1057/mtg-bpc1`, SHA-256
`7b9a54c5571f1154517ce05ada0b71111dcadb6e6f4ee8af71eaf4459f356cc0`,
source commit `1a63140c1`. The baseline and candidate manifests are identical
within the play and depth-8 comparisons. Each cell below is original/A win turn.

| EDF seed | i137 play | candidate play | i137 d8/b0 | candidate d8/b0 |
|---|---:|---:|---:|---:|
| 1519700 | 5 / 6 | **5 / 5** | 5 / 6 | **5 / 5** |
| 1519243 | 6 / 5 | 6 / 5 | 6 / 5 | 6 / 5 |
| 1519309 | 4 / 3 | 4 / 3 | 4 / 3 | 4 / 3 |

The candidate restores A's lost 1519700 line at both settings and preserves
the two reverse cases where A wins sooner. On 1519700, the candidate A and
original arms have the same result digest in both comparisons. This is
focused correctness evidence for the missing multi-breakpoint line. It is
not a broad quality or CPU verdict: the separate Gods 1519162 replay shows
a candidate-caused finite-budget regression in both arms, and the candidate's
full quality sample remains in progress. The main prototype branch has not
adopted this candidate.

The four subdirectories retain the exact manifest and the engine's stdout
and stderr for each comparison.
