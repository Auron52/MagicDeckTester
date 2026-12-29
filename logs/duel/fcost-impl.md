# Forecast-cost prunes: implementation (wip/fcost, 2026-12-29)

Implements S1, S2, S3, O1 (instrumentation), R1 and R2 from `logs/duel/forecast-cost.md` (committed on this branch).
Base: `origin/wip/ctl-int12` 46c9f370f (int12d). Code commit: d7956c402 (one commit; R1/R2 are inert when off, so landing them with S1-S3 is byte-identical). Inference and code only. Nothing was built and nothing was run: no
engine, no unit tests (USER: "we only have one CPU"). Every touched TU passed `g++ -fsyntax-only` with the int11
compile flags; see "Checks" below. The parent folds this branch into the combined build and runs the tests and repros.

Not implemented (open, as briefed): **L1** (fewer forecasts than NC-K worlds; LOSSY, the USER's call after an A/B),
**P4** (stage-2 restricted searches at a fraction of the budget; re-price, the USER owns the setting), **W1** (run the K
forecasts concurrently; wall time only). Also not done: V1 (the `[duel-cf]` counter line) and V3.

## Levers (all are per-job heurarm slots, so one pooled batch can run both arms)

| env / manifest flag | item | default | kind |
|---|---|---|---|
| `MTG_FCAST_SOUND_FOLDS` | S1 + S2 + S3 | **ON** (`=0` = full scans, the identity check's control arm) | sound identity folds |
| `MTG_FCAST_CF_CHARGE` | R1 | **OFF** | re-price, inert at an unlimited budget |
| `MTG_FCAST_TURN_POOL` | R2 | **OFF** | re-price, inert at an unlimited budget |
| `MTG_FCAST_TURN_POOL_MULT` | R2's pool size (value flag, default 3; `<= 0` means 3) | 3 | value |

Slots: `src/ai/HeuristicArm.h` `FCAST_SOUND_FOLDS`, `FCAST_CF_CHARGE`, `FCAST_TURN_POOL`, inserted before
`NCK_RESCORE_OWN` in the enum and in `kNames`. With every slot unset the arm hash stays 0, so non-batch runs are
unaffected.

**Which side's flags apply.** S1, S2 and R1 are read on the thread of the decision that reads the forecast, so the
SEARCHING side's flags apply ("flags" for side A, "duel.b_flags" for side B). R2 is read on the forecast game's thread,
which `PrepareForecastThread` gives the FORECAST SUBJECT's flags. S3 is read on the duel driver's thread. **For an A/B,
set the flag on both sides, or set the env var for the whole process.**

## S1: no counterfactual selection beyond the forecast horizon (SOUND, default ON)

* **Change.** `src/duel/DuelChannel.h:1115` adds `Forecast::horizon` (default -1 = unknown).
  `src/duel/DuelRunner.cpp:4989` (`MakeForecast`) sets it to `turns`. `src/duel/DuelChannel.cpp:4051-4080`
  (`LookaheadOpponentCombatImpl`) now computes `k` first. When `k` is outside `[1, horizon]`, it skips
  `RemovalCounterfactual` and the `ForecastAlt` scan.
* **Why it is sound.** The source the hook selects is read only as `(*src)[k-1]`, under `k >= 1 && k <= src->size()`.
  Every game of a forecast (the main one, `ForecastAlt`, `ForecastRemovalAlt` and the counter replays) is played by
  `PlayForecast` with the same `turns`, at most one entry per round (`DuelRunner.cpp` turn loop `k < turns`). So no
  source is longer than `horizon`, and beyond it nothing reads the choice. The lazy games are pure functions charged to
  no budget, so skipping a read changes only whether, and when, a game is played.
* **Kept as it was: the counter-replay read.** A chain is created, and its replay played, by the reaction walk inside
  the horizon. A read beyond it is therefore a memo hit that computes nothing. Skipping it would save nothing, and it
  would move P1's charge and its `NoteChargingSubsearch` cache note. That could break byte-identity.
* **Instrumentation side effect.** `dev_alt_used` / `dev_land_alt_used` (`[duel-cost] dev=.../dalt`) no longer count
  turns beyond the horizon, which read nothing. `dalt` drops and is not comparable with earlier batches.
* **Test.** `test/unit/test_w3_ldf.cpp:738` "FCOST S1: no counterfactual is selected or played beyond the forecast
  horizon; outcomes unchanged". It covers k = 4 and 6 (beyond) and k = 1 and 2 (inside), for a removed engine and for a
  destroyed land. Folds ON and folds OFF must give the same outcome (alive, life, battlefield). Beyond the horizon the
  fold plays nothing (0 games) where the full selection plays 1. A hand-built forecast (horizon -1) selects as before.
* **Expected effect.** Byte-identical duel digests. `dev` CPU falls by the removal/land counterfactuals that were first
  touched beyond turn 3. The report's estimate is ~5-14k of set7's 116,762 CPU-s; V1 would measure the share.

## S2: the least-burning scan stops at the first burn 0 (SOUND, default ON)

* **Change.** `src/duel/DuelChannel.cpp:4081-4098`: `if (stop_at_zero && src_burn == 0) break;` after the update.
* **Why it is sound.** Each turn's burn is `max(0, ...)` (`PlayForecast` `ft.burn`), so a sum is never below 0. The
  update is strict (`b < src_burn`, board order on ties), so once a 0 is held no later alternative can replace it. The
  first 0 is exactly the alternative the full scan picks, with the same `csrc.ctr` / `csrc.base`.
* **Test.** `test_w3_ldf.cpp:789` "FCOST S2: the least-burning alternative scan stops at the first burn 0 with the same
  selection". Engines #9 (burn 5), #10 (burn 0, develops Bear #30) and #11 (burn 0, develops #31) are all removed.
  Both arms give the same outcome and select #10 (#30 develops, #31 does not). The full scan plays #11's game and the
  fold does not. With #10 first in board order, nothing after it is played.
* **Expected effect.** Byte-identical digests. It saves the unselected alternatives in multi-removal lines (Terastodon,
  Ulamog, annihilator; report estimate ~1-4k CPU-s).

## S3: `[duel-dev]` prints `alt#n:lazy` (SOUND, log only, default ON)

* **Change.** The new `DevAltLog` (`src/duel/DuelRunner.cpp:4948-4966`) is used by both routes
  (`DuelRunner.cpp:7059`, `DuelSplit.inc:2963`). An alternative that has not been played (`!fa.Ready()`) prints
  `alt#<n>:lazy`. A played one, or one computed up front (`MTG_DUEL_ALT_LAZY=0`), prints `alt#<n>:burn=<b>` as before.
  `MTG_FCAST_SOUND_FOLDS=0` restores the forcing log.
* **Why it is sound.** The log is the only reader, and a lazy game is a pure function of the forecast's inputs, so
  whether and when the log plays it changes no game. With lazy alternatives on (the default), sample 0's alternatives are
  never played at log time, so every entry now reads `:lazy`.
* **Who reads `alt#`.** No tracked tool parses it (`git grep "alt#"` over scripts/tools/test is empty).
* **Expected effect.** Byte-identical digests. In `log: true` batches it removes the forced sample-0 games (the report
  puts this between ~1.3k and ~7.7k CPU-s on set7).

## O1: `cpu_ms=` on `[duel-dev]` and `[duel-turn]` (instrumentation)

* `[duel-dev] ... cpu_ms=<n>` (`DuelRunner.cpp:7060`, `DuelSplit.inc:2965`): the thread CPU of the round's main
  forecasts (`fcpu`, all K samples).
* `[duel-turn] ... cpu_ms=<n> dev_ms=<n> opp_cpu_ms=<n>` (in-process `DuelRunner.cpp:7530`; the split route has no
  `opp_cpu_ms` because the responder may be in the other process, `DuelSplit.inc:3115`). The fields:
  * `cpu_ms` is the active side's CPU over the half-turn. It uses the same sum as the side's final figure (own pooled
    thread plus mulligan, dev, pitch, xc, gd, fov and sw bookings), via `SideCpuSoFarUs` (`DuelRunner.cpp:4968`), read
    before and after.
  * `dev_ms` is the `dev_cpu_us` delta: the main forecasts plus the counterfactuals read during the turn.
  * `opp_cpu_ms` is the responder's CPU in the same span (its windows and blocks).
* **How to split them.** Own search ~= `cpu_ms - dev_ms`. Counterfactuals ~= `dev_ms - [duel-dev].cpu_ms`.
* **Cost.** Computed only under `cfg.log`: one no-op read on each side's thread per half-turn. It changes no game.
* **Caveat.** These lines now carry nondeterministic numbers. A route-parity check that compares `[duel-dev]` lines
  verbatim (for example the old one-off `logs/duel/m1-force-final-ci-fix/verify_parity20.py`) must strip
  ` cpu_ms=\d+` first.

## R1: counterfactual games charged to the reading decision (RE-PRICE, default OFF, `MTG_FCAST_CF_CHARGE`)

* **Metering.** `ForecastAlt::Lazy` gains `make_u` and `units`, plus `MakeLazyMetered`, `Units()` and `GameId()`
  (`DuelChannel.h:961-1010`). `ForecastRemovalAlt` gains `make_u` and `Entry::units` (`DuelChannel.h:1100-1106`).
  `MakeForecast` installs metered makers that pass `stats` to `PlayForecast` and keep `stats[2]` (the game's units)
  (`DuelRunner.cpp:5048`, `5095`). `RemovalCounterfactual` takes an optional `CfRead*` (entry identity and units,
  `DuelLandForecast.cpp:~181`). The plain `make` paths remain for unit tests.
* **Charge.** `ChargeForecastCf` / `ChargeForecastCfTo` (`DuelLandForecast.cpp:37-95`) use P1's shape: once per
  decision epoch and game (keyed by the `Lazy` / `Entry` pointer), a `NoteChargingSubsearch` cache note, and
  `TurnSolver::ChargeReactReplayUnits`, so the units go to the census's react_replay bucket (P1's bucket). It is called
  only for reads INSIDE the horizon: the land/hand set (`DuelChannel.cpp:4079`) and each alternative the scan reads
  (`DuelChannel.cpp:4095`).
* **Inert at an unlimited budget.** `TurnSolver::DecisionBudget()` is null at `--budget-ms 0` and outside a decision
  frame. `ChargeForecastCfTo` returns before touching anything (no unit, no cache note, no memo entry), so every line
  reads exactly what it reads with the lever off. Below that, it only re-prices: a binding budget stops later waves the
  same way it stops any other work, and no option is removed. The comment at the definition says this.
* **Test.** `test_w3_ldf.cpp:828` "FCOST R1: a counterfactual's charge is once per decision and inert without a finite
  budget". It checks:
  * the core's charge, re-read, next-epoch and null-id cases;
  * that the public entry is off by default and, when on, still charges 0 with no finite budget;
  * that the hook with the lever on reproduces the lever-off outcome for a removal alternative and a land set;
  * that the alternative's metered units travel with it (4000).
* **Validation (the parent's A/B).** Run one pooled batch with two arms on the same deals: the control has no flag, the
  arm has `"flags": {"MTG_FCAST_CF_CHARGE": true}` and `"duel": {"b_flags": {"MTG_FCAST_CF_CHARGE": true}}`. Use the pairings
  that read counterfactuals (Cyclone/Stompy/Merfolk/MBurn vs EE, EE vs Cyclone, both seats), held out, DPE in 1v1.
  Then run a d8 b0 recovery on every slower game and accept smoke/regression GT. This is a play change; adoption is the
  USER's.

## R2: one pool per forecast turn (RE-PRICE, default OFF, `MTG_FCAST_TURN_POOL`)

* **Change.** The new `src/ai/ForecastTurnPool.h` holds thread-local `fcastpool::t_limit` / `t_base`, plus
  `CapUnits(limit)` and the RAII `TurnScope`.
  * `PlayForecast` (`DuelRunner.cpp:4408-4430`) computes `pool_units = MULT x FromVirtualMs(ModelBudgetMs())`, only
    when the lever is on and the model budget is finite. It opens a `TurnScope` at the top of every `play_turn`, so
    every forecast TURN has its own pool, including an extra turn in the same round.
  * `AIEngine::DecisionBudget()` (`src/ai/AIEngine.h:420`) caps the decision budget at what the turn has left. "Spent"
    is the forecast game's unit meter `gamework::Used()` since the turn began, so the executor's entries, breakpoint
    re-solves and nested engine decisions are all counted without per-site debits. The floor is 1 unit, because a
    0-unit `SearchBudget` would read as unlimited.
  * The escalation's fresh 0.5 x `budget_ms` allocation (`src/ai/TurnSolver.cpp:145901`) gets the same cap. Without it,
    the pool would bound the probe but not the escalation.
* **Inert at an unlimited budget.** `pool_units` stays 0 when the model budget is unlimited. `CapUnits` returns an
  unlimited (`<= 0`) or unarmed limit unchanged, and `ChooseEscalationBudget` never allocates fresh at `budget_ms <= 0`.
  So at b0 every decision keeps its unlimited budget. With the lever off, `DecisionBudget()` returns the identical
  object, and the escalation's `SearchBudget(limit)` equals `FromVirtualMs(ms)`. The pool bounds work within each turn,
  which follows the USER's turn-complete preference.
* **Known gap.** Other `budget_ms`-derived sub-allocations inside the solver are not capped: the `MTG_ESC_SPLIT`
  research arm and the predict paths' unit estimates. Only the root decision budget and the escalation's fresh
  allocation are capped.
* **Test.** `test_w3_ldf.cpp:881` "FCOST R2: the forecast-turn pool caps a finite decision budget and leaves an
  unlimited one alone". It checks that an unarmed limit and an unlimited budget are unchanged, a turn's first decision
  gets its full budget, spending caps the next one, an overspent pool gives 1 unit (never unlimited), a nested scope is
  fresh and restored, and an unarmed scope does not cap. `PlayForecast`'s arming is not unit-tested, because that
  needs a forecast game.
* **Validation (the parent's A/B).** Two pooled arms with `"MTG_FCAST_TURN_POOL": true` on both sides' flags; optionally a
  third arm with `MTG_FCAST_TURN_POOL_MULT` (env, process-wide) at 2 or 4. Use the EE pairings, since the forecast of EE
  is where the cost is, and Cyclone. The risk is forecast fidelity (a capped EE model under-develops). Before the A/B,
  `MTG_FD_TRACE=1 MTG_DUEL_FC_TRACE=1` on CEN__EE__Cyclone__00 r1-r3 (V3) would confirm that the big turns are many
  re-solves, not one overrunning decision. A play change; adoption is the USER's.

## Expected digests

* S1, S2, S3 and O1 with defaults: **byte-identical duel digests** (and goldfish: none of this code runs outside the
  duel). Only these instrumentation outputs change: `dalt`, the `alt#` text, the new `cpu_ms` / `dev_ms` /
  `opp_cpu_ms` fields, and `dev` CPU, which should fall.
* To show the identity in ONE pooled batch, add a control arm with `"MTG_FCAST_SOUND_FOLDS": false` in both sides' flags (manifest values are JSON booleans). S3 follows
  the env var on the driver thread, so for S3's CPU comparison set `MTG_FCAST_SOUND_FOLDS=0` for the process.
* R1 and R2 off (the default): byte-identical. On: play changes, to be A/B'd as above.
* If S1 moves a digest, suspect a counter chain carried across decisions in a cached state (the report's note on S1
  and P1). The counter read is deliberately unchanged here, so that should not happen.

## Checks done here

`g++ -fsyntax-only -Wall` with the int11 flags (this tree's `src/`, int11's generated headers and deps) on
`src/duel/DuelLandForecast.cpp`, `src/duel/DuelChannel.cpp`, `src/duel/DuelRunner.cpp` (which includes
`DuelSplit.inc`) and `test/unit/test_w3_ldf.cpp`. `TurnSolver.cpp` (a one-line change in a 160k-line TU) was not
syntax-checked separately; `fcastpool` reaches it through `AIEngine.h`.
