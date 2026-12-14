# Composite breakpoint candidate: completed regression backstop

2026-12-14. Baseline i137 SHA-256
`9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af`;
candidate bpc1 SHA-256
`7b9a54c5571f1154517ce05ada0b71111dcadb6e6f4ee8af71eaf4459f356cc0`.
Both runs use the identical 128-job manifest: regression decks at depth 3 or 5,
unlimited time budget, with a 2,000,000-unit per-game abandon cap. This is a
cost and sanity backstop, not a play-settings population or an uncapped
completeness test.

| Measure | i137 | bpc1 |
|---|---:|---:|
| Jobs | 128 | 128 |
| Games completed | 1,605 | 1,602 |
| Cap-abandoned games | 5 | 8 |
| Units on the 1,602 games completed in both | 20,184,627 | 22,331,118 (+10.63%) |
| Reported total job thread CPU | 2,063.648 s | 2,705.000 s (1.311x) |

The candidate alone hits the unit cap on Cyclone `d3` and `d5` game index 1,
and Hinata `d5` game index 1. They complete on i137. Existing abandonments
in both runs are separate; a cap abandonment is not an observed worse win
turn. On the 1,602 shared completed games, two win turns change, both better
under bpc1: Fluctuator game index 17 improves T5 to T3 at depth 3 and T4 to
T3 at depth 5. No shared completed game worsens in this backstop. Matched
Fluctuator work rises 6.18x across its 40 games; Stompy rises 1.51x.

`all-games.json.gz` preserves every completed per-game win turn, digest and
unit count by job and game index. The batch output and stderr preserve the
reported job costs and cap events. The candidate's larger CPU cost and extra
abandonments require broader measurement; its [Gods 1519162 play regression](../bpcomp1057-gods1519162/)
remains a separate acceptance blocker.
