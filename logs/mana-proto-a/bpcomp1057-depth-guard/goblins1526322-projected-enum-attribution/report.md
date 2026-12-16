# Goblins 1526322: the 7,064 billed-visit gap is projected turn-three work

2026-12-16. Print-only instrumentation on isolated source
`289ae99ee2e83d14c7efb1830cb5c32d328b8fa5` records each
`EnumeratePlansCore` call's state identity, exact continuation key,
candidate menu, raw visits, no-plan price credit and canon-wave bill.
The optimized Release binary SHA-256 is
`325745aa4e103b1178089ffb954d05e0a7b003509aa0d7150318b0931117aca6`.
The two-arm manifest, shipped Goblins 60 ms/depth-7 profile and composite
flags are the same as the [budget-host replay](../goblins1526322-budget-host-complete/report.md).
Both traced runs and the separate cache-census controls retain original
T3/103,185 units and A T4/109,782 units, with the published digests and
no forecast divergence. The [verifier](verify-archive.py) checks raw rows,
decision boundaries, visit accounting and cache-census summaries.

The decisive turn-two search decision contains **31 billed visits on
turn-two states in each arm**. Its projected turn-three enumerations
account for the entire final depth-two pass difference:

| Arm | Projected T3 canon-wave calls | Raw visits | No-plan price credit | Billed visits |
| --- | ---: | ---: | ---: | ---: |
| Original | 4,646 | 44,054 | 0 | 44,054 |
| A | 4,396 | 81,854 | 30,736 | 51,118 |

Thus A generates 37,800 more raw visits in these calls; its existing
`MTG_AUGMENT_NO_PLAN_PRICE=1` credit offsets 30,736, leaving **7,064**
additional billed visits. This reconciles the previously archived P17
pass ledger exactly. The direct turn-two walk and the conditional Skirk
safe-only cut are not the source of this billed gap.

Grouping the billed projected-turn calls by the engine's broader
`BuildDedupKey` identity gives 98 identities in both arms, 189 only in
the original path and 107 only in A's path. The shared identities bill
22,623 fewer visits under A; A-only identities bill 42,439 and
original-only identities bill 12,752, giving
`−22,623 + 42,439 − 12,752 = +7,064`. These are **different capped
search paths**, not an estimate of redundant work. The exact breakpoint
key includes arm and continuation context, so it is not a cross-arm
state-matching key.

Within each arm, some exact continuation keys recur hundreds of times
(maximum 275 calls for one key). The existing whole-game
`MTG_BP_REENUM_CENSUS` explains why this is not a trivial cache fix:
the original has 8,264 same-key repeat derivations and A has 7,443;
the dominant repeat class is `why=0x230` (original 7,949 calls /
78,588 visits; A 7,290 / 141,688). That mask means the derivation
read a budget predicate, charged the decision and was **unstorable**.
The breakpoint cache recorded **zero clears** in both controls. Reusing
these results without separating the budget-dependent verdict from the
state-dependent plan list would change the cache contract.

A one-game cache-pricing ablation bounds the opportunity but is not a
repair. With `MTG_CACHE_HIT_CHARGE=0` (free hits), both arms win T3 with
the original digest, at 21,444 original / 21,552 A units. This mode is
known to make budgeted results depend on cache residency and therefore
cannot be adopted from this result. With `MTG_CACHE_HIT_CHARGE=2`
(replay the first computation's charge), this witness remains original
T3/A T4 at the baseline deterministic units; earlier cross-deck work
found that mode overcharges warm hits. Both controls have zero cache
clears and no forecast divergence. Their short-run CPU times are not a
reliable speed comparison. The ablation shows that the pricing rule
matters to this finite-budget loss; it does not identify a safe price.

This is attribution, **not a repair or a CPU estimate**. The next
source investigation should test a budget-safe way to avoid repeated
continuation derivations or change the search schedule while preserving
every A-funded line and the original turn-three witness. The three
net-worse decks, December 22 source-closure gate and **HOLD** adoption
verdict remain open. No shared default, ground truth, reference or fixed
composite source changed.

Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` here to
verify the retained receipts.
