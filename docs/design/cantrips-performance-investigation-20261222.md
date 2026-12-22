# Cantrips performance investigation — 2026-12-22

## Verdict

The exhausted-prefix path does **not** collapse a full menu containing one legal response. This creates avoidable searched work when the real executor can only commit that one current choice. There is also a separate prefix-replay duplication in the upkeep selector. Both are concrete source mechanisms; this audit has not measured their isolated contribution to Cantrips wall time.

A short sample of the running PGO-training process instead places the largest identified inclusive cost in main-phase preparation and repeated cantrip-disposition/menu construction. A small label-free enumeration refactor is a plausible lossless candidate. No proposed change has been implemented or admitted by this audit, and **the Stage 5 performance gate remains UNRUN** pending optimized measurement and the parent's full verification pipeline.

The native whole-game-trial `m_in_rollout` treatment is correct in the inspected paths: a trial retains its configured positive search depth. That flag alone is not evidence of a beyond-horizon playout or an in-window greedy defect.

## Handoff and ownership

- Objective: read-only Stage 5 audit of duplicated/forced priority work and native trial search-window semantics, with bounded source-backed proposals.
- Owner: Codex `/root/cantrips_perf_audit`; parent `/root` owns source, runtime inputs, builds, and the full pipeline.
- Current stage: narrow audit COMPLETE; findings delivered to parent. No source changes, engine replays, tests, builds, or viewer server launched by this audit.
- Inspected HEAD: `8ccfad93c29bb02bd74c0c2288cf1e9b0f8439f8`; inspected `HEAD:src`: `a7bb2d71d8e3bc656f051d3d6f5a8d51eeb078d1`. Parent identifies source changes `d66e6f8d8` + `7cbda1aae`.
- Protected processes last checked alive: PGO PID `1312120` / session `68113`, training child `1314765` (32 workers), full unit build PID `1313155` / session `6715` (small lane, 2 jobs). They belong to root. None was interrupted or mutated.
- Allowed writes: this document and `build/scratch/cantrips-analysis-20261222/perf-audit/` only. Other files belong to root/other agents. Parent should include this document in its tracked checkpoint/commit.
- Continuity: concrete audit goal active through delivery, then marked complete; verified active 30-minute timer cell `3`, stopped at delivery. `/root/continuity_backup` acknowledged repository/tool access and monitoring at least every 30 minutes. No additional agent spawned. The host cannot guarantee that an active cell or standby wakes a closed conversation; this owner remained active through completion.
- Next action (parent): rank these bounded proposals against the final optimized profile; any implementation belongs to root, followed by appropriate exactness tests and the remaining Cantrips verification/measurement gates. Do not treat this document as completion of deck analysis.

## Evidence and limits

**Subsequent correctness finding supersedes pre-repair Cantrips admission evidence:** root identified `prepcensus::kKinds=9` despite `RingResolve=9` and `SpellResolve=10`. Main preparation indexes all three counter arrays unconditionally, including when census output is off; endpoint counters can write beyond the `Counts` object. Therefore all pre-repair Cantrips runtime/census receipts below are diagnostic historical observations, not valid correctness/performance evidence. A separate private bounds/cardinality repair is required before new Cantrips measurements. The impossible pre-repair Spell endpoint count is consistent with counter spill. Do not rely on any individual corrupted per-kind count.

**Follow-up complete in private,07:02UTC:** repair19b41c4bc and separate labels5c2d13749 pass39cases/94,892assertions, including exact menu/payload/label equivalence. One safe Release replay pair has identicalT5/319,083units/all7cache summaries,9.38s versus8.74s elapsed; no general speedup or admission claim. Exact source04c98c8eaa66ae59b84557e5c693c63862bf7ccb, receipts and source-only integration patches are delivered; PRIMARY source is still frozen pending the independent no-trade study. See [final private handoff](cantrips-disposition-labels-20261222.md). Private goal/timers are closed; root owns subsequent validation.

Read `CLAUDE.md`, authoritative analyze-deck Stage 5, MTG AI and MTG rules instructions, and all 17 deck entries in `src/cards/data/cards.json` before card reasoning. Relevant data: Portent has `draw_next_turn_upkeep=1` and a targeted reorder, Brainstorm has draw/put-back, Opt and Preordain have scry, Ponder has reorder, Sleight has look/take, and Manamorphose has any-combination ritual mana. Those interactions make intervening stack/priority states meaningful; they cannot be collapsed by treating every pass or every cantrip order as equivalent.

