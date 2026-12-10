# duel-nc handoff (compact, current state only; parent session 9343bb0f; 2026-12-10 ~20:15 UTC)

Worktree `.claude/worktrees/duel-nc`, branch `wip/duel-nc`. Design + results: `docs/design/duel-nc.md` (6.7 = this work).
Scratch: `build/scratch/duel/nc/` (S below). READY state: `S/READY.txt`.

## USER rulings (verbatim, 2026-12-10)
"I didn't use the replay viewer as much for goldfishing, but that was because it was clairvoyant and would take weird
lines. My hope is that the non-clairvoyant 1v1 play will be much closer to human play and hence be easier to evaluate."
"Okay, we need to fix that. You can't play fairly vs the opponent unless you hide your library."
"Beyond any cards you actually know like those that were revealed by Ponder or other effects and those that we put
back with Brainstorm etc."
Also (via parent): "We do need the duel-viewer to act the same as normal play." Settings (K, budget, depth) are the
USER's: report numbers, don't settle them.

## Commits (wip/duel-nc)
fb5358155 NC; a1a10d968 MTG_BLIND_K; f1574f171 canonical determinisation + resolution isolation; 014cc050a
ClearPrivatePins; doc commits through f8b3851a6; **989df2116 the sampled copy's shuffle** (T1 land-skip fix, doc 6.7) +
doc follow-ups.

## T1 land skip: ROOT CAUSE + FIX (doc 6.7)
* Not a tie / accounting bug / early stop: on the one sampled library the idle pass rolled out 8 < 9 (TG + Exploration).
  MTG_BLIND_K=8: 7 of 8 samples play a land. Snow e065: holding the only Forest 4 turns scored 10 vs 12 at depth 5.
* Mechanism: inside the re-keyed copy every shuffle (fetch) re-rolled the imagined future (key = shuffle ordinal), so
  lines that shuffle at different moments drew different futures and the search's min picked the luckiest.
* Fix: `Library::ShuffleKnownIntoUnseen` + `ShuffleAfterSearch` sampled-copy branch (blind mode && g_shuffle_eval &&
  nclib::IsRekeyed): unseen cards keep sampled order, known cards dispersed uniformly. Unit test added.
* bin5 (S/bin5/mtg sha 5d83853e...): e006 T1 = TG + Exploration (depth 2, win 7); snow T1 plays Windswept Heath.

## Running jobs (mine)
* build5 chain (S/build5.sh): units5 -> identity5. Markers S/build5.DONE, S/units5.DONE, S/identity5/DONE.
* smoke5 (S/smoke5.sh, lane 2): S/smoke5/DONE. Pair: `python3 S/pair_nc.py S/smoke5/batch.err S/smoke3/batch.err`.
* probes S/t1p5all.sh (K8 e006/snow, b200 e006): S/t1p5all.DONE; own experiments, tails may be killed.
* **ab4** (S/ab4_run.sh, chain pid in S/ab4/chain.pid): bin5 on the ab3 screen manifest minus snow e043_g12 (unpaired),
  1199 duels, under BOX.lock (queued behind another agent's job). Markers S/ab4/DONE | S/ab4/STOPPED.
  Report: `cat S/ab3/batch.err.iter* > S/ab3/batch.err` first (ab3 has only the iter files), then `python3 S/ab_report.py S/ab4/batch.err S/ab3/batch.err` (vs NC bin3/bin4) and vs cand11
  (`.. S/ab4/batch.err /workspaces/MagicDeckTester/build/scratch/duel/cand11/ab/batch.err`); landdrops: S/landdrops.py.
* CI 48619306710 (538462395): completed SUCCESS (Windows). CI 48633853808 (5892bf17f, the fix): watch log
  S/ci_48633853808.log (last line rc=N); if no rc line, `gh run view 48633853808` (red run = fix first).
* Repro outcomes on bin5: e006 still lost (B, round 9; cand11 won); snow e065 now WON (A, round 8; bin4 lost).
* Probes t1p5k8 / t1p5snowk8 (MTG_BLIND_K=8: how many of 8 samples still pass at T1) and t1p5b200 are queued in the
  lane behind smoke5 (optional: add their T1 `[fsw]`/`[nc-k]` lines to doc 6.7; kill their game tails after T1).
* READY.txt now names bin5 as CANDIDATE (bin4 stays READY until gates pass); old READY kept as S/READY_bin4.txt.

## Remaining, in order
1. Gates: units5 pass, identity5 23/23, smoke5 pair vs smoke3/cand11.
2. ab4 -> per-deck EE win % table vs ab3 (NC) and cand11; anchor >50% overall, ~60% vs creature decks.
3. Doc 6.7 results (gates, A/B table, CPU ratio) + READY.txt (bin5 READY if gates pass); push wip/duel-nc (`git push origin wip/duel-nc`); `gh run watch <id> --interval 60`.

## Open questions for the USER (defaults taken)
* K (samples per decision): default 1 (K=4 / K=8 numbers in doc 6.6-6.7).
* FoV window probes keep the active side's own in-turn plan pins. Default: unchanged.
* Asymmetric a_nc/b_nc: the canonical-determinisation flag follows the thread's side. Default: accepted.
* Not covered (no gauntlet card): miracle choice, Dimir Machinations, Expressive Iteration, stages_cards draws;
  MazesEndProvider's library-order bound predicts keyed shuffles (not blind-aware; Maze's End is not in the gauntlet).

## Hard rules for the next agent
Push wip/duel-nc only; never feature/control-mode or phase-1-2-deck-analyzer. Builds only via ./build.sh through
box_lane (<=2 slots). Big batches only under flock build/scratch/control-mode/BOX.lock as ONE --batch. No timeouts,
no pgrep -f/pkill -f, no `cd X && ...`, no rm on variable paths, never edit a running script in place. Hand off at
~250K with a compact handoff like this one.
