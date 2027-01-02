# int13k-g integration record (wip/ctl-int13kg)

Base: `wip/ctl-int13kf` 6fa7ac7463. Scope: cherry-pick the speed fan-out (spd-*) branches and the deferred
idea-wk-engine, resolve conflicts, four small post-merge commits (census unification, two USER-ruling items, the flag
table), union syntax check, struct-size / link-risk / duplicate scans. **No build and no games** (the parent builds).
Worktree `.claude/worktrees/ctl-int13kg`; scratch `build/scratch/int13kg/` (pick.sh, resolve_union.py, flags2.py,
flags_diff.txt, syntax.py, syntax_run*.sh, syntax_list*.txt, hdr/, pch/, logs/).

## Source ranges (each branch's own commits only)

All spd-* branches were cut from 6fa7ac7463. spd-remand carries spd-prunecyc's first two commits (61bf95c8d8, 6be8e51038,
same hashes) under its own 74d44fa221, so remand's commit was picked after prunecyc's three. idea-wk-engine was cut from
int13k-e 9e201dfc89 (`git log 9e201dfc89..origin/wip/idea-wk-engine` = 2 commits). Every origin tip equals the briefed tip
(checked 2027-01-02 ~13:25Z after `git fetch`).

| branch | tip picked | commits |
|---|---|---|
| wip/spd-prunefw | 69ae761539 | 3 |
| wip/spd-prunecyc | 1119050f7d | 3 |
| wip/spd-remand | 74d44fa221 | 1 (own; on prunecyc 6be8e51038) |
| wip/spd-pruneaggro | d28afb505b | 1 |
| wip/spd-model | d8ee9725c3 | 2 |
| wip/spd-adaptk | afbed5377e | 2 |
| wip/spd-latency | 5ef95684d9 | 2 |
| wip/idea-wk-engine | 3d4ce236b3 | 2 (base 9e201dfc89) |

## Picks (cherry-picked with `-x`, in this order)

| source | source commit | int13k-g commit | what |
|---|---|---|---|
| spd-prunefw | 13755f4afd | 1a757d4e10 | duelprune gate (PruneGate.{h,cpp}), duelconf confounder table (Confounders.{h,cpp}, src/cards/data/duel_card_confounders.json), generic categories (PruneCategories.{h,cpp}: LAND_CANON, TARGET_TWIN, EARLY_LAND_TAGS), opt-in JSON, census MTG_DUEL_PRUNE_CENSUS + CensusRoot in DuelRunner, scripts/duel_prune_census.py, test_duel_prunegate.cpp |
| | bbc4bceb1e | 861cfb07f9 | doc FETCH_CRACK_CANON + Q8 |
| | 69ae761539 | 265b4d6dbe | doc syntax result |
| spd-prunecyc | 61bf95c8d8 | 881e1e8aea | P1 MTG_DUEL_CYC_ULAMOG_OPP (+ _TOPK / _TOPK_FCAST), P2 MTG_DUEL_CYC_TAKE_FREE, P3 MTG_EE_FCAST_WAVE_WINDOWS, SpdPrunes.h, hooks CastTriggerTargetRestrict / CastTriggerOwnTargetsPruned, test_spd_prunecyc.cpp (conflict 1) |
| | 6be8e51038 | 639882d914 | EE {3,5} / Cyclone {4,6} thresholds confirmed (comments only) |
| | 1119050f7d | fe0db42030 | syntax note |
| spd-remand | 74d44fa221 | 1e537f7384 | P4 MTG_DUEL_CYC_SELF_REMAND, P2 confounder C3 (Confusion in the Ranks), test_spd_remand.cpp |
| spd-pruneaggro | d28afb505b | 5840f37b33 | AggroPrunes.h: 9 lossy prunes (OFF) + MTG_DUEL_STOMPY_NO_VICTIM_FOLD (ON, sound fold); hooks MultiBurnCreatureShortlist / SacCostVictimShortlist; Stompy thresholds {3,6}; test_duel_aggro_prunes.cpp (conflict 2) |
| spd-model | efd1f434fb | b2c33bbadc | MTG_DUEL_MODEL_TRACE (log only) [mdl-w] / [mdl-dec], DuelModelTrace.h, scripts/duel_model_*.py, test_duel_model_trace.cpp |
| | d8ee9725c3 | eeb689b163 | decision-start snapshot kept in a TakeTurn local |
| spd-adaptk | 9a4ee85703 | 2f47203a82 | MTG_NCK_EARLY / _VOTE / _K6 / _K0 / _IDLE_GUARD / _CENSUS, NcK.h, AIEngine s1_world + early decision, test_spd_adaptk.cpp (conflicts 3, 4) |
| | afbed5377e | 563a7d32f9 | sim.py + outputs (logs) |
| spd-latency | cbee3c86d5 | d917def053 | R1 MTG_DUEL_WORLD_LINE_CACHE (+ _VERIFY), TurnSolver::WorldLineCache / ReadScope, AIEngine slots, scripts/duel_latency_proj.py, test_spd_latency.cpp (auto-merged; see "inspected") |
| | 5ef95684d9 | a17ffaec8e | test helper rename |
| idea-wk-engine | 3d16d4e94f | b79b0dece0 | WK-D1 MTG_DUEL_BODYGUARD (Permanent::guard_chosen, 344 -> 352), WK-D2 MTG_DUEL_SWORDS_CAST, WK-D3 MTG_SOULBOND_DS_SEARCH (engine-wide), test_duel_wk_engine.cpp, test_accomplished_alchemist.cpp update (conflict 5) |
| | 3d4ce236b3 | 082ce23da1 | Permanent 352 measured, doc |
| (int13k-g) | | dd1c56d8ac | a. census unification (below) |
| (int13k-g) | | dec6adb1d1 | b. MTG_DUEL_MBURN_MOUNTAIN_FIRST: no 4-land cut-off (USER 12-31), test + doc |
| (int13k-g) | | a58a0783ff | c. unit test: LAND_CANON keep_fetch keeps ONE fetch; Cyclone opts in |
| (int13k-g) | | fcad8c2140 | removed a committed `logs/duel/ideas/adaptk/__pycache__/sim.cpython-312.pyc` |
| (int13k-g) | | 411bb9e366 | spd-prunecyc census fix: `fc_new_dominated` counted C1/C2 reopens (an `else` that should be `if (!reopen)`) -- log only |

