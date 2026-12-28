# Style and documentation: style guide, clean-up order, documentation actions

For the repository owner. This is advice for later; nothing was changed, built or run.

**Names used.** `TS` = `src/ai/TurnSolver.cpp`, `TSH` = `TurnSolver.h`, `DP` = `src/ai/DecisionProviders.cpp`, `DPH` = `DecisionProviders.h`, `EF` = `src/ai/EngineFlags.h`, `SE` = `src/core/SpellEffects.h`, `HA` = `src/ai/HeuristicArm.h`, `AIE` = `src/ai/AIEngine.cpp`, `MP` = `src/ai/ManaPayment.cpp`. Names in brackets such as [style-2] are the source reports in this folder.
**Effort:** S small, M medium, L large. **Play:** "none" means comments or documents only; "identical" means a code edit that should give byte-identical games.
**Checked again** means I opened the code or text myself for this report. Everything else was confirmed or corrected by a separate checker unless marked otherwise. No item in this theme was left unchecked as a whole; parts that were not verified are named where they occur.

## Summary

1. **The code layout is healthy.** Bracing, indentation, whitespace and function names are uniform. Do not reformat the tree.
2. **The comments are the problem.** 31% of the lines under `src/` are comment-only, and many give the wrong present state. I checked **52 switches whose comments state the wrong default, in 61 places**. A reader who trusts one will set up a comparison backwards.
3. **The cause is one habit:** a correction is added above or below the old text and the old text stays. The existing conventions skill encourages this by asking for "measurement results" at the site.
4. **Some instructions to agents are out of date and cost machine time**, for example "if you have a reason to think a tier is stale, just run it" and a tuning recipe that runs the smoke tier once per variant.
5. **Three things need your ruling** before the text can be fixed (section 6): how strict the lossy-pruning rule is for providers, how long an off switch for an adopted change lives, and who starts a mulligan generation. A fourth is a list of proposals that have waited for you.
6. **Best first step when changes slow down:** the document-only batch (section 5, step 1). It touches no gated file, so nobody has to rebuild.

## 1. Ranked actions

| # | Action | Size | Play | Risk | Effort | Sources |
|---|---|---|---|---|---|---|
| 1 | Correct 52 switches documented with the wrong default (section 2) | about 60 places | none | none | S | style-2, flags_b-11, TurnSolver_cpp_1-9, 3-6, and seven more |
| 2 | Correct comments that make a false claim about behaviour (section 3) | about 300 comment lines | none | none | S | SpellEffects_h_3-3, TurnSolver_cpp_3-6, 3-7, cards-14 and others |
| 3 | Fix the skill passages that send agents the wrong way (section 4a) | about 100 lines | none | none | S | docs-2 to docs-6, scripts_b-8 |
| 4 | Edit the conventions skill: replace two bullets, add the short guide (section 7) | about 45 lines | none | none | S | style-7, docs-15 |
| 5 | State once what the lossy-pruning rule covers | about 10 lines | none | misstating a ruling, so ask first | S | docs-1 |
| 6 | Put USER rulings back above the function they govern | 7 blocks moved | none | none | S | DecisionProviders_cpp_6-13 |
| 7 | Remove comments that explain code through deleted functions | 141 lines, 14 files | none | none | M | TurnSolver_cpp_7-6, unreferenced-5, ai_rest-10 |
| 8 | Correct the first review: the emulated ladder is live on 8 decks | about 20 lines | identical | low | S | flags_b-1 |
| 9 | Shorten `CLAUDE.md` from 105 KB to about 40 KB | about 65 KB moved | none | softening a ruling, so you read the diff | M | docs-8, docs-10, docs-16 |
| 10 | `HeuristicArm.h`: one line per slot, histories moved to `docs/flags/` | 1,229 slot lines, about 450 KB | none | conflicts with every open branch | M | style-3 |
| 11 | Generate the design index; archive closed handoffs | 866 unlisted documents | none | losing an open item | M | docs-7, docs-9 |
| 12 | Move engine tests on deck and card names behind provider hooks | about 60 places | identical if done as described | low | M | 9 findings, section 8a |

**I checked actions 1 to 11 again**, with these limits. For action 3 I did not reopen the entry-row set or the generation-order paragraph in `CLAUDE.md`. For action 8, `decks/` is not in the snapshot, so the count of 8 decks comes from the report and its checker. For action 9 I measured only the total size. For action 11 I reproduced the counts (981 documents, 115 linked, 866 not) and four of the wrong index rows, but did not read the archive lists.

## 2. Wrong defaults (action 1)

Each row was opened at both ends. Unless marked, the code is **ON** and the comment says **OFF**. Names omit `MTG_`.

