# Hinata main2-only prototype — independent source correctness review

Objective: prescribed analyze-deck Stage 2d / Stage 5 review of the shared phase policy, without building or running any engine. Verdict: **CHANGES REQUIRED**. Two correctness/integration defects and one control mismatch are identified below. No runtime result or performance/quality verdict is claimed.

Reviewed commit: `1c287fb9d0f738f26d7671c573edc149fc09f3ca` (parent `aac86a416404c27e155ddcf12c8fb942318cd6c9`); source tree `abdacfe74d757d9baf903a472c1fa69e97aa9603`. All source citations below are lines in that immutable commit, read with `git show 1c287fb9d:<path>`, not the mutable worktree. Checkout inspected: `.claude/worktrees/hinata-early-float` on `wip/hinata-early-float`.

Scope: `ProviderMain2Only`, provider phase policy, executor/enumerator/lookahead/horizon first-main pass, held-land eligibility, d0 fallback, main2 fixpoint, observed continuation admission, phase logging, return parameters and memo scoping. Actual early-Orchard tap folding is **NOT IMPLEMENTED in this commit and is not reviewed here**. No new source/default/cap/artifact changes, no builds, engines, unit runs, or child agents were started. Existing c934/final827/engine2618339, old CG2553863 and full-unit work were not touched.

## 1. High: passing main 1 also bypasses the only full-depth/hybrid root

Changed site: `src/ai/AIEngine.cpp:4195`. Related code: `5091–5167`, `5289–5354`, `5505–5509`.

The new executor return occurs before all search selection. The only real `FullSearchLineHybrid` launch remains inside `if (is_pre_combat_main && m_committed_line.empty())` at line 5091. When the policy is enabled from game start, main 1 always returns at 4195, and main 2 can never satisfy that guard. It starts with an empty committed queue and always enters the no-committed-phase fallback at 5315, which calls `SolveWithLookahead` at 5348.

Concrete trigger: ordinary searched Hinata game with `MTG_HINATA_ALL_MAIN2=1`, second main enabled, default full-depth route. This affects every searched turn, not an exceptional hand. Moving the legal plays also silently replaces the primary search route: no hybrid/full-depth line is produced or committed; the per-deck `search_leaf_depth`, `DeckShapeScope`, value-play ladder/escalation arguments installed at 5146–5166 are bypassed at the real root; pre-combat-only nonconvergence reporting is never reached. A phase-only A/B is consequently confounded with a search-algorithm/profile change. A quiet FD-oracle log cannot validate replay of lines that were never built.

Suggested correction: provide an explicit full-depth/hybrid root at the one main Hinata actually plays, retaining the same deck search shape, horizon semantics, budget and phase-line consumption; or retain the non-playing first-main planning host and consume its idle phase while preserving the no-main1-execution policy. Do not merely change the executor guard to launch the existing pre-main-only full-line API on a post-combat board without auditing its entry contract.

Recommended verification: source-matched integration test/diagnostic that proves an arm-on searched Hinata turn reaches the hybrid root with the shipped deck shape, commits/consumes a main2 line, and replays it at the predicted turn. Cover finite budget and budget 0. Compare the root-kind/census/FD traces as well as game outcome. The current three added tests never exercise this production searched executor route.

## 2. High: horizon main 2 selects spells before the moved greedy land, unlike the d0 executor

Changed sites: `src/ai/TurnSolver.cpp:69754–69758`, `82078–82097`; executor twin `src/ai/AIEngine.cpp:4947–4990`, `5709–5710`. Host path: `TurnSolver.cpp:124338`, `124431`, `124472–124525`; horizon second-main dispatch `8681–8714`.

The first-main idle plan has `land_decided=true`, so its apply does not play a land. On a horizon turn (`turn_depth <= 0`), `SolveSecondMainInSearch(..., in_rollout=true)` calls greedy `Solve(state,false)` at 8712 against the board that still has no land drop. Only after this plan has been chosen does `ApplyPlanDirectBody` perform the newly permitted main2 fallback land at 82097. It does not recollect/resolve the plan after adding that mana.

The real d0 executor does the opposite: the new 4947 condition performs `TryPlayLand` before the 5709 `Solve`. The added d0 test therefore checks only the correct side of a new lockstep split.

Concrete minimal state, using the frozen card data: empty battlefield, no floating mana, unused drop, hand `Mountain` + `Sol Ring`, `uses_second_main=true`, Hinata provider and arm on. Main1 passes. The real d0 main2 plays Mountain and can select the `{1}` Sol Ring. The horizon main2 selects on zero mana, then applies Mountain to an empty plan and leaves Ring uncast. No draw occurs, so the main2 draw fixpoint has no trigger to repair it. The old model's first-main fallback could put the land down before its second-main greedy solve; moving that fallback to after the second-main solve loses that opportunity. This biases searched candidate evaluation and can delay ramp development by a full turn in the leaf.

Suggested correction: share a greedy-phase host that chooses/applies the moved land before collecting the horizon main2 plan, or explicitly choose the land and solve on its resulting board while carrying that decision into application. Preserve searched land handling and deliberate declines for depth > 0; do not add an in-window greedy land pick.

Recommended verification: extend the existing `Mountain` + `Sol Ring` test to compare real d0 execution with a one-turn horizon model, checking battlefield, hand, land count and spells cast. Also cover an already-used land drop, a tapped land, a held land, no land, and the arm-off control. This is a leaf/executor equality test, not a requirement that greedy and searched play choose the same plan.