## Conflicts and resolutions

1. **prunecyc (61bf95c8d8) / src/ai/HeuristicArm.h.** prunefw appended DUEL_PC_LAND_CANON, DUEL_PC_TARGET_TWIN,
   DUEL_PC_EARLY_LAND_TAGS; prunecyc appended DUEL_CYC_ULAMOG_OPP, DUEL_CYC_TAKE_FREE, EE_FCAST_WAVE_WINDOWS at the same
   end of the enum and of kNames. Union, HEAD first, the same order in the enum and the name table (the header's
   `static_assert(sizeof(kNames)/sizeof(kNames[0]) == COUNT)` ties the lengths; names are matched by position, so both
   lists were resolved in the same order). remand's DUEL_CYC_SELF_REMAND then applied cleanly after them.
2. **pruneaggro (d28afb505b) / HeuristicArm.h.** Its 10 slots (DUEL_MBURN_BLAZE_SHORTLIST ... DUEL_STOMPY_NO_VICTIM) appended
   after HEAD's 7. Union, HEAD first, both lists.
3. **adaptk (9a4ee85703) / HeuristicArm.h.** NCK_EARLY, NCK_EARLY_VOTE, NCK_EARLY_K6 appended last. Final order of the 20
   new slots: prunefw 3, prunecyc 3, remand 1, pruneaggro 10, adaptk 3. No code uses a slot's number (grep: every use is
   by enum name, `heurarm::Flag(slot, env)` / `SlotOf("MTG_...")`; COUNT only sizes arrays / loops).
4. **adaptk (9a4ee85703) / src/ai/AIEngine.cpp, the NC-K stage-1 loop (hand merge).** model (picked first) added, inside the
   sequential `for (int k = 1; k < K && !pw; ++k)` body, a per-world cost snapshot (`mdl_w0` at the top, `mdl_cost.push_back`
   at the end); adaptk turned that loop body into the lambda `s1_world(k)`, called for worlds 1..k_s1-1 and, after the early
   decision, for k_s1..K-1. Git moved model's top line into the lambda by itself; the end-of-body line conflicted with
   adaptk's lambda close + early-decision block. Resolution: the lambda ends with model's snapshot written at **index k**
   (`mdl_cost.resize(k+1, gap)` with gap = all -1, then `mdl_cost[k] = Delta(mdl_w0, now)`), followed by adaptk's block
   unchanged. World 0's cost stays at index 0 (pushed before world 0's search returned, as model wrote it). So each `[mdl-w]`
   line is keyed by its world index whatever order the early route runs worlds in; on an early stop (`agree` / `vote`) K
   shrinks to k_s1 and [mdl-w] prints k_s1 lines; worlds the adaptive loop adds later are not traced per world (as before:
   model never traced adaptive-loop worlds); the parallel-lane path still prints -1. adaptk's own `[nc-k] early` /
   `early-census` lines are keyed as the author wrote them (k0, floor, K, why). Both traces: `MTG_DUEL_MODEL_TRACE=1
   MTG_NCK_EARLY_CENSUS=1`.
