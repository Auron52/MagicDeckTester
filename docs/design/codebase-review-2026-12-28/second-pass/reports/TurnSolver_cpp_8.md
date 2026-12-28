# TurnSolver.cpp lines 101763-116300: enumeration walk, plan dedup, breakpoint predicate, wave walker

All line numbers are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named. Read only; nothing was built or run.
**READ** = seen in the code. **COUNTED** = a grep or awk count, stated. **DOC** = a number recorded in the repo. **INFERRED** = my reasoning.

## Shape of the region

14,538 lines, 4,449 of them comment lines (COUNTED, `^\s*//`). Largest blocks:

| Lines | Size | What |
|---|---|---|
| 104073-111957 | 7,885 | `EnumeratePlansCoreOnBoard`: one function holding the walk, scoring, dedup and cast-order expansion |
| 105151-107395 and on to 108171 | about 3,020 | inside it, one lambda (`eval_and_push_body`): filters, credits, payability, scoring, order variants, push |
| 109764-110484 | 721 | inside it, the lambda `plan_signature_legacy` |
| 112805-113932 | 1,128 | `PlanOpensBreakpoint` |
| 114892-115640 | 749 | `BpWaveWalker` |
| 114350-114884 | 535 | breakpoint-wave probe counters and lever readers |
| 102272-102654 | 383 | `PlanSignatureFast` |

## Findings, most valuable first

### TurnSolver_cpp_8-1. Twenty-one Worldfire switches add hand-written cast orders for particular boards: replace with one rule (refactor, high)

- **Evidence (READ).** 107528-108070 (about 540 lines) sit in the per-subset body of the generic enumerator. Ten `std::optional<Plan>`
  variants are built only when the provider's name is "Worldfire" and the board matches a list of card names and counts.
  Example, 107565-107568: `ready == 3 && vents == 2 && bazaars == 1 && song && feat && worldfire`, commented "Seed 30271951 T6".
  Other shapes cite seeds 30237893, 30228122, 30253728 / 30250482, 30257835, 30260743, 30285602, 30177119, 30244703 and 30246272.
- **Rest of the footprint.** 21 `MTG_WF_*_ORDER` readers (43724-43828), four signature builders (43924-43996), two copies of the block
  that calls them (102636-102650 and 110468-110480), a field used only for this (`Plan::wf_skerry_ponder_before_brainstorm`,
  TurnSolver.h:1703, with entries at 128012, 132336 and 134742) and ten copies of the push block (108079-108148). About 750 lines.
- **Why it matters.**
  1. Each shape was added to clear flags from the payment oracle, not to improve play.
     `docs/design/handoff-mana-chain-to-claude-2026-11-17.md:2317-2331` (Tutor-Song) and `:2956-2966` (Skerry) both record
     "byte-identical shipped play" on 5,000 fitted games. I read those two entries only; check the other 19 the same way.
  2. The order is findable only on the listed boards. One more ready land and it is missing at every budget, which is
     what the large-budget rule forbids.
  3. Card names and board shapes belong in the Worldfire provider, not in the engine.
- **Change.** A general cast-order expansion already exists at 111472-111955, with a per-plan opt-in (`rfx_order_plan`, 111615, and
  `loam_order`, 111591). Add a provider hook such as `PlanCastOrderMatters(plan)`, have Worldfire answer yes for plans holding two or
  more of its cantrips, tutors and rituals, and delete the shapes. If the expansion costs too much, put it in a later wave.
- **Size.** Removes about 700 lines and 21 flags. **Play:** may move Worldfire; every other deck is byte-identical, because each shape
  is gated on the provider name. **Risk:** more plans per Worldfire node, so measure work units. **Effort:** M.
- **Tests.** `test/unit/test_worldfire.cpp:335-560` pins several of these variants and must be rewritten against the general rule.
- **Related.** The same list holds about 19 further `MTG_WF_*` payment switches (40 `EnvOn("MTG_WF` readers in the file, COUNTED).
  They are outside this region, but the same question applies.

