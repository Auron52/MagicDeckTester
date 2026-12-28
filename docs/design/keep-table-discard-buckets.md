# Keep decisions from the discard buckets (bucket keep), then the keep table

**Status (2026-12-28): Step 1 BUILT on `wip/keeptable-discard-20261228`, every deck DEFAULT OFF. The Cantrips and Wild
Pair keep rules are AGENT DRAFTS for USER review. Step 2 (keep-table tie-break and generation ideas) is PARKED and only
surveyed.**

## The request (USER, verbatim)

2026-12-28: *"Let's queue up some attempted work on improving the keep table using the discard heuristic as well."*
Then, re-ordering it: *"The first step before that is to have the heuristic cover keeps. Then we can move to the tiebreak
idea."*

Background (USER 2026-12-27, `bucket-bottoming-test-lever.md`): *"This would be particularly helpful for bottoming
decisions, since they map almost 1-1. For keeps it is a bit trickier to adapt, but probably can be more accurate than
the default."* For 1v1: the discard policy is the stopgap *"until there is a cost-efficient 1v1 mulligan generation"*.

## Step 1: the bucket keep hook (built)

**Shape.** It is the keep/mulligan twin of bucket bottoming. It is generic and lives behind a provider hook, so
feature/control-mode can cherry-pick it (the change touches `HeuristicArm.h`, `DecisionProvider.h`, `AIEngine.cpp/.h`,
the two deck providers, one unit-test file and CMake).

- `DecisionProvider::BucketKeep(kept, seven, mulligan_count, on_the_play) -> KeepGuard`. The default is Undecided (no
  rule).
- `DecisionProvider::ShipsBucketKeep(state)`. The default is false, and no deck ships the rule.
- `AIEngine::BucketKeepDecision(state, m)`:
  - It builds the London pre-game state (`BottomPreGameState`).
  - It sheds `m` cards through the deck's own `CleanupDiscardCandidates`, one at a time, with the keep target visible
    (`ai/BottomKeepTarget.h`). These are exactly the bucket-bottoming picks.
  - It then asks `BucketKeep` about the kept `7-m` hand, so the rule judges the hand the deck would actually play. For
    example, a 7 with five lands at m = 1 is judged on the four-land six the buckets keep.
- **Where it runs:** `HandleMulligan`, after the deck's `KeepFloor` (a USER floor such as the Cantrips Karoo mulligan stays
  first). It runs only when the profile has no keep table and no keep model.
- **What makes it inert:**
  - Undecided (the lever off, a table present, the deck's buckets off, or no rule) leaves the static profile path
    unchanged.
  - The off path copies no state.
- **The lever:** `MTG_KEEP_VIA_BUCKETS`, a heurarm slot with three states (the `MTG_BOTTOM_VIA_DISCARD` pattern). Unset
  gives the deck's ship default (false everywhere), `0` is off, and anything else is on for any deck whose provider has a
  rule.
- **Tests:** `test/unit/test_keep_via_buckets.cpp`, in `mtg-test` and `mtg-cantrips-test`. They cover:
  - default off for both decks;
  - `=0`, a keep table, and buckets switched off all stand the hook down;
  - Accomplished Alchemist (no policy) gives no rule;
  - unset and `=0` give an identical mulligan count and kept hand on 40 seeds;
  - the Cantrips rule on 13 fixed hands covering every kept size;
  - both rules are complete: every drawn hand at every depth (100 seeds x m 0..6) gets a decision.
- **Results:** `mtg-cantrips-test` passes 121 of 121 cases.

### Draft rule: Cantrips (USER-owned; for review)

The rule judges the kept hand after Cantrips bucket bottoming. The Karoo floor runs first.

Definitions:
- **L** = the kept lands that make mana. A bounceland counts only when a non-bounce land is also kept.
- **S** = the kept hand holds a land that makes blue by itself: tier 1 or 2 of the USER's land tiers (Island, Steam
  Vents, Sulfur Falls).
- **C** = cantrips (the chain bucket). Threats and Bolt are not cantrips.

