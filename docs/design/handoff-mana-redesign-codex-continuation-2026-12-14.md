# Mana prototype A: Codex continuation — 2026-12-14 04:27 UTC

## Current update — 2026-12-14 09:13 UTC

Prototype A remains unadopted. The private prototype branch is pushed and
clean, source tree still `af72a96edba169359c4d9b0ca5653be1109c6c9a`.
No shared defaults, ground truth, clean-deck ledger or references changed.
The 06:59 and older sections below are history; this section owns the live
job and next action.

- The frozen-i137 five-population cohort covers 5,000 held-out paired seeds
  per deck. It pools to 8 better / 59 tied / 2 worse decks, with Jumbo +2
  and Cyclone +1. A/original in-game thread CPU is 1.068410 across 345,000
  paired games. Script, exact per-deck sums and report:
  `logs/mana-proto-a/fresh1059-complete/pooled-i137-five*`.
- Cyclone 1523884's A T5→T6 play loss persists at 20, 40, 80 and 160 ms;
  A reaches T5 at 320 ms, using 879,016 versus 146,592 units at 20 ms.
  The ten-job controlled sweep is archived at
  `logs/mana-proto-a/cyclone-budget1061/`. It does not justify a default
  budget change; the shipped pooled Cyclone deficit remains +1.
- The A-only, one-worker, 30 GiB depth-8/unlimited retry of six later
  AccomplishedAlchemist seeds is live in `S8/recover1019-f1059b-trial30/`.
  At 09:13 UTC engine PID 478485 was CPU active on its first seed 1523401,
  about 1 h 44 m elapsed and 11.7 GiB RSS, with no completed game row.
  Do not cancel or restart. The pinned script, targets and failed 16 GiB
  attempt are under `logs/mana-proto-a/fresh1059-complete/recover/`.
- Composite candidate source commit `1a63140c1` is pushed separately on
  `origin/wip/mana-proto-a-bpcomp-20261214`, but the measured Gods T7→T8
  regression and added work make it unsuitable to cherry-pick. No source
  changes were made in this continuation.
- A matched cache-toggle Gods diagnostic shows candidate-on T7 and T3
  depth 4 with the game line cache off, while disabling the in-window cache
  alone leaves T8 and depth 3. This localizes a finite-budget scheduling
  sensitivity; it is not a validated cache/default fix. Six exact one-game
  receipts are in
  `logs/mana-proto-a/bpcomp1057-gods1519162/budget-sweep/cache/`.

**Next:** watch PID 478485 and streamed receipts. For each completed A job,
compare its depth-8 win turn with the target in `f1059b-trial30-prep.md`.
When terminal, verify exit, six CLI banners, six `.wins`/`.units`, FD lines,
archive the exact receipts, update the validation memo and checkpoint,
commit and push. If the 30 GiB cap aborts, record the incomplete verdicts
as inconclusive and investigate a result-neutral memory-bound retry. Keep
the recommendation **hold adoption** while either strict gate fails.

## Historical update — 2026-12-14 06:59 UTC

The private prototype branch is the only branch changed; its source tree is
still `af72a96edba169359c4d9b0ca5653be1109c6c9a`. No shared defaults,
ground truth, clean-deck ledger or references have changed. The 05:08 and
04:27 sections below are retained as history; this section supersedes their
live-job lists and next actions.

- `fresh1059` finished with engine exit and launcher final rc 0. Its COMPLETE
  69-deck × 1,000-seed-per-arm artifacts on seeds 1523000–1523999 are at
  `logs/mana-proto-a/fresh1059-complete/`. Five decks improve, 62 tie, 2
  worsen; 28 games are earlier, 7 later and 1 recovered with A. A/original
  thread CPU is 1.07536; all nine FD seeds appear in both arms.
- Eight complete populations (8,000 seeds per arm per deck) pool to
  **9 better / 58 tied / 2 worse decks**. JumboCactuar remains +2 and
  UnpredictableCyclone is +1 summed turns; NivMizzetCombo is now −1. The
  mixed-binary pooled A/original CPU ratio is 1.07131. The exact per-deck
  deltas are in `logs/mana-proto-a/fresh1059-complete/pooled-eight.json` and
  the decision memo is `docs/design/mana-proto-a-validation-status-2026-12-14.md`.