5. **wk-engine (3d16d4e94f) / CMakeLists.txt + src/ai/DecisionProvider.h.** CMake: pruneaggro's and wk-engine's test lines
   at the same anchor, union. DecisionProvider.h: pruneaggro's MultiBurnCreatureShortlist / SacCostVictimShortlist and
   wk-engine's OffersLifegainRemovalCast at the same anchor, union (HEAD first); all three are defaulted virtuals.

**Auto-merged and inspected:**
* spd-latency's AIEngine.cpp hunks landed on adaptk's shape correctly: its `seq_glc[k] = WorldLineCache::Take()` sits inside
  `s1_world` (seq_glc is sized with the FULL K before the early decision, so every world k < K fits); after an early stop
  `slots` is sized with the shrunk K and reads seq_glc[kk] for kk < K only; worlds an escalation adds later have no slot and
  `WorldLineCache::Slot(k)` is bounds-checked (returns nullptr), which is the author's stated behaviour.
* DuelBase.h: prunefw (PruneGate / PruneCategories includes, EarlyLandForced census, OpponentPunishesLandDrop(why),
  LandPlayOffered -> LAND_CANON) and wk-engine (duelprov::RealDuelState, DuelSwordsCastOn, OffersLifegainRemovalCast) touch
  different lines; no duplicate. MidrangeBurnDuel::LandPlayOffered -> DuelBase (LAND_CANON) -> aggro's Mountain-first: a
  composition of restrictions, all OFF.
* TurnSolver.cpp (prunecyc CTT width, pruneaggro Natural Order victims, latency cache, wk-engine Bodyguard / Swords / soulbond),
  SpellEffects.h (prunecyc, pruneaggro FixedBurnCandidates, wk-engine), OpponentResponses.{h,cpp} (wk-engine GuardActiveOptions
  on int13k-f's mill / mburn / delver additions), DuelRunner.cpp (prunefw CensusRoot + wk-engine), DuelWire.cpp (wk-engine
  guard_chosen on MTG_PERM_FIELDS), CMakeLists (other test lines).
* WK-D2 (own-turn Swords in a duel, MTG_DUEL_SWORDS_CAST ON) is distinct from int13k-f's idea-s2-wknights off-turn
  Swords/UA (MTG_DUEL_OFFTURN_EXILE_REMOVAL, OFF); both can coexist (different windows). `duelprov::RealDuelState`
  (wk-engine, DuelBase.h) and `wkduel::RealDuel` (int13k-f, WhiteKnightsDuel.cpp) are different symbols.

## Post-merge commits

