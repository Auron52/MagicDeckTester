# Corrected wave guard: published Goblins control

2026-12-16. The exact suite-trained PGO+LTO binary for private source
`adeeac97f` (`src` tree `b686d64021ee8da4d445dd80f13f443af61205f5`)
replayed the published Goblins 1526322 original/A pair with the fresh-run
flags, including A-only wave reservation at 10% and walk cut off. It ran
under the two-slot small-job lane while the 69-deck fresh population ran.

The original still wins T3 and A still wins T4. Both win digests and search
unit counts exactly match the [published population](../full-b24-1526000-complete/report.md):
original `34b1c87e556b9bf2`, 103,185 units; A `123984371a199488`,
109,782 units. There is no forecast divergence. Thus the corrected guard
does **not** repair the separate published Goblins deficit. This focused
control says nothing about other published seeds or block-wide CPU.

Run `python3 verify.py` and `sha256sum -c SHA256SUMS` here to check the
retained manifest, output and raw rows. Adoption remains **HOLD**.
