# Review: MTG_* flags and per-job levers, names A to K

Snapshot: `build/scratch/review2/tree`. Read-only; nothing was built or run, so "byte-identical" below is reasoning from the code, not a measurement.
Short paths: `TS` = `src/ai/TurnSolver.cpp`, `DP` = `src/ai/DecisionProviders.cpp`, `EF` = `src/ai/EngineFlags.h`, `HA` = `src/ai/HeuristicArm.h`, `AIE` = `src/ai/AIEngine.cpp`.

## The picture in numbers

Counted by a script over `src/**/*.{h,cpp}`.

| | Count |
|---|---|
| Names `MTG_[A-K]*` mentioned in `src/` | 1,720 |
| Names that appear as a quoted literal | 1,649 |
| Booleans whose first `EnvOn` read has default ON | 829 |
| Booleans whose first `EnvOn` read has default OFF | 546 |
| Value-carrying names (`EnvInt` / `env_int` / `getenv`) | 276 (a few overlap with booleans) |
| ON booleans not named in `test/`, `scripts/` (except `attic/`), `tools/` or `.claude/skills/` | 513 |
| OFF booleans, same test | 431 |

For those 944 unreferenced booleans, the reader functions or lines are about 2,650 lines (1,582 ON, 1,063 OFF), and the comment blocks directly above them about 6,800 (4,656 ON, 2,124 OFF).
The branches the flags select are extra. These are upper bounds for the reader part only: many of those comments explain a rule and must stay.

Of the 546 OFF booleans, a keyword pass over names and comments put 221 as diagnostics; the other 325 are experiments, proposals or hatches. I read a comment excerpt for nearly all of the 325, and the code for the ones listed as deletable below unless marked otherwise.
For the 829 ON booleans I read one-line excerpts of 116 whose comment mentions a defect or rule. The rest are only counted.

**How to use this.** Do findings 1 to 3 first: they correct wrong information. Then delete one batch per commit. Removing a slot from `HA` touches 24 of 30 engine files' dependencies (first review, providers 7), so group slot removals into few commits, and do not land them while a generation is frozen on `HEAD:src`.

---

## flags_a-1. Six executor levers have no reader since the "one applier" change (delete)

**Theme: dead code. Value: high.**

These reader functions are defined and never called. I searched `src test tools` for each name as a whole word: the definition is the only hit.

| Flag | Reader | Default |
|---|---|---|
| `MTG_EXEC_FAILED_CAST_NO_RESOLVE` | `AIE:596` `ExecFailedCastNoResolve` | OFF |
| `MTG_BP_RESOLVE_LAND` | `AIE:774` `BpResolveLandEnabled` | ON |
| `MTG_EXEC_SITE8_CONT_INLINE` | `EF:221` `ExecSite8ContInlineOn` | ON |
| `MTG_DRAW_HELD_DROP_REPLAY` | `EF:1429` `DrawHeldDropReplayOn` | ON |
| `MTG_EXEC_PUT_DEFERRED` | `EF:2399` `ExecPutDeferredEnabled` | ON |
| `MTG_EXEC_CLEAN_BP_DEFERRED` | `EF:3293` `ExecCleanBpDeferredOn` | ON |

`git log -S` on `AIEngine.cpp` for four of them (failed-cast, put-deferred, clean-bp, held-drop) ends at `1d53c873c`, 2026-12-23, "One applier: the real game applies plans through the search's applier". I did not trace the other two.

Three more readers outside A-K have the same symptom, for the N-Z reviewer: `M2FixpointMode` (`EF:1992`), `M2FixpointCap` (`EF:2001`), `ChooserOn` (`AIE:2442`, `MTG_SEARCH_BLIND_CHOOSER`). `M2_FIXPOINT` is also read by another route (`DecisionProviders.h:7618`), so only the function is dead there.

**Why it matters.** Five of the six are also per-job slots (`BP_RESOLVE_LAND` is environment-only). A manifest that sets one is accepted and plays the baseline, so an A/B compares a build with itself. This is the first review's item 6, with five new names.
The unit test `test/unit/test_dragonstorm_ritual_order.cpp:98` still sets `EXEC_FAILED_CAST_NO_RESOLVE`, and its header (line 18) says the lever matters. That arm now does nothing.
Comments still promise behaviour through these flags: `DP:19353`, `AIE:5978`, `docs/design/executor-ritual-payable-order.md`.

**Change.** Delete the six readers and their comments, the five slots and names in `HA`, and the slot use in the unit test; correct the two comments. The held land drop itself is not lost: the second-pass request at `AIE:6638-6648` now handles it.
Before deleting, check once that the behaviour each ON flag protected is covered by the shared applier (their comments name the games: Hinata s12111487 gi 486, stompy2hg gi797, hinata d3 s3003 gi111).

