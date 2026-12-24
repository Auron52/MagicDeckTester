# Line-payer step 0 (count-only probe): handoff (2026-12-24)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/line-payer`, branch `wip/line-payer-20261224` (based on the
shared branch at `802ed630c`; plan commit `98df6e3e6`). Plan: `docs/design/line-payer-plan-2026-12-24.md`, "Step 0".
The previous agent handed off at ~250K context. See the "Status" section at the end for what was verified.

## What is built (WIP commit: see `git log` on the branch, message "Line-payer step-0 probe (WIP)")

Flag `MTG_LINEPAY_PROBE` (EnvOn, DEFAULT OFF). Env values: `MTG_LINEPAY_PROBE_OUT=<file>` holds the per-event JSONL
(appended; capped at 4000 lines per job). `MTG_LINEPAY_PROBE_NODES=<n>` sets payer calls per backtrack before it is
CAPPED (default 3000). At process exit, the probe writes one `[linepay] job=... | A ... | B ...` summary line per job
on stderr.

Files:
- `src/ai/LinePayProbe.h` / `src/ai/LinePayProbe.cpp` (new; added to `mtg-core` in `CMakeLists.txt`).
- `src/ai/TurnSolver.cpp`:
  - `ApplyPlanDirectBody`: `linepay::FrameScope _linepay_frame(state, is_pre_combat, &plan);` right after `_apd_depth`.
  - `apply_one`'s cast payment: `linepay::CastPre(...)` just before `bool paid_ok = false;`, and
    `linepay::CastPost(state, paid_ok)` just after `_esp.End(paid_ok);`. Casts with tap-ahead
    (`untap_x_mana_sources` / `etb_untap_lands`) are recorded as UNMODELED.
- `src/ai/ManaPayment.cpp` `TapForCostSharedCore`:
  - the line-keep gate gains `&& linepay::t_suppress_lrk == 0` (always 0 with the probe off);
  - the `lrk.Any()` branch calls `linepay::NoteLrkFire()` when `On()`.

### Design (LinePayProbe.cpp)
- **Frames and records.** Each `ApplyPlanDirectBody` pushes a Frame keyed on the state object, and nested applies get
  their own frames. Every cast payment on the frame's board is recorded as a `Rec`: the board before (`pre`, with
  reserved_host released), the board after (`post`), the bill (`pay_bill`), `for_creature`, the spell card,
  `g_pay_sac_victim`, and whether line-keep fired during it. The probe does nothing while `manaoracle::t_hook` is set,
  and records nothing while a probe computation runs (`t_busy`).
- **Delta model (`Transfer`).** Builds the board before the next cast in an alternative world. It starts from the
  native board before that cast and carries over how the alternative payment differed from the native one: tapped
  flags, storage counters, spent (removed) permanents, the three floats plus haste-C, life and energy. It returns
  Conflict when an action between the casts tapped a source the alternative already tapped, or spent float the
  alternative did not leave. It returns Unmodeled when a payment changed other permanent fields. The approximation:
  no resolution reads which sources paid.
- **Alternatives (`Enumerate`).** These come from the PAYER only: `TapForCostDirect` under the record's
  `SpellSubtypePayScope` / `PaySacVictimScope`, with line-keep suppressed. The first option is the payer's own choice,
  or the recorded native payment while still on the native path. Further options come from breadth-first hold-outs
  of the sources the payment spent (held source marked tapped, then released). Outcomes are deduplicated by the
  mana-relevant board key (`Key`). Caps: 16 options, 3 held at once, 48 payer calls per cast.
- **Backtracker (`Dfs`).** Works in the applier's given order and never permutes. It is native-first, keeps a memo
  of (step, board) pairs proven dead, and stops at the node cap. Before recursing, `RestBound` prunes: it carries the
  board through the native world to the last cast without paying anything, then asks `TapForCostDirect` for the
  SUMMED rest-of-line bill. With no spell scope this is a relaxation, so it never prunes a payable line.
