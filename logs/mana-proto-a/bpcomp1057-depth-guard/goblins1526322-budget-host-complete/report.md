# Goblins 1526322: turn-two budget host and A flag ablation

2026-12-16. Exact published Goblins jobs were replayed on clean isolated
source `0a6b9372b2371c28c30c3f677edcad7a0ab05bbe` (source tree
`ba2209e4d61790b4f4ca259781cbf50ca12ef0b5`, full-suite PGO+LTO
binary SHA-256
`6f43175d7af1f30a2ae1920722e9773d2eda8376106276df4a6efcfee26a1be6`).
The sole behavior addition on this source is Dragonstorm-specific and is
inactive on Goblins. The paired `MTG_FSW_TRACE=1`, `MTG_P16_TRACE=1` and
`MTG_P17_LEDGER=1` diagnostics print only. All exact old/A controls retain
the published win turns, digests and units: original T3/103,185 units and
A T4/109,782 units, without a forecast divergence. The
[verifier](verify-archive.py) compares raw receipts with the published
1,000-seed block and checks all diagnostic and ablation rows.

The first action difference is already known: on turn-two second main, A
casts Pashalik Mons while the original passes and later wins with the
turn-three Matron/Muxus line. The new turn-two search traces locate the
earlier decision cause. Both arms have a 54,000-unit turn-two second-main
decision limit. The original uses 47,400 decision units and its depth-two
pass sees a turn-three tail. A uses 54,002 units and its depth-two pass
has only a no-win tail before the limit. The printed pass records are:

| Arm | Decision units / limit | Final depth-two pass units | Tail | Charged enumeration visits in that pass |
| --- | ---: | ---: | ---: | ---: |
| Original | 47,400 / 54,000 | 46,932 | T3 | 44,054 |
| A | 54,002 / 54,000 | 53,534 | no win | 51,118 |

Thus A charges 7,064 more enumeration visits before its capped decision
ends; the two arms reach different portions of the search, so the
difference is a work-path observation, not proof that all 7,064 visits
are removable duplicates. The depth-two FSW trace shows a T3 tail only in
the original. Both passes have P16 status 2 (anytime rescue); the A
decision's outer limit is the decisive distinction.

The eight-job [ablation](ablate/manifest.json) turns off each A flag one at
a time under the exact 60 ms shipped profile. Disabling core
`MTG_MANA_SOLVER_AUGMENT` restores the original T3, digest and units.
Disabling any of its six support flags separately retains A's T4 and
digest. Only disabling `MTG_AUGMENT_NO_PLAN_PRICE` changes total units
(109,782→109,924), still T4. No ablation emits a forecast divergence.
The core augmentation's larger enumeration path is the relevant next
target; a support-switch tweak is not a repair on this seed.

This is a mechanism diagnosis, **not** source closure. Raising the whole
Goblins budget is already known to be nonmonotonic on this seed (A T3 at
80 and 200 ms, T4 at 60 and 120 ms). Any proposed work reduction or
provider ordering must keep A's useful resource-funded lines and pass a
full Goblins seed screen, exact depth-8 recoveries and a fresh block.
The fixed candidate, shared defaults, ground truth, references and
**HOLD** verdict remain unchanged.

Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` here to check
the archive.
