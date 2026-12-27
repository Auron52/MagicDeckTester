# Bucket bottoming: a test-speed bottoming lever built from the deck's discard buckets

**Status: PLAN (USER 2026-12-27). Switching gets tested per deck once that deck's policy is USER-approved.** Nothing is built. Shipped bottoming does not change. Per
the standing rule, bottoming changes before a deck's mulligan profile only as a lever for measurement
runs, applied to both arms.

## Why

USER 2026-12-27, explaining what the old "don't change bottoming before the profile" rule was for: *"the main
reason I had \"don't change bottoming before the profile\" was because agents were trying to cheat the bar I
set. Now that the bar is changed this is much less significant and might actually speed up our development
process because we require less CPU. Development and initial testing requiring a crazy amount of CPU is
something I am quite concerned about for 1v1 development."*

USER, same day: *"But I don't really want us to be really stupid in bottoming either. I'm not really sold on
using the default except maybe as a stopgap until we have the discard heuristic."* So the generic
`HeuristicBottomPick` (rollouts-off) is only a STOPGAP for a deck that has no discard policy yet. The
target is the deck's own bucket rule.

The cost bar now excludes bottoming, so cheaper bottoming is wanted as a CPU lever. Build the lever so it
works the same for any deck, through a provider hook, so that feature/control-mode (1v1) can cherry-pick it.

Before a deck has a keep table, each mulligan bottom is chosen by playing every candidate out as a full
game at play settings. On Cantrips that is about 90% of wall time. A/B runs therefore spend most of
their CPU on bottoming that both arms share. Today's cheap stand-in is `MTG_BOTTOM_ROLLOUTS=0`, which
lets `AIEngine::HeuristicBottomPick` decide alone. That pick is a generic hand-only heuristic
(castability deficit plus card scores) and knows nothing about the deck.

## The USER's idea (2026-12-27, verbatim)

> "I don't really like changing the bottoming, but you might be right that cheating on it a bit to speed
> up our testing is not the worst thing in the world. In the control branch I have been discussing a
> "discard heuristic" mulligan strategy that might be preferable to adapt for this purpose."

> "The idea of the strategy would be to take our discard heuristic rules and buckets and make judgement
> calls based on what it says to keep and throw away. This would be particularly helpful for bottoming
> decisions, since they map almost 1-1. For keeps it is a bit trickier to adapt, but probably can be more
> accurate than the default."

> "(since the discard heuristic still was a rule we worked on that was designed for the deck)"

## Bottoming (maps almost 1-1)

Bottoming N cards from a 7-card hand is the same question as discarding down to 7-N with an empty
board. The bucket doctrine (analyze-deck section 5i) builds the keep set quota-first: mana quota netted
against the board, threats as the catch-all, enablers behind a threat floor, and per-piece buckets for
combo decks. It then sheds the overflow in order of distance-to-playable. With no board, each quota is
measured against the hand alone. That is exactly the judgement a bottom pick needs.

Sketch:
- Add a lever `MTG_BOTTOM_VIA_DISCARD` (heurarm slot, default OFF, testing only).
- When it is on and the deck provider overrides `CleanupDiscardCandidates`, `BottomCards` builds a
  pre-game state: the hand, an empty battlefield, the rest of the library, and turn 1 with no land
  played.
- It then takes the provider's top shed N times, removing each pick before asking again. The call
  goes through `CleanupDiscardRankingWithOrder`, so the engine still protects staged and required
  pieces.
- A deck without bucket rules falls back to `HeuristicBottomPick`, i.e. today's `MTG_BOTTOM_ROLLOUTS=0`.
  The generic max-MV cleanup fallback is not a sensible bottom rule.
- Cost: one provider call per bottomed card. That is negligible, the same as rollouts-off.
- Clairvoyance: the buckets read only the hand, which the player can see. The shipped rollouts play
  the real library order, so they are clairvoyant. This lever is therefore less clairvoyant than what
  ships.
