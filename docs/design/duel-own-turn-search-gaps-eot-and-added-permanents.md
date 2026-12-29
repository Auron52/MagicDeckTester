# Duel own-turn search: two model gaps (deferred, set7 review, 2026-12-28)

Found by the set7 duel review (Unpredictable Cyclone vs Merfolk / Stompy) and root-caused by the s7fix-cyc agent
(`logs/duel/s7fix-cyc.md`, items 3 and 4). Neither fits a narrow fix. Both are deferred here.

## Gap A: the own-turn search cannot hold a draw instant for the opponent's end step

**Symptom.** In all six Cyclone-Merfolk games, Cyclone cast Brainstorm and Brainsurge in its own main phase and never
at the opponent's end step. That costs Remand mana (G1) and forces cleanup discards (G5 seq 42-49, Brainsurge tapped
out, then Xander's Lounge discarded).

**What is NOT the cause.** The duel's own-instant end-step window (`src/ai/duel/OwnInstantWindow.inc`, `EotKindOf`
row `Draw` = `IsInstantDraw`) offers Brainstorm and Brainsurge whenever they are affordable at the other side's end
step:

* S7__Cyclone__Stompy__01 seq 21: `window end-step: Brainstorm [options=1 ...]`, cast;
* S7__EE__Cyclone__00 seq 22: the same, cast;
* S7__Cyclone__Stompy__00 seq 23: `window end-step: pass [options=1 ... keys 8/0/8/23/-8000/-96/-50->` the same keys`]`.
  The window's forecast valued the end-step Brainstorm equal to holding it, and pass wins ties by design.

Brainsurge was never affordable at an opponent's end step in set7: Cyclone held at most 2 untapped mana sources
there, except MBurn__Cyclone__02 seq 72, where the game ended at that end step.

**The cause.** The own-turn search (FullSearchLine / SolveWithLookahead and their rollouts) has no own-instant window
on the opponent's turn. The card model's INSTANT TIMING fold (cards.json Brainstorm / Brainsurge: "cast only in a main
phase with an empty stack") is a goldfish argument ("an opponent's-turn cast equals a cast at the end of our own
turn"). It does not hold in a duel, where mana left untapped on the opponent's turn has a use (Remand, Force) and the
opponent's turn reveals information. Inside the search, "hold Brainstorm" therefore scores as "cast it next main
phase". That is never better than casting it now (it sees the same cards a turn later, with the next turn's mana), so
the search casts it in main 1 whenever anything else ties.

**Shape of a fix (not built).** Add a searched crossing digit at the opponent's end step: one more axis of the boundary
fan (`BoundaryChooseByRollout` / the FSLineWin crossing), offered only on a duel side, for each own instant draw
(`EotKindOf != None`) in hand that the untapped mana can pay at the crossing. The digit casts it in our state before
our untap (the same `EffectHandler::Resolve` route `CastOwnInstant` uses, so the executor and the search use one
resolver). The put-back is the searched pin, as in a main-phase cast. "Do not cast" is always digit 0. The executor
already has the real window, so this changes only what the own-turn search believes holding is worth. Every crossing
site needs it (SolveWithLookahead's loop and waves, FSLineWin, the rollout's turn loop), plus the dead-fan fold's
pre-advance list (`deadfanfold`: an end-step cast is decided before the advance). This is not narrow. Validate it as a
play change: Cyclone and EE (the draw-go decks), held-out duels.

## Gap B: the development forecast cannot remove a permanent we add this turn

**Symptom.** S7__Stompy__Cyclone__00 seq 51-54: Cyclone cast Unpredictable Cyclone and ended the turn with Street Wraith
uncycled (cycling now: about 5 in 8 to hit an Eldrazi). The NC-K vote rated "cycle now" and "cycle next turn" equal
(per-world `T5 T5 T5 T4 T4 T5 T5 T5` vs `T6 T5 T5 T4 T4 T5 T5 T5`). Stompy's Terastodon destroyed the enchantment the
next turn.

**The cause.** The other side's development forecast (`DuelChannel.h` `ForecastTurn`, its `hits` = our permanents its
turn removes) is played ONCE per determinisation, before our turn, against the board we had then
(`[duel-dev] ... round=4 by=B life=11 turns=2 [burn=0 atk=0 perms=6] [burn=0 atk=2 perms=8]`: no hit). A permanent we
add during the turn being searched (here the Cyclone) is not on that board, so no forecast turn can target it. Every
line therefore keeps the Cyclone through the opponent's turn. "Use the engine now" and "use it next turn" score the
same except for sample noise. This is the mirror of the counterfactual forecasts (`ForecastAlt`: the forecast replayed
without an opposing permanent our line removed), which have no counterpart for our ADDED permanents.

