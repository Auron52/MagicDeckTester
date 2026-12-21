# One-applier STEP 0 census -- handoff (2026-12-21 ~06:40 UTC)

Worktree: `/workspaces/MagicDeckTester/.claude/worktrees/one-applier`, branch `wip/one-applier-20261221`
(created from origin/phase-1-2-deck-analyzer c38d98e1f). Plan/basis:
`/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/twin-applier-breakdown/report.md` (section 5).

## Done
- Census code written and committed as WIP (see the commit that adds this file; `git log -1`). **NOT BUILT YET, NOT RUN.**
  It has never compiled. Expect small compile fixes (see "Compile risks").
- Analysis script `logs/one-applier/census_summary.py` (untested against real output).

## What remains, in order
1. **Build**: `./build.sh` (Release) in the worktree. This is a fresh worktree build (no `build/` yet; build.sh makes it a
   symlink into `/workspaces/MagicDeckTester/build/wt/one-applier`), i.e. a full compile, so it counts as a BIG process.
   Before it, run `ps -eo pid,etime,args | grep -E '[m]tg.*--batch|[r]egression.sh|[b]uild.sh'`. At handoff another session's
   32-thread batch (PID 2743561, binary under build/scratch/mana-proto-a/, expected to end ~07:00 UTC) was running.
   Wait on its PID with a run_in_background waiter, never in the foreground. A 2-slot box_lane job (PID 2570806, d8b0
   replay) may keep running. The 9p ~200 s wait is ALREADY SATISFIED: the last source edit was ~06:36 UTC.
2. **Smoke, flag ON vs GT**:
   `MTG_PGO=0 MTG_ONE_APPLY_CENSUS=1 MTG_ONE_APPLY_CENSUS_OUT=/workspaces/MagicDeckTester/build/scratch/one-applier/smoke-on.jsonl bash test/regression.sh --smoke`
   (run_in_background). The env passes straight through to the batch and the scenario side stage. It must be ALL PASS
   (byte-identical digests). Do NOT `--accept`. If anything FAILs, a census side effect leaked into play: find it (the
   likely suspects are listed under "Risks"), fix it, rebuild, and rerun.
3. **Smoke, flag OFF** (same command without the two env vars). It must also be ALL PASS. It should be by construction, but
   the `onecensus::Timed` lambda wrappers sit on play code with the flag off too.
