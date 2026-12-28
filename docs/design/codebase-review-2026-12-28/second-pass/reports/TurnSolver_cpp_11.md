# TurnSolver.cpp lines 145376-159912: crossing nodes, the full-line search and its ladders

Snapshot `build/scratch/review2/tree`. Lines are `src/ai/TurnSolver.cpp` unless another file is named.
READ = seen in the code. COUNTED = a grep, stated. INFERRED = my reasoning, not run. Nothing was built or run, so
"byte-identical" means expected; smoke digests AND units must confirm it. The snapshot has no `decks/`; deck facts come from
`git grep HEAD -- 'decks/*.value.json'` in the `shrines-rb` worktree (4d2dc292d).

## Outline

| Lines | Block | Size | What it is |
|---|---|---|---|
| 145376-145501 | boundary test seams | 125 | test only |
| 145523-145571 | width probe, `CrossingPassCeiling` | 50 | shared by all executor nodes |
| 145587-146020 | eight `ChooseRealCrossing*` nodes | 430 | one caller each, `AIEngine::DecideCrossingFetch` |
| 146024-146270 | `ScoreAfterCurrentCombat`, declared attack responses, attack defenders | 245 | |
| 146285-146661 | cleanup / upkeep / resolution fetch / resolution land / attack land nodes | 375 | one AIEngine caller each |
| 146695-146811 | dev-seq tail skip | 115 | |
| **146827-148280** | **`FSLineTail`** | **1,454** | second main + turn crossing |
| 148356-148653 | game line cache, in-window cache, last-ply fold | 300 | |
| **148728-152623** | **`FSLineWin`** | **3,896** | one full-search node |
| 152643-153191 | repeat abort, order oracle, dev-seq carry | 550 | |
| **153262-155695** | **`FullSearchLine`** | **2,434** | the ladder |
| **156031-157876** | **`FullSearchLineHybrid`** | **1,846** | probe, then escalation |
| 157879-158396 | `EnumerateEarliestWins` | 518 | labeller |
| 158446-158685 | `ReshuffleAvgChoosePlan` | 240 | non-clairvoyant research policy (`AIEngine.cpp:6122`) |
| 158700-159111 | census, nested axes, boundary choosers | 410 | |
| 159118- | `SolveWithLookahead` | continues past the range | |

COUNTED in the range: 3,723 whole-line comments, 426 `fetch_add`, 161 `fprintf` / `cerr`, 21 `find("_xxx")` tests on the deck key.
**No uncalled function:** every `...ForTest` seam has a user under `test/unit`, and every executor node has its AIEngine caller.

---

## Findings, most valuable first

### TurnSolver_cpp_11-1. The hybrid still carries the refuted escalation research paths (dead code, ~350 lines)
- **Evidence (READ).** Every switch below is default OFF. COUNTED: `grep -rlw` over `scripts test tools` finds them only in
  `scripts/attic/` (`MTG_ESC_CLIMB_GROWTH` also in `scripts/beam_growth_merged_ab.sh`). `docs/design/escalation-interior-reuse.md` has the verdicts.

| Lines | What | Recorded verdict |
|---|---|---|
| 157142-157313 | K-predictor: `MTG_ESC_PREDICT`, `_WARM`, `_MULT`, `_LOOKBACK` (171 lines, 145 of them code) | No saving on Hinata; `_WARM` "dead" (:125). It did record -14% on Antilife, so confirm it is superseded |
| 156283-156293, 157056-157060 | `MTG_ESC_SPLIT` | "REJECTED" (:274) |
| 157435-157466 | `MTG_ESC_SINGLE_WARM`, `MTG_ESC_SINGLE_BOUND` modes 1-3 | mode 1 "DEAD" (:272); modes 2 and 3 have no user |
| 156298-156306 and the `eff_single_deck ?` arms at 157326, 157340, 157351, 157366, 157474, 157484, 157599 | env-only `MTG_ESC_SINGLE`, `_PREDICT`, `_CLIMB`, `_OFFSET`, `_R` | "DEAD" (:270) in its env form |
| 153566-153578, 155541-155563 | `MTG_ESC_JUMP` | only `scripts/attic/jump_ladder_ab.sh` |