- Caveats to check per deck: some bucket rules read board or turn state (for example "free-cast engine
  online" or "lethal-next finisher"). With an empty pre-game board those rules are inert, which is
  correct. A rule that assumes a land is already in play would need a pre-game guard.

## Keeps (trickier)

One possible shape, which is the USER's call: keep when the quota-first keep set of the hand is
"satisfied". That means the mana quota is met within the deck's tolerance and the threat floor (or, for
a combo deck, its piece buckets) is reachable. Compare it with the default keep rule on paired seeds.
A keep rule changes which hands get played, which a bottom pick does not, so it shifts the test
distribution more. It also overlaps with the mulligan-profile stage, which stays blocked until all
outstanding decks have landed (USER 12-27).

## Coverage today (2026-12-27)

| Deck | Provider discard buckets |
|---|---|
| Cantrips | yes (`cantripsbuckets`) |
| Wild Pair | yes |
| Curses | none (generic fallback) |
| Planeswalkers | none |
| Triple Triad | none |

USER 2026-12-27: *"It is true that we would need to design a discard heuristic for each deck, but we
should be doing that anyway."* So every deck gets buckets as part of its analysis. Drafts for Curses,
Planeswalkers and Triple Triad are owed and go to the USER for review.

Many suite decks already have USER-settled buckets, including Five Colour, Elves, Burn, Critter
Lifegain, Selesnya Lifegain, Zombies and Fluctuator.

## Validation before use as the A/B bottoming

1. Unit test: on a fixed hand, the N-step bucket bottom equals N calls of the provider's cleanup pick.
2. Paired comparison on the deck, with the bucket lever against rollouts-off (both non-clairvoyant):
   compare average win turn, and also against shipped bottoming on a smaller sample. The lever only
   needs to be no worse than rollouts-off to be a better stand-in. Shipped-vs-lever says how far the
   test distribution moves.
3. Record in the deck ledger which bottoming each A/B used.

## USER plan for the switch (2026-12-27, verbatim)

> "I think it's okay once we have an approved policy to test switching it over. I would honestly be
> interested to see how that switch goes (how much are we hurt by clairvoyant bottoming and how does it look
> when we confound that clairvoyance) and how the mulligan profile does vs the handcrafted rules of the
> discard policy. The mulligan has a good shot of winning, but not entirely guaranteed given the variance in
> playouts. It is possible that the best final solution would actually mix the two, using the discard
> heuristic to break near ties."

Run these per deck, on paired seeds, in Standard and 2HG.

**Validation question (USER 2026-12-27):** *"How much effort are we saving by skipping lookahead
bottoming and how negative is that in terms of quality? We may be okay with some losses on bottoming
quality if it does indeed speed things up, but it is important to avoid heavy losses because they make the
play way too different from the eventual result with the mulligan profile. Hence, we want to move to the
discard heuristic as soon as we can manage it."*

Every report therefore gives two numbers side by side:
- The effort saved: wall ms/game and bottom_msec per arm.
- The quality cost: the paired change in average win turn, and the slower and faster game counts, against
  the clairvoyant shipped arm.

A large quality loss disqualifies a bottoming even if it is cheap, because it makes development-time play
too unlike the play the profile will eventually produce. The 40-game smoke only shows that the levers
work. The real reading needs a sample sized to resolve about 0.05 turns, in Standard and 2HG.

**Measurement 1: before the profile, once the policy is approved.** Three arms, which separate the
clairvoyance effect from the effect of the rollouts' judgement:

| Arm | Bottoming |
|---|---|
| A | Shipped clairvoyant rollouts. Each candidate bottom is played out against the real library order. |
| B | Blind rollouts. The same rollouts, but each candidate is played against a library re-shuffled from a seed that does not reveal the real order. This confounds the clairvoyance. |
| C | Bucket bottoming, from the approved discard policy. |

- A − B is how much clairvoyant bottoming flatters the results.
- B vs C compares rollout judgement with the handcrafted rules, with no clairvoyance on either side.
- Report average win turn, per-game slower and faster counts, and wall time for each arm.
- Switching the shipped pre-profile bottoming to C is the USER's call on these numbers.

