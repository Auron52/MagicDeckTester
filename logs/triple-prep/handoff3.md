# Triple Triad Stage 4 prep explosion -- handoff 3 (Claude subagent, 2026-12-13 ~14:15 UTC)

Predecessors: `logs/triple-prep/handoff.md`, `logs/triple-prep/handoff2.md` (read them for the fold history).
Worktree `/workspaces/MagicDeckTester/.claude/worktrees/triple-triad-codex`, branch `wip/triple-triad-codex`.
Scratch S = `/workspaces/MagicDeckTester/build/scratch/claude-triple-fold/`.

## Done (commits; pushed to wip/triple-triad-codex up to 36df6b47c)

- `a98897d46` (Triple-only): `MTG_PREP_EMIT_CUT` (default ON) in MainPreparationPlans: the pool-dominance
  survivors' base enumerations stop once something is listed (root no-preparation list or an earlier survivor)
  and the decision budget is Exhausted/Overrun -- the same test the DFS applies before every child (the DFS
  already charges one kDeadCross unit per child, which is why it always ran to ~18,000 children = the whole
  20 ms budget and then emitted ~229 survivors for free). Re-pricing: order kept, larger budget = longer prefix,
  budget nullptr (unlimited) = every survivor as before. Plus census: BIGLIST real/lazy split (level 3) and the
  real part's axis composition (level 4); `MTG_CTT_DUMP=1` (Ulamog target classes of a board with > 300
  two-target options; diagnostic).
- `2b908f8fc` (GENERAL, all decks): every real-decision chooser owns its decision budget: the triad gate removed
  from ChooseRealCrossingFetch / FaceUp / Land / UpkeepLegend, ChooseRealResolutionFetch / Land,
  ChooseRealAttackLand; a scope added to ChooseRealCrossingReanimate / Lands / Horn (they had none).
  ChooseRealUpkeepResponses' scope (50875c761) is effectively Triple-only already: DecideUpkeepResponses only
  runs under HasTriadPriorityWindow (UpkeepTriad trigger).
- `36df6b47c` checkpoint in `docs/design/analysis-Triple Triad.md`.

## Measurements (s1 gi3 d5 b20, MTG_RSS_CAP_GB=4, 1 thread)

| binary | change | result |
|---|---|---|
| fold12 (157aa8378) | before | killed at 7 min, 3.4 GB, not finished |
| fold13 (emit cut) | a98897d46 | FINISHES: win T8, 2:20.8 wall, 2.95 GB peak RSS, 3,994,752 units |
| fold16 = A (a98897d46) + census 4 | same | identical units (deterministic), 6:54 wall under contention |
| A + MTG_ENUM_CHARGE=1 | info only | win T8, 2:34 wall, 2.52 GB, 5,359,421 units (no gain; lever stays OFF, USER-owned) |
| A + MTG_PREP_TUTOR_FOLD_VERIFY=1 | verify | PASS (no abort), win T8, 2:28.6, 2.85 GB, 3,994,759 units |
| A + MTG_PB_LAZY_CANDS_VERIFY=1 | verify | PARTIAL: 43,009 PbLazyAppend appends verified, NO mismatch, then the 10 GB cap at 22:10 (the verify materialises every lazy list, x3 at the 2.9M FSLineWin node). Completing it needs a ~16-20 GB cap on a quiet box |

perf (p13, fold12): ~58% of samples under MainPreparationPlans; base enumeration (EnumeratePlansCore +
AppendSubdecisionAxes) ~55%; the preparation DFS itself ~25%; scoring small.

Census after the cut (r16, level 4): 15 BIGLISTs per game. T8 SolveWithLookahead lists of 437,962 / 146,114 /
148,080 entries are ALL REAL, one preparation script, no axis (`no-axis=437770`, ctt=0): one base board's plain
odometer, at depth-1 nodes with the budget already exhausted. One FSLineWin T8 list: 17,608 real + 2,930,088
lazy (prep=0). T3: bp variants 74k + land-search pins.

## Ulamog (priority 2) finding