- **Hook A (`HookA`, from `CastPost(ok=false)`).** The line is the frame's earlier paid casts plus the dropped cast.
  Outcome classes:
  - `unmodeled`: a tap-ahead cast or duplicate numbers;
  - `single`: no earlier cast to re-pay;
  - `root-infeasible`: the summed bound fails from the line's first board;
  - `realised`;
  - `exhausted`;
  - `capped`;
  - `error`.

  It also counts `after_drop` (an earlier cast of the frame was dropped), `float_line` (the earlier casts tapped
  nothing, i.e. the whole-turn prepay `BatchPrepayMainCasts` funded them; hold-outs cannot re-choose spent float) and
  `float_pre`. Every probe computation runs under `ProbeScope`: `RevealLogPause` plus
  `TurnSolver::ObserverIsolationScope`, with lrk suppressed and `t_busy` set.
- **Hook B (`HookB`, from `~FrameScope`).** Runs when any recorded payment fired line-keep. The line is the frame's
  paid casts from the first firing onward.
  1. It walks the payer's choice alone (line-keep suppressed) through the line: `greedy-ok` or `greedy-strands`.
  2. If the payer strands the line, it runs the backtracker without line-keep: `realised`, `exhausted` or `capped`.

  It also counts `last` (the firing cast is the frame's last recorded cast) and `unmodeled`.
- **Counters per job:** applies (frames), casts, drops, a histogram of nodes for realised / failed drops, time in µs,
  conflicts and bound prunes. `lrk_all` counts every firing on the thread; `lrk_cast` counts firings inside recorded
  casts.

## Important structural observation (for the report)
Autonomous applies usually run the whole-turn prepay first (`BatchPrepayMainCasts`, in `ApplyPlanDirectBody` near
"floating (see BatchPrepayMainCasts)"). When it takes, every cast pays from float, and the per-cast hold-out
backtracker has nothing to re-choose. Check `float_line` against the realised counts. If drops are mostly float-line,
step 1 must re-choose inside the joint prepay, not per cast.

## Remaining steps, in order
1. Confirm build 2 finished cleanly. Then `cp build/wt/line-payer/Release/mtg build/scratch/line-payer/mtg.probe`
   (paths under `/workspaces/MagicDeckTester/`). If the last edit (the float_line counters) postdates the build,
   rebuild first:
   `bash scripts/box_lane.sh --slots 2 -- ./build.sh`. Delete the `.o` files if 9p clock skew hides the edit.
2. Byte-identity check: `build/scratch/line-payer/run_ident.sh <manifest> <tag> <threads>`. It runs three arms in
   sequence: base binary, probe binary with the flag off, probe binary with the flag on. Compare the
   `<job>: played= avg= digest=` lines of `<tag>.{base,off,on}.out`. All three must match. Quick manifest:
   `build/scratch/line-payer/ident3.json` (13 decks x 3 games, seed 7310001). `mtg.base` is the pre-probe build of
   98df6e3e6 src (built 01:50 UTC).
3. Corpus run: ONE pooled batch. Never run it alongside another big run: check `free -g` and `ps` for `mtg --batch`.
   PIDs 313252 and 2570806 are old 2-thread runs belonging to other work; leave them alone.
   ```
   cd /workspaces/MagicDeckTester/.claude/worktrees/line-payer
   python3 logs/line-payer/make_manifest.py /workspaces/MagicDeckTester/build/scratch/line-payer/corpus40.json 40
   S=/workspaces/MagicDeckTester/build/scratch/line-payer
   MTG_PGO=0 /usr/bin/time -v $S/mtg.probe --batch $S/corpus40.json --threads 26 > $S/corpus.off.out 2> $S/corpus.off.err
   MTG_PGO=0 MTG_LINEPAY_PROBE=1 MTG_LINEPAY_PROBE_OUT=$S/corpus.on.jsonl /usr/bin/time -v $S/mtg.probe \
       --batch $S/corpus40.json --threads 26 > $S/corpus.on.out 2> $S/corpus.on.err
   python3 logs/line-payer/summarize.py $S/corpus.on.err      # per-deck tables for hooks A/B
   ```
   Set threads to `nproc` minus the cores in use. `run_ident.sh` with the corpus manifest does both arms plus base.
   CPU overhead = user time on vs off (`/usr/bin/time -v`). Wait on the run's PID with `kill -0` in a background
   waiter.
4. Optional cross-check: the same manifest with `MTG_MANA_ORACLE=2` (see `scripts/mana_oracle.py`), to match the
   oracle's APPLY-DROP / APPLY-DROP-ORDER lines against probe A events by job / gi / turn / phase / cards.
5. Report `logs/line-payer/step0-probe-report.md` (`git add -f`). It needs:
   - per-deck A and B tables;
   - firing rates (drops per 1k applies);
   - node and time histograms;
   - CPU overhead;
   - the byte-identity result;
   - worked examples from the JSONL (`ev`, `seed`, `gi`, `turn`, `line[]` with `native` / `alt` taps, `opt` index);
   - failed-realisation diagnoses: root-infeasible = summed line unpayable, exhausted = order-needed or enumeration
     gap, capped = bound too loose, unmodeled kinds;
   - the verdict and what step 1 needs.

## USER rulings (verbatim, from the brief)
- "My more than native just means that I was recognizing the lack of convergence under native previously. I'll let
  you decide what was causing it and work from there. So essentially I want any compromises on performance to be
  well-used to significantly speed up convergence."
- "a full line payer does not replace smart payment on smaller lines. This is especially true for the
  non-clairvoyant player using the viewer and non-clairvoyant 1v1 play" (so the line is optional input to the payer,
  never required).
