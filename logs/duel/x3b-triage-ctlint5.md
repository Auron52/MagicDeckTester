# X-3b triage: behaviour changes in the ctlint5 duel probe (wip/ctl-integrated 3a65981e3 vs the stage-3 census)

Date 2026-12-26. Triage agent for the landing of `wip/ctl-integrated` (tip 3a65981e3) onto feature/control-mode.

USER ruling X-3b (verbatim): "One thing for the differences is that we should use inference to analyze any changes in
behaviour and think about whether it is a potential regression or not even if there was no change in the win status.
This is because we won't be able to play a large enough 1v1 set to be sure that it is an improvement, though we should
still have a decent set. Also, we should have reference games once I have had a chance to generate those to compare
against." And: "We expect there to be fewer play differences with changes, hopefully, though we'll have to see how this
approach works in practice."

## Data and method
- NEW: `build/scratch/ctl-integrated/probe_ctlint5/` (frozen binary `mtg.kab` sha256 c8b0356f..., 40 duel games, every
  ordered pair of EE / Stompy / Merfolk / Unpredictable Cyclone / Midrange Burn, deals __00 and __01).
- OLD: the stage-3 census `build/scratch/duel/stage3_stack/` (census tree a7036f467), same job names and seeds.
- Recomputed from both `batch.out` files: **24 of 40 games changed digest**, exactly the parent's list (2 result flips,
  3 win-turn changes, 19 same result with different play). 16 games are byte-identical.
- Per game: first divergence of the two `trace/*_duel.json` step logs (log-only lines filtered: the new
  "exchange: unanswered waves" lines, "nothing done", and `[options=...]`/`leaves=` text), then the decisive divergence
  where the first one reconverged, judged as a strong player without hidden information. Search evidence: the [fd]
  records in each step's `why`, and `[nc-k]` / `[duel-*]` lines in `batch.err`.
- Three focused replays (small-job lane, 1 slot each, a copy of the frozen probe binary, `MTG_NCK_TRACE=1`, stopped
  after the decisive round with `MTG_DUEL_STOP_AFTER_ROUND`): Cyclone__EE__00 (round 4), EE__Cyclone__01 (round 3),
  Merfolk__MBurn__00 (round 3, plus `MTG_FD_TRACE=1`). Data: `build/scratch/x3b/rep1/<job>/run.err`.
- 21 of the 24 games were triaged by three analyst subagents (Opus) under one brief (`build/scratch/x3b/BRIEF.md`);
  I triaged the three result/turn-changing Cyclone-EE games myself and spot-checked their flagged bugs. Per-game notes:
  `build/scratch/x3b/notes/<job>.md` (copied into the appendix below).
- One seed set, one game per deal: every verdict below rests on one decision in one game unless said otherwise.

## Summary

| # | game | result OLD -> NEW | first / decisive divergence | verdict | mechanism |
|---|---|---|---|---|---|
| 1 | CEN__Cyclone__EE__00 | A won r5 -> **B won r7** | first r2: Brainstorm held to EE's end step (equivalent; the position reconverges). Decisive r4 A: Cyclone live, 3 lands, Curator in hand. OLD cycles Curator (Emrakul, extra turn); NEW passes | **likely regression** | NC-K exact tie (wins 8/8, sum 37 each) between `<pass>` and cycling now; the tie went to candidate order (sample 0 = pass). The pass line "wins" because the W3-HOLD lookahead cycles at B's end step, and the forecast never removes our Cyclone |
| 2 | CEN__Cyclone__EE__01 | B won r7 -> **A won r4** | r3 A: OLD keeps Scalding Tarn in hand (no land drop); NEW plays it and Brainstorms at EE's end step | likely improvement (the decision); the flip itself is library luck | NC-K exact tie broken by the land-drop tie key (`landtie=1`); W3-HOLD end-step Brainstorm |
| 3 | CEN__EE__Cyclone__01 | A won r6 -> A won r7 (3.5x wall) | first r1 B (Cyclone) Brainstorms in main on T1. Decisive r3 A (EE): OLD Plains + Parallax Wave; NEW passes the whole turn (no land, no spell) | **likely regression** (EE) | NC-K: `<pass>` had the best mean (58 vs 59-63 over 8 samples) on noisy per-sample re-searches; the known "EE skips the land drop" pattern |
| 4 | CEN__Merfolk__Cyclone__01 | A won r5 -> A won r4 | r2 B Steam Vents tapped (NEW) vs shocked; r3 A Phantasmal Image on Lord (NEW) vs Spreading Seas | likely improvement (Merfolk) | B's NC-K pick changed; A then leaves a draw-dependent line |
| 5 | CEN__Merfolk__EE__01 | A won r6 -> A won r4 | r3 A Hexcatcher (better); decisive r3 B (EE) at 7 life casts Opalescence, which animates nothing, over the tutored Parallax Wave | A: improvement. **B: likely regression in play quality** | B's search finds no win anywhere: all 19 options tie at "no win", and the first-listed is played |
| 6 | CEN__Cyclone__MBurn__00 | B r4 -> B r5 | r3 A holds Remand (NEW) instead of tapping out for Brainsurge at 7 life | likely improvement | W3-HOLD; split NC-K vote |
| 7 | CEN__Cyclone__MBurn__01 | B r3 -> B r3 | r2 A fetch vs Blood Crypt (shuffle; nothing in common after) | neutral (variance) | NC-K vote. Flag: a dominated put-back + double Street Wraith cycle in a lost position (pre-existing shape) |
| 8 | CEN__Cyclone__Stompy__00 | B r4 -> B r4 | r2 A tapped Myriad Landscape + held Brainstorm (NEW) vs fetch + shock + Brainstorm | neutral (NEW slightly better) | base-world sample + NC-K |
| 9 | CEN__Cyclone__Stompy__01 | B r4 -> B r4 | r1 Ponder keep (OLD) vs shuffle (NEW); B identical, Craterhoof kill both ways | neutral | NC-K override at r4 to an idle line |
| 10 | CEN__EE__MBurn__00 | B r4 -> B r4 | Burn T2 Bolt + spectacle Light Up the Stage precombat (NEW) vs attack then Bolt | likely improvement (small) | Burn's NC-K pick changed |
| 11 | CEN__EE__MBurn__01 | B r4 -> B r4 | Burn T2 holds Price of Progress (later hits for 4) + Lavamancer (NEW) vs a 2-for-2 PoP | likely improvement (small) | Burn's NC-K pick changed |
| 12 | CEN__EE__Merfolk__01 | B r4 -> B r4 | Merfolk T2 Hexcatcher (NEW) vs two 1-drops | neutral | NC-K variance |
| 13 | CEN__MBurn__EE__01 | A r4 -> A r4 | Burn T1 Mountain (NEW) vs Fiery Islet; EE downstream | neutral | NC-K pick |
| 14 | CEN__MBurn__Merfolk__00 | B r6 -> B r7 | first r2 Merfolk Trickster from hand vs via Vial; decisive r3 Burn Bolt + Fireblast saccing BOTH Mountains at creatures; Fireblast cast after Bolt was countered, no re-solve | **likely regression (Burn)**, one split vote (1/8) | NC-K override; the executor ran the rest of a plan whose premise a response had broken |
| 15 | CEN__MBurn__Merfolk__01 | B r6 -> B r5 | Burn r2 Swiftspear vs Rift Bolt suspend (variance); decisive r3 Burn passes with a free Rift Bolt suspend available | **likely regression (Burn)**, pre-existing weakness | all options "no win v=0"; pass wins the tie |
| 16 | CEN__Merfolk__EE__00 | A r5 -> A r5 | Merfolk r3 Vials Hexcatcher vs Silvergill; then double-blocks the animated Opalescence | neutral; **unconfirmed combat oddity** (below) | NC-K |
| 17 | CEN__Merfolk__MBurn__00 | A r5 -> A r5 | Merfolk r2 Lord + held Vial (ambush Trickster later); Burn r3 all-in on a "this-turn kill" that does not add up | Merfolk improvement; **Burn: suspected kill-check bug** (replayed, below) | W3-HOLD (Merfolk); Burn's this-turn-kill shortcut |
| 18 | CEN__Merfolk__MBurn__01 | A r6 -> A r6 | Burn r1 Swiftspear first instead of Bolting Kumena's Speaker | neutral | NC-K variance |
| 19 | CEN__Merfolk__Stompy__00 | A r6 -> A r6 | Merfolk r5 Waterlogged Grove vs Island (1 life) | neutral | tie among equal lands; no pain tie-break |
| 20 | CEN__Merfolk__Stompy__01 | A r5 -> A r5 | Stompy r1 Forest vs Turntimber paying 3 life (NEW better); Merfolk end-step flash Hexcatcher | neutral to improvement | NC-K variance; W3-HOLD |
| 21 | CEN__Stompy__Cyclone__00 | A r4 -> A r4 | Cyclone r3 holds and Brainstorms at end step (NEW) vs cracking Myriad Landscape for 2 lands | neutral result; B slightly worse | NC-K override to the hold line |
| 22 | CEN__Stompy__Cyclone__01 | A r5 -> A r5 | Cyclone r2 fetch-first + redraw cycle (worse); r4 Remand on Craterhoof (better) | neutral | NC-K override; deeper response search |
| 23 | CEN__Stompy__EE__01 | A r5 -> A r5 | Terastodon targets (EE's lands/enchantments vs Stompy's own Forests) | neutral | NC-K unanimity changed |
| 24 | CEN__Stompy__Merfolk__01 | B r6 -> B r6 | Merfolk r3 holds 2 for a flash Hexcatcher blocker | neutral | W3-HOLD + NC-K |

**Tally of the changed decisions (24 games):** likely regression 5 (games 1, 3, 5-B, 14-Burn, 15-Burn); likely
improvement 8 (2, 4, 5-A, 6, 10, 11, 17-Merfolk, 20); neutral / variance 11. None is an illegal play. Of the five
regressions, only **game 1** is plausibly CAUSED by a branch mechanism (W3-HOLD makes the hold line tie the act-now
line). Games 3, 5, 14 and 15 are pre-existing weaknesses (the NC-K aggregate on noisy samples, the "no win" plateau,
the executor not re-solving after a response) that the branch's different numbers happened to trigger on these
seeds. Two flips (games 1 and 2) roughly cancel in the win count, and neither result flip is evidence on its own: game
2's win is library luck, game 1's loss is a real misplay.

The W3-HOLD behaviour itself reads well where it is used as designed: end-step Brainstorm (games 1, 2, 21), holding
Remand at low life (6), Merfolk's Vial/flash ambushes (17, 20, 24). Its weak spot is game 1: holding an action that
gains nothing by waiting.

## Game 1 (CEN__Cyclone__EE__00): the hold that should not have been (likely regression)

Position at A's (Cyclone's) round-4 main phase, identical in OLD and NEW: Unpredictable Cyclone on the battlefield,
Island + Steam Vents x2, hand Brainsurge, Curator of Mysteries x2, Toxic Deluge x2; EE at 17 with Enchantress's
Presence, Oblivion Ring and a fresh Parallax Wave (EE's hidden hand: Enchanted Evening, Enchantress's Presence,
Opalescence). OLD cycles Curator, Cyclone hits Emrakul, extra turn, win r5. NEW passes. On EE's turn Opalescence
makes the Cyclone a creature, Parallax Wave exiles it, and EE wins r7.

**Replay** (`rep1/CEN__Cyclone__EE__00/run.err`, round 4, identical `[nc-k]` line to the probe):
```
own k=0 win=4 {<pass>}   k=1..4 {Brainsurge}   k=5 {Curator of Mysteries}   k=6 {<pass>}   k=7 {Brainsurge}
cand 0 {<pass>}                       wt: 4 5 5 5 5 5 4 4   (8 wins, sum 37)
cand 1 {Brainsurge}                   wt: 5 5 5 5 5 5 5 4   (8 wins, sum 39)
cand 2 {cycle Curator of Mysteries}   wt: 4 6 5 5 5 4 4 4   (8 wins, sum 37)
[nc-k] seed=9510021 T4 ... agree0=2 proposed=3 cands=3 pick=0 changed=0 landtie=0
```
- `<pass>` and cycle-now are an **exact tie** under `nck::Pick` (samples won, then summed win turn). Neither plays a land,
  so the land-tie key is equal, and the tie goes to **candidate order**: sample 0's own answer, which was `<pass>`.
- In the census, sample 0's pass scored "no win" (the [fd] record lists `no win v=0 land=(defer):`). In NEW the idle
  pass **wins** in samples 0, 6 and 7 at depth 1. No main-phase action exists in that line, so the win has to come from
  the new W3-HOLD reaction fan in the lookahead. That fan resolves our instant-speed actions at the opponent's notional
  end step, and cycling (Curator of Mysteries) is one of them. The line cycles into the Cyclone on EE's turn instead of
  ours.