| Switch | Read at | Wrong comment at |
|---|---|---|
| `EXEC_FEAS` | EF:2088 | EF:2093, EF:2119, TS:106392, TS:106404 |
| `ENUM_MEMO` ("do not adopt") | TS:131349 | TS:130952 |
| `SAC_OUTLET_PAY` ("REGRESSING") | SE:55306 | SE:55160, in a 150-line block headed "READ THIS FIRST" |
| `VIEWER_EXECUTOR_FALLBACK` (code **OFF**) | AIE:5255 | AIE:5211 says ON |
| `BP_CONDEMN_NOWIN_TRUNC` (code **OFF**) | TS:5618 | TS:5546 says ON |
| `BP_SITES` mask (`0xF7`, plus bits always set) | TS:39629 | TS:36175, 36191 say all but bit 3 |
| `BP_SITE3`, `BP_NODE` | TS:36237, 36319 | TS:36221, 36287 |
| `BP_PUT_IN_HAND` (site 10) | EF:2698 | TS:39646 |
| `BP_NODE_HOST2`, `BP_NESTED_CANON`, `BP_BASE_CANON` | TS:6995, 7011, 7059 | TS:6992, 7008, 7048 |
| `BP_HAND_ENTRY` | EF:2763 | EF:2606, TS:88479, TS:98397 |
| `BP_WAVE_NSKIP` | TS:114639 | TS:114547 |
| `KE_CONDEMN` | DPH:3120 | TS:5300-5306 |
| `CONDEMN_M1_BP`, `_ENABLER_EXEMPT`, `_PASS_EXEMPT` | TS:63941, 45379, 45324 | TS:63919, 45362, 45314 |
| `LEAF_GRADE_NOWIN`, `LAZY_LEAF` | TS:9181, 142086 | TS:9120, 142071 |
| `EQUIP_ROUTE`, `EQUIP_DRAW_BP`, `EQUIP_EQCOST_DOMINANCE` | DP:61481, TS:44194, TS:33681 | DP:61433, TSH:3111, TS:56839 |
| `FOLD_XNAME` | EF:373 | EF:351, TS:26162 |
| `ACQ_DIG`, `ACQ_RESOLVE`, `GARTH_ORDERED` | EF:2578, 2508, 2423 | EF:2555, 2491, 2405 |
| `COMBO_OFF_DIG_COLOR`, `BOUNCE_UNTAPPED_FIRST` | DP:56367, EF:1577 | DP:56311, `SpellEffects.cpp`:3718 |
| `SAC_OUTLET_POOL`, `SAC_COLOR_FOLD`, `SAC_FODDER_SAME_LINE` | TS:25977, TS:43286, EF:1883 | TS:25939, TSH:4263, TS:62273 and HA:239 |
| `NESTED_EXH_PUTBACK`, `M2_SKIP_EMPTY_APPLY`, `PREPAY_SHRINK` | TS:158804, 8610, 82449 | TS:158782, 139062, 82762 |
| `PAYABLE_ORDER`, `SCRY_SEARCH`, `TUTOR_AXIS_RESOLVE` | MP:7390, TS:35271, EF:2901 | `ManaPayment.h`:511, TS:118212, TS:35421 |
| `SNOW_CAST_ORDER`, `SNOW_CERT_TOKEN` | DP:12942, 64244 | DP:12901, 64197 |
| `AL_ORDER`, `CG_ORDER`, `PD_CAST_ORDER`, `ONEDROPBURN_ORDER` | DP:13698, 26420, 38232, 81040 | DP:13681 and DPH:1566; DPH:2707, 1121, 2156 |
| `AA_CAST_ORDER_V2`, `CYCLONE_PONDER_FIRST_T1` | DP:69676, 51520 | DPH:4605, 5576 |
| `DONATE_CONTROL_PRUNE`, `DONATE_FETCH_FIRST` | DP:90218, 90278 | DPH:6458, 6462 |
| `WALLS_GSZ_NO_JADDI`, `MAZE_SUMMIT_PAY_FIRST` | DP:32263, 83797 | DPH:6058, 6793 |
| `TH_KEEPFLOOR`, `GOBLIN_LORD_CLOSER` | DP:15932, 25613 | DP:15914, 25589 |

**How to fix it.** State a default only where the switch is read. Everywhere else name the switch and say what it does. When the old text is history, delete it or move it; do not add another note.

**Take care with four rows.**
- `EXEC_FEAS`: EF:2093 and EF:2119 justify two other switches by saying this one is off. That reason no longer holds, so rewrite the argument, not only the word. The same goes for TS:106404-106409.
- DPH:4605 and DPH:5576 each name two switches. `AA_GENERIC_WEATHER_FLEX` and `CYCLONE_PONDER_FIRST_T2` in those sentences really are off [style check].
- Several blocks correct themselves further down (`BP_NODE`, `EQUIP_ROUTE`, `BP_WAVE_NSKIP` and others). Those are stacked notes: keep the last one only.

**Also wrong about a switch:**
- TS:68942-68955 and two documents (`scaling-source-widening.md`:270, `color-aware-subset-mana-gate.md`:14) still describe `SEL_MANA_GATE` as off [TurnSolver_cpp_5-15].
- `prepay-payment-path-recheck.md`:432 still says `PREPAY_SHRINK` is off [TurnSolver_cpp_6-14, checker].
- DP:17187 says `=0` also disables `NO_TH_HOLD_FOR_DIG`; it does not [DecisionProviders_cpp_2-7, flags_b-11].
- `hinata-cast-order.md`: only the table in section 0.5 and the older verdict lines are out of date; the top of the file is right [DecisionProviders_cpp_2-7].
- SE:59135 says every lever below it is off. Most are now on; two further down are still off [SpellEffects_h_5-20].
- DP:50722 heads a section "DEFAULT OFF"; true for three levers, not for the cuts at DP:50777-50797 [DecisionProviders_cpp_4-11].
- `analysis-Unpredictable Cyclone.md` QP2, QP4 and QP5 say three plan cuts are off; all three are on [DecisionProviders_cpp_4-11].

## 3. Comments that make a false claim about behaviour (action 2)

Ranked by the harm a reader could do by believing them.

