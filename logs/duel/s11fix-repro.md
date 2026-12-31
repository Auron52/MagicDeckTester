# s11fix-repro: the three int13j repro concerns (2026-12-31)

Agent s11fix-repro. Branch `wip/s11fix-repro` off `origin/wip/ctl-int13j` (1488e2f33e = d84df32520 + the int13j record).
Evidence: the integrator's repro run (`build/scratch/int13j/run/main/`, binary c0b15cb545, play-identical to d84df32520),
set10 (`build/scratch/duel/set10/`), and this agent's single-game lane replays on `build/scratch/int13j/mtg-int13j`
(d84df32520) under `build/scratch/s11fix-repro/r{1,2,3,4}/` (`MTG_NCK_TRACE=1`; r1/r2/r4 also `MTG_DUEL_LA_TRACE` narrowed to
one candidate). Card facts from `src/cards/data/cards.json` (identical to set10's).

| concern | verdict | fix |
|---|---|---|
| 1 S10__Stompy__Merfolk__01 T2 Image | the s10fix item 2 fix took effect (Image copies Tide Shaper, not an Elf); the pick follows the vote, but the vote's lead rests on worlds 2/3, where the Image line survives a Craterhoof / Hornet Queen forecast that kills the near-identical (stronger) Master line: SUSPECTED model gap, not cleared | none; next repro named below |
| 2 S10__Merfolk__Cyclone__00 T3 Mistbinder | defensible at the vote's horizon: every line, Hexcatcher's included, wins T4 in all 8 worlds, and index order broke the tie; on public facts Hexcatcher + Mistbinder is weakly better | none here; owed = WP-C6's deploy-first order (already USER-ruled) |
| 3 S10__MBurn__Cyclone__01 EOT crack at "5" | the crack did not decide the game; the rule's reach count has a gap (Grim Lavamancer, Chandra) and its burn band held where holding saves nothing | `OpposingBoardReach` + `MTG_DUEL_EOT_LIFE_SAVE_ONLY` (DEFAULT ON) |


---

## Concern 1: S10__Stompy__Merfolk__01, Merfolk's T2 Phantasmal Image

**Did the s10fix-merfolk item 2 fix take effect? Yes.**
- set10's T2 Image copied Fyndhorn Elves. int13j's copies **Tide Shaper (card 47)**: `land=Island + 0:Phantasmal Image@47`.
- The opponent-creature copy lines are still offered. They are cands 9/10, `Phantasmal Image@700028`, which is a Stompy
  creature.
- With the copied creature now counted (FC_ADD_COUNTED), those lines read nw nw 7 nw 6 7 6 nw (4/8). They lost world 3,
  so they no longer lead.

**What the vote saw** (r1 replay, byte-identical to int13j: a=03745c23cdd4ad8a, b=75fa4a2a203897bb, batch
6592f0d63b57481c; err lines 5170-5210, `seed=10510042 T2 cands=13 bound=8 pick=1`):

| cand | line | per-world win turn | wins |
|---|---|---|---|
| 1 (picked) | Island + Image@47 (copy Tide Shaper) | nw nw 9 8 6 7 6 nw | 5/8 |
| 8 | Grove + Image@47 dig | nw nw nw 8 6 7 6 nw | 4/8 |
| 9 / 10 | Image copying Stompy's creature | nw nw 7 nw 6 7 6 nw | 4/8 |
| 11 | Island + Master of the Pearl Trident | nw on worlds 0-3, then bounded at k=4 (cannot beat 5) | <= 4/8 |
| 2 / 3 / 0 / 7 | Mistbinder / Vial lines | one world each | 1/8 |
| 4 | pass | worlds 6, 7 | 2/8 |

- The bound on Master is sound: nw on four worlds caps it at 4.
- **So the T2 Image pick rests on worlds 2 and 3**, where Image survives Stompy's next development turn and Master does
  not.

**Worlds 0, 1 and 3 forecast a T2 Craterhoof** (r1 LA trace on the Master line).
- Example, world 3: Natural Order -> Craterhoof Behemoth.
  - The attackers are Fyndhorn Elves and Llanowar Elves (6 each) plus Craterhoof (9).
  - Tide Shaper and Master both die blocking, and Merfolk goes 20 -> 1.
  - On T3 the same board kills (`exit alive=0 us=-19`) on every line the trace followed.
- World 2 forecasts Hornet Queen, and the Master line dies by T3 there as well.
- Yet in world 3 the Image line reads a win on **T8**. That comes from world 3's OWN search (`own k=3 depth=5 win=8`,
  err line 89), not from a scoring pass.