## 3. Medium: the phase kill switch leaves the held-land fold enabled

Changed site: `src/ai/DecisionProviders.h:2182`; shared gate `DecisionProviders.cpp:18782–18787`; held-land consumer `TurnSolver.cpp:3480–3484`.

`Main1LandDropFolded` returns raw `PlaysOnlySecondMain()`, whereas the actual phase policy passes through `ProviderMain2Only`, which also checks `MTG_NO_PHASE_CLASSIFY`, human play, mainphase unpruning and second-main availability. With `MTG_HINATA_ALL_MAIN2=1 MTG_NO_PHASE_CLASSIFY=1`, the first-main return is disabled and the ordinary first-main plans are offered, but `Main1LandDropFolded` remains true. The held-land bar consequently admits main2 plans with lands held since main1. With the arm off and the same kill switch these lands are barred. Thus the documented classifier kill switch does not restore a clean arm-off policy; it still changes main2 land enumeration.

Suggested correction: derive the held-land exemption from the same effective shared policy, without recursive provider dispatch. Keep the raw opt-in distinct from its effective activation only if the exemption is deliberately broader and documented/tested as such. Human play already bypasses the held-land bar; legal expansion under unpruning is not itself a bug.

Recommended verification: in separate processes for static env readers, compare arm-off with arm-on plus `MTG_NO_PHASE_CLASSIFY=1`, including a held land and a deliberately open drop after main1. Also retain the no-second-main and human/unpruned checks.

## Other audited paths and limits

- The raw arm uses `EnvOn`, and the per-job `heurarm::HINATA_ALL_MAIN2` override is reused. Default off does not activate the new phase return. The shared effective gate explicitly stands down with no second main, human play, `MTG_NO_PHASE_CLASSIFY`, and mainphase-unpruned. Generic force-classification alone does not turn on the new single-main policy. No added breadth cap, search-depth cap or cost allowance was found.
- The searched first-main enumerator and lookahead return one idle plan with explicit `land_decided=true`; applying this plan cannot invoke the legacy land fallback. Post-main searched enumeration follows `EnumeratePlansWithLand`; the provider land exemption keeps initial held lands available there. Main2DropEnabled was already unconditionally true in `EngineFlags.h:125–131`, so several newly added OR terms are redundant; they do not establish a separate correctness issue.
- Hinata still opts into mode-2 main2 fixpoint (`DecisionProviders.h:2126`). Search fixpoint (`TurnSolver.cpp:123781–123868`, `131740–131838`) and executor reentry (`AIEngine.cpp:3114–3116`, `3270–3314`; `GameEngine.cpp:1176–1194`) remain present. Draw-triggered reentry does not address finding 2 because that example has no draw. Existing finite reentry limits were not changed by this prototype.
- Production observed-native continuation is currently Coin-route-specific (`AIEngine.cpp:4006–4008`, `5344–5346`; `TurnSolver.cpp:123463–123468`); Hinata inherits `CoinRouteEnabled=false` (`DecisionProvider.h:1791`). I did not elevate hypothetical observed-native first-main receipts on Hinata to a present bug. The observed context stores the exact heuristic-arm vector (`TurnSolver.cpp:123313–123315`, `123407–123409`), preventing an effective-policy arm change from passing exact context comparison.
- `SolveWithLookahead` clears `out_observed` before its new early return (`143297`) and writes both committed out-parameters through `report(-1,0)` (`143315–143326`); no uninitialized early-return output was found. GameEngine still enters/logs actual MAIN_1 and MAIN_2 and stamps the initial hand (`GameEngine.cpp:1084–1118`), so an empty MAIN_1 phase log is expected. Search-model phase transitions should be compared in the integration checks above.
- No additional cache-key defect was established. Greedy and searched-main2 memo keys use `BuildBreakpointKey`, distinguish phase (`147258`) and include floating colors, casts remaining and live main1 hand stamp (`147275–147311`, `147494–147499`). The plan memos are epoch-scoped (`68393–68437`, `120738–120741`, `147547–147578`) and cleared per game along with the breakpoint caches (`121358–121403`), so ordinary pooled jobs do not require adding a new cross-job arm hash to these keys. Arbitrarily toggling raw policy inside one live decision is outside the current production routing and was not reported as a demonstrated bug.
- The new early executor return is after `MergeStagedIntoHand` (`AIEngine.cpp:3982`) and before explicit `ReturnStagedFromHand` (`10742`). It therefore exposes merged staged cards between the skipped main1 and the next real phase. The later main2 restores them, and no concrete wrong Hinata game outcome was established from this alone. Include a Soulfire/Iteration staged-card state in phase-boundary equality checks when revising the return host rather than claiming this as a demonstrated fourth bug.

## Handoff / next action

Root owns source fixes, build admission and all runtime verification. This agent owns only this report. Fix/review the two high findings before interpreting a phase-only A/B, then validate the kill-switch control. Build with the repository wrapper only when root admits it. The existing c934/final827/engine2618339 and full-unit jobs remain untouched. The future literal U/R early-Orchard witness/fold requires its own review after implementation; this report provides no approval for it.

Continuity: root explicitly assigned itself as this review's same-type backup and sole tracked-ledger writer. A live `functions.exec` 20-minute timer was armed and verified as cell 3 during review; this is an active-turn timer only, not a crash/closed-host wakeup guarantee. No detached continuation is claimed. The report is complete; root should record its findings in the tracked design ledger.
