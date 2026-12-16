# Goblins 1526322: deterministic once-per-key pricing recovers the local loss

2026-12-16. Private source `8e2da19ea048a196042f507ac05c572ed479bc38`
(source tree `ce7e1c0064f11496aa16e4fbaf87c36640945c8c`) adds the
default-off `MTG_BP_REPEAT_PRICE_ONCE=1` comparison lever. The optimized
Release binary SHA-256 is
`1218fb231edc17eae3b4160a410b92142f763e80fa975bce72cc9d30e6aae2f4`.
It records a completed, charged, budget-reading exact breakpoint key in a
per-game ledger. Later derivations of that key still run, but their
enumeration work is priced as if the list had been reused. The ledger
does not consult the plan cache's physical residency; it clears at each
game start. This is a **pricing experiment**, not an adopted cache or a
proof that the price is valid for every deck.

The same two-arm Goblins manifest and shipped 60 ms/depth-7 profile as
the [charged-repeat audit](../goblins1526322-charged-repeat-audit/report.md)
were replayed in three modes, each with one worker. The flag-off run
reproduces the fixed candidate exactly.

| Mode | Original | A | Original units | A units |
| --- | --- | --- | ---: | ---: |
| Flag off, normal cache | T3, `3c2030e99fbfde37` | T4, `b95f67a257af89bc` | 103,185 | 109,782 |
| Price once, normal cache | T3, `3c2030e99fbfde37` | T3, `3c2030e99fbfde37` | 21,444 | 21,552 |
| Price once, 1 KB cache | T3, `3c2030e99fbfde37` | T3, `3c2030e99fbfde37` | 21,444 | 21,552 |

The normal-cache run marked 770 exact keys across both games and used
the discount on 638 derivations (5,120 raw enumeration visits). The
1 KB control forced 36,646 muted recomputations and used the discount
on 15,132 derivations (228,831 raw visits), yet **both game rows and
units match**. Neither run emitted a forecast divergence. This is
strong local evidence that the price does not follow cache residency
on this witness. The different raw derivation counts explain why these
short runs are not a CPU comparison.

The source does not yet skip the repeated enumeration itself, so it has
no demonstrated CPU saving. Exact-list stability and this local outcome
are insufficient for the user's deck-wide no-worse rule. The next gate
is a same-binary 210-game screen of all published changed-win-turn A
seeds, followed by a fresh held-out population if it preserves gains.
The combined candidate and **HOLD** verdict are unchanged.

Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` here to
check the retained raw results.