- That hold is only as good as cycling now if the Cyclone survives EE's turn. `duel-hold-vs-deploy.md` 1.1 says what
  the lookahead's notional opponent turn applies: "Nothing it did to OUR side is applied: removal, discard, counters and
  steal are absent". So the line never sees EE's Opalescence + Parallax Wave answer to an enchantment. Holding scores as
  risk-free, it buys nothing (Emrakul has no haste, and the extra turn comes at once either way), and it ties.
- The k=1 sample shows how fragile the tie is. Cycle-now scored 6 there, against 5 for the pass: the restricted re-search
  admitted 35 root options at depth 2 and reached its win a turn later. One unit of noise in either direction decides
  this game.

**Verdict: likely regression, caused by the branch (W3-HOLD, through the K-vote's tie order).** One game. But the
shape is general: any engine action that can be taken now or "held" to the opponent's end step will tie, and then
candidate order decides it. The deck's real engine pieces are exposed to every removal the forecast does not model.

## Game 3 (CEN__EE__Cyclone__01): EE passes its third turn (likely regression, pre-existing mechanism)

At EE's round-3 main phase (NEW), EE has Forest, Temple Garden and Utopia Sprawl (4 mana), and holds Plains, Windswept
Heath, Wild Growth x2, Parallax Wave and Opalescence. It makes no land drop and casts nothing. OLD played Plains +
Parallax Wave and won a round sooner.

**Replay** (`rep1/CEN__EE__Cyclone__01/run.err`, `[nc-k] seed=9500022 T3`, identical to the probe):
```
cand 0  Heath, fetch, Wild Growth x2, Opalescence   wt: 8 8 7 8 6 8 9 9   (sum 63)
cand 2  Heath, fetch, Wild Growth x2, Parallax Wave wt: 9 8 6 7 6 7 8 9   (sum 60)
cand 3  Plains, Wild Growth x2, Parallax Wave       wt: 9 6 11 6 7 6 7 9  (sum 61)
cand 4  Plains, Opalescence                         wt: 8 6 11 6 8 6 7 7  (sum 59)
cand 5  <pass>                                      wt: 9 7 7 7 7 7 7 7   (sum 58)   <- picked
cand 13 Plains (land only)                          wt: 9 7 11 7 8 7 7 7  (sum 63)
```
- All 14 candidates win in all 8 samples. `<pass>` has the lowest summed win turn by one turn-sample, so it is a strict
  pick, not a tie.
- The values are noisy per-sample budgeted re-searches with a rollout leaf. **"Plains, nothing else" scores 11 on sample
  2 where `<pass>` scores 7**, and every Plains line scores 11 there. Making a free land drop can only add options, so a
  four-turn gap is search/rollout noise (or a rollout-policy artefact), not a property of the position. `<pass>` gets
  the lowest mean by being the least volatile, not by being good.
- This is the mechanism already recorded in `docs/design/duel-heuristic-prunes.md` ("USER suggestion 2026-12-19
  (evening): a land-drop prune", from `logs/duel/landtie/findings.md`): EE skips land drops when a strict K=8 pick is
  decided by one or two sampled futures. What the branch changed is the numbers (the forecasts and lookahead of the
  Cyclone opponent), not the mechanism. One game.
- Side issue, same game: Cyclone's T1 main-phase Brainstorm (the K-aggregate chose it over the hold that 7 of 8
  samples proposed). That is weakly dominated by end-step timing. Minor.
- Wall time 3.5x: almost all of it is side B's (Cyclone) development forecasts of EE. `dev=` units 174,678 ->
  3,035,887 (17x), `dalt` 100,820 -> 562,261, and `b_cpu_ms` 518 s -> 4,003 s. This is the "Merfolk/MBurn growth needs
  its own look" family from integration-handoff-7, not the blind-chooser defect that 3a65981e3 fixed.

## Game 17 (CEN__Merfolk__MBurn__00): Burn's impossible "this-turn kill" (replayed)

At Burn's round-3 turn, Merfolk is at 18 with an untapped Lord of Atlantis (and Aether Vial). Burn holds Lightning Bolt,
Chain Lightning and Fireblast, has 2 Mountains, Monastery Swiftspear and Grim Lavamancer. It casts all three burn spells
precombat, Fireblast sacrificing both Mountains, and attacks into the Lord. Merfolk survives at 5, and Burn has no lands
and no hand.
**Replay** (`rep1/CEN__Merfolk__MBurn__00/run.err`, `MTG_FD_TRACE=1`): all 8 K-samples of Burn's real T3 search return the
same line in 1 unit at depth 1: `T3 LINE win=3 | pre:spells[Lightning Bolt,Fireblast,Chain Lightning]{land=<none>}`, with
`[fd-pred] turn=3 pre opp_life=0 ... my_creatures=1`. The real hand is correct in the prediction (Bolt, Fireblast, Chain,
Chandra). But the most damage available is 3 + 3 + 4 burn, plus Swiftspear (1 + 3 prowess) and Lavamancer (1)
unblocked: 15, against 18 life. Lavamancer's ping needs {R}, and Fireblast took both Mountains. So the "kill" is wrong by
at least 3 life before blocks. Then `[fd] T3 pre=0 FALLBACK lookahead` once the plan ran out. Two readings, which I did
not separate: an over-count in the this-turn-kill shortcut / Burn damage arithmetic, or a wrong opponent life in Burn's
own world. **Suspected bug, medium confidence, one position. Not known to be new:** OLD never reached this position.

(The [fd-pred] lines that show Burn holding a "Mountain#38" earlier in the log come from the OPPONENT's forecast of
Burn, which runs on a sampled Burn hand. They are not Burn's own decision.)

## Cross-cutting patterns (what the 24 games say about the branch)

1. **Exact ties at the K-vote go to candidate order (sample 0's answer).** Game 1 (pass vs cycle-now) and game 2 (land
   vs no land, rescued by the land-tie key). With W3-HOLD, every "do it now" line has a "do it at the opponent's end
   step" twin that ties unless the forecast models what the opponent does to our permanents. Expect more of these as
   instant-speed actions are added to the reaction menu.
2. **Noisy per-sample values decide strict picks.** Game 3, and the "vote variance" in games 7, 9, 12, 13, 18, 20, 22:
   most of the 19 same-result games diverge at an NC-K pick among near-equal candidates. That fits the USER's
   expectation that changes move play; it is also why "fewer play differences" did not happen here. The K-sample
   scores are searched at the per-decision budget, and one sample's noise outweighs a sound preference.
3. **The "no win" plateau has no tie-break.** Games 5, 15, 7 and 19: when every line loses (or none wins) within the
   horizon, nothing prefers surviving longer, keeping life, or using free mana. This is pre-existing (OLD shows the
   same scores) but the branch moves positions in and out of it.
4. **Plans continue past a response that broke them.** Game 14: after Hexcatcher's sacrifice tax countered Bolt, the
   stale plan's Fireblast (sacrificing both lands) was cast with no re-solve.
5. **Forecasts ignore removal of our permanents** (game 1). The duel-hold design lists this as a named gap, and game 1
   is the first probe game where it decides a result.

## Regressions that should block or follow the landing

None of these needs to block the landing on its own (the parent lands for USER review either way). Game 1 is the one
caused by a branch mechanism, so it should be **the first follow-up**.

1. **Game 1: hold vs act-now ties (W3-HOLD x NC-K tie order). Confidence: high on the misplay, medium on the general
   mechanism (one game, replay-confirmed).** Proposed fixes, best first:
   - (a) Objective-level: let the notional opponent turn apply the opponent's known answers to OUR permanents. Here EE's
     Wave + Opalescence loop also applies to our non-Aura enchantments once Opalescence is in play, and forecast removal
     in general is the gap named in `duel-hold-vs-deploy.md` 1.1 / 4.4. Then the samples where EE holds Opalescence score
     the hold as a loss, and cycle-now wins outright. This is the sound fix; it removes nothing.
   - (b) Interim, ORDER-only (allowed in a provider): an exact-tie key in `nck::Pick`, supplied by the deck provider like
     `LandPlanTieKey`. It would prefer the candidate that takes an engine action now over the one that defers the SAME
     action to the opponent's turn. Brainstorm at the end step must keep winning its ties, so the key cannot just be
     "pass last". It needs the provider's notion of "an action whose value does not grow by waiting" (Cyclone cycling
     with the Cyclone in play, Emrakul casts). That is a USER-owned heuristic (provider prune / order, Q3 route).
   - (c) Measure first: count, across the probe, decisions where `<pass>` won an exact tie against a candidate that acted
     (instrument: `MTG_NCK_TRACE=1` already prints `cand`/`wt`). If it is common, (b) is worth drafting.
2. **Game 3: EE skips its land drop and its whole turn. Confidence: high on the misplay; pre-existing mechanism.** This
   is the known land-drop case (`duel-heuristic-prunes.md`). The USER-suggested land-drop prune (`LandDropBeforeIdlePass`,
   MEASUREMENT ONLY, default off) would have removed `<pass>` here. It conflicts with the "do nothing more" hard rule,
   which the USER still has to resolve. Game 3 is fresh evidence for that question. Separately, the per-sample value
   noise (a land-only plan 4 turns slower than a pass on one sample) deserves a look at the restricted re-search budget
   or the rollout leaf, because it is what lets a pass win a strict pick.
3. **Games 5 / 15 (and 7, 19): the no-win plateau. Confidence: medium; pre-existing.** A duel leaf or a tie-break for
   lost positions: prefer the line that survives longest (the opponent's forecast clock), then life, then mana used.
   This is a design item, not a landing blocker.
4. **Game 14: the executor continues a plan after an opponent response invalidated it. Confidence: medium (one
   position, read from the trace: the Fireblast step has no `why`/re-solve).** Next step: a focused replay of Burn's r3
   after the countered Bolt (CEN__MBurn__Merfolk__00, A seed 9500081, gi 7080), to see whether a re-solve would still
   cast Fireblast. If the design intends a re-solve after a response, this is a bug.
5. **Game 17: Burn's this-turn-kill claims a kill 3+ life short. Confidence: medium (replay-confirmed claim; cause not
   isolated).** Next step: trace Burn's T3 line state (life events on the predicted line) to separate a damage
   over-count from a wrong opponent life in Burn's own world. If it is the shortcut, it can fire in every duel Burn
   plays.
6. **Game 16: unconfirmed combat oddity.** Merfolk double-blocked a 4/4 animated Opalescence with Silvergill Adept (4/3
   with two lords) and Vodalian Hexcatcher (2/2, one of the lords). Only Hexcatcher died, and Silvergill attacked next
   turn. If EE assigned 2 + 2, Silvergill (3/2 with 2 damage after the lord died) should have died at the next SBA
   check. If EE put all 4 on Hexcatcher (legal), it is only an EE damage-assignment misplay. The log does not record the
   split. Next step: a replay of EE's round-4 combat with combat-damage logging. Probably pre-existing either way.
7. **Perf, not play:** game 3's 3.5x wall is the Cyclone side's development forecasts of EE (17x `dev` units). It belongs
   with the Merfolk/MBurn growth investigation that handoff-7 deferred, not with the Cyclone fix.

Minor items the analysts logged (no action needed for the landing): Rift Bolt's suspend is never logged as a duel.json
step; Silvergill Adept's ETB draw is logged twice; the diff tool misses shock-land tapped/untapped differences.

## For the USER (status, not blocking)
- Game 1 is the first probe evidence that W3-HOLD can turn a winning engine activation into a hold the forecast cannot
  punish. Fix (a) is design work in the duel forecast; fix (b) is a provider-order heuristic that would need your
  sign-off.
- Game 3 adds a data point to the open land-drop-prune vs "do nothing more" question in `duel-heuristic-prunes.md`.
- Reference games, once you have generated them, would let these per-decision verdicts be checked against your own play
  (especially games 1, 3, 5 and 14).

## Appendix: per-game notes

One note per changed game, in the summary-table order. Notes 4-24 were written by the analyst subagents and spot-checked; step numbers are `seq` values in the probe/census `trace/*_duel.json`.

### CEN__Cyclone__EE__00

Side A = Unpredictable Cyclone (on the draw, seed 9510021), side B = Enchanted Evening (seed 9500021).

#### 1. First divergence (step 25, round 2, A's main 1): equivalent
Both versions play Island. OLD casts Brainstorm in main 1 (puts back Toxic Deluge x2). NEW holds it and casts it at EE's
T3 end step (`[duel-resp] window end-step: Brainstorm`, W3-HOLD), drawing the same cards and putting back the same two
Deluges. A's T3 is identical (Steam Vents, Seething Song, Unpredictable Cyclone). At the START of A's round-4 turn the
two games are in the SAME position: A at 15, hand Brainsurge, Curator of Mysteries x2, Toxic Deluge (+ the Deluge drawn
this turn), battlefield Island, Steam Vents x2, Unpredictable Cyclone; B at 17 with Enchantress's Presence, Oblivion Ring,
Parallax Wave (cast on B's T4, 5 fade counters), Temple Garden, Forest x2, Utopia Sprawl; B's hand (hidden from A):
Enchanted Evening, Enchantress's Presence, Opalescence. The libraries are the same. The end-step Brainstorm is the
textbook timing and cost nothing here: neutral to slightly better.

#### 2. Decisive divergence (round 4, A's turn): NEW passes with the Cyclone engine live
- OLD (step 52): cycles Curator of Mysteries ({U}); Cyclone exiles until a creature -> Emrakul, the Aeons Torn, cast
  free; Emrakul's cast trigger gives an extra turn. B's Parallax Wave exiles Emrakul before attackers, but the extra
  turn cycles the second Curator into another Emrakul; A wins r5 (B at -8).
- NEW (step 50): draws, ENDS THE TURN. B's T5: Opalescence (Cyclone is now a 5/5 creature), Parallax Wave fades the
  Cyclone into exile, B attacks for 6. A uses Brainsurge at B's end step, but the engine is gone; B wins r7.

#### 3. Verdict: likely regression
A strong player cycles Curator into the Cyclone on this turn without hesitation. Every reason points the same way:
the Cyclone is A's whole engine; A has the mana; the payoff (a free Emrakul with an extra turn) is available NOW; and
waiting hands B a full turn in which an Enchantress deck holding Opalescence + Parallax Wave (both public cards of the
EE list, Wave already on the table) can remove an enchantment-creature. Nothing is gained by waiting: Emrakul has no
haste either way, and the extra turn comes at once either way. This is not clairvoyance: it is the default line.

#### 4. Mechanism
See the main document (section "Game 1") for the replay that reads the K-sample candidate scores.

### CEN__Cyclone__EE__01

Side A = Unpredictable Cyclone (on the draw, seed 9510022), side B = Enchanted Evening.

#### 1. First divergence (step 29, round 3, A's main 1, after Ponder)
Position (identical in both): A at 19, battlefield Island + Xander's Lounge, hand Brainstorm, Scalding Tarn, Seething
Song, Street Wraith x2, Unpredictable Cyclone (just drawn off Ponder). B: Temple Garden, Utopia Sprawl, Wild Growth x2,
Windswept Heath; hand Forest, Opalescence, Parallax Wave, Plains.
- OLD: ends the turn with Scalding Tarn still in hand (no land drop this turn). It plays the Tarn on T4, so T4 has 4 lands
  and casts Seething Song + Cyclone, cycles Street Wraith and reveals eight cards before hitting Curator of Mysteries.
  Brainstorm is cast in main phase on T5/T6; EE assembles Wave + Opalescence and wins r7.
- NEW: plays Scalding Tarn (the land drop), holds Brainstorm and casts it at EE's T3 end step (`[duel-resp] window
  end-step: Brainstorm`, step 37) with the Tarn as the shuffle. T4: Seething Song + Cyclone, Street Wraith -> Ulamog,
  Street Wraith -> Emrakul (extra turn), wins in the extra turn (r4).

#### 2. Mechanism
`[nc-k] seed=9510022 T3` second decision (post-Ponder): OLD `agree0=7 cands=11 rounds=1 pick=2 changed=1 landtie=0`;
NEW `agree0=7 cands=11 rounds=1 pick=7 changed=1 landtie=1`. In NEW the K-sample aggregate was an EXACT tie (samples won
and mean win turn) between the land-drop line and a no-land line, and `nck::LandTieKey` (develop first) ordered the
land drop ahead. In OLD the aggregate was not tied, and the vote took a no-land candidate. Every world's own search
already rated "land=Scalding Tarn" and "land=(defer)" lines as equal "win T4" (the fd tallies are nearly identical in
both versions), so the change is which side of a near-tie the K-sample scoring landed on; the different scores come
from the branch's changed lookahead (W3-HOLD reaction fan values the held Brainstorm + open mana at the end step).

#### 3. Verdict: likely improvement
A strong player always makes the Tarn land drop here: it costs nothing (Cyclone needs five mana via Seething Song, so
lands matter), and it provides the shuffle for Brainstorm. Holding Brainstorm to the opponent's end step is the textbook
play (more information, no cost on this turn since nothing else wanted the mana). OLD's skipped land drop is a clear
misplay that the old tie-break allowed.
The game RESULT (loss -> win on T4) is mostly library luck: NEW's end-step Brainstorm changed the library order and
the two Street Wraith cycles hit Ulamog and Emrakul, while OLD's one cycle missed. Do not credit the win to the branch;
credit the land drop. One decision, one game.

### CEN__EE__Cyclone__01

Side A = Enchanted Evening (on the play, seed 9500022), side B = Unpredictable Cyclone (seed 9510022).

#### 1. First divergence (step 10, round 1, B's main 1): slightly worse, minor
B: Island played, hand Brainstorm, Scalding Tarn x2, Seething Song, Street Wraith x2.
- OLD: ends the turn holding Brainstorm (and does not use it at EE's end step either; casts it in main on B's T2).
- NEW: casts Brainstorm in main 1 on T1 (draws Brainstorm, Scalding Tarn, Emrakul; puts back Tarn + Emrakul).
`[nc-k] seed=9510022 T1` in NEW has a second decision `agree0=7 proposed=2 cands=2 pick=1 changed=1`: the K-sample
aggregate chose the cast over the hold that 7 of 8 worlds proposed. A main-phase Brainstorm on T1 with nothing else to
do is weakly dominated by casting it at the opponent's end step (same mana, more information), so this is a small
inefficiency, not a game-changer. Neutral to slightly worse.

#### 2. Decisive divergence (round 3, A's (EE's) turn): NEW passes the whole turn
Position at A's T3 (NEW): A at 20, battlefield Forest, Temple Garden, Utopia Sprawl (4 mana with the Sprawl); hand
Opalescence, Parallax Wave, Plains, Wild Growth x2, Windswept Heath (just drawn). B at 18 with Island + Steam Vents, no
threats on board.
- OLD (same turn, slightly different B board): Plains + Parallax Wave; T4 Windswept Heath, Wild Growth x2, Opalescence,
  attacks with the animated Wave; wins r6.
- NEW: draws Windswept Heath and ENDS THE TURN: no land drop (two lands in hand), no Wild Growth, no Wave. T4 it plays
  Heath + Wild Growth x2 + Parallax Wave; T5 Plains, Presence, Opalescence; wins r7.
`[nc-k] seed=9500022 T3`: OLD `agree0=2 proposed=5 cands=14 rounds=1 pick=4 changed=1`; NEW `agree0=2 proposed=5
cands=14 rounds=1 pick=5 changed=1`. The world proposals in NEW are mostly land + development lines (e.g. "land=Plains:
Wild Growth + Parallax Wave (win T6)", "land=Windswept Heath: ... + Opalescence (win T8)"), and the tally of chosen
lines also shows "land=(defer):  (win T7)" (10 records) and "no cast (no win)" (6). The K-sample aggregate picked an
empty, land-less plan.

#### 3. Verdict: likely regression
Skipping a free land drop and every spell on T3 with four mana is never right for an Enchantress ramp deck: the land is
free, Wild Growth costs one mana and accelerates Opalescence/Enchanted Evening, and Parallax Wave is the deck's defence.
Not clairvoyant. It cost exactly one turn (r6 -> r7).

#### 4. Mechanism
See the main document (section "Game 3") for the replay that reads the K-sample candidate scores.

#### 5. Wall time (3.5x, 1,413 s -> 4,905 s)
Almost all of it is side B (Cyclone): `b_cpu_ms` 517,950 -> 4,003,078. B's `[duel-cost]` `dev=` (its development
forecasts of EE) went from 174,678 to 3,035,887 units (17x) and `dalt=` from 100,820 to 562,261; `la=` 163 k -> 319 k.
A side: 404 s -> 665 s. The game is also one round longer and B took 10 NC-K decisions instead of 7, but that explains
perhaps 1.5x, not 7.7x. This is the "Merfolk/MBurn growth needs its own look" family from integration-handoff-7
(forecast/develop cost), not the Cyclone blind-chooser defect that 3a65981e3 fixed.

### CEN__Merfolk__Cyclone__01

Side A = Merfolk (seed 9500072, mulliganed to 6), side B = Unpredictable Cyclone (seed 9510072, mulliganed to 6).
Same draws for both sides through round 4; B never gets past 2 lands (no land drop on r3), so this is a Merfolk race
against a stalled combo deck.

#### 1. First divergence (hidden from firstdiv: the shock choice is not in the step key)
- Round 2, B main 1 (step 24): B plays Steam Vents and casts Brainstorm off its Island.
- OLD: Steam Vents enters untapped, paying 2 life (B 17 -> 15). The extra blue mana was never used that turn.
- NEW: Steam Vents enters tapped (B stays at 17). Nothing B could do that turn needed the second mana, so this saves
  2 free life. Improvement for B in isolation.
- `[nc-k] seed=9510072 T2`: OLD `proposed=2 cands=5 pick=0`, NEW `proposed=3 cands=7 pick=1 changed=1`. The vote
  differed.

#### 2. Decisive divergence
- Round 3, A main 1 (steps 33-35). A: Botanical Sanctum, Secluded Courtyard, Island played; Kumena's Speaker and Lord
  of Atlantis on board; hand Phantasmal Image, Tide Shaper, Spreading Seas (drawn). B has no creatures.
- OLD: Tide Shaper + Spreading Seas on B's Island (#700022: it is already an Island, so this is a cantrip; drew Master of
  the Pearl Trident). Attacked for 5 (B 15 -> 10). r4: Master cast precombat, B Remanded it, attack for 8 -> B at 2.
  A won r5.
- NEW: Tide Shaper + Phantasmal Image copying Lord of Atlantis (a second lord). Attacked for 7 (B 17 -> 10). r4: Master
  cast, B passed its Remand window (step 48, `HOLD ... pass`), attack with four Merfolk for 18 -> A won r4.
- B's r4 pass was correct: without Master the four attackers deal 4+3+4+3 = 14 >= 10, so Remand could not save B.

#### 3. Verdict: likely improvement (for the Merfolk side)
Against a creatureless combo deck, copying a lord is the stronger tempo play. It adds a body and +1/+1 to every other
Merfolk now and on every later attack, while Spreading Seas on a land that is already an Island only replaces itself.
A strong human makes NEW's play. NEW won a turn sooner. For the Cyclone side the result got worse, but only because
A played better. B's own changed decision (not paying 2 life for an unused mana) was also better. One sample.

#### 4. Mechanism
- A's T3 [fd] base world: OLD `win T4 v=1000 [bp child] land=Island: Tide Shaper + Spreading Seas->#700022` (the only
  option left at pass 2). NEW `win T4 v=900 land=Island: Tide Shaper + Phantasmal Image->#21` first, with the Spreading
  Seas line now `no win`. The only state difference at that point is B's life (15 vs 17). So A's d2 search found
  Spreading Seas lethal by T4 when B was at 15 and not at 17. That OLD "win T4" depended on Spreading Seas DRAWING Master
  (A's own library order is known to the search) and on B not Remanding. In reality B Remanded Master and survived.
  OLD's line was the more draw-dependent of the two.
- `[nc-k] seed=9500072 T3`: OLD `agree0=8 proposed=1` (unanimous Spreading Seas); NEW `agree0=7 proposed=2 cands=27
  pick=0 changed=0` (base pick kept).
- Code area: NC-K world vote on B's land/shock choice (the shock choice itself is a searched land variant). A's change
  is a consequence of it, not a change in A's model.

#### 5. Bugs
None. Note for the diff tool: Steam Vents tapped vs untapped is not part of the step key, so firstdiv reported step 30
(the END_TURN life text) instead of step 24.

### CEN__Merfolk__EE__01

#### First divergence
- Round 3, A (Merfolk) turn 3, MAIN_1, step 31. A: Botanical Sanctum, Waterlogged Grove, Island (just played),
  Kumena's Speaker x2, Tide Shaper; hand Master of the Pearl Trident, Silvergill Adept, Vodalian Hexcatcher.
  B (EE) at 15 with Parallax Wave in hand (Idyllic Tutor, T2).
- OLD: Silvergill Adept (draw), attack for 5: B 10.
- NEW: Hexcatcher (lord) precombat, attack for 8: B 7.
- NEW is the better racing line against a deck known to be holding a fog-like Wave: more damage before it lands.
  Likely improvement. (`[nc-k] seed=9510012 T3`: OLD agree0=5 pick=2 changed=1; NEW agree0=5 pick=0 changed=0.)

#### Decisive divergence
- Round 3, B (EE) turn 3, MAIN_1 (NEW step 41 / OLD step 43). Same hand in both: Calming Verse x2, Force of Vigor,
  Opalescence, Parallax Wave, fetches. 4 mana. B faces Speaker x2 + Tide Shaper (+ Hexcatcher in NEW).
- OLD (B at 10): Parallax Wave. Next turn it pitches Force of Vigor on Aether Vial and Wave exiles all four attackers.
  B casts Opalescence on T4, which A counters with a flashed Hexcatcher (sacrificing itself; B tapped out). The game
  goes to R6.
- NEW (B at 7, fetch to 6): Opalescence. B has no other non-Aura enchantment on board, so it animates nothing. A's T4:
  Silvergill + Master, swing for 13, dead.
- A strong human casts Wave here without hesitation: it exiles all four attackers on A's next turn, and with Opalescence
  next turn it sets up the deck's own Wave/Opalescence end-step loop (which exiles A's creatures permanently). The
  Opalescence line has no outs. Clear misplay. It is not clairvoyant (Wave is the obvious defence from public info).

#### Mechanism (why B chose Opalescence)
- NEW B T3 `[fd]` records (step 39): every world `chose no cast (no win)`; pass 5 root options are all
  `no win v=101` (Opalescence and Wave alternating in the list, Opalescence first). `[nc-k] seed=9500012 T3 agree0=8
  proposed=0 cands=0`: the vote has nothing to choose between, and the executor plays the first tied option.
- OLD B T3 (step 41): several worlds found `win T6`/`win T7` lines, all through Parallax Wave (e.g. `chose
  land=Windswept Heath: Windswept Heath(x1) + Parallax Wave (win T6)`); `[nc-k] ... agree0=3 proposed=1 cands=5 dropped=1
  pick=0 changed=1` picked Wave.
- So when no line wins within the horizon, the full-line search has no "survive longest / delay the opponent's
  clock" tie-break: Wave (blanks the next attack) and Opalescence (does nothing) score identically. The branch did not
  change B's logic here. A's stronger T3 (3 more damage, a second lord) pushed B from "a win is findable" into "no
  win anywhere", and the latent tie-break weakness then decided the game. Same weakness class as any full-line
  "no win" tie, so worth a design look: in a duel, a losing-position tie-break should prefer the line that maximises
  turns survived (or minimises the opponent's forecast clock).

#### Verdict
- A's change: likely improvement.
- B's decisive decision: likely regression in play QUALITY (B dies at R4 instead of R6), and a real weakness, but
  not caused by a change to B's own decision code. One game; it rests on B's horizon finding no win at 7 life.

#### Suspected bug / design gap (prominent)
- **No-win tie-break in the full-line search (B, NEW step 39/41):** all 19 root options tie at `no win v=101`, and the
  first-listed (Opalescence, which does nothing) is played over Parallax Wave (which blanks a lethal attack). Not an
  illegal play, but a mis-evaluation that a human would never make. Suggested replay: NEW CEN__Merfolk__EE__01 B R3
  main 1 at a larger budget/depth (d8 b0) to see if Wave becomes "win" or at least preferred. If it does not, the
  survival tie-break is missing.

#### Other
- NEW step 42: A's HOLD window passed on countering Opalescence with Hexcatcher (sac a Merfolk). Correct: Opalescence
  animated nothing and A had lethal on board.
- Cosmetic: Silvergill's ETB draw logged twice (NEW steps 48/49; OLD 32/33).

### CEN__Cyclone__MBurn__00

Side A = Unpredictable Cyclone (seed 9500091), side B = Midrange Burn. Neither version wins for A. A is under heavy burn
pressure from turn 2 (at 9 life after B's T2: Chain Lightning, Swiftspear, Skewer the Critics).

#### 1. First divergence (also the decisive one)
- Round 3, A's main 1. A at 7 life, B at 18. A has 3 lands after the land drop (Steam Vents, Xander's Lounge, Island).
  Hand: Brainsurge, Emrakul, Mountain, Remand x2, Scalding Tarn, Unpredictable Cyclone.
  B's hand (hidden from A): Chandra's Incinerator, Chandra ToD, Price of Progress, Rift Bolt.
- OLD (step 42): casts Brainsurge main 1 and taps out. B answers at A's end step with Price of Progress (A has two
  nonbasic lands: 4 damage, 7 -> 3). B's T4: Rift Bolt for 3 -> A dead at round 4.
- NEW (step 42-45): plays Island, casts nothing, passes with 3 open (Remand up). B sacrifices Fiery Islet at A's end
  step to draw (no Price of Progress into open blue mana). B's T4: casts Price of Progress main 1, A Remands it
  (step 52, draws a card), Swiftspear hits for 2 -> A at 5. A dies in round 5 instead (step 71: Price of Progress
  for 6).
- The game did not reconverge.

#### 2. Verdict: likely improvement
At 7 life against a burn deck, holding a 2-mana counter rather than tapping out for a sorcery-speed-used draw spell
is what a strong human does: Brainsurge is an instant and can wait for B's end step if nothing worth countering
appears. NEW held and it bought a full turn. A's position was lost in both versions, so the result is unchanged.
Variance: it rests on one decision whose K-world vote was split (below), so it is one sample, not a trend.

#### 3. Mechanism
- `[nc-k] seed=9500091 T3`: OLD `agree0=7 proposed=1 cands=8 changed=1 lone=1` (7 of 8 worlds agreed: Brainsurge).
  NEW `agree0=1 proposed=2 cands=10 rounds=6 pick=0 changed=0` (the vote was split and kept the base world's pick).
- NEW base-world [fd] record (step 42): pass 4 (d4) found `win T6 v=0 land=Island:` (do nothing) ranked above every
  `land=X: Brainsurge` line (all `no win`). In OLD no pass found any win line; the tie at `no win` broke towards
  `v=400 Brainsurge` (the bp-child value). Whether NEW sees the hold line as winning because of the W3-HOLD reaction
  search (A's own search now models holding Remand / an end-step instant) or because of a different world sample
  cannot be separated from the trace. The world sample also differs (different RNG stream). Plausible code area:
  W3-HOLD + NC-K.
- B's change is a response to A's change (open mana), not an independent B-model change.

#### 4. Later decision worth noting (NEW, round 4, steps 60-61) -- not new, but a weakness
At 5 life, with Price of Progress KNOWN in B's hand (A Remanded it on B's turn; public information), A played
**Myriad Landscape (a 3rd nonbasic) instead of the Mountain in hand** and tapped out for Brainsurge. Price of Progress
then dealt 6, exactly lethal. Mountain + Remand up would have made Price of Progress deal 4 or be countered.
The search could not tell these apart: every root line in every world is `no win` (8/8 records "chose no cast (no win)",
`[nc-k] T4 proposed=0 cands=0`). B's visible board and known cards (Chain Lightning drawn T4, Swiftspear, PoP) make
A dead next turn in nearly every line anyway, so the result does not change. This is the long-standing "no-win
plateau" behaviour: among lines that all lose inside the horizon there is no preference for losing later or for
denying a known burn spell its damage. Not a regression from the branch; worth knowing for duel quality.

#### 5. Bugs
None found. Pre-existing curiosity in BOTH versions (before the divergence): T2 A played Scalding Tarn and fetched
Xander's Lounge (enters tapped, 1 life) while holding an Island, at 9 life against burn, and cast nothing that turn.

#### Suggested replay
None needed for this verdict.

### CEN__Cyclone__MBurn__01

Side A = Unpredictable Cyclone (seed 9500092, on the play), side B = Midrange Burn. A loses in round 3 in both versions.
B's draw (Bolt x2, Rift Bolt, Chandra's Incinerator, Price of Progress) makes this an extremely fast clock.

#### 1. First divergence
- Round 2, A main 1 (step 11). A at 19, hand Blood Crypt, Brainsurge, Ponder, Scalding Tarn, Street Wraith,
  Ulamog the Infinite Gyre, Unpredictable Cyclone. Steam Vents on the battlefield.
- OLD: Blood Crypt (tapped, no life), Ponder from Steam Vents (saw Cyclone, Watery Grave, Seething Song; kept order).
- NEW: Scalding Tarn -> Steam Vents tapped (1 life), then Ponder (saw Emrakul, Street Wraith, Cyclone; kept order).
- The fetch shuffle means every later draw differs, so the two games have nothing in common from here; there is
  no single "decisive" decision. Both are lost to B's draw.
- Small judgement point: NEW cracked the fetch BEFORE Ponder. A strong human Ponders first and keeps the fetch as a
  shuffle for a bad Ponder; OLD's Blood Crypt tapped costs no life against burn. Both lines are close; NEW is
  marginally worse (1 life, and it later had to shock Blood Crypt for 2 on turn 3).

#### 2. What each version did with it
- OLD r3 (A at 13): Watery Grave shocked, Seething Song, Unpredictable Cyclone, cycled Street Wraith -> Cyclone exiled
  until a creature: Curator of Mysteries (cast free). A real combo attempt; it missed Emrakul. A ended at 9, died to
  Bolt + Price of Progress (3 nonbasics = 6) exactly.
- NEW r3 (A at 12): Blood Crypt shocked, Brainsurge (drew Mountain, Island, Cyclone, Cyclone), put back
  **Cyclone, Cyclone**, then **cycled Street Wraith twice (4 life)**, redrawing exactly those two Cyclones. A ended at 6
  with three Cyclones and no Wraiths in hand, died to Bolt + Price of Progress (-3).

#### 3. Verdict: neutral (variance)
Both games are lost by round 3 to B's draw (with Chandra's Incinerator, a 6/6 trampler, on B's board even an A at 10
dies). The divergence itself is a near-equal land/fetch ordering decided by a split NC-K vote.

