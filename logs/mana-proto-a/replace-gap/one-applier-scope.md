# One applier: can the executor play the chosen line through the search's apply? (2026-12-20)

This is read-only scoping. No source, default, profile, ground truth or reference changed. No build, no engine run.
Code read: worktree `mana-proto-a-payfix`, HEAD `12aa7c849`, HEAD:src `59f53dff` (the S10 tree). With A's flags off,
its native paths are the merge-base's. Inputs read first: [`report.md`](report.md) and [`class-c-split.md`](class-c-split.md).
Repo history read: `docs/design/rollout-executor-lockstep.md` and `docs/design/code-pruning-and-refactor-backlog.md`
(§C1) on `origin/phase-1-2-deck-analyzer`. Line numbers below are in the payfix tree.

## Bottom line

* **Feasible, and partly in place already.** The search's applier (`ApplyPlanDirect`) already mutates the REAL game
  state on six executor routes. Two of them are autonomous and GT-producing: Hinata's second-main re-solve (M2 fixpoint
  mode 2) and the stranded-kill scan. Human play applies every committed segment this way. So the real-only machinery
  (the 45 viewer choosers and sinks, the reveal logger, the post-phase pins) already works from inside the apply. Both
  appliers handle the same 40 `Action::Kind`s.
* **Three appliers, not two.** The executor resolves a main-phase cast as `CastSpellFromHand` → stack →
  `GameEngine::ResolveStack` → `EffectHandler::Resolve` → SBA. The search's `apply_one` resolves it inline (lines
  83059-86610, about 3,550 lines). `TurnSolver.cpp` mentions `EffectHandler` 52 times and calls it 0 times; every
  mention is a "mirror"/"lockstep" comment. Leaf effects (`EnterBattlefield`, `ScryTop`, `PerformDrawX`, ...) are
  shared through `SpellEffects.h`. The dispatch and its order are not. With one applier, the real game would resolve
  main-phase casts through `apply_one`. That is the largest play-moving part of the migration.
* **Twin comments are almost all class A.** In a systematic 1-in-8 sample of the executor's twin blocks, all 48 in-scope
  blocks are duplicated identical logic. 23% of them carry a story of a past divergence; 17% already delegate to a shared
  body. B and C items are not labelled "twin": they were found by code markers. They are few (5 B, 6 C), and each has a
  natural boundary.
* **The record/replay layer is where the twins break.** The repo's lockstep catalogue lists 20 divergence classes. Ten
  of them are in the executor's replay of breakpoint continuations recorded by the search: about 1,300 executor lines
  (`replay_recorded`, `resolve_draw_breakpoint`, site 9, the pod chain). One applier deletes that layer, because the
  executor would derive continuations the way the search does. In A's history, 9 of the 13 class-c rows were the same
  shape: the search and the executor installed different payers.
* **Byte-identical first step: YES.** Steps 0 and 1 below (a shadow census, then logging plumbing inside the apply) are
  measurement and plumbing only, provable by smoke digest equality. The census then names, per job, which games the
  cutover would leave byte-identical. The cutover itself is a play change and moves GT wherever the census finds a
  difference.
* **Effort: about 1 week to a measured go/no-go; 5-8 weeks of agent time for the whole migration.** The second
  figure is uncertain, and the census replaces it with a count. Precedent: the seven C1 twin unifications of 2026-07-30
  each took about a day and were byte-identical. But each had ≥ 80% identical lines. TakeTurn/ApplyPlanDirect had 307
  identical non-comment lines of 1,357 / 1,796 in July and are now ~6,700 / ~9,700 lines. The backlog doc calls this
  pair "last, and probably never as a single step".

## 1. Inventory: what the executor does vs what `ApplyPlanDirect` does

### 1.1 The pieces

