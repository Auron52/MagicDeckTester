# Smoke attribution: wip/ctl-integrated (60b6551bb) and wip/ctl-int9 (5ee326efe) vs feature/control-mode GT

Subagent `smoke-attrib`, 2026-12-26/27. No `--accept` was run, and GT was not edited.

**Question.** The landing smoke (`build/scratch/bigq/jobs/11-smoke_ctlint.runlog`) of `wip/ctl-integrated` failed:
226 passed, 29 failed, 283 changed games (126 searched play-changed at the same score, 11 searched slower, 25
searched faster, and the d0 rows). This document attributes every changed game to a commit and mechanism and gives
each a verdict, so the smoke GT can be accepted with a per-difference record.

## 0. Method and baseline

* **Baseline binary.** A clean Release build of `origin/feature/control-mode` c40293560 (src tree d146a72).
  It was copied from `.claude/worktrees/rs1-wpc2-base` (HEAD c40293560, clean, built 2026-12-21) to
  `build/scratch/smoke-attrib/bin/old`, and run in its own tree `.claude/worktrees/fcm-base`. No rebuild was needed.
* **The baseline reproduces GT.** For all 283 changed games, the baseline's per-game digest equals
  `test/gt_logs/*.wins`. The integrated binary (`test/logs/smoke/mtg.run`, 60b6551bb) reproduces the landing
  run's digest for all 283. GT is not stale. The full baseline smoke tier (job `12-smoke_fcmbase`, see §4)
  confirms this at tier level.
* **Changed set.** The 283 games are every (key, gi) whose `.wins` line differs between GT and the landing run.
  Each was replayed as a one-game job (`build/scratch/smoke-attrib/changed_manifest.json`) with game traces. The
  first divergent action was diffed with `fdiff.py`.
* **Bisection without builds.** Existing clean builds whose `HEAD:src` equals a commit in the range were run on
  the same games:

  | point | commit (position in the 418 src commits) | binary source |
  |---|---|---|
  | p001 | cc8028ea2 (1: the "linear stage-3 integration snapshot", = b05123a91 src) | duel-int-stage3-inc |
  | p035 | 500583301 (35) | duel-chain-copy |
  | p250 | 4b6dd4a90 (250) | ctl-premerge |
  | s01 | 4d379a893 (the first src commit of the stage-3 history) | duel-plansig-bounce |
  | s30 | f6687f13c (30th first-parent src commit of stage 3) | duel-int-flips |
  | side branches | duel-castorder 6e7e93658, duel-dpe 5222b0e7d, duel-midburn 900d2f602, duel-deluge2 2aacc26a2 | their worktrees |

  Every game falls cleanly into one interval:
  * 104 games: old -> p001.
  * 179 games: p035 -> p250.
  * 0 games: p250 -> HEAD. The 168 commits after 4b6dd4a90 (W3-x, P2x, W1-6..10, eac315cda, 333174a7c,
    9285a698d, b3c6c5f2f, 2606e8c10, af0d607cb, ...) move NO smoke game.
* **Flag check.** `MTG_CAST_SCRY_SEARCH=0` on the integrated binary returns all 130 Hinata / Niv / Worldfire
  changed games to the baseline digest. It leaves every other deck's changed games exactly as in the landing run.

## 1. Mechanisms