| Where | It says | What is true | Source |
|---|---|---|---|
| SE:43600, 43954-43960, 44485-44489; TS:96729-96733 | Combo-off trials cannot run in autonomous play, so it is "byte-identical by construction" | They can. The gate is `ComboOffExactApplyActive()` (`GameLogger.h`:2144) and `MTG_EDF_EXACT_EXECUTOR` is on by default. Someone would skip a ground-truth run | SpellEffects_h_3-3, checked again |
| TS:36191-36213 | Plain-cantrip continuations are "unreachable at any budget" | They are open by default. Replace the block with a ten-row table beside `BpSiteMask` (TS:39624), about 120 lines shorter | TurnSolver_cpp_3-6, checked again |
| TS:41034-41077 | A turn can carry only one deviation | `MTG_BP_DEV_SEQ` (on, TS:41313) partly lifts this, within a limited scope | TurnSolver_cpp_3-7, checked again |
| `CardDatabase.h`:6460-6700 | The enter-watcher test has "six terms" and excludes `own_creature_enters_draw` | It has 15, including that one. The test decides whether a trigger is skipped | cards-14 |
| TS:137000-137018 | `MTG_TT_NOWIN_CACHE` is a live, off-by-default lever | It does nothing unless `MTG_UNBUDGETED_LEAF_MEMO=0`; delete it with its comment | TurnSolver_cpp_10-16 |
| TS:135334-135337 | A main-phase cost is "Triple-only by structure" | The first test now also admits other decks with stack rules; re-check the cost conclusion | TurnSolver_cpp_10-16 |
| TS:145506-145522, 153580 | "Seven nodes"; the value-leaf ladder is identical for the committed line | There are eight. The identity claim predates two caches and needs re-checking. The lever itself is in use, so fix only its comment | TurnSolver_cpp_11-13 |
| TS:8310, 8601, 9178 | Kitty is not in the tiers; a gate is "two int compares"; no deck opts out of leaf grading | Kitty is in the tiers; the gate scans hand and battlefield; Snow opts out | TurnSolver_cpp_1-9 |
| TS:77141, 101943, 114596-114605 | The legacy walk gives identical games; nothing else reads a legacy flag; a flag lifts a scope | The first is disputed in TurnSolver_cpp_6-7; `test/play_cap_coverage_check.py`:102 sets the second; the scope is gone | TurnSolver_cpp_6-14, 8-9 |
| SE:59032-59051 | Reservation is on and `MTG_NO_RESERVE` reverts it | It is off and no code reads that name | SpellEffects_h_4-2 |
| SE:52792-52802; TS:21671, 33941, 84668 | "Pending measurement" or "pending decision" | Each was measured or decided | SpellEffects_h_4-2, TurnSolver_cpp_2-15, 3-6, 6-14 |
| TS:149352 | The emulated ladder is dormant | It is live; see below | flags_b-1, checked again |

**Correction to the first review [flags_b-1].** `providers.md` item 5 lists `MTG_LADDER_EMULATED` among the first families to delete. Do not delete the ladder. TS:153626-153628 turns it on from the deck's value file, and 8 shipped decks set it. Only the six process-wide environment reads (TS:153625-153650, 153889, 153896, 156483-156485) can go. Correct `per-deck-levers.md` and TS:149352 in the same change.

**USER rulings above the wrong function (action 6, checked again) [DecisionProviders_cpp_6-13].** Helpers were inserted between a rule and its code. Move each block:

| Rule at | Belongs to |
|---|---|
| DP:85822 Revelation package order | `RevelationClassOrder`, DP:85873 |
| DP:86306 tutor targets (B3) | `BloodSunTutorTargetCap`, DP:86356 |
| DP:86401 Grim Tutor (B12) | `BloodSunGrimAdmitImpl`, DP:86507 |
| DP:86777 Revelation X | `RevelationPackageRestrict`, DP:86799 |
| DP:86886 Dimir Machinations (B5) | `NeverCast`, DP:87267 |
| DP:87320 land drops (B4) | `LandPlayOffered`, DP:87482 |
| DP:88269 Elves ladder (not reopened) | Fix the text: the engine trial is now the default judge, and rung 5 is also out of date |

**Deleted functions (action 7, checked again).** Sixteen names appear on 141 lines in 14 files and never in code: `resolve_draw_breakpoint` (38), `cast_by_name` (27), `replay_recorded` (24), `note_draw_engine` (16), `put_in_hand_armed` (11), `equip_bp_truncates` (6), `replay_segment`, `cast_alt`, `adopt_resolve_post_apply` and `exec_slot_hook` (5 each), `exec_trailing_activations` (3), `exec_cont_reveal_precast` (2), and one each of `exec_play_deferred_karoo`, `exec_karoo_slot`, `exec_drop_rearm_loop`, `exec_continuation_activations`. 69 of the lines are in TS and 25 in TSH. My total is higher than either report's because it joins their two lists. Most say "executor twin: ...", which sends readers to look for a second implementation. Delete the twin argument or name the shared applier, and add a header at `ApplyPlanDirect` saying who calls it.

**Deleted switches still named as live.** `MTG_LINE_PAYER` is the most frequent (21 lines, checked again); then `MTG_MAIN2_DROP` (11), `MTG_FULL_DEPTH` (`AIEngine.h`:430; TSH:1040, 2430, 5272; TS:140089), `MTG_BP_EMPTY_ARM`, `MTG_PREPAY_FLOAT_POOL`, `MTG_M2_AXES`, `MTG_BP_NO_GREEDY_CONT` and `MTG_NO_LOTUS_PREFIX` [style-6, flags_a-3]. `MTG_BP_NO_GREEDY_CONT` is still set by `scripts/gen_soundrecipe_gate.py`:45, `units_probe.sh`:33 and `wall_probe.sh`:56-57, so those arms do not test what their names say [TurnSolver_cpp_3-6]. In total 113 names in comments have no string in `src/`, though some are real macros or script names. The "others to check" list in flags_a-3 was not fully verified.

## 4. Documentation actions

### 4a. Skill passages to correct first (actions 3 and 5)

These touch only `CLAUDE.md`, `.claude/` or `docs/`, except where marked "gated".