**a. Census unification (dd1c56d8ac, +86/-17 lines; < 150, so done rather than documented).** Before: two readers of
MTG_DUEL_PRUNE_CENSUS and three formats -- the gate's root records (`[prune-census] job= gi= round= side= cat= n= ...`,
parsed by scripts/duel_prune_census.py), SpdPrunes.h's exit counters (`[spd-prune-census*]`), and AggroPrunes.h's per-call
line **under the same `[prune-census]` tag with a different key set** (`prune= site= before= after= applied=`), which the
script would have read as records with no `cat`. Now:
* `duelprune::NoteCount(cat, evals, narrowed, reopened)` (PruneGate.h/.cpp): feeds the calling thread's CensusRoot counts
  (the half-turn's `[prune-census-sum]`) and new process totals, printed at exit as one
  `[prune-census-total] cat= evals= would_narrow= reopened=` line per category. The gate's own Decide categories feed the
  totals too (Record).
* `spdprune::CensusOn` and `aggroprune::CensusOn` return `duelprune::CensusOn()` (one reader).
* SpdPrunes sites call NoteCount: `cyc_self_remand` (SelfRemandCut; reopened = exception kept), `cyc_ulamog_opp`
  (UlamogRestrict; reopened = K1/K2), `cyc_take_free` (FreeCastTakeDominated), `ee_fcast_wave_windows`
  (EnchantedEveningDuel). Their detailed `[spd-prune-census*]` exit lines stay.
* `aggroprune::Census` calls NoteCount (cat = the lever's name, e.g. `MERFOLK_ISLAND_SHORTLIST`; it is only called on a
  would-narrow, so evals = narrowed = 1 per call; aggro reopens are not counted) and its per-call line is now tagged
  `[prune-census-site]`.
* scripts/duel_prune_census.py prints a `-- totals <cat> (all threads, every route)` block; doc note in
  duel-spd-pruneaggro.md. Log only: play is unchanged with or without the env.

**b. USER ruling 12-31 "Mountain over Fiery Islet always" (dec6adb1d1).** `aggroprune::MountainFirstOffered` lost the
`lands >= 4 && !opp.punishes_nonbasics` reopen (the colour-need reopen, item 11's "unless I need the other colour", stays).
MTG_DUEL_MBURN_MOUNTAIN_FIRST stays DEFAULT OFF. Test now asserts the Islet is held at 4 and at 8 lands, with and without
nonbasic hate; doc 2.9 and Q1 updated (Q1 marked answered).

**c. USER ruling 01-02 (verbatim): "To be fair fetch lands are also quite a bit different for decks like Cyclone that modify
the topdeck. However, which fetch land doesn't matter again. It is more that it is a fetch land or a normal land." (a58a0783ff).**
Verified in code, no change needed: `duelprune::LandCanon` keeps the untapped pick `us`, the tapped pick `t` and, with
keep_fetch, ONE fetch `f = best(fetch rank)` (tie-break: fetch types, colour score, name -- deterministic); other fetches
are not kept (unless a confounder reopens the whole menu). src/cards/data/duel_prune_optin.json: `CycloneDuel: land_canon
{keep_fetch: 1}` (also EE, Merfolk, MBurn, Delver, Mill). Added TEST_CASE "int13k-g: LAND_CANON keep_fetch keeps ONE
fetch ..." in test_duel_prunegate.cpp: hand Island + Scalding Tarn + Polluted Delta + Steam Vents + Brainstorm (Island on
the battlefield, Stompy opponent) -> keep = Island, Steam Vents and exactly one fetch (3 of 4), the same fetch with the hand
reversed; keep_fetch 0 -> no fetch; shipped file: OptedIn(CycloneDuel, land_canon) and keep_fetch == 1.
*Note for the USER / parent:* Cyclone's Myriad Landscape is classed `tapland` in the confounder table (it shuffles later
via its activation, but it is not a `fetch`), so under LAND_CANON it competes for the TAPPED slot (TappedRank: tapland 1
beats a shock 3), not the fetch slot. If the USER counts Myriad as "a fetch land" for the top-deck distinction, it needs
the fetch class (or a Cyclone-specific keep). Default taken: left as tapland (the table author's classification).

## Flag defaults (6fa7ac7463 vs int13k-g tip)

Whole-tree scan of every `EnvOn/EnvInt/EnvDouble("MTG_...", default)` under src/ at both commits
(`build/scratch/int13kg/flags2.py`, `flags_diff.txt`): 2904 flags at int13k-f, 2936 at int13k-g: 32 additions, no changed
default, no removals. Cross-checked against every `"MTG_..."` literal added in the diff: the only extras are two path
overrides read with getenv, MTG_DUEL_CONFOUNDERS_FILE (Confounders.cpp) and MTG_DUEL_PRUNE_OPTIN_FILE (PruneGate.cpp).
heurarm slots: 20 (conflicts 1-3).

| flag | default | read at | branch | class |
|---|---|---|---|---|
| MTG_DUEL_PC_LAND_CANON | OFF | ai/duel/PruneGate.cpp LandCanonOn (+ heurarm, + opt-in) | spd-prunefw | lossy prune |
| MTG_DUEL_PC_TARGET_TWIN | OFF | PruneGate.cpp TargetTwinOn | spd-prunefw | sound-fold candidate (call sites owed; OFF until identity run) |
| MTG_DUEL_PC_EARLY_LAND_TAGS | OFF | PruneGate.cpp EarlyLandTagsOn (only inside MTG_DUEL_EARLY_LAND, OFF) | spd-prunefw | punisher test from tags |
| MTG_DUEL_PRUNE_CENSUS | OFF | PruneGate.cpp CensusOn (SpdPrunes.h / AggroPrunes.h now read it through this) | spd-prunefw (+ prunecyc, pruneaggro) | log only |
| MTG_DUEL_CYC_ULAMOG_OPP | OFF | ai/duel/CycloneDuel.cpp UlamogOppOn | spd-prunecyc P1 | lossy prune |
| MTG_DUEL_CYC_ULAMOG_TOPK | 0 | CycloneDuel.cpp UlamogTopK | spd-prunecyc P1 | lossy (0 = off) |
| MTG_DUEL_CYC_ULAMOG_TOPK_FCAST | 0 | CycloneDuel.cpp UlamogTopK (in forecasts) | spd-prunecyc P1 | lossy (0 = off) |
| MTG_DUEL_CYC_TAKE_FREE | OFF | CycloneDuel.cpp TakeFreeOn | spd-prunecyc P2 | lossy prune |
| MTG_EE_FCAST_WAVE_WINDOWS | OFF | ai/duel/EnchantedEveningDuel.cpp FcastWaveWindowsOn | spd-prunecyc P3 | lossy (forecast model) |
| MTG_DUEL_CYC_SELF_REMAND | OFF | CycloneDuel.cpp SelfRemandOn | spd-remand P4 | lossy prune |
| MTG_DUEL_MBURN_BLAZE_SHORTLIST | OFF | ai/duel/AggroPrunes.h | spd-pruneaggro | lossy prune |
| MTG_DUEL_MBURN_MOUNTAIN_FIRST | OFF | AggroPrunes.h (no land cut-off since dec6adb1d1) | spd-pruneaggro | lossy prune |
| MTG_DUEL_MBURN_WINDOW_MUSTKILL | OFF | AggroPrunes.h | spd-pruneaggro | lossy prune |
| MTG_DUEL_MBURN_FIREBLAST_HOLD | OFF | AggroPrunes.h | spd-pruneaggro (USER proposal 01-02) | lossy prune |
| MTG_DUEL_MDFC_LAND_LAST | OFF | AggroPrunes.h | spd-pruneaggro | lossy prune |
| MTG_DUEL_MERFOLK_ISLAND_SHORTLIST | OFF | AggroPrunes.h | spd-pruneaggro | lossy prune |
| MTG_DUEL_MERFOLK_IMAGE_SHORTLIST | OFF | AggroPrunes.h | spd-pruneaggro | lossy prune |
| MTG_DUEL_MERFOLK_HEX_VICTIM | OFF | AggroPrunes.h | spd-pruneaggro | lossy prune |
| MTG_DUEL_STOMPY_NO_VICTIM | OFF | AggroPrunes.h | spd-pruneaggro | lossy prune |
| **MTG_DUEL_STOMPY_NO_VICTIM_FOLD** | **ON** | AggroPrunes.h StompyNoVictimFoldOn | spd-pruneaggro | **sound identity fold** (functionally identical one-drop elves in identical state = one Natural Order victim; unit-tested in test_duel_aggro_prunes.cpp) |
| MTG_DUEL_MODEL_TRACE | OFF | duel/DuelModelTrace.h TraceOn | spd-model | log only |
| MTG_NCK_EARLY | OFF | ai/NcK.h EarlyOn | spd-adaptk | scaling futures (needs data + USER; relaxes K>=8 only when agreeing) |
| MTG_NCK_EARLY_VOTE | OFF | NcK.h EarlyVoteOn | spd-adaptk | needs MTG_NCK_EARLY |
| MTG_NCK_EARLY_K6 | OFF | NcK.h (K0 = 6 per job) | spd-adaptk | needs MTG_NCK_EARLY |
| MTG_NCK_EARLY_K0 | 4 | NcK.h EarlyK0 | spd-adaptk | parameter of an OFF lever |
| MTG_NCK_EARLY_IDLE_GUARD | ON | NcK.h EarlyIdleGuardOn | spd-adaptk | sub-switch, read only under MTG_NCK_EARLY (inert while OFF) |
| MTG_NCK_EARLY_CENSUS | OFF | ai/AIEngine.cpp | spd-adaptk | log only |
| MTG_DUEL_WORLD_LINE_CACHE | OFF | ai/TurnSolver.cpp WorldLineCache::On | spd-latency R1 | sound re-price (OFF until its verify run) |
| MTG_DUEL_WORLD_LINE_CACHE_VERIFY | OFF | TurnSolver.cpp VerifyOn | spd-latency R1 | diagnostic (byte-identical to off) |
| **MTG_DUEL_SWORDS_CAST** | **ON** | ai/duel/DuelBase.h DuelSwordsCastOn | idea-wk-engine WK-D2 | ON upstream: completeness fix, duel only |
| **MTG_DUEL_BODYGUARD** | **ON** | core/SpellEffects.h (GuardChoiceLive) | idea-wk-engine WK-D1 | ON upstream: completeness fix, duel only |
| **MTG_SOULBOND_DS_SEARCH** | **ON** | core/SpellEffects.h | idea-wk-engine WK-D3 | ON upstream: no-greedy fix, **ENGINE-WIDE (moves goldfish)** |

**Default ON, all allowed by the brief:** MTG_DUEL_STOMPY_NO_VICTIM_FOLD (a sound fold with its identity test),
MTG_NCK_EARLY_IDLE_GUARD (a sub-switch of an OFF lever: inert), and wk-engine's three (already ON upstream). Every lossy
lever is OFF. MTG_DUEL_EARLY_LAND unchanged (OFF).

## Struct sizes

| struct | assert | value | where | changed by |
|---|---|---|---|---|
| Permanent | Dominance.h:263 `static_assert(sizeof(Permanent) == 352)` and DuelWire.cpp:217 `static_assert(sizeof(Permanent) == 352, ...)` | **344 -> 352** | both asserts updated consistently by wk-engine (b79b0dece0); no other assert on sizeof(Permanent) in src/ or test/ (grep; the remaining "344" mentions are history comments) | WK-D1 `int guard_chosen` after must_block_source (no pad was left; 4 pad bytes now follow it, free for the next int) |
| Player | Dominance.h `== 256` | 256 | unchanged (no pick touches Player) | -- |
| GameState | Dominance.h `== 2264` | 2264 | unchanged (no pick touches GameState) | -- |
| StackEntry | DuelWire.cpp `== 424` | 424 | unchanged | -- |
| Card / ManaPool | DuelWire.cpp `== 136` / `== 44` | unchanged | | -- |

guard_chosen is on the duel wire (DuelWire.cpp MTG_PERM_FIELDS `X("guard_chosen", guard_chosen, int)`) and folded
nonzero-gated into the Dominance / sim keys, so every key is byte-identical when it is 0 (every card but Dauntless
Bodyguard). The +8 bytes per permanent cost copy bandwidth, and the two byte-size estimates that scale with
sizeof(Permanent) (ManaOracle.cpp:3683, TurnSolver.cpp:83152 memory accounting) read 8 bytes more per permanent: if any
cap or eviction keyed on those byte counts is result-relevant, goldfish / duel digests could move for that reason alone
-- the byte-identity run below is the check.

## Syntax check

`g++ -std=gnu++20 -fsyntax-only` through the small-job lane (`scripts/box_lane.sh --slots 2 --cap-gb 6`, 2 jobs;
TurnSolver.cpp last), with ctl-int13kf's Release compile_commands (`build/wt/ctl-int13kf/compile_commands.json`), the
src/ and test/ include paths rewritten to the ctl-int13kg tree (`build/scratch/int13kg/syntax.py`). The test PCH
`-include .../cmake_pch.hxx` is replaced by a plain copy of the same header (`build/scratch/int13kg/pch/`, no `.gch` beside
it), so every test TU parses the int13kg headers, never int13kf's precompiled ones. A file with no entry borrows a template
entry (a unit test's for test/ files and header TUs, CycloneDuel.cpp's mtg-core entry for new src/ files).
Set (49 + 1 re-check): every changed .cpp under src/ and test/ (AIEngine, DecisionProviders, ManaOracle, ManaPayment,
TurnSolver, Confounders, CycloneDuel, EnchantedEveningDuel, MerfolkDuel, MidrangeBurnDuel, OpponentResponses,
PruneCategories, PruneGate, StompyDuel, CardDatabase, DuelChannel, DuelRunner, DuelWire; the 10 changed tests) plus one TU
per changed header (`build/scratch/int13kg/hdr/zz_*.cpp`, 21 headers: DecisionProvider, Dominance, HeuristicArm, NcK,
TurnSolver, AggroPrunes, Confounders, CycloneDuel, DuelBase, EnchantedEveningDuel, MerfolkDuel, MidrangeBurnDuel,
OpponentResponses, PruneCategories, PruneGate, SpdPrunes, StompyDuel, CardDatabase, Permanent, SpellEffects,
DuelModelTrace). DuelBase.h's template is instantiated by the five touched provider TUs.

* **Run 1** (tree at fcad8c2140, i.e. everything but the census counter fix): 46 OK, 3 "no compile command" (the three new
  src/ files; the compile db predates them) -- `SYNTAX DONE bad=3`, rc=1 2027-01-02T14:02:46Z, logs
  `build/scratch/int13kg/logs/syntax/`. TurnSolver.cpp, AIEngine.cpp, DuelRunner.cpp, DuelWire.cpp and every test clean.
* **Run 2** (with the mtg-core template fallback; Confounders.cpp, PruneCategories.cpp, PruneGate.cpp, and CycloneDuel.cpp
  again after 411bb9e366): **`SYNTAX DONE bad=0`**, logs `build/scratch/int13kg/logs/syntax2/`.
* **Result: every file clean at the tip.** The struct-size asserts compiled: the Dominance.h TU (Player 256, GameState 2264,
  **Permanent 352**) and DuelWire.cpp (**Permanent 352**, StackEntry 424, Card 136, ManaPool 44); HeuristicArm.h's
  enum / name-table static_assert with the 20 new slots. A syntax check does not catch link errors: see below.

## Link-risk and duplicate scans

* **Definitions vs declarations (anonymous-namespace risk).** Every new out-of-line function declared in a changed header
  was located and its enclosing namespace read with `build/scratch/int13ke/nsat.py`: duelconf:: (Find, Info, Parse,
  SetTableForTest, TagName, LandClassName, Narrowable, StripOpp, Ctx::CanRespondNow, Build, BuildFromList, Describe) in
  Confounders.cpp `['ns:duelconf']`; duelprune:: (LandCanon, LandCanonOffered, TwinTargetReps, TargetTwinFilter,
  EarlyLandPunisherByTags x2, NoteEarlyLand) in PruneCategories.cpp and (ReasonName, ReasonText, Decide, CensusOn,
  NoteCount, LandCanonOn, TargetTwinOn, EarlyLandTagsOn, OptedIn, OptParam, SetOptInForTest, CensusRoot ctor/dtor,
  RootSig) in PruneGate.cpp, all `['ns:duelprune']`; TurnSolver::WorldLineCache::{On, VerifyOn, Take, ctor, Slot},
  WorldLineCacheReadScope ctor/dtor, WorldLineCacheProbeForTest at global scope (class members); opresp::GuardActiveOptions
  `['ns:opresp']`; the new CycloneDuel (16), EnchantedEveningDuel (1), MerfolkDuel (3), MidrangeBurnDuel (4), StompyDuel (2)
  member definitions at global scope. None `static`, none anonymous. SpdPrunes.h, AggroPrunes.h, NcK.h and
  DuelModelTrace.h additions are header `inline`; a scan of added namespace-scope header lines found no non-inline
  function definition (ODR-safe).
* **Test forward declarations:** the only one in the new tests is `duel::DuelLeafHeldCounterForTest`
  (test_spd_remand.cpp:33), defined in DuelRunner.cpp:7321 in `['ns:duel']` (pre-existing, from s10fix-counterhold):
  external linkage. Every helper the new tests define is inside the test's own anonymous namespace (scan of column-0
  definitions in all 8 new test files), so no cross-TU duplicate symbol.