| kept size | KEEP iff |
|---|---|
| 7 | 2 <= L <= 4, S, and C >= 1 |
| 6 | 2 <= L <= 4, S, and C >= 1 |
| 5 | 2 <= L <= 3, S, and C >= 1 |
| 4 | L >= 1 and (S or L >= 2) |
| 3 or fewer | always (a Karoo-only hand has already been sent to a mulligan by the Karoo floor) |

Every other hand is a mulligan.

Today's default (the static profile filter):
- `min_lands 1`, `max_lands 5`, `two_drop` curve check at m < 2, `stop_at 4`.
- Land counts are taken on the drawn 7, never on the hand that is kept.

### Draft rule: Wild Pair (USER-owned; for review)

The rule judges the kept hand after Wild Pair bucket bottoming, using the buckets' own role readers.

Definitions:
- **SOURCES** = mana sources kept (every land that makes mana, plus Lotus Bloom).
- **PLAN** = the kept hand holds Wild Pair, a tutor that finds it (Enlightened Tutor or Sterling Grove), or an entrant
  (Phyrexian Dreadnought, Hunted Horror or Rhonas).
- **GREEN** = a kept source makes green.

| kept size | KEEP iff |
|---|---|
| 7 | 2 <= SOURCES <= 5, PLAN, and GREEN |
| 6 | 2 <= SOURCES <= 5, PLAN, and GREEN |
| 5 | SOURCES >= 2 and PLAN |
| 4 or fewer | always |

Every other hand is a mulligan.

A first draft required the bucket horizon: 6 mana from the hand alone by turn next + 2. It kept 0 of 100 sevens (a
seven rarely holds six mana), so the horizon is a discard measure, not a keep measure. It was redrafted before any
measurement.

### Measurement design

- **Arms:** keep rule (lever on) against the default keep, both with the deck's SHIPPED bucket bottoming.
- **Settings:** d5 b20, `MTG_PGO=0`, Std and 2HG, paired seeds (seed = BASE + c, game_index = c).
- **Only differing seeds are played.** A d0 pre-pass gives each seed's mulligan sequence in both arms, and the keep
  decision does not read depth. A seed whose mulligan count is equal in both arms plays the identical game, so its
  paired difference is exactly 0.
- **Population effect** = (sum of paired d over the differing seeds) / (all seeds).
- **No confound is needed:** both arms bottom by the same non-clairvoyant buckets, and neither keep rule reads the
  library.
- **Runs:** one pooled batch for both decks, on the box lock. Scratch is in `build/scratch/keeptable-discard/`: `ab.json`,
  `ab_run.sh`, `analyze_ab.py`, and the pre-pass diffs `ct16_diff.json` and `wp_diff.json`.

### Pre-pass: how often the keep decision changes

**Cantrips** (16,000 seeds, base 281280000): the decision changes on **821 seeds (5.13%)**, and on every one of them the
rule is the stricter arm.

| first differing decision | count |
|---|---|
| m0, a seven with 5 lands | 282 |
| m0, 2 lands (no blue starter or no cantrip) | 68 |
| m0, 3 or 4 lands (no starter or no cantrip) | 54 |
| m1 (mostly 2 lands, no starter or cantrip) | 46 |
| m2, a seven with 1 land (the rule wants 2 lands in a five) | 333 |
| m2, other | 17 |
| m3, a 4-card keep with no land or no blue-capable land | 21 |

Mulligan counts per seed:

| arm | m0 | m1 | m2 | m3 | m4 | m5 |
|---|---|---|---|---|---|---|
| default | 10,880 | 3,674 | 1,305 | 137 | 4 | 0 |
| rule | 10,476 | 3,950 | 1,046 | 459 | 67 | 2 |

**Wild Pair** (8,000 seeds, base 281290000): the decision changes on **1,546 seeds (19.3%)**, in both directions.

| first differing decision | count | detail |
|---|---|---|
| rule keeps what the default mulligans, m0 | 817 | 354 of these are one-landers with Lotus Bloom; 18 have 0 lands and 2 or more Blooms |
| rule mulligans what the default keeps, m0 | 606 | no plan card, or no green source |
| m1, rule keeps | 85 | |
| m1, rule mulligans | 35 | |
| m2 | 3 | |

Mulligan counts per seed:

