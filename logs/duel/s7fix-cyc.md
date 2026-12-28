# s7fix-cyc: Unpredictable Cyclone's play, and the vote-scoring mismatch (set7 review fixes)

Agent: s7fix-cyc, 2026-12-28. Branch `wip/s7fix-cyc` off `origin/wip/duel-fetchfix` 4ed09bb76 (int12a). This work was
inference only: no build, no engine run, no unit-test run. `g++ -fsyntax-only` passed on every changed source (the
ctl-int11 build flags). Reviews: `logs/duel/set7-review/Cyclone-{Merfolk,MBurn,Stompy}.md`. Traces:
`build/scratch/duel/set7/trace`.

| item | verdict | change | kind / default |
|---|---|---|---|
| 1 Ponder over "v=300" Brainstorm | mechanism found; the tie rule fixed; the display fixed | `WaveTie.h`, TurnSolver waves, DuelRunner `<= chosen` | tie-order correctness fix, `MTG_WAVE_MEASURED_TIE` default ON |
| 2 Wraith put back on top of a same-turn walk | the put-back IS searched against the walk; one sample had no power | `nck::PickOverSamples`, `AIEngine::BlindChooseDrawSpell` | win-probability decision rule, `MTG_DUEL_CHOOSER_K` default ON |
| 3 draw instants only in main phase | NOT a missing offer; an own-turn search model gap | none (design doc) | deferred |
| 4 cycle-now vs next turn tie | forecast cannot remove a permanent added this turn | none (design doc) | deferred; theme 1 meanwhile |
| 5 cycling the only Cyclone | data for the USER question | none (USER-owned rule) | - |

Deferred design: `docs/design/duel-own-turn-search-gaps-eot-and-added-permanents.md` (items 3 and 4).

---

## Item 1. S7__Cyclone__Merfolk__02 seq 63: the record "rated Brainstorm v=300 over Ponder v=100" but Ponder was cast

**Which decision played.** Cyclone (A, 4 life) at T5 main 1. Every NC-K world's full-line search found no winning
line, and `[nc-k] ... proposed=0 cands=0` (batch.err line 728). So there was no vote. The note reads "the play falls to
the no-win choice": `AIEngine::TakeTurn`'s no-commit fallback, `TurnSolver::SolveWithLookahead` on sample 0's blind
view (AIEngine.cpp, "FALLBACK lookahead"). `MTG_DUEL_WINPROB` was off in set7 (no `[wp-k]` line; one budgeted
`[search]` record), so the fallback ran on ONE sample. Its record is the `[search] A T5 main1 d6: pass 5, 2 scored;
chose spells[Ponder] (no win)` line.

**Why Ponder, not Brainstorm.**
1. `v` is not a score. It is `Plan::value`, the enumeration's static value and the last tie key (RootTrace.h
   `Cand::value`). Both candidates scored `no win`, and neither had a graded leaf (no `leaf=` on either line).
2. Brainstorm is marked `(wave)`: a deferred breakpoint-wave variant (which draw spell to cast first is a breakpoint
   slot; Ponder is its wave-0 rank). A wave variant replaced the best ONLY on a strictly earlier win turn
   (TurnSolver.cpp, the bp wave phase and `score_gw`: `if (pass_has_best && win_turn >= pass_best_win) continue;`).
   On the no-win plateau every candidate has the same win turn, so a wave variant could never be picked, whatever it
   measured. The pick between Ponder and Brainstorm was the slot's rank order.
