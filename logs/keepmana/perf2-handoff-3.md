# Keep Mana perf round 2 -- handoff 3 (2026-12-04 ~10:45 UTC, perf2 agent #3, stopped at ~250K on the coordinator's request)

Read first: `perf2-handoff-2.md` and `perf2-handoff.md` (setup), `perf2-brief.md`. Write-up:
`docs/design/keepmana-perf.md` in the worktree `/workspaces/MagicDeckTester2/.claude/worktrees/keepmana/.claude/worktrees/keepmana-perf`
(branch `keepmana-perf`, LOCAL, never push). Scratch: `<wt>/build/scratch/kmperf2/` (= `/workspaces/MagicDeckTester2/build/wt/keepmana-perf/scratch/kmperf2`).
CPU: cores 1-5 only (core 0 is the parent's, even though `M2_DONE` exists: the parent's primary rebuild runs there; the
coordinator will say when it frees).

## Commits (on top of 92494f04b)
- `fca9a3107` (previous agent) smoke result in the doc.
- `d37765765` `MTG_BOTTOM_TRIAL_HORIZON` experiment (HeuristicArm per-job lever, default OFF; AIEngine.cpp/.h,
  HeuristicArm.h, GameEngine.cpp/.h) + doc sections: shuffle luck, d8 b0 recovery, step 2. `build/Release` = this source.
  Binaries kept: `scratch/kmperf2/bin/mtg.c2` (92494f04b), `bin/mtg.hz` (v1 lever), `bin/mtg.hz2` (v2 = d37765765).
  Unit tests (`mtg-test`) NOT yet run on d37765765.

## Results so far (all in the doc)
- **Smoke** (`92494f04b`): 266/271, the 5 known movers (4 Gods + Cyclone d5 s1001), same digests as round 1; scenarios
  698/698; no GT accepted.
- **Shuffle luck: verdict LUCK.** `luck/luck.json` (salted replays). Salt 0 reproduces all 9 moved games; under salts
  1-6, 54 base/on pairs, 54 ties. Whole rows at salt 1: d5 s3003 3 faster / 3 slower (net 0), 2HG 1/1 (net 0). Base's
  Misty crack was already a single forced Forest; the prune swaps one fixed pick for another there.
- **d8 b0 recovery** (`rep/run2.sh`): gi20 6, 2HG gi7 7, 2HG gi12 7 recover (on == base). gi12 (7 vs 6) and gi40 (8 vs 7)
  do NOT; LAND prune (landonly == on, eyeonly == base). Explained as clairvoyant shuffle choice: at d8 b0 the search sees
  the library through each shuffle, so a fetch target picks the future; the same games tie under six other salts. No
  corrected rule proposed.
- **Step 2:** trial units are front-loaded (T1 23-34%, T2 18-22%; the final turn only 5-9%), so a winless certificate
  is not worth building. 2HG vs standard on the same seeds: the same 234 trials, 1.52x units (later incumbents + costlier
  turns).
- **Horizon clip v1** (trial search horizon = S): units -23..-35%, but held-out 11 slower / 0 faster / 210 games
  (+11 turns). FAILS. Slower games recover at d8 b0. Root cause: train/serve mismatch (the trial plays a horizon-S policy,
  the real game horizon 8, so the predicted win is not realised).

## Blind A/B: DONE after the handoff was written (recorded in the doc)
d5 s3003 base 6.9667 / on 6.9667, 4 faster / 4 slower, net 0; 2HG 7.2667 / 7.2333, 3 faster / 2 slower, net -1.
Units on/base 0.856 / 0.896. The land prune costs nothing without clairvoyance. Item 3 below is done. (Note: `.wins`
files write an unwon game as -1; score it as 9 when pairing.)

## Running jobs (mine)
1. **Blind-search A/B** (base vs on, `blind_salt=1`, d5 s3003 60 g + 2HG 30 g), core 5, 1 thread, PID 918379
   (pgid 918377). Manifest `scratch/kmperf2/blind/blind.json`, out `blind/blind.out`, err `blind/blind.err`, per-game
   `blind/logs/*.wins`, DONE marker `blind/BLIND_DONE`. 3 of 4 jobs done at handoff (base d5 avg 6.9667).
   Purpose: the non-clairvoyant check of the land prune (does it cost anything when the search cannot see the shuffle?).
   Pair it as in the luck analysis (faster/slower counts; symmetric = no real loss).