- **Keep.** The per-deck path (`eff_single_deck`). COUNTED: 14 value sidecars set `escalation_cap` (12 at 5, 2 at 6). It always predicts,
  climbs, falls back and freezes R, so each ternary above collapses to one side. `MTG_ESC_DECK_R` is an R-sweep tool; keep it or make it arm-only.
- **Second gain.** `g_esc_R` (142969) is a thread-local average that the comment at 157330 says depends on which thread ran which
  game. Only the paths above write it (157221, 157599), so it goes too, with its stat (157760) and test-seam use (174035).
- **Play:** byte-identical, all default off. **Risk:** low. **Effort:** M. Do it before any split of the function.
  `shrines-analysis` edits the ladder; land after it.

### TurnSolver_cpp_11-2. The single-key memo branch in `FSLineWin` is the losing side of a settled lever (dead code, ~110 lines)
- **Evidence (READ).** `s_split_keys` (149005) is default ON since 2026-09-10. The `else` at 149267-149378 is the old single-key lookup.
  It runs only with `MTG_FSL_SPLIT_KEYS=0` or job field `fsl_split_keys: false`.
- COUNTED: `fsl_split_keys` appears only in `ValueArm.h:122`, `BatchRunner.cpp:933` and here. No script, test, tool or deck file sets it.
- Three more levers live only inside that branch: `MTG_WARMUP_MEMO_ORDERFREE` (149307), `MTG_MEMO_WIN_ORDERFREE` (149315),
  `MTG_MEMO_ORDERFREE_VERIFIED_ONLY` (149341). The comment at 148988 already calls the last one inert.
  `docs/design/draw-divergence-diagnosis.md:143` says its `=0` "restores the unsound reuse for A/B only".
- **Change.** Delete the branch, the four levers, their three `ValueArm` fields and batch keys, and `g_emul_warm_pass`
  (142721; its only reader is 149345, its only setter 153798).
- **Do not delete** `g_orderfree_off` or the fill-in passes: the adopted order-free wave (`MTG_FSL_OF_WAVE`, 149243) needs them.
- **Play:** byte-identical. **Risk:** low. **Effort:** S.

### TurnSolver_cpp_11-3. Eight copies of the executor's crossing node (refactor, ~250 lines)
- **Evidence (READ).** `ChooseRealCrossing` Fetch 145587, Reanimate 145637, FaceUp 145688, Lands 145730, Shrines 145773, Land 145844,
  Horn 145892, UpkeepLegend 145959. Each is 37-48 lines, about 340 in all: gate, budget scope, log pause, width probe, then the same
  `for sub / while fan.Next / SimulateToEnd / wide / exhausted` loop. They differ in the fan's flags, the pin read and the state field written.
- The two resolution nodes repeat the loop without a fan: 146426-146466 and 146467-146500.
- `BoundaryFan`'s constructor (144404) takes **ten positional bools**. The copies pass up to nine unnamed `false`s
  (`BoundaryFan(state, false, false, false, false, false, false, false, false, false, true)` at 145781). A slip compiles.
- **Change.**
  1. Replace the bools with `enum class FanAxis` flags.
  2. Write `template<class Pin> Pin SearchCrossing(state, axis, last_node, read_pin, none, ...)`. Each node becomes 5-8 lines.
  3. Keep the order of `RevealLogPause` and `DecisionBudgetScope` as is; it varies today and I saw no reason for it.
- **Play:** byte-identical. **Risk:** low; `Shrines` must keep "probe always". **Effort:** M.

### TurnSolver_cpp_11-4. The second main's "cross, search, adopt" loop is written four times and has drifted (refactor, ~200 lines)
- **Evidence (READ).** In `FSLineTail`: breakpoint-node child (fan at 147640), plan loop (147757), wave walker (147932), condemned tranche (from 148079).
  The first three share the fan, `BillFailedCrossing`, `DeadCrossMeter`, `BillDeadCrossing`, `FSLineWin`, adopt, horizon exit and `DeadFanFold`.
- **Differences to classify when merging:**
  - Only the plan loop consults `eot_seen` and the dominance archive. Node children and wave variants skip both, so they re-search
    end-of-turn states already closed.
  - The tranche calls `SimulateEndAndStartNextTurn` with no `BoundaryFan`, so it does not fan boundary choices (echo, Defense of the Heart).
    It is off by default, but the USER kept it as the audit instrument (`antilife-main-phase-split.md:347`), so it can under-report.