3. The waves also never measured a variant's graded leaf (`rc.tb = kInvalid`), never applied OWN DEATH RANKS LAST
   (a wave variant that lives could not displace a base that dies on the opponent's turn), and were never recorded
   into the `MTG_DUEL_WINPROB` plateau sink (`wp_pass` only took main-loop candidates). So the K-sample
   win-probability fallback could not see Brainstorm either.
4. The replay printer sorts by (win, leaf, value), so the higher static value printed first. The README already said
   `chose` is authoritative, but nothing marked the entry, and the review read the order as a preference.

**Is the Brainstorm, Emrakul on top, Song, Cyclone, Wraith walk line reachable?** Yes, in a world whose sampled top 3
holds a Seething Song:
- the put-back is searched (`Plan::putback_choice`, every ordered pair, not width-capped);
- the put-back cards become KNOWN library positions (`Library::insert` marks them, and `BlindUnknownOrder` keeps
  them), so a blind world sees Emrakul on top;
- the Cyclone walk and its free cast are modelled at every cycle site, with take or decline searched;
- Emrakul's extra turn is a turn of the same round.

In the real game, a cast Brainstorm's put-back is re-chosen after the real draw by `BlindChooseDrawSpell` (item 2).
That chooser would have seen Song in hand and Emrakul putting itself on top, a deterministic win. With about 13% per
world to hold a Song in the top 3, about 33% of 8-world draws hold none. All 8 worlds reporting no win is consistent
with that; I could not confirm it without a run. The line is not "dominant without hidden information". Ponder sees
the same 3 cards and adds a shuffle-and-draw (about 17% vs 13% to find Song). Brainstorm's edge is the guaranteed
Emrakul hit. This is a win-probability question across samples, which is what the fallback did not ask.

**Fix (play change, sound tie-order fix, `MTG_WAVE_MEASURED_TIE` default ON, `=0` restores the old rule byte for
byte):**
- `src/ai/WaveTie.h` (new, pure): `wavetie::Takes`. A wave variant takes the best on a strictly earlier win turn.
  On an equal win turn it takes only by a strictly better MEASURED key, in the main loop's order: own death ranks
  last, then the graded leaf where both are graded. It never takes on `plan.value`, and never for the variants the
  main loop forbids a tie (FB banked-hold flip, Soulstoke-hold twin). Every variant it takes is strictly better, so
  stopping mid-wave stays safe.
- TurnSolver.cpp, both SolveWithLookahead wave sites (the bp continuation waves and the group-wave tranches):
  - each variant's leaf key (`t_tb` / `t_life` / `t_inf`) is measured;
  - the replay record carries its `tb`;
  - an accepted variant updates `pass_best_tb/life/inf` (before this they stayed the displaced candidate's, so
    `g_solve_committed_tb` was stale);
  - under the `MTG_DUEL_WINPROB` plateau sink, wave variants run to their natural end (no cutoff or tie skip, as
    the main loop does) and are recorded in `wp_pass`, deaths on the first notional turn included. The K-sample
    win% fallback now sees them.
- `src/duel/DuelRunner.cpp` `DrainSearch` (log only): the committed entry reads `<= chosen`.
  `tools/replay/README.md` says `v` is the static value and states the measured-tie rule.

**What changes at seq 63.** With set7's flags (win% fallback off), nothing: neither line had a measured key, so the
equal no-win tie stays with the wave-0 rank (Ponder). The record marks it `<= chosen`. With `MTG_DUEL_WINPROB=1` (the
USER-owned theme-1 lever), Brainstorm is now a candidate on every sample. It is picked if its mean win probability
over the 8 samples beats Ponder's.

**Repro the build must confirm.** `a_seed 10210073 b_seed 10200073 gi 9772`, job S7__Cyclone__Merfolk__02 (manifest
row in `build/scratch/duel/set7/manifest.json`), A's T5 main 1 (seq 63):
- (a) default flags: the `[search]` record shows `spells[Ponder]  <= chosen`, and the game is byte-identical to set7
  unless a wave variant somewhere measured a strictly better key. Diff the digests: any moved game should trace to a
  `(wave)` line that now wins on `leaf=` or own death;
- (b) `MTG_DUEL_WINPROB=1`: `MTG_DUEL_WINPROB_TRACE=1` prints `[wp-k] rec` lines that include `spells[Brainstorm]`
  on k = 0..7. Report which key is played;
- (c) `MTG_WAVE_MEASURED_TIE=0` reproduces (a) byte for byte without the marker change (the marker is log-only).

Unit tests: `test/unit/test_duel_nck.cpp` "wave measured ties: ..." (wavetie::Takes).

---

## Item 2. S7__MBurn__Cyclone__00 seq 44: Brainstorm put Street Wraith on top right before a same-turn Cyclone walk

**Is the put-back searched against the walk?** Yes. Under the blind (non-clairvoyant) search, the put-back is
re-decided at the REAL resolution, after the draw, by `AIEngine::BlindChooseDrawSpell` (EffectHandler.cpp
`ResolveDrawSpell`, "THE BLIND RESOLUTION CHOOSER"). For each candidate pair it resolves the Brainstorm on a blind copy
with the pair pinned, blinds the rest again (the two put-back cards stay KNOWN on top), and values the copy with the
executor's own full-line search (`BlindValueFrom`). That search sees the walk: Cyclone, then cycling the other Wraith,
walks into the known top card.

**Why it still chose Wraith on top.** It valued every candidate on ONE blind sample, by win turn alone, with exact ties
to candidate 0. Candidate 0 is the provider's put-back order (the deck's cleanup shed order, which shed Wraith +
Deluge). On that one sample, "Deluge + Landscape on top" (the walk hits the sampled next creature: Eldrazi x5 vs
Curator x3 left) tied "Wraith on top". Either the sample's next creature was a Curator (both no win), or both reached
the same round. An Emrakul hit on T4 kills in round 5 because the extra turn is the same round, and a later lucky walk
can also land in round 5. So the tie went to the default. The comparison was blind to the walk's ODDS, not to the walk.

