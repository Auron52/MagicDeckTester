# s8fix-lazyfc: lazy main forecast per world (wip/s8fix-lazyfc, 2026-12-29)

Group `lazyfc`, proposal LF of `logs/duel/set8-review/SLOW.md` (H3). Base: `origin/wip/ctl-int12` f8d8f09d1 (the set8
binary). Inference and code only: nothing was built or run, and no unit test was run. Every touched TU passed
`g++ -fsyntax-only` with the int11 flags (see "Checks"). The parent folds this branch into the combined build.

## The item

**Mechanism (f8d8f09d1).** Before each real own turn of side X, `ScratchForecast` (`DuelSplit.inc` ~1051-1061, called
from `RunDuel` `DuelRunner.cpp` ~7052 and the split route) calls `MakeForecast` K = 8 times, once per NC-K world. Each
call plays the whole forecast game of Y (`PlayForecast`: `develop_turns` = 3 turns of Y at Y's model settings) and sets up
its counterfactuals, whether or not X's turn ever reads that world's forecast. The only readers of the game's content
are the race lookahead hook (`LookaheadOpponentCombatImpl`, `DuelChannel.cpp` ~4053, through `t_lookahead.forecast`,
installed per world by `InstallNcKSample`), plus the `[duel-dev]` log line. A turn whose searches never reach a notional
opponent turn inside the horizon reads nothing: SLOW.md counted 178 set8 half-turns with under 2 s of own search that
carried 5,098 s of main forecasts (S8__Merfolk__EE__01 r4 A: 345 s of forecast for a 0.07 s lethal search).

**Fix.** Each world's forecast game is played on its FIRST READ (`MTG_FCAST_LAZY`, default ON).
* `DuelChannel.h`: `Forecast` gains `lazy` (a `std::shared_ptr<ForecastLazy>`) and three accessors:
  * `Body()` returns the content. It plays a deferred forecast once (`std::call_once`; any thread; copies of the stub
    share the state) and marks the forecast READ.
  * `Played()` says whether the content is there without playing anything.
  * `Content()` returns the content when `Played()`. It sets no read mark and never plays.

  `ForecastLazy` holds `deferred`, the maker, the body, the `done` / `read` flags and the deferred game's CPU. A
  hand-built forecast (unit tests) has no lazy state, so `Body()` is the forecast itself.
* `DuelRunner.cpp` `MakeForecast` (~5132):
  * **Lever off:** it runs exactly the old code, now factored into `FillForecast` (~5006: the main game, the `hh` drop,
    the ForecastAlt / counter / land-and-hand counterfactuals), on the same thread, in the same order.
  * **Lever on:** it runs only the DEALT-HAND step up front (`DeterminiseSample` on a copy of the projected state, same
    seed and sample, on the same prepared thread) and records it with `RecordDealtHand`, the helper `PlayForecast` now
    uses itself, so the two routes cannot drift. It then freezes the game's inputs: the projected state, a copy of Y's
    engine, Y's config, the seed and the sample. The maker runs `FillForecast` into the body on a fresh `PooledThread`
    prepared by `PrepareForecastThread`, then books the game's CPU to X's dev CPU (`BookLazyCpu`, as a lazy
    counterfactual's).
* `DuelChannel.cpp` hook (~4053):
  * The content is read only through `Body()`.
  * A turn that reads nothing does not ask for the content: k outside [1, horizon] with the S1 fold on and no
    returned-counter chain on the line (`s.duel_fc_ctr` empty). There nothing below reads the content. No source is
    selected (S1), the counter read is skipped, and no source holds more than `horizon` entries, so `ft` stays null.
  * Everything else (`RemovalCounterfactual`, the ForecastAlt scan, the counter replays, `start`) reads the body.
* The defender-hand model (`DefenderHandForModel`) and `AlignOpponentHandToForecast` read only `det_hand*` and
  `base_turn`, which the stub holds up front. They never force a game. That is why the dealt-hand step stays eager:
  joint sample 0's hand is aligned at the turn's start, and the FoV defender model reads every world's dealt hand
  (s7fix-v12 item 2).

**Class: SOUND fold, default ON.** The lever is `MTG_FCAST_LAZY` (`EnvOn(..., true)`). It is also a per-job heurarm
slot `FCAST_LAZY`, read on the duel driver's thread in `MakeForecast`, so the job's `"flags"` block (side A's) governs
BOTH sides' forecasts. `=0` restores the up-front computation exactly: the same `FillForecast` code, thread and order as
before. The only difference is a `ForecastLazy` object that carries the read mark.

## Soundness (why a deferred read equals the up-front forecast)

* **RNG streams per world.** A forecast's randomness comes only from its inputs:
  * the determinisation `DeterminiseSample(st, 0, seed, sample)`, whose shuffles and NC samples are seeded from
    `seed` / `sample`;
  * the NC salt re-key `nclib::RekeySalts(st, Mix(seed, ...))`;
  * the game state's own seeds.

  `git grep` finds no `thread_local` RNG and no function-static RNG in `src/`. World k's game therefore uses the same
  streams whatever the read order, and nothing is shared between worlds' games.
* **No ordering dependence between worlds.** Up front, the K games ran serially on the driver's pooled scratch thread.
  Each game starts from `PrepareForecastThread` (thread settings, heurarm arm, `t_setup`, NC flags, deck numbering),
  `TurnSolver::ClearPerGameCaches()`, `gamework::Begin`, and a `ScratchModelScope` that installs the whole `DuelSwitches`
  set. The engine is a `const` copy (the default memberwise copy, which is idempotent). Y's state is a copy projected
  once.

  The deferred game gets the same inputs, frozen at `MakeForecast` time. The split's direct route forecasts from Y's
  REAL side, whose engine and state can change during X's turn, so both are copied. It runs on a fresh pooled thread
  with the same preparation.

  This is the contract the lazy counterfactuals have relied on since 2026-12-05 (`MTG_DUEL_ALT_LAZY`, default ON). It is
  also the thread pool's measured identity (`MTG_DUEL_THREAD_POOL`: reused threads with any history vs fresh threads,
  byte-identical play). Budgets are virtual units, never wall time.
* **The defender-hand FoV model / hand alignment:** these read only the stub's up-front `det_hand` / `det_hand_dealt` /
  `det_hand_on` / `base_turn`. Those are computed by the same determinisation on a thread prepared the same way
  (`t_nc_canon`, `t_nc_known` and the reveal fix come from `PrepareForecastThread`). The body's own `det_*`, which
  `RemovalCounterfactual` reads, are recomputed by `PlayForecast` and equal the stub's (unit test 3 checks this).
* **R2 turn pool (`MTG_FCAST_TURN_POOL`):** read inside `PlayForecast` on the game's thread, whose heurarm arm is the
  subject's (`PrepareForecastThread`). It is armed per `play_turn`. The same on both routes.
* **S1-S3:**
  * S1 and S2 run on the body, unchanged.
  * S3's `DevAltLog` now goes through `DevForecastLog`, which reads the content only when it is played, so the log never
    plays a forecast.
  * The new hook skip is S1's own premise (beyond the horizon nothing is read) applied one level up, and only when S1 is
    on.
* **R1 (`MTG_FCAST_CF_CHARGE`):** charges are keyed by the counterfactual objects inside the body, which are unchanged.
  The main forecast still charges nothing to any budget, so playing it inside a decision moves no unit.
* **Thread safety:**
  * `call_once` makes concurrent first readers wait for one game. These can be X's thread, a FovForecast X copy, or the
    own-end-step sweep playout, which all hold the stub through `ScratchModelScope`.
  * `deferred` is fixed before the forecast is shared.
  * `cpu_us` is written inside the once and read after `done` (release/acquire).
  * CPU goes to X's dev CPU under `BookLazyCpu`'s lock.
  * The maker never reads X's forecast: inside a forecast game `t_lookahead.forecast` is null, so it cannot re-enter.
* **Residual differences (none in play):**
  1. An exception inside a forecast game now surfaces at the first read instead of before the turn.
  2. Memory: a deferred world holds one projected-state copy and one engine copy until the half-turn ends. The up-front
     route with `develop_alt` held the same copies for its lazy counterfactuals. An unread world never builds its
     counterfactuals' copies.
  3. Logs (next section).

## Logs (log only)

* **`[duel-dev]`:**
  * With the lever on, it is printed AFTER the turn, just before `[duel-turn]`. It shows sample 0's forecast whenever the
    turn read it, and `turns=lazy` when the turn never read it.
  * `cpu_ms` stays "the main forecasts' CPU": the up-front part plus every deferred game played.
  * With the lever off it is printed where it always was, byte-for-byte the old text.
  * If a tool parses `turns=(\d+)`, it must accept `turns=lazy`. No tracked tool does.
* **`[duel-turn]`** gains `fc_read=<n> fc_made=<n> fc_k=<K>` (both routes):
  * `fc_read`: of the K main forecasts, those some reader asked for (`Body()`).
  * `fc_made`: those computed. Up front, all K; deferred, the ones played.
  * **The identity check:** half-turn by half-turn, lever-on `fc_made` = lever-off `fc_read`, and `fc_k` is equal.
    `dev_ms` keeps its meaning: deferred main games are booked into dev CPU.
* `[fc-read]` (`MTG_DUEL_FC_TRACE`) prints `fc_turns=0` for an unread deferred forecast.

## Which set8 seqs it changes

**None in play:** duel digests are byte-identical with the lever on and off. CPU falls on every half-turn with
`fc_made < fc_k`. SLOW.md's bound is up to 5.1k CPU-s on half-turns with under 2 s of own search, plus the unread part
of the 1.8k s on final half-turns. The counter turns that bound into a number.

## What the build must confirm

1. **Unit tests:** `test/unit/test_s8fix_lazyfc.cpp`, added to CMakeLists.
   * (a) The lazy-state mechanics: one game under 4 concurrent first readers, copies share it, the read mark in both
     positions, hand-built forecasts.
   * (b) The hook. For k in {1, 2, 3, 4, 6} x {nothing removed, engine removed, land removed}, the outcome and the
     counterfactual games played are equal between an up-front and a deferred forecast. The deferred one is played
     exactly when k <= horizon. With `MTG_FCAST_SOUND_FOLDS=0`, or with a returned-counter chain on the line, it is played
     beyond the horizon too.
   * (c) `MakeForecast` on Stompy (4 Forests, Sol Ring, Call of the Wild), samples 0 and 3, `with_alt`. The deferred stub
     holds the same `base_turn` / `horizon` / `start` / dealt hand as the up-front forecast, and nothing is played or
     booked before the read. After a first read on another thread, the game's fingerprint (`FcFingerprint`), the
     counterfactual set, `start_lands`, removal / ctr presence and Sol Ring's counterfactual game are equal. The CPU is
     booked once.
2. **Digest identity, one pooled batch** (cheap set8 jobs, ~1.3k CPU-s per arm at set8 cost). Take these four jobs from
   `build/scratch/duel/set8/manifest.json` as they are (lever ON, the default). Add a copy of each, renamed
   `<name>__lzoff`, with `"flags": {"MTG_FCAST_LAZY": false}` (the job's top-level `flags`; it governs both sides):

   | job | set8 CPU-s | what it exercises |
   |---|---|---|
   | `S8__Stompy__Merfolk__01` | 76 | the cheapest; both sides forecast |
   | `S8__MBurn__Merfolk__01` | 135 | Vial windows, burn |
   | `S8__MBurn__EE__00` | 505 | EE forecasts: lazy counterfactuals, the FoV defender-hand model (dealt hand up front) |
   | `S8__Cyclone__Merfolk__02` | 607 | Cyclone forecasts with removal / land counterfactuals |

   Pass: every pair has the same `[duel]` result and digest, and the same game log / trace. Per half-turn, lever-on
   `fc_made` equals lever-off `fc_read`, and `fc_k` is equal. Any mismatch is a defect of this branch: suspect a reader
   of forecast content that bypasses `Body()`, or a thread-history dependence.
3. **The saving, single game:** `S8__Merfolk__EE__01` with `MTG_DUEL_STOP_AFTER_ROUND=4` (round 4 side A: the lethal
   turn with 345 s of forecasts for a 0.07 s search). Read r4 A's `fc_made` and `cpu_ms`. Whether that lethal search
   reaches an opponent turn is not known from the logs, so `fc_made` there is the measurement, not a prediction. Second
   example: `S8__Cyclone__MBurn__01` r2 B (362 s / 0.1 s). The batch-wide saving is the sum of lever-off `[duel-dev]`
   `cpu_ms` over half-turns minus the lever-on sum, or simply set8's `dev` CPU compared on the next full batch.

## Checks done here

`g++ -fsyntax-only` (int11's generated headers and deps, this tree's `src/`) passes, exit 0, on:
* `src/duel/DuelChannel.cpp`
* `src/duel/DuelRunner.cpp` (it includes `DuelSplit.inc`; also checks the heurarm `static_assert` on the new slot)
* `src/duel/DuelZoneWire.cpp`
* `src/duel/DuelLandForecast.cpp`
* `test/unit/test_w3_ldf.cpp`
* the new `test/unit/test_s8fix_lazyfc.cpp`

Only pre-existing warnings appear (SpellEffects.h, Dominance.h).

## Files

`src/duel/DuelChannel.h` (Forecast accessors, ForecastLazy), `src/duel/DuelChannel.cpp` (hook), `src/duel/DuelRunner.cpp`
(RecordDealtHand, FillForecast, MakeForecast, FcastLazyOn, DevForecastLog, CountFcReads, the RunDuel log lines, test
entries `DuelMakeForecastForTest` / `DuelForecastFingerprintForTest`), `src/duel/DuelSplit.inc` (the split route's log
lines), `src/ai/HeuristicArm.h` (slot `FCAST_LAZY` after `FCAST_TURN_POOL`), `CMakeLists.txt`, the new test.