#### 4. Suspected weakness (flag): a strictly dominated Brainsurge put-back + Street Wraith sequence (NEW steps 26-35)
Putting back Cyclone+Cyclone and then cycling both Street Wraiths ends with the SAME hand as putting back the two
Wraiths and not cycling, minus 4 life, and it throws away the two cards the deck needs to fire Cyclone (Street Wraith
is the creature-cycler that finds Emrakul off Cyclone). Against burn, 4 life is the whole game.
- Evidence: every [fd] record at the T3 root (step 25, 8 records) says `chose no cast (no win)`, with
  `v=400 [bp child] land=Blood Crypt[rad]: Brainsurge` at the head of an all-`no win` list; `[nc-k] T3 proposed=0
  cands=0`. After the Brainsurge breakpoint the re-solve had ONE option (`1 opts`, `no win v=-1 land=(defer):`), and
  the two Wraith cycles at steps 32/34 carry only `[search] A T3 main1 d6: no pass committed (a forced or single line)`.
  So the cycles were not chosen by a ranked search over alternatives that the trace shows.
- Reading: inside a lost position every line ties at `no win`, and nothing in the duel evaluation prices life (or keeping
  the combo enablers), so a dominated line is as good as any. The same no-win plateau shows in CEN__Cyclone__MBurn__00
  r4 (Myriad Landscape into a known Price of Progress). Whether the put-back choice itself came from the searched
  `Plan::putback_choice` or from a default chooser is not visible in the trace; the Cyclone fix (RevealLogPause nulling
  the blind draw-spell chooser) touches exactly this code, so it is worth one look.
