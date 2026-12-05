# Duel FoV windows: handoff (2026-12-05 ~18:20 UTC, agent 2 -> successor)

Worktree `.claude/worktrees/duel-fov`, branch `wip/duel-fov` (own branch: push directly, no push queue, NEVER push
phase-1-2-deck-analyzer). Parent session 9343bb0f. Scratch: `build/scratch/duel-fov/` (w7/ = this agent's work).

## The brief (from the parent, verbatim essentials)
1. Searched FoV windows on the opponent's turn at declare-attackers (jointly with the Parallax Wave / block decision)
   and at the end step. Pass stays first. Payment: hard mana if EE's untapped lands cover it, else the pitch; exiled
   card searched. Targets see EE's type change (as 53655a951) and respect hexproof/shroud. Start from the end-step
   version parked on `backup/2026-11-26/ee-analysis-lock` (commits a26942ea0 / 1ad7ca2da; read with git show only).
2. Score every window the same way: what the opponent's board loses (engine pieces Cyclone / Aether Vial / Manabarbs,
   and lands) valued by the duel's existing forecast/evaluation. No hand weights.
3. Unit tests; goldfish/control byte-identical (8-game EE goldfish check).
4. Paired ~48-duel sample against the current wip/duel-fov binary (s-scripts in build/scratch/duel-fov/tools).
Box: sibling's exp7 holds `build/scratch/control-mode/BOX.lock`; my builds / samples ONLY via
`scripts/box_lane.sh --slots 2`; never a second big process. When the sibling pushes its gates commit, rebase onto
origin/wip/duel-s1 (rebase, never merge; drop 53655a951 if already there), rebuild, re-run tests. Do not edit the duel
worktree. Results go in docs/design/duel-fov-audit.md as a new section, then commit and push.
USER context rule: hand off at ~250K, 400K never-exceed; wait on jobs with one background waiter on the PID.

## Done
* **bdef72f9a** (local, being pushed with this handoff): the implementation.
  - `src/duel/DuelChannel.{h,cpp}`: `FovScore` / `FovScoreOf` (outcome, then DefenderLeaf from the responder = player 1),
    `FovScorer`, `FovLeafScore` (0-turn scorer), `FovTargetClasses` (identity fold via CastTriggerTargetFoldKey;
    attackers never fold with non-attackers; EE flag = every permanent; hexproof/shroud/own projections excluded),
    `SearchFovTargets` (shared core: pass, pairs, singles canonical order; eval pass + singles, then pairs -- all at
    unlimited, else pairs of the kFovPairTop=4 best singles; ties -> earlier), `SearchFovCycle`, `SearchFov`
    (= cycle + leaf scorer, old tests), `SearchFovCombat` (per target set: rebuild attackers, the existing
    SearchWaveBlocks / SearchBlocks / RulePlan decision, resolve combat, resume Main2), `FovResumeAfter`.
  - `src/core/DuelResponseHooks.h` + `src/core/GameEngine.cpp`: new `duelhook::t_end_step_response`, called after
    `EndStep` and before `CleanupStep` in RunTurnFrom (null outside a duel side thread's real turn).
  - `src/duel/DuelRunner.cpp`: `FovPayable`, `EeOut`, `CastFov`, `NoteFovWindow`; `CombatResponse` (FoV first, then the
    old Wave path unchanged on the post-FoV board; a pass is the old window byte for byte), `CycleResponse`,
    `EndStepResponse`; `FovForecast` = scorer: copy of X's engine (taken at X's turn start into `Y.resp.x_ai` when Y
    holds a FoV) on a scratch PooledThread, PlayOutFrom(resume) with SetStopAfterTurn(current turn) for the rest of
    the turn, then kFovTurns=2 RunDuelTurn, Y passive (CaptureHook rule blocks), FovScoreOf. Log lines
    `[duel-resp] ... force of vigor on X at <window> (...)`, `... window at <w>: pass`, `[duel-fov] ... casts=c/a/e`.
  - `src/duel/DuelRunner.h`: SideCost fov_windows / fov_scored / fov_cpu_us / fov_w[3].
  - `test/unit/test_duel.cpp`: 4 new cases (classes; pass-first + pair staging + a stand-in forward play that prices
    an engine; combat window under EE / Wave keeps the Force; end-step hook fires once per real turn at End, resume
    Cleanup). **27/27 Duel* cases pass** (standalone ut: `build/scratch/duel-fov/ut7/ut`, built by `w7/stage.sh`).
* **Goldfish identity: 8 EE goldfish games (gf_manifest, seed 9000) digest 5d33f0fcbd81094b, units 2686996 -- equal to
  the base run (gf_fix)** with binary `build/scratch/duel-fov/bin_w7b/mtg` (= bdef72f9a Release).
