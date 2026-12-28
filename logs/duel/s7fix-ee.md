# set7 review fixes, group `ee` (EE / Midrange Burn items)

Branch `wip/s7fix-ee`, off `origin/wip/ctl-int12` e9626f952 (the combined tree that already folds exec, burn, tera,
cyc, vote, deathrank and the attack-hold prune). Source review: `logs/duel/set7-review/EE-MBurn.md`. Traces are from
the int11g binary. Inference only: the changed files were syntax-checked (`g++ -fsyntax-only`, ctl-int11's compile
flags, `build/scratch/s7fix-ee/syntax.py`). Nothing was built or run. The parent's combined build has to run
`test/unit/test_s7fix_ee.cpp` (new, registered in CMakeLists.txt) and the repros below.

Manifest entries (`build/scratch/duel/set7/manifest.json`): S7__EE__MBurn__00 seed 10200031 gi 9730, __01 10200032 / 9731,
__02 10200033 / 9732; S7__MBurn__EE__00 seed 10210031 gi 9730, __01 10210032 / 9731, __02 10210033 / 9732.

| item | verdict | change | kind / default |
|---|---|---|---|
| 1a Chandra +1 never survives the vote | defect | `nck::RootKey` keys the +1's post-reveal pin as `>@top` (NcK.h `PostRevealLoyaltyPin`) | sound key fix, ON, no flag |
| 1b +1 played on a sampled pin | defect | real resolution re-decides cast-or-decline on the card actually exiled (SpellEffects.h `ResolveChandraExileCast`) | non-clairvoyance fix, ON (blind real turn only) |
| 1c main 2 decided on sample 0 alone | structural gap (duel-nc.md 7.3) | `MTG_NCK_MAIN2` (heurarm NCK_MAIN2): main 2 on K samples via the plateau table | play change + ~K x main-2 CPU; **DEFAULT OFF, USER question** |
| 2 `@burn` after combat | 1c + theme 1 | no separate change | -- |
| 3 Magma Jet scry ties | defect | `BlindChooseOutcome` scores options on K samples (`MTG_DUEL_OUTCOME_K`) | non-clairvoyance fix, ON, `=0` control |
| 4 Wave exiles EE's own Enchanted Evening / blinks itself on the lethal turn | tie-order defect | own-target Wave activation `eval = -1` (TurnSolver CollectActions) | exact-tie order, ON, no flag |
| 5 off-turn fetch offers Temple Garden only | prune premise fails vs a punisher | `RuledFetchPrune` keeps the best basic beside a nonbasic one-target pick while the basics rule is live | prune completeness fix, ON |
| 6 EE skips T1 Wild Growth | vote no-win cells not re-scored | `nck::RescoreTargets` counts only no-win worlds the pick wins | budget re-pricing refinement, ON (under `MTG_NCK_RESCORE_NW`) |
| 7 Wave targets not logged | log gap | ABILITY text names the target (replay-detail logs only; digest unchanged) | log only |
| 8 WAVE_RESERVE_AHEAD, Opalescence over Wave | analysis | none | A/B candidates, OFF |

---

## 1. Burn's main-2 ties: Fireblast on T2 (S7__MBurn__EE__02 seq 24), Chandra -3 over +1 (S7__MBurn__EE__01 seq 101)

**Mechanism.**
- In blind mode TakeTurn keeps ONLY main 1 of the voted line (AIEngine.cpp, "BLIND SEARCH: only THIS phase (a later main
  was planned on a sampled library)", `line.phases.resize(keep)`). Main 2 therefore never pops a committed plan. It
  falls through to the "FALLBACK lookahead": one `SolveWithLookahead` on sample 0's blind view. The K-sample loop
  there runs only under `MTG_DUEL_WINPROB` (default OFF). `docs/design/duel-nc.md` 7.3 records this as deliberate for
  now ("One sample, for now: main 2 ... If K shows a gain, main 2 is the next site").
- Under the 1v1 timing rule (USER X-1, main 1 only when it affects combat) main 2 is where Burn casts most of its burn.
  So Burn's most important decision ran on one sample, while main 1 got the K = 8 vote.