| # | Mechanism | Commit(s) | Games (keys) | Evidence | Verdict |
|---|---|---|---|---|---|
| M1 | **E6: Preordain's own scry is searched** (no greedy disposition in the window) | 39d6c680d (W1-1), flag `MTG_CAST_SCRY_SEARCH` | 130: hinata d0/d3/d5/2hg (57), niv d0/d3/d5/2hg (61), worldfire d5/2hg (12) | `MTG_CAST_SCRY_SEARCH=0` -> 130/130 = baseline digest. In the p035->p250 interval. Commit says "MOVES PLAY (deliberately; a no-greedy fix)" and names exactly these three decks | **Sound fix** (no-greedy completeness). Slower games: §2 |
| M2 | **Plan-signature target keys**: the dedup now keys the pinned target of five single-target families, incl. **Expropriate (money target AND vote time)** | 4d379a893 | 70: extraturns d0 (42), d3 (8), d5 (16), 2hg d5 (4) | s01 (=4d379a893 alone on c40293560) already gives the NEW digest for all 70. Commit: "A play change (goldfish moves for decks whose casts hit these families); validate with smoke, accept GT" | **Sound fix** (the dedup kept the FIRST emitted target variant, a greedy pick in the window) |
| M3 | **Suspended burn targets searched at the upkeep crossing** (Rift Bolt) | merge ed2404b94 (wip/duel-suspend-burn: b38ae257e, 0f86e4a5d, 9e8f933d4, a0b11b84b) | 14: creatureburn d3/d5, modernrwburn d3/d5/2hg, onedropburn d3/d5/2hg | **By elimination, not by a build.** Old at s30. None of the four side-branch binaries move any of them. All three decks hold Rift Bolt (1 Drop Burn holds no Searing Blaze / Incinerator, which rules out the 806d4dee5 merge). The goldfish opponent fields creature tokens (1/1, 2/2, 3/3 seen in these games), so the cast-time target menu is wider than 1 and the new crossing digit fans | **Sound fix** (the target was the provider's front inside the window). The branch is titled "duel" and was never smoke-audited, but the change is general. Optional confirmation: a build at 7a08ca769 (§5) |
| M4 | **Cosi's Trickster fires on the goldfish opponent's fetch shuffle** (card-model completion) | 7d3f06ddc ("duel Q9: Aether Vial at instant speed", part (e): "it also fires in goldfish, where the opponent land model's fetch shuffles") | 20: merfolk d0 (16), d3 gi25, d5 gi25/81, merfolk2hg d3 gi33 | Old at s30, new at p001. Trace merfolk d5 gi25: same play, Trickster gains +1/+1 at T4 (opponent fetched), attack 12 -> 13. Commit text says so | **Sound fix** (rules-correct: the land model's fetch is a real shuffle). **Data defect:** `cards.json` Cosi's Trickster note still says "The goldfish passive opponent never shuffles after setup", which contradicts both the code (SpellEffects.h FireOpponentShuffleWatchers comment) and 7d3f06ddc. Fix the bracket text (play-inert) |
| M5 | **W1-4 E3 / E3b: Phantasmal Image's copy pick is searched** (a cast's same-line RANK variants; Aether Vial put of an Image takes a searched NAMED / RANK / decline pick) | 33c07b51c (E3), fe84671bd (E3b) | 30: merfolk d0 (27), d3 gi38, d5 gi38/74 | p035->p250 interval. Not E6 (unchanged under the flag), not M4. First divergence in 23/30 is a Phantasmal Image cast or Vial put (Vial vs hard-cast, Image before combat). The rest are an earlier cast-choice reorder in the same turn. Commit E3: "Moves (static audit): Merfolk (Phantasmal Image ...)". No flag exists, so this is attribution by mechanism | **Sound fix** (the copy source was the highest-power heuristic inside the window) |
| M6 | **P1b: Fulminator Mage's sac-destroy is offered against the goldfish opponent's nonbasic lands** | 0bc745b7f | 19: elementals d0 (17), d3 gi35, 2hg d5 gi20 | p035->p250 interval. Trace elementals d0 gi201: the d0 runner sacrifices Fulminator before combat to destroy the opponent's Overgrown Tomb (attack 7 -> 4). Fix verified, below | **Regression at d0 and in the playout, then FIXED.** Root cause (subagent): in the greedy Solve the activation scores 0 (no payload term, the lost body not charged), which beats the do-nothing default -1 once nothing else is castable. The same greedy is the horizon playout, so searched rollouts also sacrificed Fulminator. Also +4x search units on the changed searched games (the target fan) |

**M6 fix.** Commit `67692d68b` on `wip/smoke-attrib-fulminator` (based on wip/ctl-integrated, pushed). New
`DropGreedyUnscoredOpposingSacOutlets` applies only in the greedy chooser (the d0 runner and the horizon playout,
the two permitted greedy sites). There it drops a self-only outlet with a targeted destroy payload unless its death
pays (`SelfSacOutletUseful`, the pre-P1b admission).
* The search still offers the activation and its target fan. That keeps the free-turn lock line: Fulminator is in
  the free-turn lock trait, and `MTG_FREE_TURNS` is on.
* Human play and the duel are unchanged.
* Unit test added in `test/unit/test_ctl_p1b.cpp`. Burst fulmfix: build 0, tests 5844/5844.
* All 17 changed Elementals d0 games return to the baseline digest.
* The 2 searched Elementals games (elementals d3 gi35, elementals2hg d5 gi20) keep the NEW digest and the same
  score under the fix. Their change comes from the searched offer and its target fan, which the fix leaves alone.
  So these are neutral re-ties, and the change has a completeness cost: elementals2hg gi20 takes 67764 units vs 9330
  on the old binary.

The subagent rejected the blanket goldfish fold (`SacOutletHitsOpposing` false outside the duel) because it is
unsound: with `MTG_FREE_TURNS`, a goldfish opponent left without a land is locked and we get a free turn, so
destroying its land can pay, but only a searched line sees that.

**int9 (5ee326efe) adds one mechanism.**
* M7 (E7 executor re-solve after an uncommitted cycle seed at depth > 0, 249ebfb81 = 25d4a3077 on int9):
  cyclone_smoke_d3, cyclone_smoke_d5 and cyclone2hg_smoke_d3 change digest, with the averages equal (4.7800,
  4.6600, 4.9200).
  * The commit's own paired smoke (mode 0 too) says it moves only these rows.
  * It is executor-only and restores executor/rollout lockstep (the rollout's cycle_chain_step already re-solves).
  * **Verdict: sound fix.** I did not replay the Cyclone games per game.
* The other 29 failing keys have **identical got-digests** in the int9 smoke
  (`build/scratch/land1226b/12-smoke_int9.runlog`) and the landing smoke, so everything above applies to int9 unchanged.

## 2. Score changes and slower games

Per mechanism and key (loss = 9; sum of per-game turn deltas over the changed games, + = slower):

| mechanism | key | n | slower | faster | Δ turns |
|---|---|---|---|---|---|
| M1 E6 | hinata d0 | 11 | 3 | 0 | +4 |
| M1 E6 | hinata d3 | 14 | 1 | 5 | -5 |
| M1 E6 | hinata d5 | 27 | 2 | 4 | 0 |
| M1 E6 | hinata2hg d5 | 5 | 1 | 0 | +1 (8 -> loss) |
| M1 E6 | niv d0 | 8 | 1 | 0 | +1 (8 -> loss) |
| M1 E6 | niv d3 | 6 | 0 | 2 | -2 |
| M1 E6 | niv d5 | 38 | 1 | 8 | -8 |
| M1 E6 | niv2hg d5 | 9 | 0 | 3 | -4 |
| M1 E6 | worldfire d5 | 6 | 1 | 2 | -1 |
| M1 E6 | worldfire2hg d5 | 6 | 0 | 1 | -1 |
| M2 plansig | extraturns d0 | 42 | 1 | 7 | -9 (incl. two losses -> wins) |
| M2 plansig | extraturns d3 | 8 | 0 | 0 | 0 |
| M2 plansig | extraturns d5 | 16 | 1 | 0 | +1 |
| M2 plansig | extraturns2hg d5 | 4 | 1 | 0 | +1 |
| M3 suspend | creatureburn d3 | 2 | 1 | 0 | +1 |
| M3 suspend | modernrwburn d5 | 4 | 1 | 0 | +1 |
| M3 suspend | onedropburn2hg d5 | 1 | 1 | 0 | +1 |
| M3 suspend | creatureburn d5, modernrwburn d3 / 2hg, onedropburn d3 / d5 | 7 | 0 | 0 | 0 |
| M4 Trickster | merfolk d0 | 16 | 0 | 2 | -2 |
| M4 Trickster | merfolk d3 / d5 / 2hg d3 | 4 | 0 | 0 | 0 |
| M5 Image | merfolk d0 | 27 | 6 | 6 | 0 |
| M5 Image | merfolk d3 / d5 | 3 | 0 | 0 | 0 |
| M6 Fulminator | elementals d0 | 17 | 3 | 0 | +3 (fixed: 0 after 67692d68b) |
| M6 Fulminator | elementals d3 / 2hg d5 | 2 | 0 | 0 | 0 |

**Searched slower games** (the adoption bar: each must recover at `--depth 8 --budget-ms 0`):

| game | mech | first divergence (old / new) | root cause | clairvoyant? | d8 b0 (new binary) |
|---|---|---|---|---|---|
| hinata d5 gi38 5->6 | M1 | T3 Ponder on [Reflecting Pool, Mountain, Preordain]: old SHUFFLES, new keeps all | E6 values a Preordain on top (searched scry), so keeping beats a shuffle | **yes**: old's T5 needs the post-shuffle order, which the search sees (`shuffle_salt_search` == `shuffle_salt`) | pending |
| hinata d3 gi38 5->6 | M1 | same as d5 gi38 | same | yes | pending |
| hinata d5 gi79 5->8 | M1 | T4: old Preordain first (keeps Ponder, then keeps Soulfire Eruption), new Gamble first then Preordains bottoming Hinata+Island / Boilerworks+Remand | E6 re-ordering of a cantrip chain; old's T5 kill threads Soulfire + 3 Reality Spasm known from the library | likely (the old line keys on cards beyond the looked-at two) | pending |
| hinata2hg d5 gi11 8->loss | M1 | T1 land: Forbidden Orchard vs Reflecting Pool | E6 search-value shift; also 10 s -> 200 s wall | unclear | pending |
| niv d5 gi36 3->4 | M1 | T1 land: Saprazzan Skerry vs Spirebluff Canal | E6 search-value shift (Preordain in hand) | unclear | pending |
| worldfire d5 gi38 4->5 | M1 | T1: old plays NO land (keeps Scalding Tarn), new cracks Tarn T1 -> shuffle -> draws diverge | old's win preserves a known library order by not fetching | **yes** | pending |
| extraturns d5 gi24 4->5 | M2 | T4: Temporal Manipulation vs Extraplanar Lens + Mind Stone | Expropriate's vote/target now keyed, so more plans compete for the same budget (budget re-tie) | unclear | pending |
| extraturns2hg d5 gi24 4->5 | M2 | same game, T4 Temporal Manipulation vs Mind Stone | same | unclear | pending |
| creatureburn d3 gi46 4->5 | M3 | T1 Figure of Destiny vs Spark Elemental (opponent has a 3/3 token) | the Rift Bolt crossing fan shifts values | unclear | pending |
| modernrwburn d5 gi34 3->4 | M3 | T1 land: Sunbaked Canyon vs Arid Mesa (crack T1) -> shuffle -> draws diverge (T2 Mountain vs Arid Mesa) | fetch-shuffle variance after a re-tie | **yes** (old's T3 needs the unshuffled Mountain / Boros Charm draws) | pending |
| onedropburn2hg d5 gi13 4->5 | M3 | T1 Grim Lavamancer vs Vexing Devil; same draws in both lines | the decision itself (Lavamancer first gets two extra pings) | **no**: identical draws, pure sequencing | pending |

**d8 b0 recovery column: PENDING.** The 11 games run on the NEW binary at `--depth 8 --budget-ms 0` (abandon at 20 M
units) as lane job `run.sh d8b0new`:
* manifest `build/scratch/smoke-attrib/d8b0_manifest.json`;
* box_lane PID 2123713;
* output `build/scratch/smoke-attrib/d8b0new/{wins,traces,batch.out}`;
* marker `build/scratch/smoke-attrib/d8b0new.DONE`.

At 01:45 UTC it was still queued behind other sessions' lane jobs (47 min). To read it, compare each game's turn in
`d8b0new/wins` against the old turn in `changed.txt`:
* recovered = d8 b0 turn <= the old turn;
* an abandoned game (units ceiling) counts as not shown.

d0 slower games (lighter bar):
* hinata d0 gi88 / 252 / 712 and niv d0 gi467 (M1): E6 gives the d0 runner the scry twins too.
* extraturns d0 gi642 (M2): -9 net on the key.
* merfolk d0 gi74 / 102 / 412 / 473 / 580 / 728 (M5): net 0 on the key.
* elementals ×3 (M6): fixed.

**Pre-existing, not new:** both binaries sometimes skip a T1 land drop on a goldfish tie (a 5-card hand with
nothing better to do). The census over the 283 games finds 4 such games on old and 5 on new, in different games:
creatureburn gi9 does it on old at d3 and on new at d5. A tie artefact present before the integration.

## 3. Wall-clock cost (USER-visible at landing)

On the 283 changed games (same lane, concurrent arms, so ±10% noise), summed per-game ms and search units:

| mechanism (searched games) | wall old -> new | units | wall/unit |
|---|---|---|---|
| M1 E6 (hinata, niv, worldfire) | 694 s -> 1461 s (×2.10) | ×1.66 | ×1.27 |
| M1 with `MTG_CAST_SCRY_SEARCH=0` | ×1.25 | ×1.00 | ×1.25 |
| M2 plansig (extraturns) | ×1.76 | ×1.88 | ×0.94 |
| M6 Fulminator (elementals) | ×4.9 (tiny absolute) | ×4.09 | ×1.21 |
| M3 / M4 / M5 | ×1.3 to ×1.6 | | |

Worst single games:
* hinata2hg d5 gi11: 10 s -> 200 s.
* hinata d5 gi95: 10 s -> 55 s.
* hinata d5 gi89: 1 s -> 17 s.
* extraturns d5 gi61: 1.6 s -> 17 s.

So there are two costs:
* **E6 adds search work.** Preordain's scry alternatives are now searched: +66% units on these decks. This is the
  price of a completeness fix.
* **Something in the integration makes each unit ~1.2-1.27x slower** even with E6 off (same units, more wall).
  GameState / Plan grew: P21 alone took GameState 2000 -> 2024 bytes and Plan 872 -> 896, plus every W1/W3/P2x
  pin. The cause of the per-unit slowdown is not isolated here.

**Full smoke tier** (all 255 jobs; baseline = job `12-smoke_fcmbase` vs the landing run, per-job `cpu=` / `units=`
from each tree's `test/logs/smoke/batch.log`; script `build/scratch/smoke-attrib/tiercost.py`, `tiercost2.py`):

| measure | baseline c40293560 | integrated 60b6551bb | ratio |
|---|---|---|---|
| search units | 217.0 M | 230.2 M | ×1.061 |
| worker CPU | 20,967 s | 23,157 s | ×1.104 |
| CPU on the 149 jobs with IDENTICAL units | 15,868 s | 16,359 s | ×1.031 |
| CPU on the 94 jobs whose units moved | | | ×1.41 (units ×1.36) |
| batch makespan | 2309 s (38m29s) | 1665 s (27m45s) | not comparable |

* The makespans cannot be compared. The baseline ran with the box at load ~48 on 24 CPUs: lane jobs from other
  sessions were running beside it, and its jobserver shared CPU tokens with them. Use CPU and units, not wall.
* The same contention (SMT sharing) inflates the baseline's CPU, so ×1.03 per unit is a lower bound. The tier-level
  per-unit slowdown is a few percent, not the ×1.25 seen on the changed games.
  * The ×1.25 came from concurrent lane arms, and it is concentrated in the cantrip decks.
  * Its cause is still not isolated.
* **Where the +2,190 s of tier CPU goes.**
  * About 1,300 s (60%) is hinata / hinata2hg / niv / niv2hg (E6) and extraturns / extraturns2hg (plansig):
    * hinata ×1.54 CPU (units ×1.44);
    * hinata2hg ×3.32 (units ×1.45);
    * niv ×1.55 (units ×1.76);
    * extraturns2hg ×2.39 (units ×2.16).
  * midrangeburn d3/d5 grows units ×1.23 with no play change. This is the M3 crossing fan: it searches more,
    finds nothing better, and stays inside the unit budget.
  * Every d0 job's units moved too. This is cheap and expected (the d0 runner counts the new options).
* **For the USER:** landing this makes the smoke tier ~10% more CPU (~6% more search units). Most of that is the
  E6 Preordain scry search, a no-greedy completeness fix whose price is real search work.

## 4. Baseline full smoke (job 12-smoke_fcmbase)

Job `12-smoke_fcmbase` ran `test/regression.sh --smoke` (no `--accept`) in `.claude/worktrees/fcm-base`
(detached at c40293560) with `MTG_BIN=build/scratch/smoke-attrib/bin/old`, `MTG_PGO=0`. Runlog
`build/scratch/bigq/jobs/12-smoke_fcmbase.runlog`.

* **Result: 255 passed, 0 failed, 0 new. Scenarios 678/678.** rc=0.
* So the committed GT is exactly the feature/control-mode tip's play. All 29 landing failures (32 on int9) come from
  the integrated commits, and each is attributed in §1.

## 5. Recommendation

**(b) Accept the smoke GT after one named fix.** This holds for `wip/ctl-integrated` and for `wip/ctl-int9` as the
landing tip.

1. **Land the Fulminator fix `67692d68b`** (`wip/smoke-attrib-fulminator`, pushed; based on wip/ctl-integrated, so
   it needs cherry-picking onto int9). M6 is the only mechanism that should have been goldfish-inert and was not:
   the greedy d0 runner and the horizon playout sacrificed Fulminator Mage to an unscored activation. The fix restores
   all 17 Elementals d0 games. Then re-run smoke on the fixed tip and accept it. Expected result: the same failing
   keys minus `elementals_smoke_d0_s1001`, assuming no other row moves (the fix touches only the greedy chooser,
   which every searched game's playout uses). The two searched Elementals rows stay changed as neutral re-ties.
2. **Accept every other moved key** with the per-difference verdicts of §1:
   * M1 E6 Preordain scry;
   * M2 plansig target keys;
   * M3 suspended-burn crossing;
   * M4 Cosi's Trickster;
   * M5 Phantasmal Image;
   * M7 int9 Cyclone (digest only).
   Each is a sound no-greedy or rules fix. The baseline tier passes 255/255, so GT is not stale. Net turn deltas
   on the changed games sum to -18 turns (-21 with the Fulminator fix; §2), and only hinata d0 +4, extraturns d5 / 2hg +1, and the three
   burn keys at +1 are slower.

**Open items for the parent / USER (none blocks the accept):**
* **d8 b0 recovery of the 11 slower searched games is still running** (§2). The adoption bar needs each to recover.
  * 4 are clairvoyant, and 1 is likely clairvoyant. Clairvoyant losses are not regressions.
  * **onedropburn2hg d5 gi13** (M3, T1 Grim Lavamancer vs Vexing Devil, identical draws) is the one
    NON-clairvoyant loss. If d8 b0 does not recover it, it needs a root cause (the M3 crossing fan's valuation
    at d5) before the full adoption bar is met.
  * The 5 "unclear" games are likewise pending d8 b0.
* **Tier cost:** landing makes smoke ~10% more CPU (units ×1.06). Most of it is E6 (hinata ×1.54, hinata2hg ×3.32,
  niv ×1.55 CPU). The USER should see this at landing. The changed-game per-unit slowdown (×1.25) is not visible at
  tier level (×1.03 on unchanged-unit jobs, a contended lower bound) and is not isolated.
* **Data fix (play-inert):** Cosi's Trickster's `cards.json` note still says the goldfish opponent never
  shuffles. That contradicts 7d3f06ddc.
* **M3 is attributed by elimination.** A build at 7a08ca769 would confirm it. That is optional: no other
  candidate commit touches those three decks.
* **Elementals completeness cost:** under the fix, elementals2hg d5 gi20 still searches 67,764 units vs 9,330. That
  is the price of offering the Fulminator target fan, which the free-turn lock line needs.

## Artefacts

* `build/scratch/smoke-attrib/`: binaries (`bin/`), per-arm traces / wins / batch.out (`old`, `new`, `noscry`,
  `p001`, `p035`, `p250`, `s01*`, `s30*`, `bco`, `bdpe`, `bmid`, `bdel`, `d8b0new`), and scripts (`changed.py`,
  `mkman.py`, `fdiff.py`, `show.py`, `bisect.py`, `mech.py`, `armcmp.py`, `armtime.py`, `skipland.py`).
* Fulminator fix: `wip/smoke-attrib-fulminator` 67692d68b (worktree `.claude/worktrees/smoke-attrib-fulm`).