**Shape of a fix (not built).** Add a lazy "with our addition" counterfactual, built like `ForecastAlt::MakeLazy`. It is
keyed by the added permanent's name (an identity fold over copies), played the first time a lookahead line reaches the
opponent's turn with that permanent of ours on the battlefield when it was absent at forecast time, and memoised per
determinisation. It is the same game of the forecast side (same seed, same engine copy), with our board plus the
addition projected in, so its removal (Force of Vigor, Terastodon, Natural Order into Terastodon) can choose it. Gate
the replay on the forecast side's deck being able to remove that card type at all (a decklist scan, as
`ForecastAlt`'s "a side whose deck cannot remove ... read none of them"), so most lines pay nothing. Cost and
memoisation follow `ForecastAlt`'s laziness. Until this exists, the gap is theme 1 (the win-turn plateau): the win%
objective prices "cycle now" over "cycle later" only once the forecast can take the engine away.

### Gap B, set9 face: an added creature the forecast side can COPY (s9fix-deck item 5, 2026-12-29)

R13__Stompy__Merfolk__02 seq 55 (logs/duel/set9-review/Merfolk-Stompy.md): Stompy at 5 cast Natural Order -> Ghalta
(putting Craterhoof), all 8 worlds `win T5`; Merfolk's T5 Phantasmal Image copied the Craterhoof (haste, team pump,
trample) for lethal. Merfolk runs 4 Images (public list) and held 2 hidden cards. Same cause as Gap B: Merfolk's forecast
was played on the pre-turn board, so a sampled Image copies something that was there (or is not cast), and no world can
see the copied Craterhoof; all 8 worlds' root lists were identical. The fix shape above covers it if the "with our
addition" counterfactual's trigger also admits a forecast side whose decklist holds a COPY effect for a creature
(Phantasmal Image's enter-as-a-copy) or a steal, not only removal. The copy case is the costlier miss: the added creature
is not merely lost, it is turned against us on the same turn (haste via the copied ETB).

### Gap B: BUILT for noncreature additions (s9fix-cycgap item 1, 2026-12-29; `logs/duel/s9fix-cycgap.md`)

`MTG_DUEL_FC_ADD_CF` (heurarm `DUEL_FC_ADD_CF`, DEFAULT ON, a model completeness fix; `=0` = the forecast as made).
Not the separate lazy object the shape above proposed: the additions ride the land / hand counterfactual's set-keyed
cache (`ForecastRemovalAlt`), so a line that both removed one of their lands and added a Cyclone reads ONE game with both.
* `MakeForecast` / `FillForecast` records `Forecast::start_ours` (our projection numbers on the board the forecast was
  played against) and always builds the set-keyed maker.
* `RemovalCounterfactual` (the lookahead hook's read) lists each of our permanents that is not in `start_ours` and is
  eligible (`FcAddEligible`: ours, nontoken, nonland, PRINTED noncreature, not an Aura) as a `ForecastRemoval` with
  `dest = 8`, its projection (`SnapshotPerm`, Snapshot's per-permanent body), and the round it entered: `k` when
  `entered_this_turn` (our untap clears it, so it entered in the turn just played), else 1. The key packs that round
  and a hash of the projection (`FcAddKey`), so a cached game is a pure function of its key.
* The maker plays the same forecast game (same seed, sample, engine copy) and `PlayForecast` puts each addition on the
  forecast side's board at the start of its round (`InsertForecastAdditions`, then the type statics: under their
  Opalescence our Cyclone is a 5/5 there). Its hits (ForecastHit) are applied to the line as for any forecast turn.
* Stated approximations: a permanent added in round 2 is dated to round 1 when read at round 3 (the mark is gone by
  then); a line with an addition reads no H5 counter replay (as a land counterfactual).
* NOT covered: creatures (the Craterhoof copy face above, and an Emrakul put at the end step), and the other side's
  answers in OUR turn (a Force of Vigor pitched at our end step, the Wave + Opalescence loop at our begin combat): the
  forecast is the other side's turns only. See Gap D's residual below.
* Cost: one lazy forecast game per distinct addition set a lookahead line reaches inside the horizon, per forecast. For
  Cyclone that is the Cyclone at its round (at most one key per round). Enchanted Evening adds several enchantments a
  turn, and a Wave's fade count is part of the key, so EE's own-turn searches may build several per world: measure.

## Gap A, reverse face: the end-step window cannot value holding a card for next turn's sequencing (int12d verify, 2026-12-29)

Found by the int12d verification (`logs/duel/set7-review/VERIFY-int12d.md`, new misplay 3). Analysed by the s7fix-v12
agent (`logs/duel/s7fix-v12.md`, item 6). No code change.

**Symptom.** S7__Stompy__Cyclone__00 (gi 9750), r5 seq 82. Cyclone (B) was at 4 life with Unpredictable Cyclone in
play. It cycled Street Wraith in Stompy's end-step window (down to 2 life). The Cyclone walk hit another Street Wraith.
On its own turn Cyclone then drew Brainsurge, which stacked two Emrakuls on top. At 2 life it could no longer pay for
its last Wraith cycle. Holding the Wraith would have allowed Brainsurge, then the Wraith cycle onto the stacked Emrakul.

**What the window saw.** `window end-step: cycle Street Wraith [options=1 leaves=16 keys
2/0/10/0/1988/70/-148->10/10/13/3/2000/91/8]`: one option beside the pass, 16 leaves. The cycle's leaf ranks tier 10
against the pass's tier 2. The window scores "cycle now" on the leaf the walk reaches, across sampled libraries that
Cyclone has not stacked. It scores "pass" on a leaf that does not contain the own turn's "dig, then cycle onto the dug
card" sequence. That is the same missing crossing as Gap A, looked at from the window's side. The own-turn search
cannot see an end-step cast. The end-step window cannot see what the held card is worth in next turn's main phase.

**Why this is not a fix target on its own.** The line the verification names as better depends on the draw. It needed
Cyclone's NEXT draw to be Brainsurge, and Cyclone could not know that at the end step: its library had not been looked
at, and the Wraith cycle was the only dig available there. A clairvoyant win is not a regression (USER 10-13). What is
real is the structural asymmetry: the pass branch is priced without its best follow-up. The shared fix is Gap A's
crossing digit. Once the own-turn search and the window share one boundary, the window's pass leaf includes "untap,
draw, and cycle in main with whatever was drawn". Validate it as part of Gap A, not separately.

## Not a gap: Cyclone__Stompy__00 r2 seq 29-30 (Tarn crack after Brainstorm), int12d verify misplay 4

Cyclone (A) cast Brainstorm in r1 (seq 16) and put Long-Term Plans on top with Ulamog second. It drew Long-Term Plans
at r2. That made Ulamog the NEXT draw (r3), and the go-off was not reachable before r4. The r2 Scalding Tarn crack then
shuffled the library. The search does know the top it set up: `Library::KnownAt` positions survive the blind copy (the
s7fix-cyc doc: "the two put-back cards stay KNOWN on top"). Every world's root options at seq 29 start with the same
`land=Scalding Tarn + 30:Scalding Tarn(x1) ...` plans; the vote's `[exec-drop]` line confirms it. Shuffling away an
Ulamog that would have been drawn into hand, dead there before the go-off, is defensible play. It is not a
known-top modelling defect. The fetched Lounge entering tapped makes this a close call, but not a misplay that a
modelling fix would change.

## Gap C: an off-turn Cyclone walk never casts an Ulamog (set8 review, s8fix-cycee item 2, 2026-12-29)

**Symptom.** S8__Cyclone__EE__00 seq 96 (gi 9720). At EE's r7 end step Cyclone cycled Curator of Mysteries with a KNOWN
Ulamog, the Infinite Gyre on top (its own r5 Brainstorm put it there). The walk revealed Ulamog and bottomed it; the two
Street Wraith walks that followed cast Curator and Emrakul. A free Ulamog's cast trigger ("destroy target permanent")
could have destroyed the Parallax Wave EE had just cast, the card that exiled Emrakul before attackers on r7. No record
showed the walk (fixed for the log: s8fix-cycee item 3 emits it, with the reason below).

**What it is NOT.** Not the target menu. The shared chooser (`CastTriggerTargetClasses`, SpellEffects.h) offers every
permanent on the battlefield, either side, opposing hexproof/shroud excluded, and the duel provider orders the
opponent's permanents first (`DuelBase::CastTriggerTargetOrder`). On Cyclone's own turn an Ulamog's trigger can and does
target the other side's projections, and `CycloneProvider::FreeCastTakeDominated` proves the take dominant whenever
enough opposing targets exist. The reviewer's guess (a forced own target) does not apply.

**The cause.** The off-turn walk runs in the RESPONDER's own state (`opresp::CycleResolveOwn`, OpponentResponses.cpp,
inside the cycle option's `pay`), queued as an owner op and applied after the other side's turn. That state cannot reach
the active side's permanents, and its projections of them date from before the turn (the Wave cast this turn is not
there). So `FreeCastUnsupported` refuses a hit whose cast trigger acts on the other side (both Ulamogs) and the hit is
declined to the bottom: the stated gap in OpponentResponses.h "NOT OFFERED YET".

**Shape of a fix (not built: the first user of an untested exchange mechanism, and a two-state effect).**
1. The cycle option captures the walk's hit at menu time (a walk on a copy of the owner state; the first card sharing a
   type with the cycled card), so the follow-up below knows it is an Ulamog.