| piece | executor (AIEngine.cpp unless noted) | search / rollout (TurnSolver.cpp) |
|---|---|---|
| entry | `TakeTurn` 3711-10417 (~6,700 lines). Root solve / commit selection 4651-5500; human branch 4015-4630; applier ~5500-10417 | wrapper `ApplyPlanDirect` 80885 (A order realisation, A certificate, post-combat tail split); `ApplyPlanDirectBody` 80961-90678 (~9,700) |
| one cast | `cast_by_name` 5881 (152 lines), `cast_alt`, `cast_from_graveyard` → `CastSpellFromHand` 11182-12400 (~1,220) → stack → `GameEngine::ResolveStack` → `EffectHandler::Resolve` (EffectHandler.cpp 1,848 lines) → miracle → SBA → legend rule | `apply_one` 83059-86610 (~3,550): pays, then resolves inline, and does its own SBA / legend-rule checkpoint |
| payment | `AIEngine::TapForCost` → `TapForCostShared(..., &available, honor_legacy_cco=false)` | `TapForCostDirect` → `TapForCostShared(..., nullptr, true)` (73075) |
| board activations | `exec_trailing_activations` 7579-8973 (~1,400, incl. the site-7 pod chain) | `apply_trailing_activations` |
| draw breakpoint, searched | `resolve_draw_breakpoint` 6878-7550 (672) indexes `EnumerateBreakpointPlans`, the SHARED list | `bp_searched_plan` 82273 indexes the same list |
| breakpoint, committed and recorded | `replay_recorded` 6446-6757 (311) replays `plan.breakpoint_actions` | records them (`out_breakpoint`) |
| site 9 (post-entry activation) | 10000-10232 | in the deferred loop |
| land, Karoo, slots | `TryPlaySpecificLand` (logs), `exec_play_deferred_*`, `exec_slot_hook` | `PlayLandByName`, `play_deferred_karoo`, `slot_hook` (shared `PlayLandFromHand` since C1 unit 6) |
| cast order | opaque and clean loops 9400-9834 | `apply_plan_actions` (shared comparators since C1 unit 3) |

The executor calls 126 distinct `TurnSolver::` helpers from TakeTurn and CastSpellFromHand. Much of the twinning has
already been factored into shared bodies. What remains duplicated is mostly the *sequencing* around those bodies.

### 1.2 Census of twin comments

Counts in the payfix tree (`grep -c twin`): AIEngine.cpp 289 lines, TurnSolver.cpp 1,101 (the brief's 289 / 1,089 are
the proto-a tree). Grouped into comment blocks that mention twin / lockstep / mirror: AIEngine 410 blocks, TurnSolver's
apply body 341. Many TurnSolver twin comments elsewhere are unrelated: fold twins, enumerator-vs-gate twins, turn-step
twins with GameEngine.

**Themes** (keyword classifier over the 372 executor-side twin lines that name the other applier; heuristic):

| theme | lines |
|---|---|
| payment, holds, line scopes | 104 |
| breakpoint / continuation / record-replay | 91 |
| land drop / Karoo / positions | 43 |
| searched pins and sub-decisions (tutor, put-back, scry, Vial, targets) | 33 |
| trailing activations / equip / sac outlets | 27 |
| hand / staged / section windows | 20 |
| cast order / sequencing | 16 |
| other | 37 |

A further 14 executor lines and 184 TurnSolver lines name `EffectHandler` / `ResolveStack` as the twin. That is the
resolution layer of §1.1.

**Class, by systematic sample** (every 8th executor block, 52 blocks, each read by hand):

| class | blocks | note |
|---|---|---|
| (A) identical logic duplicated | **48 of 48 in scope** | 11 of them (23%) record a past divergence (e.g. 5574 ETB dig order "used to run first", 6488 / 7226 continuation traits for the mirrorwing gi43 class, 8335 repeat loop "[fd-diverge]", 10108 Vial puts "realised WITHOUT the put"). 8 (17%) already delegate to a shared body (`ApplyActivatePump`, `ApplyPutFromHand`, `PerformSacrificeLandCost`, `PlanTraits` builder, ...) |
| (B), (C), (D) | 0 | not labelled as twins; see §1.3 |
| out of scope | 4 | mulligan bottoming (2), the d0 runner (1), combat (1) |

