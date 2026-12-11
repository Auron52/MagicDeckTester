# Enchanted Evening duel forensics: why EE loses its creature (and burn) matchups

Status: ANALYSIS (2026-12-11), no engine change. Engine = NC binary `build/scratch/duel/nc/binland/mtg` (996f4817c,
the set2 / ab4 binary). Data: replay set2 (105 duels, 5 per opponent, full timelines) and ab4 (1,195 duels, trace lines
only). Scripts and scratch: `build/scratch/duel/forensics/` (`ee_set2.py`, `classify.py`, `followup.py`, `ab4.py`,
`keep_mc.py`, `appendix.py`; probe replays in `probe/`). "Creature decks" = the creature13 grouping (boars,
creature_giving, critter, dragons, elementals, giants, hydras, landfall, merfolk, merfolkturns, snow, spirits, stompy);
"burn" = burn, modernrwburn, onedropburn; "other" = the remaining 5.

## 0. Summary

* **The USER's thesis holds in the engine's own results: once the Wave + Opalescence loop is live, EE does not lose to
  creature decks.** ab4, creature decks: combo live (a loop / sweep line fired) -> EE **250-3**; never live -> **124-398**.
  398 of 401 creature losses never had the loop live. set2: Wave by T4 and Opalescence by the next turn -> **11-1**;
  Wave by T4 without that follow-up -> **5-12**.
* So the losses are about **not getting the loop live in time**, and four mechanisms account for most of them:
  1. **The own-turn search does not value the lock (main mechanism).** EE's turn search ranks lines by its projected
     win turn. Inside that projection the opponent's next turn is a notional attack from the `[duel-dev]` forecast,
     then the ruling-7 sweep at the END step (`TurnSolver.cpp` `opponent_turn`: `t_opp_combat`, then
     `PerformWaveOpalSweep`). The begin-combat / after-cast loop (WP10e response windows, which the real duel does use)
     is not in it. So Opalescence cast now is worth nothing against an attack the forecast thinks EE survives, and
     nothing against one it thinks EE cannot survive. Either way a faster-goldfish or tied line wins. 5 of the 13
     creature losses with Wave by T4 had Opalescence castable the next turn and cast something else.
  2. **Wave counters run out before Opalescence lands, and a Wave holding linked exiles is never refreshed.** Counters
     go one per attacker (including 0/1 Plant tokens and 1/1 mana elves) plus one per upkeep. A Wave at 0 counters
     cannot loop (`LoopLive` needs >= 1). `PerformWaveOpalSweep`'s top-up refuses a Wave with linked exiles
     (`w.linked_exile_number != 0`) when no opposing creature is on the battlefield. So the Wave fades and the
     exiled creatures come back.
  3. **Keeps and bottoms are the generic goldfish ones.** EE has no keep table. Its profile uses the static rule with
     `curve_check: two_drop`, which mulligans **23% of Wave hands with 2-4 lands (30% with 3-4 lands)** because the
     hand has no card of MV <= 2. The goldfish bottomer throws away Opalescence, Wave or the only white source.
  4. **Root fallback when every line dies.** When every line is own-death (win=16), the executor drops the search and
     takes `FALLBACK lookahead`. That has no survival grading, so the order of the plans picks the line
     (critter gi196: Sterling Grove + Exploration instead of Opalescence at 2 life, facing 26 attackers).
* **Burn** (ab4 EE 16/180 = 8.9%): EE dies on round 3 (68 of 164 losses) or round 4 (61). About 2/3 of the damage is
  non-combat, which Wave cannot touch. EE's own shock and fetch life (about 2.5 per game) was larger than the final
  overkill in 10 of 13 set2 losses.

## 1. Per-game data

The full per-duel table for all 105 set2 duels is the appendix (section 7). Columns: keep, Wave in hand at T3/T4,
mana and white potential, cast turns, loops, opponent board and life, class. Definitions:
* **mana T<t>** = lands + land Auras on EE's battlefield at the start of its turn t, plus 1 when a land is in hand.
* **W** = white-capable lands (TG, Plains, Sunpetal, either fetch), plus `s` = Utopia Sprawls (colour not logged;
  counted as possible W).
* **Castable** = mana >= 4 and W + s >= 2. Turns are EE's own turn numbers.

## 2. Classification (set2; class rules in `classify.py`)

| class | creature W-L | burn W-L | other W-L |
|---|---|---|---|
| a0 no Wave, dead before EE's T4 | 0-4 | 0-5 | 0-1 |
| a1 no Wave card in hand T1-T4 | 11-10 | 0-2 | 7-6 |
| a2 Wave held, mana / WW short through T4 | 2-5 (+1 draw) | 0-2 | 1-3 |
| b Wave castable, not cast by T4 | 2-1 | 0-1 | 1-1 |
| c Wave cast by T4, not removed | 16-12 | 2-3 | 3-2 |
| d Wave cast by T4, then removed | 0-1 | 0-0 | 0-0 |
| total | **31-33-1** | 2-13 | 12-13 |

Per creature deck (set2 W-L, loss classes): boars 2-3 (a0 a2 c), creature_giving 3-2 (a1 a2), critter 1-4 (a2 c c c),
dragons 3-2 (a1 a1), elementals 3-2 (a0 a1), giants 4-1 (b), hydras 2-3 (a1 c c), landfall 3-1-1 (c), merfolk 3-2 (c c),
merfolkturns 2-3 (a1 a2 c), snow 4-1 (a1), spirits 1-4 (a1 a1 a2 d), stompy 0-5 (a0 a0 a1 c c).

**Class (c) split by follow-up (creature):** Opalescence cast by the turn after Wave: **11-1**. Not cast by then:
**5-12**. The 12 losses without it:
* **Opalescence castable and not cast:** 5 losses: critter gi2 (cast Enchanted Evening instead; forced),
  critter gi196 (Grove + Exploration; fallback), spirits gi72 (Grove + Presence; forced), stompy gi2 (Enchanted
  Evening), stompy gi72 (Presence, with the Plains held).
