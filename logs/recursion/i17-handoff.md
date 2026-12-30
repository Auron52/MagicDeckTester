# Recursion I17 handoff (from integrator I16, 2026-12-27)

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/recursion`, branch `recursion-analysis` (LOCAL; never push; the
parent lands it). Ledger: `docs/design/analysis-Recursion.md`, section "I16 integration". Scratch:
`/workspaces/MagicDeckTester2/build/scratch/claude/recursion/i16/` (driver `run.sh <manifest> <threads> <tag> <bin>`;
readers `rpair.py <tag>.out` (Recursion arms vs k1 / x3; keeps the FIRST line per job -- a `--resume` reprints reused
jobs with bottom_work=0), `qscr.py <tag>` (suite screen off vs g), `id/idchk.py`; manifests `mkq.py`; binaries
`bin5` = 7fbb0a557 src, `binA` = aafb46893 src, `binB` = 0df285f82 src (current src)).

## Done (commits)
- `aafb46893` (1) `DecisionProvider::PassBudgetStopOptIn` (Recursion yes): `MTG_PASS_BUDGET_STOP` unset -> the stop runs
  where the provider opts in AND `MTG_BP_DECISION_MEMO` is on (it was measured only beside the memo); =1 all decks, =0
  none. (2) memo: `MTG_BP_DECISION_MEMO` alone = the candidate (decision scope, `kBpMemoBytes` 6 MiB, LRU), DEFAULT OFF;
  `EntBytesFrozen` = literal weights (7fbb0a557 sizes), never sizeof; entry cap deleted (manifest `bp_memo_cap` only 0);
  KB / LRU knobs diagnostic; `MTG_BP_STEP_MEMO` alone diagnostic. (4) `MTG_PLAYOUT_BP_RESOLVE` (heurarm, DEFAULT OFF) +
  diag `MTG_PLAYOUT_BP_RESOLVE_ALL`, `MTG_PLAYOUT_BP_STATS`; unit test `test/unit/test_playout_bp_resolve.cpp`.
- `0df285f82` playout rule: a new hand card counts only if the total mana covers it; Q28 root-cause ledger.
- `01e88fa1d` ledger q2.
- Identity (`id1`, 99 / 99 identical to I15 rows): PD / Gods / LFE off-m-mp, Hinata 3, Recursion opt-in == x2 mp,
  explicit PBS off == x2 m, `MTG_BP_DECISION_MEMO` alone == x3 pl6m (6 MB LRU + PBS, 0.647x Hinata).
- d8 b0 (item 3, `d8/`, bin5): ALL slower games of the memo / memo + PBS arms recover (LFE 38 -> 4, PD 42 -> 5, Gods 0
  -> 5, Recursion 23 / 27 / 57 / 75 -> 5). Ledger table written.
- Q28 root cause (ledger): ALL mode reproduces I13's fixpoint (17 / 17 digests); 44% of its applied re-solves used no
  new option; the gated rule on the same games: worse set +19 -> +6 turns, better set -13 -> -9.
- q2: Recursion d5 -0.010 (se 0.061, 9 / 11, 1.031x units), d3 -0.040 (se 0.065, 14 / 14, 0.994x), memo+PBS arm +0.010
  (se 0.044, 9 / 10, 0.996x); suite screen 48 identical / 29 units-only / 4 moved (Buyback, Hinata, Mill, Niv). Unit
  tests 90 / 90; scenarios 799 / 799 with the rule ON.

## Running at handoff (started 05:28 UTC by I16)
- `q3` (binB, 2 threads, 1,040 jobs): held-out A/B of the rule, seeds 52000+g: Buyback / Hinata / Mill / Niv 60 games,
  Maze's End / Modern Auras / Donate / Coinflip / Walls / Snow 30, Recursion d5 b20 100 (`h5off` vs `h5g`). Output
  `i16/q3.out`, DONE `i16/q3.DONE`. Driver PID 1329728 (pgid 1329728). Read with `qscr.py q3` (decks) and
  a pairing of `h5g` vs `h5off` (rpair.py pairs only the 42000 arms; adapt).
- `d8q/` (binB, 1 thread): d8 b0 repros of every Q28-rule slower game (d5 + d3 union: 0, 4, 6, 13, 18, 23, 35, 37, 41,
  42, 53, 57, 62, 73, 74, 94, 97; flag ON). Per game `<name>.out` / `.DONE`, queue DONE `d8q/q.DONE`. Queue PID 1329732 (pgid 1329732); checker `python3 d8q/chk.py`. Recovery = the d8 b0
  win turn <= the committed arm's play-setting turn (k1 `bp` for the d5 list, `b3` for the d3 list).

### Interim results at handoff (~06:50 UTC)
- d8q: 11 of 17 done, ALL RECOVER (gi 0, 4, 6, 13, 18, 23, 35, 37, 41, 42, 53); left: 57 (running), 62, 73, 74, 94, 97.
- q3 (872+ of 1,040 played), rule vs off, `qscr.py q3` real units:
  buyback n=60 moved 4 dturn -2 0.971x; donate n=30 moved 3 -2 1.217x; hinata n=60 moved 2 0 1.046x;
  mazesend n=30 moved 6 **+1** 1.082x; niv n=60 moved 3 **+1** 0.987x; snow n=30 moved 1 0 1.055x;
  coinflip n=5 0 moved; modernauras n=30 0 moved; walls n=30 0 moved. Mill and Recursion h5 not yet read.
  If Maze's End / Niv stay net +1 at completion, they FAIL the net <= 0 bar: root-cause their worse games (diff logs).

## Remaining, in order
1. Read q3: each deck's aggregate must be net <= 0 vs off; Recursion held-out. Read d8q: every slower game must recover;
   root-cause any that does not. Then, if both hold, report the rule to the USER as ready (it is a play change: default
   ON would need smoke / regression GT accepted for the movers). If a deck is net > 0, root-cause its worse games (diff the
   game logs: single game `--log-dir`, `i16/dv/run.sh` + `dv/diff.py`).
2. Cost: the rule's real units +3% on Recursion d5 (0.996x with the memo), Hinata +2.8% (10 games); the PRIMARY with the
   rule = Recursion(memo + PBS + rule) / Hinata(rule) -- measure both in one batch if it is to be adopted.
3. USER decisions (unchanged): memo SIZE (flip `MTG_BP_DECISION_MEMO` default ON = adopt 6 MiB LRU; PBS for Recursion
   follows by the opt-in) and PBS generic vs Recursion-only (generic = base `PassBudgetStopOptIn()` returns true).
4. Optional (handoff i16): PBS-alone gi 90; plan-price calibration (USER question; never change the price); cheaper H1.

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
