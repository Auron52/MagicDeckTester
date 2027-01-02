# int13k-h integration record (wip/ctl-int13kh)

Base: `wip/ctl-int13kg` dda732c0e0 (int13k-g + the MSVC `std::popcount` fix). Scope: cherry-pick the three set-11 fix
branches s12fix-vote3 (#37/#38), s12fix-deck3 (#39-#41) and s12fix-levers (#42-#47), then flip the two FIT reuse defaults
the int13k-e validation showed to be identities (USER 2027-01-02), union syntax check, struct-size / link-risk / duplicate /
MSVC scans. **No build and no games** (the parent builds). Worktree `.claude/worktrees/ctl-int13kg` (reused; branch
`wip/ctl-int13kh` cut from dda732c0e0 after a fast-forward); scratch `build/scratch/int13kh/` (syntax.py, syntax_run*.sh,
syntax_list*.txt, hdr/, pch/, flags_diff.txt, added_lits.txt, src_base/, logs/).

## Source ranges (each branch's own commits only)

| branch | tip picked | base | commits |
|---|---|---|---|
| wip/s12fix-vote3 | 2702e53fe2 | int13k-f 6fa7ac7463 | 1 |
| wip/s12fix-deck3 | 58fa6fb99e | int13k-f 6fa7ac7463 | 2 |
| wip/s12fix-levers | aa7e119d6b | int13k-g f8edbcf556 | 1 |

Every origin tip equals the briefed tip (checked after `git fetch`, 2027-01-02 ~14:50Z).

## Picks (cherry-picked with `-x`, in this order) and post-merge commits

| source | source commit | int13k-h commit | what |
|---|---|---|---|
| s12fix-vote3 | 2702e53fe2 | 73dffb70c6 | #37 NcK.h BoundYieldReadmitOn / BoundLeverGuardOn / BoundValueCutsAllowed / SumOnlyCut / IdleLeadAtTop / YieldReadmitSet; AIEngine bsum / bwins, `lead_ok` excludes m_unexec_keys, `value_cuts_ok` in `decide`, the re-admission block. #38 execdrop::PhaseReentryWanted (ExecDropResolve.h) at both GameEngine::MainPhase sites. test_s12fix_vote3.cpp (auto-merged) |
| s12fix-deck3 | a5f0cd7728 | ddec55cb25 | #39 dueldef::ApplyDefenderWaveRemovalResponse (DuelDefenderModel.cpp) + TurnSolver ApplyPlanDirect bounce / Force-of-Vigor sites; MerfolkDuel SinkWaveWaitsForEndStep (+ census). #40 HoldHints.h AnswerPayableOn / TurnMana / HeldManaCasts / TwinExtends; AIEngine idle-yield TwinExtends call. #41 CyclerConserve.h EotDeferrableCycle / EotCycleRival; AIEngine `[eotcyc]` block. test_s12fix_deck3.cpp (conflict 1) |
| | 58fa6fb99e | 58cc932cc6 | record: the #40 replay on int13k-f |
| s12fix-levers | aa7e119d6b | 97cfaaf0c6 | #42 exch::RootRules::untap_use / UntapUseTiePick (DuelExchange), duelresp::Option::untap_restored, RespSearchResult::untap_tie; #43 instwin::WalkHitEndStepCastable, opresp::WalkHitOffTurnCastable; #44 CycPonderHintDistrusted; #45 DeckPrunes.h must-kill amendments + SpellEffects.h SuspendBurnCandidates (TurnSolver suspend menu); #46 CyclonePbShuffleLive / kCycPbShuffleEldraziNeed; #47 SpellEffects.h BurnTargetBlinkDodges + Blaze threat order. 2 heurarm slots. test_s12fix_levers.cpp, test_prunes_deck.cpp (clean: based on int13k-g) |
| (int13k-h) | | 58e67d3408 | MTG_DUEL_FC_R_CARRY and MTG_FIT_CAL_ZERO default ON (below) |

## Conflicts and resolutions

1. **deck3 (a5f0cd7728) / src/ai/duel/MerfolkDuel.cpp, the include block.** int13k-g (spd-pruneaggro) added
   `#include "AggroPrunes.h"`; deck3 added `#include "../DuelDefenderModel.h"` + `<cstdio>`, `<map>`, `<string>` at the same
   anchor. Union, HEAD first. Nothing else in the file conflicted (pruneaggro's Merfolk hooks and deck3's
   CollectedActionAllowed / SinkWave code are in different functions).

**No conflict where the brief expected one.** vote3's AIEngine.cpp hunks auto-merged: none of them is inside the NC-K
stage-1 loop that spd-adaptk turned into the `s1_world(k)` lambda (and that spd-model traces). They sit in the aggregation
that runs after every world's stage 1: the `bsum` / `bwins` declarations next to `bounded`, their resize next to
`bounded.resize`, `lead_ok`, `decide`, the adaptive-K reset, and the re-admission block after the rounds and re-scores
(right before IDEA N3's check). Inspected against int13k-g's shape:
* `known`, `values`, `bounded`, `bsum`, `bwins` are all sized from the candidate count `n` and the world count `K` as the
  aggregation sees it. An early stop (MTG_NCK_EARLY, OFF) shrinks K to k_s1 before these are built, so the re-admission's
  `for k < K` loops stay in range; the adaptive-K step (MTG_NCK_ADAPT_K) resizes `known[c]` and now also clears
  `bsum[c]` / `bwins[c]` with `bounded[c]`.
* The re-admission scores its cells with the same `eval(c, k)` (sequential) / `post_cell` + `cell_commit` (parallel lane)
  as every other cell, so spd-latency's per-world line cache (`WorldLineCache::Slot(k)`, OFF) and spd-model's trace read
  them like any cell. spd-model traces stage-1 worlds only, so re-admitted cells add no `[mdl-w]` line.
* The vote3 block runs before deck3's `[eotcyc]` block and the idle yield (where deck3's TwinExtends widens `ext`), so a
  re-admitted candidate is in the aggregate both of those read, as vote3's author intended ("it joins the aggregate like
  any candidate"; it cannot become Pick's choice).

**Auto-merged and inspected:** TurnSolver.cpp (deck3's forward declaration of `dueldef::ApplyDefenderWaveRemovalResponse`
beside s12fix-cyc's one, its two ApplyPlanDirect sites; levers' suspend-menu width via SuspendBurnCandidates), AIEngine.cpp
(deck3's two blocks next to the idle yield), CMakeLists.txt (three test lines, one each).

**HeuristicArm.h (brief item 5).** Only s12fix-levers appends slots (DUEL_CYC_PB_SHUFFLE, DUEL_ENDSTEP_USE_TIE, after
int13k-g's NCK_EARLY_K6); vote3 and deck3 add none. The enum and the name table have the same two entries in the same
order (the `static_assert(sizeof(kNames)/sizeof(kNames[0]) == COUNT)` compiled, below). No renumbering was needed; no code
uses a slot's number. CMakeLists: each of test_s12fix_vote3 / deck3 / levers listed once; no source listed twice (the
three names `uniq -d` reports -- TurnSolver.cpp, FlagRegistry.cpp, test_mana_payment.cpp -- are comment mentions, as at
int13k-g).

## The default flips (58e67d3408; brief item 4)

USER 2027-01-02 (verbatim): *"If these give us the same decisions with less time then sure."* Evidence,
`build/scratch/int13ke/VALIDATION.md` (int13k-e 9e201dfc89):
* **MTG_DUEL_FC_R_CARRY -> ON.** r3-C (apply) vs r3-A: per-step record identical 27/27, same digest 1eaea613215e6628,
  `[fitr-carry] total seeded=16 skipped=14`, cpu 1,520 s vs 1,737 s (-12.5%, loaded box).
* **MTG_FIT_CAL_ZERO -> ON.** r4-A (MTG_FIT_CAL_REUSE_VERIFY=1): zero_verified=22 zero_same=22 (the zero=1 lines are
  exactly the calibrations MTG_FIT_CAL_ZERO defers, and their `same=` is its identity rate). The brief's "pending r4-B
  apply-mode identity" was not run; the parent's byte-identity step below covers it.
* **MTG_FIT_CAL_REUSE stays OFF**: 66/67; the T1 case `same=0 win=8/7` (the searched pass wins 8 worlds, the reused line 7).

Changed: `FcRCarryOn` (DuelLandForecast.cpp) and `FitCalZeroOn` (TurnSolver.cpp) read `EnvOn(..., true)`; their comments
(DuelChannel.h, DuelRunner.cpp "THE FIT R CARRY" -- the "WHY OFF" paragraph is now "why it was off, and why it is on" --,
TurnSolver.cpp above FitCalZeroOn), the two flag-default unit tests (test_s12fix_fitr "flag defaults" and test_s12fix_calzero
"flag default" now `CHECK(...On())` when the env is unset), their file headers, and the CMake test notes. Neither flag has a
heurarm slot (grep), so no HeuristicArm text changed.

**Both ON together (checked in code).** With FC_R_CARRY a seeded forecast game skips the calibration
(`calibrate_single_R` returns before CalibrateSingleR when `g_single_R_n != 0`), so no `cal_deferred` can be set there and
the calzero branches in the FIT block are not reached; calzero fires only in games that still calibrate (a duel's first
half-turn, a key mismatch, any non-forecast FIT game). `cal_zero` / `cal_deferred` are per-decision locals reset by each
calibration. MTG_FIT_CAL_REUSE is OFF, so calzero's "adds nothing where MTG_FIT_CAL_REUSE is on" case does not arise.
**Verify arms:** run MTG_DUEL_FC_R_CARRY_VERIFY with **MTG_FIT_CAL_ZERO=0** -- under calzero a deferred rollout half is not in
the verify line's `R_cal` / `cal_units` when it prints (diagnostic only; play is unaffected). Noted at FitCalZeroOn.
Other unit tests that touch the calibration either call `CalibrateSingleR` through seams whose `allow_defer` defaults to
false (test_duel_sweep_s1 "FIT R calibration stops at the ceiling"), set the calzero override explicitly
(test_s12fix_calzero), or compare two arms of the same binary (test_s12fix_budget's resume identity), so no other test
asserts the old defaults (grep of test/unit for both flags and their seams).

## Flag defaults (dda732c0e0 vs int13k-h tip)

Whole-tree scan of every `EnvOn/EnvInt/EnvDouble("MTG_...", default)` under src/ at both commits
(`build/scratch/int13kg/flags2.py`; output `build/scratch/int13kh/flags_diff.txt`): 2936 flags at int13k-g, 2950 at int13k-h:
14 additions, 2 changed defaults (the flips), no removals. Every `"MTG_..."` literal added in the diff
(`added_lits.txt`) is in that list except MTG_NCK_DROPPING_NOT_PLAYED, an existing flag vote3 reads again (default ON,
unchanged). heurarm slots: +2 (levers).

| flag | default | read at | branch | class |
|---|---|---|---|---|
| **MTG_NCK_BOUND_YIELD_READMIT** | **ON** | ai/NcK.h | s12fix-vote3 #37 | sound fix: the bound must not cut what the idle yield can later play (re-admitted candidate cannot become Pick's choice) |
| **MTG_NCK_BOUND_LEVER_GUARD** | **ON** | ai/NcK.h | s12fix-vote3 #37 | soundness guard, inert at defaults (only acts under MTG_NCK_ALIVE_LAMBDA / MTG_NCK_LIFE_TWIN_POOL, both OFF) |
| **MTG_NC_SEED_RESOLVE_KEEP** | **ON** | ai/ExecDropResolve.h | s12fix-vote3 #38 | completeness fix: the seed re-solve was skipped when the cycled card was known (no search, no land drop) |
| **MTG_DUEL_DEF_WAVE_REMOVAL_RESPONSE** | **ON** | ai/DuelDefenderModel.cpp (+ TurnSolver ApplyPlanDirect) | s12fix-deck3 #39 | model correction (search/rollout only): the defender's charged Wave answers a bounce / pinned Force of Vigor of itself |
| MTG_DUEL_SINK_WAVE_EOT | OFF | ai/duel/MerfolkDuel.cpp | s12fix-deck3 #39 | lossy provider restriction, USER Q1 |
| MTG_DUEL_SINK_WAVE_EOT_CENSUS | OFF | MerfolkDuel.cpp | s12fix-deck3 #39 | log only |
| **MTG_HOLDHINT_ANSWER_PAYABLE** | **ON** | ai/duel/HoldHints.h (read per call) | s12fix-deck3 #40 | the hint's own definition (an answer the turn's mana cannot cast holds nothing); reconciles USER-ruled defaults |
| **MTG_NCK_IDLE_TWIN_EXTENDS** | **ON** | HoldHints.h (read per call) | s12fix-deck3 #40 | order among equal-wins candidates: a cheaper life twin of an extending rival extends the land-only lead; reconciles the USER's idle-yield + life-twin rulings |
| MTG_NCK_EOT_CYCLE_LAST | OFF | ai/duel/CyclerConserve.h | s12fix-deck3 #41 | USER-owned tie order, USER Q2 |
| MTG_NCK_EOT_CYCLE_CENSUS | OFF | CyclerConserve.h | s12fix-deck3 #41 | log only |
| MTG_DUEL_ENDSTEP_USE_TIE | OFF | duel/DuelRunner.cpp (+ heurarm) | s12fix-levers #42 | USER tie-break question |
| MTG_DUEL_CYC_PB_SHUFFLE | OFF | ai/DecisionProviders.cpp (+ heurarm) | s12fix-levers #46 | USER-owned provider order (amends MTG_DUEL_CYC_PB_BUCKETS, OFF) |
| **MTG_DUEL_BURN_BLINK_DODGE** | **ON** | core/SpellEffects.h | s12fix-levers #47 | author-classed sound: single-target burn at an opposing Wave that can blink itself (fade counter, Opalescence) fizzles (CR 608.2b) and refreshes it; kept when an until-leaves exile is under it; Searing Blaze keeps it |
| **MTG_DUEL_BLAZE_THREAT_ORDER** | **ON** | SpellEffects.h | s12fix-levers #47 | order only (nothing removed): Searing Blaze creature pins follow the provider threat order; goldfish identity |
| **MTG_DUEL_FC_R_CARRY** | OFF -> **ON** | duel/DuelLandForecast.cpp | s12fix-fitr (int13k-h flip) | measured identity at less cpu (int13k-e r3-C), USER 01-02 |
| **MTG_FIT_CAL_ZERO** | OFF -> **ON** | ai/TurnSolver.cpp | s12fix-calzero (int13k-h flip) | measured identity (22/22, int13k-e r4-A), USER 01-02 |

Existing levers the levers branch amended keep their flags and OFF defaults: MTG_DUEL_CYC_INSTANT_WINDOW (#43),
MTG_DUEL_PONDER_HINT / MTG_DUEL_CHOOSER_BUCKETS (#44), MTG_DUEL_MBURN_MUSTKILL (#45), MTG_DUEL_CYC_PB_BUCKETS (#46).
**Everything ON is a sound / completeness / model fix, an order-only change or a measured identity; every lossy lever and
every USER-owned order is OFF.**

## Struct sizes

No pick touches Player, GameState, StackEntry, Permanent, Card or ManaPool (none of their headers is in the diff). New
members land only in duel-side structs with no size assert and no wire entry: duelresp::Option::untap_restored (bool),
RespSearchResult::untap_tie (int), exch::RootRules::untap_use (std::function), exch::Result::untap_tie (int).
Asserts compiled in syntax run 2 (below): Dominance.h (Permanent 352, Player 256, GameState 2264) and DuelWire.cpp
(Permanent 352, StackEntry 424, Card 136, ManaPool 44).

## Syntax check

`g++ -std=gnu++20 -fsyntax-only` through the small-job lane (`scripts/box_lane.sh --slots 2 --cap-gb 6`, 2 jobs; TurnSolver.cpp
last), with ctl-int13kg's own Release compile_commands (`build/wt/ctl-int13kg/compile_commands.json`, which already lists
int13k-g's new sources; same tree, so no path rewrite). The test PCH `-include .../cmake_pch.hxx` is replaced by a plain copy
of the header (`build/scratch/int13kh/pch/`, no `.gch` beside it), so every test TU parses the int13k-h headers, never a stale
precompiled one. A file with no entry borrows a template (test_s11fix_vote.cpp's entry for new tests and header TUs).
Set (`build/scratch/int13kh/syntax_list.txt`, 52 files): every changed .cpp (AIEngine, DecisionProviders, DuelDefenderModel,
TurnSolver, InstantWindows, MerfolkDuel, OpponentResponses, GameEngine, DuelExchange, DuelLandForecast, DuelRunner; tests
test_s12fix_vote3 / deck3 / levers / fitr / calzero, test_prunes_deck), every src/ and test/ TU that directly includes one of
the narrow changed headers (ExecDropResolve.h, AggroPrunes.h, CyclerConserve.h, DeckPrunes.h, HoldHints.h, InstantWindows.h,
DuelExchange.h) or, in src/, NcK.h (CycloneDuel, DuelProviders, MidrangeBurnDuel, StompyDuel, DuelChannel, DuelHold and 15
tests), and one TU per changed header (`build/scratch/int13kh/hdr/zz_*.cpp`, 14: DecisionProviders, ExecDropResolve,
HeuristicArm, NcK, AggroPrunes, CyclerConserve, DeckPrunes, DuelResponse, HoldHints, InstantWindows, OpponentResponses,
SpellEffects, DuelChannel, DuelExchange). The wide headers (SpellEffects.h 492 includers, DecisionProviders.h 382,
HeuristicArm.h 262, DuelChannel.h 125) are covered by their header TU plus the changed TUs, not by every includer.

* **Run 1:** **`SYNTAX DONE bad=0`** (52/52), admitted 14:54:40Z, done 15:07:31Z, logs `build/scratch/int13kh/logs/syntax/`.
  One warning in the whole set, pre-existing (DecisionProviders.cpp:60746 `-Wdeprecated-enum-enum-conversion`, commit
  b7daaf8368, not in this diff).
* **Run 2 (struct-size asserts):** Dominance.h header TU and DuelWire.cpp: **`SYNTAX DONE bad=0`**, logs
  `build/scratch/int13kh/logs/syntax2/`. So Player 256, GameState 2264, Permanent 352 (both asserts), StackEntry 424, Card
  136, ManaPool 44 hold, and HeuristicArm.h's enum / name-table static_assert with the 2 new slots compiled (run 1).
* A syntax check does not catch link errors: see the scans below.

## Link-risk, duplicate and MSVC scans

* **Definitions vs declarations** (`build/scratch/int13ke/nsat.py`): dueldef::WaveRemovalResponseOn /
  ApplyDefenderWaveRemovalResponse (DuelDefenderModel.cpp `['ns:dueldef']`; declared in TurnSolver.cpp and the deck3 test
  inside `namespace dueldef`); `SinkWaveWaitsForEndStep` (MerfolkDuel.cpp, global, external; declared at global scope in
  test_s12fix_deck3.cpp -- its helpers SinkWaveEotOn / SinkWaveEotCensusOn / SinkWaveEotCensus are in the file's anonymous
  namespace and used only there); CyclonePbShuffleLive / CycPonderHintDistrusted (DecisionProviders.cpp and .h, both
  global); instwin::WalkHitEndStepCastable (`['ns:instwin']` in .cpp and .h); opresp::WalkHitOffTurnCastable
  (`['ns:opresp']` both); duel::exch::UntapUseTiePick (`['ns:duel','ns:exch']` both). None static, none anonymous.
* **Header functions:** every added namespace-scope function in a header is `inline` (NcK.h, ExecDropResolve.h,
  HoldHints.h, CyclerConserve.h, DeckPrunes.h, SpellEffects.h); the scan of added header lines found only
  `UntapUseTiePick`'s multi-line declaration. HoldHints.h re-declares `ManaPool AvailableManaPool(const GameState&, const
  Permanent*)` without the default argument, exactly as core/Ward.h and core/SpellEffects.h already do (ManaPayment.h holds
  the default, ManaPayment.cpp the global definition).
* **Duplicate symbols:** each new external function has one definition in src/ (grep). **Duplicate TEST_CASE names:** only
  the three pre-existing "Spell Pierce: ..." names (as at int13k-g). New test cases: vote3 4, deck3 6, levers 6.
* **MSVC portability** of every added line in src/ and test/: no `__builtin_*`, `__attribute__`, `typeof`, `__int128`,
  `alloca`, `<x86intrin.h>` / `<immintrin.h>`, `#pragma GCC`, `__PRETTY_FUNCTION__`, `?:` (elvis), `ssize_t`, `<unistd.h>` /
  `<sys/...>`, VLA-shaped declarations. Header std:: uses checked against includes: NcK.h / CyclerConserve.h use
  `std::abs` with `<cmath>`; HoldHints.h uses `std::vector` / `std::size_t` via its project includes (TurnSolver.h,
  LifeTwin.h; `<vector>` is not named directly, as before this merge); MerfolkDuel.cpp now names `<cstdio>`, `<map>`,
  `<string>` for its census.

## Validation plan (for the parent, after `./build.sh` of wip/ctl-int13kh)

1. **Unit tests:** `s12fix-vote3*` (test_s12fix_vote3, 4), `s12fix-deck3*` (6), `s12fix-levers*` (6), test_prunes_deck
   (levers touched it), `s12fix-fitr*` (4; "flag defaults" now expects ON) and `s12fix-calzero*` (4; "flag default" now
   expects ON), `spd-prunefw:*` + `int13k-g:*` (test_duel_prunegate), `spd-*` (test_spd_prunecyc, test_spd_remand,
   test_spd_adaptk, test_spd_latency), test_duel_aggro_prunes, test_duel_model_trace, test_duel_wk_engine,
   test_s12fix_budget (resume identity under the two flips), test_duel_sweep_s1, then the whole suite.
2. **Repros** (lane, 1 slot, `--cards-json build/scratch/duel/set11/cards.json`, `MTG_PGO=0`, the FIX-BRIEF recipe):
   * `build/scratch/s12fix-vote3/m37.json` (AB__vADK__Cyclone__MBurn__00, MTG_NCK_ADAPT_K, stop after r4; add
     `MTG_NCK_TRACE=1`). Expected at r4 (old seq 51): Cyclone's T4 vote plays a land (a clean land plan, e.g.
     `{Island + Curator}` / `{Mountain + Curator}`), not `<pass>`; no Island discarded at cleanup; the `[nc-k]` T4 pick is
     not the pass. `MTG_NCK_BOUND_CLEAN_LEAD=0` restores the pass. If earlier rounds drift, judge the T4 vote on the board it
     reaches (a dropping leader must not leave the pass alone). grep stderr for `bound readmit` (the yield re-admission).
   * `build/scratch/s12fix-vote3/m38.json` (AB__CH__Cyclone__MBurn__00, stop after r2). Expected in r2: after the Street
     Wraith cycle draws the (seen) Mountain, a THIRD Cyclone T2 `[nc-k]` vote appears and plays the Mountain (at least a
     `land=Mountain` candidate is offered); no 8-card cleanup discard of Ponder. `MTG_NC_SEED_RESOLVE_KEEP=0` restores the
     two-vote turn.
   * `build/scratch/s12fix-deck3/repro/r39.json` (AB__CH__EE__Merfolk__00, stop after r5). Expected (Fix A,
     MTG_DUEL_DEF_WAVE_REMOVAL_RESPONSE ON): at r4 seq 41 no world reports the Sink line as "win T4" (`[fd] B T4 NC-K world
     k` proposals); whether the vote still casts Sink in main 1 is the search's call. With `MTG_DUEL_SINK_WAVE_EOT=1`: no
     main-1/main-2 Sink on the Wave at r4 (and r5); with {1}{U}{U} open, EE's end-step window offers `Sink into Stupor ->
     Parallax Wave (opp)`.
   * `build/scratch/s12fix-deck3/repro/r40.json` (AB__ctl__EE__Stompy__01, stop after r2). Expected: EE r2 plays Forest
     and casts Enchantress's Presence (not Foothills + pass). On int13k-f the defect reproduced (cand 1 `{land=Wooded
     Foothills}` picked, yield=0); with the fix cand 0 `{Forest + Presence}` is admitted as the cheaper twin of cand 3 and
     played.
   * `build/scratch/s12fix-deck3/repro/r41.json` (AB__ctl__Cyclone__Merfolk__01, stop after r1) with
     `MTG_NCK_EOT_CYCLE_CENSUS=1` (and `MTG_NCK_EOT_CYCLE_LAST=1` for the arm): expected `[eotcyc] ... T1 pick=2
     {land=Island + 5:Curator of Mysteries} rival=0 {land=Island + 0:Ponder} applied=1` and T1 Ponder in the arm; default
     play unchanged (the lever is OFF).
   * levers #47 (record only, no manifest in scratch): AB__bMK__Merfolk__MBurn__01 r3 seq 44 -- the lord comes first among
     the tied Blaze plans; AB__bMK__EE__MBurn__01 r5 seq 80 -- Fireblast goes face or is held, never at the Wave (700030).
3. **int13k-g's validation list, still owed** (copied from logs/duel/int13kg-integration.md):
   * Census run on the set-11 pairings: `MTG_DUEL_PRUNE_CENSUS=1 MTG_NCK_EARLY_CENSUS=1 MTG_DUEL_MODEL_TRACE=1` (log only,
     games must equal the defaults run; now also add `MTG_DUEL_SINK_WAVE_EOT_CENSUS=1 MTG_NCK_EOT_CYCLE_CENSUS=1`), then
     `python3 scripts/duel_prune_census.py <batch.err>`, the `[spd-prune-census*]` / `[prune-census-site]` /
     `[sinkwave-census]` / `[eotcyc]` lines, `[nc-k] early-census`, `[mdl-w]` / `[mdl-dec]`.
   * R1 verify (spd-latency): EE vs Stompy `meas.json`, `MTG_DUEL_WORLD_LINE_CACHE_VERIFY=1` vs default: expected digest
     **26af66938b3f61f1** on both and `MATERIAL=0`. **Caveat:** that digest was the author's on int13k-f-era play; the
     int13k-h ON additions (vote3 / deck3 / levers, the two flips) may move this EE vs Stompy game. What must hold is that
     the two arms agree with each other and MATERIAL=0; if the digest differs from 26af66938b3f61f1, re-run the default arm
     with the int13k-h ON flags at 0 (list below) to confirm the original digest.
   * wk-engine goldfish validation before anything lands on a shared branch (MTG_SOULBOND_DS_SEARCH, engine-wide: White
     Knights and Knights held-out goldfish A/B, every slower game recovered at d8 b0, aggregate net <= 0, then smoke /
     regression GT accept; smoke byte-identity for the other decks because of the Permanent size change).
4. **Byte / step identity of the current 5 vs int13k-f** (EE, Stompy, Merfolk, Cyclone, MBurn; the int13k-f sanity
   manifest, same seeds), all flags at default. int13k-h is NOT expected to be byte-identical: these ON changes can move
   play, each a fix by design. Attribute every moved game by turning them off in this order and finding the first arm that
   restores int13k-f's record:
   1. `MTG_DUEL_FC_R_CARRY=0 MTG_FIT_CAL_ZERO=0` (expected no move at all: both measured identities; any move here is a
      finding against the flips -- report it, the USER's condition was "the same decisions");
   2. `MTG_NC_SEED_RESOLVE_KEEP=0` (Cyclone / any nc side whose cycle draws a seen card), `MTG_NCK_BOUND_YIELD_READMIT=0`
      (MTG_NCK_BOUND_LEVER_GUARD is inert at defaults);
   3. `MTG_HOLDHINT_ANSWER_PAYABLE=0 MTG_NCK_IDLE_TWIN_EXTENDS=0` (EE / Cyclone land-only yields),
      `MTG_DUEL_DEF_WAVE_REMOVAL_RESPONSE=0` (Merfolk / Stompy / MBurn bouncing or Force-of-Vigoring EE's Wave);
   4. `MTG_DUEL_BURN_BLINK_DODGE=0 MTG_DUEL_BLAZE_THREAT_ORDER=0` (MBurn vs EE's Wave / Merfolk lords);
   5. then int13k-g's list (`MTG_EE_CAST_V2=0`, `MTG_DUEL_STOMPY_NO_VICTIM_FOLD=0`, `MTG_SOULBOND_DS_SEARCH=0
      MTG_DUEL_BODYGUARD=0 MTG_DUEL_SWORDS_CAST=0`); a residual with all of these at 0 points at the Permanent size or a
      merge error.
   Goldfish: MTG_NC_SEED_RESOLVE_KEEP acts only under nc_redraw, the NC-K / hold-hint / idle-yield changes only in duel
   NC-K votes, the Wave / blink / Blaze changes only against duel opponents' permanents (goldfish providers keep the
   identity order); MTG_FIT_CAL_ZERO is engine-wide in principle (any lazy FIT calibration that starts exhausted with no
   leaf), so smoke should confirm goldfish byte identity -- a goldfish move attributable to `MTG_FIT_CAL_ZERO=0` is a
   finding to report (the r4-A identity was measured on duel forecast games).

## Open items for the parent (not blocking)

* USER questions carried from the fix records (defaults taken, all OFF): deck3 Q1 MTG_DUEL_SINK_WAVE_EOT, Q2
  MTG_NCK_EOT_CYCLE_LAST; levers #42 MTG_DUEL_ENDSTEP_USE_TIE, #46 MTG_DUEL_CYC_PB_SHUFFLE (A/B arms cPBB / cPBS / cDLP
  proposed). Details and numbers in logs/duel/s12fix-deck3.md and logs/duel/s12fix-levers.md.
* int13k-e's r4-B (calzero apply-mode identity) was never run; the flip rests on r4-A's verify count (22/22) plus the
  byte-identity step 4.1 above.
* MTG_DUEL_FC_R_CARRY_VERIFY prints nothing in a live batch game (int13k-e r3-B; the unit verify works) -- a diagnostic
  defect only, low priority, unchanged here.
* int13k-g's open items (wk-engine goldfish validation, Myriad Landscape's class for Cyclone's fetch distinction,
  spd-remand's (b)/(c) gap) stand.