- seq 23-24: main 1's vote played `{land=Mountain}`, holding everything. Main 2 (`[search] A T2 main2 d5: pass 1, 10
  scored`) had `spells[Fireblast,Skewer]` and `<pass>` both at `win T6`. The pass loop's last key is plan.value, the sum
  of the casts' eval: 700 against -1. So Fireblast was cast off the only two Mountains. This was not caught by the
  int12 tie keys: the vote's dropped / wasted-life keys (`nck::CostTieKey`) exist only in the NC-K vote, and
  `MTG_FS_DROPPED_LOSES_TIE` lives in FSLineWin. This main-2 search reaches neither.
- seq 101 has two defects:
  - **(1a, the vote).** Chandra's +1 (`exile_top_cast_or_damage`) is enumerated per sample with `Action::tutor_target`
    naming that sample's top card's cast option, on the DECLINE variant too (TurnSolver.cpp, the `exile_top_cast_or_damage`
    branch of the loyalty emission: `if (!options.empty()) a.tutor_target = options.front();`). `nck::RootKey`
    appended `">" + tutor_target`, so "Swiftspear + Chandra +1" was a different candidate on each sample whose top
    card differed. That made it absent elsewhere and dropped (`[nc-k] T6 cands=100 ... dropped=93`). The main-1 worlds
    that proposed the +1 (each `win T6` on its own top card) could never be played. The +1 is a post-reveal choice,
    just like a Ponder keep (which the key already leaves out).
  - **(1c, main 2).** The one-sample main 2 (`pass 4, 2 scored`, both `(no cast)` at win T7) saw a +1 that does not win
    on ITS top card. So -3 and +1 tied, and -3 came first.
- **(1b).** Even when the +1 is played, the executor's cast host (AIEngine.cpp, the `ActivateLoyalty` branch's
  `chandra_cast`) refuses an option whose card is not the card actually exiled
  (`ca.card_name != card.m_name -> false`). The pin named sample 0's top card, so a real Lightning Bolt off the top was
  declined for 2 damage.

**Fixes.**
- **1a, sound key fix (default ON, no flag).** `nck::PostRevealLoyaltyPin` (NcK.h): an ActivateLoyalty whose ability
  effect is `exile_top_cast_or_damage` keys as `>@top` whatever its pin (decline, cast, or no castable top). Every
  variant stays enumerated and searched inside each sample. The include filter admits them all, so each sample's
  restricted search takes its own best post-reveal choice. The WpTable takes the best record per key per sample. Only
  what the root cannot see is merged.
- **1b, non-clairvoyance fix (default ON).** `ResolveChandraExileCast` (SpellEffects.h): when a blind outcome chooser
  is installed (a duel side's real turn; null in every search, rollout and goldfish) and no human chooser is, the
  cast-or-decline is chosen after the exile on the real card. The options are "decline: 2 damage to each opponent" and
  each payable cast option, valued by `AskBlindOutcome` (`BlindChooseOutcome`, now K-sample, item 3). With no chooser,
  the pin's rule applies as before.
- **1c, lever (DEFAULT OFF, USER question below).** `MTG_NCK_MAIN2` (heurarm `NCK_MAIN2`, appended slot): a blind duel
  side's main 2 runs the plateau table's existing K loop (`nck::WpTable` / `WpPick`) whatever the objective.
  - A win counts 1, so the order is samples won, then the winning samples' mean win turn (the vote's first two keys),
    then a no-win sample's survival value.
  - Without WINPROB an ungraded no-win record (`tb == kInvalid`, WpValue -1) reads as alive at the horizon
    (`kWpNoWinScale`), the `nck::SurvivalTurn` convention. Otherwise WpPick would drop the key.
  - Every sample-0 candidate, the idle pass included, is scored on every sample. Cost: about K x the main-2 search.
  - Off: byte-identical.

**Should change:**
- With the default build: seq 97 (main 1) can now play a `Chandra >@top` candidate, and a played +1 casts a castable
  exiled burn spell.
- With `MTG_NCK_MAIN2=1`: seq 24 should hold Fireblast, if the samples that hold win more often (main 1's own vote
  scored `Fireblast + Skewer` no-win on worlds 0, 3 and 5). Seq 101 should compare +1 against -3 over 8 top cards.

**Repros (combined build):**
- `S7__MBurn__EE__01` (seed 10210032, gi 9731), r6 with `MTG_NCK_TRACE=1 MTG_BLIND_TRACE=1`:
  - the T6 `[nc-k]` line has fewer `dropped` (the +1 candidates now key `... 16:Chandra, Torch of Defiance>@top #loy..`);
  - if a +1 resolves, a `[blind-outcome] ... chandra-exile-cast n=.. K=8` line appears.
