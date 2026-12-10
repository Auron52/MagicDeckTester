# duel-nc handoff (compact, current state only; parent session 9343bb0f; 2026-12-10 ~14:40 UTC)

Worktree `.claude/worktrees/duel-nc`, branch `wip/duel-nc` (pushed; tip = this handoff commit). Design + audit:
`docs/design/duel-nc.md` (sections 1-5, 2.8 opponent hidden zones, 2.9 resolution isolation; section 6 EMPTY -> fill).
History: git log of wip/duel-nc. Scratch: `build/scratch/duel/nc/` (S below).

## USER rulings (verbatim, 2026-12-10)
"I didn't use the replay viewer as much for goldfishing, but that was because it was clairvoyant and would take weird
lines. My hope is that the non-clairvoyant 1v1 play will be much closer to human play and hence be easier to evaluate."
"Okay, we need to fix that. You can't play fairly vs the opponent unless you hide your library."
"Beyond any cards you actually know like those that were revealed by Ponder or other effects and those that we put
back with Brainstorm etc."
Also (via parent): "We do need the duel-viewer to act the same as normal play." Settings (K, budget, depth) are the
USER's: report numbers, don't settle them.

## Commits (all on wip/duel-nc, pushed)
* 45ae6ea67 NC implementation (own library blind; see doc sections 1-4).
* 497ae79aa `MTG_BLIND_K` (default 1, inert): K samples at TakeTurn's main FullSearchLineHybrid, plurality vote,
  `[nc-k]` stderr line (agree0 / changed).
* 6a48fbf5f (a) `duel::t_nc_canon` (DuelChannel.h; set in InstallThreadSettings from SideConfig::nc on every duel
  thread): Determinise sorts the pooled hidden cards by number before the seeded shuffle + clears top_stacked_*;
  unit test "determinising the opponent's hidden zones never reads their real order". (b) `blindsearch::
  ResolutionIsolation` (AIEngine.cpp) around each blind-chooser trial: fixes a LEAK -- searches inside a real
  DrainPendingLookTop queued look-top triggers that resolved in the real game (Elementals e004_g15: 24 lands in one
  turn). (c) unit-test cards Grizzly Bears/Giant Growth (not in cards.json) -> Elvish Mystic/Lightning Bolt.
* a698202c3 `ClearPrivatePins` (DuelRunner.cpp): PlayForecast's copy of the opponent drops every GameState::scripted_*
  pin under nc (scripted_upkeep_tutor etc.). Doc 2.8 updated. FoV probes keep the active side's in-turn pins (open).
* 8b6759a2a doc.

## Binary under test: S/bin3/mtg = a698202c3 (HEAD:src b6bfcbcc4f74), sha in S/bin3/SHA.txt

## Measurements so far
* Build: clean compile (no errors) at 45ae6ea67.
* bin3 units: 4648/4648 pass (S/units3.log). Identity goldfish/control vs cand11: 23/23 byte-identical
  (S/identity3/identity_result.txt).