Parent-supplied prior evidence, not independently rerun here:

- Stage 2/3 focused tests: 35 tests / 1571 assertions PASS; five protocol groups PASS. Full pipeline UNRUN.
- Private implementation binary source `2f644fe9f` + `767584636`, default-off notrade behavior matching PRIMARY. Seed 7006 / game index 5 / d5 b20 / ignore-profile / maxT8 development replay won T5; instrumented work 319083, same T5. The earlier “about one minute” was a rough polling interval, not a measured duration. A subsequent root-measured Release census on the same seed/gi/depth/budget/max-turn settings, without a JSON log directory, won T5 at elapsed 12.91 s / user 10.10 s / system 0.09 s in one small-lane slot under training contention. Logs: `build/scratch/cantrips-analysis-20261222/training-replay-7006.{stdout,stderr}` and matching log directory. This is exploratory evidence, without a generated Cantrips profile.
- PGO-training Cantrips jobs completed in 237 / 254 / 361 seconds for gi23 / gi5 / gi20, with work 468496 / 319083 / 827080. These are instrumented training observations, not final optimized admission timings.

Root subsequently supplied a more specific preparation census (`prep-census-7006.{stdout,stderr}` in the parent Cantrips scratch output): calls 20,866; children 218,428; Pass 111,017; Spell 18,412; completes 63,748; ply evaluations 66,688; lone windows 10,818; maximum children 588 / endpoints 130. The parent reports that most no-action work is native lookahead PLY (19,312 calls). Cache counts match the earlier replay. This strengthens the diagnosis of repeated no-action/forced preparation work, while the exact singleton share and proposed savings still require isolated measurement. These are diagnostic receipts, not performance admission.

Read the existing `build/scratch/notrade-life-study-20261222/pgo-training.perf.data`. Its flat symbols show large allocation/destruction and gcov costs, but its frame-pointer stacks cannot establish a reliable caller attribution.

With the protected training child alive, collected exactly one authorized three-second DWARF sample, without interrupting engine execution:

```sh
perf record -F 99 --call-graph dwarf,8192 -p 1314765 \
  -o build/scratch/cantrips-analysis-20261222/perf-audit/pgo-training-dwarf-3s.perf.data -- sleep 3
perf report --stdio --children --call-graph none \
  -i build/scratch/cantrips-analysis-20261222/perf-audit/pgo-training-dwarf-3s.perf.data \
  --sort symbol --percent-limit 0.5
```

Artifacts: `perf-audit/pgo-training-dwarf-3s.perf.data` (72.801 MiB, 9036 samples) and `perf-audit/pgo-training-dwarf-3s.report.txt`, under the scratch directory above. No lost samples reported. Capture completed; no sampler remains running.

| Identified symbol | Inclusive cycles | Self cycles |
| --- | ---: | ---: |
| `MainPreparationPlans` | 41.20% | 0.65% |
| `EffectHandler::ResolveDrawSpell` | 20.44% | 0.05% |
| `TopDispositionCandidates` | 16.97% | 0.21% |
| `CollectUpkeepResponses` | 15.12% | 0.30% |
| `TurnSolver::ApplyMainPreparation` | 10.36% | 0.02% |
| `EnumerateTopDispositions` | 10.28% | 1.25% |
| `ApplyUpkeepResponsePrefix` | 9.74% | 0.04% |
| `GameState` copy constructor | 9.59% | 1.41% |
| `RunUpkeepResponses` | 3.48% | 0.00% |
| `operator new` / sized `operator delete` | overlapping ancestors | 8.96% / 11.17% |
| three visible atomic gcov profilers | overlapping ancestors | 3.44% + 2.04% + 0.64% |

Inclusive columns overlap and must not be summed. This is a time slice of a pooled, 32-worker, instrumented training process, without per-deck/TID tagging. Stacks can truncate at the 8192-byte capture boundary (the report has an unknown root). It supports investigation priority, not an exclusive Cantrips attribution or an A/B speedup estimate. `ChooseRealUpkeepResponses` does not appear above the report's 0.5% threshold; this does not prove it is absent from truncated ancestry.

## Source mechanisms

### 1. Singleton menus are not already collapsed

`src/core/UpkeepPriority.h:395` (`ApplyUpkeepResponsePrefix`) validates and applies only choices present in the supplied script. When that script is exhausted, lines 420–421 collect the next menu and unconditionally return `NeedChoice`. There is no `menu.size()==1` application loop.

