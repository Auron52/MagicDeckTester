# duel-idea-forecast-fidelity: where the opponent forecast goes wrong, and what to fix (idea fan-out, 2027-01-02)

Idea agent `fcfid`, branch `wip/idea-fcfid` (base `wip/ctl-int13ke` 9e201dfc89). Inference only: no build, no games.
The one code item (section 4) is syntax-checked through the small-job lane; the parent's integration build compiles and
runs its unit test. Inputs: the 21 set-10 / set-11 pairing reviews (catalogued by two Opus readers, section 2), the
forecast and lookahead code (`src/duel/DuelRunner.cpp` MakeForecast / FillForecast / PlayForecast / CaptureHook,
`src/duel/DuelChannel.cpp` the lookahead's `one_turn`, `src/ai/DuelDefenderModel.*`), the `idea-worlds` doc
(`docs/design/duel-idea-worlds.md` on `wip/idea-worlds`, its caveat), and a census of 1,483 set-11 forecasts against
what the opponent really did next (section 3, `logs/duel/fcfid/census.py`, read-only over the set-11 duel traces).

## 0. Summary and ranking (value for the current 5 decks)

**The headline finding changes the target.** The `idea-worlds` caveat, and most set-10/11 reviews, say the opponent
forecast *under-plays its hidden hand*. The census (section 3) does not support that as a general property of the
forecast GAME: over 1,483 set-11 forecasts, world 0's first forecast turn OVER-plays for every one of the five decks
(more attackers, more permanents, more burn than the real opponent then did: e.g. Merfolk 1.25 vs 0.85 attackers,
Midrange Burn 1.55 vs 1.02 burn). The reviewers' evidence is the `[duel-dev]` line, which prints **world 0 only**, set
against the opponent's **real** hand in a turn chosen **because** it went badly: one sample, and an outcome-selected
one. In the 51 set-11 turns that killed the searching side, world 0's forecast already had the attackers in nearly every
case (attacker counts match). So the game-deciding "all 8 worlds agree on something wrong" cases sit downstream of the
forecast game or beside it, in four places:

1. **The read side** -- how the lookahead re-applies a forecast turn to our line's board (DevelopTo + the mirrored
   notional combat). Both defects behind the game-deciding S11__Merfolk__Stompy__01 seq 39 were here (the islandize
   link renumbered wrongly in the mirror, s11fix-lethal item 1; the lord's landwalk grant not reaching the projection,
   s12fix-utfix defect E), and each was found by hand from one review. Same class, likely: set-10 Merfolk-Stompy #21 and
   #24, set-11 F19 and the islandwalk half of F11.
