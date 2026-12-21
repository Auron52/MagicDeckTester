# One-applier work breakdown (2026-12-21, read-only; line numbers at f58f85927)

Written by a read-only subagent; saved by the parent session because the subagent's harness refused report writes.
Counting script and output: `count_twins.py`, `count_twins.out` (commit c9708fa0e). Prior scope it revises:
`logs/mana-proto-a/replace-gap/one-applier-scope.md` (5-8 weeks).

## 1. The shared path already exists
`TurnSolver::ApplyPlan` (TurnSolver.cpp:154460) is a one-line call to `ApplyPlanDirect`. `AIEngine` already calls it on
the real state for human-play committed segments (AIEngine.cpp:4542/4544/4578), the Maelstrom free cast (4154), the
second-main stranded kill (3183, autonomous) and Hinata's mode-2 post-draw re-solve (3227, autonomous, GT-producing,
breakpoints armed). So combat/cleanup after it, the viewer's choosers and index-chosen breakpoint continuations already
work from inside the search's applier on the real state. Not yet covered: logging (those casts are absent from the log
and digest), committed multi-phase lines, the replay of recorded continuations, the executor's fresh re-solve at an
unverified breakpoint (7102/7131, pod 7887/7898), and the executor-side A-certificate installs.

Direction: the EXECUTOR calls the search's applier. Search-side apply code is unchanged except two null hooks (logger,
stop-at-breakpoint), the `RevealLogPause` pattern. The reverse (search runs executor code on a copy) is the risky one:
`ApplyPlanDirect` is ~17-63% of search wall in repo profiles (AA 33%, EDF 42%, Hydras ~17%, Prevent Damage 51%, Beasts
25%, Cyclone 63.5%, Keep Mana 2.3%), and the executor applier is ~3,360 code lines inline in `TakeTurn` mixed with
re-solves that would recurse into the search.

## 2. Inventory (executor vs search)
- Plan walk: DUPLICATED. `TakeTurn` 3711-10417 (applier ~5500-10417) vs `ApplyPlanDirect` 80536 + body 80612-90298.
- Cast/resolve: wrapper duplicated, leaves shared. Executor `cast_by_name` 5866 -> `CastSpellFromHand` 11151-12365 ->
  stack -> `GameEngine::ResolveStack` 1748 -> `EffectHandler::Resolve`; search `apply_one` 82679-86230 resolves inline.
  Effect functions (SpellEffects.h) shared; dispatch/order kept in step by hand (TurnSolver.cpp names EffectHandler 103
  times, calls it 0 times).
- Per-cast payment: one shared body (`TapForCostShared`); args differ (executor: accounting pool,
  honor_legacy_cco=false; search: nullptr, true).
- Payment line context: DIVERGES (`ExecBindContinuationLine` 553 vs `cont_line_armed`); A certificate installed at 4
  executor sites, 1 search site (80557).
- Land play / Karoo / slots: sequencing duplicated (exec_* 9100-9158 vs 86599-86746), `PlayLandFromHand` shared.
- Cast order: duplicated loops (~9370-9970 vs `apply_plan_actions` 86654), comparators shared.
- Activations: `exec_trailing_activations` 7555-~8958 (incl. pod chain) vs `apply_trailing_activations` 87714;
  Aether Vial 5494 vs 81569. Duplicated, partly delegated.
- Breakpoints: searched continuation duplicated (`resolve_draw_breakpoint` 6863-7521 vs `bp_searched_plan` 81922);
  recorded continuations diverge by design (`replay_recorded` 6431-6742; 10 of 21 lockstep classes live here); site 9
  duplicated (9970-10201).
- Triggers: dispatch duplicated, leaves shared. Tokens/counters: shared. Combat damage shared (Combat.cpp:511),
  attack-declaration wrappers duplicated. End of turn: `GameEngine` steps vs `SimulateEndAndStartNextTurn` 90785
  (separate layer, out of scope). Logging/digest: executor only (74 `m_logger` uses). Human viewer: already on the
  search's applier.
- Plan vocabulary: the search applier covers everything except what the executor keeps anyway (root solve, fresh
  re-solve, logging, commit bookkeeping, non-plan casts: upkeep tutor 11083, miracle 11099, 10664).

## 3. Twin comments
`python3 logs/mana-proto-a/twin-applier-breakdown/count_twins.py . --by-file`: 1,529 comment blocks with a twin word and
a side named (plain `grep -ci twin`: 338 + 1,253 = 1,591 lines). 613 inside the two appliers (341 executor, 272 search).

