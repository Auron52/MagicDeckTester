# Beasts keep-gen CPU cuts: HANDOFF (2026-12-02 ~23:35 UTC, context ~250K)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/beasts-cost`, branch `wip/beasts-cost` (pushed, HEAD
`aa3ce538e`, rebased on origin/phase-1-2-deck-analyzer 341415795). Summary doc (commit it updated at the end):
`docs/design/beasts-keepgen-cpu-cuts-2026-12-02.md`.

## Done (commits)
* `2627b10d1` PROBE-CARRY honours `MTG_KEEP_RETAIN_FOREIGN` (probecarry::Judge in src/analyzer/ProbeCarryGate.h,
  unit test test/unit/test_probe_carry_gate.cpp; journal header `probe_retained_from` / `probe_retain` record;
  retain_prov marks for RETAIN-VERIFY; provenance note). Tested on a digest-edited probe copy in
  build/scratch/beasts-cost/rt/: refused without the flag (hint printed); with it 2,185,288 cell-sides carried,
  journal header written, RETAIN-VERIFY 100/100 identical. Unit tests 4475/4475 (built at 653819514).
* `653819514` SPWF pre-paid devotion term (-2.0% instr), exec-feas total+colour ceiling MTG_EF_TOTAL_CEIL (-6.2%,
  -1.3% more with cost weights), refine subset skip (-0.5%). f6 bench: 788.8G -> 715.7G instructions (-9.3%), play
  digest 62a70ac8a37b7186 and every bench rollout identical.
* `aa3ce538e` refine skip DELETED (verify smoke: 33 refines it skipped did find a payment; its skips moved
  extraturns_smoke_d5_s1001 gi71 via the priced meter -- the ONLY smoke play change at 653819514, same T5 score).
  ef-total refused 14 Goblins subsets the walk pays (Skirk Prospector) -> eligibility now refuses a live sac-pay
  outlet / outlet member. NEW, unmeasured: SPWF colour check `MTG_SPWF_SUPPLY_COLOUR` (SpwfProvablyColourShort).

## Running
* Heavy chain 2 (`build/scratch/beasts-cost/heavy2/chain.sh`, under flock build/heavy.lock; flock pid 1600818,
  waiting on the lock at handoff): ./build.sh -> smoke -> smoke with MTG_EF_TOTAL_CEIL_VERIFY=1
  MTG_SPWF_SUPPLY_VERIFY=1. Status: `heavy2/status` (BUILT / SMOKE rc / SMOKE_VERIFY rc / DONE);
  mismatches: `heavy2/verify_mismatches.txt`; counts `heavy2/verify_counts.txt`; smoke audit `heavy2/smoke.log`.
  Waiter: any `while kill -0 1600818` loop.

## What remains, in order
1. When heavy2 is DONE: smoke must be 267/267 PASS (no play change) and verify_mismatches.txt EMPTY. If the SPWF
   colour check mismatches anywhere, tighten its eligibility (or delete it); if smoke moves, bisect with
   `python3 test/explain_game.py smoke <key> <gi> --new-bin <mtg>` and the =0 flags (MTG_EF_TOTAL_CEIL,
   MTG_SPWF_DEVOTION_PREPAID, MTG_SPWF_SUPPLY_COLOUR).
2. Bench the final binary: `cp build/Release/mtg-analyze build/scratch/beasts-cost/bin/mtg-analyze-f8`, then
   `bash scripts/box_lane.sh --slots 2 --cap-gb 4 -- env CPUS=30,31 bash logs/beasts-cost/ibench.sh <bin> f8_s600 600`
   and a verify run (`PERF=none ... f8_ver300 300 MTG_SPWF_SUPPLY_VERIFY=1 MTG_EF_TOTAL_CEIL_VERIFY=1`);
   `python3 logs/beasts-cost/cmp.py base_s600 f8_s600` (baseline = origin + probe change, 788.8G).
3. Update the doc table (SPWF colour row, final total), commit, push wip/beasts-cost. Report.
4. Optional further cuts (each ~0.5-1%): EtbPutTargetDefs memo (Bellower library scans); UMUB reuse in the SPWF gate.

## USER rulings (verbatim)
* "we should optimize beasts if we can"; "let's cancel the mulligan profile and finish all of the optimization and fix
  work first. Then we can decide what to do."
* 2026-12-02 (widening): "No, I don't agree with that on Beasts. We should look at all optimization options and plan
  to ship all of the ones that are good. Only if there is very negative impact from a change or changes toward
  completion do we consider leaving it until after. But we should also count what we can retain across versions in
  the comparisons. So if we have say 1 complete set of rollouts, we can keep that and have the newer engine generate
  the rest. I believe this functionality already exists."
* From the earlier brief: never propose an R cut; other gen settings only with proof of minimal impact; cap "a loose
  ~3 days (72 h)".

## Measurements
base_s600 788.8G | f2 (SPWF devotion) 772.8G | f3 (+ef total, pips weights, +refine skip) 725.0G | f6 (+cost weights)
715.7G | f6 with refine skip off 719.2G. All play-identical on Beasts (digest 62a70ac8a37b7186, bench digest
58417d92820917d3, units 2461069). Projection: F2 model x 1.02 (origin) x 0.912 (f6 minus the dropped refine skip):
~42.4 h FAST without the probe carry, ~37.1 h with it (median; p90 ~52 / ~46 h).