TurnSolver side, every 9th apply-body block (38): the same picture, plus resolution twins ("Mirrors
EffectHandler::ResolveDrawSpell", "lockstep twin of EffectHandler::EnterBattlefield") and one documented asymmetry
kept on purpose (89136: the put arm deliberately gets no partition, because the executor's put branch arms no
deferred re-solve).

### 1.3 The B, C and D items (found by code markers, not twin comments)

**(B) executor-only by necessity: 5 items.**

| # | item | evidence | in a one-applier world |
|---|---|---|---|
| B1 | **Game log and play digest.** The executor logs every cast, land and activation through `m_logger` (74 references in TakeTurn; `LogCastSpell` in CastSpellFromHand; `LandPlay` `opts.logger`). The digest folds that stream (GameLogger.h:180). | `ApplyPlanDirect` logs no cast or land: there is no `LogCastSpell` / `LogPlayLand` outside AIEngine.cpp and LandPlay.cpp. Only shared helpers log reveals and draws, through the thread-local `g_reveal_logger`. | A logging hook inside the apply, null in search (same pattern as `g_reveal_logger` / `RevealLogPause`) |
| B2 | **Human viewer.** External-chooser segment loop 4015-4630; 45 play choosers and sinks; 15 `HumanPlayActive()` branches in TakeTurn; 63 in the apply body | Already applies through `TurnSolver::ApplyPlan` (§2). In human play the apply does not arm breakpoints (`!s_human_play` gates at 82161, 83165, 84616, 85110, ...); the segment loop re-asks after a draw instead | Unchanged |
| B3 | **Fresh-budget re-solves.** 15 `SolveWithLookahead` / `Solve` call sites in TakeTurn: root, the no-commit fallback (5141), unsearched or estimate breakpoints (7130 / 7159, pod 7917 / 7928), M2 mode 2 (3227) | 7094: "the rollout twin keeps the greedy ... realized-vs-scored can now diverge on these 8-in-50 continuations, in the conservative direction". A deliberate realised ≠ scored | A continuation hook in `bp_searched_plan` that calls the host's re-solve on the real state |
| B4 | **Blind search** (`gamesetup::BlindSearchSalt`, default off; 13 references) | Continuations are re-solved against the real reveal; no committed line past this phase; `BlindDrawChooser` at real resolution | Same hook as B3 |
| B5 | **Commit bookkeeping and diagnostics.** `m_committed_line` pop and verify, the FD oracle, `execgreedy` census (14), traces (62), line-pay audit, turn census | Real-game only by definition | Stays in TakeTurn around the apply call |

Under the default (clairvoyant) search, a mid-line draw is **not** hidden information. The search applies on a copy of
the real state, so it draws the same card the real game will (blind search is off by default: AIEngine.cpp 1984-2000).
The real necessities are therefore B3 and B4, plus logging and the viewer. In this tree, no opponent responds, and
"we don't model priority" (GameEngine.cpp 1108). So the real stack is **not** a necessity today: it is the resolution
twin (§1.1, class A at a deeper layer). It would become a B item if an opponent could respond (the control-mode branch).

**(C) search-only by necessity, speed shortcuts: 6 items.** Every one is gated on a nullable pointer or a thread-local,
so an executor-mode call would leave them inert.

| # | item | where |
|---|---|---|
| C1 | Breakpoint prefix capture and resume (`BpPrefixSnap`, the prefix-resume cache; deferred sites 3/5/6/10) | 78443; `bp_capture` / `bp_resume` |
| C2 | Sibling-loop and fold channels: `PrePlanShareTake`, dig / put-back fold outputs (`g_apd_last_dug`, `g_apd_last_putback_*`), the `pbfan` table, Keranos / Loam / harvest probe offers | 80961-81000, 32860 |
| C3 | Budget pricing inside the apply (work units, equip-route node price) and route DFS shortcuts (continuation forced EMPTY inside the equip-route and AA untap-route walks) | 82694-82720 |
| C4 | Horizon playouts: `GreedyPermit` sites; `MTG_LKR_PLAYOUT_OFF` skips the line-keep rung in playouts on purpose | class-c-split §1 |
| C5 | Recording sinks for the executor: `out_breakpoint`, `rec_bp_ord`, `rec_mana_casts` | produce `plan.breakpoint_actions` |
| C6 | Search bookkeeping: order-condemnation stamps, the canon-audit `caller_line`, the post-combat tail's breakpoint probe on a copy (80950) | |

**(D) divergent by accident or history, currently present: 5 items.**

| # | item | evidence |
|---|---|---|
| D1 | `has_x`: CastSpellFromHand clears it (11772); the apply keeps it | Patched at the hook only (`SafeScriptBillMatches`, ManaPayment.cpp). The native fix-up paths still differ for X spells (`ExactLineFloatAfter` vs `ScaledFedFloatAfter`, payfix-1544185) |
| D2 | A's certificate is installed at 1 site in the apply wrapper (+ `bp_resume`) vs 4 in the executor (pre-drop 5464, post-drop 5609, main 5666, real-pay 5688) + continuation contexts | 9 of 13 A class-c rows (class-c-split §2) |
| D3 | Executor-side probes leave state behind | The `aaroute` memo (Alchemist gi818) is still open; the mana-cache negative entry (Breaching gi21) was fixed by `MTG_MC_FEED_ALT` |
| D4 | `MTG_REAL_PAY_SCRIPT`: an executor-only payer override | default off |
| D5 | `honor_legacy_cco`: false in the executor, true in the rollout | measurement hatch, inert by default |

**Divergence history (class D, fixed).** `rollout-executor-lockstep.md` catalogues 20 classes:

* **10 in the record/replay layer:** #6, 7, 8, 9, 12, 14, 15, 16, 18, 19. Examples: a recorded continuation lost
  `chosen_float_color`, cost, scope, a Vial deploy or a cast mode; the replay resolved against the wrong list or at the
  wrong point.
* **2 in the executor's own cast loop or scans:** #10, #11.
* **4 in rules or payment twins:** #1 coloured pip, #2 legend rule, #3 staged cleanup, #4 land copy-ID.
* **4 that are not executor-vs-apply:** shared defects, or not executor-specific.

483 of the 10,181 commits on the shared branch mention lockstep, fd-diverge or twin (June 34, July 86, Aug 65, Sep 94,
Oct 119, Nov 72, Dec 13).

**Counts per class.**

* **(A):** every in-scope twin block in the sample. Its themes are the table above, plus the resolution layer.
* **(B):** 5 items.
* **(C):** 6 items.
* **(D):** 5 present, plus 20 historical classes, 10 of them in the record/replay layer.

## 2. Existing routes where the executor already calls `TurnSolver::ApplyPlan`

`TurnSolver::ApplyPlan(state, plan, pre, records)` is `ApplyPlanDirect(state, plan, pre, records)` (TurnSolver.cpp
155761).

| AIEngine.cpp | board | context | autonomous? |
|---|---|---|---|
| 413 | copy | human commit preview `trial` (drops, realised order) | human |
| 3125 | copy | `M2StagedKillAudit` (a trace) | diagnostic |
| 3178 → **3183** | copy probe, then the **REAL** state | `TrySecondMainStrandedKill`: the first enumerated m2 plan whose probe kills is applied for real | yes: decks with M2 fixpoint ≥ 1 |
| **3227** | **REAL** | M2 fixpoint mode 2: a fresh `SolveWithLookahead` plan applied for real, its breakpoints armed | yes: **Hinata** opts in to mode 2 (DecisionProviders.h 2117), a suite deck |
| **4154** | **REAL** | Maelstrom Archangel free cast | human |
| **4542 / 4544 / 4578** | **REAL** | every committed human segment; COMBO OFF with a verified trial on a copy, then the real apply under `ComboOffFinishScope` with rollback | human |
| ManaOracle.cpp 107-6630, manasolve CheckScript | copies | oracle realisations, A certificate probes, `MTG_REAL_PAY_SCRIPT` | analysis / A |
| DecisionProviders.cpp 63121-63444, 80244 | copies | EDF combo-route trials | search-side |

**What they prove:**

1. **`ApplyPlanDirect` can mutate the real `GameState`, and the game then runs correctly through combat, cleanup and
   the next turn.** Human play has shipped this way, and Hinata's GT includes it.
2. **The real-only hooks work inside the apply.** The 45 choosers, the event / draw / reveal sinks and the reveal
   logger serve the viewer from inside it. The real-vs-search switch is already thread-local context
   (`RevealLogPause` nulls about 50 hooks, plus `g_real_resolution`), so the pattern for an "executor mode" exists.
3. **Autonomous breakpoint continuations by index work on the real state.** Hinata mode 2 applies a searched plan with
   arming on, and `bp_searched_plan` indexes the continuation list on the live board.
4. **The verify-then-apply pairing works on the same applier.** COMBO OFF trials and applies through `ApplyPlan`, and
   "trial and apply are identical".

**What they do not prove:**

* **Logging.** A cast or land applied this way is not in the game log and not in the digest (B1). The viewer route
  says so itself: "log fidelity is lower than the stack-based real path" (4021-4026). Hinata's mode-2 casts are
  therefore absent from its real game log today.
* **Breakpoint boundaries under human play.** Human play disables breakpoint arming, so the viewer route never
  exercises a re-solve boundary.
* **Committed lines and replays.** No committed multi-phase line, no recorded-continuation replay and no
  executor-side certificate install runs through these routes.
* **Rules fidelity.** On these routes, spells resolve through `apply_one`, not `EffectHandler`. The claim "win-turn
  outcomes are faithful" (4024) is an argument, not a measurement.

## 3. Migration sketch

**The shape.** TakeTurn keeps the root solve and commit selection (4651-5500), the human branch, the bookkeeping (B5),
and combat and cleanup. It replaces its applier (about 5500-10417) with one call:
`ApplyPlanDirect(real_state, plan, pre)` under an `ExecApplyScope` that installs three things:

1. **The real logger** (B1), as a thread-local read at the apply's cast, land and activation sites. It is null
   everywhere else, so search applies are untouched.
2. **A continuation hook**, consulted in `bp_searched_plan` once the plan's own choice is resolved (rank, chain, empty
   arm or canon):
   * a committed verified line resolves exactly as today: index, canon or EMPTY, through the shared
     `BpUnbranchedCanon`;
   * an estimate commit, a no-commit fallback or blind search (B3, B4) calls back to the host. The host runs
     `SolveWithLookahead` on the real board at deck settings and with a fresh `DecisionBudget`, as TakeTurn does now,
     and returns the plan.

   For deferred sites (3/5/6/10) the search already has stop-and-resume (`BpPrefixSnap::pending` + `bp_resume`). The
   host can apply up to the breakpoint, re-solve and resume, with no callback.
