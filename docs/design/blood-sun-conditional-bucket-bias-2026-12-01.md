# Blood Sun conditional bucket bias audit — 2026-12-01

## Decision status

The shipped bucket policy still has 19 buckets. It merges Blooming Marsh with Overgrown Tomb and keeps Lotus Vale/Field and Golgari Rot Farm/Rakdos Carnarium separate. No conditional merge or new keep table has been generated. The tests below support continued investigation; they do not establish a safe bottoming policy or justify pooling a new profile yet.

## What was compared

The candidate merges Vale/Field only when other lands supply the colors and mana to make their first entry comparable; it merges the bouncelands only when other lands supply red and green. The conservative Lotus rule also requires two ordinary lands and excludes held-Sun land-drop acceleration hands. Its structural count is 278,408 seven-card classes versus 377,056 today, and 402,870 classes across sizes one through seven versus 528,756 today (23.81% fewer cells). These are enumerated class counts, not measured generation speedups.

Thirty-two naturally drawn eligible seven-card contexts per pair were scored on play and draw with matched library continuations. At d5/b20 and 12 continuations per arm, Vale minus Field averaged -0.0026 turn (context SE 0.0120); Rot Farm minus Carnarium averaged +0.0156 (SE 0.0155). At the actual label setting d1/b1 and 24 continuations per arm, both pair differences averaged +0.0104 turn (SE 0.0111 Lotus, 0.0170 bounce). No consistent card-arm advantage was established in this sample.

## Search-setting bias

Discovery uses d5/b20, while mulligan labels use d1/b1. Both call `AIEngine::RolloutKeepWinTurn` under `turncensus::ProbeTag`; this suppresses the Blood Sun Revelation priority package throughout each trial game. Consequently d5/b20 discovery is a **play-depth/budget trial policy**, not identical to ordinary play. The two stages are consistent with one another on this probe guard, but a quality audit must distinguish their trial results from ordinary-play reference games.

At a fixed top-half selection rate across the 128 physical-hand/play-draw cases in each pair family, d1/b1 and d5/b20 selected different hands in 8 Lotus cases and 24 bounce cases. Two independent d1/b1 halves disagreed on 26 cases in each family; two d5/b20 halves disagreed on 26 Lotus and 38 bounce cases. With this rollout count, the cross-setting disagreement cannot be separated reliably from label noise. A threshold sweep with physical-copy weights found maximum *sampled first-keep* regret from sharing a pair value below 0.003/0.006 turn per eligible context at d5/b20 (Lotus/bounce), and below 0.004/0.005 at d1/b1. Those numbers are diagnostics on sampled hands, not full-profile bounds.

## Bottoming is the main implementation hazard

The merge predicate is invariant under substituting one member of its pair, so an eligible seven-card class does not mix conflicting eligibility flags. Bottoming can remove a support card and make a six-card hand ineligible. In a 32-context sample, this happened for 37 of 102 possible non-pair Lotus bottoms and 22 of 176 bounceland bottoms. An exact enumeration of all 490,196 seven-card name compositions, weighted by physical card-copy multiplicities, found that 74.93% of eligible Lotus hands and 64.91% of eligible bounceland hands have *some* non-pair bottom that breaks eligibility. Under a hypothetical uniform choice among non-pair cards, the corresponding flip rates are 35.28% and 12.38%. Actual optimal bottoms are not uniform; these are structural risks, not measured policy losses.

A correct conditional pool must preserve each physical member's hypergeometric weight when producing a shared label, retain exact card identity for runtime hands, and classify each retained hand again after bottoming. It must also fingerprint the conditional policy and any trial-only heuristic changes in the journal, raw sidecar, and discovery cache so incompatible results cannot resume or pool. A static bucket merge or a fixed representative would create avoidable bias.

The existing 16-context six-card paired screen did not establish a systematic arm difference after adding the two-ordinary-land guard. It did reveal selected large bounceland gaps; higher-R and exact traces traced several to bounded-search setup misses and Emrakul reshuffle effects. A narrow trial-game Revelation setup priority recovered a few such cases but saved less than 1% deterministic work on matched selected screens, so it is not a profile-generation speed solution by itself.

## Remaining validation before adoption

1. Implement conditional value sharing with exact retained-hand reclassification and physical-copy weights; test a small complete table against an unpooled table at the same seeds and settings.
2. Measure keep and bottom decisions at the generated table's actual thresholds, then A/B the two complete policies on the same game seeds. The current first-keep threshold proxy cannot substitute for this.
3. Recheck the candidate after any shipped play-logic change. The samples above predate the default-on Blood Sun cast-first ordering, and no final profile exists yet.

Raw measurements and replay pointers are in `logs/bloodsun_sunday/progress.md` in the Blood Sun ship worktree. That log is local and ignored by Git; this document records the durable decision evidence.
