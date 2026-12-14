# duel-viewer-proc handoff v9 (fourteenth agent; 2026-12-13 ~00:20 UTC; parent session 9343bb0f)

Worktree `.claude/worktrees/duel-viewer-proc-c14`, branch **`wip/duel-wp10-c14`** tip **53986f6cd** (pushed). It is
`origin/feature/control-mode` dfff69fa1 + d427c8e1b (handoff v8, docs) + 4f69c2995 (end-step library carry) + 53986f6cd
(the human side over the split). The c11 worktree (`wip/duel-wp10-c12`, local) was fast-forwarded to the same tip so the
gate build reuses its build dir. S = `build/scratch/duel/viewer_proc`.

## Done
1. c12 / c13 reports (numbers in docs/design/duel-proc-split-plan.md, "Status 2026-12-13 (fourteenth agent)"):
   c12 stamps 382/382 byte-identical (no game moved); c13 decking A/B 48 paired, 42 identical, EE +0.021 (se 0.021),
   one flip to EE (cyclone e000_g09 B7->A8), no deck net worse, CPU x1.24 (honest: forecasts no longer end at a phantom
   deck-out); `__nolib` == c12 on winner/round/lives 48/48.
2. 4f69c2995: end-step sync keeps a reader's projected library (CarryProjectedLibrary), both paths, unit test; inert in
   every current duel.
3. 53986f6cd: the human side over the split (Peer::Mirror, HalfTurnDigest, HalfOut::half_end, RemoteHuman /
   human_ask, MTG_DUEL_VIEWER_PROC in main.cpp, BatchRunner::SplitOpponentServer, unit test in test_duel_human.cpp).
   Viewer default stays **inproc** (kDuelViewerSplitDefault = false in main.cpp) until the gates pass.

## Rebase state
- wip/duel-wp10-c12 rebased onto origin/feature/control-mode dfff69fa1 with NO conflicts: everything up to ce958785b had
  already landed there, so only the v8 handoff commit replayed (538a39ba4 -> d427c8e1b). `git diff --stat 64eca3393 d427c8e1b
  -- src` is empty (src == the nck control-mode binary build/scratch/duel/nckland/bin2). The rewritten wip/duel-wp10-c12 was
  NOT force-pushed (origin still has 538a39ba4); the work is pushed as the new branch wip/duel-wp10-c14.

## Git accident (fsck search, IN PROGRESS)
- In the c11 worktree I ran `git stash drop -q stash@{0}` believing stash@{0} was my own WIP stash. My stash had already been
  consumed by `git stash pop` in the c14 worktree (stashes are repo-wide), so the drop removed the PRIMARY checkout's
  stash **"On phase-1-2-deck-analyzer: preserve primary ref_bench before boars viewer update"** (another session's; it
  holds a test/ref_bench.json state). The commit object still exists (unreachable). A search is running:
  `git fsck --no-reflogs --unreachable` (PID 4061606, bash wrapper 4061604/4061605; output
  /tmp/claude-1000/-workspaces-MagicDeckTester/9343bb0f-bbd7-43cb-b604-a8b5f4550a68/tasks/bk76hcuv2.output, prints
  `<hash> <date> <message>` for the match). If that output is lost, rerun:
  `for h in $(git fsck --no-reflogs --unreachable | awk '/unreachable commit/{print $3}'); do git log -1 --format='%H %s' $h; done | grep 'preserve primary ref_bench'`.
  RESTORE with `git stash store -m "On phase-1-2-deck-analyzer: preserve primary ref_bench before boars viewer update" <hash>`
  (puts it back as stash@{0}). Nothing else was touched: no reference file, no working tree of the primary checkout.

## Running
- Gate chain `S/c14/chain2.sh` (detached): lane build in the c11 worktree -> S/bin/mtg_c14 -> units -> identity vs
  nc/landid -> duel smoke K=1 (nc_known off/on) vs nckland/smoke1off2 / smoke1on2 (bin2 = 64eca3393) -> parity manifest
  (K=4 x5, K=1 x2 split vs inproc) -> cyclone viewer gate (cmp_gate) -> viewer e2e (viewer_e2e.py, 3 duels, inproc vs
  split through the real --claude-play --interactive route). Bash PID **4061671** (setsid). Log S/c14/chain.log, build log
  S/c14/build.log (a FULL rebuild, 502 targets at -j2 in the lane, started 00:06 UTC: expect hours), result
  S/c14/result.txt, marker **S/c14/DONE** (touched only at the end; a build failure also touches it, see chain.log).
  The first chain (chain.sh, gates of 4f69c2995 alone) was killed by me at 00:04 (own run, superseded; noted in chain.log).
- fsck PID 4061606 (above).

## Remaining, in order
0. DONE 2026-12-13: the dropped stash was restored as stash@{0} from dafbc5497 (`git stash store`; show --stat: test/ref_bench.json only). Nothing lost.
1. At S/c14/DONE: read result.txt. Every comparison must be identical (the changes are inert for engine duels), split ==
   inproc on parity, cmp_gate 5/5, e2e PASS on all three. If e2e passes, flip kDuelViewerSplitDefault to true (POSIX) --
   the duel-references.md 3.2 bootstrap rule says the viewer records through the split from day one -- and tell the parent.
2. Push, report to the parent (it lands; never push feature/control-mode).
3. A git-stash accident to repair if not already done: `git stash drop` in the c11 worktree dropped the PRIMARY's stash
   "On phase-1-2-deck-analyzer: preserve primary ref_bench before boars viewer update" (stashes are repo-wide). Recover
   with `git fsck --no-reflogs --unreachable` + `git stash store -m "<that message>" <hash>`.

## USER rulings (verbatim)
- "Yes, we shouldn't read the opponent's hand. We should, however, know how many cards they have and do some rollouts
  under uncertainty."
- Q5: "It should look at what it thinks the best play is, but then adjust to what I actually do."
- "We do need the duel-viewer to act the same as normal play."
- "Also note that what we see from discard or other things that reveal the opponents hand should be remembered and not
  resampled."
- Q6: confirmed default (FoV probes do not follow the active side's private plan pins).
- No greedy pick inside the search window; pass is always offered; completeness at large budget.