**Lines:** about 100-130. **Play:** byte-identical. **Risk:** low. **Effort:** S (M with the game checks).
**Guard:** a script that fails when an `EnvOn` reader function has no caller would have caught this. Mine was about 15 lines.

## flags_a-2. A script and a skill that use deleted flags

**Theme: tests-tooling / docs. Value: high.**

I compared the names used outside `src/` with the literals in `src/`: 59 have no literal in `src/`. Most are legitimately shell- or CMake-only (`MTG_BIN`, `MTG_HEAVY_*`, `MTG_ALLOW_UNTESTED_DECK`). These are not:

| Where | Flag | Effect today |
|---|---|---|
| `test/discard_pick_bound.sh:30` | `MTG_DISCARD_PICK` | Runs smoke and regression for th, hinata and dragonstorm three times (`first`, `last`, `keeper`). No code reads the flag, so all three arms are the same play and the "bound" is always zero |
| `.claude/skills/analyze-deck.md:834`, `scripts/rollout_divergence_digest.py` (95 lines) | `MTG_DIVERGENCE_LOG` | Step 1 of a documented loop tells the agent to set it. `AIE:6545` says it was deleted 2026-09-30, so no log is ever written |
| `scripts/wall_probe.sh:56-84`, `gen_canon_gate.py`, `gen_soundrecipe_gate.py`, `gen_tight_gate.py`, `gen_ef_gate.py`, `units_probe.sh` | `MTG_BP_CANON_CONT`, `_CANON_REC`, `_CANON_RECROOT`, `_CANON_ROLLOUT`, `MTG_BP_NO_GREEDY_CONT` | Arms that differ only in these names are now duplicates (for example `noderoot` and `screcipe` in `wall_probe.sh`) |
| `test/fd_overnight_ab.sh`, `test/fd_quick_ab.sh`, `test/ab_overnight.sh` | `MTG_FULL_DEPTH` | The variable is a no-op. `ab_overnight.sh` still compares something real, because its other arm sets `MTG_LEGACY_SEARCH=1` |
| `scripts/bp_open/lock3.sh`, `make_ab.py`; `scripts/dig_choice_ab/*`; `scripts/lever_sweep.sh` | `MTG_BP_WAVE_NEW_LAST`, `MTG_DIG_DEFER_MAIN2`, `MTG_DIG_TWIN_LAST`, `MTG_BP_ARM_NEW` | Finished experiments naming deleted levers |

**Change.** Delete `discard_pick_bound.sh` (71 lines) and the digest script with the skill's loop; drop the stale token from the three full-depth scripts, or delete them; move the finished probe scripts to `scripts/attic/` or delete them.
The unit-test mentions of deleted flags are fine: they assert the slot is gone, or are comments.

**Lines:** 170 certain, 500-900 with the probe scripts. **Play:** none. **Risk:** none. **Effort:** S.

## flags_a-3. Stale flag names in source comments

**Theme: docs. Value: medium.**

71 names occur in `src/` only in comments, macros or as prefixes. About 15 are real macros or prefixes; most of the rest are deleted flags. The misleading ones describe the present:

- `src/ai/AIEngine.h:430`, `TurnSolver.h:1040, 2430, 5272`: full-depth search "env-gated by `MTG_FULL_DEPTH`", "experimental". It is the default (`AIE:580`).
- `DP` cites `docs/design/analysis-AccomplishedAlchemist.md` (for example near 69600). The file is `analysis-Accomplished Alchemist.md`, so the pointer fails.
- `TS:40995` explains `MTG_BP_SITE3_DEFER` through `MTG_BP_NO_GREEDY_CONT`, which no longer exists.

Others to check the same way: `BP_WAVE`, `BP_KEY_WIDE`, `CANON_TUTOR_DISCARD`, `CONDEMN_TRACE`, `CONT_DIFF`, `ESC_BEAM`, `ESC_FIT_REACH`, `ESC_PREDICT_STATS`, `KEEP_CHECKPOINT_SEC`, `KEEP_CONTINUOUS`, `KEEP_R_FLOOR`, `KE_ORDER_FULL`, `KE_TUTOR_ALL`, `KE_TUTOR_ONE`.

**Change.** Correct these, and add a check that every `MTG_*` name in a `src/` comment is a live literal or is marked "deleted". **Play:** none. **Effort:** S.

## flags_a-4. Accomplished Alchemist: the first cast order and its nine flags are superseded

**Theme: dead code. Value: high.**

The USER adopted `MTG_AA_CAST_ORDER_V2` on 2026-11-19 (`DP:69667`, default ON). Its comment says it "Overrides MTG_AA_CAST_ORDER and the generic arms while on", and every rank function returns on V2 first (`DP:69892`, `:69917`, `:69958`).
The first review named the old switch as a candidate; this is the full family, all default OFF:

`MTG_AA_CAST_ORDER`, `_AURAS_FIRST`, `_WEATHER_LAST`, `_WISH_AFTER_LIFE`, `_LIFE_FIRST`, `_WISH_LATE`, `MTG_AA_GENERIC_WEATHER_LAST`, `_WEATHER_ONLY_LAST`, `_WEATHER_FLEX`.

**Change.** Delete the nine readers (`DP:69613-69665`), the 32-arm position table (`DP:69726` onwards, `AaCastOrderPositions`, `AaCastOrderArm`), the non-V2 branches in the two rank functions, and nine slots. Simplify `AaWeatherFlexActive` and `CastOrderTotalByName` to V2. Keep V2's own `=0`, or delete it in the same step. Keep `AaCastOrderSlot`, which V2 uses. `test/unit/test_accomplished_alchemist.cpp` names the old order and needs trimming.

**Lines:** roughly 200, plus tests. **Play:** byte-identical. **Risk:** low. **Effort:** S-M.

## flags_a-5. Rejected experiments whose own comment records the verdict

**Theme: dead code. Value: high.**

All default OFF. "Ext" = named in test/, scripts/, tools/ or skills. CLAUDE.md says an agent's own dead lever is deleted. Move the one-paragraph verdict to the deck's design doc if it is not already there.

| Flag | Where | Recorded verdict | Ext | Lines, rough |
|---|---|---|---|---|
| `AL_FETCH_ATK` | `DP:13298` | "MEASURED REJECTION", worse on every salt | no | 30 |
| `AL_PHASE_ROOT` | `DP:13816` | "MEASURED AND REJECTED"; 82 worse, 2 faster | no | 12 |
| `AL_RED_ENABLER` | `DP:13732` | "MEASURED INERT", digit-identical on 4 salts | no | 20 |
| `AL_BP_CONDEMN` | `DP:13804` | inert (already in the first review) | no | 15 |
| `BP_VARIANT_FIRST` | `TS:7018` | "REJECTED 2026-09-17: melira +0.36" | no | 10 |
| `CONDEMN_TRANCHE` | `TS:147992` | worse 3:1, one win became a loss. Takes `TRANCHE_VACSKIP` with it | no | 60+ |
| `DIG_DRAWN_LAND_D0` | `AIE:7059` | "MEASURED WORSE", +54 / +39 over 60,000 games | no | 30 |
| `EDF_LIB_ROUTE` | `DP:56654` | "MEASURED NEGATIVE, TWICE". Keep `EDF_LIB_ROUTE_COMBO_OFF`, which is live | no | 40, mostly comment |
| `EDF_VAL_RAMP`, `EDF_VAL_FROM_TURN` | `DP:75234`, `:75255` | ramp half rejected; the second is its instrument | `test/edf_valtb_ab.sh` | 50 |
| `EQUIP_DRAW_BP_DEFER` | `TS:40989` | "MEASURED AND REFUTED (2026-08-20), kept as the record rather than deleted" | no | 35 |
| `EQUIP_POWER_FIRST` | `TS:33648` | proved to drop lines at any budget; "Keep this OFF" | no | 60 |
| `FORCED_EARLY_LAND`, `FORCED_EARLY_LAND_TURNS` | `TS:129672`, `DP:19816` | hook "WITHDRAWN", +1.87% rollout calls. The virtual hook goes too (`DecisionProvider.h:3429`) | no | 70 |
| `FREE_CAST_WATCHER_CARVE` | `TS:33921` | "going to STAY off", 2^k cost | no | 20 |
| `GOBLIN_CUT_WIDTH` | `DP:25282` | "MEASURED AND REJECTED", d0 -95 became +37 | no | 40 |
| `ID_HINT_STATIC_TIE` | `TS:150321` | "MEASURED USELESS ... Kept to record that" | no | 12 only, see note |
| `DECISION_PRICED_GATE` | `DecisionWorkMeter.h:79` | "it bought nothing", cost a turn in one game | no | 30; also `ValueArm.h:158`, `BatchRunner.cpp:944` |
| `COIN_COMBO_VALUE` | `DP:36038` | "doubled its wall cost" | no | 20 + body at `DP:36052` |
| `CB_BROWBEAT_M2_RESTRICT` | `DP:3493` | "MEASURED NOT AN IDENTITY", net +9 and +22 turns | `test_creature_burn_browbeat_m2.cpp` | 110 + test |
| `IRENCRAG_PAYOFF`, `IRENCRAG_FINISHER` | `EF:2257-2258` | rules 1 and 2, measured worse; USER 2026-09-01 "we'll go with your rule" (rule 3) | no | 15 + branches; `IrencragRule()` becomes a boolean |