| Where | Problem | Change | Source |
|---|---|---|---|
| `regression-testing.md`:75, 87-94, 298, 351-379; `value-leaf.md`:532; `heuristic-optimization.md`:132, 312 | Tell agents to run overnight "any time" or "just run it", against your once-a-day rule | Retitle the section "periodic, about once a day", delete the 12-minute note, point to a scoped A/B | docs-5 |
| `heuristic-optimization.md`:117-125, 287 | Recipe runs one full smoke per variant and writes to `/tmp` | One pooled `--batch` manifest with a per-job switch; output under `logs/` or `build/scratch/` | docs-6 |
| `CLAUDE.md`:962-969; `mulligan-profile.md`:45-50, 194-196, 313-317; `scripts/mullgen.sh`:573-588, 646-657 (gated); `ExhaustiveKeep.cpp`:4125-4134 (gated) | Say a different R blocks a resume | **A journal carries across recipes; a finished raw file does not** (`ExhaustiveKeep.cpp`:4146 against :4432). Mark `journal-r-guard-discards-valid-floor-work.md` done. Keep "copy the journal aside first" | docs-2 |
| `analyze-deck.md`:352-369, 384, 687 | Mulligan generation is the "last stage" and later commits invalidate it | The order is profile, mulligan, value leaf; link to `CLAUDE.md`. Add a dated note to `deck-onboarding-hardening.md` | docs-3 |
| `analyze-deck.md`:395-416 | Gives the old large overnight rows and omits the cost bar | Link to the entry set (`regression-testing.md`:805-833); make the cost gate step 0 | docs-4 |
| `analyze-deck.md`:833-837; `scripts/rollout_divergence_digest.py` | Teach a loop on `MTG_DIVERGENCE_LOG`, deleted 2026-09-30 (`AIE`:6545). An empty log looks like success | Remove the loop; remove the script too (run `push_queue.py closure` first to see whether that is gated). Keep the two general guardrails after it | scripts_b-8 |
| `claude-play.md`:319-327; `analyze-deck.md`:37, 579, 585; `CLAUDE.md`:208-212 | A Sonnet pin that `CLAUDE.md` overrides | Fix the skills, drop the override, keep "Sonnet for mechanical play, Opus to verify flags" | docs-11 |
| `mulligan-profile.md`:134, 150, 178, 511-522, 549, 644; `regression-testing.md`:545 | Contradict themselves on pooling and on which raw file to commit; build under `/tmp` | Pooling gates on the play digest; commit the `.gz`; use `.claude/worktrees/`; resume through `mullgen.sh run` | docs-14 |
| `mtg-ai.md`:21, 129, 177-342, 445-452, and the equally old :86-167 | Describes an early design with hand-written spell selection, and says only the rollout leaf is charged | Rewrite the introduction and budget section. Review the X-value and tap-ability advice before deleting. Change `landDropsAvailable` in `mtg-rules.md`:466-469 too | docs-12 |
| `mtg-rules.md`:636-712 | Card stubs are TypeScript classes | One real `cards.json` example and a pointer to `analyze-deck.md` 2c | docs-13 |
| `CLAUDE.md`:62-70, 462, 860-863, 924 | Codex-only text, "hourly timer", a wrong repository path, an unclear build limit | Move the first to `AGENTS.md`; correct the rest. "Six-source" is now 30 | docs-16 |
| `CLAUDE.md`:161, 363, 523, 547 | Lossy pruning is "out" in one place and "earned by A/B" in others | One table, **after your ruling** (section 6, question 1) | docs-1 |

### 4b. `CLAUDE.md` (action 9) [docs-8, docs-10]
- Eight sections: map and skill table; hard stops; search rules; whose decision; running work; decks; landing; agents. The full outline with line numbers is in `docs.md`, "Proposed CLAUDE.md". The checker found that it covers every existing rule.
- Each rule keeps the order, your words where they define it, the date and a link. Incident history moves whole to `docs/rules/<topic>.md`.
- One owner per rule. The cost bar, never-block, PGO and search-narrowing texts are each copied into two to five files. Suggested owners: cost bar, `regression-testing.md`; narrowing, `mtg-ai.md`; the other two, `CLAUDE.md`. The report estimates 150-200 lines saved.
- Check: list every opening `*"` before and after. The report counted 97 quotations and the checker 94, so build the list from the opening marks.
- Wait until branches that edit `CLAUDE.md` have landed.

### 4c. Design documents (action 11)
- **Index [docs-7].** Generate it from a three-line header (`Status`, `Area`, `Summary`) with a check mode; keep the "Dead ends" table by hand. 434 files have no status text, so archive first. Correct four rows now: `searched-cleanup-discard`, `slivers-restricted-mana-tap-order-bug`, `fallback-budget-renewal-handoff`, `escalation-beam-verify`. Two other rows in the report are defensible as OPEN.
- **Archive [docs-9]. Do not run the report's lists as written.** Keep in place:
  - list C: `mullgen-play-settings-vs-d1b3.md`, `suite-entry-for-list-transitions.md`, `play-digest-and-pooling-gate.md`, `searched-second-main-adoptability.md`;
  - list A: `handoff-then-auto-fidelity.md`, `mid-turn-rollout-resume.md`;
  - list B: `early-merge-resume-refinement.md` and the two `cmc-burn-*-adoption-20261215-codex.md` files, which `regression_gt.txt` names.
  - In list E, 9 of 18 directories have no README; write a line in the deck ledger first. For the two `suite-rows.patch` files, also fix `analysis-NivMizzetCombo.md`:133 and `analysis-Vampires.md`:181.
