# Exact request cache on the A-core payer prototype (2026-12-23)

`MTG_MANA_L2_PAYER_CACHE=1` is a default-off, per-`TakeTurn` cache for the
default-off A-core payer prototype. A board hash only finds a bucket. Every
candidate hit then compares the complete board and the bill, cast actions,
paying spell/source context, reserved host, and unseen-line flag. It replays
the saved option on a copy under the current paying context before serving it.
Only successful choices are stored; invalid hit replays fall through to a
fresh solve. Entries are capped at 8,192 per decision by default;
`MTG_MANA_L2_PAYER_CACHE_MAX` can raise the cap to at most 32,768. No cache
survives the decision. The independent oracle remains separate.

The read-only counter first found 93,732 search chooser calls across 9,022
distinct partial board hashes in Alchemist game 0, and 12,557 calls across
4,394 hashes in Hinata game 17. Hash counts alone cannot establish exact
request reuse, so the cache experiment used full equality.

The same-binary two-game A/B with `MTG_MANA_L2_PAYER_COUNTS=1` measured:

| Game | Cache | CPU ms | Exact hits / misses | Stored | Invalid replays |
| --- | ---: | ---: | ---: | ---: | ---: |
| Alchemist 0 | off | 23,184 | 0 / 0 | 0 | 0 |
| Alchemist 0 | 8,192 | 15,528 | 43,956 / 49,785 | 22,464 | 0 |
| Alchemist 0 | 32,768 | 13,859 | 57,588 / 36,153 | 33,232 | 0 |
| Hinata 17 | off | 4,179 | 0 / 0 | 0 | 0 |
| Hinata 17 | 8,192 | 3,240 | 6,132 / 6,432 | 5,099 | 0 |
| Hinata 17 | 32,768 | 3,319 | 6,132 / 6,432 | 5,099 | 0 |

Both cached caps preserved the exact two win files, the model-choice counts,
and the search work-unit counts. The larger cap helps Alchemist but not
Hinata: its remaining misses are distinct requests or no-choice results, not
capacity. A same-binary ten-game, six-deck comparison measured **56,990 ms
uncached versus 43,072 ms at the default cap**, with all ten win files and all
285,511 search work units equal. Native flag-off took **10,254 ms** and its ten
win files matched the prior native control. The cache makes the A-core
prototype faster, but still about **4.2× native CPU**. It is not a general
search-payer candidate at this cost.

The rebuilt Release full unit executable passed **5,351 cases and 3,887,729
assertions**. The next arm should rank the native payer's legal choices with a
bounded calculation, while preserving the same result in search and real
apply. No shared default, ground truth, profile, or reference changed.

Raw two-game batch, win and counter receipts are
`l2-live-prototype-{hash-two-on,cache-two-off,cache-two-on,cache32768-two-on}-*`;
the same-binary ten-game arms are `l2-live-prototype-cachecontrol-ten-{off,on}-*`
and `l2-live-prototype-cache-ten-on-*`, and the unit
receipt is `l2-live-prototype-cache-full-unit.log`. Release binary SHA-256:
`21135aa4c6c46c5e0203586af9bd0747915520ec8ba2caeee7432b8f018a45e1`.