3. **A's certificate exactly as the wrapper installs it now**, at its one site, which removes D2.

| boundary | where it falls |
|---|---|
| draw or reveal mid-line | inside the apply, at `bp_searched_plan` (the decision point both worlds already share) |
| re-solve breakpoints | the hook above, or prefix stop / resume for deferred sites |
| opponent responses | none in this tree; with an opponent, a stack boundary per cast would be needed (out of scope) |
| combat | unchanged: the wrapper already attaches the main-2 tail to `GameState::m2_tail`, and TakeTurn's main 2 takes it (4721-4750) |
| human viewer | unchanged (already `ApplyPlan`) |
| logging | inside the apply, through the hook |
| replay recording | the executor no longer consumes it. The search keeps recording only while a consumer remains (A's `CompletePrefixScript` / `OrdinaryApplyKeepsRecords`, FD diagnostics, viewer previews) |

### Steps

**Step 0, shadow census (byte-identical).**

* At each autonomous main phase, copy the pre-apply state and run `ApplyPlanDirect(copy, plan)` under
  `RevealLogPause`. Feed it the executor's realised continuations through the hook, or start with breakpoint-free
  plans.
* Compare the end-of-phase board with the executor's (reuse the `[bp-pay]` / `[traj]` diff method in
  `rollout-executor-lockstep.md`). Report per job: equal or different, and the first difference.