- Of fresh1059's seven later A games, Cyclone 1523884 recovers at d8/b0.
  The two-slot replay of the other six, all AccomplishedAlchemist, exited
  137 at its 16 GiB memory cap after two hours with zero completed games;
  its failed-attempt receipts are archived at
  `logs/mana-proto-a/fresh1059-complete/recover/f1059b-2worker-cap16/`.
  An A-only, one-worker, 30 GiB sequential retry is now running at
  `S8/recover1019-f1059b-trial30/`, started 07:37 UTC, engine PID 478485
  at launch. Do not cancel. Verify its terminal engine exit, six CLI banners,
  six win/unit receipts and FD lines, then archive results and update the memo.
  EDF 1523110 is a separate A-only win at play and d8/b0, archived at
  `logs/mana-proto-a/fresh1059-complete/recover/f1059c/`.
- The complete Alchemist fresh1059 slice uses 2.123× original CPU for 1.014×
  charged units. Payment repair costs 1,219.7 seconds, about 70% of the
  deck's excess CPU; 97% of ordinary-payment probes complete. Per-game
  counters and a second independent outlier are archived at
  `logs/mana-proto-a/fresh1059-aa-c81-cpu/`.
- Cyclone seed 1523884 was replayed at profile depth 6 and explicit
  20/40/80/160/320 ms. Original stays T5; A remains T6 through 160 ms
  and reaches T5 only at 320 ms, using 879,016 versus 146,592 units at
  20 ms. Ten jobs complete, controls match fresh1059 and no FD appears.
  The exact receipts are `logs/mana-proto-a/cyclone-budget1061/`.
- The composite breakpoint candidate still has Gods 1519162's T7→T8
  play-settings regression, and q1 deterministic work rises 7.4% per arm.
  Its measured CPU comparison is provisional. Do not cherry-pick bpc1;
  preserve EDF's useful line while diagnosing the extra H4 work.
  The measured candidate source commit `1a63140c1` is now pushed on the
  separate `origin/wip/mana-proto-a-bpcomp-20261214` branch for reproduction.
- A print-only candidate-on Gods 1519162 dump at 20 ms preserves T8,
  digest `52fbf903f45d52f8` and 79,930 units. All 41 after-apply
  composite entries occur at T5/T7 depth 1, with none in T3 H4; the dump
  does not identify the H4 compound origin. Receipts and classification:
  `logs/mana-proto-a/bpcomp1057-gods1519162/budget-sweep/devseq/dump-on20/`.
- A matched print-only wave-shape replay preserves the off T7 / on T8
  outcomes and units. Whole-game wave applies rise 12,243→19,663, but
  the node-level counts cannot isolate the T3 H4 pass. Receipts:
  `logs/mana-proto-a/bpcomp1057-gods1519162/budget-sweep/shapes/`.

**Next:** watch and archive the six A-only Alchemist d8/b0 replays, recheck the
strict adoption gates, and present the evidence to the user. The pooled
no-worse-deck gate currently fails on JumboCactuar and Cyclone, so hold
adoption. Keep the shared branch unchanged. Run
`python3 scripts/check_references_safe.py` at session close.

## Historical update — 2026-12-14 05:08 UTC

The 04:27 job and action lists below are retained as history; this section
supersedes them. The private prototype branch remains the only branch changed.
No source, shared defaults, ground truth, clean-deck ledger or references have
changed. The frozen i137 source tree and binary SHA below remain authoritative.

- `fresh1055` and `fresh1057` both finished with engine/analyzer exit 0 and
  complete 69-deck × 1,000-seed-per-arm artifacts. Their archives are at
  `logs/mana-proto-a/fresh1055-complete/` and `fresh1057-complete/`.
  Fresh1055's four later games all recover at d8/b0; its Hinata tail changed
  neither win turn nor digest. Fresh1057's sole later game also recovers at
  d8/b0. All nine fresh1055 and seven fresh1057 forecast-divergence seeds
  appear in both arms.
- Seven complete fresh populations (7,000 seeds per arm per deck) pool to
  **8 better / 59 tied / 2 worse decks**: NivMizzetCombo +1 and JumboCactuar
  +2 summed paired turns. Historical mixed-binary A/original thread CPU ratio
  is 1.070666. The updated decision memo is
  `docs/design/mana-proto-a-validation-status-2026-12-14.md`.
- A focused frozen-i137 20/40/80 ms sweep of the four known later Jumbo/Niv
  seeds is archived at `logs/mana-proto-a/loss-budget1060/`. All four A losses
  recover the earlier turn at 40 ms, but Niv 1521226's original arm changes
  T6→T7→T6 across 20/40/80 ms. Keep the shipped settings and strict pooled
  bar; this is budget-sensitivity diagnosis only.
