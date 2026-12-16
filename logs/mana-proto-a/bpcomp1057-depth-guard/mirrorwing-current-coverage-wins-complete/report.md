# Mirrorwing current-source coverage: per-game objective screen

2026-12-16. The nine Mirrorwing Dragon seeds in the [current-source coverage
census](../current-source-coverage-conv896-complete/report.md) were replayed in
both arms with the same manifest and global flags, now retaining per-game win
turns and digests. The combined-source PGO binary SHA-256 was
`427ae0c3ae757e313d3347a4f5f9be35370f133c255e4b3c7340e1748109659f`.
One small-lane worker used a 4 GiB cap. Both jobs exited 0 and reproduced
the census's nine-game average, aggregate digest and search units; all nine
per-game win turns and digests match between arms. The raw jobs, oracle
streams, game rows, runner and checker are here.

| Selected class | A reports | Affected games | Gap turn vs current win | Objective call |
|---|---:|---|---|---|
| `ENUM-GAP` | 18 | gi 0, 3, 4, 8 | T2/T3 vs T4, T3 vs T4, T3 vs T4, T2 vs T3 | **Potentially useful**; an earlier win remains possible, not established |
| `ORACLE-GAP` | 6 | gi 6 | T4 vs T4 | **No earlier win from these T4 decisions** in this game; the oracle disagreement remains |

The original arm has the same 18 Mirrorwing enumeration gaps and six
oracle gaps at the same decisions. Most enumeration reports involve Gold Rush
producing a Treasure that pays a later action. This is a real payable-line
enumeration omission in both arms; a forced-line or deeper outcome check is
needed to determine whether any of the four games can win earlier. The
oracle-gap game's native turn-4 win makes an earlier win from its turn-4
decisions impossible, but says nothing about other seeds or the underlying
payment disagreement.

A focused eight-job control reran the four enumeration-gap seeds in both
arms with and without `MTG_SEL_GATE_EXACT_VERIFY=1`. All eight per-game win
turns and digests stayed exact, and the verifier printed
`refused=0 VIOLATIONS=0`. This particular diagnostic did not reach the
gate responsible for the Gold Rush omissions; it cannot establish that
those omissions are harmless. The two raw control directories and their
runners are included in this archive.

Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` to verify the
raw receipt. This screen changes no source, profile, default or adoption
verdict.
