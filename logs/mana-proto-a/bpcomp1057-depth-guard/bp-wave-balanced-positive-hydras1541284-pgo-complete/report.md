# Hydras 1541284 PGO identity control

2026-12-16. The exact suite-trained PGO+LTO binary used in the fresh
69-deck run (private source `adeeac97f`, source tree
`b686d64021ee8da4d445dd80f13f443af61205f5`) replayed the published
Hydras 1541284 original/A pair with the same flags. Both arms win T6 with
digest `912008e578e5db59`; the A row has 76,366 search units. All raw
rows match the [full same-seed Release closure](../bp-wave-balanced-positive-all69-1541000-complete/report.md).
This confirms that the PGO binary reproduces the known quality fix; it
does not establish fresh held-out quality or a source-to-source CPU saving.

Run `python3 verify.py` and `sha256sum -c SHA256SUMS` here to check the
retained inputs and outputs. Adoption remains **HOLD**.