* Smoke 21 duels (cand11's manifest_log.json), bin3 K=1 vs cand11 (`python3 S/pair_nc.py S/smoke3/batch.err
  build/scratch/duel/cand11/smoke/log/batch.err`): EE delta -0.048 (se 0.146), 4 flips to EE / 5 to opp, CPU 1.42x.
  Heavy: dragons 7.75x, elementals 7.06x (B side 703 s vs 70 s cand11; NOT the leak any more -- lands normal).
  B's [duel-cost] buckets (fresh 2.4 s, dev 26.6 s, setup 2 ms) do NOT account for ~670 s: unknown -> profile below.
  Across the smoke, unbucketed CPU grew ~667 s -> ~2076 s.
* K=4 vs K=1 (PRE-FIX binary bin/, so indicative): 261 main decisions, 13.0% picked a different plan than sample 0;
  all 4 samples agreed 69% (agree0 dist 1:37 2:18 3:27 4:179); smoke CPU 1.26x; EE delta 0.000 (1 flip each way).
  Rerun on bin3 queued (smoke3_k4 below).
* Pre-fix smoke (bin/, has the leak; superseded): CPU 1.99x, delta -0.048.

## Running jobs (leave running; mine; all restartable)
* post3 chain, PID 2998079 (S/post3.sh, log S/post3.log): remaining step = smoke3_k4 (MTG_BLIND_K=4, lane 2 slots)
  -> S/smoke3_k4/{batch.err,DONE}; then S/post3.DONE. Compare: pair_nc.py smoke3_k4/batch.err smoke3/batch.err, and
  `grep '^\[nc-k\]' smoke3_k4/batch.err` (fields agree0, changed).
* A/B chain, PID 2998115 (S/chain_ab3.sh -> S/ab3_run.sh): gates passed, now queued on BOX.lock (flock PID 3044128,
  behind another agent's job PID 3032254). ONE pooled batch, 1200 screen duels N9__*, nc on, --threads $(nproc),
  bin3. Output S/ab3/ (loop.log, batch.err.iterN, batch.err when finished), markers S/ab3/DONE | S/ab3/STOPPED.
  Check `[batch] heartbeat` in its first 10 min. Pair: `python3 S/pair_nc.py S/ab3/batch.err
  build/scratch/duel/cand11/ab/batch.err` (cand11 full A/B: B9__ jobs, 3100; check it has finished -- it was 2472/3100
  at 05:50 UTC).
* Profile, PID 3044679: perf record -F 49 -g of the single Elementals duel (S/elem/manifest.json, bin3, lane 1 slot)
  -> S/elemperf/perf.data, marker S/elemperf/DONE. Read with `perf report -i S/elemperf/perf.data --no-children
  --sort symbol | head -60` (and --children for callers). Goal: name B's ~670 s.

## Hypothesis for the Elementals cost (check against the profile)
The London bottomer's trial games (AIEngine::RolloutWinTurnFrom ~line 2397) run on a BlindCopy but then play the
WHOLE trial with the blind machinery still on (thread blind_salt): View copies, NoReplay => every phase re-searches at
depth 6 instead of replaying one committed line, the MainPhase NC redraw loop. Proposed fix if confirmed: inside the
trial (already a sampled library) scope `gamesetup::t_setup.blind_salt = -1` for the PlayOut, gated on a new
Setup flag set only by the duel's InstallThreadSettings (so the goldfish MTG_SEARCH_BLIND_* instrument is unchanged).
That is PIMC on a sample (same principle as the scratch threads) -- sound, but it moves play: rebuild, units,
identity, smoke, then the A/B must use the new binary (kill my own queued/running ab3 if so; it is my experiment).
Note: setup_cpu_ms=2 suggests the mulligan is NOT it -- so also look at B's work during A's turns and the dev forecast.

## Remaining, in order
1. Read the profile; fix the Elementals/dragons cost if it is a defect (above). Rebuild via
   `bash scripts/box_lane.sh --slots 2 -- env -C <wt> ./build.sh release -- --target mtg mtg-test`, copy to S/bin4/.
2. smoke3_k4 result -> K=1 vs K=4 numbers (cost ratio, % decisions changed, flips) for the USER (default stays K=1).
3. A/B (ab3, or redo on the fixed binary): per-deck EE delta, se, flips, CPU ratio vs cand11.
4. Replay 3-4 moved games (log on): each loss must be explained by not knowing the draw, not a bug.
5. Fill duel-nc.md section 6; rebase wip/duel-nc onto origin/feature/control-mode (never merge; never during a build);
   write S/READY.txt (binary sha, commit, HEAD:src, units, identity, smoke, cost, K, A/B); push wip/duel-nc;
   `gh run list --branch wip/duel-nc --limit 3` then `gh run watch <id> --interval 60 --exit-status` in background;
   report Windows.

## Open questions (defaults taken)
* K (samples per decision): default 1; K=4 numbers above for the USER.
* FoV window probes keep the active side's own in-turn plan pins (the responder's model of X uses X's real plan
  for the rest of X's turn). Default: unchanged; flag to the USER.
* Asymmetric a_nc/b_nc: the canonical-determinisation flag follows the thread's side (windows run on the active
  side's thread). Default: accepted (A/B arms are symmetric).
* Not covered (no gauntlet card): miracle choice, Dimir Machinations, Expressive Iteration, stages_cards draws.

## Hard rules for the next agent
Push wip/duel-nc only; never feature/control-mode or phase-1-2-deck-analyzer. Builds only via ./build.sh through
box_lane (<=2 slots). Big batches only under flock build/scratch/control-mode/BOX.lock as ONE --batch. No timeouts,
no pgrep -f/pkill -f, no `cd X && ...`, no rm on variable paths, never edit a running script in place. Hand off at
~250K with a compact handoff like this one.
