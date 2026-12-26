# Duel keep / bottom / discard: one hand evaluator per deck (Enchanted Evening first)

Branch `wip/duel-keeppolicy` (off `origin/wip/ctl-int9` 5ee326efe). Status: EE implemented, unit-tested, build and
re-run pending (section 8). The ladder content and the keep policy are **USER-owned: PENDING USER REVIEW.**

## 0. The USER rulings this follows (verbatim, 2026-12-26)

- "what we are optimizing for here is not the same as goldfishing. We should be optimizing for win% not win turn."
- "I don't want to waste time on hand written rules unless they also help with something else like the discard
  heuristic."
- "No, what I mean is that we use the discard heuristic to help us decide on mulligans." / "Editing that heuristic is
  useful in general. Having rules just for mulligans is not."
- "To start I would fix the discard heuristic for EE and have it take over from the default keep and bottoming."
- "Note that having the discard heuristic be flexible based on your opponent is also helpful. So it should keep removal
  when removal is really good and toss it when it is bad."
- "I would like an eventual approach as well, which is tricky at the moment. That was one of the purposes of the
  original control-mode idea where we would value each set of control cards by the amount they slow down the opponent,
  but it has problems for sure."

## 1. What the duel does today (code read on 5ee326efe)

**The mulligan in a duel is the goldfish mulligan.** `DuelRunner` (`setup` / `ComputeMulligan`, DuelRunner.cpp ~5940 and
~3855) builds the goldfish setup, stamps the side's DUEL provider on the state, and calls `AIEngine::HandleMulligan`:

1. `DecisionProvider::KeepFloor(hand, m, on_play)` (ForceKeep / ForceMulligan / Undecided; no duel class overrides it);
2. else `KeepHand`: the exhaustive keep table when present (Stompy, Merfolk, Cyclone, Midrange Burn: fitted on goldfish
   WIN TURN, so interaction is a blank card), else the profile's static rule. All five profiles share `min_lands 1,
   max_lands 5, curve_check two_drop, bottom_order count_first, stop_at 4`; EE's `card_scores` threshold is -1e18
   (inert), so EE's keep was: 1-5 lands, a spell, and (at 7 and 6 cards) >= 2 lands plus a spell of mana value <= 2.
3. Bottoming (`AIEngine::BottomCards`): the exhaustive table's bottom where present; else CLAIRVOYANT bottoming: every
   candidate removal is played out as a full GOLDFISH game against the passive opponent at play settings, the fastest
   win turn kept, `HeuristicBottomPick` (count_first: excess lands by colour deficit, else the spell with the largest
   land deficit, then card_scores, then MV) as the tie-break. In a duel these rollouts are still goldfish games.

**Every discard / bottom ordering in the engine** (how duel reaches each):

| site | rule | provider hook | duel |
|---|---|---|---|
| London bottom | exhaustive table / clairvoyant rollouts / `HeuristicBottomPick` | none until now | goldfish path, duel provider on the state |
| cleanup discard (hand > 7) | `CleanupDiscardCandidates` / `CleanupDiscardShedOrder` (front = the shed, width 1) | yes | the side's duel provider |
| search rollout cleanup | the same provider ranking (`s.m_required_pieces`) | yes | same |
| Brainstorm-style put-back | `PutBackRanking`, default = the cleanup shed order | yes | same |
| activation discards (cycling costs etc.) | `ActivationDiscardCandidates` | yes | same |
| forced discard from an opponent's effect | `OrderHandDiscardPicks` (the caster orders our hand) | yes | the OPPONENT's provider picks |
| retrace / Land's Edge pitches | `RetraceDiscardCandidates`, provider-internal full rankings | yes | n/a for these decks |

**How the existing discard heuristics are represented.** All are ORDER-only (a ranking of hand indices). Four of the five
small-set decks have an authored one, each the same shape: fill role QUOTAS from the hand (Stompy: 4 mana / 2 threats /
1 enabler; Merfolk: one 1-drop, 3 lords, 3-4 sources; Midrange Burn: 2 lands then damage to put the opponent at <= 3
within two turns; Cyclone: tiered buckets with per-tier keep-need SCALARS, `CycloneBucketKeepNeed`), then reverse the
keep order into a shed order. Enchanted Evening had NONE: it fell to the generic rule, which sheds the HIGHEST mana value
first (Enchanted Evening, then the 4-drops Opalescence / Parallax Wave / Force of Vigor / Calming Verse) -- exactly
backwards for this deck. All four authored ones were written for the goldfish: Merfolk sheds Sink into Stupor and
Spreading Seas first, Cyclone ranks Toxic Deluge dead (a duel tier exists behind `MTG_DUEL_DELUGE_RANKS`), Burn calls
Searing Blaze / Price of Progress dead when the opposing board has no creature / nonbasic -- which at an opening hand
is always.

**What an order cannot do:** compare two hands of different composition (keep this 7 or take a 6?). That needs a
scalar. Of the existing heuristics only Cyclone's keep-need tiers carry one.

## 2. The design: one hand VALUE serves discard, bottom and keep

`src/ai/duel/EeHandEval.{h,cpp}`. Every hand card gets a UTILITY in "effective cards" (1 = doing its full job in this
hand, 0 = dead); the hand's value `v` is their sum plus the Opalescence + Parallax Wave pair bonus. Utilities are
context-aware: land and copy POSITION (the 4th land is worth less than the 3rd, a second Opalescence less than the first;
lands and copies already in play take the first positions), castability (land count, white sources), the lock pair,
and the opponent (section 3).

- **Cleanup discard:** repeatedly shed the card whose removal costs `v` the least (ties by the static ladder below). The
  order is recomputed per removal, so it covers the whole hand and is never "highest MV first".
- **London bottom:** keep the subset of the dealt 7 with the highest `v` (all C(7,k) subsets, at most 35).
- **Keep:** after `m` mulligans keep iff `v(best (7-m) of the 7) - c*m >= W[m+1]`, where `W[m]` is the expected value
  of mulliganing again: Monte Carlo over fresh 7s from the same 60 (4,000 samples, fixed seed, cached per deck
  composition x play/draw x opponent terms), the same evaluator choosing the bottom, recursively, forced keep at 4.
  No hand-written keep rule and no threshold: the comparison is "this hand vs what a mulligan would give".

**Why card units (shape (a)+(c) of the brief).** (b) "count the would-discard-first cards" needs a threshold per hand
size and cannot weigh a strong card against two mediocre ones. (c) needs `v` to be comparable across hand sizes, and a
card scale makes "a mulligan loses a card" exact.

**The one calibration constant `c = kMullCost = 0.6`.** Without it the comparison undervalues the 7th card: the mean
`v` of a random 7 is 4.86 and of the best 6 of a fresh 7 is 4.57, so a mulligan "costs" only 0.3 cards and the keep rate
of 7s falls to 59%. That gap is real (bottoming the worst of 7 is a real gain) but `v` does not see what a surplus
card is still worth later (a later land drop, a pitch for Force of Vigor, card parity in a long game). Sweep (EE vs
Stompy, on the play): c = 0 -> 59% of 7s kept; 0.4 -> 71%; **0.6 -> 74%**; 0.8 -> 75%; 1.0 -> 76% (it saturates: the
remaining quarter are 0-1 landers, 6-landers, no-white piles). USER question Q2.

**Failure modes (stated):** the utilities are authored numbers, not fitted (the learned model of section 9 replaces
them with data); no sequencing (a hand whose cards cannot be cast in a sensible order scores like one that can); the
opponent term is deck-level, not curve-aware (a fast deck's threats are not weighted by speed); the white-source count
treats a fetch as a white source whenever it can find one (Wooded Foothills only through Temple Garden).

## 3. The opponent term (general, reusable)

`AnswerHitsOf(params)` reads what an answer can legally hit from card data (`etb_exile_nonland_until_leaves` -> any
nonland permanent; `fade_exile_target_creature` -> creatures; `destroy_up_to_artifacts_enchantments` -> artifacts and
enchantments; `destroy_opp_enchantments_then_own_if_untapped_land` -> enchantments). `AnswerDensity(opp, hits)` counts the
opposing DECKLIST copies it can hit, threat-weighted (a lock / combo piece the opponent's duel class names 4, creature 1,
planeswalker 1.5, other artifact / enchantment 0.75; lands never), `T = min(1, D/20)`. In game (`TermsNow`) an opposing
permanent the answer can hit right now makes `T = 1`. Each answer's utility is `base + 0.6*T` (Oblivion Ring 0.3,
Force of Vigor 0.25, Calming Verse 0.15 base; Parallax Wave 0.85 + 0.25*T since it is also the lock half). The keep
uses the decklist only (allowed: duel ruling Q-B5-6); the opponent's revealed / known hand cards are NOT read yet
(OWED: the NC model's known-card set, duel-nc.md 7.5). Another deck reuses it by adding its answer params to
`AnswerHitsOf` (Bolt-class damage needs a toughness cap: an extension, not a rewrite).

| T | Oblivion Ring | Parallax Wave | Force of Vigor | Calming Verse |
|---|---|---|---|---|
| Stompy | 1.00 | 1.00 | 0.19 | 0.15 |
| Merfolk | 1.00 | 1.00 | 0.23 | 0.08 |
| Cyclone | 1.00 | 0.70 | 0.80 (4 Cyclones x 4) | 0.80 |
| Midrange Burn | 0.58 | 0.35 | 0.00 | 0.00 |

**Later calibration source:** the control-mode "how much does it slow the opponent" measure
(`docs/design/control-scoring-mode.md`) is the natural data for the weights and the 0.6 span: the turns of delay an answer
buys against each opponent's goldfish kill, per answer, replaces the hand-set weights (section 9).

## 4. The EE ladder (PENDING USER REVIEW)

Opening context (no board, 3+ lands, two white sources, no lock pair), shed FIRST -> LAST, utilities in brackets. Equal
utilities resolve by the static tie ladder (`TieLadder()`): Exploration, Calming Verse, Enchanted Evening, Force of
Vigor, Oblivion Ring, Idyllic Tutor, Wild Growth, Utopia Sprawl, Sterling Grove, Enchantress's Presence, Parallax Wave,
Opalescence, Sunpetal Grove, Plains, Forest, Wooded Foothills, Windswept Heath, Temple Garden.

**Against Stompy (base order; Merfolk is the same except Calming Verse #1 drops below accel #3):**

1. Calming Verse #2+ (0.07) -- a second sweeper of enchantments against a deck with 4 enchantments.
2. Exploration #2+ (0.10) -- one copy in the list; listed for completeness.
3. Enchanted Evening #2+ (0.10) -- one Evening is the whole effect.
4. land #6+ (0.10) -- flood.
5. Sterling Grove #3+ (0.15)
6. Parallax Wave #3+ (0.15)
7. Opalescence #3+ (0.15) -- the third copy of a 4-drop (the set6 bottom kept three).
8. Force of Vigor #2+ (0.18) -- half of a weak first copy.
9. accel #3+ (0.20)
10. Enchantress's Presence #3+ (0.20)
11. Calming Verse #1 (0.24) -- it hits only Call of the Wild / World War Hulk here, and our own enchantments if a land is
    untapped.
12. Exploration #1 (0.25) -- one extra land drop; small.
13. land #5 (0.35)
14. Sterling Grove #2 (0.35)
15. Force of Vigor #1 (0.36) -- few targets (Call, Hulk, Sol Ring), but free to cast and a green pitch.
16. Idyllic Tutor #2 (0.40)
17. Enchanted Evening #1 (0.45) -- 5 mana, a combo piece (with Calming Verse / Wave), slow.
18. Enchantress's Presence #2 (0.45)
19. Parallax Wave #2 (0.45)
20. Calming Verse #1 with Enchanted Evening held and a route to 5 mana (lands + accel >= 4) (0.49) -- the Evening +
    Verse one-sided wipe. Enchanted Evening #1 gets +0.2 under the same condition.
21. Opalescence #2 (0.50) -- two Opalescences make each other 4/4s.
22. Idyllic Tutor #1 with both lock halves held (0.50)
23. accel #2 (0.55)
24. Sterling Grove #1 (0.70) -- shroud for the lock, a tutor-to-top.
25. Idyllic Tutor #1 with no lock half (0.70)
26. land #4 (0.75) -- Evening costs 5; the fourth land still matters.
27. Enchantress's Presence #1 (0.85) -- the card engine.
28. Idyllic Tutor #1 with one lock half held (0.85) -- completes the pair.
29. accel #1 (0.90; Utopia Sprawl with a Forest host first, it can make W; Wild Growth otherwise).
30. Oblivion Ring #1 (0.90) -- against a 40-creature deck, any threat.
31. land #3 (1.00)
32. land #2 (1.00)
33. land #1 (1.00)
34. Opalescence #1 (1.00) -- the lock half.
35. Parallax Wave #1 (1.10) -- the lock half and the answer to creatures.

**Opponent adjustment, resolved:**
- **Cyclone:** Calming Verse #1 rises 11 -> after accel #2 (0.63; with Evening 0.88, after Presence #1); Force of
  Vigor #1 rises 15 -> after Sterling Grove #1 (0.73); FoV #2 0.36 (above Exploration); Wave #1 1.02 (still last).
- **Midrange Burn:** Oblivion Ring #1 FALLS 30 -> after accel #2 (0.65); Force of Vigor #1 (0.25) ties Exploration and
  sheds before it; Calming Verse #1 (0.15) sheds right after the third copies; Parallax Wave #1 0.94 (below the lands
  and Opalescence #1).
- **Merfolk:** Calming Verse #1 0.20 (below accel #3); Force of Vigor #1 0.39.

**Castability scaling** (applied to every spell, accel included): 0 lands x0.05; 1 land x0.35 (+0.15 with accel, +0.1
on the draw); 2 lands x0.85 (+0.15 with accel, +0.05 on the draw); a white card with no white source x0.5; a WW card
with one white source x0.85. Utopia Sprawl with a Forest host counts as a white source. Pair bonus +0.4 (+0.2 with < 2
lands). The Evening + Verse bonus needs lands + accel >= 4 (set6 EE-Stompy seq 3).

## 5. Engine change (duel-only, opt-in)

- `DecisionProvider::KeepFloorState(state, hand, m, on_play)` (default: forwards to `KeepFloor`) -- what
  `HandleMulligan` now asks, so a provider can see the whole deck (hand + library).
- `DecisionProvider::BottomByProvider(state, count, bottom)` (default false) -- consulted first in `BottomCards`, after a
  forced replay and an external chooser (which keep control).
- `EnchantedEveningDuel` overrides both plus `CleanupDiscardCandidates` / `CleanupDiscardShedOrder` (so the put-back
  default follows too) and `DuelMulliganKey` (adds the opponent terms: the keep now depends on the opponent).
- Lever `MTG_DUEL_EE_HANDEVAL` (heurarm `DUEL_EE_HANDEVAL`, per-job "flags" / "b_flags"), **DEFAULT ON** (the USER's
  decision); `=0` is the A/B control arm (goldfish discard, profile keep, clairvoyant bottom).
- **Scope.** Goldfish and control games keep the goldfish provider (DuelRunner stamps the duel class only on duel
  sides), so they do not move; EE is also goldfish-disabled (`Enchanted Evening.modes.json`: `"goldfish": false`). Every
  other provider inherits the byte-identical defaults. The regression suite therefore should not move (not run: a bigq
  smoke would confirm; FIX-COMMON).
- **No greedy in the search window:** the mulligan and bottom happen before turn 1, outside any search; the cleanup
  discard already took the provider's front (width 1) for every deck. The old clairvoyant bottom "searched" by goldfish
  rollouts, which in a duel measured the wrong objective (win turn against a passive opponent).
- **nckeep (duel-nc.md 7.9, `MTG_DUEL_NC_KEEPCOND`):** its interface is the static `AIEngine::KeepHandWith(profile,
  hand, m, on_play)`, which does not see a provider. For an EE opponent it should call `eehand::Decide(deck, dealt7, m,
  on_play, eehand::TermsFor(<EE's view of us>))` -- a free function, no engine, O(35 subsets) per hand once the table is
  cached (the table is ~0.3 s once per matchup). Followed by `BestKeep` for the bottom. Owed in that branch.

## 6. Offline numbers (20,000 random 7s; `scripts/duel_ee_handeval_offline.py`, output `logs/duel/ee-handeval-offline.txt`)

"Old" = EE's profile rule (the clairvoyant old bottom cannot be evaluated offline: it plays goldfish games; the 6-card
column compares the keep decision on a fresh 7 after the bottom).

| opponent | seat | keep 7 new | keep 7 old | disagree 7 | new keep / old mull | new mull / old keep | keep 6 new | keep 6 old | disagree 6 |
|---|---|---|---|---|---|---|---|---|---|
| Stompy | play | 74.7% | 63.6% | 16.3% | 13.7% | 2.6% | 77.3% | 63.3% | 15.0% |
| Stompy | draw | 75.3% | 63.6% | 16.2% | 13.9% | 2.3% | 78.3% | 63.3% | 15.9% |
| Merfolk | play | 74.6% | 63.6% | 16.4% | 13.7% | 2.7% | 77.3% | 63.3% | 15.0% |
| Merfolk | draw | 75.1% | 63.6% | 16.3% | 13.9% | 2.4% | 78.2% | 63.3% | 15.9% |
| Cyclone | play | 76.5% | 63.6% | 15.6% | 14.2% | 1.3% | 78.0% | 63.3% | 15.0% |
| Cyclone | draw | 77.0% | 63.6% | 15.4% | 14.4% | 1.0% | 79.0% | 63.3% | 15.9% |
| Midrange Burn | play | 74.0% | 63.6% | 16.4% | 13.4% | 3.0% | 77.1% | 63.3% | 15.0% |
| Midrange Burn | draw | 74.6% | 63.6% | 16.3% | 13.6% | 2.7% | 77.9% | 63.3% | 15.7% |

Mulligan values W[1] / W[2] / W[3] (play): Stompy 4.26 / 3.06 / 1.63; Cyclone 4.36 / 3.08 / 1.62; Burn 4.16 / 2.99 / 1.58.

Examples vs Stompy, on the play (value; W1 = 4.26; from the run before the 5-mana reachability amendment, which moved only Evening + Verse hands):
- **new keeps, old mulligans** (no spell of MV <= 2): Forest x2, Heath x2, Foothills, Idyllic Tutor, Opalescence (5.95);
  Presence, Force of Vigor, Forest x2, Temple Garden, Foothills, Parallax Wave (6.06); Calming Verse, O-Ring,
  Opalescence x2, Parallax Wave, Heath, Foothills (5.58); Calming Verse x2, Forest, Plains, Foothills x2, Parallax Wave
  (5.16); Calming Verse, Presence x2, O-Ring, Parallax Wave, Temple Garden x2 (5.01).
- **new mulligans, old keeps:** Force of Vigor x3, Forest, Plains, Sterling Grove x2 (3.51: two lands, no engine, no
  lock half); Calming Verse, Evening x2, FoV, Forest, Grove, Heath (3.86); Calming Verse, Presence, FoV, Forest x2,
  Opalescence, Grove (3.96: no white source but Grove's W); Calming Verse, FoV, Forest, Idyllic Tutor, Grove x2,
  Foothills (4.00).
- **opponent flip:** Calming Verse, Presence, FoV x2, Forest, O-Ring, Temple Garden keeps against Cyclone (4.95 vs 4.41)
  and mulligans against Burn (3.72 vs 4.22) -- the unit test pins it.

## 7. The set6 instances

| review | hand | old | new |
|---|---|---|---|
| EE-Merfolk g1/g3 seq 1 | Idyllic Tutor, Opalescence, Heath, Plains, Temple Garden, Plains, Parallax Wave | mulligan (two_drop) | KEEP (6.75 vs 4.27; every opponent, both seats) |
| EE-Merfolk g1/g3 seq 2 | Opalescence x3, Wild Growth, Temple Garden, Sunpetal Grove, Forest (bottom 1) | bottom Forest | bottom the 3rd Opalescence |
| EE-Stompy g2 seq 0 | Temple Garden, Heath x2, Plains, Foothills, Wild Growth, O-Ring | keep | keep (5.90; "arguable" per the review) |
| EE-Stompy g1 seq 3 (CEN__EE__Stompy__00, EE on the draw) | Heath, Calming Verse, Foothills, Sterling Grove, Enchanted Evening, Force of Vigor, Parallax Wave (bottom 1) | bottomed Enchanted Evening (the other seat: Calming Verse) | bottom Calming Verse (both seats): 2 lands, so the Evening + Verse wipe gets no bonus (5-mana reachability amendment) and Verse hits 4 Stompy cards |
| EE-Cyclone (both seats) | m0 / m1 / m2 | mull, mull, keep 5 (bottom FoV + Wild Growth) | the same decisions and the same bottom |
| the other 9 EE openings | | keep 7 | keep 7 (no change) |

## 8. Validation

- **Unit tests** `test/unit/test_duel_ee_handeval.cpp`: opponent terms per opponent, hand values vs the offline
  mirror, the mulligan tables (tolerance), the set6 keep and bottom, the shed ladder on a fixed hand, the
  opponent-dependent shed (Calming Verse kept vs Cyclone, shed first vs Burn) and keep, the forced keep at 4, the in-game
  board term, and the duel class hooks with the lever off (the control arm restores the old answers).
- **Build / re-run:** see the status at the end of this file.
- **Paired disagreement A/B** (`scripts/duel_ee_keep_ab.py`, job files `build/scratch/bigq/jobs/NN-ee_keep_*.job`):
  arms NEW / OLD differ only in `MTG_DUEL_EE_HANDEVAL` on EE's side; EE vs Stompy / Merfolk / Cyclone / Midrange Burn,
  both seats, probe settings (b20, turn budget 100 ms, NC K=8). Stage 1 **screen**: every seed in both arms at
  `max_turns 1` (the mulligan is all that matters; NEW's keep and bottom and OLD's keep do not depend on max_turns, OLD's
  clairvoyant bottom does, so any seed where OLD mulligans is selected). Stage 2 **select + play**: full games, both arms,
  only for seeds whose EE kept hand differs (or OLD mulliganed). Expected selection ~35-40% of seeds. Size: 60 seeds x 4
  opponents x 2 seats = 480 screen games per arm (cheap: one round each); ~180 selected pairs = ~360 full games at the
  probe's mean 0.36 core-h per EE game (Cyclone games ~0.9) = **~130 core-h (~5 h on the box)**. Paired SE ~5pp on the
  pooled win% (discordant fraction ~0.5); 200 seeds per cell (~430 core-h) brings it to ~2.7pp. Report: `report` prints
  per cell and pooled NEW-OLD win% with SE, and every pair's openings for reading the changed decisions (FIX-COMMON:
  judge each change, not only the win flag).

## 9. Eventual approach

**The control-mode delay measure as a keep foundation** (value interaction by how much it delays the opponent's goldfish
kill). Right: it prices an answer in the opponent's terms, per opponent, from data. Problems: (1) opponent-dependent
(fine now: the keep knows the opponent's deck); (2) timing / sequencing: a Wave on turn 3 vs turn 6 buys different
delays, and a hand's answers interact with its own mana; (3) non-additive across cards (two removal spells against a
deck with one key threat are not twice one); (4) it ignores the opponent's interaction against US and card advantage
(a goldfish opponent never answers our Opalescence); (5) it measures delay, not win%. Verdict: a PRIOR, not a
foundation -- it calibrates the opponent term's weights / span (section 3), inside (a) or (b) below.

**Candidate end states:**
- **(a) a duel keep TABLE** on win% against a weighted field. Exact for its buckets, but ~10^4 duel games per deck at
  play settings (0.36 core-h each = ~3,600 core-h per deck, months of box time for 5 decks). Made feasible only by
  cheap generation-grade duel settings, coarse buckets, generating only CONTESTED buckets (where this evaluator's
  `v - W` margin is small or it disagrees with the goldfish table), and paired keep-vs-mulligan seeds. Refresh: Rule 0
  (fitted to the play of one commit; regenerate when play improves) -- the most expensive to refresh.
- **(b) a learned opening-hand win% model** (the main mid-term candidate): win% ~ hand features (this evaluator's `v`
  and per-role utilities, lands, white sources, lock pair, answers x opponent terms, play/draw, mulligan count), per
  deck, trained on the duel games we play anyway (A/Bs, review sets, census). Keep iff predicted win%(hand) >= the
  predicted win% of a mulligan (the same `W` recursion with the model in place of `v`). Refreshes for free as play
  improves (retrain on recent games; old games down-weighted). **Selection bias:** mulliganed 7s are never played, so
  the model never sees the outcome of keeping a hand it would mulligan. Fix: an EXPLORATION rate in non-test runs (census,
  review sets, never in a measured A/B arm): with probability 10% flip the decision on hands within a margin of the
  boundary (|v - W| < 0.75). Data need: ~20 features, logistic, ~10-20 events per feature per deck -> ~400-800 games
  per deck for a usable fit, of which ~10% are exploration games (~60 per deck). The census already plays several
  hundred duel games per day across the small set.
- **(c) the control-mode delay as a prior** for the answer weights inside (a) or (b).

**Logging needed NOW (checked):** the game log already records every mulligan attempt (`LogMulliganAttempt`: the 7
card names, the keep flag) and every bottomed card (`LogBottomed`); `[duel-cost]` prints the kept hand (card numbers)
and `[duel]` the winner, seat, play/draw (`a_play`) and seeds. Missing for a harvest script: (1) a single machine-readable
line per side with the 7s seen (names), the bottom, play/draw, opponent deck and result (today: names only in the full
game log, which a batch often omits (`log: false`), numbers only in `[duel-cost]`); (2) the evaluator's `v` and `W` at
the decision (for the model's feature / the exploration margin). Smallest change: one `[duel-keep]` stderr line per
side at the end of `begin()` in DuelRunner (names of every 7 seen, the bottom, `v`, `W[m+1]`, on_play, opp deck name),
and the `[duel]` line already joins it by job + gi. Proposed, not implemented here.

**The field:** the small set now (Stompy, Merfolk, Cyclone, Midrange Burn); the 20 control decks + aggro later.
Weighting is a USER question (Q4). **Staged path:** near term = this evaluator per deck (EE now; triggers the next deck
when the A/B is read); mid term = the learned model (trigger: ~500 logged duel games per deck with the `[duel-keep]`
line and exploration on); end state = a contested-bucket duel table only for the decks where the model's margin is
thin (trigger: the model's calibration error on held-out games exceeds the A/B's detectable effect).

## 10. The other four decks (short)

- **Stompy:** the USER bucket policy (4 mana / 2 threats / 1 enabler) has an explicit keep set; its utility form is the
  quota position (in-quota 1, surplus small). The goldfish keep table mulligans strong 7s to 4-5 (set6 Stompy-MBurn,
  Stompy-Merfolk): the table should yield to the evaluator in duels.
- **Merfolk:** the USER quota policy (one 1-drop, 3 lords/Image, 3-4 sources) sheds Sink into Stupor / Spreading Seas
  FIRST (goldfish). In a duel both are interaction: they need opponent terms (Sink: any nonland permanent bounce; Seas:
  land hate vs colour need).
- **Cyclone:** already scalar (keep-need tiers); `MTG_DUEL_DELUGE_RANKS` gives Toxic Deluge duel tiers. The set6 binning
  of Deluge hands is the goldfish keep table, so the fix is the table yielding to the tiers' value, with Deluge's term
  from the opponent's creature density (the same `AnswerDensity`).
- **Midrange Burn:** the duel class keeps the goldfish policy; at an opening hand Searing Blaze / Price read "dead"
  (empty board). Opponent terms from the decklist (creatures; nonbasic lands) fix that. Beyond lands, little matters
  for Burn's keep: 2-4 lands with any 1-drop or burn is a keep; the set6 mulligans to 3 are the goldfish table
  (built at d1, 1 ms, 30 games).

## 11. Questions for the USER (each with the default taken)

1. **The EE ladder (section 4) and its utilities** -- adopt as written? Default: implemented ON, pending your review.
2. **kMullCost = 0.6** (the card-disadvantage cost of a mulligan beyond the evaluator; it moves 7-keep from 59% to
   74%). Default 0.6.
3. **Opponent weights** (lock piece 4, creature 1, planeswalker 1.5, other artifact/enchantment 0.75, saturation 20,
   span 0.6). Default as written; the control-mode delay measure is the proposed calibration.
4. **The field weighting** for an eventual table / model (uniform over the small set now?). Default uniform.
5. **Exploration rate** in non-test duel runs (10% of near-boundary hands) to de-bias the learned model. Default: not
   enabled until you agree.
6. **Next deck:** after EE's A/B, which of the four first? Default Stompy (its goldfish table decided games in set6).

## Status (2026-12-26 22:15Z)

- Code + tests + offline numbers committed on `wip/duel-keeppolicy` (6501c854f, 7eb229c23, docs after).
- **Build: NOT YET COMPILED.** The burst4 build (`burst_keeppolicy`, marker
  `build/scratch/duel/stage3_stack/burst_keeppolicy.DONE`) was queued ~10th behind other agents' builds. Unit tests run
  with it.
- **Set6 re-run: pending the build** (3 games, both arms: `build/scratch/keeppolicy/run.sh`, manifest `rerun.json`).
- **A/B jobs written, held:** `build/scratch/bigq/jobs/44-ee_keep_screen.job.pending` and `45-ee_keep_ab.job.pending`
  (rename to `.job` after the build passes and its binary is copied to `build/scratch/bigq/ee_keep_ab/mtg.kab`).
- Handoff with the exact remaining steps: `logs/duel/duel-keeppolicy-handoff.md` (in this worktree).
