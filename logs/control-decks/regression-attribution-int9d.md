# Regression attribution: wip/ctl-int9 (int9d, 18efb911a) vs feature/control-mode GT

Subagent `regr-attrib`, 2026-12-27. No `--accept` was run, and GT was not edited.

**Question.** The int9d regression tier (`build/scratch/land1227/14-regr_int9d.runlog`, binary
`test/logs/regression/mtg.run` = 18efb911a, clean Release) reported 367 passed, 42 failed, 0 new.
Searched games: 33 slower, 82 faster, 354 play-changed at the same score. d0 games: 10 slower, 8 faster, 77
play-changed. This report attributes every slower game, checks recovery at `--depth 8 --budget-ms 0`, and
computes each deck's net. It reuses the smoke attribution's mechanisms (M1-M7,
`git show 922b41205:logs/control-decks/smoke-attribution-ctlint.md`).

## 0. Method

* **Baseline.** The same baseline binary the smoke attribution used: `build/scratch/smoke-attrib/bin/old`, a clean
  Release build of c40293560. It runs in its own tree, `.claude/worktrees/fcm-base`. Its `src` tree equals
  origin/feature/control-mode's (`d146a72`), and so does cards.json. **It reproduces GT for all 43 replayed games**
  (33 searched slower + 10 d0 slower). So GT is not stale.
* **Candidate.** The run's own binary, copied to `build/scratch/regr-attrib/bin/new`. Each game replayed on it
  reproduces the tier digest.
* **M1 flag arm.** The candidate binary was also run with `MTG_CAST_SCRY_SEARCH=0` (arm `noscry`).
* **Classification.** `test/classify_turn_later.sh regression` built its manifest (each game at 4x and 16x its case
  budget, depth-5 cases value_play-driven, exactly as the script emits them). I generated the manifest with a
  stub binary, then pooled it with the other arms, so the script's own batch did not run. The verdict logic is
  the script's: churn if 4x or 16x <= old turn, else PERSISTS.
* **Recovery.** Every searched slower game was replayed at `depth 8, budget_ms 0, ignore_play_profile, abandon_units
  20,000,000`, as in the smoke d8b0 manifest. An abandoned game counts as **not shown**.
* **Runs.** One pooled batch per binary, in order old -> noscry -> new. The parent moved my 2-slot lane job into
  bigq as job `1a-regrattrib` at 20 threads. A small 1-slot lane job ran the s01 bisection binary on the Extra
  Turns games (§2).
* **Output.** `build/scratch/regr-attrib/` (`{old,noscry,new,s01}/{wins,traces,batch.out}`). Tools are in
  `tools/`: `changed.py`, `net.py`, `cmp.py`, `table.py`, `fdiff.py`, `draws.py`, `show.py`. Lists are in
  `changed.txt`, `ss33.txt` and `slower_d0.txt`.

## 1. Mechanism split of the slower games

* **M1 (E6, Preordain scry searched):** 25 searched games (hinata d3/d5, hinata2hg, niv d5, niv2hg).
  `MTG_CAST_SCRY_SEARCH=0` returns **25/25 to the GT digest**. It leaves all 8 non-Hinata/Niv slower games at the
  NEW digest. Same for the d0 games: hinata d0 x3 and niv d0 x1 return to GT, while extraturns d0 and merfolk d0
  do not.
* **M2 (plan-signature target keys, 4d379a893):** 5 searched Extra Turns games plus 1 d0 game. The s01 binary
  (4d379a893 alone) reproduces the NEW digest for all 6.
* **M3 (suspended burn target at the upkeep crossing):** creatureburn d3 gi23, midrangeburn d5 gi75 and
  modernrwburn2hg d5 gi53 (all three decks hold Rift Bolt). Attributed by elimination, as in smoke: not M1, not
  M2, and the first divergence is a Rift Bolt suspend versus a different turn-1/2 play.