**Fix (play change: the USER's win-probability objective for a resolution choice, `MTG_DUEL_CHOOSER_K` default ON,
`=0` = the single sample):**
- `src/ai/NcK.h` `nck::PickOverSamples` (pure). Every candidate is scored on the same K samples, and the pick is Pick's
  order: samples won, then the sum of win turns, exact ties to the lower index (the provider's default). The sound
  bound (`CannotBeat`) skips a candidate's remaining samples once it cannot beat the leader; it never changes the
  pick (property-tested against `Pick` on 4000 random tables). K = 1 is the old rule exactly.
- `AIEngine::BlindChooseDrawSpell`: K = `nck::t_k` (a duel side's real turn: 8 in set7; 1 everywhere else, so goldfish
  and forecast threads are byte-identical). Sample k uses the vote's key mix for our unseen library, the other side's
  determinisation k (`nck::InstallSample(k)`, with sample 0 re-installed after each score) and the W3-LDF view hook.
  The same code serves Ponder's disposition (the same chooser).
- Cost: up to K x (candidates) full-line searches per real Brainstorm, Brainsurge or Ponder resolution in a duel
  (here about 31 pairs x 8 at the 20 ms decision budget, less after the bound). That is a finite-budget re-pricing
  question for the parent if it shows in wall.

**Related ORDER lever (not changed, USER-owned):** `MTG_CYCLONE_PUTBACK_RULE` (default OFF pending the USER, ledger
Q33) makes the go-off-scored put-back rank 0, so even a tie would not default to the shed order.

**Repro.** S7__MBurn__Cyclone__00 (`a_seed`/`b_seed` and gi 9790 from the manifest), Cyclone = side B, T4 main 1
(seq 40-48). With `MTG_BLIND_TRACE=1` (blindsearch::TraceOn), the `[blind-choose] ... Brainstorm count=..
K=8 pick=..` line must show a pick that does not put a creature on top. The walk (seq 47) must then reveal a card
other than the Street Wraith. Compare against `MTG_DUEL_CHOOSER_K=0` (the set7 choice).

Unit tests: `test/unit/test_duel_nck.cpp` "duel NC K: a resolution choice is picked on K samples by win probability,
candidate 0 keeping exact ties" (the seq-44 shape, K = 1 identity, the v00 reuse, and a 4000-table property test that
the bound never changes Pick's answer).

---

## Item 3. Brainstorm / Brainsurge only in Cyclone's own main phase, never at the opponent's end step

**Not a missing offer.** The own-instant end-step window (`src/ai/duel/OwnInstantWindow.inc`, `EotKindOf` `Draw` row)
offers both whenever they are affordable:
- S7__Cyclone__Stompy__01 seq 21 and S7__EE__Cyclone__00 seq 22: `window end-step: Brainstorm [options=1 ...]`, cast;
- S7__Cyclone__Stompy__00 seq 23: offered, scored equal to pass (`keys 8/0/8/23/-8000/-96/-50` both), and pass wins
  ties by design.

I scanned all 30 Cyclone games (`build/scratch/s7fix-cyc/eot_scan.py`). At no opponent end step did Cyclone hold
Brainsurge with 3 untapped mana, except MBurn__Cyclone__02 seq 72, where the game ended there. Brainstorm with an
untapped blue source at an opponent's end step occurred only in the cases above.

**The cause** is the own-turn search. Its lookahead has no own-instant window on the opponent's turn (the card
model's goldfish INSTANT TIMING fold: "cast only in a main phase"). So "hold for the end step" scores as "cast next
main", never better than casting now, and the search spends the draw instant in main 1. A fix is a new searched
crossing digit (an end-step own-instant cast) at every crossing site of the search. That is not narrow, so it is
deferred: `docs/design/duel-own-turn-search-gaps-eot-and-added-permanents.md`, Gap A. Main-phase casting stays as it
is; the search would decide.

---

## Item 4. S7__Stompy__Cyclone__00 seq 51-54: cycling the Wraith now vs next turn scored equal

**Does the forecast model Stompy removing the Cyclone? No, and structurally it cannot today.** The other side's
development forecast is played once per determinisation BEFORE Cyclone's turn, against the board Cyclone had then
(batch.err: `[duel-dev] ... round=4 by=B life=11 turns=2 [burn=0 atk=0 perms=6] [burn=0 atk=2 perms=8]`, no `hit=`).
The Unpredictable Cyclone cast this turn is not on that board, so no forecast turn (Force of Vigor, Terastodon,
Natural Order into Terastodon, World War Hulk into Ghalta putting Terastodon) can target it. Every line keeps the engine
through Stompy's turn, so "cycle now" and "cycle next turn" differ only by sample noise. The counterfactual forecasts
(`ForecastAlt`) cover an opposing permanent our line REMOVES, never one we ADD. Not narrow, so it is deferred: the
design doc, Gap B (a lazy "with our addition" counterfactual, gated on the forecast side's deck being able to remove
that type). Until then this is theme 1 (the win-turn / win% plateau).

---

## Item 5. Cycling the ONLY Unpredictable Cyclone frees the Wraith dig (USER-owned rule: data only, no change)

**Mechanism.** The USER cycler rule (`CycloneCyclerRuleApply`, DecisionProviders.cpp, `MTG_CYCLONE_CYCLER_RULE`)
filters only the CREATURE cyclers: Street Wraith ("free") and Curator ("mana").
- A Cyclone's own cycling ({2}) is a noncreature cycler, which the rule leaves alone ("walk to another type"), even
  when it is the only Cyclone.
- With a Cyclone in hand or known on top, it drops the Wraith dig ("I like to keep Street Wraith for Cyclone").
- Once the only Cyclone has been cycled, `cyc_hand` is false and the Wraith dig is admitted in the post-cycle re-solve.

The duel variant (`MTG_DUEL_DELUGE_CYCLE`, CycloneDuel.cpp) re-admits the free cycler only for a known Toxic Deluge on
top.

**Data.**
- **S7__Merfolk__Cyclone__01 seq 23-28** (T2, Cyclone at 20; hand Mountain, Island, Lounge, Cyclone, Tarn,
  Brainsurge x2, Wraith). NC-K vote: cand 1 `{Tarn + crack + 5:Unpredictable Cyclone}` won 3 of 8 worlds (T6, T5,
  T4), and `<pass>` won 1 of 8 (T9). The other cycle-the-Cyclone candidates were dropped by the sound bound.
  Played: Tarn to Blood Crypt untapped (shock) and cycle the only Cyclone. The re-solve then cycled Street Wraith.
  20 to 15 on T2. Each world's restricted search sees its own sampled library, so a dig "finds" what that world holds;
  a 2-world edge decided it.
- **S7__Merfolk__Cyclone__02 seq 52** (T5, 7 life, 4 lands, no land in hand; Cyclone, Emrakul, 3 Wraiths, Remand).
  The menu was `<pass>` or cycling the Cyclone; the Wraith dig was pruned by "keep Wraith for Cyclone". The
  LAST-CYCLER clause did not fire: 3 creature cyclers. `<pass>` won 4 of 8 (T6, T7, T7, T7); the cycle-the-Cyclone key
  was dropped as "not playable on every world" (the rootkey defect fixed on this base, logs/duel/rootkey-unpayable.md
  section 3). A Wraith dig for land 5 (to 5 life) was never offered.
- **S7__Merfolk__Cyclone__02 seq 67** (T6, 5 life). Cycle the only Cyclone won 1 of 8 (T8); `<pass>` was "dropped:
  not playable on every world" (the same since-fixed defect). Played: cycle the Cyclone.

**USER question (default taken: no change; the rule is USER-owned):** should the cycler rule (a) also stop cycling the
LAST Unpredictable Cyclone (in hand, none on the battlefield) except as the desperation line, and (b) admit ONE Street
Wraith dig when a held Cyclone is one mana source short of {3}{R}{R} with no land in hand (G6 seq 52)?

---

## Files

- `src/ai/WaveTie.h` (new): `wavetie::Takes`.
- `src/ai/TurnSolver.cpp`: `WaveMeasuredTieOn`; the `WaveTakes` lambda; both SolveWithLookahead wave sites.
- `src/ai/NcK.h`: `nck::PickOverSamples`.
- `src/ai/AIEngine.cpp`: `BlindChooseDrawSpell`'s K-sample pick.
- `src/duel/DuelRunner.cpp`: `DrainSearch`'s `<= chosen` marker (log only).
- `tools/replay/README.md`: the `[search]` line's `v` and the wave tie rule.
- `test/unit/test_duel_nck.cpp`: two new test cases.
- `docs/design/duel-own-turn-search-gaps-eot-and-added-permanents.md` (new): items 3 and 4, deferred.
