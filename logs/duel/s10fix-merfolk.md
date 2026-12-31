# s10fix-merfolk: set10 review, Merfolk group (2026-12-31)

Branch `wip/s10fix-merfolk` off `origin/wip/ctl-int13i` (240fc0995b). Inference only: no build, no unit run, no replay
(none was needed for a verdict). Every changed TU passes `g++ -fsyntax-only` with int13i-heldup's flags
(`logs/duel/s10fix-merfolk-syntax.sh`). Unit tests: `test/unit/test_s10fix_merfolk.cpp` (registered in CMakeLists.txt).

| item | commit | kind | default |
|---|---|---|---|
| 1 Hexcatcher hold / deploy vs Cyclone | 386e72d978 | model completeness fix (opponent-turn model) | `MTG_DUEL_HOLD_GY_REPLAY` ON (`=0` = A/B control arm) |
| 2 Image copies an Elf for Priest of Titania | 375f953ca7 | model completeness fix (forecast addition counterfactual) | `MTG_DUEL_FC_ADD_COUNTED` ON (`=0` = control arm) |
| 3 Trickster chump at 14 | none | verdict: a valuation consequence, not a block-search defect | USER question below |

## Item 1: S10__Merfolk__Cyclone__00 seq 36-38 (game-deciding)

**What the record shows.** At seq 36 (Merfolk T3), worlds 0-6 read `win T4` for every line: their forecasts of Cyclone's
r4 do not stop Merfolk's r4 attack. World 7 read **no win for all 111 root options**, the Hexcatcher lines included,
through 8 passes up to d5 with rollouts. World 7's forecast is the one where Cyclone's r4 stops Merfolk (Cyclone -> an
Eldrazi walk; `[duel-dev]` logs only world 0). The NC-K vote saw one plan only (`agree0=7 proposed=1 cands=1`), so the
Speaker line (v=1200) won on declared value against Hexcatcher (v=900).

**Mechanism (why the Hexcatcher lines read no win in world 7).** The hold-vs-deploy machinery IS built (W3-HOLD H2-H5,
`src/duel/DuelHold.cpp`). Merfolk's responder offers Hexcatcher's counter at each forecast cast in the notional
opponent turn. That covers the on-battlefield Hexcatcher, a flash Hexcatcher from hand, and a Vial put. The menu builders
are `opresp` CounterOptions (`OpponentResponses.cpp:2165-2270`). But `Walk::Events` read a GRAVEYARD counter with the H3
**struck model** only: the H5 replay was gated on `dest != 0`, i.e. Remand/Sink/Lapse. Under the struck model the
countered spell's own `produced` / `burn` / `hits` are removed, but everything the forecast side did *because* it
resolved stays:
- the later events of the same turn. Here that is the Emrakul that Cyclone's cycling trigger cast, a creature spell that
  Hexcatcher cannot counter;
- `ForecastTurn::extra`, Emrakul's extra turn ("not reacted to ... not counterfactual-replayed", `DuelChannel.h`);
- every later forecast turn.

So countering Unpredictable Cyclone changed nothing that mattered, every Merfolk line was equal in every world, and the
tie went to declared value.

**Fix (`src/duel/DuelHold.cpp` `GyReplayOn`, `Walk::Events`; `src/duel/DuelChannel.h` `PackStrike` / `StrikeTax` /
`StrikeTaxPaid` / `ForecastEvent::tax_paid`; `src/duel/DuelRunner.cpp` `RecordCast`, `StrikeTaxPaid`).**
- A graveyard counter now switches the line to the H5 counter counterfactual, as a returning counter does. The forecast
  side's own engine replays the game with the spell countered to the graveyard (the recorder already supported dest 0
  through `MoveCounteredSpell`). That turn's later events, combat and extra turns, and every later turn of the line, read
  the replay.
- A tax counter ("unless its controller pays {N}") carries N in the strike code (bits 26-29; a tax-0 code is the old code
  bit for bit, so Remand chains and their memo keys are unchanged). The replay's recorder lets the spell resolve when the
  forecast side can pay N at that point (`AvailableManaPool`, the same test as the own-turn Hexcatcher prediction
  `TurnSolver.cpp hex_countered`). This catches Seething Song's floating mana, mana creatures, and the land drop that
  the walk's `y_lands_ - y_spent_` estimate does not count. The walk then reads the counter as doing nothing: our card,
  Merfolk and mana are spent, the spell resolves, and no chain is kept.
