# Haste-split source on the simplified branch: fresh 69-deck population

Comparison-only source `b578c2b0aa8fd2511e2212d8212c57dfdbf5d5b9` on
fresh seeds 1536000–1536999, 1,000 paired seeds per each of 69 decks.
Every deck used its shipped play profile, including Jumbo at 20 ms. Both
arms used the same PGO+LTO binary (SHA-256
`5981d590ed3b3339911a6e3cc939913d49ed6061116629afb0671875a3f7fc9b`),
source and budget; the A-only haste split was explicitly enabled. The
manifest SHA-256 is
`3f5aa030981b106d2993bf4d2a33f615de639989e22f31f967b864bf62bc8635`.
This source descends from review-branch commit `c1de990b1`, which uses the
simplified hard composite scope. It is **not** the published fixed composite
candidate at `841e0598e`; the latter has different staging logic. The
unrecognized `MTG_DVS_DEFER_DEPTH_GUARD=1` value did not restore that logic.
These results characterize this isolated branch, not the adoption candidate.
The engine exited 0 after 13,800 jobs and 138,000 games; the analyzer
verified all 69,000 paired seed rows and their unit rows.

| Measure | Result |
|---|---:|
| Decks better / tied / worse | **7 / 60 / 2** |
| A games earlier / later / recovered / lost | **28 / 5 / 0 / 0** |
| Same-turn digest changes | 441 |
| A/original thread CPU | **1.09339** (75,124.0 / 68,707.2 seconds) |
| Forecast-divergence lines | 26 across 13 seeds, all paired; 0 A-only |

The two net-worse decks are **Hinata +1** and **MazesEnd +1** summed turn.
The full deck table is in `main69-table.md`. Fresh Jumbo ties, Dragonstorm
is −1 and EDF is −3 summed turns. This block therefore does **not** pass
the user's every-deck-net-no-worse gate. It also does not establish a CPU
improvement: A uses 9.34% more pooled thread CPU in this population. A
one-core reference-safety scan overlapped part of the Blood Sun batch; the
within-run arm comparison includes that shared background load. The
no-effect `MTG_DVS_DEFER_DEPTH_GUARD=1` environment value was passed to
both arms and emitted the binary's unrecognized-flag warning.

## Later-game recovery

| Deck | Seed | Original / A at play | A at depth 8, budget 0 |
|---|---:|---:|---:|
| AccomplishedAlchemist | 1536753 | 5 / 6 | **Inconclusive** |
| AccomplishedAlchemist | 1536866 | 7 / 8 | 7, recovers |
| AccomplishedAlchemist | 1536988 | 5 / 6 | 5, recovers |
| Hinata | 1536506 | 6 / 7 | 6, recovers |
| MazesEnd | 1536040 | 4 / 5 | 4, recovers |

Four exact new-source replays have exited 0 with no forecast divergence or
cap exit. The last Alchemist replay ran 45 minutes in the one-core, 8 GB lane
without a win row or cap exit. It was stopped (exit 143) after the source
baseline mismatch was found: this simplified branch is not an adoption
candidate, and its long tail cannot satisfy the fixed-candidate gate. The
partial stream and exact manifest are archived as an inconclusive attempt.

An A-only source-off control replayed all 33 seeds with changed win turns
between the full-run arms. Every source-off win turn and play digest exactly
matches the source-on A row. Thus the new Hinata and MazesEnd witness losses
were present without the haste cut; this is a focused control, not an
all-game source identity proof. The isolated source cut's older Jumbo
seven-block results are archived separately.

The separately validated EDF empty-pass mirror is absent from this source.
A clean branch combining it with the haste split has been created for
focused interaction checks. No shared default, profile, ground truth,
reference, or adoption state changed. This result cannot change the published candidate's **hold** verdict.

The archive contains the manifest, every per-game win/digest/unit row,
complete engine streams, paired CPU summaries, forecast-divergence lines,
source identity and SHA-256 receipt. `result.json` is the machine-readable
69-deck census.
