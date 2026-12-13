# Triple Triad Stage 4 prep explosion -- handoff 2 (Claude subagent, 2026-12-13)

Predecessor handoff: `logs/triple-prep/handoff.md` (read it for the fold history before 1bed3160f).

## Done (branch wip/triple-triad-codex)

- `50875c761` WIP commit (local; push wip/triple-triad-codex only):
  1. **Real upkeep node owns its decision budget** (the main explosion). `ChooseRealUpkeepResponses` had no
     `DecisionBudgetScope`, unlike its cleanup / declared-attack / attack-defender siblings, so
     `TurnSolver::DecisionBudget()` read nullptr inside the node's rollouts and `MainPreparationPlans` ran
     UNBUDGETED in a `--budget-ms 20` game: one T8 call walked ~6M nodes / 186k endpoints and passed 4 GB
     (prog8). The six other real-node choosers (crossing fetch / face-up / land / upkeep legend, resolution
     fetch / land) got the same scope gated on `triad_rules_observable` (non-Triple untouched).
     NOTE for the parent/user: the same missing scope exists for every NON-Triple deck at those six choosers;
     fixing that would move other decks' play (the equip-route / AA-route DFS read DecisionBudget()). Left
     gated; surface it.
  2. `MTG_PREP_POOL_DOMINANCE` (sound, default ON): pool-superset dominance between preparation endpoints with
     the same pool-free board key and the same pool notes. Survivors replayed from root, key-checked.
  3. Rule (iv) X-in-menu check (the moved choice must be on the alternative board's menu).
  4. `MTG_PB_LAZY_CANDS_VERIFY` covers `PbLazyAppend`.
  5. New-only filter: a preparation Spell casting a new card counts as using it (engine defect behind the
     failing continuation test). Test fixed to select the continuation by its recorded preparation.
  6. `TripleTriadProvider::LazyCastTriggerTargetFan` (`MTG_TRIPLE_LAZY_CTT`, exact).
  7. `PutBounceFold::CouldArm`: FSLineWin / SolveWithLookahead no longer materialise a lazy list that the
     put-bounce fold cannot arm on (exact: no lazy fan varies the fields SingleDeviation reads). mat10 showed
     a T8 node of 280k real + 1.1M lazy plans materialised there for nothing (5.1 GB).
  8. `PbLazyMaterializeOrdered` prints its caller line under `MTG_PB_LAZY_MAT_TRACE=1`.

## Measurements (s1 gi3 d5 b20, 4 GB cap, 1 thread)

| binary | change | result |
|---|---|---|
| fold7 | pre-handoff | rc 137, 4:45.6, 4.53 GB |
| fold8 | + lazy CTT, pool fold | rc 137, 8:10.7, 4.19 GB |
| fold9 | + upkeep decision budget | rc 137, 1:17 / 2:03, 4.2-5.6 GB (now the FSLineWin materialisation) |
| fold10 | + mat trace | rc 137, 0:57, 5.1 GB; site = put-bounce fold (line 135837) |
| fold11 | + CouldArm | no materialisation; RSS 1.65-3.1 GB, still running at 7-11 min (killed: my experiment) |
| fold12 | + BigList census | big12: see diagnosis below |

The depth-1 call that builds the big list: budgeted, trunc, 735 endpoints, pool_drop 506, 229 bases,
tails 1,313,887 (280k real + ~1.1M lazy Ulamog target clones).

## Latest diagnosis (fold12 = HEAD of the WIP commit + `prepcensus::BigList`, run big12, stopped at 7 min)

- gdb11 (one sample at 8.5 min): FullSearchLineHybrid -> FSLineWin -> SimulateCombat -> SimulateOneCombat ->
  ChooseDeclaredAttackResponses -> ApplyUpkeepResponsePrefix -> CollectUpkeepResponses. perf11 has no usable
  call graph (no frame pointers); flat top: CollectPrioritySpellActions, UpkeepResponseChoice emplace_back,
  CollectActions, ApplyPlanDirect, EnumeratePlansWithLandBase, LandManaModeRecipesFor, GameState copy.
- `MTG_PREP_CENSUS=3` BIGLIST lines (search nodes with > 100k candidates, real + lazy):
  `FSLineWin n=1,385,823 depth=1 exhausted=1` once; `SolveWithLookahead n=437,962 depth=1 exhausted=1` x6,
  `n=408,968` x1, `n=146,114` x2, all at depth 1 with the decision budget ALREADY EXHAUSTED and the soft limit
  NOT suspended. So the time goes into BUILDING 0.4-1.4M-entry candidate lists at depth-1 nodes that then
  score only a candidate or two before the cut. The lists are mostly lazy Ulamog target clones (~600 ranks per
  Ulamog plan) over ~229 preparation endpoints.
- Note: the declared-attack and cleanup nodes (ChooseDeclaredAttackResponses / ChooseRealCleanupResponses,
  commit 0ab777279) suspend the soft limit for pass 0 (`ShallowPassCompletionScope`), so their pass-0 nested
  scoring is bounded only by overrun ceilings. Not the cause in big12 (soft_suspended=0 on every BIGLIST),
  but worth keeping in mind.

## Remaining, in order

1. Make an exhausted-budget node cheap: when DecisionBudget is exhausted at entry, MainPreparationPlans already
   stops after its first completion (`has_complete` starts true when the root list is non-empty), so find where
   the 437k-entry lists still come from (count per-node enumeration time; check EnumeratePlansWithLand caches,
   the CTT fan width, and whether the base enumeration of each endpoint is the cost). Options: (a) a sound way
   to enumerate lazily/incrementally so a cut node pays only for what it scores; (b) the USER-owned Ulamog
   target narrowing (Triple provider `CastTriggerTargetFixedPick`, as Keep Mana has; or opponent-only like
   Blood Sun) -- lossy, needs the user's OK and an A/B; (c) the parent-approved beyond-horizon provider-default
   preparation does NOT apply here (these nodes are depth 1, in-window).
2. Repro must finish: record wall + RSS.
3. `MTG_PREP_TUTOR_FOLD_VERIFY=1`, `MTG_PB_LAZY_CANDS_VERIFY=1` runs.
4. Build `mtg-test` (PAUSED by me at 57/218 to free the lane; nothing running) (`./build.sh release -- --target mtg-test` via box_lane --slots 2 --cap-gb 3; paused twice
   to free the lane), run Triad/native/preparation filters, full suite, then test/scenarios.
5. 8-game check: `--games 8` d5 b20 `--threads 2`.
6. Non-Triple GT identity: full smoke under `flock /workspaces/MagicDeckTester/build/scratch/claude_box.lock`,
   compare only, NEVER accept.
7. Push wip/triple-triad-codex; update the checkpoint in `docs/design/analysis-Triple Triad.md`.
8. Surface: a Triple provider prune for Ulamog targets (opponent-only, like Blood Sun's
   CastTriggerTargetsOpponentOnly, or Keep Mana's CastTriggerTargetFixedPick) is a USER-owned lossy decision;
   the Ulamog fan is ~600 ranks per plan here.

## Rules (verbatim from the brief)

- "Builds: ./build.sh only."
- "One big process at a time, under `flock /workspaces/MagicDeckTester/build/scratch/claude_box.lock`. Other agents also use that lock; wait for it, never bypass it."
- "Small jobs (single repro, gdb, a 2-core build) go through `bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots <=2 --` and must not hold a slot while idle."
- "Never use timeout."
- "Never kill other sessions' processes. Codex PID 2688203 is protected."
- "Waiters are PID- or marker-based."
- "Never json.dumps cards.json. Never touch references/."
- "Push wip/triple-triad-codex only, never the shared branch. Never accept GT."
- "'Do nothing' must always remain an option at every search root."
- "Scratch goes under build/scratch/claude-triple-fold/."
- Parent ruling: a provider-default preparation beyond the horizon is allowed "as long as it lives in the
  provider; it applies only at remaining depth <= 0; in-window search keeps full branching", as a validated
  play change; prefer a sound fold first.

## Scratch

`/workspaces/MagicDeckTester/build/scratch/claude-triple-fold/`: `repro.sh <bin> <tag> [ENV=..]`,
`gdbcap.sh <bin> <tag> [ENV=..]` (gdb; stacks at exit / interrupt), binaries mtg-fold8..11, logs *.err/*.out.
