# Duel fetch hold: "play the fetch, keep it uncracked" (duel-fetchhold, 2026-12-27)

Branch `wip/duel-fetchhold`, based on `origin/wip/duel-landchoice` (23f1094d0).

## The defect

MBurn vs Cyclone census game 1, round 2 (`docs/design/duel-winprob.md` section 6 on `wip/duel-winprob`): Cyclone at 13
life against Burn holds Scalding Tarn. Every Tarn line cracked it at once (1 life for a basic, 3 for a shock), the
cracked life got Cyclone killed a turn sooner in 3 of 8 sampled worlds, so the search passed with NO land drop. The
missing option was "play the Tarn and keep it uncracked": no life now, the crack kept for when the mana is needed.

## Root cause

Not the duel timing model: on a duel side (`duelhook::t_land_life`, default on) `FetchResolvesOnPlay` already returns
false for every activated fetch, the land drop offers the HELD fetch beside its crack-on-play variants
(`FetchCrackOnPlayOffered`), `DuelLandTimingFold` keeps a crack only where the fetched land is needed, and a held fetch
cracks later through the crack-first roots (`EnumeratePlansCrackFirst`), the end-of-opponent's-turn crack
(`EndOfTurnFetchCracks`) and the in-response windows (`opresp::FetchResponseMenu`). Wooded Foothills / Windswept Heath
are held this way in every duel game already.

Scalding Tarn never reached it. `LegacyImmediateOutsideMill` (`src/ai/DecisionProviders.cpp`) is a goldfish shim:
Tarn and Polluted Delta were immediate fetches before Mill needed battlefield timing, and every deck but Mill keeps the
old play surface (likewise a `fetch_hold_human_only` land, Misty Rainforest, in autonomous play). It is consulted FIRST
in `FetchResolvesOnPlay` (-> true: resolve on play), `FetchCrackOnPlayOffered` (-> false), `OnPlayFetchCandidates` and
`NarrowOnPlayFetch`, so on a duel side too the Tarn took the immediate route: the land drop's candidate generator
(`TurnSolver.cpp`, the `FetchResolvesOnPlay` branch) emits one variant per crack target and no hold. "Play the Tarn,
keep it uncracked" was unfindable at every budget. Cyclone's four Tarns are the only such fetch in the small set
(Five Colour, Creature Giving, Sea Creatures, Worldfire also play Tarn / Delta / Misty).

## The fix (commit 722c8b7c4)

* **A (completeness):** `LegacyImmediateOutsideMill` returns false on a duel side (`duelhook::t_land_life`); the Misty
  default-target branch in `SpellEffects.h` matches. A/B switch `MTG_DUEL_FETCH_HOLD_ALL` (default ON). Scalding Tarn /
  Polluted Delta / Misty now get the same duel treatment as Foothills / Heath: held drop + crack-on-play variants,
  `DuelLandTimingFold`, crack-first roots, end-of-turn crack, response cracks.
* **B (EOT tie order):** `SearchFetchCrack` (DuelRunner.cpp) scores HOLD first, so an exact tie holds and a crack must
  be strictly better (`MTG_DUEL_EOT_HOLD_TIES`, default ON). SearchBoundary's comparison was factored into
  `duel::BoundaryBetter` / `BoundaryBest` (identical semantics) and the order into `EotCrackTargetOf` / `EotCrackPickOf`.
* **C (found by the unit test):** the NO-DROP path of `EnumeratePlansWithLandUncachedBody` (main 1 after the drop is
  spent, every re-solve) never ran `DuelLandTimingFold`, so a held fetch's unneeded crack (one plan per pick) was a
  searched branch there only. Fold added (`MTG_DUEL_NODROP_TIMING_FOLD`, default ON). Also reaches Foothills/Heath decks.

### Soundness / branching

* A adds the held Tarn drop; `DuelLandTimingFold` then removes every crack-on-play whose non-fetch actions equal the held
  drop's, so the Tarn's land-drop width usually FALLS (hold replaces 1-4 crack variants when nothing needs the mana).
