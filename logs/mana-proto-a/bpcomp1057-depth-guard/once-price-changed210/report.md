# Once-per-key pricing: 210 changed-win-turn A games reject the global rule

2026-12-16. Private default-off source
`8e2da19ea048a196042f507ac05c572ed479bc38` (source tree
`ce7e1c0064f11496aa16e4fbaf87c36640945c8c`), PGO+LTO binary
SHA-256 `c9f834169b203f312dc46c01f4cd80d4274d53444d43c68dca87d27866f61502`,
trained on Goblins. The pinned manifest has 210 exact one-game A jobs:
all published changed-win-turn seeds from six complete 69-deck
populations, with their original decks, profiles and game indices.
Each scope ran flag-off and `MTG_BP_REPEAT_PRICE_ONCE=1` on that same
binary under the one-big-run lock, 24 workers and a 30 GiB RSS cap.
All four batches completed 210/210 games with zero forecast divergences.

The first scope used the manifest's older process flags as an extra
control. The **decision scope** also set the current combined candidate's
`MTG_BP_DEV_SEQ_ALL`, `MTG_DVS_DEFER_DEPTH_GUARD`,
`MTG_AUGMENT_HASTE_SPLIT` and `MTG_EDF_EMPTY_M2_MIRROR`. The corrected
flag-off baseline differs from the older-flag baseline in exactly four
games, including the known Jumbo 1533316 and EDF 1534977 repairs. The
[archive verifier](verify-archive.py) checks every job by name and this
flag-scope distinction.

| Scope | A earlier with price once | A later with price once | Same-turn digest changes |
| --- | ---: | ---: | ---: |
| Older flags (control) | 15 | 1 | 0 |
| **Combined candidate flags** | **14** | **1** | **0** |

Under the correct combined flags, eight Alchemist games, three EDF
games, Dragonstorm 1525305, Goblins 1526322 and one Cyclone game move
earlier. But **EDF 1525080 moves T7→T8**, losing a known A gain; its
units rise 82,950→117,099. The Goblins witness moves T4→T3 and the
Dragonstorm witness T5→T4. A separate [exact-list audit of EDF
1525080](../edf1525080-once-price-cause/report.md) finds all 83
eligible same-key repeated lists equal in the flag-off game, so list
stability alone does not protect that gain.

This is a selected changed-row screen, not a 69-deck held-out result.
The global once-per-key price is **rejected** because it gives up a
useful line, despite recovering the local Goblins loss. It still
derives repeated lists and has no measured CPU saving. No full
population is warranted for this version. The fixed combined candidate,
profiles, shared defaults, references, ground truth and **HOLD** remain
unchanged; the Dragonstorm/Goblins source-closure gate stays open.

Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` here to
verify the retained raw results.