`RunUpkeepResponses`, same file line 508, gives an uncovered full menu to the search probe (line 532), or returns false when provider defaults are forbidden (line 534). The actual `GameEngine` then calls `AIEngine::DecideUpkeepResponses` (`GameEngine.cpp:387`, `:676`, `:1317`). Thus a lone pass, lone forced trigger-placement receipt, or lone resolution payload still reaches a search root when uncovered.

The existing `first_only` optimizations are different. `CollectUpkeepResponses:238` may truncate to candidate zero after building its leading resolution section. Prefix validation asks for that path for an already selected rank-zero payload (`:406`); provider playout defaults request it only when the provider explicitly takes the first choice (`:518`). **A one-entry first-only menu is not proof that the full menu is a singleton.** Never use it to justify a forced-step collapse.

### 2. Upkeep search replays prefixes and forecasts choices it will not commit

`src/ai/TurnSolver.cpp:141002`, `ChooseRealUpkeepResponses`:

1. Iterates subdepth 0 through `depth-1`, preserving the deepest completed result.
2. Holds pending complete script prefixes (`:141027`). For every prefix it copies the original root, constructs a fresh `AIEngine` and `GameEngine`, and calls `ApplyUpkeepResponsePrefix` from the beginning (`:141033`–`:141038`).
3. At each uncovered menu, clones the current script and appends each candidate (`:141040`–`:141043`). Even a full singleton creates another pending prefix and another root replay.
4. At a completed window, advances through the draw and calls `SimulateToEnd` at the pass subdepth (`:141045`–`:141055`).

For a deterministic prefix of length L, replayed step applications within one pass grow as 1+2+...+L before future-game scoring. Branching shares none of that prefix execution. There is an additional deepening factor.

`src/ai/AIEngine.cpp:3591` calls that selector with configured depth, but `:3597`–`:3611` rebinds and commits only its first current choice, sets a one-choice script, and clears the committed line. This is intentional reveal safety: the next actual choice must see the resulting actual state. A root full singleton has only one possible current choice regardless of any forecasts, so the downstream lookahead cannot change that commitment.

### 3. Main preparation already avoids some upkeep duplication, but still repeats real-node search

`src/ai/TurnSolver.cpp:129513` represents preparation scripts with parent-linked `ScriptLink`s. Its pending nodes own already advanced state (`:129561`); each child applies the just-drawn menu choice directly (`:130079`–`:130086`). Existing visited/completed-state folds are present. Do not propose these already-shipped mechanisms as new fixes for main preparation.

However `TurnSolver::ApplyMainPreparation:130512` validates the first current payload and supports a current-choice-only application. The real `AIEngine::TakeTurn` unwinds plan/pin scopes via `MainPreparationRestart` (`AIEngine.cpp:4070`, `:11187`), applies only the current first choice, then recursively searches `TakeTurn` again from the resulting board (`:11216`). That honors actual reveals, but also repeats search around forced resolution/pass steps. The sample's preparation cost makes this path at least as important to inspect as the upkeep-only selector.

### 4. Search constructs and discards UI labels

`src/core/SpellEffects.h:61059`, `EnumerateTopDispositions`, emits `TopOption { disp, label }`. Its reorder/permutation and ordered-subset loops build strings containing each looked-at card name (`:61082`, `:61107`). `TopDispositionCandidates:61317` consumes those options at `:61374`, reading only `o.disp`; the label is discarded after paying for its allocations.

This is a concrete repeated per-node allocation cost, with `EnumerateTopDispositions` at 10.28% inclusive in the sample. That percentage includes work beyond labels and cannot be reported as the saving available from removing labels.

### 5. Native whole-game trials retain the correct window

`src/ai/AIEngine.cpp:2341`, `RolloutWinTurnFrom`, marks the whole trial `m_in_rollout=true` at `:2365`, attaches the shipped play models, stashes committed state, and calls ordinary `GameEngine::PlayOutFrom` (`:2407`). It does not replace `m_lookahead_depth` with zero. This is a whole-game policy trial, with fresh searches at configured depth, rather than proof of a beyond-horizon continuation.

`src/core/GameEngine.cpp:22`, `CanDefaultUpkeepResponse`, uses `SearchDepthActive()` for owned-stack states, rather than `SearchesTurnsForCensus()`. The latter explicitly excludes `m_in_rollout` (`AIEngine.h:192`) and is unsuitable for deciding whether a native trial may use provider defaults. `AIEngine::DecideUpkeepResponses:3583` now permits owned-stack trials when configured depth is positive.