- `S7__MBurn__EE__02` (seed 10210033, gi 9732), r2 main 2, with and without `MTG_NCK_MAIN2=1` (`MTG_NCK_TRACE=1`): the
  lever arm prints `[wp-k] ... T2 pre=0 K=8` with the Fireblast and `<pass>` rows.

## 2. The `@burn` slot after combat (S7__MBurn__EE__00 seq 46, S7__MBurn__EE__01 seq 45-49, S7__MBurn__EE__02 seq 9)

**Mechanism.** There is no `@burn` scheduling slot. `>@burn/...` is the burn spell's searched target pin (CollectActions'
fixed-burn fan). The cases split into two.
- **seq 46 (Chain in main 2) is item 1c.** Main 1's vote scored `Chain + Lavamancer` (main 1, prowess) against
  `Lavamancer` (Chain left to main 2). They tied on worlds 0-6 and differed on world 7 (T6 against T5: holding Chain for a
  later turn won faster there), so the vote played `{Mountain + Lavamancer}`. Main 2's one sample then cast Chain anyway
  on a win-turn tie (plan.value). With `MTG_NCK_MAIN2=1` main 2 follows the K samples.
- **seq 45-49 (Lavamancer attacked for 1, Chain in main 2) and seq 9 (Swiftspear in main 2) are theme 1.**
  - The line "Chain, then Lavamancer for 2" is findable. A resolved nonpermanent opens a breakpoint when an untapped
    Lavamancer is ours (TurnSolver.cpp `PlanOpensBreakpoint`, bit 9). The continuation's availability key carries the
    graveyard signature (`kActGraveyardDamage`), so the activation with Chain as the second card is offered after Chain.
  - The two lines differ by 1 damage and tie on win turn in every world. The win-turn objective cannot see it. That is
    the `MTG_DUEL_WINPROB` A/B (USER-owned), not a missing option.
  - The attack itself comes from the provider's attack-all exemption, which does not price the activation forgone.
- No change in this group.

## 3. Magma Jet scry ties (S7__EE__MBurn__00 seq 72, S7__MBurn__EE__00 seq 59)

**Mechanism.**
- The real resolution's scry disposition goes to `AIEngine::BlindChooseOutcome`. It values each option on ONE blinded
  sample (in main 1: the full-line hybrid; a no-win line's tie-break is 0 there) and ties to option 0, the resolution's
  own order.
- At seq 72 the four post-reveal records read `no win` for every option, so Mountain stayed on top. Bolt on top wins
  only in samples where EE's play takes it to 3 or below (as EE's own fetch crack did one turn later). One sample cannot
  show that.
- s7fix-cyc's K-sample rule (`MTG_DUEL_CHOOSER_K`) covered only `BlindChooseDrawSpell` (Brainstorm / Ponder), not this
  chooser.

**Fix (non-clairvoyance fix, `MTG_DUEL_OUTCOME_K`, DEFAULT ON, `=0` = the single sample).** On a duel side's real turn
(`blindsearch::On()`, `nck::t_k > 1`) every option is valued on the same K joint samples:
- sample k's own-library key is `Mix(key, 0x4B53414D50 + k)`, with `nck::InstallSample(k)` and `t_view_sample`, as the
  vote and the draw chooser use;
- the pick is `nck::Pick`: samples won, then summed win turn, then the later death on samples not won (`SurvivalTurn`;
  an option that kills us = 0), then sample 0's graded tie-break as a rank (the old rule's last key), then option 0.

K = 1 (goldfish, forecast threads, the duel hidden-hand discard pick, which sets `t_nowin_tiebreak` and stays one-sample
on the revealed hand) is byte-identical. Cost: K x the per-option search for these resolutions (scry, surveil,
look-take, looked-at land, the Chandra +1).

**Repro:** `S7__EE__MBurn__00` (seed 10200031, gi 9730), r5 B's main 1, with `MTG_BLIND_TRACE=1`: a
`[blind-outcome] ... n=4 K=8` line. Bolt on top if any sample's EE line takes EE into Bolt range. `S7__MBurn__EE__00`
r4 the same.

## 4. Parallax Wave on EE's own permanents on the lethal turn (S7__EE__MBurn__01 seq 97-98, S7__EE__MBurn__00 seq 102)

**Mechanism.**
- At seq 97-98 all 8 worlds proposed `{30:Parallax Wave #am45 #victim4 #sacsrc33}`, which exiles card #4, EE's own
  Enchanted Evening, after a self-blink. Each said "pass 1 scored no root option itself: answered from ... a this-turn
  kill on the first option". FSLineWin returns at the FIRST plan in move order that kills this turn.