### TurnSolver_cpp_8-2. The 721-line legacy plan signature can go: the fast builder plus a human suffix covers it (dead-code, high)

- **Evidence (READ).** `plan_signature_legacy` (109764-110484) runs in three cases: human play, `MTG_PLAN_SIG_FAST=0`, and
  `MTG_PLAN_SIG_FAST_VERIFY` (110485-110513). It repeats `PlanSignatureFast` (102272-102654) token by token.
- **COUNTED.** `s_human_play_sig` appears three times in the lambda: the capture, one condition at 109988
  (`rep_sig && !s_human_play_sig`), and the suffix block 110403-110465. Comparing string literals in the two builders, every multi-letter
  literal found only in the legacy one is in that suffix; the rest are one-character separators the fast builder writes as `char`.
- **DOC.** The verifier has compared 14,435,736 signatures with 0 mismatches (`edf-slow-rollout-tail-2026-10-17.md:351`).
- **Cost of keeping it.** The two copies have drifted several times: `test/check_plan_sig_lockstep.py` records two drifts in two days, and
  `analysis-Landfall Elementals.md:264` and `analysis-Vampires.md:225` record others. Each new card pin must be written twice.
- **Change.** Keep the suffix as `AppendHumanPlanSignature(sig, p)`. In human play, return
  `PlanSignatureFast(..., rep_sig && !human)` plus the suffix. Delete the lambda, both flags, the `plansigfast` counters
  (102168-102179), the verify branches in `plan_signature` and `ds_cached_sig`, and the lockstep script.
- **Size.** Removes about 680 lines plus the script. **Play:** byte-identical for autonomous play. In the viewer the key string changes
  (the suffix moves after the order tags) but its equality classes should not.
- **Risk:** low. Before deleting, run the verifier once with human play forced through both builders. **Effort:** S.

### TurnSolver_cpp_8-3. `PlanOpensBreakpoint` rescans the battlefield up to 18 times per plan (inefficiency, high)

- **COUNTED.** 18 `for (... : state.battlefield)` loops and 22 loops over `p.actions` in 112805-113932. Not all run on every call: several
  are gated by a deck bit or by the plan's shape. At least two always run (112835 graveyard-damage source, 113036 Pod count).
- **Repeated pattern (READ).** "Is a watcher on the battlefield, or does this plan cast one?" is written out four times with only the
  parameter changed: 112853-112890, 112900-112915, 112992-113007 and 113011-113026. A fifth form is at 112961-112969.
- **Hot path (READ).** It is called once per plan in loops at 114097, 114981, 119341, 121465, 147166, 150198, 150204 and 150211, always with
  the same `state`. The board half of the answer is the same for every plan in the loop.
- **Change.** Split it: `BpBoardFacts BuildBpBoardFacts(state)` makes one battlefield pass, and
  `PlanOpensBreakpoint(facts, state, plan)` reads it. Keep the present signature as a wrapper for single calls. Replace the four copies
  with one helper taking a member pointer or predicate.
- **Size.** Touches about 300 lines, removes about 120. **Play:** byte-identical. **Risk:** low; a debug check can compare old and new masks.
  **Benefit:** not measured; take a callgrind count on a wide board first. **Effort:** M.

### TurnSolver_cpp_8-4. The breakpoint-wave walker updates shared atomics with its probe off (inefficiency, medium)

- **Evidence (READ).** Most `g_bp_wave_probe` updates are behind `BpWaveProbeOn()`. These are not: 115008 (`nobp_slots`), 115424
  (`nskip_nomemo`), 115430 (`nskip_miss`), 115451 and 115495 (`nskip_slots`), 115456 (`nskip_live`). They run per base plan or per slot,
  and all workers write the same neighbouring counters. The values are printed only under `MTG_BP_WAVE_PROBE` (114481).