* Byte-identity is proved by smoke digests with the census on vs off. The known hazard is that a probe leaves cache
  state behind (D3), and the digest check is exactly what catches it; run the census in an isolated cache scope.
* Cost: 1-2 days. The trial-on-a-copy pattern already exists 5 times in AIEngine.cpp (413, 3125, 3178, the COMBO OFF
  trial, the line-pay audit probe).

**Step 1, logging inside the apply (byte-identical while unused).**

* Add a separate thread-local exec logger. It must not be `g_reveal_logger`, which is live on today's real-state
  `ApplyPlan` routes; reusing it would move Hinata's digest.
* Emit `LogCastSpell` / `LogPlayLand` / `LogAbility` with the executor's exact strings and order.
* Golden-log unit tests through both appliers (the `mtg-test` twin-equivalence seam from C2).
* Cost: 2-4 days. About 90 call sites to mirror (74 in TakeTurn, plus CastSpellFromHand and LandPlay).

**Step 2, cutover for breakpoint-free autonomous plans, behind a lever.**

* Off: byte-identical. On: a play change only where the census found differences.
* Fix or explain each difference. Each is a D-class twin defect; past ones cost 1-3 h to days each.
* Then a held-out A/B and smoke + regression GT under the normal play-change bar.
* Cost: 1-2 weeks, depending on the census count.