- "Most cases we want to be solved without any extra search." and "If there are ordering issues I think we can take
  those up explictly. I don't want to search every order." (the backtracker searches PAYMENTS in the applier's given
  order; it must not permute cast order. Count order-needed failures separately.)
- The mana oracle stays a separate implementation: the payer must not reuse oracle code.

## Running jobs
None. The probe build finished cleanly, and `build/scratch/line-payer/mtg.probe` is the binary at the WIP commit.
Step 1 of the remaining steps is done.

## Measurements so far
- **Byte-identity (quick check): PASS.** Manifest `build/scratch/line-payer/identq.json`: stompy_surprise,
  jumbo_cactuar, bruna, selesnya_lifegain, 3 games each, seed 7310001, 2 threads. The `base`, `off` and `on` arms
  have identical `digest=` AND identical `units=` for every job (`identq.{base,off,on}.out`). CPU: on vs off
  2.10 s vs 1.94 s user. The sample is too small to measure overhead; get it from the corpus run. Events:
  `identq.on.jsonl` (1796 lines). The 13-deck identity run (`ident3.json`) was not run; the corpus off/on pair
  covers it.
- Quick-sample counts (12 games, NOT the report; drops include every rollout/search apply):
  - bruna: applies 29,712; drops 1,046.
    - single 472, root-infeasible 325, exhausted 249, realised 0, float_line 11.
    - Hook B: 584 line-keep firings, all in recorded casts. 308 strand under the payer alone, and the backtracker
      realised all 308 (mostly 5-16 payer calls, at most 139 µs). The other 276 are UNMODELED with
      `perm-field:Remote Farm`.
  - jumbo: drops 160, all root-infeasible (float_line 50); hook B 1 firing (realised).
  - stompy: drops 5 (root-infeasible 3, exhausted 2).
  - selesnya: 0 drops; 9 line-keep firings, none inside a recorded cast.
- **Known gap to fix before the corpus run:** `Transfer`'s per-permanent field whitelist rejects a Remote Farm (karoo)
  payment. Some field other than tapped / storage_counters / mana_flex / mana_tap_mark / pay_sac_eaten /
  mana_tap_life_loss changes when it pays. Find the field (diff `a` vs `n` in `Transfer`) and whitelist it if it is
  payment-only.
- Early read, low confidence: hook A drops are dominated by `single` and `root-infeasible`. These are lines that no
  payment re-choice in the given order can pay (PHANTOM-like gate admissions), not stranded payments. Hook B looks
  promising: the backtracker reproduced every line-keep rescue it could model, cheaply. Confirm on the corpus.
- First full worktree build (2-slot lane): ~10 min.
- Baseline binary saved: `build/scratch/line-payer/mtg.base` (pre-probe build of 98df6e3e6 src).

## Helper files
- `logs/line-payer/make_manifest.py` (corpus manifest).
- `logs/line-payer/summarize.py` (tables from the `[linepay]` exit lines).
- `build/scratch/line-payer/run_ident.sh`.
