# Horizon work: handoff (2026-12-22; first agent handed off at ~294K; second agent took over 04:50Z)

## Second agent (04:50Z): Part 2 RESHAPED before launch (USER forecast-length direction)

USER, 2026-12-22, verbatim: *"5-6 turns ahead for ourselves is pretty reasonable, but forecasting the opponent 3 turns
is almost certainly an issue."* / *"5-6 turns everywhere might be good enough along with a good evaluator at the
leaves."* / *"(but I agree that we still need more depth than what we are using currently)"* / *"These evaluators will
not be accurate enough to make up for a serious lack of depth."*

* `hz_manifest.json` regenerated (`mkman.py` v2; v1 kept as `mkman_v1.py` / `hz_manifest_v1*.json`; identical deal
  sample, every v1 job byte-identical in v2): **8 arms x 52 deals = 416 jobs** -- added **Fd** (loser's
  `develop_turns` = its own depth, shipped depth + budget) and **Fdb** (both sides' forecasts = own depth). Class order
  S2 < Fd < B4 < D8 < F8 < C (census.md section 2). Cost ~0.94-1.25 M CPU-s (+13-16%), all v1 arms kept.
  The dry parse now expects **832** `[play]` lines (416 x 2).
* **Forecast cost probe + lever byte-identity** (`mkfcost.py`, `fcost_manifest.json`, 18 games, lane 2 slots):
  `fcost.sh` (PID in `fcost.pid`) waits on `cost.DONE` (or CHAIN.STOPPED -> `fcost.SKIPPED`), output `fcost/`,
  marker **`fcost.DONE`**. Read: `python3 fc_cost_read.py fcost/batch.err fcost_manifest.json HF3 HFd HBI`; identity:
  `HBI__<deal>` digests must equal `HF3__<deal>` (burn__28, stompy__20).
* Part 2 readout of forecast cost: `python3 fc_cost_read.py hz/batch.err hz_manifest.json S Fd Fdb`.
* recommendation.md restructured: 1 symmetric depth, 2 its cost, 3 prunes + design options (P6 cross-turn forecast
  carry, P7 per-turn taper: options only), 4 forecast gaps G1 (opponent instants on our turn) / G2 (burn
  under-forecast 144/444), 5 leaf, 6 per-matchup detail.
* **Second agent stopped at ~05:05Z BEFORE the long wait** (lane build ~9 jobs deep; then dry, leaf cost probe,
  fcost probe ~3 h in the lane, the int census, Part 2 ~11-15 h). Nothing below "Remaining" has been verified yet:
  the next agent starts at item 1 (dry.DONE; expect 832 `[play]` lines, depths EE 5 / Merfolk 5 / Burn 5 / Stompy 6 /
  Cyclone 6 -- `mkman.py`'s DEPTH table assumes these), then the fcost readout (forecast CPU 3 vs 5/6 + the HBI==HF3
  digest identity, which closes item 3), then items 4-6. Detached jobs: `chain.sh` PID 1402489, `fcost.sh` PID
  1411044 (`fcost.pid`). Waiter for both: `until [ -e $H/fcost.DONE ] || [ -e $H/fcost.SKIPPED ] || [ -e
  $H/CHAIN.STOPPED ]; do sleep 120; done` (fcost.DONE implies dry.DONE and cost.DONE).


Branch `wip/duel-horizon` (worktree `.claude/worktrees/duel-horizon`), based on `wip/duel-int` 6420afa82. Never commit
to `wip/duel-int`; never push the shared branches. Task design: `docs/design/duel-horizon-and-win-probability.md`
(sections 0-3; section 0 is the USER's two-prong direction).

## HANDOFF 2026-12-24 ~02:10Z (second agent, ~195K, stopping before the ~10 h resume wait)

**Done by the second agent (commits on wip/duel-horizon, all pushed):** cdf766d25 (Part 2 reshaped: Fd/Fdb arms, 416
jobs, fcost probe), 0ac2e32a5 (census 1d: Midrange Burn + int-census static rows, `fix_sentinel.py`), 636bb92eb
(forecast cost probe: symmetric depth ~+1% total / ~+8% per round on 8 deals; lever byte-identity PASS), 9f45a964c
(leaf cost probe: two-sided d0 playout ~0.5-1.3 ms per side-turn, root-level only), bdd94f3e2 (Part 2 interim,
`hz_read.py`). recommendation.md is restructured (1 symmetric depth, 2 cost [measured], 3 prunes + design options
P6/P7, 4 gaps G1/G2 [G2 general to burn opponents], 5 leaf [D: cost measured], 6 per-matchup detail, E order).

**Running:** Part 2 resume `run_hz_resume.sh` (NOT started by me -- queued 01:52Z by the parent/another session; PID
2540017, waiting for both box locks behind another session's smoke), 16 threads, cap 20 GB, `--resume` on the same
416-job `hz_manifest.json`; marker **`hz/hz2.DONE`** (NOT hz.DONE; attempt 1's is `hz/hz.DONE.rsscap1`, rc=137 = the
RSS-cap self-abort at 01:51Z, 206/416 streamed). My own resume script is `run_hz2.sh.unused` (never run; do not run).
Check its heartbeat in the first 10 min after `hz/locks.HELD` is rewritten.

**Remaining, in order (next agent):**
1. Wait on `hz/hz2.DONE` (`until [ -e $H/hz/hz2.DONE ]; do sleep 120; done`, run_in_background). If rc != 0 with an
   `EXCEEDS the cap` line after the resume start: resume again with fewer threads (12) or cap 24 (box 47 GB), record why.
2. Readout: `python3 $H/hz_read.py $H/hz/batch.err $H/hz_manifest_picked.json` (per-deal arm table, class counts in
   S2 < Fd < B4 < D8 < F8 < C, Fd x B4, Fdb balance, loser's first all-nw decision) and
   `python3 $H/fc_cost_read.py $H/hz/batch.err $H/hz_manifest.json S Fd Fdb` (forecast cost at 52 deals). Note the
   `[duel]` lines of the jobs lost in attempt 1 appear once (from the resume); `--resume` skips finished ones.
3. Class (e) from traces of S and flipped arms (`build/scratch/duel/lossrc/summ.py`), set 2 vs set 1, repro names.
4. Write census.md Part 2 (replace the INTERIM paragraph), finalise recommendation.md: lead with symmetric depth
   (Fd/Fdb result + cost), then prunes, then G1/G2, then the leaf. If Fd recovers ~nothing (interim 0/23) say so
   plainly: the sampled losses are mostly lost in every arm (deal-decided at this sample size, or a defect class none
   of the arms touches); forecast length's value would then show as Fdb's matchup balance, not as recovered losses.
5. Commit `logs/duel/horizon/*` (git add -f), push wip/duel-horizon only.

**Measurements (second agent):** forecast cost (8 deals): HF3 9,881 CPU-s / 47 rounds vs HFd 10,016 / 44; per-forecast
of EE x1.30 Burn, x1.36 Stompy, x1.01 Merfolk, x1.07 Cyclone; 1/8 winner flip (cyclone__27 EE loss -> win). Leaf
playout: P0 0.9-2.6 CPU-ms per round, goldfish d0 0.16-0.70 ms per turn. Midrange Burn as killer: burn under-forecast
42/152 (28%). Part 2 interim (206/416): Fd 0/23, B4 2/22, D8 2/22, C 2/22, S2 0/23; 18/22 lost in every arm.
USER quotes: unchanged (top of this file and the second-agent section).

## Status 2026-12-23 06:45Z (second agent, still active)

* build.DONE rc=0, dry.DONE rc=0 at 06:29Z (the lane took ~25 h): **832 `[play]` lines, 416 jobs, 0 games**; depths
  EE 5 / Burn 5 (30 ms) / Merfolk 5 / Stompy 6 / Cyclone 6 = `mkman.py` DEPTH. Frozen `bin/mtg.hz` = f1d1fde7a
  (src = ff61f5447).
* The int census finished (batch.DONE rc=0 isolated=0, 17:55Z 12-22): **Midrange Burn static rows DONE** (census.md 1d,
  commit 0ac2e32a5); `fix_sentinel.py` handles the kLostLife sentinel (one MidBurn loss; Part 1 unaffected).
* 16:05Z: **fcost DONE** (rc=0): lever byte-identity PASS (HBI == HF3 digests); symmetric depth costs ~+1% total /
  ~+8% per round on 8 deals (recommendation.md section 2). **Leaf cost probe v1 FAILED** (cost.DONE rc=1: Burn's
  value_play depth lock refused job depth 0; moved to `cost_v1_failed/`). `mkcost.py` v2 sets `ignore_play_profile`;
  relaunched as `cost2.sh` (dry parse in the lane, then 160 games; marker `cost.DONE` "rc=... dry=...").
* 20:09Z cost2 attempt 1 died (another session replaced `scripts/box_lane.sh` at 18:19Z, ccef14128, while our lane job
  waited inside it: "error reading input file"); moved to `cost_v2_lanecrash/`, relaunched. **21:07Z leaf cost probe
  DONE** (rc=0, 160 games): two-sided d0 playout ~0.5-1.3 ms per side-turn (2-4x a goldfish rollout turn), ~0.25-1
  CPU-s per leaf at 25-100 playouts -> root-level only (recommendation.md D).
* **Part 2 RUNNING** since 18:55:04Z (`hz/locks.HELD`), 24/24 busy at the first heartbeat, 113/416 at 21:07Z. Waiting
  on `hz/hz.DONE`. Readout: winners per arm from `[duel] job=HZ_<arm>__<set>__<deal> ... winner= round=` in
  `hz/batch.err`, losers in `hz_manifest_picked.json`; cost `fc_cost_read.py hz/batch.err hz_manifest.json S Fd Fdb`. Part 2 `run_hz.sh`
  waits for the box locks (held by review-set1 wpa A/B at 06:30Z); `hz/locks.HELD` marks its start.

## USER rulings (verbatim)

* Q3, 2026-12-22: *"Q3. Realistically in 1v1 lines should not be scored based on turns to win, but win % which would be
  a mix of how we thwart the opponent's plan and how we develop our own. I'm a bit concerned that we might not be
  searching far enough ahead if we can't determine that going low on life is dangerous."*
* *"We might be able to come up with some heuristics or tricks that mitigate our valuations and this is probably a good
  thing to have, but it doesn't truly fix the root problem if we aren't seeing far enough ahead."*
* Two prongs: *"So it seems to me like we need to take a two-pronged approach. 1. Have deep enough search to find most
  ideal lines. Prune useless lines using heuristics to make this efficient enough. 2. Where the line is very far ahead
  use helpful leaf evaluations and heuristics to mitigate any quality problems. 1 is still our main tool, but sometimes
  (when games run very long and complicated) we don't have a choice but to rely on 2."*
* Prunes: *"Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling."*
* *"If the prune is lossy on a non-clairvoyant scale then we would need to figure out why that is the case and address
  it, either by fixing a bug or fixing the prune itself."*
* *"Of course, also noting that our sample might have variance and that we might need to try a separate set of seeds if
  we are just running into that, but I imagine there might also be some weird cases where the other side acts
  incorrectly in response to what we do. The bug is not always for the current player."*
* Coordinator's application of these: the census sizes prong 1 per matchup (our depth AND the opponent model's depth
  to catch classes b and c), measures where the work goes on useless lines (start from the H-list in
  `docs/design/duel-small-set-stages.md`), sizes the leaf second; recommend depth/opponent-model per matchup, then
  prunes and their cost, then the leaf. A prune may remove lines only with a held-out A/B + a large-budget check
  (d8 b0 or DPE) + USER agreement; default OFF until then; split removed lines into clairvoyant-only (fine) and
  non-clairvoyant (root-cause). Confirm a loss on a separate seed set; add census class (e) opponent misplay /
  opponent-side defect.

## Done (commits on wip/duel-horizon)

* `4ed751c86` diagnostic levers, default off (byte-identical): manifest duel `a_/b_turn_depth` (own in-duel depth after
  the mulligan; mulligan and the other side's model unchanged), `a_/b_develop_turns` (this side's forecast length),
  `a_/b_fc_real` (this side's forecasts read the other side's REAL hand + library, no determinisation); `[nc-k]   cand`
  trace lines now carry `T<turn> pick=<i> job=<job> seed=<seed>`. NOT yet verified byte-identical by a run (the dry
  parse is pending; the S arm of Part 2 is the first real use). Verify: a few castorder deals with the levers absent vs
  `a_turn_depth = 5` explicitly (EE's depth) must give identical digests.
* `logs/duel/horizon/census.md`: section 0 (design-doc section 1 checked against the code: forecast = K = 8 forecasts
  x 3 turns at the other side's MODEL settings; depths EE d5, Merfolk d5, Stompy d6, Cyclone d6, Midrange Burn d5;
  the leaf is the horizon ROLLOUT for all five decks -- no learned leaf -- and the rollout does face the opponent's
  board attacks), Part 1 static census of all 2,526 decided traced duels, Part 2 design.
* `logs/duel/horizon/recommendation.md`: PRELIMINARY (cost split, value probe numbers, per-matchup proposals, prune
  candidates with evidence plans). Finalise after Part 2 and the cost probe.
* Scripts and data copies: `logs/duel/horizon/{scripts,data}/` (working copies in `build/scratch/duel/horizon/`).

## Running / queued jobs (all detached; nothing is in the box locks yet)

* **Chain** `build/scratch/duel/horizon/chain.sh`, PID in `chain.pid` (1402489), log `chain.log`:
  1. waits for the lane build (`build.sh`, `build.DONE`; the lane was 6 jobs deep at 04:30Z),
  2. `after_build.sh`: freezes `bin/mtg.hz` (+ `.commit`), dry-parses `hz_manifest.json` (0 games, `dry/`,
     `dry.DONE`), then the **cost probe** in the lane (2 slots, 160 depth-0 games: `cost_manifest.json`, `cost/`,
     `cost.DONE`),
  3. `run_hz.sh`: waits for `build/scratch/duel/int/census/batch.DONE` (the duel-int census chain, itself waiting on
     the int smoke), then takes BOTH box locks and runs **Part 2** (312 jobs = 52 deals x 6 arms, --threads nproc,
     MTG_NCK_TRACE=1, --resume): output `build/scratch/duel/horizon/hz/{batch.out,batch.err,trace,logs}`, markers
     `hz/queued.log`, `hz/locks.HELD`, **`hz/hz.DONE`**. A failed build or dry parse writes `CHAIN.STOPPED`.
  Estimated Part 2 cost ~0.8-1.1 M CPU-s (~10-13 h on 24 threads); check the heartbeat in the first 10 minutes.
* If the int census never runs (its agent changes plans), edit nothing in run_hz.sh while it runs: start a new copy
  without the int-census wait (write a new script; never edit a running shell script).

## Remaining, in order

1. When `dry.DONE` lands: confirm rc=0 and that `dry/err.txt` has one `[play]` line per job (A d5/EE etc.).
2. When `cost.DONE` lands: per arm (P0 duel d0/d0 with responses, P0r without, G0A/G0B goldfish d0) CPU per game and per
   round from `[duel] ... a_cpu_ms/b_cpu_ms round=` (duel) and `batch.out ms=/cpu=` (goldfish), minus the mulligan
   (`[duel-cost] setup_cpu_ms`). Report CPU per two-sided playout-turn vs one-sided rollout-turn; leaf cost = that x the
   remaining rounds x 25-100 playouts. Put it in recommendation.md section D.
3. Byte-identity check of the levers (see Done).
4. When `hz/hz.DONE` lands: per deal, the arms' winners; class = first arm (in S2 < B4 < D8 < F8 < C order) where the
   loser survives, read against the S2 churn rate; set 2 vs set 1; class (e) from traces of S and of flipped arms
   (`build/scratch/duel/lossrc/summ.py` renders a traced game). Also the turn at which the loser's search first saw
   all candidates `nw` (cand lines, now job-tagged). Write the counts per matchup and class into census.md Part 2,
   with repro job names, then finalise recommendation.md (sections B and E with numbers).
5. Midrange Burn: when the duel-int census lands (`build/scratch/duel/int/census/trace`), run
   `scripts/inventory.py` + `census_static.py` + `agg_static.py` over it for the 6 new pairings (static Part 1 rows).
6. Commit `logs/duel/horizon/*` (git add -f; logs/ is gitignored) and push `wip/duel-horizon`.

## Measurements so far (details in census.md / recommendation.md)

* Kill first visible in the loser's forecast 1 round before death: 36-60% of losses; within 2 rounds: 80-94%
  (EE vs Cyclone: 3+ rounds).
* EE vs Burn: burn in the kill turn 101/136; forecast under-states burn in 144/444 decisions; final life -1.5; own-turn
  damage 13% of EE's damage and decisive in 77/136.
* EE vs Stompy: new attackers in the kill turn 151/258; EE vs Merfolk: board-visible kills 596/616.
* CPU: EE ~90 CPU-s per own turn (82-89% own search); opponents spend 78-98% of CPU forecasting EE.
* Value probe (small set, held out by deal): prior Brier 0.255 / AUC 0.58; +life no gain; full simple features Brier
  0.206 / AUC 0.75 (rounds 5-9: 0.89-0.96; rounds 1-4: 0.64-0.69).

## Census counts by class (a)-(e) so far

**No per-class counts yet: classes need the Part 2 arms (none has run).** Static proxies from Part 1 (2,526 decided
traced duels, EE pairings only), which bound the classes but do not assign them:
* (a)/(b) candidates -- the kill came from the board already visible at the loser's last turn: EE vs Merfolk 596/616,
  Merfolk vs EE 297/297, Stompy vs EE 130/130, Cyclone vs EE 292/292, Burn vs EE 53/53, EE vs Stompy 106/258,
  EE vs Cyclone 23/96, EE vs Burn 23/136.
* (c)/(d) candidates -- the kill needed development the board did not show (new attackers in the kill turn): EE vs
  Stompy 151/258, EE vs Cyclone 72/96, EE vs Merfolk 20/616, EE vs Burn 14/136; or burn in the kill turn: EE vs Burn
  101/136 (forecast under-stated burn in 144/444 decisions within 3 rounds of death; opponent instants on our turn are
  never forecast).
* (e) opponent misplay / opponent-side defect: not assessed yet (needs trace review of S and flipped arms).
* Timing: the passive forecast first showed the kill 1 round before death in 36-60% of losses, within 2 rounds in
  80-94% (EE vs Cyclone: 3+ rounds in 90%).

## Exact next commands

```
H=/workspaces/MagicDeckTester/build/scratch/duel/horizon
cat $H/build.DONE $H/dry.DONE $H/cost.DONE $H/CHAIN.STOPPED 2>/dev/null     # chain state
grep -c "^\[play\]" $H/dry/err.txt                                          # expect 832 (416 jobs x A+B)
cat $H/hz/queued.log $H/hz/locks.HELD 2>/dev/null; cat $H/hz/hz.DONE 2>/dev/null
grep heartbeat $H/hz/batch.err | tail -2                                     # first 10 min of Part 2: near N/N busy
# waiter (run_in_background), never pgrep -f:
until [ -e $H/hz/hz.DONE ] || [ -e $H/CHAIN.STOPPED ]; do sleep 120; done
# cost probe summary (after cost.DONE):
grep "^\[duel\] " $H/cost/batch.err | head; cat $H/cost/batch.out
# Part 2 results: per job "[duel] job=HZ_<arm>__<set>__<deal> ... winner= round=" in $H/hz/batch.err;
# predicted loser per deal in $H/hz_manifest_picked.json (loser a = EE side A, b = opponent side B).
```
Background waiters this agent left (they die with this session; re-arm your own): build marker, dry-parse marker,
CI watch of run 50973055121 (`gh run view 50973055121`; report the Windows result).
The chain itself is detached: `chain.sh` PID 1402489 (`$H/chain.pid`), log `$H/chain.log`.

## CI / build note (added at handoff)

Windows CI run 50973055121 on `wip/duel-horizon` FAILED: `BatchRunner.cpp(280): C2086 'b_flags': redefinition`, a defect
inherited from the base 6420afa82 (not from this branch's levers); it would break the Linux build too. The duel-int
agent fixed it in `9859fdc31`; cherry-picked here as `ff61f5447` (pushed) BEFORE the lane build started, so the
queued build compiles the fixed tree. Re-check: `gh run list --branch wip/duel-horizon --limit 2` (watch with
`--interval 60`) and report the Windows result. If `build.DONE` reads rc != 0, `chain.sh` writes CHAIN.STOPPED and
stops: rebuild with `scripts/box_lane.sh --slots 2 -- ./build.sh` in the worktree and relaunch a NEW chain script.