The Ulamog target fan is NOT what builds the big lists: MTG_CTT_DUMP never fired (no board with > 300 two-target
options) and every big REAL list has ctt=0. Identity fold already exists (CastTriggerTargetFoldKey). Refusals
that keep classes singleton: auras and enchanted lands (aura_attached_to / linked), Utopia Sprawl's chosen colour.
A structure-aware fold (isomorphic land+aura units) is NOT representable as multisets of classes (taking one
"enchanted land" and one "aura" is two outcomes: its own aura vs the other land's), so it would need an
orbit-deduplicated option list plus a matching width; not built (not needed for the repro). No lossy narrowing
built. The 2.93M lazy FSLineWin entries are probably the lazy CTT fan (fan kind not yet censused).

## Parked exact perf patch

`S/runsort.patch` (git diff, applies to TurnSolver.cpp): PbLazyOrderFs stable-sorts RUNS (each real entry, each
whole fan sharing its prototype key) instead of 2.9M indices whose comparator called PbLazyLayout::Locate
(linear in the block count, ~230 appended endpoint layouts) twice per comparison. Exact (proof in the comment).
NOT applied: the regression tier's unit-gate build compiles mtg-core from the working tree, so the tree must stay
at B until bothB's build stage is past. Apply, build, run the repro (and MTG_PB_LAZY_CANDS_VERIFY=1, which compares
the lazy FSLineWin order position by position), commit as its own exact-perf commit.

## Running / queued jobs (all mine)

- smokeA: `MTG_PGO=0 MTG_BIN=S/mtg-A-tripleonly flock /workspaces/MagicDeckTester/build/scratch/claude_box.lock
  bash test/regression.sh --smoke`, PID 3498827 (shell), log S/smokeA.log, DONE marker S/smokeA.DONE. Waiting on
  the box lock (held by the orchard agent's batch). Purpose: non-Triple identity proof for the Triple-only commits
  (A = a98897d46 binary). Compare only, NEVER accept.
- unit build: `box_lane --slots 2 --cap-gb 3 -- ./build.sh release -- --target mtg-test`, log S/build-mtgtest.log,
  DONE marker S/mtgtest-build.DONE (contains rc). Tree at 2b908f8fc (B) + docs.
- chain PID 3507292: waits for smokeA.DONE AND mtgtest-build.DONE, copies smokeA's results to S/smokeA-save/,
  then `MTG_PGO=0 MTG_BIN=S/mtg-B-general flock .../claude_box.lock bash test/regression.sh --both`, log
  S/bothB.log, DONE marker S/bothB.DONE. NO accept. Do NOT edit src/ until bothB's unit-gate build is done.
- vlazy: `S/verify.sh S/mtg-A-tripleonly vlazy 2 5 MTG_PB_LAZY_CANDS_VERIFY=1` (queued in the lane), S/vlazy.err.


## Results since the first write (14:50 UTC)

- Unit: mtg-test built at 2b908f8fc (S/mtg-test-B). Focused `-tc='*riad*,*native*,*preparation*,*Native*'`:
  132/132 PASS (the continuation-test fix holds). FULL suite (`scripts/unit_par.sh`, 8 shards): 5033 cases,
  2 FAIL, both outside anything this agent touched (my commits since 157aa8378 change only TurnSolver.cpp + docs):
  `test/unit/test_known_library.cpp:130 CHECK(sizeof(Library) == 40)` and
  `test/unit/test_brainstorm.cpp:628 CHECK(AuraSpellCastLegal(s, 0, cur, 0))`. Owed: find which branch commit
  introduced them (likely earlier Triple/Codex src/core work; compare against origin/phase-1-2-deck-analyzer).
- smokeA (Triple-only binary A vs committed GT): 223 passed, 64 FAILED, 4 new -- FAILs spread over ~40 decks
  (worldfire, walls, stuffy, minotaur, midrangeburn, merfolkturns, hinata, fivecolour, extraturns, edf, ...).
  That breadth is this BRANCH's GT being stale against its engine (258 commits past the merge base; GT last
  accepted at d270b4b34), NOT evidence about the Triple-only commits. The identity proof therefore still needs a
  BASELINE smoke from the pre-prep-work binary: build 33b93c409 (= 55562379c^) in a scratch worktree under
  .claude/worktrees/ (build.sh puts its build/ on the volume), run `MTG_BIN=<that> regression.sh --smoke` under the
  box lock, and diff test/results/smoke.env against S/smokeA-save/smoke.env key by key (digests must be equal).
  smokeA's files are saved in S/smokeA-save/ (result txt, smoke.env, batch.log with units per job).