- **Broken links [docs-17, style-6].** 36 cited documents do not exist, 13 of them cited from code, scripts or tests. Ten dead paths are in `src/` comments: seven need only the real spaces or capitals; three have no file. `bruna-line-critical-levers.md` can be recovered from commit `ccb9fec3c`. `test/TIMINGS.md` exists but dates from June to September; point `regression-testing.md`:785 at `test/tier_cost.py` or `suite_gate.py --report`.
- **Ledgers [docs-18].** 85 files, 11.6 MB. When a deck closes, move session logs to `docs/archive/ledgers/`. Leave the file name, "Approved deferrals", the play-sweep headings and the generated block, which `verify_deck.py` reads.
- **Documents on the caches [perf_algo-9].** Correct `bottoming-rollout-cache-carry.md` (half of it is applied; also its keep-generator paragraph) and `single-consideration.md`, with TS:5072-5079, 71934, 130970, 155408 and 163804.
- **Root files [docs-19].** Delete `params.is_aura`; move `Specification.txt` to `docs/`. `RESUME-cyclone-int.txt` is still used by `cyclone-branches-and-next-steps.md`:123, so move its commands first. Untracking `.claude/settings.local.json` deletes it from other checkouts on their next pull: announce it and ignore it in the same commit.
- **Tracked logs [docs check].** 1,823 files (35.7 MB) under `logs/` are in git although `CLAUDE.md` calls it ignored. Decide together with list E, and look for only copies of results first.

### 4d. Source comments: keep the rule, move the story
3,005 comment blocks have 12 or more lines. Do not do this as one sweep; do it when a block is touched, plus one small landing for each of the 20 longest.

| File | Comment-only | Source |
|---|---|---|
| Whole of `src/` | 154,090 lines (31%); largest blocks `Dominance.h`:324 (452 lines), `SE`:55141 (162) | style-5 |
| `HA` | 86% of 570 KB; longest line 3,888 characters (HA:298) | style-3 |
| `CardDatabase.h` | over 80% | cards-14 |
| TSH, `DecisionProvider.h`, EF, `AIEngine.h`, DPH | 68%, 66%, 60%, 58%, 57%; 340 files include TSH | ai_rest-10 |
| `GameState.h`, `Permanent.h`, `GameLogger.h` | 1,904 / 781 / 1,113 lines; use "set by / reset at / keyed?" per field | core_rest-15 |
| MP, `ManaOracle.cpp` | 4,542 / 1,618 lines | mana-13 |
| TS 1-14,537 | 5,003 lines; blocks at 880-975, 5142-5208, 5545-5615, 9425-9486 (block sizes not rechecked) | TurnSolver_cpp_1-10 |
| SE:55141, 52268, 51884, 54100, 44441, 53563, 52823 | 509 lines in seven blocks | SpellEffects_h_4-18 |
| `server.js`:936-994, 1300-1340; `DECISIONS.md`; page script | about 2,270 comment lines in the page script | viewer-18 |
| `test/regression_cases.sh`, `scripts/valueleaf.sh` | 1,146 / 887 lines | scripts_b-19 |

Move text; do not delete it. Never shorten a soundness argument, a Comprehensive Rules citation, a lockstep warning or a USER ruling without the full text being at the link. For `HA`, the X-macro is already item 7 of the first review's `providers.md`; the new parts are the one-line format and `docs/flags/`.

In `cards.json`, a large share of `oracle_text` is bracketed modelling notes (73% by the report; the exact share depends on counting). A separate `"notes"` key is possible, but both digests and `mana_only_identity` must ignore it first. Medium risk [cards-14].

## 5. Clean-up order

**Why order matters.** A push that touches only `docs/`, `CLAUDE.md` or `.claude/` makes nobody rebuild. A comment-only edit under `src/` does: it is gated, and an edit to TSH or HA rebuilds most files. It also changes the `HEAD:src` hash, so it makes the PGO build stale and can stop a paused frozen generation from resuming. So collect `src/` comment fixes into few landings, with no generation paused.

| Step | When | Content | Effort |
|---|---|---|---|
| 1 | First; no gated file | Section 4a except its gated parts and question items; section 7 guide; four index rows; `per-deck-levers.md` and other document corrections | S |
| 2 | After your answers | Lossy-pruning table, off-switch expiry, Stage 4 wording; clear the waiting list | S |
| 3 | One gated landing, tree quiet | The gated parts of section 4a; all comment fixes of sections 2 and 3, the misplaced comments of section 8b, dead links and names | M |
| 4 | Straight after step 3 | A check script that fails on three things: a default in a comment that disagrees with its read; a missing document path; a deleted switch name. It must judge each switch separately, allow spaces in paths, and carry an allow-list | M |
| 5 | With branches that edit it landed | `CLAUDE.md` outline; then archive; then generated index | M |
| 6 | One quiet landing, few branches open | `HA`: X-macro and one-line slots together | M |
| 7 | After dead switches are deleted | Code consistency, section 8a and 8c | M |
| 8 | Always | Shorten a comment block when you touch it | - |

Do step 4 after step 3, or it fails on day one. Do step 7 after the dead-code work, or lines are converted and then deleted. Warnings, `.clang-format` on changed lines only, and clang-tidy are in `style.md` items 1 and 8.

## 6. Decisions only you can make