* **M5 (Phantasmal Image copy pick):** merfolk d0 x5. The first divergence is the Image (Vial vs hard cast, or the
  copy pick and so the attack size).

## 2. Searched slower games (33)

Columns:
* **case**: the candidate binary's turn at the case budget.
* **4x / 16x**: the classify re-runs.
* **class**: the verdict from `classify_turn_later.sh`.
* **d8b0**: the candidate binary at depth 8, budget 0.
* **REC**: d8b0 turn <= old turn.

| game | old->new | 4x | 16x | class | d8b0 | mech | first divergence (old / new) | verdict |
|---|---|---|---|---|---|---|---|---|
| creatureburn d3 s2002 gi23 | 4->5 | 4 | 4 | churn | **4 REC** | M3 | T1: old suspends Rift Bolt, new casts Spark Elemental; identical draws | churn, recovers |
| extraturns d3 s2002 gi8 | 4->5 | 4 | 4 | churn | **4 REC** | M2 | T3 Snow-Covered Island draw vs Horn of Greed cast (artifact order) | churn |
| extraturns d5 s2002 gi40 | 4->5 | 4 | 4 | churn | **4 REC** | M2 | T1 land: Myriad Landscape vs Snow-Covered Island | churn |
| extraturns d5 s3003 gi41 | 5->6 | 5 | 5 | churn | **5 REC** | M2 | T2 Mind Stone vs Howling Mine | churn |
| extraturns d5 s3003 gi46 | 4->5 | 4 | 4 | churn | **4 REC** | M2 | T3 land vs Horn of Greed | churn |
| extraturns d5 s3003 gi143 | 4->5 | 4 | 4 | churn | **4 REC** | M2 | T4 Howling Mine vs Extraplanar Lens | churn |
| hinata2hg d5 s2002 gi17 | 4->5 | 5 | 4 | churn | **4 REC** | M1 | scry/dig disposition | churn |
| hinata2hg d5 s2002 gi73 | 5->6 | 6 | 5 | churn | **5 REC** | M1 | scry/dig disposition | churn |
| hinata d3 s2002 gi3 | 6->7 | 6 | 6 | churn | **6 REC** | M1 | scry/dig disposition | churn |
| hinata d3 s2002 gi16 | 5->6 | 6 | 5 | churn | **5 REC** | M1 | scry/dig disposition | churn |
| hinata d3 s2002 gi73 | 5->6 | 6 | 6 | PERSISTS | **5 REC** | M1 | scry/dig disposition | recovers at d8 b0 |
| **hinata d5 s2002 gi13** | 5->6 | 6 | 6 | PERSISTS | **abandoned at 20M units (not shown)** | M1 | T3 2nd Preordain on [Cascade Bluffs, Remand]: old bottoms both, new keeps Bluffs | **clairvoyant; not a regression** (§3) |
| hinata d5 s2002 gi16 | 5->6 | 6 | 5 | churn | **5 REC** | M1 | scry/dig disposition | churn |
| hinata d5 s2002 gi36 | 5->6 | 5 | 5 | churn | **4 REC** (better) | M1 | scry/dig disposition | churn |
| hinata d5 s2002 gi73 | 5->6 | 6 | 5 | churn | **5 REC** | M1 | scry/dig disposition | churn |
| hinata d5 s2002 gi146 | 5->6 | 5 | 5 | churn | **5 REC** | M1 | scry/dig disposition | churn |
| hinata d5 s3003 gi22 | 4->5 | 4 | 4 | churn | **4 REC** | M1 | scry/dig disposition | churn |
| hinata d5 s3003 gi24 | 5->6 | 5 | 5 | churn | **5 REC** | M1 | scry/dig disposition | churn |
| hinata d5 s3003 gi52 | 5->6 | 5 | 5 | churn | **5 REC** | M1 | scry/dig disposition | churn |
| midrangeburn d5 s3003 gi75 | 4->5 | 4 | 4 | churn | **4 REC** | M3 | T2: old Price of Progress main 1, new attacks and holds it (Light Up the Stage line) | churn |
| modernrwburn2hg d5 s2002 gi53 | 6->7 | 7 | 7 | PERSISTS | **6 REC** | M3 | T3: old attacks before its land, new plays Wooded Foothills first; draws diverge from T4 (fetch shuffle) | fetch variance; recovers at d8 b0 |
| niv2hg d5 s2002 gi6 | 4->5 | 4 | 4 | churn | **4 REC** | M1 | | churn |
| niv2hg d5 s2002 gi13 | 4->5 | 4 | 5 | churn | **4 REC** | M1 | | churn |
| niv2hg d5 s2002 gi69 | 3->4 | 3 | 3 | churn | **3 REC** | M1 | | churn |
| niv d5 s2002 gi6 | 4->5 | 4 | 4 | churn | **4 REC** | M1 | | churn |
| niv d5 s2002 gi69 | 3->4 | 3 | 3 | churn | **3 REC** | M1 | | churn |
| niv d5 s2002 gi96 | 3->4 | 3 | 3 | churn | **3 REC** | M1 | | churn |
| niv d5 s2002 gi99 | 5->6 | 6 | 5 | churn | **4 REC** (better) | M1 | | churn |
| niv d5 s2002 gi107 | 4->5 | 4 | 4 | churn | **4 REC** | M1 | | churn |
| niv d5 s3003 gi39 | 5->6 | 6 | 6 | PERSISTS | **5 REC** | M1 | | recovers at d8 b0 |
| niv d5 s3003 gi66 | 3->4 | 3 | 3 | churn | **3 REC** | M1 | | churn |
| niv d5 s3003 gi68 | 4->5 | 5 | 4 | churn | **4 REC** | M1 | | churn |
| niv d5 s3003 gi88 | 4->5 | 4 | 4 | churn | **4 REC** | M1 | | churn |