* B is a tie-order change only (no candidate removed); the hold ("do nothing") was and is a candidate.
* C is the USER's timing model (2026-12-05) on the host that lacked it: it removes only crack plans whose non-fetch
  actions equal a surviving plan's (the pass included). Known model limit, same as the drop path: a crack wanted for a
  non-mana reason (landfall, land count, deck thinning) is not distinguished.

### Tests

`test/unit/test_duel_fetchhold.cpp`: the uncracked drop is a candidate on a duel side (goldfish keeps the immediate
route); a held Tarn cracks pre-cast for Ponder when needed and no plan cracks it with nothing to fund (needs C); the EOT
crack order / tie rule. Burst fetchhold2: build=0, unit 5890/5890.

## Goldfish identity

Cyclone + Stompy goldfish, 12 games each, d3 b10 (manifest `build/scratch/landchoice/gf/manifest.json`): `.wins`
byte-identical to the landchoice tip (fix4) for BOTH the A+B binary (fh1) and the A+B+C binary (fh2); digests and units
identical (gf_stompy 3cc665ab88867a2b / 59324 units, gf_cyclone 1699d8e942a6440d / 753515 units).
Output: `build/scratch/fetchhold/gf/{fh1,fh2}/`.

## Replay of the 16 landchoice re-run games (fh2 = A+B+C vs fix4 = landchoice tip)

10 identical (EE-MBurn 0/1, EE-Stompy 0/1, MBurn-EE 1, MBurn-Merfolk 0/1, Merfolk-MBurn 0/1, Cyclone-Merfolk 0).
6 diverge: Cyclone-MBurn 0/1, Cyclone-Merfolk 1, MBurn-Cyclone 0/1, MBurn-EE 0. **Winner unchanged in all 16**; one
game shorter (MBurn-Cyclone 1: Cyclone dies r3 instead of r4). fh1 (A+B only) had Cyclone-Merfolk 0 diverging too (T1
Blood Crypt + Street Wraith instead of Island + Ponder, a K=8 value flip); with C it is identical again.
Output: `build/scratch/fetchhold/fh2/` (trace/, batch.err with `[nc-k]` matrices).

### The census T1 change (MBurn-Cyclone 1, Cyclone T1 "Tarn held, no Ponder" on fh1): K=8 noise, not a defect