Notes:
- `ID_HINT_STATIC_TIE`: delete only the flag. The `idh_tie` / `idh_pending` machinery is also set by the live stable-root rule (`TS:150323, 150430`).
- `EDF_WISH_CAST_GATE` (`DP:75352`) is "NOT ADOPTED", but asks to be measured again once the deck has a value leaf. Delete it or list it as deferred work.
- `ETB_TAP_YIELD` (`SpellEffects.h:52774`) looks similar but is **not** a rejection. Its comment calls the result inconclusive and asks for a re-run.

**Total:** roughly 700 lines, 22 flags (plus `TRANCHE_VACSKIP`). **Play:** byte-identical at defaults. **Risk:** low; branch bodies need reading, since the counts are estimates from reader, comment and visible branch. **Effort:** M, in 4 commits: Anti-Lifegain; Eldrazi and Equipment; Goblins, Irencrag, Coin Flip and Creature Burn; core search.

## flags_a-6. Hinata: leave-one-out arms of a settled order

**Theme: dead code. Value: medium.**

`HINATA_FIND_LATE` (`DP:20102`), `HINATA_PAY_TIE` (`:20108`), `HINATA_GAMBLE_LATE` (`:20128`) and `HINATA_DORK_TIE` (`:20137`) were built to find which part of the August order cost turns. The order was then settled by the USER on 2026-10-14 and is default ON (`DP:20064`). They have one or two call sites each (`DP:20156, 20200, 20226, 20233, 20329`). Only `DORK_TIE` is named in a test (`test_hinata_cast_order.cpp`).

**Change.** Delete all four, with slots: about 60 lines. **Play:** byte-identical. **Effort:** S.
**Do not delete** `HINATA_PP_STRICT` (kept so the USER can judge the Ponder / Preordain tie-break), nor the proposals in finding 9.

## flags_a-7. Old escalation research paths

**Theme: dead code / refactor. Value: medium.**

`TS:156297-156306` resolves two routes to one single-pass escalation: the shipped per-deck one (`eff_single_deck`), and an environment research one (`MTG_ESC_SINGLE` + `_PREDICT` + `_CLIMB` + `_R` + `_OFFSET` + `_BOUND` + `_WARM`). Beside them sit `MTG_ESC_PREDICT`, `MTG_ESC_PREDICT_WARM` and `MTG_ESC_JUMP`.
`docs/design/escalation-interior-reuse.md:31` says the blind jump predictor overshoots. The only scripts naming `ESC_JUMP`, `ESC_SINGLE`, `_PREDICT` and `_CLIMB` are in `scripts/attic/`, and several of those also set flags that no longer exist (`MTG_ESC_SINGLE_ABS`, `MTG_ESC_SINGLE_FALLBACK`, `MTG_ESC_BEAM`).

**Change.** Delete the environment route so `eff_single == eff_single_deck`; delete `ESC_JUMP` (`TS:153577`, `:155545`) and the K-predictor block (from `TS:157142`). Keep `ESC_SINGLE_AT_COMMITTED`, `_RESERVE` and `_FIT`: they are fallbacks for live sidecar and per-job settings (`TS:156414-156427`).
**Lines:** I estimate 150-300; I did not read the whole block. **Play:** byte-identical at defaults. **Risk:** medium, because the code is shared with the shipped path. **Effort:** M.

**Same area, check first:** `FIT_GATE_LADDER`, `FIT_GATE_LADDER_REM` and `FIT_CLIMB_CACHE` (`TS:142952`, `:156798`). They are labelled prototypes. `git grep '"fit_gate"' -- 'decks/*.value.json'` on the `shrines-rb` worktree finds no deck that sets `value_play.fit_gate`, so they look unused in play. Read their design notes, then delete them or record why they stay.

## flags_a-8. Settled ON: remove the off side of bug fixes

**Theme: dead code. Value: high in volume; do it in batches.**

513 of 829 ON flags are named nowhere in tests, scripts, tools or skills, so deleting the `=0` side needs no fixture change. The safest are those whose comment says `=0` restores a defect or the pre-fix code. Nobody should play that side again, and it is untested.
I took these from comment excerpts and counted readers. I did not read each off branch.

Batch A, payment and rules:
`FB_TAP` (`EF:2059`), `FB_SBA` (`TS:99766`), `FILTER_FEED_STRICT` (`SpellEffects.h:43012`), `FILTER_AURA_FREE_PIP` (`ManaPayment.cpp:2769`), `DOMAIN_WIDEN` (`:8955`), `COLOR_EXACT_FILTER_AURA` (`:9112`), `CREATURE_FLOAT_LATER_COLOR` (`:1994`), `CREATURE_ONLY_FIRST` (`:393`), `ENERGY_REFUND` (`SpellEffects.cpp:8134`; also read at `ManaPayment.cpp:3943`), `ETB_COLOR_LOCK` (`SpellEffects.h:16582`), `DRAW_GUARD_SELFTAP` (`:44490`), `COLOSS_RESPOND` (`:11170`), `HOLD_C_FOR_PIPS` (`:60177`, three sites), `GARTH_ORDERED` (`EF:2423`), `CHECKLINE_ETB_UNTAP` (`TS:171857`).