**Totals.**
* Classify: 29 churn, 4 PERSISTS (hinata d3 gi73, hinata d5 gi13, modernrwburn2hg gi53, niv d5 s3003 gi39).
  3 of the 4 PERSISTS recover at d8 b0.
* **d8 b0: 32/33 recover**, and 2 of them come back better than the baseline. The one exception, hinata d5 s2002
  gi13, was abandoned at the 20M-unit ceiling (2,097 s), so it shows no result (§3).
* For the M1 games, the hinata/niv draws diverge right after a scry or Ponder disposition. That is library
  manipulation, not a fetch shuffle. Each recovers at a higher budget or at d8 b0, so these are budget churn from
  the wider (searched) scry menu.

M2 confirmation (s01 = 4d379a893 alone on c40293560): it gives the **NEW digest for all 6 Extra Turns slower games** (the 5 searched games and d0 gi656). So M2 is confirmed by binary, not by elimination.

## 3. The one unrecovered game: hinata d5 s2002 gi13 (5 -> 6)

* **Trace** (`tools/show.py hinata_regression_d5_s2002 13`). T3 main 1 holds 4 lands (Island, Cascade Bluffs,
  Forbidden Orchard in play, Mystic Monastery in hand) plus Ornithopter of Paradise. The first Preordain is the
  same in both lines. On the second Preordain, which sees [Cascade Bluffs, Remand]:
  * **Old (GT)** bottoms both and draws an unseen Remand. Its Ponders then see [Pool, Soulfire, Icy] and
    [Pool, Icy, Crackle with Power], so it draws Soulfire Eruption and Crackle. On T5, Soulfire's exile window
    holds Reality Spasm, cast for X=6 twice (with a Preordain finding the second), and Crackle (X=4) kills.
  * **New** keeps Cascade Bluffs on top and bottoms Remand. Its second Ponder sees [Remand, Pool, Icy] and
    shuffles, and from there the draws diverge (Magma Opus, Boilerworks, ...). It wins on T6 with Magma Opus,
    Soulfire and attacks.