| arm | m0 | m1 | m2 | m3 |
|---|---|---|---|---|
| default | 6,562 | 1,149 | 278 | 11 |
| rule | 6,773 | 1,064 | 153 | 10 |

### A/B results

PENDING. Queued 2026-12-28 on the light-run side slot (`build/claude-side.lock`, cores 20-31, 12 threads, cap 4 GB) behind
the Coin Flip A/B. Markers: `build/scratch/keeptable-discard/ab.{QUEUED,STARTED,DONE}`. Handoff:
`logs/keeptable-discard/handoff.md` in the worktree.

## Step 2 (parked): the keep table and the buckets

These are the directions from the first brief:
- **A.** Within the noise band, break ties between table candidates (bottom first, then keep vs mull) with the bucket
  choice.
- **B.** During generation, roll only the bucket-chosen sub-composition.
- **C.** Use the buckets as a prior for sparse cells.

**Eligibility survey (2026-12-28).**
- About 75 decks ship a keep table with a raw sidecar (`*.keepmodel.exhaustive.raw.json.gz`).
- About 60 providers author cleanup-discard buckets.
- Only two providers opt in to the pre-game reading (`HasCleanupDiscardPolicy`): Cantrips and Wild Pair. **Neither has a
  keep table.**

So **no deck qualifies today.** A table deck first needs its buckets checked on the empty pre-game board and opted in.
That is the same per-deck check bucket bottoming needed (`bucket-bottoming-test-lever.md`, "Provider opt-in"). The
natural first candidates have USER-settled buckets and a table: Five Colour, Elves, Burn, Critter Lifegain, Selesnya
Lifegain, Zombies and Fluctuator.

The offline comparison also cannot be pure Python. The bucket pick is C++ provider code, so the survey needs a small
harness (a unit-test-style tool) that does the following:
1. Load the deck and its raw sidecar.
2. For each tabled (composition, m) cell, build a representative hand and ask `DiscardPolicyBottomPick`.
3. Compare that pick with the table's `best_sub` argmin, in se units.

`test/keepraw_*.py` then reads the gaps. The order of work: opt in one table deck, build the harness, then run the
survey (how often the pick differs, the gap in se units, the share inside the noise band, and for direction B the
rollouts skipped).

## Step 1 A/B result (2026-12-28, parent session)

One pooled batch, 9,468 games (`build/scratch/keeptable-discard/ab.out`, 384 jobs). Arms: rule (`MTG_KEEP_VIA_BUCKETS=1`) vs
default keep, both with shipped bucket bottoming, d5 b20, MTG_PGO=0. Only seeds whose mulligan count differs are played;
the population delta divides by all seeds (Cantrips 16,000; Wild Pair 8,000). d = rule - default, avg win turn.

| deck / format | differing | d on differing (se) | slower/faster | population d (se) | cost on differing, ms/game rule vs default |
|---|---|---|---|---|---|
| Cantrips std | 821 | +0.073 (0.046) | 257/192 | +0.0038 (0.0024) | 14,015 vs 26,095 |
| Cantrips 2HG | 821 | +0.095 (0.049) | 256/203 | +0.0049 (0.0025) | 14,008 vs 21,255 |
| Wild Pair std | 1,546 | +0.032 (0.036) | 572/527 | +0.0063 (0.0070) | 4,801 vs 4,210 |
| Wild Pair 2HG | 1,546 | -0.032 (0.035) | 544/559 | -0.0061 (0.0067) | n/a |

Cantrips by group (std / 2HG): 7-card five-landers the rule mulligans (n=282) +0.106/+0.106; 7-card four-landers (n=29)
+0.517 in 2HG; second-hand mulligans (m1, n=46) +0.33/+0.44; one-landers at a 5-card keep (n=333) +0.01/+0.01 (neutral).
Wild Pair: one-land + Bloom sevens the rule keeps (n=354) -0.107 std; sevens with 2 lands the rule mulligans (n=152) -0.414 std
(better); m0 keeps with 3 lands (n=94) +0.30 std. Verdict: Wild Pair rule = neutral; Cantrips rule = slightly worse
(~1.6-1.9 se), concentrated in mulliganing 7-card 5-landers and second-hand mulligans. Both stay OFF pending the USER.
