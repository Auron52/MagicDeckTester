# Prepayment observer isolation and cost (2026-12-23)

The first prepayment observer had a cost defect in the **study**, not in live
payment. The copied-alternative replay installs its own payment recorder while
the real payment observer remains in scope. That observer consequently chose
again on copied alternative boards. The original 720-game +11.4% CPU result in
`l2-prepayment-probe-report.md` includes this duplicate work. The real
prepayment choice and its first-bill parity result remain valid.

`CopyApplyIsolation` now suspends the prepayment observer for every copied
replay, including the chooser's own independent replay. The payment entry also
checks for a nonempty cast line and nonzero bill before copying a request.
The observer still changes no live taps. On the pinned ten-game manifest, the
unguarded build called the observer 5,354 times and timed 76 distinct indexed
attempts; the cast-line guard alone left 4,681 calls and 76 indexed attempts.
With copy isolation and the guard, there were **73 calls and 73 attempts**.
All ten live win files, 4,280 non-timing study receipts, and the 30 first-bill
pairs remained equal to the probe-off control; 24 pairs had legal identical
replays and six had no option on either side. The Release focused unit gate
passed **18/18 cases, 226/226 assertions**.

Two same-binary 720-game pairs used `l2-flex-single-event-720.json`, the best
copied-arm flags in `docs/design/one-payer-study-checkpoint-2026-12-23.md`,
32 batch threads and `MTG_PGO=0`. The second pair reversed arm order.

| Pair and order | Probe off CPU ms | Probe on CPU ms | On − off | Ratio |
| --- | ---: | ---: | ---: | ---: |
| 1: off, on | 3,418,309 | 3,471,716 | +53,407 | 1.015624× |
| 2: on, off | 3,429,396 | 3,422,759 | −6,637 | 0.998065× |

Each probe-on arm made **4,677 real chooser calls**, with no duplicate indexed
calls. Direct chooser time summed **3.406 s** and **3.258 s**, respectively;
the slowest single call was 20.845 ms and 14.156 ms. Each pair had identical
**18/18 live win files**, **8,059/8,059 copied score rows**, and **205,401**
non-timing study receipts as a multiset. The first-bill parity was identical
in both: 1,408 legal equal-board option pairs, 152 with no option, zero
mismatches. The fresh control score table also matched the earlier control
byte for byte.

The whole-batch CPU deltas change sign between run orders, so this workload
does not resolve an overhead below roughly two percent. The direct timer
excludes request construction and scope teardown, and this already instrumented
study does not predict the cost of serving the candidate in search or live
play. The 11.4% observation is superseded. The next gate is a default-off
shared search/real payer prototype through the safe payment hook, with a
separate live quality and cost A/B. No shared default, ground truth, profile,
or reference changed.

Raw receipts are `l2-prepay-{isolated,reverse}-720-{on,off}-study.log.gz`,
with matching `-batch.log`, `-scores.tsv`, and `-wins/` artifacts. The ten-game
diagnostics are `l2-prepay-cost-before-ten-*` and
`l2-prepay-cost-guard-only-ten-*`; the final unit receipt is
`l2-prepay-cost-final-unit.log`. Release binary SHA-256:
`4c1a5b65d12c19ea61a1c65938d5105d6292b794a2b8dd4e96e6bf4d628e8298`.