- The breakpoint-node child loop is also duplicated between the two mains: 147505-147711 in `FSLineTail` and 151054-151249 in `FSLineWin`,
  down to the same 40 lines of `bpnode::` counters.
- **Change.** One lambda `score_tail(state&, plan, actions, TailOpts)` returning Continue / Return, with the drifted parts as explicit
  options that keep today's behaviour. Then one shared `CountBpNodeChild(...)`. Turning the end-of-turn closure on for waves is a separate change.
- **Play:** step 1 byte-identical; adding the closure to waves moves budgeted play. **Risk:** medium (hot code). **Effort:** M.

### TurnSolver_cpp_11-5. Two win stores use the canonical key, where the lookup never reads a win (bug, work only)
- **Evidence (READ).** With split keys, wins are looked up under `key_win`, the order-exact key (149029, lookup 149176). An entry under `key`
  is accepted only if it is a **no-win**. The seeded win at **149643** and the combo-off win at **149902** call
  `FSLineStoreWin(lc, key, win, state)`. COUNTED: the other 12 win stores in the function pass `key_win, ..., &key, OF_UNITS()`.
- **Effect (INFERRED).** Those wins are never reused, so the node repeats its seed probe or enumeration on each revisit. The answer stays right.
  The first site runs only in label or unlimited searches; the second only for providers that enable the combo-off shortcut.
- **Change.** Pass `key_win` and the canonical twin at both sites, as elsewhere. **Lines:** 2.
- **Play:** the same line at unlimited budget; the combo-off site can shift units, and so budgeted play, on that provider's decks.
  **Risk:** low. **Effort:** S. **Verify:** `g_fs_memo_win_hits` on an Eldrazi Displacer Flicker unlimited game should rise.

### TurnSolver_cpp_11-6. One node hashes the same zone order up to four times (inefficiency)
- **Evidence (READ).** `FsOrderSig(state)` (135870) walks hand and battlefield, then, under `OrderSigTapBindOn()`, runs
  `TwinnedNumberedTapSource` per permanent, which scans the battlefield again: quadratic in numbered tap sources. `FSLineWin` calls it at 149029
  (key), 149063 (game line cache), 149103 (leafless read), 149138 (in-window cache), and at store time 152442 and 152523. `FSLineStoreWin` computes it once more.
- **Change.** Compute it once into a local after `key_base` and pass it to the stores. `state` is const throughout.
- **Play:** byte-identical, units unchanged. **Risk:** none seen. **Effort:** S. Size not measured; largest on wide boards with twinned sources.

### TurnSolver_cpp_11-7. The engine names one deck and one card inside the search node (convention)
- **Evidence (READ).** 149561: `std::strcmp(ResolveProvider(state).Name(), "Gods") == 0`, then a hand scan for `"Replenish"`, a full `CollectActions`,
  and a trial apply (149561-149578). COUNTED: the only `strcmp` on a provider name in this range.
- The probe is sound (it returns only an executed win), but renaming the provider would turn it off silently.
- **Change.** A hook such as `DecisionProvider::ImmediateWinSeedCasts(state)`, with this loop over what it returns.
- **Related.** The block runs only at an unlimited budget or in the labeller (`seed_scope`, 149448). Its comment records that as unmeasured, not
  as structurally required, which is what the 2026-10-14 "no unbudgeted-only changes" ruling asks for. List it among the gates still owed.
- **Play:** the hook is byte-identical. **Risk:** low. **Effort:** S.

### TurnSolver_cpp_11-8. Diagnostics written inline make the hot functions unreadable (refactor, ~400 lines moved)
- **Evidence (READ).** Print-only blocks inside `FSLineWin`: certificate violation dump 149463-149515; residual node dump 149588-149632;
  last-ply census 148941-148974; lazy-candidate order verifier 149753-149800; W0 verifier 150914-150950. In `FSLineTail`: the `m2t` summary
  lambda and dumps, and the tranche's three trace lambdas from 148028.
- **Change.** Move each to a `[[gnu::cold, gnu::noinline]]` static function taking `const GameState&`. The `if (flag)` stays at the call site.
- The remap of `bp_base` after a reorder is also written three times (149767, 149811, and the inverse form at 149973).
  Make it one `RemapBases(plans)`.