**Measurement 2: after the mulligan profile.**
- The profile (its keep table and bottoming) against the bucket rules (bucket bottoming, plus the bucket
  keep rule if one is drafted).
- A hybrid: the profile decides, but when its candidates' estimates are within noise of each other, the
  discard policy breaks the tie. The near-tie margin is to be calibrated against the profile's playout
  variance.

## Priority and prior evidence (USER 2026-12-27)

USER: *"I'm starting to consider this approach more seriously because CPU is becoming a real bottleneck
despite the 4 computers (3 of them powerful) in the fleet. This would be an approach to mitigate that
bottleneck."*

What we already know about the generic stopgap (`MTG_BOTTOM_ROLLOUTS=0`) against the clairvoyant rollouts:

| Source | Speedup | Cost in average turns |
|---|---|---|
| `fivecolour-search-cost.md`: 11 decks x 3 seeds x 200 games | FiveColour 4.84x, Creature Giving 3.07x | +0.135 and +0.073 |
| The same run: decks whose bottoming was cheap or table-driven | 0.9-1.2x | +0.000 |
| `analysis-Keep Mana.md` probe (small samples, se about 0.1) | about 8-10x | about +0.2 to +0.4 |
| Cantrips (this session) | bottoming is about 90% of wall | not measured |

These costs MIX two things: the clairvoyance that is lost, which is not a real quality loss, and the
worse judgement of the generic heuristic. The blind-rollout arm separates the two, and the bucket arm is
the candidate that replaces the generic judgement.

**Fastest route to a fleet-wide answer:** run the four-arm A/B first on decks that already have a
USER-approved bucket policy and no keep table. Where every candidate deck has a keep table, run with the
table bypassed, because bottoming before a table is the case being priced. Those decks need no new policy
approval. Candidates include FiveColour (the reference bucket policy, and the deck with the largest
measured prize) and Creature Giving, if it has buckets. Add the five outstanding decks as their policies
are approved.

## 1v1 / control (USER 2026-12-27)

USER: *"And in 1v1 it is an even bigger problem because generating the mulligan profile is very difficult and
we haven't figured out how best to do it in a cost efficient way yet. I would rather have this stopgap and
then do some type of generation when I'm more confident in what we have for 1v1 or control cards."*

So for 1v1 the deck's discard policy is the intended bottoming stopgap, and probably the keep stopgap too,
until there is a cost-efficient 1v1 mulligan generation. That generation is deferred until the USER is
confident in the 1v1 and control-card state.
- Keep the lever free of goldfish assumptions, so that feature/control-mode can cherry-pick it.
- Bring the keep-rule draft (the "Keeps" section above) forward for 1v1, since 1v1 has no keep table to
  fall back on.

## USER directive 2026-12-27: confound the losing games, then infer

> "We should be checking whether the games that are worse in our bottoming are because of clairvoyance by confounding
> them. If the bottoming still wins then we should analyze them using inference to see if there is anything off."

Plan: a per-job `MTG_CONFOUND_BOTTOM` mode 3 slot (reshuffle after the decision + re-salt mid-game shuffles; mode 1 is
not sufficient). Every bottoming arm runs unconfounded AND confounded in one pooled batch. Every game where shipped
bottoming still beats bucket under confound gets a per-game inference write-up (hand, each arm's bottoms, the game, a
blind-EV probe over fresh continuations), with a verdict of clairvoyance, variance or a real bucket defect, plus a
proposed amendment for the USER. Work: wip/bucket-bottom-20261227.

> "And, to be clear, it doesn't need to be 100% as good as the lookahead even after confounding, but it would be
> preferable if it were at least close if this is to be the default going forward." (USER 2026-12-27)

So the bar for a default switch is closeness: the confounded shipped-vs-bucket gap is reported with its standard error,
and the USER judges "close". Bucket does not have to match confounded lookahead.
