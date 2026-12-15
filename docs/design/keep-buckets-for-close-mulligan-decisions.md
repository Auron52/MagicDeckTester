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

## Caveat: the benefit depends on how good each deck's buckets are (USER, 2026-12-15)

USER: *"we may have decks where our discard heuristic is not good enough for our needs at the moment. A deck that
plays brainstorm and has a heuristic using the discard heuristic will likely experience a notable benefit, while
others with less well defined heuristics may get little to no benefit. (or even might end up slightly worse if it is
bad enough) Typically the heuristics I give you are good enough for the normal needs, but they might not be perfect
here. For example, within big buckets (like Slivers etc.) the calls on which creature to keep are somewhat trickier
and I'm not sure they have been defined to the ideal level. That said, it may still do better than no extra hint."*

What this means for the work:

* **Expect a per-deck result, not one verdict.** Decks whose buckets were written for a put-back/discard decision the
  deck makes all the time (Brainstorm decks: Donate, Buyback) are the likely winners. Decks with coarse buckets
  (one big creature bucket, e.g. Slivers) may gain nothing, or lose slightly. Adoption is per deck.
* **Use the deck's full ranking as it stands, including any preferences it defines inside a bucket.** What matters
  is how refined the deck's ranking is, not whether two cards sit in one bucket. USER (2026-12-15): *"It more depends
  on how much those buckets have been refined then whether it is within one bucket. For example if the slivers deck
  creature ranking prioritizes lords and keeping a 1-drop to fit in where we have odd mana I think it would do pretty
  well."* Where the ranking genuinely says nothing between two candidates (identical by every rule it has), keep the
  table's own argmin; never invent a preference the deck's rules do not state. Report how many near-ties the ranking
  separated.
* **Check the buckets' calls before the A/B (cheap, per deck).** On the near-tie cases the ranking does separate,
  relabel the candidates at a higher R and count how often the bucket pick agrees with the higher-R winner. Well
  above 50% means the buckets are a useful hint for that deck; near or below 50% means they are not good enough
  there yet. That is a finding to bring to the USER (which bucket calls disagree, with examples), who may refine the
  buckets — never something an agent edits on its own.
  USER: *"(and there is always the option to refine them if we choose to do so)"*. So a weak agreement rate is a
  prompt to offer a refinement (e.g. splitting a big bucket), not a reason to drop the idea for that deck.

## Test plan (when picked up)

* **Decks:** those with a bucket ranking AND a keep table (Donate first; Buyback once its table exists). List them by
  grepping the providers for a keep-bucket ranking. Include decks whose rankings differ in how refined they are (e.g. a
  Brainstorm deck with put-back buckets, and a creature deck like Slivers whose ranking orders lords and curve fillers),
  so the result shows how the benefit tracks refinement.
* **Arms:** the shipped table vs the same table with bucket tie-break among near-tie bottoms (one flag, DEFAULT OFF),
  bottoming first; keep-vs-mull second, as its own arm.
* **Measurement:** the mulligan skill's own validation shape (paired seeds, both arms in the shipping condition,
  `KM_MODE`-style isolation of the bottoming half; the confounded bottoming A/B, mode 3, for anything that compares against
  lookahead). Held-out seeds, >= 12 seeds x 500 games per the skill's minimum. Report avg win turn, games changed, and the
  size of the noise band used, all per deck, plus the bucket-agreement rate from the caveat section.
* **Adoption:** USER's call with the data in. Bar: "at all worse on average" fails it (USER 2026-08-28).