* Build note: the first build compiled DuelRunner.cpp / BatchRunner.cpp against a header edited mid-build (stale .o,
  segfault rc=139 in the probe); fixed by touching the files and rebuilding. `bin_w7/` is that STALE binary: do not use.

## Probe (4 duels from ab_manifest, bin_w7b vs base ab_fix, `build/scratch/duel-fov/w7/probe2/`)
| duel | base | new | FoV |
|---|---|---|---|
| giants e149 | A r9 | identical digests | no window |
| critter e161 | A r8 | A r8, digests differ | 5 windows, 12 scored, 1 cast at declare attackers on Daxos (pitched a 2nd FoV), leaf 1/4 -> 2/-4, forecast cpu 0.1 s |
| mill e010 | A r10 | A r10, digests differ | 1 window, 13 scored, 1 cast at declare attackers on **Island + Ruin Crab** (pitched a 2nd FoV), leaf tier/clock 1/1000 -> 1/1000 (won only on the board/life keys), forecast cpu **114 s** |
| cyclone e104 | A r7 | identical digests | cycle window: Steam Vents + Cyclone (same as base), 9 scored, 2.8 s |
No crash; no winner flips. Findings to carry: (a) the scorer casts on a lower-key gain (mill: tier/clock unchanged) and
spends a second FoV as the pitch -- the cost side (FoV + pitched card, holding FoV) is NOT priced; this is a USER
question, not a fix to make silently; (b) forecast cost can be large (114 s for one 13-candidate window).

## Remaining, in order
1. **Rebase now due**: the sibling pushed its gates commit (origin/wip/duel-s1 `5c286dbc1`, handoff `e11b46567`; it
   carries the FoV fix as `4a91dc8d3`, patch-equal to 53655a951, which the rebase should skip). `git fetch` then
   `git rebase origin/wip/duel-s1` (NOT merge). Expected conflicts: src/duel/DuelChannel.{h,cpp}, DuelRunner.{h,cpp}
   (sibling added `<functional>` include, lazy ForecastAlt, PlayForecast / PrepareForecastThread helpers,
   turn_budget_ms with `ai.SetSearchSettings(depth, budget_ms)` in forecasts of the other side, fetch crack xc_*,
   SideCost lands/xc fields, removed land_free_first). In FovForecast use PrepareForecastThread and add the same
   `if (xc.turn_budget_ms >= 0) ai.SetSearchSettings(xc.depth, xc.budget_ms);` as PlayForecast. Keep both sides'
   SideCost fields and cpu_us terms (`+ x.xc_cpu_us + x.fov_cpu_us`).
2. Rebuild via `bash build/scratch/duel-fov/w7/stage.sh` (lane, 2 slots; SpellEffects.h changed upstream -> long full
   rebuild; do not rebase while it runs). Copy to a NEW dir (cp onto a running binary fails silently in stage.sh),
   re-run ut (`Duel*`) and the goldfish identity (expect 5d33f0fcbd81094b only if the sibling's tree keeps goldfish
   identical -- compare against a goldfish run of the plain origin/wip/duel-s1 binary instead if it moved).
3. Paired A/B (~48 duels). Pre-rebase pair is ready to go: base = existing `ab_fix/` (bin_fix = wip/duel-fov
   53655a951, same cards.json, verified identical src), new = `bin_w7b`; script `w7/run_ab.sh` (NOT yet edited: point it at
   bin_w7b and drop its goldfish part -- the goldfish identity is already done) -> `ab_w7/`; compare with
   `python3 build/scratch/duel-fov/tools/ab_compare2.py build/scratch/duel-fov/ab_fix build/scratch/duel-fov/ab_w7`
   (identical / flips / EE wins / casts per window / forecast cpu). Expect roughly 1.5-3 h on 2 slots. If the
   successor prefers to measure post-rebase, both arms must then be rebuilt on the new base (base = origin/wip/duel-s1
   binary).
4. Write section 7 of docs/design/duel-fov-audit.md (design above, tests, identity, probe, A/B numbers, FoV casts per
   window, open USER questions), commit, push wip/duel-fov; watch CI in the background (`gh run watch --interval 60`).

## Open USER questions (with numbers so far)
* The window scorer prices only the opponent's board loss; the cost of the Force (and of the pitched card, sometimes a
  second Force) and the value of holding it are unpriced (mill e010: cast on Island + Ruin Crab for no tier/clock
  gain, pitching the other Force). Price the hold / the pitch? (parent's default: surface, do not change silently).
* Forecast cost: kFovTurns=2 and kFovPairTop=4 are my choices; one mill window took 114 s CPU for 13 candidates.

## Running jobs
None of mine. (Sibling's exp7: PID 1325457 under BOX.lock -- not ours, do not touch.)
