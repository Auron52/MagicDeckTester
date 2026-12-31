# s10fix-forecast: the searching side's forecast of the OPPONENT'S NEXT TURN (set10 review items)

Agent s10fix-forecast, 2026-12-31. Branch `wip/s10fix-forecast` off `origin/wip/ctl-int13i` 240fc0995b.

- Commits: 7b851d929e (item 1/3 fix), 59a3e7573b (item 4 fix), and this record.
- Inference first: no build and no unit-test run. Every changed translation unit passes `g++ -fsyntax-only` (RC=0) with
  the int13i-heldup flags, through `logs/duel/s10fix-forecast-syntax.sh <files>`. The files checked:
  `src/duel/DuelChannel.cpp`, `src/duel/DuelRunner.cpp` (it includes `FcDiagMembers.inc`), `src/ai/TurnSolver.cpp` (the
  fold sites, and `Dominance.h`'s `sizeof(GameState)` assertion), and `test/unit/test_duel_forecast_threat.cpp`.
- Replays ran on the frozen set10 binary (`build/scratch/duel/set10/mtg.kab`, int13h tree) through the small-job lane.
  Their scratch is in `build/scratch/s10fix-forecast/r{1,2,3}`.
- No file of wip/duel-speed2 (`src/duel/DuelSpeed.h`) is touched.
- No forecast work is added. Both fixes change only how the lookahead APPLIES a forecast that is already played.
- **Owed at the build:**
  - the two new unit tests;
  - the single-game repros listed per item;
  - the `sizeof(GameState) == 2264` assertion on MSVC. It was measured on GCC only: an int16 between two vectors pads to 8
    on both compilers.

## The common mechanism: the forecast holds the lethal turn; the lookahead's reading of it loses it

The review read the opponent's next turn as under-stated in the FORECAST. For the game-deciding items, the forecast game
itself contains the lethal turn.

- **How to see it in the logs.** In a `[duel-dev]` line, `turns=N` with N below the horizon (3) means the forecast game
  ended early because the FORECASTER died in it. `PlayForecast` stops on a loss, and `[fc-read]` then reports
  `fc_turns=N`.
- **The perms field misled the review.** `perms` is `ft.end.perms.size()`: the side's whole board at the end of the turn,
  lands included (DuelRunner.cpp `DevForecastLog`). So an unchanged `perms=4` does not mean "cast nothing". In item 4 the
  board was Forest, Sol Ring, Mystic, Hoof both times, because Natural Order sacrificed an elf each turn.

| game, decision | `[duel-dev]` | what the forecast game did |
|---|---|---|
| R14__EE__Merfolk__02 r3 by=A (item 1) | `turns=1` | Merfolk casts its lord in main 1 and attacks; EE dies on forecast turn 1 |
| R14__Merfolk__EE__00 r5 by=B (item 1, seq 41) | `turns=1` | the same shape (a lord cast in main 1, then the attack) |
| R14__Merfolk__Stompy__02__leafmana r3 by=A (item 2) | `turns=1` | Stompy: Craterhoof + two Fyndhorns, 24 damage |
| S10__Stompy__Merfolk__00 r6 by=A (item 3) | `turns=1` | Merfolk's crack-back kills Stompy at 2 life |
| S10__Stompy__MBurn__01 r2 by=B (item 4) | `turns=2` | Stompy: NO → Craterhoof (10 damage), then NO → Craterhoof #2 (14): Burn dead on forecast turn 2 (replay 1, `MTG_DUEL_FC_TRACE`) |

So in each of these the searching side was handed a forecast that kills it, and its lookahead still scored survival. The
lookahead is `LookaheadOpponentCombatImpl` in src/duel/DuelChannel.cpp; each notional opponent turn is `one_turn` over a
`ForecastTurn`. Two distinct defects in it were found and fixed:

- **A. Pre-combat casts missing from the notional combat** (items 1 and 3).
- **B. A board neither forecast game had, after a mid-line source switch** (item 4).

Item 2 is the opponent's block model in our own turn (replay 3), and items 5 and 6 are not lookahead defects either.

## Fix A: the forecast turn's pre-combat casts are on the board for its combat (`MTG_DUEL_LA_PRECOMBAT_BOARD`, DEFAULT ON)

**Mechanism.** In `one_turn`, before the notional combat, `DevelopTo(s, tf->combat, prev, add)` added only the new
permanents that ATTACKED (haste). Everything else the forecast cast before combat came in at the turn's end
(`DevelopTo(tf->end)`), after the combat damage.

A plain lord travels as a live twin, "<name> (opp)". Snapshot's `LiveLordPT` takes the lord's bonus OUT of the attackers'
baked P/T, and the receiving board re-applies it only while the projected lord is present. So a lord cast in main 1
(summoning sick, not an attacker) was absent from the combat it pumps, and the attack hit for its unpumped damage in every
world.

- R14__EE__Merfolk__02 seq 40-44: 4 attackers plus the Lord make 15 against EE's 14. The lookahead read 11.
- R14__Merfolk__EE__00 seq 41-47: a Master of the Pearl Trident cast in main 1, then an 11-damage attack.
- S10__Stompy__Merfolk__00 seq 83-84: in the worlds that draw a lord or Vial one in, Tide Shaper hit for 1 at 2 life.

**Fix** (DuelChannel.cpp `LaPrecombatBoardOn`, inside `one_turn`):

- Every new permanent of the combat view enters before the combat.
- One that did not attack in the forecast is kept out of our notional declaration (`la_sick`): it is out of
  `any_attacker`, out of the hold-back candidates and out of `atk`.
- At the turn's end, nothing the combat view added is re-added once the combat or our reaction removed it (`pre_added`).
  This also fixes a latent duplication: a hasty attacker our Wave parked used to come back from the end view.

**Kind:** play change (a model correction of the other side's turn). DEFAULT ON; `=0` restores the int13i lookahead.

**Known approximation left:** `hold::Walk::AfterAttackers` (DuelHold.cpp) builds its own attacker list from untapped
creatures and does not know `la_held` / `la_sick`.

**Test:** "a lord cast before the forecast side's combat pumps that combat and does not attack"
(test_duel_forecast_threat.cpp).

- Setup: two Silvergill Adepts attack and a Lord of Atlantis is cast pre-combat. We start at 7 life.
- Expected: we end at 1. The old code gives 3, and the Lord attacking too would be lethal. The Lord is on the board at the
  end.

**Set10 seqs it should change:**

- R14__EE__Merfolk__02 seq 40-44: the worlds where Merfolk casts its lord now read EE dead.
- R14__Merfolk__EE__00 seq 41-47.
- S10__Stompy__Merfolk__00 seq 83-84: the lord worlds only.

**Repros:**

- R14__EE__Merfolk__02, `stop_after_round=3`. At A's (EE's) r3 main-1 vote, the lord worlds should read death, not a win.
  The vote should move off the lines that leave EE at the 15-damage attack.
- S10__Stompy__Merfolk__00, `stop_after_round=6`. At A's (Stompy's) r6 decision, the worlds that draw a lord or Vial one in
  should read death on the crack-back.