Batch B, breakpoints:
`BP_DERIVE_ISOLATE` (`TS:140903`, two sites), `BP_DIG_AXIS_FANOUT` (`:113991`), `BP_DIG_HEUR_GATE` (`:114021`), `BP_DIG_SELF_SOURCE` (`:114045`), `BP_WATCHER_SELF_PUT` (`:113482`), `BP_CONDEMN_ORDER_AWARE` (`:7068`, called unsound when off), `BP_CAST_SUBTYPE` (`EF:2799`), `BP_RECORD_VIAL` (`EF:2623`), `BP_RESUME_LOCKSTEP` (`EF:2781`), `HELD_FETCH_CRACK_FIRST` (`TS:111997`).

Batch C, one deck or archetype each:
`AURA_FUNDS_AURA` (`TS:106523`), `EQUIP_TOKEN_HOST` (`:56475`), `EQUIP_INERT_FOLD_GREEDY` (`:47237`), `EQUIP_ROUTE_CUT_TOPMAIN` (`:34121`), `EQUIP_ROUTE_LAND_DEFER` (`:34088`), `ET_CHAIN_DISCARD` (`DP:10043`), `ET_MASTERY_BEFORE_NEXUS` (`DP:9942`), `ET_ROLLOUT_LAND_RANKER` (`TS:101079`), `EDF_DRAW_SINK_HONEST` (`SpellEffects.h:44326`), `EDF_SEQ_ETB` (`EF:2132`), `GOBLIN_SKIRK_SELFSAC` (`DP:24731`), `ANGELS_REPLACE_GIADA_TAP` (`DP:42240`), `AA_ROUTE_APPLY_PROVEN` (`DP:72307`), `BLOODSUN_NO_FAILED_GRIM_BP` (`BloodSunFailedGrim.h:10`), `HINATA_SRC_TIEBREAK` (`DP:20915`), `HEROISM_FRESH_HOLD` (`SpellEffects.h:55935`), `HEROISM_MAGNET_TRAIT` (`:59205`).

`ET_MASTERY_BEFORE_NEXUS` and `ANGELS_REPLACE_GIADA_TAP` are adopted ordering preferences rather than bug fixes. Removing their off side is just as safe, but confirm nobody plans to compare them again.

