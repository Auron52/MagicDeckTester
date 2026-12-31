# Bucket bottoming: a test-speed bottoming lever built from the deck's discard buckets

**Status: SHIPPING per deck (USER 2026-12-27, "we should slowly move to bucket bottoming, starting with Cantrips"). Cantrips opts in on `wip/bucket-bottom-20261227` (8f896f1b4, "Ship opt-in" below); every other deck is unchanged until it opts in.** Before that ruling: shipped bottoming did not change. Per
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

## Built (2026-12-27, branch `wip/bucket-bottom-20261227`)

Three heurarm slots (`src/ai/HeuristicArm.h`), so a pooled batch can carry each arm in a job's `flags`
block. Every default leaves shipped play byte-identical.

| Lever | Default | What it does (`AIEngine::BottomCards`) |
|---|---|---|
| `MTG_BOTTOM_VIA_DISCARD` | OFF | Arm C. No trial games. Each bottom is `DiscardPolicyBottomPick`: the provider's `CleanupDiscardCandidates` top shed on `BottomPreGameState` (the set-up state with the bottoming player's permanents removed, turn 1, cleanup step, no land played), re-asked after every bottom. Staged and required-piece protection comes with the provider call. A provider whose `HasCleanupDiscardPolicy(state)` is false gets `HeuristicBottomPick` (the stopgap). |
| `MTG_BOTTOM_BLIND_ROLLOUTS` | OFF | Arm B. The shipped trial games, each copied from ONE blinded state: the bottoming player's library re-shuffled (`ShuffleUnseen`) from `BlindBottomSeed` (splitmix64 of the game seed, a tag and the hand's card numbers), every other player's library re-shuffled from a derived seed, and the rollout shuffle salt re-keyed. Every legal subset, per-candidate step and refine trial of the decision reads that same library, so the candidates are compared fairly and the sound trial cuts (turn cut, preference order, name dedupe, shared TT) hold as on the real order. Chosen bottoms are mirrored into the blind copy. Deterministic and thread-invariant. The NC blind-K bottomer (`MTG_NC_BLIND_BOTTOM`) takes precedence when set. |
| `MTG_BOTTOM_ROLLOUTS` | ON | Moved from a process-wide `EnvOn` to a slot (same default) so the stopgap arm pools with the others. |

**Provider opt-in.** `DecisionProvider::HasCleanupDiscardPolicy(const GameState&)` defaults to false. A
deck opts in with a one-line override once its bucket code has been checked on an empty pre-game board;
returning the policy's own on/off flag means a policy switched off also falls back. Only Cantrips opts in
on this branch (`cantripsbuckets::On()`): its `Retain` nets every quota against the board (threat, mana,
colours, `drop_open`) and checks affordability with the payment backtracker, which on an empty board
measures the hand alone. Wild Pair has USER-approved buckets (USER 2026-12-27: *"If I approved them then yes. Cantrips I believe was one set up seriously so it should be a good place to start."*) but its provider is not in this tree (it lives on `wip/wildpair-20261225-claude`). When the two meet, it opts in with `bool HasCleanupDiscardPolicy(const GameState&) const override { return BucketDiscardOn(); }` in `WildPairProvider`; its quotas count hand + OUR battlefield, so on an empty pre-game board they measure the hand alone (checked 2026-12-27 against 2506636f8). The
other USER-settled bucket decks (Five Colour, Elves, Burn, Critter/Selesnya Lifegain, Zombies,
Fluctuator, ...) are not opted in yet: each needs its pre-game check first.

**1v1 portability (USER 2026-12-27: the lever is the 1v1 bottoming stopgap).** The pre-game state is a
copy of the state the normal game setup built, so a 1v1 opponent's hand and library, 2HG heads, and
anything a format puts in play before turn 1 are left untouched. Only the bottoming player's side and
the turn clock are normalised. The blind arm also blinds every other player's library. The change is
self-contained (`HeuristicArm.h`, `DecisionProvider.h`, the Cantrips override, `AIEngine.cpp/.h`, one
unit-test file and its CMake lines), so it cherry-picks onto `feature/control-mode`.

**Unit tests** (`test/unit/test_bottom_via_discard.cpp`, in `mtg-test` and `mtg-cantrips-test`):
- Cantrips, fixed hand {Guttersnipe, Island, Steam Vents, Sulfur Falls, Brainstorm, Ponder, Lightning
  Bolt}: N=1 and N=2 equal the provider's sequential cleanup picks, run no trial games, put the cards
  on the bottom in pick order, and N=1 sheds the Lightning Bolt. The same equality holds on 12 opening
  hands at N=1 and N=2.
- Fallback: Accomplished Alchemist (no policy) and Cantrips with `MTG_CANTRIPS_BUCKETS=0` both give
  `HeuristicBottomPick`'s sequential picks, identical to `MTG_BOTTOM_ROLLOUTS=0`.
- Blind: the seed moves with the game seed and the hand. Through `SetBottomTrialObserver`, shipped
  trials see the real library order (so the seam sees what the rollouts see). Blind trials, at N=1
  (per-candidate) and N=2 (legal-subset table), all see one shared blind library, never the real order.
  Two runs give identical picks and identical trial libraries.

## Smoke run: four arms on Cantrips (2026-12-27; the levers work, NOT a quality verdict)

