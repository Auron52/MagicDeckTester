# CMC Burn bucket merge review — 2026-12-14 23:06 UTC

User asked for ETA and said some buckets can be merged as needed. Current
24-bucket generation remains active and unchanged. This is a read-only review,
not an equivalence proof, merge policy, new generation or accepted artifact.

## Current estimate

Scout terminal log measured 8,225 seconds for its minimum pass and projected
FAST at approximately 45.7 hours before adaptive trimming (rough guide).
Canonical generation started 19:06:59 UTC. At about 23:02, its first adaptive
bottoming wave had completed 297,909 of 398,465 eight-rollout batches (74.8%),
with latest measured throughput 826 rollouts/second. Approximately 15–30 minutes
for that wave was reported, assuming comparable throughput. Further bottoming
waves and seven-card refinement remain; no seven-card sides are frozen yet.
The rough total-generation projection corresponds to about 40 hours remaining,
not a firm deadline. Canonical A/B/regression and adoption checks follow it.

## Strongest candidate to review

Autochthon Wurm, Shadow of Mortality and Earthquake Dragon each have printed
mana value 15 and four deck copies. Their saved discovery signatures compare:

| Pair | Common probes | Different probes | Mean absolute turn difference |
|---|---:|---:|---:|
| Shadow / Earthquake | 400 | 19 | 0.0475 |
| Shadow / Wurm | 400 | 20 | 0.0500 |
| Earthquake / Wurm | 400 | 21 | 0.0525 |

All exceed the actual automatic threshold 0.01. Shadow/Wurm's signed mean is
zero; Shadow/Earthquake is +0.0175 turns, Earthquake/Wurm -0.0175. Cancellation
does not establish interchangeability. Counts were computed from the native
`CMC Burn.keepmodel.gencache.json` classes using production SigDistance's
skip-N/A rule; no discovery game was rerun.

Exact bounded-composition arithmetic, checked against the current scout:

| Hypothetical grouping | K | Seven-card compositions | Smaller-hand compositions (1–6) | Both play/draw sides | Relative sides |
|---|---:|---:|---:|---:|---:|
| Current, none merged | 24 | 1,227,388 | 422,433 | 3,299,642 | 100% |
| Wurm + Shadow | 23 | 899,633 | 328,338 | 2,455,942 | 74.43% |
| Wurm + Shadow + Earthquake | 22 | 647,931 | 251,969 | 1,799,800 | 54.55% |
| All five large creatures | 20 | 315,840 | 141,925 | 915,530 | 27.75% |

These are reductions in compositions, not measured reductions in runtime.
No old journal can simply be relabeled or pooled under a different bucket
fingerprint. Preserve all current work before any separate merged attempt.

## Material distinctions to retain in the review

- Wurm has convoke; Shadow discounts for life lost; Earthquake discounts for
  controlled Dragons and has a graveyard land-sacrifice return ability. Those
  actual native card parameters prevent a claim of exact equivalence.
- Draco is mana value 16 and has a domain cast discount/upkeep payment. Its
  damage differs from the 15-value group. Keep it separate in the first candidate.
- Emrakul is mana value 15 but has a graveyard shuffle trigger relevant to
  Blast of Genius and a cast extra-turn trigger. Keep it separate initially.
- Land colors/types remain relevant to Blast of Genius, Draco's domain discount,
  Krosan Verge and Scalding Tarn. No blanket land merge proposed.

Read-only inspection of all ten committed CMC Burn reference files found no
large creature in any recorded chosen main-phase cast plan or battlefield
snapshot. That small observed sample is not proof about all production games.
No replay, simulation, build, source/profile/card/bucket edit or new writer ran.

An optional question asks which merges the user had in mind (three-card group,
include Emrakul in review, or lands). The current generation continues while
that preference is pending. A merged attempt would need a separate frozen
identity, preserved original journals, measured scout and full quality/adoption
gates; neither current evidence nor a normal process exit substitutes for them.
