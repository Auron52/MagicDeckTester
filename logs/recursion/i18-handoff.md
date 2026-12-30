# Recursion I18 handoff (from integrator I17, 2026-12-27)

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/recursion`, branch `recursion-analysis` (LOCAL; never push; the
parent lands it). Ledger: `docs/design/analysis-Recursion.md`, section "I17 integration". Scratch:
`/workspaces/MagicDeckTester2/build/scratch/claude/recursion/i17/` (driver `run.sh <manifest> <threads> <tag> <bin>`;
readers `a1chk.py <tag>` (a run vs q3's binB rows), `pairs.py <out>...` (within-run off vs g per deck), `hpair.py`,
`d8r/chk.py`, `d8s/chk.py`; single-game repro `rep.sh <tag> <deck.cod> <seed> <gi> [args]` (env BIN=...; off + on with
game logs), `simcmp.py` / `simtop.py` (MTG_FS_ROOT_DUMP_SIM readers); binaries `binC` = `4e95b9511` src (= current src,
`HEAD:src` 75999a397e52), `../i16/binB` = `0df285f82` src).

## Done (commits)
- `4e95b9511` playout breakpoint rule (`MTG_PLAYOUT_BP_RESOLVE`, still DEFAULT OFF): a DRAWN LAND with a drop open (every
  hand land new, first plan's land not explicitly decided) is played via the greedy fallback BEFORE the re-solve, then
  the {land, X} plan applies. Unit test added (OFF T6, ON T5); 91 / 91 Recursion unit tests; scenarios 799 / 799 ON.
- `881eed9d1` + `4e95b9511` ledger: q3 table, d8q 17 / 17, d8r, root causes (Recursion gi 23 budget re-pricing, recovers at
  b40; Maze's End gi 4 OFF's own d8 b0 is T5; Niv gi 21 no-win tie-break; Niv gi 85 hold line reads 6 under ON at b20 /
  b40 / b80, recovers at d8 b0), a1 / a2 tables, d3 b0 40 games neutral (0.992x units).

## Measurements (amended rule, all held-out)
Buyback -2/60, Donate -2/30, Mill -1/60, Maze's End -3/90, Hinata / Snow / Coinflip / Modern Auras / Walls 0,
**Niv +3/120**, **Recursion d5 b20 +3/200** (21 better / 25 worse; a2 seeds 0 at 0.900x units). Total -2.
d8 b0: every slower game recovers (q2 17/17, q3 Recursion 14/14 + Niv 21 + Mill 1, a2 Maze 83 + Niv 85 / 97 +
Recursion 104 / 110 / 113 / 117 so far) except Maze's End q3 gi 4, where OFF at d8 b0 is also T5.

## Running at handoff
- `i17/d8s` (binC, 1 thread): d8 b0 of a2's Recursion slower games; left: 129, 141, 148, 155, 164, 191, 198. Queue PID
  1414669 (pgid 1414669), per-game `<name>.out` / `.DONE`, queue DONE `i17/d8s/q.DONE`; read `python3 i17/d8s/chk.py`.
  Add the results to the ledger's "d8 b0 for the amended rule" paragraph.

## Remaining, in order
1. **NEXT ITEM: the coordinator's relay of the USER's memo ruling (verbatim below, "USER ruling ... 2026-12-27").** Make the
   decision memo generic (tier-1 ledger category "bpmemo", 6 MB per thread, `MTG_TIER1_BPMEMO_MB`, LRU, literal size
   weights, cleared per game, machine- and thread-count-independent; `MTG_BP_DECISION_MEMO` default ON every deck), PBS
   stays Recursion-only, replay PD gi 42 under generic PBS at d8 b0, validate (moving decks from I15 x2 at 6 MB, one
   pooled batch, net <= 0 per deck, slower games recover at d8 b0, then scenarios + unit tests).
2. Q28 playout rule: Niv and Recursion are +3 (within one se). Open lead for Niv gi 85: the rule moves a drawn card's cast
   from the playout's (full) main 2 into a greedy main-1 re-solve; build the T5 board (OFF's win=5 rollout start:
   bf=[Island, Cascade Bluffs, Izzet Signet, Saprazzan Skerry, Tandem Lookout, Saprazzan Skerry, Curiosity, Izzet Signet],
   hand=[Spirebluff Canal, Remand, Ponder], seed 52085) as a fixture and compare the two arms' playouts. Keep the rule
   DEFAULT OFF; the adoption decision is the USER's (question in the I17 report).
3. Cost (I16 item 2), PBS generic question, plan-price calibration: unchanged USER questions; never change the plan price.

## USER ruling relayed by the coordinator 2026-12-27 (verbatim)
"USER ruling on the Recursion decision memo (2026-12-27). I gave the USER the current per-thread budget: the tier-1 ledger
is 80 MB (tt 8, fsl 16, m1memo 8, gamelc 24, mana 24) plus the 24 MB in-win cache. On the 6 MB LRU memo the USER said,
verbatim: "1. In that case I think it is potentially fine. Does it help any other decks?"
I answered with your I15 x2 table. At 4 MB the memo is never slower on any deck. AA, Buyback, Shades and EDF are faster.
Units fall on many decks with play unchanged (Jumbo Cactuar 0.584x, 1 Drop Burn 0.772x, Auras 0.790x, Elves 0.816x).
Default taken (the USER can override): make the memo GENERIC.
- Make it a sixth tier-1 ledger category, "bpmemo", with a fixed 6 MB per-thread allocation (MTG_TIER1_BPMEMO_MB), LRU,
  literal size weights, cleared per game, the same on every machine and at any thread count.
- Make MTG_BP_DECISION_MEMO default ON for every deck.
- PASS_BUDGET_STOP stays Recursion-only for now. Generic still costs Prevent Damage +0.017 (gi 42) and is an open USER
  question. Do replay PD gi 42 under generic PBS at --depth 8 --budget-ms 0 so the question has its recovery data.
- Validation: re-run the moving decks from x2 at 6 MB in one pooled batch, net <= 0 per deck, every slower game recovers
  at d8 b0. Then scenarios and unit tests.
Do this AFTER your current Q28 playout-rule A/B readout, or put it in i18-handoff.md verbatim as the next item if you
hand off first. Stay within your 3-thread allowance, carry MTG_RSS_CAP_GB on every run, and never push."

## USER rulings carried from i17-handoff.md (verbatim)
## USER rulings new in I16 (verbatim, from the I16 brief)
- Q28 (USER 12-26): "I consider it a bug if we have to open main 2 just to reconsider options." and "Unless it is truly
  something relevant to going after combat (like the Krovikan Horror Sacrifice) it should be either considered by the
  original line or after a breakpoint. We often seem to use the second main as a crutch to fix issues with our line or
  breakpoint handling."
- "We can't break "the hit charges what a miss would" for the shared cache."
- "We cannot afford a huge per-thread cache."
- "This is more of a thread specific size that we need to figure out."
- Thread allowance: 3 threads total, engine threads and build jobs together (MTG_BUILD_JOBS<=3); box shared with three
  other agents under an 8-thread cap.

## USER rulings new in I15 (verbatim, carried from i16-handoff.md)
- "We can't break "the hit charges what a miss would" for the shared cache. That was an intention design decision to
  keep games consistent everywhere. However, it sounds like your approach is more of a per-thread cache. In that case
  we should be evaluating what size we need. If you have already done that then let me know what size this requires."
- "That will be the big question mark, though. We cannot afford a huge per-thread cache."
- "But realistically I don't know why we need to test different numbers of threads that much. This is more of a thread
  specific size that we need to figure out."
- Box cap (relayed): 8 threads total (12 when landing).
All earlier rulings: `logs/recursion/i15-handoff.md` lines 60-227 (carried verbatim there).

## Hard rules (from the I16 brief)
MTG_RSS_CAP_GB on every engine run (12 batch / 4 single); no timeouts; long runs `setsid nohup` + `$!` + DONE marker +
a run_in_background waiter (kill -0 or the marker, 115-min cap, re-arm) before ending a turn; never pgrep / pkill by
name; never kill a process you did not start; build only with ./build.sh; scratch under `build/scratch/claude/recursion/`;
no greedy pick in the search window; "do nothing" always an option; a budget may re-price, never make a line unfindable
at unlimited budget; the SHARED cache keeps hit == miss; per-thread memos small and fixed; size per thread only;
references commit-only; rebase only; commit locally, never push; never change mulligan / keep policy or play settings
for the cost gate. 250K handoff rule.
3-thread allowance (engine threads + build jobs, MTG_BUILD_JOBS); scratch now under `build/scratch/claude/recursion/i17/`.
