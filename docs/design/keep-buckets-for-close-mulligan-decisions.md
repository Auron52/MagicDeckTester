# Keep buckets as the tie-break in close mulligan and bottoming decisions (deferred, 2026-12-15)

**Status:** idea from the USER, not started. Adoption is a USER decision: mulligan and keep policy are USER-owned
(CLAUDE.md), and this must never be used to pass a cost gate.

## The idea

USER, 2026-12-15, after agreeing that Donate's viewer cantrip recommendations should fall back to the deck's keep
buckets: *"It might be worth using these rules elsewhere as well like in close mulligan decisions. (especially
bottoming) That is probably worth testing out."*

Several decks carry a USER-written **keep-bucket** ranking of cards in hand: the discard heuristic is "keep buckets,
never an order" (USER 2026-11-22), and Buyback and Donate rank hand cards by bucket (`buybackbuckets::KeepKeys` /
`ShedOrder` in `src/ai/DecisionProviders.cpp`; Donate's provider has its own). The proposal is to use that same ranking to
settle mulligan decisions whose measured values are too close to call:

1. **Bottoming (first target).** After a mulligan, the exhaustive keep table chooses which cards go to the bottom by the
   argmin over `(7-m)`-subcompositions of their rolled-out value. `.claude/skills/mulligan-profile.md` ("Bottoming: always
   ON") records that at low R this argmin mis-ranks near-tie subhands: on Slivers R=20, 28 of 50 lookahead-beats-exhaustive
   games were R=20 label noise. Among candidate bottoms whose values lie within the table's noise band (e.g. within
   `flip_eps`, or within k standard errors of the best), pick the one the keep buckets prefer (bottom the cards in the
   lowest buckets) instead of the raw argmin.
2. **Keep vs mulligan (second target).** Where the keep table's keep and mulligan values are within the same noise band,
   the buckets (does the hand hold the deck's must-have buckets?) could decide. This one moves keep policy, so it is the
   more sensitive of the two.
3. **Pre-table lookahead bottoming** (decks without a table yet) plays every candidate bottom as a full game; ties there
   are exact-turn ties at small sample, and buckets are a natural tie-break too.

## Why it might help

The table's value estimates are noisy exactly where the decision is close, and the buckets encode the USER's judgement of
which cards matter, which is noise-free. Breaking near-ties by a sensible prior should cost nothing in expectation and
remove some of the label-noise mis-ranks. It is a *tie-break inside the noise band*, never an override of a clear
measured preference.

## Test plan (when picked up)

* **Decks:** those with a bucket ranking AND a keep table (Donate first; Buyback once its table exists). List them by
  grepping the providers for a keep-bucket ranking.
* **Arms:** the shipped table vs the same table with bucket tie-break among near-tie bottoms (one flag, DEFAULT OFF),
  bottoming first; keep-vs-mull second, as its own arm.
* **Measurement:** the mulligan skill's own validation shape (paired seeds, both arms in the shipping condition,
  `KM_MODE`-style isolation of the bottoming half; the confounded bottoming A/B, mode 3, for anything that compares against
  lookahead). Held-out seeds, >= 12 seeds x 500 games per the skill's minimum. Report avg win turn, games changed, and the
  size of the noise band used.
* **Adoption:** USER's call with the data in. Bar: "at all worse on average" fails it (USER 2026-08-28).