**Step 3, breakpoint plans.**

* The continuation hook and prefix stop / resume.
* Delete `replay_recorded`, `resolve_draw_breakpoint`, the site-9 block, the pod-chain twin and the `exec_*` hooks:
  about 1,300 lines of executor-only code and 10 of the 20 catalogued divergence classes.
* Cost: 2-3 weeks.

**Step 4, delete the rest of the executor applier.**

* `CastSpellFromHand` narrows to the non-plan casts (upkeep tutor, miracle, ...). `EffectHandler` remains the
  resolver outside main-phase plans.
* Cost: about 1 week.

**Files and functions.**

* `src/ai/AIEngine.cpp`: `TakeTurn`, `CastSpellFromHand`, `TrySecondMainStrandedKill`.
* `src/ai/TurnSolver.cpp`: the `ApplyPlanDirect` wrapper 80885, `ApplyPlanDirectBody`, `apply_one`,
  `bp_searched_plan`, `apply_continuation_plan`, `apply_trailing_activations`.
* `src/core/GameEngine.cpp`: `MainPhase`'s re-entry loops 1099-1175.
* `src/ai/manasolve/Play.cpp`: `AddedPlanPaymentScript`.
* `src/core/GameLogger.h`: the exec logger.

### Risks

* **Logging and digests.** A digest moves wherever the emitted log stream differs in order or text, even when play is
  identical. Step 1 must reproduce the stream exactly; step 0's census, run with the hook live on the copy, can compare
  the two streams too.
* **The resolution twin.** Main-phase casts would resolve through `apply_one` instead of `EffectHandler` plus the
  `ResolveStack` SBA sequence. Where the two differ, the search's model becomes the real rules. Each such path needs a
  rules review against the mtg-rules skill (52 EffectHandler mirror points in TurnSolver.cpp).
* **Determinism and caches.** Apply outcomes can depend on caches: the mana cache, the `aaroute` memo,
  breakpoint-enumeration entries, and `PrePlanShareTake(state)`, keyed by board. An executor-mode call needs a defined
  cache context: either the one the search used, or a clean one.