**What fix A does NOT cover in item 3:**

- The Fyndhorn attack is the attack rule (see item 6).
- The Mystic-vs-subset tie is s9fix-vote2 item 5 (one world decides main 2).

## Fix B: after a forecast-source switch, `prev` comes from the source the line read (`MTG_DUEL_LA_SWITCH_PREV`, DEFAULT ON)

**Mechanism.** Traced in replay 2 (`build/scratch/s10fix-forecast/r3`, S10__Stompy__MBurn__01 to r2, with
`MTG_DUEL_LA_TRACE=1 MTG_DUEL_LA_TRACE_K=0`).

A line that removes one of the forecast side's STARTING permanents makes the following notional turns read the forecast
played without it: a `ForecastAlt`, or the land / mana-creature counterfactual (`RemovalCounterfactual`). For turn k >= 2,
`prev` (what the side's board "already had", which `DevelopTo` never re-adds) was the previous turn of the NEW source. The
line's board, though, holds what the source it actually read at turn k-1 developed. So when the removal happens AFTER the
first notional turn:

- the new source's earlier developments were never added;
- being in `prev`, they never would be;
- the turn played on a board neither forecast game had.

In the trace:

1. Turn 1 is read from the main forecast. Craterhoof comes in and attacks: Burn 19 → 8.
2. Burn's next turn kills a Fyndhorn. Turn 2 switches to the elf-less game, whose turn 1 had put Ghalta, Apex Altisaur,
   Llanowar and Priest. Its turn-2 attackers were Ghalta, Apex and Llanowar.
3. The notional combat attacked with only the main game's Mystic + Hoof: `combat atk=2 ... us=1`. Burn survived at 1.

So every Burn line that delayed its elf kill a turn read "win T6". Killing the elf now read death at T4, because that line
reads the alternative from its first turn. That is the seq 27 root dump: `(no cast)` and `LUtS` read `win T6`, and every
`Skewer` row read `no win leaf=...227`, which is `kOppDeathBase - 4`, death at T4. The elf kill looked worthless, or even
harmful, for this reason.

**Fix:**

- A new line field, `GameState::duel_fc_src` (int16): -1 means main; i >= 0 means alternative i; -2 means the removal
  counterfactual.
  - It records the source the line's last notional turn read.
  - Turn k's `prev` is that source's turn k-1 when it differs from the source turn k reads.
  - The new source's developments then come in as new.
- The field is written only by the lookahead hook on search / rollout copies, so it is -1 in every real, goldfish, control
  and mulligan state.
- It is folded value-gated (only when not -1) beside `duel_fc_ctr`: in dominance::Build and in TurnSolver's four key
  builders. `FcDiagMembers.inc` lists it.
- `sizeof(GameState)` goes from 2256 to 2264 (measured with g++).
- A counter replay's chain (`duel_fc_ctr`) keeps its own source, as before.

**Approximations left:**

- What the old source developed stays on the board, because `DevelopTo` never removes. This is pessimistic for us: here,
  Hoof is joined by Ghalta + Apex.
- A removal counterfactual whose removal set grew between two turns uses the current counterfactual for the previous turn.

**Kind:** play change (a model correction). DEFAULT ON; `=0` restores the int13i lookahead. It adds no forecast work: an
alternative the previous turn read is already played and charged.

**Test:** "a removal after the first notional turn reads the alternative's board as new, not as already there".

- Setup: the main game develops one Adept. The alternative develops two, which attack on turn 2. Our line removes the
  starting Adept between the two turns.
- Expected: we die at 6. The old code left us alive at 2.

**Set10 seqs it should change:** S10__Stompy__MBurn__01 seq 23-28 (Burn r2 main 1 and main 2).

- The "delay the kill" lines lose their false `win T6`.
- Every line should now read death by T4. That is honest: the review could not build a line where Burn survives this
  draw.
- The choice then falls to the no-win ranking (USER question 1 below).

The same shape applies to S10__MBurn__Stompy__01 seq 31, where three Skewer targets read an identical `no win`. That
spot was not traced.

**Repro:** S10__Stompy__MBurn__01, `stop_after_round=2`, `MTG_DUEL_LA_TRACE=1 MTG_DUEL_LA_TRACE_K=0`. In B's round 2:

- no `fc_k=2` turn that lists Ghalta/Apex attackers should show `combat atk=2 ... us=1`;
- the seq 27 root dump should show no `win T6` row.

## Item 2 (R14__Merfolk__Stompy__02__leafmana seq 36): the opponent's BLOCK model in our own turn, not the forecast

Traced in replay 3 (`build/scratch/s10fix-forecast/r2`, `stop_after_round=3`, `MTG_DUEL_FC_TRACE=1 MTG_DUEL_LA_TRACE=1
MTG_DUEL_LA_TRACE_K=0`, window at A's r3). A played the same move as in set10 (both Speakers attack, B 17 -> 13).

**The forecast and its reading are right.** Sample 0's forecast: Craterhoof cast, then Fyndhorn x2 + Hoof attack
(7 + 7 + 10, `x_life=-3`). Every lookahead line that reads it dies: `fc_k=1 ... atk=[ Fyndhorn Elves (opp) Fyndhorn Elves
(opp) Craterhoof Behemoth (opp) ]` then `combat atk=5 ... us=-21`, so fixes A and B are not involved.

**Why the attack line read a win.** The surviving lines read a DIFFERENT forecast:

- `fc_k=1 ... atk=[ Elvish Archdruid (opp) ] end=[ Fyndhorn Elves (opp) ]` then `combat atk=2 ... us=13`. There are 149
  such reads.
- On those lines Stompy's board at the notional turn is Fyndhorn + Archdruid only. Priest of Titania and the other
  Fyndhorn are gone, and so are Merfolk's Speakers.

So, in OUR turn's combat, the search modelled Stompy BLOCKING the Speakers with its mana creatures and trading them. That
model is the non-clairvoyant block rule, `ctrlblock::RulePlan` (ai/Blocking.h 240-258): step 2 takes "a trade (both die)
when it is even or better". The forecast side's removal counterfactual then correctly reads a Stompy without that mana,
which cannot cast Craterhoof, so Merfolk survives and "wins T5-T6".

The real Stompy did not block. It had lethal next turn, and the review confirms it never threw away a mana elf. The block
rule decides "on combat facts only" (design 5.6), so it cannot know that the creature it trades away is the one its lethal
turn needs.

**Kind:** a heuristic in the OTHER side's model, the USER's "the bug is not always for the current player" case.
Nothing changed. USER question 4 below has the options.

**Expected after a fix:** world 0's attack candidate stops reading "win". The defensive line (no attack, Mistbinder +
Vial) is then the only one that survives B's T4, at 1 life.

## Item 5 (R14__Cyclone__EE__02 seq 57-65): revealed-card tracking is wired; most likely forecast POLICY (not verified)

**The known top is carried end to end, as far as the code reads:**

- Sterling Grove's activation resolves through `PerformTutor` with `tutor_to_top`. That sets `Card::m_public_known`
  (SpellEffects.cpp 526-535; Grove has no `tutor_top_hidden`).
- `Library::insert` marks known position 0.
- The export emits `known_top` (DuelWire.cpp 617-620).
- The import puts it on top with `NoteKnownAt(0)` (DuelProc.cpp 108-118).
- `DeterminiseSample` keeps it on top in every sample (DuelChannel.cpp ~3426-3434) under `t_nc_known`.

**Why the forecast then shows no lock.** A's pre-turn forecast of EE (`round=5 by=A`, sample 0) grows EE's board
`5 → 6 → 9` with no `hit=`. An Enchanted Evening cast with Opalescence out would kill every land (mana value 0 makes
them 0/0) and the perms count would fall, so the forecast EE did not cast it.

- **Most likely cause:** the forecast side optimises its own goldfish race against a PASSIVE Cyclone board
  (`PlayForecast`). Denying Cyclone's T5/T6 win has no value in that model, and wiping its own lands costs it.
- **Not verified.** A traced replay of this game to r5 costs about 4 h of CPU (B's r4 alone is 7,970,695 cpu_ms), so I
  did not spend the lane on it.
- **Kind:** policy (the opponent model), so a USER decision: see question 3.

## Item 6 (S10__Merfolk__MBurn__01 seq 62-64): the attack rule, not the forecast

- **Where the attack comes from.** With no world winning, the vote's no-win fallback ran. The real attack declaration is
  the standing attack exemption: `ctrlblock::HoldBackAttacker` / `TeamHeld`, ai/Blocking.h ~320-400.
- **Why it walks into the crack-back.** That rule holds back only an attacker the defender's blocks would kill for
  nothing. It has no defensive hold-back for surviving the crack-back.
- **Not a forecast defect, nothing changed.** Adding a defensive hold-back would add a heuristic to the attack rule, which
  is the USER's call: see question 2.

## USER questions (each with the default taken)

1. **No-win ranking by survival** (the EE-Merfolk item 2 question, framed, not decided).
   - Today a no-win world counts the same whether or not we survive the opponent's next turn. The vote keys treat all
     `no win` worlds as equal, and the no-win fallback is one sample (AIEngine.cpp ~6407).
   - Fixes A and B make many more worlds read honest deaths. So more decisions land in the all-no-win case, where the pick
     is decided by order or by one world. In S10__Stompy__MBurn__01 r2, after fix B, every Burn line reads death by T4.
   - Should "survives the next opponent turn" (or the death turn) rank no-win candidates?
   - Default taken: unchanged.
2. **A defensive hold-back in the attack rule** (item 6, and the Fyndhorn attack in item 3).
   - Should the standing attack exemption hold back attackers needed to survive an exactly lethal crack-back?
   - Default taken: unchanged.
3. **The forecast's opponent model** (item 5).
   - The forecast side plays a goldfish race against our passive board: at `budget_ms` 20 (not the 100 turn budget),
     one game per world, with no value for disrupting us.
   - A disruption-aware forecast (a forecast of X inside the forecast, or a worst-case model) would cost forecast work.
     That is lossy/policy and touches the speed directive.
   - Default taken: unchanged.
4. **The opponent's block rule trades away the creatures its own forecast lethal needs** (item 2).
   - In our turn's search the defender blocks by `ctrlblock::RulePlan`, which accepts an even trade. Stompy's Priest and
     Fyndhorn trade into Merfolk's Speakers.
   - The forecast counterfactual then has Stompy without the mana for Craterhoof, and every such line reads Merfolk
     surviving.
   - Proposed: a defender whose forecast kills us on its next turn does not trade or chump a creature that attacks or
     taps for mana in that turn, unless the block is needed to survive our attack. This is a heuristic in the
     opponent model; it needs an A/B and your agreement.
   - Default taken: unchanged (not implemented).
