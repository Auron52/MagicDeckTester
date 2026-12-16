# Dragonstorm early Bloom ordering: four changed seeds

A default-off provider-only move-order experiment tries turn-one plans suspending both `Lotus Bloom` copies before plans suspending fewer. It removes no plan. The focused Release source is isolated commit `c0db0aa0c` (binary SHA-256 `71c33f8cf7fcc3475840cf34e03db9d667108919a327e517b0b2288857893732`); it also includes the print-only wave diagnostic from its parent. The same behavior change without that diagnostic was cherry-picked to isolated candidate commit `0a6b9372b` for PGO and broad replay. The fixed composite source remains unchanged.

The four seeds are **every Dragonstorm game with a changed win turn** in the six published 69-deck populations. Exact old and A controls reproduce the published win turns, digests and units on all four, with no forecast divergence. The probe arm ran in a separate process with `MTG_DRAGONSTORM_T1_BLOOM_FRONT=1`; its four manifests retain the published deck, profile, seed, game index, life and opponent. All jobs exited 0.

| Seed | Original | A default | A with Bloom-first |
| ---: | ---: | ---: | ---: |
| 1525305 | T4 | T5 | T5 |
| 1525413 | T4 | T5 | **T4** |
| 1534607 | T5 | **T4** | **T4** |
| 1534904 | T7 | Loss | Loss |

On seed 1525413, the Bloom-first arm reproduces the original T4 digest with 976 game units, versus 15,026 original and 58,705 default A units. The print-only turn-one trace shows its first depth-four root plan is `Dwarven Hold; Lotus Bloom; Lotus Bloom`, with a T4 tail after 243 pass units and committed depth 4. This is the same line the default A pass reached too late to finish. The probe **repairs one known game and preserves the one known Dragonstorm A gain**, but leaves two known deficits and has not been screened on unchanged seeds. It is not a deck-level or adoption result. A PGO full Dragonstorm replay and fresh paired block are required before proposing it.

The controls omit an explicit `MTG_DVS_DEFER_DEPTH_GUARD=1` environment setting; their exact published receipts show it is inert on these four games. The broad replay will set the published guard explicitly. The fixed candidate, shared defaults, references, ground truth and HOLD verdict remain unchanged. Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` here to verify the retained evidence.