1. **Lossy pruning [docs-1].** Is this right? (a) Engine: identity folds and proven dominance are on by default. (b) Engine: anything else that hides a line is never accepted by an agent; only you may accept one (`CLAUDE.md`:576-588 already says that). (c) Provider: may prune after a held-out A/B, or on your word where the policy is yours.
2. **Off switches for adopted changes [docs-15, DecisionProviders_cpp_6-9, 2-11, mana-11, flags_b-7].** `CLAUDE.md` says an agent's own dead lever is deleted; the conventions skill asks for your sign-off and an `MTG_LEGACY_*` hatch. You earlier chose to keep the existing legacy names. Recommended: `=0` is the only hatch, no second name, and it expires once the change has been through an accepted overnight tier, unless a reference needs it.
3. **Who starts a mulligan generation [docs-3]?** The skill says you do. The later ruling on order does not say.
4. **Proposals waiting for you.** These are off, look like dead experiments and must not be deleted yet [flags_a-9; the names from L to Z are in flags_b-6]. I did not check whether a later message answered any of them.
   - *Decks:* Accomplished Alchemist (6), Critter Lifegain `HELIOD_FIRST`, `BRUNA_ORDER`, Angels Giada (2), `AURAS_ORDER_SEARCH`, Burn Volley (5), Blood Sun Grim Tutor (about 18), Cyclone (about 12), Elves order (2), Galadriel scry (6), Hinata (7).
   - *Worth asking first:* `EQUIP_DS_SWING_FIRST` with `EQUIP_DS_GATE_CASTS`, because the report says a correctness fix waits on it (`kitty-one-host-rootcause.md`:302).
   - *Shared:* `ENUM_CHARGE`, `EMIT_PRUNE`, `EF_SCALAR_REFUND`, `EVAL_COMBAT_TOKEN_SELF`, `FOLD_LAND_ORDER`, `BP_NEW_ONLY_DEMOTE`, `ATTACK_LORD_CAST`, `DONATE_M2_ON_DAMAGE`, `CCO_NONCREATURE_POOL`, and `FIT_GATE_LADDER` (added by the checker).
   - *Taken off the list by the checker:* `DONATE_PUTBACK_BUCKETS` (superseded) and `HINATA_ALL_MAIN2` (measured worse).
   - *Also open:* `MTG_LOTUS_PREFIX` (TS:42947), held for a "tractability-vs-GT decision" [TurnSolver_cpp_3-15].
   - *On, but never confirmed by you:* **Bruna's discard rule** (`MTG_BRUNA_BUCKET_DISCARD`, `bruna-state-2026-10-06.md`:152). Cyclone's (DP:52316) was reported to you with adoption standing unless you object, so only its comment needs updating [DecisionProviders_cpp_4-11].

## 7. Proposed style guide

Put this in `.claude/skills/coding-conventions.md`. **Two existing sentences must be replaced**, or agents get opposite orders: "Comment density/style: match the surrounding file ... (measurement results, user decisions, lockstep warnings)", and flag rule 5's "keeps a `MTG_LEGACY_*` escape hatch" (after question 2) [style-7 and its check, both checked again].

> **Comments**
> 1. Say why the code is right, in at most 12 lines: the rule, the reason, a rules citation or USER ruling with its date, and a link. Seeds, result tables and attempt history go to `docs/design/` or the commit message.
> 2. When a rule changes, rewrite its comment. Never stack a dated note on the old one.
> 3. State a switch's default only on the line that reads it.
> 4. Keep a comment directly above the code it describes. When you insert a function, check what you separated.
> 5. Name functions, not line numbers. A document path or switch named in a comment must exist.
>
> **Switches**
> 6. Read booleans with `EnvOn`, integers with `EnvInt`; one reader function per switch. A switch is named for what it does when on. No new `MTG_NO_*`, and no second name for one switch.
> 7. A switch that must be compared in one batch gets a per-job slot, described in one line of at most 120 columns.
> 8. An agent's own rejected experiment is deleted and reported. A switch that holds a USER decision is not.
>
> **Interfaces and names**
> 9. At most one `bool` parameter, otherwise an options struct or `enum class`. More than six parameters: a struct.
> 10. No bare numbers for modes, sites or key ranges.
> 11. The engine does not test a deck, provider or card name. Use a card parameter or a provider hook.
> 12. Types and functions `PascalCase`, variables `snake_case`, constants `kName`; `t_` thread-local, `g_` global, `s_` function static.
> 13. A new mutable global states who sets it, when it is cleared, and whether a cache key includes it. Set it through a non-copyable scope object.
>
> **Layout and errors**
> 14. Four spaces, 120 columns, always brace, one statement per line; a one-line `if (x) { return y; }` is fine. New functions stay under 100 lines.
> 15. Do not cast an index to `std::size_t`. Use `ActivePlayer()` and, once added, `PlayerAt(i)`.
> 16. A broken invariant prints what and where, then aborts. Bad input names the setting and its value and exits non-zero.

For new and touched code only. Rule 11 states what the engine rules already imply; the 63 existing provider-name tests (section 8a) are a separate job.

## 8. Remaining items

Effort is S and risk low unless stated. Nothing here is urgent.

### 8a. Names and bare numbers that decide behaviour
63 lines in the engine compare a provider's name (my count: 51 test Worldfire, 12 test nine other decks). Decide the approach once [TurnSolver_cpp_11-7]. Play is identical if each hook returns today's answer.

| Where | What | Correction or caution | Source |
|---|---|---|---|
| TS:9922, 9975-9982; MP:2954 | SeaCreatures and Beasts tests, two card names | `SpellReducerOrderDomain` already covers Beasts if Kaheera is ordered before Krosan Warchief | TurnSolver_cpp_1-7 |
| TS:30006, 30023, 40763, 40887 | Surgical land list twice; Kaheera test repeated | Do not use "no sacrifice parameter": it would exclude fetch lands. Use one shared list | TurnSolver_cpp_3-11 |
| TS:66805-66831 | `PlanGroupKey` | The name test is already in the first review. New: -5000000, -6000000 and -8000000 are each used by two families, so name the ranges | TurnSolver_cpp_5-13 |
| TS:138930-138942 | Emrakul and Ulamog by name; an exit without `Publish` | Pass the plan to the hook; `test_extra_turns_permanents.cpp`:171-178 changes too | TurnSolver_cpp_10-11 |
| TS:149561-149578 | Gods and Replenish probe | Also a gate that only runs unbudgeted, so list it as owed | TurnSolver_cpp_11-7 |
| TS:121282, 119151 | Blood Sun test; Surtland Flinger lookup | Delete the first: `CastTriggerTargetsOpponentOnly` on the next line covers it | TurnSolver_cpp_9-15 |
| SE:50813, 50825, 50647, 50616, 50675 | Magus of the Bazaar, Faerie, Merfolk | | SpellEffects_h_4-17 |
| SE:64805, 63287, 64712-64780, 65841, 65981 | Donate targets, Brainstorm, Puca's Mischief, Shrine | Brainstorm needs its own flag: Brainsurge shares `put_back_from_hand` 2, so using that would move play | SpellEffects_h_5-19 |
| SE:34318, 37553, 32609, 34163, 34184, 34993 | "Mountain" by name; caps of 7 and 4; twin land lists; raw `getenv` | The Mountain test is documented as basics only; changing it or the caps **may move play** | SpellEffects_h_3-18 |
| SE:28714, 28796-28995 | `ActivatePump` modes as numbers; an unknown one becomes a team pump | Mode 5 also exists and maps to 2 (TS:97258). The field is shared, so convert at the pump boundary. Effort M | SpellEffects_h_2-10 |
| TS:142336-142617 | 75 short knobs read by substring from the deck key; `_pf` also starts `_pfa`, `_pfr`, `_pfx`, `_pfnc` | Eight other places parse the key too. Warn, never fail, on unknown tokens. Effort S-M | style-13 |