2. **The opponent's reactions inside OUR turn** -- only the sampled-hand Force of Vigor (declare attackers, a cycle) and
   the public Wave / Hexcatcher tax are modelled. Missing: a Vial-flashed blocker or Image from the sampled hand, a
   flashed Hexcatcher counter, a counter from the sampled hand (F10, F11, F12, F13, set-10 #2 and #15).
3. **Card / static gaps in the projection or the window evaluators** (Priest counting a copied Elf, Elderscale's floor
   on a vote path, Searing Blaze's landfall value on its owner's turn, Opalescence enabling Blaze; section 6).
4. **The forecast's play where its budget binds** -- for the FIT decks (Cyclone, Merfolk, Midrange Burn) most forecast
   decisions end on FIT's d1 ranked-rollout fallback (FIX-QUEUE #27: 62% of the forecast overrun), so the ORDER the
   provider ranks options in is the forecast's play there. This is the one place where a more faithful forecast is also
   a cheaper one (section 5.3), and the likely home of "Burn's forecast of Stompy never casts Natural Order" (F20-F22).

| Rank | Idea | Kind | Reviewed entries it addresses (game-deciding) | Soundness | Cost |
|---|---|---|---|---|---|
| 1 | **I1 read-side fidelity audit** `MTG_DUEL_FC_FID` (**CODE**, section 4) and **I2** its tier gate | instrument, then gate | the whole transfer class: F23, set10 #21, #24, F19, F11 part (3 game-deciding) | print only; play identical | 0 off; ~1 extra combat resolution per notional combat on |
| 2 | **I3 the opponent's reactions in our turn, from the sampled hand** (Vial flash blocker / Image, flashed Hexcatcher, hand counter) | model correction | F10, F11, F12, F13, set10 #2, #15 (F11 probable) | play change, default OFF, A/B | one hand scan per rollout combat / cast (as the FoV model) |
| 3 | **I5 forecast order and budget: strong line first, R carry** | order + re-price | F20, F21, F22, set10 #19, #20 (F20 game-deciding) | order only (no line removed); R carry = USER-ruled lever | negative: cheaper |
| 4 | card / static gaps (section 6) | per-card fixes | set10 #3, #16, #22, #23; F4, F9, F24, F25 | rules fixes | per card |
| -- | more / re-weighted worlds | -- | cannot fix a read-side or reaction loss (the worlds doc's own caveat) | -- | -- |

Not recommended from the data: untapping the passive side's creatures in the forecast (section 5.4: no measurable
effect), and a forecast "play harder" lever of any kind (the game already over-plays).

## 1. How the forecast works today (facts, int13ke)

* **The game.** `MakeForecast` projects X's public board into Y's state (`Project(st0, xv)`) and `PlayForecast` plays
  `develop_turns` (3) rounds of Y with a COPY of Y's engine at Y's MODEL settings (`SideConfig::ModelDepth/
  ModelBudgetMs`: the set-11 jobs run models at `budget_ms` 20 against an own-turn budget of 100), the hidden zones
  determinised by the joint sample k (K = 8, one main forecast per world, lazy). X is **passive**: it never casts, its
  projections never untap at the top level (UntapStep untaps the active player only), and it blocks by the rule
  (`CaptureHook` -> `ctrlblock::RulePlan` when `ctrl_block` is set). Y's own searches see X's creatures attack at every
  notional X turn (the race hook, rollouts only). Y's end-step window at X's end step is searched (S11FIX-FCAST item 2,
  ON). Extra turns are read in their round (ON).
* **What is recorded.** Per forecast turn (`ForecastTurn`): the combat VIEW (Y's board as combat damage was dealt,
  pumps included), the attackers, the end view, the non-combat `burn`, the casts with their hits (W3-HOLD), alternative
  losses, extra turns. The forecast's own combat damage was computed (`Capture::combat_dmg`) and only used to split
  `burn` off; it was not kept until this branch.
* **Counterfactuals.** Y without each noncreature nonland permanent (creatures too when the forecast burns), our counter
  replays (H5), land / mana-creature / hand / addition sets (the addition counterfactual `MTG_DUEL_FC_ADD_CF`, ON, is
  what makes Y adapt to a permanent our line added).
* **The read side** (`DuelChannel.cpp`, the lookahead's `one_turn`): Y's burn is taken, the forecast's hits applied, the
  combat VIEW developed onto our line's board (DevelopTo), Y's attack re-declared (its team hold-back against our line's
  blockers, `TeamHeldAmong`), our Wave responses searched, and the combat re-resolved in a MIRRORED scratch state
  (`LaCombatMirror`) with OUR searched blocks.
* **The defender in our own turn** (`DuelDefenderModel.*`): a public Wave's exiles, the sampled hand's Force of Vigor at
  declare attackers and at a cycle, the public Hexcatcher's tax. Nothing else the opponent could do at instant speed in
  our turn exists in our search.
* **The evidence line.** `[duel-dev]` prints the forecast of **world 0** (`fc`, sample 0) only.

## 2. Catalogue: forecast-fidelity failures in the set-10 and set-11 reviews

Two Opus readers read all 21 pairing files in full. 24 set-10 entries and 27 set-11 entries, plus 5 set-11 "Gap A"
entries (our OWN instant-speed plays missing from the forecast of the opponent's turn; not the opponent model, listed
for completeness -- the held-counter work owns them). Classes: (a) forecast depth/budget, (b) the opponent's policy in
the forecast, (c) opponent instant-speed windows missing, (d) horizon, (e) card modelled differently, (f) world
sampling, (g) leaf / vote scoring, (h) other (read side, revealed cards, mirror bugs). "U" = the reviewers' "known open
forecast under-statement" with no mechanism named.

### 2.1 The game-deciding and costly ones

| Entry | Game, seq | Searching side | What the forecast / lookahead had vs a competent opponent with that hand | Class (my reading) |
|---|---|---|---|---|
| F23 | S11__Merfolk__Stompy__01 r3 seq 39-40 | Stompy | forecast HAD the lethal Master turn; all 8 lookahead worlds read survival (Ghalta / Terastodon blocked islandwalkers) | **read side** (islandize link + lord evasion; both fixed) -- GAME-DECIDING |
| F20 | S11__Stompy__MBurn__00 r3 seq 45 | Stompy | forecast Burn: 5 damage; real 7 + an Incinerator blocker; Terastodon hit no Mountain | U / (b) budget-bound policy + (g) win turn over win% -- GAME-DECIDING |
| F11 | S11__EE__Merfolk__01 r4 seq 40-47 | EE | no Vial-flashed Hexcatcher / Image, no Seas islandwalk in Merfolk's forecast; EE died at 7 to 8 | (c) reactions in our turn + read side (islandwalk) -- probable |
| F8 | S11__EE__MBurn__00 r3 seq 40 | EE | world 0 `[burn=2 atk=2]` vs real 10 | selection-biased evidence (section 3); (g) -- hindsight |
| set10 #3 | S10__Merfolk__Cyclone__00 r3 | Merfolk | forecast missed Emrakul's extra turn; our own Hexcatcher counter absent from it | (e) (extra turns fixed 12-27) + Gap A -- very likely |
| set10 #7 | S10__EE__MBurn__00 r2 | EE | all worlds EE win at 15 life; Burn's reach killed at exactly 0 | (g) life tie (now ON) |
| set10 #11 | R14__EE__Merfolk__02 r3 | EE | forecast Merfolk casts nothing from hand; 6/8 survive where a lord is ~80% likely | U -- contradicted in the mean by section 3; needs the trace |
| set10 #21 | S10__Stompy__Merfolk__00 r6 | Stompy | atk=2 into a player at 2 life, yet no world dies; the real killer was a Tide Shaper island + lord | **read side** (islandwalk, same root as F23) -- game-deciding |
| set10 #22 | S10__Stompy__Merfolk__01 r2 | Merfolk | Image copying Fyndhorn fed Priest of Titania's count; T3 Terastodon | (e) |
| set10 #24 | R14__Merfolk__Stompy__02 r3 | Merfolk | Craterhoof placed with 3 attackers but survival in every world (9 < 17; real 24) | **read side** suspected (pump / trample) -- likely |
| F21, F22 | S11__Stompy__MBurn__00 r3 seq 36; S11__MBurn__Stompy__01 r2 | Burn | Burn's forecast of Stompy has no Natural Order turn in 3 turns | U / (b) -- costly, "nearly lost" |
| F17 | S11__MBurn__Merfolk__00 r4 seq 47 | Burn | forecast Merfolk attack with 3 (survived at 16); real 13 | U; (g) flat no-win rank |
| F5, F6 | S11__Cyclone__Merfolk__00 / Merfolk__Cyclone__00 | Cyclone | "do nothing / dig" lines read as wins against an r4-r5 kill | U (islandwalk plausible: Cyclone plays Islands) |
| F4 | S11__Cyclone__MBurn__01 r5 | Cyclone | Remand on a non-landfall Blaze; recast with landfall killed | (e) window evaluator |

### 2.2 Counts

| Class | set 10 | set 11 | Notes |
|---|---|---|---|
| U / (b) "under-plays" | 8 | 12 | 10 of the set-11 ones cite only world 0's `[duel-dev]` line against the real hand |
| (c) opponent reactions in our turn | 2 | 4 (+F13) | F1 fixed (#23, FoV at a cycle) |
| read side (h) | 1 suspected | 2 confirmed (F23), 1 same root (F19) | the class that produced the only confirmed all-8-worlds-wrong mechanism |
| (e) card / static | 4 | 6 | section 6 |
| (g) vote scoring | 4 | secondary in 2 | survival order and life tie now ON (USER 12-31) |
| (a) depth/budget, (d) horizon | 1 / 0 | 0 / 1 | no review blames depth; FIT fallback named only in FIX-QUEUE |
| Gap A (ours, not the opponent's) | 3 | 5 | the held-counter work |

By suffering deck: EE 18, Midrange Burn 11, Merfolk 10, Cyclone 9 (+5 Gap A), Stompy 4 (two of them game-deciding).

## 3. The census: world 0's forecast against what the opponent really did (`logs/duel/fcfid/census.py`)

For every `[duel-dev]` line in the set-11 duel traces (`build/scratch/duel/set11/trace/*_duel.json`; the line rides the
step of the opponent's turn start), the forecast's FIRST turn against the opponent's real turn that followed: non-combat
damage (`burn` vs life lost minus combat damage), attackers declared, the opponent's permanents at the end of the turn.
World 0's hand is a posterior SAMPLE; the real hand is the real one. An unbiased forecast matches in the MEAN, so a
persistent per-deck gap over hundreds of turns is bias. (Caveats: X's own turn comes between the forecast and the
opponent's turn, and the forecast game's X is passive, so X's removal, Waves, blockers and counters push the real
numbers DOWN; that biases this test toward "over-play", which is why it cannot show under-play is absent -- only that it
is not the dominant, general effect.)

| Forecast deck | n | burn fc / real | attackers fc / real | permanents fc / real | real kills (world 0's burn alone saw it) |
|---|---|---|---|---|---|
| Cyclone | 363 | 0.17 / 0.12 | 0.81 / 0.69 | 5.27 / 4.78 | 32 (3) |
| EE | 258 | 0.74 / 0.60 | 0.98 / 0.92 | 5.72 / 4.99 | 34 (0) |
| Midrange Burn | 229 | 1.55 / 1.02 | 0.93 / 0.70 | 4.60 / 3.99 | 25 (4) |
| Merfolk | 263 | 0.69 / 0.53 | 1.25 / 0.85 | 5.44 / 4.70 | 22 (3) |
| Stompy | 370 | 0.00 / 0.03 | 0.95 / 0.72 | 6.09 / 5.42 | 28 (0) |

(Set 10, 597 forecasts, the same direction: Midrange Burn burn 3.20 / 1.78, Merfolk attackers 1.55 / 1.32.)

* **The forecast over-plays on every axis, for every deck.** Nothing here looks like a forecast that drops the cards
  it samples. Midrange Burn's forecast burns half again as much as the real Burn, per turn.
* **In the turns that killed us, the attackers were in world 0's forecast.** 51 set-11 kill turns among the five decks:
  the forecast's attacker count matches the real one in almost every row (e.g. S11__Merfolk__Stompy__01 r3: forecast
  atk 3, real 3 attackers for 11 at 9 life; S11__Stompy__EE__01 r5: forecast atk 8, real 6 for 59). Where world 0's
  burn is below the real burn in a kill turn (Burn: 0 / 2 / 6 vs 6 / 6 / 9), that is the selection effect: the real hand
  is the one that killed, world 0's is a random one.
* **The tapped-blocker model limit is not visible.** X's creatures tapped at the forecast's snapshot stay tapped through
  the whole forecast (no top-level untap of the passive side). Splitting the rows by "X had a tapped creature at the
  snapshot": the attacker over-forecast is NOT concentrated there (Merfolk +0.52 tapped vs +0.41 not; Stompy +0.12 vs
  +0.44; Burn +0.18 vs +0.48). Recorded as a model limit (5.4), not a priority.
* **Consequence.** A reviewer reading world 0 against the real hand will see "under-play" in exactly the turns that went
  badly, whatever the forecast does. The review protocol should compare against the SAMPLE, not the real hand: replay
  with `MTG_DUEL_FC_TRACE=1` (it prints every world's dealt hand, casts, attackers and damage per forecast turn) and
  count the worlds whose hand could do what the real opponent did and whose forecast did not. That count, not world 0,
  is the fidelity evidence (recommended as a BRIEF.md change for set 12).

## 4. I1: the read-side fidelity audit (CODE on this branch, `MTG_DUEL_FC_FID`, default OFF, print only)

**Mechanism.** The forecast game's combat is resolved by the real engine in Y's state, against our projected board,
blocked by the rule. The lookahead re-resolves it in the mirror. When the inputs match, the forecast's own blocking rule
re-applied in the mirror must deal the forecast's own damage; a difference is a defect of the transfer by construction.
The audit records, per forecast turn, the forecast's combat damage (`ForecastTurn::combat_dmg`), its rule-vs-no-block
setting (`fid_rule`) and our untapped creatures at its first combat (`fid_blockers`, audit on only); at each notional
combat that reads a forecast turn it resolves the same attackers on a COPY of the mirror where only the forecast's
blockers may block (the ones our line added are tapped in the copy, so a line that adds blockers -- F23's Ghalta and
Terastodon -- still compares like with like), with the forecast's rule, and prints

`[fc-fid] k=<forecast turn> main=<0|1> cls=<same|LOSS|GAIN|differ|LOSS-fewer> fc_atk fc_blk la_atk la_blk fc_dmg rule_dmg la_dmg wave life`

`same` / `LOSS` / `GAIN`: same attackers, the forecast's blockers all present. `LOSS-fewer`: some forecast blockers gone
(attacked, died) yet LESS damage -- still a loss signal. `differ`: the line changed the attackers (hold-back, removal) or
a Wave exiled; not compared. `la_dmg` (our searched blocks) is printed beside it; it may legitimately be lower.

**Why it is the top idea.** It converts the one confirmed all-worlds-wrong mechanism into a measurable census. F23 cost
two separate hand-found fixes (s11fix-lethal item 1, then s12fix-utfix defect E) and stayed game-deciding through a
review round in between; an `[fc-fid] LOSS` with `fc_dmg >= life > rule_dmg` ("lethal hidden") would have pointed at it
from the first batch. Candidate members of the same class still open: set-10 #24 (Craterhoof's pump / trample through
the view), #21 (Tide Shaper islandwalk), F19, F11's islandwalk half, and any static the projection drops (SnapshotPerm
carries flying, reach, trample, menace, first / double strike, deathtouch, lifelink, prowess, indestructible, hexproof,
shroud-as-hexproof, protection from coloured spells; landwalk only through the live twin since defect E; "can't be
blocked" and block restrictions such as Serpent of Yawning Depths -- already named open by utfix -- are not carried).

**Soundness.** Print only. Off: one static bool per notional combat. On: nothing is read back; the copy's resolution
charges no search units (`Combat.cpp` has no meter calls), the life hooks key on the real state's pointer, and the
block hook on the forecast state's pointer, so a copy triggers neither. The new `ForecastTurn` fields are written by
the forecast and read only by the audit; `combat_dmg` is recorded always (an int already computed), the rest only with
the audit on. `ForecastTurn` is not on the wire, so the audit is valid in-process (every batch); on the split route the
reader would see `combat_dmg` 0 (do not run the audit there).

**Files.** `src/duel/FcFidelity.h` (new: flag, classifier, line), `src/duel/DuelChannel.h` (`ForecastTurn::combat_dmg`,
`fid_blockers`, `fid_rule`), `src/duel/DuelRunner.cpp` (`CaptureHook` records the blockers and rule; `play_turn`
records `combat_dmg`), `src/duel/DuelChannel.cpp` (the lookahead's mirrored combat: the rule copy and the line),
`test/unit/test_fcfid.cpp` (the classifier on the reviewed F23 and F7 shapes), `CMakeLists.txt`,
`logs/duel/fcfid/fid_summary.py` (aggregates a batch.err: class counts, loss rate, worst losses with lethal-hiding
first).

**Validation plan.**
1. Identity: a smoke-size duel batch with and without `MTG_DUEL_FC_FID=1` must be byte-identical in play (digests).
2. Power (the control arm that must differ): replay S11__Merfolk__Stompy__01 to round 3 on `build/scratch/int13k/
   mtg-int13k-a` **with this patch applied** (it lacks defect E's fix) -- expect `LOSS` lines with `fc_dmg >= 9 >
   rule_dmg`; on int13ke (with both fixes) expect `same` there. A audit that reads `same` on the pre-fix binary has no
   power and must be fixed before use (the "digest test with no control arm" lesson).
3. Census: one pooled batch of the set-11 jobs' first 4 rounds (`stop_after_round` 4) with the flag, `--threads 1` per
   job is not needed for the counts but IS for attributing a line to its job (the lines carry no job tag; replay the
   worst ones singly). Then `fid_summary.py batch.err`. Each LOSS row is a defect to root-cause (I2).
4. Cost: on, expect a few percent of lookahead CPU (one combat per notional combat); off, zero.

**Risks.** Numbering under a steal (W3-MODAL CrossNumber) makes a blocker look different -> `differ`, never a false
`LOSS`. Several combats in one forecast turn: `combat_dmg` sums them, the lookahead has one -> a `GAIN`/`LOSS` on a
Moraug-style deck (none in the 5). The forecast's rule blocks with what was untapped at ITS combat; the audit taps ours
that were not, so a creature of ours that was tapped at the forecast and untapped in the line is excluded on both sides.

### I2: the gate (design; after I1's first census is clean)

Once a census shows zero unexplained `LOSS`, make it an invariant the way the unbudgeted backstop is: the regression
tier runs its duel rows with `MTG_DUEL_FC_FID=1` and FAILS on a `LOSS` / `LOSS-fewer` line with `lethal_hidden`. A read-
side regression then cannot ship silently ("a mandated step with no gate doesn't happen"). Cost: the audit's few percent
on the duel rows of one tier. USER question Q1.

## 5. Design-only ideas

### 5.1 I3: the opponent's reactions inside our own turn, from the sampled hand (model correction, default OFF)

**Mechanism.** Generalise the defender-hand model (`ApplyDefenderHandForce`: the world's dealt hand,
`duelhook::g_defender_hand` = `Forecast::det_hand`, never clairvoyant) from Force of Vigor to the other instant-speed
plays of the current five decks in OUR turn:
* **Vial flash at after-attackers and at our declare-blockers** (Merfolk): with an untapped Aether Vial on k, the
  sampled hand's best mana-value-k creature enters as a blocker (or, as Phantasmal Image, a copy of our best attacker /
  their best blocker). This replaces the phantom `MTG_DUEL_VIAL_AMBUSH` (OFF: it assumes a hand that holds the creature,
  from the decklist) with the world's own hand: an over-approximation removed, and 8 worlds give the real frequency.
  Reviewed: F12 (Image flashed during EE's combat, EE dead that turn with all 8 worlds reading a win), F11 (Vial-flashed
  Hexcatcher / Image), S7__MBurn__Merfolk__01 seq 62 and S7__Merfolk__MBurn__01 seq 38 (the ambush cases the phantom was
  built for).
* **A flashed Hexcatcher counter on our key spell** (Merfolk: Vial on 2 + Hexcatcher in the sampled hand; its ETB
  "counter unless its controller pays {1}" is the public Hexcatcher's tax model, `TurnSolver.cpp` duel_hex_search,
  applied one step earlier). Reviewed: F10 / set10 #15 (Opalescence with 0 spare mana into an untapped Hexcatcher, 8/8
  wins although it was countered -- why the public model missed it needs a trace; the flash case is F11).
* **A counter from the sampled hand** (Cyclone's Remand: UU-capable untapped lands and a Remand in the dealt hand ->
  Remand our most expensive spell, USER 12-31 item 4: "Remand only the top threat ... Even better if it costs a lot").
  No reviewed loss yet (the reviews flag Cyclone holding Remand badly, not opponents ignoring it); build it with the
  others, measure it.
* **EE's end-of-our-turn Wave + Opalescence sweep** (F13: Merfolk's forecast 8/8 one turn before EE's lock): the
  lookahead's always-sweep covers the opponent's turn; check that the sweep at OUR end step exists in our own-turn
  search (needs the `MTG_DUEL_LA_TRACE` replay the review asks for).

**Expected effect.** 7 reviewed entries (1 probable game-deciding). Per-world: a reaction appears in a world exactly when
that world's dealt hand holds it, so a 30% answer shows in ~2-3 of 8 worlds and the vote prices it.

**Soundness.** A play change that models the other side (it removes no line of ours at any budget); default OFF,
held-out A/B on the Merfolk and Cyclone pairings. The USER's 2026-12-13 ruling for the Wave / FoV model ("Yes, it
should") is the precedent.

**Files.** `src/ai/DuelDefenderModel.{h,cpp}` (`ApplyDefenderHandVialFlash`, `ApplyDefenderHandCounter`, beside
`ApplyDefenderHandForce`), the call sites in `TurnSolver` / `SimulateCombat` and the cast path that already consult the
Hexcatcher tax, `CardParams` flags for "flash-puttable by a Vial" (the Vial's own put list exists: `opresp::ActivePuts`).

**Validation.** Replays: S11__EE__Merfolk__01 r4 A main 1 (expect the attack-with-Presence line to lose its 4/8) and
r6; S11__EE__Merfolk__00 r3 seq 41 (Opalescence into Hexcatcher). A/B: held-out Merfolk and Cyclone pairings (both
seats), win% per deck, + the d8 b0 check for any slower game. Unit tests from those positions (the dealt hand fixed).

**Cost.** One scan of the dealt hand per rollout combat / counterable cast (the FoV model's cost shape; a few percent
of own-turn search at most).

**Risks.** The dealt hand is the world's hand before our turn (a card used in an earlier window is not subtracted: the
FoV model's stated approximation); the opponent's choice is a greedy best response (the model's, not a search).

### 5.2 Card / static gaps the reviews name (for the card agents; section 6)

### 5.3 I5: the forecast's order and budget -- where a better forecast is also a cheaper one

**Mechanism.** At the model budget (20 virtual ms) a FIT deck's forecast decision pays its R calibration in every
forecast game (38% of the overrun) and ends on the fallback d1 ranked rollout pass (62%, capped at 25x; FIX-QUEUE #27,
s12fix-budget). A d1 ranked rollout takes the provider's first-ranked option among what it can tell apart, so where the
budget binds the provider's ORDER is the forecast's play. Two levers, both making the forecast better AND cheaper:
1. **R carry** (`MTG_DUEL_FC_R_CARRY`, built, OFF; `_VERIFY` mode shows the depth picks: 13/13 agree offline): the
   calibration's units go to the search instead. The USER's ruling applies ("If these give us the same decisions with
   less time then sure"); its remaining step is the verify run on the repros.
2. **Strong-line-first ORDER in the opponent's forecast** (a provider order; removes nothing): for Stompy, with
   Natural Order castable and a green creature to sacrifice, the NO -> Craterhoof / Ghalta plan ranks first; for
   Midrange Burn, when face damage reaches lethal within the forecast horizon, the max-face-damage line ranks first
   (Fireblast's alternative cost included). A finite budget then finds the strong line first (less work before the
   incumbent is good: cheaper), and the d1 fallback plays it (more faithful).

**Evidence and the first step.** F20 (game-deciding), F21, F22, set10 #19, #20: "Burn's forecast of Stompy has no NO
turn" (STILL PRESENT after s10fix-forecast). Before building, replay S11__Stompy__MBurn__00 to r3 with
`MTG_DUEL_FC_TRACE=1` and count, over the 8 worlds, the dealt hands holding NO + fodder and the forecasts that cast it.
If the count is ~0 of ~3, the order (or Stompy's forecast budget) is the cause; if the forecasts do cast it, the loss
is on the read side (I1 finds it) or in the vote.

**Soundness.** Order only (the search still branches over every option; NO-GREEDY is respected: the d1 fallback is the
existing budget policy). R carry is a re-price of a finite budget (inert at unlimited).

### 5.4 Model limit noted, not recommended: the passive side never untaps in the forecast

X's creatures tapped at the snapshot (the ones X attacked with last turn) stay tapped through all forecast turns, so Y's
forecast plays against fewer blockers than X will have. The census split (section 3) shows no measurable effect on the
forecast's attacks. If a review ever traces a loss to it: untap X's projections at the start of each forecast round
(X's untap step precedes Y's turn), a one-loop change in `PlayForecast` behind a default-OFF flag.

### 5.5 Covered elsewhere (checked, no new work)

* Survival order in the vote (`MTG_NCK_NOWIN_SURVIVAL` ON, USER 12-31) and the life tie (`MTG_DUEL_LIFE_TIE` ON): the
  "every line dies on the same forecast turn" ties of F7 / F8 / F17.
* Extra turns in the forecast (`MTG_DUEL_FC_EXTRA_TURNS` ON): set10 #3's Emrakul turn.
* Y adapting to a permanent our line adds (`MTG_DUEL_FC_ADD_CF` ON).
* More / adaptive worlds: the `idea-worlds` agent.
* Our own instants in the opponent's turn (Gap A): the held-counter work.

## 6. Card / static gaps named by the reviews (for the card agents)

| Entry | Card fact the model gets wrong | Where |
|---|---|---|
| set10 #22 | Priest of Titania counts a Phantasmal Image copying an Elf (the copy is an Elf) | our valuation of the copy target / the opponent's mana model |
| set10 #23, F24, F25 | Elderscale Wurm's damage floor read as "win T5" on the other side; `LifeFloor.h` already floors every projection, so a vote path bypasses `LifeAfterDamage` (find it with the I1-style trace; `MTG_DUEL_LA_TRACE`) | the path that scored 5/8 "win T5" |
| set10 #16 | Cosi's Trickster returns from the Wave with its +1/+1 counters in the opponent mirror (CR 400.7) | the mirror's zone change |
| set10 #24 | Craterhoof's ETB pump and trample through the forecast's combat view (I1 will show it) | SnapshotPerm / DevelopTo |
| F4 | Searing Blaze's landfall mode is worth more on its owner's turn (both window evaluators) | the window scorer's value of a returned Blaze |
| F9 | Opalescence makes O-Ring a Blaze-legal target (both seats) | the lookahead's target legality under Opalescence |
| F19, F11 | islandwalk through an opponent-made Island (Seas, Tide Shaper) | fixed by defect E + s11fix-lethal; I1 confirms |

## 7. What this costs and what is owed

* I1: code done here (print only). Owed to the parent: the integration build, `test_fcfid.cpp`, the identity batch,
  the pre-fix power replay, the census batch (~1 small pooled batch, a few core-hours at set-11 cost).
* I3: ~1 agent-day of code + unit tests; an A/B on two pairings.
* I5: one `MTG_DUEL_FC_TRACE` replay to decide; then provider orders in two decks (small), R carry's verify run.

## 8. Syntax / layout checks (small-job lane, 1 slot)

`build/scratch/idea-fcfid/syntax.py` (the int13ke pattern, pointed at this tree) over `test/unit/test_fcfid.cpp`,
`src/duel/DuelChannel.cpp`, `src/duel/DuelRunner.cpp`: result in section 8.1. Anonymous-namespace scan by hand: the new
code is header-inline (`duel::fcfid`, no anonymous namespace), and the two call sites are inside the files' existing
`namespace duel` scopes; nothing is declared in one TU and defined in another.

### 8.1 Result

PENDING when this doc was committed: the lane job (box_lane pid 1664973 / ticket 1664975) was 21st in the queue behind
a 2-slot build and two 1-slot replays holding all 4 slots. Its output lands in
`build/scratch/idea-fcfid/syntax.out` (`SYNTAX DONE bad=<n>`, per-file logs in `build/scratch/idea-fcfid/syn/`). The
diff was reviewed by hand for the usual failures (names in scope at both call sites: `tf`, `main`, `kMirror`, `t`,
`atk` inside the lookahead's `one_turn`; `CreatureNow`, `IsProjection`, `kProjBase` in `CaptureHook`; `ctrlblock::Plan`
construction as the surrounding code does it). The parent's integration build is the authoritative compile.

## 9. Questions for the USER

**Q1 (the gate, I2).** Once the audit's first census is clean, should the regression tier run its duel rows with the
read-side audit on and FAIL on a hidden-lethal `LOSS` (the forecast dealt at least our life, the lookahead's reading of
the same combat dealt less)? It costs a few percent of those rows' CPU and makes a read-side regression impossible to
ship silently (F23 took two hand-found fixes and a review round). Either choice changes what the suite checks, so it is
yours. **Default taken: not gated; the audit stays a print-only tool until you answer.**

(Not a question: the review-protocol change in section 3 -- judge forecast fidelity by replaying a flagged turn with
`MTG_DUEL_FC_TRACE=1` and counting, over the 8 worlds, the dealt hands that could have done what the real opponent did
and the forecasts that did it, instead of world 0 against the real hand -- is a recommendation to the parent for the
set-12 BRIEF.)
