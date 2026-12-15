# Dragonstorm 1525413: turn-one search host

The exact published original and A jobs were replayed at shipped
20 ms play settings with the composite flags. Three print-only
diagnostics used the pinned composite Release binary
`bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`. All six raw win turns, digests and search-unit
receipts match the published population; no forecast divergence.

| Arm | Published play | T1 leafless depth-4 pass | T1 commitment |
| --- | ---: | --- | --- |
| Original | T4 | 14,293 units, completed, projected T4 | depth 4 |
| A | T5 | 17,279 units, completed, no projected win | depth 2 |

The full-search trace shows the original depth-4 line under
`Dwarven Hold; Lotus Bloom; Lotus Bloom` at the turn-one root.
The existing SolveWithLookahead turn-one trace emitted no root
records, so that diagnostic was aimed at the wrong host.
This locates the quality divergence in the turn-one value-play
leafless search. It does not prove why A fails to project the
line, and it does not repair the deck. The candidate and HOLD
verdict remain unchanged.

The archive contains all three exact manifests, engine streams,
raw win/unit receipts and a SHA-256 file.