2. **Horizon v2 A/B**, cores 1-4, 4 threads, PID 940284. Manifest `hz/hz2.json` (hz2 arm on held-out s5005 d5 120 g,
   2HG s5005 60 g, d3 s6006 30 g + the 3 regression rows, plus `ho_on_d3_s6006` as the byte-identity check vs
   `hz/ho.out`: digest 5b33dabae54dbc03, units 3105020). Out `hz/hz2.out`, err `hz/hz2.err` (with `[btrial]`), per-game
   `hz/hz2_logs/*.wins`, DONE `hz/HZ2_DONE`. ~20 min. Compare against the on arm: held-out `hz/ho_logs/ho_on_*.wins`,
   regression `ab1_logs/keepmana_on_*.wins` (pairing script: see the python in this session, which is simple: per gi
   compare win turns; or adapt `luck/` code).

## What remains, in order
1. Collect the v2 A/B: units vs on, paired slower/faster, held-out net. If net <= 0 on held-out with a real unit cut,
   it is a candidate. It is a PLAY change (lever default OFF): every slower game must recover at d8 b0
   (`BIN=.../bin/mtg.hz2 rep/run2.sh hz <shape> <gi> 8 0`; arm `hz` sets `MTG_BOTTOM_TRIAL_HORIZON=1`). Check also that a
   chosen trial's predicted win is realised (compare `[btrial]` res of the chosen mask with the game's result). Report to
   the USER; do not default it ON without the USER (it is engine-generic: smoke would move for every deck with bottom
   trials, so turning it on also needs a smoke run + regression across decks).
   Implementation note: v2 is in `AIEngine::BottomCards` (subset_stop / pc_stop_v -> m_real_horizon_cap), and
   `GameEngine::RunGame` / `PlayOutFrom` (m_horizon_cap; SetMaxTurns per turn). RolloutWinTurnFrom restores the caller's
   m_max_turns when the lever is on.
2. Run `mtg-test` on d37765765 (`./build.sh release -- --target mtg-test`, MTG_BUILD_JOBS<=5, cores 1-5).
3. Blind A/B verdict into the doc ("Shuffle luck" section, last bullet references it).
4. Clean gate re-measure: `scratch/kmperf2/gate2.json` (on arm + Hinata, Hinata weighted first) as ONE pooled batch with
   nothing else of ours running; if v2 is a candidate, add an hz2 arm in the same batch. Round 1 Hinata worst 9.08 s;
   ab1 same-run ratio on 2.59x (base 3.00x; round-1-equivalent ~3.4x).
5. Final report to the coordinator.

## USER decisions to surface (not settled by an agent)
- The Eye cast exception (`MTG_KEEPMANA_EYE_CAST_EXCEPTION`, default ON per the USER's "we'll try it out"): 0 of 21
  executed Eye activations had a 2-option menu; on vs Emrakul-only net +1 turn over 165 games (2HG gi12), units equal.
- Horizon clip (lossy at b20 as v1; v2 pending): measured, OFF.
- Measured-but-OFF from round 1 (USER-owned): `MTG_BOTTOM_ROLLOUTS=0`, profile `curve_check none`, cheap `bottom_eval_*`.

## USER rulings (verbatim, cumulative)
- *"We should optimize for performance to get down the cost of Keep Mana rather than just accepting it."*
- *"We should prune land searches to 1 option each and Eye of Ugin searches to 1 option (Emrakul) in most cases."*
- *"For lands you get Breeding Pool with anything that can get it (Nature's Lore, Misty Rainforest) and Forest with
  everything else, unless we are out of the desired target."*
- *"Let's say always take Kozilek over Ulamog in goldfish."*
- *"That makes sense. I'm not sure if the Kozilek or Ulamog being castable this turn is going to be better, but we'll
  try it out. Emrakul next turn could still be better."*
- *"We shouldn't really be expecting things to get slower under the prune. That probably implies something is off."*
- Standing: USER cap 6 threads for the session; the static keep rule / mulligan policy is USER-owned; lossy options are
  measured and reported, never adopted; never push; do not edit `docs/design/analysis-Keep Mana.md`.
- Coordinator (this round): the USER wants the cost down, not barely under the line; a horizon clip is a play change
  (A/B it, slower games must recover at d8 b0).