- Unchanged:
  - pass-first order at every point and the idle pass, so no option is added or removed;
  - the model-inert fold (an inert event's graveyard counter still folds into pass);
  - the struck-model fallback with no replay available (develop_alt off; a land or addition counterfactual line).
- Budget: each replay is lazy, memoised per chain, and charged to the reading decision's finite budget
  (`ChargeCtrReplay`, P1; inert at an unlimited budget).
- Deterministic: the replay is a pure function of the frozen forecast inputs and the chain.

**Class.** A model completeness fix of the opponent-turn model, as `MTG_DUEL_FC_ADD_CF` was. It is a play change:
validate it as one. Default ON. `=0` restores the struck model for graveyard counters.

**Cost to watch.** A Hexcatcher-holding Merfolk line now pays one forecast replay per distinct strike chain it reads.
Before, the struck model cost nothing. The pairing most exposed is Merfolk vs Enchanted Evening: many counterable
noncreature casts per forecast turn. Read Merfolk's `[duel-turn] cpu_ms` / `dev_ms` there. The charge makes a finite
budget see it.

**Tests.**
- `PackStrike` / `StrikeTax` codes; `StrikeTaxPaid` against open and tapped Mountains.
- A hand-built Cyclone -> Emrakul (+ extra turn) forecast: the pinned Hexcatcher counter with no replay keeps Emrakul
  (documents the gap). With a replay it reads the replay: `duel_fc_ctr == {-1, PackStrike(1,0,0,1)}`, no Emrakul, life
  20, one Merfolk sacrificed. The pass line reads no replay.
- A replay that marks the tax paid: no chain, and the Cyclone resolves.

**Repro for the combined build.** Job `S10__Merfolk__Cyclone__00` from `build/scratch/duel/set10/manifest.json`,
`duel.stop_after_round` = 3, side A's T3 decision (seq 36-38).
- Expected: world 7 now finds a win for a line that has a Hexcatcher counter available on Cyclone's r4. That is
  Hexcatcher cast main 1 off Courtyard + Grove (a lord: +1/+1 to the attackers), or a flash Hexcatcher / Vial ambush held
  up. The NC-K vote then has >= 2 candidates (`cands>=2` in `[nc-k] ... T3`) and plays the Hexcatcher line on win share
  (8/8 vs 7/8). Merfolk does NOT end its turn with Hexcatcher in hand, 1 land open and the Vial tapped.
- Caveat: world 7's forecast content is not logged. If its Eldrazi came from something Hexcatcher cannot counter (an
  uncounterable cast, or a walk off a Cyclone already on the board), the row will not move. `MTG_DUEL_LA_TRACE=1` on
  that turn shows each crossing's forecast board.

## Item 2: S10__Stompy__Merfolk__01 seq 20 (probably game-deciding)

**Card facts (cards.json).**
- Priest of Titania: `{T}: Add {G} for each Elf on the battlefield` (`mana_per_creature_subtype: Elf`,
  `mana_per_creature_count_all: true`): both sides' Elves.
- Phantasmal Image enters as a copy (`enter_as_copy_of_creature`). The copy is the copied card plus Illusion
  (`SpellEffects.h:18901`).
- Terastodon {6}{G}{G}.