4. **Collect and classify**: `python3 logs/one-applier/census_summary.py <jsonl> --examples 3`. The smoke is 73K games, ~59K of
   them d0 (1000 per deck), so the census file may be several hundred MB on the build volume. That is fine, but read
   it only through the script. If the searched (d>0) sample is thin for a deck, run ONE pooled `mtg --batch` (more
   seeds at the deck's play depth/budget; copy the smoke manifest rows, change seeds), never a loop of runs, and keep its
   output in build/scratch/one-applier/. Classify the differences into (1) executor sequencing/payment drift, (2) apply_one
   wrong on the rules vs the stack/EffectHandler route, (3) executor wrong, (4) census artifact. Report per deck: equal %, class
   counts, breakpoint share, re-solve rate, apply times. Kill rule: flag it LOUDLY if there are more than ~15 distinct kind-2
   classes, or under ~80% equal on any deck.
5. **Report**: `logs/one-applier/census-report.md`. Commit with `git add -f` and the trailer
   `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`, then push the wip branch (rebase, never merge).
   Never land on phase-1-2-deck-analyzer.

## USER rulings (verbatim, from the brief)
- "Making the applier and payer the same seems to make sense from where I'm standing as long as we can be careful to avoid introducing payment issues of any type while we do so. In that vein, the Oracle should remain separate so it can hopefully catch any such issues. Minimizing these issues is one of the potential few advantages to having multiple implementations, but it does seem much less important than avoiding churn and we at least have the Oracle as a backup."
- "Some parts will be incremental obviously, but the idea is to minimize the work involved and especially ensure don't have to churn a whole lot to complete the incremental work."
- "5-8 weeks is a extremely long time o implement any refactor" (the revised estimate is 13-18 days; this census tests it).
- Hard constraints from the brief: never push to or land on phase-1-2-deck-analyzer; never edit shared defaults, deck profiles,
  GT, test/regression_gt.txt or references/; no `--accept`; build only with ./build.sh; one big process at a time; no `pkill -f`;
  no `timeout`; scratch goes to build/scratch/one-applier/; hand off at ~250K context.

## Design choices (all in the code)
- **Files**: new `src/ai/OneApplyCensus.h` (flag reader `onecensus::On()` = `EnvOn("MTG_ONE_APPLY_CENSUS")`, DEFAULT OFF; the
  solve timer; `PhaseEndScope`); implementation in `src/ai/AIEngine.cpp` (namespace `onecensus`, right after `execgreedy`);
  one scope line in `GameEngine::MainPhase`. TurnSolver.cpp/.h and EngineFlags.h are deliberately untouched, so an iteration
  recompiles only AIEngine.cpp and GameEngine.cpp. The FlagRegistry is generated from source, so no registry edit is needed.
- **Arm points** (TakeTurn, `census_arm` lambda): the m2 post-combat tail (`src=tail`), right after
  `restart_main_preparation(plan)` in the d>0 branch (`src=observed|commit|nc|fresh`, `verified` = fd_plan_verified),
  and the d0 runner branch after the aura-swap pin (`src=d0`). All of them sit after the plan is final and before
  StampM1Hand, split_post_combat_tail, the land drop and any pins. Gated on real play only: `!m_in_rollout &&
  g_real_resolution && !m_shared_tt && !m_external_chooser && !HumanPlayActive()`, so bottoming trial games are excluded.
- **Apply on the copy**: under `RevealLogPause` + `TurnSolver::ObserverIsolationScope` (the mana oracle's
  `AuditDecision` precedent). It also saves and restores `g_hand_entry_seq`, `g_bp_event_epoch` and the `g_summit_tap_*` family.
  It calls `TurnSolver::ApplyPlan(copy, plan, pre)` with the UNSPLIT plan (ApplyPlanDirect does its own tail split).
  Exceptions are caught and recorded (`apply_threw`, `threw_what`).
- **Compare point = phase end**: `GameEngine::MainPhase` exit through an RAII scope, after the trailing ResolveStack,
  the d0 second pass, the M2 fixpoint loop, Land's Edge and the damage backstop. A second TakeTurn entry in the same
  phase does not re-arm; it is counted in `entries`. Matching uses the real state's address, TurnSeq and phase. An
  exception unwinding MainPhase emits `status=exception` with no compare.
- **Breakpoint handling**: breakpoint plans are NOT cut at the breakpoint. The search applier runs its own continuation
  inside the one apply, and the executor's re-solves are recorded, so a breakpoint plan is classified by fields
  instead: `bp_mask` (PlanOpensBreakpointForTest), `pinned` (bp_choice >= 0 or breakpoint_actions non-empty),
  `exec_bp_resolves` / `exec_bp_mismatch` (counted at the two `execgreedy::RecordBpCause` sites), `exec_solves`
  (outermost executor solver calls in the window), and `entries`.
- **Timing**: `apply_ms` is the ApplyPlan call on the copy, including any search the applier does internally at
  breakpoints. `exec_ms` runs from the arm to the phase end. `exec_solve_ms` is the time inside the 10 executor
  solver call sites, which are wrapped in `onecensus::Timed([&]{ return ...; })`. `exec_net_ms` = exec - solve.
- **Fingerprint fields** (in report order): lost (opp/self), life, player_counters (poison:energy:rad), hand (the active
  player's hand UNION staged_cards, as `num:name`), battlefield (`c<ctl>:<num|T>:<name>`), graveyard (all players),
  exile, tapped, counters (per-permanent counter list and every int counter, damage, temp pump), attach
  (equip/aura by key), float (floating / creature / bigspell pools), library (size + top 8 numbers), land_drops,
  spells_cast, cards_drawn, stack size, m2_tail presence, suspended count, phased_out count, opp hand size. Also
  `full_eq` (boardid::BoardsEqual, for information only) and `both_won` (both have OpponentHasLost; count it as equal).
- **Output**: one JSON line per phase, appended to `$MTG_ONE_APPLY_CENSUS_OUT` (1 MB stdio buffer + fflush, so each
  line is one write and concurrent processes interleave whole lines; stderr when unset). Keys: job, gi, seed, turn,
  seq, phase, status, src, verified, depth, bp_mask, pinned, entries, exec_solves, exec_bp_resolves,
  exec_bp_mismatch, apply_ms, exec_ms, exec_solve_ms, exec_net_ms, apply_threw, equal, both_won, full_eq, ndiff,
  diffs[{f, exec, apply, exec_only, apply_only}], and plan (FdPlanText, only on non-equal records). The deck comes
  from the job name `<deck>_smoke_d<D>_s<S>`.

## Risks / open questions
- **Compile risks** (never compiled): `PhaseEndScope` aggregate init with a reference member; `s.Opponent()` on a const
  GameState; the g_summit_tap_* / g_hand_entry_seq declarations reaching AIEngine.cpp (SpellEffects.h / HandEntry.h);
  `escstats::t_job`; `boardid::BoardsEqual` on GameState (needs operator==; the code already uses it); and the Timed
  lambdas, which return Plan by value.
- **Play leak**: the census applies AFTER the real search and just before the executor runs, whereas the oracle precedent
  applies at TakeTurn entry. TurnSolver.cpp statics that ObserverIsolationScope does not cover (g_bp_*_last,
  g_bp_scoped_mask, g_devseq_*, t_m2_tail_seen0_in) are written by the copy's apply. If smoke ON fails, they are the
  first suspects. The fix would be a TurnSolver-side `ApplyPlanForCensus` that saves and restores them (this touches
  TurnSolver.cpp, which is slow to compile).
- **Tail phases**: they apply without the head's breakpoint numbering (`t_m2_tail_seen0_in` is not reachable from
  AIEngine), so a tail plan with bp pins may show a census-artifact difference.
- ProviderMain2Only m1 phases are armed (src commit/fresh) even though the executor plays nothing in them. Expect a
  difference there; it is a kind-4 or design case.
- A d0 second pass (the executor's greedy re-solve after a draw engine) has no counterpart in the applier. Expect
  `entries>1` differences on d0 draw-engine decks; that is executor re-solve behaviour, not a rules difference.
- Hand/staged normalisation (the union) hides a staged/unstaged split. It is deliberate (ReturnStagedFromHand is
  executor-only).