* **No Opalescence reachable:** 7 losses.
  * boars gi154 held Idyllic Tutor on T4 and T5 and cast Presence twice.
  * merfolk gi57 held two Sterling Groves.
  * hydras gi96 (both games) and merfolk gi96 come from one EE hand **whose mulligan BOTTOMED Opalescence**.
  * critter gi151 g18 and merfolkturns gi10 simply did not draw one.

The single loss with the follow-up (landfall gi170) is counter starvation: see M2.

**ab4 (1,195 duels; EE side only, from trace lines).** Caveat: ab4 holds only **89 distinct EE seeds** (one kept hand
each, reused against up to 27 opponents), so keep-related rates are clustered.

| creature decks (775 duels) | EE wins |
|---|---|
| all | 374/775 48.3% |
| loop live by round 4 / first live round 5 / round 6+ | 56/56 / 103/105 / 91/92 |
| loop never live | 124/522 23.8% |
| EE mulligans 0 / 1 / 2 | 56.4% / 42.9% / 29.4% |
| kept hand has Wave / no Wave | 60.1% / 44.3% |
| kept W sources >= 2 / < 2 | 51.2% / 40.7% |
| on the play / draw | 55.6% / 41.0% |

Loop live by round 4 happens in only 7% of creature duels (ever: 33%). Per-deck share of duels with the loop ever live:
creature_giving 0.12, merfolk 0.20, stompy 0.18, critter 0.25, spirits 0.27, dragons 0.28. These are the decks where
EE loses most (25-45%, except creature_giving at 75%, which EE beats on board).

## 3. Mechanisms, with evidence