- World 2 reads **T9**, from a scoring pass at depth 3 only (`score c=1 k=2 want_depth=3 win=9`).
- The boards do not explain it.
  - In the Master line the trace shows `Tide Shaper(2) Master of the Pearl Trident(2)`. Stompy controls no Island, so
    Tide Shaper is a 1/1 pumped by Master.
  - In the Image line Merfolk has two 1/1 Tide Shapers (cards.json: Tide Shaper {U} 1/1, +1/+1 only while an opponent
    controls an Island), which are **weaker** blockers.
  - So the line that is worse against a Craterhoof swing reads "win on T8" where the stronger one reads "dead on T3".
    **I flag this as a suspected model gap, not cleared.**
- Note on world 2: its T9 reading is a depth-3 search reaching past its horizon. The leaf, not the forecast, is what says
  the line survives.

**Verdict: the fix took effect. The Image pick follows from the vote as scored, but that vote is suspect.**
- Image wins Merfolk's T2 because the search thinks it survives two forecasts in which the near-identical Master line
  dies.
- If those two readings are wrong, Image falls to at most 3/8 (worlds 4-6), while Master is unscored on worlds 4-7. The T2 choice would then be open between Image and
  Master, because Master's worlds 4-7 were never scored.
- I could not narrow it further within the replay budget. r4 (`MTG_DUEL_LA_TRACE_K=3`,
  `MTG_DUEL_LA_TRACE_CAND=land=Island + 0:Phantasmal Image@47`) printed nothing. `LaTraceOn` (DuelChannel.cpp ~4500)
  gates the CAND filter on `nck::t_filter.active`, which is set only during candidate SCORING. World 3's Image value was
  produced by that world's own (unfiltered) search, so the filter can never match it. I stopped r4 (my own run) once that
  was clear.

**Next repro** (one lane slot, ~35 min): the same job with `MTG_DUEL_LA_TRACE=1 MTG_DUEL_LA_TRACE_K=3` and **no** CAND
filter. That traces world 3's own search, where the Image line's survival past the Craterhoof turn will show.

**Fix: none.** The FC_ADD_COUNTED fix works. The open item is the world-2/3 survival reading above.
- A defect there would be in the lookahead's combat or forecast model, not in Merfolk's provider.
- The general remedy for a vote this fragile (5/8 vs a bound 4/8) is vote-adaptive K (`MTG_NCK_ADAPT_K`, default OFF,
  USER item 14), which needs its A/B.

**Speed note.** This one decision took Merfolk 1.6-1.8M cpu_ms in int13j and in r1 (`[duel-turn] round=2 side=B
cpu_ms=1820968 dev_ms=1224857`), about 30 min single-threaded. Two thirds of that is forecast development. That is far
outside the USER's 60 s/move ceiling (DUEL-SPEED 12-31).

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

---

## Replays (small-job lane, 1 slot, `--threads 1`, binary `build/scratch/int13j/mtg-int13j` = d84df32520)

| run | job / stop | extra env | digests | matches int13j |
|---|---|---|---|---|
| r1 | S10__Stompy__Merfolk__01, stop r2 | LA trace, CAND=Master of the Pearl Trident | a 03745c23cdd4ad8a, b 75fa4a2a203897bb, batch 6592f0d63b57481c | yes |
| r2 | S10__Merfolk__Cyclone__00, stop r3 | LA trace, CAND=Vodalian Hexcatcher + 0:Merfolk Mistbinder (printed nothing) | a c77c75d2ddaa0f28, b 43c5925aa09e2cec, batch 02b4d93028ff79f3 | yes |
| r3 | S10__MBurn__Cyclone__01, stop r5 | none | a 28a93cc7194b0635, b 3da05576def8da0e, batch 74e9f6fc74839339 | b yes (int13j's a and batch include r6) |
| r4 | S10__Stompy__Merfolk__01 | LA trace K=3, CAND=Image@47 | stopped by me: the filter cannot match an own-search value | n/a |

Unit tests: `s11fix-repro*` + `s10fix-cyc2*`, 10 cases, 2130 assertions, all pass (mini link against ctl-int13j's
objects). The full suite was not run, since only one lane build is allowed and the integrator's combined build covers it.

## Questions for the USER (defaults taken)

1. **EOT fetch life exception, refined** (cyc2's open Q1, `MTG_DUEL_EOT_LIFE_SAVE_ONLY`, DEFAULT ON in this branch).
   - The visible reach now counts Grim Lavamancer's graveyard ping and a planeswalker's face-damage ability. That part
     is a completeness fix, with no flag.
   - In the "+3 burn allowance" band, the fetch is held only when holding can actually save the point, i.e. not when a
     card in hand needs it as next turn's mana source.
   - On S10__MBurn__Cyclone__01 r5 this leaves the int13j play unchanged (crack).
   - Default: ON. `=0` keeps cyc2's band unconditionally.
   - Sub-question: should the +3 allowance scale with Burn's hand size? Default: no, it stays a fixed 3.
