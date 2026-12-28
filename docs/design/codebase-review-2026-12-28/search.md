# Search core review (TurnSolver, AIEngine, budgets, memos, rollout, enumeration)

Snapshot 4df8cc9d7 (`review-1227`). All line numbers are that snapshot's. Read only: nothing built or run.
READ = seen in the code. MEASURED = a number already recorded in the repo. INFERRED = my reasoning, not run.

## Ranked recommendations

### 1. Ladder aspiration carries a win turn from one game into the next -- bug (determinism)
- **Evidence (READ).** `s_pab_seed / s_pab_win / s_pab_turn` are function-local `static thread_local` (TurnSolver.cpp:152925).
  Every top-level pass writes them (:153068). The next decision's pass 1 reads them as its cutoff if only
  `s_pab_seed == state.game_seed` holds (:152967-152972). `ClearPerGameCaches` (:133802) cannot reach a function-local static.
- **Path.** Game A (seed S) ends on a worker. The worker's next game is another job with the same seed S. Its turn-1 pass 1
  starts from A's last win turn instead of unbounded. The suite shares seeds this way: `treefolk 3 1001`, `treefolk 5 1001`
  and `treefolk2hg 3 1001` (regression_cases.sh:990-993), and any paired A/B batch does too.
- **Refutation tried.** A failed bound is re-searched from the root cut, so the pass's win turn stays right. Its unit cost does
  not, and that cost drives the start gate, so depth and play can move. The next game must directly follow on the same
  thread, so this is occasional, not constant.
- **Same defect already fixed next door.** `EtChainClearPerGame` was added because state "keyed on the game SEED alone"
  leaked between the d3 / d5 / 2HG jobs (comment in `ClearPerGameCaches`).
- **Related, known and unfixed.** Mulligan bottom-trial games share the seed too. MEASURED (comment by `s_pabt`): Beasts
  23050104, pass 1 went 889 -> 1545 units and admitted a 50.9k pass 3. The guard (`_pabt`) is only a research key.
- **Live on** the `ladder: sparse` decks with aspiration on: Beasts, Maze's End, Merfolk Turns, Treefolk, Walls
  (Storage Lands turns it off). `shrines-analysis` adds `LadderAspiration()`, which applies the `_pabt` rule to its own
  opt-in decks but leaves these five as they are.
- **Change.** Move the three variables to namespace scope and reset them in `ClearPerGameCaches`. That function already runs at
  game start and after bottom trials (AIEngine.cpp:1664, 2733), so it fixes both leaks. Add them to
  `PerGameCacheDigestForTest`.
- **Benefit.** Those decks' games stop depending on what the worker played before. **Risk.** Moves play / GT slightly on five
  decks. **Effort** S.
- **Verify.** Two jobs, same deck and seed, `--threads 1`: game 2's units and digest must equal the game run alone.
- **Conflicts.** `shrines-analysis` edits these exact lines; do it there or after it lands.

### 2. A field can miss a state key and nothing fails -- safety
- **Evidence (READ).** The build guard is `static_assert(sizeof(Permanent) == 368)` / `sizeof(GameState) == 2016`
  (Dominance.h:250, 769). It cannot fire for a field placed in padding, and fields are deliberately placed there. The file says
  so: "size is a proxy, not a proof ... a same-slot addition is exactly what it cannot catch" (emblem_team_pump note).
- **State is hand-listed in at least ten places:** `BuildSimKeyBase` (134005), `BuildDedupKeyBeforeLandSearchPins` (138097),
  `BuildBreakpointKey` (161014), `FoldPhysicalCards` (129926), `enummemo::Fingerprint` (129780),
  `ScalarStateDiffForDiagnostics` (135995), `dominance::Build`, the route signature (DecisionProviders.cpp:58160-58280),
  the permanent comparison at TurnSolver.cpp:84241, and SpellEffects.h:71507-71541.
- **History (MEASURED in git / docs).** Repeated holes: debcbb48e (three), 1251bfabb (two), 517fbb627, 89f43402f (four),
  650fce3fa, plus poison and rad counters (analysis-Beasts.md:194, analysis-Eldrazi Displacer Flicker.md:386).
- **A hole present today (READ).** `Permanent::garth_chosen_mask` lasts the whole game and decides which Garth names remain
  (TurnSolver.cpp:57229). It is in `FoldPhysicalCards` and `dominance::Build`, but not in the sim, dedup or breakpoint key.
  The leaf table and the FSL line cache key on the sim key. So "Lotus already used" and "Lotus still available" can share an
  entry, and a line replayed from it would hit `ApplyGarthActivate`'s silent return. INFERRED to be rare: the two boards
  must otherwise match, and an unused Garth normally attacks. Five Colour only.
