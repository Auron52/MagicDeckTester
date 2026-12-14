# duel-viewer c15 handoff (fifteenth agent; 2026-12-13 ~17:35 UTC; parent session 9343bb0f)

Worktree `.claude/worktrees/duel-viewer-c15`, branch **`wip/duel-viewer-c15`** (pushed). It is c14 (`wip/duel-wp10-c14`)
rebased onto `origin/feature/control-mode` **e6ef20b6d** with no conflicts (5 commits replayed:
373941574 v8 docs, f9d5729f9 = 4f69c2995 end-step library carry, f4664f465 = 53986f6cd human side over the split,
6e55b0c2d / 085f16eac v9 docs), plus the two fixes below. S = `build/scratch/duel/viewer_c15` (build volume).

## Done
1. **ROOT CAUSE OF THE 8 h e2e: an endless mulligan loop.** The mulligan frame had no `heuristic_default` (only
   `ai_choice`), so viewer_e2e.py answered 0 = "mulligan again"; AIEngine::HandleMulligan had no bound. Repro
   (S/old/c14_inproc, per-frame trace): 13,230 mulligan frames in 21 s, `mulligan_count` / `to_bottom` past 12,000 with a
   7-card hand; per-frame cost grows, so the 8 h run was ~270K mulligans (196 MB stdout / ~720 B per frame). The CURRENT
   feature/control-mode binary (S/old/set3_inproc, build/scratch/duel/replays/set3/bin/mtg) loops the same way.
   Fix **9feaeb341**: HandleMulligan keeps at 7 mulligans (empty hand) without asking the chooser (autonomous play
   never mulligans that deep: unchanged); mulligan frame writes `heuristic_default` (= ai_choice). Unit test
   "Mulligan: an external chooser that always mulligans is asked 7 times..." (test_duel_human.cpp).
   **With the default fixed (driver falls back to ai_choice), the same game (EE vs Giants 11/111, inproc, mtg_c14) ran
   to completion: 140 frames, 10 rounds, 18.5 s wall (16.9 s before the first frame = load/setup; the rest 1.6 s), ~12
   frames per turn (5-18), mean engine wait 11 ms/frame, max 0.91 s; frame mix 118 main_phase, 6 duel_sweep,
   3 duel_window, 3 duel_block, 2 duel_wave, misc. No frame re-asked (0 consecutive identical).** main_phase frames
   have no heuristic_default; plan 0 is always "land=X; cast nothing" / "cast nothing", so a 0 answer advances.
2. **A SECOND, WORSE DEFECT the e2e exposed: in-process the viewer human was asked decisions from PROBES.** e2e on
   mtg_c14 (S/e2e_c14): s11 inproc 140 frames vs split 47; s31 inproc 303 vs split 36 (different outcome: round 5 vs 6).
   First diff = frame 1: in-process the first main phase showed a hand that was NOT the kept one (16,29,32,36,53,57,59,58
   vs kept 23,12,41,42,30,4,17 + drew Opalescence in split). Cause: FovForecast / PlayForecast / SearchPitch /
   SearchBoundary play a COPY of a side's real AIEngine; the claude-play choosers are AIEngine MEMBERS (the g_play_*
   ones are thread_local and stay on A's thread), so copies of the human's engine asked the viewer on determinised
   forecast states and consumed answers meant for the real game. The split's model of the human lives in the server
   (no choosers), so split was right. Fix **b47f67644**: AIEngine::DetachExternalControl() at every probe copy
   (DuelRunner.cpp PlayForecast, FovForecast x/y, SearchPitch, SearchBoundary); bottom frame writes heuristic_default
   (= ai_choice.index). Unit test "Duel human side: the engine copies the probes play never call the human's choosers"
   (NOT yet run; not verified to fail on old code). Engine-only duels have no choosers: should be byte-identical.
