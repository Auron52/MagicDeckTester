# duel-viewer c16 handoff (sixteenth agent -> Codex; 2026-12-14)

Read `/workspaces/MagicDeckTester/CLAUDE.md` first (hard rules: lane only, no `timeout`, no `pkill -f`/`pgrep -f`,
never push feature/control-mode or phase-1-2-deck-analyzer, viewer server only from the primary checkout, references
commit-only). The c15 note this continues: `logs/duel/duel-viewer-c15-handoff.md` (same worktree).

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/duel-viewer-c15`, branch **`wip/duel-viewer-c15`** (pushed; the
commit that adds this file is the tip). Scratch: `S15=build/scratch/duel/viewer_c15` (c15's runs),
`S16=build/scratch/duel/viewer_c16` (mine), both under `/workspaces/MagicDeckTester/` (build volume).

## Context in two lines
The viewer plays a 1v1 duel: side A = the human (EE deck, driven through `--claude-play --interactive` frames, engine at
`--depth 0`), side B = the engine opponent. Two routes: in-process (`duel::RunDuel`) or split (`duel::RunDuelSplit`, B in an
opponent-server child; leak-proof by construction). Goal: split == in-process, then make split the POSIX default.

## Commits
- c15 (already on the branch): 9feaeb341 (mulligan ends at an empty hand; mulligan frame `heuristic_default`),
  b47f67644 (probe engine copies never ask the human: `AIEngine::DetachExternalControl`), e68f4bfa3 (c15 handoff).
  The parent is landing 9feaeb341 + b47f67644 separately via `wip/duel-viewer-hotfix` (worktree
  `.claude/worktrees/duel-viewer-hotfix`; do not touch it); a later rebase of this branch drops them as already applied.
- c16 WIP commit (tip, "duel viewer c16 WIP"):
  1. **Real fix, keep:** `src/duel/DuelSplit.inc` RemotePeer::Remirror -- the split's public mirror of B is refreshed
     after every call that changes B's real state during A's half (`AfterTurn` = apply_turn, `EndApply` = end-step sync,
     `Hop` = bounce), once the human route has asked for a mirror (`mirror_live_`). NOT YET BUILT OR TESTED.
  2. **TEMP diagnostics, remove before landing** (`test/unit/test_duel_human.cpp`, all marked `TEMP DIAG (c16)`): env
     `MTG_UNIT_DUEL_LOG` (cfg.log -> [duel-*] trace lines), `MTG_UNIT_DUEL_SEED=<s>` (split test: that seed, act=true
     only), `t_unit_nc` + `MTG_UNIT_DUEL_NC` (both sides nc on), and a new test case
     `"Duel human side: DIAG attribution inproc vs peer vs split (EE vs Giants seed 12)"` (runs only with
     `MTG_UNIT_DUEL_ATTR` set): prints b_digest / a_life / round / public log for inproc, split, and RunDuelPeer arms
     peer, peer_f, peer_f + fc_diag 2 (live engine), 1 (real hidden zones), 3 (both), 6 (= in-process forecast exactly,
     harness check), peer_fb.

## Findings so far

### s11 (EE vs Giants 11/111): DISPLAY STALENESS in the split, fixed by Remirror (untested)
Only frame 27 differs (`duel_sweep`, A's own end step, turn 5); every other frame and the result are identical. The
in-process frame shows B's 5 Mountains in the graveyard + Stinkdrinker Daredevil in exile (Opalescence + Enchanted
Evening made the lands 0/0 creatures; the batch after A's turn applied that to B's real state before the end-step sweep
window); the split frame still shows them on the battlefield. Cause: in-process the human's `Bind` pointer is B's LIVE
state; in the split it is `RemotePeer::mirror_`, refreshed only at the bind and at half-turn ends (the old comment claimed
B changes only there -- false: `Y.AfterTurn` and the end-step sync's `EndApply` run before A's own-end sweep frame).
Public information only -- not a leak. Fix = item 1 above. Verify: rebuild, rerun the e2e (below); s11 must PASS.

### s21 (EE vs Cyclone 21/121, --act) and the unit failure (EE vs Giants seed 12): B PLAYS DIFFERENTLY
- e2e s21: frame 10 (A's turn-2 main) shows B's turn 2 differently: in-process B cycled Street Wraith (life 18->16) and
  played Cascade Bluffs; split B played a Mountain. Different result. B's own decision -- no human frame in between.
  Already at B's turn 1 the `[nc-k]` lines (B's K=4 joint-sample root solves; in `stderr.txt`) differ in
  `extra_units` (in-process 181617 vs split 104186, and the split has an extra T1 line), i.e. B's search inputs differ
  before any human choice except the mulligan.
- Unit test `Duel human side over the split: same questions...` (test_duel_human.cpp ~201): fails only for EE vs Giants
  seed 12 (act true AND act false): questions (h.log) identical; public zones identical; B's REAL-state digest differs from
  half4b on (hidden-zone order/content), B plays card 11 vs 53 at half5b, a_life 15 vs 12. 121/122 human tests pass; full
  units 4690/4691 (6 failed assertions = these). NOTE: the unit test runs with `nc` OFF (SideConfig default) -- with nc off
  the in-process forecast of A keeps A's real private plan pins and real post-shuffle salts (`PlayForecast` clears them
  only `if (ycfg.nc)`), which the split cannot have by design, so an nc-off inproc != split difference may be inherent.
  The viewer runs nc ON, K=4 (main.cpp RunClaudeDuel `defaults`). The DIAG test prints both (set `MTG_UNIT_DUEL_NC=1`).
- **Leading hypothesis (not yet proven):** B's models of A differ by route. In-process, B's development forecast of A
  (`MakeForecast` -> `PlayForecast(*Y.cfg, *Y.ai, Y.st ...)`, DuelRunner.cpp ~2832) plays a COPY OF A's LIVE ENGINE on
  A's REAL state determinised; the split (`RemotePeer::ForecastInto` -> `ScratchForecast`, DuelSplit.inc ~637/1891) plays a
  FRESH model engine on a scratch imported from A's public export. Same for the window scorer's X model (`r.x_ai` = copy
  of the live engine in-process vs `FreshXAi()` in the split, DuelSplit.inc ~1787). Candidate leaking members of a live
  AIEngine copy (AIEngine.h ~363-520): `m_kept_opening_hand`, `m_last_bottomed_numbers`, `m_m2_drawn`, `m_leaf_cache`,
  `m_ext_main_ordinal`, `m_fd_*`/`m_nonconv_*`, plus the live state's private pins with nc off. Engine-only parity held on
  gate3_g (55/55 etc.) and on 7/7 at the EE-defence landing, so whatever differs is rare in engine-only duels.
  USER ruling: the viewer must act like normal play and must not read the opponent's hand -- if the in-process copy carries
  A's private information into B's model, the in-process route is the one reading what it should not, and the fix is to
  give in-process the split's model (fresh engine on a canonical sample) -- that moves engine-only in-process duel play too,
  so it needs the duel smoke / set3 identity re-baselined and the parent/USER told. Confirm with the DIAG arms first.
- **A related finding for the parent (USER-facing, not fixed):** the viewer runs side A at `--depth 0`
  (tools/play/server.js buildArgs: depth 0 is required for the human's own engine), and `dc.a.depth/budget_ms` = that
  depth. So B's forecasts and window models of the human play A at depth 0 on BOTH routes (PlayForecast keeps the copy's
  settings unless `turn_budget_ms >= 0`), whereas in a normal batch duel B models EE at EE's play setting (d5 b20). That
  is a "not the same as normal play" gap. Possible fix: give the human side its model settings (EE's ResolvePlaySettings)
  in `dc.a.depth/budget_ms` and keep the human's own engine at depth 0 via `turn_budget_ms` or a separate field; needs care
  (depth > 0 on the human engine enables bottoming rollouts through the choosers). Raise to the parent as a question.

### The 59 s wait (s21 frame 10: 59.4 s in-process / 23.4 s split)
It is the time from A's last turn-1 frame to A's turn-2 main: the rest of A's turn 1 (cheap), then B's whole turn 2 --
B = Unpredictable Cyclone at its shipped play setting (`[duel-human] ... depth=6 budget=20ms source=value_play`) with
NC K=4 (each root decision = the base solve + 3 extra joint-sample solves; `[nc-k]` `extra_units` 100k-275k per
decision), plus B's development forecasts of A (K forecasts x develop_turns 3, with counterfactual alts), plus any
windows. Side A's own search does not run (A develop=false; the human decides). It is single-threaded CPU-bound
(`time.txt`: s21 in-process 244 s user / 247 s wall = 99%), on a box whose other 22+ cores were busy (nckK A/B at
24 threads + lane jobs). The in-process vs split gap is NOT transport overhead: B's decisions differ (different forecasts)
so its searches differ. Per-route totals s21: in-process 247 s / split 200 s for 39 frames; s31 (A = Cyclone human, B = EE):
26 s / 84 s; s11: 18 s / 2.6 s (in-process includes B's mulligan on a helper thread before frame 0). Note `time -v` of the
split run excludes the server child's CPU. Expected at K=4 in live play: yes -- an opponent turn costs ~20-60 s of one
core at d6 b20 x K=4 (roughly 2-3x the K=1 cost); on an idle box the same order of magnitude. If that is too slow for live
play it is a USER question (K or the opponent's per-turn budget in the viewer), not a defect.

### EE-defence gap dump (burn e083_g14 R4 after-cast window; S15/eed/batch.err, MTG_FOV_DUMP=1)
Both routes take the same decision (options=1, pass) and the game is byte-identical (same digests, A wins R7). The
difference is inside the probe: the pass probe's "x0" continuation (Burn's rest of turn 4 played by the window's model
of X) -- in-process: Burn casts Lightning Bolt (A 9 -> 6, gy 3, hand [Searing Blaze]) and the leaf key's last field is
-2; split / peer_fb: Bolt stays in hand (A 9, gy 2, hand [Searing Blaze, Lightning Bolt]), key +1. Everything else in the
dump matches. Same class as above: the model of X in-process is a copy of X's LIVE engine (`r.x_ai`) on `NcModelOf(real
state)`; in the split it is `FreshXAi()` on `NcModelOfPlayer(import)`. The attribution run below separates "engine" from
"hidden zones". Note Burn has Light Up the Stage: the known import-fidelity issue (an EXPIRED staged card is in no zone of
the real state, so the import counts it hidden and the canonical sample can differ) is a second candidate for the hidden
zones arm (`[fc-diag]` fidelity lines would show it).

## Jobs queued / running (both detached, ppid 1; they queue in `scripts/box_lane.sh` behind the hotfix duel smoke)
1. **b1** `S16/b1.sh` PID 284192 (lane PID 284193): lane build (2 slots) of the worktree's `mtg-test` (it builds
   whatever src/test is in the worktree when compiling starts = this WIP commit), copies it to `S16/mtg-test_diag`, then
   runs `MTG_UNIT_DUEL_LOG=1 MTG_UNIT_DUEL_SEED=12 mtg-test_diag -tc='Duel human side over the split*' -d` ->
   `S16/u12.log` (rc on its last line). Build log `S16/b1.log` (`rc=` line). Marker **`S16/b1.DONE`**.
   The script file was edited after launch, but the RUNNING copy is the original (no DIAG case). After b1.DONE run the
   attribution yourself, in the lane, e.g.:
   `bash scripts/box_lane.sh --slots 1 -- env -C .claude/worktrees/duel-viewer-c15 MTG_UNIT_DUEL_ATTR=1 build/scratch/duel/viewer_c16/mtg-test_diag -tc='Duel human side: DIAG*' -s > S16/attr.log 2>&1`
   and again with `MTG_UNIT_DUEL_NC=1` -> `S16/attr_nc.log`. Read: which arm's b_digest equals inproc's and which
   equals split's. peer_f_liveeng == inproc => the live-engine copy is the cause; peer_f_realhidden == inproc => hidden
   zones; peer (no emulation) == inproc and peer_fb == split => forecast/blocks emulation localises it.
   `u12.log` holds the `[duel-dev]`/`[duel-msg]`/`[duel-resp]` lines of seed 12 for both routes (in-process first): diff
   the `[duel-dev] ... by=B` forecast lines and the window `keys` around rounds 3-5.
2. **eedattr** `S16/eedattr/lane.sh` PID 285678 (lane PID 285679): 4 single-game peer_fb runs of burn e083_g14 with the
   EE-defence binary `build/scratch/duel/ee_defence/b2/mtg` (cwd `.claude/worktrees/duel-cand11-fix7`, MTG_FOV_DUMP=1):
   `base`, `livexai` (MTG_DUEL_LIVE_XAI=1: the window's X model = copy of X's live engine), `realhidden`
   (MTG_DUEL_REAL_HIDDEN=1: X's real hand+library in the scratch), `both`. Out `S16/eedattr/<arm>/batch.err`, rc in
   `<arm>/rc`, marker **`S16/eedattr/DONE`**. Read: `grep "window after-cast" <arm>/batch.err` at round=4 -- keys
   `.../-2` = the in-process value, `.../1` = the split value. (Check first that the env diagnostics exist in that older
   binary: `strings build/scratch/duel/ee_defence/b2/mtg | grep -c MTG_DUEL_LIVE_XAI`; if absent rerun with a c15b/c16 bin.)
- Wait with a `run_in_background` loop on the marker (`until [ -e <marker> ]; do sleep 30; done`), never polling turns.
- Other lane occupants at handoff (not mine): telepathy `tpland2`, hotfix duel smoke (`build/scratch/duel/hotfix`, ~half
  done), `duel-s0` census. BOX.lock is held by the nckK K A/B (PID 4113180) -- never take it.

## Remaining, in order
1. After b1/eedattr: attribute the diffs (above), then fix at the root so split == in-process with the USER rules (no
   reading the opponent's hidden state; the viewer acts like normal play). If the fix changes engine-only in-process play,
   say so to the parent with numbers (duel smoke / set3 identity move) before landing. Decide what the seed-12 unit test
   should assert under nc off (it may need nc on, the viewer's setting) -- state the choice.
2. Rebuild `mtg` (lane: `env -C <wt> MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg mtg-test`), rerun the e2e:
   `bash S15/e2e_set.sh <newtag> <bin>` under `scripts/box_lane.sh --slots 1 --cap-gb 6` (S15/e2e_lane.sh does that; the
   tag dir gets `ALL.DONE` and `result.txt` from `S15/cmp_e2e.py`). Need PASS 3/3 (s11 checks Remirror).
3. Zero `[duel-split] GAP` lines on the viewer's decks: EE vs each of tools/play/duel.js GAUNTLET (Burn, Giants,
   Anti-Lifegain, Creature Giving, Critter Lifegain, Dragons, Landfall Elementals, Merfolk, Mill, Modern RW Burn, 1 Drop
   Burn, Prevent Damage, Spirits, Stompy Surprise, Unpredictable Cyclone) through `"proc": "split"`, one pooled `--batch`
   manifest, `--threads 2` in the lane, then `grep -c "GAP"` on batch.err.
4. If 1-3 pass: flip `kDuelViewerSplitDefault` to true (src/main.cpp ~10634; Windows stays in-process) and tell the parent.
5. Remove the TEMP DIAG test code (keep a real regression test for Remirror if cheap: e.g. assert the public log at the
   own-end sweep ask equals in-process).
6. Rebase on origin/feature/control-mode (never merge; the hotfix commits drop), rebuild, landing gates: units;
   goldfish/control identity 23/23 byte-identical vs `build/scratch/duel/replays/set3/bin/mtg` (manifest
   `build/scratch/duel/wp9/identity/manifest.json`); duel smoke at K=4 byte-identical to that binary; split == inproc
   parity at K=4 with 0 gaps (nckland/parity manifest); e2e inproc == split. All in the lane (`--slots <= 2`).
7. Push `wip/duel-viewer-c15` only; report to the parent for landing.

## USER rulings (verbatim, from the c15 note)
- "We do need the duel-viewer to act the same as normal play."
- "I don't really mind as long as we split them properly. So it comes down to whether the cost is higher having the two
  processes or if there are other issues there or whether we think there is more likely going to be an issue with
  leakage if we put it in one process."
- "Yes, we shouldn't read the opponent's hand. We should, however, know how many cards they have and do some rollouts
  under uncertainty."
- Q5: "It should look at what it thinks the best play is, but then adjust to what I actually do."
- "Also note that what we see from discard or other things that reveal the opponents hand should be remembered and not
  resampled."
- Q6: confirmed default (FoV probes do not follow the active side's private plan pins).
- No greedy pick inside the search window; pass is always offered; completeness at large budget.
- Interim default K = 4 joint samples per NC decision (USER 2026-12-13; the human side stays K=1).

## Measurements carried from c15
- Split cost (batch): parity 7 duels in-process 1858 s wall / 1779 s cpu vs split 1916 / 1847 (+3%); cyclone gate 5 duels
  800/766 vs 741/726 (-5%). Within box noise.
- c15b (b47f67644) e2e: frame counts now match (s11 47/47, s21 39/39, s31 29/29); s31 PASS; s11 first diff frame 27
  (fixed by Remirror, untested); s21 first diff frame 10, different result (open). Human units 121/122; full units
  4690/4691 (the seed-12 split test).