- **Play:** byte-identical. **Risk:** low. **Effort:** S-M. This is the cheapest first step towards splitting either function.

### TurnSolver_cpp_11-9. A boundary pin is spelled out in four places by hand (refactor, ~60 lines)
- **Evidence (READ).** The single-main tail declares about 17 `best_*` locals (148157-148172) and copies them one by one into
  `SearchLine::boundary_*` (148227-148242). `StampBoundaryPins` (148283-148302) then copies 17 more fields into the plan, and `BoundaryFan::Record`
  does the same for the second main.
- **Why it matters.** A new boundary decision must be added to each. If one is missed, the executor falls back to an unsearched pick with no error.
- **Change.** `struct BoundaryPins` with defaulted members, held by `SearchLine`, returned by `BoundaryFan::Pins()`, written by one `StampOn(Plan&)`.
- **Play:** byte-identical. **Risk:** low. **Effort:** M.

### TurnSolver_cpp_11-10. Small measured-null levers that can go (dead code, ~160 lines)

| Lines | Lever | Why it can go |
|---|---|---|
| 148427-148449 plus store and read sites in `FSLineWin` | `MTG_P18_LEAFFREE`, `_plf`, `kLeafFree`, four counters | `sampled-gate-ladder.md:378`: "exact, measured worthless", units 1.000 on every deck |
| 156798 | `MTG_FIT_CLIMB_CACHE` | `hydras-shapes-vs-heuristic-ladder.md:129`: "a null", identical on 300 games |
| 157983 and four ternaries | `MTG_LABEL_COLD_CACHE` | its question was answered (`label-horizon-ladder.md:149`, "refuted"); it builds two unused memo objects per candidate |
| 146846-146916 | `MTG_ET_NODE_CHAIN_PROOF`, `_TRACE`, `_PRICE_CAP_M` | COUNTED: no doc, script or test names it. Also unlimited-only. Ask the Extra Turns owner first; added by 825bf061c (2026-11-09) |