- The candidate's q1 sample finished all 880 identical jobs versus i137
  `fresh1049` (4,400 games per arm). Exact comparison and reproducer are in
  `logs/mana-proto-a/bpcomp1057-q1/`. Candidate improves EDF 1519426 in both
  arms and 1519700 in A, but worsens Gods 1519162 in both arms. Deterministic
  work rises 7.4% per arm; measured job CPU rises 23.5% pooled with census
  logging and differing concurrent load, so that CPU ratio is provisional.
  A focused Gods budget sweep shows the lever-on T8 at the shipped 20 ms
  becomes the same T7 play digest as lever-off from 40 ms onward. This supports
  finite-budget displacement. A print-only P16 turn-3 ledger localizes the
  change: depth-4 hybrid pass work rises 3,281→16,042 units at 20 ms, and
  committed depth falls from 4 to 3. The compound slot behind that added work
  remains unidentified. A whole-game dev-seq census apportions the lever-on
  79,930 units into 72,581 first-pass, 740 in-place second-pass and 6,609
  deferred second-pass units; 437 composite handouts produce only three fresh
  post-states. These are after-apply observations, not safe pre-apply pruning;
  a P17 pass ledger splits H4's extra 12,761 units into breakpoint wave
  +5,452, enumeration +3,493, main-phase search +3,770 and breakpoint
  node +46. The state key is identical on/off. See the Gods replay report;
  **do not cherry-pick candidate bpc1**.
- `fresh1059` is the only live big population, on seeds 1523000–1523999 with
  frozen i137, 28 workers, 30 GB cap. Driver PID 426108, heavy wrapper 426159,
  engine PID 426170, log `S8/fresh1059.log`, batch `S8/fresh1059/`. At 05:08
  UTC, about 2,908/13,800 job results were written; the process is healthy.
  Its launcher `S8/launch1059.sh` retries an RSS-137 exit (up to three 20-worker
  resumes), then runs `analyze1017.py` and writes `final rc=` to the log.
  A provisional paired scan at 05:44 UTC covered 38,980 games and found 19
  earlier and seven later A wins. Cyclone 1523884's T5/T6 play-settings loss
  recovers to T5/T5 at d8/b0 (different digests), archived at
  `logs/mana-proto-a/fresh1059-complete/recover/f1059a/`. The other six later
  games are AccomplishedAlchemist seeds 1523401, 1523453, 1523669, 1523850,
  1523885 and 1523948; their d8/b0 replay is running as
  `S8/recover1019-f1059b/` in the two-slot small lane. Rescan after more
  chunks finish. At 06:05 UTC, 39 whole deck slices have finished: 2 better,
  35 tied, 2 worse (AccomplishedAlchemist +3 and Cyclone +1 summed turns).
  The full 69-deck population is pending.
- A fresh1059 AccomplishedAlchemist c81 CPU outlier is archived at
  `logs/mana-proto-a/fresh1059-aa-c81-cpu/`: the two completed 10-game jobs
  tie on average win turn, but A uses 1,374,619 ms thread CPU versus 81,193 ms
  original, with only 1.085× deterministic units. Seed 1523817's A per-game
  counters assign 1,050.7 seconds to payment repair. This is a separate cost
  gap to investigate after the full-population CPU result. The same archive
  includes an independent fresh1051 c22 pair with 11.96× A/original CPU and
  275.3 seconds of A repair work on seed 1520223.
  The archive now also has the complete fresh1059 Alchemist slice: 1,000 games
  per arm, A/original thread CPU 2.123× versus only 1.014× charged units.
  A's repair timer sums to 1,219.7 seconds, about 70% of the deck slice's
  CPU excess; 97.0% of ordinary-payment probes complete. All raw per-game
  counters and job receipts are compressed under `whole-slice/`.
- Fresh1059 EDF 1523110 is an A-only held-out win: original unwon/A T8 at
  play settings and again at d8/b0 on frozen i137, with no FD and engine exit
  0. Both play-settings c11 receipts and the replay are archived at
  `logs/mana-proto-a/fresh1059-complete/recover/f1059c/`. Preserve this useful
  line while optimizing; it is distinct from EDF 1519700's shared
  composite-breakpoint gap.
- At 06:53 UTC, fresh1059 has 63/69 whole deck slices and 63,540 paired
  games complete, with the same seven later A games already under recovery.
  NivMizzetCombo is −2 summed turns in this slice, offsetting the +1 across
  the previous seven populations. The full-population terminal result is
  pending; keep its driver and the six-game Alchemist d8/b0 replay running.