* **Search-context thread-locals.** An apply outside a solve stamps order-condemnation "as before" (32896), and the
  executor stamps separately (5332), so one of the two must go. `g_apd_depth`, the probe offers and the budget pointer
  must be at their top-level values (as they are on today's human route).
* **Fresh-budget re-solve identity.** For byte-identical decisions, the hook must reproduce the executor's root tags:
  `turncensus::SiteTag`, `DecisionBudget()`, `m_shared_tt`, the blind-view key salts (0x4250 + depth, 0x504F, ...).
* **The viewer and references.** Human frames are unchanged. Frames after a `--choices-then-auto` hand-back run on
  the new executor. A reference that then stops replaying is the agent's to fix (CLAUDE.md), never a re-save.
* **AIEngine in rollout mode.** London-bottoming trial games run the same executor, so mulligan decisions and the
  generation semantics move with it.

### GT and digests

* Steps 0 and 1: byte-identical, proved by smoke digest equality. Unit golden tests catch a log mismatch in seconds.
* Steps 2-4: GT moves on every job whose census shows a difference. Accept it as a play change: smoke and regression
  GT plus a held-out A/B. The CLAUDE.md bar applies: per-deck net ≤ 0, and every slower game recovers at d8 b0.
* Movement is expected to concentrate on breakpoint-heavy decks (Snow, Dragonstorm, Hinata, Niv, EDF, AA, Mirrorwing),
  where the record/replay layer is. Value-leaf and keep-table artifacts are fitted to play; whether to regenerate is
  the USER's call (mulligan-profile Rule 0).

### Effort evidence

* **For a short estimate.**
  * Kind coverage is already identical (40 kinds each).
  * 126 shared helpers are called.
  * Six real-state `ApplyPlan` routes exist.
  * Seven C1 units were unified byte-identically in one day (2026-07-30, e.g. `c33986c60`: 765 lines deleted, smoke
    24/24 and regression 40/40 digests unchanged).
* **For a long estimate.**
  * The pair grew about 5x since July's 307-identical-line measurement.
  * The resolution layer is a third twin, not a parameter.
  * 483 lockstep commits show a steady defect inflow, about 70 a month.
  * A's certificate alone needed 11 reworks in 8 days to stay aligned across the two worlds.
* **Hence:** about 1 week (steps 0-1) gives a census count and a go/no-go. The full migration is 5-8 weeks if the
  census shows a few dozen difference classes, and more if it shows hundreds.

## 4. Payment facts under one applier

Both payers have one entry point. Every outermost payment calls `TapForCostShared`. A's certificate is served *inside*
it: `ScriptedPay` runs when `t_hook->target == &state && t_pay_nest == 1` (ManaPayment.cpp 14759, 17757). The 19
`t_hook->target` guards in ManaPayment.cpp turn the native line-aware rungs off for a state the hook targets. With one
applier, each needs exactly one install point per (board, line, continuation). Today the executor and the search each
supply one.

**A line-level payer installed in the applier: A's certificate (`RealPayScope`).** It needs, from the applier:

1. **A script for the exact (board, executable plan) pair, before the first payment.** That means after
   `RealiseAddedManaOrder` and before a land drop (the pre-drop fix 8a24bb500; executor 4660-5480 vs wrapper 80893).
2. **Outermost payments in the certified order, with bill strings equal to the script's labels.** The hook matches
   `opt.what` against the bill (`SafeScriptBillMatches`, which ignores `{X}`). A mismatch abandons the script, and
   native pays the rest of the line.
3. **Explicit hook points for mana decisions that are not payments**: tap-ahead (`ScriptedTapAhead`, executor 11858 /
   11885), untap targets, host reservations, sacrifice victims, storage amounts. Without them those decisions stay
   native (A §11, §30.5, §160).
4. **Carry-over across a breakpoint.** The rest of the script crosses the boundary (`BpPrefixSnap::CapturePayment` →
   `safe_payment`; ContPins `payment_script`). A continuation chosen after a draw needs its own certificate, or it pays
   native.
5. **One hook per thread, keyed by state pointer.** Probes on copies pay native, and a nested scripted probe is refused
   (`PlanCertificateScript` refuses while a hook is live).
6. **Today, three branches for recorded vs derived continuations** (`AddedPlanPaymentScript`: the ordinary probe +
   `OrdinaryApplyKeepsRecords`, the "searched pair" record-free certify + `CompletePrefixScript`, the child re-solve;
   Play.cpp 596-680). They exist because the executor replays records and the search derives them.

**A per-cast payer: `TapForCostShared`.** It needs, from the applier:

1. **The bill, `for_creature`, the executor's accounting pool and `honor_legacy_cco`.** The pool is decremented and
   not restored on a failed attempt; the rollout passes null. `honor_legacy_cco` is false in the executor and true in
   the rollout.
2. **The line context, through thread-locals.** About 44 thread-local variables and 22 scope classes in
   `ManaPayment.{h,cpp}`. Examples: `g_line_unpaid_cost` (`LineUnpaidCostScope`), `g_line_seq`, the reducer credit,
   the noncreature bound, the keep bound, `g_line_opens_unseen` / `_unseen_carried`, haste takers, noncreature left,
   `g_plan_reserved_sources`, the activation-line paid / current, cycle seeds, `t_pay_reserved_host`,
   `t_scarce_held_only`, `g_dig_cont_demand`, the Worldfire bank scopes.
   * Each is bound at a point defined relative to the line: entry, cast section, continuation, trailing pass.
   * Today each world binds them separately, e.g. `ExecBindContinuationLine` (AIEngine.cpp 553) vs `cont_line_armed`.
   * Class-c-split's c1 is exactly this binding differing between the two worlds.
3. **Plan pins in scope before the casts**: tap mode, fresh spend, `LandFloatDemandScope` at land plays, `PlanTraits`.
4. **What it cannot do.** It sees only what those scopes express. Native's c2 (the payer blind to the rest of the line,
   ~72% of native class-c commits) arises in both worlds alike, because both call the same payer.
5. **Horizon playouts bind less on purpose.** `MTG_LKR_PLAYOUT_OFF` (C4) skips the line-keep rung in playouts, so
   playouts stay a separate payment context.

**Common to both.** One applier removes the per-world install and bind duplication: class-c-split's c1 for native,
A's (i) rows. It does not change what each payer knows about the line. The remaining asymmetries are the B3 / B4
re-solves, which start a new line and need a new context or certificate, and the C4 playouts.
