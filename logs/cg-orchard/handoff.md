# Creature Giving Orchard slowdown: handoff (Claude, 2026-12-13 ~02:00 UTC)

Handed off at ~250K context, at the coordinator's request. No measurement has run yet. UPDATE 02:2x UTC: the OLD build FINISHED (EXIT 0) and is copied to build/scratch/claude-cg-orchard/arms/OLD/ (mtg, cards.json, COMMIT). Step 1 below is now: run it.

## Running job (mine)
- **OLD arm build** (tree 25c36677a) in worktree `.claude/worktrees/cg-chain` (detached at 25c36677a, branch `wip/cg-orchard-chain` was reset there), running through `scripts/box_lane.sh --slots 2 --cap-gb 6 -- ./build.sh release`.
  - Started 01:57 UTC; ninja showed 37 steps. The orphaned box_lane wrapper shell PIDs are 3113630/3113631, and cc1plus children were compiling cg-chain TUs.
  - Log: `build/scratch/claude-cg-orchard/build-old.log`. DONE marker: a line `EXIT <rc>` appended to that log.
  - Output: `build/wt/cg-chain/Release/mtg` (cg-chain's `build/` is a symlink to the volume).
  - After `EXIT 0`, do:
    ```
    mkdir -p build/scratch/claude-cg-orchard/arms/OLD
    cp <cg-chain>/build/Release/mtg build/scratch/claude-cg-orchard/arms/OLD/
    cp <cg-chain>/src/cards/data/cards.json build/scratch/claude-cg-orchard/arms/OLD/
    echo 25c36677a > build/scratch/claude-cg-orchard/arms/OLD/COMMIT
    ```
- Stray background waiters only poll that log; they exit by themselves. They are harmless.
- NOT mine, never touch: Codex CG d8 batch PID 2688203; any `orchard-old-claude` / `orchard-recover-claude` builds (the sibling's); the `coin-land-claude` scenarios/unit chain.

## Method (coordinator/USER-directed, replaces the per-game replay as the primary apparatus)
This is an incremental chain of diagnostic arms. Each arm is one commit/tree and one build. Every arm plays the 10 Creature Giving smoke+regression rows on the same seeds.
- Consecutive arms differ by one change. For each step, report the slower and faster games.
- Only the OLD to MAIN slowdowns are accepted.
- MAIN to NEW should be zero slower; any slower game there is a hole to root-cause and fix.
- The final arm must reproduce the landed GT `.wins` (a92f296d1).
- Arms cannot share one `mtg` process, because they are different binaries. So `run_arms.sh` runs one `--batch` per arm, sequentially, under `build/scratch/claude_box.lock`.
  - Creature Giving costs about 0.5 s/game, so each arm is roughly 30 s of wall time on about 28 threads; the tails are negligible.
  - Say this in the doc, because the coordinator asked for "one pooled batch, arms innermost".
- Chain base: **25c36677a**, the parent of the Coin branch's first commit 7fee7a674.
  - The Coin branch only merged the shared branch at its 131st of 135 first-parent commits (d36dbdac2).
  - Between 25c36677a and the pre-Coin tip 8513f5506, no `test/gt_logs/creature_giving*` file changed.
  - Codex also used 25c36677a as its "old_exact_finite" tree and reproduced old wins with it (`build/scratch/codex-coin/cg-causal-review/review.md`).
  - Still VERIFY that arm OLD reproduces `git show a92f296d1^:test/gt_logs/creature_giving*.wins`.

## Done (commits)
Branch `wip/cg-orchard-chain-edit` (pushed to origin; authoring worktree `.claude/worktrees/cg-chain-edit`), on 25c36677a:

| arm | commit | change |
|---|---|---|
| OLD | 25c36677a | pre-Coin engine: illegal Spirit on Orchard entry + at turn start (`GameEngine::UntapStep`, rollout `SimulateEndAndStartNextTurn`) |
| MAIN | b1fec9f78 | turn-start Spirit moved to the beginning of MAIN 1 (`GameEngine::BeginMainPhase` beside `ApplyRadMill`; rollout `SimulateUpkeepAfterArrivals` main-1 head). Entry Spirit kept. 2 files, 6 lines (`git show b1fec9f78`) |
| NOENTRY | 38e325b11 | + no entry Spirit (LandPlay.cpp, LandSearch.h, SpellEffects.h `PerformLandTutorToBattlefield`) |
| TAPONLY | 151bf2c90 | + no main-1 Spirit; Spirits only from committed mana taps (13541a4e2 `TapForCostShared` wrapper + `ApplyPreTapImpl` + DecisionProviders `TapLand`; e4db2e961 `FloatSourceTapCommitted` + tap-ahead deferred queue). NO searched Orchard bank tap |
| BANK | cf4d92c2f | + searched Orchard `BankManaTap` (13541a4e2 CollectActions hunks with 7fee7a674's `kruphix_menu` resolution; `ApplyKruphixBankTap` accepts Orchard; executor log line) |
| LASTPRI | c41fc33be | + `PerformOrchardLastPriorityTaps` (186d9c613) |

Then the Coin commits as-is (their own trees):

| arm | commit | change |
|---|---|---|
| C7fee | 7fee7a674 | full first squash = BANK + the rest of the Coin squash, without LASTPRI |
| C186 | 186d9c613 | after 99806440d colour fold, Tavern, Braingeyser, 0e52b6dd5 GENERIC_SURPLUS, ... + last-priority tap |
| C5f8 | 5f8c3b18e | 47eca971f surplus colours + PRECAST tap |
| Cfed | fed9d3f40 | after the Orchard prefix/state fold commits, d921a089e mulligan-cache clear, and the c477c195a..fed9d3f40 DotH beginning-upkeep snapshot correction |
| Cc32 | c3250e83d | Hinata main2 + DotH Orchard upkeep response |
| FINAL | fa578a6cb | landed src; must reproduce a92f296d1 `.wins` |

Bisect any step that slows games, using the intervening Coin commits; their list is `git log --first-parent --reverse bbf3c52d4..origin/wip/coin-final-defaults -- src`.

Build the remaining arms after OLD with:
```
build/scratch/claude-cg-orchard/tools/build_arms.sh MAIN=b1fec9f78 NOENTRY=38e325b11 TAPONLY=151bf2c90 BANK=cf4d92c2f LASTPRI=c41fc33be C7fee=7fee7a674 C186=186d9c613 C5f8=5f8c3b18e Cfed=fed9d3f40 Cc32=c3250e83d FINAL=fa578a6cb
```
(run it in the background). It works in cg-chain, builds incrementally, and copies `mtg` + `cards.json` into `arms/<name>/`. Its status file is `build/scratch/claude-cg-orchard/BUILD_STATUS`, which ends in `BUILDS-DONE`.
- The lane is memory-gated: a 2-slot job at cap 6 needs 14 GB MemAvailable.
- `build_arms.sh` defaults to `CAPGB=5`.
- A header edit (SpellEffects.h) recompiles nearly everything.

Run the arms with:
```
build/scratch/claude-cg-orchard/tools/run_arms.sh <run> <threads> OLD MAIN ...
```
- Results go to `runs/<run>/<arm>/<job>.wins`; the status file is `runs/<run>/STATUS`, which ends in `DONE`.
- Compare two arms with `tools/winsdiff.py <dirA> <dirB> -v` (each argument is a directory or a git rev).

Copies of the tools and the manifest (`cg_manifest.json`, the 10 CG jobs taken from the tier manifest) are in `logs/cg-orchard/`.

## Slower games, pre-Coin GT -> landed GT
The full list is in `logs/cg-orchard/precoin_vs_landed.txt`. Summary (sum = summed turn change; an unwon game counts as 99):

| row | slower | faster | sum |
|---|---:|---:|---:|
| smoke d0 | 50 | 4 | +1045 |
| smoke d3 | 9 | 0 | +14 |
| smoke d5 | 45 | 1 | +58 |
| 2HG d5 | 18 | 1 | +24 |
| regression d0 s2002 | 50 | 6 | +1580 |
| regression d3 s2002 | 29 | 0 | +34 |
| regression d5 s2002 | 139 | 1 | +174 |
| regression d5 s3003 | 129 | 1 | +170 |
| regression s30001 d3 | 1 (gi17 4->5) | 0 | +1 |
| regression s30001 d5 | 1 (gi17 4->5) | 0 | +1 |

## Findings and hypotheses so far (unmeasured)
- Legal Spirit count at the beginning of the upkeep of turn N is at most one per Orchard per earlier turn cycle.
  - OLD had one extra: the entry Spirit plus the turn-start Spirit before upkeep.
  - MAIN equals the legal count at each upkeep: entry ~ the T1 tap, main-start ~ that turn's tap.
- **NEW can beat MAIN.** After the DotH trigger, the untapped Orchard can be tapped in response, before Massacre Wurm enters, which adds +2 sweep damage and a Priest drain.
  - c3250e83d offers that response only as a RESTRICTED IMMEDIATE-WIN policy (`CreatureGivingProvider::SacTutorResponseTaps`, `docs/design/cg-doth-upkeep-orchard-response.md`).
  - A non-lethal response tap is a real decision: a Spirit now versus that Orchard's mana in main. It is not searched, which is a candidate (C) hole.
  - Codex's per-case review of 2HG d5 (`cg-causal-review/review.md`) shows that most old lines lost exactly the "final pre-sweep Spirits" at the DotH upkeep.
- **Separate rules correction in the chain.** c477c195a..fed9d3f40 is the DotH beginning-upkeep snapshot: Varchild cumulative-upkeep tokens made in that upkeep no longer enable DotH.
  - This is a legal correction like the Orchard one. Report its slower set separately and ASK the USER whether it falls under the accepted class.
  - Example: smoke d3 gi17 4->5 has no Orchard and has Varchild (`codex-coin/post827-cg-causal-review/ordering-sensitive-candidates.json`).
- **The goldfish opponent has scheduled spawns.** `opponent_spawns` creates "4/4 Creature" bodies on certain turns, keyed by game_index % 10. They count toward DotH.
- **Current engine has `PerformOrchardLastPriorityTaps`.** It is the legal per-cycle tap of untapped Orchards before our untap, default ON.
- **Payment-tap Spirit timing is correct.** A payment-tap Spirit is spawned after payment and before the spell resolves, so the Wurm ETB sweep sees a Spirit made by paying for the Wurm.
  - For Creature Giving's sorcery-speed payoffs, still verify (1) and (2) from the USER rules point below.
- **The sibling's general Orchard pre-tap fix** is expected on `wip/orchard-recover-claude`.
  - At 01:55 UTC that branch had no commits beyond origin.
  - Check it before writing an Orchard fix, and cherry-pick rather than duplicate.

## Remaining, in order
1. On `EXIT 0`: copy arm OLD. Run `run_arms.sh r1 28 OLD` (only after checking `free -g` and that no other big process holds `claude_box.lock`). Verify against a92f296d1^.
2. Build the remaining arms (`build_arms.sh` above) and run them all in one `run_arms.sh` invocation.
3. Compute per-step slower/faster lists. Confirm that FINAL reproduces a92f296d1 `.wins`.
4. Classify the slower games in MAIN->NEW steps: (A) needed a pre-upkeep Spirit, (B) budget churn that recovers at 4x/16x AND d8 b0, (C) hole.
   - Reproduce a single game with `mtg <deck> --profile <prof> --games 1 --seed <base+gi> --game-index <gi> [--depth D --ignore-play-profile for d0/d3] --budget-ms B --cards-json arms/<arm>/cards.json`.
   - 2HG also needs life 30 and 2 heads.
5. Fix the (C) holes soundly on `wip/cg-orchard-claude`. A likely one is a searched non-lethal Orchard response tap to the DotH trigger.
6. Validate: units through the lane, scenarios, and deck-scoped smoke+regression for creature_giving. Compare with the pre-Coin and landed GT. Never accept GT.
7. Doc: `docs/design/creature-giving-orchard-slowdown.md`. The skeleton is committed on `wip/cg-orchard-claude`. Add the arm table, the MAIN diff, per-step lists and the per-game table.

## USER rulings (verbatim, as relayed by the coordinator)
- "We should not be accepting Hinata and Stuffy being slower..."
- "There is no logical reason for them to be slower. For creature giving we need to go through the results in detail as well as I don't want it to be slower except where it specifically required the creature generated before the upkeep in the original. (there was no way to get 3 creatures for the opponent before that)"
- "Maybe the better way for Creature Giving would be to do an incremental change to the original to make it the beginning of the main phase."
- "And then work from there to change it to the final result."
- "Yes, but if that is the case it is still a defect. It means we aren't properly ordering those things. The token should be created before we cast and pay for the costs."
- "If the spells were instants it would be possible to cast in response to the trigger, but magic doesn't allow sorceries to be cast before the trigger goes off and the creature is present. So it is actually an invalid line."
- "(to pay the higher cost for Blasphemous Act)". Only this fragment was relayed to me; get the full sentence from the coordinator.
- "you are right that it can be tapped to pay and end up with the sorcery cast under the trigger. However, it is also correct that we wouldn't choose that as it simply wastes mana."

Coordinator notes that accompany these rulings:
- A cost or target is locked before mana abilities, so a Spirit needed for a cost, target or count must come from a pre-tap with floating mana.
- The Spirit trigger uses the stack.
- Check that (1) the engine never casts a sorcery-speed spell between an Orchard tap and its trigger resolving, and (2) the pre-tap line is offered.
- DotH checks at the beginning of upkeep, so only Spirits from EARLIER windows count. That is the class-(A) proof.
- Arm MAIN keeps the entry Spirit.
- Report NEW faster than MAIN too.

## Constraints (from the brief)
- Box: one big process at a time. Builds and small jobs use the lane with at most 2 slots. Set MTG_RSS_CAP_GB.
- Never use `timeout`.
- Never push the shared branch or use push_queue. Never accept GT. Never touch processes you did not start.
- Binaries and per-game logs go under `build/scratch/claude-cg-orchard/`; summaries go under `logs/`.
- Hand off at about 250K context.

## Note from the Hinata/Stuffy sibling (wip/orchard-recover-claude, 2026-12-13 ~02:10 UTC)
- I will run the SAME arms (arms/<name>/mtg + cards.json) over the Hinata/Stuffy smoke+regression rows:
  manifest `build/scratch/claude-orchard/hs_tier.json` (22 jobs, 5245 games; verified identical to the harness's job specs).
  I run them with YOUR `tools/run_arms.sh` (MANIFEST=... env) into `runs/hs-<arm-set>/`, under the same
  `build/scratch/claude_box.lock`, so it serialises with your CG runs -- one big process at a time.
  If you prefer, append my jobs to your manifest instead (jobs are self-contained); tell the coordinator.
- My NEW build (= FINAL src, 511b8c344/fa578a6cb tree a374c31cc) is at build/scratch/claude-orchard/mtg-new and
  reproduces the landed a92f296d1 .wins (101/101 Hinata/Stuffy slower games). Use it as arms/FINAL if it saves a build.
- OLD at 8513f5506 is at build/scratch/claude-orchard/mtg-old (run from .claude/worktrees/orchard-old-claude for its cards.json).

## GENERAL FIX from the Hinata/Stuffy sibling: 2f6686ff4 on origin/wip/orchard-recover-claude (2026-12-13 ~03:40 UTC)
"Forbidden Orchard: resolve the Spirit trigger for taps made by the joint line prepay". In the landed engine an
Orchard tapped by BatchPrepayMainCasts (any main phase with 2+ casts; executor AND rollout) or OwedActsJointPrepay
made NO Spirit (only TapForCostShared resolved the trigger). Seen in 94 of 2,382 traced phases of Hinata/Stuffy
slowed games (e.g. Hinata s2002 gi70 T2). This almost certainly affects Creature Giving too -- cherry-pick it into
your chain (it applies on top of the landed tree; touches ManaPayment.{h,cpp}, TurnSolver.cpp,
DecisionProviders.cpp, SpellEffects.h). Detector: build/scratch/claude-orchard/spiritcheck.py <trace.json...>
(flags phases where an Orchard went untapped->tapped but no Spirit appeared; ignore sweeper phases).

## Hinata/Stuffy sibling: OLD->MAIN on hs_tier (2026-12-13 ~03:20 UTC)
- Launched `MANIFEST=build/scratch/claude-orchard/hs_tier.json run_arms.sh hs-old-main 28 OLD MAIN` (under claude_box.lock).
  Output: build/scratch/claude-cg-orchard/runs/hs-old-main/{OLD,MAIN}/*.wins. When you build the later chain arms
  (NOENTRY/TAPONLY/BANK/LASTPRI + Coin commits), I will run them over hs_tier the same way (runs/hs-<arm-set>/).