Next: keep fresh1059 running, then verify terminal status, archive the same
six artifacts plus wall, classify FDs by arm, replay every later game at d8/b0,
and update/push the private branch. Trace which compound work occupies Gods'
turn-3 H4 pass, then preserve the earlier line at 20 ms before any cherry-pick
or full-population gate. The strict adoption
bar still fails on NivMizzetCombo and JumboCactuar; preserve useful candidate
lines when addressing finite-budget losses. `python3 scripts/check_references_safe.py`
must pass at session close. The candidate worktree is separate and its q1
process has exited; no candidate source has been edited in this continuation.

Continue the active goal from
[`handoff-mana-redesign-to-codex-2026-12-14.md`](handoff-mana-redesign-to-codex-2026-12-14.md).
The user's latest instructions are, verbatim: “Please pick up from
docs/design/handoff-mana-redesign-to-codex-2026-12-14.md on the mana redesign
prototype branch.” and “Please create a goal for this work so it continues.”
All earlier user rulings quoted verbatim in the initial handoff remain binding;
there has been no new design ruling or adoption authorization. **Do not adopt A,
change defaults on the shared branch, accept ground truth, update the clean-deck
ledger, cancel long runs, or touch references.**

## Worktree and validated source

- Worktree `/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a`, branch
  `wip/mana-proto-a-20261210`; push this private branch directly. HEAD at this
  handoff is `9dac9c3a6` (docs/logs). It is clean and pushed.
- No source edits in this Codex continuation. `HEAD:src` remains
  `af72a96edba169359c4d9b0ca5653be1109c6c9a`, last source commit
  `c2d7d3ff5`. Validated Release binary `S8/mtg-i137-fd`, SHA-256
  `9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af`.
  `S8=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8`.
- Primary checkout stays on `phase-1-2-deck-analyzer`, untouched. Candidate
  source is in `mana-proto-a-fd`, branch `wip/mana-proto-a-bpcomp-20261214`,
  commit `1a63140c1`; candidate binary `S8/bpcomp1057/mtg-bpc1`, SHA-256
  `7b9a54c5571f1154517ce05ada0b71111dcadb6e6f4ee8af71eaf4459f356cc0`.
  Do not edit or cherry-pick that worktree while its owner/sample is live.

## Historical 04:27 jobs

1. **fresh1055** i137 population, 69 decks × 1,000 seeds per arm,
   1521000–1521999. Driver PID 355413, engine PID 355481, log
   `S8/fresh1055.log`, batch `S8/fresh1055/`. At 04:22 UTC, 13,798/13,800
   chunks finished; only old/trial Hinata c69 remain. Slowest trial seed
   1521692 had run 3.40 h with active heartbeat; do not cancel. The 68
   completed decks: 3 better (Elves -0.014, EDF -0.005, Bruna -0.002), 64 tied,
   NivMizzetCombo worse +0.002; 23 earlier / 4 later games. The 9 FD seeds
   seen are all in both arms. All four known later games were replayed at
   d8/b0 with i137 and recover; archive `logs/mana-proto-a/fresh1055-complete/recover/`.
   Completed-deck A/original thread CPU ratio 1.07282, excluding Hinata.
2. **fresh1057** i137 population, same setup, 1522000–1522999. Driver PID
   387783, engine PID 388311, log `S8/fresh1057.log`, batch `S8/fresh1057/`.
   At 04:27 UTC about 10,335/13,800 chunks finished; at 04:22 UTC 49,690
   paired games had one later A win (AA 1522482, T5->T6), replayed d8/b0
   as T5/T5 same digest, no FD. Archive
   `logs/mana-proto-a/fresh1057-complete/recover/f1057a/`.
   Five provisional FD seeds are all both-arm; reclassify from all `batch*.err`
   after finish. Re-scan paired wins for new later seeds as jobs complete.
3. **bpcomp1057 q1** focused candidate sample, 880 jobs / 4,400 games per
   arm across 10 decks, engine PID 376654, `S8/bpcomp1057/q1/`. At 04:27 UTC
   779/880 job results were written, process active with two workers. The
   candidate worktree is owned by an earlier Claude agent; check its branch
   log and `logs/mana-proto-a/bpcomp1057-handoff.md` there when it finishes.

The Codex tool waiters for fresh1055, fresh1057 and q1 are yielded cell IDs
22, 95 and 311 respectively; each was verified live. If a cell cannot be
resumed, inspect the captured engine PID and batch/meta directly. A finalized
turn alone does not prove a job will wake the agent. `automations.peek` found
no tasks and this tool session exposes no `automations.create` action; the
active goal supplies ongoing continuations.