- **Same pattern nearby.** In the walk, `dupactfold::g_pushed` (107520) and `selgate::g_refused` (108537) are also unconditional shared atomics.
- **Why it matters.** Shared cache-line writes cost more with more threads. The first review asks why 12 threads do only about 2.5x the work
  of one (performance 10). This is a candidate contributor, **not** a demonstrated cause.
- **Change.** Gate the six on `BpWaveProbeOn()`, or move them to thread-local counters merged at exit, as `workctr` does.
- **Size.** About 10 lines. **Play:** byte-identical. **Risk:** none. **Effort:** S.

### TurnSolver_cpp_8-5. Delete the cross-node length memo `MTG_BP_NSKIP_GLOBAL` (dead-code, medium)

- **Evidence.** Default 0 (114814), and inert under a budget unless a second measurement flag is set (114816).
- **DOC.** `breakpoint-condemnation-status.md:2206`: "Built, verified sound, and it is a DUD on Snow", with 3 slots skipped out of 1.76M
  stillborn. At play settings with the scope lifted, units moved -0.03% (`:3279-3284`). `cache-unit-neutrality-audit.md:300` adds that it
  drifts if turned on. This is a rejected experiment, not a decision waiting for the USER.
- **Remove.** 114769-114868 (modes, key, map, record), 115344-115361 and 115458-115497 in the walker, the `node_key` parameter and
  `m_node_key`, 1257-1260, 3076-3091, 135738, 150176-150178, the `BpLenRecord` calls at 150549 and 150998, the census rows at
  172709-172711 and near 172887, and the snapshot fields at 173939, 174020 and 174300. Also flags `_VERIFY`, `_CAP` and
  `MTG_BP_NSKIP_ATPLAY` (114606), whose only remaining use is this mode, and the mentions in `scripts/lever_sweep.sh:37` and
  `scripts/turn_census.py:204`.
- **Size.** About 220 lines and 4 flags. **Play:** byte-identical at default settings. **Risk:** low. **Effort:** S.
- **Caveat.** The doc says a future attempt should widen the record site. Keep that sentence in the doc; the code is not needed for it.

### TurnSolver_cpp_8-6. Split `EnumeratePlansCoreOnBoard` along the stages it already has (refactor, high)

- **Evidence (COUNTED).** 7,885 lines in one function, with about 3,000 in one lambda capturing everything by reference. The comments mark
  clean stages, so the seams are mostly there:
  1. Candidate facts, 104084-104550: about 30 "is any candidate X" scans.
  2. Groups, auto-equip and human caps, 104551-105080.
  3. Per-subset body: reject filters 105331-105500, mana credits 105529-106300, payability to about 107395, build and order 107399-107500,
     order variants 107522-108070, push 108071-108170.
  4. Bounds and gates, 108173-108580.
  5. Whole-line short-circuits, 108580-108850.
  6. Streamed compaction, 108936-109147, then the walk 109148-109552 and the draw-early variants 109571-109675.
  7. Dedup, 109680-110840.
  8. Provider top-K prunes, 110841-111130. 9. Diagnostics, 111131-111471. 10. Cast-order expansion, 111472-111955.
- **Change.** Do not start with the body. Stages 7 to 10 take a plan vector and return one, so extract them first as
  `DedupPlans`, `ApplyProviderTopK`, `ReportEnumShape` and `ExpandCastOrders` (about 2,270 lines). Then put stage 1's results in an
  `EnumFacts` struct, which is also what Solve's twin needs (8-7). Only then split the body into `RejectSubset`, `CreditSubset` and `BuildPlan`.
- **Play:** byte-identical. **Risk:** stages 7-10 low; the body is hot, so check instruction counts. **Effort:** M for 7-10, L for the rest.
- **New relative to the first review.** Search 7 proposes moving this code to another file. This is the split inside the function, and it can
  be done first, one stage per landing. Do 8-1 and 8-2 before it: they remove about 1,200 lines of it.

### TurnSolver_cpp_8-7. The enumerator and Solve keep hand-synchronised twins (refactor, medium)

- **COUNTED.** 41 lines in 104073-111957 say "lockstep twin", "mirrors Solve", "twin of" or "twin in Solve". The other side is the greedy
  solver around 74000-77300.
