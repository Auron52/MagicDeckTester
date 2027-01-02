# s12fix-fullresume: full resume identity for the forecast's resumed games (2027-01-02)

Branch `wip/s12fix-fullresume`, base `origin/wip/ctl-int13ke` (f524afc7ec). Nothing built or run here (inference-first brief);
syntax-checked through the lane (section 6). The parent's int13k build runs the unit test and the repro.

USER rulings this rests on (verbatim, 2027-01-02):
* "I would rather not cut the counterfactuals in any significant manner."
* On caching / cost levers: adopt only what gives "the same decisions with less time".
* "We can enable any reuse that is truly lossless and not redoing playouts we have already done is one of those."
  (relayed by the coordinator with: if the unit test proves the resumed game identical to the DEFAULT forecast, ship full
  resume default ON and make `MTG_DUEL_CTR_RESUME` default ON when full resume is on; with full resume off, CTR_RESUME keeps
  its old per-turn-clear behaviour and stays OFF.)

## 1. The defect (from s12fix-cf sections 3-4, 8-9 and s12fix-budget section 2 / Q2)

`MTG_DUEL_CTR_RESUME` resumes a counterfactual forecast game (a counter replay, or an addition set game under
`MTG_DUEL_FC_ADD_RESUME`) from its parent's turn snapshot (`FcSnap`: game state, engine copy, digest logger, unit meter). The
snapshot did not hold the scratch thread's per-game state, so the flag cleared the per-game caches at the start of EVERY forecast
turn (`DuelRunner.cpp` PlayForecast loop top, `TurnSolver::ClearPerGameCaches`) to keep resumed == from-start. That clear made
every forecast game differ from the default forecast (r1s: 2 of 8 main forecasts and 13 of 81 addition games with a different
output; +28% units per game). Fix B (`MTG_DUEL_FC_CARRY_LEARNED`) already carried the learned FIT R across the clear. The other
channels (id-order hints, the all-paths condemnation accumulator, BpLenMemo, the plan memos, ...) were still cleared.

## 2. The fix: the snapshot carries the whole per-game state; the per-turn clear is dropped

`MTG_DUEL_FC_FULL_RESUME` (DEFAULT ON; `DuelChannel.h` / `DuelLandForecast.cpp` `FcFullResumeOn`).

* `TurnSolver::SavePerGameState()` / `RestorePerGameState()` / `PerGameStateBytes()` (`TurnSolver.h` next to
  `HybridLearnedState`; implementation at the end of `TurnSolver.cpp`, before `MutePinRestoreProbeForTest`). The value holds,
  item by item from `ClearPerGameCaches`:

  | copied (content + fill level + byte counter) | why it can move play or units |
  |---|---|
  | `idhgame::t_prev` (MTG_ID_HINT_GAME, up to MTG_ID_HINT_CAP) | move order -> cut order -> units -> start gate |
  | `bpallpaths::t_acc` (MTG_BP_CONDEMN_ALLPATHS) | decides what is condemned (play directly) |
  | `BpLenMemo()`, `g_bp_derive_interrupted` | units |
  | the plan ledger's shadows `pledger::t_enum/t_bp/t_front` + `t_enum_epoch` | decide the COUNTED work of a plan-cache lookup (priced meter -> priced ceiling) |
  | `solvememo::t_cache/t_m2cache` + bytes | hits skip charged walks; corpses count toward the wholesale-clear cap |
  | `m1memo::t_cache` + epoch + bytes | rollout pre-combat memo |
  | `gamelc::t_map/t_ctx` + bytes (MTG_GAME_LINE_CACHE) | game-scoped line cache: hits skip searches |
  | `inwin::t_map/t_ctx` + bytes (MTG_INWIN_CACHE) | game-scoped in-window proofs |
  | `rgc::t_map` (MTG_ROLLOUT_GAME_CACHE) | game-scoped rollout results |
  | Extra Turns' chain trial state (`etchain::*`) | trial skips |
  | the hybrid's learned model (`HybridLearnedState`) + `fitrcarry::t_pending/t_shadow*` | FIT depth pick, calibration cost |
  | `g_incinerator_pin_cursor` | breakpoint key |
  | mana oracle refine memo (`manaoracle::Save/RestoreRefineMemoPerGame`) | kPay counts (priced meter) |
  | route memos: EDF trial memo + attempt cache, Alchemist memo + blind map, Fluctuator keep memo (`RouteMemosSave/RestorePerGame`, DecisionProviders.cpp) | trial skips / kPay counts |
  | `workctr::t_n/t_replayed/t_priced`, `tier1` kTT / kFsl current bytes | priced meter; TT / FSL admission |

  NOT copied, on purpose (restored EMPTY, i.e. as if evicted at the snapshot):
  * the plan-pool caches (`enummemo`, `bpcache::t_plans`, `bpcanon::t_fronts`): residency-neutral by their own contract
    (MTG_CACHE_HIT_CHARGE mode 1 + the plan ledger: a lookup's counted work is decided by the ledger's SHADOW, which is copied,
    and a muted recompute restores pins and read counters). This is the same contract the thread-count determinism of a global
    plan pool already relies on. `SavePerGameState` returns null when the contract is not in force (`!pledger::On()`: unbounded
    pool, `MTG_CACHE_HIT_CHARGE` != 1 or `MTG_BP_ENUM_EPOCH`), and then no snapshot is recorded (games play from the start).
  * the payable-mana cache (tier 1 + tier 2): content-pure, a hit replays the solve's recorded work; its tier-2 overflow is
    itself a residency layer.
  * the SubsetPayableSequential memo (`spsx`): a hit replays its work counters and pin reads; it is re-scoped per game.
  * decision-scoped memos (equip route `DSeen` / `DecisionMemo`, `xmmemo`, duel `Paid` / `CfPaid` sets): reset at the next
    decision epoch; see the epoch rule below.
  * diagnostics: tree-reuse probe, suffix probe, past-cut probe, bp-libcheck ordinal, plan-pool peaks, duelspeed's priced
    bank (`NotePricedReset` banks the thread's previous t_priced at the resume's clear; read by no play).
