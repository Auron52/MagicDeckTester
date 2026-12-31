# s11fix-repro: the three int13j repro concerns (2026-12-31)

Agent s11fix-repro. Branch `wip/s11fix-repro` off `origin/wip/ctl-int13j` (1488e2f33e = d84df32520 + the int13j record).
Evidence: the integrator's repro run (`build/scratch/int13j/run/main/`, binary c0b15cb545, play-identical to d84df32520),
set10 (`build/scratch/duel/set10/`), and this agent's single-game lane replays on `build/scratch/int13j/mtg-int13j`
(d84df32520) under `build/scratch/s11fix-repro/r{1,2,3,4}/` (`MTG_NCK_TRACE=1`; r1/r2/r4 also `MTG_DUEL_LA_TRACE` narrowed to
one candidate). Card facts from `src/cards/data/cards.json` (identical to set10's).

| concern | verdict | fix |
|---|---|---|
| 1 S10__Stompy__Merfolk__01 T2 Image | PENDING | PENDING |
| 2 S10__Merfolk__Cyclone__00 T3 Mistbinder | defensible at the vote's horizon: every line, Hexcatcher's included, wins T4 in all 8 worlds, and index order broke the tie; on public facts Hexcatcher + Mistbinder is weakly better | none here; owed = WP-C6's deploy-first order (already USER-ruled) |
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

**r3: what Cyclone's r5 main vote saw** (replay to round 5, Cyclone digest 3da05576def8da0e = int13j's; the
replay's batch digest 74e9f6fc74839339 differs only because it stops after r5). `seed=10500092 T5 cands=17 nowin=81
pick=0`:
- cand 0 `Mountain + Unpredictable Cyclone + cycle Street Wraith` reads 6 nw nw 5 nw nw 5 5: **a win in 4 of 8 worlds**,
  3 of them this turn. Its twins (Island instead of Mountain, and the #ctt variants) read the same.
- The best alternative, cand 1 `Steam Vents + Brainstorm + Long-Term Plans`, reads 2/8 (worlds 3 and 6). Every
  Brainstorm line reads 1/8. Pass, the bare land drops and the rest read 0/8.
- The Street Wraith cycle is the go-off itself. Per cards.json, Unpredictable Cyclone replaces a cycled nonland card's
  draw with an exile-until-shared-type and a free cast. So the 2 life were the price of a 50% kill this turn, under the
  USER's duel objective of win%. That is not a fetch-rule decision.
- In the real game the walk found Remand + Curator of Mysteries, and Cyclone died on Burn's r6 to exactly its 3 visible
  reach. **Verdict: defensible.** The game was lost to a coin the vote priced correctly, not to the end-step crack.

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

**Tests run:** this
branch's DuelProviders.cpp + both test files, linked against ctl-int13j's Release objects (`build/scratch/s11fix-repro/minitest.sh`,
small-job lane): `-tc="s11fix-repro*,s10fix-cyc2*"` -> 10 test cases, 2130 assertions, all pass.

---

## Concern 2: S10__Merfolk__Cyclone__00 T3, Mistbinder rather than Hexcatcher

**Correction to the int13j record.** The "cands=10" vote the record quotes is Cyclone's (B's), not Merfolk's. Merfolk's r3
main vote is err line 11205 of the integrator's run (`seed=10500071 T3 agree0=7 cands=51 pick=1`). The game is also not
set10's: it diverged at B's r1 (seq 5). int13j's Cyclone cracked Tarn on T1 and Brainstormed in main 1, where set10's
held it and Brainstormed on T2. So at r3 Cyclone has no Unpredictable Cyclone in hand, and the state the s10fix brief
described (Hexcatcher to stop the Cyclone) does not exist in this game.

**What the vote saw** (r2 replay, byte-identical to int13j: a=c77c75d2ddaa0f28, b=43c5925aa09e2cec, batch
02b4d93028ff79f3).
- Every line Merfolk could pick reads **T4 in all 8 worlds**. That includes cand 1 `Vial Silvergill + cast Mistbinder`
  (picked), cands 3-6 (Hexcatcher + Mistbinder, both orders, with and without the dig), and the Image lines.
- The only exceptions are cand 0 / 2 / 18 (Speaker + Silvergill, pass), which read T5 in world 1.
- After Merfolk's r3 attack Cyclone is at 12 with four lands. No world forecasts a Cyclone go-off at its r4, since
  Unpredictable Cyclone costs {3}{R}{R} and this Cyclone has no copy in hand. So every development line kills next turn,
  and the vote is a genuine **exact tie at its horizon**. Candidate index breaks the tie: cand 1 precedes cand 3.
- Hold-vs-deploy therefore never entered the vote. The s10fix-merfolk GY-replay fix (item 1) did not fire because there
  was nothing to counter.

**Verdict: defensible on the vote's own terms; a tie-break gap on public facts.**
- With every line winning on T4 in every world, Mistbinder loses nothing the search can see.
- On public facts cand 3 (`Vial Hexcatcher + cast Mistbinder`) is weakly better.
  - cards.json: Vodalian Hexcatcher ({1}{U} 1/1 Merfolk, Flash) also has "Other Merfolk you control get +1/+1", so cand 3
    puts two lords on the board where cand 1 has one.
  - Its "Sacrifice a Merfolk: Counter target noncreature spell unless its controller pays {1}" leaves a standing (soft)
    counter threat against the deck whose whole plan is one noncreature spell.
  - It gives up only Silvergill Adept's enter-the-battlefield draw.
- That is the USER's stated preference ("generally it would rather develop the Hexcatcher and just threaten the
  counterspell"), which WP-C6 (`docs/design/duel-hold-vs-deploy.md`) turns into a deploy-first ORDER. WP-C6 is not built.

**Fix: none in this branch.**
- The owed item is WP-C6's order in the Merfolk provider: on an exact vote tie, rank deploying Vodalian Hexcatcher ahead
  of other development against an opponent whose threats are counterable noncreature spells.
- That is a provider ORDER, not a prune, so no line is removed. It is already ruled by the USER and needs no question.
- It moves play, so it needs the normal validation, which a 4-replay lane budget cannot give.
- Note: the r2 LA trace (`MTG_DUEL_LA_TRACE_CAND=Vodalian Hexcatcher + 0:Merfolk Mistbinder`) printed no lines. The NC-K
  per-world score lines above carry the evidence instead.
