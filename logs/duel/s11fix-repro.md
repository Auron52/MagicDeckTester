# s11fix-repro: the three int13j repro concerns (2026-12-31)

Agent s11fix-repro. Branch `wip/s11fix-repro` off `origin/wip/ctl-int13j` (1488e2f33e = d84df32520 + the int13j record).
Evidence: the integrator's repro run (`build/scratch/int13j/run/main/`, binary c0b15cb545, play-identical to d84df32520),
set10 (`build/scratch/duel/set10/`), and this agent's single-game lane replays on `build/scratch/int13j/mtg-int13j`
(d84df32520) under `build/scratch/s11fix-repro/r{1,2,3}/` (`MTG_NCK_TRACE=1`; r1/r2 also `MTG_DUEL_LA_TRACE` narrowed to
one candidate). Card facts from `src/cards/data/cards.json` (identical to set10's).

| concern | verdict | fix |
|---|---|---|
| 1 S10__Stompy__Merfolk__01 T2 Image | PENDING | PENDING |
| 2 S10__Merfolk__Cyclone__00 T3 Mistbinder | PENDING | PENDING |
| 3 S10__MBurn__Cyclone__01 EOT crack at "5" | the crack did not decide the game; the rule's reach count has a gap (Grim Lavamancer, Chandra) and its burn band held where holding saves nothing | `OpposingBoardReach` + `MTG_DUEL_EOT_LIFE_SAVE_ONLY` (DEFAULT ON) |

PENDING sections are filled in below as the replays land.

---

## Concern 3: S10__MBurn__Cyclone__01, the end-of-turn crack against Burn

**Correction to the int13j record.** The crack took Cyclone from **6 to 5**, not 5 to 4. Timeline (int13j
`trace/S10__MBurn__Cyclone__01_gi9991_duel.json`):
- seq 67, r5 (Burn): Grim Lavamancer attacks, Cyclone 7 -> 6.
- seq 71-75, Burn's end step: Cyclone casts Brainsurge with its three other lands. It draws Long-Term Plans, Unpredictable
  Cyclone, Steam Vents and Emrakul, and puts back **Emrakul, Emrakul**.
- seq 76-77, then `[duel-resp] ... end-of-turn crack keys fetch=39 rule=crack` -> Mountain: 6 -> 5. The shuffle sends both
  put-back Emrakuls into the library.
- seq 78-84, Cyclone's r5: draws Street Wraith, plays Mountain, casts Unpredictable Cyclone {3}{R}{R} with all five lands
  (the fetched Mountain is the fifth source). It cycles **Street Wraith (pay 2 life): 5 -> 3**, and the walk reveals
  Remand and Curator of Mysteries, cast free.
- seq 89-90, Burn's r6: Searing Blaze with no land drop (1 to face, 1 to Curator), Grim Lavamancer exiles Fiery Islet and
  Skewer for 2: 3 -> 0. Burn had three Mountains, so 3 damage was its whole reach that turn.

**Did that 1 life decide the game? No.**
1. The Tarn was Cyclone's **fifth mana source for the Cyclone it cast next turn**: Island, Blood Crypt and Watery Grave on
   the battlefield, plus the Mountain drop. Holding it at the end step only moves the same 1 life to Cyclone's own main
   phase, at payment. The rule did exactly what the USER asked: "crack it as late as we can prior to needing the mana".
2. Cracking at the end step was also the **better** timing here. It shuffled away the junk put-back, the two Emrakuls
   (Brainstorm-and-shuffle). A hold would have drawn a known dead Emrakul on r5.
3. Five life would have survived Burn's r6: 3 damage leaves 2. The life that mattered was the **2-life Street Wraith cycle**
   at 5 in Cyclone's r5 main (seq 82). That is a searched play-vote decision, not the fetch rule. See r3 below for what
   that vote saw.

**The rule's threshold against the USER's words.** "Cracking at the end of the opponent's turn makes sense when we don't
use the mana ... We should only hold beyond the end of the opponents turn if we need the landfall." + "(or I guess if we
can't afford to pay the life we may also hold it)" + "(but that would be rare)". cyc2's definition: hold when
`life - 1 <= OpposingBoardReach + 3 vs a life-pressure deck`. Two gaps:
- **The reach count missed visible damage** (`DuelProviders.cpp OpposingBoardReach`). It read only `tap_ping_damage`, so
  Grim Lavamancer (`tap_graveyard_exile_damage` 2, while Burn's graveyard holds two cards) counted as its 1 power.
  Chandra, Torch of Defiance's +1 (2 to each opponent) counted as 0. Here Burn's graveyard held Skewer + Fiery Islet, so
  the true visible reach was 2 + 3 = 5 >= 6 - 1, and the definition as written should have HELD.
- **Holding in the burn band can save nothing when the fetch's mana is needed next turn.** "Can't afford to pay the life"
  only means something if not paying is possible. When a card in hand needs the fetch as a mana source on our coming
  turn, the point is paid there anyway. Holding then only gives up the shuffle before our draw, which is what a JUNK
  put-back wanted.

**Fix (commit below; `src/ai/duel/DuelProviders.{h,cpp}`, `test/unit/test_s11fix_repro.cpp`).**
- `OpposingBoardReach` now also counts:
  - a graveyard pinger (Grim Lavamancer: max(power, 2) while its controller's graveyard has >= 2 cards; one activation,
    since it taps);
  - a planeswalker's face-damage loyalty ability (`exile_top_cast_or_damage`, `face_damage`, `damage_any_gain_life`, at
    its current loyalty).

  This is a completeness fix of the defined rule, with no flag.
- `FetchLifeUnaffordable`:
  - within the **visible board's own reach** (`life - 1 <= board`), always hold. Paying puts us into the board's lethal,
    so our turn's search decides whether the point is spent.
  - In the **burn allowance band** (`board < life - 1 <= board + 3`, life-pressure opponent only), hold only while
    holding can save the point. Not when `FetchManaNeededNextTurn`: a nonland card in hand has MV exactly one more than
    our other sources. Those sources are non-fetch lands, nonland mana permanents, other held fetches, and +1 for a land
    in hand (the drop). Colours are not read.
  - `MTG_DUEL_EOT_LIFE_SAVE_ONLY`, DEFAULT ON. `=0` holds in the band regardless, which is cyc2's band.
- On this game's r5 board both changes together still CRACK, the same play as int13j: reach 2 + 3 = 5 >= 5, but
  Cyclone (MV 5) needs the Tarn as source 5. The reach fix alone would have held, and so drawn the Emrakul.
- Kind: a play change in a USER-ruled rule (cyc2's open Q1, the life exception's definition). It is a provider rule, so no
  search is added. Determinism: it is a pure function of the state.

**Unit tests** (`test_s11fix_repro.cpp`):
- reach: Lavamancer at 0 / 1 / 2 graveyard cards, our own graveyard ignored, Chandra +1 = 2;
- `FetchManaNeededNextTurn`: the r5 hand, no land drop, two other lands, a second held Tarn, Eldrazi never "needed";
- the r5 shape cracks, the same board with no need holds, 7 life cracks, the board-reach strict hold at 3 (burn and
  quiet), and a quiet opponent at 4 cracks.

cyc2's own tests (`test_s10fix_cyc2.cpp`) are unchanged: their hands are empty, so nothing is needed.
