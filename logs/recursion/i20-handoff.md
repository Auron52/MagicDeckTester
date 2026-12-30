# Recursion I20 handoff (from integrator I19, 2026-12-27)

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/recursion`, branch `recursion-analysis` (LOCAL; never push, never
touch the shared branch). Ledger: `docs/design/analysis-Recursion.md`, section "I19 integration" (end of file).
Scratch: `/workspaces/MagicDeckTester2/build/scratch/claude/recursion/i19/`:
- `one.sh <manifest> <tag> <bin> [ENV=V...]` -- one thread, 4 GB cap, cds into the worktree, game traces in `trace-<tag>/`,
  writes `<tag>.DONE`.
- `run.sh <manifest-relative-to-i19> <threads> <tag> <bin>` -- pooled batch, --resume, 12 GB cap, writes `<tag>.DONE`.
- `p2read.py` -- reads p2 (land / spell arms) against p1's off / g rows (`i18/p1.out`), same seeds, plus an identity check.
- Binaries: `binH` = 448deec62 src + memo verify diag; `binI` = + MTG_LA_BIG_PASS diag (= commit 09ec4aec5 src).
  `i18/binG` = 448deec62 (play-identical to binI). The new build (commit 9b8296ec2 src) lands at
  `<worktree>/build/Release/mtg`; copy it to `i19/binJ` before use.
- ALWAYS run repros from the worktree (one.sh / run.sh do) and check the `[play] ... provider=` line.

## Done (commits, all local)
- `09ec4aec5` print-only diagnostics `MTG_BP_MEMO_VERIFY=1` (re-derive every memo hit, compare) and `MTG_LA_BIG_PASS=<units>`
  (one line per SolveWithLookahead pass charging >= units, with budget context); ledger: gi 48, scenarios, Gods.
- `b88e76613` ledger: p1 readout, d8 b0 recovery, d5 b0 neutrality, gi 31 root analysis.
- `9b8296ec2` diagnostic per-job arms `MTG_PLAYOUT_BP_LAND_PART` / `MTG_PLAYOUT_BP_SPELL_PART` (heurarm slots, default off):
  the playout rule split into its drawn-land half (play a new drawn land into the open drop; no re-solve) and its spell
  half (hand / flashback events only). Both need `MTG_PLAYOUT_BP_RESOLVE` on too. NOT YET BUILT/TESTED (see jobs).

## Measurements (all in the ledger's I19 section)
1. **gi 48 (memo's one slower game, v1 6 -> 7): RECOVERS at d8 b0 = 6** (memo ON under binD/binG/binH, digest
   c0589818505a7a45, 22,146 units, ~3 s; memo OFF identical). I18's "no win" replay ran provider=AntiLifegain (launched
   outside the worktree) -- invalid.
2. **Scenarios** (binH, memo default ON): 799/799; with MTG_PLAYOUT_BP_RESOLVE=1: 799/799.
3. **Gods gi 0 units 218,938 -> 434,411: root-caused, not a memo defect.** Memo verify: 8,777 hits, 0 DIFF. All +215K is
   `la_cand` inside the T2 decision: 112 nested rollout passes (T6, depth 1, FS nest 4) under an EXHAUSTED non-decision
   sub-budget (limit 9,000, gate off, not overrun) = 224,408 units vs 7 passes / 10,996 OFF. Candidates = Life from the
   Loam's full physical-copy target menu (455 triples per prefix; the Gods provider's same-name merge
   MTG_GODS_LOAM_SAME_NAME is off because Magus of the Bazaar is in the root). A memo hit charges nothing, so the
   sub-budget never reaches the overrun ceiling that trips MTG_LA_NESTED_BAIL. Wall unchanged/lower (T2 28-48 s vs 63-97 s).
   Not fixed: a Donate-style nested-exhaustion admission for the Loam fan would be a Gods play change touching the Magus
   exception -> USER option.
4. **p1 (amended playout rule ON vs OFF, binG, seeds 57000+g):** Recursion 200: **+9** (17 better / 26 worse, 129 moved,
   units 1.016x) -- FAILS; Maze's End 60: -4 (5/1, gi 38 slower); Mill 60: -1; Snow / Coinflip / Walls 30: 0; Hinata 30:
   identical (full main 2). Worse games are the fast ones (17 of 26 are OFF 5 -> 6).
5. **d8 b0, rule ON, the 26 slower Recursion games: 26/26 recover** (`i19/d8p1.out`). Maze's End gi 38 d8 b0 NOT yet run.
6. **d5 b0 (unlimited), the 35 changed Recursion games without bottom trials, both arms: identical turns in all 35 (sum
   0), 32/35 identical digests, units 1.009x** (`i19/b0ch.out`). b0 beats or ties both p1 arms everywhere. So the +9 lives
   in the budgeted search shape, not in any lost line.
7. **gi 31 root (MTG_FS_ROOT_DUMP=1, _SIM=1):** T1 pass-1 tails OFF Mesa 6 / Mountain 5 (picks Mountain, game T4); ON Mesa
   5 / Mountain 9 (= cut by Mesa's cutoff), picks Mesa (game T5). ON's tails are BETTER playouts (OFF never plays a land
   drawn by a main-1 Looting: no land at main-1 start, no playout main 2, the drop is lost; ON plays it via land_ev and
   casts Cavalier a turn sooner). No rule defect found; the loss is a better playout shifting shallow-depth evaluations.

## Remaining, in order
1. When the rebuild lands (`i19/build2.DONE`), copy `<worktree>/build/Release/mtg` -> `i19/binJ`; one-game smoke of a
   land-arm and a spell-arm job, then launch **p2**: `run.sh p2/m.json 3 p2 <i19>/binJ` from the worktree (manifest
   already built: 840 jobs = land + spell arms on p1's seeds for Recursion 200, Maze's End 60, Mill 60, Snow / Coinflip /
   Walls 30, plus 20 Recursion `idoff` identity jobs vs p1's OFF digests). Arm a waiter on `i19/p2.DONE`. Read with
   `python3 i19/p2read.py`. Purpose: which half of the rule carries Recursion's +9 (paired heuristics: read both halves AND
   the joint p1 arm). Expect ~2 h at 3 threads.
2. d8 b0 for Maze's End gi 38 (p1's one slower Maze game; rule ON) and for any slower game of an arm that passes net <= 0.
3. If one half is net <= 0 on every deck and its slower games recover at d8 b0, that half is an amended rule meeting
   the bar -> report numbers to the parent (the rule stays DEFAULT OFF until the parent/USER decide). If neither half
   passes, root-cause further; do not ask for an exception.
4. Optional: the Gods Loam-fan nested-exhaustion waste (measurement 3) as a USER option, with numbers.
5. Keep the ledger current; commit locally.

## Jobs running at handoff (detached; I20 owns them)
- **Rebuild** (`./build.sh release -- --target mtg`, MTG_BUILD_JOBS=3, after `touch src/ai/HeuristicArm.h`): pgid 1600542
  (bash 1600542, build.sh 1600543), log `i19/build2.log`, DONE `i19/build2.DONE` (rc=). Nothing else is running.

## USER rulings (verbatim, from the I19 brief)
- Memo, 2026-12-27: "1. In that case I think it is potentially fine. Does it help any other decks?" Parent default taken:
  the memo is generic, as a 6 MB tier-1 category, default ON for every deck. PASS_BUDGET_STOP stays Recursion-only (open
  USER question).
- Caches: "We can't break "the hit charges what a miss would" for the shared cache. That was an intention design decision
  to keep games consistent everywhere. However, it sounds like your approach is more of a per-thread cache. In that case we
  should be evaluating what size we need." / "That will be the big question mark, though. We cannot afford a huge
  per-thread cache."
- Second search, 12-26: "I consider it a bug if we have to open main 2 just to reconsider options." / "Unless it is truly
  something relevant to going after combat (like the Krovikan Horror Sacrifice) it should be either considered by the
  original line or after a breakpoint. We often seem to use the second main as a crutch to fix issues with our line or
  breakpoint handling."
- The bar is the USER's: "+1 is not neutral. 0 is neutral." Do not ask for an exception.
- Earlier rulings, verbatim: `logs/recursion/i19-handoff.md` lines 66-98 (memo ruling relay, Q28, cache size, thread
  allowance 3 threads total engine + build, box capped at 8), and `logs/recursion/i15-handoff.md` lines 60-227.

## Hard rules
MTG_RSS_CAP_GB on every engine run (12 batch / 4 single) + MTG_PGO=0; 3 threads total (engine + build); no timeouts;
long runs `setsid nohup` + DONE marker + run_in_background waiter (kill -0 <pid> or marker; never pgrep/pkill by name);
never kill what you did not start; build only with ./build.sh; never edit a header mid-build; no greedy pick in the search
window; "do nothing" always an option; a budget may re-price, never make a line unfindable at unlimited budget; the shared
cache keeps hit == miss; per-thread memos small and fixed; references commit-only; rebase only; commit locally, never
push; never change mulligan / keep policy or play settings for the cost gate; 250K handoff rule.