That is 42 flags. **Lines:** at 6-15 each for reader, slot, name and off branch, about 300-600.
**Play:** byte-identical at defaults. **Risk:** low per flag. Check two things: whether a saved reference relies on the old side (search `references/` and the viewer's legacy options), and whether any `docs/design` item still asks for the paired A/B. **Effort:** S per flag, M per batch.

**Do not sweep the other ~470 by script.** Many off sides are the pairing arm for a USER-owned policy, or the plain path that a `_VERIFY` instrument compares against.

## flags_a-9. Default OFF but waiting for the USER: do not delete

**Theme: docs. Value: high as a guard, and as a list to clear.**

These read like dead experiments, but the comment or design doc says the decision is the USER's. One sitting on this list would release the losing side of each.

| Area | Flags | Note |
|---|---|---|
| Accomplished Alchemist | `AA_HARB_ALCH_DEFAULT`, `AA_WISH_BLUE`, `AA_WISH_TRUFFLE`, `AA_DISCARD_STAFF_FIRST`, `AA_ROUTE_BASE_ONLY`, `AA_ROUTE_BASE_ONLY_PLAYOUT` | "PROPOSED" |
| Critter Lifegain | `CRITTER_HELIOD_FIRST` | d0 20 faster / 0 slower; agent recommends ON (`cast-order-review-2026-10-14.md:239`) |
| Bruna | `BRUNA_ORDER` | recommendation "keep generic"; no ruling recorded (same doc, line 492) |
| Angels, Auras | `ANGELS_GIADA_FIRST`, `ANGELS_GIADA_SEARCH`, `AURAS_ORDER_SEARCH` (Q19) | |
| Burn | `BURN_VOLLEY_KEEP1`, `_KEEP2`, `_KEEP_FLOOR`, `_NOLAND_LATE`, `BURN_M2_NARROW` | one table in `burn-discard-policy-proposal.md` |
| Blood Sun | `BLOODSUN_GRIM_PRUNE`, `_GRIM_REV_GATE` and arms, `_GRIM_V2*`, `_GRIM_LAND_DROP`, `_GRIM_LAND_BOARD`, `_GRIM_TW_ANY`, `_EXPLORATION_ANYLIFE` | about 18 flags for one question; the largest single cleanup once ruled |
| Cyclone | `CYCLONE_CAST_ORDER`, `_PUTBACK_RULE`, `_PUTBACK_SINGLE`, `_PONDER_KEEPSHUFFLE`, `_PONDER_FIRST_T2*`, `_LTP_ULAMOG`, `_LTP_SONG`, `_KEEP_AMEND`, `_KEEP_MYRIAD`, `_CANTRIP_SITUATIONAL` | |
| Cyclone, measured worse | `CYCLONE_PUTBACK_USABLE` | "NOT adopted" but "the user may veto"; recommend deleting after one confirmation |
| Donate | `DONATE_PUTBACK_BUCKETS` | the doc says approved in principle, pending a non-clairvoyant test. The first review's README calls Donate's buckets superseded: reconcile the two first |
| Elves | `ELVES_ORDER_VIS_FIRST`, `ELVES_ORDER_XROADS_LATE` | variants of the USER's list |
| Equipment | `EQUIP_DS_SWING_FIRST` with `EQUIP_DS_GATE_CASTS` | a correctness fix is held behind this ruling (`kitty-one-host-rootcause.md:302`); most worth asking |
| Galadriel | `GALADRIEL_SCRY_AMEND`, `_PAIR`, `_SOL_MANA`, `_UNTAPPED`, `_NONEED`, `_CRACKLE_HELD` | |
| Hinata | `HINATA_SPASM_LATE`, `_GAMBLE_PAST_DORK`, `_DORK_THEN_GAMBLE`, `_DORK_BEFORE_GAMBLE`, `_PP_SEARCHED`, `_PP_STRICT`, `_HOLD_NEEDS_HINATA`, `_ALL_MAIN2` | |
| Search or shared | `ENUM_CHARGE` (open for Hydras), `EMIT_PRUNE` ("USER CALL", performance-neutral), `EF_SCALAR_REFUND`, `EVAL_COMBAT_TOKEN_SELF`, `FOLD_LAND_ORDER`, `BP_NEW_ONLY_DEMOTE`, `ATTACK_LORD_CAST`, `DONATE_M2_ON_DAMAGE`, `CCO_NONCREATURE_POOL` (withdrawn at the USER's direction) | |

`FUNGUS_DEVOUR_LANDMARKS` stays OFF until a quality A/B: CLAUDE.md names it. I did not check whether a later message already answered any of these.

## flags_a-10. Hatches that restore a known defect (delete)

**Theme: dead code. Value: medium.**

Default OFF, and turning them on brings back code the comment calls wrong.

| Flag | Where | Why it can go |
|---|---|---|
| `EDF_ETB_CREDIT` | `TS:55264` | "it is unsound ... must never be default-on". Also calls `getenv` at every emission of an ETB-untap creature, with no cached static |
| `BP_KEY_SNAPSHOT_NONE` | `TS:164570` | "MEASUREMENT ONLY, DELIBERATELY UNSOUND"; its result is written above it |
| `COMBO_OFF_STANDALONE` | `TS:162914` | restores the old one-candidate rule |
| `COLOR_BLIND_TIEBREAK` | `TS:130527` | restores the old land tie-break |
| `FLOW_PRUNE_MEMO_GATED` | `SpellEffects.cpp:5462` | restores a switched-off infeasibility check, for a comparison already made |
| `HUMAN_CONCRETE_TAPAHEAD` | `SpellEffects.h:53807` | "turns the losing half back on"; costs two references. The `TapAhead` site argument then goes too |

**Keep:** `FOLD_LEGACY_SRC_COND` (`TS:26631`), which proves `MTG_FOLD_VERIFY` is not vacuous; `HUMAN_SAT_LEGACY_ADDER_BAIL` (`TS:101947`), used by `test/play_cap_coverage_check.py`; `HUMAN_AUTOCASH`, documented in `tools/play/DECISIONS.md`.

**Lines:** 80-120 plus comments. **Play:** byte-identical at defaults. **Effort:** S.

## flags_a-11. Unadopted levers with no clear verdict: decide once, then delete

**Theme: dead code. Value: medium.**

Default OFF, named in no test or live script unless noted. The comment gives no final verdict, or the verdict is only in a doc. Each needs a few minutes with its doc.

- **Breakpoint node family:** `BP_NODE_D56` (`TS:36354`), `BP_NODE_KEEPWAVE`, `BP_NODE_KEEPWAVE3` (`:36397`), `BP_NODE_D0ONLY` (`:84707`), `BP_PARTITION_CANTRIP` (`:36283`), `BP_PREFIX_PREPAY` (`:84747`). `greedy-continuation-deletion-route.md:282` reports `D56` as "much WORSE", and `bp-node-partition.md:1037` calls the one arm that is not worse inert. `D56` and `D0ONLY` are still named in `scripts/gen_stage1_gate.py`, `stage1_census.sh` and `wall_probe.sh`.
- **Continuation ordering:** `BP_CANDS_ORDER` (`TS:6985`), `BP_ENUM_CANON` (`:7044`), `BP_NESTED_CANON_PLAYOUT` (`:7030`; its comment says an unscoped form stalled a smoke batch), `BP_CLASSIFY` (`:7656`; one doc records 30 searched games slower, another a small gain), `BP_W4` (`:35234`).
- **Equipment:** `EQUIP_DRAW_BP_INLINE` (`TS:44204`), `EQUIP_ROUTE_CHAIN`, `EQUIP_ROUTE_PAYLOAD` (`DP:61761`, `:61511`, "measuring"), `FREE_CAST_HOLD_LINE` (`TS:33941`, "measuring"), `EQUIP_PAY_GUARD`, `EQUIP_LOG_TRUTH` (`EF:3066`, `:3082`; described as fixes, so adopt or delete), `KE_PARK` (`TS:8277`; the Kitty analysis says the loop is right but rarely gets a turn), `KE_GROUP_CAP` (`DP:55577`; a breadth cap, which the USER's "no widths" preference argues against).
- **Equip route gate:** `EQUIP_ROUTE_TOPMAIN` (`DP:62731`). CLAUDE.md uses it as the example of the wrong shape, but also says a staged version might be worth trying. Delete the gate and leave the idea in the doc. `test_fungus_revision.cpp` names it.
- **Payment:** `FLOW_ORDER` with `FLOW_SCARCITY` (`SpellEffects.h:70079`; `snow-payment-solver-cost.md:402` says it "stays refuted" for Snow, but other docs treat it as open), `COLOR_SEQ` (`ManaPayment.cpp:8845`), `COLOR_RESERVE` (`TS:25506`; the whole of `ColorCriticalReserve` returns empty without it).
- **Dominance prune:** `DOM_PRUNE` (`TS:140625`). Its own comment says it has no validity argument and can delete a reachable win, which conflicts with the completeness rule. Keep `DOM_CENSUS` only if someone uses it.
- **Other:** `DOUBT_MAIN2` (`TS:45601`; regresses as measured, but implements a USER placement rule, so ask), `CANTRIP_FIRST` with `NO_CANTRIP_FIRST` (`TS:43484`), `CANTRIP_ORDER` (`:44028`), `CONSTANT_ALPHA_RELAXED` (`:153564`; the sidecar key is live, only the variable is in question), `FD_ALWAYS_RESEARCH` (`AIE:6301`), `FUNGUS_M2_ROOT` (`DP:65754`), `DONATE_BP_ENUM_32K`, `DONATE_SOLVE_MEMO_64K`.

**Change.** Give each a line "ADOPT / DELETE / ASK" in one table, then delete in family commits. **Lines:** perhaps 600-1,000; not measured. **Play:** byte-identical at defaults for deletions. **Effort:** M.

## flags_a-12. Diagnostics: keep the frameworks, drop the one-incident traces

**Theme: dead code. Value: low-medium.**

159 A-K booleans have a diagnostic name (`TRACE`, `CENSUS`, `STATS`, `PROBE`, `DIAG`, `AUDIT` and so on); 141 are named in no test, live script or skill. A further 50 end in `_VERIFY`, 46 of them unreferenced.

- **Keep** the `_VERIFY` flags whose fold is default ON. They are the only way to re-check a sound collapse. Better still, run a few from one script: 46 checkers that nothing runs give no protection.
- **Keep** the general censuses (`BRANCH_STATS`, `ENUM_STATS`, `BP_USE_CENSUS`, `FOLD_REFUSE_CENSUS` and similar). CLAUDE.md relies on a readable census.
- **Candidates**, each named after one investigation: `DBG_JUMBO_OG` (`DP:39847`), `DBG_SEQ` (`TS:15402`), `DBG_MULTI` (`TS:96007`), `DBG_ORDER_PROBE` (`TS:111898`), `BLOODSUN_PAY_EXACT_CITY_DIAG` (`ManaPayment.cpp:12459`), `BLOODSUN_WIDE_DIAG` (`TS:160529`), `BLOODSUN_X_DIAG` (`TS:52071`), `DIAG_PB_T1_ORDER` (`DP:52147`), `DIAG_SELESNYA_SHED` (`DP:73165`), `GORGER_TRACE`, `KOB_TIMING` (`TS:99924`), `BP5_TRACE`, `BLIND_TRACE`, `GALADRIEL_LAND_TIMING`.

I classified these by name and did not read their bodies. **Lines:** maybe 100-250 for the 14. **Play:** none. **Effort:** S.

## flags_a-13. Value knobs: many are constants

**Theme: refactor. Value: low-medium.**

Of the 276 value-carrying names:

- **Live settings, keep:** batch and generator controls (`BATCH_*`, `KEEP_*`, `EQUIV_*`, `JOURNAL_BACKUP_S`), memory limits (`*_CACHE_MB`, `*_CAP`), and `DECISION_WORK_X`, which `scripts/mullgen.sh:709` sets.
- **Fitted constants:** about 17 `GOBLIN_*` numbers (`DP:23724-25751`: `PILEDRIVER_PER`, `_DELAY`, `_CROWD`, `SKIRK_CAP`, `_RATE`, `_FODDER`, `DISC_T1`, `DISC_STEP`, `LACKEY_REPEAT_PCT` and so on), `GODS_LOAM_SINGLE`, `GODS_MAGUS_VALUE`, `GODS_KERANOS_FACE`, `AL_SWORDS_RANK`, `ET_*_CAP_M`, `COIN_GEYSER_MIN_DRAW*`. Turn each into a named constant once nobody plans another sweep: about 2-3 lines saved each, and fewer hidden ways to change play.
- **Default 0 means off, so really experiments:** `GOBLIN_PLAN_AWARE`, `GOBLIN_IMPULSE_PER`, `GOBLIN_DOMINATED_BURN`, `FETCH_FAN_CAP`, `BP_CONDEMN_ACTIVATION`, `BP_CONDEMN_DROP_MODE`, `BP_NSKIP_GLOBAL`, `BP_W0_FSW`. `FETCH_FAN_CAP` is also a width cap. Treat them like finding 11.

**Play:** byte-identical if the default is baked in. **Effort:** S-M.

## flags_a-14. A lifecycle rule that would stop the growth

**Theme: tests-tooling. Value: medium.**

At least five OFF levers are kept on purpose as a note ("kept as the record rather than deleted", "Kept to record that", "Kept as an instrument only"). That is how a rejected idea becomes permanent code. The design doc already holds the measurement.

**Change.** One script, run in smoke or in the landing step, that reports:
1. an `EnvOn` / `EnvInt` reader function with no caller (would have caught finding 1);
2. an `HA` slot with no use outside `HA`. My line-based version gave false positives for slots passed through helpers (the `MAZE_*` and `CYCLONE_CO_*` groups), so match the whole file, not the line;
3. a flag named in `test/`, `scripts/`, `tools/` or skills with no literal in `src/`, minus an allow-list (finding 2);
4. a default-OFF flag whose comment contains REJECTED, REFUTED, WITHDRAWN or NOT ADOPTED.

About 100 lines of Python. **Play:** none. **Effort:** S.

---

## Suggested order

| Step | Findings | Lines, rough | Needs the USER? |
|---|---|---|---|
| 1 | 1, 2, 3, 14 | 300-1,000 | no |
| 2 | 4, 6, 10 | 350 | no |
| 3 | 5, in four commits | 700 | no |
| 4 | 8, batches A to C | 300-600 | no |
| 5 | 9: put the list to the USER, then delete the losing sides | large | yes |
| 6 | 7, 11, 12, 13 | 900-1,700 | a few items |

Checks per batch: grep `test/ scripts/ tools/ docs/design` for each name; confirm a manifest that names a removed slot throws; smoke byte-identical; build the unit tests that named the flag (smoke does not compile them).

## Checked and found healthy

- The `EnvOn` rule (`=0` always means off) holds for the reads I saw. I found no new case beyond `MTG_HUMAN_PLAY` from the first review.
- `heuristic_defaults.env` has three live lines, already covered by the first review (providers 11).
- The `EDF_CO_ROOT` / `EDF_CO_LOOK` and `OPP_SPAWN_NEEDS_LAND` double reads are deliberate three-state reads.

## Coverage

- **The snapshot has no `decks/` or `references/` directory**, so usage counts exclude them. Grep both for a flag's name before deleting it. A `git grep` of `decks/*.json` on the `shrines-rb` worktree found one file naming an A-K flag: `decks/Landfall/Landfall.value.json`.
- **Read closely:** `EnvFlags.h`, `heuristic_defaults.env`, `HA` lines 1-140, about ten regions of `EF`, and the code around roughly 60 flags in `TS`, `DP`, `AIE`, `ManaPayment.cpp` and `SpellEffects.h`.
- **Skimmed (comment excerpts):** nearly all 325 non-diagnostic OFF booleans, and 116 of the 829 ON booleans.
- **Counted only:** the other ~710 ON booleans, the diagnostics' bodies, most of the 276 value knobs, and the long slot descriptions in the rest of `HA`.
- **Not reached:** which ON flags are paired with a `_VERIFY` instrument; `ValueArm.h` fields; the `KEEP_*` analyzer simulation modes (`KEEP_SIM_*`, `KEEP_SYNTH_*`, `KEEP_BENCH_*`, `KEEP_REPLAY_*`), which look like a sizeable group of finished studies in `ExhaustiveKeep.cpp` and deserve their own pass.
- Line counts are estimates unless stated. No deletion was compiled.
