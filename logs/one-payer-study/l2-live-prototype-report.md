# Default-off shared payer pilot (2026-12-23)

`MTG_MANA_L2_PAYER_PROTOTYPE=1` arms the copied A-core flex chooser for a whole
`AIEngine::TakeTurn`, covering search and real apply. A payment with a recorded
cast line asks it for a legal option **before** native pays. The existing SAFE
payment hook tries that option on the same board and falls back to the native
payer if the script cannot pay. The chooser runs under `CopyApplyIsolation`,
which mutes its own selector for copied replay; the independent mana oracle's
payment tables propose no option. This is a default-off WIP experiment. It
currently excludes human manual-tap play and the copy-only study mode, so
viewer and non-clairvoyant integration remain open.

The Release focused unit gate passed **18 cases / 226 assertions**; the full
Release executable passed **5,351 cases / 3,887,729 assertions**. With the
flag unset and with `=0`, the pinned Hinata game 5 kept its old T5 digest;
with `=1`, its win file still matched. A traced `=1` run of that game served
16,905 model-script payments across search and real apply, with zero traced
script failures. Without trace, it took 6,795 CPU ms versus 910 ms off.

The same-binary ten-game, six-deck pilot used
`l2-prepayment-ten.json`, the best copied-arm flags from the checkpoint, and
Release on both arms (`MTG_PGO=0`). The full search/real arm made Alchemist
game 0 win T4 instead of T5. Two other games changed play digest but kept the
same win turn; seven win files were equal. No game slowed. CPU totaled
**10,473 ms off → 57,476 ms on (5.49×)**. The flag-off digests match the
earlier ten-game study control exactly. This is too costly to widen into a
general search payer without a different algorithm or a strong reuse bound.

The diagnostic `MTG_MANA_L2_PAYER_REAL_ONLY=1` keeps the selector off search
boards while allowing it on the real board. It is not an adoption arm because
search and execution then price different payments. On the same ten games, it
kept Alchemist T5 and made Hinata game 17 T6 instead of T5; total CPU was
10,933 ms. The full search/real arm kept Hinata T5. The Alchemist T4 gain thus
comes from changed search scoring, and Hinata shows why a real-only shortcut
can be wrong.

The two-game counter run (Alchemist game 0 and Hinata game 17) measured:

| Arm and game | Search calls / choices | Real calls / choices | Win turn |
| --- | ---: | ---: | ---: |
| Shared, Alchemist | 93,732 / 90,812 | 9 / 8 | 4 |
| Real-only, Alchemist | 93,620 / 0 | 8 / 8 | 5 |
| Shared, Hinata 17 | 12,557 / 11,225 | 7 / 6 | 5 |
| Real-only, Hinata 17 | 7,401 / 0 | 11 / 10 | 6 |

The independent `MTG_POST_APPLY_ORACLE=1` audit of the shared arm's two changed
games preserved their T4 and T5 wins. Its three output records cover 26 real
payments and contain only three informational `END-FLOAT` findings: zero
UNPAYABLE, FOREIGN-TAP, or DOMINATED findings. This is a focused safety check,
not a broad correctness or quality gate.

Raw ten-game batch and win receipts are `l2-live-prototype-isolate-ten-{off,real,on}-*`;
the two-game call-count runs are `l2-live-prototype-counts-two-{real,on}-*`.
The Hinata safe-hook trace is `l2-live-prototype-hinata-trace.log.gz`; unit
receipts are `l2-live-prototype-isolate-unit.log` and
`l2-live-prototype-full-unit.log`. The oracle
audit is `l2-live-prototype-audit-two*`. The Release binary SHA-256 for the
three-arm and audit runs is
`44076f261c635da46c6734c1566054d83dc5622d364c62eb6a4fd519d367c68c`.
No shared default, ground truth, profile, or reference changed.