The main and breakpoint executor similarly search on positive configured depth (`AIEngine.cpp:5326`, `:7737`), independent of the rollout flag. Combat's native defender route explicitly documents the same trial distinction (`:3734`). Actual horizon simulation has a separate remaining-turn-depth frame (`TurnSolver.cpp:133692`), and its default-upkeep policy is controlled by `g_searched_play` / `t_rollout_narrow` (`:96963`). The inspected flag paths do not justify a new greedy bug report, nor reverting the native-trial correction to regain speed.

## Bounded lossless proposals and proof obligations

1. **Apply a full singleton directly at an uncovered actual node.** Before launching a forecast, obtain the full menu under the exact current control/provider context. If its size is exactly one, apply that drawn owned payload on the actual board and collect again. Stop at a true multi-choice menu, completion, or loss. This preserves the only possible current transition and still searches newly revealed alternatives. Preserve the existing committed-continuation invalidation and post-step SBA/trigger behavior. Do not consume unseen scripted crossing suffixes, silently drop script receipts, suppress human choices, or mistake `first_only` for full width. Keep probe/transcript behavior explicit. The least invasive implementation can target actual upkeep nodes first; main-phase scope unwinding makes its analogue a separate proof.
2. **Replace upkeep root-prefix replay with advanced state nodes and linked script receipts.** Mirror the main-preparation node shape: collect once at a node, apply its drawn choice to an exact state copy under the same scopes, and materialize the script only for a completed endpoint. Preserve deterministic DFS order, ranks/payloads, cutoff/tie behavior, root stamps, probes, cursor behavior and all non-state thread-local pin lifetimes. This removes recomputation without removing an outcome. It is not a claim that a bare `GameState` copy captures every dynamic scope automatically.
3. **Separate disposition generation from UI formatting.** Produce the same ordered `TopDisposition` sequence without labels for search; keep a UI wrapper that builds the same labels. Preserve the default candidate, provider filters/ranking, duplicate folding, and disposition ordinals. The proof is exact sequence equality of disposition payloads across all supported `LookKind`s, including empty looks; labels stay unchanged at UI callers. This removes presentation work, not search options.
4. **Profile response-engine construction before pooling it.** The sample includes `MulliganProfile` and `AIEngine` destruction cost, and both response walkers repeatedly construct default response engines. Reusing one engine might save cost, but `AnnounceUpkeepSpell` calls mutable `AIEngine::CastPrioritySpell` (`GameEngine.cpp:854`), so statelessness cannot be assumed. A lightweight or reused host requires proof that all mutable AI state is reset or irrelevant for every sibling and observer. This is lower confidence than the first three proposals.

No proposed provider narrowing is supported by this audit. In particular, do not skip all upkeep instants, equate pass with arbitrary spell resolution, restrict cantrip choices, or replay an entire blind forecast suffix merely to save search.

## Required validation after an implementation

- Full-singleton fixtures: empty-stack pass; a forced top resolution followed by a newly multi-choice menu; simultaneous trigger placement; terminal loss/win; existing script with nonzero cursor and crossing suffix; provider-pruned singleton versus full explicit/human menu; `first_only` returning one from a wider full menu. Assert state, script/cursor and actual decision surface match the reference.
- Upkeep walker refactor: exact ordered completed endpoint states/scripts and chosen current payloads against the original on small exhaustive windows; verify ranks, delayed Portent draw timing, scry/put-back resolution, cutoffs and terminal outcomes. Run drawn-choice validation where applicable.
- Disposition refactor: exact payload sequence equality for supported kinds and all small looks, repeated names, provider pruning/ranking and candidate-zero behavior; preserve viewer labels and chosen-index bindings.
- Native whole-game trials: configured positive depth must still exercise native searched decisions; depth zero and true horizon continuations must retain their allowed policy. Do not use `m_in_rollout` alone as a horizon oracle.
- Parent's Cantrips battery: mismatch harnesses, multi-depth quality, external-play and viewer surfaces; compare per-game outcomes and explain finite-budget depth changes. Sound work removal may buy more depth rather than lower wall; that is not a reason to retain wasted work.
- Final cost admission: one matching frozen source/profile and optimized PGO+LTO build for both arms; record work and wall on an appropriate paired sample. The pending parent PGO training, the private development replay, and this 3-second sample do not satisfy that gate.