- **Clear pair (READ).** The Coin Flip and equip-route short-circuits: 108711-108830 here, 77025-77095 there. Within this function the two
  routes also repeat each other: the land-field reset at 108745-108752 and 108808-108815 is the same eight assignments.
- **Change.** Share the facts, not the walks: one `BuildEnumFacts(state, cands, pool, ...)` for the scans both sides make, and one
  `RejectSubset(facts, sel, site)` for the filters both apply, with the documented differences as named fields of `site`. Start with a
  `ClearPlanLand(Plan&)` helper for the two land resets.
- **Size.** Touches about 1,000 lines over both functions. **Play:** meant to be byte-identical, but some twins differ on purpose (comments
  marked "EnumeratePlans ONLY"), so go one filter at a time. **Risk:** medium. **Effort:** L; the helper alone is S.

### TurnSolver_cpp_8-8. Twelve copies of the push bookkeeping (refactor, low)

- **COUNTED.** `ds_on_push()` is called 12 times in 108060-108170. The eleven order-variant copies follow one pattern: push, `kPlanEmit`, `gefcensus`, `ds_on_push`.
- **Change.** One local `emit(Plan&&)`. If 8-1 lands first, only two calls remain. A missed line in a future copy would leave a plan out
  of the emission count or the streamed compaction.
- **Size.** Removes about 60 lines. **Play:** byte-identical. **Risk:** none. **Effort:** S.

### TurnSolver_cpp_8-9. Comments that state the opposite of the code (docs, medium)

- 114547 says `MTG_BP_WAVE_NSKIP` is "default OFF -> byte-identical"; 114639 reads it with default `true`. The block from 114547 to about 114605
  describes the scoped, `n <= k0` version, and 114611 then says "THE SCOPE IS GONE". The reader has to finish 80 lines to learn the first
  60 are history. Same for the soundness claim that 114619 says "lapsed".
- 114596-114605 presents `MTG_BP_NSKIP_ATPLAY` as lifting NSKIP's scope. That scope no longer exists; the flag now affects only
  `BpNSkipGlobalMode` (114816).
- 101943-101945 says nothing reads `MTG_HUMAN_SAT_LEGACY_ADDER_BAIL` outside `HumanEnumSaturated`. In fact
  `test/play_cap_coverage_check.py:102` sets it, so it cannot be deleted without changing that check.
- **Change.** Rewrite each block as the current contract in 5-10 lines and move the history to `breakpoint-condemnation-status.md`. The region is
  31% comment lines, much of it dated measurement history, so this is worth applying as a rule: contract in code, history in docs.
- **Size.** About 100 lines now. **Play:** none. **Effort:** S.

### TurnSolver_cpp_8-10. Settled "=0 restores the old path" switches in this region (dead-code, medium)

These are default ON, their comments call them exact or byte-identical, and the off side is only an old slower path. COUNTED over
`src test docs scripts tools` by name; none is set by a tier script. The flag and its verifier can go, and the off side too except where noted.

| Flag | Read at | Off side | Verifier to retire with it |
|---|---|---|---|
| `MTG_ENUM_AURA_SORT_SKIP` | 102116, used 107449, 107489 | re-sorts every plan | `_VERIFY`, 102117-102146 |
| `MTG_ENUM_PLAN_RESERVE` | 107417 | grow while pushing | none |
| `MTG_LAND_AURA_PREFOLD` | 108914 | builds every host | `_VERIFY`, 108499-108521 |
| `MTG_RH_MOVED_MEMO` | 110643 | recomputes each time | `_VERIFY`, 110644, 102673-102685 |
| `MTG_RH_MOVED_VIA_CANDS` | 110679 | arranges on the plan's own vector | none |
| `MTG_ENUM_DEDUP_STREAM` | 108968 | keeps all plans until the end; **this path must stay** | `_VERIFY`, 102657-102670, 109111-109133, 110808-110822 |