### 8b. Comments above the wrong code or out of date (do in step 3)
- **TS:** 7444-7475, 8258-8268 [1-9]; 14625, 14700-14712, 14900-14905, 26627 [2-15] (`NonconvWitness` still has callers); 45098-45104, 50735, 57100-57150 [4-13]; 42956, 74900 [6-14]; 131120, 131199, 135211 [10-16]; 146272-146284, 148304-148307 [11-13]; 163784, 163835, 163937 and TSH:3813 [12-14]. The numbers are TurnSolver_cpp reports.
- **TS:160445-160466 [TurnSolver_cpp_12-14].** The site-9 switch is called redundant. It is at defaults, but not when on, because its replacement skips rollouts (TS:98248). Check that its adoption question is closed before dropping the test.
- **DP [DecisionProviders_cpp_1-14, 2-7, 3-14, 4-11, 5-12]:** 777, 1107-1115, 2434-2437, 2512-2521, 14085-14091, 25066, 42232, 43836, 55503, 63420, 64672-64697, 64979, 66324 (only the Mycoloth mention), 66819, and DPH:3885. DP:30583-30607 documents limits still in use, so shorten it rather than delete it. `MTG_TUTOR_RANKED_DEFAULT` has a second live reader at DP:37945; settle it with an A/B.
- **SE [SpellEffects_h_1-17, 2-18, 5-20]:** 3, 200, 340, 2009, 2133, 2425, 2586, 2778, 9776, 10753, 18698, 23547, 24921, 29004, 59409, 62348, 62856, 65686, 65708, 66920, 67829, 69534, 70353; `CardDatabase.h`:6910, 6923. SE:26337-26340 is correct; leave it.
- **TSH:428-432 [style-6], checked again:** the `awaken` field was inserted into the middle of the `alt_cost` sentence. `CMakeLists.txt`:174 says `TurnSolver.cpp` is about 25k lines; it is 174,450.
- **Others:** AIE:5712 contradicts AIE:6641, and `DecisionProvider.h`:2922 and `ManaPayment.h`:1452 describe the deleted executor [ai_rest-10]. `main.cpp`:67 and 14252 give an unmeasured 68 s parse cost and wrongly say scenarios load the keep table [runner_main-14]. The `gen_cache` comment in `ExhaustiveKeep.h` describes a removed field [analyzer-16].

### 8c. Code consistency
| Item | Size | Play | Source |
|---|---|---|---|
| Switch readers: 561 near-identical copies in TS by the checker's count (366 by the report's stricter pattern). Two one-line macros; convert after the dead ones are gone | about 260 lines in one region | identical | TurnSolver_cpp_2-13 |
| `std::size_t` casts: 5,660, checked again. Add `PlayerAt(i)`; script the 647 player indexes and 269 spelled-out active players when TS is quiet; the rest as touched | about 900 lines | identical | style-9, DecisionProviders_cpp_3-13 |
| `InDecisionSpace()` for the test written on 35 lines; at least eight sites already name it locally | 35 lines | identical | TurnSolver_cpp_5-12 |
| Helpers for 20 invalid-leaf returns and 5 no-win tests | -40 lines | identical | TurnSolver_cpp_10-12 |
| One exit-time counter type for ten printers (four go with dead code), and one for about 700 lines of diagnostics | -180 lines | identical | TurnSolver_cpp_8-11, 6-13 |
| Save/restore scopes: one non-copyable template. An alias cannot name a specific variable, so keep thin derived types; saving is under 80 lines | 12 or more scopes | identical | SpellEffects_h_1-18 |
| One predicate for "may print an event": 14 sites in one region and 29 in another skip the speculation test. No false event was shown | about 160 sites | none, log only | SpellEffects_h_2-16, 3-12 |
| Numeric settings: `EnvInt` is `atoi`, so a typo reads as 0. Parse the whole string, accept hex, fail with name and value; add `EnvDouble`, `EnvU64`, `EnvStr`; then convert about 50 analyzer and 20 engine reads | about 100 lines | identical for valid values | safety-11, analyzer-15, TurnSolver_cpp_3-15, 8-12, DecisionProviders_cpp_4-10 |
| ... keep the clamp to 0 in `MTG_BP_MAXBASE` and `MTG_BP_WAVES`. `MTG_BP_WAVE_COMPLETE=on` now reads as off | | | TurnSolver_cpp_8-12 |
| Ten `MTG_NO_*` switches in DP with no test or script user; two raw `getenv` reads. Several documents cite the names | S | identical at defaults | DecisionProviders_cpp_2-11 |
| Ten duplicate `MTG_LEGACY_BLOODSUN_*` names; none has a per-job slot; three are named in `test_bloodsun_userprune.cpp`. After question 2 | -15 lines | identical at defaults | DecisionProviders_cpp_6-9 |
| Settled "=0 restores" switches in the payer: 176 of 238 have no test, script or tool user. `MTG_ENERGY_REFUND` has a second reader at `SpellEffects.cpp`:8134. After question 2. Effort M | batches of 20-30 | identical | mana-11 |
| Elves and Colossus traces in play functions. Delete finished ones; **keep** the discard-fan switches, which are the documented evidence method | -100 lines | identical at defaults | DecisionProviders_cpp_6-15 |
| 214 code lines over 200 columns outside HA, for example TS:95737, 96039, 142338 | about 215 lines | identical | style-14 |
| `PermAbilityTaps` (33 terms) as a `switch`. Useful only with `-Werror=switch` enabled | 35 lines | identical | core_rest-14 |

