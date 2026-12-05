# Keep Mana m2 deferral (one-plan tail) + split-tap bank rule -- HANDOFF (2026-12-05)

Worktree `.claude/worktrees/keepmana-m2`, LOCAL branch `keepmana-m2` from d68a60d8d. NEVER push (subagents never push).
Brief: `.claude/worktrees/keepmana/logs/keepmana/m2-brief.md` (62f468965 on keepmana-analysis).
CPU: cores 0,4,5 (`taskset -c 0,4,5`, `--threads 3`, `MTG_BUILD_JOBS=3`); USER cap 6 threads for the session.
Scratch: `/workspaces/MagicDeckTester2/build/scratch/kmm2/`.

## Commits
- `aaa0df2c5` (keepmana-m2, local) WIP: all the code below + the drafted `docs/design/keepmana-m2-defer.md` (sections
  1-4; section 5 Measurement empty).

## Root cause of the old variants' +0-17% units (found by reading the code; not separately measured)
1. A SECOND SEARCHED FRAME: the restricted post-combat main (`RestrictedSecondMainLive`) ran `SolveSecondMainInSearch`
   / the FSLineWin m2 plan loops at every simulated turn where a deferred action was payable post-combat, so each
   main-1 plan re-branched cast/pass after combat ((m1 plans) x (m2 plans) vs base's one enumeration), and it opened
   on turns no line casts anything.
2. A FLEET FOLD SWITCHED OFF DECK-WIDE: `KeepManaProvider::MayOpenRestrictedSecondMain` returned true whenever a lever
   was on; `TurnSolver::KillOnlyNoM2Parity` (TurnSolver.cpp ~119140) requires it false, so the sound kill-only rollout
   fold `MTG_LEAF_KILL_ONLY_NOM2` was off for every turn of every game under A or B.

## Design chosen: the one-plan deferred tail (coordinator's target shape) -- CODED, build in progress
- Main 1 is enumerated exactly as single-main (no CollectedActionAllowed filter; restricted-main hooks removed).
- `TurnSolver::SplitPostCombatTail(s, plan, head, tail)` (TurnSolver.cpp, before `StampM1Hand`): provider hook
  `DecisionProvider::MayDeferToPostCombat()` / `DefersToPostCombat(s, a)` (DecisionProvider.h) picks the deferred
  actions; head = the rest (+ land + all pins); tail = deferred actions in order, land_decided=true/"" and no bp pins.
  Refuses under HumanPlayActive.
- Rollout: `ApplyPlanDirect` entry (param renamed `plan_in`; `plan` = head when split) attaches the tail to
  `GameState::m2_tail` (new `std::shared_ptr<const M2DeferredTail>`, struct in TurnSolver.h after class TurnSolver;
  segments + turn_seq + key) unless bp_resume; StampM1Hand stamps the WHOLE plan (`plan_in.actions`).
  `SimulateCombat` end: `TakePostCombatTail` + `ApplyPlanDirect(state, tail, false)`; Kozilek's draw takes the
  default post-combat continuation inside that apply. `SimulateEndAndStartNextTurn` resets m2_tail (backstop).
- Keys: BuildSimKeyBase folds `M2TailKeyOf(*m2_tail)` value-gated; Dominance.h folds it too and the sizeof guard is
  now 1816 (+16, comment added). `M2TailKeyOf` declared in GameState.h, defined in TurnSolver.cpp.
- Executor (AIEngine::TakeTurn): `split_post_combat_tail()` lambda called after the StampM1Hand block (search branch)
  and at the end of the d0 branch; main 2: `exec_tail` takes the pending tail as `plan` and skips the solve block
  (`if (play_this_phase && !exec_tail)`), installs cast_trigger_target_exec; `play_this_phase` also true for the rest of
  that main 2 after a tail ran (thread_local owner/turn, so GameEngine's draw re-entry re-solves behind Kozilek).
- KeepManaProvider: `MayDeferToPostCombat` = M2DeferOn(); `DefersToPostCombat` = IsDeferredAction(a) &&
  M2DeferTurn(s); `RestrictedSecondMainLive` = tail pending this turn (executor-only in practice).
  New lever `MTG_KEEPMANA_M2_DEFER_UNTAP` (heurarm KEEPMANA_M2_DEFER_UNTAP, default OFF; HeuristicArm.h enum + kNames);
  `keepmanaprune::IsUntapperDef` = non-creature, non-land, non-instant/sorcery with end_step_untap_lands or
  each_upkeep_untap_all.
- Disclosed residual: a deferred action inside a mid-plan breakpoint CONTINUATION executes in main 1 (both worlds).

## Chamber (split-tap) predicate as built -- ManaPayment.cpp `PreCombatHoldSplitTapLands`
SplitTapLandWastes(p) = land && produces_amount >= 2 && produces has G and non-G && no convert retainer (Kruphix /
Horizon Stone). Pre-combat bank: every free {G} source banks as {G} (Breeding Pool too, also with a main 2 coming --
old pure_green_lands param replaced by `hold_split_tap`); a split-tap land is HELD iff
(a) NOT lethal: TurnSolver::ProjectedAttackDamage(board with everything banked) < Opponent().life; AND
(b) post-combat main coming (uses_second_main || HumanPlayActive() || m2_tail pending this turn) AND holding pays more:
    post-combat pool = AvailableManaPool + floating GREEN only, compared banked vs held; tail: longer paid prefix of the
    tail's Action::cost sums; real/human main 2: any non-land hand card payable held and not banked.
Bank-fold comment (c) rewritten: holding is a USER-ruled heuristic restriction, not a dominance. Seed 77015 T5
(Kruphix lacking the Pool's {U} in a human main 2) is re-opened -- disclosed in the doc.

## Tests (written, not yet run): test/unit/test_keep_mana_provider.cpp
Old deferral tests replaced: plan set unchanged + split (A, U); tail executes after combat (Omnath 13 vs 3 reference,
Kozilek draws 4 post-combat); split-tap rule SUBCASEs (nothing later -> bank, tail needs it -> hold & Pool banked,
lethal -> bank, uses_second_main -> Pool banks); B gating. The Emrakul-loop test kept unchanged.

## Running jobs / markers (all mine)
- Build: `build2` chain (setsid; mtg + mtg-analyze, then mtg-test target) -> `$S/build2.log`, `$S/build2.DONE` (rc).
- `$S/chain.sh` (setsid, log `$S/chain.log`): waits build2.DONE==0, copies `$S/bin/mtg-new`, runs
  `mtg-test -tc='*Keep Mana*'` -> `$S/unit_km.out` + `UNIT_KM_DONE`; then the pooled A/B
  (`$S/ab/ab.json`: 5 arms base/a/b/au/bu x d3 b10 seed 84001 / d5 b20 seed 85001 / 2HG d5 b20 seed 86001, 150 games
  each, 2250 games, ~4 h on 3 threads) -> `$S/ab/ab.out`, `AB_DONE`; then the base check on the PRE-CHANGE binary
  `$S/bin/mtg-pre` (= d68a60d8d: its MTG_ENGINE_FP 1ac01590... matches `git archive d68a60d8d src`), 30 games/shape ->
  `$S/pre/pre.out`, `PRE_DONE`; then `$S/CHAIN_DONE`.
  If the build FAILS the chain writes CHAIN_DONE "build rc=..." and stops: fix, rebuild, relaunch chain.sh.
- Manifest generator: `$S/mkab.py <games> <out> [arm,...]`; pairing script template:
  `build/scratch/kmprov/pair.py <logsdir> <ab.out>` (edit arm names: base/a/b/au/bu).

## What remains, in order
1. Build green (fix compile errors if any). Check `unit_km.out` (if a test fails, kill the A/B -- it is our own run).
2. Watch the A/B's first 10 min (`ab.err` heartbeat near 3/3). When done: pair per game vs base (avg win turn, unwon=9,
   faster/slower, units/game per shape, ratio vs base -- the goal is cost AT OR BELOW base). Compare base vs pre
   (first 30 games per shape must be identical).
3. Every slower game: single-game repro at `--depth 8 --budget-ms 0`, both arms (`seed = base+gi`, `game_index = gi`).
4. Validate: full `mtg-test` (build its target), `test/scenarios.sh`, smoke (`THREADS=3 MTG_PGO=0 taskset -c 0,4,5
   bash test/regression.sh smoke`); known pre-existing movers vs GT: the 4 Gods rows + Cyclone d5 s1001; any other
   mover needs a reason (Omnath-like pump / split-tap land under uses_second_main).
5. Fill `docs/design/keepmana-m2-defer.md` section 5 (already drafted 1-4) and update `keepmana-provider.md` section 2
   to point at it. Do not edit the ledger. Commit locally. Do NOT flip a default.
6. Report: the Chamber rule (above), tests, the A/B table with slower-game attribution, smoke movers, and the USER
   decision stated plainly: A vs B, with or without the untappers.

## USER quotes (verbatim, from the brief and the coordinator's addenda)
- 2026-12-04: *"We could try just putting the Eldrazi and Eldrazi search in main 2 all of the time or exactly when
  Omnath might need it, but I guess even that has some potential issue with Omnath + Simic Growth Chamber. Still
  potentially a solid way to handle this without any significant increase in the search cost."*
- 2026-12-05: *"I think we should be doing the main 2 thing I mentioned since Omnath likes to be able to attack with
  power."* (adopt the deferral; WHICH variant -- A "all of the time" or B "exactly when Omnath might need it" -- is for
  the parent to put to the USER with the data)
- 2026-12-05: *"Arguably we could even put the untappers in main 2."*
- 2026-12-05: *"Simic Growth Chamber is the only difficult one because the blue will be wasted. If we need the mana for
  later and don't have lethal we should keep it up. Otherwise we can tap."*
- 2026-12-05: *"So, to be clear reducing its cost by reducing the cost of search is a great thing, because it helps
  everywhere. What I don't want to do are changes that only impact the performance before the mulligan profile."*
- 2026-12-05 (addendum): *"We just need to find a way to avoid heavy cost there, and in theory that should be possible
  if we are smart about it."*
- 2026-12-05 (addendum): *"Since we are splitting items that go in one and the other phase."*
Coordinator's target (addendum): ONE main-phase plan, same plans as single-main; deferred actions tagged to execute
after combat; evaluation order main-1 actions -> bank -> combat (Omnath pumped by unspent green) -> deferred tail paid
from retained pool + untapped sources; Kozilek's draws open the full menu afterwards; no greedy; "do nothing more"
stays offered; report units per arm vs base, goal at or below base; say what cannot be kept inside the one plan.

## STATUS (at handoff)
- build2.DONE = 0: `mtg`, `mtg-analyze` AND `mtg-test` (incl. the new test file) all compile from aaa0df2c5.
- chain.sh ran the Keep Mana unit cases: **rc=1, 8 assertions failed** (`$S/unit_km.out`). I KILLED the chain and
  the A/B it had just started (our own run, 1 s old); nothing is running. The pre check never ran.
  Failures (fix these FIRST, before relaunching chain.sh -- it re-runs units, A/B, pre check):
  1. `test/unit/test_keep_mana.cpp:224-233` ("...a main 2 keeps duals untapped"): the OLD pure-{G}-only rule's test.
     Expected: the USER's ruling (Pool banks as {G} with a main 2 coming) replaces it -- rewrite the test to the new
     rule (Pool banks; a split-tap land per PreCombatHoldSplitTapLands).
  2. `test_keep_mana_provider.cpp:368-369` (split-tap SUBCASE "a tail Kozilek that needs the Chamber's second mana"):
     the Chamber was BANKED, expected held. Debug PreCombatHoldSplitTapLands: check AvailableManaPool counts an
     untapped Chamber as 2 ({G}+{U}), that the tail's Action::cost is {10}, and the (a) lethal probe
     (ProjectedAttackDamage vs life 40).
  3. `test_keep_mana_provider.cpp:445` (Emrakul loop, variant A): the SEARCH world (SimulateToEndForTest) now wins in
     round 6, not 5 (the executor world line above it passed). A real defect signal in the rollout tail path --
     suspects: the tail's Eye tutor -> found Emrakul cast continuation after combat; Emrakul's extra turn timing from a
     post-combat apply; the bank/tail mana (10 floating colourless under Kruphix). Repro with that test alone
     (`mtg-test -tc='*Emrakul loop*'`).
- Nothing measured yet. No unit test run yet.
