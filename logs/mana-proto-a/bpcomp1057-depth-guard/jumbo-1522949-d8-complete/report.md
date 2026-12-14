# Jumbo seed 1522949: depth-8/unlimited check

The composite candidate replayed both exact 5,000-seed Jumbo templates
at depth 8 and unlimited budget, with one worker and pinned source,
binary and shared flags. Both jobs exited 0 with exact CLI banners
and 0 forecast divergences.

| Setting | Original turn | A turn |
|---|---:|---:|
| Play depth 6, 20 ms | 4 | 4 |
| Play depth 6, 24–40 ms | 5 | 5 |
| Depth 8, unlimited | **4** | **4** |

Depth-8 digest is identical in both arms: `48117ae185fa6abf`.
Thus the turn-4 line is reachable at depth 8/unlimited; the shared
24–40 ms regression is a finite-budget choice effect on this seed.
This does not make the 24 ms profile a shipped setting or establish
its causal CPU cost. No shared default changed.
