# One-applier STEP 1 (in-apply logger) -- handoff (2026-12-21)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/one-applier`, branch `wip/one-applier-20261221`.
Plan: `/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/twin-applier-breakdown/report.md`
section 4. Step 0: `logs/one-applier/census-report.md`.

## Done (commits)
- `1ff5c6d62` WIP: hook + tap + census log compare + first mirrors + golden test + `log_classify.py`.
- The commit that adds this file: the mirrors added after r1 (activation arms, dig, Vial, scry label, loyalty,
  equip, untap/animate/token, the shared ActivatePumpLogText). The rebuild of this source FAILED with one
  compile error (see "What remains" 1).

## Design (all in code)
- **Hook**: `thread_local GameLogger* g_apply_logger` (GameLogger.h/.cpp), RAII `ApplyLogScope`. It is null by
  default. `RevealLogPause` saves, nulls and restores it (its noop fast path now also requires it null), so every
  search/rollout scope inside an apply is silent. It is NOT `g_reveal_logger`, so the existing real-state
  `ApplyPlan` calls (Hinata mode 2, viewer) log nothing new. Shared leaves (reveals, put-back notes, draw-trigger
  draws) keep logging through `g_reveal_logger`.
- **Event tap**: `GameLogger::SetTap(std::vector<std::string>*)`. Every Log* call made while a phase is open appends
  one canonical line, digest-only loggers included: `L num name [T] [E n]`, `C num name mana x=X t:kind/who/num/name..`,
  `D`, `X` (discard), `K` (attack), `R src: nums / names | kept | bot | disp`, `A num name: text [d=digest text]`,
  `US`. A `~` prefix marks lines that are not folded into the digest: `~A` (fold_digest=false), `~PB` (put-back
  note), `~FPB` (flush). Phase markers and board snapshots are not tapped.
- **Census compare** (`onecensus::Arm/Emit` in AIEngine.cpp, under `MTG_ONE_APPLY_CENSUS`): Arm now takes `m_logger`.
  The copy apply runs with a digest-only capture logger bound as BOTH `g_apply_logger` (ApplyLogScope) and
  `g_reveal_logger`, inside the existing RevealLogPause + ObserverIsolationScope. After the copy apply, the real
  logger's tap is set to `Pending::exec_ev` until PhaseEnd. Each record gains `log_eq`, `dlog_eq` (stream without `~`
  lines), `log_ne`, `log_na`, and, when the streams differ, `log_exec` / `log_apply` (`" ;; "`-joined, capped at 2400
  chars). Output goes to `$MTG_ONE_APPLY_CENSUS_OUT`, as in step 0.
- **Classifier**: `logs/one-applier/log_classify.py <jsonl> [--examples N] [--fine]`. It reports the headline
  (log-equal share among fingerprint-equal phases), the per-deck figures, label counts (MISSING/EXTRA/FORMAT/ORDER
  by event type) and the classes.
- **Applier mirrors in place** (TurnSolver.cpp, all `if (g_apply_logger != nullptr)`):
  - `PlayLandByName`: `o.logger = g_apply_logger`, and `label_look_source` is on only while logging (PLAY_LAND,
    land reveals, DrawForPlayedLand).
  - `apply_one`: the CAST_SPELL line at `_sba.committed` (`ApplyLogCast`). The mana string comes from
    `log_paid_cost` (= `ec` before `cast_mana_spent`); {X} is cleared when X>0 and the cost is not waived; flashback
    and retrace suffixes are added; targets come from `ApplyLogCastTargets`, a twin of CastSpellFromHand's Targeting
    switch, autonomous branch only. Also ResolveStack's hand-diff DRAW lines and `FlushPutBack`
    (`ApplyResolveDrawLog`, RAII, constructed at the resolution dispatch), and the miracle scope / every
    `ResolvePendingMiracle` / `ApplyLandSearchActs` / `ApplyFaceUpLeadActs` / `ApplySacTutorTopLeadActs` call in the
    applier, each passed `g_apply_logger`.
  - Trailing activations: TapMillToughness, PharikaExile, BronzePut, BankManaTap (Forbidden Orchard), Eternalize,
    Unearth, ComboRoute (trailing arm only), ActivatePermAbility (main line + repeats + self-untap repeats),
    ActivatePump (the text moved into the shared `TurnSolver::ActivatePumpLogText`, which the executor now calls
    too), UntapCreature (untap + create token), ActivateUntap, AnimateLand, TapForTokenPay, Equip (both lines),
    ActivateLoyalty and the walker-cast loyalty (`ApplyLogWalkerBefore` / `ApplyLogLoyaltyIfFired`).
  - Dig arm of the trailing pass (sacrifice-draw source as DISCARD, cycled card as DISCARD, then the DRAW lines),
    Vial put (`CAST "Vial"`), and Preordain's cast_scry source label (the card name while logging).