* **Epoch rule** (`RestorePerGameState`): only equalities between decision epochs are read, so the restore applies ONE offset to
  the current epoch and to every restored epoch (solve / m2 / m1 entries, m1 epoch, all-paths entries, the ledger's enum epoch),
  chosen so the restored current epoch exceeds every epoch the thread has used (monotone per thread). Sentinels (`~0`) and the
  observer range (bit 63) are kept. So no decision-scoped memo left on the thread can match a restored epoch, and every equality
  the recorded game would read is preserved.
* `DuelRunner.cpp` PlayForecast: with `full = CtrResumeOn() && FullResumeOn()` the loop top and the truncated set game's
  `final_at` site record `FcSnap` + the per-game state (`record_full`) and clear NOTHING; a resumed game restores the state right
  after its game-start clear (instead of only the learned model). Without full resume the old per-turn-clear scope is unchanged.
* `CtrResumeOn()` now reads `EnvOn("MTG_DUEL_CTR_RESUME", FcFullResumeOn())`: DEFAULT ON with full resume, OFF without.
  `MTG_DUEL_FC_ADD_RESUME` (default ON) rides on it, so the addition prefix resume is live by default now, and so is the counter
  replay resume (slow-cases P2).
* The two older test entries (`DuelCtrResumeCheckForTest`, `DuelAddResumeCheckForTest`) now pin full resume OFF, so they keep
  covering the per-turn-clear route they were written for.

## 3. Memory (estimate; measured by the repro's `[fc-full-resume]` line)

Per snapshot the bulk is the copied caches. Their own caps bound it: id hints 262,144 entries (~25 MB), all-paths 1M entries
(~100 MB), solve memo 16,384 x 2 entries (plan-sized), m1 memo <= 96 MB (ByteCap), game-line cache <= 24 MB, in-window cache
<= 24 MB, rollout game cache 262,144 entries (~29 MB): a theoretical worst case of ~350 MB per snapshot. A forecast game's
decisions run at the model budget (18,000 units, 3x overruns), so real fills are far below the caps (expected low single-digit
MB; not measured -- no binary with this code). A forecast records at most 2 snapshots per stored game (develop_turns 3) and at
most 64 addition stores (+ the main / counter stores).

**Bound:** one process-wide budget, `MTG_DUEL_FC_FULL_RESUME_MB` (default 1024). Each snapshot's per-game state is estimated
(`PerGameStateBytes`: element counts x tier-1's fixed sizes + the caches' byte counters) and admitted by a CAS on one atomic
counter; a snapshot that does not fit is NOT recorded, and a game that would have resumed from it plays from its start -- same
turns, units and digest, only slower -- so the bound never changes a result. Bytes are returned when the snapshot dies (with
its forecast's stores). Copy-on-write was not needed for correctness; if the repro's `bytes_max` shows multi-MB snapshots, the
next step is to share the unchanged maps between a game's two snapshots (they are mostly prefixes of each other). Cost of a
refused copy: the state is copied, then dropped (the estimate needs the copy); negligible at expected sizes.

`[fc-full-resume] snaps= refused_mem= refused_contract= bytes_total= bytes_max= held_peak= budget=` at exit under
`MTG_DUEL_PRUNE_STATS=1` or `MTG_DUEL_CF_TRACE=1`.

## 4. Unit test (`test/unit/test_s12fix_fullresume.cpp`, registered in CMakeLists.txt; syntax-checked, NOT built or run)

1. `s12fix-fullresume: flag default` -- `FcFullResumeOn()` true unless set in the environment.
2. `s12fix-fullresume: an addition game resumed from its parent's snapshot equals the DEFAULT forecast game` -- s12fix-cf's
   Enchanted Evening fixture (gi 7020-7023, turns 3, a vanilla Unpredictable Cyclone projection), via
   `DuelFullResumeCheckForTest` (DuelRunner.cpp):
   * parent (no addition) played as the DEFAULT forecast (CTR off) == parent recorded under CTR + full resume (fingerprint,
     units, digest): recording does not move the game;
   * addition at round 2: child from the start as the DEFAULT forecast == child resumed at loop index 1 on the recording
     thread (exercises the epoch rebase: the thread's epoch has run past the snapshot's);
   * addition at round 3: the same at loop index 2, resumed on a FRESH thread (no rebase; cross-thread restore).
   Each compares the turns fingerprint (`FcFingerprint`), the units (`gamework::Used()` at the end) and the play digest
   (`GameLogger::Digest`, via the test hook `t_fc_digest_out`).

## 5. Repro (parent's confirmation step; manifest `logs/duel/s12fix-fullresume/cyc_ee00_r1.json` = s12fix-cf's r1)

```
bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 1 --cap-gb 6 -- env -C <tree> env MTG_PGO=0 <ENV> <binary> \
  --batch logs/duel/s12fix-fullresume/cyc_ee00_r1.json --threads 1 \
  --cards-json /workspaces/MagicDeckTester/build/scratch/duel/set11/cards.json --game-log-dir <dir> --game-trace-dir <dir>
```

| arm | ENV | expected |
|---|---|---|
| A default | `MTG_DUEL_CTR_RESUME=0 MTG_DUEL_CF_TRACE=1 MTG_DUEL_PRUNE_STATS=1 MTG_DUEL_DCOST=1` | the old default forecast (no scope, no resume) |
| B full resume | `MTG_DUEL_CF_TRACE=1 MTG_DUEL_PRUNE_STATS=1 MTG_DUEL_DCOST=1` (FULL and CTR now default ON) | vs A: identical `[duel]` digest, identical EE `[nc-k]` line (agree0=6 cands=17 rounds=2 pick=0 extra_units=414216 in s12fix-cf r1), `logs/duel/s12fix-fullresume/cmp_scope.py A.err B.err` prints SAME for all 8 mains with EQUAL units and every addition set with the same sig and the same units; `[duel-prune-stats]` add_resume= ~56, add_resume_rounds > 0; `[duel-dcost]` fc_add CPU of EE's T1 roughly half of A's (the units printed are nominal, i.e. equal; the work actually executed is ~53% lower per s12fix-cf's r1 measurement); `[fc-full-resume] refused_contract=0` and bytes figures |
| C verify | B + `MTG_DUEL_FC_ADD_RESUME_VERIFY=1 MTG_DUEL_CTR_RESUME_VERIFY=1` | every `[cf-resume] verify` / `[ctr-resume] verify` line `same=1` (the from-start game is now the default forecast game) |

If B differs from A anywhere, the first differing `[duel-cf]` world names the game; re-run that world with C to find whether
the resume (same=0) or the recording is at fault.

## 6. Syntax check

`g++ -fsyntax-only` through the lane (1 slot, cap 8 GB; `build/scratch/s12fix-fullresume/syntax.py` with ctl-int13k's Release
compile db): **all 6 files OK, 0 errors** -- DuelLandForecast.cpp, ManaOracle.cpp, test_s12fix_fullresume.cpp, DuelRunner.cpp,
DecisionProviders.cpp, TurnSolver.cpp (`build/scratch/s12fix-fullresume/logs/syntax1.log`, rc=0).

## 7. What identity is proven and what is not

* PROVEN: nothing yet by execution -- the code is syntax-checked only. The unit test above is the proof obligation: it checks,
  on one fixture (EE forecast, 4 seeds until one lasts 3 rounds), that the resumed game equals the DEFAULT forecast game in
  fingerprint, units and digest for additions at rounds 2 and 3, and that recording does not move the game.
* ARGUED, not proven: completeness of the copied list. It is `ClearPerGameCaches`' own list (the documented boundary of every
  game-to-game channel) minus the residency-neutral caches; the latter rely on the existing hit-equals-miss + plan-ledger
  contract, not on a new argument. A cache that the contract misses (a key hole) would show as a difference in repro B / C.
* NOT covered by the unit test: the parallel route (a resume on another pool thread is covered only by the fresh-thread case),
  a FIT deck's forecast (Merfolk / Cyclone: the learned model is copied; the s12fix-budget fixture was left on the scope route),
  the counter-replay resume under full mode (same mechanism; repro C's `[ctr-resume] verify` lines cover it in a run).
* The defaults (full resume ON, CTR_RESUME ON) are set in code per the USER ruling, CONDITIONAL on the unit test passing in the
  parent's build. If it fails, set `FcFullResumeOn` to `EnvOn("MTG_DUEL_FC_FULL_RESUME")` (OFF), which also turns CTR_RESUME
  back to OFF, and hand me the failing case.

## 8. USER questions

None. (Adoption of the defaults is covered by the 2027-01-02 ruling; the unit test + repro are the gate.)