* **Mechanism: M1** (E6). `MTG_CAST_SCRY_SEARCH=0` returns this game to the GT digest. Before E6, the disposition
  was the greedy default (bottom both). E6 now searches the disposition, and at the case budget, 4x and 16x the
  search prefers keeping the land.
* **Clairvoyant? Yes.** The only thing the old choice gains over the new one is what lies beneath the two seen
  cards: an unseen Remand, Crackle with Power fourth from the top inside the Ponder windows, and Reality Spasm x2
  inside Soulfire Eruption's 8-card exile window. Seeing two cards, keeping a fifth land for a mana-hungry hand
  (Hinata at 4 mana, then Crackle with X) is at least as reasonable as bottoming both. The old line's T5 kill
  exists only because of the hidden order. A player without that knowledge has no reason to prefer it. Under the
  USER rule (clairvoyant wins are not regressions), this is **not a regression**.
* **d8 b0 abandoned at 20M units.** Unlimited depth-8 search cannot finish the game within the ceiling, so
  recovery is "not shown" rather than refuted. Hinata at d8 b0 is the expensive deck: the smoke attribution saw
  3 of 4 Hinata d8 b0 replays abandon at the same ceiling.
* **No engine or card bug found.**

## 4. NEW: the Hinata unbudgeted backstop row lost a game to the unit ceiling

The audit does not list this because the game is missing, not slower:

* `hinata_regression_d5_s30001` played 4 of 5. gi1 (GT T5) was abandoned at the backstop ceiling
  (`abandon_units 2,000,000`), so the row's avg moved 5.2000 -> 5.2500.
* **It is not degenerate play: it is E6 cost.** Replayed with a 20M ceiling, the candidate finishes gi1 at **T5
  with the GT digest exactly** (31b07a6c102433fc) in **4,192,635 units**. The baseline needs **1,627,999 units**,
  and so does the candidate with `MTG_CAST_SCRY_SEARCH=0`, which also gives the same digest. So the searched scry
  costs 2.6x the units on this game and pushes it over the 2M ceiling. It does not change the game.
* The Hinata d3 backstop (`hinata_regression_d3_s30001`) already has gi1 abandoned in the committed GT, so this
  block was near the ceiling before.
* **Options, the parent's or USER's call:**
  * (a) accept with gi1 dropped, as the d3 row already is;
  * (b) re-screen Hinata's backstop block (regression.sh calls an abandoned costly-deck game "a row-screening
    question");
  * (c) raise Hinata's ceiling.
  * My recommendation is (a) for this landing and (b) as a follow-up. A backstop row that only exercises 4 of 5
    games, with its d3 twin at 4 of 5, is weaker than intended.

## 5. Per-deck net (searched configs, loss = 9, sum of per-game turn deltas over changed games; + = worse)

| deck (suite key) | net | slower | faster | same-score changed |
|---|---|---|---|---|
| creatureburn | **+1** | 1 | 0 | 11 |
| creatureburn2hg | 0 | 0 | 0 | 3 |
| elementals | 0 | 0 | 0 | 2 |
| extraturns | **+1** | 5 | 4 | 56 |
| extraturns2hg | 0 | 0 | 0 | 12 |
| hinata | -28 (incl. backstop gi1 as a loss: +4; -32 without it) | 12 | 43 | 98 |
| hinata2hg | -4 | 2 | 6 | 19 |
| merfolk | 0 | 0 | 0 | 11 |
| midrangeburn | **+1** | 1 | 0 | 1 |
| midrangeburn2hg | -1 | 0 | 1 | 1 |
| modernrwburn | 0 | 0 | 0 | 12 |
| modernrwburn2hg | **+1** | 1 | 0 | 2 |
| niv | -13 | 9 | 21 | 79 |
| niv2hg | 0 | 3 | 3 | 19 |
| onedropburn | 0 | 0 | 0 | 15 |
| onedropburn2hg | 0 | 0 | 0 | 1 |
| worldfire | -4 | 0 | 3 | 11 |
| worldfire2hg | -1 | 0 | 1 | 1 |
| **total** | **-47** | | | |