| Area | All src | Executor applier | Search applier |
|---|---|---|---|
| Breakpoint / continuation | 606 | 115 | 124 |
| Mana payment | 324 | 68 | 57 |
| Other | 110 | 49 | 19 |
| Combat | 97 | 7 | 4 |
| Casting | 93 | 40 | 24 |
| Activated abilities | 83 | 33 | 10 |
| Triggers | 74 | 7 | 12 |
| Draw / dig / reveal | 73 | 8 | 11 |
| Land play | 55 | 11 | 10 |
| Tokens / counters | 9 | 2 | 1 |
| Cleanup / SBA | 5 | 1 | 0 |

Keyword bucketing, first match wins (leans toward breakpoint).

## 4. Work breakdown (own branch, one adoption at the end)
| Step | Work | Days | Test |
|---|---|---|---|
| 0 | Census (section 5) | 2 | Smoke digests identical census on/off |
| 1 | In-apply logger (new thread-local, null in search; not `g_reveal_logger`, which would move Hinata's digest); ~90 log sites | 2-3 | Golden test: same log stream from both appliers; smoke byte-identical |
| 2 | `MTG_ONE_APPLIER` lever: `TakeTurn` calls `ApplyPlan` for plans that open no breakpoint | 1 | Off: byte-identical. On: every census-equal game keeps its digest |
| 2b | Classify each census difference: (1) executor drift -> adopt the searched line, no code; (2) `apply_one` wrong vs `EffectHandler` -> fix in `apply_one` (also fixes forecasts); (3) executor wrong -> no code | 0.5 per kind-2 class | Class disappears from census |
| 3 | Breakpoint plans: verified lines resolve by index inside the apply (Hinata mode 2 precedent); stop-at-breakpoint hook + re-solve loop in `TakeTurn` for unverified lines | 3-4 | Census on breakpoint phases; `MTG_FD_ORACLE` 0 on verified lines |
| 4 | Delete the executor applier (~3,000 code lines incl. the replay layer) | 2 | Byte-identical to the lever-on binary |
| 5 | Adoption: smoke/regression GT, held-out A/B, d8 b0 repros | 2-3 + compute | Usual bar at play settings |

Total 12-15 fixed days + 0.5 day per kind-2 class; expected 0-10 classes -> 13-18 days (~3-3.5 weeks). Basis: only 4 of
21 catalogued lockstep classes were rules/payment twins and they are fixed; effect leaves are shared; remaining known
differences are payment/install items removed by construction. Shorter than 5-8 weeks because the earlier plan priced
every census difference as a defect; here only kind-2 costs code, breakpoints have working precedents, and the replay
layer is deleted, not ported.

Kill criterion: stop and report if the census finds more than ~15 rules classes, or under ~80% of phases equal on any deck.

Risks: unverified-breakpoint re-solves must reproduce the executor's settings (salts, site tags, budget) or d>0
re-solves move; the depth-0 runner's play moves (d0 GT); log order where `ResolveStack` logs after the cast; London
bottoming trial games also run `TakeTurn` (mulligan play moves).

## 5. The 1-2 day measurement
`MTG_ONE_APPLY_CENSUS` (default off): in `TakeTurn` right after the plan is chosen (~4651), copy the state and run
`ApplyPlan` on the copy (quiet, isolated cache); at the end of `TakeTurn` compare fingerprints (hand / battlefield /
graveyard / exile by card number, tapped set, floating mana, life, library top, land drops). Per phase log: equal or
first differing field; opens a breakpoint?; fresh re-solve fired (`execgreedy` counter)?; time per applier excluding
re-solve. ~1 day to build (the trial-on-a-copy pattern exists 5 times in AIEngine.cpp), ~1 day for one pooled
smoke-sized batch over every suite deck plus classification. Gives the number of difference classes, the re-solve
rate, and executor apply time old vs new. Search cost is unchanged by construction; confirm with one wall A/B with the
hooks in (`MTG_PGO=0` both arms).

## 6. Not determinable statically
How many phases differ today (the FD oracle's 0/500 counts only realised wins worse than a proven win); whether inline
and stack resolution agree on trigger order, SBA timing, miracle/madness windows (no disagreement found); whether every
digest event can be emitted from inside the apply in the same order; re-solve frequency per deck; leftover cache /
thread-local state after an apply on the real state; mulligan/generation effects (regenerating keep tables / value
leaves afterwards is a USER call); which references reach the viewer's hand-back path; the A/B result and slower games.
