# Dragonstorm 1534904: augmentation flag ablation

2026-12-15. Ten single-game controls on the isolated print-only source commit `f53f6daa99f2168a7123ee795a4ec7ad5976ad19` used the exact published seed, shipped 20 ms profile, same composite breakpoint environment, one worker and a 4 GiB process cap. The [runner](../run-dragonstorm1534904-la-flag-ablation.py) pins the binary SHA-256, source commit and input manifest. Every engine exited 0 with no forecast divergence. The archive holds each manifest, raw output, compressed stderr and win/unit files, plus an independent checker and SHA-256 receipt.

| Variant | Turn | Total units | Turn-2 fallback pass costs | Depth 4 |
| --- | ---: | ---: | --- | --- |
| Published original flags | T7 | 46,753 | 40, 360, 1,621, 4,336, 18,237 | entered |
| Published A flags | loss | 36,908 | 40, 360, 1,642, 4,801 | skipped |
| A with core augmentation off | T7 | 46,753 | 40, 360, 1,621, 4,336, 18,237 | entered |
| Core augmentation on, all six companion flags off | loss | 37,448 | 40, 360, 1,642, 4,801 | skipped |
| A with each companion flag off in turn (six runs) | loss | 36,908 except native tail off: 37,448 | 40, 360, 1,642, 4,801 | skipped |

The original and A rows exactly match the published win turns, digests and units; turning core augmentation off also matches the original digest. On this seed, **core `MTG_MANA_SOLVER_AUGMENT` causes the 486 extra units through depth 3 and the start-gate crossing.** None of the six companion flags changes those pass costs or the decision when toggled individually. `MTG_MANA_NATIVE_TAIL=0` changes 540 units elsewhere in the game, but not this turn-2 gate. This is a seed-specific ablation, not a general quality or CPU assessment of any flag. The next investigation should apportion the extra 21 and 465 units among the fallback candidates or nested rollout paths inside augmentation.

No prototype source, shipped profile, shared default, ground truth, reference game or adoption verdict changed.
