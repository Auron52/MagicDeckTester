# Donate bucket options after the user's clarification

The user clarified on 2026-12-15:

> I was suggesting bucketings for Donate that combine the relatively useless cards together and was suggesting either combining all of Memory Lapse, Thoughtseize, Toxic Deluge and Innocent Blood or separating the spells that can kill Abyssal Persecutor (Toxic Deluge and Innocent Blood) from the others (Thoughtseize, Memory Lapse) if needed. However, I said Thoughtseize a second time in place of Innocent Blood.

The initial candidate is the two-group option, preserving removal of our own
Abyssal Persecutor as a distinct mulligan role. The tracked candidate policy is
`decks/Donate/Donate.buckets.json` in BROAD. Its four cross-group `keep_apart`
constraints preserve that distinction across later discovery runs. Its two
`merge` rules retain the user's rationale. This changes mulligan bucketing;
actual casting, life payments, sacrifice choices and card effects stay distinct.

Static counts use the frozen scout's exact deck and existing fetchland bucket,
with three Toxic Deluge, two Innocent Blood, four Thoughtseize and one Memory Lapse.
For each bucket capacity c, multiply the coefficient polynomial by
`1 + x + ... + x^c`, retaining degrees zero through seven. Double each hand-size
coefficient for play and draw. These are counts, not timing or quality evidence.

| Option | K | Size-seven compositions | All H1–H7 cell sides | Reduction |
| --- | ---: | ---: | ---: | ---: |
| Original scout, four spells separate | 20 | 398,240 | 1,125,216 | — |
| Deluge + Blood; Thoughtseize + Lapse | 18 | 213,146 | 620,534 | 44.9% |
| All four in one bucket | 17 | 142,851 | 426,362 | 62.1% |

The paired candidate's H1–H7 composition counts are
18,166,1048,5103,20457,70329,213146. Automatic rediscovery under the policy can
move additional classes, so K18 is the expected result from the measured old
classes, not a completed native discovery verdict.

The original K20 scout finished normally and passed strict physical review of
all1,125,216 sides. HOST `logs/Donate_mullgen/fallback-reviews-20261215/scout/`
preserves the terminal review; the original56.8MB R=1 probe stays in its frozen
checkout. Its native FAST138.8h and COMPLETE277.6h projections apply to K20.
Do not present a proportional reduction as a measured ETA for either new option.

No policy was written into PRIMARY, the active Coin checkout, or the frozen K20
Donate checkout. Do not launch the old fallback helper's K20 `generate` phase:
the new human ruling requires a separate versioned setup. The old terminal
verdict deliberately proceeds to Coin verification and does not approve generation.

After the priority Coin/Triple readiness work, prepare a fresh frozen Donate
candidate with this policy and the matching official PGO engine. Reconcile the
settings/K contract through the canonical finalizer, verify actual discovery and
fingerprints, then price a compatible scout before full generation. Keep every
generation and scout alone. Changed policy/bucket fingerprints prevent directly
reusing or pooling the old K20 probe into the new table; never rewrite identities
to force reuse. Preserve the old probe for the original policy.

The all-four alternative remains a user-authorized option if the paired candidate
is still too expensive or its quality comparison warrants it. Human role grouping
is not proof of equivalent keep/bottom decisions. Adoption still requires the
canonical in-game keep and confounded-bottoming A/B checks at their full sample
bar, regression review and physical artifact verification. No new engine run,
profile generation, adoption or quality verdict is claimed by this preparation.