The real game counted the copy (4 Elves -> Stompy's exact 8 mana).

**Does Merfolk's model of Priest count Elves on both sides?** In the game state and in projections, yes
(`count_all`). But Merfolk's own lookahead never sees Stompy develop off that state. It reads Stompy's development
forecast, which was played BEFORE Merfolk's turn against a Merfolk board with no Elf. The only route by which a
permanent we add during the turn reaches the forecast is the addition counterfactual (S9FIX CYCGAP, `FcAddEligible`). It
admits only PRINTED NONCREATURE permanents ("a creature we add already fights the forecast's attackers in the lookahead's
own combat"). So the Elf copy was invisible: every Image->Elf line read Stompy on 7 mana (no T3 Terastodon), and the copy
looked like a free G source for Merfolk.

**The no-win readings.** In most worlds every line read `no win` through d5. Merfolk does not out-race Stompy's
forecast. The Image->#47 "wins" (worlds 2-6) come only from the rollout passes (`d1/rollout`, win T5-T8): noisy,
horizon-deep readings. Master of the Pearl Trident reading `no win` in 8/8 is the consistent reading, not a separate
defect. What tipped the vote was the Image->Elf rollout wins, which were optimistic exactly by the missing Priest mana
(and the copy's own G).

**Fix (`src/duel/DuelChannel.h/.cpp` `FcAddCounted`, `FcAddCountedSubtypes`, `ForecastRemovalAlt::add_counted`;
`src/duel/DuelLandForecast.cpp` `RemovalCounterfactual`; `src/duel/DuelRunner.cpp` MakeForecast).**
- MakeForecast records the creature subtypes that the forecast side's OPEN LIST counts on both sides (the
  `mana_per_creature_count_all` family). Using the decklist keeps this non-clairvoyant.
- A creature of ours that the line added, with such a subtype, is now an addition: nontoken, not a projection, the
  subtype read off its current characteristics (so an Image copy counts). The line reads Stompy's forecast replayed with
  it projected, through the same set-keyed lazy game and the same charges and admission as every addition.
- A list without such a card leaves `add_counted` empty, so every other matchup reads exactly what it read before.
- Stated scope: only the count-all mana family, the only opposing-creature counter on the small set's lists.

**Class.** A model completeness fix of the addition counterfactual. Default ON. `=0` keeps creatures out, as before.

**Tests.**
- `FcAddCountedSubtypes`: Stompy-like list -> {Elf}; burn list -> none.
- `FcAddCounted`: Elf yes; non-Elf, token, theirs no; an Image copying Fyndhorn Elves yes, though `FcAddEligible`
  rejects it.
- `RemovalCounterfactual`: an Elf added this turn plays nothing without `add_counted`, and with `{Elf}` reads a dest-8
  game at round 1.

**Repro.** Job `S10__Stompy__Merfolk__01`, `duel.stop_after_round` = 2, side B's T2 (seq 20-21).
- Expected: the Image->Fyndhorn/Llanowar/Priest lines now read Stompy's replay with the Elf. Its T3 Terastodon on
  Merfolk's Islands should show as hits.
- Merfolk then does NOT copy an Elf. Its likely play is Grove + Master / Mistbinder / Vial.
- Also look at the land: Merfolk played its second Island with Waterlogged Grove in hand. Terastodon then hit both
  Islands, its only lands.

## Item 3: S10__Merfolk__MBurn__00 seq 37 (minor): Trickster chump at 14

**Not a block-search defect, and not a tie.** The real block is `SearchBlocks` (`DuelChannel.cpp:2779`): it enumerates
every declaration (2 here: no block, Trickster chumps Swiftspear) and scores each with `DefenderLeaf` after the combat
damage. The leaf is a STATIC race, and the clocks rank before the board (`LeafScore::operator<`):
- both lines are tier 1 (losing the race);
- "their turns to kill me" is 14 after the chump against 12 without it: Swiftspear's 1 power after the prowess pump
  ends, and no public burn reach;
- so the chump wins strictly on `clock`, before the Trickster's 1/1 board term is read (`clock=14` in the
  `[duel-block]` line).

The valuation does not see that a 1-drop Merfolk becomes a 2-3 power attacker once the lords land. It is the same family
as s9fix-deck item 2: the calm-board mana key, `MTG_DUEL_LEAF_MANA`, DEFAULT OFF, a USER valuation. That key prices only
creature MANA, so it would not move this block. Nothing changed here. It is a USER-owned valuation question (below).

## USER question (default taken)

1. **Calm-board material in the block leaf (item 3).** At 14 life against a board that needs 12+ turns to kill us, the
   block leaf prefers 2 life to a 1/1 body (a future lord-pumped attacker), because its clocks rank before the board. The
   option: extend the s9fix-deck "calm" key (both lines calm = their clock > `MTG_DUEL_LEAF_MANA_CALM` turns) to rank
   board material before the clocks, behind a default-OFF lever, then A/B it. The cost: against Burn the 2 life is real
   reach. **Default: no change** (the leaf as is). It was minor here: Merfolk won the game.