- **Not deletable yet:** `MTG_CONDEMN_TRANCHE` (the USER's audit instrument), `MTG_CROSSING_WIDTH_PROBE_ALL` (A/B owed, 145521),
  `MTG_LAZY_LEAF_P1_BUDGETED` (Coin work; I found no verdict), `MTG_NESTED_EXH_AXIS` (I did not trace the decision).
- **Play:** byte-identical. **Risk:** low. **Effort:** S each.

### TurnSolver_cpp_11-11. `ChooseRealAttackLand` has two scoring paths, and the older one ignores our own loss (possible bug)
- **Evidence (READ).** With `triad_rules_observable` and a position it scores through `ScoreAfterCurrentCombat` (146024). Otherwise 146601-146660
  re-implements the same sequence inline: extra combats, second main, post-main combats, fan.
- The inline copy tests `OpponentHasLost` only. The shared one also returns "no win" on `SelfHasLost` after each step, and stops on an unfinished upkeep prefix.
- **Effect (INFERRED).** A line where we die in the extra combat or second main may carry on to the next turn. I did not trace whether a
  later step catches it. It needs a land-search attacker plus self damage.
- **Change.** Route the old branch through `ScoreAfterCurrentCombat` with a position derived from `additional`.
- **Play:** may move on decks with attack-triggered land search. **Risk:** medium. **Effort:** S-M; start with a unit test that kills us in the extra combat.

### TurnSolver_cpp_11-12. The triad nodes repeat one rule four times, and one copy lacks a guard (refactor, small)
- **Evidence (READ).** The same six-term `incomplete` lambda is in `ChooseDeclaredAttackResponses`, `ChooseAttackDefenders`, `ChooseRealCleanupResponses`
  and the triad branch of `ChooseRealAttackLand` (146119, 146239, 146309, 146571). The first and third open `SearchBudget::ShallowPassCompletionScope` for pass 0;
  `ChooseAttackDefenders` and `ChooseRealAttackLand` do not, so on a spent budget they fall back to the policy answer.
- **Change.** One `struct PassCompleteness { ...; bool Cut() const; }`. Then decide whether the other two should have the scope, or say in a comment why not.
- **Play:** the struct is byte-identical; adding the scope moves play on triad / two-headed decks. **Risk:** low. **Effort:** S.

### TurnSolver_cpp_11-13. Comments that point at the wrong thing (docs)

| Line | Problem |
|---|---|
| 146272-146284 | "THE EXECUTOR'S RESOLUTION NODE: a suspended tutor's search" sits on `ChooseRealCleanupResponses`. It describes `ChooseRealResolutionFetch` (146426), which has no comment |
| 148304-148307 | "`state` is positioned at the START of ... main" sits on `FswDeclinedTrace`. It is the contract of `FSLineWin`, 420 lines below |
| 145506-145522 | "The seven BoundaryFan nodes" and "the other six": there are eight since `ChooseRealCrossingShrines`, which always probes |
| 153580 | "`MTG_LADDER_VALUE_LEAF`, default OFF ... byte-identical for the committed line" predates the depth-free caches (game line, in-window), which its first bullet does not consider. Re-check the claim |

- 145938 `HoldPassAppendedForTest` still takes a `state` it ignores. **Effort:** S. **Play:** none.

### TurnSolver_cpp_11-14. `SfxProbeCtx` copies the leaf-kind rule (refactor, ~5 lines)
- 148484-148487 repeats `gamelc::LeafCode` (148385) word for word, and `FSLineWin`'s depth-0 block holds a third copy of the model test (148827).
  The comment says `LeafCode` "mirrors the leaf code in FSLineWin exactly", which nothing enforces.
- **Change.** One `ActiveValueModel(state)` used by all three. Byte-identical. **Effort:** S.

---

## Splitting the four long functions
In this order, each step byte-identical and one landing each:
1. Delete findings 1, 2 and 10 (about 600 lines).
2. Move the diagnostics out (finding 8).
3. `FSLineWin`: extract `ProbeNodeMemos` (the five memo layers, ~149020-149370), `WinlessSeedStep` (~149448-149670), `OrderRootPlans` (~149700-149990),
   the breakpoint-node host (150990-151249) and the wave phase. Pass one `NodeCtx` with `state, depth, cutoff, key, key_win, order_sig, budget, lc`.
4. `FSLineTail`: finding 4.
5. `FullSearchLineHybrid`: after finding 1 it is probe, reserve / FIT pass, single escalation, ladder escalation: four functions.

## New evidence on items already in the first review
- **search.md 4 (pass ceiling).** COUNTED: 39 lines with a `SetOverrunLimit` call in this range. The same if / else formula appears at 154576-154581, 154627-154632
  and 154682-154687 on top of the sites named there. `CrossingPassCeiling` (145556) is already a scoped guard to copy.
- **search.md 6 (fill-in).** The fill-in is open-coded at 153820, 153981 and 155411, although `FSLineWinComplete` (155966) exists.
- **search.md 8 (experiments in the deck key).** COUNTED here, 21: `_pab _pab1 _pabb _pabc _pabk _pabt _pabv _pabx _pbc _pce _pck _pcke _pdw0 _pgk _pgm
  _pgs _plf _pwe0 _pwe1 _xab _xpc`. `_plf` has a recorded verdict (finding 10).

## Healthy
- The caches state their soundness argument and ship a verify mode with recorded results.
- `CrossingPassCeiling`, the width probe and the tail skip are exact by construction and say why.
- The `for (d < 16)` clear at 156321 and its comment are a model of how to record a fixed cross-game leak.

## Coverage
- **Read closely:** 145500-146830; `FSLineTail` to ~148130; the cache and last-ply blocks 148280-148653; `FSLineWin` 148728-149990 (mostly with comments
  stripped) and 150895-151270; `FullSearchLineHybrid` 156268-156475, 157100-157200, 157335-157560.
- **Skimmed (outline, greps, short excerpts):** the first half of `EnumerateEarliestWins`; the start of `ReshuffleAvgChoosePlan`; the rest of `FullSearchLineHybrid`.
- **Not reached:** `FSLineWin` 149990-150895 and 151270-152623 (combat, pin fold, wave phase, final stores) beyond greps; the body of
  `FullSearchLine` (153262-155695); 152643-153191; 158700-159111; the part of `SolveWithLookahead` in range.
  The ladder body is the largest unread piece and needs its own reviewer.
- Line numbers marked `~` were read from comment-stripped output and can be off by a few lines.