- A second hole is admitted in a comment: `colored_cast_lifegain_used_this_turn` ("folds nowhere", judged benign).
- **Change.** A small check script in the smoke preflight. It parses the fields of GameState / Player / Permanent / Card and
  requires each to appear in each key builder or in an exemption list with a one-line reason (deck constant, scratch,
  boundary-only). I wrote a throwaway version in about 40 lines and it found the Garth hole. It needs the exemption list,
  because many fields are rightly absent or are folded through helpers (`WellStateWord`, `CipherKey`, `DoublerDeferKey`).
  Generating the keys from one field table is the larger follow-up; do not start there.
- **Benefit.** A new card's field must be classified before it lands. **Risk.** The script: none. Folding Garth's mask when
  nonzero can move Five Colour only. **Effort** S for the script, M to write the exemptions honestly.
- **Verify.** Remove one existing fold; the script must fail. **Conflicts.** `shrines-analysis` adds fields to both structs.

### 3. The committed line is replayed without checking the state still matches -- safety (existing proposal, still owed)
- **Evidence (READ).** AIEngine.cpp:6121-6140 pops `m_committed_line.front()` on a phase-kind match alone.
  `docs/design/committed-line-replay-lockstep.md` (deferred 2026-10-09) proposed a counter and then a guard; neither
  `MTG_LINE_REPLAY_LOCKSTEP_AUDIT` nor an equivalent exists in AIEngine.cpp.
- **Cost (MEASURED there).** Prevent Damage s108346 gi345: one library desync turned a T5 win into no win at every larger search.
- **What is new since the proposal.** The Coin work built the comparison: `ObservedPhaseMatches` and
  `DescribeObservedPhaseMismatch` (136165, 136175), used at AIEngine.cpp:1457 and 4668. Only that route uses it.
- **Change.** At commit, apply the line once in the rollout world and store `DedupKeyOf` at each later phase start. At replay,
  compare. Stage 1 counts and prints mismatches (off by default). Stage 2 drops the line and searches again.
- **Benefit.** Stage 1 is a standing detector for executor / rollout disagreement on every deck. **Risk.** Stage 1 changes no
  play; stage 2 changes play only where the line was already stale. Keys that differ harmlessly between the two worlds must be
  triaged first. **Effort** S for stage 1, M for stage 2.
- **Verify.** Revert `MTG_GSZ_SHUFFLE_COPY_ID` (=0) on gi345: the counter must fire. **Conflicts.** None found.

### 4. The 2026-09-09 overrun fix never reached the emulated ladder -- bug (drifted copies)
- **Evidence (READ).** The main ladder's ceiling is 25x the budget with no constant (152901). The emulated ladder's `run_pass`
  still uses `max(2 x limit, 1,000,000)` (151483), and so does the no-leaf value pass (154239). The ruling behind the fix
  is quoted in the code: truncation must be "only for budget reasons", never an absolute unit count.
- **Effect (computed from the constants).** At b20 (18,000 units) the emulated pass may spend 55x the budget against 25x
  elsewhere. At Melira's b120 (108,000 units) it gets 9.3x against 25x. Above ~556 virtual ms it stays at 2x, so raising
  the budget tightens the relative allowance: the non-convergence the fix removed.
- **Live on** the eight `ladder: emulated` decks: 1 Drop Burn, Creature Burn, Hinata, Landfall, Melira Pod, Modern RW Burn,
  NivMizzetCombo, Sea Creatures. The value-pass site needs `commit: model`, which no sidecar sets.
- **Change.** One helper, `PassCeiling(budget, used_before)`, called by every pass site. The formula is written out at ten or
  more places between 151483 and 154509. Leave the escalation's deliberate 2x alone.
- **Benefit.** One rule and convergence with budget. **Risk.** Changes play on those decks where a pass overruns; Hinata is the
  cost yardstick, so re-measure it. **Effort** S for code, M for the A/B.
- **Verify.** Held-out A/B on the eight decks, with `g_emul_overruns` per arm. **Conflicts.** `shrines-analysis` edits the ladder.

### 5. Condemnation escalation re-scores three candidates at every finite budget -- bug (findable-at-large-budget rule)
- **Evidence (READ).** TurnSolver.cpp:159789-159803: the whole pool when unlimited, otherwise `MTG_CONDEMN_ESC_K` = 3 however
  large the budget. The order comes from scores the filter itself biased. `anytime-search-budget-prediction.md:401` lists it as
  "a genuine non-convergence, not fixed here"; it is still there.
- **Reach.** The root `SolveWithLookahead` decision, for Five Colour and Anti-Lifegain (the two providers that condemn), when
  the committed pass's filter removed something.
- **Change.** Keep 3 as the floor, then continue down the sorted pool while the decision's budget is not exhausted. The loop at
  159870 already supports stopping at any point.
- **Benefit.** More budget reaches more candidates, as the 2026-10-06 ruling asks. **Risk.** Changes play on two decks, and only
  where budget is left. **Effort** S.
- **Verify.** `MTG_CONDEMN_ESC_TRACE` finalist counts at b20 / b200 / b2000 / b0 should rise to the pool size; then a held-out A/B.
- **Conflicts.** None found.