- **Change.** Retire them in one batch, after the owner confirms each verifier has read zero since the last large card batch.
  For
  `MTG_ENUM_DEDUP_STREAM` and `MTG_LAND_AURA_PREFOLD`, only the flag and verifier go: the unstreamed and unfolded paths still run at run time
  (human play, creature Auras, range hosts; 108915, 108973-108978).
- **Not deletable.** `MTG_LEGACY_BESTOW_SIG` (used by `test/prepay_recheck.py:72` and `test/gt_line_playable.py:131`), and the
  provisional prunes `MTG_PD_QUAKE_TOP_X` and `MTG_PD_PYRO_TOP_K` (110841, 111051), which
  their comments mark PROVISIONAL and tie to USER rulings.
- **Size.** About 150 lines and 11 flags (counting `MTG_ENUM_DEDUP_STREAM_AT`, which can become a constant). **Play:** byte-identical. **Risk:** loses the A/B hatch. **Effort:** S-M.

### TurnSolver_cpp_8-11. Ten exit-time printer objects with the same body (style, low)

- **COUNTED.** Ten `inline Dump g_dump` / `Dumper g_dumper` globals in the region (from `aurasortskip` 102118 to `lodgefold` 103988). Each is a
  namespace, two or more atomics and a destructor that prints under one flag.
- **Change.** One `ExitCounter("label", flag, {names})` type. It also removes the reliance on destructor order at exit.
  Settling 8-2 and 8-10 deletes four of them, so do this last.
- **Size.** Removes about 80 lines. **Play:** none. **Effort:** S.

### TurnSolver_cpp_8-12. Flag readers written three ways (style, low)

- **Evidence (READ).** `MTG_BP_MAXBASE` (113943), `MTG_BP_WAVES` (114254) and `MTG_BP_WAVE_COMPLETE` (114332) parse `getenv` by hand with
  `atoi`. The project rule is `EnvOn` / `EnvInt`. `MTG_BP_WAVE_COMPLETE` is a boolean and should be `EnvOn(..., true)`: today `=on` or `=true`
  reads as **off**, because `atoi` returns 0.
- **Repeated reads.** `MTG_DBG_MULTI` is read into six separate statics (105274, 105320, 105727, 106879, 107387, 108373). One reader will do.
- **Size.** About 40 lines. **Play:** byte-identical for the values used today. **Risk:** `EnvInt`'s handling of an empty value must match. **Effort:** S.

## Healthy, or left alone on purpose

- **`BpWaveWalker`** is long but coherent: one owner of the slots, a clear Next / Report contract, budget stops left to the caller.
- **Name lookups.** The 24 `Lookup(a.card_name)` calls look slow but are not: the `InternedName` overload forwards to `LookupInterned`
  (`src/cards/CardDatabase.h:6809`). The exceptions that pass a string are diagnostics or tutor targets.
- **Card-name comparisons.** Outside the Worldfire block I found only three in the region: 102643 (also Worldfire), 105004 (Boros Charm)
  and 106548 (Surrak and Goreclaw). The last two should become card parameters when next touched.
- **`StableSortByBoolKey`** (101807) and the signature arena are good, well-explained optimisations.

## Coverage

- **Read closely** (code, with comments trimmed): 101763-102654, 107431-108170, 108173-109029, 109764-109850, 110403-110760,
  112805-113100, 113240-113300, 113363-113490, 113943-113969, 114200-115690.
- **Outlined only** (stage comments and block sizes): 104073-105151, 105151-107395, 109030-109763, 110760-111957, 113490-113932.
  The mana-credit and payability code in the per-subset body (105500-107395) is the largest part I did not read line by line.
- **Names only:** 102657-104071 (fold helpers and verifiers), 111994-112802, 115701-116300 (test seams, land signature, dig siblings,
  reanimation axis). I found no uncalled function, but I did not run a caller count on every function, so that is not a clean bill.
- **History:** one `git log -S` query; otherwise verdicts come from comments and `docs/design`.