## Published evidence and current recommendation

- [`mana-proto-a-validation-status-2026-12-14.md`](mana-proto-a-validation-status-2026-12-14.md)
  is the current decision memo. **Hold adoption.** Five complete fresh
  populations pool to 8 better / 60 tied / 1 worse deck, with JumboCactuar
  +2 summed turns across 5,000 paired seeds per deck, even though both losses
  recover at d8/b0. Mixed-binary A/original thread CPU ratio 1.0733.
- [`mana-redesign-checkpoint.md`](mana-redesign-checkpoint.md) has each Codex
  continuation update, committed and pushed. The main source is unchanged.
- [`bpcomp1057-edf-focused`](../../logs/mana-proto-a/bpcomp1057-edf-focused/):
  candidate restores EDF 1519700 A from T6 to T5 at play and d8/b0; reverse
  EDF 1519243 (6/5) and 1519309 (4/3) persist. EDF 1519426 improves both
  arms T5->T4 at play but i137 already finds T4 at d8/b0, so it is a finite
  budget gain.
- [`bpcomp1057-gods1519162`](../../logs/mana-proto-a/bpcomp1057-gods1519162/):
  candidate lever ON makes both arms T8 instead of T7 at play settings; OFF
  reproduces baseline T7. Work rises 57,019->79,930 units; first changed
  action is turn-3 Faithless Looting postponed. FSW trace shows that line is
  considered in both modes, but final selection cause remains unknown.
  This is a candidate quality blocker before cherry-pick.
- [`bpcomp1057-backstop`](../../logs/mana-proto-a/bpcomp1057-backstop/):
  identical 128-job depth-3/5 capped manifests, 1,602 shared completed games.
  Candidate matched work +10.63% units, reported total job thread CPU 1.311x;
  three extra cap abandonments (Cyclone d3/d5 gi1, Hinata d5 gi1).
  Fluctuator gi17 improves at both depths; no shared completed game worsens.
  This is not a play-settings or uncapped completeness verdict.
- `python3 scripts/check_references_safe.py` passed across 148 worktrees
  earlier in this continuation and again at 04:42 UTC after this handoff was
  committed. No references have been touched.

## Historical 04:27 next actions

1. Wait on the three live jobs without cancelling or restarting them. Keep
   the big-run slot busy under the CLAUDE.md tail exception, but do not start
   a third overlapping large process while fresh1055 and fresh1057 are live.
2. When fresh1055 finishes, confirm `final rc=0`, `meta.json` COMPLETE and
   `result.json` 69 decks / 69,000 games per arm. Copy `all-games.json.gz`,
   `main69-table.md`, `manifest.json`, `meta.json`, `result.json` and `wall/`
   into `logs/mana-proto-a/fresh1055-complete/`; `git add -f` ignored logs.
   Reclassify every FD by arm from all stderr. Check Hinata for any later game
   and replay at d8/b0 using `recover1019.py` directly. Update checkpoint,
   commit and push.
3. When fresh1057 finishes, do the same, including every later seed beyond
   already archived AA 1522482. Its `freshN.py` launcher automatically runs
   `analyze1017.py` on successful engine exit. Use the next unused seed block
   1523000+ for another i137 population only when capacity allows; do not
   move to the candidate binary until its quality regression is resolved.
4. When q1 finishes, inspect its exact paired per-game outcomes versus the
   same-seed i137 `fresh1049` archive, deterministic units and measured CPU.
   The only changed win turns through ~3,500 paired q1 games were Gods
   1519162 both arms T7->T8 and EDF 1519426 both arms T5->T4. Recompute on
   all 4,400 pairs. Do not cherry-pick the candidate with the Gods regression.
   If a revised candidate resolves it, run the specified identity, focus,
   69-deck and d8/b0 gates before bringing source into the prototype branch.
5. Revisit JumboCactuar's +2 finite-budget losses. Earlier measurements put
   AskImpl gate at ~1,248 s and ResourceAugmentWalkExtra at ~1,400–2,000 s
   of fresh1036's A cost; the user ruled not to give up useful lines. Preserve
   candidate coverage in any CPU optimization unless a design decision and
   evidence justify changing it. The empty-menu WalkExtra shortcut was already
   tested and removed; do not repeat it.

Read root `CLAUDE.md` and applicable `.claude/skills/` before source or
regression changes. Build only with `./build.sh` through `bash scripts/box_lane.sh`;
no bare CMake, timeout, broad kill, or play viewer. The full initial handoff
contains every earlier user ruling verbatim and the background to EDF 1519700.
