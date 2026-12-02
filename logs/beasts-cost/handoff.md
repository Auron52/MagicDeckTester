# Beasts keep-table cost investigation: HANDOFF (2026-12-02 ~16:50 UTC)

Branch `wip/beasts-cost`, worktree `/workspaces/MagicDeckTester/.claude/worktrees/beasts-cost`
(from `origin/phase-1-2-deck-analyzer` at `af6959912`). Nothing built in it yet. No engine process has
been run by this agent.

## GATE -- read first

Do NOT run any engine work (bench, build, replay) until
`/workspaces/MagicDeckTester/build/scratch/walls-gen/scout.log` contains `=== GEN-TIME PROJECTION`
(or the Walls chain status `/workspaces/MagicDeckTester/build/scratch/walls-gen/status` shows
WALLS_GEN_FAILED / WALLS_STOP). At handoff the Walls chain (pid in `.../walls-gen/chain.pid`) was in
its R=1 recommend scout (started 16:44:58Z; the Beasts scout took ~6 h). The scout
takes hours. After the gate: engine work ONLY via
`bash scripts/box_lane.sh --slots 1|2 --cap-gb 4 -- <cmd>`, `--threads <= slots`, at most 2 slots.
NOTE: box_lane sets no CPU affinity, and MTG_KEEP_BENCH uses AffinityCpuCount threads -> always wrap
with `taskset -c 30,31` (one physical core, HT siblings). `bench.sh` already does that.

## Running jobs / monitors

All stopped by this agent at handoff (Monitor tasks and `run_in_background` waiters). Nothing of mine
is running. The Walls chain is NOT mine; do not touch it.

## Findings so far

### F1. Beasts' cost is the BULK, not a tail
* Scout: `/workspaces/MagicDeckTester/.claude/worktrees/maze-gen2/build/scratch/beasts-mulligan-scout.log`
  (two invocations; projection uses the second only: 13,816 s, 1,553,882 tasks = 951,952 size-7
  cell-sides + 601,930 sub cell-sides, 32 threads, PGO binary at src `ef7a786`, X unset, r_batch 16).
* Per-rollout floor cost from monitor lines: size-7 **0.323 thread-s**, sub **0.224 thread-s**
  (overall 0.285). Comparable d1 b3 decks: Angels 0.055, Pirates 0.13 -> Beasts is 2.5-6x per rollout.
* Slow log (`maze-gen2/decks/Beasts/Beasts.keepmodel.exhaustive.raw.json.slow.log`): 20 keep-rollouts
  >= 30 s totalling 971 s = **0.14%** of the floor's ~692k thread-s. So MTG_DECISION_WORK_X=1000 (a tail
  cap) is expected to cut little; and a priced ceiling MTG_DECISION_PRICED_X=100 is already default ON
  at budgeted roots since 2026-11-03. Still MEASURE it (deliverable a).

### F2. The printed projection overstates FAST ~2.4x (model, validated)
* `floor_report_maybe_stop` (src/analyzer/ExhaustiveKeep.cpp ~5088): COMPLETE = cells x 40 / rate,
  FAST = COMPLETE x 0.5, i.e. assumes 20 rollouts per cell-side. `rate` = fed TASKS / elapsed.
* Finished fast (R30, flip_eps 0.1, rb16) raw profiles, 40 decks (`rawcounts.py`/`rawcounts.txt`):
  rollouts per size-7 cell-side 4.3-8.5 (median ~6.3), per sub cell-side 8.5-34.8 (median ~18). Raw
  counts == the generator's roll7/rollsub counters (Spirits 6.32 vs 6.39; 19.4 vs 19.41).
* Model "rollouts x scout per-rollout cost" reproduces Melira Pod's real fast run within 5%
  (156k s predicted vs 164,419 s actual; logs/Melira Pod_mullgen/{scout,gen}.log).