- Not a rules violation; it is a play-quality issue that only shows when the game is already lost. One sample.
- **Not new on the branch:** OLD does the same shape in CEN__Cyclone__Stompy__01 r2 (Brainstorm put back Emrakul x2,
  then cycled Curator to redraw an Emrakul), and NEW repeats it there (put back Remand + Emrakul, cycled Curator to
  redraw the Remand). It is a standing weakness: the put-back choice and the follow-up cycling are not priced together.

#### Suggested replay
NEW binary, CEN__Cyclone__MBurn__01 (A seed 9500092, gi 7091), stop at round 3 A main 1 after the Brainsurge
breakpoint (step 31): log which routine picked the put-back (searched putback variant vs default) and which routine
issued the two Street Wraith cycles (steps 32, 34) and with what option list. Only needed if the parent wants to know
whether a dominated put-back can also happen in a NON-lost position.

### CEN__Cyclone__Stompy__00

Side A = Unpredictable Cyclone (seed 9510051), side B = Stompy Surprise. B resolves Natural Order on its turn 3
(sacrificing Elvish Mystic) for Ghalta, Stampede Tyrant, and Ghalta's ETB drops a second fatty: A is dead on B's turn
4 in both versions. A has no counter (no Remand in hand) and no way to win by round 4.

#### 1. First divergence
- Round 2, A main 1 (step 23). A at 19, Myriad Landscape on the battlefield (colourless only). Hand: Brainstorm,
  Brainsurge, Emrakul, Myriad Landscape, Scalding Tarn, Unpredictable Cyclone.
- OLD: Scalding Tarn -> shock land untapped (19 -> 16) to cast Brainstorm (put back Brainsurge + Emrakul).
- NEW: Myriad Landscape #2 (tapped), casts nothing; keeps Brainstorm and Scalding Tarn (so a later Brainstorm can be
  followed by a shuffle). A stays at 19.
- Both reach 3 lands and cast Brainsurge on turn 3 (different cards seen; the game is already lost).

#### 2. Decisive divergence
None for the result. B's reply differs: Ghalta's ETB put Hornet Queen (OLD, A at 16: 12 + 2 + 4 insects = 18) vs
Elderscale Wurm (NEW, A at 19: 12 + 7 = 19). In both cases B chose exactly-enough lethal for A's life total, i.e. B
adapted to A's 3 extra life. Correct play by B both times.