- bothB was KILLED at 14:45 UTC (chain exit 144, just after its batch started: the subagent's background tasks end with the subagent). NOTHING of this agent is running now. RELAUNCH from the parent's own background task: `cd <worktree>; MTG_PGO=0 MTG_BIN=S/mtg-B-general flock /workspaces/MagicDeckTester/build/scratch/claude_box.lock bash test/regression.sh --both > S/bothB.log 2>&1` (tree must be at 2b908f8fc src; it is). (Old marker paths: S/bothB.log, S/bothB.DONE.) Its FAILs vs GT will include the same
  stale-GT set, so the general fix's movement must be read as B vs A: smoke tier = diff bothB's smoke keys against
  S/smokeA-save/smoke.env (digest/avg) and units per job against S/smokeA-save/batch.log; regression tier needs an
  A baseline too: after bothB, run `MTG_BIN=S/mtg-A-tripleonly regression.sh --regression` under the lock and diff.
  Save bothB's test/results/*.env and test/logs/*/batch.log aside before that run overwrites them.

## Remaining, in order

1. (vlazy done: partial, see table.)
2. smokeA: every key should PASS vs GT (Triple is not a suite deck). If not, run the smoke of the pre-Triple-prep
   binary to separate stale GT from a real move.
3. Unit suite: `build/Release/mtg-test` filter `-tc='*riad*,*native*,*preparation*,*Native*'` first (the
   continuation test fix), then the full suite via `bash scripts/unit_par.sh build/Release/mtg-test` (lane).
   Then `test/scenarios` (see regression-testing skill for the runner).
4. bothB: per deck, which keys move (STATUS lines `exp= got=`), and units/wall per deck vs smokeA-save (smoke
   tier) -- slower/faster per deck. NEVER accept.
5. Apply runsort.patch (after bothB's build stage), build, repro + vlazy again, commit (exact perf).
6. 8-game check: `--games 8` d5 b20 `--threads 2` (lane --slots 2), Triple deck.
7. Update `docs/design/analysis-Triple Triad.md`, push wip/triple-triad-codex.

## Rules (verbatim from the brief)

- "Never wrap any command in a timeout."
- "One big process at a time, under flock build/scratch/claude_box.lock (two other agents share the box). Small
  work goes through `bash scripts/box_lane.sh --slots <=2 -- <cmd>` (box_lane.sh is not +x here, so call it with
  bash), and never hold a slot while idle."
- "MTG_RSS_CAP_GB is at most 20; the repro uses 4."
- "Pool runs into one `mtg --batch`."
- "No greedy pick inside the search window. "Do nothing" must always remain an option. The beyond-horizon
  provider default prep is the only permitted greedy site."
- "Sound folds default ON. Lossy narrowing defaults OFF and is USER-owned."
- "Never accept GT."
- "Never push the shared branch phase-1-2-deck-analyzer; push only wip/triple-triad-codex."
- "Never json.dumps cards.json."
- "Never touch Codex PID 2688203 or the stopped Coin launchers 2760531, 2761584, 2775190 and 2805337."
- "Rebase only, never merge."
- "Do not commit test/ref_bench.json, build.lock, run4.pid or the untracked decks/Triple Triad/ in PRIMARY."
- "Launch your jobs from your own background tasks and wait on them with PID- or marker-keyed waiters, never pgrep -f."
- Priority 1: "Make a node pay only for what it scores, by enumerating incrementally or lazily in the same order.
  That changes cost only, not which plans are reachable or how they are ranked, and it must be inert at unlimited
  budget: it is a re-pricing, not a removal."
- Priority 2: "Narrowing Ulamog to opponent-only or a fixed pick is LOSSY and USER-owned: do not adopt it, and do
  not build it unless the sound folds are not enough. If you need it, build it default OFF and say so."
- Priority 3: "Make the fix general, not Triple-only, as its own commit. Run ONE pooled deck-wide smoke + regression
  run (no accept) under the box lock and report which decks move and by how much: slower/faster per deck. Keep the
  Triple-only version as the commit before it, so the two can land separately if the USER prefers. Do not accept GT."

## Open USER questions

- MTG_PREP_EMIT_CUT changes Triple's budgeted play (re-pricing; inert at unlimited). Sound-by-construction claim:
  it is the DFS's own frontier cut applied to the deferred emission.
- The general budget-scope fix (2b908f8fc) moves other decks' budgeted play: land it with or separately from the
  Triple work (numbers from bothB).
- MTG_ENUM_CHARGE (USER-owned, OFF) measured on the repro: no gain (2:34 vs 2:21 wall, more units).