- Every Wave target's action had `eval = 0`, so a plan with an own-target activation tied the idle pass on value. Move
  order (`MoveOrderLess`: lethal, ..., value, then enumeration order) let it come first.
- set6's `MTG_EE_SELF_HARM_BACK` (ON) moves own-target Wave plans behind the idle pass, but it deliberately excludes the
  Wave itself, Enchanted Evening, Opalescence, Sterling Grove and Oblivion Ring (blinks with a purpose). Both cases here
  were in that excluded set.
- The cost: the self-blinked Wave re-enters summoning-sick under Opalescence and leaves the attack (USER 12-24: the
  animated Wave attacks every turn), and 11 damage became exactly 7.

**Fix (exact-tie order, DEFAULT ON, no flag; the burn group's own-side pin precedent).** In CollectActions' Wave
emission, a target we control (the Wave itself included) gets `eval = -1`.
- It loses an EXACT tie (move order and plan.value) to not activating.
- Wherever it changes the win turn (the loop's self-exile, a Sterling Grove exiled to unshroud the Wave, S7__MBurn__EE__01
  seq 85) it is still played.
- Every target stays offered (the small-set decks keep self-target lines, USER 12-28). The loop-sweep action keeps 0.
- Side effect: the beyond-horizon greedy (max total_eval) no longer activates the Wave on our own permanents.

**Repro:** `S7__EE__MBurn__01` (seed 10200032, gi 9731), r6 A's main 1: no Wave activation on #4 or on the Wave, and
the Wave attacks. `S7__EE__MBurn__00` r6 seq 102: no self-blink, the Wave attacks.

## 5. The off-turn fetch offers only Temple Garden (S7__EE__MBurn__01 seq 87-88)

**Mechanism.**
- `duelprov::RuledFetchPrune` (DuelProviders.cpp), branch (a) `off_turn` does `keep(most)`. `keep` re-adds the basic only
  when the basics rule FRONTED one (`BestBasicFirst`: a basic whose need score is the best).
- EE's hand (Wave x2, Enchanted Evening: WW each; Idyllic Tutor) wanted more white sources than Plains + Sunpetal + Temple
  Garden gave. So Temple Garden's need score was higher, no basic was fronted, and the crack offered the nonbasic alone
  against a list with two Price of Progress.
- The reviewer's "no colour was needed" is true for colour COVERAGE. The need score counts pips per source, which is why
  the dual scored higher. The defect is the prune's premise: WP21's single picks price only a shock's life, not a
  punisher (the function's own header says so). The USER's basics rule is "not a hard prune as we need to fill in our
  colours" (12-28).

**Fix (prune completeness fix, DEFAULT ON, live only when the basics rule is: a punisher in the opponent's list).**
- A one-target outcome that keeps a nonbasic now keeps the best basic (`basic`: most needs met, then need) as a second
  target, after the pick: `{dual, basic}`.
- The search weighs the extra source against the Price damage. Off the rule (no punisher) it is one target, as before.
- It also widens the on-turn (c) branch (S7__MBurn__EE__02 seq 13-15's tapped Temple Garden off the Heath now has a basic
  beside it).

**Repro:** `S7__EE__MBurn__01` (seed 10200032, gi 9731), end of Burn's r5: the crack's fetch menu (the `[duel-resp]`
crack line) offers `Temple Garden` and a basic. Whether it cracks at all (6 -> 4) is theme 1 (the USER-owned
`MTG_DUEL_LIFE_TIE`), not changed here.

## 6. EE skips its T1 Wild Growth (S7__MBurn__EE__00 seq 6)

**Mechanism.**
- The vote (`[nc-k] T1 K=8 cands=11 rounds=2 dropped=7 pick=0`) played `{land=Windswept Heath}`. The crack + Wild Growth
  candidates read no-win on worlds 0 and 5, where the held Heath won T6-T8, and on world 3, where nothing won. This is
  the vote group's item 3 class: one or two budget-cut no-win worlds outvote the rest. int12's `MTG_NCK_RESCORE_NW` was
  built for it.
- It did not fire. `nck::RescoreTargets` counted ALL of a candidate's no-win worlds against `MTG_NCK_RESCORE_CELLS` (2),
  and world 3 (no-win for every candidate, deciding nothing) made it 3.
- **Not already fixed by vote:** the int12 tree has the same count.

**Fix (budget re-pricing refinement, under `MTG_NCK_RESCORE_NW`, DEFAULT ON like it).** A world where the pick has no
win either is neither counted nor re-scored. The cap now bounds the DECIDING cells only. A re-score can only move a value
toward what a larger budget finds. Nothing is removed.

**Repro:** `S7__MBurn__EE__00` (seed 10210031, gi 9730), r1 EE main 1 (`MTG_NCK_TRACE=1`): the T1 `[nc-k]` line shows
`rescored>0`. Expected: Heath crack + Wild Growth, if the larger budget finds the wins.

## 7. Wave targets not logged (S7__EE__MBurn__00 seq 102, S7__EE__MBurn__01 seq 97-98)

**Fix (log only).**
- AIEngine's ActivatePermAbility executor captures a FadeExileCreature target BEFORE the exile: name, number, and
  `(itself)` / `(ours)` / `(theirs)`, or "the Wave + Opalescence loop sweep" for the sweep pin.
- The ABILITY text becomes `remove a fade counter: exile target creature -> Enchanted Evening #4 (ours)`.
- Only when `GameLogger::ReplayDetail()`. The digest folds the unchanged label (`digest_ability`), so every play digest
  is byte-identical.

**Repro:** any duel replay with a main-phase Wave activation shows the target.

## 8. Analysis only: `MTG_DUEL_WAVE_RESERVE_AHEAD` and Opalescence over Wave

**WAVE_RESERVE_AHEAD (F2, heurarm EE_WAVE_RESERVE_AHEAD, OFF, USER: "just measure").**
- What it changes: the WP9b end-step refund widens to an Opalescence in hand castable next turn. A Wave response that
  ends the opponent's turn with the loop's need + 1 counters scores as free.
- Data point: EE-Merfolk.md game 6, seq 54-56. The Wave spent 4 counters for 2 life and arrived at
  the Opalescence turn dead for the loop.
- The A/B should measure, pooled, paired seeds, both seats:
  - EE's win% against the creature decks (Merfolk, Stompy, Cyclone) and against Burn, which pressures life, where
    reserving costs damage taken;
  - per decision: the Wave's counters at EE's next upkeep when Opalescence was in hand, and whether the loop went live
    the next turn;
  - EE's life after the opponent's turn: the life the reserve gives up;
  - the decided-game census: games where the loop went live vs the games where the reserved counters cost a lethal
    hit.
- Adoption is the USER's call.

**Opalescence over Wave (S7__Stompy__EE seq 46-48, set6 Stompy__EE__00 seq 44).**
- A near-total no-win plateau (`T9 nw nw nw nw T9 T9 nw` against `T9 nw nw nw nw nw T8 nw`): the vote decided on one
  world's samples-won count. Survival is not in the key unless `MTG_DUEL_WINPROB` is on. The int12 DR death-turn key
  orders only exact ties on samples won and summed win turn, which this was not.
- `MTG_EE_LETHAL_WAVE_FIRST` (ON) orders the Wave first only while the opponent can attack for our life now. Here the
  forecast was `atk=7` against 14, a Craterhoof threat, not visible lethal.
- The A/B should measure `MTG_DUEL_WINPROB=1` against off on EE vs Stompy / Merfolk:
  - EE's win% (paired, both seats);
  - at each EE main phase holding both Wave and Opalescence, which is cast, and the next-round death rate;
  - whether the survival leaf (`WinProbSurviveKey`) ranks the Wave line above Opalescence there.
- A narrower lever is possible if WINPROB as a whole is not adopted: `EE_LETHAL_WAVE_FIRST` widened to "the opponent's
  decklist holds an X-pump finisher (Craterhoof) and its board count makes it lethal". That would be a heuristic ORDER:
  default OFF, A/B + USER.

## USER question (with the default taken)

- **`MTG_NCK_MAIN2`: should a blind duel side's main 2 be decided on K samples, like main 1?** Default taken: **OFF**,
  pending an A/B.
  - It decided two set7 games (Fireblast off both lands on T2; Chandra -3 over a ~45% +1 kill).
  - Under the 1v1 timing rule, main 2 is where Burn decides most of its burn.
  - It costs about K (8) x the main-2 search on every main 2 of Burn, Stompy, Merfolk and Cyclone (EE has no main 2).
  - duel-nc.md 7.3 left main 2 at one sample "for now" pending evidence.
  - The A/B: Burn's and the other main-2 decks' win% and wall per game, paired seeds, both seats.