**M1. The own-turn search gives the lock no value** (classes b and c; 5 or more of the 13 Wave-by-T4 creature losses,
and the giants (b) loss).
* *stompy gi72, EE T4* (probe replay, digests identical to set2: a 707a3e9a01a39673, b 981ee336c7c5d89d;
  `probe/B9__stompy__e072_g05.err`, `MTG_FD_TRACE`):
  * The position: hand Opalescence, Calming Verse, Enchanted Evening, Presence, Plains. Wave on the battlefield with
    3 counters. EE at 9 life. The `[duel-dev]` forecast reads `atk=1 / atk=4`.
  * The root's first line was `win=9`. The committed line was `[fd] T4 LINE win=8 | Presence {land=<none>} |
    Opalescence + Utopia Sprawl {land=Plains} | Idyllic Tutor`. The projection shows `opp_life=17` until T7: EE never
    dies in it, so card draw (a faster projected kill) beats the lock.
  * Real result: Presence, Plains held. R5 Wave exiles Fyndhorn Elves (counters 1, then 0 at the T5 upkeep).
    Opalescence lands on T5 with a dead Wave. R6 Natural Order -> Craterhoof, 13 damage. Opalescence on T4 would have
    had the loop live at R5 with 3 counters.
* *critter gi196, EE T4* (probe `B9__critter__e196_g15.err`): EE at 2 life against 26 attackers (`[duel-dev]
  atk=26`), hand with 2x Opalescence and 4 mana. `[fd] T4 LINE win=16`, `no-win NOT proven ... reach=T8`,
  `FALLBACK lookahead`, 119 candidates per pass with no survivor. EE cast Grove + Exploration. In the projection the
  opponent's notional combat runs before the only loop it models (the END-step sweep), so Opalescence cannot save EE
  there. In the real duel the begin-combat loop window would have exiled all 26 creatures (Wave at 3 counters).
* *giants gi154 T3*: Force of Vigor on Sol Ring instead of Wave (same {4}). The forecast said `burn=6 atk=2` against
  EE's 12 life. Actual damage: 12, dead on R4.
* *Same pattern in the counter use:* landfall gi170 R5 spends 2 counters on attacking **0/1 Plant tokens**. On T5,
  with Opalescence just cast and 1 counter, EE single-exiles Primeval Titan (temporary) instead of taking the loop
  macro. The Wave dies at the T6 upkeep and Titan and Phylath return. Own-turn Wave activations without Opalescence:
  14 in 10 creature duels (boars gi154 exiles a 0/1 Birds of Paradise on T3).
* Search records: in creature losses, EE's T3-T5 roots were "no pass committed" (forced / fallback) in 16 of 81 turns,
  against 3 of 93 in wins.

**M2. Counter starvation and the linked-exile hole** (4 of the 5 set2 creature losses in which Wave and Opalescence
were both on the battlefield).
* *stompy gi2 (the hole):* Opalescence on T5 with Wave at 1 counter, holding Worldspine Wurm 15/15 and Elvish
  Archdruid linked. The opponent has no creature on the battlefield and is at 2 life after R6.
  `PerformWaveOpalSweep` skips its top-up because `w.linked_exile_number != 0`. `LoopSweepOption` and the own-turn
  macro need an opposing creature target. So nothing refreshes the Wave: it fades on the T7 upkeep, both creatures
  return, and EE dies on R9.
  * Legal and better: blink the Wave with its last counter. The linked creatures return as new objects, and the
    fresh Wave (5 counters) loop-exiles them for good. The loop's own second cycle already handles returned creatures;
    the hole is only the first-cycle gate.
* *hydras gi96 g03, landfall gi170, stompy gi72:* the Wave reached 0-1 counters before or as Opalescence landed. The
  cause is one counter per attacker plus the upkeep clock.

**M3. Keeps and bottoms** (class a; 19 of 33 creature losses are a0/a1/a2). See section 4.

**M4. Mana / colour sequencing** (class a2):
* critter gi151 g00 held Wave from T1 to T5 with one white source. Its T1 Wooded Foothills fetched a basic Forest
  while TG was in hand; the g18 replay of the same hand fetched TG, cast Wave on T3, and lasted a turn longer.
* boars gi118 had no white source at all (Forests + Wild Growth).
* spirits gi165: see section 4.

## 4. Keep-policy input (USER decision on an EE duel keep table; NOT decided here)

* The rule in use is the profile's static path: lands 1-5, `curve_check two_drop` at 7 and 6 (needs >= 2 lands AND a
  nonland of MV <= 2), `stop_at 4`. EE's only MV <= 2 cards are Utopia Sprawl, Wild Growth, Exploration and Sterling
  Grove (13 cards).
* Monte Carlo of the rule (`keep_mc.py`, 200k hands):
  * It mulligans **36.8% of 7s**; 34.5% of those mulligans have 2-4 lands.
  * It mulligans **23% of Wave hands with 2-4 lands, 30% with 3-4 lands**.
  * **27% of kept 7s** hold no Wave, Idyllic Tutor or Sterling Grove.
* Observed: EE mulligans in 42% of creature duels (ab4). Win rate goes 56% -> 43% -> 29% at 0 / 1 / 2 mulligans
  (clustered on 89 seeds).
* set2 examples:
  * boars gi46 mulliganed Forest, Foothills, Foothills, Wave, Tutor, Tutor, Enchanted Evening.
  * spirits gi165 mulliganed Opalescence + 2 Tutors + 2 lands, then kept 5 and **bottomed Temple Garden** (its only W
    source) over Calming Verse and Enchanted Evening, keeping 1 land.
  * Bottoms that removed a combo piece: Opalescence in EE hand e096 (3 duels, all lost), Wave twice (elementals
    gi60, mill gi20).
* How often EE keeps a hand with no realistic T3/T4 Wave line: set2 creature duels in class a1 or a2 = 29 of 65 (14-15
  plus a draw). Class a1 alone is close to a coin flip (11-10); a2 (keep has Wave, mana or WW short) is 2-5-1.
* **Would a keep policy plausibly fix it? Partly.** It addresses a2 (white sources, land count), the curve-check
  mulligans, and the goldfish bottomer that discards combo pieces. It cannot address a1 (draws) or M1/M2. Rough size:
  if a third of the mulligans are avoidable (about 12% of games) at about 13 pp each, that is about +1.5 pp from
  mulligans alone, plus whatever better keeps add to Wave-by-T4 access. That is smaller than M1/M2 below.

## 5. Burn (shorter)

* ab4 EE 16/180 (burn 16.7%, modernrwburn 5%, onedropburn 5%). Loss rounds: R3 68, R4 61, R5 24 of 164. set2: 2-13.
* What kills EE: noncombat damage is about 2/3 of the total (set2 sums: burn 72 noncombat vs 34 combat; modernrwburn
  71 vs 57; onedropburn 95 vs 44). Wave and the loop only touch the combat third.
* EE's own shock and fetch life averaged 2.5 per game and exceeded the final overkill in 10 of 13 set2 losses, so it
  usually decided the death turn. It rarely decided the game, since burn has reach left over.
* Kept Wave does not help (2/48 in ab4). In this list the matchup is structural; the levers are small (section 6, fix 5).

## 6. Proposed fixes, ranked by expected wins (all need the normal A/B; none is built)

1. **Model the live loop in the own-turn projection's opponent turn.** When Wave + Opalescence are live in a
   projection, run the loop before `t_opp_combat` (as the real begin-combat window does), not only at the end step.
   Also give the projection the loop's legality condition (>= 1 counter), so keeping a counter has value. This is a
   fidelity fix (the real duel already takes that window), not a heuristic.
   * Addresses M1 + M4-fallback + part of M2: the 5 "Opalescence castable, not cast" losses, critter gi196, landfall
     gi170's counter use, and the 0/1-token exiles.
   * Expected: several of set2's 12 (c) creature losses, in the order of +5-8 pp in creature matchups. The loop-live
     table says each converted game is nearly a sure win.
2. **Close the linked-exile hole.** In `PerformWaveOpalSweep`'s top-up and in the `LoopSweepOption` / own-turn macro
   gates, allow the cycle when the Wave's links are opponent creatures: blink, then loop the returned creatures.
   Under Opalescence a Wave with >= 1 counter then never fades. Rules-correct (CR 607.2a / 400.7).
   * Expected: rare but decisive (stompy gi2: B at 2 life). About +1 per 65 set2 creature duels. Cheap.
3. **EE duel keep policy** (USER-owned, section 4). Either a duel keep table, or a rule such as: 2-4 lands with >= 2
   white-capable sources and any of Wave / Opalescence / Idyllic Tutor / Sterling Grove; no `two_drop` check. Plus a
   bottomer that never bottoms the last Wave / Opalescence / white source.
   * Expected: +1.5 pp or more from mulligans, plus better a2 / combo access.
4. **Rank own-death ties** so that, when every line dies, the plan that survives the most of the forecast (or exiles
   the most attackers) wins over plan order. Mostly subsumed by fix 1.
5. **Burn:** a provider-level land-timing tweak against a burn opponent (TG tapped / no fetch when the colour is not
   needed this turn). It would move the death turn in about 10 of 13 set2 losses, but should only convert a few games.
6. (Not a fix: the forecast's single determinisation underestimates bursts such as Natural Order -> Craterhoof and
   Bolts. K > 1 was measured flat in ab4 (USER Q3, K stays 1). Fix 1 matters more, because the loop answers bursts.)

A bigger run is not needed for this diagnosis. Fixes 1-2, once built, need the usual EE A/B (ab4 shape).

## 7. Watch list (viewer `/duel-replay`, set2)

| key | what to look for |
|---|---|
| set2__B9__stompy__e072_g05_gi72 | T4: Presence and a held Plains instead of Opalescence (Wave at 3); R5 last counters on 1/1 elves; R6 Craterhoof |
| set2__B9__critter__e196_g15_gi196 | T4 at 2 life: Grove + Exploration with Opalescence castable and Wave at 3; R5 26 attackers |
| set2__B9__stompy__e002_g15_gi2 | T5-R6: Opalescence + Enchanted Evening lock, B at 2, Wave at 1 holding Wurm and Archdruid; R7 the Wave fades and they return |
| set2__B9__landfall__e170_g19_gi170 | R5 Wave counters spent on 0/1 Plant tokens; T5 Opalescence, then a single exile of Primeval Titan with the last counter |
| set2__B9__hydras__e096_g03_gi96 | mulligan bottoms Opalescence; Wave spends a counter per hydra; Opalescence arrives T6 with 0 counters |
| set2__B9__boars__e046_g11_gi46 | 7-card Wave + 2 Tutor + 3-land hand mulliganed (no 2-drop) |
| set2__B9__spirits__e165_g14_gi165 | mulligan to 5, bottoms Temple Garden, Wave stuck with no white source |
| set2__B9__giants__e154_g03_gi154 | T3 Force of Vigor on Sol Ring instead of Wave; dead R4 |
| set2__B9__critter__e151_g00_gi151 | T1 Foothills fetches Forest with TG in hand; Wave stranded T1-T5 (compare g18) |
| set2__B9__onedropburn__e170_g01_gi170 | burn: dead on R3; how much was EE's own shock and fetch life |

## 8. Appendix: per-duel table (set2, 105 duels)

`P/D` = EE on the play / draw. mana = potential (W + Sprawls). Opp = opponent creatures / total power, life, at the
start of EE's turn.

| key (set2__B9__...) | res | P/D | mull | kept (bottomed) | Wave in hand T3/T4 | mana T3/T4 (W) | Wave | Opal | EEv | loop | opp T3 / T4 (cr/pow, life) | class |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| burn__e029_g00_gi29 | L4 | P | 0 | Ft,Grove,F,CV,F,Hth,Grove | 0/1 | 3(2+0s) / 5(2+1s) | - | - | - | - | 1/2,20 / 2/4,20 | b |
| burn__e172_g03n_gi172 | L3 | D | 0 | CV,Pres,Ft,F,Expl,WG,Ft | 0/0 | - / - | - | - | - | - | - / - | a0 |
| burn__e186_g01_gi186 | W8 | D | 0 | Hth,Grove,Wave,Opal,WG,TG,Spr | 1/0 | 4(1+1s) / 5(2+1s) | 3 | 4 | 6 | - | 2/4,20 / 0/0,18 | c |
| burn__e192_g01n_gi192 | L6 | D | 0 | TG,Opal,WG,Expl,Opal,F,WG | 0/0 | 5(1+1s) / 6(2+1s) | - | 3 | - | - | 2/4,20 / 2/4,18 | a1 |
| burn__e196_g07_gi196 | W6 | D | 0 | TG,Opal,Spr,Tut,FoV,F,FoV | 1/1 | 4(1+1s) / 5(2+1s) | 4 | 3 | - | 1 | 2/3,20 / 3/5,20 | c |
| modernrwburn__e038_g09_gi38 | L4 | D | 0 | Pres,TG,Hth,FoV,Tut,Grove,TG | 1/0 | 3(2+0s) / - | - | - | - | - | 2/3,18 / - | a2 |
| modernrwburn__e063_g02_gi63 | L3 | P | 0 | Opal,Spr,Ft,Grove,WG,Ft,TG | 0/0 | 6(2+1s) / - | - | 3 | - | - | 2/4,17 / - | a0 |
| modernrwburn__e102_g01n_gi102 | L4 | D | 2 | FoV,FoV,Spr,Pres,F,F,WG (FoV,FoV) | 1/0 | 5(1+1s) / - | 3 | - | - | - | 1/1,16 / - | c |
| modernrwburn__e151_g18_gi151 | L6 | P | 1 | Ft,F,WG,Pres,Wave,F,TG (F) | 1/0 | 4(2+0s) / 5(2+0s) | 3 | - | 5 | - | 2/3,15 / 0/0,10 | c |
| modernrwburn__e191_g00_gi191 | L4 | P | 0 | Ft,Expl,TG,EEv,FoV,Grove,EEv | 0/0 | 3(2+0s) / 3(2+0s) | - | - | - | - | 3/4,15 / 3/4,12 | a1 |
| onedropburn__e085_g01n_gi85 | L3 | P | 0 | Spr,Pres,F,CV,EEv,Spr,TG | 0/0 | 5(1+2s) / - | - | - | - | - | 3/4,18 / - | a0 |
| onedropburn__e102_g14n_gi102 | L7 | D | 2 | FoV,FoV,Spr,Pres,F,F,WG (FoV,FoV) | 1/1 | 5(1+1s) / 6(0+2s) | 3 | - | - | - | 2/3,20 / 1/4,20 | c |
| onedropburn__e168_g17_gi168 | L3 | D | 0 | Opal,Wave,Ft,Spr,Ft,Pres,Ft | 0/0 | - / - | - | - | - | - | - / - | a2 |
| onedropburn__e170_g01_gi170 | L3 | D | 2 | Grove,Ft,F,Pres,P,TG,ORing (F,P) | 0/0 | - / - | - | - | - | - | - / - | a0 |
| onedropburn__e188_g03n_gi188 | L4 | D | 2 | F,Spr,EEv,FoV,Spr,EEv,TG (FoV,Spr) | 0/0 | 4(1+1s) / - | - | - | - | - | 2/4,17 / - | a0 |
| boars__e037_g10_gi37 | W7 | P | 0 | F,CV,Tut,Spr,Wave,F,ORing | 1/1 | 4(0+2s) / 5(0+2s) | 4 | 5 | - | 1 | 1/2,20 / 3/2,18 | c |
| boars__e046_g11_gi46 | L4 | D | 1 | Grove,Ft,FoV,Tut,TG,EEv,TG (Ft) | 0/0 | 4(2+2s) / - | - | - | - | - | 4/4,16 / - | a0 |
| boars__e118_g11n_gi118 | L4 | D | 0 | EEv,FoV,F,Expl,WG,F,WG | 1/0 | 4(0+0s) / - | - | - | - | - | 4/4,16 / - | a2 |
| boars__e154_g17n_gi154 | L6 | D | 1 | TG,Pres,Hth,Pres,FoV,Wave,Spr (FoV) | 1/0 | 4(3+1s) / 4(3+1s) | 3 | - | - | - | 3/5,16 / 0/0,16 | c |
| boars__e186_g04n_gi186 | W5 | D | 0 | Hth,Grove,Wave,Opal,WG,TG,Spr | 1/0 | 4(2+1s) / 5(3+1s) | 3 | 4 | - | 1 | 1/0,15 / 1/0,12 | c |
| creature_giving__e013_g00n_gi13 | W6 | P | 0 | Hth,F,F,FoV,FoV,Sun,Grove | 0/1 | 3(2+0s) / 4(2+0s) | 4 | - | 5 | - | 2/4,17 / 3/4,17 | c |
| creature_giving__e021_g13n_gi21 | L5 | P | 0 | EEv,TG,TG,WG,CV,FoV,Hth | 0/0 | 5(3+1s) / 6(3+1s) | - | - | 3 | - | 2/1,17 / 1/0,17 | a1 |
| creature_giving__e079_g10_gi79 | L5 | P | 2 | Wave,CV,F,TG,EEv,Tut,Ft (F,EEv) | 1/1 | 2(2+0s) / 2(2+0s) | - | - | - | - | 0/0,20 / 1/4,18 | a2 |
| creature_giving__e120_g13_gi120 | W9 | D | 2 | Ft,EEv,F,Pres,TG,EEv,CV (EEv,CV) | 1/1 | 3(2+0s) / 3(2+0s) | 7 | - | 8 | - | 2/1,17 / 2/1,17 | a2 |
| creature_giving__e159_g01n_gi159 | W5 | P | 0 | WG,Opal,F,CV,FoV,Grove,F | 0/0 | 5(1+1s) / 5(1+1s) | - | 3 | - | - | 2/4,17 / 3/4,11 | a1 |
| critter__e002_g04n_gi2 | L5 | D | 2 | Grove,P,Hth,Tut,EEv,Wave,Spr (EEv,Grove) | 1/0 | 5(3+1s) / 5(3+1s) | 3 | - | 4 | - | 4/5,22 / 3/4,22 | c |
| critter__e151_g00_gi151 | L5 | P | 1 | Ft,F,WG,Pres,Wave,F,TG (F) | 1/1 | 4(1+0s) / 5(1+0s) | - | - | - | - | 2/3,21 / 4/5,23 | a2 |
| critter__e151_g18_gi151 | L6 | P | 1 | Ft,F,WG,Pres,Wave,F,TG (F) | 1/0 | 4(2+0s) / 5(2+0s) | 3 | - | 4 | - | 2/3,21 / 1/1,21 | c |
| critter__e167_g16_gi167 | W8 | P | 2 | Spr,F,Wave,F,TG,Hth,Wave (F,F) | 1/1 | 3(2+1s) / 4(2+1s) | 4 | 5 | 7 | 2 | 2/3,21 / 2/3,21 | c |
| critter__e196_g15_gi196 | L5 | D | 0 | TG,Opal,Spr,Tut,FoV,F,FoV | 1/0 | 4(2+1s) / 4(1+1s) | 3 | - | - | - | 12/13,33 / 26/27,51 | c |
| dragons__e098_g09_gi98 | L5 | D | 0 | ORing,F,Hth,Opal,Hth,WG,FoV | 0/0 | 3(2+0s) / 4(3+0s) | - | 4 | - | - | 1/2,20 / 2/8,20 | a1 |
| dragons__e113_g06_gi113 | L6 | P | 0 | EEv,Opal,TG,Hth,Tut,Hth,Grove | 0/0 | 3(3+0s) / 4(3+0s) | - | 6 | 5 | - | 0/0,20 / 1/2,20 | a1 |
| dragons__e132_g08n_gi132 | W6 | D | 0 | Hth,TG,P,Tut,Pres,FoV,WG | 0/1 | 4(2+0s) / 5(3+0s) | 4 | 3 | - | 1 | 0/0,20 / 1/2,17 | c |
| dragons__e141_g16_gi141 | W8 | P | 0 | Pres,Hth,Opal,F,EEv,Spr,P | 0/0 | 4(2+1s) / 5(2+1s) | - | 3 | 4 | - | 0/0,20 / 1/2,17 | a1 |
| dragons__e146_g19_gi146 | W7 | D | 0 | Ft,EEv,FoV,F,CV,P,Grove | 1/1 | 3(2+0s) / 4(2+0s) | 4 | 5 | 6 | 1 | 0/0,20 / 0/0,20 | c |
| elementals__e005_g01n_gi5 | L4 | P | 0 | F,Expl,FoV,WG,Opal,Grove,TG | 0/0 | 3(1+0s) / 4(1+0s) | - | - | - | - | 2/2,20 / 3/3,20 | a1 |
| elementals__e060_g04n_gi60 | W8 | D | 2 | Wave,EEv,Spr,Expl,ORing,Spr,Hth (Wave,ORing) | 0/0 | 4(1+2s) / 5(1+2s) | - | 7 | 4 | - | 4/4,18 / 6/5,17 | a1 |
| elementals__e066_g01_gi66 | L4 | D | 0 | Opal,FoV,F,Ft,WG,F,Ft | 0/0 | 4(3+0s) / - | - | 3 | - | - | 3/1,20 / - | a0 |
| elementals__e141_g18n_gi141 | W6 | P | 0 | Pres,Hth,Opal,F,EEv,Spr,P | 0/0 | 4(2+1s) / 5(3+1s) | - | 3 | 4 | - | 2/1,19 / 3/1,15 | a1 |
| elementals__e158_g17_gi158 | W6 | D | 0 | Opal,Grove,Spr,TG,FoV,P,Wave | 1/0 | 4(2+1s) / 4(2+1s) | 3 | 4 | 5 | 1 | 3/2,20 / 1/1,20 | c |
| giants__e032_g18n_gi32 | W9 | D | 0 | F,Pres,Opal,Grove,Wave,Expl,TG | 1/1 | 2(1+0s) / 2(1+0s) | 5 | 6 | 8 | - | 1/3,20 / 2/6,20 | a2 |
| giants__e057_g18n_gi57 | W9 | P | 0 | EEv,TG,TG,Grove,Pres,Grove,FoV | 0/0 | 4(3+1s) / 5(4+1s) | 7 | 8 | 4 | - | 0/0,20 / 0/0,20 | a1 |
| giants__e063_g19n_gi63 | W7 | P | 0 | Opal,Spr,Ft,Grove,WG,Ft,TG | 0/0 | 6(2+1s) / 6(2+1s) | 5 | 3 | 6 | - | 0/0,20 / 0/0,18 | a1 |
| giants__e121_g14_gi121 | W7 | P | 0 | P,Spr,Opal,F,Ft,Pres,P | 1/1 | 4(3+1s) / 6(3+2s) | 5 | 3 | - | 2 | 0/0,20 / 0/0,17 | b |
| giants__e154_g03_gi154 | L4 | D | 1 | TG,Pres,Hth,Pres,FoV,Wave,Spr (FoV) | 1/0 | 4(3+1s) / - | - | - | - | - | 2/6,20 / - | b |
| hydras__e033_g17n_gi33 | L5 | P | 1 | Spr,Tut,Ft,Hth,F,Sun,Hth (F) | 0/0 | 4(2+1s) / 5(3+1s) | - | - | - | - | 0/0,20 / 0/0,20 | a1 |
| hydras__e045_g02_gi45 | W8 | P | 0 | Opal,Spr,Hth,Tut,TG,WG,FoV | 1/1 | 4(2+1s) / 4(2+1s) | 4 | 3 | 7 | 1 | 0/0,20 / 1/0,20 | c |
| hydras__e096_g03_gi96 | L8 | D | 1 | Expl,Wave,EEv,Ft,Opal,P,Hth (Opal) | 1/0 | 4(3+0s) / 6(4+0s) | 3 | 6 | 4 | - | 0/0,20 / 1/0,20 | c |
| hydras__e096_g05_gi96 | L7 | D | 1 | Expl,Wave,EEv,Ft,Opal,P,Hth (Opal) | 1/0 | 5(4+0s) / 6(4+0s) | 3 | - | 4 | - | 1/0,20 / 1/0,20 | c |
| hydras__e116_g07_gi116 | W8 | D | 0 | Grove,Ft,Expl,Grove,Sun,CV,Hth | 0/0 | 3(2+0s) / 4(3+0s) | 5 | 6 | 7 | - | 0/0,20 / 1/0,20 | a1 |
| landfall__e008_g01n_gi8 | W8 | D | 2 | F,EEv,Opal,Tut,Hth,Opal,ORing (EEv,Opal) | 0/0 | 3(1+1s) / 3(1+1s) | - | 6 | 8 | - | 0/0,20 / 0/0,20 | a1 |
| landfall__e157_g14_gi157 | W15 | P | 0 | TG,Spr,EEv,Grove,Sun,TG,EEv | 0/0 | 4(3+1s) / 5(4+1s) | - | 4 | 6 | - | 0/0,20 / 0/0,20 | a1 |
| landfall__e163_g08_gi163 | W9 | P | 0 | Sun,FoV,TG,F,Pres,Hth,Grove | 1/1 | 3(2+0s) / 5(3+1s) | 5 | 8 | - | - | 0/0,20 / 0/0,20 | b |
| landfall__e165_g08_gi165 | D15 | P | 2 | Spr,F,EEv,Spr,CV,TG,Wave (EEv,TG) | 1/1 | 2(0+1s) / 3(0+2s) | 6 | 15 | 8 | - | 0/0,20 / 0/0,20 | a2 |
| landfall__e170_g19_gi170 | L8 | D | 2 | Grove,Ft,F,Pres,P,TG,ORing (F,P) | 0/1 | 3(2+0s) / 4(2+1s) | 4 | 5 | 6 | - | 0/0,20 / 5/5,20 | c |
| merfolk__e049_g06n_gi49 | W8 | P | 2 | CV,FoV,Grove,EEv,Opal,TG,WG (EEv,FoV) | 1/1 | 2(1+0s) / 4(2+1s) | 4 | 5 | - | 2 | 2/3,20 / 4/7,20 | c |
| merfolk__e057_g10_gi57 | L6 | P | 0 | EEv,TG,TG,Grove,Pres,Grove,FoV | 0/1 | 4(3+1s) / 4(3+1s) | 4 | - | - | - | 2/3,20 / 4/6,19 | c |
| merfolk__e061_g01n_gi61 | W7 | P | 0 | EEv,Spr,Pres,Opal,WG,TG,TG | 0/0 | 5(3+1s) / 6(3+1s) | 5 | 3 | - | - | 2/2,20 / 3/4,17 | a1 |
| merfolk__e096_g17_gi96 | L5 | D | 1 | Expl,Wave,EEv,Ft,Opal,P,Hth (Opal) | 0/0 | 5(4+0s) / 6(4+0s) | 2 | - | 3 | - | 2/3,19 / 2/3,18 | c |
| merfolk__e173_g09n_gi173 | W8 | P | 2 | Grove,F,WG,EEv,P,WG,TG (F,EEv) | 0/1 | 4(3+0s) / 5(3+0s) | 4 | 8 | 5 | - | 2/2,17 / 4/5,17 | c |
| merfolkturns__e010_g19_gi10 | L8 | D | 1 | Wave,FoV,P,WG,TG,EEv,Sun (FoV) | 1/0 | 4(3+0s) / 5(3+0s) | 3 | - | 4 | - | 3/3,20 / 2/2,20 | c |
| merfolkturns__e032_g09_gi32 | L6 | D | 0 | F,Pres,Opal,Grove,Wave,Expl,TG | 1/1 | 2(1+0s) / 3(1+1s) | - | 5 | - | - | 2/4,20 / 4/6,20 | a2 |
| merfolkturns__e108_g11_gi108 | W7 | D | 0 | Grove,Hth,CV,Opal,F,F,WG | 1/0 | 5(2+0s) / 5(2+0s) | 3 | 4 | 5 | - | 2/4,20 / 3/4,20 | c |
| merfolkturns__e156_g17_gi156 | W7 | D | 0 | WG,Hth,Wave,TG,Ft,Tut,WG | 1/0 | 4(3+0s) / 6(3+0s) | 3 | 5 | 6 | - | 1/1,20 / 2/2,20 | c |
| merfolkturns__e161_g02n_gi161 | L7 | P | 0 | Hth,FoV,FoV,Spr,TG,Grove,Sun | 0/0 | 4(2+1s) / 5(3+1s) | - | - | 5 | - | 1/1,20 / 2/2,20 | a1 |
| snow__e043_g12_gi43 | W9 | P | 0 | Hth,Spr,Spr,FoV,F,EEv,WG | 1/1 | 4(1+2s) / 4(1+2s) | 4 | 7 | 8 | - | 2/2,20 / 3/3,20 | c |
| snow__e052_g18n_gi52 | W9 | D | 0 | Hth,CV,F,Expl,FoV,Opal,CV | 0/0 | 2(1+0s) / 3(1+0s) | 7 | 5 | 8 | 1 | 1/1,20 / 1/1,20 | a1 |
| snow__e158_g13_gi158 | W7 | D | 0 | Opal,Grove,Spr,TG,FoV,P,Wave | 1/1 | 4(2+1s) / 4(2+1s) | 4 | 3 | 5 | - | 2/1,20 / 3/2,20 | c |
| snow__e174_g07_gi174 | W12 | D | 0 | EEv,TG,Hth,Wave,F,F,Spr | 0/0 | 6(2+1s) / 6(2+1s) | 2 | 11 | 3 | - | 0/0,20 / 2/4,20 | c |
| snow__e182_g17_gi182 | L7 | D | 2 | Pres,FoV,P,TG,Sun,WG,Pres (P,FoV) | 0/0 | 4(3+0s) / 4(3+0s) | - | 4 | - | - | 0/0,20 / 1/0,20 | a1 |
| spirits__e001_g12_gi1 | W8 | P | 0 | Ft,WG,ORing,Wave,P,F,CV | 1/1 | 4(2+0s) / 5(3+0s) | 4 | 5 | - | 1 | 1/2,18 / 1/1,18 | c |
| spirits__e059_g12_gi59 | L6 | P | 0 | Opal,F,TG,Grove,FoV,FoV,Ft | 0/0 | 3(2+0s) / 3(2+0s) | - | 6 | - | - | 0/0,18 / 1/1,18 | a1 |
| spirits__e072_g12n_gi72 | L5 | D | 0 | Grove,Ft,Opal,Ft,CV,WG,EEv | 1/0 | 4(2+0s) / 5(3+0s) | 3 | - | - | - | 3/4,18 / 5/7,18 | d |
| spirits__e098_g11_gi98 | L5 | D | 0 | ORing,F,Hth,Opal,Hth,WG,FoV | 0/0 | 4(2+0s) / 5(2+0s) | - | - | - | - | 3/6,12 / 4/6,12 | a1 |
| spirits__e165_g14_gi165 | L4 | P | 2 | Spr,F,EEv,Spr,CV,TG,Wave (EEv,TG) | 1/1 | 3(0+2s) / 3(0+2s) | - | - | - | - | 2/3,20 / 3/5,20 | a2 |
| stompy__e002_g15_gi2 | L9 | D | 2 | Grove,P,Hth,Tut,EEv,Wave,Spr (EEv,Grove) | 1/0 | 5(3+1s) / 6(4+1s) | 3 | 5 | 4 | - | 2/3,20 / 1/15,20 | c |
| stompy__e072_g05_gi72 | L6 | D | 0 | Grove,Ft,Opal,Ft,CV,WG,EEv | 1/0 | 4(2+0s) / 5(3+0s) | 3 | 5 | - | - | 5/5,17 / 3/3,17 | c |
| stompy__e098_g17_gi98 | L5 | D | 0 | ORing,F,Hth,Opal,Hth,WG,FoV | 0/0 | 4(2+0s) / 5(3+0s) | - | 3 | - | - | 4/9,20 / 5/10,20 | a1 |
| stompy__e117_g12_gi117 | L3 | P | 0 | F,CV,F,F,F,Ft,WG | 0/0 | 4(1+0s) / - | - | - | - | - | 3/23,20 / - | a0 |
| stompy__e124_g03_gi124 | L4 | D | 2 | EEv,Spr,F,Opal,Spr,WG,WG (Spr,WG) | 0/0 | 5(2+1s) / - | - | - | 3 | - | 2/27,20 / - | a0 |
| antilife__e031_g06_gi31 | W8 | P | 0 | Expl,CV,TG,EEv,F,TG,ORing | 0/0 | 4(3+0s) / 4(3+0s) | 6 | 7 | 5 | - | 1/0,17 / 2/2,14 | a1 |
| antilife__e055_g14n_gi55 | L6 | P | 0 | P,FoV,Spr,CV,EEv,Ft,FoV | 0/0 | 4(2+1s) / 5(2+1s) | - | - | 4 | - | 2/2,15 / 3/2,15 | a1 |
| antilife__e098_g09_gi98 | L7 | D | 0 | ORing,F,Hth,Opal,Hth,WG,FoV | 0/0 | 4(2+0s) / 4(3+0s) | - | 3 | - | - | 0/0,17 / 0/0,11 | a1 |
| antilife__e111_g04_gi111 | L4 | P | 0 | Spr,Ft,Grove,F,Hth,EEv,Grove | 0/0 | 4(2+1s) / 4(2+0s) | - | - | - | - | 2/0,15 / 3/3,12 | a1 |
| antilife__e145_g08_gi145 | W6 | P | 0 | F,Pres,F,WG,Expl,ORing,Ft | 0/0 | 4(1+0s) / 5(2+0s) | - | 5 | - | - | 0/0,14 / 2/4,11 | a1 |
| cyclone__e017_g19n_gi17 | W7 | P | 0 | TG,TG,Expl,Grove,WG,FoV,Tut | 0/1 | 3(2+0s) / 4(2+0s) | 4 | 6 | 5 | - | 0/0,17 / 0/0,17 | c |
| cyclone__e105_g16_gi105 | W10 | P | 2 | P,EEv,Grove,EEv,Spr,F,WG (EEv,P) | 0/0 | 2(0+1s) / 3(0+1s) | - | 10 | 7 | - | 0/0,17 / 0/0,17 | a1 |
| cyclone__e117_g04_gi117 | L7 | P | 0 | F,CV,F,F,F,Ft,WG | 0/0 | 4(1+0s) / 5(1+0s) | - | - | - | - | 0/0,16 / 0/0,14 | a1 |
| cyclone__e147_g12n_gi147 | W6 | P | 0 | F,Pres,Ft,WG,FoV,Pres,TG | 0/1 | 4(2+0s) / 4(2+0s) | 6 | 3 | - | - | 0/0,20 / 0/0,17 | b |
| cyclone__e188_g17n_gi188 | W6 | D | 2 | F,Spr,EEv,FoV,Spr,EEv,TG (FoV,Spr) | 0/0 | 4(1+1s) / 5(2+1s) | - | 3 | 4 | - | 0/0,15 / 0/0,13 | a1 |
| galadriel__e011_g06_gi11 | L5 | P | 0 | FoV,F,Ft,ORing,Expl,Wave,Ft | 1/1 | 3(2+0s) / 3(2+0s) | - | - | - | - | 0/0,20 / 1/3,20 | a2 |
| galadriel__e119_g08_gi119 | L5 | P | 0 | EEv,Wave,F,FoV,Grove,Hth,F | 1/1 | 3(1+0s) / 3(1+0s) | - | - | - | - | 0/0,20 / 1/3,20 | a2 |
| galadriel__e126_g13_gi126 | L5 | D | 0 | F,Wave,Spr,F,Spr,Tut,Hth | 1/1 | 5(2+2s) / 6(2+2s) | 4 | - | 3 | - | 1/3,20 / 1/3,20 | c |
| galadriel__e137_g07n_gi137 | W7 | P | 0 | Spr,Tut,WG,TG,EEv,Opal,TG | 1/1 | 4(2+1s) / 5(3+1s) | 4 | 3 | 5 | 1 | 0/0,20 / 1/3,20 | c |
| galadriel__e196_g09_gi196 | L4 | D | 0 | TG,Opal,Spr,Tut,FoV,F,FoV | 0/0 | 4(1+1s) / - | - | 3 | - | - | 1/3,20 / - | a0 |
| mill__e020_g01_gi20 | L6 | D | 1 | Grove,Ft,Wave,FoV,Wave,F,Grove (Wave) | 1/0 | 4(2+1s) / 4(2+1s) | 3 | 5 | - | - | 1/0,17 / 2/0,17 | c |
| mill__e023_g04_gi23 | W8 | P | 0 | Spr,F,TG,Spr,Tut,Hth,Ft | 0/0 | 5(2+2s) / 6(2+2s) | - | 4 | 3 | - | 1/0,19 / 3/0,19 | a1 |
| mill__e136_g15_gi136 | L7 | D | 0 | Ft,EEv,Hth,Grove,EEv,Hth,F | 0/1 | 4(2+0s) / 5(3+0s) | - | 4 | 5 | - | 1/0,17 / 1/0,17 | b |
| mill__e170_g07_gi170 | L8 | D | 2 | Grove,Ft,F,Pres,P,TG,ORing (F,P) | 0/0 | 3(2+0s) / 4(2+1s) | - | 4 | - | - | 0/0,20 / 0/0,20 | a1 |
| mill__e175_g16_gi175 | W8 | P | 0 | F,ORing,WG,F,Opal,EEv,Grove | 1/1 | 3(0+0s) / 3(0+0s) | 6 | 5 | - | 1 | 1/0,17 / 1/0,17 | a2 |
| pd__e006_g17n_gi6 | L6 | D | 2 | EEv,Ft,Expl,WG,Grove,TG,F (F,Grove) | 0/0 | 6(4+0s) / 6(4+0s) | 5 | - | 3 | - | 1/1,18 / 2/2,20 | a1 |
| pd__e055_g10n_gi55 | W8 | P | 0 | P,FoV,Spr,CV,EEv,Ft,FoV | 0/0 | 4(2+1s) / 5(3+1s) | 6 | 7 | 4 | - | 1/1,18 / 2/3,16 | a1 |
| pd__e055_g16_gi55 | W10 | P | 0 | P,FoV,Spr,CV,EEv,Ft,FoV | 0/0 | 4(2+1s) / 5(3+1s) | - | 6 | 4 | - | 0/0,19 / 1/2,16 | a1 |
| pd__e079_g06_gi79 | L5 | P | 2 | Wave,CV,F,TG,EEv,Tut,Ft (F,EEv) | 1/1 | 2(2+0s) / 2(2+0s) | - | - | - | - | 1/1,17 / 2/2,14 | a2 |
| pd__e083_g10_gi83 | W6 | P | 1 | Wave,Spr,P,FoV,Spr,F,TG (F) | 1/0 | 4(2+2s) / 5(2+2s) | 3 | 4 | 6 | 1 | 1/1,18 / 1/2,16 | c |