3. **Split cost (batch, from the c14 chain, build/scratch/duel/viewer_proc/c14/{parity,gate}):** parity 7 duels inproc
   wall 1858 s / cpu 1779 s vs split 1916 / 1847 (+3%); cyclone gate 5 duels inproc 800/766 vs split 741/726 (-5%) vs
   peer_fb 754/736. cpu = a_cpu+b_cpu exactly (B's measured in the server). I.e. split overhead is within box noise.
4. c14 chain units had **1 FAILED test**: "Duel human side over the split: same questions ... as in-process", EE vs
   Giants seed 12 (act and pass): h.log (questions) identical, but B's REAL digest differs from half4b on, B plays card 53
   vs 11 at half5b, a_life 12 vs 15. Not explained yet. That test's ScriptedHuman installs no engine choosers, so it is
   NOT the probe leak of item 2. Candidates looked at and cleared: Export() side effects (pure), Mirror's ImportScratch.
   Unexamined: in-process probes copy A's REAL engine (warm state) while the server's model of A is a fresh engine.

## Running (all detached, ppid 1)
- **chain_b** `S/chain_b.sh` PID 171994: lane build of b47f67644 (AIEngine.h changed -> near-full rebuild, hours at -j2)
  -> S/bin/mtg_c15b + mtg-test_c15b -> `-tc='*uman*,Mulligan*'` (S/units_b/human.log) -> e2e inproc vs split 3 duels
  (S/e2e_c15b/{s11,s21,s31}_{inproc,split}, result S/e2e_c15b/result.txt via cmp_e2e.py; ALL.DONE) -> full units
  (S/units_b/units.log). Log S/chain_b.log, marker **S/chain_b.DONE** (always touched).
- **eed** `S/eed/run.sh` PID 172271 (lane job 172272): the EE-defence gap duel burn e083_g14, inproc +
  split, with MTG_FOV_DUMP=1, ee_defence b2 binary, cwd duel-cand11-fix7. Out S/eed/batch.err, marker **S/eed/DONE**.
- Drivers: S/trace_e2e.py (per-frame jsonl, bodies of the first 400 + every 1000th; `--act`; fallback heuristic_default
  -> ai_choice(.index) -> 0), S/analyze.py (per-type table), S/cmp_e2e.py (frames sha/picks/result/trace).
  NOTE: the old build/scratch/duel/viewer_proc/c14/viewer_e2e.py reads only heuristic_default; it is fine on c15b.

## Remaining, in order
1. At S/chain_b.DONE: human units pass (incl. the two new tests; if the split-human seed-12 test still fails, root-cause
   it: B's hidden state diverges at half4b); e2e PASS 3/3 (inproc == split frames/picks/result/trace; if the duel trace
   json differs only by route stamps, say so); full units.
2. Split vs inproc e2e cost per decision: from S/e2e_c15b frames.jsonl `wait` sums and time.txt (driver+child CPU; the
   split child is a separate process, time -v of python includes waited-for children).
3. `[duel-split] GAP` lines: 0 on the viewer's decks (EE vs each opponent the viewer offers) through the split; run a
   small pooled batch of split jobs (one --batch manifest) and grep.
4. If 1-3 pass: flip `kDuelViewerSplitDefault` to true on POSIX (main.cpp ~10629; Windows stays inproc) and tell the
   parent. Parent's recommendation was split by default (leak-proof by construction) -- item 2 of Done is exactly such
   a leak, fixed now in-process too.
5. EE parity gap burn e083_g14 R4 after-cast window: pass leaf key life -2 inproc vs +1 split/peer_fb (both routes
   options=1, decision unaffected). Hypothesis to check in S/eed/batch.err FoV dump: Searing Blood's "when that creature
   dies this turn, 3 damage to its controller" link carried by the in-process stack entry but not by the split's
   StackEntryFromJson import (=> split is the wrong one, an undetected protocol gap), or the reverse (inproc reading X's
   real hidden zones). Note GenericWindow's y_blind model is NcModelOf(s) where s is X's REAL live state in-process and
   the scratch import in the split.
6. Landing gates on the rebased build (mtg_c15b): units; goldfish/control identity 23/23 byte-identical to
   build/scratch/duel/replays/set3/bin/mtg (manifest build/scratch/duel/wp9/identity/manifest.json); duel smoke at the
   K=4 default byte-identical to that binary (viewer route not involved); split == inproc parity at K=4 with 0 gaps
   (nckland/parity manifest); e2e inproc == split. All through `scripts/box_lane.sh --slots <=2`; never BOX.lock.
7. Push wip/duel-viewer-c15 (never feature/control-mode / phase-1-2-deck-analyzer); report to the parent.

## USER rulings (verbatim)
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
