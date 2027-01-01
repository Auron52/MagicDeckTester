**CLOSED 2027-01-01 by the second s12fix-fc agent: everything below is done or moved to the "Next round" section of logs/duel/s12fix-fc.md. Syntax bad=0 (re-run with absolute paths); r1 and r2 read; item 11 sweep committed (8e30a117f0).**

# s12fix-fc handoff (context limit reached at ~367K)

Branch `wip/s12fix-fc` (worktree `.claude/worktrees/s12fix-fc`), based on `wip/ctl-int13kb` 888bbf2175.
Brief: `logs/duel/set11-review/FIX-BRIEF.md` (topic `fc`; items #9 and #11 from FIX-QUEUE.md; speed items #6 and #14 if budget allows).
Its rules bind: inference first, do not build the tree, syntax-check through the lane, push wip/* only, every behaviour change gets flag + unit test + repro.

## Done (committed as WIP, see git log of this branch for the hash)

The syntax check is NOT done yet. The job is queued (below). The code has never been compiled.

1. **Item 9a: the lookahead never islandized a forecast Seas.** `src/duel/DuelChannel.cpp`, `DevelopTo`
   (the new helpers `LaIslandizeOn` / `ProjectionIslandizes` sit just above it).
   * Mechanism: EE's goldfish setup clears `GameState::deck_has_islandize` (GameState.h ~1740, default true) because EE has no islandizer.
     `DevelopTo` adds Merfolk's forecast Spreading Seas, with `islandize_target` set, into our lookahead state, but it never sets the flag.
     So `LandTypeChangedToIsland` (SpellEffects.h ~3529) ignores it: the Seas'd Forest kept tapping for G, Utopia Sprawl stayed attached and kept making mana, and islandwalk would never apply.
   * Fix: when any developed permanent islandizes (it has `islandize_target`, or its card has `nonbasic_lands_are_islands`), set `s.deck_has_islandize = true` and run `SweepOrphanedAuras(s)` before the type-statics refresh.
   * Flag: `MTG_DUEL_LA_ISLANDIZE`, default ON (sound: it is a correctness fix).
2. **Item 9b: forecast Hexcatchers were left out of the own-turn counter model.** `src/ai/ManaPayment.cpp`, `DuelOtherSideShowsHexcatcher`
   and the new `DuelFcHexCountsOn()`.
   * Mechanism: the function returned `n > duel_fc_hex`, which ignores Hexcatchers the forecast added. That came from the cand11 decision of 12-10 ("reacts to a predicted-future Hexcatcher too early"), made in the single-determinisation era.
     As a result EE's r5 Wave resolved in the lookahead in every world, while the real Wave was countered three times.
   * Fix: with the flag ON, it counts every Hexcatcher, the forecast ones included (`n > 0`).
   * Flag: `MTG_DUEL_FC_HEX_COUNTS`, default ON. **This reverses an earlier decision, so it is a USER question.**
3. `test/unit/test_s12fix_fc.cpp`, registered in CMakeLists.txt after test_s11fix_fcast.cpp. It has two cases:
   * the Seas islandizes our Forest and sweeps Sprawl in LookaheadOpponentCombat;
   * a forecast-cast Hexcatcher sets duel_fc_hex==1, and DuelOtherSideShowsHexcatcher == the flag.
4. `logs/duel/s12fix-fc.md` is a draft stub only.

ManaPayment.h and GameState.h are deliberately untouched, to avoid header-driven full rebuilds. The test declares `bool DuelFcHexCountsOn();` at global scope.

## Findings not yet coded

* **Item 9, seq 76 (r6):** forecast turn 1 had atk=1 because Merfolk's Image put during EE's turn was missing.
  int13k-b's FC_EOT_WINDOW (the Vial put at EE's end step, from s11fix-fcast) probably covers it, and s11fix-lethal's LaMirrorRelink covers islandwalk in the mirror combat.
  This still needs confirming on an int13k-b or int13k-c replay.
* **Item 9, single-counter Hexcatcher model:** TurnSolver apply_one (~88370) models one counter, but each untapped Merfolk can pay for another activation.
  Proposal: a lever default OFF plus a USER question. It overlaps FIX-QUEUE item 13.
* **Item 9, seq 40 vote:** the attack had 4/8 wins and the hold (cand 0 #refl) had 3/8, and the sound bound dropped the hold.
* **Item 11 (S10r__Merfolk__EE__00 seq 46):** sample 0's forecast of EE DOES contain the lock (turn 2 hit=5; turn 3 perms 3 hit=3 from Enchanted Evening).
  So "no sampled EE hand held Opalescence" is refuted, at least for sample 0. Candidate mechanisms, still to be verified with the r2 trace:
  * (a) creatures Merfolk casts during its line escape EE's loop. Forecast hits name numbers only, the addition CF excludes creatures (FcAddEligible), and there is no model of the opponent's loop sweeping in our lookahead (PerformWaveOpalSweep only sweeps for the active player's own Wave, SpellEffects.h ~32142).
  * (b) an Image copying a Wave is read as unanswered, because EE's forecast never sees the Image-Wave and so never O-Rings it.
  * (c) beyond the forecast horizon EE's loop is not modelled, although DefenderAttackerExile (DuelDefenderModel.cpp) should still exile attackers.
* **Tide Shaper kicker on Merfolk's own lands:** this is NOT dominated, because Kumena's Speaker gets +1/+1 with an Island. Only a heuristic prune (OFF) is possible. Mention it; do not implement it.
* **Speed #6/#14:** dev time in those turns is almost all counterfactual games. The main forecasts are cheap (S10r r6 B: 11 s of main forecast against 15.33M ms of dev; r5 A: 4.9 s against 10.64M ms).
  The likely driver is addition-CF games (Merfolk is not on the blind list) played against lock boards, whose no-win tails are expensive. No sound fold has been found: the Wave fade counter matters to the defender leaf.
  Next step: a replay with `MTG_DUEL_CF_TRACE=1` (it prints `[duel-cf] made set=... units=` lines) to attribute the units per CF family.

## Running jobs (leave them running; all are lane 1-slot, still QUEUED behind the parent's jobs at 16:01 UTC)

All under `/workspaces/MagicDeckTester/build/scratch/s12fix-fc/`. They use binary `build/scratch/duel/set11/mtg.s11` (the exact set-11 binary; int13kb was not built). Note this in the record.

| job | run.sh pid | lane pid | manifest | output | DONE marker | what to read |
|---|---|---|---|---|---|---|
| r1 | 1333732 | 1333738 | r1/m.json (S11__EE__Merfolk__01, stop_after_round 4) | r1/out.txt, r1/err.txt, r1/logs, r1/trace | r1/DONE | `[fc-trace]` Merfolk y_hand per sample; `[la-trace]` for cand `Utopia Sprawl(x1)@17 #rad1`: is the Forest islandized (it will NOT be, because mtg.s11 lacks the fix; this is the baseline), and is the Wave modelled as resolving? |
| r2 | 1333733 | 1333737 | r2/m.json (S10r__Merfolk__EE__00, stop_after_round 4) | r2/... | r2/DONE | `[fc-trace]` EE y_hand per sample: how many of the 8 hold Opalescence and Wave; `[la-trace]` for cand `Tide Shaper`: do Merfolk's cast creatures survive the forecast lock (mechanism a), or is an Image-Wave unanswered (b)? |
| syntax | - | 1339823 | syntax.py / syntax_run.sh (g++ -fsyntax-only on DuelChannel.cpp, ManaPayment.cpp, test_s12fix_fc.cpp) | syntax.log | syntax.DONE | expects `SYNTAX DONE bad=0`; fix any errors before anything else |

Stop with `kill <lane pid>` only if they become superseded (they are own experiments).

## Remaining, in order

1. Read syntax.log and fix errors. Amend or commit.
2. When r1/r2 finish, analyse them as the table says. Confirm or refute item 11 (a)/(b)/(c) and implement the fix with flag, unit test and repro.
3. Optional: the speed items (CF_TRACE replay, propose sound cuts; never fewer or shorter forecasts).
4. Write the full `logs/duel/s12fix-fc.md`: per item the mechanism (file:line), fix, flag and default, unit test, repro, and USER questions. Repros: S11__EE__Merfolk__01 with stop_after_round 4 and then 6 on int13k-c.
   Expected play: fewer attack wins or a hold at seq 40-45; EE reads its death at seq 76; Sprawl is gone in the lookahead after a Seas.
   USER questions:
   * reversing the cand11 forecast-Hexcatcher exclusion (default taken: ON);
   * the multi-activation Hexcatcher model (proposed OFF);
   * the Tide Shaper own-land kicker prune (not done).
5. Push wip/s12fix-fc and report.

## USER rulings relied on (from the set10 and set11 FIX-BRIEFs)

No greedy pick in the search window; prunes need data AND USER agreement; optimise win probability; the duel is non-clairvoyant; "I don't think cutting the forecast games or turns is a particularly good idea because it misses too much" (never fewer or shorter forecasts); speed target median ~5-10 s, at most 60 s per move; determinism; "do nothing more" stays offered at every root.

## Status update (18:30 UTC)

r2 FINISHED rc=0 (r2/DONE): read r2/err.txt for the item-11 analysis. r1 started 16:44 and is still running. syntax still queued.

Syntax check FINISHED but is INVALID: syntax.py resolved the file paths under build/scratch/s12fix-fc/ instead of the worktree (rc=None for the two .cpp files, "No such file" for the test), so nothing was checked. Fix the NEW/path join in build/scratch/s12fix-fc/syntax.py so it points at /workspaces/MagicDeckTester/.claude/worktrees/s12fix-fc, then re-queue syntax_run.sh through the lane (1 slot). The code is still UNCOMPILED.