* **CMakeLists:** no source listed twice (`grep` of every `src/|test/...cpp` entry, `uniq -d` empty); each of the 8 new tests
  (test_duel_prunegate, test_spd_prunecyc, test_spd_remand, test_duel_aggro_prunes, test_duel_model_trace, test_spd_adaptk,
  test_spd_latency, test_duel_wk_engine) listed exactly once; new sources Confounders.cpp, PruneGate.cpp,
  PruneCategories.cpp in mtg-core once each.
* **Duplicate TEST_CASE names:** only three "Spell Pierce: ..." names shared by test_spell_pierce.cpp and
  test_indestructible_control.cpp, both already at int13k-f (pre-existing, not from this merge; doctest keys cases by
  file + line, so they do not collide).

## Validation plan (for the parent, after `./build.sh` of wip/ctl-int13kg)

1. **Unit tests** (TEST_CASE prefixes, counts): `spd-prunefw:*` + `int13k-g:*` (test_duel_prunegate, 13),
   `spd-prunecyc*` (test_spd_prunecyc 4 + test_spd_remand's "spd-prunecyc P2 C3" 1), `spd-remand*` (9),
   `spd-pruneaggro*` (8), `model trace*` (3), `spd-adaptk*` (7), `World line cache*` (4), `WK-D1*` / `WK-D2*` / `WK-D3*`
   (test_duel_wk_engine 12), `s12fix-manaland*` (5; Stompy {3,6}), test_accomplished_alchemist (Silverblade now fanned under
   MTG_SOULBOND_DS_SEARCH), then the whole suite (the int13k-f idea tests `idea-*`, `S2-MILL*`, `8RACK*`, `WK*`,
   `s12fix-fullresume:*` included).
2. **Byte identity of the current 5 vs int13k-f** (EE, Stompy, Merfolk, Cyclone, MBurn; the int13k-f sanity manifest, same
   seeds), all new flags at default. Expected identical: every new lossy lever is OFF, the census / trace / world-line cache
   are OFF, and the ON additions are inert for these lists except one: Stompy's NO_VICTIM_FOLD collapses functionally
   identical one-drop elves as Natural Order victims -- a sound fold, but under a finite budget the freed work is spent
   elsewhere, so a Stompy game that casts Natural Order with two identical elves out may move (expected, and acceptable
   for a sound fold: it is not evidence of a merge error). wk-engine's cards are in none of the five lists; guard_chosen is 0
   everywhere. If something moves, attribute with `MTG_DUEL_STOMPY_NO_VICTIM_FOLD=0`, then `MTG_SOULBOND_DS_SEARCH=0 MTG_DUEL_BODYGUARD=0
   MTG_DUEL_SWORDS_CAST=0`; a residual difference with all of those at 0 points at the Permanent size (memory-accounting
   estimates) or a merge error.
3. **Census run** on the set-11 pairings: `MTG_DUEL_PRUNE_CENSUS=1 MTG_NCK_EARLY_CENSUS=1 MTG_DUEL_MODEL_TRACE=1` (all log
   only, so the games must equal the defaults run). Then `python3 scripts/duel_prune_census.py <batch.err>` (gate records,
   cut_chosen per category, `-- totals` block covering the spd-prunecyc / spd-remand / spd-pruneaggro prunes), the
   `[spd-prune-census*]` and `[prune-census-site]` detail lines, `[nc-k] early-census` lines (spd-adaptk's stop / split /
   idle shadow verdicts) and `[mdl-w]` / `[mdl-dec]` lines for `scripts/duel_model_extract.py`.
4. **R1 verify** (spd-latency): EE vs Stompy, the author's repro (`meas.json`), `MTG_DUEL_WORLD_LINE_CACHE_VERIFY=1` vs
   default: expected digest **26af66938b3f61f1** on both and `MATERIAL=0` in the verify lines (byte-identical, redone units
   reported).
5. **wk-engine goldfish validation (before any of it lands on a shared branch):** WK-D3 (MTG_SOULBOND_DS_SEARCH, engine-wide)
   moves goldfish play for **White Knights and Knights**: held-out goldfish A/B `MTG_SOULBOND_DS_SEARCH=0` vs default on
   both decks, every slower game recovered at `--depth 8 --budget-ms 0`, deck aggregate net <= 0, then the smoke /
   regression GT accept through the normal flow (and the overnight at its next periodic run). D1 / D2 are duel-only (their
   goldfish paths are gated off by construction; the same smoke proves it). The Permanent size change applies to every deck,
   so run smoke byte-identity for the other decks too.

## Open items for the parent (not blocking)

* wk-engine ON flags are as upstream; WK-D3 needs the goldfish validation above before landing anywhere shared.
* Myriad Landscape's class for Cyclone's fetch-vs-normal distinction (post-merge c, note) -- a USER question if the USER
  counts it as a fetch land.
* spd-remand's stated gap (exceptions (b)/(c): no site offers own-object Remand in ExchangeMenu) and every branch's own
  USER questions are in their docs; not restated.