Pooling each deck with its 2HG key: Creature Burn +1, Extra Turns +1, Midrange Burn 0, Modern RW Burn +1, and every
other deck <= 0.

**Flagged decks with net > 0** (USER: "+1 is not neutral. 0 is neutral."):
* **creatureburn +1:** one game (gi23, M3). It recovers at 4x, 16x and d8 b0.
* **extraturns +1:** 5 slower against 4 faster (M2). All 5 recover at 4x, 16x and d8 b0.
* **midrangeburn +1:** one game (gi75, M3). It recovers at 4x, 16x and d8 b0. Pooled with midrangeburn2hg (-1) the
  deck is 0.
* **modernrwburn2hg +1:** one game (gi53, M3). It is fetch-shuffle variance after a land/attack order swap, and it
  recovers at d8 b0.

Each +1 is a single budget re-tie that more budget buys back, on the same mechanisms the smoke attribution already
saw at +1 (extraturns d5 / 2hg, the three M3 burn keys). Two caveats:
* These are tier keys, not a large held-out sample. The USER's adoption bar asks for net <= 0 per deck on a large
  held-out sample.
* M2 and M3 are completeness fixes (a greedy target pick removed from the search window), not lossy levers. Under
  the no-greedy rule they are not adopted by A/B, but the +1s should be visible to the USER at landing.

d0 per deck (lighter bar): extraturns -1, hinata +3, merfolk +1, niv 0, breaching 0.

## 6. d0 slower games (10, sanity)

* hinata d0 gi3 (7->8), gi341 (7->loss), gi404 (7->8) and niv d0 gi273 (5->6): **M1**. All four return to GT with
  `MTG_CAST_SCRY_SEARCH=0`. E6 gives the d0 runner the scry twins too.
* extraturns d0 gi656 (6->7): **M2**. On T6 the greedy casts Extraplanar Lens instead of Part the Waterveil.
* merfolk d0 gi138 / 463 / 499 / 551 / 682 (4->5 each): **M5**. The Phantasmal Image is put with Vial instead of
  hard-cast, or the copy pick changes and the T3 attack drops 7 -> 5. Identical draws. This is the same pattern
  as smoke's merfolk d0 (net 0 there; +1 here).
* The old binary reproduces GT for all 10.

## 7. Recommendation

**Accept the regression GT.** Report alongside it:

1. **No real regression.** 32 of the 33 searched slower games recover at d8 b0 (2 come back better). The 33rd
   (hinata d5 gi13, M1) is a clairvoyant-only line, and its d8 b0 replay was abandoned, not lost. Every slower
   game maps to a mechanism already ruled sound in the smoke attribution: M1 E6 (25), M2 plansig (5), M3
   suspended burn (3). No new mechanism, and no bug found.
2. **Hinata backstop row (§4).** Accepting records `hinata_regression_d5_s30001` with gi1 abandoned (avg 5.25 over
   4 games). Cause: E6 makes that game cost 4.19M units against the 2M ceiling (1.63M before), with identical
   play. Re-screening Hinata's backstop block is recommended as a follow-up. The d3 twin already drops gi1 in GT.
3. **Decks at +1 on the tier (§5).** creatureburn, extraturns, midrangeburn (0 pooled with its 2HG key) and
   modernrwburn2hg. Each is budget churn or fetch variance that recovers. The USER bar ("+1 is not neutral")
   applies to a large held-out sample, which this tier is not. Surface it at landing.
4. **Cost.** M1 E6 makes Hinata's unbudgeted games markedly more expensive (2.6x units on the backstop game; Hinata
   d8 b0 replays routinely hit 20M units). This matches the smoke cost note (hinata x1.54 CPU).
