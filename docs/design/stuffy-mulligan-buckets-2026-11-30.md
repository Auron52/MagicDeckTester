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

The 100 probes also merged Boros Reckoner with Spiteful Sliver, but that did
not survive the official 400-probe discovery. Instead, the 400-probe run
automatically merged **Plains with Foundry**. The forced red/white-land merge
then pulled Plains into a 12-card bucket with Foundry, Vantage, and Mesa: K=16,
140,397 size-seven hands. This is unsound for keep decisions because Plains
cannot pay for Blasphemous Act or Chain Reaction. We stopped that generation
after roughly 5,500 floor cells and archived its journal at
`logs/Stuffy_Doll_mullgen/Stuffy_Doll.K16-Plains-merged.journal` (SHA-256
`21ebf2b6184be961ad397962424a4f818fb161793438ddce159e15ddc0fc0d65`).

The revised policy explicitly keeps Plains apart from Foundry, Vantage, and
Mesa while still merging the three red/white-capable lands. The repeat
400-probe discovery confirmed K=17. The old K=16 guard refused the intentional
change; a one-time `MTG_KEEP_ACCEPT_K=1` read of the cached discovery recorded
K=17 in the profile. The corrected table has 202,082 size-seven hands. Future
generation runs use the strict K guard again.
