# duel-fetchhold handoff (2026-12-27, agent 1 -> fresh agent)

Branch `wip/duel-fetchhold` (worktree `/workspaces/MagicDeckTester/.claude/worktrees/duel-fetchhold`), based on
`origin/wip/duel-landchoice` 23f1094d0. Findings doc (partial): `logs/duel/duel-fetchhold.md`.

## USER rulings (verbatim, as relayed in the brief)

* "what we are optimizing for here is not the same as goldfishing. We should be optimizing for win% not win turn."
* "against burn we should be using basics whenever possible. (as long as it doesn't mess up our mana)"
* No greedy pick inside the search window; heuristics only in providers to restrict or order; "do nothing" always an
  option. A completeness fix needs no adoption bar but is validated as a play change.
* USER X-3b: "we should use inference to analyze any changes in behaviour and think about whether it is a potential
  regression or not even if there was no change in the win status".
* Never push feature/control-mode or phase-1-2-deck-analyzer; wip/* only. Never touch the primary checkout's working
  tree. Never run big jobs (A/B, tiers). Build only via burst4.sh. 250K handoff rule.

## Done (commit: see `git log` on the branch -- the WIP commit that adds this file)

1. **Root cause (confirmed in code).** `LegacyImmediateOutsideMill` (`src/ai/DecisionProviders.cpp`) is a goldfish shim:
   Scalding Tarn / Polluted Delta (and `fetch_hold_human_only` Misty) are immediate fetches outside Mill. It is read FIRST
   by `FetchResolvesOnPlay` / `FetchCrackOnPlayOffered` / `OnPlayFetchCandidates` / `NarrowOnPlayFetch`, so on a duel side
   the Tarn's land drop emitted only crack variants (TurnSolver.cpp, the `FetchResolvesOnPlay` branch of the land-drop
   generator) -- no hold. Every other activated fetch (Foothills, Heath) already gets the duel hold + crack-first roots +
   EOT crack + response cracks.
2. **Fix A (completeness):** the shim returns false on a duel side (`duelhook::t_land_life`); A/B switch
   `MTG_DUEL_FETCH_HOLD_ALL` (default ON). SpellEffects.h's Misty default-target branch matches.
3. **Fix B (EOT consistency):** `SearchFetchCrack` (DuelRunner.cpp) scores HOLD first, so an exact tie holds and a crack
   must be strictly better (`MTG_DUEL_EOT_HOLD_TIES`, default ON). Refactored SearchBoundary's comparison into
   `duel::BoundaryBetter` / `BoundaryBest` (identical semantics) and the order into `EotCrackTargetOf` / `EotCrackPickOf`
   (DuelRunner.h). Trace logs every EOT crack's keys: `[duel-resp] ... end-of-turn crack keys fetch=N hold=first ...`.
4. **Fix C (found by the unit test):** the NO-DROP path of `EnumeratePlansWithLandUncachedBody` (main 1 after the drop is
   spent, every re-solve) never ran `DuelLandTimingFold`, so a held fetch's UNNEEDED crack (one per pick: 4 plans for a
   Tarn with an empty hand) was a searched branch there only (the drop path and `EnumerateM2PlansBody` fold it). Added
   the fold there, A/B switch `MTG_DUEL_NODROP_TIMING_FOLD` (default ON). This also changes Foothills/Heath decks (EE).
5. **Tests:** `test/unit/test_duel_fetchhold.cpp` (registered in CMakeLists.txt after test_duel_landchoice.cpp): the
   uncracked drop is a candidate (goldfish keeps the immediate route); a held Tarn cracks pre-cast for Ponder when needed
   and no plan cracks it with nothing to fund (needs Fix C); the EOT crack order / tie rule.
   Build fetchhold1 (fixes A+B): build=0, unit 5889/5890 -- the only failure was the "nothing to fund" sub-case, which
   led to Fix C.
6. **Goldfish identity (fixes A+B binary `build/scratch/fetchhold/bin/mtg.fh1`):** Cyclone + Stompy goldfish, 12 games
   each, d3 b10 -- `.wins` byte-identical to the landchoice tip (`build/scratch/fetchhold/gf/`). Fix C is also gated on a
   duel side (LandTimingRuleLive) so goldfish cannot move; re-run gf_check.sh on the fh2 binary to confirm.

## Running jobs at handoff

* Build `fetchhold2` (fixes A+B+C), burst4.sh; marker
  `/workspaces/MagicDeckTester/build/scratch/duel/stage3_stack/burst_fetchhold2.DONE` ("build=RC test=RC"; test output
  `burst_fetchhold2.test.out`). See "Status at handoff" below for whether it finished.
* Replay `fh1` (fixes A+B, NOT C) of the 16 landchoice re-run games, box_lane 2 slots, MTG_NCK_TRACE=1:
  `build/scratch/fetchhold/fh1/` (DONE marker `fh1/DONE`, trace/, batch.err). Started 19:59 UTC; fix4 took ~1.75 h.

## Remaining, in order

1. When fetchhold2 is green: `cp <wt>/build/Release/mtg build/scratch/fetchhold/bin/mtg.fh2`; re-run gf_check.sh with
   mtg.fh2 (edit a COPY of the script; never edit a running script) -> confirm goldfish identical.
2. Replay `fh2` of the 16 games (same command as fh1 with `fh2` / mtg.fh2):
   `nohup setsid bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- bash build/scratch/fetchhold/run_arm.sh fh2
   build/scratch/fetchhold/bin/mtg.fh2 <wt> MTG_NCK_TRACE=1 -- <16 job names>` (names: see fh1.lane.log).
3. Judge every changed decision vs the landchoice tip (`build/scratch/landchoice/fix4/`) with
   `python3 build/scratch/landchoice/ldiff.py build/scratch/landchoice/fix4 build/scratch/fetchhold/fh2 [job]` and the
   per-side `trace/*_A.txt / _B.txt`; fh1 isolates A+B from C. Table of verdicts into the findings doc.
4. The census decision: MBurn-Cyclone 01 round 2 (Cyclone side B at 13 life; before = fix4: no land, `[nc-k] T2
   proposed=0`). Expect "Scalding Tarn held" now; check `grep 'MBurn__Cyclone__01' fh*/batch.err` and the B trace.
   Note: the no-win plateau path (proposed=0) falls to sample 0's own search; a held drop and the pass may tie there --
   record which the tie rule picks. The WP agent's branch (`wip/duel-winprob`) scores plateaus by survival; a held Tarn
   should tie the pass on survival and win on the land-tie key (develop first).
5. EOT crack evidence: grep `end-of-turn crack keys` in fh1/fh2 batch.err; count ties held vs cracks strictly better.
6. Write the A/B job pair (levers were added): `build/scratch/bigq/jobs/2047-fetchhold_off.job.pending` /
   `2048-fetchhold_on.job.pending`, modelled on 2045/2046 (the 20 small-set pairings x 6 held-out seeds, probe seeds
   +400000; manifest from `build/scratch/bigq/landchoice_on/manifest.json`), off arm =
   `MTG_DUEL_FETCH_HOLD_ALL=0 MTG_DUEL_EOT_HOLD_TIES=0 MTG_DUEL_NODROP_TIMING_FOLD=0`, binary = mtg.fh2 copied into each
   arm dir. Do NOT run them.
7. Finish `logs/duel/duel-fetchhold.md` (fix, soundness/branching, tests, replay, verdict table, goldfish), commit, push
   wip/duel-fetchhold only. Final short report.

## Soundness / branching notes (for the doc)

* Fix A adds the held Tarn drop; `DuelLandTimingFold` then drops every crack-on-play whose actions equal the held
  drop's, so the net land-drop width for a Tarn usually FALLS (hold replaces 1-4 crack variants when nothing needs the
  mana). Crack timing is already folded to "now (needed)" vs "later": crack-first roots in a later main when the casts
  need it, the EOT crack (tapped, searched with hold), response cracks.
* Fix B is a tie-order change only (no candidate removed); "do nothing" (hold) was and is a candidate.
* Fix C is the USER's timing model (2026-12-05) applied on the host that lacked it; it only removes crack plans whose
  non-fetch actions equal a surviving plan's (the pass included). Known model limit (as on the drop path): a crack
  wanted for a non-mana reason (landfall, land count) is not distinguished.

## Status at handoff

* **Code commit 722c8b7c4** (fixes A+B+C + tests). Build fetchhold2: build=0, unit **5890/5890** green. Binary copied to
  `build/scratch/fetchhold/bin/mtg.fh2` (fixes A+B+C). `mtg.fh1` = fixes A+B only.
* **fh1 replay DONE** (rc=0; fixes A+B, not C) vs the landchoice tip (fix4): 9 games IDENTICAL (EE-MBurn 0/1,
  EE-Stompy 0/1, MBurn-EE 1, MBurn-Merfolk 0/1, Merfolk-MBurn 0/1); 7 diverge, all Cyclone games plus MBurn-EE 0
  (step 14). Win/loss unchanged in all 16; **MBurn-Cyclone 01 ends a round EARLIER (A r3 vs r4)** -- judge it first.
  - MBurn-Cyclone 01 (the census game), Cyclone = B: T1 now **plays Scalding Tarn and holds it, no Ponder** (before:
    Tarn -> Island + Ponder T1). Round 2 (13 life) now plays the second Tarn (a land drop -- the case the fix targets;
    before: no land), Ponder, cycles Street Wraith (2 life at 13 vs Burn), cracks a Tarn. Cyclone died r3 (b_life -2).
    The T1 hold-without-Ponder looks WORSE (a free dig delayed; the crack-first root "crack, then Ponder" should exist --
    check the T1 `[nc-k]` value matrix in fh1/batch.err, MTG_NCK_TRACE was on) and the round-2 Wraith cycle at 13 vs
    Burn needs a verdict. Root-cause before adopting: is it K-sample noise (the samples now hold Tarns in rollouts) or a
    defect (e.g. the T1 crack-then-Ponder line missing or mis-scored)?
  - Cyclone-Merfolk 00: Cyclone's T1 changed Island + Ponder -> Blood Crypt (tapped) + Street Wraith cycle, no Tarn in
    hand: K=8 aggregate flip (`[nc-k]` T1: cand1 Blood Crypt+Wraith won 5 samples vs Island+Ponder 4; values moved because
    sampled worlds now hold drawn Tarns). Tentative: NEUTRAL/slightly worse; same result (B r5).
  - Cyclone-Merfolk 01: Tarn played then cracked as a separate ABILITY step (crack-first root) before the cast
    (before: auto-crack + Brainstorm). Same result.
  - Not yet examined: Cyclone-MBurn 00 (step 13), Cyclone-MBurn 01 (step 4), MBurn-Cyclone 00 (step 15), MBurn-EE 00
    (step 14).
  - EOT crack key lines in fh1: 5 (`grep 'end-of-turn crack keys' build/scratch/fetchhold/fh1/batch.err`).
* Goldfish (A+B binary): identical. fh2 replay and fh2 goldfish NOT started.
* No jobs of this agent are running.

## Agent 2 (2026-12-28): remaining list DONE

All seven remaining items are done; results in `logs/duel/duel-fetchhold.md` (sections from "The fix" on).
* fh2 goldfish: byte-identical (`build/scratch/fetchhold/gf/fh2/`).
* fh2 replay: 10 identical, 6 diverge, winners unchanged; verdicts 2 better / 2 neutral / 2 worse (both worse vs Burn,
  from plateau / K tie-break keys, not fetch code).
* Census T1: K=8 noise (K=16: crack+Ponder 9/16 vs hold 6/16; fh2 K=8 also picks crack+Ponder). No fix.
* Extra: WP-combined replay (`wip/duel-fetchhold-wp`, local only; `bin/mtg.fhwp`) -> suspected nck::RootKey /
  dig_choice scored-vs-executed mismatch (open question 2 in the findings doc).
* A/B pair written, not run: `build/scratch/bigq/jobs/2047-fetchhold_off.job.pending`, `2048-fetchhold_on.job.pending`.
* No jobs running.