One pooled `mtg --batch` (`build/scratch/bucket-bottom/ab/ab.json`, binary of a630f1f13's src). Cantrips,
40 games (seeds 27122700+0..39, game_index = offset), d5 (profile depth) b20, four arms on the same seeds,
`--threads 2` in the box lane beside a larger run. `ms` is the summed per-game wall on a contended box,
so read it as a ratio between arms. Unwon games count as max_turns+1 = 9.

| Arm | avg win turn | Δ vs shipped (paired) | slower / faster | play changed | ms/game | bottom ms/game | bottom share | units (M, 40 games) |
|---|---|---|---|---|---|---|---|---|
| A shipped (clairvoyant rollouts) | 5.100 | -- | -- | -- | 220,744 | 205,483 | 93.1% | 227.2 (208.9 bottoming) |
| B `MTG_BOTTOM_BLIND_ROLLOUTS=1` | 5.150 | +0.050 | 3 / 1 | 6 | 120,397 | 101,517 | 84.3% | 146.0 (124.2 bottoming) |
| C `MTG_BOTTOM_VIA_DISCARD=1` (Cantrips buckets) | 5.200 | +0.100 | 4 / 1 | 15 | 16,638 | 0 | 0% | 21.8 |
| D `MTG_BOTTOM_ROLLOUTS=0` (generic stopgap) | 5.225 | +0.125 | 4 / 0 | 4 | 43,718 * | 0 | 0% | 42.0 * |

\* Arm D includes one game (gi 2) that went UNWON after a 1,260 s, 23.3 M-unit playout with no bottoming
at all (shipped won it on T7). Without it, D is about 12.5 s/game and 18.8 M units, the same cost class as C.

Reading (effort, per the USER's 2026-12-27 question):
- **Effort.** The bottoming rollouts are 93% of shipped Cantrips wall. Bucket bottoming (C) removes all of
  it: about 13x less wall per game and 10x fewer units than shipped. Blind rollouts (B) still pay for the
  trial games (84% of its wall). It was cheaper than shipped here only because the clairvoyant trials
  happened to run long (one shipped mulligan game spent 5,403 s bottoming, against 0.11 h for the same game
  under B). B is a measurement arm, not a CPU lever.
- **Quality (directional only, 40 games).** All three moves are small and in the same direction:
  B +0.05, C +0.10, D +0.125 turns. C changes play in 15 of 40 games (each a mulligan game whose bottoms
  differ) and ends 4 slower / 1 faster. D changes play in only 4 because the generic pick often agrees with
  the rollouts' tie-break. The sample cannot separate B, C and D. That needs the sized A/B (Measurement 1
  above, plus the Wild Pair deck).
- **Byte identity.** With every lever at its default, a 6-game job (seed 27122704, gi 4-9, one mulligan
  game) gives the same digest (082e3888aa40659f), the same units (4,771,225), the same bottom_work
  (2,453,666) and identical per-game `.wins` under this branch's binary and the d23e6d021 binary.

## Confounded reading (2026-12-27)

USER 2026-12-27, verbatim: *"We should be checking whether the games that are worse in our bottoming are
because of clairvoyance by confounding them. If the bottoming still wins then we should analyze them using
inference to see if there is anything off."*

USER 2026-12-27, on the bar, verbatim: *"And, to be clear, it doesn't need to be 100% as good as the
lookahead even after confounding, but it would be preferable if it were at least close if this is to be the
default going forward."* So the verdict number is the gap between the confounded shipped and confounded bucket
arms (A_c vs C_c), reported with its standard error. Real bucket defects found by the per-game inference
are what would close it.

**Levers added (commit 80cc287a3 and the build/test commit after it).**
- `MTG_CONFOUND_BOTTOM3`, a heurarm slot. It is the per-job `MTG_CONFOUND_BOTTOM=3`: after the bottoming
  decision it reshuffles the remaining library from the game seed and re-salts the mid-game shuffles. A set
  slot pins the whole confound (true = mode 3, false = none). Unset falls back to the process env, so it is
  byte-identical when unset. The confound sits in `HandleMulligan` after `BottomCards` returns, so it
  follows every route: shipped rollouts, blind rollouts, bucket, the stopgap, and a table. The unit test
  checks all four non-table routes. The manifest refuses the slot beside an env `MTG_CONFOUND_BOTTOM`.
- Manifest `confound_salt` (int, > 0) re-keys the confound's reshuffle and re-salt; 0 or unset keeps the
  confound's own seeds. With `force_mulligan` pinning the hand and the bottom, a salt ensemble gives N fresh
  blind continuations of one (hand, bottom). That is the blind-EV probe. A salt on a job with no confound
  is refused.

**Verified (binary of 80cc287a3).** `mtg-cantrips-test --test-case='*BOTTOM*'`: 5 cases, 542 assertions pass.
Byte identity on the 6-game job (seed 27122704, gi 4-9): slot unset and slot false both give digest
082e3888aa40659f, units 4,771,225, bottom_work 2,453,666 and per-game `.wins` identical to the d23e6d021
baseline. Slot true diverges (digest 58707b7d2db786fe) with the same bottom_work, since the decision is unchanged. The manifest
refuses `confound_salt` without a confound, and the slot beside an env `MTG_CONFOUND_BOTTOM`.

**Pairing caveat.** The confound reshuffles the WHOLE remaining library, including the bottomed cards. So
under the confound a bottom decision acts only through the composition of the kept hand: the bottomed
cards are no longer guaranteed to be out of reach for the rest of the game. Paired arms reshuffle with the
same seed. Their libraries differ only in which cards were bottomed, so most positions still line up, but
a bottomed card can be redrawn in one arm where the other arm draws the card it kept.

**Only mulligan games are run.** On a kept 7 no arm bottoms and the confound never fires, so every arm
plays the identical game (paired difference exactly 0). A d0 pre-pass lists the mulligan seeds (the keep
decision does not read depth or the bottoming route). Checked on the smoke: d0's mulligan games are exactly
the 15 games where any arm changed play. Population effect = mulligan-game effect x mulligan rate.

### Confounded re-read of the smoke's losing games (Task 2, 2026-12-27)

Cantrips, d5 b20, the smoke's seeds (27122700 + gi, game_index gi). Every game where bucket (C) or the stopgap
(D) was slower than shipped (gi 2, 15, 23, 28, 37), plus six mulligan games where they tied or C was faster, as
controls (3, 4, 7, 13, 14, 17). Every arm run under mode 3 (process-wide `MTG_CONFOUND_BOTTOM=3` on the
a630f1f13 binary: identical to the new slot, which did not exist yet). One confounded draw per game, so each
cell is a single sample. Win turn, 9 = unwon. Bottoms are the same with and without the confound (it runs after
the decision).

| gi | unconf A / B / C / D | conf A / B / C / D | bottoms A / B / C / D |
|---|---|---|---|
| 2 | 7 / 8 / 8 / 9 | 7 / 7 / 8 / 9 | Ponder+Preordain / FI+Ponder / FI+Bolt / FI+FI |
| 15 | 5 / 6 / 6 / 6 | 6 / 6 / 6 / 6 | Brainstorm / Island / Bolt / Island |
| 23 | 5 / 5 / 7 / 5 | 7 / 7 / 6 / 7 | Island / Island / Bolt / Island |
| 28 | 5 / 5 / 5 / 6 | 6 / 6 / 5 / 6 | MM+Opt / MM+Opt / Bolt+MM / MM+MM |
| 37 | 5 / 6 / 6 / 6 | 5 / 5 / 5 / 5 | Bluffs+Bolt / Bluffs+MM / Bolt+MM / Bluffs+MM |
| 3 (ctl) | 6 / 5 / 5 / 6 | 9 / 8 / 8 / 9 | Gutter+Brainstorm / Portent+Bolt / Bolt+Portent / Gutter+Brainstorm |
| 4 (ctl) | 5 / 5 / 5 / 5 | 5 / 5 / 5 / 5 | Island / Island / Bolt / Island |
| 7 (ctl) | 5 / 5 / 5 / 5 | 5 / 5 / 5 / 5 | Gutter (all four) |
| 13 (ctl) | 5 / 5 / 5 / 5 | 5 / 5 / 5 / 5 | Island / Island / Sleight / Island |
| 14 (ctl) | 5 / 5 / 5 / 5 | 5 / 5 / 6 / 5 | MM / MM / Bolt / MM |
| 17 (ctl) | 5 / 5 / 5 / 5 | 5 / 5 / 6 / 5 | Island+Vents / Island+Vents / Vents+Opt / Island+Vents |

(FI = Fiery Inscription, MM = Manamorphose, Bluffs = Cascade Bluffs, Gutter = Guttersnipe.)

- **Losers: the shipped advantage disappears under the confound.** Turn totals over the five games: unconfounded
  A 27, B 30, C 32, D 32; confounded A 31, B 31, C 30, D 33. Shipped's 5-turn lead over bucket becomes a 1-turn
  deficit. Only gi 2 keeps shipped ahead of bucket (7 vs 8), and blind rollouts tie shipped there.
- **Controls:** confounded A 34, B 33, C 35, D 34. Bucket loses gi 14 and 17 by one turn each, and wins gi 3.
- Each confounded cell is one random library, so a single game cannot separate a bucket error from variance.
  The games where shipped still beats bucket under the confound (gi 2, 14, 17), plus gi 15 and 23, go to the
  blind-EV probe below.
- The recurring difference is mana: in gi 17 and 23 (and the shape of 14 and 15) the rollouts keep two lands
  and shed a land, while the bucket rule's mana quota of 3 keeps three lands and sheds a spell (often Bolt).
- Byte identity of the re-read setup: the unconfounded bucket and stopgap re-runs of these 11 games give the
  smoke's per-game win turns and digests exactly.

### Blind-EV probe of the losing games (Task 4, 2026-12-27)

For gi 2, 14, 17 (shipped still beat bucket under the confound) and gi 15, 23: every distinct candidate bottom
(the four arms' choices) replayed with `force_mulligan` (same hand, that bottom) under `MTG_CONFOUND_BOTTOM3` with
`confound_salt` 1..30, i.e. 30 fresh blind continuations each, d5 b20. Same salt = same confound permutation, so
the differences are paired. Mean win turn (9 = unwon); d = candidate minus bucket (negative = better than bucket).
Data: `build/scratch/bucket-bottom/confound/probe/` (copied to `logs/bucket-bottom/confound/`).

| gi | kept hand (size) | bucket bottom (mean) | best other bottom (mean) | paired d (se) | verdict |
|---|---|---|---|---|---|
| 2 | FI, FI, Ponder, Probe, Preordain, Bolt, Izzet Boilerworks (5) | FI + Bolt (6.667) | Ponder + Preordain, shipped (6.367); FI + Ponder, blind (6.433) | -0.300 (0.160); -0.233 (0.133) | probable bucket defect (about 1.9 se) |
| 14 | Falls, Bolt, Brainstorm, Island, MM, Opt, Sleight (6) | Bolt (5.167) | MM, shipped/blind/stopgap (5.300) | +0.133 (0.093) | bucket right; the confounded loss was variance |
| 17 | Island, Island, FI, Brainstorm, Opt, Vents, Vents (5) | Vents + Opt, keeps 3 lands (5.367) | Island + Vents, keeps 2 lands (5.200) | -0.167 (0.084) | probable bucket defect (2.0 se) |
| 15 | Bolt, Sleight, Brainstorm, Falls, Island, Island, Preordain (6) | Bolt (5.367) | Brainstorm, shipped (5.000); Island, blind/stopgap (5.067) | -0.367 (0.131); -0.300 (0.119) | bucket defect (2.5-2.8 se) |
| 23 | FI, Brainstorm, Falls, Island, Island, Bolt, Opt (6) | Bolt (5.100) | Island, shipped/blind/stopgap (5.267) | +0.167 (0.136) | bucket right; the unconfounded loss was clairvoyance |

Reading, per mechanism (the buckets are USER-owned; these are proposals for the USER, not changes):
- **Bolt shed from a hand with no other damage (gi 15; gi 2 in part).** In `Retain`, Bolt scores 45 as chain fuel,
  below every cantrip (Brainstorm 90, Ponder 85, Preordain 80, Sleight/Opt 60), so with three lands kept it is
  always the shed. In gi 15 the hand holds no threat, and Bolt is its only damage; shedding it costs about 0.3
  turns. *Proposed amendment A:* while the threat quota is unmet (no Guttersnipe / Fiery Inscription / Talrand
  kept or on board), Bolt is kept ahead of the lowest-ranked cantrip. gi 14 is the counter-case (no threat, and
  shedding Bolt was right, +0.13 +- 0.09). There the alternative was Manamorphose with only two lands, so the
  amendment should be checked across many hands, not adopted on these two.
- **Pre-game affordability artifact (all Bolt / Manamorphose sheds).** On the empty pre-game board,
  `LineBillPayableFor` finds nothing castable, so Bolt takes its -25 "not affordable now" penalty (45 -> 20) and
  Manamorphose falls from 105 to 30. That explains why bucket's bottoms lean so heavily on Bolt and Manamorphose
  (gi 2, 14, 15, 23, 28, 37). The doc flagged this risk at the start ("a rule that assumes a land is already in
  play would need a pre-game guard"). *Proposed amendment B (pre-game only):* measure affordability against the
  lands being kept, as if they were the board. This is a pre-game guard on the bottoming use, and leaves the
  cleanup use unchanged.
- **Three-land quota in a five-card keep (gi 17).** The mana quota is 3 regardless of hand size, so a five-card
  keep holds three lands and two spells. Keeping two lands and three spells was about 0.17 turns better.
  *Proposed amendment C:* scale the pre-game mana quota with the kept hand size (2 for a five-card keep).
  This is one hand; it needs the pattern count from the sized A/B before it is worth more than a note.
- gi 2 also mixes these: only a Karoo for mana, two Fiery Inscriptions; bucket kept the cantrips and shed a payoff
  plus Bolt, while the rollouts kept both payoffs and Bolt.

### Sized A/B: Cantrips, Standard and 2HG (Task 3, 2026-12-27, FINAL)

One pooled `mtg --batch` (224 jobs, arms innermost), binary of 80cc287a3, d5 b20, `MTG_PGO=0`, 32 threads, held-out
seeds 271228000 + 0..319. Only the 97 mulligan seeds per format were run (30.3%; same set in both formats):
every arm plays the same game on a kept 7. Arm B on the first 160 seeds only (48 mulligan games; its pairs with A are
those 48). 9 = unwon. "d" is per MULLIGAN game vs arm A in the same confound state; population d = d x 0.303.
ms/g and bottom ms/g are per mulligan game (whole-box run, so read as ratios). Data: `logs/bucket-bottom/confound/`.

| fmt | arm | avg (mull games) | d vs A (se) | population d (se) | slower / faster | ms/g | bottom ms/g |
|---|---|---|---|---|---|---|---|
| std | A_u shipped | 5.227 | -- | -- | -- | 446,063 | 426,938 |
| std | B_u blind | 5.604 | +0.333 (0.134) | +0.101 (0.041) | 13 / 2 | 678,238 | 649,972 |
| std | C_u bucket | 5.464 | +0.237 (0.060) | +0.072 (0.018) | 21 / 1 | 32,656 | 0 |
| std | D_u stopgap | 5.474 | +0.247 (0.055) | +0.075 (0.017) | 21 / 1 | 27,858 | 0 |
| std | A_c shipped | 5.485 | -- | -- | -- | 452,905 | 423,818 |
| std | B_c blind | 5.438 | -0.042 (0.084) | -0.013 (0.026) | 2 / 3 | 670,692 | 653,441 |
| std | C_c bucket | 5.433 | -0.052 (0.061) | -0.016 (0.019) | 10 / 11 | 23,426 | 0 |
| std | D_c stopgap | 5.433 | -0.052 (0.037) | -0.016 (0.011) | 3 / 7 | 30,146 | 0 |
| 2HG | A_u shipped | 4.979 | -- | -- | -- | 389,064 | 369,800 |
| 2HG | B_u blind | 5.313 | +0.375 (0.132) | +0.114 (0.040) | 12 / 2 | 667,190 | 638,919 |
| 2HG | C_u bucket | 5.196 | +0.217 (0.063) | +0.066 (0.019) | 20 / 4 | 26,163 | 0 |
| 2HG | D_u stopgap | 5.196 | +0.217 (0.061) | +0.066 (0.018) | 19 / 3 | 26,399 | 0 |
| 2HG | A_c shipped | 5.423 | -- | -- | -- | 389,147 | 367,471 |
| 2HG | B_c blind | 5.250 | -0.125 (0.118) | -0.038 (0.036) | 2 / 9 | 671,237 | 639,492 |
| 2HG | C_c bucket | 5.299 | -0.124 (0.075) | -0.038 (0.023) | 8 / 16 | 19,479 | 0 |
| 2HG | D_c stopgap | 5.340 | -0.083 (0.074) | -0.025 (0.023) | 6 / 13 | 29,479 | 0 |

Readings:
- **The USER's bar ("at least close" after confounding): bucket is not worse than confounded shipped.** A_c vs C_c:
  Standard -0.052 +- 0.061 per mulligan game (population -0.016 +- 0.019), 2HG -0.124 +- 0.075 (population
  -0.038 +- 0.023). Negative = bucket faster. Both are within about 1.7 se of zero and on bucket's side.
- **Clairvoyance flattery is the whole unconfounded gap.** The peek is worth +0.26 +- 0.11 (std) and +0.44 +- 0.10
  (2HG) per mulligan game to shipped (A_u vs A_c). Blind rollouts lose +0.33 / +0.38 to shipped unconfounded (A - B)
  and tie it confounded (-0.04 / -0.13).
- **Judgement without clairvoyance:** B vs C unconfounded -0.10 +- 0.11 (std), -0.04 +- 0.12 (2HG); confounded
  0.00 +- 0.03 and +0.08 +- 0.11. The bucket rule is as good as the blind rollouts. The generic stopgap (D) is level
  with bucket on this deck too (C_c vs D_c 0.00 / +0.04).
- **Effort:** bucket bottoming costs about 1/14 (std) to 1/15 (2HG) of shipped wall per mulligan game (bottoming ms is
  0 against about 95% of shipped's wall). Blind rollouts are a measurement arm only: they cost more than shipped here.
- Under the unconfounded (goldfish GT) metric, switching shipped pre-profile bottoming to bucket moves Cantrips by about
  +0.07 turns per game (std and 2HG). Per the confounded reading that move is lost clairvoyance, not lost quality.
- The per-game probe defects above (gi 15, 2, 17) are real but rare: the C_c slower/faster counts are 10/11 and 8/16.
  The amendments would be measured on top of this, not needed to reach "close".
- **Owed:** inference on the games where A_c beats C_c (std 10, 2HG 8; traces in
  `build/scratch/bucket-bottom/confound/abig/trace/`) to count the A/B/C mechanisms; Wild Pair (batch started
  16:50Z, `build/scratch/bucket-bottom/wildpair/abig/`).

### Sized A/B, Cantrips, Standard and 2HG (FINAL, 2026-12-27)

One pooled batch (`build/scratch/bucket-bottom/confound/abig/`, 224 jobs, 1,356 games, binary of 80cc287a3's src,
13:57-16:50 UTC, 32 threads, `MTG_PGO=0`). Seeds 271228000 + 0..319, game_index = offset, d5 b20, Standard and 2HG
(starting life 30, two opponent heads). Only the 97 mulligan seeds of 320 were played (rate 0.303, the same seeds in
both formats; on a kept 7 every arm plays the identical game). Arms A shipped rollouts, B blind rollouts (seeds < 160
only, 48 mulligan games), C bucket, D rollouts off (generic stopgap); each unconfounded (u) and under
`MTG_CONFOUND_BOTTOM3` (c). Win turn; unwon = 9. d is paired against A of the same confound (positive = slower than
shipped). "pop" = the mulligan-game figure x 0.303, i.e. the change in the all-games average (non-mulligan games add 0).
The absolute all-games average was not measured, because the non-mulligan games were not played.

**Standard**

| Arm | n | avg (mull games) | d vs A (se) | pop d (se) | slower / faster | play changed | wall s/game | bottoming share | Munits/game |
|---|---|---|---|---|---|---|---|---|---|
| A_u shipped | 97 | 5.227 | -- | -- | -- | -- | 446.1 | 95.7% | 9.57 |
| B_u blind | 48 | 5.604 | +0.333 (0.134) | +0.101 (0.041) | 13 / 2 | 25 | 678.2 | 95.8% | 15.54 |
| C_u bucket | 97 | 5.464 | +0.237 (0.060) | +0.072 (0.018) | 21 / 1 | 89 | 32.7 | 0 | 0.71 |
| D_u stopgap | 97 | 5.474 | +0.247 (0.055) | +0.075 (0.017) | 21 / 1 | 31 | 27.9 | 0 | 0.59 |
| A_c shipped | 97 | 5.485 | -- | -- | -- | -- | 452.9 | 93.6% | 9.79 |
| B_c blind | 48 | 5.438 | -0.042 (0.084) | -0.013 (0.026) | 2 / 3 | 25 | 670.7 | 97.4% | 15.28 |
| C_c bucket | 97 | 5.433 | **-0.052 (0.061)** | -0.016 (0.019) | 10 / 11 | 89 | 23.4 | 0 | 0.51 |
| D_c stopgap | 97 | 5.433 | -0.052 (0.037) | -0.016 (0.011) | 3 / 7 | 31 | 30.1 | 0 | 0.66 |

**2HG**

| Arm | n | avg (mull games) | d vs A (se) | pop d (se) | slower / faster | play changed | wall s/game | bottoming share | Munits/game |
|---|---|---|---|---|---|---|---|---|---|
| A_u shipped | 97 | 4.979 | -- | -- | -- | -- | 389.1 | 95.0% | 7.85 |
| B_u blind | 48 | 5.313 | +0.375 (0.132) | +0.114 (0.040) | 12 / 2 | 25 | 667.2 | 95.8% | 14.04 |
| C_u bucket | 97 | 5.196 | +0.217 (0.063) | +0.066 (0.019) | 20 / 4 | 89 | 26.2 | 0 | 0.51 |
| D_u stopgap | 97 | 5.196 | +0.217 (0.061) | +0.066 (0.018) | 19 / 3 | 35 | 26.4 | 0 | 0.51 |
| A_c shipped | 97 | 5.423 | -- | -- | -- | -- | 389.1 | 94.4% | 7.88 |
| B_c blind | 48 | 5.250 | -0.125 (0.118) | -0.038 (0.036) | 2 / 9 | 25 | 671.2 | 95.3% | 14.12 |
| C_c bucket | 97 | 5.299 | **-0.124 (0.075)** | -0.038 (0.023) | 8 / 16 | 89 | 19.5 | 0 | 0.38 |
| D_c stopgap | 97 | 5.340 | -0.082 (0.074) | -0.025 (0.023) | 6 / 13 | 35 | 29.5 | 0 | 0.58 |

Paired contrasts (mulligan games; second minus first):

| Contrast | Standard d (se) | 2HG d (se) |
|---|---|---|
| A_c - A_u: the peek's value to the shipped rollouts | +0.258 (0.113), 37 slower / 18 faster | +0.443 (0.104), 45 / 14 |
| B_u - A_u: clairvoyance flattery of the rollouts | +0.333 (0.134) | +0.375 (0.132) |
| C_u - B_u: judgement, both blind | -0.104 (0.112) | -0.042 (0.115) |
| C_c - B_c | +0.000 (0.030) | +0.083 (0.111) |
| **C_c - A_c: the USER's "close" number** | **-0.052 (0.061)**, 10 slower / 11 faster | **-0.124 (0.075)**, 8 / 16 |
| D_c - A_c | -0.052 (0.037) | -0.082 (0.074) |
| D_c - C_c | +0.000 (0.062) | +0.041 (0.070) |

Reading:
- **Quality: bucket bottoming is level with the shipped rollouts once the clairvoyance is confounded, and if anything
  slightly better** (-0.05 +- 0.06 Standard, -0.12 +- 0.08 2HG per mulligan game; -0.016 and -0.038 per game overall).
  The USER's bar ("at least close") is met in both formats. The whole unconfounded shipped lead (+0.24 / +0.22 per
  mulligan game) is the peek: the shipped arm itself loses 0.26 / 0.44 turns when its peek is confounded.
- Blind rollouts (B) are worse than shipped unconfounded and level with bucket blind. So the rollouts' advantage is
  their clairvoyance, not their judgement.
- The stopgap (D) is level with bucket here too. Cantrips' generic `HeuristicBottomPick` agrees with the shipped pick
  in 66 of 97 mulligan games, where bucket changes play in 89. Bucket is still the deck's own rule (USER: the generic
  default only as a stopgap), and it is not worse.
- **Effort:** a mulligan game costs 446 s (Standard) / 389 s (2HG) of wall under shipped bottoming, 94-96% of it
  bottoming, against 33 s / 26 s under bucket (13.6x / 14.9x less wall; 13.5x / 15.4x fewer units). Over all games,
  if a kept-7 game costs about what a bucket mulligan game does (about 0.6 Munits), shipped bottoming is about 84% of
  Cantrips' total cost and bucket bottoming makes Cantrips about 5x cheaper to play.
- Blind rollouts cost MORE than shipped (about 670 s per mulligan game; the cause was not investigated). B is a
  measurement arm only.

## Ship opt-in (2026-12-27, commit 8f896f1b4)

USER 2026-12-27, verbatim: *"I think we might be getting to the point where we should slowly move to bucket
bottoming, starting with Cantrips."* / *"I would rather not hold up other agents too much, so we should quickly move
to switch it as long as the results are not bad."* / *"The main reason to prioritize this work is that we can
potentially save costs for any agents working either on the decks themselves or just running regression tests. (and
this is important as CPU is the bottleneck right now)"*.

- `DecisionProvider::ShipsBucketBottoming(const GameState&)`, default false. When true and the profile has NO keep
  table, `AIEngine::BottomCards` bottoms through `DiscardPolicyBottomPick` (the deck's buckets, no trial games). A deck
  with a keep table is never affected: the table decides, and a hand the table misses keeps the rollouts.
- `MTG_BOTTOM_VIA_DISCARD` (env or heurarm slot) is now a 3-state override, the `MTG_EXHAUSTIVE_BOTTOM` pattern:
  unset = the deck's ship default; `0` = the rollouts (for an opted-in deck too); anything else = buckets for any deck
  with a policy (and the stopgap for a deck without one, as before).
- Cantrips opts in through `MTG_CANTRIPS_BUCKET_BOTTOM` (heurarm slot, DEFAULT ON; `=0` restores the rollouts).
  `MTG_CANTRIPS_BUCKETS=0` also restores the rollouts, never the stopgap. Another deck opts in with one override:
  `bool ShipsBucketBottoming(const GameState& s) const override { return <its ship lever> && HasCleanupDiscardPolicy(s); }`.
- Verified: full `mtg-test` 5555/5555 cases (4,071,257 assertions); `mtg-cantrips-test` 107/107 cases (175,071 assertions); the BOTTOM + Ship opt-in filter 6 cases / 635 assertions. The new case covers the new "Ship opt-in" case (default
  bottoms are the provider's sequential cleanup picks with no trials; `MTG_BOTTOM_VIA_DISCARD=0`,
  `MTG_CANTRIPS_BUCKET_BOTTOM=0` and `MTG_CANTRIPS_BUCKETS=0` all give the same rollout picks; with a keep table
  attached the rollouts decide unless overridden; Accomplished Alchemist is unchanged by either lever).
- Byte identity (6-game Cantrips job, seed 27122704, gi 4-9): `MTG_CANTRIPS_BUCKET_BOTTOM=false` and
  `MTG_BOTTOM_VIA_DISCARD=false` both give digest 082e3888aa40659f, the old rollout baseline, with identical `.wins`. The
  new default gives 7b5d39884962e385, the old binary with `MTG_BOTTOM_VIA_DISCARD=1` (`.wins` identical). Extra Turns
  (8 games, keep table) and Accomplished Alchemist (4 games, no policy) give identical digests and `.wins` old vs new.
- **This moves Cantrips' smoke/regression GT** (every Cantrips mulligan game) when it lands; accept it as a play change.

### Sized A/B: Wild Pair, Standard and 2HG (Task 3, 2026-12-27, FINAL)

Same design, one pooled batch (464 jobs), binary of the LOCAL branch `wip/bucket-bottom-wildpair-20261227` (the four
lever commits cherry-picked onto `wip/wildpair-20261225-claude` 374b6af0c, plus f6823d63e: `WildPairProvider` opts in
with `HasCleanupDiscardPolicy = BucketDiscardOn()`). Seeds 271229000 + 0..599; 98 mulligan seeds per format (16.3%),
all four arms on all of them. Population d = d x 0.163. This binary's output has no bottom_msec field; wall and
units per mulligan game are given instead. Data: `logs/bucket-bottom/wildpair/`.

| fmt | arm | avg (mull) | d vs A (se) | population d (se) | slower / faster | ms/g | units/g |
|---|---|---|---|---|---|---|---|
| std | A_u | 5.663 | -- | -- | -- | 19,351 | 280,591 |
| std | B_u | 5.949 | +0.286 (0.058) | +0.047 (0.010) | 22 / 0 | 15,883 | 237,002 |
| std | C_u | 6.010 | +0.347 (0.058) | +0.057 (0.010) | 30 / 0 | 2,195 | 33,735 |
| std | D_u | 5.969 | +0.306 (0.053) | +0.050 (0.009) | 27 / 0 | 1,320 | 21,889 |
| std | A_c | 5.776 | -- | -- | -- | 19,746 | 285,497 |
| std | B_c | 5.745 | -0.031 (0.047) | -0.005 (0.008) | 4 / 9 | 16,349 | 242,699 |
| std | C_c | 5.765 | -0.010 (0.055) | -0.002 (0.009) | 10 / 13 | 1,915 | 28,573 |
| std | D_c | 5.867 | +0.092 (0.046) | +0.015 (0.008) | 8 / 2 | 1,852 | 27,228 |
| 2HG | A_u | 6.296 | -- | -- | -- | 40,870 | 550,980 |
| 2HG | B_u | 6.602 | +0.306 (0.057) | +0.050 (0.009) | 26 / 0 | 43,651 | 573,746 |
| 2HG | C_u | 6.704 | +0.408 (0.065) | +0.067 (0.011) | 33 / 0 | 5,933 | 73,268 |
| 2HG | D_u | 6.643 | +0.347 (0.056) | +0.057 (0.009) | 30 / 0 | 3,494 | 44,724 |
| 2HG | A_c | 6.551 | -- | -- | -- | 42,384 | 564,319 |
| 2HG | B_c | 6.459 | -0.092 (0.046) | -0.015 (0.008) | 2 / 8 | 43,660 | 574,592 |
| 2HG | C_c | 6.500 | -0.051 (0.053) | -0.008 (0.009) | 9 / 15 | 5,588 | 69,993 |
| 2HG | D_c | 6.592 | +0.041 (0.035) | +0.007 (0.006) | 6 / 3 | 3,765 | 53,010 |

Readings:
- **USER bar: bucket is level with confounded shipped.** A_c vs C_c: std -0.010 +- 0.055 per mulligan game (population
  -0.002 +- 0.009), 2HG -0.051 +- 0.053 (population -0.008 +- 0.009).
- **Clairvoyance flattery:** blind rollouts trail shipped by 0.29 / 0.31 unconfounded, with no game faster (22/0, 26/0),
  and match or beat it confounded (-0.03 / -0.09).
- **Here the generic stopgap is worse than bucket under the confound** (C_c vs D_c +0.10 +- 0.06 std, +0.09 +- 0.05 2HG;
  D_c vs A_c +0.09 +- 0.05 std): the deck's buckets add judgement the generic pick lacks, unlike Cantrips.
- **Effort:** bucket is about 1/9 (std) to 1/7 (2HG) of shipped wall per mulligan game; Wild Pair's bottoming is cheap
  in absolute terms (shipped about 19-42 s per mulligan game), so the CPU prize is small on this deck.
- Unconfounded (GT) move from switching: about +0.06 turns per game in both formats, which is the lost clairvoyance.

## Amendments B and C, the 3-card keep, and the Karoo-only mulligan (USER rulings 2026-12-27; BUILT 9d9051a14, rebased onto the ship opt-in)

Branch `wip/cantrips-bucket-bc-20261227` (from `wip/bucket-bottom-20261227` 0d835f5e5). The Cantrips buckets are
USER-owned; these are the USER's rulings on the proposals above, implemented as rulings (default ON).

### USER rulings, verbatim

On the proposals A-C: *"A. realistically I would probably lean toward pitching bolt for a cantrip more than keeping it
because we have no way to lethal the opponent without a card in the threat bucket. This means we need to use cantrips
to find them, which usually isn't too hand. B. Yes, it should be against board + hand. Honestly, though, if our lands
are lacking that means we should have cantrips to find them. C. This is a good point. We should not keep 3 land in a 5
card hand. The best way to do this is to prioritize the first, second or third land differently. In this case
prioritizing the third land after a threat and two cantrips which seems very reasonable, since those cantrips are
likely to draw more land at some point. Though, to be fair, we do need to distinguish taking the land when it would
take us 3 turns to play them all vs taking the third land when we have none in hand and either need the drop or will
need it next turn. Those are substantially different cases."*

On a 3-card keep: *"We might even want a different rule for a 3 card hand. In that hand I would almost certainly want a
cantrip rather than 2 lands and a threat. So either 2 land and a cantrip or even 1 land a cantrip and a threat.
Honestly, I'm not sure what is better."* / *"Honestly we should probably also try 1 land (blue producing untapped) and 2
cantrips. This might be even better because we can cast them on turn 1 and 2 as needed."* / *"Either way a land should
fit the blue producing requirement as we want to be able to cast the cantrip to find what we are missing."* / *"Next we
would keep a land that produces blue, but is tapped. When that doesn't exist (say cascade bluffs + bounceland) we
probably have to keep 2 land and a cantrip. Naturally 2 bouncelands should be a mulligan."* / *"Bouncelands do not fit
2 because they require another land in hand."* / *"In this deck 2 is Sulfur Falls, whereas island and steam vents go
under 1. Only Cascade Bluffs and Boilerworks are in 3."*

So A is **rejected** (Bolt stays the shed; a unit case pins it), B and C are adopted, and the 3-card shape is the
USER's open question (three variants behind a selector, measured below).

### What was built

- **`MTG_CANTRIPS_BUCKET_BC`** (heurarm slot, DEFAULT ON; `=0` restores the flat quota byte-identically), in
  `cantripsbuckets::Retain` (src/ai/DecisionProviders.cpp). It applies to every consumer of the one allocator
  (cleanup discard, Brainstorm put-back, look/take, and bucket bottoming), since the USER stated B generally.
  - **B, affordability.** Bolt's -25 "unpayable" penalty and Probe's paid rank are judged against the board's lands
    untapped plus the lands this allocation keeps (held + retained so far); payable now still counts. The
    Manamorphose forecast (exhausted board only, with all its foreign-permanent refusals) also counts the kept lands.
    A Karoo with no partner land adds nothing. The lethal Bolt (200) and the Bolt-pair promotion stay on current-board
    payment: they are this turn's casts. Pre-game this removes the empty-board artifact (Bolt 45->20, MM 105->30).
  - **C, ordinal lands.** High rank: lands 1 and 2 overall (board + kept hand), and the needed next drop -- no usable
    land held while the board has fewer than three lands (the threats cost three; the flat quota's number), or while
    this turn's drop is still open (the flat quota's current-drop floor, kept). The **third** land otherwise ranks after
    the threat and two cantrips (inserted into the chain order after the second cantrip; Bolt is not a cantrip; the
    chain order itself is unchanged), and a 4th+ land that is not the open drop stays in the surplus pass after every
    chain card, exactly as before. Chosen detail: the coordinator's "k >= 3 lowest" reading would have put a pre-game
    third land (k = 3) after every chain card, contradicting the USER's own 5-card example, so "lowest" applies to the
    4th+ land. A lone Karoo never counts as a usable land.
  - **Land 1 by tier** (with no usable land yet): tier 1 Island / Steam Vents (untapped blue alone; Vents pays 2 life),
    tier 2 Sulfur Falls (blue alone, tapped as a first land), tier 3 Cascade Bluffs / Izzet Boilerworks (need a
    partner). The deck has no other land. Read from the card parameters and the shared enters-tapped predicate.
  - **The 3-card keep** (London bottom to three only; `ai/BottomKeepTarget.h` shows the policy the size it bottoms
    TO, set by `AIEngine::BottomCards` around the bucket pick). `MTG_CANTRIPS_BUCKET_3CARD=lands|threat|cantrips`:
    V1 lands = 2 lands + the best cantrip (DEFAULT), V2 threat = 1 land + cantrip + threat, V3 cantrips = 1 land + 2
    cantrips. A one-land shape needs a tier-1/2 land; a shape the hand cannot make falls back lands -> cantrips ->
    threat; a hand that makes none takes the general rule (which keeps a cantrip whenever it holds < 2 lands). Never
    2 lands + a threat while a cantrip is available.
  - **Bottoming ranks for the final keep.** With the keep target visible, each one-at-a-time bottom asks
    `Retain(capacity = target)`, so all sheds serve the final hand (the 3-card V3 cannot be reached through the C
    rule's 4-card keep of threat + 2 lands + cantrip).
- **`MTG_CANTRIPS_KAROO_MULL`** (heurarm slot, DEFAULT ON): `CantripsProvider::KeepFloor` mulligans a hand whose only
  lands are bouncelands at every kept size >= 3. Measured on 600 seeds x every depth (unit case
  `MTG_CANTRIPS_KAROO_MULL: Karoo-only ...`): the legacy static path kept 2/2 two-Karoo hands at 7, 3/3 at 6, every
  Karoo-only hand at 5 (18/18), 4 (16/16) and 3 (12/12); with the floor, none at sizes 3-7. Below three the static
  floor decides. Smallest fix: a provider keep floor, no keep table (none may be built while Cantrips is open).
- **4-card keeps** under C: threat + 2 lands + best cantrip (no-threat hands: 2 lands + 2 cantrips). The five 4-card
  keeps in the 1,000-seed pre-pass: Guttersnipe/Falls/Brainstorm/Sleight (one land in the seven), Island/Island/Probe/
  Guttersnipe, Island/Falls/Preordain/FI, Island/Island/FI/Ponder, Probe/Probe/Island/Falls.

### Results (2026-12-27; binary f0f81d703, identical play to the rebased 9d9051a14)

All runs: Cantrips, d5 b20, bucket bottoming forced ON in both arms (`MTG_BOTTOM_VIA_DISCARD=1`),
`MTG_CONFOUND_BOTTOM3` (the library is reshuffled after the bottom, so no arm can peek), mean win turn with unwon = 9.
Scratch: `build/scratch/cantrips-bucket-bc/` (`analyze2.py` prints every number below); summary copied to
`logs/cantrips-bucket-bc/`.

**Unit / identity.** Full `mtg-test` 5563/5563 cases (4,071,818 assertions) on f0f81d703; after the rebase onto the ship
opt-in, `mtg-cantrips-test` 116/116 (175,725 assertions). Levers `=0` are byte-identical to the branch baseline:
`MTG_BOTTOM_VIA_DISCARD=1` Std 30 games 1aac62748c6349b5 and 2HG 30 games ba56e50d6ad18804 (units and `.wins` equal);
the rollout job (seed 27122704, gi 4-9) 082e3888aa40659f before the ship opt-in, and after the rebase the ship default
7b5d39884962e385, the opt-in's own recorded digest. Levers on: 253fbadcefa4c747 before and after the rebase.

**BC on vs off (1,000 paired seeds 271240000+, Std and 2HG; mulligan games and non-mulligan games both, because
BC also changes every in-game cleanup discard, Brainstorm put-back and look/take):**

| format | games | BC on | BC off | paired d (on - off) | se | slower / faster | wins on / off | units per game on / off |
|---|---|---|---|---|---|---|---|---|
| Std, mulligan games | 302 | 5.2914 | 5.2980 | -0.0066 | 0.0230 | 15 / 19 | 301 / 301 | 0.42M / 0.44M |
| Std, non-mulligan | 698 | 5.2622 | 5.2722 | -0.0100 | 0.0080 | 8 / 11 | 696 / 696 | 0.97M / 1.02M |
| **Std, all** | 1000 | **5.2710** | **5.2800** | **-0.0090** | **0.0089** | 23 / 30 | 997 / 997 | 0.80M / 0.85M (-4.9%) |
| 2HG, mulligan games | 302 | 5.1921 | 5.1788 | +0.0132 | 0.0261 | 13 / 13 | 301 / 301 | 0.37M / 0.40M |
| 2HG, non-mulligan | 698 | 5.1734 | 5.1862 | -0.0129 | 0.0077 | 7 / 13 | 696 / 696 | 0.86M / 0.92M |
| **2HG, all** | 1000 | **5.1790** | **5.1840** | **-0.0050** | **0.0095** | 20 / 26 | 997 / 997 | 0.71M / 0.76M (-6.7%) |

Mulligan rate 30.2%. Bucket bottoming costs nothing measurable in either arm (`bottom_msec` 0 per mulligan game: no
trial games). Reading: BC is level-to-slightly-better (about 1 se faster on the population, 1.3-1.7 se faster on the
non-mulligan games, where only the in-game discard/put-back differs), and 5-7% cheaper in search units.

**The 3-card keep (50 held-out sevens forced to the 4th mulligan, base 271250000; 41 with an Island / Steam Vents, 9
with Sulfur Falls as the one land; 12 confound salts each, paired by salt):**

| shape | games | mean | win % |
|---|---|---|---|
| V1 lands (2 lands + cantrip, DEFAULT) | 600 | 6.313 | 94.8 |
| V2 threat (1 land + cantrip + threat) | 600 | 6.393 | 90.7 |
| V3 cantrips (1 land + 2 cantrips) | 600 | 6.578 | 91.0 |

Paired (hand-clustered se in brackets): V1-V2 -0.080 se 0.057 (0.060); V1-V3 -0.265 se 0.045 (0.050); V2-V3 -0.185 se
0.043 (0.050). Untapped first land (41 hands): V1-V2 -0.063 (0.067), V1-V3 -0.264 (0.057). Sulfur Falls first land (9
hands): V1-V2 -0.157 (0.145), V1-V3 -0.269 (0.107). **No variant beats V1; V1 stays the default.** V1 beats V3 by
5 se and V2 by 1.3 se. Both one-land shapes lose about 4 points of win rate (the one land is often all the game ever
gets at three cards).

**4-card keeps** under C: threat + 2 lands + best cantrip, or 2 lands + 2 cantrips without a threat (list above).

**gi 2 / 15 / 17 (30 confound salts each):**

| gi | hand | BC bottom (mean) | other bottoms (mean) | paired d vs BC (se) |
|---|---|---|---|---|
| 2 | FI, FI, Ponder, Probe, Preordain, Bolt, Izzet Boilerworks (keep 5) | FI + Bolt (6.533), as the old bucket | Ponder + Preordain, shipped rollouts (6.367); FI + Ponder, blind (6.500) | -0.167 (0.128); -0.033 (0.112) |
| 2, Karoo floor on | the same hand is now mulliganed (Boilerworks is its only land) down to 3: Island, Ponder, Opt | -- | 6.867 (unpaired with the rows above) | -- |
| 15 | Bolt, Sleight, Brainstorm, Falls, Island, Island, Preordain (keep 6) | Bolt (5.367), as the old bucket | Brainstorm, shipped (5.000); Island, blind (5.033) | -0.367 (0.131); -0.333 (0.121) |
| 17 | Island, Island, FI, Brainstorm, Opt, Vents, Vents (keep 5) | Island + Vents, 2 lands kept (5.200) | old bucket Vents + Opt, 3 lands kept (5.367) | +0.167 (0.097) |

gi 17 is fixed by C (it now makes the blind-best bottom). gi 2 is unchanged by B/C, and the old 1.9 se gap to shipped
shrinks to 1.3 se on fresh salts. The Karoo floor sends this hand to a mulligan. On this one hand that looks worse
(6.867, unpaired), but the population result below is the measure. gi 15 still sheds Bolt, and shedding the third land
or Brainstorm instead is 2.5-2.8 se better on this hand. The population checks below do not reproduce it.

**A check (information only; the USER rejected A).** 30 held-out no-threat kept hands where the bucket sheds Bolt, 12
salts: keeping Bolt and shedding the lowest cantrip instead is +0.014 se 0.034 (worse; 2-land keeps -0.024 se 0.050,
3-land keeps +0.047 se 0.047). In the 16 three-land hands, keeping Bolt and shedding the third land instead (the gi 15
fix) is +0.010 se 0.055. **Shedding Bolt is right on the population**, so the USER's ruling A stands and no amended rule
is proposed. gi 15 is a single-hand outlier, or a pattern too narrow for 30 hands to show.

**`MTG_CANTRIPS_KAROO_MULL` (174 seeds out of 32,000 where the static path keeps a Karoo-only hand at size >= 3;
paired floor on vs off, BC on, confounded):**

| format | Karoos | n | floor on (mulligan) | off (keep) | d (se) | wins on / off |
|---|---|---|---|---|---|---|
| Std | all | 174 | 5.621 | 7.109 | -1.489 (0.144) | 170 / 118 |
| Std | 1 | 67 | 5.836 | 7.045 | -1.209 (0.233) | 65 / 44 |
| Std | 2 | 107 | 5.486 | 7.150 | -1.664 (0.183) | 105 / 74 |
| 2HG | all | 174 | 5.483 | 6.994 | -1.511 (0.147) | 170 / 123 |
| 2HG | 1 | 67 | 5.716 | 6.896 | -1.179 (0.251) | 66 / 47 |
| 2HG | 2 | 107 | 5.336 | 7.056 | -1.720 (0.179) | 104 / 76 |

The floor is worth about 1.5 turns on the 0.54% of games it touches (about -0.008 turns per game overall). It wins
about 50 more games per 174, and the lone-Karoo extension (the USER said "2 bouncelands") is just as clear (-1.2,
5 se). gi 2's single hand is the exception, not the rule.

**Defaults chosen by the agent (for the USER to confirm):** (1) the needed-drop test for the third land is "no usable
land held and the board has fewer than three lands, or this turn's drop is open"; (2) "lowest" applies to the 4th+
land, so a pre-game third land sits after the threat and two cantrips (the USER's 5-card example); (3) the land-1 tier
order applies to land 1 in the general C rule as well, not only to the 3-card shapes; (4) BC applies to every
consumer of `Retain` (in-game cleanup, Brainstorm put-back, look/take) as well as bottoming; (5) the Karoo floor
covers a lone Karoo as well as two, at every kept size >= 3.

### Sized A/B: Panglacial Ramp, Standard and 2HG (2026-12-28, FINAL; ADOPTED)

160 paired mulligan games per arm and format, d5 b20, `MTG_CONFOUND_BOTTOM=3` for the confounded rows.

| Format | Reading | Look-ahead | Buckets | Per mulligan game (se) | Per game | Slower / faster |
|---|---|---|---|---|---|---|
| Standard | confounded (the bar) | 6.306 | 6.094 | -0.212 (0.054) | -0.098 | 11 / 35 |
| 2HG | confounded (the bar) | 6.081 | 5.931 | -0.150 (0.057) | -0.069 | 16 / 33 |
| Standard | as dealt | 5.850 | 6.081 | +0.231 (0.039) | +0.106 | 32 / 0 |
| 2HG | as dealt | 5.688 | 5.944 | +0.256 (0.038) | +0.118 | 38 / 0 |

CPU per mulligan game: 138-149 s with look-ahead, 11-12 s with the buckets.

## Shrines (USER 2026-12-28; ADOPTED)

USER: *"We should try doing what the other agent has done for Cantrips and enabling the discard heuristic for mulligan bottoming."* The
ladder is `docs/design/shrines/discard-buckets.md`. Test: up to 100 paired mulligan games each in Standard and 2HG, d5 b20, seeds from
271430000, library reshuffled after the bottom in both arms. Bar: the USER's Panglacial ruling (no significant loss once the look-ahead is
confounded).

| Format | Paired mulligan games | Look-ahead | Buckets | Buckets - look-ahead (se) | Slower / faster |
|---|---|---|---|---|---|
| Standard, confounded | 49 | 6.878 | 6.679 (56 games) | -0.224 (0.098) | 6 / 16 |
| 2HG, confounded | 53 | 6.811 | 6.709 (55 games) | -0.151 (0.091) | 7 / 14 |

**No loss in either format, so the buckets are adopted.** Work per mulligan game: 621,000 against 32,000 units in Standard, 479,000 against
30,000 in 2HG. CPU 1,296 s against 53 s, and 690 s against 30 s.

Limits: the agent stopped the run after 3 h 53 min, at 322 of 600 jobs, because the look-ahead games would have needed about six more hours.
Up to 12 long games were in flight and are missing, so the sample leans slightly towards quicker games. The look-ahead as dealt was not
measured: expect ground truth to read slower from the lost peek, as for Panglacial Ramp (about +0.11 turns per game). The buckets as dealt
play level with the confounded buckets (-0.056 (0.143) and -0.036 (0.147), confounded minus as dealt), as a policy without look-ahead should.
