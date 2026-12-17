# Where the corrected wave reserve cuts the three witnesses

**2026-12-17, same PGO binary/source as the fresh A block.** We replayed
Hydras 1541284, Storage Lands 1542271 and Blood Sun 1542373 separately with
the fresh flags plus print-only reserve and T6 direct-wave-win traces. Each
win turn, digest and unit count reproduces the archived reserve-on A result;
the verifier checks every raw row and trace line.

| Witness | Reserve cut | Result | T6 direct wave win trace |
|---|---|---|---|
| Hydras 1541284 | T6 d1, 75/78 base plans scanned, 1,132 units left | T6, 76,366 units | Yes: wave choice 0 at breakpoint 1, at 17,254 units; **386 units after the cut** |
| Storage Lands 1542271 | T2 d1, 83/85 scanned, 158 units left | T7, 91,246 units | None at T6 |
| Blood Sun 1542373 | T1 d1, 31/32 scanned, 882 units left | T6, 124,447 units | None at T6 |

The reserve-on versus reserve-off controls already establish causality:
reserve 10 restores Hydras and Blood Sun T6, while it turns both fresh Storage
T6 wins into T7. These isolated traces locate one cut per witness. Hydras's
T6 candidate is directly in the deferred wave phase, and the cut leaves the
units that reach it. Blood Sun's outcome changes after a **turn-one** cut;
this trace does not identify the winning later line or establish a direct
same-turn wave kill. Storage loses after a **turn-two** cut with almost no
budget left. A fixed reserve percentage applies the same trade at all three
nodes, which is why it moves the regression rather than closing it.

The next candidate stream should admit and price breakpoint work alongside
base plans based on the candidate available at that node, while retaining
original base-plan access. The trace does not show which Storage base plan
was skipped or prove that a particular ordering will preserve all three;
those are controls for the next implementation. This is diagnostic evidence
only. Run `python3 verify.py` and `sha256sum -c SHA256SUMS` here to check the
separate manifests, outputs and process receipts.
