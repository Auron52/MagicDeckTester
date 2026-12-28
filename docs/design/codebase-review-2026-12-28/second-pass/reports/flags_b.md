# Review: `MTG_*` flags and per-job levers, names L to Z

Read-only; nothing was built or run. Paths are in the snapshot. READ = I read the code or document at that line. COUNTED = from a script over the snapshot. ESTIMATE = a line count I judged by eye.
"Deletable" always means: remove the losing branch, the reader, the two `HeuristicArm.h` rows (enum and name table), and any unit test of the lever. Deleting an off branch does not change default play, so each batch should be byte-identical in smoke.

## The picture

COUNTED: 1,649 L-Z names appear as string literals in `src/`.

| Group | Names | What to do |
|---|---|---|
| `EnvOn(..., true)`: settled ON | 910 | Mostly live rules with an off switch. 556 are named nowhere in `test/`, `scripts/`, `tools/` or `.claude/`. See 9 and 10 |
| `EnvOn` default off, name looks like an instrument (trace, dump, stats, verify, census) | about 214 | See 8 |
| `EnvOn` default off, everything else | 303 | 45 distinct `MTG_LEGACY_*` and 62 `MTG_NO_*` names exist across all of `src`; most are off switches for adopted behaviour (see 7). The rest are rejected experiments (1-4) or drafts for the USER (6) |
| Numeric and path knobs (`EnvInt`, `getenv`) | 190 | Mostly cache sizes and trace selectors; two do nothing (1, 5) |
| Other (macro-defined Maze's End levers, table-only names) | the rest | See 5 |

The split between instrument and non-instrument is by name pattern, so treat those two counts as approximate.

## Findings, most valuable first

### flags_b-1. Correction to the first review: do not delete the `MTG_LADDER_EMULATED` family as dead
- `providers.md` item 5 lists `MTG_LADDER_EMULATED` among the first families to delete, citing `per-deck-levers.md`. That document (2026-09-12) is out of date.
- READ: `TurnSolver.cpp:153626` turns the emulated ladder on when `valuearm::t_deck_ladder >= 1`, which comes from the deck's value file. COUNTED with `git grep` in the `shrines-rb` worktree: 8 shipped decks set `"ladder": "emulated"` (1 Drop Burn, Creature Burn, Hinata, Landfall, Melira Pod, Modern RW Burn, NivMizzetCombo, Sea Creatures). `search.md` item 4 of the same review also says it is live.
- **What can go:** only the process-wide environment reads: `MTG_LADDER_EMULATED`, `_EMUL_COMMIT_MODEL`, `_EMUL_WARM_NONE`, `_EMUL_DIRECT` (`TurnSolver.cpp:153625-153650`, first three read again at `156483-156485`), `_EMUL_MARGIN` (`153889`) and `_EMUL_HFIRST` (`153896`). The per-job fields in `ValueArm.h:86-99` cover the same settings.
- **Change:** drop the six environment reads, keep the ladder; correct `per-deck-levers.md`. About 20 lines (ESTIMATE). Byte-identical. Risk: low; first check that no script exports them (I found none in `test/`, `scripts/` or `tools/`). Effort S.

### flags_b-2. Safe batch A: rejected experiments with a written verdict
Each has a recorded verdict against it, in the code or a design document. All READ. Keep the verdict text (one line in the document) when the code goes.

| Lever | Reader | Verdict |
|---|---|---|
| `MTG_LEAF_TB_BOARD`, `_TB_PERMS`, `_TB_NONLAND` | `TurnSolver.cpp:9200-9214`, used at 9313-9334, 9363, 9381, 159848 | "all worse than life alone", `horizon-honest-leaf.md:254` |
| `MTG_LEAF_VALUE_RES` | `TurnSolver.cpp:9195`, used at 9227, 138728, 148872 | "inert", same line |
| `MTG_TAP_POWER_ORDER` | `SpellEffects.h:59376`, used at `SpellEffects.cpp:5081` | "REJECTED (recorded rejection)", `antilife-main-phase-split.md:666` |
| `MTG_REFLOAT_NEED` | `SpellEffects.h:52805`, used at 53963, 54323, 54417, 54449 | "REJECTED, stays default OFF", `analysis-Eldrazi Displacer Flicker.md:2568` |
| `MTG_TAPAHEAD_CYCLE_SET` (slot `EDF_CYCLE_SET`) | `SpellEffects.h:54016-54040`, 54096 | "MEASURED AND NOT ADOPTED", comment above the reader |
| `MTG_RESERVE` | `SpellEffects.h:59052` | "SUPERSEDED". Named in the first review; new: `ReservableSpecialMask` (`SpellEffects.h:70983-71026`) has one caller (`ManaPayment.cpp:16713`) and always returns 0, so the whole function goes too |
| `MTG_PB_STRAND_FOLD` and `_VERIFY` | `TurnSolver.cpp:38751-38756` and the `strand_*` code to 39166 | "measured NOT exact". Named in the first review; new: test `test_cyclone_sound_folds.cpp:375` pins it, and `TurnSolver.cpp:103391` exports its counter |
| `MTG_LEAF_REDUCER_CREDIT` | `TurnSolver.cpp:10421`, used at 75689, 75763, 76372 | "DEFAULT OFF AND IT MUST STAY OFF" |
| `MTG_TT_NOWIN_CACHE` | `TurnSolver.cpp:137019`, used at 137693 | No gain on KittyEquipment v2: 1.0335x cost. Measured on that deck only |
| `MTG_LEAF_CACHE` | `AIEngine.h:427-428`, `AIEngine.cpp:1567, 1684, 6167` | "Unsound, and the reuse barely exists", `docs/design/README.md:53`. Also removes one table from every engine object |
| `MTG_SAC_FODDER_TAP_MAKER` | `EngineFlags.h:1915` | "STRUCTURALLY INERT", `sac-fodder-created-in-the-same-line.md:308` |
| `MTG_ZERO_POWER_EQUIP_FREE_ONLY` | `TurnSolver.cpp:33605`, used at 56836 | "built, measured, REFUTED", `free-equip-dominance-collapse.md:454`. It encodes a USER ruling of 2026-10-01, so mention it to the USER in the commit report |
| `MTG_WORLDFIRE_BOLT_RACE` | `DecisionProviders.cpp:49007` | "measured net worse -> OFF", `worldfire-analysis-checkpoint.md:123`; an agent proposal |
| `MTG_PD_QUAKE_NO_UNDERSHOOT` | `HeuristicArm.h:273`, tests `test_prevent_damage_spells.cpp:586-595` | "REFUTED, default OFF", `analysis-Prevent Damage.md:1742` |
| `MTG_VAMP_FREE_DISCARD_DEAD` | `DecisionProviders.cpp:28313`, test `test_vampires_order_discard.cpp:593` | "adds nothing and loses three more games: dropped", `vampires-decision-census.md` |
| `MTG_LFE_HARB_FURY_SOULSTOKE` | `DecisionProviders.cpp:52914`, used at 52932 | "measured 0 / -1 held-out, not adopted" |

- **Size:** 19 flags, roughly 700-900 lines with comments (ESTIMATE). Play: byte-identical. Effort M in total, S each.
- **Risk:** low. `MTG_REFLOAT_NEED` is also named by `test/edf_refloat_ab.sh`, a finished A/B script; delete or trim it with the lever. `leafeval::Active()` (`TurnSolver.cpp:9227`) becomes just `GradeNoWinEnabled()`.
- **Several comments say** "kept as a lever so the next agent can re-measure". Current CLAUDE.md ("Delete, don't lever") and git history cover that need.

### flags_b-3. Safe batch B: finished Minotaur discard arms
- READ `DecisionProviders.cpp:44563-44592` and `44697-44710`. The adopted rule is `MTG_MINOTAUR_EV_DISCARD` (on). Beside it are 12 off levers: `MTG_MINOTAUR_DISCARD_EV`, `_EV2`, `_EVHARD`, `_DUPES`, `_REDUCER`, `_CSVAL`, `_CSNOP`, `_CSDUP`, `_V2`, `_VIAL`, `_PLAY`, `_PLAY2`.
- `_EV`, `_EV2`, `_EVHARD` and `_DUPES` are the parts of the adopted rule: with it on they are already true (`44579-44582`), so setting them does nothing.
- `_PLAY` and `_PLAY2` are read only at 44858-44859, in the `else` of `if (v2_ev)` (44850). With the adopted rule on, that branch never runs, so they do nothing either.
- `minotaur-discard-policy-proposal.md` (about line 217): "every arm measures WORSE" for the vial and playability arms. The learned-score round (`_CS*`) ended "STOPPED ... No adoption", with a stated ceiling of 0.00025 turns per game.
- **Change:** keep the adopted path, delete the 12 levers and their 24 table rows. Also decide whether the `=0` route back to the V1 ranking is still wanted; removing it deletes the old sort too. About 150-250 lines (ESTIMATE). Byte-identical. Risk low, effort S-M.
- The first review named this family; the member-by-member reading is new.

### flags_b-4. Safe batch C: sub-modes that changed nothing, and temporary probes
- **Spore hold:** `MTG_SPORE_HOLD_WIDE`, `_NONE`, `_SECOND` (`TurnSolver.cpp:61085-61104`). "Every sub-mode arm was byte-identical to the default on 7/7 seeds at both depths" (`fade-k-axis-landmarks.md`). `_WIDE` and `_SECOND` test the USER's own questions, and both are answered there. `_NONE` was about 2.4% faster at labelling, but the searched branch was kept because the USER asked for it. Delete all three; `MTG_SPORE_HOLD_TURNS` (61079) then covers the window.
- **`MTG_MAZE_ACTIVATE_FIRST`** (`DecisionProviders.cpp:83917`): "no gain" (`analysis-Maze's End.md:788, 891`). It implements USER item A4, so report the deletion.
- **`MTG_NO_M2_SOLVE`** (`TurnSolver.cpp:9398`): "TEMPORARY MEASUREMENT LEVER", from a 2026-08-19 question.
- **`MTG_TAP_MEMO_BF_GATE`** (`SpellEffects.h:70040`, used at `SpellEffects.cpp:4913, 5297, 6063`) and **`MTG_MANA_CACHE_BF_GATE`** (`SpellEffects.cpp:7877`): restore an old limit on board size. The first is documented as byte-identical either way and is read per search node.
- **`MTG_TUTOR_AXIS_POSTLAND`** (`TurnSolver.cpp:118533`): about 40 lines of comment for a lever that measured +18 held-out. The comment records a real, unfixed inconsistency; keep that in `goblins-enabler-worse-games.md`. I did not trace a verdict for its neighbour `MTG_TUTOR_AXIS_REBASE` (118547).
- **Size:** 8 flags, about 150 lines (ESTIMATE). Byte-identical. Risk low, effort S.

### flags_b-5. Flags and tools that silently do nothing
- **Three dead functions.** `M2FixpointEnabled`, `M2FixpointMode` and `M2FixpointCap` (`EngineFlags.h:1958, 1992, 2001`) are called by nothing except each other (COUNTED over `src/` and `test/`; the other hits are comments). The live reader is `M2FixModeFor` (`DecisionProviders.h:7618`), and `GameEngine.cpp:1731` uses a literal cap of 8. So **`MTG_M2_FIXPOINT_CAP` has no effect**. Delete the three, move the useful comment to `M2FixModeFor`, and fix the pointers at `GameEngine.cpp:9`, `AIEngine.h:121`, `AIEngine.cpp:3861` and `DecisionProvider.h:2169`. About 40 lines.
- **Names that work per job but not from the environment.** `MTG_M2_CAP1` (`TurnSolver.cpp:9493`) and `MTG_M2_FIX_RESOLVE` have no environment read. Setting either in the shell does nothing. The flag registry accepts every quoted `MTG_` literal (per the first review), so there would be no warning. My scan of the 1,229 table names found six with no environment read: these two, the three the first review reported, and `MTG_CYCLONE_CYCLE_CHEAP` (A-K). Use the normal `EnvOn` plus slot pattern, or have the start-up check report them as "per-job only".
- **Scripts that set flags the engine no longer reads.** COUNTED by comparing names in `test/`, `scripts/`, `tools/` and `.claude/` with the literals in `src/`:

| Place | Dead name | Effect |
|---|---|---|
| `test/probe_replicate_ab.py:29` | `MTG_REPLICATE_DIM` | Both arms are the same engine: the A/B compares a build with itself |
| `scripts/paysac_rank_sweep.sh:48` and `paysac_rank_report.py` | `MTG_PAYSAC_RANK` | Same. Its own header says "THROWAWAY. Delete with the MTG_PAYSAC_RANK selector" |
| `scripts/stompy_order_counterexamples.py:10` | `MTG_ORDER_TRACE` | Its stated method needs trace lines the engine no longer prints |
| `.claude/skills/analyze-deck.md:656` | `MTG_ORDER_TRACE` | The skill tells agents to use a trace that does not exist |
| `scripts/fungus_slowgame_profile.sh:108` | `MTG_UNIT_SITES` | Prints useless advice |

- **Change:** delete the first two tools, repair or delete the third, correct the skill. Then add a small check that every `MTG_*` name set by a script or skill is a literal in `src/`, with an allow list for harness-only names such as `MTG_PGO_REQUIRE`. No play change. Risk none, effort S.

### flags_b-6. Not deletable: levers waiting on a USER decision
These look like rejected experiments but are not. Before asking, confirm each is still open; I read the lines cited, not every later message.

| Lever | State found | Where |
|---|---|---|
| `MTG_UPKEEP_CALL` | Measured 39 games faster, none slower. The only stated blocker is a missing viewer choice for the upkeep activation. **This is work an agent can finish**, not a question | `stompy-top-of-library-consumers.md:273-287`; `EngineFlags.h:153` |
| `MTG_REAL_PAY_SCRIPT` | The USER said "2 we should turn on". The switch was held back after depth-0 defects; fixes were on `wip/realpay-safe` | `mana-issues-carryover-2026-11.md:65-82`; `EngineFlags.h:1103` |
| `MTG_ROLLOUT_LAND_RANKER` | Measured about -0.001 turns, "never worse on any deck", then left as "measuring". Would delete a drifted copy of the land ranker. Needs a fresh A/B because the numbers are old | `analysis-Fluctuator.md:882`; `TurnSolver.cpp:100942` |
| `MTG_METALCRAFT_EQUIP_HOIST` (with `_HOIST_EXACT`) | -25.3% units on v1; "A USER decision" | `slow-rollout-tail-and-the-uncharged-greedy-walk.md:1389` |
| `MTG_SELESNYA_WAVE_THREE_TURNS` + `_WAVE_HARD_SLOT` | Recommended together; "the USER decides". `_PAYOFF_DISTINCT` is the alternative not recommended | `selesnyalifegain-discard-policy.md:258` |
| `MTG_VAMP_FREE_DISCARD_V2`, `MTG_VAMP_ALWAYS_LAND` + `_FODDER` | Net -11 (11 faster, 0 slower) against the rules as written; "Open for the USER" | `analysis-Vampires.md:213` |
| `MTG_VAMPIRES_ORDER`, `MTG_VAMPIRES_BUCKET_DISCARD` | Already on the first review's USER list | first review, README section 5 |
| `MTG_LAND_AURA_HOST_PICK`, `MTG_LAND_AURA_FOLD_KAROO` | The first is a rule the USER specified; held because it moves ground truth and the deck was not yet in the suite | `land-aura-host-decision.md:300-311` |
| `MTG_LP_FETCH_USER_RULE`, `MTG_LP_FETCH_MV_AWARE` | Question Q20 | `auras-cast-order-2026-10-14.md` |
| `MTG_RESCUE_TAP_SOURCE` | Adoption is the USER's after a re-test | `handoff-snow-tierpool-2026-11-14.md:93, 107` |
| `MTG_LANDFALL_TITAN_MIXED`, `MTG_SEA_SPRAWL_GREEN_NEED`, `MTG_PD_WISH_LAND_CAST`, `MTG_PREPAY_AURA_UNHELD`, `MTG_NIV_SERVANT_UNPAIR`, `MTG_NIV_LOOKOUT_RULE2` | Marked in code as proposals or pending the USER | `DecisionProviders.cpp:6881, 859, 38096`; `EngineFlags.h:991`; `DecisionProviders.cpp:79598, 79451` |
| `MTG_SAC_VICTIM_DOOMED`, `MTG_SAC_VICTIM_ENGINE` | USER-specified heuristics, measured flat, recorded as "stays OFF". I found no record that the USER was told. Say so, then delete if agreed | `fungus-sac-victim-heuristic.md:155-164` |

- **Rulings to keep off, not to delete without asking:** `MTG_OMNITOOL_M2` ("NOT ADOPTED, by USER RULING"), `MTG_VIAL_AXIS` (kept as an opt-in search by USER ruling), and the `MTG_LHC_*` arms listed as staying A/B arms in the adopted package.
- **Benefit:** one sitting settles about 20 levers, and each answer removes one side of the code. Settling any of them may move play. Effort S to collect.

### flags_b-7. `MTG_LEGACY_*`: ask once for an expiry rule
- 45 distinct names (COUNTED). `code-pruning-and-refactor-backlog.md` records that the USER chose to keep these, so an agent should not delete them. The list has since grown; 15 are `MTG_LEGACY_BLOODSUN_*`, several named in no document, test or script.
- Three restore a rules violation by their own comments: `MTG_LEGACY_STAGED_SUSPEND` (`TurnSolver.cpp:56231`, "never run a measurement on it"), `MTG_LEGACY_CCO_PAY` (`ManaPayment.cpp:1802`) and `MTG_LEGACY_RITUAL_WILD` (`SpellEffects.h:54596`). `MTG_LEGACY_SHROUD` (`main.cpp:4674`) restores unenforced shroud.
- **Proposal for the USER:** a legacy switch expires once its fix has been through an accepted overnight tier, unless a reference replay needs it (keep `MTG_LEGACY_KAROO`; check `MTG_LEGACY_SHUFFLE`). Start with those four, then the Blood Sun ones when that deck is quiet.
- **Checks:** four of the names appear in `test/` outside the unit tests (`MTG_LEGACY_BESTOW_SIG`, `_RITUAL_WILD`, `_SEARCH`, `_STAGED_SUSPEND`). Byte-identical. Effort S per group.
- **The `MTG_NO_*` names** (62) are the same kind of switch written backwards, so `MTG_NO_X=1` means off. The oldest guard adopted defaults from July and August (`MTG_NO_FLOAT_LEFTOVER`, `MTG_NO_ROCK_RAMP`, `MTG_NO_LETHAL_CUT`). Put them under the same rule rather than renaming them. Keep `MTG_NO_BATCH_PAY` and `MTG_NO_LINE_HOLD` until their uses in `test/` are checked.

### flags_b-8. Diagnostics: one switch for the self-checks, and retire finished probes
- COUNTED: 57 L-Z names end in `_VERIFY` (108 over the whole alphabet). Each has its own reader, and most have counters and a print block. Many diagnostics (marked below) are named nowhere outside `src/`.
- **Change:** (a) one shared `verify::On("PB_MIRROR_FOLD")` reader driven by `MTG_VERIFY=<list or all>`, so a single run can check every fold; today someone must know 57 names. (b) When a fold is settled, delete its check with its off switch. (c) Remove finished probes.
- **Candidates for (c)**, each named nowhere outside `src/` (COUNTED), so check with the owner of the work first: `MTG_NIV_ORDER_PROBE_HOLD`, `MTG_PAYLOAD_TRACE`, `MTG_PAYRANK_TRACE`, `MTG_PROVIDER_HOLD_PROBE`, `MTG_PROVIDER_HOLD_STATS`, `MTG_STRANDED_STATS`, `MTG_LAND_TWIN_STATS`, `MTG_LAND_TWIN_TRACE`, `MTG_PB_FOLD_X_DEBUG`, `MTG_PB_EXACT_WIDTH_DEBUG`, `MTG_PB_EXACT_WIDTH_STATS`, `MTG_SCALER_WALK_TRACE`, `MTG_MC_WALK_DIAG`, `MTG_P18_WALKDIAG`, `MTG_OWED_ACTS_JOINT_STATS`, `MTG_OWED_ACTS_JOINT_PAY_TRACE`, `MTG_RESTRICTOR_TRACE`, `MTG_SHADES_WINTURN_TRACE`, `MTG_SHADES_WINTURN_REAL_TRACE`, `MTG_PD_BESEECH_DEBUG`, `MTG_STOMPY_TUTOR_TRACE`, `MTG_WINLESS_DEBUG`, `MTG_LOOKOUT_TRACE`, `MTG_LIVE_PB_TRACE`, `MTG_SCORE_ROLLOUT_LOG`.
- 25 names, perhaps 300-500 lines (ESTIMATE, not measured). No play change. Risk: losing a tool someone still wants. Effort M for (a), S per handful for (c).

### flags_b-9. The Worldfire switches: 77 flags for single board shapes
- COUNTED: 77 distinct `MTG_WF_*` names, all on, plus ten `MTG_ORACLE_WF_*` in `ManaOracle.cpp`. About half are named in no test or script. `MTG_WF_HALBERDIER_BLUE_RESERVE` is read twice with the same default (`ManaPayment.cpp:14967`, `TurnSolver.cpp:117521`).
- 40 readers sit together at `TurnSolver.cpp:43724-43925`. The payment ones each test one exact hand and board; for example the block near `ManaPayment.cpp:14370` needs both tutors, three ready sources, two Sandstone Needles and one blue land.
- Other reports in this review cover the structure (`mana.md`, `TurnSolver_cpp_4.md`, `_6`, `_8`, `_9`). **My addition is only about the flags:** separate switches give 77 on/off choices nobody will test. Fold them into one per mechanism (payment reserves, order siblings, Bloom colour siblings, prepay skips, oracle surplus). One pooled A/B of those five then shows which groups earn their place, and it is the measurement needed before replacing any with a general payment rule.
- **Play:** folding switches is byte-identical; removing a group may move play. About 350 lines of readers go (ESTIMATE). Risk low for the fold; effort S-M.

### flags_b-10. Settled-on cost savers whose off switch can go
- COUNTED: of the 910 default-on flags, 29 have a comment nearby that mentions identical play, do not mention the USER there, and are named nowhere in `test/`, `scripts/`, `tools/` or `.claude/`. Removing the off side leaves default play unchanged.
- **Start with the cost-only ones:** `MTG_PAY_TREASURE_SKIP` (`ManaPayment.cpp:2672`), `MTG_PAY_BOUND` (`ManaPayment.cpp:15791`), `MTG_PAY_SCRATCH` (`TurnSolver.cpp:1529`), `MTG_M2_SKIP_EMPTY_APPLY` (`TurnSolver.cpp:8610`; I read this one: identical digests at four depths, -3.1%), `MTG_SPS_XMEMO` (16612), `MTG_TT_MULTI_DEDUP` (53107), `MTG_M2_EMPTY_FAST` (143492), `MTG_TRANCHE_VACSKIP` (148003), `MTG_TAP_MEMO_SKIP_EMPTY` and `MTG_TAP_MEMO_CAP` (`SpellEffects.cpp:4965-4966`).
- I read only the one marked, so read each comment before deleting: "byte-identical" may describe the off setting or a particular deck. Keep `MTG_MANA_CACHE` and `MTG_NOWIN_STORE_UNGRADED`; they are useful for finding cache bugs.
- About 10 flags, 100 lines (ESTIMATE). Risk low, effort S.

### flags_b-11. Comments that state the wrong default
A reader who trusts these will set up an A/B backwards. All are default ON in code while the comment header says OFF, except the viewer row.

| Flag | Code | Wrong comment |
|---|---|---|
| `MTG_SAC_OUTLET_PAY` | on, `SpellEffects.h:55306` | `SpellEffects.h:55160`: "DEFAULT OFF: MEASURED ... and REGRESSING". The USER turned it on 2026-10-31 (55305) |
| `MTG_VIEWER_EXECUTOR_FALLBACK` | **off**, `AIEngine.cpp:5255` | `AIEngine.cpp:5211` "default ON"; the same comment later says OFF and why |
| `MTG_SNOW_CAST_ORDER` | on, `DecisionProviders.cpp:12942` | 12901 "DEFAULT OFF"; corrected 40 lines lower |
| `MTG_SAC_OUTLET_POOL` | on, `TurnSolver.cpp:25977` | 25939; corrected lower down |
| `MTG_NESTED_EXH_PUTBACK` | on, `TurnSolver.cpp:158804` | 158782; corrected lower down |
| `MTG_M2_SKIP_EMPTY_APPLY` | on, `TurnSolver.cpp:8610` | 139062 |
| `MTG_PAYABLE_ORDER` | on, `ManaPayment.cpp:7390` | `ManaPayment.h:511` |
| `MTG_SAC_COLOR_FOLD` | on, `TurnSolver.cpp:43286` | `TurnSolver.h:4263` |
| `MTG_SAC_FODDER_SAME_LINE` | on, `EngineFlags.h:1883` | `TurnSolver.cpp:62273` |
| `MTG_PREPAY_SHRINK` | on, `TurnSolver.cpp:82449` | 82762 |
| `MTG_SCRY_SEARCH` | on, `TurnSolver.cpp:35271` | 118212 "opt-in" |
| `MTG_TUTOR_AXIS_RESOLVE` | on, `EngineFlags.h:2901` | `TurnSolver.cpp:35421` |
| `MTG_SNOW_CERT_TOKEN` | on, `DecisionProviders.cpp:64244` | 64197 |
| `MTG_PD_CAST_ORDER` | on, `DecisionProviders.cpp:38232` | `DecisionProviders.h:1121` |
| `MTG_ONEDROPBURN_ORDER` | on, `DecisionProviders.cpp:81040` | `DecisionProviders.h:2156` |
| `MTG_WALLS_GSZ_NO_JADDI` | on, `DecisionProviders.cpp:32263` | `DecisionProviders.h:6058` |
| `MTG_MAZE_SUMMIT_PAY_FIRST` | on, `DecisionProviders.cpp:83797` | `DecisionProviders.h:6793` |

- Also `DecisionProviders.cpp:17187`: "presence-tested, so =0 also disables" is no longer true; the read is now `EnvOn`.
- **Change:** state the default only at the reader and drop it elsewhere. A script can check this: it found these by looking for "default off" within 75 characters of the flag's name, with some false hits I removed by eye. Comments only; risk none; effort S.

## Off levers I could not settle
No verdict traced, so not proposed for deletion yet: `MTG_TAP_SCALED_LAST`, `MTG_TAP_TRIM`, `MTG_SAC_SPARE_ATTACKERS` ("measured ~zero" in `cast-order-rankings.md:1142`), `MTG_TUTOR_RANKED_DEFAULT` (read in two places, `DecisionProviders.cpp:2521, 37945`), `MTG_NEEDS_TAP_ORDER`, `MTG_LINE_C_HOLD` (parked), `MTG_ROOT_PUTBACK_WAVE` and `_WAVE6`, `MTG_NESTED_EXH_AXIS`, `MTG_PUTBACK_PRICE`, `MTG_PRICED_BUDGET` (prototype), `MTG_PAY_DEPLETION_HOLD` and `_WASTE*`, `MTG_P17_*`, `MTG_P18_LEAFFREE`, `MTG_SNOW_SCRY*`, `MTG_SNOW_ORDER_*_EARLY`, `MTG_NIV_ORDER_*`, `MTG_MARTYR_MAIN_SPLIT` and `_SPLIT_AMEND` (mixed results; the USER suggested the split), `MTG_ORDER_RANGE`.

## Live settings: keep
`MTG_UNPRUNED` / `MTG_UNPRUNE` (USER), `MTG_NC_SEARCH`, `MTG_SEARCH_BLIND_*`, `MTG_SHED_WORST` and `MTG_NONCLEANUP_SHED_WORST` (they bracket the discard axis), `MTG_PD_SECOND_MAIN`, `MTG_LADDER_VALUE_LEAF` (used by scripts), `MTG_TOP_RESOLVE` (global switch beside StompySurprise's adopted opt-in), `MTG_SOLVE_CHARGE`, `MTG_RSS_CAP_GB`, `MTG_SLOW_GAME_MS`, `MTG_SCORE_*`, and the cache-size knobs.

## Suggested order
1. flags_b-5 and flags_b-11: no play change, and they stop wrong measurements.
2. Batches A, B and C (2, 3, 4), one family per commit, one smoke run for the lot.
3. Put flags_b-6 and the expiry rule in 7 to the USER.
4. flags_b-10, then 8 and 9 once the active branches have landed, because they touch busy files.

## Coverage
- **Scanned in full by script:** every L-Z name in `src/`, `test/`, `scripts/`, `tools/`, `.claude/` and `docs/`; its default, readers and mentions; readers that nothing calls; table names with no environment read; comments that contradict the default.
- **Read:** a one-line summary of each of the 303 non-instrument default-off flags, and the code or verdict behind those in findings 1-6.
- **Skimmed:** `MTG_WF_*` and `MTG_ORACLE_*` (one line each), numeric knobs (names and defaults), instruments (names only).
- **Not reached:** the comments of most of the 910 default-on flags; whether each USER question was answered later; per-lever dates from history (one `git log -S` did not finish in two minutes and I stopped it). Line counts are estimates.
- **Process note:** I briefly wrote a helper script in `/tmp` and removed it, and three commands overran into the background before I stopped them. Nothing in the snapshot was changed.