- **Not yet mirrored** (from the r1 classes): the other two dig sites (`cycle_chain_step` ~91218, ~94954), the
  Cyclone free-cast format (`"free (Unpredictable Cyclone)"` and its discards/cycling), the Remand / take-and-remand
  logs, Treasure Hunt's REVEAL + Land's Edge K/D at end of main, the head ComboRoute (executor ~7661), Assault
  Formation, SacCreatureOutlet / ActivatePod / GraveyardPlayAbility / ActivateBlink / AttachAll* / PutFromHandAbility /
  AuraSwap / Jitte / Garth (executor log sites listed by the awk map in the step-1 session: kinds at AIEngine.cpp
  8434-10789), the Calibrated Blast / Shadowborn / Braingeyser EXTRA C cases (the applier logs casts the executor
  does not: investigate), EXTRA D [Mountain] (the scenario resolver), and the executor-only events in classes
  already known from step 0 (d0 second pass, Cyclone surplus cycling).

## Measurements
- **r1** (binary from source just before 1ff5c6d62's extra mirrors; first mirrors only): smoke with census + capture
  ON: **ALL PASS 311/311, 0 configs changed, 0 play-changed (searched and d0), scenarios 796/796.**
  Census `build/scratch/one-applier/s1-on.jsonl` (687,522 records). Classified output: `s1-log.txt`, `s1-fine.txt`
  (same dir). Log-stream equality among fingerprint-equal phases: **searched 88.54% (104,277 phases), d0 91.65%
  (563,471)**. The digest-stream share is identical, so no log-only (`~`) differences remain.
  Top r1 classes: MISSING A (activation lines; most now mirrored), MISSING D/X (cycling and sac-draw digs; partly
  mirrored), Preordain's `R [Scry]` vs `R [Preordain]` (now fixed), Treasure Hunt R/K, Combo Off, Vial casts (fixed),
  equip/loyalty (fixed), Cyclone free-cast format.
- No null-logger smoke has been run on the final binary. No r2 census run yet. The unit test has not been built or run.

## What remains, in order
1. **The rebuild of d300fa2ef FAILED with ONE error** (`build-s1b.log`): `TurnSolver.cpp:93190: 'TapTargetPumpPaidLabel'
   was not declared`. That helper is `static` in `src/ai/AIEngine.cpp:145` (`TapTargetPumpPaidLabel(const GameState&,
   const CardDefinition&, bool for_digest = false)`). Fix: move it to a header both files include (for example an
   `inline` in TurnSolver.h next to `ActivatePumpLogText`, or a `TurnSolver::` static used by both), delete the AIEngine
   copy, wait about 200 s (9p lag), then `./build.sh`. No other error was reported, but ninja stopped at the first
   failing TU, so others may follow.
2. Smoke census + capture ON, r2 (`MTG_PGO=0 MTG_ONE_APPLY_CENSUS=1 MTG_ONE_APPLY_CENSUS_OUT=<scratch>/s2-on.jsonl
   bash test/regression.sh --smoke`, run_in_background). It must be ALL PASS. Then
   `python3 logs/one-applier/log_classify.py <jsonl> --fine`. Iterate on the top remaining classes (list above).
3. Null-logger proof: smoke with the census env unset (`MTG_PGO=0 bash test/regression.sh --smoke`), ALL PASS.
4. Unit golden test `test/unit/test_one_applier_log.cpp` (registered in CMakeLists after test_brainstorm). Build with
   `./build.sh release -- --target mtg-test` (through `scripts/box_lane.sh --slots 2` if a big run is live) and run
   `-tc='one-applier*'`. Its CheckBoard only requires equal streams where both appliers reach the same zones. Expect
   small fixes (the board helpers and the plan enumeration were never compiled).
5. Write `logs/one-applier/step1-report.md`: the equality shares, difference classes, and the effect on the 14-20 day
   estimate. Commit (`git add -f` for logs), push the wip branch.

## USER rulings (verbatim, from the brief)
- "Making the applier and payer the same seems to make sense from where I'm standing as long as we can be careful to avoid introducing payment issues of any type while we do so. In that vein, the Oracle should remain separate so it can hopefully catch any such issues. Minimizing these issues is one of the potential few advantages to having multiple implementations, but it does seem much less important than avoiding churn and we at least have the Oracle as a backup."
- "Some parts will be incremental obviously, but the idea is to minimize the work involved and especially ensure don't have to churn a whole lot to complete the incremental work."
- Standing: play settings matter most; d0 barely counts (judge the average at play settings).
- Brief constraints: never push or land on phase-1-2-deck-analyzer; never edit shared defaults, deck profiles, GT or
  references; no `--accept`; ./build.sh only; one big process at a time; no `pkill -f`; no `timeout`; scratch goes
  in build/scratch/one-applier/; hand off at about 250K context. Do NOT switch the executor over (step 2) and do NOT
  delete anything.

## Running jobs
- None. The rebuild finished (EXIT 1, see above). No smoke or batch is running from this session.

## Risks
- `ActivatePumpLogText` moved the executor's pump text into a shared function. It is digest-folded, so smoke (step 3)
  is the check that the move is byte-identical.
- `ApplyLogCastTargets` is a third copy of the target switch until step 4 deletes the executor's. The human-chooser
  branches are not mirrored, so human-play target picks would log the autonomous target.
- `label_look_source` and the Preordain scry label follow the logger. They change log text only, never play.
- Targets are computed at the log point (after payment), whereas the executor picks indices before payment. Equal
  unless payment reorders the battlefield.