* Applied to Beasts (32 threads, scout's PGO binary):

| | p10 | p25 | median | p75 | p90 | max |
|---|---:|---:|---:|---:|---:|---:|
| FAST, r_batch 16 | 40.1 | 43.6 | 48.6 | 56.5 | 60.3 | 71.0 h |
| FAST, r_batch 8 (origin default now, main.cpp:204) | 37.7 | 40.9 | 45.6 | 52.3 | 56.3 | 64.5 h |
| FAST, rb8 + probe carry | 32.1 | 35.2 | 39.9 | 46.7 | 50.7 | 58.9 h |
| COMPLETE (R40 decks' meanR7, sub at 40) | | 74.6 | 83.3 | 104.0 | | h |

  Using Beasts-sized decks' depth: as-Bruna 50.7, Hinata 52.3, Melira 43.9, Five Colour 42.4, Maze's
  End 55.7, EDF 59.6 h (rb8, no carry). Empirical actual/scout-FAST ratios: Melira 0.52, KittyEquipment
  v2 0.65, Pirates 0.67.
* So the realistic FAST is ~45 h (p90 ~56 h) BEFORE any engine fix -- under the 72 h cap but not
  "well under". The probe carry probably will NOT apply: PROBE-CARRY requires play_digest equality
  (ExhaustiveKeep.cpp ~1936), and origin src (8fc0e09) is 109 commits / 30 src files past the scout's
  (ef7a786); X=1000 may also move the digest. Check on origin's binary: the bench prints the
  rollout-config play digest (scout's: 62a70ac8a37b7186).

### F3. Which hands cost (weak, read-only evidence)
* `journal_cost.py`, `journal_contrast.py`, `journal_wt.py` map journal records (completion order,
  `maze-gen2/decks/Beasts/...journal.bak1`, read-only) onto 300 s monitor windows. Index->comp mapping
  verified (200,000/200,000 win-turn agreement with the probe chunk).
* Window cost 0.19-1.04 thread-s/record. The dearest windows hold Wild Growth (0.86 copies avg) +
  Utopia Sprawl (1.06) with NO fetch/Forest/Packleader; the cheapest have Packleader 0.88, Forest 0.40,
  auras ~0.1. Cost is NOT explained by non-win rate (14% in both). Caveat: the dearest windows are all
  from the first invocation, which may have run on a contended box. Treat as a lead only.
* Prior census (docs/design/analysis-Beasts.md, Stage 5 "Search-cost branch census", d5/b20): Utopia
  Sprawl was 73.4% of raw odometer combinations before the G/R colour prune; Wild Growth 8.9%; Kaheera
  companion 8.8%. A land-Aura host fold "priced at 1.91x fewer raw combinations" was NOT applied
  (distinct hosts differ in same-turn mana / karoo bounce). The shipped sound fold is
  FoldInterchangeableAuraHosts (same name + same tapped state, featureless, karoo exclusion);
  docs/design/land-aura-host-decision.md.
* Setting screen (`maze-gen2/build/scratch/beasts-mulligan-setting.log`): d1 b3 = 4,255 units/rollout,
  d1 b1 4,263 -> the budget barely binds; d1 b3 is already the cheapest arm.

## What remains, in order
1. (gate) Wait for the Walls projection line.
2. (a) X=1000 factor on the scout's own binary: staged copy at
   `/workspaces/MagicDeckTester/build/scratch/beasts-cost/old/` (mtg-analyze-pgo-ef7a786, decks/Beasts
   with the d1 b3 profile + gencache, maze-gen2's cards.json). Run, e.g.
   `bash scripts/box_lane.sh --slots 2 --cap-gb 4 -- bash /workspaces/MagicDeckTester/build/scratch/beasts-cost/bench.sh <old>/mtg-analyze-pgo-ef7a786 <old> 2000 0 old_x0`
   and the same with X=1000 (`old_x1000`). Outputs in `build/scratch/beasts-cost/runs/<tag>.{err,dump.tsv}`;
   compare units/rollout, CPU ms/rollout, digest. (MTG_KEEP_BENCH ignores the gencache digest, so no
   rediscovery.) Corrected projection = F2 model x measured factor.
3. Build origin in the worktree: `bash scripts/box_lane.sh --slots 2 --cap-gb 4 -- ./build.sh`. Stage a
   `new/` copy like `old/` (worktree cards.json + maze-gen2's Beasts.profile.json, which has value_play;
   origin's profile LACKS value_play -- commit 484bb8212 is only on wip/maze-gen2). Bench X=1000 to get
   origin's per-rollout cost and play digest (probe-carry validity).
4. (b) From the bench dumps (per-rollout ms/units/hand), find the expensive hand classes; replay a few
   with the recipe `MTG_KEEP_REPLAY_LIST=<one-line list> MTG_DECISION_PROGRESS=1 MTG_BRANCH_STATS=1
   MTG_BP_DERIVE_SLOW_MS=20 <mtg-analyze> decks/Beasts/Beasts.cod --cards-json src/cards/data/cards.json
   --gen-mulligan recommend` (replay does NOT ignore the gencache digest -> use MTG_KEEP_BUCKETS_FROM or
   expect rediscovery). perf works (perf_event_paranoid=2); callgrind available (method:
   docs/design/selesnya-keepgen-bulk-cost.md). Test the Wild Growth / Utopia Sprawl lead first.
5. (c) Rank fixes by projection cut, each marked sound / price / lossy-needs-A/B. Already-known
   non-engine items: projection formula (F2), r_batch 8 already default.
6. (d) Any built change: units + relevant scenarios; commit on wip/beasts-cost; push wip only.
7. Write logs/beasts-cost/report.md (the parent asked for it committed on wip/beasts-cost; the Write
   tool refused it from a subagent, so return its content in the final message if that recurs).

## USER rulings from the brief (verbatim)
* "reducing the generation setting is usually something I will reject unless we have a really good plan or can show that the effect is minimal somehow. In particular reducing R is something I have seen a Codex agent do without running it by me and that is not a tool that agents can utilize. They probably should not even bring it up". Never propose an R cut.
* "Other settings are possible if we can show the impact is minimal. The same Codex engine found that batch 8 vs the original of 16 made almost no impact on existing decks, but was a bit cheaper. That is the kind of change that is worth considering".
* "most of it was done using simulated tables and only very little with a full generation. Simulation is key to make these test practical."
* The fast and complete recipes are both approved.
* Cap: "a loose ~3 days (72 h)", well under preferred: "usually a run that long means we need to bring more tools to bear on the problem."

## Brief constraints (from the parent)
Never touch decks/Beasts/* journals, the probe chunk, or anything in decks/Walls in any checkout.
Do not push the shared branch; wip/beasts-cost may be pushed. No `timeout`; PID waiters, never
`pgrep -f`; ripgrep is not installed (use grep); scripts lack +x (call with `bash`); numpy is not
installed. Hand off at ~250K context.