fh1's T1 matrix (Cyclone, 8 samples, win turn per sample, nw = no win):
`crack+Ponder: nw 3 5 nw 5 nw nw 5` / `Tarn held: nw 3 3 nw 6 nw nw 5` / `pass: nw nw 6 nw 6 nw nw 5`.
Crack+Ponder and the hold tie on samples won (4/8); the hold wins the summed-win-turn tie-break by ONE turn (17 vs 18).
The crack-then-Ponder line was offered and scored on every sample, so nothing was missing. K=16 on fh2 (same deal,
`b_nc_k: 16`, `build/scratch/fetchhold/k16/`): crack+Ponder wins **9/16** samples, the hold 6/16, the pass 5/16 ->
crack+Ponder picked on samples won. fh2 at K=8 also picks crack+Ponder (C moved sample 7's hold value 5 -> 8). Verdict:
sampling noise in the K=8 aggregate's turn-sum tie-break; no fix needed in the fetch code.

### The round-2 Street Wraith cycles against Burn (MBurn-Cyclone 1): WORSE, a plateau defect the fix exposes

fh2 round 2, Cyclone at 13 life vs Burn: plays the second Tarn (the option the fix adds), cycles Street Wraith TWICE
(4 life), cracks the Tarn (1 life), cycles Unpredictable Cyclone; 13 -> 8; Burn deals 12 in round 3 and Cyclone dies
r3 (fix4: passed with no land at 13, survived round 3 at 1, died r4). Same in the K=16 run. Every sample is `<none>` at
depth 6 (`[nc-k] proposed=0`): a no-win PLATEAU, so the turn falls to sample 0's own search, which orders no-win plans
by `plan.value` (spells cast, board value) and never prices life. The held Tarn makes a land drop that costs no life on
the drop itself, and the plateau value then strings the life-paying digs onto it. Verdict: **WORSE** (a round of
survival against Burn thrown away; the game was lost either way, so no win% moved here). Root cause is pre-existing
(plateau scoring), and it is what `wip/duel-winprob`'s survival-graded plateau fixes; see "Combined with winprob" below.

### Verdict table (every changed decision; fh2 vs fix4)

| game | side | changed decision | verdict | reason |
|---|---|---|---|---|
| Cyclone-MBurn 0 | Cyclone (A) | T1 Island (basic) + Ponder instead of Tarn-crack + Ponder; Tarn played T2 and held, cracked T3 when needed; r3 EOT Tarn held (exact tie) | BETTER | the USER's basics-vs-Burn rule: a basic T1, the Tarn's life deferred until its mana was needed (r1 life 19 vs 18) |
| Cyclone-MBurn 1 | Cyclone (A) | T1 Tarn crack as an explicit step before Ponder (was the auto-crack); T2 Blood Crypt instead of Steam Vents | NEUTRAL | same plays and identical life every round; the two shocks are interchangeable here |
| Cyclone-Merfolk 1 | Cyclone (A) | T1 Tarn -> Xander's Lounge (enters tapped) and no spell, Brainstorm on T2; was Tarn -> untapped shock (2 life) + Brainstorm T1 | BETTER | 2 life saved against aggro (19 vs 17 all game, ends 0 vs -2) for a one-turn-later Brainstorm; the tapland goes down on the turn it costs nothing |
| MBurn-Cyclone 0 | Cyclone (B) | T2 Scalding Tarn held instead of Mountain + Brainstorm; T3 second Tarn, both cracked (2 life), T4 Steam Vents | WORSE (mild) | against Burn the basic was available and did not hurt the mana; Cyclone pays 4 self-inflicted life vs 1 (same loss, r4). The K=8 matrix: held Tarn 3/8 wins (sum 14) vs Mountain+Brainstorm 3/8 (sum 16) -- equal samples won, decided by the turn-sum tie-break (not win%); the basics rule only acts on EXACT ties |
| MBurn-Cyclone 1 | Cyclone (B) | T1 unchanged on fh2 (crack + Ponder); r2 plateau: Tarn + 2x Wraith + crack | WORSE | see above: plateau scored by plan.value, life-blind; dies a round earlier |
| MBurn-EE 0 | EE (B) | r2 end-of-turn Heath crack -> Plains became HOLD (exact tie on every key: l-1, end 18/19 both) | NEUTRAL | a tie by the evaluator; afterwards the draws differ only through the shuffle (EE drew a second Heath instead of Enchanted Evening), same loss r3 |

EOT crack evidence (fh2): 5 end-of-turn crack decisions. 2 cracks were strictly better and still cracked (EE-Stompy 0
Temple Garden, EE-MBurn 0 Plains); 3 held: MBurn-EE 0 (exact tie, previously cracked) and two NEW Tarn windows
(Cyclone-MBurn 0 r3, MBurn-Cyclone 0 r3; both exact ties, a window the Tarn never had before).
Note (information): on an exact tie the hold-first rule forgoes the crack's deck thinning before our draw and, against
a Price of Progress deck, leaves a nonbasic on the battlefield through our turn; neither is in the boundary keys.

**Summary:** 2 better, 2 neutral, 2 worse. Both worse cases are against Burn and come from keys the fetch code does not
own: the no-win plateau's life-blind `plan.value` (MBurn-Cyclone 1) and the K aggregate's turn-sum tie-break at equal
samples won (MBurn-Cyclone 0). The fix only made the held Tarn available to them.

## Combined with winprob (`MTG_DUEL_WINPROB=1`): the census round 2 still goes wrong, for a different reason

Local scratch branch `wip/duel-fetchhold-wp` (this branch + the three src commits of `origin/wip/duel-winprob`:
2b27e7218, 8169f29eb, f29bb5df1; not pushed), binary `build/scratch/fetchhold/bin/mtg.fhwp` (burst fhwp, build=0).
The 6 diverging games, WP on in both arms, fetch levers off (`wpoff`) vs on (`wpon`), `build/scratch/fetchhold/wp{off,on}/`:
winners identical in all 6; MBurn-Cyclone 1 is still r3 (on) vs r4 (off); the other five end in the same round.

* **MBurn-Cyclone 1, round 2 (plateau).** WP scores the plateau over all 8 samples and does what it should with the new
  option: `[wp-k] cand 6 {land=Scalding Tarn}` (held) survives as well as the pass on every sample (0.0067 = 0.0067,
  every crack variant 0.0037-0.0054) and is picked (develop first on the tie). Without the fix the same decision could
  only choose between crack variants and the pass (it passed). **But the executed turn is not the scored one:** after
  the held Tarn, the end-of-casts dig loop (`AIEngine::UseSurplusLandAbilities` / PerformDig, the Cyclone provider's
  dig heuristic) cycled Street Wraith twice (4 life), and the following re-solve measured 0.0042 for both of its options
  (survival lost: Cyclone dies r3). The scored candidate's key `land=Scalding Tarn` lists no actions; the loop only runs
  when the executed plan's `dig_choice != 0`. **Suspected defect (not fixed here, outside the fetch code):** `nck::RootKey`
  (NcK.h) omits `Plan::dig_choice`, so a plan and its no-dig sibling (`dig_choice` 0 vs 2) share ONE K candidate; the
  samples score whichever sibling their own search prefers, while the line executed is `cline[c]` from the first
  sample that returned the key, which can be the dig sibling. (Alternative to rule out: the executor's end-of-main dig
  reading a re-solve's `dig_choice`, AIEngine.cpp ~807 / ~11047.) It would strike any root plan with a dig sibling, the
  `<pass>` key included, not only the held fetch. Verdict on this decision: the fetch fix + WP choose correctly; the
  execution throws the survival away.
* **MBurn-Cyclone 0, round 2 (mixed path, proposals win on some samples).** Identical matrix with WP on (WP changes only
  the plateau): held Tarn 3/8 (sum 14), Mountain + Brainstorm 3/8 (sum 16), Tarn + Brainstorm 3/8 (sum 15); the turn-sum
  key still decides at equal samples won, so the basics rule (exact ties only) never sees Mountain vs held Tarn.

## A/B jobs (written, NOT run)

`build/scratch/bigq/jobs/2047-fetchhold_off.job.pending` and `2048-fetchhold_on.job.pending`: the 120 jobs of the
landchoice A/B (20 small-set pairings x 6 held-out seeds, probe seeds +400000; names LC__ -> FH__), arm dirs
`build/scratch/bigq/fetchhold_{off,on}/` (manifest, `mtg.fh2` copied into each), off arm
`MTG_DUEL_FETCH_HOLD_ALL=0 MTG_DUEL_EOT_HOLD_TIES=0 MTG_DUEL_NODROP_TIMING_FOLD=0`. Report:
`python3 build/scratch/bigq/fetchhold_on/report.py`. Rename `.job.pending` -> `.job` to queue.

## Open questions (defaults taken)

1. The A/B runs on fh2 WITHOUT winprob. Both worse replay decisions come from keys the fetch code does not own (the
   life-blind plateau without WP; the turn-sum tie-break at equal samples won; with WP, the scored-vs-executed dig
   mismatch). Default: queue the pair as written (it measures the fetch change against today's play); a second pair on
   a WP-integrated binary is the better measurement once WP lands.
2. The RootKey / dig_choice mismatch above: default = a separate agent root-causes it with a trace build (it is not a
   fetch defect and would move every dig deck's K decisions).
3. Exact-tie EOT crack holds (Fix B) against a Price of Progress deck leave a nonbasic on the battlefield through our
   turn and forgo the pre-draw thinning; neither is in the boundary keys. Default: keep hold-first (the "do nothing"
   default on a true tie); revisit if the A/B shows Burn pairings moving.