#### 3. Verdict: neutral
NEW's turn 2 is the more natural strong-human play (play the tapped land on the turn you have nothing better to do,
keep Brainstorm until a shuffle is available, do not pay 3 life for a Brainstorm against a deck whose clock is
damage). It did not matter here. One decision, decided by a different world sample.

#### 4. Mechanism
- NEW base-world [fd] (step 23): `win T4 v=0 land=Myriad Landscape:` ranked first (found by `d1/rollout` passes),
  above `no win v=300 [bp child] land=Scalding Tarn: Brainstorm`. OLD base world: `win T5 land=Scalding Tarn:
  Brainstorm` at pass 4 (d4).
- `[nc-k] seed=9510051 T2`: OLD `agree0=2 proposed=1 cands=1 changed=0`; NEW `agree0=1 proposed=2 cands=5 rounds=1
  pick=0 changed=0` (vote split, base pick kept).
- Those "win T4/T5" lines exist only in optimistic sampled worlds (B cannot actually be beaten by round 4-5 from
  this hand); this is world-sample variance plus the changed vote, not a change in A's evaluation that I can point
  to. Code area: NC-K world sampling.

#### 5. Bugs
None.

### CEN__Cyclone__Stompy__01

Side A = Unpredictable Cyclone (seed 9510052, on the play; mulliganed to 6), side B = Stompy Surprise. B's game is the
same in both versions: Mystic T1, Priest + Worldly Tutor (revealed Craterhoof Behemoth) T2, Priest T3 (Remanded by A),
T4 Llanowar + Priest + Natural Order -> Craterhoof + Ghalta and swing for lethal.

#### 1. First divergence
- Round 1, A main 1 (step 6): Ponder sees Remand, Curator of Mysteries, Street Wraith. A's hand: Brainstorm, Emrakul,
  Remand, Steam Vents (1 land on the battlefield, 1 in hand; the deck needs 5 for Cyclone).
- OLD: keeps the order, draws Street Wraith, cycles it (2 life) into Curator. No land found.
- NEW: shuffles, draws Watery Grave.
- With two lands and three non-lands on top, shuffling is a defensible human choice; keeping (Remand + a cycler) is
  defensible too. Caveat (pre-existing, both versions): Ponder's shuffle uses the deterministic ShuffleAfterSearch and
  the search sees the post-shuffle order (the known-library simplification), so a "shuffle" pick can be clairvoyant.
  I count it as neither better nor worse.

#### 2. Decisive divergence
None. A had no way to stop a turn-4 Natural Order in either version except a Remand held up on B's turn 4.
- OLD r4 (steps 48-56): A started the turn WITH a Remand in hand and an Island to play, and instead tapped out for
  Brainsurge (drew a second Remand it could not cast), then played **Blood Crypt shocked (2 life) instead of the
  Island**, leaving one B/R mana that casts nothing. Playing Island and holding Remand counters Natural Order. OLD's
  turn 4 was the bigger misplay.
- NEW r4 (steps 46-48): no land to play, no Remand in hand (used on Priest r3, as in OLD). Hand: Brainstorm x2,
  Long-Term Plans, Seething Song, Street Wraith, Emrakul; 3 lands untapped. A did **nothing** on its turn and nothing on
  B's turn. The best non-clairvoyant line was to dig for one of the two Remands left (Brainstorm in B's upkeep,
  keeping 2 open for Remand). A dug for nothing and died.

#### 3. Verdict: neutral
Same result, same round. Each version's last turn was poor. The OLD error (tapping out with Remand in hand and
an Island unplayed, after B revealed Craterhoof) is worse than NEW's idle turn, but neither changed the result in this
sample.

#### 4. Mechanism
- r1 Ponder: different searched disposition; nothing on the trace points to a specific branch change.
- r4 NEW: base world committed `land=(defer): Long-Term Plans (win T5)` (pass 2, d2). `[nc-k] seed=9510052 T4
  agree0=2 proposed=2 cands=7 rounds=1 pick=2 changed=1`: the K-vote OVERRODE it, and the d2 re-evaluations in
  the record are `chose land=(defer): (win T5)` (the idle line) x4. So NC-K picked "do nothing" because in those worlds
  A survives B's turn. A's forecast of B is the same in OLD and NEW: `[duel-dev] round=4 by=A turns=2 [burn=0 atk=1
  perms=8] [burn=0 atk=3 perms=15]`. It ignores the Craterhoof that B revealed with Worldly Tutor and then drew,
  and (fairly, since it is hidden) Natural Order. This is a forecast blind spot, not new on the branch.
- After the idle turn A got no response window on B's turn (`[duel-gw] side=A windows=1 taken=1`: the only window in
  the game was the r3 Remand). So if "do nothing" was meant as a hold of instants (Brainstorm / Long-Term Plans /
  Wraith cycling) to B's end step, A never reached it. A "Brainstorm in response to find Remand" chain is not a
  window the engine offers. That is a capability gap (W3-HOLD scope), not an illegal play.

#### 5. Bugs / flags
- No illegal play.
- Flag (pre-existing, both versions): the put-back-then-redraw pattern. OLD r2 (steps 23-25): Brainstorm put back
  Emrakul + Emrakul, then cycled Curator ({U}) to draw an Emrakul back. NEW r2 (steps 21-23): put back Remand + Emrakul,
  then cycled Curator to draw the Remand back. Each is dominated by putting the Curator back instead (same hand, one
  mana cheaper). This shows the CEN__Cyclone__MBurn__01 sequence is OLD behaviour too, not new on the branch.
- Flag (pre-existing, both versions): A Remanded B's second Priest of Titania on r3 with Craterhoof known in B's hand.
  Holding Remand for the payoff spell would have been the human play. It cost OLD nothing extra (it drew another
  Remand), but in NEW it left A with no counter on r4.

#### Suggested replay
Optional: NEW binary, seed 9510052 gi 7051, round 4 A main 1, with the NC-K candidate list printed, to confirm that
pick=2 is the idle line and to see what A's sampled worlds believe B does on turn 4. That would tell us whether the
forecast is missing the KNOWN Craterhoof (nc_known) or only the hidden Natural Order.

### CEN__EE__MBurn__00

#### First divergence (also the decisive one)
- Round 2, B (Midrange Burn) turn 2, MAIN_1, step 17. Board: B has Fiery Islet + Mountain (just played), Swiftspear;
  hand Bolt, Light Up the Stage, Skewer, Searing Blaze, Fireblast. A (EE) at 19, no creatures.
- OLD: attack with Swiftspear (1 dmg), Bolt in main 2. A to 15. LUtS held to T3.
- NEW: Bolt face (enables spectacle), Light Up the Stage for {R} spectacle, then Swiftspear attacks as a 3/4: A to 13,
  and B gets two extra cards to play through T3.
- After this the games run on parallel tracks (A's plays are identical: fetch, Sterling Grove T2, Enchantress's
  Presence T3). After B's T3, A is at 7 (OLD) vs 2 (NEW).

#### Second difference (R4, the kill turn)
- OLD (A at 7): attack for 1, then two spectacle Skewers in main 2. Kill.
- NEW (A at 2, B has only Fiery Islet + Mountain, no land drop): Searing Blaze cast precombat targeting **B itself
  and B's own Swiftspear** (life 16 -> 15 between steps 47 and 48; A takes no damage from it), for the prowess
  trigger, then the 2/3 Swiftspear attacks for the exact 2. Legal (the creature target only has to be controlled by
  the targeted player), and lethal. Attacking for 1 then spectacle Skewer for {R} was also lethal and would have
  saved 1 life and the Blaze. Neutral: the game ends either way and EE had no instant-speed interaction on board.

#### Verdict
Likely improvement, small. Bolt face into spectacle LUtS with Swiftspear on board is the textbook burn line (two
prowess triggers, card advantage, spectacle discount). The result is unchanged (B wins R4 in both), and it rests on
one K-vote decision.

#### Mechanism
The base-world search was the same in both (`chose land=Mountain: Lightning Bolt + Skewer the Critics (win T4)`, step
16). The K=8 world vote overrode it in both (`[nc-k] seed=9510031 T2 ... agree0=3 proposed=2 cands=7 changed=1`), but
OLD picked cand 3 and NEW picked cand 1 (Bolt + LUtS). So it is the NC-K vote aggregation/scoring (or what the
candidate re-solves score), not a different world sample: the worlds agreed equally (agree0=3) in both. Plausible
area: NC-K vote changes or forecast changes inside the per-world re-solves.

#### Bugs
None. Note for reviewers: the NEW R4 Searing Blaze looks odd at first (A has no creatures) but it is a legal self-target.

### CEN__EE__MBurn__01

#### First divergence (decisive in shape, not in result)
- Round 2, B (Midrange Burn) turn 2, MAIN_1, step 26. B: Fiery Islet + Mountain, Swiftspear; hand Grim Lavamancer,
  Mountain x2, Price of Progress, Rift Bolt x3. A (EE) at 16 with ONE nonbasic land (Temple Garden), Wild Growth x2.
- OLD: Price of Progress now: 2 to A, 2 to B (Fiery Islet), plus 1 Islet life. Swiftspear (prowess) hits for 2.
  A 16 -> 12, B 19 -> 16.
