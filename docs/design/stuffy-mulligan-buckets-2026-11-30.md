# Stuffy Doll mulligan buckets (2026-11-30)

The deck has 19 distinct cards. The current bucket policy groups Sacred Foundry,
Inspiring Vantage, and Arid Mesa for the **opening keep decision only**. Each
generated rollout draws actual members of the bucket, so play still observes
Vantage's entry condition and Mesa's search, life payment, and shuffle.

Vantage can normally be played among the first three lands, when it enters
untapped. Foundry offers the same red/white choice for up to two life. Mesa can
find Foundry or a basic red/white source, usually at a small life cost. A rare
hand holding all three Foundries can make Mesa a single-colour land; the keep
bucket deliberately accepts that approximation to reduce table size.

Corrected 100-probe equivalence discovery (Release, depth 5, budget 20 ms,
max turn 8, 2026-11-30) finished 1,900 candidate rollouts with no card-ID
failure. Foundry and Vantage differed by 0.02 mean absolute win turns; neither
land was automatically merged at the 0.01 threshold. Mesa was outside the 12
closest class pairs, whose last listed distance was 0.21. That paired distance
is contaminated by Mesa shuffling the otherwise fixed library: the clairvoyant
play search then sees different draws. It is not evidence that a nonclairvoyant
opening keep needs a separate Mesa bucket. The three-land merge is a judgment
based on the cards' mana access and the user's 2026-11-30 preference, not a claim
that the paired signatures match.

The same 100 probes automatically merged Boros Reckoner with Spiteful Sliver.
If that merge survives the generator's 400-probe discovery, the two merged
groups give K=16 and 140,531 size-seven bucket compositions, versus 410,429
unmerged card compositions. The official screen and discovery may change K;
do not pin it from this preliminary probe.
