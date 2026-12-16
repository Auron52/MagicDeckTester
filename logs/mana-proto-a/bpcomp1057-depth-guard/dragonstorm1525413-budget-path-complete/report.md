# Dragonstorm 1525413: turn-one budget path

This corrects the earlier [turn-one host report](../dragonstorm1525413-turn1-host-complete/report.md): A's leafless depth-4 pass **did not complete**. In the `P16` record, status `1` means overrun and rollback. A spends its last 17,279 units on that pass after 721 units on depths 1–3, exactly reaching the 18,000-unit turn-one limit, then commits depth 2. The original depth-4 pass completes in 14,293 units and commits depth 4.

Three paired, print-only replays of the pinned composite Release binary (`bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`) used the published Dragonstorm profile, seed and flags. All six games exit 0, reproduce original T4/digest `e6dd84a21e861709`/15,026 units and A T5/digest `0d8c92ca96709aba`/58,705 units, and emit no forecast divergence.

| Turn-one depth-4 pass | Original | A |
| --- | ---: | ---: |
| Units | 14,293 | 17,279 |
| Status | 0: completed | 1: overrun, rolled back |
| `fs_bp_wave` units | 9,727 | 13,623 before overrun |
| Committed depth | 4 | 2 |

The turn-one root trace shows the original third `Dwarven Hold` variant, with two `Lotus Bloom` suspends, returns a T4 tail. A's pass stops after the first two `Dwarven Hold` variants. The turn-two path trace identifies the original T4 child as `Mercadian Bazaar` under that third turn-one variant. The A path never reaches this parent in its aborted depth-4 pass. This establishes a finite-budget search-work cause for this game, not a missing win in a completed pass. The extra breakpoint-wave work is a measured cost difference; its underlying enumeration choice still needs a safe repair.

The fixed candidate and HOLD verdict remain unchanged. The archive holds manifests, engine streams, raw game receipts, and `verify-archive.py`; `SHA256SUMS` pins every file other than itself. Scratch inputs were copied into this archive; the three diagnostics are `fsw-path-t1`, `fsw-path-t2`, and `p17`.