### 8d. Small items by file
- **TurnSolver_cpp_1-13:** `Action::Def()` for 158-196 repeated lookups; `getenv` at TS:10401; paired switches at 8631-8632 and 2229-2237; unused parameters at 4141 and 7764.
- **TurnSolver_cpp_3-15:** delete `NivHoistCtx::acts` (TS:43522); inline `PonderOrderAxis` (35525); one reader for `MTG_SAC_COLOR_TRACE`; three switches read before `main` (42936-42947).
- **TurnSolver_cpp_5-15:** double reads at TS:59690/63170, 59021/119510, 72256/72283. Do **not** switch 64860 to `DecisionUnpruned()`: it is not identical in viewer sessions.
- **TurnSolver_cpp_6-13:** the statistics flag at 73521 belongs to another fold; read `MTG_TAPDBG` through `EnvOn`. The report's claim that `=0` turns the trace on was refuted.
- **TurnSolver_cpp_7-14:** the nine-land cap at TS:101008 (**may move play**); restricted-Aura and Shivan Dragon string tests; the double board pool at 87341/87458.
- **TurnSolver_cpp_8-12:** one reader for the six `MTG_DBG_MULTI` statics.
- **TurnSolver_cpp_9-15:** uncalled `LegendLandOnlyEntryRouteParams` (116770); an always-false term (116783); one helper for four admit-and-compact loops (127620).
- **TurnSolver_cpp_10-17:** merge `RootOn` and `LookOn` (143081); use the shared key hash (133156); add the missing test for the accessor at 144173 or delete it. Removing the borrowed-pass path (135021) also removes a test of about 110 lines. `PlanCopySig` needs no speed-up.
- **SpellEffects_h_1-20:** shared opponent-creature list (6934, 7000); legality predicate (8134); aura scale kind as an enum (7374); hand-written sacrifice (13719); a count instead of a flag (1464); token set-up (13447). For `PermanentIsEnchantmentNow`, drop only the unused argument.
- **SpellEffects_h_2-15:** five raw +1/+1 additions (15387, 15417, 20926, 22158, 27898). Leaving them was a documented choice and more exist elsewhere (29898, 40323, 64975), so convert all or none.
- **analyzer-16, analyzer-18:** make `bottoming_enabled` and `max_mull` constants. `MTG_SCORE_COMPS` defaults to d5 b20 (`main.cpp`:504, 510): use the deck's settings or print the source. This can change unpinned scoring output.
- **ai_rest-12:** delete `FallbackTakeAt` and `kSitePodBp`; cache the read at `DecisionProvider.h`:2846 (style, not speed); rename `PlanOpensBreakpointForTest`, which production uses. Keep `NoteHiddenEvent` (control-mode branch, not checked).
- **unreferenced-13, unreferenced-15:** add an audit entry for `destroy_target_creature`; `unblockable` is arguably covered by its parent. Of 28 candidate includes, keep `<ctime>` in three files (`ManaOracle.cpp`, `TurnSolver.cpp`, `BatchRunner.cpp`) and swap `<stdexcept>` for `<exception>` in `analyzer/main.cpp`; 24 remain, to be confirmed by a compile and Windows CI.
- **style-15:** name `exit(70)` (53 uses) and the site numbers (SE:58565, 58631). The prompt-loop helper is already in the first review.
- **unit_tests-11:** remove the 36 early exits in `test_worldfire.cpp` and those at `test_boars_decimator.cpp`:204, 251 and `test_brainstorm.cpp`:431; they hide a changed default. Leave `test_mill_rules.cpp`:857.
- **unit_tests-14:** name test files by subject; move the routing table out of `test_pirates_provider.cpp`:221; sort the 433-name list in `CMakeLists.txt`; correct 377 to 433 and six to 30 sources, also at `regression.sh`:386-388.
- **scripts_a-20:** citations of three missing scripts; `cards.json` read twice per card; `DeckLock` treats another user's process as dead; `discover_k` ignores a failure. The staged path is on about 17 lines of `valueleaf.sh`, not seven. The coverage-check item and the timings were not checked.
- **scripts_b-19:** `valueleaf.sh` uses four files in `scripts/attic/`, so move them out before anyone cleans the attic. 63 Python drivers sit in `docs/design/`. The three example dangling names in the report are wrong; its total of 54 needs recounting. `suite_gate.py`'s 115-line docstring argues both currencies while the constant is `"ms"`.
- **viewer-18:** the proposed `CLIENT_API`/`SERVER_API` check already exists (`test/viewer_client_check.js`:1579).

## 9. Healthy, leave alone
Bracing, whitespace and naming; the `EnvOn` rule; comments that cite a rule number; size checks on state structs; `AGENTS.md` and the generated Codex pointers; `deck-update-summary.md` and the main procedure in `value-leaf.md`.
