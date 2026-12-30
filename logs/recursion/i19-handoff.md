# Recursion I19 handoff (from integrator I18, 2026-12-27)

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/recursion`, branch `recursion-analysis` (LOCAL; never push, never
touch the shared branch). Ledger: `docs/design/analysis-Recursion.md`, section "I18 integration" (at the end of the file).
Scratch: `/workspaces/MagicDeckTester2/build/scratch/claude/recursion/i18/`: driver `run.sh <manifest> <threads> <tag> <bin>`
(pooled, --resume, writes `<tag>.DONE`); reader `pairs.py <out>...` (within-run `<deck>__off_gNNN` vs `<deck>__g_gNNN`
per deck, real units = units - bottom_work); manifest makers `mkv1.py`, `mkp1.py`; `agg.py` (pbr-trace summary).
Binaries: `binD` = `41d101b08` src (generic memo); `binG` = `448deec62` src (+ the amended playout rule, default OFF;
memo identical to binD). `HEAD:src` was 75999a397e52 before I18.

## Done (commits)
- `41d101b08` THE MEMO GENERIC: tier-1 ledger category `bpmemo` (core/Tier1Ledger.h; 6 MB/thread, `MTG_TIER1_BPMEMO_MB`,
  0 = unbounded diagnostic; not changed by MTG_TIER1=0), LRU, frozen literal-weight size formula (EntBytesFrozen), cleared
  per decision epoch (thread-local) and per game (`bpstepmemo::ClearPerGame` in ClearPerGameCaches); ledger accounting via
  tier1::Set. `MTG_BP_DECISION_MEMO` default ON every deck (EnvOn(..., true); per-job false turns it off). PBS stays the
  Recursion opt-in (runs only beside the memo). Ledger total 86 MB/thread (+ the 24 MB in-win cache). Unit tests 91/91.
- `448deec62` PLAYOUT RULE AMENDED (MTG_PLAYOUT_BP_RESOLVE still DEFAULT OFF):
  (a) ZoneCard fix: hand cards are name-only placeholders, so raw `c.IsLand()` was false -> I17's land_ev path NEVER fired
  in real play and every drawn land was a zero-cost "new option" (even with no drop left) -> wasted re-solves (Recursion
  gi 23: land-only events were the largest group, ~all empty/old-only). Now `ZoneCard(c).IsLand()`.
  (b) a land is a new option only as land_ev (all hand lands new, drop open, first plan's land undecided);
  `MTG_PLAYOUT_BP_LAND_NAME=1` = old rule (diagnostic).
  (c) SCOPE: only where the playout has no full post-combat main (`second_main` false); `MTG_PLAYOUT_BP_RESOLVE_M2DECKS=1`
  = I17 scope (diagnostic). Niv gi 85 root cause: the T5 board as a fixture reads 5 under BOTH arms (I17 lead refuted);
  the change is one level up -- the T4 playout solve under the rule casts Signet + Preordain + Curiosity in main 1 instead
  of OFF's "Curiosity now, Signet + Preordain in main 2 after the Curiosity combat draw" (the T5-kill line). Niv has a full
  playout main 2, so the rule only moves casts ahead of combat draws (the USER's "relevant to going after combat").
  (d) print-only `MTG_PLAYOUT_BP_TRACE=1`. Tests: Niv-board fixture + placeholder drawn-land test; 5/5 playout cases.
  gi 23 (d5 b20, rule ON): re-solves 3246 -> 2346, empty 1169 -> 246, lands played 333 (was 0); still T6 (OFF T5).
  Probe (1 game each, binG, rule ON): rule inactive (0 plans) on Buyback, Donate, Hinata, Modern Auras, Niv (full main 2
  -> byte-identical to OFF; Buyback/Donate's -2 go too); active on Mill, Snow, Coinflip, Walls, Maze's End, Recursion.
- `afa4be18a` ledger: v1 table, cost, Gods anomaly, PD gi 42. Also in the ledger (uncommitted? no -- committed): d8s
  results (all 11 a2 Recursion slower games recover at d8 b0), memo + rule sections.

## Measurements
- **v1** (binD, one pooled batch, 2 threads, 3409 jobs, seeds 56000+g; off = memo false, g = defaults; x2's 31 decks at
  shipped settings n 60/30/16, Recursion d5 b20 + Hinata b30 100 games same seeds): **every deck net <= 0**. Recursion
  -10/100 (10 better / 1 worse, gi 48 6 -> 7), real units 0.607x; Jumbo -1 (0.546x); EDF, Maze's End, Shades 1 digest
  moved each, 0 turns; all others 0 turns, 0 moved. **Recursion PRIMARY (memo + PBS defaults) 43,990 / Hinata 70,858 =
  0.621x** (memo off 1.022x). **Gods gi 0 units 218,938 -> 434,411 with digest and wall unchanged** (deck 1.175x; not
  root-caused; suspect NoteChargingSubsearch keeping an enclosing computation out of a free-hit cache).
- **PD gi 42 generic PBS at d8 b0 (binD): T5** (= OFF; recovers).
- x2 at 4 MB (I15) is in the ledger's I15 section; 6 MB here is the validating run.

## Running at handoff (detached; I19 owns them; do not kill unless superseded by your own decision -- they are agent
experiments, not USER runs)
1. **p1** (binG, 2 threads): amended rule ON (`g`) vs OFF, seeds 57000+g: Recursion d5 b20 200 games, Mill 60, Maze's End
   60, Snow 30, Coinflip 30, Walls 30, Hinata 30 (identity check), 880 jobs, 328 done at handoff. Driver PID 1497031
   (pgid 1497031), output `i18/p1.out` / `p1.err`, DONE marker `i18/p1.DONE`. (It was restarted once from 1 to 2 threads
   with --resume; its first 162 rows came from the 1-thread run -- same binary, so identical.) Read with
   `python3 i18/pairs.py i18/p1.out`. Bar: net <= 0 per deck, every slower game recovers at d8 b0 (run the slower games
   as single d8 b0 jobs, cf. `i18/d8/rec48.json`).
2. **gi 48 d8 b0 replay** (binD, 1 thread, memo default): Recursion seed 56048 gi 48 depth 8 b0. PID 1497041 (pgid
   1497040), output `i18/d8/rec48.out`, DONE `i18/d8/rec48.DONE`. v1: off 6, g 7. Recovers if <= 6.

## Remaining, in order
1. Read rec48 -> ledger (v1 recovery bar). Then scenarios with the memo default ON (`MTG_BIN=<binG> SCEN_JOBS=<free
   threads> bash test/scenarios.sh`; binG = binD + rule default OFF) and with the rule ON (`MTG_PLAYOUT_BP_RESOLVE=1`).
2. Read p1 -> ledger; root-cause any slower game; d8 b0 the slower games. The rule stays DEFAULT OFF regardless; the parent
   reports the numbers (do not ask the USER for an exception).
3. Optional: root-cause Gods gi 0 units doubling under the memo (seed 56000 gi 0, Gods profile, b from cases.tsv; 4 min per
   arm; MTG_BP_MEMO_CENSUS=1).
4. Unchanged open USER questions: cost (I16 item 2), PBS generic (now has PD gi 42 d8 b0 = 5), plan-price calibration;
   never change the plan price.

## USER ruling 2026-12-27 on the memo (relayed by the coordinator, verbatim)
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
I18 brief on the playout rule: "It fails the bar: Niv +3/120 and Recursion +3/200. The bar is the USER's ("+1 is not
neutral"), so it stays OFF. Do not ask the USER for an exception; that is the USER's call alone, and the parent reports
the numbers. The work is to root-cause and amend."

## Earlier USER rulings (verbatim)
- Q28 (USER 12-26): "I consider it a bug if we have to open main 2 just to reconsider options." and "Unless it is truly
  something relevant to going after combat (like the Krovikan Horror Sacrifice) it should be either considered by the
  original line or after a breakpoint. We often seem to use the second main as a crutch to fix issues with our line or
  breakpoint handling."
- "We can't break "the hit charges what a miss would" for the shared cache. That was an intention design decision to
  keep games consistent everywhere. However, it sounds like your approach is more of a per-thread cache. In that case
  we should be evaluating what size we need. If you have already done that then let me know what size this requires."
- "That will be the big question mark, though. We cannot afford a huge per-thread cache."
- "But realistically I don't know why we need to test different numbers of threads that much. This is more of a thread
  specific size that we need to figure out."
- Thread allowance: 3 threads total, engine threads and build jobs together (MTG_BUILD_JOBS<=3); box capped at 8 threads.
- All earlier rulings: `logs/recursion/i15-handoff.md` lines 60-227 and `logs/recursion/i18-handoff.md`.

## Hard rules
MTG_RSS_CAP_GB on every engine run (12 batch / 4 single) + MTG_PGO=0; no timeouts; long runs `setsid nohup` + DONE marker +
a run_in_background waiter (kill -0 <pid> or the marker; note `setsid` forks, so read the real PID with ps); never pgrep /
pkill by name; never kill a process you did not start; build only with ./build.sh; no greedy pick in the search window;
"do nothing" always an option; a budget may re-price, never make a line unfindable at unlimited budget; the shared cache
keeps hit == miss; per-thread memos small and fixed; references commit-only; rebase only; commit locally, never push;
never change mulligan / keep policy or play settings for the cost gate; 250K handoff rule.