2. `Option::on_resolve_push` (DuelResponse.h; no option sets it today, DuelExchange.cpp's own note) returns one
   follow-up per opposing target class in the ACTIVE state (X's own permanents; Y's ability: the mirror of
   `OpposingUntargetable`; identical permanents folded; pairs for Ceaseless Hunger's two targets), `push_decider = 1`
   (Y), `push_may = true` ("decline" = the hit is not cast). Only when the Cyclone's projection is still on X's
   battlefield (a Force of Vigor in response makes the cycle a plain draw).
3. Each follow-up: `obj = Triggered`; `resolve` destroys / exiles the target in X's state
   (`ctrlinject::ApplyOwnerOp(Destroy|Exile)`, the route Force of Vigor's resolve uses); `targets_legal` re-checks it
   (CR 608.2b); `pay` (Y's state, after the cycle's own pay) takes the hit out of the bottom pile by number and free-casts
   it with the targeted trigger entry removed from Y's stack (the trigger's effect is X's `resolve`), then resolves Y's
   stack. `CycleResolveOwn` keeps declining the hit itself, so the decline child and the old line coincide.
4. The forced own-target case (fewer opposing targets than the trigger needs) stays declined, as
   `FreeCastTakeDominated` already treats it as a searched decline.
5. Tests: a DuelExchange unit test for a follow-up's `resolve` on X plus its `pay` on Y in path order (the exchange and
   DuelHold's H3b path both read `on_resolve_push`), and the seq-96 repro: the walk REVEAL must read "cast (free)" and
   EE's Wave must be gone before Cyclone's r7 combat.

## Gap D: "win T6" after an end-step cycle is a kill AFTER the opponent's turn (set8 review, s8fix-cycee item 4, 2026-12-29)

**Symptom.** S8__Cyclone__EE__00 r6 seq 83-86 (A = Cyclone, seed 10310021, gi 9720; 5 life, EE at 15, Ulamog the Infinite
Gyre the known top card, hand Curator, 2 Street Wraith, Brainsurge, Remand, Myriad Landscape, Mountain). The NC-K vote
played `{land=Mountain + 0:Unpredictable Cyclone}` (per-world `T6 T7 T6 T6 T6 T7 T7 T7`), Cyclone resolved, and A
cycled nothing in its turn. The review read the vote's "win T6" as a same-turn kill that only cycles could produce,
so it asked whether the cycles were lost between the vote and the executor.

**What the trace shows (two replays on the set8 binary, `build/scratch/s8fix-cycee/r1`, `r2`).**
* Nothing was lost between vote and execution. The world searches, the restricted rescores and the executor's line are
  the same plan (`[fd] T6 line win=6 ... phase pre=1 land=Mountain + Unpredictable Cyclone`, `POP committed (left 0)`).
  No breakpoint re-solve fired (no `ENTER #1`). Main 2 is not played: Cyclone is not a second-main deck
  (`GoldFishRunner::DeckUsesSecondMain`), so `TakeTurn(pre=0)` enters and returns.
* The T6 win needs no cycle in A's own turn. Under `MTG_FS_ROOT_DUMP=6 MTG_FS_ROOT_DUMP_SIM=1` every root that credits it
  prints `[fs-root] tail win=6 ... land=Mountain: Unpredictable Cyclone` (seven roots in A's r6) with NO `[fs-sim]`
  rollout between the scan and the tail. The tail is `FSLineTail`. It crosses into EE's notional turn through the
  BoundaryFan, whose H3 reaction digits (`DuelHooks.h` "THE NOTIONAL OPPONENT TURN'S REACTION AXIS", the same
  `OwnActionOptions` menu as the real window) cycle Curator and the Wraiths at EE's end step. The walk finds Emrakul,
  and its cast trigger grants an extra turn after EE's turn. That extra turn does not advance `turn_number` (USER
  2026-10-26: extra turns do not count), and `DepthAcrossTurn` gives the depth back, so the extra turn is a SEARCHED
  turn at depth 1 and its Emrakul attack is the kill, scored "T6".
* The executor did exactly that one round later in real labels: r7 B end step, seq 96, Curator then both Wraiths (5 to
  1 life), Emrakul cast, "round=7 side=A takes an extra turn". It failed for two modelled-away reasons:
  1. EE cast Parallax Wave in its r7 turn and exiled Emrakul in A's extra turn. EE's development forecast is played
     once per determinisation, before our turn, against the board we had then (Gap B), so no forecast line removes the
     Emrakul we add at its end step.
  2. The Curator walk bottomed the known Ulamog the Infinite Gyre (Gap C). Its free cast would have destroyed the Wave.

**The defect this exposes: the win-turn key cannot tell the two extra-turn timings apart.** "Cycle now, so the extra
turn follows T6 before EE acts" and "cycle at EE's end step, so the extra turn follows EE's turn" both score "T6". Only
the forecast's EE turn separates them, and Gap B makes that turn harmless to anything we add. Iterative deepening then
stops at d1, because a current-round win cannot be bettered. The cycle-now lines (`... Unpredictable Cyclone + Street
Wraith[keep]`, the searched seed) were scored in every root and every tail read `win=16`: 84 tails, no win within the
cutoff. Curator's {U} seed is never offered on this board: with both kinds of cycler held, the USER cycler rule
(`CycloneProvider` `curator_spare`) admits only the free cycler unless the spare mana also covers Brainsurge's {2}{U}.
So "Cyclone, then Curator into the known Ulamog, then the Wraiths, all before EE's turn" is not in the menu, and the
Wraith-first chain did not reach a credited kill. Why the Wraith chain scored no win is NOT established. The candidates
are the `FsChildCut` cutoff (a T6 already in hand), the chain's continuation after the first walk, and the life floor
of the second Wraith cycle (3 to 1). The next step is one more replay with `MTG_FSW_PATH=1 MTG_FSW_LINE=1` on that root.

**Shape of a fix (not built; three independent parts).**
1. Gap B's lazy "with our addition" forecast, extended to permanents we add at the opponent's end step (here the
   Emrakul). This is what would separate the two timings honestly, by letting EE's Wave answer the Emrakul.
2. Gap C, so the end-step walk can take the Ulamog. The model and the real window share one menu, so both decline it
   today, and the model's kill rests on Emrakul alone (15 power against 15 life).
3. A tie-break, never a prune: among equal win-turn lines, prefer the one whose kill comes before any opponent turn
   (`extra_turns_taken` gained before the crossing). This is ORDER among equals. It is a play change and needs a
   held-out duel A/B on the Cyclone pairings. Note that part 1 makes it mostly redundant.
None is contained: parts 1 and 2 are the existing deferred gaps, and part 3 touches the FSLine tie keys every deck
reads.

### Gap D: BUILT as a turn-order / label correction (s9fix-cycgap item 2, 2026-12-29; `logs/duel/s9fix-cycgap.md`)

Recurred in 4 of 6 set9 Cyclone-EE games. Not built as part 3's tie-break: the label itself was wrong.
`MTG_DUEL_GAINED_EXTRA_ROUND` (heurarm `DUEL_GAINED_EXTRA_ROUND`, DEFAULT ON; `=0` = the old labelling). When the
opponent's regular turn in a duel LOOKAHEAD crossing gained us an extra turn (the end-step walk into Emrakul), the next
turn is our next ROUND and the extra turn follows it with no opponent turn between (`GameState::AdvanceTurnCounter`'s
`regular_first`, in `SimulateEndAndStartNextTurn` and its rollout twin `GameEngine::RunTurnFrom`). This is the order
and label the real driver already uses (WP-C2: "round=T+1 ... takes an extra turn (gained on the other side's turn)").
The end-step line's kill now scores T+1, so a cycle-now kill in the current round strictly beats it; the old model's
phantom opponent turn after the extra turn is gone too. Inert outside a duel side's lookahead. Residual: EE's answers
inside our own turn (FoV pitched at our end step) are still not modelled, so the pass line is not punished there.
