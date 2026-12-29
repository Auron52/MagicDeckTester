# Auras: current-source check of the reviewed cast order

The USER approved the complete 18-position Auras order on 2026-10-14, with
Slippery Bogle before Gladecover Scout settled on 2026-10-15. It is enabled
by default through `MTG_AURAS_ORDER`, and the current decklist and
`--cast-order-report` still contain the same 18 distinct ranks. The original
45,000-game order A/B is in `docs/design/auras-cast-order-2026-10-14.md`.
It found two slower 2HG games that did not recover at depth 8 on that source;
both involved the separate Light-Paws fetch rule.

## Current guarded-source A/B

Binary `build/scratch/phantom/mtg.ph4` uses guarded source `1d37e0e50`.
Three arms share the shipped Auras profile, value play, seeds and game
indices: order OFF, reviewed order ON, and reviewed order ON with the
existing `MTG_LP_FETCH_MV_AWARE` report arm. Standard used 1,000 pairs
from seed 9660001; 2HG used 500 pairs from seed 9670001, starting life
30 and two opponent heads. Each job used depth 5 / 20 ms. Only the named
flags varied.

| Format and arm vs order OFF | Pairs | Faster | Slower | Changed play digest | Search units ratio | CPU ratio |
|---|---:|---:|---:|---:|---:|---:|
| Standard, reviewed order | 1,000 | 0 | 0 | 249 | 1.00018 | 0.99341 |
| Standard, order + MV-aware fetch | 1,000 | 0 | 0 | 263 | 1.00016 | 1.00075 |
| 2HG, reviewed order | 500 | 0 | 0 | 127 | 1.00020 | 1.00301 |
| 2HG, order + MV-aware fetch | 500 | 1 | 0 | 134 | 0.99517 | 1.04732 |

The MV-aware arm's one faster game is 2HG index 196, T5 to T4. Its CPU
ratio reflects a small contended sample; its search-work ratio is lower.
The manifest, summary and per-game `.wins` files are in
`build/scratch/auras-order-current/`.

## The two historical slower seeds on current source

The earlier report's 2HG d3/b10 index 1665, seed 11401666, now wins on
turn 4 with order OFF, order ON and order + MV-aware fetch. The former
order T5 loss is gone at its original setting.

The earlier 2HG d0 index 8546, seed 11308547, still gives order OFF T4,
order ON T5, and order + MV-aware fetch T4. At the required depth-8,
unlimited-budget recovery check on the current source, **all three arms
win T4**. The order's depth-0 slower result therefore recovers; the
original October result, where the order stayed T5 at depth 8, no longer
applies to this source. Raw replays are `historical.*` and `deep.*` in the
same scratch directory.

**Verdict:** the complete USER-reviewed order remains enabled and passes
the current paired and slower-game recovery check. The MV-aware fetch
change is a separate, default-OFF Light-Paws policy question; this check
does not adopt it or change the reviewed cast order.