### 6. The ladder's fill-in re-search runs with no ceiling -- bug (small)
- **Evidence (READ).** The ceiling is disarmed at 152993. If `attempt.truncated`, the same pass is searched again at
  153044-153054. The `Overrun()` check after it can then see only the per-game and per-decision ceilings. The other copies
  (151492, 153605, 154242) run their fill-in while the ceiling is armed.
- **Cost.** Probably small. The four stats logs I could find show 1-3 fill-ins and 0 units each. They also show every one
  still truncated, so in those runs the fill-in completed nothing; worth a look while there.
- **Change.** Call `FSLineWinComplete`, which exists for this, and disarm afterwards.
- **Risk.** Play moves only if a fill-in overruns; then the existing `Overrun()` branch keeps the pass's own line.
  **Effort** S. **Verify.** Smoke digests should be identical. **Conflicts.** Same region as 1 and 4; do the three together.

### 7. Split TurnSolver.cpp along four seams, coldest first -- simplification / process
- **Today.** 171,925 lines (about 50,000 are comment lines), 627 `thread_local` mentions, about 1,120 `EnvOn` reads. MEASURED:
  692 s at -O3 on the 12-core box, 17 s of it parsing (compilation-profile-2026-11-30.md), so the optimiser is the cost.
  278 of the last month's 563 `src` commits touched it. Five functions hold 51,000 lines: `CollectActions` 15,986,
  `ApplyPlanDirectBody` 11,306, `AppendSubdecisionAxes` 9,692, `EnumeratePlansCoreOnBoard` 7,679, `FSLineWin` 3,861.
- **Already proposed** as backlog B4 item 1. New here: the size (13.5K lines then), the seams, and the order.
- **Seams, with approximate size:**
  1. Cold: `CheckLineExact` and the test seams (165300-end, 6,600 lines). No hot caller, so no inlining risk.
  2. Action collection: `CollectActions` (50065-66051, 16,000). One entry point, called from about ten places.
  3. Plan enumeration and axes (99600-129700, 30,000).
  4. Apply, combat and turn step (78000-99600, 21,600).
  Keys, memos, rollout and the ladders stay. Shared state goes in one internal header.
- **Saving (INFERRED).** With parallel jobs the wall time falls to the largest piece, perhaps a third of today's; total CPU
  rises slightly (about 17 s of parsing per new file). It does not help an edit to SpellEffects.h (72,795 lines, 91
  commits last month), which rebuilds everything anyway.
- **Error rate.** The gain is that a file-local helper or thread-local in one piece is no longer reachable from the others.
- **Risk.** Release has no LTO, so hot calls across a seam may slow down. Play must stay byte-identical. **Effort** M for
  seam 1, L for the rest.
- **Verify.** Digests identical, plus instruction counts (callgrind), as B4 item 2 did. Stop after any seam that costs speed.
- **Conflicts.** Every branch that touches the file. Do it in a quiet window, one seam per landing.

### 8. Retire the search experiments spelled inside the deck key -- simplification
- **Evidence (READ).** 89 `.find("_...")` tests read experiment switches out of `valuearm::t_deck_key`, which is the profile's
  source path (AIEngine.cpp:3870; "the deck key -- the profile path -- holds `_pab`"). Examples: `_pabx`, `_pce`, `_pck`,
  `_pwe1`, `_pgk`. They sit inside the main ladder loop.
- **Cost.** `mtg --list-flags` and the unknown-flag warning cannot see them, a path containing one of these strings changes the
  search, and they make the ladder (items 1, 4, 6) hard to read.
- **Change.** List each suffix with its recorded verdict in `sparse-heuristic-ladder.md`. Delete the losers with the USER's
  sign-off; turn survivors into `value_play` fields.
- **Risk.** None for play if no shipped path contains a suffix; check that first. **Effort** M. **Verify.** Smoke byte-identical.
- **Conflicts.** `shrines-analysis` (the ladder), and any branch still running these arms.

## Checked and found sound, or already settled
- **Discarded passes.** Not a target. Donate's "65.5% waste" was corrected to about 5.7% (the counter double-counts nested aborts
  and counts rescued passes), and a projected abort was built and refuted (+0.50 / +0.40 turns). An aborted pass keeps a
  strictly better win. The `waste_units` line still prints the misleading total; relabel it when next there.
- **No-greedy.** `Solve` is called only with a `GreedyPermit`; its sites are the horizon leaf, the depth-0 runner and a test seam.
- **Do nothing.** The idle pass is restored at each search root I found: 147576, 155572, 156047, 157051.
- **Mid-turn memos.** `casts_remaining_this_turn` and `free_casts_available` are absent from the sim key but present in the
  breakpoint key that the main-1 and main-2 memos use.
- **Memo stores under a budget.** The m2 memo replays its truncation and condemnation counts; the leaf table's no-win entries
  carry their bound and leaf grade.
- **Plan-space caps.** The enumeration's dropped groups return through waves; the tighter cap applies only to the greedy walk.

## For the USER to consider
Nothing. No ruling looked costly enough in this area to question.
