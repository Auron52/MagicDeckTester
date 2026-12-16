# EDF 1525080: list stability does not protect the A gain

2026-12-16. The same PGO+LTO binary and combined-source flags as the
[210-game screen](../once-price-changed210/report.md) replayed EDF seed
1525080 with the print-only exact-list audit. Private source is
`8e2da19ea048a196042f507ac05c572ed479bc38`, source tree
`ce7e1c0064f11496aa16e4fbaf87c36640945c8c`; PGO binary SHA-256
`c9f834169b203f312dc46c01f4cd80d4274d53444d43c68dca87d27866f61502`.
The flag-off A game wins T7 at 82,950 units. The once-price A game wins
T8 at 117,099 units. Both runs have zero forecast divergences.

The flag-off audit covers all 83 charged, budget-reading same-key
repeats: **83/83 complete plan lists match their first exact-key list**,
with no size or key cap skips. The once-price run also has zero list
differences in its two eligible repeats. Thus an exact-list-stability
condition alone cannot prevent this loss of a known A gain. Repricing
changes the finite-budget search path even when the repeated lists are
stable. The global rule is rejected; no combined-source default changes.

Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` here to
check the retained raw results.
