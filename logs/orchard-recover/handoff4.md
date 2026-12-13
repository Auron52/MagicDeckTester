# Orchard recovery (Hinata / Stuffy Doll) -- handoff4 (Claude, 2026-12-13 ~09:20 UTC)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude`, branch `wip/orchard-recover-claude`
(push THIS branch only; never the shared branch; never --accept GT). Scratch `S=/workspaces/MagicDeckTester/build/scratch/claude-orchard`.
Doc: `docs/design/orchard-deck-slowdown-recovery.md` (the last sections are this session's).

## Done (commits)
- ae5662fef  g29 root-caused (emulated-ladder depth-1 replay tie; d8 b0 = T6, recovers).
- 869d8487d / 8dd5a4195  `MTG_HINATA_ORCHARD_HOLD_EVAL` (DEFAULT ON, env-only, greedy site): Orchard pre-cast tap priced -1.
  d0 vs pre-Coin: Hinata +122 net games / +131 turns (fold) -> +37 / +41 (hold), same as the blanket prune on 998/1000.
  Landed GT was +40 / +44. Stuffy d0 -7 / -13 (landed +9 / +14).
- ba933fafa  **Stuffy reader fold was UNSOUND**: Loran's Escape can target the Spirit a pre-tap makes. Escape is now a reader
  (collection + plan). The Hinata payoff-prep unit test had a stale expectation; fixed. New Stuffy fold unit test. Doc d0 table recomputed with non-win = 9.
- 2672383cf  Soulfire credit under the hold-eval lever (greedy only): +2 per generic mana a selected Orchard prefix saves a selected Soulfire under Hinata.
- f7ad0006a  Doc: residual classification (46 turn-start-Spirit games, 3 Soulfire-targets-own-payment-Spirit games: smoke gi64, gi331; reg gi826), last-priority check, b8 tests.
- Unit (mtg-test on b8): 4902/4902 pass (unit_par rc=3 is a counting artifact: the gods_dredge stderr line). Scenarios on b8: 726/726.

## Running (all mine)
1. **chain_b8** (bash PID 3308939, holds claude_box.lock): `MTG_PGO=0 MTG_RSS_CAP_GB=18 test/regression.sh --both --deck=hinata,hinata2hg,stuffy,stuffy2hg`
   on mtg-b8 (src 79b484647 = ba933fafa; NO Soulfire credit). Log `$S/val/harness_b8.log`, status `$S/val/chain_b8.STATUS` (DONE marker).
   Per-row lines in harness_b8.log (`<row>: played= avg= digest= ms= units=`); per-game wins under
   `test/logs/combined/wins` / `test/logs/{smoke,regression}/` in the worktree. The **Stuffy rows are final** (the credit is Hinata-only); the Hinata rows are superseded by b9.
2. **b9 build** in the lane (box_lane PID 3354235; queued behind other sessions' builds): `./build.sh release` on 2672383cf -> copies to `$S/mtg-b9`; log `$S/val/build_b9.log` (`rc=` line).
   Chained (background waiter): Hinata d0 rows on mtg-b9 -> `$S/d0b9/{out.txt,w/}`, then `deckagg.py $S/d0b9` (vs pre-Coin) and `--ref=a92f296d1` (vs landed).
   NOTE: the build writes build/Release in the worktree; do not start another build there until it finishes.

## Remaining, in order
1. Read the b9 d0 result. Expect gi64/gi331/gi826 to recover and no new non-wins (watch for the gi81 colour-face failure returning). If it is worse, set the credit aside, report, and keep the hold eval alone.
2. Hinata searched rows on mtg-b9: run the Hinata harness rows (pooled under claude_box.lock, MTG_RSS_CAP_GB=18, full threads; check the heartbeat within 10 min).
   A full `regression.sh --both --deck=hinata,hinata2hg` needs build/Release = b9 (it snapshots build/Release/mtg).
3. Analyse per row and per deck vs pre-Coin (a92f296d1~1) and landed GT (a92f296d1); tools `$S/rowcmp.py` (needs out.txt + w/), `$S/deckagg.py` (NW=9). List every searched slower game.
4. d8 b0 on every searched slower game: `$S/mklist.py out.json d8b0 key:gi ...`, pooled under the lock or in the lane with --slots <=2.
5. **USER ruling 2 (below): branching census.** `MTG_BF_CENSUS=1`, 1 thread, on the slower Stuffy (13) and Hinata (17) searched games:
   old (`$S/mtg-old`, run from `.claude/worktrees/orchard-old-claude`) vs b9. Report units/branching next to the turn results
   (previous: Hinata 1.47M vs 1.34M pre-Coin, +10%). Root-cause the extra branching and fold it where the fold is sound. Target: NO extra branches vs pre-Coin.
6. Finish the doc, commit, push `wip/orchard-recover-claude`, and run `python3 scripts/check_references_safe.py`.

## Open USER questions (report; do not settle)
- Defaults: `MTG_HINATA_ORCHARD_HOLD_EVAL` (+ Soulfire credit; a greedy heuristic, DEFAULT ON), `MTG_HINATA_ORCHARD_READER_GATE`, `MTG_HINATA_ORCHARD_READER_FOLD`, `MTG_STUFFY_ORCHARD_READER_FOLD`, `MTG_STUFFY_ORCHARD_CHAIN_CREDIT`.
- Are the 46 "free turn-start Spirit" d0 games (pre-Coin illegal) justified losses? The Hinata d0 residual is +37 net games before the Soulfire credit.
- g29-type budget-only recoveries (a heuristic-replay tie at the start gate; d8 b0 recovers).

## USER rulings (VERBATIM)
- "We should not be accepting Hinata and Stuffy being slower..."
- "There is no logical reason for them to be slower. For creature giving we need to go through the results in detail as well as I don't want it to be slower except where it specifically required the creature generated before the upkeep in the original. (there was no way to get 3 creatures for the opponent before that)"
- "Maybe the better way for Creature Giving would be to do an incremental change to the original to make it the beginning of the main phase."
- "And then work from there to change it to the final result."
- "That way the change should show no slowdown when going from beginning of main -> on tap and we can isolate the justified losses."
- "I don't think we should see any changes like that from Stuffy or Hinata, though. Let me know if you see anything different and we can discuss further."
- "I think this is still fine because: If we need the mana in main 1 we create the token then. If we don't we create it at the beginning of main 2, since all of our sweepers (that care about opponent creatures) are cast there."
- "Yes, but if that is the case it is still a defect. It means we aren't properly ordering those things. The token should be created before we cast and pay for the costs."
- "If the spells were instants it would be possible to cast in response to the trigger, but magic doesn't allow sorceries to be cast before the trigger goes off and the creature is present. So it is actually an invalid line."
- "(to pay the higher cost for Blasphemous Act)"
- "Okay, nevermind, you are right that it can be tapped to pay and end up with the sorcery cast under the trigger. However, it is also correct that we wouldn't choose that as it simply wastes mana."
- "+1 is not neutral. 0 is neutral."
- 2026-12-13 (1): "Possibly, but we should still tap orchards before the end of turn when goldfishing with these decks."
  -> VERIFIED: the last-priority tap runs in the executor, the rollout and d0; 70/70 turn-ends in traces. The folds are timing-identity folds (see doc).
- 2026-12-13 (2): "That's a maybe from me. Ideally these changes don't require extra branches, so I'm a bit dubious. A small amount of extra CPU is likely expected, though."
  -> Target: NO extra branches vs pre-Coin (Hinata and Stuffy). A small residual CPU increase is acceptable; extra branching is not. NOT yet done (step 5).
- Brief: budget-only recoveries are NOT acceptable as the end state. Adoption bar: every game slower than pre-Coin recovers at d8 b0 AND each deck's aggregate is net <= 0 vs pre-Coin.

## Hard rules (brief)
./build.sh only; one big process at a time under flock claude_box.lock; small jobs via box_lane --slots <=2; never timeout;
never kill other sessions' processes (Codex PID 2688203 protected); never json.dumps cards.json; never touch references/; hand off at ~250K.