- NEW: Swiftspear attacks for 1, Grim Lavamancer in main 2. A 16 -> 15, B stays at 19. PoP held.
- Rest of the game: A's play is identical in both (Utopia Sprawl + Parallax Wave T3, Sterling Grove + Opalescence T4,
  Wave attacks for 4, the Wave/Opalescence end-step loop keeps B's exiled creatures gone).
  - OLD T3: Bolt + Swiftspear attack (Wave exiles Swiftspear), Rift Bolts suspended; T4 Lavamancer + Rift Bolt, kill.
  - NEW T3: attacks with Swiftspear + Lavamancer into Wave (both exiled; Wave can exile at instant speed anyway, so
    the attack costs nothing), suspends three Rift Bolts (A 13 -> 4 at B's T4 upkeep); T4 PoP now hits A for 4
    (two Temple Gardens) and kills (Bolt also cast, redundant).

#### Verdict
Likely improvement, small. Holding Price of Progress until the EE player has more nonbasics (it later dealt 4 instead
of 2) and developing Lavamancer instead of trading 2 life for 2 is the stronger human line. The result is identical
(B wins R4 both ways), and B ends with 1 more life. One K-vote decision; variance-level evidence only.

#### Mechanism
NC-K vote: `[nc-k] seed=9510032 T2 ... agree0=4 proposed=3 cands=9 changed=1`, pick=2 (OLD) vs pick=1 (NEW). Same
agreement count, so the worlds are likely the same sample and the difference is in how the candidates were scored in
the per-world re-solves (forecast / scoring changes on the branch), not the base world.

#### Bugs
None seen. (The NEW R4 Bolt after A is already at 0 is a cosmetic extra cast; the board snapshot lags resolution.)

### CEN__EE__Merfolk__01

#### First divergence (also the only one that matters)
- Round 2, B (Merfolk) turn 2, MAIN_1, step 21. B: Botanical Sanctum + Waterlogged Grove, Kumena's Speaker on board;
  hand Island, Speaker, Master of the Pearl Trident, Silvergill Adept, Tide Shaper, Vodalian Hexcatcher.
  A (EE) at 16: Temple Garden x2 (one with Utopia Sprawl), Sterling Grove; hand Calming Verse, Force of Vigor, Idyllic
  Tutor, Opalescence.
- OLD: Tide Shaper + the second Speaker; Speaker attacks for 2 (A 14).
- NEW: Hexcatcher precombat; Speaker attacks as a 3/3 (A 13).
- T3: OLD Master + attack with three (8, A to 6); NEW Speaker + Master + attack with two (6, A to 7). T4 both swing
  for lethal (14 vs 13). A's play is identical in both games.

#### Verdict
Neutral. Two 1-drops (wider) vs a 2-mana lord (taller, and a sac-to-counter threat against EE's sorceries) are both
reasonable; NEW ends T3 with two lords and a Hexcatcher on board that can tax Idyllic Tutor / Calming Verse, OLD with
one more damage dealt. A strong human might hold Hexcatcher to cast at A's end step (flash), but neither version did
that and it would not change this game. One decision, variance-level.

#### Mechanism
`[nc-k] seed=9510012 T2`: OLD `agree0=6 ... pick=0 changed=0`, NEW `agree0=5 ... pick=2 changed=1`. The number of
worlds agreeing with the base pick differs (and A's T1 vote differs too: agree0 5 vs 6), so the per-world evaluations
or the world sample differ from turn 1 on; the vote then flipped B's T2 pick. Plausible area: NC-K / forecast changes;
likely variance.

#### Observations (same in OLD and NEW, not changes)
- A (EE) does nothing in main phase on T3 in both. In its T3 upkeep it activated Sterling Grove ({1}, sac: Parallax
  Wave to top, drawn that turn), paying the {1} with the Utopia-Sprawl Temple Garden (2 mana for a 1-mana cost; board
  at step 28 NEW / 29 OLD shows card 41 tapped, Grove in the graveyard). That left 1 untapped land, and the T3 full-line
  search had a single option (`chose no cast`, `1 opts`). Even paid efficiently, 2 mana would cast nothing in hand,
  so the waste did not cost a play here; but the upkeep-Grove line instead of a main-phase Idyllic Tutor (3 mana,
  keep Grove, keep the natural draw) leaves 2 of A's 3 mana unused on T3. Possible EE upkeep-tutor timing /
  payment-source inefficiency worth a look, unrelated to the branch.
- Cosmetic: the Silvergill Adept ETB draw is logged twice (NEW steps 50/51, OLD 49/50: same card id 24, library 48
  both lines). Log duplication only.
- NEW step 43: B's new HOLD window offered Hexcatcher's sac-counter against Idyllic Tutor (A tapped out, could not pay
  {1}) and passed. Fine: B had lethal on board next turn either way (13 power vs 7 life).

#### Bugs
None in play. Log duplicate noted above.

### CEN__MBurn__EE__01

#### First divergence
- Round 1, A (Midrange Burn) turn 1, MAIN_1, step 3. Hand: Mountain x2, Fiery Islet, Rift Bolt x3, Grim Lavamancer.
- OLD: Fiery Islet, Lavamancer in main 2 (tapping Islet costs 1 life).
- NEW: Mountain, Lavamancer in main 1 (no life paid). Islet played T2.
- A's game is otherwise the same in both (Swiftspear T2, Rift Bolt T3, attacks, T4 Price of Progress + Bolt). A ends
  on 15 instead of 14. Basic first is the cleaner sequencing when the Islet's blue is irrelevant. Tiny improvement.

#### Later divergences (B = Enchanted Evening; downstream of A's different board)
- B T1: OLD fetches Forest (19 life); NEW fetches Temple Garden untapped (shock, 17). B pays one shock in either game
  (OLD shocks on T2 instead); both end T2 at 14. Equivalent.
- B T2 (step 26): OLD Wild Growth + Enchantress's Presence; NEW Wild Growth + Idyllic Tutor for Parallax Wave.
- B T3 (at 4 life, facing Lavamancer + Swiftspear and a burn hand): both shock a second Temple Garden to 2.
  - OLD: Utopia Sprawl, Idyllic Tutor (Enchanted Evening), Sterling Grove.
  - NEW: Enchantress's Presence + Sterling Grove, holding Parallax Wave (castable: two Temple Gardens give WW).
  A's T4 Price of Progress (two Temple Gardens = 4) kills B in both. A also held Bolt, so B was dead to the cards in
  A's hand whatever it did on T3 (not shocking leaves PoP 2 + Bolt 3 >= 4). Lost position, so B's T3 choice has no
  bearing. In a live position, a human EE player at 4 life against two attackers would usually cast Wave over
  Presence + Grove; I note it but cannot call it a regression from this game.

#### Verdict
Neutral. A's T1 change is a 1-life improvement; B's T2/T3 changes happen in a position decided by A's hand. One game,
votes with variance.

#### Mechanism
`[nc-k] seed=9510032 T1` (A): agree0=7, changed=1 in both, pick=1 (OLD) vs pick=3 (NEW): same agreement, different
winner among the K-vote candidates, i.e. the vote scoring / re-solve values moved (branch NC-K or forecast changes).
B's votes then differ because B sees a different board (`seed=9500032 T1`: OLD agree0=1 changed=1, NEW agree0=5
changed=0; T2: pick 0 -> 1, NEW dropped=1).

#### Bugs
None seen.

### CEN__MBurn__Merfolk__00

Side A = Mono Burn (MBurn), side B = Merfolk. A never wins either way. OLD: A dies r6 with B at 2. NEW: A dies r7 with B at 5.

#### 1. First divergence (step 13, r2, B's main 1)
B has Island + Aether Vial (1 counter); hand Trickster, Lord, Pearl Trident, Mistbinder, Hexcatcher; no land drop.
- OLD: passes main and Vials Cosi's Trickster in during A's after-attackers window. The Island goes unused.
- NEW: casts Trickster from hand with {U}. The Vial goes unused.
Both put the same 1/1 on the battlefield for the same total mana. OLD's line keeps the information hidden and dodges a
sorcery-speed answer, so it is marginally better, but no human would care much. **Neutral.**
Mechanism: `[nc-k] seed=9500081 T2`. In OLD: agree0=6 cands=3 pick=1 changed=1 (the vote overrode the base world's
"cast Trickster" in favour of "no cast"). In NEW: agree0=8 cands=1 (all 8 worlds found a d5 win with Trickster).
So the opponent forecast or world sample changed. This is variance-level.

#### 2. Decisive divergence (r3)
**B r3 (step 28 NEW):** NEW Vials Hexcatcher in at main phase AND casts Lord, then attacks with Trickster for 3.
OLD casts Lord only, attacks for 2, and keeps Vial (2 counters) for an instant-speed Hexcatcher. Holding is the
standard play: Hexcatcher has Flash, and the Vial activation hides it. NEW exposed it to a sorcery-speed answer.
In NEW the vote changed the pick too (`T3 agree0=7 cands=26 pick=1 changed=1`).

**A r3 (steps 40-43 NEW):** A (17 life, **2 Mountains**, Swiftspear + Lavamancer; hand Bolt, Fireblast, Chain, Chandra,
Skewer) faces Trickster, Hexcatcher and Lord at B 16.
- NEW plan (vote: `seed=9510081 T3 agree0=1 proposed=5 pick=3 changed=1`): "Lightning Bolt>@burn/700053 + Fireblast
  (sac Mountains 29,30)>@burn/700053 + Chain Lightning>@burn/700053 (win T4)". That is all three burn spells at
  creatures, and Fireblast is paid by sacrificing BOTH of A's lands on turn 3.
- Execution: Bolt at Hexcatcher. B sacrifices Trickster to counter it unless A pays {1}; A pays. B then sacrifices
  Hexcatcher itself to tax it again, and A cannot pay, so Bolt is countered (steps 41/42). A then casts **Fireblast
  anyway** (step 43, **no `why` record, so no re-solve**). It goes to Lord of Atlantis. Result: A is left with
  **zero lands** and Chandra, Skewer and Chain in hand. A does nothing in r4 (step 59: drew Chain, no land) and only
  recovers one Mountain in r5.
- OLD: Bolt at Lord. B Vials in Hexcatcher and sacrifices Trickster to tax it; A pays and Lord dies. A keeps
  Fireblast and uses Chain + Fireblast to the face in r4 (B 14 -> 5). That is the "race" line, and it got B to 2.

#### 3. Verdict
- **Burn (A): likely regression** in the r3 decision. Sacrificing both your lands on turn 3 to Fireblast a 2/2 lord,
  with no lethal in sight and a 4-drop planeswalker in hand, is a play a strong human does not make. The search
  valued the plan as "win T4", which is not believable at B 16. On top of that, the executor kept the Fireblast after
  the plan's premise (Bolt resolving) was gone. NEW Burn did live one round longer, but by luck of B's draws, and it
  dealt less damage (B ended at 5 vs 2). Single decision, highly split vote (agree0=1/8), so variance is large.
- **Merfolk (B): neutral to slight regression.** The main-phase Vial of Hexcatcher (instead of holding it) cost
  information, and B won one round later.

#### 4. Mechanism
NC-K vote outcomes at B r2/r3 and A r3. The opponent-forecast changes (counterfactual / scratch-race) are the likely
reason NEW's B r2 became unanimous. A's r3 plan ranks "burn all creatures + Fireblast-sac" first among about 70
options at pass 2 (d2), all at v=1000 ties, and "win T4" is the only discriminator.

#### 5. Suspected bug (flag)
- **Plan executed past an opponent's response that invalidated it (step 43, NEW).** After the Hexcatcher double-sac
  countered Bolt (steps 41/42), the Fireblast-by-sacrifice step of the stale plan was cast with no re-solve (0 `why`
  records on step 43), and was retargeted from the now-gone Hexcatcher (#53) to Lord (#21). If the executor is
  meant to re-solve after an opponent's response changes the board, this is a bug. If not, it is a design gap: a
  "sacrifice two lands" cost should not ride on a stale plan.
  **Replay:** NEW, A's r3 decision after step 42. Check whether a re-solve at that point still casts Fireblast.
- The A r3 plan string aims all three spells at the same id 700053. Worth a look at how the burn-target notation maps
  to the cast targets.

### CEN__MBurn__Merfolk__01

Side A = Mono Burn, mulliganed to 3 (Swiftspear, Mountain, Rift Bolt), and stuck on ONE Mountain all game. Side B =
Merfolk. B wins in both, one round faster in NEW (r5, A at -14) than in OLD (r6).

#### 1. First divergence (step 16, r2, A's main 1)
A has 1 Mountain; hand Swiftspear + 2x Rift Bolt. B has Kumena's Speaker (1/1; B controls no Island).
- OLD: suspends Rift Bolt ({R}). It kills Kumena's Speaker on A's r3 upkeep, and A casts Swiftspear in r3.
- NEW: casts Swiftspear and attacks for 1.
Either order is fine with one land, as long as the mana is used on the next turn too. `[nc-k] seed=9510082 T2`:
OLD agree0=6 cands=4 pick=3 changed=1; NEW agree0=6 cands=4 pick=1 changed=1. Same proposals, and the vote landed on
a different candidate (nowin 21 vs 22). The fd records at this step are near-identical between versions, so this is
**K-vote variance**. Neutral by itself.

#### 2. Decisive divergence (step 33, r3, A's turn, NEW)
A: 1 Mountain untapped, hand Rift Bolt, Rift Bolt, Searing Blaze (RR, uncastable). B has Speaker 2/2 and Master of
the Pearl Trident. **NEW A does nothing.** Its fd records: `pass 8 (d5): no win v=0 (no cast); no win v=0 Rift Bolt`
and `[search] A T3 main1: <pass> v=0, (no cast) v=0`. The Rift Bolt suspend (3 damage next upkeep, which kills a lord
or Speaker) ties with passing at v=0, and the tie goes to pass. A strong human suspends Rift Bolt here 100% of the
time: the mana is otherwise wasted, and there is no instant to hold it for. NEW A then casts the drawn Swiftspears
in r4/r5 and **never uses either Rift Bolt** (both are still in hand at the end). B keeps Speaker alive and wins a
round earlier.

#### 3. Verdict
**Likely regression** for Burn (lost one round faster). It rests on (a) a K-vote variance pick at T2 and (b) a real
search weakness at T3. Was (b) introduced by NEW? We cannot tell: OLD never reached that position, and OLD's own T2
records also scored Rift Bolt at v=0 (`no win v=0 land=Mountain: Rift Bolt`). So the flat valuation is probably
pre-existing, and the trigger is variance.

#### 4. Mechanism
In a position the search sees as lost (no win within horizon), every option scores "no win v=0". The duel leaf does
not credit damage dealt or creatures removed, so the tie-break (pass first) throws away free value. Code area:
duel leaf/value in the full-line search (and the `[search]` main1/main2 pass tie-break), not a branch change.
Compare the memory note "turn-to-win doesn't price resources".

#### 5. Flags
- **Search weakness (not illegal):** step 33 NEW. A free Rift Bolt suspend ties with pass at v=0 and loses the
  tie. **Replay:** NEW A T3 (step 33) with fd verbose, to confirm the suspend option is enumerated as SUSPEND (not
  the 3-mana hard cast) and see what value a no-win tiebreak (damage / opponent board) would give it.
- **Trace logging gap (both versions):** suspending Rift Bolt is not logged as a step in duel.json. The card simply
  leaves the hand, does not appear in `exile`, and reappears in the graveyard on resolution (OLD step 16 -> 29: hand
  [Swiftspear, Rift Bolt], ex=[]). This makes suspend plays invisible to reviewers.

### CEN__Merfolk__EE__00

> Triage-agent note: the log does not record the damage split, so the "suspected bug" below is UNCONFIRMED; all 4 damage on Hexcatcher would be legal (an EE assignment misplay, not a rules bug). See "Regressions" item 6.

#### First divergence
- Round 3, A (Merfolk) turn 3, MAIN_1, step 32. A: Botanical Sanctum, Unclaimed Territory, Aether Vial (2 counters),
  Tide Shaper, Merfolk Mistbinder, Silvergill Adept (just cast); hand Island, Phantasmal Image x2, Silvergill,
  Hexcatcher. B (EE) at 20 with one Opalescence (no creatures yet).
- OLD: Island, Vial in Silvergill #2 (draws Lord of Atlantis), attack for 4 (B 16).
- NEW: Vial in Hexcatcher, Island, attack for 6 (B 14).
- Card advantage vs tempo; both fine. Neutral.

#### Second divergence (B's T4 attack, R4)
- B casts Utopia Sprawl + a second Opalescence (tapped out: Temple Garden with two Sprawls + Sunpetal Grove with Wild
  Growth = 5 mana, all spent) and attacks with the first Opalescence, now a 4/4.
- NEW only: A's new HOLD windows offered Hexcatcher's "sac a Merfolk: counter target noncreature spell unless its
  controller pays {1}" against both casts. Step 45 (vs Opalescence, B tapped out so the counter was hard):
  `pass [options=4 leaves=112 race-tie kept pass ...]`. Countering B's key enchantment for a 1/1 Tide Shaper is
  the line a strong human takes; the engine scored it tied with pass in the race and kept pass. Not a loss here
  (A wins R5 either way), but it is worth knowing that the race-tie policy undervalues disruption.
- OLD: no block, A to 16. NEW: Silvergill Adept (4/3 with two lords) + Hexcatcher (2/2) double-block the 4/4.

#### SUSPECTED BUG (NEW steps 46-48): a lord dies in combat and the other blocker survives lethal damage
- Free damage division (CR 510.1c). `ctrlblock::AssignAttackerDamage` gives cheapest-lethal first: 2 to Hexcatcher
  (need 2), 2 to Silvergill (need 3).
- Hexcatcher dies. Silvergill then loses Hexcatcher's +1/+1: it is 3/2 with 2 damage, so the repeated SBA check
  (CR 704.3) must kill it too.
- Actual: only `destroy #53 Vodalian Hexcatcher` (batch.err `[duel-msg] ... round=4 from=B destroy #53`). Silvergill
  #39 lives and attacks for 4 on A's next turn (step 55/57, `damage=10`).
- Likely mechanism (read from 3a65981e3 source, not verified by a run): B resolves its attack in B's world, where A's
  creatures are PROJECTIONS. `src/duel/DuelChannel.cpp` ~L486-503 (WP5b) bakes the owner's lord/anthem modifiers
  into the projection's base P/T. The projected Hexcatcher has no definition (`def_absent`), so when it dies the
  baked +1 stays on the projected Silvergill (still 4/3 with 2 damage). `SbaKillDeadCreatures`' second pass finds
  nothing, and only the Hexcatcher destroy is messaged. The comment at ~L546 says lord KEYWORD grants are kept live
  ("so it ends when the lord leaves"); lord P/T is not. The trace shows the same split: A's board in B-turn steps
  carries lord-included `pt` (step 43: Tide Shaper 3/3, Silvergill 4/3), in A-turn steps printed `pt`.
- Scope: any duel combat where the defender's blocking or blocked creature gets P/T from a lord/anthem that dies or
  leaves in the same damage step (Merfolk, and any lord deck). It favours the side whose creatures are projected (here
  the defender A). Probably not new on the branch; the OLD game simply never reached it. Here A would likely still
  win R5 without the Silvergill (13 power vs B at 8).
- Replay to settle: NEW CEN__Merfolk__EE__00 (gi=7010) up to B's R4 combat (step 46), with combat-damage / SBA
  logging in B's world, to confirm the 2/2 split and the missed second SBA pass.

#### Verdict
Neutral on play (both choices at the T3 fork are reasonable; the result and turn are unchanged). The block and its
result were helped by the suspected bug. The missed Hexcatcher counter (race-tie pass) is a mild weakness of the new
HOLD scoring, not a regression against OLD (OLD had no Hexcatcher on board then).

#### Mechanism
`[nc-k] seed=9510011 T3`: OLD `agree0=1 proposed=4 cands=29 rounds=3 pick=15 changed=1`; NEW `agree0=3 proposed=3
cands=12 rounds=1 pick=1 changed=1`. Different agreement and candidate sets, so the per-world solves differ (world
sample / forecast changes). Variance-level.

#### Other
- Cosmetic: Silvergill's ETB draw is logged twice (NEW steps 30/31, same card id 32, library 49 both).

### CEN__Merfolk__MBurn__00

> Triage-agent note: the replay (main section "Game 17") shows the kill claim is short even with NO blocks (15 damage at most against 18 life), so the cause is not only the ignored blocker. See "Regressions" item 5.

Side A = Merfolk, B = Mono Burn. A wins r5 in both. A ends at 5 life in NEW vs 1 in OLD.

#### 1. First divergence (step 28, r2, A's main 1)
A has Island + Unclaimed Territory + Vial (1 counter); hand Trickster, Lord, Mistbinder, Pearl Trident, Spreading Seas.
- OLD: Vials Cosi's Trickster in at main, then casts Mistbinder (UG).
- NEW: casts Lord of Atlantis (UU) and keeps the Vial for B's turn. At B's r3 after-attackers window it Vials
  Trickster in and blocks the prowess-pumped Swiftspear (steps 37-39; `[duel-resp] round=3 by=A ... Aether Vial ->
  Cosi's Trickster`). Lord also blocks Grim Lavamancer.
Same mana. NEW's instant-speed Vial is the textbook play. Mistbinder simply moves to r3 (with Pearl Trident off the
Vial). The vote changed the pick in both versions (`seed=9500081 T2 pick=1 changed=1`, cands 14 OLD vs 10 NEW).

#### 2. Decisive divergence (B r3, steps 33-39 NEW)
Burn (2 Mountains, Swiftspear, Lavamancer; hand Bolt, Chain, Fireblast, Chandra; A at **15** after the suspended
Rift Bolt) casts Bolt, Chain and Fireblast (sacrificing both Mountains) to A's face, **all pre-combat**. It then
attacks with Swiftspear (4/5 from three prowess triggers) AND Grim Lavamancer (1/1) into an untapped Lord of Atlantis.
A flashes Trickster in to block Swiftspear, and Lord blocks and kills Lavamancer. A ends at 5.
OLD's Burn: Bolt + Chain, attack with Swiftspear only (into two untapped 2/2s, no block), Fireblast post-combat;
A ends at 1.

The NEW search records (step 33, all 8 worlds, `[nc-k] seed=9510081 T3 agree0=8 cands=1`):
`chose ... Lightning Bolt>face + Fireblast>face + Chain Lightning>face (win T3)` / `pass 1 scored no root option
itself: answered from its line memo or a this-turn kill on the first option`.
Arithmetic: 3+3+4 burn + Swiftspear 4 + Lavamancer 1 = **15 = exactly A's life, ONLY if both attackers go
unblocked**. Lavamancer cannot be activated because no R is left after Fireblast. A's Lord of Atlantis was
untapped and visible (board at step 32). So the "this-turn kill" counted damage through a visible untapped blocker.

#### 3. Verdict
- **Merfolk (A): likely improvement.** Holding Vial to make an ambush blocker against burn saved 4 life at the same
  win turn, and a human would endorse it.
- **Burn (B):** the all-in with a phantom lethal threw away Lavamancer and committed Fireblast (both lands) before
  blocks were known. It is a regression-shaped decision (the game was lost either way), and it rests on a suspected
  bug, not on variance (8/8 worlds agree).

#### 4. Mechanism
A side: W3-HOLD / reaction windows (instant-speed Vial in after-attackers). B side: the full-line "this-turn kill"
short-circuit (no root option scored; committed at pass 1).

#### 5. Suspected bug (flag, prominent)
**"This-turn kill" short-circuit ignores the opponent's untapped blocker** (NEW step 33, B T3). The plan is lethal
only if Swiftspear and Lavamancer both connect, and Lord of Atlantis (2/2, untapped) is on A's battlefield. This may
be a goldfish ("passive opponent never blocks") assumption leaking into the duel kill check, or the memo answering
from a line that assumed no blockers. OLD did not reach this position, so it is unknown whether this is new.
**Replay:** NEW CEN__Merfolk__MBurn__00, B's T3 main-1 decision (step 33). Trace the this-turn-kill / line-memo
path and check whether opposing blockers are considered.

### CEN__Merfolk__MBurn__01

Side A = Merfolk, B = Mono Burn (mulliganed to 3, one Mountain all game). A wins r6 in both, at 9 life in both.

#### 1. First divergence (step 13, r1, B's main 1)
B: Mountain; hand Bolt, Swiftspear, Rift Bolt. A has Kumena's Speaker.
- OLD: Bolts the Speaker on T1, suspends Rift Bolt T2 (invisible in the trace, see below), casts Swiftspear T3.
- NEW: Swiftspear T1 and attacks for 1, Bolts the Speaker on T2 (and attacks for 2 with prowess).
Both use the one Mountain every turn and spend the same cards on the same targets. NEW gets a little extra
Swiftspear damage (B dealt the same total: A ends at 9 in both). Merfolk's sequencing then shifts (Pearl Trident r2 /
Mistbinder r3 / Silvergill r4 in NEW, vs Silvergill r2 / Pearl Trident r3 / Mistbinder r4 in OLD), with the same
creatures and the same win turn.

#### 2. Decisive divergence
None. The game is a consistent reordering, and outcome, life totals and win turn are equal.

#### 3. Verdict
**Neutral.** With hidden information, T1 Swiftspear (haste damage, Bolt kept for a better target or for instant
speed) is at least as good as Bolting a 1/1 on sight.

#### 4. Mechanism
`[nc-k] seed=9510082 T1`: OLD agree0=6 proposed=2 cands=5 pick=0 changed=1; NEW agree0=7 proposed=1 cands=4
pick=0 changed=1 lone=1. The world sample/vote differed (NC variance) and picked a different first play.

#### 5. Flags
None new. (Same trace gap as MBurn__Merfolk__01: OLD's Rift Bolt suspend at r2 is not logged and the card is in no
zone until it resolves, steps 24-25 OLD.)

### CEN__Merfolk__Stompy__00

Side A = Merfolk, B = Stompy. The plays are identical apart from the land sequence, and A wins r6 in both.

#### 1. First (and only) divergence (step 67, r5, A's land drop)
Hand lands: Island, Waterlogged Grove, Unclaimed Territory. Spells cast: Silvergill Adept {1}{U}, Hexcatcher
{1}{U}, Aether Vial {1}. No green is needed.
- OLD: plays Island (painless). r6: Grove, then sacrifices a Grove to draw.
- NEW: plays Waterlogged Grove (every tap costs 1 life, per cards.json `tap_self_damage: 1`, no {C} mode).
  r6: Territory, then sacrifices a Grove to draw.
NEW takes 1 extra life of pain (A ends at 10 vs 11). Nothing else changes.

#### 2. Decisive divergence
None. Same board and same win turn.

#### 3. Verdict
**Neutral (trivially worse, 1 life).** A human plays the basic Island when the Grove's colours are not needed this
turn. (Keeping the Grove in hand has no downside here: OLD still had two Groves on the battlefield for the
sac-draw.)

#### 4. Mechanism
`[nc-k] seed=9500041 T5` is byte-identical in OLD and NEW (agree0=6 proposed=1 cands=2 dropped=1 pick=0 changed=1
lone=1, extra_units=406). The base-world record in both picks "land=Waterlogged Grove: Silvergill + Hexcatcher"
(v=700, tied with the Island and Territory variants). The actual land was settled afterwards among tied land
variants (the d2 per-land records at the end of the step's `why` list). OLD ended on Island, NEW on Grove. So it is
a tie-break among equal-valued land variants, and **no pain cost enters the tie-break** in either version.
Low-importance, but a cheap improvement: break land ties by painlessness.

#### 5. Flags
None. Optional replay: NEW step 67, to see where the land among tied variants is picked.

### CEN__Merfolk__Stompy__01

Side A = Merfolk, B = Stompy. A wins r5 in both.

#### 1. First divergence (step 8, r1, B's land/1-drop)
B hand: Forest, Turntimber Symbiosis (MDFC: land back face, pay 3 life or it enters tapped), Fyndhorn Elves, Elvish
Mystic, ...
- OLD: Turntimber, Serpentine Wood untapped (pays 3 life, B 20 -> 17) + Fyndhorn Elves.
- NEW: Forest + Elvish Mystic. Turntimber comes down in r2 without paying life (B life only drops from A's attack).
A human plays the basic Forest on T1. Paying 3 life for an untapped land you could replace with a basic is a pure
loss, especially against an aggro deck. **NEW is better here.**

Mechanism: `[nc-k] seed=9500042 T1`: OLD agree0=5 cands=5 pick=0 changed=1 lone=1; NEW agree0=5 cands=5 pick=4
changed=1 lone=1. The root lists all four "land x dork" combinations tied at v=400, with **Turntimber-pay-3 ranked
first**. The vote landed on a different tied candidate, which is **variance**. Underlying issue in both versions:
the T1 valuation does not price the 3 life, so the pay-life MDFC ties with a basic.

#### 2. Later divergence (A r3, step ~39 NEW)
NEW Merfolk casts Tide Shaper main and holds Hexcatcher, flashing it at B's end step (`[duel-resp] round=3 by=A window
end-step: Vodalian Hexcatcher (flash)`). OLD cast both at main. That is equivalent or slightly better (attack for 5
unblocked vs 3 with a block, and counter mana stays up through B's turn). B's r4 desperation attack with two mana
dorks (B at 5, facing lethal) is irrelevant.

#### 3. Verdict
**Neutral to likely improvement.** Same winner and turn. Stompy saves 3 life (by vote variance, not by a fixed
valuation) and Merfolk uses an end-step flash.

#### 4. Flags
- (Both versions, minor) T1 root ties "Turntimber untapped (pay 3 life) + dork" with "Forest + dork" at v=400, and
  lists the pay-life option first. A no-win tiebreak (or land-tie rule) that prefers the painless land would make
  this deterministic.

### CEN__Stompy__Cyclone__00

Side A = Stompy Surprise (seed 9500051), side B = Unpredictable Cyclone (seed 9510051). A's game is identical in both:
Worldly Tutor (revealed Craterhoof) r2, Natural Order -> Craterhoof (+ Ghalta from its ETB chain) r3 for 7, lethal r4.
B cannot reach a winning line by its r4 in either version.

#### 1. First divergence (the only meaningful one)
- Round 3, B main 1 (step 35). B at 16, lands Steam Vents, Myriad Landscape, Island (just played). Hand: Brainstorm,
  Brainsurge, Street Wraith, Unpredictable Cyclone. No other land in hand.
- OLD: cracks Myriad Landscape ({2}, tap, sacrifice) for two basic Islands tapped -> 4 lands. r4: Brainstorm +
  Myriad Landscape land drop + Brainsurge (4 mana), no combo piece found (it put back Remand + Cyclone twice).
- NEW: does nothing main phase; at A's end step casts Brainstorm (step 43, `window end-step: Brainstorm`). r4: no land
  to play (3 lands), Brainsurge drew Seething Song x2, Myriad Landscape, Emrakul; put back **Myriad Landscape** + Emrakul,
  leaving it without a land drop.
- Either way A's Craterhoof + Ghalta kill on r4 (17 vs 9 life, B has no blockers).

#### 2. Verdict: neutral (result); slight regression in B's r3 play, one sample
For a deck whose payoff costs 5 (Cyclone) and whose engine is Seething Song or 5 lands, the Myriad crack is the
natural strong-human play on r3: it permanently adds a land and keeps Brainstorm in hand. NEW's end-step Brainstorm
spends the same mana on cards instead of mana and left B on 3 lands with no land drop on r4. If B had lived, OLD's
board was the better launch pad. Neither line changes the result. Variance: the vote was close in both versions.

#### 3. Mechanism
- Both base worlds proposed `land=Island: Brainsurge (win T5)`. Both K-votes overrode it:
  OLD `[nc-k] seed=9510051 T3 agree0=5 proposed=2 cands=9 rounds=2 pick=1 changed=1` -> Myriad Landscape(x1);
  NEW `agree0=6 proposed=2 cands=9 rounds=1 pick=6 changed=1` -> `land=Island:` (idle), which W3-HOLD then cashed as
  the end-step Brainstorm. The idle line is now worth more because the engine plays the instant in A's end step.
  Plausible areas: W3-HOLD (hold-now reaction search) + NC-K scoring of the hold line against the ramp line.
- Worth a look: the hold line's value comes from an end-step Brainstorm (cards) and is being compared with a
  permanent land (mana). In a 5-mana combo deck the land is usually worth more. If NC-K/hold scoring rates "hold" above
  ramp systematically, it would slow Cyclone's goldfish clock. That is a hypothesis from one game. The other Cyclone
  games (CEN__Cyclone__MBurn__00 r3, CEN__Cyclone__Stompy__00 r2) show hold-type choices that were fine or good.

#### 4. Bugs / flags
- No illegal play.
- Flag (pre-existing type, no-win plateau): NEW r4 step 54. Brainsurge put back Myriad Landscape (B's only land, land
  drop unused) + Emrakul. Playing the Myriad and putting back two spells is better for any future turn. B was dead
  on board, every line `no win`. OLD shows the same plateau shape at its r4 (put back Remand + Cyclone, redrew both with
  Brainsurge, put them back again).

#### Suggested replay
Optional, if the parent wants to test the "hold beats ramp" hypothesis: NEW binary, seed 9510051 gi 7050, round 3
B main 1 with the NC-K candidate scores printed (cands=9). Compare the score of `land=Island:` (hold) against
`land=Island: Myriad Landscape(x1)`.

### CEN__Stompy__Cyclone__01

Side A = Stompy Surprise (seed 9500052), side B = Unpredictable Cyclone (seed 9510052). A's draws are the same in
both: Mystic, Priest, Worldly Tutor (revealed Ghalta), second Priest; big mana by r4; kills on r5 both times.

#### 1. First divergence
- Round 2, B main 1 (step 23). B at 18 with Steam Vents; hand Brainstorm, Emrakul, Island, Myriad Landscape, Remand x2,
  Scalding Tarn.
- OLD: Myriad Landscape (tapped), Brainstorm off Steam Vents (drew Brainsurge, Watery Grave, Emrakul; put back
  Emrakul x2). Scalding Tarn stays in hand to shuffle the put-back away later. B stays at 18.
- NEW: Scalding Tarn first (fetches a tapped land, 1 life), Brainstorm (drew Curator, Street Wraith, Mountain), put back
  **Remand + Emrakul**, then **cycled Street Wraith (2 life) to draw the Remand back**. B at 15.
- Judgement: NEW is worse. It cracked the fetch BEFORE Brainstorm, so it lost the shuffle. It paid 3 life where OLD
  paid none. It also played the dominated put-back-then-redraw pattern again: putting back the Wraith instead gives the
  same hand for 2 less life. This is the same pre-existing weakness flagged in CEN__Cyclone__MBurn__01 and
  CEN__Cyclone__Stompy__01 (OLD does it too).

#### 2. Decisive divergence (for B's life total; not for the result)
- Round 4, A main 1. In both versions A's search reports a this-turn kill found on the first option
  (`passes: 1=d1/no-leaf/0 opts/win T4*`, "answered from its line memo or a this-turn kill on the first option"), and
  in both it ignores that B holds up Remand mana.
  - OLD plan: `Ghalta, Stampede Tyrant + Llanowar Elves`. A cast Llanowar first; **B Remanded Llanowar Elves**
    (step 45, `options=1 leaves=2`), was then out of Remand mana, and Ghalta resolved, dropping Craterhoof. 12 damage, B
    at 4. That Remand is a clear blunder: B held two Remands, Ghalta was public (Worldly Tutor), and it countered a
    1-mana elf.
  - NEW plan: `Craterhoof Behemoth` hard-cast first. **B Remanded Craterhoof** (step 48, `options=1 leaves=16`), the
    right target. A attacked with Mystic only. B at 12.
- r5 in both: A recasts and kills (NEW: Llanowar + Ghalta -> Craterhoof from Ghalta's ETB, 22 damage).
- NEW r4 B (steps 55-57): at 12 life, with Ghalta (Worldly Tutor reveal) and Craterhoof (Remanded) both KNOWN in A's
  hand, B tapped out for Curator of Mysteries with a Remand in hand. Holding Remand for Ghalta leaves A unable to also
  pay 8 for Craterhoof that turn, which buys a turn. All 8 records are `chose no cast (no win)`: the no-win plateau
  again, with no preference for surviving longer.

#### 3. Verdict: neutral
Same winner, same round. B's r2 got worse (3 life, lost shuffle, lost a combo enabler); B's r4 response got better
(countered the threat, not the elf). The r4 comparison is not like-for-like because A's cast order changed. Whether NEW's
response search would still Remand a Llanowar Elves cast first cannot be read from this game. A's r4 plan in both
versions is a first-found kill that does not consider the opponent's open counter mana. A strong human facing UU open
would bait with the less important threat first. One sample.

#### 4. Mechanism
- r2 B: OLD decided through the main-1 `[search] B T2 main1 d6: pass 1, 14 scored; chose spells[Brainstorm]`, with no
  vote (`[nc-k] T2 agree0=8 proposed=0`). NEW decided through the full-line search. Every line there was `no win` with
  `land=Myriad Landscape: Brainstorm` listed first, but the K-vote overrode it: `[nc-k] seed=9510052 T2 agree0=5
  proposed=3 cands=4 pick=2 changed=1` -> Scalding Tarn first. Code area: NC-K vote on a no-win tie. The vote picked a
  life-costlier land among lines the search scored as equal.
- r4 A: first-found this-turn kill from the line memo; a different kill line surfaced first. B's after-cast window
  evaluation grew from `leaves=2` to `leaves=16` (W3 reaction-window changes), which may also be why NEW would target
  better, but this game cannot isolate that.

#### 5. Bugs / flags
- No illegal play.
- Flag (pre-existing): A's "this-turn kill on the first option" short-circuit (both versions) does not test the kill
  against the opponent's visible open mana and known counter-capable deck. In a duel with a Remand deck that is a real
  hole. Here it cost A nothing.
- Flag (pre-existing): the put-back-then-redraw cycle (step 28-30) and the tap-out-under-known-lethal (step 57), both
  no-win-plateau symptoms.

#### Suggested replay
Optional: NEW binary, seed 9510052 gi 7051, a reaction-window probe for B at A's r4 if A casts Llanowar Elves first
(the OLD sequence). Does NEW still Remand the elf? That isolates whether the W3 response-window change fixed the
OLD target blunder.

### CEN__Stompy__EE__01

#### First divergence
- `firstdiv` flags step 46 (Craterhoof's damage 12 vs 10), but the real fork is at step 43: R4, A (Stompy) turn 4,
  MAIN_1, Natural Order (sac Llanowar Elves) -> Ghalta, whose ETB puts Terastodon, Worldspine Wurm and Craterhoof
  from hand. The fork is Terastodon's ETB target set (searched axis: opposing set S plus own count K, |S|+K <= 3).
  - OLD: `TD700025#K2`: B's Oblivion Ring (Elvish Mystic returns; B gets 1 Elephant) and two of A's own Forests
    (A gets 2 Elephants). Craterhoof (haste) swings alone as 12/12: B to 4.
  - NEW: `TD700025,700008,700017#K0`: B's Oblivion Ring, Enchantress's Presence and a Forest (B gets 3 Elephants).
    Craterhoof swings as 10/10: B to 6. B is left on Plains + Temple Garden/Wild Growth, plus its next land drop.
- R5: both swing for lethal with trample (OLD 48, NEW 71 after a second Natural Order into another Craterhoof). B's
  hand in both was all lands.

#### Verdict
Neutral. OLD maximises damage now (B to 4, more A bodies for the follow-up, only one blocker for B). NEW removes EE's
card engine (Presence) and a mana source (holds B nearer 4 mana, i.e. Parallax Wave range), at the price of 3 Elephant
blockers. Against Craterhoof's trample those blockers barely matter. A strong human could pick either; most would
probably prefer OLD's self-Elephant line for a bigger, safer swing, but nothing in the game turned on it. One decision.

#### Mechanism
A's `[nc-k] seed=9510002 T4`: OLD `agree0=6 proposed=2 cands=42 rounds=5 pick=1 changed=1`; NEW `agree0=8 proposed=1
cands=1`. In NEW every world's full-line search chose the same Terastodon set (`8 chose ...@TD700025,700008,700017#K0
(win T5)`), and the NEW records are far fewer (one per world) than OLD's broad spread of tied `win T5` variants. So the
change is in how the Terastodon/opposing-ETB target variants rank or tie-break in the full-line search (both versions
fan them; NEW settles on the all-opposing set), plus opponent-forecast changes on the branch. Not a world-sample
effect: all 8 worlds agree.

#### Bugs
None seen.

### CEN__Stompy__Merfolk__01

Side A = Stompy, B = Merfolk. B wins r6 in both, with nearly equal life (2 vs 3).

#### 1. First divergence (step 40, r3, B's main 1)
B: 3 lands (Grove, Botanical Sanctum, Grove); hand 2x Silvergill Adept, Tide Shaper, Vodalian Hexcatcher, Trickster.
Mistbinder had just died blocking Archdruid.
- OLD: Silvergill Adept (draws Aether Vial) + Tide Shaper, all at main.
- NEW: Tide Shaper only, holding 2 mana. At A's r4 attack it flashes Hexcatcher in (`[duel-resp] round=4 by=B window
  after-attackers: Vodalian Hexcatcher (flash)`) and blocks Elvish Mystic. OLD blocked Mystic with Silvergill.
Same mana spent across the turn cycle. OLD gets the Silvergill card one turn earlier; NEW gets an ambush blocker and
keeps the Hexcatcher counter available during A's turn. Both trade one creature for the same dork.

Mechanism: `[nc-k] seed=9510042 T3`: OLD agree0=2 pick=0 changed=1 (then a lone re-vote after the Silvergill draw);
NEW agree0=1 proposed=2 cands=10 pick=1 changed=1. The root lists "Silvergill + Tide Shaper" and "Silvergill +
Trickster" at v=900 in both versions, and the vote moved NEW to a v=600-ranked hold line. That is the vote plus the
NEW hold/reaction search (W3-HOLD) giving the held Hexcatcher value.

#### 2. Decisive divergence
None. The game reconverges in substance: same creatures deployed by r5, same r6 alpha strike, same win turn.

#### 3. Verdict
**Neutral.** Both lines are reasonable for a strong human. Delaying the Silvergill draw is a small cost, and the
instant-speed blocker plus the counter threat is a small gain.

#### 4. Flags
None.
