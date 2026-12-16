# Goblins 1526322: conditional safe walk is a rejected repair

2026-12-16. The [previous focused probe](../goblins1526322-three-probes-complete/report.md)
found 71 A-only turn-two walk calls made globally unbounded by Skirk
Prospector's conservative one-step model fallback. This follow-up tested
the finite bound for selections **omitting** every unsafe candidate,
while preserving the unbounded path for selections containing one.

The isolated branch `wip/mana-proto-a-group-bound-20261216` at
`89758c128b4fc5b09c3885117d06c25766f49df4` has the default-off
`MTG_AUGMENT_SAFE_WALK=1` experiment and print-only
`MTG_AUGMENT_SAFE_WALK_VERIFY=1`. The final Release binary SHA-256 is
`dfafe6d3f03fc14132a759096b307c4d35f614572b570df5b80714d087557e0a`.
Each mode ran the same two-arm Goblins 1526322 manifest at its shipped
60 ms, depth-7 profile, with the published composite flags. All six
games exited 0, without forecast divergence.

| Mode | Original | A | A T2 charged enumeration visits |
| --- | --- | --- | ---: |
| Flag off | T3, 103,185 units | T4, 109,782 units | 51,118 |
| Conditional walk on | T3, 103,185 units | T4, 109,782 units | 51,118 |
| Verify (full walk) | T3, 103,185 units | T4, 109,782 units | 51,118 |

All 71 affected calls took the plain DFS. Their safe-only capacity was
0–2 mana, below the sum of the safe candidates' printed costs (8–15).
The verifier ran the full walk and traced **at least 304** selections
above the proposed safe bound (it prints at most eight per scope). None
emitted a plan; it reported zero bound violations. With the cut enabled,
the A win turn, digest, deterministic units, T2 budget use and charged
visit count stayed exact. This narrow test supports the cut's local
soundness but does not establish its soundness on other boards. The CPU
times of these one-game runs are too small and noisy to use as a ratio.

This does **not** close Goblins or reduce the candidate's 6.90% pooled
CPU premium. The unsafe-candidate fallback is a real source of globally
unbounded walk scopes, but bounding the selections that omit Skirk does
not repair the budget failure on this witness. The three net-worse decks
remain open. No shared default, ground truth, reference or fixed candidate
source changed. The adoption verdict remains **HOLD**.

Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` here to
check the retained raw receipts.
