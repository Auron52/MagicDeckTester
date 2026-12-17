# 1v1 duel work: handoff to Codex (2026-12-14 ~01:40 UTC)

This note is for a Codex session taking over the 1v1 duel work from Claude session 9343bb0f. It is self-contained,
but read `CLAUDE.md` first: every hard rule there applies, including its Codex notes on waiting for long jobs
(`yield_control()` / `notify()`, waiting on a PID with `kill -0`, never `pgrep -f`). The project history lives in
`docs/design/duel-handoff.md`; its last section, "PRE-COMPACT checkpoint 12-13", is the state from 12 hours before
this note.

Paths: `S=/workspaces/MagicDeckTester/build/scratch/duel` (scratch on the build volume); worktrees live under
`/workspaces/MagicDeckTester/.claude/worktrees/`.

## 1. Branches

* **`feature/control-mode` is the main branch for this work, and the primary checkout
  (`/workspaces/MagicDeckTester`) runs it.** Tip `269f9cc3e` on origin. It holds:
  * the EE (Enchanted Evening) defence;
  * the interim default of K = 4 unknown-card samples per decision (`duel::kDefaultNcK` in
    `src/duel/DuelRunner.h`);
  * the Silvergill triggered-draw DRAW-log fix and its smoke GT;
  * replay set3.

  CI is green on all of it.
* Only the session acting as parent (now you) pushes `feature/control-mode`, and only by fast-forward, rebase or
  cherry-pick. Never a merge commit. `wip/*` and `backup/*` may be pushed freely.
* **Never push or land anything on `phase-1-2-deck-analyzer`.**
* After pushing code, watch CI in the background with `gh run watch <id> --interval 60 --exit-status`. Always pass
  `--interval 60`, and don't wait on it.

## 2. USER rulings in force (verbatim where quoted)

* **K (samples per decision):** *"I'm not entirely sure what samples per decision means here, but if it means the number
  of unknown card samples we take it has to be higher than 1. It's not clear to me whether even 4 is enough, but it
  would be much closer. We may need something higher like 8, but this is something we need to spend time testing and
  determining based on results and I'll also provide my own feedback on once I'm looking at games. I don't want to see a
  lot of bad decisions caused by not sampling enough."* So 4 vs 8 is the USER's call, made from data.
* **The opponent's search models EE's defence:** the USER answered *"Yes, it should."*
* **Split vs in-process viewer:** *"I don't really mind as long as we split them properly. So it comes down to whether
  the cost is higher having the two processes or if there are other issues there or whether we think there is more
  likely going to be an issue with leakage if we put it in one process."*
* *"We do need the duel-viewer to act the same as normal play."*
* *"Also note that what we see from discard or other things that reveal the opponents hand should be remembered and not
  resampled."*
* *"Yes, we shouldn't read the opponent's hand. We should, however, know how many cards they have and do some rollouts
  under uncertainty."*
* *"Always sweep makes sense for any opponent creatures."*
* *"Delete, don't lever."*
* **EE defensive combo:**
  * the Wave exiles in response;
  * the Wave guards the Wave and Opalescence;
  * the burn weakness is face damage only;
  * Searing Blaze can be confounded.
* **The keep policy is deferred by the USER.** Don't change it.

## 3. Box rules for this work

* **One big job at a time.** It runs under `flock /workspaces/MagicDeckTester/build/scratch/control-mode/BOX.lock`.
* **Small jobs go through the lane:** `bash scripts/box_lane.sh --slots <=2 --cap-gb G -- <cmd>`.
  * The lane has 4 cores at most and admits jobs in arrival order.
  * Use `--cap-gb 3..6`: with 12, the job needs more memory than the box has free.
  * Don't run `box_lane.sh --help`: it queues as a job.
* **Command rules:**
  * no `timeout`;
  * no `cd X && ...` (use `git -C`, `env -C`);
  * no `rm` on variable paths;
  * no `pgrep -f` or `pkill -f`;
  * never edit a running shell script (write `.new`, then `mv`);
  * launch detached work with `setsid -f bash x.sh </dev/null >log 2>&1`.
* `references/` and `replay_feedback` are commit-only. Run `python3 scripts/check_references_safe.py` before
  ending a session.
* **The viewer runs only from the primary checkout,** with
  `MDT_REFERENCE_BACKUP_DIR=/home/vscode/.claude/mdt-reference-backups`. It is on port 8080 (node PID 155154, started
  12-13 ~16:00 UTC). Before restarting it, check that no game is live (`ps --ppid <node pid>`) and that the references
  check passes.
* **Don't kill a USER-requested run past 10 min.** The runs below were all started by agents, so they may be stopped
  if broken, but don't kill one without cause.

## 4. Running work and what to do with each

### 4.1 K A/B (8 vs 4 vs 1 samples): the one big job

* **What runs:** `S/nckK/chain2.sh`, PID **4113170**. It holds BOX.lock and runs at nice 10 on all cores.
* **What it is:** 1,199 EE-vs-gauntlet seed pairs per arm, at K8, K4 and K1. Both sides use the same K.
  * Manifest: `S/nckK/ab/manifest2.json`. The batch runs it in manifest order (K8, then K4, then K1).
  * Results so far: at 01:35 UTC, K8 907, K4 260, K1 0 done. Roughly a day to go.
* **Markers:** `S/nckK/ab/DONE` or `S/nckK/ab/STOPPED`. Logs: `S/nckK/chain.log`, `S/nckK/ab/loop.log`,
  `S/nckK/ab/batch.err.iter*`.
* **Interim report:** `python3 S/nckK/interim.py S/nckK`. It compares K8 vs K4 on the common jobs.
  * Since 12-13 16:34 it reads: 260 pairs, EE wins K8 101 vs K4 103, flips +20/-22, -0.8pp (se 2.5), CPU 2.10x.
  * Per deck: Creature Giving -10.0pp (se 5.7); the other decks are within noise.
* **Cost tail:** single K8 Critter Lifegain games ran 11-16 h at 13-16 GB RSS (e003_g17n, e081_g16n). The K4 one
  (e003_g17n) was 12 GB. Watch `free -g`; the cap is 30 GB per process.
* **At DONE:**
  1. Extend `interim.py` (or `rep.py`, whose arm prefixes are stale) to report K8 vs K4, K4 vs K1 and K8 vs K1 per
     deck: wins, flips each way, paired diff and se, and CPU per arm. Include the cost tail.
  2. Report it to the USER and ask 4 vs 8. That is a USER decision; don't settle it.
  3. Point out the confound: both sides change K together, so a better-deciding pair can leave the win rate flat.
     The direct test is the K-convergence probe (section 5).
* **The box frees at DONE.** Start the next big job then (section 5).

### 4.2 Live-viewer hotfix: land it when its gates pass

* **Why:** in the in-process viewer duel, the duel's forecasts played copies of the human side's engine that still
  held the viewer's choosers. So the human was asked questions on determinised forecast states. In the e2e, the first
  main phase showed a hand that was not the kept one, and answers meant for the real game were used up: 140 frames
  vs 47 split.
* **The USER has been told not to play live duels until this lands.**
* **Branch:** `wip/duel-viewer-hotfix` (pushed), worktree `.claude/worktrees/duel-viewer-hotfix`. It holds two
  cherry-picks on `269f9cc3e`:
  * `90e7d215f`, from 9feaeb341: the London mulligan ends at 7, and mulligan frames carry `heuristic_default`;
  * `8fc7e180f`, from b47f67644: `AIEngine::DetachExternalControl()` on every probe copy, and the bottom frame
    carries `heuristic_default`.

  One conflict was resolved: the split-only unit test (`RunHumanSplit`) was dropped, since control-mode does not have
  the split human route yet.
* **Gates:** `S/hotfix/chain.sh`, all lane jobs. Log `S/hotfix/chain.log`; marker `S/hotfix/ALL.DONE`; summary
  `S/hotfix/RESULT.txt`.
  * build rc=0;
  * units 4689/4689;
  * I (23 goldfish/control `.wins` vs the set3 binary) 23/23 identical;
  * D (21 set3 duels, one per deck, vs set3's N arm, `S/hotfix/tools/gates.py`): running, 13/21 at 01:35.
* **To land, if RESULT.txt shows D all identical:**
  1. `git -C /workspaces/MagicDeckTester pull --rebase`.
  2. Cherry-pick `90e7d215f` and `8fc7e180f` onto `feature/control-mode` and push.
  3. Rebuild the primary checkout with `./build.sh` (a lane job: `box_lane.sh --slots 2 --cap-gb 6 -- env -C
     /workspaces/MagicDeckTester MTG_BUILD_JOBS=2 ./build.sh`).
  4. Restart the viewer, following the rules in section 3.
  5. Tell the USER live duels are safe again.
  6. Watch CI.

### 4.3 Telepathy landing (Claude subagent stopped; read its handoff)

* **Branch:** `wip/duel-telepathy-land2`, worktree `.claude/worktrees/duel-telepathy-land`.
* **Handoff note:** `logs/duel/duel-telepathy-land2-handoff.md` in that worktree. It has the full gate list,
  binaries, manifests and how to read each result. The branch is pushed at `1a1b94a46`.
* **State:**
  * the gate chain found one diverging pair, `PAR__merfolk__e001_g02` (split != in-process at K = 4);
  * cause: in the split, the opponent's export decided "hand revealed" on its own stale view of X's board, so X's
    Telepathy saw a sample instead of the whole hand;
  * fix: `817f88a28`, with a unit test;
  * the fixed binary is re-running identity, the smoke duels and the split parity pairs; the agreement run comes
    after (`S/tpland2/`).
* **Landing criteria, all required:**
  * units;
  * goldfish/control identity vs `S/replays/set3/bin/mtg`;
  * smoke duels at K = 4 vs set3's binary byte-identical where Telepathy is not involved;
  * split == inproc parity with 0 gaps;
  * the agreement test at K = 4.

  Then cherry-pick onto `feature/control-mode` and watch CI.
* **Earlier agreement numbers on the old base:**
  * TP 160/210 (76.2%);
  * hand fully known 156/173 (90.2%);
  * no private top 153/166 (92.2%).

### 4.4 Viewer work (Claude subagent stopped; read its handoff)

* **Branch:** `wip/duel-viewer-c15`, pushed at `5de9ba91a`; worktree `.claude/worktrees/duel-viewer-c15`.
* **Handoff note:** `logs/duel/duel-viewer-c16-handoff.md` in that worktree. It continues the earlier
  `duel-viewer-c15-handoff.md`, and has the jobs, markers and the exact commands to read each result. Scratch is in
  `S/viewer_c15/` and `S/viewer_c16/`.
* **Facts so far:**
  * Split vs in-process cost is within noise on batch duels (+3% / -5%).
  * With the probe fix, e2e frame counts match (47/47, 39/39, 29/29).
* **Open differences:**
  * **s11 (frame 27):** the split shows the human a stale public view of B: lands that died mid-turn are still on the
    battlefield. It is a display bug, not a leak. The fix is in the WIP commit (`RemotePeer::Remirror`), not built yet.
  * **s21 and the split unit test at seed 12:** B plays differently by route. The leading hypothesis (unproven):
    in-process, B's models of the human / X are COPIES OF THE LIVE ENGINE on the real state, determinised. The split
    uses a fresh engine on the public import. A live engine copy may carry private information (kept hand, bottomed
    cards, caches).
    * If that's proven, the in-process route is the one reading what it should not. Per the USER rulings, the fix
      gives in-process the split's model.
    * That moves engine-only in-process duel play, so it needs the duel smoke / set3 identity re-baselined, and the
      USER told.
    * The diagnostic arms are queued: `S/viewer_c16/b1.DONE`, `S/viewer_c16/eedattr/DONE`.
  * **EE parity gap, Burn e083_g14 R4:** same class. Both routes take the same decision and the game is identical, but
    the window's model of X differs inside the probe.
* **Fidelity gap found (not fixed):** the viewer runs the human side at `--depth 0`, and B's forecasts and windows
  then model the human at depth 0 too. In a batch duel B models EE at EE's play setting (d5 b20). This conflicts
  with the USER's "act the same as normal play", so it is owed work, not a question.
  * Fix direction: B's model of side A gets EE's play settings, while the human's own engine stays at depth 0.
  * Careful: depth > 0 on the human's engine would let bottoming rollouts reach the choosers.
* **The 59 s wait** (one decision in s21, 23 s split): B's whole turn 2 at Cyclone's d6 b20 with K = 4 (the base solve
  plus 3 joint samples), on one core of a loaded box. It is expected at K = 4: about 2-3x K = 1. If live play feels
  too slow, the USER decides (K, or the opponent's budget in the viewer).
* **Remaining, in order:**
  1. Build and test the Remirror fix; s11 must PASS.
  2. Read the attribution arms, and fix the in-process model leak if confirmed.
  3. The unit failure.
  4. Remove the TEMP DIAG code.
  5. Zero `[duel-split] GAP` lines.
  6. Flip `kDuelViewerSplitDefault` (src/main.cpp) to true on POSIX; Windows stays in-process.
  7. The depth-0 model fix.
  8. Rebase onto control-mode; the two hotfix commits drop out.
  9. Landing gates.

### 4.5 S0 census of the stack plan

* **Branch:** `wip/duel-s0` (pushed, `28b103f8b`), worktree `.claude/worktrees/duel-s0`.
* **Handoff note:** `logs/duel/duel-s0-handoff.md`; read its "UPDATE 2026-12-14" section.
* **Plan:** `docs/design/duel-stack-priority.md`, section 4, row S0.
* **What it is:** a duel-only count of the priority points that would open, per kind (upkeep, combat steps, cast,
  triggers, activations, foreign triggers), and whether the holder could act there. It does no search and is off
  unless `MTG_DUEL_CENSUS=1`.
  * Card traits are classified from cards.json `parameters` first, with oracle text as the fallback; a unit test
    pins that no play path reads them.
  * The dead `DecisionProvider::DuelWindow` interface is deleted.
* **Gates so far:** build ok; units 4694/4694; I 23/23 identical.
* **Running:** `S/s0/chain.sh` runs the D gate and the census on 63 set3 duels (3 per deck). Marker
  `S/s0/ALL.DONE`, summary `S/s0/RESULT.txt`.
* **Then:**
  1. Run `python3 S/s0/tools/census_report.py S/s0/cen/batch.err`.
  2. Write the measured tables into sections 1.6 and 3.9 of `docs/design/duel-stack-priority.md`, replacing the
     projection.
  3. Report the "mixed turns" result. The hypothesis: the non-active side's resources barely change during a turn,
     so if it can act at one point it can act at all of them. In that case folding empty menus saves little, and
     S1/S2 cost more than section 3.9 projects.
  4. Land on `feature/control-mode` after review: logging only, and D must be byte-identical.

## 5. Next work, not started

* **K-convergence probe (big job; start when the K A/B frees the box):** re-solve a sample of real NC decision points
  at K = 4, 8, 16 and 32. Count how often the K = 4 and K = 8 choice differs from the K = 32 choice, per deck and per
  decision kind. This answers the USER's "not sampling enough" concern directly; the win-rate A/B cannot.
* **M1 menus on existing windows** (stack plan section 4; provider lane, no engine change):
  * Cyclone's EOT cycling;
  * EE's Wave at beginning of combat against Emrakul / Kalonian;
  * EE's Force at AfterCast against Aria;
  * Unexpectedly Absent / Steelbane / Skyclave via Vial;
  * Ice-Fang flash, Skred, Sink's permanent mode, Call of the Wild at EOT;
  * draw-go.

  Each moves play, so each needs a per-deck paired A/B with every moved game traced.
* **The opponent modelling EE's defence** (USER: yes).
* **EE-defence gaps:**
  * the ETB-trigger Wave save;
  * activated-ability removal windows;
  * Natural Order puts.
* **Card bugs:** Utvara Hellkite and Drogskol Captain.
* **The stack plan's Q1-Q4 are open USER questions with stated defaults.** Work proceeds on the defaults: no S7 yet;
  MTGO-style stops; the whitelist for foreign triggers; keep the own-object fold.

## 6. To tell the USER

* Done: set3 is ready to view. The live viewer was rebuilt at K = 4, **but live duels are on hold until the hotfix
  (4.2) lands.**
* The viewer's opponent currently models the human at depth 0 (4.4); a fix is owed.
* The opponent's turn can take 20-60 s of one core at K = 4 in live play (4.4); if that's too slow, it's the USER's
  call.
* At the K A/B's DONE: the per-deck report and the 4 vs 8 question (4.1).
* The S0 census numbers, when in (4.5).

## 7. Codex checkpoint (2026-12-14 02:55 UTC)

* **Viewer hotfix landed** on `feature/control-mode`: `cf574fbe4` (mulligan termination/default) and
  `713c1273f` (detach human choosers from probes/bottom default), pushed. The gates passed: 4,689/4,689 unit tests,
  23/23 goldfish/control `.wins` identical, 21/21 duel `.wins` and `[duel]` fields identical to set3.
  The gated hotfix binary and primary HEAD have the same `src` tree (`364106f497a28bb443f2ee04217743c7bfcb7253`)
  and cards.json. I installed that byte-identical binary atomically at `build/Release/mtg` while the primary `./build.sh`
  waits in the small-job lane (`build/scratch/duel/hotfix/primary_build.sh`; marker `primary_build.DONE`). A fresh
  `python3 scripts/check_references_safe.py` passed across 99 checkouts before restart. The primary viewer restarted at
  port 8080, node PID 333645, backup path `/home/vscode/.claude/mdt-reference-backups`; HTTP `/` returned 200 and
  `build/Release/mtg` still matched the gated binary. **Live duels may resume.** CI run 49200145668 is watched by
  `build/scratch/duel/hotfix/ci_watch.sh` (`ci_watch.DONE`), still running at this checkpoint.
* **Telepathy landing is NOT ready.** The corrected `x2` gate passed 23/23 identity and 21/21 non-Telepathy duel smoke.
  Four split runs reported zero channel gaps, but parity is **3/4**: `PAR__merfolk__e001_g02` differs. The first
  divergence is in round 5: in-process EE takes its own end-step Wave/Opalescence sweep, the split skips it. Earlier
  `[duel-dev]` summary lines match through EE round 5; B's forecast differs after the skipped sweep. The agreement
  run is queued by `build/scratch/duel/tpland2/chain2.sh` and will use the prebuilt `bin2/mtg`.
  I added **temporary, uncommitted** `[tp-sweep-diag]` logging in the Telepathy worktree's `src/duel/DuelRunner.cpp` and
  `src/duel/DuelSplit.inc` at the own-end gate. `build/scratch/duel/tpland2/tpdiag.sh` is queued in the small-job lane:
  it builds that worktree, then replays just the two Merfolk arms in `m/tpdiag.json`; results `tpdiag/build.DONE`,
  `tpdiag/DONE`, `tpdiag/batch.err`. Read the `[tp-sweep-diag]` lines to identify which guard or missing combo skips the
  split sweep. Remove this TEMP DIAG code before landing Telepathy. A full `--game-trace-dir` replay of this pair may be
  useful if the gate log is insufficient.
* **Viewer c16**: `viewer_c16/eedattr/DONE` completed. The Burn e083_g14 round-4 FoV scorer stayed at the split value
  (`.../1`) in all four peer arms: base, live X AI, real hidden zones, both. Thus that probe did not explain the
  in-process value (`.../-2`). `viewer_c16/b1.sh` built `mtg-test_diag` but its seed-12 unit diagnostic is queued in
  the lane (`b1.DONE` pending). Preserve the WIP Remirror change; its e2e gate is still owed.
  Separate WIP commit `5322ac068` (pushed on `wip/duel-viewer-c15`) adds `SideConfig` model depth/budget, so the human's
  real engine remains at viewer depth 0 while B's forecast copies use the human deck's shipped play settings. It is
  **unbuilt and unverified** at this checkpoint. `viewer_c16/model_build.sh` is queued (`model_build.DONE`), then
  `viewer_c16/model_s11.sh` runs an s11 in-process/split e2e with that binary (`model_s11/ALL.DONE`). If s11 differs,
  distinguish the Remirror display fix from the newly different forecast settings before changing either.
* **Additional Telepathy diagnostic queued:** `tpland2/tpdiag_peer.sh` waits for `tpdiag/DONE`, then runs the failing
  Merfolk pair by in-process, split, and peer emulation (`fc_diag=16`) with full replay traces. Marker
  `tpland2/tpdiag_peer/DONE`; its `batch.err` and `traces/` can attribute an imported state difference if the sweep-gate
  log is not enough. This uses the temp diagnostic binary, not the release candidate.
* **K A/B** remains the one big job under BOX.lock, `nckK/chain2.sh` PID 4113170; at this checkpoint K8 967/1199,
  K4 260/1199, K1 0. On the 260 matched K8/K4 pairs: EE wins 101/103, flips +20/-22, diff -0.8 pp (se 2.5),
  K8 CPU 2.10x K4. Keep 4 vs 8 open for the USER after the full report and K-convergence probe.
* **S0** census `s0/chain.sh` is running in the lane, 2/63 duel `.wins` at this checkpoint. Wait for `s0/ALL.DONE`,
  report the census, write its measured tables to `duel-stack-priority.md`, then land only if its identity gates pass.

## 8. Codex continuation (2026-12-14 03:31 UTC)

* The goal for the remaining 1v1 work is active. The primary viewer remains live at port 8080. A full reference safety
  scan passed across 99 checkouts/worktrees at 03:27 UTC.
* The primary `./build.sh` had rebuilt `mtg` from the landed hotfix source and was spending the lane on `mtg-test` objects
  (57/154 after 46 minutes). I stopped that agent-owned build at 03:28 UTC to free two lane slots for the Telepathy
  parity diagnostic; `hotfix/primary_build.STOPPED` records it. The already built primary `mtg --version` reports commit
  `713c1273f`, `src_tree=364106f497a28bb443f2ee04217743c7bfcb7253`, matching the gated hotfix source. Its binary
  hash differs from the worktree binary because the build provenance commit is different. Resume the primary test-target
  build from its objects later if needed; do not treat the interrupted full build as a passed gate.
* The viewer c16 seed-12 unit diagnostic completed with the known failure (`viewer_c16/b1.DONE`, `u12.log`, rc=1):
  in-process and split questions/public zones match, but B's forecast differs from round 1. I queued
  `viewer_c16/attr_lane.sh` (PID 352206) to run the attribution unit at NC off and NC on; outputs
  `viewer_c16/attr.log`, `attr_nc.log`, `attr.RESULT`, `attr.DONE`. It waits in the lane behind existing jobs.
* `tpland2/tpdiag.sh` entered the lane after the primary build stopped and is compiling the temporary diagnostic
  `DuelRunner.cpp` now. Its `tpdiag/build.DONE`, `tpdiag/DONE`, then `tpdiag_peer/DONE` give the next parity evidence.
  The agreement run and viewer model build remain queued. The S0 census and K A/B are live; at 03:31 UTC K8 was
  998/1199, K4 260/1199, K1 0. Windows CI run 49200145668 was still in progress at 03:30 UTC.

## 9. Codex continuation (2026-12-14 03:43 UTC)

* **Viewer attribution resolved the seed-12 NC-off route difference.** `viewer_c16/attr.log` shows: inproc and direct
  peer have B digest `549429107110231898`, while split and peer with the public forecast import have
  `10991248347550565232`. A copied live AI engine still gives the split value; replacing the public import's hidden
  hand/library with the human's real hidden zones gives the inproc value. Thus inproc's forecast read the human's hidden
  zones, which violates the USER's visibility rule. The NC-on attribution arm is deferred; `viewer_c16/attr.RESULT` has
  `mode=off rc=0`, and `resume_attr_nc.sh` waits for the model build before running it.
* WIP viewer commit `d82a7eae8` (pushed on `wip/duel-viewer-c15`) makes inproc's development forecast use the exact
  public export/import path that split uses. It also records the initial card-number universe in RunDuel so the import
  can account for cards in no zone. This is **not compiled or gated yet**; the model build will compile it. It will move
  engine-only inproc duel play, so the set3 duel smoke is an expected rebaseline, not an identity gate. Goldfish/control
  identity and split/inproc parity remain required.
* `tpland2/tpdiag/build.DONE` passed. The temporary diagnostic batch is live at PID 353979; inproc round 5 has both
  Parallax Wave and Opalescence (`engine=1`) and takes the sweep. The split arm began at 03:42 UTC. The old 36-game
  agreement batch was interrupted after admission (`tpland2/ag/DONE` says rc=143) to prioritize the two-game parity
  replay; it can resume from its existing outputs after the parity cause is fixed.
* The viewer model build was dequeued before admission, then `viewer_c16/resume_model_after_tpdiag.sh` (PID 353549)
  was launched. It waits for `tpland2/tpdiag_peer/DONE` or `STOPPED` and then runs `model_build.sh`; `model_s11.sh`
  already waits for `model_build.DONE`. The NC-on attribution run waits for that build too.

## 10. Codex continuation (2026-12-14 03:52 UTC)

* **Telepathy parity: the missed sweep is downstream of an unpayable Hexcatcher tax in split.** The completed
  `tpland2/tpdiag` replay (`DONE` rc=0) shows inproc EE has Wave + Opalescence at its round-5 own end step, whereas
  split EE has Wave + Sterling Grove. Both have the same `[nc-k]` round-5 root summary. Inproc's B response to EE's
  Opalescence says `answered by pay {1}`; split's lacks that answer, so Opalescence is countered and EE plays Grove.
  The split's `ScratchX` imports the active state and applies `AllScalarsOf`, but `PatchPut/PatchGet` silently omitted
  `ManaPool` (a non-scalar type). Thus the scratch lost `floating_mana`; `CanPayGenericActive` reads the available pool
  and may decline the `{1}` answer. This is a concrete code defect and the leading causal explanation; the fixed replay
  is still required to prove it resolves this pair.
* WIP Telepathy commit `38ee8b538` (pushed on `wip/duel-telepathy-land2`) adds `ManaPool` to the raw, trivially
  copyable wire patch and extends the window-patch unit to cover the three floating-mana reserves. The temporary
  `[tp-sweep-diag]` source edits were removed before the commit. The old `tpland2/tpdiag_peer` run is now live with
  the diagnostic binary and full traces; it does not use the new fix.
* `tpland2/candidate_then_model.sh` (PID 362602) waits for `tpdiag_peer/DONE` or `STOPPED`, then builds the fixed
  Telepathy branch, runs the focused window-patch unit and failing inproc/split pair, and compares `.wins`, `[duel]`
  fields and split gaps (`tpland2/candidate/{build.DONE,unit.DONE,batch.DONE,DONE,result.txt}`). It then resumes the
  viewer model build. The earlier `viewer_c16/resume_model_after_tpdiag.sh` waiter was stopped before launch to avoid
  two model builds. `viewer_c16/model_s11.sh` and `resume_attr_nc.sh` still wait for `model_build.DONE`.
* A full 99-worktree reference safety scan passed at ~03:49 UTC. The hotfix Windows CI was still in progress then.

## 11. Codex continuation (2026-12-14 04:06 UTC)

* The old Telepathy peer diagnostic completed the inproc and split games and wrote their `.wins` and traces. I
  interrupted its optional third `peer_fcdiag` arm after it began, so `tpland2/tpdiag_peer/DONE` is rc=143; the two
  needed route traces are complete. The inproc replay's round-5 Hexcatcher window shows **all five EE lands tapped**
  while EE pays `{1}`, direct evidence that its floating mana mattered. The split replay still does not pay and loses
  Opalescence. The fixed `tpland2/candidate.sh` entered the lane at 04:05 UTC and is building; its focused unit and
  parity pair follow automatically, then the viewer model build.
* The S0 census report script in `build/scratch/duel/s0/tools/census_report.py` mislabeled every row as opponent-active:
  census logs say `active=A/B`, while the script looked for the deck name in that field. I changed it to `act == "A"`
  (the manifest puts EE in A). At 14/63 duels, the corrected provisional report has 153 turns, 53 holder-positive,
  0 mixed. **Do not write the final tables from this partial sample**; wait for `s0/ALL.DONE` and rerun the fixed script.
* The K A/B was still live at 04:00 UTC: K8 1017/1199, K4 260/1199, K1 0. The hotfix Windows CI run 49200145668
  was still in progress.

## 12. Codex continuation (2026-12-14 04:24 UTC)

* **Telepathy focused parity now passes.** The candidate binary from WIP commit `38ee8b538` passed the window-patch
  unit and replayed `PAR__merfolk__e001_g02` through both routes. Both now answer Vodalian Hexcatcher's tax with
  `pay {1}` at round 5 and finish with the same `.wins`, winner A at round 6, life 9/0, A/B digests, 13 messages,
  4 blocks, and zero split gaps. `build/scratch/duel/tpland2/candidate/{DONE,result.txt}` record rc=0 and the fields.
* The full Telepathy gate is queued in `build/scratch/duel/tpland2/candidate/full_gate.sh` (PID 371438): after the
  viewer model build, run all units; 23 goldfish/control identities and 21 non-Telepathy smoke duels against set3;
  four K4 split parity pairs with `.wins`, result fields, forecast-line equality and zero gaps; then a fresh K4
  TP/NO 36-game agreement batch and report. Markers are `full_units.DONE`, `full/DONE`, `full_compare.DONE`,
  `ag/DONE`, `ag/report.DONE`, and `full.ALL.DONE`; failures write `full.STOPPED`. The full gate is not yet passed.
* The viewer model build began at 04:21 UTC (`viewer_c16/model_build.sh`, PID 373880), after the focused Telepathy
  replay. It compiles commits through `d82a7eae8`; `model_s11.sh` and NC-on attribution wait for its marker.
* `build/scratch/duel/nckK/final_report.py` is prepared and syntax-checked. It reads resumed A/B logs and reports
  K8/K4, K4/K1 and K8/K1 paired outcomes, deck flips, paired standard errors, CPU ratios, and the cost tail. On the
  260 pairs currently complete for K8/K4, it reproduces EE wins 101 vs 103, 20 to EE / 22 to opponent, -0.8 pp
  (paired se 2.5 pp), CPU ratio 2.10. K1 has not started.

## 13. Codex continuation (2026-12-14 04:50 UTC)

* The Telepathy candidate passed the **full unit suite: 4693/4693 cases and 3,733,950/3,733,950 assertions**.
  `candidate/full_units.DONE` says rc=0. The 52-game identity/smoke/parity batch is running from
  `candidate/resume_full.sh` (PID 379367; current engine PID 381488). I briefly terminated its first attempt after
  admission to let the short viewer checks finish; it wrote `candidate/full.PAUSED` with the historical rc=143, and the
  new script restarted with `--resume` after those checks. The active run writes `candidate/full/DONE` when complete,
  followed by `full_compare.DONE`, the K4 agreement batch and report. Do not read `full.PAUSED` as a current failure.
* Viewer WIP build through `d82a7eae8` passed. Its old diagnostic binary's seed-12 attribution confirms: with NC
  **off**, the in-process forecast's real hidden hand/library caused the route difference (replacing only those zones in
  the peer reproduced the in-process outcome; a live engine copy did not). With NC **on**, all nine attribution arms
  matched. On the new public-import binary, the focused seed-12 in-process/split unit passes even with NC off
  (`model_seed12.DONE` rc=0, 18/18 assertions).
* The new viewer binary's seed-11 EE-vs-Giants end-to-end replay **passes all 47/47 frames**, picks, result and duel
  trace (`viewer_c16/model_s11/result.txt`). This covers the stale public mirror's own-end sweep frame. The split route
  took **529.2 s engine wait vs 86.1 s in-process**, mostly at frame 1 (330.2 vs 22.5 s), frame 7 (70.3 vs 11.1),
  and frame 17 (69.2 vs 12.5). The extra cost is a material open viewer issue before the POSIX default is flipped;
  root cause not yet established. Both routes produced identical play despite the cost.
* The prior hotfix Windows CI run `49200145668` completed successfully. At 04:50 UTC the S0 census had 24/63 duels;
  on the first 20 the `.wins` and `[duel]` fields matched set3, with 40 census lines and zero mixed turns so far.
  The K A/B had K8 1047/1199, K4 260/1199, K1 0.

## 14. Codex continuation (2026-12-14 05:10 UTC)

* K convergence has an isolated WIP implementation at `wip/duel-kprobe` commit `28b74d248`, pushed. With
  `MTG_DUEL_K_PROBE_TURN=N`, both duel routes use shipped K4 before and after local turn N; the selected turn uses
  the manifest's side-specific K, with 32 allowed only in this diagnostic. The first main-phase NC choice on that turn
  writes `[nc-k-probe]` with game seed, turn, K, the blind-search sample key, and the chosen canonical `RootKey`. Normal
  runs retain the K16 cap and ordinary behavior. The worktree build is queued behind the occupied two-slot lane at
  `build/scratch/duel/kprobe/build.log`; inspect `build.DONE` for its final result before using the binary.
* Scratch probe scripts `build/scratch/duel/kprobe/{make_probe.py,probe_report.py}` prepare four matched arms per
  opponent deck from completed K8 duel seeds and compare choices to K32 by deck and decision kind. The manifest
  keeps opponent main-phase K4 and both sides' window K4, so only EE's K changes at the selected turn. At 05:10 UTC
  18/20 decks had a completed K8 game long enough for the T3 probe; regenerate manifests when K8 is done. The first
  batch should validate equal sample keys across arms and calibrate K32 cost before scaling. These scripts are scratch
  artifacts, not adopted simulator behavior. The first probe measures main-phase roots; window and other decision
  kinds need their own follow-up before reporting general K convergence.
* Viewer follow-up `build/scratch/duel/viewer_c16/model_more.sh` is queued for s21 and s31 in-process/split e2e
  replays with active choice frames. Inspect `model_more/{s21,s31}.result.txt` and `ALL.DONE`; a comparison script's
  exit status alone does not establish parity. The split cost observed in s11 remains unexplained; no POSIX default
  switch yet.
* Telepathy full gate remained active at 3/52 batch games, with all 4693 unit cases already green. S0 census was
  27/63 games; its partial report had 54 side rows and zero mixed turns, not yet a final conclusion. K A/B was K8
  1056/1199, K4 260/1199, K1 0; on the first 260 matched games EE had 101 K8 wins vs 103 K4 wins, with 20 flips to
  EE and 22 to the opponent. No final K choice has been made.

## 15. Codex continuation (2026-12-14 05:23 UTC)

* The first M1 menu is implemented on pushed `wip/duel-m1-boc` commit `50c46efaa`: EE offers a searched Parallax Wave
  exile at the existing BeginCombat window against Emrakul, the Aeons Torn and Kalonian Hydra, before their attack
  triggers. It checks the projected Wave and target legality, offers each live Wave, and keeps pass available. Focused
  units cover both targets, the linked exile and fading payment, and the changed window mask. Its `mtg`/`mtg-test`
  build is queued at `build/scratch/duel/m1boc/build.log`; it has not passed compilation or A/B gates yet. Required
  later: units, 23/23 goldfish/control identity, and paired Cyclone/Hydras duels with every moved game traced.
* The scratch K probe generator now prefers completed K4 games, so a matched replay's turns before the selected one
  reproduce an observed K4 history. The report takes the **first** main-phase root on the target turn; later roots
  may already diverge after the first action. It natural-sorts resumed stderr logs and requires one common
  blind-search sample key across K4/8/16/32 before counting a comparison. Scripts syntax-check; no probe game has
  run. They currently prepare 18/20 opponent decks from completed seeds; regenerate once K4 finishes.
* At 05:23 UTC Telepathy's full batch had 5/52 complete, S0 census 30/63, K A/B K8 1067/1199, K4 260/1199, K1 0.
  All three engine processes remain live. The K probe build, viewer s21/s31 replay, and M1 build wait in that order
  for small-job lane capacity. The earlier reference safety scan passed across 100 worktrees; run it again after this
  new worktree before session close.

## 16. Codex continuation (2026-12-14 05:34 UTC)

* The K probe's scratch runner is now `build/scratch/duel/kprobe/run_probe.py`. Each arm is a separate one-game batch
  at K4/8/16/32, with both sides K4 before target T3, the opponent's K and both window Ks fixed at 4. The runner
  streams stderr, records the **first** `[nc-k-probe]` for EE's seed/T3/K, then intentionally terminates that process:
  the rest of the duel is irrelevant to a choice comparison. It writes `runs/<deck>/P<K>/PROBED` with the choice and
  wall time; these intentional stops do **not** produce `.wins` or assert an outcome. `probe_report.py` reads those
  arm logs, requires a common sample key, and counts disagreements with K32 per deck and choice kind. Both scripts
  syntax-check. `pilot.sh` (PID 404373) waits for the K probe build and then queues one small-lane pilot on Anti-Lifegain;
  inspect `pilot.DONE`, `pilot.STOPPED`, `pilot.log`, and `pilot.report.txt`. If it succeeds, calibrate K32 cost and widen
  the state sample, including decision kinds the first T3 sample misses.
* No gate completed in this interval. At 05:34 UTC Telepathy had 8/52 complete, S0 census 32/63, K A/B K8 1072/1199,
  K4 260/1199, K1 0. The three engine PIDs and the three queued lane jobs remained live. The required reference
  safety scan passed after the M1 worktree was added: 101 checkouts/worktrees, all untracked/modified references safe.

## 17. Codex continuation (2026-12-14 05:41 UTC)

* The S0 census produced its **first mixed turn** in the 33rd completed duel:
  `B9__dragons__e132_g08n`, EE active / Dragons holding, `mixed=1` over seven EE turns. The 33/63 completed census
  duels are 33/33 identical to set3 in `.wins` and all `[duel]` fields; there are 66 census rows, and the 23/23
  goldfish/control identity gate remains green (`s0/tools/gates.py`). Across those 33 duels the partial census has
  386 active turns, 133 with a holder-positive precheck, and 1 mixed turn. This disproves the provisional zero-mixed
  hypothesis: a whole-turn fold would be unsound in at least this game. The exact within-turn cause is not established
  by the aggregate census log; retain the per-point precheck. Wait for 63/63 before publishing final rates or landing.
* Telepathy candidate's first 10 completed non-Telepathy duel `.wins` files match their set3 counterparts byte for
  byte. Its full batch remains live; the 23 identity jobs, four parity pairs and agreement batch are still ahead.

## 18. Codex continuation (2026-12-14 05:55 UTC)

* Viewer WIP `wip/duel-viewer-c15` now has pushed commit `41a05ec71`: default-off
  `MTG_DUEL_VIEWER_CPU=1` prints each route's A/B helper CPU, search units, fresh/live/skip costs, development,
  setup and block costs after a human duel. This is print-only diagnosis for the seed-11 split slowdown; it does not
  change the duel result or viewer frame. `viewer_c16/cpu_build.sh` is queued for a one-target `mtg` build, and
  `cpu_s11.sh` waits for it before running matched in-process/split Giants replays with the flag. Inspect
  `viewer_c16/cpu_build.DONE`, `cpu_s11/{inproc,split}/stderr.txt`, `cpu_s11/result.txt` and `cpu_s11/ALL.DONE`.
  The s21/s31 viewer replay remains ahead in the small-lane queue. Do not flip the POSIX split default from this
  diagnostic alone.
* At 05:55 UTC Telepathy's full batch had 12/52 `.wins`, S0 had 34/63, and K A/B had K8 1086/1199, K4 260/1199,
  K1 0. No final gate had completed. K probe, viewer s21/s31, M1, and the new viewer CPU build remain queued in that
  order behind the two running two-slot batches. The reference scan is running again for the session close.

## 19. Codex continuation (2026-12-14 06:04 UTC)

* M1 now has a queued post-build gate at `build/scratch/duel/m1boc/gate.sh` (PID 423137). It waits for `build.DONE`,
  runs the full unit suite, compares 23 goldfish/control jobs against the set3 baseline, then replays all ten existing
  matched Cyclone/Hydras set3 games at K4 with new traces. `m1boc/compare.py` requires all jobs, reports every `.wins`
  and `[duel]` move, and requires baseline and new duel traces for each moved game. Inspect `units.DONE`, `id/DONE`,
  `focus/DONE`, `compare.DONE`, `result.txt`, `ALL.DONE` or `STOPPED`; a build marker alone is insufficient. The manifest
  is `m1boc/m/focus.json`, generated by `make_focus.py`. Baseline trace `B9__hydras__e116_g07` has a Parallax Wave on
  EE's battlefield before the Hydra attack that doubles its counters from 8 to 16, so the focus set includes at least
  one relevant old-play position. M1 WIP comment-only commit `fd05cd7f6` was pushed after the code commit.
* At 35/63 S0 games, the 23/23 identity jobs and all 35 completed duel `.wins` and `[duel]` fields still match set3;
  the census has 70 side rows, 417 active turns, 145 holder-positive turns and the same one mixed turn. These are
  partial figures; use the 63-game report for the design's final cost table. Telepathy's full gate remains live.

## 20. Codex continuation (2026-12-14 06:12 UTC)

* Fixed a K-probe **sample-selection error before any probe ran**. `kprobe/make_probe.py` had treated the second
  `.wins` field as duel duration; it is EE's win turn, with `-1` for every loss, so the sample excluded losses.
  It now requires a completed `.wins` plus a matching `[duel]` log with actual `round >= 4`; the probe runner still
  requires an observed T3 choice, since duration alone cannot prove that the chosen side acted. Regenerated the
  manifests: 19/20 decks have a candidate;
  Snow is the missing deck because its K8 games have not completed. Five selected seeds have completed K4 games
  (two losses, three wins); fourteen are temporary K8 fallbacks. Regenerate after K4 and Snow finish, and do not
  treat these first 19 as a representative convergence sample.
* `kprobe/run_probe.py` now writes the exact manifest job into `PROBED` and rejects a stale marker for another job;
  `probe_report.py` checks it too. The report now exits nonzero if any started deck is incomplete, has mismatched
  sample keys, or has stale markers; `--require-all` also requires every manifest deck. Scripts compile under
  `py_compile`; the empty pre-pilot report correctly exits 1. The queued pilot (PID 404373) is still waiting for
  the K-probe build, and no `PROBED` marker existed when the manifests were regenerated. The running `pilot.sh` was
  not edited; its `pilot.DONE` records only the arm runner's return code, so inspect `pilot.report.txt` itself.
* S0 reached 37/63 games: 23/23 identity and 37/37 duel `.wins`/`[duel]` fields match set3; the partial census has
  442 active turns, 159 holder-positive, and one mixed. Telepathy remains at 12/52 full-batch games. No code branch
  is ready to land from these partial gates.

## 21. Codex continuation (2026-12-14 06:21 UTC)

* The first S0 mixed turn has a likely concrete explanation in the existing set3 replay for
  `B9__dragons__e132_g08n`. On EE's round 7 the Dragons board begins with an untapped Mind Stone and two untapped
  Mountains. EE's Force of Vigor removes Mind Stone and Urza's Incubator before EE casts Enchanted Evening, so the
  holder's payable Mind Stone draw ability can change from present to absent within that turn. The S0 census records
  only aggregate point counts, so this is an inference from the replay and precheck code, not a per-event census log.
  The per-point fold remains necessary even if this precise attribution is revised.
* The cheap S0 precheck is a candidate test, not an exact legal menu: `AvailableManaPool(g)` includes a
  tap-ability permanent itself when checking whether its separate `{T}` ability's mana cost is payable. For example,
  Mind Stone alone can make its `{1}, {T}, sacrifice: draw` ability look payable although it cannot supply its own
  mana and tap again for that ability. Its oracle-trait classification can also miss legal actions. Report the final
  `holder may act` figures as precheck-positive rates, not exact legal-action rates or a formal bound, when replacing
  section 3.9's cost projection; the completed duel identity gates still verify logging did not alter play. A future
  S1 precheck should use `AvailableManaPool(g, &host)` for such tap-cost abilities.

## 22. Codex continuation (2026-12-14 06:24 UTC)

* Corrected the scratch K-probe report's decision-kind label before the pilot: `TurnSolver::Action::Kind` 0/1 are
  casts, while kind 4 is an explicit land play. `kprobe/probe_report.py` now labels land-only roots as `land`,
  cast roots (including a land plus cast) as `spell`, other actions as `other`, and combinations as `mixed`. Seven
  synthetic RootKey cases and `py_compile` pass. No probe arm had started, so no measured report was relabeled after
  the fact. The K-probe build and pilot remain queued while the two running two-slot batches occupy the small-job
  lane.
* At 06:24 UTC S0 was 39/63 with 39/39 completed duel identities, Telepathy had 17/52 completed smoke games with
  17/17 `.wins` byte-identical to set3, and K A/B had K8 1100/1199, K4 260/1199, K1 0. These are live partial counts;
  none closes its full gate.

## 23. Codex continuation (2026-12-14 06:45 UTC)

* Removed the c16-only human attribution test and environment hooks from `test_duel_human.cpp` on
  `wip/duel-viewer-c15`, pushed as `1c4b317bf`. The ordinary split human parity test and viewer behavior remain.
  The primary/viewer merge still has one test-file conflict because both branches appended tests nearby; resolve it
  when landing. The Telepathy/viewer merge has conflicts only in `DuelChannel.h` and `DuelSplit.inc`.
* New pushed `wip/duel-tpviewer-int` at `e3ed49978` is a **non-landing integration branch** based on Telepathy
  `38ee8b538` with the viewer branch squashed in. It preserves both `CarryProjectedLibrary` and Telepathy's hand
  reveal helpers, both `start_perms` and `human` in side serialization, and the split's `export` and `mirror` routes.
  The human mirror asks B to export its hand when A's current board reveals it, including at the initial bind before
  B has A's projection. Its display-only import enables public-card knowledge on the driver thread, where the duel
  side's thread-local settings are absent. A focused unit compares the bound B hand against the in-process route with
  A starting with Telepathy. `git diff --check` passes; compilation and the new unit are **queued, not yet passed**.
  Build queue: `build/scratch/duel/tpviewer_int/build.sh`, PID 449087, then inspect `build.DONE` and `build.log`.
  Do not land this branch before Telepathy's full gate and the viewer parity/performance gates; the POSIX viewer split
  default is still off.
* At 06:43 UTC S0 had 42/63 completed census duels, Telepathy 23/52 full jobs, and K A/B K8 1108/1199,
  K4 260/1199, K1 0. The K-probe build, viewer s21/s31 replay, M1 build/gate, viewer CPU build, and new integration
  build remain queued behind the two running two-slot batches. The required reference safety scan was started again.

## 24. Codex continuation (2026-12-14 06:56 UTC)

* Corrected `docs/design/duel-stack-priority.md` on primary feature commit `6aee4dd67`: S0's data are
  precheck-positive candidate counts, not legal-menu/search rates; the first mixed turn rules out an entire-turn
  fold. S1 must prove a negative precheck implies an empty menu, or build the menu before folding. Its tap-ability
  mana check should exclude the permanent paying `{T}` (`AvailableManaPool(g, &host)`).
* Strengthened the scratch S0 final reporter `build/scratch/duel/s0/tools/gates.py`: it now requires all 23 identity
  and 63 census jobs, 126 census rows, zero `.wins`/`[duel]` differences, and successful job/unit markers. It exits
  nonzero on any failure. `py_compile` passes; with the live batch at 47/63 it correctly reports FAIL for incomplete
  counts. The running `chain.sh` was not edited; inspect `s0/RESULT.txt` when `ALL.DONE` appears.
* At 06:55 UTC the first two completed Telepathy split parity pairs (Creature Giving and Merfolk) had matching
  `.wins`, and both split runs reported `gaps=0`; Creature Giving also matched all `[duel]` state and message fields.
  The full comparator will enforce all four pairs and forecast lines. S0 was 48/63 with 46/46 checked identities at
  the preceding poll, Telepathy 26/52, and K8 1114/1199 while K4 remained 260/1199. Full gates remain live.
  The session-close reference scan passed for 102 checkouts/worktrees.

## 25. Codex continuation (2026-12-14 07:03 UTC)

* Tightened the scratch S0 `gates.py` further while its running shell chain stayed untouched: require the exact
  63 manifest job names and game indices in `.wins`, `[duel]`, and census output, with exactly one A/B and one B/A
  census row per job. This prevents duplicate rows or a wrong 63-game set from looking complete. Both it and
  `census_report.py` pass `py_compile`; the live partial batch correctly fails on missing jobs, with no malformed or
  changed completed rows. Renamed census report columns to say **precheck positive**, matching the design correction.
* Telepathy's full batch reached 40/52: all 21 non-Telepathy duel `.wins` match the baseline; 3/4 split parity
  pairs and 12/23 identity jobs were complete at 07:01. The full comparator remains red only because the fourth
  split pair and the remaining identity jobs are unfinished. The Telepathy and S0 engine PIDs are live; neither
  gate has a completion marker. S0 reached 51/63 and the reference safety scan passed again for 102 checkouts.

## 26. Codex continuation (2026-12-14 07:12 UTC)

* **Telepathy's full units and 52-job comparison pass.** `candidate/full_units.DONE=rc=0` reports 4693/4693 tests
  and 3,733,950 assertions. `candidate/full/DONE=rc=0` and `full_compare.DONE=rc=0`; rerunning
  `candidate/full_compare.py` gives 23/23 goldfish/control identity, 21/21 non-Telepathy duel smoke byte identity,
  4/4 in-process/split parity pairs with identical `.wins`, `[duel]` fields and forecast lines, and four zero-gap
  split runs. The branch remains clean at `38ee8b538` and merges into current feature without file conflicts.
  **Do not land yet:** the required fresh K4 Telepathy/NO agreement batch and report are still queued in the small
  lane (`candidate/ag/{DONE,report.DONE}`, then `full.ALL.DONE`).
* The K-probe build finally entered the lane at ~07:11 UTC (its `build.log` is compiling 111 targets); S0 census
  still occupies two slots, so the viewer s21/s31 replay and Telepathy agreement wait for the next opening. S0 was
  52/63 at 07:10. The scratch viewer `cmp_e2e.py` now exits nonzero for a parity mismatch and requires nonempty
  frames, result and trace; the known 47-frame s11 pair exits 0 and a known divergent c14 replay exits 1. The
  running viewer replay shell scripts were not edited; manually rerun the comparator on their outputs because those
  scripts do not propagate its exit status.

## 27. Codex continuation (2026-12-14 07:26 UTC)

* Pushed a separate landing candidate, `wip/duel-telepathy-on-feature` at `341cc69cc`, without touching the running
  Telepathy validation checkout or primary viewer. Rebasing all 12 Telepathy commits from base `e6ef20b6d` onto
  current `feature/control-mode` completed without conflicts. `git range-diff` pairs all 12 patches exactly; comparing
  its tree to `git merge-tree --write-tree feature/control-mode wip/duel-telepathy-land2` finds only a one-line trailing
  blank-line trim in `docs/design/duel-nc.md`. The branch is clean and `git diff --check` passes. It is **not ready to
  land until the fresh agreement batch/report passes and the final design section is updated**.
* The S0 branch merges into current feature cleanly, but a later S0 merge after Telepathy has one predictable
  `src/cards/CardDatabase.cpp` conflict: Telepathy registers `revealed_hands` from `parameters`, and S0 adds its
  oracle classifier at file end. Preserve both additions when S0 lands. No S0 source was changed while its census
  runs. At 07:25 S0 remained 53/63, K8 was 1128/1199, and the K-probe build was at 16/111 objects.

## 28. Codex continuation (2026-12-14 07:38 UTC)

* Added a scratch completeness verifier at `build/scratch/duel/tpland2/candidate/verify_ag.py` for the fresh
  Telepathy agreement batch. The existing `duel_agree_report.py` exits successfully even on zero records. The verifier
  requires the exact 36 manifest jobs (18 TP, 18 NO) in nonempty `.wins`, one parity-ok/forced `[duel]` line per job,
  every raw `[agree]` line parsed, probes from every job, and informative probes in both arms. It prints the model and
  oracle sequence counts and disagreement classes, flagging `info:other` / `engine:other` for human review. It passes
  on the earlier 36-job `agreeT3` fixture: 251 TP and 245 NO records; the three TP `info:other` cases match the
  private-library root causes documented in `duel-nc.md` section 7.8.1. A fresh-run invocation correctly fails while
  `candidate/ag/DONE` is absent. Run it after that marker appears:
  `python3 build/scratch/duel/tpland2/candidate/verify_ag.py build/scratch/duel/tpland2/m/agree.json build/scratch/duel/tpland2/candidate/ag .claude/worktrees/duel-telepathy-land/scripts/duel_agree_report.py --require-done`.
* At 07:38 UTC the K-probe build reached 72/111 objects. S0 remained 53/63 census duels, fresh Telepathy agreement
  0/36, K A/B K8 1131/1199 and K4 260/1199; no final gate marker appeared. The active processes and lane waiters are
  still live. Do not infer a final outcome from these partial counts.

## 29. Codex continuation (2026-12-14 07:52 UTC)

* The K-probe build passed (`build/scratch/duel/kprobe/build.DONE=0`); its Anti-Lifegain pilot shell is waiting for a
  one-slot lane admission. The viewer's seed-21 in-process replay completed successfully with 39 frames in 311.9 s;
  its split twin is queued. None of the viewer s21/s31 comparisons has completed yet.
* Static review of the Telepathy/viewer integration branch found a compile break before its queued build began:
  `RemotePeer` gained a fourth `viewer` argument, but its server-side construction still supplied three. Fixed that
  call to pass `nullptr` and pushed `wip/duel-tpviewer-int` at `495a612d3`. The branch is clean and `git diff --check`
  passes. The build has not yet compiled the fix; inspect `build/scratch/duel/tpviewer_int/build.DONE` and `build.log`.
* At 07:52 UTC S0 is 53/63 census duels and the K A/B has K8 1135/1199, K4 260/1199. Both engine PIDs are live,
  and S0's two workers remain busy. The four-slot small-job lane is occupied by S0 (two slots) and the M1 BOC build
  (two slots). The fresh Telepathy agreement, integration build, viewer replay, viewer CPU build and K pilot remain
  queued. The reference safety scan passed after the WIP source push (103 checkouts). No gate should be inferred from
  these partial counts.

## 30. Codex continuation (2026-12-14 08:02 UTC)

* Fixed `scripts/duel_agree_report.py` on `wip/duel-telepathy-land2` at `0d28bd7ec` and cherry-picked it to the
  landing candidate `wip/duel-telepathy-on-feature` at `15bca8b33`. A shared TP/NO batch now selects each arm strictly;
  a missing arm, an empty batch, or a malformed `[agree]` line exits nonzero instead of producing a plausible report.
  `py_compile` passes; the earlier `agreeT3` fixture still reports exactly 251 TP / 245 NO records and its unchanged
  metrics; synthetic empty, missing-NO, and malformed cases all exit nonzero. The scratch 36-job completeness verifier
  still passes on `agreeT3` with the updated parser. This is a report-only change: the fresh binary batch's code and
  full-unit gate are unaffected. The fresh agreement batch has not entered the lane yet.
* `git merge-tree --write-tree feature/control-mode wip/duel-telepathy-on-feature` succeeds without conflicts and the
  landing candidate is clean with `git diff --check` passing. It remains gated on the fresh 36-job agreement batch and
  its reviewed disagreement classes. S0's 54 completed census duels are 54/54 byte-identical `.wins` and 54/54
  identical `[duel]` fields; the final 63-job gate remains open.

## 31. Codex continuation (2026-12-14 08:32 UTC)

* Strengthened the scratch K comparison report at `build/scratch/duel/nckK/final_report.py`. It now checks the exact
  1,199-job manifest set per arm and rejects unexpected or conflicting duplicate `[duel]` rows. The normal invocation
  remains a clearly labelled partial report; `--require-complete` also requires `ab/DONE` and all 3,597 jobs in both
  `[duel]` rows and `.wins`. `py_compile` passes, the partial report runs, and `--require-complete` correctly exits
  nonzero while the batch is unfinished. The first 260 K8/K4 pairs are an incomplete, deck-biased subset; do not use
  them to choose K. The K1 arm has not begun.
* A 20-minute marker/PID watch ended at 08:32 UTC: S0, K A/B, M1 build, Telepathy chain and integration-build shells
  stayed live, with no final gate marker. During the watch S0 advanced from 55 to 57/63 census duels, K8 from 1139 to
  1150/1199, and M1 compiled to 143/518 objects. The small-job lane remains full with S0 and M1; Telepathy's fresh
  agreement and viewer/integration diagnostics are queued. No process was restarted or displaced.

## 32. Codex continuation (2026-12-14 09:28 UTC)

* **WP-S0 landed** on `feature/control-mode` at `4c3324af9`, after its complete gate passed: 4694/4694 units,
  23/23 goldfish/control identity jobs, 63/63 duel `.wins` and `[duel]` fields byte-identical to set3 N, and
  exactly 126 A/B and B/A census rows. `build/scratch/duel/s0/RESULT.txt` and `report.final.md` hold the evidence.
  The 63 duels opened 54.17 points of today's kinds and 37.44 new points per duel; 5/747 turns mixed positive and
  negative holder prechecks. These are candidate-precheck counts, not searched-site predictions. The final tables
  and revised cost discussion are in `docs/design/duel-stack-priority.md` (commit `9fbd6b083`); its status was
  corrected in `e8acded72`. CI run 49251263392 is being watched in the background and was still building at 09:25.
* **Telepathy remains gated on fresh agreement.** The 36-job K4 agreement batch at
  `build/scratch/duel/tpland2/candidate/ag/` has not entered the small-job lane. The 52-job identity/parity gate
  and 4693-unit gate passed earlier (section 26). Landing candidate `wip/duel-telepathy-on-feature` was rebased
  onto S0; its 14-commit range-diff is identical except for placing `revealed_hands` after the new census classifier
  in `CardDatabase.cpp`. The pushed candidate is `cedd125aa`, clean and conflict-free against S0. A combined-tree
  build and units are queued in `build/scratch/duel/tpfeature/`; do not land before both it and the fresh agreement
  verdict. The later docs-only `e8acded72` has not yet been rebased into that WIP branch.
* **Viewer and stack follow-ups:** seed-11 viewer e2e passed 47/47 frames, picks, result, and trace; seed-21 split
  and seed-31 remain queued. The Telepathy+viewer integration build, M1 beginning-of-combat Wave build and gate,
  and S1 Mind Stone self-mana precheck focused build are queued/running. Their markers are respectively
  `build/scratch/duel/tpviewer_int/build.DONE`, `m1boc/{build.DONE,ALL.DONE}`, and
  `s1precheck/{build.DONE,focused.DONE}`. Keep the viewer on the primary checkout; it returned HTTP 200 at 09:22.
* **K:** the A/B big process (PID 4113180) was live at 09:24, with K8 1174/1199, K4 260/1199, K1 0. The
  K-probe binary build passed; its one-deck Anti-Lifegain pilot waits for a lane slot. The first-pass probe
  selects one turn-three decision per deck and checks equal sample keys across K4/8/16/32. It is a calibration,
  not yet a broad convergence estimate: after K4 completes, select more matched real decision points per deck and
  decision kind, then report disagreement with K32 and cost. Do not choose K before the complete A/B report and
  the USER's 4-vs-8 decision.
* The reference safety scan passed for 104 worktrees at 09:23. Primary checkout still has the preexisting unrelated
  modified `test/ref_bench.json` and untracked `o1.txt`, `r1.txt`, `r2.txt`, `r2.txt.err`, and `r8_*.txt`; leave them.

## 33. Codex continuation (2026-12-14 10:05 UTC)

* **Drogskol Captain's hexproof fix is WIP, not landed.** `wip/duel-drogskol` at `4ae9c33e1` models the grant to
  other Spirits as a live static in both the owner's state and a duel projection. The projected Captain gets a
  stripped live twin carrying only the hexproof grant, so removing it mid-turn immediately exposes its fellow
  Spirits. Opposing target predicates, the duel Force target classes, control injection and Incinerator target
  choice use the live check. A focused unit covers one/two Captains, controller targeting, non-Spirits and projected
  removal. JSON syntax and `git diff --check` passed. The Release build, focused unit and full unit suite are queued
  in `build/scratch/duel/drogskol/{build,focused,unit}.DONE`. A further gate waits for these: it checks 23 goldfish/
  control identity jobs and runs the five set3 Spirits duels with traces (`id/DONE`, `spirits/DONE`, `verify.DONE`).
  Do not land before those gates pass and any moved duel is audited.
* **K convergence broad probe is prepared.** `wip/duel-kprobe` at `afd03b107` has `scripts/duel_k_probe_plan.py`,
  `duel_k_probe_many.py` and `duel_k_probe_many_report.py`. The plan samples four distinct K4 decisions per opponent
  deck at turns 2-5 from the *completed* K4 arm, excluding the one-deck pilot. The runner requires a matching PGO
  source stamp and binary/cards hashes, and checks equal sample keys across K4/8/16/32. The strict report checks
  every marker and summarizes disagreement with K32 by deck and decision kind. Syntax and synthetic checks passed;
  the real broad run waits for the pilot and full K4 arm. A partial first-260 plan is deck-biased and rejected.
* At 10:02 the K A/B process was live (K8 1185/1199, K4 260/1199, K1 0); Telepathy's fresh agreement batch had
  2/36 completed jobs; the M1 build reached 372/518. The Telepathy+viewer integration, S1 precheck and viewer replay
  gates remained queued. CI run 49251263392 for S0 was still building at 09:59. None of these partial counts is a
  verdict. The reference safety scan for the new 105th worktree was running at 10:05.

## 34. Codex continuation (2026-12-14 10:17 UTC)

* The 105-worktree reference scan finished successfully. `wip/duel-m1-aria` at `449f222c8` adds an implementation
  note to `duel-stack-priority.md` for the next M1 menu: Force of Vigor must share its card, pitch and mana payment
  ledger with the existing Force windows. An isolated `Option::pay` would leave `RespCtx::fov` stale and could offer the
  same card twice. The note pins two-window, both-payment, countered-Force and double-Remedy tests before an
  Anti-Lifegain A/B. It is a design WIP; no Force code or gate has been started. A new 106-worktree reference scan is
  running.
* The viewer branch already models the human deck at its shipped play depth and budget (commit `5322ac068`); that is
  distinct from the human controller's depth-zero engine. The current model branch's seed-12 human split unit passed
  1/1 and its seed-11 e2e passed 47/47 frames, picks, result and trace. Seed-21 split, seed-31 and a matched CPU replay
  still wait in the small lane. `build/scratch/duel/viewer_c16/verify_routes.py` is a strict post-run verifier for all
  three model replays plus the CPU replay; unlike the running shell scripts it propagates a comparator failure and
  requires the CPU lines. It currently exits nonzero, as the later replays are unfinished.
* The Drogskol scratch verifier now compares only deterministic `[duel]` fields (not runtime fields) and requires
  both old and new traces for every moved Spirits game. `py_compile` passed. Its build and subsequent gates remain
  queued. At 10:16 M1 compiled 435/518 objects, the Telepathy agreement batch had 5/36 `.wins`, and the K run had
  K8 1191/1199, K4 270/1199, K1 0. The actual engine processes are live; partial counts are not verdicts.

## 35. Codex continuation (2026-12-14 10:28 UTC)

* **S0 CI passed:** run 49251263392 completed successfully. The 106-worktree reference scan from section 34 passed
  at about 10:19 UTC. The primary checkout's unrelated `test/ref_bench.json` and text scratch files remain untouched.
* **Utvara Hellkite's attack trigger is WIP, not landed.** `wip/duel-utvara-declare` at `007e18db7` moves the token
  creation out of `ResolveCombatDamage` into both the executor and rollout's declare-attackers paths, before the
  defender's AfterAttackers window. It keeps the separate next-turn firebreathing lethal projection honest. The new
  `test_duel_wp10a.cpp` case exiles Utvara at that window and requires two tokens from Utvara plus Karrthus both
  before and after the exile, with no duplicate at combat damage. `git diff --check` passed; build and focused test
  are queued at `build/scratch/duel/utvara/{build,focused}.DONE`. The dependent `followup.sh` waits for the focused
  gate, then runs all units, the 23-job goldfish/control identity set, and five Dragons duel replays with traces;
  `verify.py` requires complete `.wins` and deterministic `[duel]` rows and saved traces for every moved duel.
  Its markers are `unit.DONE`, `id/DONE`, `dragons/DONE`, and `verify.DONE`. The Python scripts compile, their
  manifest precheck passes, and both shell scripts pass `bash -n`. Do not land until the gates pass and moved games
  are audited. The 107-worktree reference scan passed after this worktree was added.
* **Other gates still pending:** Telepathy's fresh K4 agreement has 7/36 `.wins`; its combined-tree build, the
  Telepathy+viewer integration build, M1 BOC build/gate, S1 precheck, Drogskol build/gate, viewer seed-21/31 and CPU
  replay, and the K-probe pilot remain in the small-job lane. The strict viewer verifier still reports only seed-11
  passed. K A/B is incomplete: at 10:27 K8 had 1192/1199 and K4 276/1199; K1 has not started. The first 276 common
  pairs are deck-biased and cannot decide K. Keep the full exact 1,199-per-arm report and broad K32 convergence
  probe as the decision gates.

## 36. Codex continuation (2026-12-14 10:38 UTC)

* The M1 rank-4 Force design WIP is now `wip/duel-m1-aria` at `5fd398593`. Its note specifies one chronological
  owner-payment ledger for generic-menu and older Force casts, interleaved with Wave exiles; the current separate
  `fov_cast` replay must become metadata only. It also pins live Force-card/pitch/mana availability, candidate scoring,
  and split/in-process replay parity. This is still design only; rank-4 code and its A/B have not started. The note
  passes `git diff --check` and is pushed.
* The Utvara rollout's direct attack-land-search probe was checked: it receives the already-declared state, so the
  declaration trigger must not be re-fired there. Its build and follow-up gates remain queued. At 10:37 the M1 BOC
  build reached 488/518 objects, Telepathy agreement remained 7/36, the split viewer seed-21 and matched CPU seed-11
  replay shells were queued in `box_lane.sh` (their frame files did not yet exist), and K had K8 1195/1199,
  K4 290/1199, K1 0. These counts are not verdicts.

## 37. Codex continuation (2026-12-14 10:45 UTC)

* **M1 rank-4 implementation started, WIP only.** `wip/duel-m1-aria` at `716982701` changes existing Force of Vigor
  casts to queue their owner-side costs in the same ordered stream as generic response costs and Wave exiles. Its
  scorer inserts the candidate Force cost at the cast point, before a counter's cost and any later combat Wave exiles;
  `fov_cast` remains cast metadata rather than a separate payment pass. `git diff --check` passed and the branch is
  pushed. A Release `mtg` compile is queued in `build/scratch/duel/m1aria/{build.log,build.DONE}`. This refactor is
  untested, and the AfterCast Force menu and live resource lookup are **not implemented**; do not land this WIP until
  compile, units, split/in-process parity, two-window resource tests and Anti-Lifegain A/B pass.
* M1 BOC continued building (506/518 at 10:45); its full gate is still pending. The other queues and the K decision
  gates from sections 35-36 remain open. No worktree was added since the 107-worktree reference scan passed.

## 38. Codex continuation (2026-12-14 10:52 UTC)

* **M1 beginning-of-combat Wave built successfully:** `build/scratch/duel/m1boc/build.DONE` is `0`, after all 518
  Release build steps. Its `gate.sh` is live and its full-unit command is queued in the small-job lane; `units.DONE`,
  the 23-job identity comparison and ten traced Cyclone/Hydras duels remain pending. Do not land from build alone.
* The new M1 rank-4 Force ledger compile is queued as `build/scratch/duel/m1aria/build.DONE`; the WIP source commit
  is `716982701`. The 107-worktree reference-safety scan was run again and passed at about 10:51 UTC. The primary
  checkout's unrelated `test/ref_bench.json` and text scratch files remain untouched.

## 39. Codex continuation (2026-12-14 11:09 UTC)

* **M1 rank-4 Force menu is now a stacked WIP:** `wip/duel-m1-aria-menu` at `876c57585` (worktree
  `.claude/worktrees/duel-m1-aria-menu`) builds on the parent ledger WIP `716982701`. Existing Force windows now
  reconstruct their available card, pitch and mana from the owner state after earlier response payments. The EE
  AfterCast menu offers each legal one/two-target set with a hard-cast option and each distinct green pitch, tags the
  Force as a spell for the active side's counter menu, and pays its card/pitch/mana even when countered. A pending
  spell's surviving permanent targets are remapped by card number after Force destroys a target; departed targets
  become illegal rather than retaining a shifted index. Focused units exercise two Remedies, both payment modes,
  and a countered pitched Force followed by a second AfterCast window. `git diff --check` passed. A Release
  `mtg-test`/`mtg` build is queued in the small-job lane; **none of this WIP is compiled or landed yet**. The
  parent ledger build is also still queued. Before landing, run focused and full units, a real two-window
  AfterCast-to-attacker/end-step replay, split/in-process parity, and the Anti-Lifegain paired A/B.
* At 11:08, the K A/B big process was live (K8 1197/1199, K4 350/1199, K1 0). The first 350 common pairs were
  +0.3 percentage points for K8 in EE wins with a 2.18x CPU ratio; this deck-biased partial set is **not** a K
  decision. Telepathy agreement had 10/36 `.wins`, and the split viewer seed-21 replay had 30 frames (39 expected).
  M1 BOC, S1 precheck, Telepathy+viewer, Drogskol, Utvara and the new Force builds/gates were still in the lane.
  A reference-safety scan for the new 108th worktree is running; its result must be checked before ending the turn.

## 40. Codex continuation (2026-12-14 11:13 UTC)

* The 108-worktree reference-safety scan finished with exit 0: every untracked/modified reference is on origin or
  `references-autosave`. The primary checkout's unrelated `test/ref_bench.json` and scratch text files were not touched.
* **Viewer seed 21 fails strict route parity.** `build/scratch/duel/viewer_c16/model_more/s21.result.txt` reports
  39/39 frames, first difference at frame 10, with different result and trace. In-process B played Steam Vents then
  Brainstorm/Scalding Tarn on its second turn; split B played Mountain then Brainstorm. The first-turn public events
  and the human's first ten frames match, but the opponent's *private digest already differs after its first turn*
  (`e5f26d0d548d4b4d` versus `cfb3d64fae6732ed`). The split prints an extra turn-one NC-K decision after Ponder.
  This is an actual game divergence, not a display-only frame. The cause has not been established. Compare the
  opponent's Ponder decision and post-turn hidden zones at the first differing half before changing the viewer route.
  Seed 31 and the matched CPU replay remain pending. `verify_routes.py` must pass before viewer landing.

## 41. Codex continuation (2026-12-14 11:15 UTC)

* The stacked M1 Force menu gate is detached as PID 604123 in `build/scratch/duel/m1ariamenu/gate.sh`, waiting in
  the small-job lane. It runs a Release `mtg-test`/`mtg` build, the `Duel M1:*` focused tests, then all units in
  sequence. Logs and `rc=` markers are `m1ariamenu/{build,focused,unit}.{log,DONE}`; success writes `ALL.DONE`.
  The script passed `bash -n` before launch. Its branch remains `876c57585`; no build or test verdict yet.

## 42. Codex continuation (2026-12-14 11:19 UTC)

* **Viewer first-turn divergence diagnostic is queued.** `wip/duel-viewer-c15` at `5388ec028` adds a default-off
  `MTG_DUEL_VIEWER_DIAG=1` print of B's real hand, library top, graveyard, stacked-top card and search count after its
  first turn, in the in-process viewer callback and the split opponent server. It also prints B's kept opening-hand
  numbers from `DuelResult`. The first ten human frames and first-turn public events matched in seed 21, while B's
  private digest differed; this diagnostic distinguishes a different Ponder result from later search-state drift.
  It is temporary WIP, pushed; `git diff --check` passed. Detached chain PID 605409 at
  `build/scratch/duel/viewer_c17/diag.sh` waits for a two-slot Release build, copies `mtg_diag`, runs full seed-21
  viewer replays in both routes with the flag, then writes `diag.txt` and `compare.txt`. Markers:
  `viewer_c17/{build,ALL}.DONE` and per-route `run.DONE`. The script passed `bash -n` before launch. Its result is
  pending; remove the diagnostic before landing the viewer.

## 43. Codex continuation (2026-12-14 11:30 UTC)

* The isolated K32 pilot finished successfully (`build/scratch/duel/kprobe/pilot.DONE=0`). All four Anti-Lifegain
  arms reached the same turn-3 state (`sample_key=7139966627145878690`), and each stopped intentionally after its
  first recorded choice. K4/8/16/32 took 526/542/562/628 seconds. **Every choice was `<none>`**, so the reported
  0/1 disagreements calibrate the replay protocol and cost only; they are no evidence that K4 or K8 converges to
  K32 on actual play decisions. Keep the complete K A/B and broad, decision-kind-stratified probe as decision gates.
  The broad planner's partial diagnostic presently finds 28 states across 7/20 decks from 392/1199 K4 completions;
  it deliberately requires the entire K4 arm before issuing a final plan to avoid completion-order bias.
* At this checkpoint the M1 BOC full-unit gate is queued behind the two running small-lane jobs; Telepathy's fresh
  agreement has 12/36 `.wins`. K A/B is still live, with K8 1197/1199, K4 about 392/1199 and K1 not started. The
  M1 Force menu, S1, Drogskol, Utvara and viewer diagnostic builds are queued. These are progress markers, not
  validation results. The active goal remains open for the remaining gates, viewer parity, K decision and stack work.

## 44. Codex continuation (2026-12-14 11:48 UTC)

* **Force target survival is a stacked WIP, not landed.** A review of `wip/duel-m1-aria-menu` found that its
  `drop_spell_targets` list invalidated a pending spell's target whenever Force *selected* that permanent, even if
  the legal target survived destruction through indestructible. A simple post-resolution battlefield check would
  still be wrong for Kitchen Finks: persist returns the same card number as a new object, and the pending spell's
  original target remains illegal (CR 400.7). The pushed `wip/duel-m1-force-survival` branch at `0fccb0601` records
  actual departure before dies/leave triggers, filters Force's pending-spell pin drops by that record or later SBA
  departure, and prevents target-index remapping onto a returned new object. Its focused unit sets an indestructible
  Remedy beside a Finks under Enchanted Evening and requires only Finks in the departure record. `git diff --check`
  passed; the code is **uncompiled and unvalidated**. New worktree:
  `.claude/worktrees/duel-m1-force-survival` (the 109th checkout). Detached gate PID 621799 is live at
  `build/scratch/duel/m1forcesurvival/gate.sh`, queued in the small lane; markers are `{build,focused,unit}.DONE`
  then `ALL.DONE`. It pins source commit, runs `./build.sh` Release for `mtg-test` and `mtg`, focused `Duel M1:*`,
  and all units. The parent Force menu gate must also pass. Do not land before both gates, actual two-window replay,
  split/in-process parity and Anti-Lifegain paired A/B.
* At 11:48 the S1 precheck build was 23/516, Telepathy agreement 13/36 `.wins`, and the big K A/B process was
  live with K8 1197/1199, K4 416/1199, K1 0. M1 BOC units and the other queued gates had no completion marker.
  These are partial counts only. Run the reference-safety scan after adding the 109th worktree.

## 45. Codex continuation (2026-12-14 11:59 UTC)

* **Broad K report repaired before the expensive run.** `wip/duel-kprobe` is pushed at `906503d33`. The report
  previously demanded that its marker match the first `[nc-k-probe]` line in a one-game stderr log. In the completed
  pilot the B side reached turn 3 first and logged its own probe before A; the broad runner correctly stopped on A's
  target seed, but the report would have rejected that valid marker. It now selects A's first matching seed/turn/K
  line and requires the adjacent `[nc-k]` candidate count. It reports action-bearing and contested states (and each
  arm's candidate count) by deck and K32 choice kind, and exits nonzero if a deck has neither, so a set of forced
  `<none>` states cannot be called per-deck convergence. `py_compile`, `git diff --check`, a B-first pilot-log replay,
  a tampered-marker rejection, and a full synthetic four-arm report that correctly rejects the pilot's forced
  `<none>` sample passed. The broad PGO probe remains unrun until the full K4 source arm completes.
* At 11:58 the S1 precheck Release build was 92/516, K A/B had K8 1197/1199, K4 435/1199, K1 0. No landing
  gate had completed. The 109-worktree reference scan from the previous pass passed; no worktree was added here.

## 46. Codex continuation (2026-12-14 12:00 UTC)

* The broad K plan now includes **five distinct real K4 games per deck at local turns 1-5**, rather than only turns
  2-5. Turn 1 adds an early main-phase point after the pilot's turn-3 Anti-Lifegain point proved forced `<none>`;
  the later turns remain represented. `wip/duel-kprobe` is pushed at `f7ac4dc3d`. `py_compile` and `git diff --check`
  passed; a partial-plan diagnostic at 437/1199 K4 completions selected 40 distinct games, five turns each on 8/20
  currently eligible decks. The final plan still refuses to select from incomplete K4 results. The broad probe and
  PGO build have not begun, and the extra turn-one arm increases its eventual run size to 100 states / 400 arms.
* A follow-up review of the Force-survival WIP should check the Phantasmal Image sacrifice path: it can move a
  target before `ResolveDestroyUpToArtEnch` records departed numbers. Confirm whether its dies path can return the
  same card number before that record, and report such a departure explicitly if so. This is a review item, not a
  passed gate. At 12:00 the S1 precheck build was 107/516 and Telepathy agreement had 16/36 `.wins`.

## 47. Codex continuation (2026-12-14 12:11 UTC)

* **Force's Image departure edge is now patched, still WIP.** `SacrificeTargetedImageCopy` calls the dies cascade
  before `ResolveDestroyUpToArtEnch`'s post-removal snapshot; a Phantasmal Image copying a persist creature can
  return under the same card number before that snapshot. The Force resolver now records the sacrifice immediately
  when the Image trigger fires and deduplicates it with later departures. The focused unit adds a copied Finks to
  the indestructible/persist case. `git diff --check` passed; no compile or unit verdict yet. The pushed branch is
  `wip/duel-m1-force-survival` at `b6ef0b369`. Its prior gate was only queued (no build had begun); PIDs 621799,
  621801 and their waiting flock were stopped before source changed. The source-pinned gate was syntax-checked and
  relaunched as live PID 636242 at `build/scratch/duel/m1forcesurvival/gate.sh`, with child `box_lane.sh` queued.
* The fresh K4 Telepathy agreement has completed only the TP prefix so far (16/18 TP, 0/18 NO at this review).
  Its partial report has 199 informative TP probes: model first action 169/199, model whole turn 138/199, real-state
  oracle whole turn 167/199; among 165 probes with a fully known hand and no private top, model and oracle agree on
  157/165 whole turns. The report classifies 28 TP mismatches as `engine:other` because even the oracle did not
  reproduce real play; the K4 probe comments explicitly allow warm-search-state differences. One `info:other` trace
  is Cyclone's private-library free-cast hit (model Emrakul versus oracle/real Curator), the same class documented in
  `duel-nc.md` section 7.8.1. These are **interim diagnostics, not a Telepathy verdict**: wait for all 36 jobs, the
  strict completeness verifier, and TP-vs-NO rates before considering a landing.

## 48. Codex continuation (2026-12-14 12:20 UTC)

* The user-created 1v1 goal remains active. The Telepathy agreement parent chain does not run the strict
  completeness verifier, so a separate post-batch watcher is now live as PID 642630 at
  `build/scratch/duel/tpland2/candidate/ag/strict_after.sh`. It waits for `ag/DONE`, then runs
  `verify_ag.py --require-done` against the exact 36-job manifest and records `ag/strict.log` and
  `ag/strict.DONE`; if the parent chain exits before the marker it records `ag/strict.STOPPED`. The watcher passed
  `bash -n` and was observed sleeping under its own PID. The agreement is still incomplete (17 TP, 0 NO `.wins`),
  so there is no Telepathy verdict yet.
* At 12:20, K A/B has K8 1198/1199 and K4 480/1199 completed jobs, with K1 not started. The S1 Release build is
  at 159/516. Other landing gates remain queued or running; no new source branch is ready to land from this
  checkpoint.

## 49. Codex continuation (2026-12-14 12:33 UTC)

* Viewer seed 21's existing traces still isolate the first difference to B's private state immediately after its
  turn-one Watery Grave and Ponder; the public events are equal. A source review checked the split's
  `SideToJson`/`SideScalarsFromJson` pair and the opponent profile loaders: the sent fetch mode and other duel scalars
  are already decoded, and both routes attach the same profile sidecars. Those hypotheses do not explain the
  divergence. The temporary diagnostic build had not entered the lane; its waiting process group was stopped for
  the review, the source remained clean at `wip/duel-viewer-c15` `5388ec028`, and its syntax-checked chain was
  relaunched as PID 649786 (`viewer_c17/diag.sh`, child `box_lane.sh` queued). Await its post-turn real hand/library
  comparison before changing viewer behavior. Seed 31 and the CPU replay are still queued.
* At this checkpoint the Telepathy agreement remains live with 17 TP and no NO completed `.wins`; its strict
  post-batch watcher PID 642630 is live. K A/B is live with K8 1198/1199, K4 502/1199, K1 0. The S1 precheck build
  reached 191/516. These are partial markers; the goal and landing gates remain open.

## 50. Codex continuation (2026-12-14 12:45 UTC)

* **The broad K probe now has a source-pinned, deferred execution chain.** `wip/duel-kprobe` is clean at
  `f7ac4dc3d`. `build/scratch/duel/kprobe/pgo_build.sh` (live PID 657272) waits for the K A/B `ab/DONE` marker,
  refuses a stopped chain or changed source, acquires `BOX.lock`, and runs the canonical `./build.sh pgo` with eight
  training/build threads. It checks the resulting `PGO/SRC_TREE` stamp and writes `pgo_build.DONE`. The initial
  lock-only waiter was stopped before any build began because `chain2.sh` releases the lock between retries; the
  revised watcher cannot interrupt the unfinished K A/B batch. `bash -n` passed and the revised watcher was observed
  sleeping while the K chain remained live.
* `build/scratch/duel/kprobe/broad_after_pgo.sh` (live PID 657589) waits for a successful PGO build, creates the
  final plan only from all 1199 K4 completions, dry-runs the 100-state/400-arm plan, takes `BOX.lock` for the real
  serial K4/8/16/32 probes, and runs the strict per-deck/choice-kind report. The script passed `bash -n` and was
  observed waiting. It records `plan2.final.DONE`, `broad.dryrun.DONE`, `broad.run.DONE`, `broad.report.DONE` and
  `broad.ALL.DONE` (or `broad.STOPPED`); these are **future gates, not passed results**. The one-deck pilot remains
  forced `<none>` and supplies no convergence evidence.
* At 12:40 the live K batch had K8 1198/1199, K4 521/1199 and K1 0; Telepathy had 17 TP and 1 NO `.wins`; the S1
  build and viewer diagnostic were still queued or running. No landing verdict changed here.

## 51. Codex continuation (2026-12-14 12:49 UTC)

* **The current K8/K4/K1 batch has a strict paired report.** The old scratch `rep.py` still reports the historical
  K4/KE comparison, so `build/scratch/duel/nckK/ab/rep2.py` reads `manifest2.json`, checks the exact 1199 keys and
  matching seeds/configured K in each arm, validates every observed `[duel]` row against its `.wins` game index and
  win turn, and reports K8 vs K4, K4 vs K1, and K8 vs K1 with paired flips, CPU ratios and per-deck rows. Final mode
  requires `ab/DONE`, all 3597 jobs, and all 1199 pairs per comparison. `py_compile` passed; a final-mode preflight
  correctly refused the unfinished batch, while partial mode parsed 1761 real jobs without a coverage error.
* At the partial snapshot there were **563 matched K8/K4 pairs**: EE win difference +0.71 percentage points,
  paired 95% interval [-2.59, +4.02] points, 47 flips to EE and 43 to the opponent, and 2.24x duel CPU for K8.
  The completed set is ordered by deck and K1 has zero results, so this is **no K verdict**. The output and paired
  rows are `ab/rep2.partial.{txt,csv}`. A syntax-checked watcher `ab/report_after.sh` is live as PID 660966; after
  `ab/DONE` it runs the final strict report into `ab/rep2.final.{txt,csv}` and writes `rep2.final.DONE`.

## 52. Codex continuation (2026-12-14 13:00 UTC)

* A targeted **M1 Force two-window replay is queued behind both source gates**. The ten fixed Anti-Lifegain K4
  jobs in `build/scratch/duel/m1forcesurvival/replay/manifest.json` use real seeds from the current K manifest,
  including earlier Force end-step and Remedy interactions. `after_gates.sh` is live as PID 665709. It waits for
  `m1ariamenu/ALL.DONE` and `m1forcesurvival/ALL.DONE`, checks the survival branch at `b6ef0b369`, then runs
  the ten traced games with two small-lane slots. It verifies ten `.wins` files and writes `batch.DONE`,
  `coverage.DONE` and `ALL.DONE` (or `STOPPED`). The manifest generator and watcher passed `py_compile` and
  `bash -n`; the watcher was observed sleeping. This is a scheduled exploratory replay, **not evidence that
  AfterCast Force was selected and survived through the following window**. The trace must show that exact
  sequence before the M1 two-window gate can be called passed.
* At this checkpoint K A/B has K8 1198/1199, K4 635/1199, K1 0; Telepathy has 17 TP and 1 NO `.wins`. Both
  M1 Force gates and the S1 build remain live. No final comparison or landing verdict changed.

## 53. Codex continuation (2026-12-14 13:08 UTC)

* The M1 replay now has a separate strict post-run trace scan. `m1forcesurvival/replay/scan_two_windows.py` requires
  the replay's `ALL.DONE`, ten `.wins` files and both side JSON traces for every manifest job. It extracts actually
  selected `window after-cast: Force of Vigor ...` responses and reports the first later **logged generic window**
  in the same game/round/active side. It labels a match only as a candidate for manual trace review; an empty result
  means the real two-window gate is unmet. `py_compile` and `bash -n` passed, and a preflight correctly refused the
  unfinished replay. The separate watcher `scan_after.sh` is live as PID 672321, awaiting PID 665709's replay
  `ALL.DONE`; it writes `analysis.txt` and `analysis.DONE` after completion.
* The Telepathy agreement batch is still active: PID 546740 is using both assigned threads and its stderr had
  advanced through round 8 of `NO__cyclone__e000_g19` at 13:06. The exact completion count was 17 TP and 1 NO.
  K A/B was also live with K4 663/1199. These remain partial evidence; no final verdict or landing followed.

## 54. Codex continuation (2026-12-14 13:11 UTC)

* The **M1 Force Anti-Lifegain A/B** now has a source-pinned deferred run. All 60 K4 Anti-Lifegain jobs in the
  current K manifest already have baseline `.wins`; `m1forcesurvival/ab/manifest.json` copies their exact game
  configurations. `after_replay.sh` is live as PID 674598 and waits for the ten-game M1 replay's `ALL.DONE`, then
  checks `wip/duel-m1-force-survival` at `b6ef0b369` and runs the same 60 jobs on that candidate in two small-lane
  slots. `compare.py` requires all 60 candidate and baseline `[duel]` rows and `.wins` game indices/win turns,
  checks duplicates and parity, and reports paired EE win flips, 95% interval and duel CPU ratio in `result.txt`
  with `pairs.csv`. The manifest generator and comparison script passed `py_compile`; the run script passed `bash -n`.
  A comparison preflight parsed and verified the complete 60-job baseline, then correctly refused the missing
  candidate `batch.DONE`. The watcher was observed waiting. This is a queued gate, **not an A/B result**.
* The agreement batch advanced to 17 TP and 2 NO `.wins` while its process remained live. The S1 precheck Release
  build had reached 278/516 objects. The K comparison and viewer diagnostic gates remain unfinished.

## 55. Codex continuation (2026-12-14 13:16 UTC)

* **Correction to section 54's A/B control:** the historical K4 binary is `64eca3393`, while the Force candidate
  forks from `80ae03bee`; between them several duel code changes landed. The historical 60 K4 jobs therefore
  establish seeds and coverage, **not a causal Force A/B baseline**. A scan of 83 scratch and 86 worktree `mtg`
  binaries found no Release binary with the pre-Force `src` tree
  `3f5d54dff0ffb52bc347569742cb1eafbb754158`.
* The old waiting A/B parent was stopped before its batch began. The corrected chain now has three live parents:
  `ab/control_build.sh` PID 678862 queues a two-slot Release `mtg` build from the primary checkout, whose `src` tree
  exactly matches `80ae03bee`; `ab/after_replay.sh` PID 678920 queues the 60-game candidate batch after the M1
  replay; and `ab/control_after.sh` PID 679004 waits for both, runs the 60-game exact-source control batch, then
  compares it to the candidate. `check_binary.py` requires Release mode, a clean source and the pinned tree
  (`3f5d54...` control, `de6cce9...` candidate) before each run. Both arms use the same 60-job manifest; primary
  and candidate `cards.json` hashes match (`548e7442...`). `compare.py` now reads only these matched arms, requires
  all 60 `.wins`/`[duel]` pairs and writes `result.txt` and `pairs.csv`. Scripts passed `bash -n`/`py_compile`;
  final-mode preflight correctly refused the absent candidate batch. No A/B outcome is available yet.

## 56. Codex continuation (2026-12-14 13:19 UTC)

* The M1 Force candidate now has a **paired split/in-process replay gate** queued as PID 680112 at
  `m1forcesurvival/parity/after_candidate.sh`. Its manifest copies the same ten fixed K4 Anti-Lifegain seeds as the
  traced M1 replay into ten `inproc`/`split` pairs, with `same_seed_inflight=1`. After the 60-game candidate batch
  succeeds, it checks the pinned `b6ef0b369` source and binary tree `de6cce9...`, runs 20 games with two small-lane
  slots, and runs `verify.py`. The verifier requires exact 20 `.wins` and `[duel]` coverage, byte-equal paired
  `.wins`, equal winner/round/life/digest/message/block/parity fields and forecast lines, and exactly ten split rows
  with zero gaps. It writes `parity/result.txt`, `verify.DONE` and `ALL.DONE` on success, or `STOPPED` on failure.
  The manifest generator and verifier passed `py_compile`, the watcher passed `bash -n`, and the verifier correctly
  refused a pre-run final check. No parity result exists yet.

## 57. Codex continuation (2026-12-14 13:27 UTC)

* **The Telepathy arm of the agreement batch is complete, but the paired NO arm is not.** All 18 expected TP jobs
  have nonempty `.wins`, one `[duel]` row, at least one `[agree]` record and one duel trace; the exact manifest,
  wins, row, record-job and trace-job sets matched. The TP-only diagnostic is
  `tpland2/candidate/ag/tp_complete.partial.txt`: 213 informative draw-step probes, model first action 180/213,
  model whole turn 146/213, real-state oracle whole turn 180/213. With fully known hand and no private top,
  model=oracle on 164/174 whole turns. Disagreements classify as 29 `engine:other`, 6 `info:draw`, 27
  `info:hand`, 4 `resp`, and 1 `info:other`. The sole `info:other` is the already identified Cyclone private-library
  free-cast at `TP__cyclone__e000_g09` round 5: model Emrakul, oracle/real Curator. This is **diagnostic coverage,
  not a Telepathy landing verdict**; NO had only 3/18 `.wins` at this review, and the 36-job strict verifier remains
  pending.
* K4 A/B reached 704/1199 while K8 remained 1198/1199 and K1 had not started. S1's Release build and viewer
  diagnostic remained live. No gate was marked passed by these partial counts.

## 58. Codex continuation (2026-12-14 13:36 UTC)

* The viewer seed-21 diagnostic has a strict post-run private-state comparison queued. The existing
  `viewer_c17/diag.sh` prints B's real kept opening-hand numbers and, after B's first turn, its real hand, top five
  library numbers, graveyard, stacked-top number and search count in both routes. `viewer_c17/analyze_diag.py`
  requires successful in-process and split run markers and compares those fields; `analyze_after.sh` is live as
  PID 692639 awaiting the diagnostic parent PID 649786. It writes `private_diff.txt` and `analyze.DONE` after the
  route replays. `py_compile` and `bash -n` passed. The comparison classifies only the **first printed private-state
  difference**; `compare.txt` and `verify_routes.py` remain the full parity gates. The diagnostic build/replay has
  not entered the lane yet, so there is no new viewer cause or landing verdict.
* The one missing K8 job remains `K8__landfall__e076_g03`. Its last logged step is A's round-six development after
  a Wave + Opalescence begin-combat sweep over 32 creatures; no later line for that job appeared at this review.
  The big process is live and the K4 arm continues to finish jobs, so this is a monitored long tail, not a terminal
  job result. K4 had reached 727/1199 and K1 remained unstarted.

## 59. Codex continuation (2026-12-14 13:45 UTC)

* The full 36-job Telepathy agreement now has a **strict paired game-level report queued**. The 18 TP/18 NO
  manifest jobs have matched seeds and configurations except the TP arm's starting Telepathy permanent.
  `tpland2/candidate/ag/pair_report.py` requires both batch `DONE` and `strict.DONE=rc=0`, verifies all 18
  manifest pairs, and computes each game's informative draw-step probe rates for first action, whole turn, oracle
  whole turn and model=oracle. It reports pooled counts plus the mean TP-minus-NO paired game-rate difference and
  descriptive 95% normal interval, overall and by opponent deck, with `paired_games.csv` detail. Probe positions
  can differ after play diverges, which the report states explicitly. `pair_after.sh` is live as PID 698944 waiting
  on the strict verifier PID 642630; it writes `paired_report.txt` and `paired_report.DONE` after completion.
  `py_compile`/`bash -n` passed, and final-mode preflight correctly refused the unfinished batch. This is a queued
  analysis, **not a TP-vs-NO verdict**.
* At this checkpoint K4 had 744/1199 `.wins`, K8 1198/1199, K1 0; TP had 18/18 and NO 7/18. All major landing
  gates remain open.

## 60. Codex continuation (2026-12-14 13:54 UTC)

* The pending **Telepathy agreement completeness verifier was strengthened before it runs**. Its scratch
  `tpland2/candidate/verify_ag.py` now requires each manifest job's single `.wins` game index/win turn to match its
  `[duel]` row and digest shape; it also requires exactly one parseable, nonempty duel trace per job with the right
  game index. The response classifications read those traces, so missing traces would make a final `resp` count
  misleading. `py_compile` passed. A read-only preflight validated all 27 currently completed jobs (18 TP, 9 NO)
  against `.wins`, `[duel]` rows and trace JSON; the full verifier correctly refused to run without `ag/DONE`.
  `strict_after.sh` PID 642630 remains live and will invoke this stronger verifier after the batch.
* K4 had reached 769/1199, K8 remained 1198/1199, K1 had not started. Telepathy agreement was 18 TP and 9 NO.
  S1 and the viewer diagnostic remained in the small-lane queue; no landing verdict changed.

## 61. Codex continuation (2026-12-14 13:58 UTC)

* **S1 precheck full-unit gate is queued after its focused test.** The committed WIP branch
  `wip/duel-s1-precheck` remains clean at `0947f8949`. Review confirmed its `AvailableManaPool(g, &host)` call skips
  the correct permanent in the copied, projected-state-aware board for tap-cost abilities; the focused fixture covers
  Mind Stone alone and with a separate Mountain on both active and non-active sides. The Release `mtg-test` build had
  reached 447/516 objects at this checkpoint. The original `s1precheck/chain.sh` runs only that build and the focused
  test. A separate `s1precheck/full_after.sh` watcher is live as PID 708508: it requires `focused.DONE=rc=0`, pins the
  branch commit and clean `src`/`test`, then runs the full `mtg-test` suite through one small-lane slot, writing
  `full_units.{log,DONE}` or `full_units.STOPPED`. Its shell syntax passed. No S1 test verdict exists yet.
* The 1,199-job K comparison was still live with K8 1,198 and K4 784 completed `.wins`; K1 had not begun. The
  Telepathy agreement was still live with all 18 TP and 9 NO completed jobs. These partial counts change no landing
  or sampling decision.

## 62. Codex continuation (2026-12-14 14:10 UTC)

* **S1's first structural step is now a pushed WIP, with a source-pinned gate queued.** A new persistent worktree
  `.claude/worktrees/duel-s1-priority` holds `wip/duel-s1-priority` at `a772b5c32`. Its 11-file diff changes
  `WindowSite` to `PrioritySite`, `WindowFn` to `PriorityFn`, and the exact `t_window` hook to `t_priority` through
  engine, duel in-process/split paths and WP10 units. A reverse-transform check proved every changed file differs
  from the primary tree **only** by those identifiers; `rg` found no remaining whole-word old symbols and
  `git diff --check` passed. This is the byte-intended migration of existing points, **not** the rest of WP-S1's new
  priority points or a tested identity result. `s1priority/gate.sh` is live as PID 718173 and pins that commit and
  clean `src`/`test`; it queues Release `mtg`/`mtg-test` build and full units through the small-job lane, writing
  `{build,units}.DONE`, `ALL.DONE` or `STOPPED`.
* An 11-seed **interim** matched Telepathy/NO subset (the NO jobs completed by this checkpoint) had informative
  first-action agreement 112/138 TP versus 28/144 NO and whole-turn agreement 85/138 TP versus 7/144 NO. The
  completion-order subset is not the 18-pair report or a landing verdict. The full batch and strict verifier remain
  live. K4 was 831/1199, K8 1198/1199, K1 unstarted; the K big process had 24 running worker threads at 14:04 UTC.
* The reference safety scan started before the new worktree was added and passed on its then-current 109 checkouts.
  The required second scan completed at 14:16 UTC and passed across **110 checkouts/worktrees**: every untracked or
  modified reference is on origin or the autosave branch. Primary unrelated `test/ref_bench.json` and scratch text
  files remain untouched.

## 63. Codex continuation (2026-12-14 14:22 UTC)

* **S1 upkeep point is staged, not landed.** `wip/duel-s1-upkeep` at `6915bfd94` in the new persistent worktree
  `.claude/worktrees/duel-s1-upkeep` builds on the exact hook-migration commit `a772b5c32`. `PrioritySite::Kind`
  distinguishes a legacy window from the new upkeep point; `GameEngine::UpkeepTail` opens upkeep priority after its
  triggers resolve and before the draw. The three in-process/emulated/split callbacks return an empty menu for that
  kind, so the split sends no new wire request. Duel real-turn hook installation now covers the new point even when
  the responder named no legacy window; the legacy mask and scorer setup remain conditional. A WP10 unit recorder
  asserts four upkeep points on four real Stompy turns, at `Step::Upkeep`, and the original no-op-hook state identity.
  `git diff --check` passed and the branch is clean/pushed. This is a pending WIP: it has **not compiled** and does
  not implement the other S1 priority points or menus.
* `s1upkeep/after_parent.sh` is live as PID 725939. It waits for `s1priority/ALL.DONE`, checks the pinned
  `6915bfd94` source and clean `src`/`test`, then queues Release `mtg`/`mtg-test` and full units in the small lane.
  It writes `{build,units}.DONE`, `ALL.DONE` or `STOPPED`. Shell syntax passed. The parent migration gate remains
  queued; no result should be inferred from this watcher.
* The earlier S1 precheck Release build had reached 501/516 objects. Telepathy agreement had 18 TP and 13 NO jobs;
  K4 had 853/1199 and K8 remained 1198/1199. The reference safety scan completed at 14:27 UTC across **111**
  checkouts/worktrees and passed: every untracked or modified reference is on origin or the autosave branch.

## 64. Codex continuation (2026-12-14 14:24 UTC)

* **The S1 hook rename has a strict 23-job identity gate queued.** `s1priority/identity_after.sh` is live as PID
  728518. It waits for the rename's `s1priority/ALL.DONE` and the source-pinned primary Release binary from the M1
  Force exact-source control build (`m1forcesurvival/ab/control_build.DONE`, source tree `3f5d54...`). The rename's
  parent source tree is exactly that same primary tree. It checks both binaries' Release provenance, runs the same
  S0 23-job goldfish/control manifest on each through two small-lane slots, then `verify_identity.py` requires exact
  manifest `.wins` coverage and byte-identical files. Script syntax, Python compilation and manifest uniqueness
  (23/23) passed. Outputs will be under `s1priority/id/`, with `ALL.DONE` or `STOPPED`. Neither prerequisite binary
  gate has finished, so this is **not** an identity verdict. The S1 upkeep child branch still waits for its parent.

## 65. Codex continuation (2026-12-14 14:28 UTC)

* **The S1 precheck Release `mtg-test` build passed** at all 516 steps: `s1precheck/build.DONE=rc=0`. Its focused
  Mind Stone census test is now queued in the small lane (parent PID 529364, child lane waiter PID 731446); the
  `focused.DONE` and `full_units.DONE` markers do not yet exist. The source-pinned full-unit watcher PID 708508
  remains live. This is a compile result, not an S1 landing gate.

## 66. Codex continuation (2026-12-14 14:31 UTC)

* **The S1 hook rename has a ten-deck split/in-process parity smoke queued after identity.** The manifest under
  `s1priority/parity/` selects one fixed S0 K4 seed for each of Anti-Lifegain, Burn, Cyclone, Dragons, Giants,
  Hydras, Landfall, Merfolk, Mill and Spirits, then creates matched `inproc`/`split` jobs (20 total). A preflight
  proved all ten pairs differ only by split `proc`; `py_compile` and shell syntax passed. The strict verifier requires
  all 20 `.wins` and `[duel]` rows, paired byte-equal `.wins` and deterministic duel fields, equal forecast lines,
  and exactly ten zero-gap split rows. `parity/after_identity.sh` PID 733135 waits for the 23-job identity gate and
  pins the Release binary/source before running through the two-slot small lane. Outputs will be
  `parity/{batch,verify,ALL}.DONE` or `parity/STOPPED`. This is queued, **not a parity result**.
* The S1 precheck focused test is waiting for a lane slot behind the active Telepathy agreement and
  Telepathy-on-feature build; `focused.DONE` is absent. At this checkpoint the agreement had 18 TP and 14 NO jobs,
  K4 had 875/1199, K8 1198/1199, and K1 had not started.
* The session-close reference safety scan completed at 14:36 UTC across 111 checkouts/worktrees and passed: every
  untracked or modified reference is on origin or the autosave branch.

## 67. Codex continuation (2026-12-14 14:40 UTC)

* **Clarification to the seed-21 viewer diagnosis in sections 40 and 42:** the per-half-turn
  `duel.opponent_log[].opp_digest` is `HalfTurnDigest` of B's **real state**, computed in the process holding B
  (`DuelRunner.cpp:3785,4535`, `DuelSplit.inc:2769` in viewer branch `5388ec028`). It hashes life, turn, the
  ordered hand/library/graveyard/exile card numbers, and battlefield number/controller/tapped/damage/fade fields.
  It does **not** hash search count or the decision stream. The final `duel.outcome.opp_digest` is the separate
  `B.log.Digest()` decision-stream fingerprint. Thus equal public first-turn events plus unequal per-half state
  digests proves at least one hashed state field already differs after B's first turn, although it does not identify
  the field. Round-two public play also diverges. The queued `viewer_c17` diagnostic compares real opening hand
  and post-turn hand/top/graveyard/stacked card/searches to locate the difference. No source code was changed on
  the running viewer branch.
* The Telepathy landing candidate `wip/duel-telepathy-on-feature` is still clean at `cedd125aa` and merges
  conflict-free with the current docs-only primary tip (`git merge-tree --write-tree` exited 0). Its combined-tree
  Release build has only just started in the two-slot lane; the fresh agreement is 18 TP / 15 NO jobs. Neither gate
  has a final verdict, so the merge preflight does not authorize landing.

## 68. Codex continuation (2026-12-14 14:49 UTC)

* **The S1 hook migration now has a full 63-duel identity gate queued behind K's broad probe.**
  `s1priority/duel/after_kprobe.sh` is live as PID 746526. After the 23-job identity and ten-deck parity smoke pass,
  it waits for the K broad probe's terminal marker (the K probe has first claim on `BOX.lock`), then locks the one
  big-run lane and runs the S0 63-job K4 census manifest on a primary Release binary with exact source tree
  `3f5d54...` and the hook-rename Release binary. It uses `nproc` workers, identical source-pinned card data and deck
  paths from the clean migration worktree, and `MTG_DUEL_CENSUS=1` on both arms. `duel/verify.py` requires all 63
  `.wins` files, 63 deterministic `[duel]` rows, 126 keyed `[duel-census]` rows, and exact arm equality. The parser
  preflight found 63/126 rows on S0's completed fixture; `py_compile` and shell syntax passed. This is queued, not
  a result.
* The S1 identity and parity watchers were safely stopped while still waiting (no batch or result marker existed),
  after their scratch scripts were corrected to read cards and deck paths from the pinned migration worktree. They
  were relaunched from the completed scripts as PIDs **746332** (`id/identity_after.sh`) and **746391**
  (`parity/after_identity.sh`); the parity watcher checks the new identity PID. The earlier PID references in
  sections 64/66 are superseded. None of these jobs has started. At this checkpoint Telepathy was 18 TP / 15 NO,
  K4 914/1199, K8 1198/1199, K1 0; the Telepathy-on-feature build was 20/521 objects.

## 69. Codex continuation (2026-12-14 15:00 UTC)

* **The next S1 point has a clean child WIP.** `wip/duel-s1-damage` at `49c3a28cc`, based on the unlanded upkeep
  point `6915bfd94`, is committed and pushed. It opens the new empty `CombatDamage` priority site after the one-step
  damage path and after each of the first-strike and regular damage steps in the two-step path. The site distinguishes
  the first-strike point; a changed state tells the GameEngine to drop its committed line, and a game-ending response
  after first-strike damage stops the regular step. Units check one vs two points, a no-op state signature, and
  re-finding a regular-step attacker after a first-strike response shifts battlefield indices.
  `git diff --check` passed. This is **uncompiled and unvalidated**; do not land it before its parent and its own gates.
* `s1damage/after_upkeep.sh` is live as PID 756382. It waits for the upkeep WIP's `ALL.DONE`, checks the pinned child
  source/cleanliness, then queues a Release `mtg`/`mtg-test` build, focused damage-point test, and full units through
  `box_lane.sh`. It records `{build,focused,units}.DONE`, `ALL.DONE` or `STOPPED`. Shell syntax passed. The child
  branch must still get the full S1 I/D/SP identity gates before landing; this watcher covers U only.
  The first watcher PID 754095 was stopped while still waiting (no batch/result markers existed) before the child
  gained a second commit. That commit avoids changing the ordinary no-op combat path: it captures attacker identities
  while the hook is present but switches to stable-source re-finding only if a response actually changes the state.
  The watcher was repinned and relaunched from the final script; the earlier PID is superseded.
* The reference safety scan passed again at 15:07 UTC across **112** checkouts/worktrees, including the new clean
  damage-point worktree: every untracked or modified reference is protected by origin or the autosave branch.
  K4 reached 941/1199 at the original checkpoint, K8 remained 1198/1199,
  Telepathy agreement 18 TP / 16 NO, and the combined-tree Telepathy build reached 89/521 objects. No queued gate
  changed its terminal verdict.

## 70. Codex continuation (2026-12-14 15:14 UTC)

* **The next native-stack S1 point has a clean child WIP.** `wip/duel-s1-cast-trigger` at `86b82d53b`, based on
  damage-point WIP `49c3a28cc`, is committed and pushed. `GameEngine::ResolveStack` now opens an empty `CastTrigger`
  priority site on the active side's already-existing real cast-trigger entries before each resolves; the spell's
  existing `AfterCast` point follows after its triggers. The site carries the popped trigger descriptor. The
  `EtbExileFreeCast` entry is excluded because it is an enters trigger, not a cast trigger. A focused unit stacks an
  Emrakul extra-turn trigger above a Llanowar Elves spell, checks trigger-before-spell priority and resolution, and
  compares the no-op outcome to a hook-free resolution. `git diff --check` passed. **No compile or unit result yet.**
* `s1cast/after_damage.sh` is live as PID 763147, waiting for the damage WIP's `ALL.DONE` (PID 756382). It pins the
  child source, then queues a Release `mtg`/`mtg-test` build, all focused `Duel S1:*` tests, and full units via
  `box_lane.sh`, recording `{build,focused,units}.DONE`, `ALL.DONE` or `STOPPED`. Shell syntax passed. Like the
  upkeep and damage children, this is a U gate only; the S1 I/D/SP gates remain necessary before landing.
* The seed-21 viewer replay still has the first-turn B decision-stream difference: the split's stderr records an
  extra T1 NC-K call after Ponder, while the first-turn public events match. The queued private-state diagnostic
  must distinguish a changed Ponder disposition or hidden state from merely different logging. At this checkpoint
  the Telepathy agreement remained 18 TP / 16 NO, K4 had reached 965/1199, K8 1198/1199, and the combined-tree
  Telepathy build 136/521. These are not terminal verdicts.

## 71. Codex continuation (2026-12-14 15:21 UTC)

* A read-only **16-pair interim Telepathy report** used only the NO jobs with completed `.wins`, their matched TP
  jobs, and the agreement parser's informative probe rows. It found first-action agreement TP **159/189** versus
  NO **48/206** (mean of paired game-rate differences +61.2 percentage points, descriptive normal 95% interval
  +54.4 to +68.0), whole-turn agreement TP **131/189** versus NO **13/206** (+63.9 points, +54.4 to +73.4),
  and oracle-to-real sequence agreement TP **158/189** versus NO **168/206** (+1.6 points, -5.1 to +8.3).
  The two unfinished NO games are `NO__giants__e003_g02` and `NO__creature_giving__e003_g04n`.
  **This is a completion-order subset, not a landing verdict.** Wait for all 36 jobs, the strict completeness gate,
  the queued 18-pair report and the combined-tree units.
* `duel-stack-priority.md` section 4 requires **300** byte-identical duel games for the final play-neutral S1
  package. The queued 63-duel census identity checks the hook migration, but does **not** discharge that final
  D gate for the growing S1 child branch. Its U and SP/I gates also remain outstanding. Do not land the child
  stack points on the strength of their queued unit gates alone.
* The session-close reference safety scan passed at 15:21 UTC across **113** checkouts/worktrees, including the
  new clean cast-trigger worktree. Every untracked or modified reference is protected by origin or the autosave
  branch. At this checkpoint the K run was live (K4 985/1199, K8 1198/1199, K1 0), Telepathy agreement was
  18 TP / 16 NO, and the combined-tree Telepathy Release build had reached 161/521 objects.

## 72. Codex continuation (2026-12-14 15:26 UTC)

* **The final S1 D300 manifest and strict verifier are prepared, not run.**
  `build/scratch/duel/s1final/make_manifest300.py` selects 15 fixed one-game K4 configurations for each of the
  20 opponent decks from `nckK/ab/manifest2.json`, spread every fourth sorted source game; it never selects by
  completion order. `manifest300.json` has exactly 300 distinct matchup/seed tuples and matches its 300 source
  configurations field for field apart from job names. The source manifest SHA-256 is
  `d8e373d386ca97fc94d30a87a7e1ade36eb0acaa0f0ee29565e8297b89d9a49e`. A separate read-only preflight
  matched seed and game-index fields for the 251 selected K4 jobs that already have `[duel]` rows.
  `s1final/verify300.py` requires both arm markers, exact 300 `.wins` and deterministic `[duel]` coverage, then
  byte-equal outcomes and fields; `py_compile` passed and an absent-batch preflight was correctly rejected.
  **No S1 final candidate or 300-duel run has been launched.** Source-pinned exact-binary provenance, the one-big-run
  lock, and the final S1 code package still need to be supplied before this gate can decide landing.
* The K broad probe watcher and its PGO-build parent are live. At 986 completed K4 games, a partial planner run
  selected 85/100 distinct states across the 17 decks with any completed K4 jobs; the three missing decks
  (Landfall, Merfolk Turns, Snow) had zero completed K4 jobs at that moment. Its final planner still refuses
  incomplete K4 coverage. K4 later reached 994/1199, K8 remained 1198/1199, K1 0. Telepathy agreement remained
  18 TP / 16 NO; the combined-tree Release build reached 183/521 objects. No terminal gate verdict changed.

## 73. Codex continuation (2026-12-14 15:29 UTC)

* **Targeted cast-trigger legality needs a separate play-change fix before response menus use the new site.**
  `SpellEffects.h:CastTriggerTargetClasses` filters shroud on creatures and calls `OpposingUntargetable` for opposing
  permanents, but that helper returns false for the controller's own permanents. Thus an own noncreature enchantment
  granted shroud by Sterling Grove can still be offered as an Ulamog cast-trigger target. At resolution,
  `ResolveCastTriggerTargets` re-finds each `m_number` but checks neither newly gained shroud nor hexproof; a response
  that grants either would leave an illegal target affected. `PermanentHasShroud` already handles noncreature
  enchantments, and `OpposingUntargetable` handles opposing hexproof. This is a rules-changing fix with targeted
  tests and duel A/B to run separately from the play-neutral S1 hook migration; no code was changed in the pinned
  cast-trigger WIP while its gate waits.

## 74. Codex continuation (2026-12-14 15:32 UTC)

* The required reference safety scan passed across **113** checkouts/worktrees: every untracked or modified
  reference is on origin or the autosave branch. No worktree was removed or changed after the scan started.
* At this checkpoint the K A/B process was live with K4 **1002/1199**, K8 **1198/1199**, K1 **0**; the
  Telepathy agreement process was live at **18 TP / 16 NO** and a two-second `/proc` sample showed one active
  worker thread. The combined-tree Telepathy build reached **192/521** objects. No gate acquired a terminal
  result, so no branch was landed.

## 75. Codex continuation (2026-12-14 15:44 UTC)

* **Cast-trigger target legality has an isolated, pushed WIP** at `wip/duel-cast-trigger-legality`
  (`c60379152`, source parent `3f5d54dff0ffb52bc347569742cb1eafbb754158`). The shared legal-target
  predicate now rejects shroud on either controller's permanents, opposing hexproof, and a real target's protection
  from the trigger source. It is used by Ulamog's target chooser and Raggadragga's untap-pump chooser, including their
  resolution paths. Ulamog's multi-target resolver snapshots legality for all targets before removing the first;
  a Grove leaving cannot retroactively legalize the second target. The executor and rollout pass source colours
  through the same functions. Three `ControlInject` callers use the resolver for non-cast, non-target removal;
  they explicitly bypass the new target check to preserve that separate behaviour.
* `test_duel_targets.cpp` has focused cases for an own noncreature enchantment shrouded by Sterling Grove,
  protection from everything, opposing hexproof gained in response, and the Grove/Enchanted Evening two-target
  snapshot. The WIP is clean and pushed; `git diff --check` passed. **It has not compiled or passed units yet.**
  `castleg/gate.sh` PID 780906 is queued through `box_lane.sh`, source-pinned to `c60379152`; it will run a
  Release `mtg`/`mtg-test` build, the focused `Cast triggers:*` units, then all units. Its markers are under
  `build/scratch/duel/castleg/`. A first watcher was stopped before build admission when a forward-declaration
  mismatch was caught; the corrected commit and current watcher supersede it.
* A play-change duel A/B remains required before merging this WIP into S1 or the primary tree. The existing
  exact-source control binary being built for the S1 identity gate can serve as a baseline only after its
  provenance check succeeds. At this checkpoint Telepathy agreement still has 18 TP / 16 NO jobs, K4 is
  **1022/1199** (K8 1198/1199, K1 0), and the combined-tree Telepathy build remains live. None of those are
  terminal results.
* The required reference safety scan passed across **114** checkouts/worktrees, including the new clean WIP:
  every untracked or modified reference is protected on origin or the autosave branch. The WIP's build gate
  remained queued for a small-lane slot at scan completion; no compile verdict was inferred.

## 76. Codex continuation (2026-12-14 15:52 UTC)

* The strict paired K reporter's **partial** mode verified 2,227 job files and 2,227 `[duel]` rows against the
  3,597 expected jobs, including **1,029 matched K8/K4 pairs**. On that completion-order subset, EE win rate is
  41.4% at K8 versus 40.3% at K4 (paired difference +1.07 percentage points, descriptive 95% interval -1.27 to
  +3.41 points; flips 81/70); K8 uses 2.23x the measured CPU. K1 has zero completed jobs. Merfolk Turns and Snow
  have no K4 jobs, and Landfall has only 11/60, so this is **not a K decision**; await the full paired report.
* The source-pinned broad K planner, in explicit partial-diagnostic mode, now selects **90 distinct states over
  18/20 decks**, five turns per covered deck. Merfolk Turns and Snow remain unavailable. The 90-state, four-arm
  runner dry-run passed and enumerated 360 probe jobs without running them. The final planner still requires all
  K4 jobs; the PGO-build and broad-run watchers are live and have no terminal result.
* Read-only preflight of the prepared S1 300-duel manifest found **258/300** corresponding K4 source jobs complete;
  the missing 42 are Merfolk Turns 15, Snow 15, and Landfall 12. This does not run or validate the S1 final package.
  The cast-trigger legality WIP is still waiting for a lane build, and the Telepathy agreement remains 18 TP / 16
  NO. The active lane is occupied by that agreement run and the combined-tree Telepathy build, which has reached
  247/521 objects; these are live processes, not completed gates.
* A read-only `git merge-tree --write-tree` between `wip/duel-s1-cast-trigger` and
  `wip/duel-cast-trigger-legality` exited 0 with tree `fa57cc725159a141f2a42efb51fffefb822965a5`: their current
  source changes integrate without a textual conflict. This is not a unit, identity, or A/B result. The required
  reference safety scan passed across **114** checkouts/worktrees at this turn's close; every untracked or modified
  reference is protected on origin or the autosave branch.

## 77. Codex continuation (2026-12-14 16:03 UTC)

* **Viewer seed-21 diagnosis corrected:** section 67 had conflated two `opp_digest` fields. In the exact viewer
  revision `5388ec028`, `duel.opponent_log[].opp_digest` is `HalfTurnDigest` of B's real state, including ordered
  hidden hand and library card numbers; `duel.outcome.opp_digest` is the separate `GameLogger` decision-stream hash.
  The source call chain is `DuelRunner.cpp:3785,4535`, `DuelSplit.inc:2769`, and `main.cpp:10519-10532`. Section 67
  was corrected in place. The unequal first-half state digests (`e5f26d0d548d4b4d` inproc,
  `cfb3d64fae6732ed` split) prove a hashed state field already differs after B's first turn. They do not reveal
  which field. The queued `viewer_c17` private-state diagnostic is still the next evidence needed before a fix.
* K4 advanced to 1045/1199 while K8 remains 1198/1199 and K1 has not started. Telepathy agreement remains
  18 TP / 16 NO with its engine PID live. The combined-tree Telepathy build reached 271/521 objects; the cast-trigger
  and viewer builds still await lane admission. No gate reached a terminal verdict at this checkpoint.

## 78. Codex continuation (2026-12-14 16:07 UTC)

* **The viewer seed-21 diagnostic now covers every half-turn digest input.** The previous WIP printed only the
  hand, top five library cards and graveyard, which could miss a changed library tail, exile, battlefield state,
  life or turn number. `wip/duel-viewer-c15` is pushed and clean at `fb97535d5`. A shared, default-off
  `HalfTurnDiagnostic` prints the full ordered hand/library/graveyard/exile numbers, battlefield
  number/controller/tapped/damage/fade values, life, poison, turn, and the computed `HalfTurnDigest`, plus search
  count, stacked-top card and stack size. Both in-process and split sites call the same formatter on B's real state.
  The scratch `viewer_c17/analyze_diag.py` now checks and compares those fields; `py_compile` and `git diff --check`
  passed. This is **unbuilt and unverified**.
* The old viewer diagnostic watcher and its analyzer were stopped **before lane admission** (their build log was
  empty), and the source-pinned chain was restarted on `fb97535d5`: `viewer_c17/diag.sh` PID **796804** waits for a
  two-slot Release `mtg` build; `viewer_c17/analyze_after.sh` PID **796853** waits on that parent. Their shell syntax
  passed. Earlier viewer watcher PIDs in sections 42/67 are superseded. The live viewer server in the primary tree
  was not touched, and the viewer WIP has no modified or untracked references.
* The required reference safety scan passed again at 16:12 UTC across **114** checkouts/worktrees: every untracked
  or modified reference is protected on origin or the autosave branch. K4 reached 1052/1199 while K8 remained
  1198/1199 and K1 0; the Telepathy agreement and the source-pinned viewer watcher remained live.

## 79. Codex continuation (2026-12-14 16:19 UTC)

* **A paired duel A/B for the play-changing cast-trigger fix is prepared and waiting.**
  `build/scratch/duel/castleg/ab/after_gates.sh` PID **804900** waits for the cast-legality build/units,
  the exact-tree primary control binary, and S1's 63-duel migration identity gate. It pins WIP `c60379152`,
  source tree `3f5d54dff0ffb52bc347569742cb1eafbb754158`, and SHA-256
  `adac18e8eaf758c8b0f46b24427bb858c3e47cc10ae6a74ddcb272a99610a9ff` of the fixed S1 300-game manifest
  (15 K4 games for each of 20 opponents). It copies both binaries to persistent scratch, checks Release/version/source
  provenance, then serializes the 300-game baseline and candidate batches under `BOX.lock`. It does not run before
  its parents pass. Shell syntax passed; the watcher was observed live with all three parents live.
* `castleg/ab/report.py` requires exact 300 `.wins` and `[duel]` rows per arm, checks each job's seed/index and the
  batch's combined two-side digest, then writes per-deck EE gains/losses/CPU and a JSON list of games whose result,
  state summary or decision digest moved. It does **not** call a play change a pass: changed games need trace review
  before landing. `py_compile` passed, an absent-batch preflight was rejected, and a synthetic 300-pair fixture with
  one changed result produced exactly one listed move and the expected 0/1 EE gain/loss count. The combined-digest
  formula was also checked against an existing real S0 duel `.wins`/`[duel]` pair and matched byte for byte. No real
  A/B batch has run. At this checkpoint K4 is 1065/1199, K8 1198/1199, K1 0; Telepathy agreement 18 TP / 16 NO; the combined-tree
  Telepathy build reached 321/521 objects.
* **Remaining projection-protection limit:** `ProtectedFromSource` deliberately ignores `def_absent` projections,
  and `DuelChannel::Snapshot` currently bakes shroud/hexproof but not protection. Thus the cast-trigger WIP's
  protection check covers real permanents (including a controller's own Progenitus), not an opponent's projected
  Progenitus. This is the existing R2-4 channel gap in `duel-audit-round2.md`; it requires a separate projection
  transport fix and is not evidence that the cast-trigger A/B is complete.
* The required reference safety scan passed at 16:27 UTC across **114** checkouts/worktrees: every untracked or
  modified reference is protected on origin or the autosave branch. K4 had reached 1074/1199 with K8 1198/1199
  and K1 0; no paired cast-trigger A/B batch had begun.

## 80. Codex continuation (2026-12-14 16:34 UTC)

* **R2-4 projected protection has an isolated follow-on WIP.** `wip/duel-protection-projection` is pushed and clean
  at `64f7014ce` (`554e0dcff` plus the required wire names), based on cast-trigger legality `c60379152`.
  `DuelChannel::Snapshot` now bakes printed protection
  into seven internal card-mask bits on the vanilla projection. `ProtectedFromSource` reads those bits for
  `def_absent` targets and still reads the card definition for real permanents. The card mask already travels through
  `DuelWire` and the state keys, so this does not grow `Permanent` or change the wire shape; `DuelWire`'s
  exhaustive keyword-name table has the seven new names. A focused test checks the codec round-trip and projected
  Progenitus, Auriok Champion, Goblin Piledriver and Emrakul against ability and spell sources. This is
  **unbuilt and unverified**; the source-pinned gate `projprot/after_castleg.sh` (PID **821290**) waits for the parent
  cast-legality gate, then queues Release `mtg`/`mtg-test`, the focused unit and full units through `box_lane.sh`.
  The source-pinned `projprot/ab/after_gates.sh` (PID **821464**) waits for that gate and the parent cast-legality
  300-pair A/B report. It reuses the parent's candidate logs as its paired baseline, runs the same pinned 300-job
  manifest for the projection child under `BOX.lock`, and invokes the strict report. No duel A/B for this child has
  run; changed games still require trace review before landing.
* The S1 attack path was inspected for the next descriptor point. Attack triggers resolve at many separate inline
  sites in `GameEngine::RunCombat`, including token creation, land search, damage, and targeted attachment. A point
  around the entire attack batch would expose the wrong stack timing and cannot meet S1's per-object
  `CanStillResolve` contract. The next S1 child must open descriptors at individual resolution sites and re-find
  each source and target after a response. Existing S1 hook, upkeep, damage and native cast-trigger gates remain
  queued; no S1 child has landed.
* The reference safety scan that began before this new worktree passed across 114 checkouts. A second scan after
  the worktree was added passed at 16:45 UTC across **115** checkouts/worktrees; every modified or untracked
  reference is protected on origin or the autosave branch. At that checkpoint K4 was 1095/1199, K8 1198/1199,
  K1 unstarted; the Telepathy agreement and combined build, viewer diagnostic, cast-legality gate and both
  projection watchers remained live. No new terminal gate result was available.

## 81. Codex continuation (2026-12-14 16:56 UTC)

* **The first S1 inline-trigger descriptor is an isolated WIP, not a landed S1 gate.**
  `wip/duel-s1-ardenn` is pushed and clean at `daad409c1` (`ceb0dd662` plus human target preservation), based on the still-unlanded native cast-trigger child
  `86b82d53b`. Ardenn's beginning-of-combat trigger now snapshots its source, opens a virtual `Triggered`
  `PrioritySite::Kind::InlineTrigger` with its selected permanent target (or a legal player target when no pieces
  will move), and rechecks the permanent target at resolution (CR 608.2b). If priority changes the board, the
  provider recalculates which attachments to move while keeping the target fixed; the source's departure does not
  erase its already-created trigger. The live `GameEngine` drops a committed line after a changed response.
  Initial target enumeration also excludes protection from the source, beside shroud. Three focused units cover
  target removal, source departure, a zero-attachment trigger's priority point, and a human-clicked target that
  moves no pieces. The existing no-response
  Ardenn resolution stays on the shared executor/rollout body. A read-only merge-tree preflight against the
  current docs-only primary tip passed, but this child has **not built or passed units or identity**.
* `s1ardenn/after_cast.sh` PID **833636** pins `daad409c1` and waits for the source-pinned S1 cast-trigger gate.
  It then queues Release `mtg`/`mtg-test`, `Duel S1:*` units and full units in the small lane. The separate
  `s1ardenn/id/after_units.sh` PID **833884** waits for that build and runs the fixed 23-job goldfish/control
  identity set against the exact parent binary, checking provenance and exact `.wins` coverage/equality. Its
  manifest SHA-256, shell syntax and Python syntax passed; a missing-arm preflight correctly failed. The 300-duel
  S1 identity and split-process gates still belong to the completed S1 package, after the remaining descriptor
  sites are implemented. No S1 point or response menu has landed from this child.
* The required reference safety scan passed at 17:02 UTC across **116** checkouts/worktrees, including the new
  Ardenn child: every modified or untracked reference is protected on origin or the autosave branch. The
  source-pinned Telepathy agreement, combined-tree build, viewer diagnostic, cast-trigger legality and S1 gates
  remained live without a new terminal verdict; K4 was 1105/1199, K8 1198/1199, K1 unstarted.

## 82. Codex continuation (2026-12-14 17:12 UTC)

* **The Xenagos beginning-of-combat trigger is an isolated S1 child, pending gates.**
  `wip/duel-s1-xenagos` is pushed and clean at `720a14790` (`7641ce8c3` plus preservation of the prior
  projected-source scan in rollouts), based on the still-unlanded Ardenn descriptor
  `daad409c1`. `FireXenagosCombat` snapshots each source, exposes a virtual `Triggered` inline descriptor with
  the selected creature's stable card number, and re-finds that target after priority. A target that left, changed
  controller, ceased to be a creature, or acquired shroud or protection causes the trigger to fizzle; a legal
  target's power is read after responses. A departed Xenagos source does not erase its trigger. A changed response
  drops the live executor's committed line. Two focused units exercise target removal and source departure with a
  post-response power change. This child has **not built or passed units or identity**.
* `s1xenagos/after_ardenn.sh` PID **844699** pins `720a14790` and waits for the Ardenn gate before queuing
  Release `mtg`/`mtg-test`, focused `Duel S1:*` units and full units in the small lane.
  `s1xenagos/id/after_units.sh` PID **844807** waits for those units, then checks binary provenance and exact
  `.wins` identity on the fixed 23-job goldfish/control manifest against the exact Ardenn parent binary. Both
  watchers are live, with no result yet.
* At this checkpoint the K batch remains the sole big run under `BOX.lock`. Its last observed counts were K4
  1112/1199, K8 1198/1199, K1 unstarted. The Telepathy agreement process, combined-tree build, viewer diagnostic,
  cast-trigger legality and projection-protection watchers also remain live without terminal verdicts. The
  required reference safety scan passed at 17:19 UTC across **117** checkouts/worktrees, including Xenagos: every
  modified or untracked reference is protected on origin or the autosave branch.

## 83. Codex continuation (2026-12-14 17:28 UTC)

* **S1 attack damage has a further isolated child, pending all gates.**
  `wip/duel-s1-attack-damage` is pushed and clean at `091e36c5d` (`b7b4b0e7b` plus the lethal boundary),
  based on Xenagos `720a14790`.
  `ApplyAttackTriggerDamage` snapshots every declared source and its damage before opening one virtual `Triggered`
  `InlineTrigger` descriptor per attack trigger, with the defender as its player target. A response may remove an
  attacker without erasing its already-created trigger or shifting the later sources. The live executor re-finds
  surviving attackers by card number after a changed response before resolving later combat effects, and drops its
  committed line. Rollouts call the shared helper with `live=false`; goldfish uses `live=true` with a null hook.
  The live site also stops after lethal trigger damage before the next trigger can get priority (CR 704.5a).
  Two focused `Duel S1:*` units check source removal during the first of two Inferno Titan priority points,
  descriptor order and targets, both damage resolutions, and the lethal boundary. This source has **not built
  or passed units or identity**. A read-only merge-tree preflight against the docs-only primary tip passed.
* `s1attackdmg/after_xenagos.sh` PID **856786** pins `091e36c5d` and waits for Xenagos to pass before queuing
  Release `mtg`/`mtg-test`, focused `Duel S1:*` units and full units. The separate source-pinned
  `s1attackdmg/id/after_units.sh` PID **856860** waits for that gate and then checks binary provenance and exact
  23-job goldfish/control `.wins` identity against the Xenagos parent. Both watchers are live; no result has run.
* The K8/K4 interim report at **1112 common jobs** reads EE wins 475 vs 462, flips +90/-77, paired difference
  +1.2 percentage points (standard error 1.2 points), with K8 using 350.8 CPU-hours against K4's 159.7
  (2.20×). K4 has 1114/1199 completed, K8 1198/1199, K1 unstarted. The full K comparison and K-convergence probe
  remain required before presenting the 4-vs-8 choice to the user. The probe needs a diagnostic source build:
  `main.cpp` and `AIEngine.cpp` currently cap `nc_k` at 16, below the planned K=32 reference.
  Telepathy agreement remains at 34/36 `.wins` with its process live. The combined Telepathy tree's Release
  `mtg`/`mtg-test` build passed (`tpfeature/build.DONE=0`); its full units are queued behind older lane work.
  The Telepathy/viewer integration tree's build has started, while the viewer seed-21 diagnostic and the other
  queued gates have no terminal verdict. The required reference safety scan passed at 17:36 UTC across **118**
  checkouts/worktrees, including this child: every modified or untracked reference is protected on origin or the
  autosave branch.

## 84. Codex continuation (2026-12-14 17:45 UTC)

* **Correction: the S1 attack-damage child must not land on its current design.** A source audit found a
  cross-helper trigger-existence bug that the child's focused tests and 23-job identity cannot detect. All triggers
  from one attacker declaration exist before the first one resolves. The current engine's ordered attack helpers
  discover their sources from the live `atk_idx`. If a response to an Inferno Titan damage trigger removes an
  attacking Tectonic Giant, `ApplyAttackModalTriggers` later sees no Giant and silently loses its already-created
  trigger. The same issue occurs if a proposed Beastmaster Ascension priority point removes a Titan before its
  damage helper runs. `RefindAttackers` is correct for later combat participation but not for trigger existence.
  The design now states the required declaration-time snapshot across helper categories in
  `docs/design/duel-stack-priority.md` section 3.3, with both cross-helper cases as required tests.
* The source-pinned attack-damage build and identity watchers (old PIDs **856786**, **856860**) were stopped before
  their parent Xenagos gate finished; `s1attackdmg/STOPPED` records the reason. The pushed
  `wip/duel-s1-attack-damage` at `091e36c5d` remains an **unsafe prototype, not a landing candidate**. A proposed
  quest-trigger child was never committed or pushed; its draft diff is retained only at
  `build/scratch/duel/s1quest/prototype.patch`, and its worktree and local branch were removed. The Xenagos
  before-attackers child remains source-pinned and queued. The next attack S1 implementation must create the
  complete trigger set at declaration, then resolve descriptors in the approved order without re-deriving whether
  each trigger exists from the live battlefield.
* At this checkpoint Telepathy agreement is still 34/36 `.wins`, the combined Telepathy Release build passed but
  its full units remain queued, the Telepathy/viewer integration tree has built 98/497 objects, and K4 reached
  1122/1199 (K8 1198/1199, K1 unstarted). The required reference safety scan passed at 17:50 UTC across
  **118** checkouts/worktrees after the temporary quest worktree was removed: every modified or untracked reference
  is protected on origin or the autosave branch.

## 85. Codex continuation (2026-12-14 18:05 UTC)

* **Same-state K convergence has an isolated diagnostic source, pending its build and identity gate.** Worktree
  `.claude/worktrees/duel-nck-convergence`, branch `wip/duel-nck-convergence`, commit `d231d55e9` adds
  `MTG_NCK_CONVERGENCE_PROBE` (default off). With both duel sides set to K32 and an explicit response-window K4,
  each live main-phase decision is independently solved at K4, K8, K16 and K32 on the same state and joint-sample
  prefix; the K4 choice is played. The diagnostic line includes the job, side seed, turn, pre/post phase, and exact
  hex-encoded chosen root keys. The batch parser, in addition to `AIEngine.cpp`, had a K16 cap and now accepts K32;
  the viewer's `main.cpp` cap is unchanged because this probe is batch-only. The probe rejects a manifest without
  both K32 sides and explicit `fov_window_k=4`.
* Scratch inputs and reporter are under `build/scratch/duel/nckconv/`. `make_manifest.py` selects the first two K4
  source jobs per opponent deck by name, without inspecting outcomes, yielding **40 fixed jobs**. The manifest SHA256
  is `d0a4b2af8a2d2029528a83f5428dbad6ece005c68e5c9d4d14074edb1260d7be`. `report.py` reads the
  exact keys per job and checks that seed belongs to that job; it reports K4/K8/K16 agreement with K32 and can
  require complete `.wins`. A one-job K4-vs-probe identity pair is also fixed. The source-pinned small-lane Release
  `mtg`/`mtg-test` build and focused NC-K units are queued in `nckconv/gate.sh`; the identity watcher waits for them.
  No probe result or parity verdict exists yet. The big K A/B still holds BOX.lock, so do not launch the 40-job
  probe until it frees. For the one-job identity, compare `.wins` byte-for-byte; if it fails, inspect whether the
  K32 forecast preparation or shadow solves changed the K4 played trajectory before running the larger probe.
* The K A/B interim report advanced to **1131** paired K8/K4 duels: EE wins 486 vs 475, a +1.0 percentage-point
  paired difference (standard error 1.1 points), with K8 using 2.19× CPU. K4 had 1132/1199 done, K8 1198/1199,
  K1 unstarted. This is not a final K selection; await complete K1 and K4, then use
  `build/scratch/duel/nckK/final_report.py --require-complete` before advising the user.

## 86. Codex correction (2026-12-14 18:08 UTC)

* **Use the existing broad K probe, not the new 40-job diagnostic.** Section 85 overlooked the already prepared
  `wip/duel-kprobe` workflow documented in sections 33, 45 and 50. That workflow has a stronger 100-real-state plan
  across all 20 decks and turns 2-5, four K arms with equal starting-state sample keys, PGO source and binary checks,
  and a strict report by deck and K32 choice kind. Its PGO watcher PID **657272** and broad-run watcher PID
  **657589** are live, source-pinned at `f7ac4dc3d`, and wait for the complete K A/B marker. Their scripts and
  stopped/complete markers are under `build/scratch/duel/kprobe/`. The separate `nckconv` build and identity
  watchers were stopped before the build started; `nckconv/STOPPED` records the reason. Its pushed WIP branch
  `d231d55e9` is **unbuilt and unvalidated**, and the 40-job manifest must not be run. Keep the existing broad
  workflow as the K convergence gate.
* Telepathy's source-pinned agreement advanced to **35/36** `.wins`; only
  `NO__creature_giving__e003_g04n` remained at this checkpoint. The Telepathy/viewer integration Release build
  was still live. No verdict from either has changed the landing order.

## 87. Codex continuation (2026-12-14 18:18 UTC)

* **The current-primary Telepathy/viewer landing tree is prepared, not landed.** Read-only `git merge-tree` found
  two conflicts between `feature/control-mode` and `wip/duel-tpviewer-int`: adjacent insertions in
  `src/cards/CardDatabase.cpp` (S0 census classifier versus Telepathy's revealed-hand registry), and adjacent tests
  in `test/unit/test_duel_human.cpp`. New branch/worktree `wip/duel-tpviewer-landing` at pushed commit `fc67fc860`
  applies the integration branch's result as a **single-parent commit** on primary `58a198475`, preserving both
  sides of each conflict. The source diff passes `git diff --check`; this is a prepared linear integration, not a
  test verdict. The source-pinned Release `mtg`/`mtg-test` build and full units are queued in the small lane at
  `build/scratch/duel/tpviewer_landing/gate.sh` (PID **880194**), recording `build.DONE`, `units.DONE`, `ALL.DONE`
  or `STOPPED`. Its source tree is `da483f48fac65a02801132c855145d62a1978814`.
* The original `wip/duel-tpviewer-int` build remains pinned and live; do not edit it. The prepared landing tree
  does not replace the outstanding viewer seed-21 diagnostic, split/in-process route parity, the Telepathy agreement
  verdict, or its duel A/B and full unit gates. At this checkpoint the agreement had 35/36 `.wins`, K4 1137/1199,
  K8 1198/1199 and K1 unstarted. The earlier 119-worktree reference safety scan passed at 18:11 UTC; a scan after
  adding this landing worktree is still required before the session ends.

## 88. Codex continuation (2026-12-14 18:29 UTC)

* **S1 attack-trigger declaration batch is specified at the helper boundary.** A read-only audit of
  `GameEngine::CombatPhase` and the shared attack helpers found 27 named pre-damage helpers plus
  `FireUtvaraAttackTokens`, which is still fired inside `ResolveCombatDamage` although it triggers at declaration.
  The expanded section 3.3 of `docs/design/duel-stack-priority.md` inventories the helper groups and requires one
  immutable declaration-time ledger before the first attack-trigger priority point. It must include nonattacker
  watcher sources (Beastmaster Ascension, Militia's Pride, Raggadragga, Harbin, Adeline, attached Adaptive Omnitool,
  and Utvara Hellkite), not only attacker cards. The descriptor migration must preserve a fired trigger when its
  source later leaves, re-check resolution targets, and move Utvara's token resolution before `AfterAttackers` in a
  separate behavior-changing commit with a goldfish/rollout digest audit. Cross-helper and watcher-removal tests
  are explicit. No attack-hook source was changed; the unsafe `wip/duel-s1-attack-damage` remains stopped.
* The prepared Telepathy/viewer landing build remains queued, the source-pinned viewer diagnostic and S1 children
  remain queued, Telepathy agreement is still on its 36th game, and K A/B remains live. The required reference
  safety scan after adding the 120th worktree passed at 18:25 UTC: every modified or untracked reference is
  protected on origin or the autosave branch.

## 89. Codex continuation (2026-12-14 18:40 UTC)

* **Telepathy parity on the prepared landing tree is queued after its build and full units.**
  `build/scratch/duel/tpviewer_landing/parity.json` is the eight `PAR__` jobs from the previously passed
  52-job Telepathy gate: four matched in-process/split pairs. A config check confirmed each pair differs only in
  its route name and `duel.proc="split"`. Manifest SHA256:
  `701da9cfcfa989f7b5e4e1d69e12776d0e3622246d295304f40b66fe7d46eede`; cards JSON matches the landing
  tree at SHA256 `32973138d1b73adbf30791a7cd31668659d21f411bc9125c6f4189797c5e6ea5`.
  `tpviewer_landing/parity.sh` PID **895501** pins source `fc67fc860`, waits for the source-pinned landing build and
  units (`ALL.DONE`), then runs these eight jobs with traces in the small lane. The strict
  `verify_parity.py` requires exact job and `.wins` coverage, matched game index and result, all four matching
  `.wins`/`[duel]` result fields/forecast-line streams, and exactly four zero-gap split rows. It passed the earlier
  52-job fixture's four pairs and rejected an altered split `.wins`; `py_compile` and `bash -n` passed. Results will
  be `tpviewer_landing/parity/{DONE,verify.DONE,report.txt,provenance.txt}` and `parity.ALL.DONE`, or
  `parity.STOPPED`. No landing-tree parity result exists yet, and the separate seed-21 viewer route gap remains open.

## 90. Codex continuation (2026-12-14 18:44 UTC)

* **Goldfish/control identity on the prepared landing tree is queued after its build and full units.**
  `build/scratch/duel/tpviewer_landing/identity.json` contains the exact 23 `ID__` jobs from the pre-Telepathy
  gate, with SHA256 `a2cda0593892ce0b217c12b6efd25b3dfabf06d6775cbb88feb03aad53d5f8df`.
  The source-pinned `identity.sh` watcher PID **898382** checks landing commit `fc67fc860`, clean source,
  manifest and cards hashes, waits for landing `ALL.DONE`, then runs the 23 jobs in a two-slot small lane.
  `verify_identity.py` requires exact 23-job coverage, game counts and indices, and byte-identical
  outcome/play-digest `.wins` against `build/scratch/duel/tpland2/y/`. It passed the historical candidate
  fixture and rejected an altered digest; `py_compile` and `bash -n` passed. Results will be
  `tpviewer_landing/identity/{DONE,verify.DONE,report.txt,provenance.txt}` and `identity.ALL.DONE`, or
  `identity.STOPPED`. No landing-tree identity result exists yet. The parity watcher is also still waiting
  for the landing build. At this checkpoint Telepathy agreement remains 35/36 games, and K A/B is
  incomplete (K4 1151/1199, K8 1198/1199, K1 unstarted).

## 91. Codex continuation (2026-12-14 18:49 UTC)

* **Fresh K4 Telepathy/NO agreement is complete and strictly verified.** The source-pinned 36-job batch has
  `candidate/ag/DONE=rc=0`; `strict.DONE=rc=0` requires all 18 TP and 18 NO jobs, exact `.wins`/`[duel]`
  coverage, complete traces and parsed agreement records. `report.DONE=rc=0` and
  `paired_report.DONE=rc=0` produced `report.txt`, `paired_report.txt` and `paired_games.csv`. Across the
  18 matched seeds, informative draw-step probes have first-action agreement **180/213 TP (84.5%)** versus
  **56/230 NO (24.3%)**, and whole-turn agreement **146/213 TP (68.5%)** versus **16/230 NO (7.0%)**.
  The paired game-rate differences are +60.6 points (descriptive 95% interval +54.6 to +66.7) and
  +62.5 points (+53.8 to +71.2), respectively; probe counts differ after play diverges. With revealed,
  fully known hands and no private top, model and oracle match in **164/174 (94.3%)** probes. The ten
  residual model/oracle mismatches need information-root-cause review before claiming exact agreement;
  the report also flags 29 TP `engine:other` and one `info:other` model/real disagreements for review.
  This is strong positive information-test evidence, not a landing decision by itself.
* **The prepared landing tree has a 21-job non-Telepathy duel smoke queued.** `tpviewer_landing/on.json`
  copies the exact `ON__` jobs from the previously passed 52-job gate; SHA256
  `d685ab95c0308423dc8a33555cde3b50ac3d5ec7ba1d29382974f75486773735`.
  Source-pinned `on.sh` PID **902338** waits for landing build/full units, then runs in the two-slot
  small lane. `verify_on.py` requires 21 exact `.wins` and `[duel]` rows, correct game indices,
  byte-identical outcome/play digests and identical deterministic duel fields against the old
  `tpland2/y` baseline. It passed the historical candidate fixture, rejected an altered duel digest,
  and passed `py_compile`/`bash -n`. `on.ALL.DONE` or `on.STOPPED` will record the result; it has
  not run yet. The current landing build, its goldfish identity, and split parity also remain queued.
* The reference safety scan passed across **120** checkouts/worktrees at 18:46 UTC: every untracked
  or modified reference is on origin or the autosave branch. The original integration build's old
  `build.DONE=rc=1` predates its `ExportJsonOf` fix; the corrected `build2.log` is live and reached
  264/497 objects at 18:48 UTC. Do not treat the old marker as a fresh failure.

## 92. Codex continuation (2026-12-14 18:54 UTC)

* **The ten remaining revealed-hand K4 model/oracle gaps are traced to private information.**
  `build/scratch/duel/tpland2/candidate/ag/review_known.py` enumerates the exact ten informative TP probes
  with `rev=1, hm=0, kt=0, mo=0` and checks their corresponding duel traces. Five have main-phase
  Enchantress's Presence draws before the different choice; two have Ponder/Brainsurge draws, one
  Silvergill Adept's draw, one Unpredictable Cyclone's private-library reveal, and one the active
  player's private London-mulligan bottom. The script passed and wrote `known_review.txt` (SHA256
  `3b26e376187765b6589870b371429f7f41404ed388cf5ad2b2e7a3dbd47407dc`). This closes
  the specific ten-case information review; it does not make the K4 cold oracle a perfect replay.
* The final K4 numbers and limitations are now in `docs/design/duel-nc.md` section 7.8.2 on pushed
  `wip/duel-telepathy-land2` commit **`da1467c3d`**. The design table distinguishes model/real,
  model/oracle, and oracle/real agreement: K4 oracle/real whole-turn agreement is 180/213 TP and
  190/230 NO, and the report flags 29 TP `engine:other` model/real discrepancies for separate
  diagnosis. The Telepathy information test is positive and its 36-job completeness gate passed;
  the viewer integration and landing-tree build/identity/smoke/parity gates must still pass before
  landing. Transplant the 7.8.2 design section to the prepared landing tree **after** its pinned
  build/gates finish; do not edit the source-pinned landing worktree while its watchers are live.

## 93. Codex continuation (2026-12-14 19:01 UTC)

* **A Telepathy-only current-primary landing candidate is prepared.** This keeps the validated
  information fix movable while the viewer's seed-21 route divergence remains unresolved. New
  worktree `.claude/worktrees/duel-telepathy-primary-landing`, branch
  `wip/duel-telepathy-primary-landing`, is pushed at single-parent commit **`8d9fe6db4`** on
  primary `b10ee854f`. `git merge --squash` of `wip/duel-telepathy-on-feature` onto that primary
  produced tree `3a1f505303874d7007784facfba9b788c51cbd70`, exactly the prior read-only
  `git merge-tree --write-tree` result. The final candidate also includes the new 7.8.2 K4
  design section from `da1467c3d`; its tree is `1f885a81029c1ee4414bb51e19e99a9976ec38b7`.
  `git diff --check` passed and the worktree was clean after push. The Telepathy source package's
  `candidate/full.ALL.DONE`, full units, 52-job comparison, 36-job agreement, strict verifier,
  and paired report all have successful terminal markers on its original source tree.
* The **new-tree landing gate is queued, not passed**: `build/scratch/duel/tpprimary/gate.sh`
  PID **911678** (child lane waiter PID **911757**) pins that commit/tree, clean code, card JSON
  hash, and three exact manifests. It will run Release `mtg`/`mtg-test` build, all units, 23-job
  goldfish/control `.wins` identity, 21-job non-Telepathy duel `.wins`/`[duel]` identity, and
  four Telepathy split/in-process pairs with zero channel gaps and matching forecasts. The
  manifests and strict verifiers were copied from the prepared combined landing gate;
  `py_compile`, shell syntax and all three historical-fixture comparisons passed. Results
  will be `tpprimary/{build.DONE,units.DONE,identity/verify.DONE,on/verify.DONE,
  parity/verify.DONE,ALL.DONE}` or `tpprimary/STOPPED`. No primary landing or viewer restart
  follows until these exact-tree results are reviewed. The combined Telepathy/viewer candidate
  remains separately queued and source-pinned for its own integration and route checks.

* **Viewer integration after a Telepathy-only landing needs a viewer-only delta.** A read-only
  `git merge-tree --write-tree wip/duel-telepathy-primary-landing wip/duel-tpviewer-landing`
  exits 1 because both independently introduced the Telepathy patch; conflicts appear in
  `docs/design/duel-nc.md`, `scripts/duel_agree_report.py`, `src/duel/DuelChannel.h`, and
  `src/duel/DuelSplit.inc`. This is a branch-shape conflict, not evidence of a runtime defect.
  When the viewer route gap is fixed, transplant the viewer-specific diff onto the then-current
  primary tree and revalidate that exact source; do not directly merge these two squash branches.
* The required reference safety scan after adding the new worktree passed at 19:08 UTC across
  **121** checkouts/worktrees: every untracked or modified reference is protected on origin or
  the autosave branch. The corrected combined integration build was still live at 314/497
  objects; K A/B remained incomplete, with K4 1164/1199, K8 1198/1199, K1 unstarted.

## 94. Codex continuation (2026-12-14 19:11 UTC)

* **The strict K final reporter now reads the resumed run's actual logs.** The live K A/B writes
  `nckK/ab/batch.err.iter1` and `.iter11`; there is no merged `batch.err`. Before correction,
  `nckK/ab/rep2.py` used the iteration logs only in partial mode, so its source-pinned
  `report_after.sh` watcher would have failed immediately after `ab/DONE`. The scratch reporter
  now reads all `batch.err.iter*` files in both modes, with a `batch.err` fallback for a
  non-resumed run. `py_compile` passed; partial mode verified 2,363 `.wins`/`[duel]` pairs
  and 1,164 K8/K4 matched jobs without a coverage error; final mode still refuses the live
  batch before `DONE`. A synthetic `DONE` with these incomplete iteration logs reaches the
  final coverage check and correctly fails there, proving it no longer depends on a missing
  merged log. The watcher PID **660966** remains live and will run this corrected strict
  reporter at completion. No K choice follows from partial results.
* A fresh reference safety scan passed at 19:18 UTC across **121** checkouts/worktrees; every
  untracked or modified reference remains protected on origin or the autosave branch. The live
  viewer returned HTTP 200. At that checkpoint the corrected Telepathy/viewer integration build
  had reached 341/497 objects, and K A/B remained partial (K4 1172/1199, K8 1198/1199,
  K1 unstarted).

## 95. Codex continuation (2026-12-14 19:22 UTC)

* **The broad K probe now requires the strict paired K report to pass before planning.** The
  existing source-pinned `kprobe/broad_after_pgo.sh` originally waited for PGO but then
  could proceed even if `nckK/ab/rep2.final.DONE` failed. Its old watcher PID **657589** was
  stopped while it was only sleeping; `broad.STARTED`, `plan2.final.DONE`, and
  `pgo_build.DONE` were absent. The scratch watcher now checks the strict report marker is
  exactly `rc=0`, and stops if reporter PID **660966** exits without that marker or writes a
  failure. `bash -n` passed. It was relaunched as PID **927920**, observed waiting with
  `broad.launch2.log` empty and no `broad.STOPPED`. The original PGO watcher PID **657272**
  remains live and source-pinned. This keeps the 100-state, four-arm workflow; no probe was
  run and no K verdict was inferred.

## 96. Codex continuation (2026-12-14 19:25 UTC)

* **The queued S1 duel identity gate follows the replacement K probe watcher.** Its scratch
  `s1priority/duel/after_kprobe.sh` still checked the stopped broad watcher PID **657589**.
  The old S1 watcher PID **746526** was stopped while only waiting; no `ALL.DONE`, `STOPPED`,
  or batch marker had been written. The script now checks the live broad watcher PID
  **927920**. `bash -n` passed, and the S1 watcher was relaunched as PID **929774** with no
  terminal marker. A search of the duel scratch shell scripts found no other reference to
  PID 657589. This preserves the S1 gate's place behind the K probe without changing its
  pinned source or batches.
* The session-close reference safety scan passed across **121** checkouts/worktrees: every
  untracked or modified reference is on origin or the autosave branch. K A/B remained partial
  at the checkpoint: K4 1,174/1,199, K8 1,198/1,199, K1 unstarted.

## 97. Codex continuation (2026-12-14 19:31 UTC)

* **S1 priority hook source review found no behavioral delta in the queued candidate.**
  On `wip/duel-s1-priority` at `a772b5c32`, an exact-content check against its merge base
  `d2bb20990e` verified that all **11** changed files equal the base after only the intended
  token substitutions: `WindowSite` → `PrioritySite`, `WindowFn` → `PriorityFn`, and whole-token
  `t_window` → `t_priority`. The check covers source and unit tests and avoids changing unrelated
  names such as `t_window_hand_src`. The source-pinned build, full units, identity and split
  parity watchers remain live; this static check is not a gate pass. At this checkpoint K4 had
  1,175/1,199 `.wins`, K8 1,198/1,199, and K1 had not started. The combined viewer integration
  build had advanced to 388/497 objects.

## 98. Codex correction (2026-12-14 19:43 UTC)

* **The S1 watcher restart had also stopped two downstream A/B watchers.**
  `castleg/ab/after_gates.sh` still checked old S1 duel watcher PID **746526**, so it wrote
  `castleg/ab/STOPPED` at 19:22 while all three real parent gates were merely pending.
  `projprot/ab/after_gates.sh` then saw that marker and wrote its own `STOPPED`. Neither
  A/B batch had begun; the directories contained only scripts, reporter fixtures, and the
  stopped markers. The old markers are retained as `STOPPED.stale-old-s1-pid` and
  `STOPPED.stale-parent-pid`. The cast-legality scratch script now checks live S1 watcher
  **929774** and was relaunched as **943184**; the projection-protection child now checks
  **943184** and was relaunched as **943235**. `bash -n` passed for both. Their source-pinned
  parent build/units watchers **780906** and **821290**, and the required control-binary
  watcher **678862**, remain live. Neither new A/B watcher has a terminal marker. A search
  of all scratch shell/Python scripts found no remaining reference to PIDs 746526 or 804900.
  The A/B dependency chain is restored without changing a source-pinned worktree or batch.

## 99. Codex continuation (2026-12-14 19:45 UTC)

* **The strict K paired reporter now verifies logged seeds and the result digest.**
  `nckK/ab/rep2.py` previously checked the `.wins` digest's 16-hex format but did not
  derive it from the paired `[duel]` `a_digest`/`b_digest`; it also checked only `gi`, not
  `a_seed` and `b_seed`, against the manifest. The scratch reporter now checks the full
  `(game_index, seed, duel.seed)` tuple and requires the same 64-bit combined digest as the
  simulator: `(a_digest * 1099511628211 mod 2^64) XOR b_digest`. It accepts a logged draw
  as a valid non-A result. The formula matched an actual K4 `.wins`/`[duel]` pair;
  `py_compile` and partial mode passed on **2,402** completed jobs, including 1,180 matched
  K8/K4 pairs; a deliberately altered `.wins` digest was rejected. This is a verifier
  correction, not a K verdict. Reporter watcher **660966** and the K batch remain live.

## 100. Codex continuation (2026-12-14 19:54 UTC)

* **The split export needs a card-identifier privacy audit before calling the viewer route leak-safe.**
  In both current primary and the prepared combined viewer tree, `FcDiagMembers.inc` includes
  `Player::first_draw_card_number_this_turn` among the scalar members. `HandEntry.h` sets it
  to the actual drawn card's `m_number`; `DuelSplit.inc::ExportJsonOf` adds the scalar patch
  to the public export even when `reveal_hand=false`, and `LocalPeer::ScratchX` applies it
  to the responder's sampled active-state import. The card number is usually private after
  a draw. The current non-hash play check reads only zero/nonzero, but `TurnSolver` also
  folds the exact number into a state key. This proves exposure of the identifier on the
  split wire; it does **not** by itself prove a changed decision or explain seed 21's
  divergent real-state digest. Before claiming the split viewer meets the USER's hidden-hand
  rule, replace or justify this exported identity with a parity-tested public abstraction,
  and audit other scalar members that encode private card numbers. The source-pinned viewer
  builds/diagnostic were left untouched while they run. This does not change the already
  validated Telepathy information test or its separately queued landing gate.

## 101. Codex continuation (2026-12-14 20:02 UTC)

* **The public scratch import also loses active-hand stamp contents while carrying their live stamps.**
  In current primary and the viewer candidate, `FcDiagMembers.inc` lists
  `m1start_hand_turn`, `m1_hand_turn`, `m1_hand_n`, and `combat_hand_turn`, but not
  `m1start_hand_mask`; `m1_hand` and `combat_hand` are `std::array` fields and
  `PatchPut` serializes only scalars, C arrays of arithmetic types, `ManaPool`, and
  `PrepayWildTrue`. `ExportJsonOf` therefore sends the live turn/count fields but
  omits the matching card-number collections. `ImportScratch` starts from a fresh
  `SetupGame` state, determinises it, and `LocalPeer::ScratchX` applies those scalar
  fields afterward. Thus a scratch state can have a current `m1start_hand_turn` and
  zero held-card bits; `HeldSinceMain1` then answers false for every card, unlike a
  model determinised from the real in-process state. The same missing-array shape
  applies to the main-1 condemnation and combat-arrival stamps. This is a concrete
  state-fidelity gap and a **candidate** for route differences, not an established
  explanation for seed 21. The correction must transport only public summaries
  (such as counts and publicly known card identities) and reconstruct stamp state
  on the sampled hand; sending the real masks/arrays would expose private cards.
  Add a split/in-process focused parity test that exercises these stamps before
  claiming the viewer route is equivalent. No source-pinned branch was edited.

## 102. Codex continuation (2026-12-14 20:07 UTC)

* **The corrected Telepathy/viewer integration tree now compiles.**
  `tpviewer_int/build2.DONE=rc=0` followed the full optimized Release build of
  `mtg` and `mtg-test` (497/497 objects). The worktree is clean at pushed
  `wip/duel-tpviewer-int` commit **`c3ea072bc`**. Its `mtg --version` reports that
  commit, `src_dirty=false`, Release mode, and source tree
  `8a8233a680c30848db7806657e157701ce8e931e`; the binary SHA-256 is
  `febd1d5b470bbd0f701ec3a25d609c29ffcdb87fbe5b0c06168a341a458d0300`.
  This closes the prior `ExportJsonOf` compile failure on the original integration
  branch, but is not a unit or parity verdict. The prepared current-primary
  combined landing tree `fc67fc860` has a different source tree because it also
  integrates the S0 census; its own source-pinned build/full-unit, identity, smoke,
  and parity watchers remain queued. The Telepathy-only landing tree is separate
  and also remains queued.

## 103. Codex continuation (2026-12-14 20:13 UTC)

* **The scalar privacy audit also identified a pending Miracle card identifier.**
  `HandEntry.h::NoteFirstDraw` sets `Player::pending_miracle_card_number` to the
  first drawn card's actual `m_number`; `FcDiagMembers.inc` includes it in the
  player scalar list, so `AllScalarsOf` serializes that identifier whenever it is
  live. `GameEngine.cpp::ResolvePendingMiracle` consumes the pending value before
  offering the cast. Whether a nonzero value can occur at a split export point
  still needs a control-flow or trace check; the first-draw identifier from
  section 100 remains a proven wire exposure. Both fields need a public-state
  representation that preserves Miracle behavior without exporting an unrevealed
  card identity. No source-pinned candidate was changed.

## 104. Codex continuation (2026-12-14 20:34 UTC)

* **An isolated split hand-stamp/privacy candidate is queued for validation.**
  `wip/duel-wire-stamps` at pushed commit **`01ff59b99`** (source tree
  `81395543bf279ca8e9f5846d2323414f8901ce79`) changes the split export to
  carry only known hand-stamp card numbers plus hidden-entry counts, and rebuilds
  the stamp fields on the responder's sampled hand. It exports summaries for
  both NC-known settings because the active side and responder can differ. The
  scalar export now sends first-draw presence instead of the actual card number,
  does not export the active side's private stacked-top stamp regardless of
  the exporter's NC setting, and refuses export while a Miracle card identity
  is pending.
  The in-process NC model also reduces first-draw identity to presence; its unit
  test checks two different real first-draw IDs produce the same model stamp.
  This candidate is **not validated or landable yet**. Its source-pinned Release
  `mtg`/`mtg-test` build and full units are queued through `box_lane.sh` in
  `wire_stamps/gate.sh` (PID **982200**). An initial launch failed before lane
  admission because the wrapper invoked non-executable `box_lane.sh` directly;
  its marker is retained as `STOPPED.stale-permission`. The corrected wrapper
  was syntax-checked and is live. A later queued gate was stopped before lane
  admission when source review found the cross-setting stacked-top case; the
  current gate pins the corrected source. Split/in-process hand-stamp parity and a
  broader scalar privacy audit remain required. No source-pinned landing tree
  was edited; K A/B, the viewer seed-21 diagnostic and the existing gates
  remain live.

## 105. Codex continuation (2026-12-14 20:42 UTC)

* **A focused route comparison is prepared behind the wire-stamp build.**
  `wire_stamps/parity.json` contains **24** exact one-game jobs: four established
  duel seeds, `nc_known=on/off`, and in-process / in-process public-scratch
  (`peer_fb`) / split routes. Each route triplet differs only by `proc`. The
  Telepathy starting permanent was removed so these games exercise sampled
  hidden hands. `prepare_parity.py` and `verify_parity.py` passed syntax checks;
  the manifest triplets were independently checked for exact config identity.
  The verifier requires every job and zero split gaps, and requires `peer_fb`
  and split to match in `.wins`, selected `[duel]` fields and forecast lines.
  It reports in-process differences separately because an unknown hand may be
  sampled differently; those differences are diagnostic, not an automatic gate
  pass. The source-, manifest- and cards-pinned watcher
  `wire_stamps/parity_after.sh` (PID **989977**) is live and waits for the
  source-pinned build/full-unit gate (PID **982200**) before taking a small
  lane. No parity result exists yet. This comparison does not replace the
  seed-21 viewer route diagnostic or a focused hand-stamp state test.

## 106. Codex correction (2026-12-14 20:58 UTC)

* **The forecast import was missing the entire public scalar patch.** In
  `DuelSplit.inc::ScratchForecast`, the `ImportScratch` result went directly to
  forecast setup. Unlike `LocalPeer::ScratchX`, it never applied
  `exp["scalars"]`, so the forecast could lack live turn-state fields even
  before the hand-stamp issue. This is a concrete fidelity gap, not a proven
  cause of viewer seed 21. The wire-stamp WIP now applies the scalar patch and
  its privacy-preserving hand-stamp summary immediately after forecast import.
  Pushed `wip/duel-wire-stamps` commit **`288d38359`** has source tree
  `cbda2131ea1cf239b368f3f2a9278599ea1f9863`.
* The earlier wire-stamp build gate PID **982200** and dependent route watcher
  PID **989977** were stopped while still waiting for lane admission; no build
  or comparison output was produced on the superseded source. The corrected
  source-pinned build/full-unit gate **1002665** and route watcher **1002785**
  are live. Their scripts pin the new source/commit and unchanged manifest and
  cards hashes; `bash -n` passed. Historical markers are retained with
  `.stale-forecast-import` names. No terminal validation result exists yet.

## 107. Codex continuation (2026-12-14 21:01 UTC)

* **A one-game field-level forecast-import diagnostic is queued after the
  corrected wire build.** `wire_stamps/fcdiag.json` takes the established
  Merfolk `peer_fb` seed from the 24-job route comparison, sets `fc_diag=16`,
  and keeps NC known-card tracking on. `fcdiag_after.sh` (PID **1005439**)
  waits for source-pinned gate **1002665**, verifies the binary's Release
  provenance against commit `288d38359` and source tree
  `cbda2131ea1cf239b368f3f2a9278599ea1f9863`, then runs the single game
  in the one-slot lane. The diagnostic logs `FcStateDiff` after replacing the
  imported hidden hand/library with the real zones, reducing noise from raw
  hidden-zone sampling. Privacy-sanitized stamps can still differ by design;
  the field report needs interpretation before any fidelity verdict. The
  manifest and card data are hash-pinned, shell/Python
  syntax checks passed, and the watcher is live. No result exists yet.

## 108. Codex continuation (2026-12-14 21:08 UTC)

* **Historical field diagnostics corroborate the forecast scalar omission.**
  The older `viewer_proc/fcdiag/q17/batch.err` has 105 `fc_diag=17`
  field-comparison rows on its then-current source. `m1start_hand_turn` differs
  in 97, `mv_cast_this_turn` in 75, `boundary_dredge_active` in 97,
  `p0.land_entered_this_turn` in 72, and `prepay_wild_true` in 31. These are
  turn-state fields that the old `ScratchForecast` import skipped; the counts
  support the need for scalar application, but they do not prove that the
  corrected import makes every forecast state or viewer route equivalent.
  The new source-pinned field diagnostic from section 107 is required for
  that comparison.

## 109. Codex continuation (2026-12-14 21:14 UTC)

* **Current-primary Telepathy-only integration is structurally clean.** A
  read-only `git merge-tree --write-tree HEAD
  wip/duel-telepathy-primary-landing` exited 0, yielding tree
  `0c9167599aff9089c77afffc34d08eb25ecb7776`. Its `src` tree is
  `c5f4dcf24e0366481edd61f6857f9462ab836ba5`, exactly the pinned
  Telepathy-only candidate source tree; primary changes since its base
  `b10ee854f` touch only this handoff document. This removes a structural
  rebase concern, not the need for its queued exact-tree gates or the shared
  branch's landing procedure.
* A separate read-only merge of Telepathy-only with `wip/duel-wire-stamps`
  reports **one** content conflict, in `DuelSplit.inc::ExportJsonOf`. The
  Telepathy side added `reveal_hand` to `wire::ExportOf`; the wire-stamp side
  added the pending-Miracle check, sanitized scalar count and public stamp
  summaries. The eventual combined source must preserve both. No live
  source-pinned worktree was edited and no combined validation is claimed.

## 110. Codex continuation (2026-12-14 21:15 UTC)

* **The queued S1 priority-hook rename is also structurally clean against
  current primary.** Read-only `git merge-tree --write-tree HEAD
  wip/duel-s1-priority` exited 0, yielding tree
  `13f6b2f19bbcdc080b02a0aef639d477f022e2a4`. Its source tree is
  `380937f64d5b65638d64ba5cfd316ad6fa373f61`, exactly that of the
  pinned S1 candidate. Primary has no gated-path changes since their common
  base `d2bb20990e`. This is landing preparation only: the source-pinned S1
  build/full-unit, 63-duel identity and split-process gates remain pending
  behind the K probe, so no S1 landing is authorized by this check alone.

## 111. Codex continuation (2026-12-14 21:35 UTC)

* **Telepathy/viewer plus wire-stamp integration is prepared on an isolated WIP
  branch.** `/tmp/duel-tpviewer-wire-integration`, pushed as
  `wip/duel-tpviewer-wire-integration` at **`b4aa19199`** (source tree
  `533acd5f5a508b648f644be2e2324eb437ace27a`), applies the wire-stamp
  source/test patch to the current-primary Telepathy/viewer candidate
  `fc67fc860`. The sole three-way conflict in `DuelSplit.inc::ExportJsonOf`
  was resolved by keeping both the Telepathy `reveal_hand` argument and the
  pending-Miracle, scalar-sanitization and hand-stamp changes. `git diff
  --check` passed and the integration worktree is clean. This branch has not
  built or passed dynamic gates yet; neither source-pinned component worktree
  was edited.
* **The integration review found a Telepathy hand-stamp edge.** When the
  viewer's Telepathy reveals the exporter's hand before the viewer's permanent
  appears in the exporter's battlefield, `wire::ExportOf` correctly reveals
  that hand via `reveal_hand`, but the first merged hand-stamp summary still
  counted its unmarked cards as hidden. The integration branch now passes
  `reveal_hand` into `PublicHandStampsOf`, treats a revealed hand as fully
  known only when `nc_known` is on, and passes the export's
  `hand_revealed` bit to both scratch-import restamp sites so the held-hidden
  remapping uses the correct sampled-hand boundary. This is an unvalidated
  source fix; the unchanged wire-only gate cannot verify this interaction.
* **A 12-job Telepathy route comparison is queued for that exact source.**
  `build/scratch/duel/tpviewer_wire/tp_routes.json` has four established
  Telepathy seeds, each run in-process, `peer_fb` and split with identical
  configs apart from the route (checked independently). Its strict verifier
  requires all 12 `.wins` and `[duel]` rows, zero split gaps, and exact
  `peer_fb`/split outcomes, selected digest fields and forecast lines; direct
  in-process differences are reported separately. The source/tree-, manifest-
  and cards-pinned `tpviewer_wire/gate.sh` (PID **1033157**) waits for the
  Telepathy/viewer and wire-stamp build/full-unit gates, then runs its own
  Release build, full units and route comparison within the BOX lane. It then
  repeats the wire-only 24-job non-Telepathy route comparison on the combined
  binary, using the same strict verifier; this covers a concrete interaction
  risk between the two source patches. The source, both manifests and card
  data are pinned. The first watcher was stopped before lane admission when
  this second comparison was added; PID 1033157 runs the final script. Script
  syntax, verifier syntax and manifest shape checks passed. No result exists
  yet. The required reference scan was restarted after adding this worktree.
* A read-only `git merge-tree --write-tree HEAD
  wip/duel-tpviewer-wire-integration` exited 0 at current primary, yielding
  tree `852040a7a65cf98e062be48557f2ad5a97d11f5b`. Its `src` tree is
  exactly the candidate's `533acd5f5a508b648f644be2e2324eb437ace27a`.
  This checks structural landing compatibility only; the queued dynamic gate
  and privacy review still determine whether the source is ready.

## 112. Codex continuation (2026-12-14 22:01 UTC)

* **The combined source now has a focused hand-stamp state test.** Pushed
  `wip/duel-tpviewer-wire-integration` commit **`66aa9d151`** adds a unit in
  `test_duel_nc.cpp` that exercises an exporter hand revealed by the viewer's
  Telepathy while the exporter's own battlefield does not show that revealer.
  It checks the public and hidden stamp summaries with `nc_known` on/off, then
  checks that a revealed hand preserves its public identities without assigning
  a formerly held hidden-library card to it, while an unrevealed sampled hand
  receives the hidden count on sampled card numbers. This targets the gap the
  route parity fixture alone could miss. The source tree remains
  `533acd5f5a508b648f644be2e2324eb437ace27a`; the new test has not compiled
  or run yet. `git diff --check` passed and the worktree is clean.
* The earlier combined watcher PID **1033157** was stopped before lane
  admission to repin the new test commit. `tpviewer_wire/gate.sh` now pins
  `66aa9d151` with unchanged source, manifest and cards hashes; `bash -n`
  passed, and the replacement watcher PID **1055278** is live, still waiting
  for both component build/full-unit gates. No dynamic result exists yet.
* The scalar privacy review did not turn every `scripted_*` state pin into a
  new blocker: `duel-nc.md` section 2.8 explicitly leaves the responder's
  model of the active side's in-turn plan pins as an open item with the current
  behavior retained. The serializer excludes the hand/library containers and
  the hand-stamp arrays from generic scalar export; the targeted first-draw,
  stacked-top and pending-Miracle treatments remain in the candidate. Broader
  dynamic parity and privacy validation remain pending.

## 113. Codex continuation (2026-12-14 22:24 UTC)

* **The 29 Telepathy `engine:other` agreement cases now have a reproducible
  first-difference inventory.** The scratch read-only analyzer
  `tpland2/candidate/ag/review_engine_other.py` reuses the strict agreement
  parser and trace-based response classifier, asserts the historical 29-case
  set, and writes `engine_other_review.txt` (SHA-256
  `e335ec33fa2cfcf60e905326c31f5c2a5b5e04caf011c324cb3d5eb84c86b22f`).
  **20/29** oracle-versus-real disagreements are at the first decision;
  **23/29** are on A's turn. The first differing decisions are 18 land choices
  (16 A, two B), six unequal action-list lengths, four different casts, and
  one mixed cast/land choice. Only two of the 29 have a recorded draw before
  the first differing decision. For a concrete first-action case,
  `TP__cyclone__e000_g09` R1 A, the trace has A's draw directly followed by
  its Temple Garden land; the cold oracle chooses Windswept Heath from the
  same draw-step root. The first-action cases therefore cannot be attributed
  to a draw *within* the replay before their divergence. This describes the
  residual class; it does not establish a warm-engine bug or change the passed
  Telepathy information-test result.
  The analyzer also checks the affected sides' cumulative `[duel-cost]`
  records: all 17 distinct job/sides have `live=0/0/0`, so none began a turn
  with a queued committed line. That narrows, but does not eliminate, engine
  state as an explanation; other carried pins and thread-local context were
  not logged per probe.
* **Next diagnostic for that residual class:** on one fixed first-action case,
  compare the real and cold-oracle root state and decision context immediately
  before the first main-phase choice: carried pins, forecast and
  lookahead switches, blind salt, and root state digest. The agreement probe
  copies X's engine but drops its committed line and runs on a scratch thread;
  its `engine:other` label does not distinguish those mechanisms from an
  unlogged state transition after the draw-step probe. No source-pinned gate
  was edited for this analysis; the existing K, viewer and landing watchers
  remain live without a new terminal verdict.

## 114. Codex continuation (2026-12-14 22:34 UTC)

* **The cold-oracle residual is present in the NO control arm too.** Rerunning
  the existing strict agreement reporter on both arms of the completed
  `tpland2/candidate/ag/batch.err` gives oracle/real whole-turn agreement
  **180/213 TP (84.5%)** and **190/230 NO (82.6%)**. Among informative probes,
  its `engine:other` class is **29/213 TP (13.6%)** and **35/230 NO (15.2%)**.
  These are similar rates in the two arms, whereas model/real whole-turn
  agreement is 146/213 TP versus 16/230 NO. The shared cold-oracle residual
  does not establish a Telepathy-specific information leak. The
  arms follow different turns after their decisions diverge, so these counts
  do not identify the cause or prove the two sets of cases equivalent. The
  exact next diagnostic remains the fixed-case root/context comparison in
  section 113; no source-pinned tree was changed.

## 115. Codex continuation (2026-12-14 22:39 UTC)

* **M1 beginning-of-combat Wave passed its full Release unit suite.** The
  source-pinned, clean `wip/duel-m1-boc` worktree is at `fd05cd7f6`.
  `m1boc/units.DONE` is `rc=0`, and its log reports 4,690/4,690 test cases
  and 3,733,517/3,733,517 assertions passed. The gate remains live in its
  23-job identity batch; its focused Cyclone/Hydras duels and strict
  comparison have no terminal result yet. The unit pass alone is not a
  landing verdict.
* Viewer seed 31 in-process completed with `rc=0` and 29 frames at
  `viewer_c16/model_more/s31_inproc/DONE`. Its split replay is running, so
  route parity still has no seed-31 verdict. The existing seed-21 mismatch
  and queued seed-21 diagnostic remain open.

## 116. Codex continuation (2026-12-14 22:52 UTC)

* **The Telepathy agreement probe has a K-setting mismatch.** The real duel
  sets thread-local `nck::t_k` and `t_sample`/`t_sample_ctx` to K=4 and its
  joint development forecasts immediately around `RunDuelTurn`. The
  draw-step `AgreeProbe` copies the real state and AI engine to a pooled
  scratch thread, but its switch snapshot omits those three thread-local
  values. `NcK.h` initializes `t_k` to 1 on that thread. Thus both the
  model and cold-oracle continuations in the completed 36-job report made
  **K=1** decisions while the actual turns made **K=4** decisions. In
  `TP__cyclone__e000_g09` R1 A, the real `[nc-k]` record reports `changed=1`
  immediately before its Temple Garden choice, while the cold oracle chose
  Windswept Heath. This is a concrete diagnostic mismatch and a plausible
  explanation for some `engine:other` cases in both TP and NO; it does not
  prove how many of those cases disappear when the settings match.
* The existing report still describes its exact historical K1-probe/K4-real
  run, including the large TP-vs-NO information signal. It cannot establish
  a K4-aligned oracle/real agreement rate. Regenerate the 36-job agreement
  under a source-pinned correction that installs the real turn's K and
  forecast-sample context on the scratch thread, then rerun its strict
  verifier before using the agreement rate as a K4 verdict. The separate
  diagnostic worktree is clean and pushed as `wip/duel-agree-k4` at
  `64125e89a` (tree `47e8d354c`), based on the current Telepathy primary
  landing candidate. Its 16-line source change copies the real turn's
  `NcKSamples` vector and K into the pooled probe thread, then restores that
  thread's previous settings. No running landing gate or pinned source tree
  was edited. `git diff --check` passed.
* `build/scratch/duel/agree_k4/gate.sh` passed `bash -n` and is live as PID
  1093562 (two-slot lane child queued). It pins the commit, manifest and
  cards hashes, builds Release `mtg`/`mtg-test` via `build.sh`, runs full units,
  reruns all 36 TP/NO agreement jobs at K4, and applies the strict verifier
  and report. Its stage markers are `agree_k4/{build,units}.DONE`,
  `agree_k4/ag/{DONE,strict.DONE,report.DONE}`, then `agree_k4/ALL.DONE`; a
  failure writes `STOPPED`. No build or dynamic verdict exists yet.

## 117. Codex continuation (2026-12-14 23:07 UTC)

* **The agreement probe also omitted the real turn's blind chooser scope.**
  `GameEngine::RunDuelTurn` installs `AIEngine::BlindRealTurnScope` around
  the whole turn. The probe calls `PlayOutFrom` directly. `TakeTurn` installs
  a narrower chooser while it executes, but `MainPhase` also resolves
  trailing stack entries after `TakeTurn` returns; a Ponder or similar
  reveal there can see a different chooser. The diagnostic WIP now scopes
  `BlindRealTurnScope` around its `PlayOutFrom` continuation, in addition to
  copying the K and sample context. This is a source-path fidelity fix; its
  effect on the 36-job agreement numbers is not yet measured.
* The first `agree_k4` gate (PID 1093562) was stopped **before lane
  admission**: its `build.log` was empty and its only child was the lane's
  `flock` waiter. All three processes exited before the source was edited.
  The clean WIP is pushed at `a1e9ba244` (tree `aa70a0f65`), 19 added lines
  in `DuelRunner.cpp` relative to the Telepathy landing candidate.
  `git diff --check` and `bash -n` passed. The repinned gate is live as PID
  1101866; it has no build, unit or agreement verdict yet. Its existing
  manifest and cards hashes are unchanged.

## 118. Codex continuation (2026-12-14 23:17 UTC)

* **Utvara declaration-time token timing compiled.** The clean, pushed
  `wip/duel-utvara-declare` worktree remains at `007e18db7`.
  `utvara/build.DONE=rc=0` follows all 520 Release build steps for `mtg`
  and `mtg-test`. The focused `Utvara's attack tokens*` test is queued in
  the one-slot lane (PID 1107715); it has no result yet. The dependent
  `followup.sh` waits for that pass, then runs all units, 23-job identity,
  traced Dragons duels, and its strict verifier. This is only a compile
  result, so the timing change is not ready to land.
* The latest strict **partial, no-verdict** K report at
  `nckK/ab/rep2.partial.2309.txt` verified 3,326 completed jobs. Its matched
  subsets were 1,194/1,199 K8/K4 games (+0.84 percentage points EE, 95%
  interval −1.37 to +3.04; 2.13× CPU) and 933/1,199 K4/K1 games (−0.11
  points, interval −2.77 to +2.56; 3.98× CPU). K1, the remaining K4/K8
  outliers, and the broad convergence probe are still live/pending; these
  partial numbers cannot decide the default K.

## 119. Codex continuation (2026-12-14 23:24 UTC)

* **The K4 agreement probe now also matches the real turn's reveal-logger scope.**
  `GameEngine::RunDuelTurn` sets `g_reveal_logger` while the turn resolves;
  the probe's `PlayOutFrom` did not. Effect-level draws and reveals can use
  that logger, so the probe's action trace could omit draw context even where
  the real trace records it. The separate `wip/duel-agree-k4` WIP now scopes
  its local `GameLogger` around `PlayOutFrom`, restoring the pooled thread's
  prior logger afterward. This is diagnostic fidelity; no agreement-rate
  effect has been measured.
* The previous gate (PID 1101866, group 1101866) was stopped **before lane
  admission**. Its build log was still empty, and the gate, lane waiter and
  `flock` child exited before the edit. The WIP is clean and pushed at
  `0d5ba480d` (tree `46953df2a`), now 27 added lines relative to the
  Telepathy landing candidate: K/sample context, blind chooser scope and
  reveal logger scope. `git diff --check` and `bash -n` passed. The repinned
  gate is live as PID 1112683, with its two-slot build child queued; it has
  no build, unit or corrected-agreement verdict yet.

## 120. Codex continuation (2026-12-14 23:39 UTC)

* **The agreement gate's scratch verifier now binds results to the manifest
  and duel log.** `tpland2/candidate/verify_ag.py` previously required all 36
  `.wins` files and `[duel]` rows but checked only game index and the digest's
  format. It now verifies each logged A/B seed against the manifest and
  recomputes the `.wins` digest from the row's A/B digests using the simulator's
  64-bit combine. SHA-256 of the verifier is
  `c5a80350f3ca0b2fc356ac8dd42c378b506d0648e2f058ad8a8636160c03f0c7`.
  The strengthened verifier passed on the completed historical 36-job batch;
  a copied batch with one corrupted `.wins` digest failed at the new check.
  This hardens completeness/provenance for the corrected K4 rerun but does not
  make its still-queued gate a pass. The source-pinned `agree_k4` gate remains
  live as PID 1112683 with no build or agreement marker; no running shell
  script or source-pinned worktree was edited.

## 121. Codex continuation (2026-12-14 23:42 UTC)

* The strict **partial, no-verdict** K reporter verified **3,425/3,597** jobs
  in `nckK/ab/rep2.partial.2341.txt`, with exactly as many `[duel]` rows.
  K8 versus K4 remains 1,194/1,199 pairs, +0.84 percentage points EE
  (95% interval −1.37 to +3.04; 2.13× CPU). K4 versus K1 now has
  1,031/1,199 pairs, +0.48 points (interval −2.07 to +3.04; 3.92× CPU),
  versus −0.11 points on the earlier 933-pair subset. K8 versus K1 has
  1,032/1,199 pairs, +1.55 points (interval −1.21 to +4.32; 8.62× CPU).
  The moving K1 subset and intervals preclude a default-K decision. The
  K batch (PID 4113180) and final-report/broad-convergence watchers remain
  live; the corrected agreement gate (PID 1112683) is still queued.

## 122. Codex continuation (2026-12-14 23:47 UTC)

* **The split public scalar export was carrying private plan pins.**
  `NcModelOf` clears the active side's private `scripted_*` choices before an
  in-process NC responder searches its model. `DuelSplit.inc::AllScalarsOf`
  instead included those scalar choices in `ExportJsonOf`, and both
  `LocalPeer::ScratchX` and `ScratchForecast` applied them to the responder's
  imported state. A source inventory found all **42** fields cleared by
  `ClearPrivatePins` in `FcDiagMembers.inc`; the four other `scripted_*`
  members are containers that `PatchPut` skips. This is both private-state
  exposure on the split wire and a concrete in-process/split model mismatch.
  It is a candidate contributor to viewer parity gaps, not a proven cause of
  the seed-21 divergence. The older `viewer_proc/fcdiag/q17/batch.err` has
  three field-diff rows naming `scripted_upkeep_tutor` (Creature Giving T1,
  Dragons T2, Stompy T2). That run's forecast import omitted scalars entirely,
  so these rows support a live non-default pin at export but do not by
  themselves demonstrate a wire leak in that historical source.
* An isolated child of the Telepathy/viewer/wire integration is clean and
  pushed as `wip/duel-public-pins` at `3bb7b5150` (source tree
  `ca9325e6e`). `PublicScalarsOf` copies the active state, clears the same
  private pins as `NcModelOf`, and then serializes its scalar patch. A focused
  unit checks that states differing in three private pins export identical
  scalars, preserve public turn state, and leave the real state unchanged.
  The source change is only 12 lines in `DuelSplit.inc`; `git diff --check`
  passed. Its source/tree-, manifest- and cards-pinned gate is live as PID
  1125820, queued in the two-slot build lane. It builds Release `mtg` and
  `mtg-test`, runs all units, then the same 12 Telepathy and 24 non-Telepathy
  route comparisons as the parent. `bash -n`, verifier syntax and input hash
  checks passed. There is no build, unit or route verdict yet. Masking all
  public exports may also change legacy NC-off split behavior and adds a
  `GameState` copy per export; route parity and cost need review before
  landing. The running parent integration source remains pinned and untouched.
* A read-only `git merge-tree --write-tree HEAD wip/duel-public-pins` exited
  0, yielding tree `29e09f15e96ae7628526e513f4e4746896e11169`; its `src`
  tree equals the candidate's `ca9325e6e`. This establishes structural
  landing compatibility only. The required reference safety scan passed
  across **125** checkouts/worktrees after this child was added.

## 123. Codex continuation (2026-12-14 23:59 UTC)

* **Legacy NC-off behavior has an isolated paired comparison queued.**
  `public_pins/nc0.json` (SHA-256
  `bed953ebbd20bbf3343c9807de419bad664adaf7ae3cbc7559d1e37a4b21d7cd`)
  selects four existing non-Telepathy seeds and runs each in-process,
  `peer_fb`, and split with `nc=off`; each triplet differs only by route.
  The watcher `public_pins/nc0_after_units.sh` is live as PID **1134679**.
  It waits for passing full-unit markers from both the parent combined tree
  and `wip/duel-public-pins`, then runs the exact 12 jobs on each pinned
  Release binary in the small lane. `verify_nc0.py` requires exact job,
  seed, `.wins`/duel-digest and zero-gap coverage, then reports route and
  parent/child outcome changes plus paired CPU totals. Its synthetic
  complete-arm fixture passed and a corrupted digest failed as intended;
  script syntax and input hashes passed. There is no NC-off dynamic result
  yet. This measures the privacy patch's legacy effect and does not replace
  the queued NC-on Telepathy and hidden-hand route gates.

## 124. Codex continuation (2026-12-15 00:08 UTC)

* **A narrow EE ETB defence is ready for validation.** The current
  `EtbTrigger` site runs before a creature *spell* enters and before its
  inline enters trigger chooses any targets. That is insufficient to defend
  against Foundation Breaker, Shriekmaw, Skyclave or Voracious Hydra by
  guessing their future targets. Massacre Wurm's untargeted −2/−2 trigger
  is different: its affected set can be determined from the board at the
  window. Branch `wip/duel-ee-etb-wurm` at `d1283b7f1` is pushed in
  `.claude/worktrees/duel-ee-etb-wurm`. It offers the existing checked Wave
  save sequence for threatened own creatures, without an immediate blink
  (which would return them before the trigger resolves). It also preserves
  the loop sweep's `after_resolve` entrant exile when composing a sweep and
  save. The focused unit checks the save in both states, the actual Wurm
  debuff resolution, and the combined option's delayed exile. `git diff
  --check` passed. A read-only merge-tree with `wip/duel-public-pins` exited
  0, tree `185f6d4567967428d59f21b41a67ea0fd48fb331`.
* Source-pinned gate `ee_wurm/gate.sh` is live as PID **1142013** behind the
  occupied two-slot lane. It builds Release `mtg-test` and `mtg`, runs the
  full unit suite, and checks 23 goldfish/control `.wins` files byte for
  byte against the S0 baseline. No build, unit or identity result exists yet.
  If it passes, run a paired Creature Giving versus EE A/B with moved games
  traced before landing; the five set3 replays contain no Wurm cast, so they
  cannot establish this feature's play value. The remaining targeted ETB
  saves and Natural Order/Vial puts depend on the S1 trigger descriptor and
  priority sites. The unsafe S1 attack-damage prototype remains stopped.
  The required reference safety scan passed across **126** checkouts/worktrees.

## 125. Codex continuation (2026-12-15 00:21 UTC)

* **The Wurm defence has an exact-parent play A/B queued.** A detached,
  source-pinned worktree `.claude/worktrees/duel-ee-wurm-parent` contains
  `486b16a26`, the direct parent of the Wurm source commit. Its cards JSON
  is byte-identical to the candidate's. `ee_wurm/ab/manifest.json` (SHA-256
  `40ea3e781386eae7d72563b25a790d78b7040c48e55adcd2f540962cd6db4656`)
  selects all 60 K4 Creature Giving seeds from the existing 3,597-job K
  manifest. The two arms use the same named jobs and cards; they differ only
  by parent versus candidate source. Watcher `ee_wurm/ab/after_units.sh` is
  live as PID **1147179**, waiting for the candidate's full-unit marker.
  It then builds the parent Release binary, runs both 60-job arms in the box
  lane with a trace for every game, and invokes `verify_ab.py`. The verifier
  requires exact job/seed/`.wins`/duel-digest coverage, binds each `.wins`
  turn and digest to its `[duel]` row, and requires both traces for every
  changed winner, round, parity or side digest. A complete synthetic fixture
  and a changed pair with both traces passed; a corrupted combined digest,
  missing changed-game trace and corrupted seed were rejected. `bash -n`
  and Python syntax checks passed. There is no dynamic A/B verdict yet.
* The K batch remains live (PID 4113180): at 00:20 UTC K8 has 1,198/1,199,
  K4 has 1,195/1,199, K1 has 1,122/1,199 `.wins`. The final report and
  broad convergence jobs are still waiting; no default-K decision follows
  from these partial counts.
* The required reference safety scan passed across **127** checkouts/worktrees
  after the exact-parent worktree was created.

## 126. Codex continuation (2026-12-15 00:33 UTC)

* **A suspected extra hand-stamp leak was ruled out by the source inventory.**
  `m1start_hand_mask` is absent from `MTG_FCD_GS`, so `AllScalarsOf` cannot
  serialize its raw bit mask. `m1_hand` and `combat_hand` are `std::array`
  members; `PatchPut` serializes arithmetic scalars and C arrays of
  arithmetic values, not those `std::array`s. The split instead sends
  `PublicHandStampsOf`'s filtered public identities and hidden counts, then
  reconstructs the sampled mask on import. No source change was made. The
  queued wire-stamp and public-pin route gates remain the evidence needed
  for actual split/in-process parity; this inspection alone is not a parity
  verdict.

## 127. Codex continuation (2026-12-15 00:38 UTC)

* **The queued S1 beginning-of-combat descriptors need a shared trigger
  snapshot before landing.** On `wip/duel-s1-xenagos`, `GameEngine::CombatPhase`
  opens the Ardenn helper's priority points before calling
  `FireXenagosCombat`; the latter discovers its sources only when called.
  Thus a test hook or future S2 response that removes Xenagos during an
  Ardenn descriptor erases a trigger that already fired at the beginning of
  combat. Pre-Ardenn Xenagos target selection and post-Ardenn power at
  resolution need explicit tests too. The requirement and capture boundary
  are now in `duel-stack-priority.md` section 3.3. This is a source-level
  correctness finding, not a measured play failure: S1 menus at these new points are
  empty for now. Keep the current source-pinned gates untouched, and do not
  land the BOC descriptors until a follow-up branch captures both helpers'
  sources and chosen targets before the first hook, passes focused cross-
  helper tests, and proves null-hook identity.

## 128. Codex continuation (2026-12-15 00:52 UTC)

* **Shared beginning-of-combat capture is implemented on an isolated WIP.**
  `.claude/worktrees/duel-s1-boc-snapshot` at pushed
  `wip/duel-s1-boc-snapshot` **`4f2200a87`** is based on Xenagos's
  `720a14790`. On a real duel turn, `GameEngine::CombatPhase` now captures
  both Ardenn and Xenagos source cards and chosen targets before either
  helper opens priority. The helpers retain their established resolution
  order, use stable card numbers, and read the live board for effect values
  and target legality. Ardenn's attachment subset is recomputed at each
  captured trigger's resolution, even when a prior trigger changed the
  board without a response to this particular trigger. The null-hook path
  chooses each target at its
  previous resolution point, preserving rollout/goldfish decision timing.
  Focused tests cover an Ardenn response removing Xenagos, one removing
  Xenagos's already-chosen target (the descriptor must still open and then
  fizzle), and Ardenn moving Equipment before Xenagos reads live power.
  A fourth test covers a new Equipment piece arriving after Ardenn's target
  choice and joining the subset at resolution. These tests are committed
  but **not yet run**.
* Source-pinned `s1boc_capture/after_xenagos.sh` PID **1172466** waits for the
  S1 Xenagos unit gate, then builds Release `mtg` and `mtg-test` and runs
  focused and full units. `s1boc_capture/id/after_units.sh` PID **1172497**
  follows with strict 23-job goldfish/control `.wins` identity against the
  Xenagos parent, including binary/source and manifest provenance checks.
  Both scripts passed `bash -n`; no dynamic verdict exists. The WIP must
  stay unedited while these pinned watchers run. This branch is not ready
  to land until the gate and identity pass. The required reference safety
  scan passed across **128** checkouts/worktrees after creating this WIP.

## 129. Codex continuation (2026-12-15 00:58 UTC)

* **Telepathy/public-pins and S1 BOC need an explicit hook integration.** A
  read-only `git merge-tree --write-tree wip/duel-public-pins
  wip/duel-s1-boc-snapshot` exited 1 with two content conflicts in
  `src/duel/DuelRunner.cpp` (tentative tree
  `062513c90745f37be7fb222957bf5c825761d03b`). The first is the
  `GenericWindow` signature: keep S1's `duelhook::PrioritySite&`, move the
  Telepathy revealed-hand mark **before** the `site.kind == Window` guard
  (the new S1 priority points also reveal the live hand), then keep
  `AgreeProbe` and legacy menu handling below that guard. Include the
  `AgreeProbe` forward declaration. The second is hook installation:
  install `duelhook::t_priority = &GenericWindow` on every real duel turn for
  S1 descriptors, but set `t_resp = &Y.resp` when **any** of a named legacy
  window, an agreement probe, or a Telepathy-revealed hand needs the context.
  Preserve the Telepathy branch's `x_ai` copy whenever that context is
  installed: `AgreeProbe` reads `r.x_ai` even with an empty window mask.
  Preserve the corresponding S1 `t_priority` cleanup. This is a source-level integration
  plan, not a passing combined build. Each branch still has its own
  source-pinned gates; resolve the conflict on an integration branch after
  their dynamic verdicts, then run combined units and route checks.
  **An auto-merged file also needs a manual API migration:**
  `src/duel/DuelSplit.inc`'s Telepathy wrapper still names `WindowFn`,
  `WindowSite`, and `t_window` in five lines. Convert those to `PriorityFn`,
  `PrioritySite`, and `t_priority`; preserve the wrapper's forwarding to
  its installed inner hook and its cleanup after `Y.Uninstall`. A
  `git grep` of the tentative merge tree found these five stale names plus
  the conflicted `GenericWindow` signature. A clean conflict resolution
  alone would therefore not prove the combined source compiles.
* The K batch remains live at 00:58 UTC with K8 1,198/1,199, K4
  1,195/1,199, and K1 1,176/1,199 `.wins`; the final comparison is still
  incomplete. The separate `m1aria` Release `mtg` compile passed;
  `m1ariamenu/gate.sh` is still building its `mtg-test` target (Ninja PID
  1082552) before its focused and full-unit checks. No queued Telepathy, split viewer,
  Wurm or S1 gate has a terminal verdict yet.

## 130. Codex continuation (2026-12-15 01:06 UTC)

* **Four non-scalar NC plan pins were retained by the in-process responder
  model.** `ClearPrivatePins` cleared 42 scalar `scripted_*` fields but
  omitted `scripted_mihail_pay_choice`, `scripted_boundary_dredge`,
  `scripted_prophets_sac`, and `scripted_combat_reflect`. `PatchPut` skips
  these container types, so split scratch imports did not receive them,
  while `NcModelOf` kept the real active side's choices. The source inventory
  now finds all **46/46** declared `scripted_*` fields cleared, with the four
  containers explicitly reset in isolated child branch
  `wip/duel-private-containers` at pushed **`493f0ce17`**. A focused unit
  creates two active states differing in all four private containers and
  checks that both NC models have empty/unpinned choices without mutating
  the originals. This source and test are committed but not yet run.
* Source-pinned `private_containers/after_public_units.sh` PID **1186839**
  waits for the parent public-pins full-unit marker. It then builds Release
  `mtg`/`mtg-test`, runs focused and full units, checks 23 exact
  goldfish/control `.wins` against the parent with binary/source provenance,
  and runs the 12 Telepathy and 24 wire-stamp route jobs through their strict
  parity verifiers. Script syntax, Python syntax and input hashes passed;
  there is no dynamic verdict. The child worktree is clean and must remain
  pinned while the watcher runs. A read-only merge-tree with the S1 BOC
  branch still has only the two `DuelRunner.cpp` hook conflicts described in
  section 129; the new container clears introduce no additional conflict.

## 131. Codex continuation (2026-12-15 01:13 UTC)

* **The NC privacy audit has an additional stack-rider boundary.**
  `GameState::dies_tuck_pin` is a transient searched Ilharg "may" choice,
  yet `AllScalarsOf` exports it and `NcModelOf` keeps it. More broadly,
  `DuelWire.cpp::StackEntryToJson` sends `dies_tuck`, `legend_keep`,
  `scry_pin`, `browbeat_flip`, `ponder_keep`, `tutor_target`,
  `chosen_float_color`, `land_put_credit`, `devour_count`, and other riders
  on public stack entries, while `NcModelOf` copies the same entries.
  Ponder's keep/shuffle and a tutor's library target are clear examples of
  future private choices; X, targets, alternative costs and other cast
  choices are public. A scalar-only `dies_tuck_pin` clear would
  leave its stack rider exposed. Classify each stack rider at its rules
  choice point and redact private ones in **both** the in-process NC model
  and split public export, with tests of actual stack entries and route
  parity. No source patch for these riders was made in this turn. The
  codec is also used by `StatePatchOf` to round-trip stack changes and by
  `SiteToJson` for response objects. A blanket deletion from
  `StackEntryToJson` would lose the active side's rider values when a
  response patch replaces its stack. Use a public descriptor at the
  visibility boundary and preserve or reattach the real private riders on
  patch application; prove exact patch round-trips before landing. The
  `wip/duel-private-containers` source remains pinned at `493f0ce17`;
  its watcher was restarted unchanged at PID 1186839 after this audit.
* `nckK/ab/rep2.partial.0108.txt` strictly verified 3,588/3,597 jobs:
  K8 versus K4 has 1,194/1,199 pairs, +0.84 percentage points EE wins
  (95% interval −1.37 to +3.04) at 2.13× CPU; K4 versus K1 has
  1,191/1,199 pairs, +0.50 points (−1.93 to +2.93) at 3.65× CPU. This is
  a **partial diagnostic, not a default-K verdict**. The K batch remains
  live with its last Landfall/Hydras/Snow/Merfolk Turns jobs.
* The required reference safety scan passed across **129**
  checkouts/worktrees after the private-container child was created.

## 132. Codex continuation (2026-12-15 01:40 UTC)

* **Stack-rider privacy has a pushed child WIP, not a dynamic verdict.**
  `wip/duel-stack-privacy` at `75683bf3b` in the clean persistent worktree
  `.claude/worktrees/duel-stack-privacy` builds on the pinned private-container
  child `493f0ce17`. `wire::PublicStackEntryToJson` removes searched future
  resolution riders from public stack exports and window-site spell descriptors;
  `NcModelOf` clears the same riders in-process. `ClearPrivatePins` now resets
  `GameState::dies_tuck_pin`, so the public scalar export also drops it. The
  full `StackEntryToJson` remains on `StatePatchOf`, preserving the exact
  authoritative patch; a focused `WindowPatchCheck` asserts that round-trip.
  Public cast choices (X, targets, splice count) remain, as do overloaded
  `tutor_target` encodings for announced burn targets and for Surgical
  Extraction, Life from the Loam, Force of Vigor and Walk the Aeons. A follow-up
  static audit also identified and redacted Galvanic Alchemist's soulbond
  partner, Nova Chaser's champion exile and Expropriate's votes/choice, which
  ride overloaded `chosen_x` and `enchant_target` fields. Focused
  units assert redaction, public cast choices, NC model equality and real-state
  immutability. `git diff --check` and script syntax passed; **the source has
  not compiled or run tests yet**.
* The source-pinned small-lane build and unit watcher for this child is live as
  PID **1206009**, running `stack_privacy/gate.sh`; it queues a Release `mtg`
  and `mtg-test` build, two focused units and full units, with output markers
  under `build/scratch/duel/stack_privacy/`. Two other worktree builds were
  active at launch, so this build is waiting its turn. Route parity, 23-job
  identity and integration with S1 still need separate gates after compilation.
  The `tutor_target`, `chosen_x` and `enchant_target` fields are overloaded;
  their classification is a first audited set, not a claim that every private
  stack choice is now
  classified; audit remaining fields before landing this child. Full stack
  patches intentionally carry exact riders to the authoritative active state;
  only the NC/search and public descriptor boundaries are redacted.
  A separate source-pinned route watcher PID **1207422** waits for the child
  unit gate, then runs the existing 12 Telepathy and 24 wire-stamp jobs with
  strict peer fallback/split parity verifiers. Its input hashes and script
  syntax passed; the route jobs have not run. Results will be under
  `build/scratch/duel/stack_privacy/{tp,wire}/` and
  `routes.{ALL.DONE,STOPPED}`.
  A source-pinned 23-job identity watcher PID **1208620** waits for this child
  and its private-container parent to pass full units, checks both Release
  binary provenances, and requires byte-identical `.wins` under
  `stack_privacy/id/`. Its script syntax, Python syntax and manifest hash
  passed; it has not run the jobs.
* K remains live at K8 1,198, K4 1,195, K1 1,198 of 1,199 `.wins`; the M1
  Aria menu test build had reached 500/520 objects. Neither has a final
  verdict. The reference safety scan passed across **130** checkouts/worktrees:
  every untracked or modified reference is on origin or the autosave branch
  (`build/scratch/duel/reference_safe_20261215_stackprivacy.log`).

## 133. Codex continuation (2026-12-15 01:49 UTC)

* The M1 Aria menu source-pinned Release `mtg`/`mtg-test` build passed at
  520/520 (`m1ariamenu/build.DONE=rc=0`). Its focused `Duel M1:*` test is now
  queued through the small lane (parent gate PID 604123, child lane waiter
  PID 1210753); full units still follow. This is compile evidence, not a
  landing verdict.
* K1 reached **1,199/1,199** `.wins`; K8 remains at 1,198 and K4 at 1,195.
  The K batch is still live at PID 4113180 with no final report or default-K
  decision. At this checkpoint it used about 14 cores and 17 GB RSS; available
  memory was 18 GB, so no second big process was launched.

## 134. Codex continuation (2026-12-15 01:58 UTC)

* **Telepathy/privacy plus S1 has a pushed integration WIP.**
  `wip/duel-s1-tp-integration` at `14df5519f` in the clean persistent worktree
  `.claude/worktrees/duel-s1-tp-integration` is a single-parent squash of
  `wip/duel-s1-boc-snapshot` onto `wip/duel-stack-privacy` (no merge commit).
  `GenericWindow` keeps the S1 `PrioritySite` hook and marks Telepathy reveals
  before the nonlegacy point returns. The real turn installs `t_priority`
  unconditionally and retains the response context and X engine copy for any
  named legacy window, agreement probe or Telepathy reveal. The split
  Telepathy wrapper now forwards `PriorityFn` and uses `t_priority` for install
  and cleanup. A full source/unit search found no `WindowFn`, `WindowSite` or
  `t_window` identifiers; `git diff --check` passed and the integration branch
  is clean/pushed. This resolves the static conflicts from section 129 but is
  **not a compile or parity verdict**.
* A source-pinned Release `mtg`/`mtg-test` build, focused S1/NC/wire units and
  full-unit watcher is live as PID **1214734**, under
  `build/scratch/duel/s1tp_integration/`. Its script syntax passed; it is
  waiting in the small-lane build queue. Parent S1, stack-privacy and Telepathy
  gates still need dynamic verdicts, followed by combined identity and route
  parity checks before this integration can land. The reference safety scan
  passed across **131** checkouts/worktrees: every untracked or modified
  reference is on origin or the autosave branch
  (`build/scratch/duel/reference_safe_20261215_s1tp.log`).
  The combined 12 Telepathy and 24 wire-stamp route watcher is live as PID
  **1216274**; it waits for integration units and then applies the existing
  strict peer fallback/split verifier with zero split gaps, reporting any
  in-process differences separately. The 23-job goldfish/control identity
  watcher PID **1217000** waits for both integration and S1 BOC parent units,
  checks exact Release provenance, then requires byte-identical `.wins`
  against S1 BOC. The scripts and Python verifier passed syntax checks; no
  route or identity job has run.

## 135. Codex continuation (2026-12-15 02:12 UTC)

* **The stack privacy audit found more private choices in overloaded cast
  fields.** `AIEngine::CastSpellFromHand` stamps `chosen_x` for non-X creature
  enter/own-ETB decisions, including a *zero* decline for Felidar Guardian
  and Kitesail Larcenist; `FireOwnEtbTriggers` consumes these only when the
  creature enters. The previous `ClearPrivateStackRiders` named Galvanic
  Alchemist but left the same leak on other creatures. In
  `wip/duel-stack-privacy` now pushed at **`4a1dd6ea0`**, public descriptors
  and the in-process NC model clear `chosen_x` on every pending non-X creature
  spell, preserving announced X on creatures such as Voracious Hydra. They
  also clear that spell's `enchant_target` enter choice, preserving a bestow
  Aura's announced target. The focused wire unit now checks Felidar's zero
  pin, a Hydra X and a bestow target in addition to the prior cases.
  The S1/Telepathy integration child cherry-picked the exact fix and is
  pushed at **`e11153cb2`**. `git diff --check` passed on both branches;
  **neither new source tree has compiled or run tests yet**.
* Both previous source-pinned build gates and their four dependent watchers
  were stopped before editing; their build logs were empty and their lane
  children were waiting for admission. All processes exited. The repinned
  stack-privacy watchers are build/unit **1224522**, route **1224786** and
  identity **1224811**. The repinned integration watchers are build/unit
  **1224579**, route **1224836** and identity **1224860**. All six are live;
  syntax checks passed and both build logs remain empty. Parent gates and the
  K big batch remain live. A new 131-worktree reference safety scan is
  running after these source updates.

## 136. Codex continuation (2026-12-15 02:17 UTC)

* **A separate face-down identity leak remains in the public wire.** The morph
  cast swaps to a synthesized `"<real name> (Face-down)"` card in
  `AIEngine::CastSpellFromHand`. `wire::CardToJson` sends that name unchanged;
  `PublicStackEntryToJson` therefore reveals the real name on the stack, and
  `ExportToJson`/`ViewToJson` reveal it for a face-down permanent. The
  `ExportOf` unseen-pool subtraction also looks up the synthesized name
  against the real mainboard names, so it does not remove that card. This is a
  static finding; no face-down route or wire test has been run. The public
  stack codec also emits `face_up_on_resolve`, the searched immediate-turn-up
  plan, which still needs a public/private classification. A safe fix must
  send a generic public face while preserving an owner-private identity and
  sampling an unknown face in the opponent model. The current privacy and
  integration gates remain pinned and live; neither branch has been changed
  for this finding.
* The K batch remains live with K1 1,199, K8 1,198 and K4 1,195 of 1,199
  `.wins`. The five missing jobs are one Landfall K8 and four K4 jobs (Hydras,
  Landfall and Snow). The force-survival build reached 500/520 objects; the
  M1 Aria focused test is still queued. No terminal verdict is inferred from
  these counts.
* The post-rider-update reference safety scan passed across **131**
  checkouts/worktrees: every untracked or modified reference is on origin or
  the autosave branch
  (`build/scratch/duel/reference_safe_20261215_enter_choice.log`).

## 137. Codex continuation (2026-12-15 02:35 UTC)

* **Face-down privacy has an isolated, pushed WIP, not a dynamic verdict.**
  `wip/duel-morph-privacy` at **`e6bc5871f`**
  (source tree `c3e9ab559b1`) builds on the pinned stack-privacy child in
  `.claude/worktrees/duel-morph-privacy`. A generic vanilla `Face-down
  creature` definition gives a split scratch model a public 2/2 without a
  real-name back-pointer. Public views, exports, stack descriptors, messages
  and permanent edits mask synthesized face-down names; `Snapshot` masks the
  in-process projection, and `NcModelOf` masks the modeled player's
  face-down battlefield/stack objects. The full permanent/stack codecs remain
  available for authoritative state patches. `ExportOf` removes the real
  mainboard name from the unseen pool for a face-down permanent or spell,
  once per card number. Focused wire, NC and split-import tests were added.
  This is a conservative unknown 2/2 model until a public reveal; it does not
  yet sample a possible real face for the opponent's forecast, so Morph
  response quality and route parity still need measurement. A subsequent
  read-only review found that in-process `GenericWindow` builds the responder
  menu from the real active state and `WindowSite` before making its blind
  scoring copy. A face-down spell's real name can therefore still affect menu
  enumeration; the candidate does not close that boundary yet.
* Source review caught that `Card::RehashName` leaves the cached database
  definition pointer intact. The WIP now uses `Card::Rename` when hiding a
  face-down identity and its unit checks the re-resolved generic definition.
  The first gate watcher and lane waiter were stopped while queued, with an
  empty build log, before this correction. The repinned Release build,
  focused tests and full-unit gate is live as PID **1240358** under
  `build/scratch/duel/morph_privacy/`; script syntax passed, but no build or
  test result exists. A 132-worktree reference safety scan is running after
  the new worktree was created.

## 138. Codex continuation (2026-12-15 02:42 UTC)

* The reference safety scan passed across **132** checkouts/worktrees: every
  untracked or modified reference is on origin or the autosave branch
  (`build/scratch/duel/reference_safe_20261215_morph_privacy.log`).
* K4 advanced to **1,196/1,199** `.wins`; K1 is complete at 1,199 and K8 at
  1,198. The batch PID 4113180 remains live. The force-survival Release build
  passed at 520/520 (`m1forcesurvival/build.DONE=rc=0`), but its focused test
  and the M1 Aria focused test are still queued. The stack-privacy, S1/TP
  integration and morph-privacy source-pinned builds remain queued with empty
  build logs. None of these is a unit, route, identity or K verdict.

## 139. Codex continuation (2026-12-15 02:49 UTC)

* **The in-process blind menu boundary is now changed on the Morph/privacy
  WIP.** `wip/duel-morph-privacy` is pushed at **`b9a2b3d2c`** (source tree
  `bcd5380bffd`). `GenericWindow` now constructs its NC model of the active
  state before enumerating the responder's menu, and gives that menu a public
  copy of the pending spell with private resolution riders and face-down
  identity cleared. The same model is used for answer scoring; the real
  `WindowSite` still drives the active player's answer and committed effects.
  This closes the source-level path in section 137 where `CounterOptions`
  read `FactsOf(Def(site.spell->source))` on the real face-down spell. It may
  add model-copy work at a blind window whose menu is empty; dynamic CPU and
  route checks are required before landing.
* The previous Morph build watcher and its lane waiter were stopped while
  queued, with an empty build log, before the source edit. The repinned
  Release build, three focused units and full-unit watcher is live as PID
  **1248115**. Its 12 Telepathy plus 24 wire route watcher is PID **1248370**;
  the 23-job goldfish/control identity watcher against stack-privacy parent is
  PID **1248712**. A separate **six-job Morph vs Merfolk** in-process,
  peer-fallback and split batch is prepared with two seeds and an exact
  peer-fallback/split verifier; its watcher is live as PID **1249548**. The
  targeted batch must be checked for an actual face-down cast in its traces
  before treating it as coverage. All scripts and verifier Python passed
  syntax checks, source/input hashes are pinned, and none of these jobs has
  run. A fresh 132-worktree reference safety scan is in progress.

## 140. Codex continuation (2026-12-15 02:57 UTC)

* **The Morph public export had a second identity leak.** Although its
  permanent and stack cards were masked, `ExportOf` subtracted a face-down
  card's real name from the transmitted `unseen` multiset. A peer with the
  open mainboard could infer the hidden identity from the counts. The split
  importer builds its hidden pool from the deck and public card numbers; it
  does not consume that `unseen` field. The Morph/privacy WIP now leaves
  face-down cards in the transmitted unseen multiset. Its wire unit compares
  the multiset with either of two possible Morph identities and checks both a
  battlefield and a stack case. This is source-level review, not a compiled
  verdict.
* The old Morph gate and all three dependent watchers were stopped while the
  Release build was still queued with a zero-byte log; their lane waiter was
  stopped and verified gone before the source edit. The clean WIP is pushed
  at **`58f8aefe0`** (source tree **`53bfa017ca1`**). Repinned scripts pass
  shell syntax. The live Release/focused/full-unit watcher is PID **1255425**;
  route parity **1255803**, targeted Morph routes **1255805**, and identity
  versus the stack-privacy parent **1255807** wait on it. They have no dynamic
  result yet. The reference safety scan passed across **132**
  checkouts/worktrees: every untracked or modified reference is on origin or
  the autosave branch
  (`build/scratch/duel/reference_safe_20261215_public_menu.log`).
* **The blind Morph model still has an information-set gap.** `NcModelOf`
  determinises the real hidden hand/library after the true face-down card has
  left those zones. `ImportScratch` likewise rebuilds its hidden pool by
  excluding the face-down card's public number from deterministic deck setup.
  Although both paths display a generic 2/2, their hidden-zone composition
  can depend on which Morph card is face down. A common sampler must assign a
  possible Morph identity to the face-down object and put the remaining card
  identities into hidden zones, respecting public known cards. The new wire
  multiset test closes the direct count leak; it does not close this model
  leak. The targeted Morph parity route and CPU gates remain necessary.

## 141. Codex continuation (2026-12-15 03:10 UTC)

* **An isolated blind Morph sampling candidate is pushed.**
  `wip/duel-morph-sampling` at **`33fdac569`** (source tree
  **`578850288f2`**) builds on the unchanged, source-pinned Morph/privacy
  baseline. In NC models, it puts the real face-down card into the pool of
  unrevealed Morph identities, samples which identity the face represents,
  assigns the remaining identities to hidden Morph slots, and leaves the
  face as a generic public 2/2. The same rule is applied to the in-process
  hidden-zone determinisation, projected hidden library, and split scratch
  import. Publicly known hand cards and a known library top are excluded from
  the exchange. A focused test compares two states with the same public face
  and open multiset but swapped real face/hidden-hand identities; it also
  requires both possible hidden outcomes across seeds. This is **uncompiled
  WIP**, not a privacy or parity verdict.
* A source-pinned Release/focused/full-unit watcher for this candidate is live
  as PID **1262742** under `build/scratch/duel/morph_sampling/`; the source
  pin and shell syntax passed and the build is queued with a zero-byte log.
  The baseline Morph/privacy gate remains live as PID **1255425**, also
  queued. The two active Release builds ahead of them are S1 priority and
  cast-trigger legality. The big K batch is still live with K1 1,199, K8
  1,198 and K4 1,196 of 1,199 results. A new 133-worktree reference safety
  scan is running after the isolated worktree was added.
* This candidate deliberately models the face as an unknown current 2/2;
  its forecast does not yet evaluate possible future turn-up actions. Before
  landing it, measure Morph route parity, the effect of the generic face on
  responder choices, and CPU cost. Publicly tracked identity from a card
  revealed in hand and later cast face down also needs an explicit test and
  treatment; this WIP does not claim that case is solved.

## 142. Codex continuation (2026-12-15 03:17 UTC)

* **The sampling candidate now has queued route and identity gates.** Its
  12 Telepathy plus 24 wire route watcher is PID **1266353**; the six-job
  Morph in-process/peer-fallback/split route watcher is PID **1266355**; and
  the 23-job goldfish/control identity watcher against the unchanged
  Morph/privacy baseline is PID **1266357**. Scripts pass shell syntax,
  verifier Python compiles, and source and manifest/card hashes are pinned.
  A separate watcher PID **1269483** will inspect the actual JSON traces
  after both baseline and candidate Morph route batches: a split/peer-fallback
  pair must include a face-down Morph cast (`CAST_SPELL` for Firecat, Den
  Protector or Hystrodon paid with `{3}`). This prevents a parity pass on
  seeds that never exercised the feature. All gates remain queued without a
  build, unit, route, identity or coverage verdict.
* The live K batch advanced to **3,595/3,597** `.wins` and matching `[duel]`
  rows. The strict partial reporter (`nckK/ab/rep2.partial.0315.txt`) checked
  every completed digest. On **1,197** matched K8/K4 pairs, EE's difference
  is **+0.75 percentage points**, 95% interval **−1.45 to +2.96**, at
  **1.98×** CPU. K4/K1 has 1,198 matched pairs, **+0.75 points** (interval
  **−1.68 to +3.18**) at **3.85×** CPU; K8/K1 has 1,198 matched pairs,
  **+1.42 points** (interval **−1.22 to +4.06**) at **7.62×** CPU. The
  remaining jobs are K8 Landfall e076_g03 and K4 Hydras e014_g08n. PID
  **4113180** is live; final report and broad K32 convergence watchers are
  still live. These partial numbers are not a K verdict.
* The reference safety scan passed across **133** checkouts/worktrees after
  the sampling worktree was added: every untracked or modified reference is
  on origin or the autosave branch
  (`build/scratch/duel/reference_safe_20261215_morph_sampling.log`).

## 143. Codex continuation (2026-12-15 03:25 UTC)

* The K4 Hydras long-tail job completed. The strict partial reporter now
  verifies **3,596/3,597** `.wins`, `[duel]` rows, and job digests
  (`nckK/ab/rep2.partial.0324.txt`). K4/K1 is complete at **1,199** matched
  pairs: EE difference **+0.75 percentage points**, 95% interval **−1.68 to
  +3.18**, CPU **3.99×**. K8/K4 has **1,198/1,199** pairs, **+0.75 points**
  (interval **−1.45 to +2.95**), CPU **1.91×**. K8/K1 has **1,198/1,199**
  pairs, **+1.42 points** (interval **−1.22 to +4.06**), CPU **7.62×**.
  Only K8 Landfall e076_g03 is missing. The batch, final reporter, PGO
  builder, and broad K32 convergence watcher remain live. These are still
  partial figures; the user's K4/K8 choice awaits the final report and
  convergence evidence.
* Read-only source review of the sampling WIP found that `DeterminiseSample`
  is called on probe, model, or scratch copies, so its hidden-card exchange
  does not directly mutate the real duel state. `FovSeed` derives its seed
  from public turn/window/salt values, matching the focused swapped-identity
  test's intended boundary. `ImportScratch` compares a patch against its own
  sampled scratch base. This review does not establish runtime privacy or
  parity; the pinned build, unit, route, identity, and face-down coverage
  gates remain queued. The existing `deck_has_morph` trait covers only a
  mainboard, so it is not a safe blanket gate for skipping the sampling scan
  in constructed or sideboard states without further evidence.
* The fresh reference safety scan passed across **133** checkouts/worktrees:
  every untracked or modified reference is on origin or the autosave branch
  (`build/scratch/duel/reference_safe_20261215_sampling_review.log`).

## 144. Codex continuation (2026-12-15 03:29 UTC)

* **A previously revealed Morph needs an explicit known-identity path.**
  `MarkRevealedHand` sets `Card::m_public_known` on cards the opponent has
  seen. On a face-down cast, `AIEngine::CastSpellFromHand` builds
  `entry.source` from the synthesized card definition and copies only the
  hand card's number; its `m_public_known` flag is lost. The Morph WIP then
  masks that stack/battlefield card on the public wire and in the NC model,
  and the sampler treats its identity as unknown. That is appropriate for a
  truly unseen Morph, but forgets a card tracked from a revealed hand. The
  current focused tests cover only unseen face-down cards. Before landing
  Morph privacy/sampling, add a test where Telepathy (or a reveal) exposes a
  hand card, the revealer leaves, and that exact card is cast face down;
  both in-process and split opponent models must retain the known identity
  while still treating the visible permanent as a face-down 2/2. The fix
  must preserve knowledge through the cast and public projection, and must
  exclude that known card from the blind face/hidden-zone exchange. The
  source-pinned Morph branches and their live gates were not edited.
* A separate follow-on worktree `.claude/worktrees/duel-morph-known` now
  holds pushed `wip/duel-morph-known` at **`19b20ebff`** (source tree
  **`f08676729c1`**), based on the unchanged sampling WIP. The real executor
  and rollout carry `m_public_known` from the hand card to the face-down
  stack/permanent card. Public wire masking, `Snapshot`, and NC sampling now
  distinguish a known face from an unseen one; `ExportOf` subtracts a known
  face's real name from `unseen`. Focused tests cover real and rollout casts,
  public wire/export, in-process NC, and split scratch import. `git diff
  --check` passed and the branch was pushed; GitHub build run
  **49456174908** is in progress and has a background watcher. The pinned
  Release/focused/full-unit gate is live as PID **1286346** under
  `build/scratch/duel/morph_known/`, queued behind the two active small-lane
  builds. **No compile, unit, route, or identity verdict exists yet.**
* The child gate now has source-pinned dependents: 12 Telepathy plus 24 wire
  route jobs (watcher **1287007**), six Morph in-process/peer-fallback/split
  routes (**1287028**), and 23 goldfish/control identity jobs against the
  unchanged sampling parent (**1287057**). A coverage watcher (**1287249**)
  requires an actual `{3}` face-down cast in a split/peer-fallback Morph
  pair. Their shell syntax and Python verifiers passed, and manifest/card
  SHA-256 values match the pinned inputs. None has run a job yet.

## 145. Codex continuation (2026-12-15 03:39 UTC)

* **The known-face WIP was repinned before its first build.** Source review
  found that the child copied `m_public_known` into every projected card,
  though only a known face-down projection needs that metadata. The child
  now limits the projection flag to face-down cards and updates the unseen
  pool comment for known faces. The old build watcher, its queued lane
  waiter, and all four dependent watchers were stopped and verified gone
  while the build log was zero bytes; no result marker existed. The clean
  WIP is pushed at **`49652cd3d`** (source tree **`79b7ed1ff38`**).
  Repinned shell scripts pass syntax checks. Live watchers are build/units
  **1291289**, 36 Telepathy/wire routes **1291664**, six Morph routes
  **1291714**, 23-job identity versus sampling **1291754**, and actual
  face-down cast coverage **1292008**. All remain queued without a dynamic
  result. The new GitHub build run **49457006136** is pending and has a
  background watcher; the earlier run for `19b20ebff` is superseded.
* The reference safety scan passed across **134** checkouts/worktrees after
  the known-face worktree was added: every untracked or modified reference
  is on origin or the autosave branch
  (`build/scratch/duel/reference_safe_20261215_morph_known.log`).

## 146. Codex continuation (2026-12-15 03:46 UTC)

* **Known-face route coverage is queued on the pinned child.** A six-job
  in-process/peer-fallback/split manifest copies the two Morph-vs-Merfolk
  seeds and adds `b_start_perms: ["Telepathy"]`. Merfolk's Telepathy exposes
  the Morph player's opening hand before a face-down cast. The input is
  `build/scratch/duel/morph_known/known_routes.json` (SHA-256
  `4aa702da1ad4eb020386c5074eadab96b8b49e5e8917d35883ccd4f09b3d0b90`);
  card data remain pinned at `32973138d1b73adbf30791a7cd31668659d21f411bc9125c6f4189797c5e6ea5`.
  Watcher **1297471** waits for the child units, checks source and binary
  provenance, then requires exact peer-fallback/split parity, zero split
  gaps, and an actual traced `{3}` Morph cast under Telepathy. The manifest
  and verifier Python parsed, and the shell script passed syntax. This
  fixture may still miss a face-down cast after Telepathy changes play; a
  missing cast is a coverage failure requiring new seeds, not a parity pass.
  No job has run yet.
* The session-close reference safety scan passed across **134**
  checkouts/worktrees: every untracked or modified reference is on origin
  or the autosave branch
  (`build/scratch/duel/reference_safe_20261215_known_gate_review.log`).

## 147. Codex continuation (2026-12-15 03:57 UTC)

* **The broad K-convergence probe's state selection now passes its strict
  preflight.** The completed K4 arm has **1,199/1,199** `.wins` and `[duel]`
  rows. Running the pinned `duel_k_probe_plan.py` without `--allow-partial`
  selected **100 distinct K4 games across all 20 decks**, five per deck
  and 20 for each local target turn 1–5. The absolute-path preflight plan
  is `build/scratch/duel/kprobe/plan2.preflight.absolute.json` (SHA-256
  `efd4e9ae697e93684a5138813ff3b1d2bb0b1e6a32f6901326467a8eac14bf72`);
  it uses the same scratch path as the queued final watcher. A dry run of
  `duel_k_probe_many.py` accepted the plan and enumerated exactly **400**
  K4/K8/K16/K32 probe arms (`kprobe/broad.preflight.log`). The report,
  PGO, and broad watcher shell scripts pass syntax, and the reporter/probe
  Python files compile. This removes a possible post-K8 selection failure;
  no PGO build or convergence arm has run. K8 Landfall e076_g03 remains
  the sole live K A/B job, so the strict final report and the user's K
  decision still await its completion.
* The current reference safety scan passed across **134**
  checkouts/worktrees: every untracked or modified reference is on origin
  or the autosave branch
  (`build/scratch/duel/reference_safe_20261215_gate_poll.log`).

## 148. Codex continuation (2026-12-15 04:05 UTC)

* **The fixed S1 D300 fixture now has complete source coverage.**
  `s1final/make_manifest300.py` regenerated its unchanged manifest from the
  pinned K A/B manifest (source SHA-256
  `d8e373d386ca97fc94d30a87a7e1ade36eb0acaa0f0ee29565e8297b89d9a49e`).
  A strict read-only audit matched every selected `S1__` configuration to
  its `K4__` source, required digest-verified `.wins`/`[duel]` evidence from
  `rep2.py`, and found **300/300** completed sources, 15 for each of the 20
  opponent decks. The frozen fixture is
  `build/scratch/duel/s1final/manifest300.json` (SHA-256
  `adac18e8eaf758c8b0f46b24427bb858c3e47cc10ae6a74ddcb272a99610a9ff`).
  The manifest generator and `verify300.py` compile as Python. This proves
  the source set is ready, not that a candidate S1 package passes the 300
  duel identity gate; no base/candidate D300 batch has run. The S1 priority
  Release build and cast-trigger legality Release build remain active in the
  two small-lane slots.
* A second preflight checked all **300/300** selected K4 `[duel]` rows against
  `verify300.py`'s required fields, game index, and A/B seeds; all passed.
  The current reference safety scan also passed across **134**
  checkouts/worktrees: every untracked or modified reference is on origin
  or the autosave branch
  (`build/scratch/duel/reference_safe_20261215_s1preflight.log`).

## 149. Codex continuation (2026-12-15 04:20 UTC)

* **The S1 priority-hook Release build passed.**
  `s1priority/build.DONE` is `rc=0` after all **520/520** build steps,
  producing `mtg` and `mtg-test` from the clean pinned worktree at
  `a772b5c322549d19b3b6aa4d91333986ccd50cb5` (source tree
  `380937f64d5b65638d64ba5cfd316ad6fa373f61`). The gate watcher
  PID **718173** is live; its full-unit child is waiting in the small lane
  with a zero-byte `units.log`, so this is a build result only. The
  cast-trigger legality Release build remains active, at about 489/520
  objects at this checkpoint. No S1 unit, identity, parity, or D300 verdict
  follows from the build pass.
* The reference safety scan passed across **134** checkouts/worktrees:
  every untracked or modified reference is on origin or the autosave branch
  (`build/scratch/duel/reference_safe_20261215_s1build_wait.log`).

## 150. Codex continuation (2026-12-15 04:28 UTC)

* **The cast-trigger legality Release build passed.**
  `castleg/build.DONE` is `rc=0` after **520/520** build steps. The candidate
  `mtg` binary's provenance check reports Release, clean source, commit
  `c603791522ac2f8bf8ff821ec14d7712b3ba1d11`, and source tree
  `f041ecb4def196d8a7cf716facc0e8923cb612a7`. The 300-duel A/B
  watcher's other static prerequisites also check out: the clean candidate
  worktree is at its pin, the D300 manifest hash is unchanged, the cards
  blob matches primary, and its baseline Release binary reports the pinned
  S0 source tree `3f5d54dff0ffb52bc347569742cb1eafbb754158`.
  Watcher **780906** remains live; its focused cast-trigger unit is queued
  with an empty log, followed by full units. The A/B still waits for those
  units and the S1 duel prerequisite, so no legality or play verdict exists.
  The freed lane admitted the Telepathy-viewer and Telepathy-primary landing
  builds ahead of the queued S1/cast-trigger units and Morph builds.
* The current reference safety scan passed across **134**
  checkouts/worktrees: every untracked or modified reference is on origin
  or the autosave branch
  (`build/scratch/duel/reference_safe_20261215_castleg_wait.log`).

## 151. Codex continuation (2026-12-15 04:35 UTC)

* The K batch still has **3,596/3,597 manifest-matching `.wins` files**:
  K1 1,199, K4 1,199, K8 1,198. A broad `find '*.wins'` returns 3,597
  because it includes one file outside the manifest set. The missing
  `K8__landfall__e076_g03` remains active under PID **4113180**, and
  `nckK/ab/DONE` is absent. The final strict reporter, PGO builder, and
  K32 probe still wait on terminal status. Do not call a K winner yet.
* The older `wip/duel-morph-known` Windows run **49456174908** on
  `19b20ebff` failed at the Release link step: `test_duel_nc.obj` has three
  unresolved references to `duel::PublicScalarsOf`,
  `duel::PublicHandStampsOf`, and `duel::ApplyPublicHandStamps`. The functions
  were defined inside the anonymous namespace in `DuelSplit.inc`, while the
  NC test declares external `duel` functions. The later Morph-known commit
  `49652cd3d` changed only projection metadata, so the same link issue is
  expected there; its Windows run **49457006136** is still in progress.
* A separate clean, pushed fix branch/worktree is
  `wip/duel-morph-known-winlink` at **`0c85df935abc1ad1401e2fe800b7c7e48d2d4d27`**,
  source tree **`d93a7c085b403e21a9bd23e66de4a77776f30027`**.
  It renames the three local implementations to `*Internal`, updates their
  in-file uses, and adds external `duel` wrappers after the anonymous
  namespace. This leaves the pinned Morph-known worktree and its running
  gates unchanged. `git diff --check` and `bash -n` passed; new Windows CI
  run **49463998237** is in progress. The source-pinned local build, four
  focused units, and full-unit gate is queued at
  `build/scratch/duel/morph_known_winlink/gate.sh`, watcher PID **1338436**;
  its build log is still empty. No link or unit verdict exists yet.
* The two Telepathy landing builds are running and had reached the first
  handful of 521 Release steps. Their gates and downstream parity checks
  remain pending.
* The current reference safety scan passed across **135**
  checkouts/worktrees after the new branch was pushed:
  `build/scratch/duel/reference_safe_20261215_winlink.log` reports every
  untracked or modified reference on origin or the autosave branch.

## 152. Codex continuation (2026-12-15 04:50 UTC)

* **Morph/Telepathy integration shape is now checked read-only.** At primary
  `8f9dba60b`, `git merge-tree --write-tree feature/control-mode
  wip/duel-morph-known-winlink` exited 0 with tree
  `d82cc97f1074d2ada99a411d72cde11d96cd6b4c`. Its `src` tree is exactly
  the fix branch's `d93a7c085b403e21a9bd23e66de4a77776f30027`, so a
  future landing from primary has no source-level textual conflict at this
  checkpoint. The fix branch descends from
  `wip/duel-tpviewer-wire-integration` at `66aa9d151`; their read-only merge
  exits 0 and retains the same source tree.
* A direct read-only merge of `wip/duel-telepathy-primary-landing` with the
  Morph fix branch exits 1, with conflicts in `duel-nc.md`,
  `duel_agree_report.py`, `DuelChannel.h`, `DuelProc.cpp`, and
  `DuelSplit.inc`. These branches both carry the Telepathy patch. If the
  Telepathy-only candidate lands first, transplant and validate the later
  viewer/wire/Morph delta against that landing; do not treat the clean merge
  from the old primary as proof that the later combined tree is validated.
  The Morph Windows CI and local gate, Telepathy landing builds, and last K8
  Landfall game remain live without terminal verdicts.

## 153. Codex continuation (2026-12-15 04:57 UTC)

* **The full K1/K4/K8 A/B is complete and strictly verified.** The last
  `K8__landfall__e076_g03` job wrote its `.wins` at 04:55 UTC; the batch
  ended with `=== BATCH done (3597 jobs, 3597 games) ===` and
  `nckK/ab/DONE`. `rep2.final.DONE=rc=0`; `rep2.final.txt` verifies the
  exact manifest, all **3,597** `.wins`/`[duel]` pairs, and all **1,199**
  matched jobs per comparison. The report SHA-256 is
  `81945357ebc291504885c3a93011bef5e8b45374c57323e6b13ce57a5e8e1f09`;
  the unchanged manifest SHA-256 is
  `d8e373d386ca97fc94d30a87a7e1ade36eb0acaa0f0ee29565e8297b89d9a49e`.
  All-deck K4 versus K1 is **+0.75 percentage points** EE,
  95% CI **[-1.68,+3.18]**, CPU **3.99x**. K8 versus K4 is **+0.75 points**,
  CI **[-1.45,+2.95]**, CPU **1.99x**. K8 versus K1 is **+1.50 points**,
  CI **[-1.14,+4.15]**, CPU **7.92x**. These intervals do not establish an
  all-deck win-rate improvement; the default-K decision remains open until
  the broad K4/K8/K16/K32 convergence probe is reviewed.
* The source-pinned `kprobe/pgo_build.sh` watcher PID **657272** observed
  batch completion, acquired `BOX.lock`, wrote `pgo_build.STARTED`, and
  entered the canonical `./build.sh pgo` instrumented-build stage. The
  broad-probe watcher PID **927920** is still live, waiting for this PGO
  build. No PGO or K32 result exists yet. The Telepathy landing builds,
  Morph Windows CI, and remaining unit gates continue independently.

## 154. Codex continuation (2026-12-15 05:09 UTC)

* The pinned K-probe PGO build passed its **117/117** instrumented compile
  and entered stage 2/3 training: one pooled regression batch of **320 jobs,
  8,562 games**. `build/pgo-work/mtg --batch
  build/pgo-work/train.manifest.json --threads 8` is live as PID **1370860**
  under `pgo_build.sh` PID **657272** and the `BOX.lock` ownership. There is
  no training, optimized-build, PGO-stamp, or K32 probe verdict yet. The
  Telepathy landing Release builds, Morph Windows CI, and other queued gates
  remain live without terminal results.

## 155. Codex continuation (2026-12-15 05:32 UTC)

* **The K-probe PGO training batch completed.**
  `duel-kprobe/build/pgo-work/train.log` ends with
  `=== BATCH done (320 jobs, 8562 games) ===`; its training process PID
  **1370860** has exited. The source-pinned `pgo_build.sh` watcher PID
  **657272** remains live and its log has entered stage 3/3,
  `profile-use + LTO build`, with 21/117 compile steps observed. This is a
  training-stage result, not a validated PGO binary: `pgo_build.DONE` and
  the `PGO/SRC_TREE` final-stamp check still await the optimized build. The
  broad K4/K8/K16/K32 watcher PID **927920** remains live and waiting.

## 156. Codex continuation (2026-12-15 05:40 UTC)

* **Windows now links the Morph branch, then finds three unit failures.**
  `wip/duel-morph-known-winlink` CI run **49463998237** completed with a
  successful Release build and failed `Unit tests`: 4,709/4,712 test cases
  passed. The failures are (1) `test_duel_human.cpp:154`, no `duel_block`
  ask for the seed-11..14 Giants fixture; (2) `test_duel_provider.cpp:188-201`,
  goldfish-provider versus duel-provider outcome/digest identity; and
  (3) `test_morph.cpp:255`, a revealed Den Protector's battlefield
  `m_public_known` was false after its face-down cast. The first two also
  failed in pre-Morph `wip/duel-tpviewer-int` Windows run **49255485983**
  and prepared `wip/duel-tpviewer-landing` run **49358359317**, while the
  Telepathy-only landing CI run **49366907209** passed. Thus the human/provider
  failures belong to the viewer integration lineage, not the Morph change.
* The Morph-specific failure has a direct executor/rollout cause:
  `AIEngine::CastFaceDownFromHand` preserves the hand card's public-known
  flag in the stack entry, and `TurnSolver::ApplyPlanDirect` preserves it on
  the entering permanent, but `EffectHandler::EnterBattlefield` rebuilt the
  permanent from `def.card` and copied only `m_number`. New clean, pushed
  child branch/worktree `wip/duel-morph-known-enterknown` is at
  **`fbe8f8dcabee1a5f69b52bd0bc6db8b0ee76069f`**, source tree
  **`cdf3e61f8c35051a73770d0433b52226a48129b5`**. Its one-line fix
  copies `entry.source.m_public_known` onto the entering permanent; the
  existing Morph test checks the stack and battlefield. `git diff --check`
  passed. New Windows CI run **49472482594** is in progress.
* The superseded `morph_known_winlink/gate.sh` group **1338436**, including
  its sole queued lane waiter, was terminated **before lane admission**;
  its `build.log` was still empty and all group processes were verified
  gone. Its scratch `STOPPED` records the supersession. A new source-pinned
  build, four focused Morph/wire/NC/proc units, and full-unit gate is queued
  at `morph_known_enterknown/gate.sh`, watcher PID **1397336**. `bash -n`
  passed; no local result exists yet.
* The clean pre-Morph `wip/duel-tpviewer-int` Release binary reports exact
  commit `c3ea072bc` and source tree `8a8233a680c30848db7806657e157701ce8e931e`.
  A source-pinned two-case Linux repro of the inherited human/provider unit
  failures is queued in the small lane at
  `tpviewer_int/windows_fail_repro/gate.sh`, PID **1398256**. Its shell
  syntax passed; no Linux verdict exists yet. This test retains the exact
  fixtures, so a pass would isolate a Windows-specific integration issue,
  while a failure would establish a cross-platform regression.

## 157. Codex continuation (2026-12-15 05:41 UTC)

* **The K-probe PGO build passed and the broad convergence probe began.**
  `kprobe/pgo_build.DONE=rc=0`; `build/PGO/SRC_TREE` matches the clean pinned
  probe source tree **`d079baa17d0eedffc3cde1b301f1f462a1527551`**,
  and `mtg --version` reports Release, commit `f7ac4dc3d4ecf720ac364e59567a8e668ce0836e`,
  `src_dirty=false`, and that same tree. The final 100-state plan generated
  successfully (`plan2.final.DONE=rc=0`) with SHA-256
  **`efd4e9ae697e93684a5138813ff3b1d2bb0b1e6a32f6901326467a8eac14bf72`**,
  identical to the absolute-path preflight plan. The 400-arm dry run passed
  (`broad.dryrun.DONE=rc=0`). `broad.STARTED` is stamped
  **2026-12-15T05:40:41Z**; watcher PID **927920** and its runner PID
  **1398581** are live under `BOX.lock`, with the first K4 arm logged and a
  K8 child executing. No broad report or default-K verdict exists yet.

## 158. Codex continuation (2026-12-15 05:48 UTC)

* The new Morph entry-identity child remains clean and source-pinned at
  `fbe8f8dca`. A read-only `git merge-tree --write-tree` against current
  primary exited 0 with tree
  **`4cc046c630694829d7c00c35e6a7a194dd8cb096`**; its `src` tree is
  exactly the child source tree
  **`cdf3e61f8c35051a73770d0433b52226a48129b5`**. This proves a
  conflict-free source transplant shape at this checkpoint, not a gate pass.
  Windows CI **49472482594**, its pinned local build, and the inherited
  human/provider Linux repro remain live or queued.
* The broad K probe has completed its first four arms for the first
  Antilife turn-one state. K4 chose pass; K8 and K16 chose the same fetch
  plus Utopia Sprawl line; K32 chose a fetch plus Wild Growth line. This
  is one state and cannot decide K convergence. The 400-arm runner remains
  live under the big job lock.

## 159. Codex continuation (2026-12-15 06:10 UTC)

* **The inherited Windows unit failures require a deterministic comparison.**
  The two fixtures in `test_duel_human.cpp` and `test_duel_provider.cpp` set
  `budget_ms = 5`. `AIEngine::DecisionBudget()` converts that setting through
  `SearchBudget::FromVirtualMs`, which counts search work units; it is not a
  five-millisecond wall-clock cutoff. Thus Windows runner speed alone does not
  explain the changed choices. The pinned pre-Morph Linux reproduction at
  `tpviewer_int/windows_fail_repro/gate.sh` remains queued in the small lane
  behind the two Telepathy Release builds. Its exact test-case results will
  decide whether to investigate a cross-platform viewer integration change
  or a Windows-specific deterministic difference. Do not weaken the fixtures
  from the Windows log alone.
* The pinned Telepathy-viewer and Telepathy-primary Release builds remain live
  at about 460/521 objects each. The Morph entry-identity child Windows CI
  run 49472482594 remains in progress, as does its queued local gate. The
  broad K4/K8/K16/K32 runner is live on the Antilife turn-four K32 arm.
  No new gate verdict or default-K decision follows from these partial runs.

## 160. Codex continuation (2026-12-15 06:32 UTC)

* **Both Telepathy landing Release builds passed.**
  `tpviewer_landing/build.DONE=rc=0` and `tpprimary/build.DONE=rc=0` each
  follow all 521/521 compile/link steps. Their source-pinned full-unit gates
  are queued in the small-job lane, with no unit or downstream parity verdict
  yet. The Telepathy-only commit `8d9fe6db4` has successful Windows CI run
  49366907209. At current primary `e30409fd8`, a read-only `git merge-tree
  --write-tree feature/control-mode wip/duel-telepathy-primary-landing`
  exited 0 with tree `74f4c525fdfdc6dbb7622c0f845ec0c66254a586`; its
  `src` tree `c5f4dcf24e0366481edd61f6857f9462ab836ba5` exactly matches
  the pinned branch. This is landing shape and build evidence, not the full
  local gate required for landing.
* To diagnose the two inherited Windows unit failures while the exact Linux
  repro waits in the lane, a new clean, pushed diagnostic branch/worktree
  `wip/duel-windows-fixture-diag` at `f0456a34cca957d3ac1abe839d88220f7d02b54e`
  (`.claude/worktrees/duel-windows-fixture-diag`) adds only test logging. Its
  `src` tree is exactly the Morph child’s
  `cdf3e61f8c35051a73770d0433b52226a48129b5`. The human fixture prints
  each seed's prompts and result; the provider fixture prints each route's
  per-half-turn real-state digests, compact own-hand/battlefield/graveyard
  snapshots, and final digests. This should identify the first divergence
  without changing the tests' decisions or
  assertions. The diagnostic deliberately leaves `DuelConfig::log` off:
  enabling it would force lazy forecast logging and could change search
  state. `git diff --check` passed; Windows CI run **49481273226** is
  pending. The superseded runs **49479989352** and **49480250324** were
  canceled before any test verdict. The fixture's Tide Shaper duel hook is a
  candidate to inspect: the deck has four copies, so its old "no active duel
  hook" comment is not proof. The original Morph
  child CI run **49472482594** remains in
  progress. No Windows diagnosis is inferred yet.

## 161. Codex continuation (2026-12-15 06:52 UTC)

* **The Morph entry-identity fix cleared its Windows unit failure.** CI run
  **49472482594**, pinned to `fbe8f8dcabee1a5f69b52bd0bc6db8b0ee76069f`,
  passed Configure and Release build. Its unit stage finished with **4710/4712
  cases passed** and exactly two failing cases: the pre-existing human Giants
  seed block assertion in `test_duel_human.cpp:154`, and the pre-existing
  Stompy/Merfolk goldfish-vs-duel identity assertions in
  `test_duel_provider.cpp:188-201`. The Morph `m_public_known` assertion that
  failed in the parent `0c85df935` run is absent from this failure log. The
  Windows run is red, so this is focused evidence for the Morph fix, not a
  landing gate pass. The pinned local Morph gate remains queued.
* The provider identity fixture's mismatch has a concrete risk in its own
  setup. A WP16 comment says side B is Mill, whose class was empty at that
  point, but the code actually loads Merfolk. Later commit `b9af802e6`
  implemented Merfolk's `KickedIslandizeTargets` duel hook, and the deck has
  four Tide Shapers. This makes the fixture's stated inert-hook premise
  suspect; whether that hook causes the observed divergence awaits the
  per-half-turn Windows diagnostic and the exact Linux repro. Neither test
  assertion has been changed. The Windows diagnostic CI run **49481273226**
  is still building at this checkpoint.
* The reference-safety scan passed across **137** worktrees:
  `build/scratch/duel/reference_safe_20261215_ci_wait_0645.log` reports every
  untracked or modified reference is on origin or the autosave branch.

## 162. Codex continuation (2026-12-15 07:04 UTC)

* **The broad K probe has an early strict evidence check.** The source-pinned
  runner PID **1398581** remains live under watcher **927920** and `BOX.lock`.
  The first nine plan states have all four K4/K8/K16/K32 `PROBED` markers.
  Running `duel_k_probe_many_report.py`'s own `arm()` verifier read-only on
  those nine states validated each marker's source/job, binary and card hash,
  first recorded A choice, matching candidate-count row, and shared sample
  key. This is **9/100 states**, not a convergence or default-K verdict;
  the full 400-arm report still waits for completion.
* The S1 dependency audit found the priority, identity, parity, duel,
  cast-legality, Ardenn, Xenagos, BOC-capture, and dependent A/B watcher PIDs
  live. The unsafe `wip/duel-s1-attack-damage` prototype remains stopped as
  required by section 84; it is not a landing candidate. No S1 unit or
  D300 gate has finished. The Windows fixture diagnostic run **49481273226**
  is still in Release build; its test verdict is pending.

## 163. Codex continuation (2026-12-15 07:14 UTC)

* **A source-backed provider fixture repair is staged on an isolated WIP.**
  `test_duel_wp18b.cpp` already asserts the intentional difference between
  `MerfolkProvider` and `MerfolkDuel` kicked Tide Shaper target sets. Thus the
  old Stompy/Merfolk game cannot support the provider test's exact
  goldfish-vs-duel identity premise. Clean, pushed
  `wip/duel-provider-fixture-inert` at **`3332c637f708bba2ee8390969c75669eadd326d9`**
  retains exact winner, round, digest, and shared-mulligan comparisons using two
  copies of a playable 24 Forest / 36 Slippery Bogle deck whose detected
  provider is asserted to be Generic. No production source changes; `src`
  tree is the Morph entry-identity fix's
  **`cdf3e61f8c35051a73770d0433b52226a48129b5`**. `git diff --check`
  passed. This is a candidate, not a tested fix.
* Windows CI run **49485976019** started on that exact commit, with a live
  `gh run watch --interval 60 --exit-status` watcher PID **1490557**. A source-pinned
  local Release `mtg-test` build, the provider and WP18 Merfolk focused
  cases, and full units are queued at
  `build/scratch/duel/provider_fixture_inert/gate.sh`, watcher PID
  **1488475**. Its shell syntax passed and the watcher is live. The running
  Windows fixture diagnostic and pre-Morph Linux repro remain unchanged;
  their verdicts are still needed before attributing the old divergence.
* The reference-safety scan passed across **138** worktrees after adding the
  fixture branch: `build/scratch/duel/reference_safe_20261215_provider_fixture_0714.log`.

## 164. Codex continuation (2026-12-15 07:27 UTC)

* **A separate human-block fixture candidate is staged.** Clean, pushed
  `wip/duel-human-block-fixture` at
  **`a3453222c5ea4b8a2d50310b0f817a7a1aa2957d`** descends from the
  provider-fixture WIP and changes only `test_duel_human.cpp`. It retains
  deterministic replay and pass-first-label checks for all four natural
  Giants seeds 11–14, then adds a one-round starting board with EE's human
  side controlling Kitchen Finks and Giants controlling Sunrise Sovereign.
  The fixture requires an actual `duel_block` prompt, pass-first label, and
  identical repeated game/log digests. This removes the natural draw order
  from the block-coverage assertion without removing replay coverage.
  `src` still matches Morph's fixed tree
  **`cdf3e61f8c35051a73770d0433b52226a48129b5`**; `git diff --check`
  passed. The forced scenario's behavior is **not validated yet**.
* Windows CI **49487877178** is running, with `gh run watch --interval 60`
  watcher PID **1498404**. A source-pinned local Release build, focused
  human/provider/Merfolk units, and full-unit gate is queued at
  `build/scratch/duel/human_block_fixture/gate.sh`, watcher PID **1498402**.
  `bash -n` passed and both watchers are live. The earlier Windows trace
  diagnostic **49481273226** and the exact pre-Morph Linux repro remain
  unchanged; neither has a terminal verdict here.
* The reference-safety scan passed across **139** worktrees after adding the
  forced-combat branch:
  `build/scratch/duel/reference_safe_20261215_human_fixture_0727.log`.

## 165. Codex continuation (2026-12-15 08:00 UTC)

* **The Windows fixture diagnostic is conclusive about the first played-state
  difference, but not its search cause.** Run **49481273226** built Release and
  finished red in the same two inherited unit cases; diagnostic log:
  `build/scratch/duel/windows_fixture_diag_49481273226.log`. Goldfish and duel
  provider routes have matching A and B state digests after every half-turn
  through round 2. On round 3 A's turn, both cast Natural Order into Craterhoof,
  but goldfish sacrifices Elvish Archdruid, keeps Llanowar Elves, plays another
  Forest, and puts B to 7; the duel route sacrifices Llanowar Elves, keeps
  Archdruid, does not play that Forest, and puts B to 11. B has not cast Tide
  Shaper in the played state by then. B's Merfolk profile has `exile=0`, so
  StompyDuel's `TutorOffersRefillBody` hook is false in this matchup. Merfolk's
  live kicked-target hook could still influence a simulated forecast, and the
  fixture's 5 virtual-ms work budget could affect search; the trace alone does not
  distinguish those causes. Later the routes diverge to goldfish A win in
  round 6 versus duel B win in round 5. Two repeated `duel-shared` runs exactly
  match each other and the nonshared duel route. The old assertion of exact
  goldfish-vs-duel identity for this Stompy/Merfolk game therefore has an
  unsupported premise; the isolated Generic/Generic replacement is still
  awaiting its Windows and local gates.
* **The human block fixture's seed assumption is disproved on Windows.** Seeds
  11, 12, 13, and 14 yield respectively fetch/sweep, sweep, wave/sweep, and no
  defender prompts; none asks `duel_block`. This confirms that the original
  four-seed assertion cannot cover blocking for these exact runs. The isolated
  starting-board block candidate still awaits Windows and local gates.

## 166. Codex continuation (2026-12-15 08:15 UTC)

* A read-only comparison of the existing seed-21 in-process and split viewer
  traces (`build/scratch/duel/viewer_c15/e2e_c15b`) narrows the first public
  difference at decision/frame **10**, the human's turn-2 pre-main view after
  the Cyclone opponent's turn 2. Decisions 0–9 match. At frame 10, the in-process
  opponent has Cascade Bluffs, Street Wraith and Brainstorm in its graveyard,
  16 life, and library size 49; the split opponent has Mountain, only Brainstorm
  newly in its graveyard, 18 life, and library size 50.
  Its turn-1 public log through Ponder is identical. The split stderr has a
  second turn-1 NC-K probe after Ponder, absent in the in-process stderr. This
  is evidence of a differing turn-1 search or private state, not yet proof of
  the cause; the queued `viewer_c17` private-state diagnostic must establish
  whether the opening or the turn-1 hidden zones first differ.
* The broad K probe is still running on its pinned PGO binary. Its read-only
  strict verifier has passed **16/100** complete four-arm states, across
  Antilife, Boars, Burn, and Creature Giving; the runner is further ahead but
  has no complete report. The provider and human fixture Windows runs
  **49485976019** and **49487877178** remain in Release build. The source-pinned
  Telepathy, fixture, pre-Morph Linux repro, and viewer diagnostic local gates
  remain live or queued. The latest reference-safety scan passed across **139**
  worktrees: `build/scratch/duel/reference_safe_20261215_diag_0806.log`.

## 167. Codex continuation (2026-12-15 08:18 UTC)

* **The corrected wire-stamp branch passed its source-pinned Release build
  and full unit suite.** `wire_stamps/ALL.DONE=rc=0` follows a 520/520
  `mtg`/`mtg-test` build and `units.DONE=rc=0`; the unit log reports
  **4696/4696** cases and **3,733,857/3,733,857** assertions passing on
  pinned `wip/duel-wire-stamps` commit `288d38359`, source tree
  `cbda2131ea1cf239b368f3f2a9278599ea1f9863`. The existing source- and
  manifest-pinned **24-job peer-fallback/split parity** watcher PID 1002785
  and one-game forecast-import field diagnostic watcher PID 1005439 are now
  live in the small-lane queue. Neither has a route or field verdict yet;
  the unit pass alone is not a parity claim.

## 168. Codex continuation (2026-12-15 08:42 UTC)

* **The isolated S1 source steps have existing Windows unit passes.** GitHub
  Actions runs **49305256662** on hook-migration commit `a772b5c32`,
  **49307808495** on upkeep commit `6915bfd94`, and **49325308410** on
  cast-trigger-legality commit `c60379152` each finished successful Release
  build, unit, viewer line-build, and reference-safety steps. This is useful
  independent platform evidence for those exact WIPs. Their source-pinned
  local gates, the S1 identity/parity work, and the 300-duel final identity
  gate remain outstanding; these Windows passes do not land the S1 package.
* The later S1/Telepathy integration Windows run **49444500908** at
  `e11153cb2` failed during link, before units: `test_duel_nc.obj` has the
  three unresolved `duel::PublicScalarsOf`, `PublicHandStampsOf`, and
  `ApplyPublicHandStamps` symbols described in section 151 for the older
  Morph/Telepathy integration. Its failure is the already diagnosed export
  linkage gap, not a new S1 unit failure. The later isolated Morph Windows
  branch carries that link fix and cleared its Morph-specific unit case, but
  the S1 integration branch has not yet been rebased onto it.

## 169. Codex continuation (2026-12-15 08:51 UTC)

* **The isolated provider fixture repair passed its Windows unit case.** CI
  run **49485976019** on clean pinned commit `3332c637f` completed its Release
  build and then reported **4711/4712** unit cases and
  **3,734,748/3,734,749** assertions passing. The sole failing case is the
  unchanged human `saw_block` assertion at `test_duel_human.cpp:154`; no
  `test_duel_provider.cpp` failure remains. The failed-log artifact is
  `build/scratch/duel/provider_fixture_inert/windows_49485976019.log`.
  This validates the Generic/Generic provider identity fixture on Windows
  while preserving the known human fixture blocker. The combined human-block
  child CI **49487877178** is still in Release build, and both source-pinned
  local fixture gates remain queued. No production source or primary branch
  landing follows from this isolated red CI run.

## 170. Codex continuation (2026-12-15 09:01 UTC)

* **The combined fixture/Morph integration child is Windows green.** CI run
  **49487877178** on clean pinned `wip/duel-human-block-fixture` commit
  `a3453222c5ea4b8a2d50310b0f817a7a1aa2957d` passed Configure, Release
  build, the full `ctest` unit target (**1/1**, 345 seconds), viewer line-build,
  and viewer reference-safety checks. The successful unit step suppresses the
  per-doctest case counts; the workflow verdict is a full unit pass, including
  the repaired human and provider fixtures. Full workflow log:
  `build/scratch/duel/human_block_fixture/windows_49487877178.log`.
* A read-only `git merge-tree --write-tree feature/control-mode
  wip/duel-human-block-fixture` exited 0 at current primary and produced
  **`ff8c810193a3b7616bd9308b6a94c919045a6514`**. That merged tree keeps
  the candidate's `src` tree `cdf3e61f8c35051a73770d0433b52226a48129b5`
  and exact human/provider test blobs, and preserves the primary handoff.
  This establishes a conflict-free transplant shape, not a landing gate: the
  source-pinned local build, focused human/provider/Merfolk tests, full units,
  and the viewer/Telepathy route checks remain queued or unfinished. Primary
  has not been moved.

## 171. Codex continuation (2026-12-15 09:05 UTC)

* **The Morph-fixed production tree has a source-pinned route gate queued.**
  `build/scratch/duel/morph_known_enterknown/routes_after_build.sh` waits for
  the existing `fbe8f8dca` Release `mtg`/`mtg-test` build marker under watcher
  PID **1397336**, then checks the exact commit, clean `src`/`test`, source tree
  `cdf3e61f8c35051a73770d0433b52226a48129b5`, binary provenance, card
  data, four manifest hashes, and six verifier hashes. It will run **12**
  Telepathy, **24** peer-fallback/split wire, **6** Morph, and **6**
  known-Morph route jobs in sequence through the small-job lane, recording
  batch, strict route, and face-down coverage verdicts separately even if one
  comparison fails. `bash -n` passed; the detached watcher PID **1565788** is
  live and waiting for the build. It waits on `build.DONE`, so these route
  diagnostics can still run if unrelated inherited Linux unit fixtures fail;
  a route pass alone will not authorize landing.

## 172. Codex continuation (2026-12-15 09:25 UTC)

* **The S1 beginning-of-combat snapshot WIP has a completed Windows gate.**
  GitHub Actions run **49433448391** on exact pushed commit
  `4f2200a87098696874c6d830ffef68914c75d5f9` passed Release build, full
  unit target, viewer line-build and reference-safety steps. The existing
  `s1boc_capture/after_xenagos.sh` local gate watcher PID **1172466** is live
  and queued. The source implements the shared Ardenn/Xenagos source-and-target
  capture described in section 128; this platform pass is useful evidence,
  but its local identity and integration gates remain required.
* A read-only S1 attack-trigger audit confirmed the separate unsafe
  `wip/duel-s1-attack-damage` prototype still snapshots only Inferno Titan
  within `ApplyAttackTriggerDamage`, while later helpers read the mutable
  `atk_idx`. The section 84 cross-helper loss therefore remains: a response
  removing Tectonic Giant during Titan's descriptor can erase the Giant's
  already-created trigger. Section 3.3 of `duel-stack-priority.md` requires
  one declaration-time batch across watcher and attacker helper categories,
  including frozen event predicates and Utvara timing. No partial attack-point
  fix has been landed or launched; the old prototype remains stopped.

## 173. Codex continuation (2026-12-15 09:35 UTC)

* **The remaining isolated S1 WIPs also have exact-commit Windows passes.**
  GitHub Actions Release build, full unit, viewer line-build, and reference
  checks passed for Ardenn `daad409c1` (run **49341926708**), Xenagos
  `720a14790` (**49345840973**), damage `49c3a28cc` (**49316403858**),
  cast-trigger point `86b82d53b` (**49318881873**), and attack-damage
  prototype `091e36c5d` (**49349763260**). These are isolated branch CI
  results, not combined-tree, duel identity, or split-parity verdicts. In
  particular the attack-damage prototype remains **unsafe despite green CI**:
  its suite lacks the cross-helper declaration-snapshot cases in section 3.3
  of `duel-stack-priority.md`, and section 84's trigger-loss proof still
  applies. Do not restart or land that prototype from its CI status.

## 174. Codex continuation (2026-12-15 09:53 UTC)

* **The isolated public-pins gate exposed the known split-helper link gap.**
  `build/scratch/duel/public_pins/build.DONE=rc=1` after `mtg` linked but
  `mtg-test` failed on unresolved `duel::PublicScalarsOf`,
  `PublicHandStampsOf`, and `ApplyPublicHandStamps`. This is the same
  anonymous-namespace export issue diagnosed in section 151; it does not
  exercise the privacy change's unit or route behavior. The original
  `wip/duel-public-pins` commit `3bb7b5150` and its failed logs remain intact.
  Its NC-off dependent watcher was stopped before it could use the stale child
  source pin.
* A clean, pushed child `wip/duel-public-pins-linkfix` at
  **`e1cebb4644f3b92eda14962e125b9fa268797381`** cherry-picks the exact
  split-helper export fix `0c85df935` onto public-pins. Its `src` tree is
  **`e99e9031bae4085999a37f4965aff9f071d165b0`**; `git diff --check`
  passed. The new source- and manifest-pinned Release build, full units,
  12 Telepathy routes and 24 wire routes are queued at
  `build/scratch/duel/public_pins_linkfix/gate.sh`, watcher PID **1603475**.
  No linkfix gate verdict exists yet. The older NC-off A/B watcher has not
  been replaced; rebuild its parent and child pin chain after both unit gates
  pass.
* The broad K convergence probe remains live. A read-only check with the
  strict report's arm verifier passed **22/100** complete four-arm states at
  this checkpoint, with no marker, candidate-count, or sample-key errors.
  This partial sample is not a convergence or default-K decision. The latest
  reference-safety scan passed across **139** worktrees at
  `build/scratch/duel/reference_safe_20261215_s1_ci_map_0936.log`.

## 175. Codex continuation (2026-12-15 10:03 UTC)

* **Two queued local integration builds were stopped after confirming a
  deterministic link blocker.** The exact `wip/duel-stack-privacy` commit
  `4a1dd6ea0` and `wip/duel-s1-tp-integration` commit `e11153cb2` had already
  failed Windows link on the three public-state helper symbols. Their clean
  local sources still lacked the external wrappers added by `0c85df935`.
  Both pinned local gates had just entered full Release builds, so their
  `mtg-test` links would fail without reaching units. Their process groups
  were stopped; partial build logs remain and both scratch gates have explicit
  `STOPPED` markers. This freed four small-lane slots for valid queued work.
* The combined S1/Telepathy branch now has a clean, pushed child
  **`wip/duel-s1-tp-linkfix` at `cc5ff127de7a5b2928e1304162ec459d0038de36`**,
  source tree **`f801c043886155f4e9fb156ec6707537c3eb2923`**. It
  cherry-picks the exact `0c85df935` split-helper export fix onto `e11153cb2`;
  `git diff --check` passed. Source-pinned local Release build, focused S1/NC/
  wire cases and full units are queued at
  `build/scratch/duel/s1tp_linkfix/gate.sh`, watcher PID **1612797**.
  Windows CI run **49514253442** is in progress with watcher PID **1612988**.
  Neither has a verdict. This repairs linkage only; S1 identity, parity,
  attack-trigger declaration batching, and the D300 gate remain outstanding.
* The public-pins linkfix Windows CI run **49512336976** remains in progress
  with a detached watcher at
  `build/scratch/duel/public_pins_linkfix/ci_watch.sh` (PID **1611635**).
  Its local gate is queued. The reference-safety scan after that branch and
  handoff commit passed across **139** worktrees:
  `build/scratch/duel/reference_safe_20261215_public_pins_linkfix_0955.log`.

## 176. Codex continuation (2026-12-15 10:07 UTC)

* A read-only merge of the Windows-green combined fixture branch
  `wip/duel-human-block-fixture` into `wip/duel-s1-tp-linkfix` found clean
  production-source merges and one adjacent-test conflict in
  `test/unit/test_duel_wire.cpp`. A new clean, pushed linear child
  **`wip/duel-s1-fixture-integration` at
  `b23e7d5c3bbacc25d3a957ae01985a4d46d03000`**, source tree
  **`cc5588df5ab54d6824551ac087168eee32ccbd3c`**, resolves that conflict
  by retaining both the public-stack descriptor test and Morph face-down
  identity test. It also carries the provider and human fixture repairs.
  `git diff --cached --check` passed before the commit. This is a combined
  integration candidate, not a landing verdict.
* Windows CI run **49514814396** is in progress on that exact commit,
  watcher PID **1614390**. A source-pinned local gate at
  `build/scratch/duel/s1_fixture_integration/gate.sh`, PID **1614618**,
  waits for CI success before joining the small-job lane for Release build and
  full units. The gate is syntax checked and live. Its route, identity and
  D300 checks have not been prepared or run; the unsafe attack-trigger
  prototype is not part of this integration.

## 177. Codex continuation (2026-12-15 10:09 UTC)

* **The S1 precheck fix completed its pinned Linux full-unit gate.** The
  `wip/duel-s1-precheck` commit `0947f8949` has
  `s1precheck/build.DONE=rc=0`, `focused.DONE=rc=0`, and
  `full_units.DONE=rc=0`: **4,694/4,694** cases and
  **3,733,849/3,733,849** assertions passed. Its exact-commit Windows run
  **49249834068** was already successful. This verifies the Mind Stone
  self-mana precheck change on both platforms, but does not by itself verify
  combined S1 identity or parity.
* That precheck change was absent from the current S1/fixture integration.
  A clean, pushed linear child **`wip/duel-s1-fixture-precheck` at
  `aaf9db43069d1ca9e9cb4c2265491e78c008ff1b`**, source tree
  **`b26d6dfa47c230204a349e112a4f05f8ec34b3fc`**, cherry-picks
  `0947f8949` onto `b23e7d5c3`; `git diff --check` passed. It reuses the
  stopped stack-privacy worktree, so no extra worktree was added. Windows CI
  run **49515349840** is in progress with watcher PID **1616102**. Its
  source-pinned local Release build/full-unit gate PID **1616207** waits for
  that CI run to pass before entering the small-job lane. No combined verdict
  exists yet. The parent integration run and gate remain pinned and active.

## 178. Codex continuation (2026-12-15 10:11 UTC)

* The final S1/fixture/precheck child has a source-pinned route watcher at
  `build/scratch/duel/s1_fixture_precheck/routes_after_build.sh`, PID
  **1616782**. Its shell syntax passed and it is live, waiting for the child's
  Release `build.DONE`. It pins commit `aaf9db430`, source tree `b26d6dfa4`,
  card data, four route manifests, and six verifier scripts. The five data
  and manifest SHA-256 values were rechecked at launch. On build success it
  runs **12 Telepathy, 24 wire, 6 Morph, and 6 known-Morph** routes through
  the small lane, with strict parity and face-down coverage verdicts recorded
  separately. No combined route result exists yet; this watcher does not
  substitute for full units, duel identity, or D300.

## 179. Codex continuation (2026-12-15 10:26 UTC)

* **The two combined S1 Windows runs exposed a source merge error before
  units.** Exact commits `b23e7d5c3` (run **49514814396**) and
  `aaf9db430` (**49515349840**) both failed Release compilation at
  `DuelRunner.cpp:2112/2115`: the blind response menu copied and pointed to
  `duelhook::WindowSite`, while S1's hook migration had renamed that type to
  `duelhook::PrioritySite`. The other compiler errors cascade from those two
  declarations. Failed logs are in `s1_fixture_integration/windows_49514814396.log`
  and `s1_fixture_precheck/windows_49515349840.log`. Both CI-gated Linux
  build watchers stopped before lane admission; the precheck route watcher
  stopped with its source gate. No combined unit or parity result was obtained.
* Clean, pushed linear child **`wip/duel-s1-fixture-hookfix` at
  `eac531492478f16ce46fde213bca6d73596e9bfa`**, source tree
  **`49c6a13852df444c001eeaf0108bbe3b23b1a180`**, changes exactly
  those two declarations to `PrioritySite`. `git diff --check` passed and a
  read-only merge-tree with primary exited 0. Windows CI run
  **49518173138** is in progress with watcher PID **1627544**. Its source-
  pinned local Release/full-unit gate PID **1627628** waits for Windows CI
  success; route watcher PID **1627713** waits for its build and then runs the
  48 pinned Telepathy/wire/Morph routes. Neither has a verdict yet. The
  unsafe attack-trigger prototype remains excluded.
* Three older isolated Morph WIPs (`58f8aefe0`, `33fdac569`, `49652cd3d`)
  are exact ancestors of the Windows-green combined fixture, but each exact
  Windows run failed on the public-state export link issue later fixed by
  `0c85df935`. Their local `mtg-test` builds therefore could not reach units
  or routes and were stopped, with explicit `STOPPED` markers and logs kept.
  Dependent watchers exited. The freed lane admitted the Morph-fixed build,
  S1 priority units and viewer-c17 diagnostic; those newer gates remain live.
  The broad K probe remains live at **98/400** arm markers, with no complete
  report or default-K decision.
* A read-only merge-tree for the preceding final child `aaf9db430` against
  primary exited 0 with tree `964e829f96ad60a91a490f86183f920dd718b012`;
  its `src` tree equals the child and its handoff blob equals primary. This
  structural evidence did not override the Windows compile failure. The
  reference-safety scan after the new worktree passed across **140** trees at
  `build/scratch/duel/reference_safe_20261215_s1_combo_1011.log`.

## 180. Codex continuation (2026-12-15 10:37 UTC)

* **The isolated S1 priority-hook migration passed its pinned Linux full
  units.** `s1priority/ALL.DONE=rc=0` follows Release build and
  `units.DONE=rc=0`: **4,696/4,696** cases and
  **3,733,855/3,733,855** assertions passed on `wip/duel-s1-priority`
  commit `a772b5c32`. Its exact-commit Windows CI had already passed.
  The existing 23-job goldfish/control identity watcher PID **746332**, ten-
  deck split parity watcher PID **746391**, and duel watcher PID **929774**
  remain live and must give their own verdicts before this scaffold lands.
* The latest combined S1/Morph/fixture/precheck candidate `eac531492` has a
  source-pinned **23-job goldfish/control identity** watcher at
  `s1_fixture_hookfix/identity_after_units.sh`, PID **1629060**. It waits
  for the candidate's full units, pins the S0 control binary, manifest, cards,
  source and candidate binary, then runs paired batches and requires exact
  `.wins` coverage and byte equality. Shell syntax and verifier compilation
  passed; no identity result exists. Its read-only merge-tree with current
  primary exited 0 (tree `c6ff0c15bcc2c30ba320b12ce4e711bfee6ce1d0`)
  and retained candidate `src` tree `49c6a13852df444c001eeaf0108bbe3b23b1a180`.
* **The first pre-Morph Linux human-fixture repro marker is invalid as
  coverage.** `tpviewer_int/windows_fail_repro/human.DONE=rc=0` ran **zero**
  doctest cases: the exact case name contains commas, which doctest treats as
  filter separators. A separate source- and binary-hash-pinned wildcard
  rerun (`--test-case='Duel human side: the defender*'`) is queued at
  `tpviewer_int/windows_fail_repro/human_glob.sh`, watcher PID **1630582**;
  it requires exactly one executed test and records a pass or failure.
  The old provider case is also queued. Do not treat the old human rc=0 as a
  platform pass. This repro does not change the already Windows-green fixed
  human/provider fixture branch.
* The seed-21 viewer private-state diagnostic's in-process arm passed
  (`viewer_c17/inproc/run.DONE=rc=0`) and recorded an opening B hand and
  first-turn digest. Its split arm is **waiting on the small-lane FIFO**,
  not yet executing; no first-divergence verdict exists. The broad K probe
  passed a read-only strict arm audit at **25/100** complete four-arm states,
  with no marker, candidate-count or sample-key errors. Its 400-arm runner
  remains live; no default-K decision follows from this partial sample.

## 181. Codex continuation (2026-12-15 10:44 UTC)

* **Telepathy-primary passed its local Release build and full Linux units.**
  The source-pinned `wip/duel-telepathy-primary-landing` commit `8d9fe6db4`
  has `tpprimary/build.DONE=rc=0` and `units.DONE=rc=0`:
  **4,702/4,702** cases and **3,734,358/3,734,358** assertions passed.
  Its exact-commit Windows run **49366907209** had already passed. The gate
  watcher PID **911678** is live and has moved to the **23-job identity,
  21-job Telepathy-on, then 8-job split-parity** batches; no strict batch
  verdict exists yet. This is not authorization to land before those checks.
* **The older Telepathy/viewer landing branch's Linux full suite reproduced
  the two known fixture failures.** On pinned `fc67fc860`,
  `tpviewer_landing/units.DONE=rc=1` reports **4,703/4,705** cases and
  **3,734,509/3,734,517** assertions passing. The only failing cases are
  human `saw_block` at `test_duel_human.cpp:154` and the Stompy/Merfolk
  provider identity assertions at `test_duel_provider.cpp:188-201`.
  Its gate stopped before route comparisons. The combined fixture branch
  already repaired both premises and passed Windows; its source-pinned local
  gate still awaits the lane. This Linux failure is evidence of inherited
  fixture behavior, not a new Telepathy parity verdict.
* The required reference-safety scan passed across **140** worktrees after
  the hookfix branch and latest gate scripts:
  `build/scratch/duel/reference_safe_20261215_s1_hookfix_1037.log`.

## 182. Codex continuation (2026-12-15 10:48 UTC)

* The combined hookfix candidate now has an **offline seed-21 viewer route
  comparison queued** at `s1_fixture_hookfix/viewer_s21_after_build.sh`,
  watcher PID **1640348**. It waits for its source-pinned Release build,
  checks the binary source tree and SHA-256 pins for the two decks, cards,
  trace driver and strict comparator, then drives the interactive protocol
  with heuristic defaults and a deterministic final-option response to duel
  prompts. It runs in-process and split routes separately through one
  small-lane slot and requires every decision frame, result and duel trace
  to match. This is an offline viewer parity test, not an external-agent
  correctness sweep or a play-server session. Shell syntax passed and the
  watcher is live. The older `viewer_c17` split arm still waits in the FIFO,
  so neither old-source attribution nor final-source parity has a verdict.

## 183. Codex continuation (2026-12-15 11:10 UTC)

* The fixed combined candidate `eac531492` still has no terminal Windows or
  local gate verdict. Its Windows run 49518173138 remains in the Release build
  step; the source-pinned local build, units, identity, route and offline viewer
  watchers remain live. The public-pins and S1/Telepathy linkfix Windows runs
  49512336976 and 49514253442 are likewise still building.
* A read-only strict audit of the live broad K probe passed **27/100** complete
  four-arm states with **110** arm markers. Each completed state's marker,
  candidate-count line and four-way sample key passed the report verifier.
  Among those 27 states, K4 and K8 chose differently in 6, K4 and K32 in 13,
  and K8 and K32 in 9. This partial sample does not decide the default K or
  establish per-deck convergence; the 400-arm runner remains live.
* The S1 beginning-of-combat snapshot branch `4f2200a87` needs no separate
  source transplant into the fixed combined candidate. A read-only
  `git merge-tree --write-tree eac531492 4f2200a87` reported two textual
  conflicts in `DuelRunner.cpp`, but its virtual result differs from `eac531492`
  only by those conflict-marker lines. The combined candidate already has the
  BOC source and unit-test content. Its excluded attack-damage priority
  prototype `091e36c5d` is not an ancestor of either branch and remains
  outside the candidate; the declaration-wide trigger batch is still required.
* The session-close reference-safety check passed across **140** worktrees at
  `build/scratch/duel/reference_safe_20261215_goal_1100.log`. The primary
  checkout still has only the user's pre-existing `test/ref_bench.json` and
  `o1/r1/r2/r8` scratch-file changes besides this handoff edit.

## 184. Codex continuation (2026-12-15 11:29 UTC)

* A source audit found another public-scratch fidelity gap: a first main-2
  stager stamps `GameState::m2_stage_turn` and `m2_prestaged_mask`; Burn and
  One Drop Burn providers read the mask to decide which later casts were held
  before the stager. The split scalar export carries the live turn marker but
  omits the mask, while the in-process NC determinisation previously kept the
  real hidden card numbers in it. A split scratch can therefore treat a
  prestaged card as newly drawn, and the in-process model can retain a private
  card identity. This is a code-path finding, not an attribution of the
  seed-21 viewer route divergence.
* Separate child branch `wip/duel-m2-stamps`, pushed clean at
  **`604de3c0fc3ec364cfff6a263e28551dc019d16b`** (source tree
  **`3b8ce0797d75382e0a0c75cdf6f9a361b6830995`**), remaps hidden
  prestaged bits onto the sampled hand in both NC paths. The public export
  carries only public card numbers and a hidden count; the import reconstructs
  the mask from that summary. Existing NC hand-stamp tests now cover hidden,
  revealed, and public-bit cases. `git diff --check` passed, but no build or
  test verdict exists yet. Its Windows CI run **49528958868** is in progress;
  source-pinned CI watcher PID **1667452** and local Release/focused/full-unit
  gate PID **1667523** are live under `build/scratch/duel/m2_stamps/`. The gate
  waits for Windows success and requires exactly two focused doctest cases to
  execute before full units. The earlier combined candidate `eac531492` and
  its running gates were not edited. If this child passes, it still needs the
  combined identity, route, and viewer parity gates on its own binary before
  any source landing.

## 185. Codex continuation (2026-12-15 11:35 UTC)

* The isolated public-pins linkfix run **49512336976** completed with a
  successful Release build and **two failing inherited unit fixtures**:
  `test_duel_human.cpp:154` (`saw_block`) and
  `test_duel_provider.cpp:188-201` (Stompy/Merfolk provider identity).
  Its suite reported **4700/4702** cases and **3,734,349/3,734,357**
  assertions passing. The failed log is saved at
  `build/scratch/duel/public_pins_linkfix/ci_failed.log`; no other failed
  test case appears. This is the same fixture premise failure previously
  repaired on the Windows-green combined fixture branch. The isolated run
  cannot approve landing. Its local gate did not wait on CI; it was still at
  the small-lane FIFO with a zero-byte build log, so it was stopped before
  admission (PIDs 1603475/1603505) and marked `STOPPED` to free that queue.
  The final combined candidate contains the fixture repair and still needs
  its own Windows and Linux verdicts.
* The broad K runner remains live. A strict read-only marker audit reached
  **28/100** complete four-arm states and **114/400** arm markers, with no
  marker, candidate-count or sample-key error in completed states. The
  default-K comparison remains unfinished.

## 186. Codex continuation (2026-12-15 11:38 UTC)

* **The fixed combined S1/Morph/fixture/precheck candidate passed exact-commit
  Windows CI.** Run **49518173138** completed successfully on
  `eac531492478f16ce46fde213bca6d73596e9bfa`: Release build, unit tests,
  viewer line-build and viewer reference-safety checks all passed. Its pinned
  watcher wrote `s1_fixture_hookfix/ci_watch.DONE=rc=0`. The local gate PID
  **1627628** then entered the small-lane FIFO through waiter PID **1675722**;
  its build log is still empty, so no Linux build, unit, identity, route or
  offline viewer verdict exists yet. The separate main-2-stamp child also
  awaits its own exact-source Windows and local gates.

## 187. Codex continuation (2026-12-15 11:40 UTC)

* The isolated S1/Telepathy linkfix run **49514253442** also passed its
  Release build but failed only the known human/provider fixture premises:
  **4716/4718** cases and **3,734,647/3,734,655** assertions passed; the
  failed log is at `build/scratch/duel/s1tp_linkfix/ci_failed.log`. Its
  read-only merge with `eac531492` exited 0 and added **no `src` or `test`
  file delta** to the combined candidate. The local S1/Telepathy build was
  still at the lane FIFO (PIDs 1612797/1612900, zero-byte build log), so it
  was stopped before admission and marked `STOPPED`. The combined candidate
  has the same source/test work plus the fixture repair and passed Windows CI;
  its local gates remain the next validation step.

## 188. Codex continuation (2026-12-15 11:43 UTC)

* Two older fixture-only Linux gates were still waiting in the small-lane
  FIFO with zero-byte build logs. The exact `test_duel_human.cpp` and
  `test_duel_provider.cpp` blobs from `wip/duel-human-block-fixture`
  `a3453222c` are already in the Windows-green combined candidate
  `eac531492`; the provider-only branch's test blob is the same. Their
  source-pinned local gate PIDs **1488475/1488512** (provider) and
  **1498402/1498454** (human) were stopped before lane admission and each
  given a `STOPPED` marker. The combined candidate's queued Linux full-unit
  gate will test those exact fixtures on the landing candidate binary. This
  removes two obsolete two-slot waiters without discarding a result.

## 189. Codex continuation (2026-12-15 11:46 UTC)

* The main-2-stamp child now has source-pinned validation chained behind its
  Windows and local build gates. Watchers at `build/scratch/duel/m2_stamps/`
  are live for the same **48 Telepathy/wire/Morph route jobs** (PID **1679157**),
  the **23-job exact goldfish/control identity** comparison after full units
  (PID **1679205**), and the offline seed-21 in-process/split viewer route
  comparison (PID **1679281**). Their scripts pin child commit `604de3c0f`,
  source tree `3b8ce0797`, the existing manifests, cards, drivers and
  comparators; shell syntax and the identity verifier's Python compilation
  passed. No child build, unit, identity, route or viewer verdict exists yet.
  A focused One Drop Burn route that reaches a live main-2 stamp remains
  desirable in addition to the unit and broad route gates before landing this
  parity correction.

## 190. Codex continuation (2026-12-15 11:46 UTC)

* A focused live-route gate is now queued for the main-2-stamp child. A prior
  One Drop Burn trace for exact base9 job `B9__onedropburn__e188_g03n`
  records a turn-4 **MAIN_2 Skewer the Critics** cast. The new six-job
  `m2_stamps/m2_routes.json` retains that A/B seed and game index, with NC
  known on/off and in-process, public-scratch (`peer_fb`), and split routes.
  `m2_stamps/verify_m2_routes.py` requires all six jobs, zero split gaps,
  exact `peer_fb`/split wins, duel result and forecast parity, and at least
  one matching main-2 stager cast in both peer and split B traces. Its watcher
  PID **1682759** is live and waits for the child source-pinned build before
  taking two small-lane slots. Manifest triplets, shell syntax and verifier
  Python compilation passed; there is no route result yet. If NC changes the
  replay so no main-2 stager fires, the coverage gate will fail explicitly and
  require another seed rather than silently claiming this behavior was tested.

## 191. Codex continuation (2026-12-15 11:53 UTC)

* **M1 beginning-of-combat Wave's long local gate completed successfully** on
  clean pushed `wip/duel-m1-boc` `fd05cd7f6` (source tree
  `5022c7372ff53e3c63222b1cfe5ed9a02e1aacf8`): its full units had
  already passed **4690/4690** cases and **3,733,517/3,733,517** assertions;
  `m1boc/id/DONE`, `focus/DONE` and `compare.DONE` are now `rc=0`, and the
  script deliberately touched zero-byte `m1boc/ALL.DONE`. The strict report
  found **23/23** exact goldfish/control `.wins` identity and **10/10** paired
  Cyclone/Hydras focus jobs on each arm. Only
  `B9__hydras__e096_g03` changed its `.wins` digest: both arms still lose in
  round 7, with A ending at -9 before and -8 after. The new stderr explicitly
  records EE's Parallax Wave exiling Kalonian Hydra at the round-4
  **begin-combat** window, and both before/after duel traces exist for review.
  This is actual live use of the new menu, beyond its focused unit cases.
* M1's exact commit had passed Windows CI run **49224034968**. A read-only
  merge-tree against the current primary exited 0, but its `src` tree
  `1472f5a0` differs from M1's tested `5022c737` because primary now carries
  other 1v1 source. A read-only merge-tree against the Windows-green combined
  candidate `eac531492` also exited 0 and adds just M1's three `src`/`test`
  files (`EnchantedEveningDuel.cpp`, `test_duel_wp10b.cpp`,
  `test_duel_wp10e.cpp`). M1 is ready for an integration-tree gate after the
  current Telepathy/viewer source path settles; its isolated gates do not
  prove that merged tree yet, so no primary source was changed.

## 192. Codex continuation (2026-12-15 11:55 UTC)

* The required legacy **NC-off A/B** was rebuilt as one source-pinned
  three-arm chain at `build/scratch/duel/nc0_triple/after_units.sh`, watcher
  PID **1689105**. It waits for both combined and main-2-child Linux full
  units, then runs the old 12-job `nc0.json` on the proven current-primary
  Release binary (source tree `3f5d54df`), the Windows-green combined
  candidate (`49c6a138`) and the main-2 child (`3b8ce079`). The existing
  strict verifier runs twice, baseline→combined to measure the public-pins
  effect and combined→main-2 to measure this child; it requires complete
  jobs, seeds, digests, split-gap checks and reports paired CPU and outcome
  changes for review. Manifest, cards and verifier SHA-256 pins, shell syntax,
  verifier Python compilation and baseline binary provenance passed. No arm
  has run yet, and a passing script verdict will still require review of any
  reported NC-off differences before source landing.

## 193. Codex continuation (2026-12-15 12:20 UTC)

* Prepared the first **M1 plus main-2-stamp integration tree** on clean pushed
  `wip/duel-m1-m2-integration` at `c4318483a4a8e25222c285b47220ff5900494061`.
  It cherry-picks the two validated M1 beginning-of-combat Wave commits onto
  the combined S1/Telepathy/Morph/fixture/main-2 child `604de3c0f`. Its `src`
  tree is `9821b878f4d039b98ce8664b5513e6065aec4203` and its `test` tree
  is `19d68cc4b8bfa011c6893351b6047f1b0b3da5ce`; both exactly match the
  earlier read-only `git merge-tree` result `16bf5f20a`. The three changed
  `src`/`test` files are precisely the M1 Wave implementation and tests, and
  `git diff --check` passed. No source has landed on the primary checkout.
* Exact-commit Windows run **49538245330** started on that integration commit;
  `m1_m2/ci_watch.sh` PID **1706523** uses `gh run watch --interval 60
  --exit-status` and verifies the final head SHA. The source- and test-tree
  pinned Linux Release/full-unit gate `m1_m2/gate.sh` PID **1706959** waits
  for that CI verdict before requesting two small-lane build slots. Neither
  CI nor local build/units has a verdict yet. The initial gate script had an
  invalid Release `SRC_TREE` expectation (only PGO stamps that file); it was
  stopped while still waiting for CI, replaced and relaunched before any lane
  admission. The exact source and test tree checks remain in place.
* The broad K runner was live at **119/400** arm markers with **29/100**
  complete strict four-arm states and no marker, candidate-count, or
  sample-key errors. This partial sample does not settle default K. The
  latest required reference-safety scan passed **141 worktrees** at
  `build/scratch/duel/reference_safe_20261215_1209.log`.

## 194. Codex continuation (2026-12-15 12:23 UTC)

* The integration tree now has three more source-pinned watchers at
  `build/scratch/duel/m1_m2/`: **23-job goldfish/control identity** after
  full units (PID **1707752**), **48 Telepathy/wire/Morph/known route jobs**
  after its build (PID **1707899**), and a **10-job paired Cyclone/Hydras M1
  focus** on the main-2 child versus integration binaries (PID **1708357**).
  Each checks exact commit and `src` tree, clean `src`/`test`, manifest/cards
  hashes and binary provenance before entering the small lane. The focus
  verifier requires all ten matched `.wins` and `[duel]` rows, before/after
  traces for moved games, and a live beginning-of-combat Wave exile of
  Kalonian Hydra or Emrakul on the integrated binary. Shell syntax and
  verifier Python compilation passed. No batch has run yet: both Windows
  builds are still in progress, and the local binaries are queued.
* An offline seed-21 **in-process/split viewer parity** watcher on the same
  integration binary is queued at `m1_m2/viewer_s21_after_build.sh`, PID
  **1709173**. It pins the source, decks, cards, driver and comparator, waits
  for the local Release build, and drives both routes with heuristic-default
  human choices. It does not start or restart the primary viewer server.

## 195. Codex continuation (2026-12-15 12:27 UTC)

* The integration tree has a source-pinned **legacy NC-off** watcher at
  `m1_m2/nc0_after_units.sh`, PID **1711690**. It waits for the integrated
  full units and the existing baseline→combined→main-2 three-arm comparison,
  verifies both Release binaries, then runs the same 12-job manifest on the
  M1+m2 integration binary. The existing strict verifier compares the saved
  main-2 arm with the integrated arm, checking complete route jobs, seeds,
  result digests and zero split gaps and reporting paired outcome/CPU deltas.
  Manifest, cards, verifier and source hashes are pinned. Shell syntax passed;
  no arm has run yet, and any NC-off difference still needs trace review.

## 196. Codex continuation (2026-12-15 12:33 UTC)

* The isolated corrected wire-stamp branch completed its outstanding gates:
  `wire_stamps/parity.ALL.DONE=rc=0` reports **24 exact route jobs**, eight
  `peer_fb`/split pairs, **zero split gaps**, and no in-process differences.
  `wire_stamps/fcdiag.ALL.DONE=rc=0` completed its one-game Merfolk field
  probe. The latter is diagnostic completion, not field parity: among 13
  import comparisons, **four still name `player_dealt_damage_this_turn`**.
  The hidden hand+library multiset matched at all 13 points. The branch's
  `AllScalarsOf`/`StatePatchOf` macro skips `std::array` fields; the public
  `noncombat_damage_received_this_turn` counter is also skipped, while the
  equally shaped `combat_hand` array contains private card numbers and must
  remain on the hand-stamp summary path.
* A narrow correction is clean and pushed as
  `wip/duel-public-damage-arrays` at **`e9ec1ac182db05fedc9ca6ef66ef4e49d771155d`**
  (`src` tree `f6bb85db33215e78b9055e69886340694f0e944c`, parent
  `c4318483a`). It explicitly exports, patches and imports just the two
  public damage arrays; a focused NC unit requires their values on the scalar
  wire and checks that private `combat_hand` and `m1_hand` are absent. `git
  diff --check` passed. Windows CI **49540479911** is building the exact
  commit; its watcher PID **1716725** uses `gh run watch --interval 60
  --exit-status`. The source- and test-tree pinned Linux Release, focused
  one-case and full-unit gate PID **1716878** waits for CI. A one-game
  Merfolk forecast-field diagnostic PID **1717254** waits for that build and
  requires both public damage arrays to match after import. No verdict on
  this new branch exists yet; the fix is a demonstrated wire omission, not a
  proven cause of the interactive viewer seed-21 divergence.
* The M1+m2 integration CI **49538245330** and main-2 child CI
  **49528958868** are still in their Windows Release build steps. The broad
  K probe reached **124/400** arm markers and remains live. The prior
  reference-safety scan passed **142 worktrees** at
  `reference_safe_20261215_m1m2_1224.log`; the newly created public-array
  worktree needs the next scan.

## 197. Codex continuation (2026-12-15 12:36 UTC)

* The public-array child now has the landing-tree checks queued behind its
  exact-commit CI and source-pinned Release build: **23-job goldfish/control
  identity** (PID **1718179**), **48 Telepathy/wire/Morph/known route jobs**
  (PID **1718181**), and offline seed-21 **in-process/split viewer parity**
  (PID **1718186**). A 12-job legacy **NC-off** arm and strict parent→child
  report (PID **1718402**) waits for the integrated parent NC-off comparison;
  a 10-job paired Cyclone/Hydras **M1 focus** against the M1+m2 parent
  (PID **1718757**) requires complete games, traces and a live BOC Wave use
  on the child. These scripts pin exact source commits/trees, manifests,
  cards and binary provenance; shell syntax and Python verifier compilation
  passed. All remain queued and have no route verdict.

## 198. Codex continuation (2026-12-15 12:47 UTC)

* A read-only `git merge-tree --write-tree feature/control-mode
  wip/duel-public-damage-arrays` exited 0 with tree
  `fda034d922e799c447e38cc1f8ff17427bf878e2`. Its `src` tree
  `f6bb85db33215e78b9055e69886340694f0e944c` and `test` tree
  `69326eedefcdad45458c8e80cb7927b0779e0941` are **byte identical**
  to the pushed public-array child. The primary's intervening handoff commits
  add no extra source/test delta to that candidate. This proves a clean
  prospective source merge, but no source is landed and the candidate still
  needs its CI, Linux, route, viewer and NC-off verdicts.
* A read-only strict K marker audit at **126/400** arms found **31/100**
  complete four-arm states, with no marker, candidate-count or sample-key
  errors. The runner PID **1398581** remains live; no default-K decision is
  made from this partial sample. The current 143-worktree reference-safety
  scan is running at `reference_safe_20261215_wait_1246.log`.

## 199. Codex continuation (2026-12-15 12:49 UTC)

* **The seed-21 viewer private-state diagnostic completed** on pinned
  `viewer_c17/mtg_diag`: `viewer_c17/{inproc,split}/run.DONE=rc=0`,
  `ALL.DONE=rc=0`, and `analyze.DONE=rc=0`. Both routes kept the same B
  opening hand `15,2,31,47,25,19,59` and their first-turn public events
  matched (Watery Grave, Ponder, 2 life). The first private checkpoint after
  B's turn one differs: in-process B hand ends in card **10**, split in **52**;
  their libraries differ, and search count is **0 in-process versus 1 split**.
  Split also records an extra T1 NC-K re-solve. `ApplyTopDisposition` calls
  `ShuffleAfterSearch` on Ponder's shuffle choice, so this evidence identifies
  a **Ponder keep/order versus shuffle** divergence during B's first turn,
  before the human's first differing frame 10. It rules out different opening
  B hands and late display-only drift for this historical source. The exact
  Ponder looked cards and candidate values were not logged; `MTG_PONDER_TRACE`
  and `MTG_BLIND_TRACE` are existing default-off diagnostics if a later route
  still fails. The full route comparator remains red at frame 10, 39/39 frames
  (`viewer_c17/compare.txt`); `private_diff.txt` has the field comparison.
* This diagnostic binary predates the public scalar, hand-stamp, main-2 and
  public damage-array corrections. It does **not** prove the current
  `wip/duel-public-damage-arrays` candidate has the same divergence; its
  source-pinned offline seed-21 route comparison is queued and must decide
  that. No viewer default or primary server has changed.

## 200. Codex continuation (2026-12-15 13:01 UTC)

* The main-2 hidden-stamp child `wip/duel-m2-stamps` at exact commit
  `604de3c0fc3ec364cfff6a263e28551dc019d16b` **passed Windows CI**
  run `49528958868`, including its Release build, unit tests, viewer
  line-build and reference-safety steps. The source tree remains pinned at
  `3b8ce0797d75382e0a0c75cdf6f9a361b6830995`, with clean `src` and
  `test`. Its CI watcher wrote `m2_stamps/ci_watch.DONE=rc=0`; the Linux
  gate PID `1667523` has entered the small-job lane for its Release build.
  Focused and full Linux units, then identity, route, viewer and NC-off
  checks, still have no verdict.
* The M1+m2 integration Windows run `49538245330` and public-damage-array
  final-child Windows run `49540479911` remain in Release build. Their
  Linux gates and downstream source-pinned checks remain queued. The
  four-arm K probe is live at 131/400 `PROBED` markers; no default-K
  decision is supported yet.

## 201. Codex continuation (2026-12-15 13:15 UTC)

* The standalone Telepathy branch's source-pinned identity arm completed:
  `tpprimary/identity/DONE=rc=0` and `verify.DONE=rc=0` report **23/23**
  exact goldfish/control outcomes and play digests against baseline. This
  branch already passed Windows CI and Linux full units. Its Telepathy-on
  and parity routes still have no verdict, and the integrated final child
  has its own identity and route gates queued.
* A strict read-only audit using the pinned broad-probe reporter's `arm`
  verifier found **135/400** markers and **33/100** complete four-arm real
  states, with **zero** marker, candidate-count or sample-key errors. Of
  those 33 states, 25 have a contested choice. Relative to K32, the first
  recorded choice differs in 16 at K4, 12 at K8 and 10 at K16. This is a
  partial, order-biased sample; the 400-arm runner PID `1398581` remains
  live, and no default-K decision follows.
* The small-job lane is moving: the S1 upkeep Release build and combined
  fixture Release build are active; main-2 and later builds are waiting in
  admission order. The M1+m2 integration and public-array Windows runs
  remain in Release build. The post-commit reference-safety scan passed
  **143 worktrees** at `reference_safe_20261215_1302.log`.

## 202. Codex continuation (2026-12-15 13:36 UTC)

* **The first public-array final child failed Windows CI.** Run
  `49540479911` on exact `e9ec1ac182db05fedc9ca6ef66ef4e49d771155d`
  stopped in Release build: `test/unit/test_duel_wp10b.cpp:400` still named
  `duelhook::WindowSite`, while the integrated S1 priority hook defines
  `PrioritySite`. The error was in the M1 BOC unit introduced after the hook
  migration; `src` compiled through the reported failure. The old
  `public_arrays/gate.STOPPED` and downstream route/viewer stop markers are
  expected. The original M1+m2 CI `49538245330` still had no terminal
  verdict at this checkpoint, but its test tree contains the same stale
  type. No running source-pinned worktree was edited.
* The one-line test correction is clean and pushed on persistent worktrees:
  parent `wip/duel-m1-m2-ci-fix` at **`8b6fd09d2dcd53ac25a7a9535dc59722dc922a7e`**
  (`src` tree `9821b878f4d039b98ce8664b5513e6065aec4203`, `test` tree
  `c6c5d660d8a82711a51c723549727c402fc9b5b9`) and final child
  `wip/duel-public-arrays-ci-fix` at **`89129df2435386425f7b9383dc90d10bbdc1db7d`**
  (`src` tree `f6bb85db33215e78b9055e69886340694f0e944c`, `test` tree
  `981ce1c4dcafbe2efb797ac6bf98cdbb05ce24c2`). Both have no remaining
  `duelhook::WindowSite`, `WindowFn` or `t_window` references in `src` or
  `test`; `git diff --check` passed. Their exact-commit Windows CI runs are
  **49551710248** and **49552143890**, watched with 60-second polling.
* Linux Release, focused M1/public-array units and full units are queued
  independently of CI on the parent (gate PID **1765976**) and final child
  (gate PID **1766613**) through the small-job lane. Source-pinned final
  child watchers are queued for 23 identity jobs (PID **1767100**), 48
  Telepathy/wire/Morph/known routes (**1767101**), Merfolk public-damage
  field diagnostic (**1767102**), and offline seed-21 viewer parity
  (**1767103**). A conditional Ponder/blind-choice trace watcher
  (**1767295**) runs only if that viewer parity fails. The corrected
  parent→child NC-off chain and paired M1 focus are queued (parent NC-off
  **1767732**, child NC-off **1767849**, M1 focus **1767850**). All scripts
  pin exact commits, source/input hashes and binary provenance; syntax and
  verifier compilation passed. None has a local verdict yet.
* A read-only `git merge-tree --write-tree feature/control-mode
  wip/duel-public-arrays-ci-fix` exited 0 with tree
  `8966e341db3a182a4737e39e905dc5fdf89b808d`; its `src` and `test`
  trees exactly match the corrected final child. This proves the current
  prospective merge shape, not the still-pending gates. The broad K probe
  remains live at 142/400 arm markers. Two new persistent worktrees raise
  the required next reference-safety scan to 145 worktrees.

## 203. Codex continuation (2026-12-15 13:49 UTC)

* The original M1+m2 integration Windows run `49538245330` finished
  **failure** on exact `c4318483a4a8e25222c285b47220ff5900494061`.
  Its failed build log names the same one root error as the first public-array
  child: `test/unit/test_duel_wp10b.cpp:400` uses nonexistent
  `duelhook::WindowSite`; the subsequent `site` errors are consequences.
  Thus both failed original branches are superseded by the already-pushed
  one-line test corrections `8b6fd09d2` and `89129df24`. Their exact-commit
  CI runs and source-pinned Linux gates remain live; no new CI verdict is
  claimed.
* The broad probe's strict read-only `arm` verifier found **145/400**
  `PROBED` markers and **36/100** complete four-arm states, with zero marker,
  candidate-count, or sample-key errors. In this still order-biased subset,
  28 states are contested; first choices differ from K32 in 19 at K4, 14 at
  K8 and 11 at K16. The K32 runner is active and no default-K decision is
  supported by the partial sample. The post-correction reference-safety
  scan passed **145 worktrees** at `reference_safe_20261215_1338.log`.

## 204. Codex continuation (2026-12-15 14:47 UTC)

* The corrected M1+m2 parent `wip/duel-m1-m2-ci-fix` at exact
  `8b6fd09d2dcd53ac25a7a9535dc59722dc922a7e` **passed Windows CI**
  run **49551710248**: Release build, units, viewer line-build and reference
  safety. Its source-pinned Linux build and subsequent unit/NC-off gates remain
  queued. The corrected final public-array child at `89129df24` is still in
  Windows Release build (run **49552143890**); none of its local gates has a
  verdict. The earlier S1 upkeep Release build passed, while the combined
  fixture Release build reached 474/521 objects. No integration source was
  landed.
* After the latest docs-only primary commit, read-only `git merge-tree
  --write-tree feature/control-mode wip/duel-public-arrays-ci-fix` exited 0
  with tree `10557829b405e679b684c250b110cb43a03aa297`. Its `src` tree
  `f6bb85db33215e78b9055e69886340694f0e944c` and `test` tree
  `981ce1c4dcafbe2efb797ac6bf98cdbb05ce24c2` exactly match the
  corrected final child. The required post-commit reference-safety scan
  passed **145 worktrees** at `reference_safe_20261215_1349.log`.
* The broad K probe's strict read-only `arm()` audit reached **158/400**
  markers and **39/100** complete four-arm states with zero marker,
  candidate-count, or sample-key errors. Thirty completed states are
  contested; first choices differ from K32 in 20 at K4, 16 at K8 and 11 at
  K16. This is still an order-biased partial sample, so no default-K decision
  follows. The probe runner is live. The existing Utvara declaration-time
  timing WIP `007e18db7` has already passed its Release build, focused test and
  full units; its identity and traced Dragons replays remain queued in the
  small lane, so no duplicate branch was made.

## 205. Codex continuation (2026-12-15 15:14 UTC)

* The corrected final child `wip/duel-public-arrays-ci-fix` at exact
  `89129df2435386425f7b9383dc90d10bbdc1db7d` **passed Windows CI** run
  **49552143890** at 15:13 UTC: Release build, units, viewer line-build and
  reference safety. Together with the corrected parent CI pass in §204, this
  clears the Windows compile defect from the stale `WindowSite` unit. Both
  Linux Release builds are still queued under the small-job lane; neither
  corrected branch has a local build, route, viewer, identity, M1 focus or
  NC-off verdict. Do not land the final child until those gates pass.
* The combined S1 fixture Release build passed (`s1_fixture_hookfix/build.DONE`
  is `rc=0`), following its earlier Windows CI pass. Its full units, identity,
  route and offline viewer parity gates are queued. The S1 upkeep Release
  build also passed; its full units are queued. The broad K probe remains
  live at 167/400 arm markers, with no default-K decision. The post-§204
  reference-safety scan passed 145 worktrees at
  `reference_safe_20261215_1449.log`. The primary checkout still has only
  the user's pre-existing benchmark and scratch-file changes outside this
  handoff.

## 206. Codex continuation (2026-12-15 17:41 UTC)

* Both corrected integration branches remain at their exact pushed commits
  with Windows CI green. The Linux builds of the corrected M1+m2 parent and
  public-array final child are still waiting in the FIFO small-job lane; no
  local identity, route, seed-21 viewer, M1 focus or NC-off verdict exists.
  The isolated main-2 hidden-stamp child has entered its Linux Release build
  and reached 290/521 objects. The protection-projection Release build passed.
  The combined S1 fixture Release build passed earlier; its units and route
  gates remain queued. No source has been landed on `feature/control-mode`.
* The Morph known-identity branch's 12-job Telepathy route batch and strict
  verifier both passed (`morph_known_enterknown/tp/{DONE,verify.DONE}=rc=0`);
  its remaining wire/Morph/known route batches are queued. The separate
  Utvara declaration-time WIP completed its 23-job identity batch with
  `utvara/id/DONE=rc=0`; its strict combined verifier waits for the queued
  traced Dragons replays, so that WIP is not yet landing-ready.
* A strict read-only audit of the broad K probe found **231/400** arm markers,
  **57/100** complete four-arm states from 12 decks, 43 contested states, and
  zero marker, candidate-count or sample-key errors. Relative to K32, first
  choices differ in 25 at K4, 20 at K8 and 14 at K16. For the paired K4/K8
  comparison, both match K32 in 31 states, only K4 in 1, only K8 in 6, and
  neither in 19. The deck-ordered partial sample cannot decide default K;
  the runner remains live. Disk has about 22 GiB free.

## 207. Codex continuation (2026-12-15 20:40 UTC)

* The fresh, source-pinned **K4-aligned Telepathy agreement batch passed**:
  36/36 jobs, matched `.wins`/`[duel]` results, complete traces and parsed
  `[agree]` coverage (`agree_k4/ag/strict.DONE=rc=0`). On informative
  draw-step probes, the opponent model matched the real whole-turn sequence
  in **169/213 (79.3%)** Telepathy cases versus **15/230 (6.5%)** without
  Telepathy. The cold oracle matched **212/213 (99.5%)** and **229/230
  (99.6%)**, respectively. Within Telepathy probes with a fully known hand
  and no privately known top card, the model matched **161/174 (92.5%)**.
  This is strong evidence of the intended information benefit; it is not
  exact model/real equivalence.
* The strict report classifies Telepathy model disagreements as 29 hand,
  2 private-top, 8 in-turn draw, 1 response, and **4 `info:other`**. The
  latter remain review candidates. One is Cyclone's random library reveal:
  the model cast Emrakul where the real/oracle turn cast Curator. One is an
  opening Scalding Tarn versus Steam Vents choice; two are Creature Giving
  Sylvan Scrying turn choices. Their hands were revealed, but the modeled
  library remains sampled, so the current trace does not establish whether
  those three are defects. The aligned cold oracle's near-exact result
  supersedes the earlier mismatched-K oracle residual; do not treat the old
  29 `engine:other` cases as current engine evidence.
* Both corrected integration branches passed their exact-commit Windows
  CI runs. The corrected M1+m2 parent Linux Release build passed; its focused
  and full units remain queued. The final public-array child Linux build was
  at 227/521 objects at this checkpoint, with identity, route, offline
  viewer seed-21, M1 focus and NC-off checks queued behind it. No source has
  been landed. The broad K probe had 278/400 arm markers; its deck-ordered
  partial sample cannot decide the K4/K8 default.

## 208. Codex continuation (2026-12-15 21:23 UTC)

* The corrected final public-array child `89129df24` **passed its local Linux
  Release build** (`public_arrays_fix/build.DONE=rc=0`). The resulting binary
  reports exact commit `89129df2435386425f7b9383dc90d10bbdc1db7d`, source
  tree `f6bb85db33215e78b9055e69886340694f0e944c`, clean source, and
  Release mode. Its focused/full units, identity, routes, seed-21 viewer,
  M1 focus and NC-off checks are still queued. A read-only merge-tree after
  docs commit `fe94704ee` exited 0; the prospective merge's `src` and `test`
  trees still exactly match that child. No integration source was landed.
* The combined S1 fixture hookfix `eac531492` passed its local Release build
  and **4,730/4,730** full unit cases (`s1_fixture_hookfix/ALL.DONE=rc=0`).
  Its 12-job Telepathy route batch passed the strict verifier with four
  `peer_fb`/split pairs and zero split gaps. The report also records an
  in-process difference for `TPW__merfolk__e001_g02`; therefore this is
  component coverage, not three-route parity. Its separate identity, wire
  and offline viewer checks remain queued.
* The K probe's read-only `arm()` verifier reached **278/400** valid markers
  and **69/100** complete four-arm states, with zero marker or sample-key
  errors. Of the 49 contested completed states, first choices differ from
  K32 in 28 at K4, 23 at K8 and 17 at K16; both K4 and K8 match in 38,
  only K4 in 3, only K8 in 8, and neither in 20. This deck-ordered partial
  sample does not settle default K. The long Merfolk Turns K16 arm completed
  after about 37 minutes, advancing to 279 markers; its K32 arm is live.
* The post-§207 reference-safety scan passed 145 worktrees at
  `build/scratch/duel/reference_safe_20261215_2043.log`. The primary
  checkout still has only the user's pre-existing benchmark and scratch
  changes outside the handoff.

## 209. Codex continuation (2026-12-15 22:08 UTC)

* The isolated S1 priority-hook rename at `a772b5c32` passed its 20-job
  in-process/split parity batch and strict verifier:
  `s1priority/parity/{batch,verify,ALL}.DONE=rc=0`. All **10/10** paired K4
  games have exact `.wins`, duel fields and forecasts, and all **10/10**
  split routes have zero channel gaps. Its earlier Linux Release build,
  **4,696/4,696** full units and **23/23** exact goldfish/control identity
  checks also passed. The separate 63-duel identity gate is deliberately
  queued behind the broad K probe and is still required before landing.
* The broad K probe's strict read-only `arm()` audit reached **305/400**
  valid markers and **76/100** complete four-arm states from 16 decks, with
  zero marker, candidate-count or sample-key errors. Fifty-four completed
  states are contested; first choices differ from K32 in 31 at K4, 25 at
  K8 and 19 at K16. K4 and K8 both match K32 in 42 states, only K4 in 3,
  only K8 in 9, and neither in 22. This remains a deck-ordered partial
  sample; no default-K decision follows.
* Both corrected integration branches retain green Windows CI and local
  Linux Release builds. Their focused/full units and the final child's
  identity, route, seed-21 viewer, M1 focus and NC-off checks remain queued.
  No integration source or split-viewer default was landed.

## 210. Codex continuation (2026-12-15 22:43 UTC)

* The main-2 hidden-stamp child `604de3c0f` passed two more source-pinned
  route gates. Its 12-job Telepathy verifier reports four exact
  `peer_fb`/split pairs with zero gaps (`m2_stamps/tp/verify.DONE=rc=0`);
  direct in-process still differs on `TPW__merfolk__e001_g02`. Its six-job
  main-2 verifier reports two exact `peer_fb`/split pairs, zero gaps and a
  live Skewer the Critics stage in both known-card modes
  (`m2_stamps/m2_routes/ALL.DONE=rc=0`). These are component verdicts; full
  units, identity and offline seed-21 viewer parity remain pending.
* The S1 attack-trigger work now has two **pushed, isolated WIP commits**.
  `wip/duel-s1-attack-snapshot` at exact `482b51689396a0e9a05f3246ee9f0240a6e9b728`
  (`src` tree `2e633c61587bf32e718ebdc10613aee1bc1fdc43`, `test` tree
  `c3cd3099467f05857cd3b6382b97b3dabc331387`) captures Beastmaster
  Ascension's separate quest objects and Inferno Titan's damage object
  immediately after attackers are declared. Its focused unit simulates the
  quest source changing control and the Titan leaving before the later
  helper resolves. The source-pinned Linux gate PID **1996781** is queued in
  the small lane; exact-commit Windows CI run **49663791666** is watched with
  a 60-second interval.
* Its child `wip/duel-s1-attack-modal-snapshot` at exact
  `ceca2116df09810cf9ef8e49e4d46c880999d98d` (`src` tree
  `24603f162bdc94e519c16b6d8041451ee8eb4aab`, `test` tree
  `e83062d93eee3b20500470bdcfcd40f1ed76c119`) captures Tectonic
  Giant's mode at declaration, before Titan damage can change the life
  threshold, and resolves the captured object after its source leaves. Its
  focused test covers both cases. Windows CI run **49664787140** is watched;
  source-pinned Linux gate PID **1999143** waits for the parent gate. The
  child worktree is `/tmp/duel-s1-attack-modal`; its commit is pushed, so the
  source is protected if the temporary checkout disappears. Neither WIP
  opens an attack-trigger priority point: per §3.3 of the stack design, all
  other attack-trigger helper categories must be captured first. Neither
  WIP is landing-ready without CI, Linux units and a duel-digest audit.
* The broad K probe reached 330/400 arm markers, with its runner live.
  The lane's 60-game EE/Wurm parent arm reached 30/60 `.wins`; that running
  comparison still occupies two small-lane slots. The corrected final
  public-array integration child remains unlanded while its Linux unit,
  identity, route, viewer and NC-off gates wait in FIFO order. The
  post-worktree reference-safety scan passed **147 worktrees** at
  `build/scratch/duel/reference_safe_20261215_2237.log`.

## 211. Codex continuation (2026-12-15 22:46 UTC)

* The first Tectonic child CI run **49664787140 failed in Windows Release
  compile** on exact `ceca2116d`: two impulse-choice/logging references to
  `self` remained after the resolver switched to a captured `source`. The
  later overload errors were consequences. Its queued Linux gate PID
  1999143 was stopped before admission and marked superseded; it must not
  be read as a current test verdict.
* The two references are corrected and pushed on the same WIP branch at
  exact **`6a3b210cd522e9e9a5a28d5ba7a8a81ed0e59e01`** (`src` tree
  `d73dfc1132cdca44df50af91526e37f7d1120e2b`, unchanged `test` tree
  `e83062d93eee3b20500470bdcfcd40f1ed76c119`). `git diff --check`
  passed. Its new exact-commit Windows CI run **49666080815** has a
  60-second watcher; the replacement source-pinned Linux gate PID
  **2006161** waits for the quest/damage parent gate. No attack-trigger
  source is landed.

## 212. Codex continuation (2026-12-15 22:52 UTC)

* A targeted Telepathy forecast attribution is queued at
  `build/scratch/duel/tp_fcdiag_merfolk/` under PID **2012606**. Its five
  `peer_fb` arms rerun `TPW__merfolk__e001_g02` from the pinned main-2
  source `604de3c0f` with `fc_diag` 1 (real hidden zones), 2 (live AI),
  3 (both), 6 (real state and live AI harness), and 24 (public-import
  fidelity notes and state diff). It compares each `.wins` result to the
  existing direct in-process and public `peer_fb` hashes. The run is in
  the FIFO small lane; no attribution result exists yet. This is needed
  before claiming which private field causes the current Merfolk mismatch.
* The S1 declaration batch has a third pushed WIP child:
  `wip/duel-s1-attack-hone-snapshot` at exact
  **`3002b80171e674fb81ce84a8f91ad03c1e923843`** (`src` tree
  `3e25ccb175807903abddc201ab6562eec2a3983d`, `test` tree
  `3e4ba9857d4eed154265424221b154d8d6f07a6d`). It captures
  Dwalin's hone trigger before earlier helpers resolve. A focused test
  removes Dwalin after declaration and checks its already-triggered
  counter still reaches Bone Saw. `git diff --check` passed. Windows CI
  run **49667632052** is watched at a 60-second interval; source-pinned
  Linux gate PID **2014247** waits for that CI and the modal parent gate.
  No attack priority point is open yet; §3.3's other trigger groups remain.
* The post-§211 reference scan finished successfully over **147**
  checkouts/worktrees at
  `build/scratch/duel/reference_safe_20261215_2247.log`. It preceded
  creation of the hone child worktree. The broad K probe reached 336/400
  markers with its runner live. Final integration gates remain queued;
  no integration source or split-viewer default was landed.
* After the hone worktree was created, the mandatory reference scan passed
  **148** checkouts/worktrees at
  `build/scratch/duel/reference_safe_20261215_2253.log`. A fresh
  `git merge-tree --write-tree HEAD 89129df2435` at the primary docs-only
  tip was conflict-free; the prospective merged `src` and `test` trees
  exactly equal the final public-array child's trees. This is merge-shape
  evidence only; it does not replace the pending runtime gates.

## 213. Codex continuation (2026-12-15 23:01 UTC)

* Correction to the earlier forecast attribution hypothesis: the **normal
  in-process `RunDuel` already calls `ScratchForecast`**, not `MakeForecast`
  on Y's real state. At `DuelRunner.cpp:4470` it exported Y with
  `ExportJsonOf(Y)` (default `reveal_hand=false`), whereas `LocalPeer`'s
  `peer_fb` and the split route request
  `ExportJsonOf(Y, ViewRevealsHand(xv))`. On X's first turn, X's Telepathy
  can be absent from Y's stale projected board, so the direct export samples
  a hand X is entitled to see. The existing
  `test_duel_proc.cpp` requester-board Telepathy unit demonstrates this
  state shape. This call-site difference is a concrete candidate cause for
  `TPW__merfolk__e001_g02`; the route rerun must still prove it.
* The five-arm `tp_fcdiag_merfolk` attribution job PID **2012606** was
  stopped **before FIFO lane admission** and marked `STOPPED` as superseded.
  It yielded no parity verdict and should not be resumed as if completed.
* A one-line behavior candidate plus explanation is pushed on
  `wip/duel-telepathy-inproc-reveal` at exact
  **`4a04badefe84c9a255dd55a1845d263463514a28`** (`src` tree
  `f42ab920e831a994d1ae541a9057638c5eb5c797`, unchanged `test` tree
  `981ce1c4dcafbe2efb797ac6bf98cdbb05ce24c2`). It passes
  `ViewRevealsHand(xv)` to the direct forecast export, mirroring the public
  peer and split routes; unrevealed hands still export hidden. `git diff
  --check` passed. Exact-commit Windows CI run **49669066895** has a
  60-second watcher; source-pinned Linux gate PID **2022554** waits for it,
  then builds, runs full units and all 12 Telepathy route jobs. The new
  strict verifier requires exact direct/peer_fb/split `.wins`, duel fields
  and forecast lines, with zero split gaps. It was verified RED on the
  old `m2_stamps/tp` result, naming exactly the known Merfolk case.
  No landing or default flip follows until the new gates pass.

## 214. Codex continuation (2026-12-15 23:06 UTC)

* The standalone Telepathy staging branch `8d9fe6db4` finished its full
  source-pinned gate with `tpprimary/ALL.DONE=rc=0`: Windows CI, Linux
  build/full units, 23/23 goldfish/control identity, 21/21 non-Telepathy
  duel digests, and the eight-job Telepathy peer/split parity batch all
  passed. The parity verifier reports four exact `.wins`, `[duel]` and
  forecast pairs with zero split gaps (`tpprimary/parity/verify.DONE=rc=0`).
  **Do not land this standalone branch yet:** that verifier omits the direct
  in-process route, whose requester-board Telepathy export is known to omit
  the revealed hand. The corrected combined child `4a04badef` has the
  required strict three-route gate queued. Green component gates do not
  prove the user's normal-play/viewer parity requirement.
* The corrected M1+main-2 parent `8b6fd09d2` passed its focused Linux M1
  case (`m1_m2_fix/focused.DONE=rc=0`, one case, 55 assertions). Full units
  remain queued. The post-branch mandatory reference scan passed **149**
  checkouts/worktrees at
  `build/scratch/duel/reference_safe_20261215_2302.log`.

## 215. Codex continuation (2026-12-15 23:09 UTC)

* The attack declaration batch has a fourth pushed WIP child,
  `wip/duel-s1-attack-choose-snapshot` at exact
  **`3d87efec0ca9d130a2717c26dc1aa21812f59796`** (`src` tree
  `dced2c384de50ffe66025f54f91e3cd5e3b8e546`, `test` tree
  `78b2c01e63683a7b1b96a1bc1f9607b1498317f0`). The duel-hook path
  captures Elder Gargaroth's source and chosen mode immediately after
  attacker declaration; its helper later resolves that record even if the
  attacker leaves, without rereading a changed pin or calling the human
  chooser twice. With no hook, the existing helper path remains. The new
  focused test removes the source and changes the later pin, then requires
  the original life-gain mode. `git diff --check` passed. Windows CI run
  **49670548349** is watched at a 60-second interval; source-pinned Linux
  gate PID **2030353** waits for CI and the hone parent before build, four
  focused cases and full units. This is still only one of §3.3's attack
  categories; no trigger priority point has been enabled.
* The broad K probe reached 342/400 arm markers with its runner still live.
  The corrected final integration and Telepathy direct-export gates are
  queued. No source was landed on `feature/control-mode`.

## 216. Codex continuation (2026-12-15 23:15 UTC)

* The required post-choose-child reference scan passed **150**
  checkouts/worktrees at
  `build/scratch/duel/reference_safe_20261215_2309.log`.
* The fifth pushed attack-capture WIP child is
  `wip/duel-s1-attack-militia-snapshot` at exact
  **`4a7c70acdbb3ed863b4d89ae150541414820edb9`** (`src` tree
  `ac4a8dec0ddb4129b83ca4ed2082813d527c1d50`, `test` tree
  `875e92c608b24c745554ff7427a7b951ae9aa7b7`). It records one
  Militia's Pride trigger per declared nontoken attacker and Pride watcher
  at declaration, retaining both stable card numbers. The duel-hook
  resolution path pays the optional {W} and creates its tapped attacking
  token even after the nonattacking Pride source leaves; the null-hook
  resolver remains unchanged. Its focused test removes the Pride before
  resolution and checks the payment, token and attacking list. `git diff
  --check` passed. Exact-commit Windows CI run **49671767647** has a
  60-second watcher; source-pinned Linux gate PID **2037619** waits for CI
  and the choose-one parent, then build, five focused cases and full units.
  No attack priority point is open yet; §3.3's remaining categories and a
  duel-digest audit are required before landing any S1 attack trigger.
* The broad K probe reached 345/400 markers with its runner live. The
  Telepathy direct-export correction and combined integration gates remain
  pending; no source was landed on the primary branch.
* After the Militia child worktree was created, the reference scan passed
  **151** checkouts/worktrees at
  `build/scratch/duel/reference_safe_20261215_2316.log`. A fresh
  conflict-free `git merge-tree --write-tree HEAD 4a04badef` returned
  `ac683f7b00759b2d448e7a6b37ae7f172054ee6d`; its prospective `src`
  and `test` trees exactly match the pinned Telepathy-corrected child.
  Merge shape is clear, but runtime gates are still pending.

## 217. Codex continuation (2026-12-15 23:24 UTC)

* Two more declaration-time watcher categories are implemented as separate
  behavior commits on pushed branch `wip/duel-s1-attack-watchers-snapshot`.
  `0c5296082` captures Harbin's nonattacking watcher and freezes the
  five-Soldier predicate; its test removes Harbin before the team pump.
  Final tip **`aea0f33f9037b1d79530356f9de82235502e0eeb`** adds
  Raggadragga's nonattacking watcher and the declared mana-ability
  attackers' stable card numbers; its test removes Raggadragga and still
  untaps the attacker. The final `src` tree is
  `6ab46191a1cee958bda790cb67a7a5e94e133bc4`, `test` tree
  `b19eea294f90c749dc7d71d4647584d0646b6363`. Each captured path
  leaves the null-hook helper intact; `git diff --check` passed before each
  commit. Exact-commit Windows CI **49673288760** has a 60-second watcher;
  source-pinned Linux gate PID **2045923** waits for CI and the Militia
  parent, then build, seven focused cases and full units. Neither commit
  opens an attack priority point; §3.3's other trigger categories, rollout
  lockstep and digest audit remain before landing.
* The broad K probe reached 349/400 arm markers; runner PID **1398581**
  remained live. The corrected final integration/Telepathy route gates and
  offline seed-21 viewer parity remain pending. No source was landed on
  `feature/control-mode`.
* The required post-watcher-worktree reference scan passed **152**
  checkouts/worktrees at
  `build/scratch/duel/reference_safe_20261215_2325.log`.

## 218. Codex continuation (2026-12-15 23:34 UTC)

* The separate Utvara declaration-time correction `wip/duel-utvara-declare`
  remains pinned at **`007e18db7243ccb1771350590224091f4030a312`**.
  Its completed strict verifier is green (`utvara/verify.DONE=rc=0`):
  Release build, focused and full units, 23/23 goldfish/control identity,
  and five traced Dragons duels all passed. Three of those five changed
  duel outcomes or digest fields as expected from moving the token creation
  before the `AfterAttackers` window; the other two stayed exact. `git diff
  --check` and `git merge-tree --write-tree HEAD 007e18db7` were clean.
  Exact-commit Windows workflow run **49674654170** was started with
  `workflow_dispatch` and is watched at a 60-second interval. The correction
  is not landed until that run passes.
* The corrected Telepathy three-route child Windows run **49669066895**
  remains in its Release build step, so its source-pinned strict local gate
  has not advanced. The broad K probe reached 350/400 `PROBED` markers
  and its current K32 game was live; the EE/Wurm parent batch reached 49/60
  `.wins` and was also live. Neither result is ready for a default or
  landing decision.

## 219. Codex continuation (2026-12-15 23:48 UTC)

* A further isolated attack-capture child is pushed as
  `wip/duel-s1-attack-hydra-snapshot` at exact
  **`b89bada59f602c29b94979382515cf6e0f8d715f`** (`src` tree
  `a94ec28b2d9a67502169661df985ff85a93145e3`, `test` tree
  `5d68e519d51169beb0384fdc5c5c611a6c861a9b`). It captures
  Kalonian Hydra's declared team-doubling trigger before any earlier attack
  helper runs. The duel-hook resolver uses that captured source and
  controller even if the attacking Hydra leaves; the null-hook path retains
  the existing live scan. Its focused test removes Hydra before resolving
  and checks that another creature's +1/+1 counter doubles. `git diff
  --check` passed. Exact-commit Windows CI **49676426674** is watched at
  60-second intervals; source-pinned Linux gate PID **2062683** waits for
  CI and the watcher parent gate, then builds and runs eight focused cases
  and full units. This is still an S1 prerequisite, not an opened attack
  priority point; other §3.3 categories and the digest audit remain.
* The mandatory scan after creating that worktree passed **153**
  checkouts/worktrees: every untracked or modified reference is protected.
  The broad K probe reached 353/400 markers and the EE/Wurm parent batch
  reached 54/60 `.wins`; both workers remain live. Utvara, corrected
  Telepathy and the Hydra child Windows runs are still in progress.

## 220. Codex continuation (2026-12-15 23:59 UTC)

* The Hydra child checkout was initially created under `/tmp`, contrary to
  the repository's persistent-worktree rule. Before its local gate admitted
  any build, that gate was stopped and restarted against the same exact
  commit in `.claude/worktrees/duel-s1-attack-hydra` (new gate PID
  **2070422**). The persistent checkout's HEAD, `src` tree and `test` tree
  match the hashes in §219. The old checkout was removed with
  `safe_worktree_remove.sh` after both a 154-worktree reference scan and the
  script's own pre-removal scan passed. The exact-commit CI watcher PID
  **2062653** remains live. No source changed during the migration.
* The broad K probe reached 355/400 markers; the EE/Wurm parent batch
  reached 58/60 `.wins`. Both workers are live. Utvara and corrected
  Telepathy Windows builds remain in progress, so their integration gates
  have not advanced to a landing decision.

## 221. Codex continuation (2026-12-16 00:05 UTC)

* A further isolated S1 prerequisite is pushed as
  `wip/duel-s1-attack-exile-snapshot` at exact
  **`a0b860a78e7d0cdbbca6e80ea38f7c36c054e9bb`** (`src` tree
  `0fe06b4e98902d9dff61e0b7aa685ca62535ecfd`, `test` tree
  `0a02c0d3d6b21dcec80706c94495e289fc18cfb7`). It captures Ulamog,
  the Ceaseless Hunger's declared library-exile trigger (source,
  controller and count) before earlier helpers run. The duel-hook resolver
  uses the captured record after the attacker leaves; the null-hook helper
  retains its live scan. A new focused test removes Ulamog and requires
  twenty cards to leave a 21-card defending library. `git diff --check`
  passed. Exact-commit Windows CI **49679898614** is watched by PID
  **2081594**; local pinned gate PID **2081629** waits for CI and the Hydra
  parent gate, then builds and runs nine focused cases and full units.
  No attack priority point is opened and no S1 capture is landing-ready
  without the remaining §3.3 categories and duel-digest audit.
* The EE/Wurm parent arm completed its 60-game batch at
  `ee_wurm/ab/parent/batch.DONE=rc=0`. Its candidate arm is queued in
  `box_lane` (no `.wins` yet); the paired verifier has not run. The broad
  K probe remains live at 355/400 arm markers. Corrected Telepathy and
  Utvara Windows workflows are still in their Release build steps.
* The post-worktree reference scan subsequently passed **154**
  checkouts/worktrees with every untracked or modified reference protected.
  The K probe reached 356/400, and corrected Telepathy Windows CI moved
  from Release build to unit tests; its strict local route gate remains
  pending.

## 222. Codex continuation (2026-12-16 00:14 UTC)

* Corrected Telepathy direct-export commit
  **`4a04badefe84c9a255dd55a1845d263463514a28`** passed its exact
  Windows workflow **49669066895** (`status=completed`,
  `conclusion=success`, matching `headSha`). The detached watcher wrote
  `tp_inproc_reveal/ci_watch.DONE=rc=0`; pinned local gate PID **2022554**
  moved into the two-slot FIFO lane for its Release build. Full Linux units
  and the strict direct/peer_fb/split Telepathy route batch are still
  pending, so this is not a parity or landing verdict.
* The first S1 attack-capture commit **482b51689396** and corrected modal
  **6a3b210cd522**, hone **3002b80171e6** all passed exact Windows CI.
  Their source-pinned local chain remains queued. The broad K probe
  reached 357/400 markers. The EE/Wurm parent arm completed 60/60; its
  candidate arm remains queued for two lane slots with no `.wins` yet.

## 223. Codex continuation (2026-12-16 00:23 UTC)

* A further isolated S1 watcher-capture child is pushed as
  `wip/duel-s1-attack-mavren-snapshot` at exact
  **`f5f9464af651ccc0ce1dc508cb0a3532999b5eda`** (`src` tree
  `ffe1774ee7a9a712a65e0aa8fc0d2ee5cb554feb`, `test` tree
  `3695aa61eb7e8b0af9cdaeed5788bfacbbfe9efb`). It captures
  Mavren Fein's nonattacking watcher trigger at declaration, including
  the one-or-more nontoken Vampire predicate and token specification.
  Its duel-hook resolver still makes the 1/1 Vampire token if Mavren
  leaves before the later helper; the null-hook resolver retains its
  existing live scan. The focused test removes Mavren after capture and
  checks the created token. `git diff --check` passed. Exact-commit
  Windows CI **49682246884** is watched by PID **2092501**; pinned Linux
  gate PID **2092544** waits for it and the Ulamog parent gate, then
  builds, runs ten focused cases and full units. The attack priority
  point is still closed pending all §3.3 capture categories and digests.
* The required post-worktree scan passed **155** checkouts/worktrees;
  every untracked or modified reference is protected. The broad K probe
  reached 360/400 markers. The EE/Wurm candidate remains queued with no
  `.wins`; Utvara Windows CI is still building. No source was landed on
  the primary branch.

## 224. Codex continuation (2026-12-16 00:40 UTC)

* Another isolated S1 capture child is pushed as
  `wip/duel-s1-attack-guide-snapshot` at exact
  **`d4a8d72f44c7b4b6e21e05364f4b9c33a1f9e8d2`** (`src` tree
  `da72d2e14f7ba0658c373b77f26ff10dbd7dd034`, `test` tree
  `9d4c165e517d155a91cd04c265dccb98ca19b089`). It captures each
  declared Goblin Guide reveal trigger at declaration, retaining the
  source and controller so an earlier response cannot erase the reveal
  by removing Guide. Its focused test removes Guide after capture, then
  requires the revealed Forest to enter the defending hand while the next
  library card stays put. The null-hook helper keeps its existing live
  scan. `git diff --check` passed. Exact-commit Windows CI **49683901732**
  is watched by PID **2100976**; pinned Linux gate PID **2101018** waits
  for CI and the Mavren parent gate, then builds, runs eleven focused
  cases and full units. The attack priority point remains closed pending
  the other §3.3 capture categories and duel-digest audit.
* The required post-worktree reference scan passed **156**
  checkouts/worktrees with every untracked or modified reference protected.
  The broad K probe reached 363/400 arm markers. The EE/Wurm candidate
  remains queued with no `.wins`; corrected Telepathy Linux build is also
  queued. Utvara Windows CI is still building. No source was landed on
  `feature/control-mode`.

## 225. Codex continuation (2026-12-16 00:49 UTC)

* Utvara's exact Windows workflow **49674654170** completed successfully at
  `007e18db7243ccb1771350590224091f4030a312`, matching its source-pinned
  Linux Release build, focused test, full 4,697-case unit suite, and strict
  identity/expected-delta verifier. The validated fix was cherry-picked onto
  `feature/control-mode` as **`e1ffe7cd6`**. It has not been pushed to the shared
  branch; the queue is still owned by `bb-exploration`, and the intended landing
  will batch it with the other ready duel changes.
* The corrected direct-route Telepathy child remains Windows green at exact
  `4a04badefe84c9a255dd55a1845d263463514a28`. Its source-pinned Linux
  Release build is waiting in the two-slot FIFO lane; full units and strict
  12-route parity remain pending. The broad K probe reached **366/400** arm
  markers, and EE/Wurm's candidate arm still has no `.wins` while queued in the
  same lane. No parity or default-K verdict is available yet.
* S1 attack capture remains a prerequisite scaffold. The next isolated child,
  from the Goblin Guide snapshot, will capture Jorn's attack-trigger identity
  and event at declaration; no attack priority point is open. Its persistent
  worktree checkout is in progress under `.claude/worktrees/`.

## 226. Codex continuation (2026-12-16 00:54 UTC)

* The next isolated S1 attack-capture child is pushed as
  `wip/duel-s1-attack-jorn-snapshot` at exact
  **`1c3de3b458f26dd22ba53d58175475c510ea48e4`** (`src` tree
  `c461d544aed6346e4dcafcbb9b5f8a43c26331a5`, `test` tree
  `f69acd017004d8a9192c899f17873875f8a94e3c`). It records every
  declared Jorn trigger before other attack helpers run; the later snow-untap
  check uses that batch even if Jorn leaves. The null-hook path and rollout
  keep the existing live scan. The focused test removes Jorn after capture and
  checks that the saved trigger still fires. `git diff --check` passed. Exact
  Windows CI **49687438640** is watched by PID **2113821**. Source-pinned Linux
  gate PID **2113862** waits for that CI and the Goblin Guide parent gate, then
  builds, runs twelve focused cases and full units. No attack priority point is
  open; the remaining §3.3 categories and digest audit are still required.
* The required post-worktree scan passed **157** checkouts/worktrees: every
  untracked or modified reference was protected on origin or the autosave
  branch.

## 227. Codex continuation (2026-12-16 01:02 UTC)

* Exact Windows CI **49679898614** for Ulamog source
  `a0b860a78e7d0cdbbca6e80ea38f7c36c054e9bb` failed compiling the
  focused test: `test_duel_wp10a.cpp:933` calls `Library::clear()`, which that
  type does not provide. The later Goblin Guide test has the same call. The
  repository's unit tests reset libraries with `Library{}` assignment. The
  Ulamog gate wrote `STOPPED`; downstream Mavren, Guide and Jorn gates cannot
  validate against that parent. A corrected combined child from the Jorn tip
  is being prepared with both test resets, then will receive a new exact
  Windows CI and Linux gate. Earlier failed source-pinned WIP branches remain
  untouched. This is a test portability correction; no engine rule conclusion
  is inferred from the failed build.

## 228. Codex continuation (2026-12-16 01:06 UTC)

* The corrected combined S1 child is pushed as
  `wip/duel-s1-attack-combined-ci-fix` at exact
  **`e34b0d0aa93c23829379cddbf38b89932a994338`** (`src` tree unchanged
  from Jorn, `c461d544aed6346e4dcafcbb9b5f8a43c26331a5`; `test` tree
  `b2b2d61e7f8ee093975ac007199f00830ad6c56c`). It changes only the
  Ulamog and Goblin Guide test library resets from invalid `clear()` calls to
  the established `Library{}` assignment. `git diff --check` passed. Exact
  Windows CI **49689207921** is watched by PID **2123136**. Its independent
  source-pinned Linux gate PID **2123168** waits for CI, then builds, runs the
  twelve S1 focused cases and full units; it does not depend on the failed
  Ulamog parent gate. The persistent worktree is
  `.claude/worktrees/duel-s1-attack-ci-fix`.
* The broad K probe reached 369/400 markers. Telepathy's exact Linux build
  and EE/Wurm candidate batch remain queued in the small-job lane. The
  post-worktree reference scan **passed 158** checkouts/worktrees: every
  untracked or modified reference is protected on origin or the autosave
  branch. At 01:09 UTC the broad probe had reached 370/400 markers; the
  Telepathy build and EE/Wurm candidate batch were still queued.

## 229. Codex continuation (2026-12-16 01:15 UTC)

* Another isolated S1 attack-capture child is pushed as
  `wip/duel-s1-attack-battlecry-snapshot` at exact
  **`f29940882833038682b846c3b67cefb74ee395a0`** (`src` tree
  `3eca35012959ac18723fc5742d355b99e4181bd1`, `test` tree
  `920156ba3d6b9d0f9c430febf24878d2fb370086`). It captures each
  declared battle-cry source, controller and power before other attack
  triggers resolve. At the later helper, a removed source still pumps the
  surviving attackers, while a surviving source is excluded from its own
  pump. Its focused test has two Accorder Paladins, removes one, and checks
  both the preserved contribution and self-exclusion. The null-hook and
  TurnSolver rollout paths retain the live scan. `git diff --check` passed.
  Exact Windows CI **49690894083** is watched by PID **2131912**. Source-pinned
  Linux gate PID **2131951** waits for this CI and the corrected combined
  parent, then builds, runs thirteen focused cases and full units. Attack
  priority remains closed pending the other §3.3 categories and digest audit.
* The broad K probe reached 371/400 markers. Telepathy's pinned Linux build
  and EE/Wurm candidate batch remain queued. A new reference safety scan is
  **PASS for 159 checkouts/worktrees** after creating this persistent child:
  every untracked or modified reference is protected on origin or the
  autosave branch.

## 230. Codex continuation (2026-12-16 01:26 UTC)

* The broad K probe reached **373/400** arms. A pinned post-run watcher
  `build/scratch/duel/kprobe/after_broad.sh` (PID **2140433**) now waits for
  the live runner PID **1398581** and its `runs2.final/DONE`, then runs
  `duel_k_probe_many_report.py` against the complete 100-state plan, the
  pinned PGO binary and cards fixture. It writes
  `build/scratch/duel/kprobe/report2.final.{txt,csv}` and
  `after_broad.DONE=rc=0`, or a STOPPED marker on a missing/stale arm. No
  convergence verdict is claimed before that strict report completes.
* The small-job lane's four slots were occupied by the live public-array
  focus baseline and M2 wire-parity batches at this checkpoint. Telepathy's
  exact Linux build and the EE/Wurm candidate batch remain queued behind
  them. This is an observed FIFO wait; neither pinned job was restarted.

## 231. Codex continuation (2026-12-16 01:41 UTC)

* Another isolated S1 attack-capture child is pushed as
  `wip/duel-s1-attack-draw-snapshot` at exact
  **`66733c9f105362a07bafa18c1589056307763b39`** (`src` tree
  `34e69a360e0ae345398dcc6fc822cc5e66b96149`, `test` tree
  `295ba545160bd402935934f8d88923c0df699341`). It captures
  Two-Headed Hellkite's own attack-draw object and each active Summon:
  Leviathan delayed attack-draw instance from the declaration board. The
  later helper uses the captured batch even after the attacking creatures
  leave; the null-hook and TurnSolver paths retain the original live scan.
  The focused test removes both a Hellkite and a Merfolk after capture, then
  checks all four draws and the remaining library. `git diff --check` passed.
  Exact Windows CI **49694780646** is watched by PID **2150798**. The pinned
  Linux gate PID **2150841** waits for that CI and the battle-cry parent gate,
  then builds, runs fourteen focused cases and full units. Attack priority
  remains closed pending the other §3.3 categories and digest audit.
* The broad K probe reached **377/400** markers. Telepathy's exact Linux build
  and the EE/Wurm candidate batch still wait in the small-job lane. The
  required reference safety scan **passed 160** checkouts/worktrees with every
  untracked or modified reference protected on origin or the autosave branch.
  The probe reached 379/400 markers before that scan completed. The
  public-array focus baseline completed 10/10, freeing its two lane slots;
  older queued M1 units, the M2 seed-21 split viewer and the first S1
  attack-snapshot build then advanced into the lane. Telepathy and EE/Wurm
  remain queued.

## 232. Codex continuation (2026-12-16 01:57 UTC)

* The corrected M1+M2 combined source-pinned Linux gate has now passed:
  `build/scratch/duel/m1_m2_fix/ALL.DONE=rc=0`, including full units. The
  public-array full-unit gate, Telepathy direct-route build, EE/Wurm candidate
  batch and seed-21 split viewer remain live in the small-job lane. The broad
  K convergence probe advanced to 390/400 arms; its strict report remains
  pending and the K4/K8 default choice is reserved for the user.
* An isolated Primeval Titan attack-land-search child is pushed at
  `wip/duel-s1-attack-land-snapshot`, exact
  **`a6335759fd6b0da38647c12dd701a69b8e3ea68f`** (`src` tree
  `5869cdfe36c97ca744acc31dbb708bf1d2350e6d`, `test` tree
  `f34b3e3faf4e6677d70840bf40e5aeed724304c5`). It records every
  declared Titan's source and land-search spec before the attack helpers
  resolve. Its helper consumes that captured list under the duel hook, so a
  later response removing the Titan cannot erase an already-created search;
  the null-hook and rollout paths retain the live scan. Its focused case
  removes Titan after capture, checks that the live scan does nothing, then
  checks that the captured search puts both lands onto the battlefield.
  `git diff --check` passed. Windows CI **49696857216** and a source-pinned
  Linux gate under `build/scratch/duel/s1attack_land/` are running; the Linux
  gate waits for the draw-snapshot parent before Release build, fifteen
  focused cases and full units. The attack priority point stays closed until
  all §3.3 categories and the null-hook digest audit pass. Before opening it,
  extend `AIEngine::DecideAttackLand` and `TurnSolver::ChooseRealAttackLand`
  to enumerate and evaluate from the captured Titan list as well: they still
  inspect live attackers, so a response removing Titan before this helper
  would preserve the trigger but lose the real-time search choice.
* The required post-worktree reference scan completed with **161**
  checkouts/worktrees protected (`s1_attack_land_refs.DONE=rc=0`). The broad K
  probe was at 394/400 arms, with the runner and strict-report watcher live.

## 233. Codex continuation (2026-12-16 02:09 UTC)

* The follow-on Titan search-choice child is pushed as
  `wip/duel-s1-attack-land-choice` at exact
  **`a368a152fb500f13620bd86b041be19a9fe6d166`** (`src` tree
  `eb97a364056c2c724526b7886d9313fbf8039fbc`, `test` tree
  `3bdd7b06162c6facb3e6764458482e718f97e726`). It passes the
  declaration-captured Titan searches through `AIEngine::DecideAttackLand`
  and `TurnSolver::ChooseRealAttackLand`; the real resolution node enumerates
  pins from those specs and applies them on its scratch states through the
  captured helper. A focused test removes Titan before the node runs and
  requires a searched rank, while the ordinary live-attacker call still has
  no rank. The null-hook path passes `nullptr` and retains the existing live
  enumeration. `git diff --check` passed. Exact Windows CI **49698870776**
  and a source-pinned Linux gate under
  `build/scratch/duel/s1attack_land_choice/` are running; the Linux gate
  waits for the land-snapshot parent, then builds, runs sixteen focused cases
  and full units. No attack-trigger priority point has been opened.
* The K probe advanced to 397/400 arms. Its runner is live and computing a
  late Stompy state; the strict convergence report remains pending. The
  Utvara landing validation script is prepared under
  `build/scratch/duel/utvara_landing/` and will run under a push-queue lease
  after the K probe releases `BOX.lock`; no lease has been taken yet.
* The mandatory post-worktree reference scan passed **162**
  checkouts/worktrees (`s1_attack_land_choice_refs.DONE=rc=0`): every
  untracked or modified reference is protected on origin or autosave.

## 234. Codex continuation (2026-12-16 02:18 UTC)

* The broad K convergence probe completed **400/400** arms on 100 matched
  states (20 opposing decks × five selected turns), and both independent
  strict reporters passed: `kprobe/runs2.final/DONE=states=100 arms=400`,
  `kprobe/after_broad.DONE=rc=0`, `kprobe/broad.ALL.DONE=rc=0`.
  Each arm's marker, binary and cards hash, sample key, target-turn choice
  and immediately preceding candidate count passed the verifier. The report
  (`kprobe/report2.final.{txt,csv}`) finds 90 action-bearing states and 73
  contested states. K4 differs from K32 in **40/100** choices, K8 in
  **30/100**, K16 in **21/100**; K4 and K8 differ in **24/100**. K32 is a
  higher-sample comparison, not an oracle for the correct play. In the
  separate 1,199 paired-game A/B, K8 minus K4 is +0.75 percentage points
  EE win rate (95% CI −1.45 to +2.95) at 1.99× CPU. The user's K4/K8
  choice has been requested asynchronously; no default has changed.
* K released `BOX.lock`, but the already-queued S1 priority-hook duel census
  immediately acquired it (`s1priority/duel/after_kprobe.sh`, PID 929774;
  control batch PID 2181586). That source-pinned census is live. Do not take
  the Utvara push-queue lease while its big job holds the lock: the prepared
  landing validation under `build/scratch/duel/utvara_landing/` needs a
  bounded lease for its reference scan, Release build, full units, smoke and
  ground-truth consistency check. The queue was empty and origin unchanged
  at this checkpoint; the Utvara exact-commit Windows run and local gate
  remain green.

## 235. Codex continuation (2026-12-16 02:28 UTC)

* A clean, combined Utvara + corrected Telepathy candidate is pushed as
  `wip/duel-utvara-telepathy-integration` at exact
  **`dc993540453d06e4392757949700609f45e3c58f`**. The integration
  worktree `.claude/worktrees/duel-utvara-telepathy-integration` was made
  from primary `c122996e1` and cherry-picked the corrected Telepathy chain
  through `4a04badef` without conflicts. Its full tree matches the
  independently computed `git merge-tree` result
  `421d743d85029a51571a0abf4351920275f61a1a`; `src` is
  `a4d396ce72a28a1f0b6eaa08ffa944defe6ba238` and `test` is
  `21d89bb0b23cb9dc4c73cb68e4cea3ea69b97ee8`. `git diff --check`
  passed. Windows CI **49701082448** is running on this exact commit.
* Source-pinned integration gates are under
  `build/scratch/duel/utvara_tp_integration/`. `ci_watch.sh` watches the
  exact Windows run; `gate.sh` waits for it, then builds the combined Linux
  Release binary, runs full units and the strict twelve-job Telepathy
  direct/peer-fallback/split route verifier. Two further watchers wait for
  that same build: `routes_after_build.sh` runs the Telepathy, wire, Morph
  and known-card route batches, and `viewer_s21_after_build.sh` replays the
  offline seed-21 Enchanted Evening/Cyclone viewer game in both routes and
  compares their frames, choices, result and trace. All three scripts pin
  the combined source tree and their input hashes. None of these integration
  verdicts is claimed yet. The post-worktree reference scan passed 163
  checkouts/worktrees (`utvara_tp_integration_refs.DONE=rc=0`); every
  untracked or modified reference is protected on origin or autosave.
* This is the remaining direct evidence for a first curated log-viewer
  review. The K4/K8 choice can follow the user's game feedback; no K
  default or primary viewer server has changed. The later stack-priority
  completeness claim still depends on its separate S1 gates.

## 236. Codex continuation (2026-12-16 02:35 UTC)

* The combined candidate now has a separate, source-pinned identity and
  non-Telepathy smoke gate at
  `build/scratch/duel/utvara_tp_integration/identity_smoke_after_units.sh`
  (watcher PID **2193320**). It waits for the combined full-unit marker,
  then compares 23 goldfish/control `.wins` against the already-validated
  Utvara identity set and runs both exact binary arms on the 21 established
  non-Telepathy duels. Its strict verifier requires complete job and
  `[duel]` row coverage and byte-identical outcomes, digests and
  deterministic duel fields. Both binaries, trees, manifests and cards
  fixture are pinned. The script passed syntax, verifier compile and initial
  source checks; it is waiting for the combined CI/build/unit gate. No
  identity or non-Telepathy verdict is claimed yet.
* The prospective next viewer set is prepared at
  `build/scratch/duel/replays/set4/`: its manifest copies set3's exact 105
  K4 seed pairs (five per each of 21 opponents; SHA-256
  `ac8ad04547312f93bddd20236a136d14fb7b1483d407af937391290343305432`).
  `run_after_landing.sh` is syntax-checked but **not launched**. It requires
  the combined source/test trees to be on primary, all four integration
  gates green, and a primary Release binary with matching provenance. It
  then takes `BOX.lock` only when free, runs the 105 trace/log duels at the
  machine's full worker count, checks all replay semantics and exact file
  coverage, and indexes set4 first in the existing viewer. This reuses the
  same deals as set3 for a direct visual comparison; no new replay is
  published until the engine and parity gates pass.

## 237. Codex continuation (2026-12-16 02:41 UTC)

* The primary combined-tree landing validation is prepared at
  `build/scratch/duel/combined_landing/{validate,under_lock}.sh`; both
  scripts passed `bash -n` and are **not launched**. It requires all four
  combined gates green and exact primary `src`/`test` trees
  `a4d396ce72a28a1f0b6eaa08ffa944defe6ba238` /
  `21d89bb0b23cb9dc4c73cb68e4cea3ea69b97ee8`, then checks references,
  takes the free `BOX.lock`, builds primary Release, runs full units and
  Release-pinned smoke, and checks ground-truth log consistency. It is for
  execution under a bounded push-queue `hold` after the integration commits
  are cherry-picked. A read-only `git merge-tree --write-tree` of current
  primary and corrected Telepathy tip `4a04badef` exited 0; its `src` and
  `test` subtrees match those pinned hashes and `git diff --check` passed.
  This is preparation, not a landing verdict.

## 238. Codex continuation (2026-12-16 02:49 UTC)

* A further isolated S1 attack-capture child is pushed as
  `wip/duel-s1-attack-annihilator-snapshot` at exact
  **`43ae9dfeb7f1a6730d947639d5d0ff99e6a26960`** (`src` tree
  `a1a5f32412e1511036fb0499d380a239a7501016`, `test` tree
  `eddb16f854fb1f4fadecbc90fbf53bb1d98ec1ec`). Its persistent worktree
  is `.claude/worktrees/duel-s1-attack-annihilator`. At attacker declaration
  it captures each annihilator source and amount; the existing defender
  choice and sacrifice resolution consumes the captured total even if an
  earlier response removes the attacker. The null-hook and TurnSolver paths
  retain the old live scan. A focused case removes Ulamog after capture and
  requires its annihilator 4 to sacrifice four of five defender lands.
  `git diff --check` passed. Exact Windows CI **49704545372** is watched by
  PID **2198982**; source-pinned Linux gate PID **2199009** waits for that CI
  and the land-choice parent gate, then builds, runs seventeen focused cases
  and full units. No attack-trigger priority point is opened. The mandatory
  post-worktree reference scan passed for 164 checkouts/worktrees
  (`s1attack_annihilator_refs.DONE=rc=0`): every untracked or modified
  reference is protected on origin or the autosave branch. No S1 landing
  verdict is claimed.
* The combined 21-duel smoke comparison has a deliberate interpretation
  limit: the integrated M1 Wave menu can change EE games against Cyclone's
  Emrakul and Hydras' Kalonian Hydra even without Telepathy. The original
  exact verifier remains a diagnostic, and
  `utvara_tp_integration/audit_non_tp.py` is prepared to report **all** moved
  outcomes and deterministic fields if it goes red. Each moved game then
  needs a trace attribution; an exact mismatch alone is not evidence of a
  Telepathy regression. The 23 goldfish/control identity check still must
  remain exact.

## 239. Codex continuation (2026-12-16 03:00 UTC)

* A closer non-Telepathy control is queued in the small-job lane under
  `utvara_tp_integration/run_m1_baseline.sh` (PID **2208738**). It runs the
  same 21 one-game smoke jobs on the already validated M1+M2 binary at
  `8b6fd09d2` (`src` tree `9821b878f4d039b98ce8664b5513e6065aec4203`).
  The script pins the source, binary, manifest and cards fixture; shell
  syntax passed. `audit_m1_to_combined.py` passed Python compilation and
  will compare that arm against the combined candidate once both complete.
  The M1+M2-to-combined source diff consists of Utvara declaration timing,
  the direct Telepathy reveal export, and split public damage arrays. Thus
  this control can distinguish an M1 menu change from those later changes;
  it does not automatically approve any moved game. A source-pinned watcher
  (`utvara_tp_integration/audit_m1_after_batches.sh`, PID **2220548**)
  waits for both 21-game arms and writes an all-change report, including
  complete job and `[duel]` row coverage. Both script syntax and reporter
  compilation passed. No 21-game result is claimed yet.
* The S1 priority-census base arm reached 61/63 jobs; candidate and strict
  verification remain pending under the existing `BOX.lock`. Combined
  Windows CI **49701082448** remains in its Release build. The S1
  annihilator Windows CI **49704545372** remains pending.

## 240. Codex continuation (2026-12-16 03:14 UTC)

* A further isolated S1 attack-capture child is pushed as
  `wip/duel-s1-attack-lifegain-snapshot` at exact **`96311e351`** (`src`
  tree `8d0650b367884a86563194aaccc9bb617e4d2e19`, `test` tree
  `a96bfed53b3e60460b8b59d2a16e508df7356c55`). It captures each
  Blossoming Bogbeast attack trigger's source, controller and printed
  life-gain/pump/evasion effect at declaration. The untargeted trigger can
  still gain life and pump the controller's current creatures after its
  source leaves; the total life gained that turn is read at resolution.
  The null-hook and TurnSolver paths use the existing live scan. A focused
  case removes Bogbeast after capture and checks the life gain, the
  resolution-time +5/+5 from five total life gained, and the opponent's
  unchanged creature. `git diff --check` passed. Exact Windows CI
  **49707547612** is watched by `s1attack_lifegain/ci_watch.sh`; the
  source-pinned Linux gate waits for that CI and the annihilator parent,
  then builds, runs the focused case and full units. No attack-trigger
  priority point is open, and no S1 landing verdict is claimed.
* The required post-worktree reference scan passed **165**
  checkouts/worktrees (`s1attack_lifegain_refs.DONE=rc=0`); every untracked
  or modified reference is protected on origin or the autosave branch.
  The priority-census base arm completed 63/63 with `base/DONE=rc=0`, and
  the candidate arm has begun under the same `BOX.lock`.
* The annihilator child has **two** Windows runs on the same exact commit:
  push-triggered **49704521062** is in progress, and manually dispatched
  **49704545372** is pending behind it under the workflow's per-branch
  concurrency group. Its existing watcher pins the second run. This is a
  queued duplicate, not evidence that the child source failed; leave both
  source-pinned gates undisturbed and use the first run as an early signal.

## 241. Codex continuation (2026-12-16 03:34 UTC)

* The combined Utvara/Telepathy Windows CI **49701082448 failed in Release
  build**. The only compiler diagnostics were in the newly integrated
  Utvara test at `test_duel_wp10a.cpp:390,409`: it still used
  `duelhook::t_window` and `WindowSite` after the S1 priority-hook rename.
  The old source-pinned gate recorded `ci_watch.DONE=rc=1` and `STOPPED`;
  its route, viewer and identity watchers recorded their own STOPPED markers.
  No combined Linux or landing verdict was claimed.
* A test-only correction is pushed on `wip/duel-utvara-telepathy-ci-fix` at
  exact **`84ba6862d4f85a969e33604a24c406d3da3d80e4`**. The callback
  now uses `t_priority`/`PrioritySite`, checks that the site is a window,
  and clears `t_priority` after the turn. Its `src` tree is unchanged at
  `a4d396ce72a28a1f0b6eaa08ffa944defe6ba238`; its `test` tree is
  `c64b3113f1322854cde3322f0120ec5d85149458`. Search found no
  remaining `duelhook::t_window` or `duelhook::WindowSite` references in
  that child's `src`/`test`; `git diff --check` passed. Push-triggered
  Windows CI **49710679957** is in progress with an exact-run watcher.
* Fresh source-pinned Linux, twelve-job Telepathy, wire/Morph/known-route,
  seed-21 offline viewer, 23-job identity and 21-game non-Telepathy smoke
  watchers are live under `build/scratch/duel/utvara_tp_ci_fix/`. Their
  scripts passed shell syntax checks and verifier compilation. The M1+M2
  baseline started before the CI failure is still queued; the corrected
  all-change reporter waits for it and the new candidate smoke. None of
  those verdicts has run yet. The post-worktree reference scan is live;
  no safety verdict is claimed until its terminal marker appears.
* The S1 priority-census candidate has reached 54/63 games under the
  existing `BOX.lock`. The prepared combined landing and set4 replay
  scripts still pin the failed integration gate and must be updated only
  after the corrected gates and smoke attribution settle.

## 242. Codex continuation (2026-12-16 03:40 UTC)

* The corrected integration child passed its mandatory reference scan:
  `utvara_tp_ci_fix_refs.DONE=rc=0` scanned **166** checkouts/worktrees;
  every untracked or modified reference is protected on origin or autosave.
  Its exact CI and all fresh Linux/route/viewer/smoke watchers remain live;
  no validation verdict is claimed yet.
* A read-only `git merge-tree --write-tree` of current primary and corrected
  child **84ba6862d** completed without conflict. The prospective merged
  tree `e2cc32b14027a370714939d15164be2e63ada447` has the exact CI
  candidate's `src` (`a4d396ce72a28a1f0b6eaa08ffa944defe6ba238`)
  and `test` (`c64b3113f1322854cde3322f0120ec5d85149458`) trees;
  `git diff --check` passed. Primary was not changed by this check.
* Corrected landing scripts are prepared at
  `build/scratch/duel/combined_landing_ci_fix/`, and a corrected set4
  launcher at `replays/set4/run_after_landing_ci_fix.sh`; all passed
  `bash -n`. They pin the new test tree and gate directory, remain
  **unlaunched**, and still require the strict identity/smoke marker.
  If that marker is red because of the integrated M1 menu changes, trace
  every changed game and establish the closer M1+M2 control before revising
  any landing criterion.

## 243. Codex continuation (2026-12-16 04:25 UTC)

* The S1 priority-hook duel census finished with strict parity:
  `s1priority/duel/{base,candidate}/DONE`, `verify.DONE` and `ALL.DONE`
  all report `rc=0`. Its result is **63/63 exact duel `.wins` and deterministic
  `[duel]` rows, plus 126/126 exact census rows**. The source-pinned job
  released `BOX.lock` after the verdict.
* This session joined the shared push queue at its head for the standalone
  Utvara correction. Origin was still `0bced6c44`; primary rebased without
  source changes, and the user's modified `test/ref_bench.json` was restored
  byte-identically by autostash. The fresh 166-worktree reference scan passed.
  Primary Release validation is now running under the queue's heartbeat and
  `BOX.lock` from `utvara_landing/validate.sh`; no landing verdict is claimed
  before its build, full units, smoke and ground-truth checks finish.
* The corrected combined integration Windows CI **49710679957** is still in
  its Release build. Its Linux, Telepathy route, viewer seed-21 and identity
  gates wait on that exact commit. The existing set3 has 105/105 structurally
  consistent replays and the primary viewer serves HTTP 200; the planned
  105-game set4 remains gated on combined integration and closer smoke
  attribution before it is indexed for gameplay review.

## 244. Codex continuation (2026-12-16 04:55 UTC)

* The primary Utvara landing Release build passed with binary provenance
  `src_tree=03319f3dcba7d7163b77460e5f81115287d18569`; the full suite
  passed **4,697/4,697 test cases and 3,733,862/3,733,862 assertions**.
  The required 255-job smoke regression is running under the same
  `BOX.lock` and queue heartbeat. Ground-truth log checking and the queue
  push still wait on its terminal verdict.
* Corrected combined Windows CI **49710679957 passed** on exact commit
  `84ba6862d4f85a969e33604a24c406d3da3d80e4`; its exact-run watcher
  recorded `ci_watch.DONE=rc=0`. The first Linux gate stopped before build
  because its scratch-script host-drive guard required 3 GiB but the host
  had 2.6 GiB. The stopped marker was preserved as `STOPPED.disk_guard`.
  `build.sh` sends linked-worktree compile output to the separate ext4 build
  volume (over 200 GiB free), so the guard was revised to retain a 2 GiB
  host margin. The unchanged source/test/input-pinned gate was syntax-checked
  and restarted; it is queued in the small-job lane. No integrated Linux,
  route, viewer or smoke verdict is claimed yet.

## 245. Codex continuation (2026-12-16 05:05 UTC)

* The primary Utvara validation finished **green**: fresh references,
  Release build, 4,697 full unit cases, all 255 smoke jobs and
  `test/check_gt_logs.py` passed (`1483` consistent, `0` stale, `0` missing).
  User-modified `test/ref_bench.json` retained its pre-rebase SHA-256
  `89808cb4d7b47a8d1d43a8270694b929b6b71a9c540b7d8510f39aebe924149b`.
  `git diff --check origin/feature/control-mode..HEAD` passed; primary
  source/test trees still matched the validated pins.
* The push queue landed exact primary commit **`b694469d5`** on
  `feature/control-mode` at 05:01 UTC and atomically passed its lease to
  `nirkana-pump`. The push-triggered Windows build is exact run
  **49722941961**, watched by `utvara_landing/ci_watch.sh`; it is still
  running. This landing is the standalone Utvara declaration-time correction,
  not the combined Telepathy/viewer integration.
* The corrected combined Linux gate remains queued in the small-job lane
  after the exact Windows CI pass. Its source and input pins are unchanged.
  The S1 Bogbeast lifegain child also passed its exact Windows CI
  **49707547612**; its Linux gate still waits on its parent. No S1 attack
  priority point has opened.

## 246. Codex continuation (2026-12-16 05:38 UTC)

* A further isolated S1 declaration-capture child is pushed at
  `wip/duel-s1-attack-fling-snapshot`, exact **`ba37fd22a2c50c4c8e79427d264572824fac75ea`**
  (`src` tree `05cf37a1c7a2ab8f6beb19403e5c14c0a0bdf9df`, `test` tree
  `44f452e7fd937b46fc5e8e6b848c381fef690e2c`). Its persistent
  worktree is `.claude/worktrees/duel-s1-attack-fling`, a child of the
  Bogbeast capture commit. The Flinger attack trigger now snapshots its
  source, controller and printed Giant-doubling subtype at declaration.
  Sacrifice choice, victim power and subtype are still read at resolution;
  removal of the Flinger by an earlier response no longer erases the
  already-created trigger (CR 113.7a). The null-hook/TurnSolver live scan
  remains on its old path. A focused test removes the Flinger after capture
  and requires a later six-power Giant sacrifice to deal twelve face damage.
  This captures the outer attack trigger only; the card's reflexive "when
  you do" priority point remains S2 work.
* `git diff --check` passed and the mandatory post-worktree reference scan
  passed **167** checkouts/worktrees (`s1attack_fling_refs.DONE=rc=0`). The
  exact Windows CI is **49726999115** with a live watcher. A source-pinned
  Release build, focused test and full-unit script is running under
  `BOX.lock` at `s1attack_fling/`; no dynamic verdict or landing claim is
  made yet. The older Telepathy direct-export build and corrected combined
  gate remain active in the small-job lane; Utvara's primary Windows CI is
  still running.

## 247. Codex continuation (2026-12-16 06:05 UTC)

* The USER selected **K8 for the first review set and eventual default** after
  the completed K4/K8/K16/K32 choice probe. They also requested an actual
  higher-K win-rate comparison with **only one side's K varied** and indicated
  that cost may make K above 8 unattractive. The comparison therefore holds
  the opponent at K8 and varies Enchanted Evening from K8 to K16 on the same
  105 deals as the first review set; K32 is conditional on the K16 outcome
  and measured cost, not a launched full-game arm.
* The **unlaunched** set4 manifest now explicitly sets both sides to K8 for
  all 105 games, with only those two K fields changed from the prepared K4
  manifest. Its new SHA-256 is
  `451c64eb9944f2d1ba97ae41c2a0966a14132d1796d6cd195b6ee9dd61ee6bf0`;
  both set4 launch scripts pin it. The run script labels the set accurately
  and snapshots the exact primary binary used, so the one-sided K16 arm can
  reuse it even if the primary binary later changes. Set4 remains gated on
  the corrected combined integration and has **not** run.
* The source-pinned K16 pilot under `build/scratch/duel/k16_review/` has a
  105-job manifest (SHA-256
  `beffcbe6ceccf47c0f3cb6c29b53776ff7e885d1539327b95e4d80a5d8a57053`):
  A uses K16 and B uses K8; all other game fields and deals match set4.
  Its runner waits for set4's verified result and exact binary snapshot,
  then uses `BOX.lock`. Its strict reporter checks each `.wins` against the
  corresponding `[duel]` digest and compares paired win rate and CPU per
  deck. The parser was exercised against all 105 existing set3 duel rows
  and `.wins` files. The pilot is **prepared, not launched**.
* The isolated K8-default source change is pushed at
  `wip/duel-k8-default`, exact **`c8962d884b7e34d08ca0f87efe227914d30bbd5b`**
  (`src` tree `4cfbcab9331d2ad54e1b368a9a769360076d32ba`, unchanged
  `test` tree `5896fbb64c55a3b1f5c813b39de9d1d84fc00765`). The single
  shared `duel::kDefaultNcK` now equals 8; batch, split and live viewer
  routes inherit it where no explicit K is supplied. `git diff --check`
  passed. Exact Windows CI **49731372427** is running with a watcher.
  This branch is not landed; the new worktree's reference scan is running
  and no Linux K8-default verdict has been claimed.

## 248. Codex continuation (2026-12-16 06:14 UTC)

* The new K8-default worktree passed the mandatory reference scan over
  **168** checkouts/worktrees (`k8_default/references.DONE=rc=0`): every
  untracked or modified reference is protected on origin or the autosave
  branch. The source-pinned K8-default Release build/full-unit gate is live
  under `BOX.lock` at `k8_default/`; its exact Windows CI **49731372427**
  is still running. A separate queued eight-game check compares four
  matched duels with unset K against explicit K8 on the same candidate
  binary and requires exact `.wins` and deterministic `[duel]` fields. No
  Linux/default-equivalence verdict or landing is claimed yet.
* Read-only `git merge-tree --write-tree` of the corrected combined
  Telepathy/Utvara candidate and the K8-default child passed without
  conflicts. The prospective merged `src` tree is
  `fc3534909789d90ce8eb0ad6b529be90a2644016`, `test` remains
  `c64b3113f1322854cde3322f0120ec5d85149458`, and
  `git diff --check` passed. This proves merge shape only; the K8 default
  still needs runtime parity and shared-branch validation after the
  corrected combined gate settles.
* Flinger's source-pinned Linux Release build, focused case and full units
  all passed (`s1attack_fling/ALL.DONE=rc=0`): **4,727/4,727 test cases**
  and **3,734,252/3,734,252 assertions**. Its exact Windows CI and
  parent-gated identity/duel audits remain live. The annihilator child
  duplicate exact Windows run **49704545372 passed**. The Telepathy
  direct-export Release build passed, with its units and route checks
  queued. The corrected combined build remains queued in the small-job
  lane; no set4 replay has run.

## 249. Codex continuation (2026-12-16 06:45 UTC)

* The standalone Utvara landing's exact push-triggered Windows CI
  **49722941961 passed** at `b694469d58930c83191aae41328aa1f6948c2e6b`.
  The isolated K8-default candidate's Linux Release build and full units
  passed (`k8_default/ALL.DONE=rc=0`): **4,697/4,697 test cases** and
  **3,733,862/3,733,862 assertions**. Its eight-job default-versus-explicit
  K8 runtime check is queued in the small-job lane, and exact Windows CI
  **49731372427** is still running. The default is not landed.
* For the win-rate comparison requested by the user, the prepared 105-deal
  pilot changes only side A from K8 to K16; side B remains K8, and it uses
  set4's exact binary and deal list. The report will give paired win-rate
  change with a confidence interval and side-A/total CPU ratios. K8 remains
  the working review/default choice on cost grounds; a K32 full-game arm is
  conditional on the K16 pilot showing a credible reason to spend more CPU.
  Neither the K8 set4 set nor the K16 pilot has run yet.
* A new isolated S1 child for Ilharg's attack-put trigger is pushed at
  `wip/duel-s1-attack-put-snapshot`, exact
  **`8708df5f5abbb695ebd362e1e47183166501de38`** (`src` tree
  `a38d1cfb181dfcc4d70cdfe8610ea8b0d93f2ed8`, `test` tree
  `c29b042649147eeb2ff76b1b35507d34fa99db2f`). It captures the
  declared attacker's source and return-at-end-step instruction before
  other attack helpers run, then resolves the hand choice and ETB after
  priority even if Ilharg left. A focused test removes the source between
  capture and resolution and checks the pinned creature enters tapped and
  attacking. Its source-pinned Linux build/full units, exact Windows CI
  **49736823481**, and mandatory worktree reference scan are live with no
  verdict yet. The 23-game goldfish/control identity and 21-game duel audit
  scripts are prepared to run after the Flinger parent gates. No S1 priority
  opening or shared-branch landing is claimed.

## 250. Codex continuation (2026-12-16 06:56 UTC)

* The first Ilharg child did **not** pass Linux: its new test passed a bit
  field directly to doctest, which cannot bind it as `bool&`. The exact
  source-pinned gate stopped with `s1attack_put/build.DONE=rc=1`; the compile
  error is preserved in `s1attack_put/build.log`. A one-line corrected child
  was pushed on `wip/duel-s1-attack-put-snapshot-fix`, exact
  **`a3f5320692d715fb4af6d4a635ce4c1d64bc0d75`** (`src` tree unchanged
  at `a38d1cfb181dfcc4d70cdfe8610ea8b0d93f2ed8`, `test` tree
  `cf487ffa36ef7bdd75b5f447aae3c5dd20dcc58c`). The corrected test
  materializes the bit field as `bool`. A fresh Linux build/full-unit gate,
  exact Windows CI **49738548183**, reference scan, and parent-gated
  identity/duel audits are live. No corrected verdict is claimed yet.
  The first child passed its mandatory reference scan; its failed gate and
  live CI remain pinned and untouched.
* The Enchanted Evening/Wurm 60-deal A/B gate passed (`ee_wurm/ab/ALL.DONE`):
  the candidate and parent had **46/60 EE wins each** and **0/60** paired
  wins/digest changes, with exact jobs, seeds and traces. Aggregate candidate
  CPU was **32,354,169 ms** versus **19,383,429 ms** for the parent
  (1.67x). This removes that batch from the small-job lane; the corrected
  Telepathy/Utvara combined build and K8 default-equivalence check are still
  queued behind earlier lane jobs.

## 251. Codex continuation (2026-12-16 07:19 UTC)

* The corrected Ilharg child `a3f5320692d715fb4af6d4a635ce4c1d64bc0d75`
  passed its source-pinned Linux Release build, binary provenance, focused
  source-removal case (**16/16 assertions**), and full units
  (`s1attack_put_fix/ALL.DONE=rc=0`): **4,728/4,728 test cases** and
  **3,734,268/3,734,268 assertions**. Its new worktree's mandatory
  reference scan passed over **170** checkouts/worktrees. Exact Windows CI
  **49738548183** and the Flinger-parent-gated 23-game identity/21-game duel
  audits remain live. The first child stays preserved with its failed
  compile marker. No shared-branch landing is claimed.
* Set4 and the one-sided K16 pilot now have guarded follow-on watchers in
  `build/scratch/duel/replays/set4/run_when_validated.sh` and
  `build/scratch/duel/k16_review/run_when_set4_ready.sh`. Set4 waits for
  the corrected combined candidate's **primary** validation marker and
  rechecks exact source/test, manifest, cards and binary provenance before
  taking the big-job lock. K16 waits for verified set4 completion, reuses
  its binary, and takes that lock next. Both are idle: no review games or
  K16 comparison games have run yet. The K8 default-equivalence and
  corrected combined gates remain queued in the shared small-job lane.

## 252. Codex continuation (2026-12-16 07:23 UTC)

* Flinger's exact Windows CI **49726999115 passed** at
  `ba37fd22a2c50c4c8e79427d264572824fac75ea`, alongside its previously
  green Linux Release/focused/full-unit gate. Its 23-game identity check
  still waits for the annihilator/lifegain parent local gates, which are
  queued in the shared small-job lane. The corrected Ilharg child's local
  gate is green; its exact Windows CI and parent-gated audits remain live.
* The K8-default branch's Linux full-unit gate is green, but its exact
  Windows CI and eight-job default-versus-explicit K8 runtime check remain
  live. The corrected Telepathy/Utvara combined build is still queued, so
  set4 and its one-sided K16 follow-on remain idle. No K16 win-rate or CPU
  result is available yet; K32 full games remain conditional on K16 evidence.

## 253. Codex continuation (2026-12-16 07:34 UTC)

* An audit of the corrected Telepathy/Utvara gate found that its earlier
  route, viewer seed-21 and identity/smoke watchers had **stopped** during an
  earlier source-gate failure; only the corrected source gate itself was
  live. Their old stop reasons were preserved as
  `routes.STOPPED.prior_20261216_0730`,
  `viewer_s21/STOPPED.prior_20261216_0730` and
  `identity_smoke/STOPPED.prior_20261216_0730`. The exact source-pinned
  scripts were relaunched against the live corrected gate at PIDs **2388385**
  (four route suites), **2388387** (in-process/split viewer seed 21), and
  **2388389** (23-game identity and 21-game non-Telepathy smoke). All three
  passed their initial input checks and are waiting for the combined build
  or units; no route, viewer or identity verdict is claimed yet.
* The M1+M2-to-combined attribution watcher PID **2229315** is still live
  waiting for its baseline, but its script pins the **old** identity watcher
  PID 2228693. If the candidate smoke has not finished when that baseline
  completes, this old audit watcher will stop. Its source-pinned live script
  is untouched. A successor `audit_m1_after_batches_v2.sh` is live at PID
  **2389137**. It waits for the old audit watcher to finish; if the old one
  produced a green report it exits without duplicating work, otherwise it
  uses the current identity watcher PID from `identity_smoke/watcher.pid`
  and writes separate v2 verdict/report files. Do not treat the old watcher
  stopping as a combined-gameplay verdict.

## 254. Codex continuation (2026-12-16 07:42 UTC)

* K8-default exact Windows CI **49731372427 passed** at pinned head
  `c8962d884b7e34d08ca0f87efe227914d30bbd5b`; its Windows build,
  units, viewer line-build and reference-safety checks all succeeded.
  The Linux Release/full-unit gate was already green. The eight-job
  unset-K-versus-explicit-K8 runtime check remains queued in the small-job
  lane, so the default is still not landed.
* The 10-game public-arrays focus candidate batch finished `rc=0`, freeing
  two lane slots. The closer M1+M2 baseline was admitted and is running
  (`utvara_tp_integration/m1_baseline/`, 3/21 `.wins` at this checkpoint).
  The corrected Telepathy/Utvara build still waits in the lane behind live
  work, with its restored route/viewer/identity watchers waiting on it.

## 255. Codex continuation (2026-12-16 08:15 UTC)

* The closer M1+M2 baseline finished green:
  `utvara_tp_integration/m1_baseline/ALL.DONE=rc=0`, with **21/21** exact
  manifest jobs, `.wins` files and `[duel]` rows
  (`coverage.DONE=rc=0`). The original M1 attribution watcher then stopped
  as predicted (`audit_m1.STOPPED`: `combined candidate smoke stopped`)
  because it pinned the earlier identity watcher PID 2228693. The
  replacement watcher PID **2389137** is live, now waiting on the corrected
  candidate smoke through `identity_smoke/watcher.pid`. The old stop is a
  stale-handle result, not a gameplay comparison.
* The first Ilharg child exact Windows CI **49736823481 passed** at
  `8708df5f5abbb695ebd362e1e47183166501de38`. That child still has
  the preserved Linux test-compile error; the corrected successor
  `a3f5320692d715fb4af6d4a635ce4c1d64bc0d75` has green Linux
  build/focused/full units and its own exact Windows CI is still live.
  The corrected combined Telepathy/Utvara build and K8 runtime-equivalence
  check remain queued in the shared lane.

## 256. Codex continuation (2026-12-16 08:24 UTC)

* The direct-export Telepathy candidate's source-pinned Linux Release build
  and full units passed (`tp_inproc_reveal/units.DONE=rc=0`):
  **4,732/4,732 test cases** and **3,735,304/3,735,304 assertions**. Its
  exact Windows CI was already green. Its 12-route strict Telepathy parity
  batch is now queued in the small-job lane; no route verdict is claimed.
* The corrected Telepathy/Utvara integration build was finally admitted to
  the small-job lane at exact source
  `a4d396ce72a28a1f0b6eaa08ffa944defe6ba238` and test
  `c64b3113f1322854cde3322f0120ec5d85149458`; its pinned build is live
  at `utvara_tp_ci_fix/build.log` (12/521 targets at this checkpoint).
  The restored route, viewer and identity watchers remain live and await the
  build or units. The closer 21/21 M1+M2 baseline is green, ready for
  candidate-smoke attribution. The K8 default runtime check and set4/K16
  game batches still await their gates.

## 257. Codex continuation (2026-12-16 08:30 UTC)

* The corrected Ilharg attack-put child exact Windows CI **49738548183
  passed** at pinned head `a3f5320692d715fb4af6d4a635ce4c1d64bc0d75`.
  Its Linux Release build, focused source-removal test, full units and
  reference scan were already green. Its 23-game goldfish/control identity
  and 21-game duel audit still wait on the Flinger/earlier S1 parent gates;
  no shared-branch S1 landing is claimed.
* The corrected Telepathy/Utvara Linux build remains live at 66/521 targets
  as of this checkpoint. Its exact Windows CI passed earlier; route,
  split-viewer and identity/smoke watchers are live, with no verdict yet.
  The direct-export Telepathy route batch and K8 default-equivalence check
  remain queued in the shared lane.

## 258. Codex continuation (2026-12-16 08:45 UTC)

* The K8-default branch's source-pinned eight-job runtime gate passed:
  `default_batch.DONE=rc=0`, `default_verify.DONE=rc=0`, and
  `default.ALL.DONE=rc=0`. Its verifier checked four matched duels and found
  byte-identical `.wins` and deterministic `[duel]` fields for unset K
  versus explicit K8, with **8/8** output files present. Binary provenance
  pins commit `c8962d884b7e34d08ca0f87efe227914d30bbd5b` and source
  tree `4cfbcab9331d2ad54e1b368a9a769360076d32ba`. Linux Release/full
  units and exact Windows CI were already green. The K8 default is ready
  for integration **after** the corrected combined set4 reviewer games are
  generated, because set4 pins that combined source tree and exact binary.
  During the primary cherry-pick, fix the stale `INTERIM 4` comment beside
  `kDefaultNcK` in `src/duel/DuelRunner.h`, then validate the new primary
  source/test tree and watch the push-triggered CI. No default landing has
  occurred yet.
* The corrected Telepathy/Utvara build is still running in the small-job
  lane (195/521 targets at this checkpoint), while the direct-export
  Telepathy strict route batch remains queued. No K16 full-game arm has
  started.

## 259. Codex continuation (2026-12-16 09:30 UTC)

* The corrected Telepathy/Utvara combined candidate's source-pinned Linux
  Release build **passed** (`utvara_tp_ci_fix/build.DONE=rc=0`, 521/521
  targets). Binary provenance is clean at exact commit
  `84ba6862d4f85a969e33604a24c406d3da3d80e4` and `src` tree
  `a4d396ce72a28a1f0b6eaa08ffa944defe6ba238`. The full unit suite is
  queued in the small-job lane; route, viewer seed-21 and identity/smoke
  watchers are live and have passed their initial source/input pins. No
  parity, identity or combined landing verdict is claimed yet.
* The direct-export Telepathy candidate's 12-route strict parity batch is
  queued behind a live two-slot lane job. The K8 default branch has all its
  isolated gates green but waits for combined set4 review games before
  primary integration. The one-sided K16 arm remains unrun.

## 260. Codex continuation (2026-12-16 09:50 UTC)

* The direct-export Telepathy candidate completed its source-pinned strict
  route batch: `tp_inproc_reveal/ALL.DONE=rc=0`, `tp/DONE=rc=0`, and
  `tp/verify.DONE=rc=0`. The verifier found **12/12** exact jobs, four
  direct/peer-fallback/split three-route pairs, byte-identical `.wins`,
  deterministic duel fields and forecast output for each pair, and zero
  split gaps. Its earlier Release/full-unit and exact Windows gates were
  green. `src/duel/DuelRunner.cpp` is byte-identical between this direct
  candidate (`4a04badefe84c9a255dd55a1845d263463514a28`) and the
  corrected Telepathy/Utvara combined candidate
  (`84ba6862d4f85a969e33604a24c406d3da3d80e4`), so the combined
  candidate already contains the verified direct-export fix. The commits
  are siblings; no direct-candidate cherry-pick is needed.
* The combined candidate's Linux build remains green. Its full units,
  four route suites, viewer seed-21 and identity/smoke checks remain live;
  no combined landing or set4/K16 win-rate result is claimed yet.

## 261. Codex continuation (2026-12-16 10:35 UTC)

* The corrected combined Telepathy/Utvara candidate's source-pinned full
  Linux unit suite passed: `utvara_tp_ci_fix/units.DONE=rc=0`, with
  **4,733/4,733 test cases** and **3,735,311/3,735,311 assertions**.
  Exact Windows CI and Release build had already passed.
* The combined offline viewer's in-process seed-21 route passed
  (`viewer_s21/inproc/run.DONE=rc=0`); its split route and comparison are
  still live. The route watcher completed its Telepathy batch and verifier
  (`tp/DONE=rc=0`, `tp/verify.DONE=rc=0`): 12/12 exact jobs and four
  peer-fallback/split forecast pairs passed with zero split gaps. The
  source gate independently runs the same Telepathy manifest with a
  stricter direct/peer-fallback/split verifier; its job remains queued, so
  `ALL.DONE` is not yet claimed. The wire, morph, known-route and matched
  identity/smoke gates are still live. Set4 and one-sided K16 remain unrun.

## 262. Codex continuation (2026-12-16 11:10 UTC)

* The corrected combined source gate **passed** (`utvara_tp_ci_fix/ALL.DONE=rc=0`), including its strict 12-job direct/peer-fallback/split Telepathy verifier: four exact three-route pairs and zero split gaps. Its separate four-suite route watcher and 23-job identity/21-game non-Telepathy smoke watcher remain live; the identity batch completed 23/23 jobs.
* The combined offline viewer seed-21 comparison **failed** (`viewer_s21/ALL.DONE=rc=1`). Both in-process and split runs exited 0 with 39 frames, but frame 10 first differs and the result/trace diverge. The in-process opponent played Steam Vents on turn 2 at 15 life; split played Mountain at 18 life. The earlier source-pinned diagnostic on the same seed established that the split chooses Ponder shuffle while in-process keeps the looked order on turn 1; its blind-choice values were `16,7` split versus `5,5` in-process. This remains an engine decision parity gap, so the combined landing and set4 review set stay gated.
* A source-pinned K8 viewer seed-21 diagnostic was launched at `utvara_tp_ci_fix/viewer_s21_k8/` (watcher PID **2473087**) on the exact combined binary. It changes only `MTG_DUEL_NC_K=8`, captures Ponder/blind traces, and compares the two routes. This checks the user-selected review/default K before deciding whether the K4 divergence persists at K8; no K8 verdict is claimed yet.

## 263. Codex continuation (2026-12-16 12:16 UTC)

* The source-pinned **K8** offline viewer seed-21 diagnostic completed and
  **failed** (`utvara_tp_ci_fix/viewer_s21_k8/ALL.DONE=rc=1`). Both routes
  exited 0, but their first differing frame is again **10** and they end with
  39 in-process versus 44 split frames, unequal result and trace. The
  in-process Ponder chooser kept the looked cards (`values=5,5`); split
  shuffled (`values=16,7`), exactly the K4 decision split. K8 therefore does
  not remove this viewer parity blocker. No set4/K16 run is claimed.
* A clean isolated diagnostic child `wip/duel-ponder-parity-diag` at
  **`7f8bbab7e0cee2c44f31f9dc9b259a8b99c317a1`** adds a default-off
  `[blind-state]` line under the existing `MTG_BLIND_TRACE` flag at the
  Ponder chooser. It records the blind key, visible hand/board and relevant
  search settings before the split decision, without changing play. Its
  reference safety scan passed (`ponder_diag_refs.DONE=rc=0`), and its
  source-pinned Release `mtg` build is queued in the small-job lane at
  `ponder_parity_diag/` (gate PID **2498261**). The host checkout had about
  2.1 GiB free after this worktree; the build output is on the separate build
  volume. Its planned diagnostic replays stop after frame 10. The initial
  detached K8 watcher PID 2473087 exited before work began; the verified
  foreground session PID **2473404** produced the K8 result above.

## 264. Codex continuation (2026-12-16 12:20 UTC)

* The corrected combined candidate's four-suite route watcher passed:
  `utvara_tp_ci_fix/routes.ALL.DONE=rc=0`, including exact Telepathy, wire,
  Morph and known-card route verifiers and required coverage checks. The
  matched 23-job goldfish/control identity batch and the 21-game baseline
  non-Telepathy batch passed execution; candidate smoke and attribution
  remain live. The viewer seed-21 parity gate is still red at both K4 and K8.
* To answer the user's one-sided K16 question without waiting on the
  independent viewer parity fix, a separate **batch-only** 105-deal K8/K8
  baseline versus K16/K8 arm started under `BOX.lock` at
  `build/scratch/duel/k16_independent/` (runner PID **2506411**). The two
  manifests have the same 21 opponents and five matched deals per opponent;
  their only gameplay field change is A's K from 8 to 16. The source-pinned
  exact combined binary was snapshotted and checked against source tree
  `a4d396ce72a28a1f0b6eaa08ffa944defe6ba238`, both arms use Release,
  full `nproc` workers and the same cards fixture. The strict copied report
  will verify all `.wins` and `[duel]` rows, paired A-win delta with a 95%
  interval, and A/total CPU ratios. This pilot does not publish viewer logs;
  the original set4 watcher remains gated on viewer parity and primary
  validation. No K16 result is claimed yet.

## 265. Codex continuation (2026-12-16 14:02 UTC)

* The corrected combined candidate's identity/smoke watcher finished green:
  `utvara_tp_ci_fix/identity_smoke/ALL.DONE=rc=0`. Its strict verifier reports
  **23/23 exact goldfish/control wins** against the validated Utvara source and
  **21/21 non-Telepathy duel wins and deterministic fields** against the same
  baseline. The separate M1 attribution audit passed
  `audit_m1_v2_report.DONE=rc=0`: all 21 jobs covered, zero changed. This
  removes the non-Telepathy identity concern; the seed-21 K4/K8 split-viewer
  Ponder mismatch remains the combined landing blocker.
* The source-pinned Ponder diagnostic passed its preflight and entered the
  two-slot small lane at about 13:51 UTC. Its Release `mtg` build is progressing
  in `ponder_parity_diag/build.log`; it has not produced a decision trace yet.
  The independent one-sided K16 pilot remained active under `BOX.lock`, with
  94/105 K8/K8 baseline `.wins` at this checkpoint. No K16 outcome is claimed.

## 266. Codex continuation (2026-12-16 14:28 UTC)

* The source-pinned seed-21 K8 Ponder diagnostic completed green as a trace
  run (`ponder_parity_diag/ALL.DONE=rc=0`), reproducing the viewer mismatch.
  At Ponder, in-process and split have the **same** blind key
  `7085652157671150988`, search ordinal 0, own hand, both life totals and
  library sizes, board, stack, search depth and budget. The choice still
  differs: in-process values `5,5` and keeps; split values `16,7` and shuffles.
* A second default-off trace on pushed diagnostic branch
  `wip/duel-ponder-parity-diag` commit **`db00ccabbb4c980e688933d20c485d88c977467b`**
  (source tree `e72f53898ba7252945030dfb9b21710bd1f7b579`) completed at
  `ponder_parity_diag_v2/ALL.DONE=rc=0`. All **seven** `[blind-trial]` lines
  match byte-for-byte between routes: the real state, both samples, both
  resolved trials and both search inputs, including both players' complete
  library orders, knowledge masks and shuffle salts. Thus the differing
  Ponder scores are downstream of those logged trial inputs; unseen state,
  forecast or search context still needs isolation.
* The K8 root search had already diverged **before** Ponder: its first
  `[nc-k]` line proposed four plans in-process versus three in split, though
  both selected the Watery Grave + Ponder plan. A source-pinned built-in
  `MTG_NCK_TRACE=1` replay finished at `ponder_parity_nck/ALL.DONE=rc=0`.
  Sample 0 proposes the same Watery Grave + Street Wraith root, but its
  cross-sample values differ (`4,6,8,8,5,5,6,7` in-process versus
  `4,8,10,8,11,7,8,9` split); the full candidate sets also differ. The
  likely next target is the K-sample development forecast or its search
  context, rather than the Ponder disposition code itself. This is an
  inference, not yet a proven cause or fix.
* The independent K16/K8 pilot remained under `BOX.lock`; the K8/K8 arm had
  102/105 `.wins` at this checkpoint and was in a long tail. No paired
  outcome or CPU ratio is available yet. The combined landing and set4
  viewer review remain gated on the seed-21 split parity fix.

## 267. Codex continuation (2026-12-16 15:00 UTC)

* The follow-up forecast trace passed (`ponder_parity_fc/ALL.DONE=rc=0`):
  sample 0's entire three-turn A development forecast matches across routes;
  samples **1, 2, 3, 4 and 6** differ. Sample 4's first turn forecasts Temple
  Garden in-process but no permanent in split. The next pinned input trace
  passed (`ponder_parity_input/ALL.DONE=rc=0`): for the first B decision,
  **all eight** A forecast inputs match in the logged full sampled hand and
  library order, public view, life, turn/phase, search ordinal, knowledge
  markers and shuffle salts. This puts the difference in unlogged state or
  model-engine settings rather than the K sampler's hidden-card draw.
* Source inspection found a concrete horizon mismatch. `GameEngine::BeginDuelGame`
  sets the live A engine's `m_max_turns` to the viewer's **15**; the split
  `ScratchForecast` constructs a fresh model engine with AIEngine's **20**-turn
  default and never calls `SetMaxTurns` before `PlayForecast` runs it. The
  in-process forecast copies the live A engine. Different horizons can change
  sample-specific search results while sample 0 happens to agree. A narrow
  correction sets the scratch engine's horizon to `cfg.max_turns` in pushed
  `wip/duel-forecast-horizon-fix` commit
  **`4d4ef804c57450ae74450e8748de27a5793af062`** (source tree
  `0d0ab1098b928765a7f9d68114e94496c8b4a71f`, unchanged test tree
  `c64b3113f1322854cde3322f0120ec5d85149458`). The exact-source K8
  full-viewer parity gate `ponder_horizon_fix_smoke/gate.sh` is live under
  PID **2560392**; no fix verdict is claimed until its in-process and split
  traces compare. This fix branch is based directly on the combined candidate,
  without the temporary diagnostic logging.
* The independent K8/K8 arm completed 105/105 `.wins` with `batch.DONE=rc=0`
  and `R.DONE=rc=0`. Its K16/K8 arm has started under the same `BOX.lock` and
  had 18/105 `.wins` at this checkpoint. No paired win-rate or CPU result is
  claimed yet.

## 268. Codex continuation (2026-12-16 15:20 UTC)

* The horizon correction in `wip/duel-forecast-horizon-fix` has **not** fixed
  the seed-21 split-viewer discrepancy. A source-pinned, 11-frame K8 split
  probe at `ponder_horizon_fix_probe/` reached the first B decision: its root
  still proposed three plans with `extra_units=284949`, and Ponder still
  scored keep/shuffle `16,7` and shuffled. Those are the same values as the
  unfixed split route; in-process proposed four plans and scored Ponder `5,5`.
  The short probe and full two-route gate remain live at this checkpoint, so
  this is an early trace finding, not a completed gate verdict. Do not land
  the horizon branch as the parity fix.
* The next diagnostic target is the remaining `GameState` fields and model
  engine settings at each `PlayForecast` call. The prior `[fc-input]` trace
  matched every logged sampled hand/library and public input for the first
  eight A forecast samples, but it did not log the scalar patch or the engine's
  effective settings. The one-sided K16/K8 batch remains live under `BOX.lock`;
  no paired result is available yet.

## 269. Codex continuation (2026-12-16 15:34 UTC)

* A one-game peer-fallback state-fidelity probe at
  `build/scratch/duel/ponder_state_fidelity/` completed. Its `fc_diag=24`
  comparison found `hidden_multiset_equal=1 diff=` on the first A development
  forecast at turn 0: the import and the real state match for all
  `FcDiagMembers.inc` fields after accounting for private hidden-zone order.
  This supports an engine/process-context cause, though it is not by itself a
  remote split parity proof.
* Source inspection found a more direct process-context defect. The viewer's
  `--claude-play` path sets `MTG_HUMAN_PLAY=1` before `RunDuelSplit` starts the
  `--duel-opponent-server` child via `execv`, so the child inherits the flag.
  The in-process viewer sets `g_human_play_one_thread=true`, which makes
  `HumanPlayActive()` false on its opponent and forecast threads. The newly
  executed child starts with that global false, so it treats its autonomous
  threads as human-play threads. A read-only `/proc` check of the live split
  child (PID 2565066) confirmed `MTG_HUMAN_PLAY=1` in its environment. A narrow
  POSIX child-entry correction sets
  the global true before creating server threads in pushed branch
  `wip/duel-opponent-human-scope` commit **`6817272e6868d11e74eae5664f455aaf19486264`**
  (source tree `e3b50e953bc907acc9fb207b546f8efcf718544f`). Its Release
  build and seed-21 parity probe are pending. This is a strong candidate, not
  yet a validated fix; keep the combined landing gated.

## 270. Codex continuation (2026-12-16 16:12 UTC)

* The horizon-only full viewer gate finished
  `ponder_horizon_fix_smoke/ALL.DONE=rc=1`. The strict comparator reports
  first frame difference **10**, in-process **39** frames versus split **44**,
  different final result and trace. Its split route again proposed three K8
  root plans and shuffled Ponder (`16,7`), while in-process proposed four and
  kept (`5,5`). The branch `wip/duel-forecast-horizon-fix` is not a parity fix
  and remains unlanded. Its horizon alignment may still matter later, but the
  child human-mode defect is the next isolated gate target.
* `wip/duel-opponent-human-scope` is compiling its source-pinned Release binary
  in the one available small-lane slot. Windows CI **49833092749** is still
  running. The exact-source 11-frame K8 split probe is prepared at
  `ponder_child_human_probe/trace.sh` and starts after the build. The independent
  K16/K8 batch remains under `BOX.lock`, with about 53/105 high-arm `.wins`
  at this checkpoint; no paired result yet.

## 271. Codex continuation (2026-12-16 16:33 UTC)

* The isolated child human-scope branch built its Release `mtg` successfully
  from exact source tree `e3b50e953bc907acc9fb207b546f8efcf718544f`.
  Its 11-frame source-pinned split-viewer probe completed
  `ponder_child_human_probe/ALL.DONE=rc=0` with a stable binary hash. The
  first B K8 root now **exactly matches** in-process: four proposed plans,
  five candidates, `extra_units=495722`, same chosen plan. Ponder now keeps,
  scoring keep/shuffle **`5,5`** instead of the old split `16,7` shuffle.
  This validates the first divergence, not yet the full game.
* The full exact-source viewer gate `ponder_child_human_full/gate.sh` is now
  running, replaying both in-process and split routes and comparing every
  frame, trace and final result. Windows CI 49833092749 remained in its
  Release build step at this checkpoint. The one-sided K16/K8 arm had 71/105
  `.wins`; the strict paired win-rate/CPU report remains pending.

## 272. Codex continuation (2026-12-16 20:00 UTC)

* The child human-scope fix passed its full seed-21 viewer gate: 39/39 identical
  frames, trace and result (`ponder_child_human_full/ALL.DONE=rc=0`). Its
  Windows CI 49833092749, full Linux units (4,733 cases, 3,735,311 assertions)
  and 255/255-config smoke also passed. The integration branch with K8 as the
  default is `wip/duel-final-k8` at `3eed57317323ec0a827bd434606fcfad2a813af2`,
  source tree `ed28a84568e213c89c281fe4d8fb9005db919cf0`; Windows CI
  49855970891 passed. Its exact-source Linux build passed and full units are
  running. The 105-game K8 review set is running under `BOX.lock` at
  `replays/set4_child_human/`; the first 20 completed replays passed the
  consistency checker with zero errors (some pending-sync notes remain).
* The one-sided K16 versus K8 matched-deal pilot finished its strict report
  (`k16_independent/ALL.DONE=rc=0`, `report.DONE=rc=0`): 105 pairs across 21
  opponents, only A's K changed, B stayed K8. A won 52 with K16 and 48 with
  K8, a +3.81 percentage-point paired difference (95% CI -3.66 to +11.28),
  with 10 gains and 6 losses; A CPU was 2.19x and total CPU 1.65x. The sample
  does not establish a gain worth the cost, so K8 remains the review/default
  choice. The 100-state matched-choice probe also gives K8!=K16 in 14 states,
  K16!=K32 in 21, and K8!=K32 in 30; K16 is closer to K32 overall, but the
  adjacent disagreement counts are not monotonic.
* A broader viewer parity gate found a **log-only** seed-43 difference: both
  routes have 89 decisions, the same options, choices, final result and board
  trace, but frame 22's split history has four real Parallax Wave response
  events missing in-process. An `MTG_EVENT_STACK` diagnostic mapped those
  emissions to `GenericWindow`'s committed pair in `LocalPeer::Window`, on the
  human responder's thread in split. In-process resolves that pair on the
  opponent thread, where the human event sink is absent; the public duel log
  independently shows the exiles happened. The isolated horizon alignment
  does not fix this gap. The pushed `wip/duel-responder-events` commits
  `3bb949f9c` and `3d3f9af1e` capture the committed pair's events and deliver
  them to the human history in both routes. Windows CI 49889652501 and a
  source-pinned Linux seed-43/7/21 replay at `responder_event_probe/` are
  running; do not land until they and the final combined gates pass.

## 273. Codex continuation (2026-12-16 21:51 UTC)

* The responder-event diagnostic passed `responder_event_probe/ALL.DONE=rc=0`:
  seed 43 matched 89/89 frames, seed 7 matched 14/14, and seed 21 matched
  39/39, each in-process versus split with identical trace and result. The
  final K8 + responder-events source tree is
  `4db1d4e630796ad5ed00609a1141e2969ec2e1c3` (test tree
  `c64b3113f1322854cde3322f0120ec5d85149458`) based on pushed commit
  `757178cd642e0b5971ae7d98061950f4fd9192a1`, checked out on
  `wip/duel-final-events`. Its Release build, 4,733/4,733 Linux unit cases
  (3,735,311/3,735,311 assertions), seed-21 39/39 split parity, and
  default-unset versus explicit-K8 39/39 parity all passed. The final-source
  extra gate passed seed 7 at 14/14 and seed 43 at 89/89, including the Wave
  events at frame 22. Windows CI **49889652501 passed**.
* The representative K8 review batch finished
  `replays/set4_child_human/R.DONE=rc=0`: 105/105 merged replays consistent,
  exact side-log and `.wins` coverage, and an index with five games for each
  of 21 opponent decks. The live `/api/duel-replays` returns all 105 entries;
  `/duel-replay` presents this set first (`setOrder=-1`). The sample has 48 EE
  wins and 57 losses, both outcomes in 18/21 matchups, median six rounds and
  91 steps. Some checker notes are expected pending cross-side SYNCs (a card
  in flight resolves on a HOLD, or a destroyed card reaches its owner's
  graveyard at the next SYNC); there are zero checker errors. The final-source
  smoke passed 255/255 configurations with no failure or new baseline
  (`final_k8_events_validation/smoke.ALL.DONE=rc=0`), and
  `test/check_gt_logs.py` passed. A reference-safety preflight scanned 176
  worktrees and found every modified/untracked reference protected.
* The remaining step is one gated shared-branch landing through
  `scripts/push_queue.py`: fetch and rebase if the shared tip moved, run the
  final reference/source checks under
  the lease, then land. Keep the primary checkout's user-owned
  `test/ref_bench.json` and the `o1.txt`/`r*.txt` scratch files untouched.

## 274. Codex continuation (2026-12-16 22:16 UTC)

* The final source/test trees in section 273 passed the queue-lease validation
  and landed on **`feature/control-mode` at `7e71c2d1686edf969b7204b2f8da1ef3db6be6ae`**.
  Every `push_queue.py` command for this work must set
  `MDT_SHARED_BRANCH=feature/control-mode`; the script's default target is the
  unrelated `phase-1-2-deck-analyzer` branch.
  The primary checkout fast-forwarded without touching the user's modified
  `test/ref_bench.json` or untracked `o1.txt`/`r*.txt` files. Windows CI for
  the landed commit is run **49915071495**, under background watch.
* The primary `build/Release/mtg` reports the landed commit and exact source
  tree `4db1d4e630796ad5ed00609a1141e2969ec2e1c3`. The reference scan
  passed across 177 worktrees; the viewer restarted from the primary checkout
  with its persistent reference backup directory and the new binary. Its live
  API still exposes all 105 K8 set4 games across 21 opponents and the review
  page returns HTTP 200. The primary's full rebuild is still running.
* A separate persistent worktree `.claude/worktrees/duel-s1-k8-integration`
  holds pushed WIP **`34b95e2aed6bd7eac726ab73099d074c99acba85`**,
  integrating the 35-commit S1 attack-trigger snapshot stack onto this K8
  base. Its source-pinned Linux build/units and Windows CI **49915913600** are
  live. The S1 identity, 300-duel and split-parity gates remain required;
  this branch is not landed.
* A further one-sided K16/K8 comparison is prepared under
  `logs/duel/k16-extension/` (durable manifest and scripts) and
  `build/scratch/duel/k16_extension/` (run scratch). It adds 315 matched deals,
  15 for each of the same 21 opponents, with B fixed at K8 and only A's K
  changing. Both arms are interleaved in one 630-job batch using the original
  pilot's frozen binary. The strict reporter will combine those deals with
  the 105-pair pilot for 420 pairs. This is prepared, not yet run; wait for the
  local builds to release resources before taking `BOX.lock`.

## 275. S1 declaration-batch inventory (2026-12-16 22:34 UTC)

* The integrated S1 WIP now captures 20 attack-trigger categories before the
  first helper resolves. The remaining direct helper calls in
  `GameEngine::CombatPhase` are `FireAttackReanimate`,
  `FireAttackCreateTokens` (Adeline and attacker-owned branches),
  `ApplyAttackSelfPumps`, `FireAttackGatherAuras`,
  `FireAttackAttachEquipment`, `FireAttackDigAttach`,
  `FireAttackEquipDigHand`, and `FireUtvaraAttackTokens` (currently before the
  capture). Section 3.3 of `duel-stack-priority.md` requires their declaration
  facts to be captured before opening an attack-trigger priority point. The
  WIP keeps those points closed. Implement these remaining groups, including
  cross-helper source-removal tests, before treating the attack batch as a
  complete S1 priority package.
* Source-pinned S1 23-job goldfish/control identity and viewer seed-21/7/43
  split-parity gate scripts are prepared and waiting for the integration's
  full units. They are validation of this partial scaffold, not evidence that
  the remaining trigger categories are implemented.

## 276. Overnight K16 extension and S1 Utvara capture (2026-12-16 23:32 UTC)

* The primary K8 checkout's full Release rebuild completed. The integrated S1
  WIP at `34b95e2ae` passed its local Release build and full units:
  **4,752/4,752 cases, 3,735,553 assertions**. Its exact-source Windows CI
  **49915913600** passed. Its 23-job goldfish/control identity and seed-21/7/43
  viewer route checks are running from frozen binaries; the seed-21 in-process
  route has completed, but no identity or route-comparison verdict exists yet.
* The one-sided K16/K8 versus K8/K8 extension started at 23:19 UTC from the
  frozen pilot binary and cards. The first batch heartbeat reports **24/24
  workers busy**. It is 630 interleaved jobs for 315 new matched deals across
  21 decks; B is K8 in both arms. `k16_extension/run.sh` validates frozen inputs
  before and after the batch and combines the result with the 105-pair pilot.
  Keep the full batch running; completion-order subsets are not a verdict.
* A separate child `wip/duel-s1-utvara-capture` is pushed at `dabdebaa1` (source
  tree `6be1abedf5c3db38d8b4614ea58f3c6db1664dec`, test tree
  `4138495c4969c929e94febe1c73a5ddea9f31804`). It freezes one Utvara
  trigger per attacking Dragon, with stable source and attacker numbers,
  controller and token specification alongside the other
  attack triggers **before any of them resolves**, then creates the tokens in
  the original first-trigger position. A focused unit checks that source or
  attacker removal after capture does not erase the token, two Dragon attacks
  make separate trigger records, and a watcher entering later gains no
  retroactive trigger. This remains a partial S1
  scaffold: the other seven direct helper groups and cross-helper tests are
  still required before an attack-trigger priority point opens. Source-pinned
  Linux gate scripts are in `logs/duel/s1-utvara-capture/`; their build is
  queued in the small-job lane. The first child Windows CI **49932192996** is
  running; exact-final-source run **49933523210** is pending behind it. No
  landing claim follows from this checkpoint.

## 277. S1 identity and Thunderkin declaration child (2026-12-16 23:45 UTC)

* The integrated S1 scaffold's source-pinned goldfish/control identity gate
  passed: **23/23 exact `.wins` files** against the landed K8 binary
  (`s1_k8_integration/id/ALL.DONE=rc=0`). The viewer seed-21 in-process route
  passed; the split route is active. This is still a partial S1 scaffold and
  cannot be landed as an attack-priority package.
* `wip/duel-s1-reanimate-capture` is pushed at `95389cb8b` (source tree
  `0954cf6786f769fdd64729b6865c610b134e1ef8`, test tree
  `cfa999bc2a65ccd854533fe09c06b916422a65c4`) on the Utvara child. It
  captures each Thunderkin Awakener attack source, source toughness and the
  legal graveyard-card set with the declaration batch, before prior attack
  triggers alter the board. The existing resolution helper consumes that
  snapshot, retains the trigger if Thunderkin leaves, and rechecks target
  legality at resolution. The focused unit covers source removal, a later
  graveyard arrival and a target leaving. Its priority point remains closed;
  choosing a specific target before opening that point is still required by
  §3.3. Exact-source Windows CI **49934523185** is running. Its Linux build and
  full-unit gate, scripted in `logs/duel/s1-reanimate-capture/`, waits on the
  pinned Utvara parent gate. No landing verdict is claimed.
* The landed K8 branch's Windows CI **49915071495** passed, including viewer
  line-build and reference-safety checks. The primary viewer still serves the
  K8 105-game review set on port 8080. The K16 extension remains a single
  24-worker batch, with 24/24 busy in its first two heartbeats; no completed
  paired result exists yet.
* The session reference safety scan passed across **179** worktrees: every
  untracked or modified hand-played reference is on origin or the autosave
  branch. The primary checkout's pre-existing `test/ref_bench.json` edit and
  untracked text files were not touched.

## 278. Overnight S1 attack-token and self-pump children (2026-12-17 00:10 UTC)

* The integrated S1 scaffold's source-pinned viewer route gate has now passed
  seed 21 and seed 7 in-process/split parity. Seed 43 is still running. Its
  23/23 goldfish/control identity and full Linux and Windows unit gates had
  already passed. This is still a partial declaration-capture scaffold.
* `wip/duel-s1-attack-tokens-capture` at `1f30085b7` (source tree
  `69b8bbf543e399634d4af4d6cc128c4b0cee6158`, test tree
  `6fb80d4ced93d2c4802e07339e5686246d197c7e`) extends the Thunderkin
  child. It snapshots each Adeline, Hero of Bladehold and Geist of Saint Traft
  token trigger at attack declaration, including count, token specification
  and Geist's delayed exile. A source leaving before resolution retains the
  trigger; a late watcher gains none. The focused unit also checks Hero's two
  Soldiers and Geist's end-of-combat exile. Its exact-source Windows CI
  **49937763226** is running. The source-pinned Linux full build and unit
  gate waits on its Thunderkin parent gate. Scripts are in
  `logs/duel/s1-attack-tokens-capture/`.
* `wip/duel-s1-self-pumps-capture` at `47d585fca` (source tree
  `a9407ab12f66f8509c9f305e644ef1863ca91825`, test tree
  `f8c3b95100ccd3c75849c62f52bbf61dd7483ec7`) extends that token child.
  It snapshots Piledriver, Muxus and similar self-pump sources plus each
  Kragma Warcaller watcher trigger at declaration. It keeps the original
  helper for hook-null play; under the duel hook, the effect re-finds a target
  by card number and counts matching attackers/permanents at resolution.
  The focused unit removes Warcaller after declaration, adds Warcaller too
  late, and lets an additional Goblin join combat before Piledriver resolves.
  Exact-source Windows CI **49938449549** is running; the Linux full build
  and unit gate waits on the attack-token gate. Scripts are in
  `logs/duel/s1-self-pumps-capture/`. Both branches remain WIP, with no
  priority point or S1 landing claimed.
* The one-sided K16/K8 versus K8/K8 extension is still running from the
  frozen pilot binary, with B fixed at K8. At this checkpoint 76/630
  interleaved jobs have completed; no partial completion-order win-rate
  inference is warranted. The primary K8 viewer review set remains live.

## 279. S1 direct-helper snapshots and route parity (2026-12-17 00:23 UTC)

* The integrated S1 scaffold's exact-source viewer gate completed with
  `routes/ALL.DONE=rc=0`: seed 21 matched **39/39** frames, seed 7 **14/14**,
  seed 43 **89/89**, each with identical result and trace in-process versus
  split. The earlier 23/23 goldfish/control identity, full Linux units and
  exact-source Windows CI also passed. This validates the partial scaffold,
  not the later children or an opened attack priority point.
* Four more isolated S1 children are pushed in a linear stack above the
  self-pump child. `wip/duel-s1-dig-attach-capture` at `487c9a801` (source
  `cc1143de643357cb9430ae5b07739906ede670ee`, test
  `9dbe936c5762086c351a756c5394ac323198e1a7`) snapshots Armored
  Skyhunter's source, name and top-card count, and keeps its source-independent
  dig after removal. `wip/duel-s1-equip-dig-capture` at `d99635dfd` (source
  `5eb545f1e1c3c55c2592535b325d64ca97107445`, test
  `7cef53da42c922f5ca428eb622250feb3ef25af9`) snapshots Adaptive
  Omnitool and the attacking host, preserving a fired dig after detachment or
  removal. `wip/duel-s1-gather-auras-capture` at `7bd71e9a5` (source
  `43304e9d41fa969b7423e037a356e9ae6ebc7605`, test
  `b0eb4991865391d76102399f4042029ad5d5b089`) captures Bruna's
  declared-attack trigger before other helpers. `wip/duel-s1-attach-equipment-capture`
  at `c0e295674` (source `24ca335e77310dfea8b6d9c6f38a9623a6099d41`,
  test `a22b5524ebc36c559285d8c21e89da86632e18ac`) captures Raubahn's
  source so a trigger remains after source removal. Focused units cover late
  arrivals for Skyhunter, Omnitool and Bruna and the source-removed Raubahn
  candidate. Each child has a source-pinned Linux build/full-unit gate queued
  behind its parent in `logs/duel/s1-*/gate.sh`; Windows builds were triggered
  by the pushed branches. They are WIP: no Linux or Windows verdict is yet
  claimed for these four children.
* All eight helper groups named in §275 now have a declaration source/event
  snapshot on the WIP stack. The **specific target** for Thunderkin and the
  **Equipment/attacker target pair** for Raubahn are still chosen inside their
  resolvers; §3.3 requires those choices at stack placement. The cross-helper
  source-removal tests, D300 and split-parity gates for the completed package
  also remain. No S1 attack priority point is open and no S1 child has landed.
* GitHub's API returned a user rate-limit error at 00:09 UTC. The concurrent
  `gh run watch` commands ended with monitor `rc=1`; this is **not** a CI
  failure verdict. Delayed, low-frequency status/discovery scripts are
  running from `logs/duel/s1-ci-*-after-limit.sh`. Source-pinned local gates
  continue. The one-sided K16 extension is at 95/630 completed jobs and has
  no valid partial win-rate result.

## 280. S1 target selection children (2026-12-17 00:35 UTC)

* `wip/duel-s1-reanimate-target` at `175df7594` (source tree
  `e97399b0be2da2ced4f605396bbc191b90a466a4`, test tree
  `0a55d1c28edc8d8ca287b51a0b79e936d759c371`) extends the Raubahn
  source child. With the duel hook, Thunderkin now chooses a specific
  graveyard-card number from the searched rank or human `gy_return_one`
  decision in the declaration batch. Resolution rechecks that same target;
  losing it fizzles even if another previously legal Elemental remains. The
  hook-null path retains its old resolution-time choice. A focused two-target
  test covers no retargeting. Source-pinned Linux build/full units run both
  in the parent chain and in an early `fast_gate.sh` using the two free small
  lane slots; exact-source Windows CI was triggered by push. No verdict yet.
* `wip/duel-s1-attach-target` at `2131e7955` (source tree
  `775e11b4660ee339f8a265f726a427e56879dc18`, test tree
  `e2fdc4f6f018c299114e338cfa75765a667c83f6`) extends the Thunderkin
  target child. It runs Raubahn's existing legal-menu/provider/search-pin and
  human attach chooser on a scratch copy of the declaration board, records
  the Equipment/attacker pair, and stops the probe before any attach effect.
  Resolution uses that fixed pair, verifies the host remains attacking and
  rechecks target legality. The null-hook helper retains its old menu and
  timing. The focused test checks source removal, target removal without
  switching hosts, and a late source. Source-pinned Linux build/full units
  are queued both behind the parent chain and as an early small-lane gate;
  exact-source Windows CI was triggered by push. No verdict yet.
* The S1 declaration records now cover every direct helper listed in §275,
  including the two named target choices. This is still WIP: cross-helper
  priority-response integration tests, a final combined source audit,
  full-unit and Windows verdicts, D300 and split-process parity are required before any attack
  priority point or shared-branch landing. The earlier S1 scaffold route
  gate remains 39/39, 14/14 and 89/89 exact parity.
* The one-sided K16/K8 versus K8/K8 extension is at **107/630** completed
  interleaved jobs with the frozen binary and B fixed at K8. The strict
  420-pair report is pending; no partial win-rate result is inferred. A
  reference safety scan passed across **185** worktrees at 00:35 UTC, before
  the two new target-choice worktrees were added; rerun it at session close.

## 281. Cross-helper S1 test audit (2026-12-17 00:39 UTC)

* The two named §3.3 cross-helper cases already exist in
  `test/unit/test_duel_wp10a.cpp`: the quest/damage test captures Beastmaster
  Ascension and Inferno Titan together, resolves the quest, removes Titan,
  then checks its captured damage still resolves. The damage/modal test
  captures Titan and Tectonic Giant together, resolves Titan's damage,
  removes Giant, then checks that Giant's declaration mode is retained;
  its second arm removes a lethal-mode Giant and checks that its captured
  damage still resolves. These are capture-level tests. A real priority
  response between the two helpers still needs an integration test when the
  attack-trigger priority point is opened.

## 282. Overnight gate and reference checkpoint (2026-12-17 00:46 UTC)

* The one-sided K16/K8 versus K8/K8 batch remains live at **113/630** completed
  jobs, with B fixed at K8 and no terminal error. The strict 420-pair report
  remains the only win-rate verdict. The primary viewer serves the 105-game
  K8 review set first; `/duel-replay` and `/api/duel-replays` both return HTTP
  200.
* The Utvara parent Release build has passed 180 of 521 build steps; the
  source-pinned early combined Thunderkin-target build is compiling in the
  other two small-job slots. The latest Raubahn-target early gate waits on
  those slots. All WIP Linux and Windows verdicts remain pending. The
  delayed GitHub CI pollers wait for the rate limit to reset; their earlier
  monitor errors are not CI conclusions. `bash -n` passed for the queued
  gate and CI-poll scripts.
* The full reference safety scan passed across **187** worktrees with exit 0:
  every untracked or modified reference is on origin or the autosave branch.
  The primary checkout's pre-existing `test/ref_bench.json` edit and
  untracked text files were not touched.

## 283. Final K8 validation and first attack priority children (2026-12-17 01:01 UTC)

* The final declaration-capture branch at `2131e7955` remains source/test
  frozen while its Linux gates build. Three exact-source validation scripts
  were added under `logs/duel/s1-attach-target/` and launched: a 23-case
  goldfish/control `.wins` identity gate, a seed 21/7/43 in-process versus
  split viewer route gate, and a 300-duel K8 audit. The latter uses a frozen
  15-per-opponent manifest (`manifest300_k8.json`, SHA-256
  `133e4e4ad5535c6fc3a27c02d8683165ed05396ba8407609366080b23c324906`),
  waits for the current big batch's lock, builds exact-source PGO binaries
  for both arms, and reports every changed `.wins` and deterministic duel row.
  Utvara's earlier token timing is an intentional duel behavior correction,
  so the audit reports and classifies differences instead of assuming all
  300 duels must be byte-identical. No result is claimed yet.
* Two further **WIP** branches were pushed above the final capture branch.
  `wip/duel-s1-utvara-priority` at `b5e4b64c1` (source
  `f31e1424018da9aeb8ea29abf3cce634617490b6`, test
  `c98ffa5df2c5983abc44f694422473ea3e4ca002`) opens a virtual inline
  trigger point for each captured Utvara/Dragon attack event, keeps the
  source snapshot after removal, and re-finds declared attackers after a
  response. Its focused test removes Utvara and one Dragon during the first
  point and requires both token triggers to resolve. The engine now exposes
  `Step::DeclareAttackers` to duel priority hooks until combat damage begins;
  hook-null goldfish retains its previous step timing. A source-pinned Linux
  build/full-unit gate is queued; Windows CI was triggered by push.
  `wip/duel-s1-quest-damage-priority` at `0c4d9a5cb` (source
  `a97a3d3cf75d2619712f8025563c6537cf97da6f`, test
  `67d694c833389f6a64a770a7a137f9b961d6e23a`) adds separate virtual
  points for Beastmaster Ascension's quest counters and Inferno Titan's
  face-damage trigger. Its two focused tests remove Titan in response to
  Beastmaster and remove Tectonic Giant in response to Titan, then require
  the previously captured downstream trigger to resolve. Its Linux gate
  waits on the Utvara priority gate; Windows CI was triggered by push.
* These new priority sites still have **empty responder menus** in
  `DuelRunner::GenericWindow`, and later attack-trigger groups do not yet
  open points. Both branches are validation WIP, not a completed stack or a
  shared-branch landing. The one-sided K16 comparison remains live at
  125/630 jobs; its strict matched-pair report is pending.

## 284. Overnight live-state check (2026-12-17 01:13 UTC)

* The reference safety scan passed across **189** checkouts/worktrees with
  exit 0. The primary viewer still runs from `/workspaces/MagicDeckTester`;
  `/duel-replay` and `/api/duel-replays` returned HTTP 200.
* GitHub's API limit reset. The new exact-source Windows runs are
  `49946284810` (Utvara priority) and `49946690202` (quest/Titan priority),
  both in the Release build step. The earlier final-capture children have
  in-progress Windows runs, including `49942565676` for the Raubahn-target
  child; the exact Utvara-capture run `49933523210` began its Windows job at
  01:10:48 after queueing. No WIP CI conclusion or Linux full-unit verdict
  has been claimed. The K16 extension process remains live at 136/630 jobs,
  with B fixed K8 in both arms and the strict report pending.

## 285. Real combat integration and two more trigger points (2026-12-17 01:24 UTC)

* `wip/duel-s1-attack-priority-integration` at `67a83a425` (same source
  tree as quest/Titan `a97a3d3cf75d2619712f8025563c6537cf97da6f`, test
  `d3a7f6e61cd7720731d600edafd3e95768a487c4`) adds two
  `GameEngine::CombatPhase` tests rather than invoking helpers only. The
  hook removes Inferno Titan at Beastmaster Ascension's point and requires
  Titan's captured damage, then removes Tectonic Giant at Titan's point and
  requires Giant's captured damage mode. Its exact-source fast Linux build,
  focused tests and full units are queued in
  `logs/duel/s1-attack-priority-integration/fast_gate.sh`; Windows CI
  `49949086202` is building. No verdict yet.
* `wip/duel-s1-hone-priority` at `83fa865bf` (source
  `07064bc158aa5924c18cea81e14b1f7fcd766dcb`, test
  `b73cef3df39aa63697650c5c4bb475fde454cba9`) opens Dwalin's
  captured attack trigger separately for each source. The effect puts
  counters on the Equipment present after the response even when Dwalin
  left. Its unit checks the response occurs before the counter; the Linux
  gate waits on the integration gate and Windows run `49949735527` is
  building. `wip/duel-s1-modal-priority` at `d1c92eecc` (source
  `acff4f6f1a29d82d9a496d53ff6ce8a5ffb404f4`, test
  `ab48434d4403944b8ed2ab241df305198a68248b`) opens Tectonic
  Giant's modal trigger and preserves the declaration-time mode through a
  response; its focused unit removes Giant and lowers the opposing life,
  requiring the already-chosen impulse mode. The Linux gate waits on
  Dwalin and Windows run `49950134223` is building. These are WIP and
  `GenericWindow` still offers no responder menu at inline points.
* Exact-source Windows CI has passed for attack-token capture
  (`49937763226`) and Raubahn equipment-source capture (`49940554593`).
  The other capture and priority runs remain in progress. The K16 one-sided
  extension is live at 141/630 jobs; no partial win-rate inference is used.

## 286. Gargaroth choice point and live validation (2026-12-17 01:35 UTC)

* `wip/duel-s1-choose-priority` at `223e52418` (source
  `fc8a3f4e41eae57ddab917d40d9eff491459f403`, test
  `04e9759fa21be62a3391fda0181714f7a72bb308`) is a **WIP** child of
  modal priority. It opens an InlineTrigger point for each declaration-captured
  Elder Gargaroth attack choice. The selected mode is fixed before the point;
  removing Gargaroth in response does not erase its life-gain trigger. The
  engine drops its committed line and re-finds attackers when a response
  changes the board. Its source-pinned Linux build/full-unit gate is queued
  after the modal gate; exact-source Windows CI `49951718378` is in progress.
  The live duel responder menu remains empty at InlineTrigger points.
* The reference safety scan passed for 192 worktrees with exit 0 before this
  newest child was added. Exact-source Windows CI passed for the reanimation
  capture (`49934523185`), dig-attach capture (`49939252843`), and Equipment
  dig capture (`49939673388`), in addition to the two successes recorded in
  §285. Linux's Utvara capture and reanimate-target fast builds are still
  compiling. The one-sided K16 extension remains live at 144/630 jobs; its
  strict matched-pair win-rate report is pending.

## 287. MSVC test syntax fix after final capture CI (2026-12-17 01:47 UTC)

* Exact-source Windows CI `49942565676` for the final Raubahn-target capture
  failed during `mtg-test` compilation, with doctest C2338 at
  `test/unit/test_red_elementals.cpp:821`. The new Thunderkin test used
  `CHECK(chosen == spark || chosen == hellspark)`, which MSVC/doctest cannot
  decompose; no engine compile error was reported. The source tree stays
  frozen. Test-only child `wip/duel-s1-attach-target-ci-fix` at `0f462937a`
  names the Boolean result before `CHECK`; exact-source Windows CI
  `49953369884` is in progress. The old Linux capture/identity/route/D300
  gates keep their frozen source and tests; the assertion has the same
  semantics on Linux.
* The same test-only fix was cherry-picked on top of the cumulative priority
  WIP as `wip/duel-s1-choose-priority-ci-fix` at `eabf88dfa` (source
  `fc8a3f4e41eae57ddab917d40d9eff491459f403`, test
  `157e24a0f64c926555fe8e2cb96912beb11b9b80`). Its Windows CI
  `49953618570` is in progress. Older priority branch CIs may report the
  same inherited test syntax error; classify them by their actual failed
  step. The Linux priority gates remain pinned to the original commits and
  have not yet produced terminal verdicts.
* The reference safety scan passed for 193 worktrees before the two new CI
  fix worktrees were created. The one-sided K16 extension is live at
  157/630 jobs; no partial win-rate conclusion is used.

## 288. Overnight terminal watcher (2026-12-17 01:58 UTC)

* The inherited Thunderkin MSVC/doctest C2338 failure is also confirmed on
  reanimate-target Windows run `49941628806`, at the same
  `test_red_elementals.cpp:821` line. The two test-syntax-fix CI reruns
  (`49953369884`, `49953618570`) remain active; no pass is claimed.
* The reference safety scan passed **195** worktrees with exit 0 after both
  CI-fix children were added. The primary viewer still serves the 105 K8
  review games, and the landed K8 baseline Windows CI `49915071495` passed.
  Utvara capture and reanimate-target fast Linux builds remain active. The
  one-sided K16 extension reached 171/630 jobs with no terminal report.
* A yielded Codex watcher is verified running. It checks the frozen K16 and
  S1 gate terminal markers each minute and the two fixed Windows CI runs every
  ten minutes; a terminal result notifies this conversation for continuation.

## 289. Primeval Titan attack-search priority child (2026-12-17 02:03 UTC)

* `wip/duel-s1-land-search-priority` at `6b862ca62` (source
  `ceb2c1907fda7dfbbd47b1e2aad9c6bf0fcac735`, test
  `fe9462e42eaacd49d59f113e2ba100607a7dcebe`) is a **WIP** child of the
  cumulative priority branch with the Thunderkin MSVC test fix. For each
  declaration-captured Primeval Titan attack search, it opens an
  InlineTrigger point before searching. The captured source still searches
  if removed by a response; a changed board drops the committed line and
  re-finds attackers. The combat landfall-target pin now scopes the search
  resolution after the response, so response effects do not inherit it.
  A focused unit removes Titan at the point and requires both lands to enter.
  Exact-source Windows CI `49955821110` is in progress. The source-pinned
  Linux build/full-unit gate under `logs/duel/s1-land-search-priority/` is
  queued after the Gargaroth gate. The real duel responder menu remains empty
  at InlineTrigger points.
* Final-capture Windows `49942565676` and Thunderkin-target Windows
  `49941628806` both failed on the same inherited MSVC/doctest assertion
  syntax. Their test-fix reruns are active. The one-sided K16 extension is
  live at 174/630 jobs; its strict report is pending.

## 290. Safety and live handles (2026-12-17 02:11 UTC)

* The post-Titan reference safety scan passed **196** worktrees with exit 0.
  The primary viewer process still serves `/duel-replay` and
  `/api/duel-replays` with HTTP 200. The user's primary
  `test/ref_bench.json` and `o1.txt`/`r*.txt` files remain untouched.
* K16's frozen batch process is live at 184/630 jobs. The Utvara capture and
  Thunderkin-target Linux build processes are live at 364/521 and 257/521
  objects, respectively. No new Linux terminal gate or Windows rerun verdict
  has been claimed. The yielded terminal watcher remains live.

## 291. Mavren one-or-more attack priority child (2026-12-17 02:15 UTC)

* `wip/duel-s1-one-or-more-priority` at `2989e5ad2` (source
  `c5f362cbe2c68344871b24ccb7531c112c4e0ef4`, test
  `27d9857b4df486bd644ae51aecd4870afef580d0`) is a **WIP** child of the
  Titan priority branch. It opens an InlineTrigger point for each captured
  Mavren Fein one-or-more-Vampire trigger before token creation, drops the
  committed line and re-finds attackers when a response changes the board.
  Its focused test removes both the watcher and declared attacker at that
  point, then requires the already-triggered Vampire token to enter untapped
  and outside combat. The source-pinned Linux build/full-unit gate is queued
  after Titan's gate; Windows CI `49957536782` is in progress. No dynamic
  pass is claimed, and the real InlineTrigger responder menu remains empty.
* The K16 extension is live at 190/630 jobs. Utvara capture and
  Thunderkin-target Linux builds are at 377/521 and 266/521 objects. The
  latest completed reference scan passed 196 worktrees before this child was
  added; another scan is needed after its worktree exists.

## 292. Immutable declared-attacker boundary (2026-12-17 02:19 UTC)

* Code review found a real S1 re-find defect: `GameEngine::CombatPhase`
  passed its mutable `declared_n` back as the declaration prefix after each
  priority response. If the first declared attacker left, a second response
  could exclude a surviving later attacker from the declared count.
  `wip/duel-s1-refind-count` at `0b0b4b3ec` (source
  `2c081011c1f0cb0e5b585c3e10567f10787b9a44`, test
  `c032c25c5495ecdf9904eebc73cbbddfe0157238`) preserves the original
  prefix length across the eight pre-token re-finds. Its real CombatPhase test
  removes Inferno Titan at its point, changes the board again at Tectonic
  Giant's point, and requires AfterAttackers to still report Giant as one
  declared attacker. This is WIP, with exact-source Windows CI `49958189132`
  building and a source-pinned Linux full-unit gate queued after Mavren.
* The one-sided K16 extension is live at 193/630 jobs. Utvara capture and
  Thunderkin-target Linux builds are at 394/521 and 274/521 objects. The
  reference scan covering 197 worktrees is still running; this newest
  worktree will need a subsequent scan.

## 293. Cumulative S1 Linux gate (2026-12-17 02:26 UTC)

* `logs/duel/s1-refind-count/cumulative_gate.sh` is a second source-pinned
  full Release build and full-unit gate for the cumulative priority tip
  `0b0b4b3ec`. It waits for the independent final-capture fast gate, then
  builds/tests the complete tip once in the box lane. This obtains an earlier
  full Linux verdict than waiting for a fresh 521-object build at each of the
  linear WIP point branches. Its output is
  `build/scratch/duel/s1_refind_cumulative_gate/{build,units}.DONE`, then
  `ALL.DONE` or `STOPPED`. The original source-pinned serial gates remain
  queued and untouched at this checkpoint; do not run both gate scripts on
  `s1_refind_count_wt/build` simultaneously if the serial parent chain later
  catches up. No cumulative verdict is claimed.

## 294. Safety and live review state (2026-12-17 02:32 UTC)

* The post-recount reference safety scan passed **198** worktrees with exit 0.
  The primary checkout still has only the user's pre-existing modified
  `test/ref_bench.json` and untracked `o1.txt`/`r*.txt` files; the recount WIP
  worktree is clean. The primary viewer process is live and its replay page
  and API each returned HTTP 200.
* The frozen K16 extension is live at 205/630 jobs, the Utvara capture build
  at 450/521 objects, and Thunderkin-target fast build at 300/521. The fixed
  Windows reruns and cumulative S1 Windows runs remain in progress. No new
  outcome or win-rate conclusion is claimed.

## 295. Militia's Pride priority and cumulative gate replacement (2026-12-17 02:42 UTC)

* `wip/duel-s1-militia-priority` at `1ca097109` (source
  `0cf39a9daa34b811f716702f0bea0aec77925f36`, test
  `2dbaaf78ba8286cc148ff299ef62e6fb3e1ee23c`) is a **WIP** child of
  the declaration-count fix. Every captured Pride/attacker trigger opens an
  InlineTrigger point before its optional {W} payment, including a planned
  decline. After a response the helper re-finds attackers by stable card
  numbers; if paid, it appends only its own tapped attacking tokens. The
  `GameEngine` caller then recounts the original declaration prefix while
  retaining those new tokens. A focused test removes Pride and its attacker
  at the point for both decline and pay pins, checking the point, surviving
  token and post-response payment. Exact-source Windows CI `49961318897` is
  in progress. This is scaffold: the real InlineTrigger responder menu is
  still empty.
* The queued recount-tip cumulative Linux gate was terminated **before lane
  admission** (`s1_refind_cumulative_gate/SUPERSEDED`); it had no build log or
  test result. New `logs/duel/s1-militia-priority/cumulative_gate.sh` pins the
  Militia tip and waits the final-capture fast gate, then performs one full
  Release build and full-unit suite. Its durable result will be
  `s1_militia_cumulative_gate/ALL.DONE` or `STOPPED`. The older serial
  source-pinned branch gates are unchanged. Avoid concurrent builds on a
  shared worktree if one later catches up.
* K16's one-sided extension is live at 210/630 jobs. Utvara capture and
  Thunderkin-target fast Linux builds are at 470/521 and 327/521. The
  post-Militia reference scan of 199 worktrees is running.

## 296. Test-syntax gate repair and reference safety (2026-12-17 02:51 UTC)

* The Thunderkin-target fast Linux gate stopped at object 328/521 on
  `test_red_elementals.cpp:821`: doctest rejects a `CHECK(a || b)` expression.
  This is the same test-only syntax failure seen in earlier Windows runs; it
  gives no engine verdict. The original final-capture fast gate was stopped
  before meaningful compilation because it pins that same failing test tree.
* `logs/duel/s1-attach-target/fast_gate_ci_fix.sh` now pins child
  `0f462937a` (same `src` tree `775e11b4660ee339f8a265f726a427e56879dc18`,
  fixed `test` tree `1fe9c7fb2846f32e55a043d3cf96ca7df89f00c4`) for the
  Release build and full Linux units. The 23-case identity, viewer-route
  parity, 300-duel audit and cumulative Militia Linux scripts were redirected
  to this exact child and restarted; no result has been claimed. The old
  fast gate has a `SUPERSEDED` marker. The earlier Utvara-priority Linux
  branch gate and queued attack-integration fast gate, whose Windows jobs
  show the inherited doctest failure, were stopped to free the small-job
  lane; their `STOPPED` markers explicitly point to the cumulative fixed-test
  gate. The old serial chain's resulting stops are supersessions, not engine
  failures. The fixed final-target and cumulative-tip Windows CIs remain live.
* A full reference safety scan passed **199** worktrees with exit 0. The
  primary viewer still returns HTTP 200 for `/duel-replay` and
  `/api/duel-replays`; its K8 review set remains available. The one-sided
  K16 extension has 218/630 jobs and no final report yet.

## 297. Raggadragga priority and final-capture Windows pass (2026-12-17 03:04 UTC)

* `wip/duel-s1-ragga-priority` at `8bd918258` (source
  `ab392c5ab265c816f7bee7da8aa5e1f47433936b`, test
  `780dde11956a2e434037b9e38713dcd5487bac43`) is a **WIP** child of
  the Militia priority tip. Each captured Raggadragga/mana-attacker pair now
  opens an InlineTrigger point before its existing deferred untap. A changed
  response drops the committed line and re-finds original declared attackers
  plus attacking tokens by stable numbers. Its real-CombatPhase test removes
  the watcher, shifts the Elf's battlefield index and requires one surviving
  declared attacker and the captured untap. This does not implement an
  InlineTrigger responder menu or change the pre-existing deferred-tap
  approximation. Exact-source Windows CI `49963161882` is in progress.
* `logs/duel/s1-ragga-priority/cumulative_gate.sh` pins that tip for a full
  Linux Release build and full units after the fixed final-capture gate. The
  older Militia cumulative waiter was stopped **before build** and marked
  `SUPERSEDED`; it has no Linux verdict. All earlier priority point tests are
  included in the new tip. No cumulative result is claimed yet.
* The corrected final-capture child `0f462937a` passed exact-source Windows
  CI `49953369884` at 02:58 UTC. A dry `git merge-tree --write-tree` with
  primary `feature/control-mode` completed without conflicts; the resulting
  `src` and `test` trees match that validated child exactly, and `git diff
  --check` passed. Linux full units, 23-case identity, seed 21/7/43 viewer
  parity and the 300-duel audit remain landing gates.
* The post-Raggadragga reference safety scan passed **200** worktrees with
  exit 0. The primary viewer's 105 K8 review replays have a 105/105
  consistency check with zero errors. The one-sided K16 extension is still
  running (228/630 jobs at the last check); no full-pair win-rate result is
  available.

## 298. Overnight gate progress (2026-12-17 03:12 UTC)

* The cumulative S1 priority branch through Elder Gargaroth, with the
  doctest test-syntax fix (`eabf88dfa`), passed exact-source Windows CI
  `49953618570` at 03:02 UTC. This validates that tip on Windows; later
  land-search, Pride, Raggadragga and other child points still have their
  own CI runs pending.
* The Utvara declaration-capture parent Linux Release build completed
  521/521 with `build.DONE=rc=0`. Its full-unit suite is running; no full
  Linux pass is claimed. The corrected final-capture Linux build is compiling
  separately (18/521 at the last check). Its dependent identity, split-viewer
  parity, 300-game audit and cumulative Raggadragga gates still wait.
* The one-sided K16 extension is live at 236/630 jobs with B fixed K8.
  The 105 K8 viewer review replays remain live, 105/105 replay-consistent.

## 299. Harbin threshold priority point (2026-12-17 03:16 UTC)

* `wip/duel-s1-harbin-priority` at `a0a11f462` (source
  `0225079691a80c388447fad53610ba6fa8fc2bb4`, test
  `f353aa3b4999217f5279ce93e18511fbeb68fbcd`) is a pushed **WIP** child
  of the Raggadragga point. A declaration-captured Harbin threshold trigger
  now opens an InlineTrigger point before pumping the live team. A changed
  response drops the committed line and re-finds original declared attackers
  and attacking tokens. Its focused test removes Harbin and one of the five
  Soldiers at the point, adds a new creature, and requires the captured
  five-Soldier event to pump the surviving live team. The null-hook path
  retains the old helper behavior. The real InlineTrigger responder menu is
  still empty. Exact-source Windows CI `49966147193` is in progress;
  `logs/duel/s1-harbin-priority/gate.sh` is launched and waits for the
  cumulative Raggadragga Linux gate, then runs a source-pinned Release build
  and full units. It has no verdict yet.
* The Utvara declaration-capture Linux Release build passed 521/521 and its
  full units remain live. The corrected final-capture build is compiling
  separately. K16's one-sided extension is live at 240/630 jobs; no matched
  full-report inference is warranted. The post-Harbin reference safety scan
  of 201 worktrees is running.

## 300. Utvara capture full gate and 201-worktree safety (2026-12-17 03:26 UTC)

* `wip/duel-s1-utvara-capture` at `dabdebaa1` passed its source-pinned Linux
  Release build and full unit suite: **4,753/4,753 cases** and
  **3,735,578/3,735,578 assertions**, with all gate markers `rc=0`. Its
  exact-source Windows CI `49933523210` had passed earlier. This proves that
  parent branch, not the later final-capture or priority tips, which have
  separate pending gates.
* The post-Harbin reference safety scan passed **201** worktrees with exit 0;
  every untracked or modified reference is protected on origin or autosave.
  Primary still has only the user's pre-existing `test/ref_bench.json` edit
  and `o1.txt`/`r*.txt` files; the Harbin WIP worktree is clean.
* At the checkpoint the corrected final-capture build is at 103/521, the
  reanimate-capture child build is at 7/521, and the frozen one-sided K16
  extension is at 249/630 jobs. The latter has no strict matched-pair report
  yet. Militia, Raggadragga and Harbin Windows CI runs remain in progress.

## 301. Bogbeast priority point (2026-12-17 03:31 UTC)

* `wip/duel-s1-bogbeast-priority` at `ccf8f8f2f` (source
  `403e7697d9cc0468fd7f4be3e914826dad1bfc08`, test
  `d670bfb291d9e73e35c79446df018030b66ce3f8`) is a pushed **WIP**
  child of Harbin. Each captured Blossoming Bogbeast attack trigger opens an
  InlineTrigger point before its gain-two-then-pump effect. A changed
  response drops the committed line and re-finds original declared attackers
  plus attacking tokens. The focused test removes Bogbeast at its point,
  gains three life and adds a creature, then requires the source-independent
  trigger to gain two more life and pump the current team by five while
  leaving the opponent's creature unchanged. Hook-null behavior is retained.
  Real InlineTrigger responder menus remain empty. Exact-source Windows CI
  `49968062237` is in progress.
* `logs/duel/s1-bogbeast-priority/gate.sh` is launched and waits for the
  source-pinned Harbin full Linux gate, then builds/tests this exact Bogbeast
  tip. It has no result yet. The frozen one-sided K16 extension has reached
  252/630 jobs. The corrected final-capture build is at 114/521 and the
  reanimate-capture child at 12/521. The post-Bogbeast reference safety scan
  of 202 worktrees is running.

## 302. Bogbeast safety and remote overnight backup (2026-12-17 03:39 UTC)

* The post-Bogbeast reference safety scan passed **202** worktrees with exit
  0. The primary checkout still has only the user's pre-existing
  `test/ref_bench.json` change and `o1.txt`/`r*.txt` files; the Bogbeast
  worktree is clean. The accumulated primary handoff notes and gate scripts
  through `de27c934b` were pushed as one batch to
  `backup/duel-overnight-20261217-0335`; that remote ref matches the primary
  commit. No unvalidated engine source was landed on the shared branch.
* The frozen one-sided K16 extension is live at 259/630 jobs. The corrected
  final-capture Linux build is at 136/521 and the reanimate-capture child at
  16/521. Militia, Raggadragga, Harbin and Bogbeast exact-source Windows
  runs remain in progress. No new outcome is inferred from partial jobs.

## 303. K manifest and viewer audit (2026-12-17 03:43 UTC)

* An independent read of `k16_extension/manifest.json` verified **630 jobs
  in 315 matched groups** keyed by both deck paths, seeds and game indices.
  Every group has exactly `(A K8, B K8)` and `(A K16, B K8)`; B is K8 in
  all 630 jobs. The strict report separately pins the manifest and binary
  SHA-256, requires all 630 `.wins` files and deterministic `[duel]` rows,
  and combines these pairs with the validated 105-pair pilot for 420 matched
  pairs. The frozen batch process remains live (260/630 jobs); no partial
  win-rate inference is made.
* The viewer process still runs from the primary checkout. The replay page
  returned HTTP 200, and its API lists 420 replays including exactly 105 in
  the K8 review set with `setOrder=-1` (first in the UI's set ordering).
  Earlier checks found all 105 review traces replay-consistent with zero
  errors. This is the currently reviewable set; the S1 WIP InlineTrigger
  responder menus have not been landed.

## 304. Attack-token priority point (2026-12-17 03:54 UTC)

* `wip/duel-s1-create-token-priority` at `9a3fb8803` is a pushed WIP child of
  Bogbeast. Its source and test trees are `b9b95912d14b82c5d84a94d32ef4a084c2abd21e`
  and `42c692b036dd0bcf0da8f20aec6ee8b9b4e10906`. Each declaration-captured
  Adeline/Hero/Geist token trigger now opens an InlineTrigger point before its
  token effect. The captured source is a full card snapshot, so source removal
  does not erase the descriptor. Between trigger resolutions the executor
  re-finds original declared attackers and already-created attacking tokens
  by card number after a changed response; it begins each token effect's
  append range after that response, so a creature the response added does
  not become an attacker by accident. The hook-null path keeps the original
  single helper call. A focused test removes the first of two attacking Heroes
  at its point and checks both token triggers and the resulting attacker list.
* Exact-source Windows CI `49970852258` is compiling. The source-pinned full
  Linux gate `logs/duel/s1-create-token-priority/gate.sh` waits for Bogbeast's
  cumulative gate. Neither has a verdict yet; real InlineTrigger responder
  menus remain empty. The one-sided K16 batch remains active with B fixed K8.
  The post-branch reference safety scan passed all **203** worktrees (exit 0).

## 305. K8 review-replay audit (2026-12-17 04:04 UTC)

* Independently parsed all 105 `set4_child_human/trace/*_duel.json` files:
  **48 A wins / 57 B wins**, rounds **3–13**, median **91** replay steps
  (maximum 197). There are **127 RESPONSE steps in 66 games**, so the review
  set contains actual interaction rather than only pass-through goldfish turns.
  The deterministic replay checker still reports **105/105 consistent, zero
  errors**.
* Its **929 nonfatal notes** comprise 888 card-count differences,
  24 hand moves without a named same-step action, and 17 live-zone overlaps
  awaiting cross-side SYNC. A sampled 120-note Giants outlier includes a cast
  followed by a draw while the cast is in flight. The causes of all notes
  have not been individually audited. They are not an independent proof of
  every zone transition; they are separate from the zero-error replay
  consistency gate. The set remains suitable for
  the user's qualitative log-viewer review, with the S1 WIP menus still empty.

## 306. Raggadragga exact-source Windows pass (2026-12-17 04:10 UTC)

* Windows CI `49963161882` completed **success** at 04:07 UTC for exact
  `wip/duel-s1-ragga-priority` SHA `8bd918258f6e11b6b6237c2ed444e8716d878e08`.
  Release build, full unit tests, viewer line check and reference safety check
  all passed. This validates that cumulative priority tip on Windows; its
  source-pinned Linux full gate and later Harbin/Bogbeast/token tips remain
  pending. The frozen one-sided K16 comparison is still live (272/630 at the
  last check), without a full-pair result.

## 307. Militia and Harbin Windows passes (2026-12-17 04:19 UTC)

* Exact-source Windows CI `49961318897` passed at 04:17 UTC for Militia Pride
  `1ca09710941936b5e860da1203003f1505b530b3`; CI `49966147193` passed at
  04:16 UTC for Harbin `a0a11f4628cda7f234efd203540fd919981bd6d5`.
  Both runs passed Release build, full units, viewer line-build and reference
  safety. Raggadragga had already passed exact-source Windows CI. The
  Bogbeast and attack-token Windows runs and all cumulative Linux/duel gates
  remain pending, so none of these WIP priority tips is a landing claim.

## 308. Direct K8 review links (2026-12-17 04:31 UTC)

* `docs/design/duel-k8-review-guide.md` gives seven direct links into the
  first K8 viewer set: Spirits, Boars, Cyclone, Dragons, Snow, Merfolk Turns
  and Merfolk. The selection spans both outcomes and the current Force,
  Parallax Wave, cycle and annihilator event surfaces. Every linked replay
  API request returned HTTP 200. The guide states the 105/105 zero-error
  checker result and its 929 nonfatal notes separately, and makes no claim
  that S1's planned InlineTrigger response menus are already live.

## 309. Kalonian Hydra priority point (2026-12-17 04:54 UTC)

* `wip/duel-s1-double-team-priority` at `095ad7f5c` (source
  `e67cb27bb4a246d467daf4ee6fb9d540a10966b6`, test
  `bde0c137c8ba0f3bed0d9bf48a55c76181df40b4`) is a pushed WIP child of
  the attack-token point. Each declaration-captured Kalonian Hydra trigger
  opens an InlineTrigger point, then doubles counters on the team that exists
  at resolution. A changed response drops the committed line and re-finds
  declared attackers plus already-created attacking tokens by card number.
  The hook-null path retains the original trigger count and effect order.
  Focused tests remove a later Hydra source before its own point, add a
  countered creature between resolutions, and check the surviving attacker
  after a battlefield index shift. Windows CI `49979185061` has started;
  `logs/duel/s1-double-team-priority/gate.sh` is queued after the attack-token
  full Linux gate. Neither has a verdict; real InlineTrigger menus remain
  empty. The post-branch reference safety scan passed all **204** worktrees
  with exit 0; a focused primary/Hydra scan also passed 2/2.

## 310. Bogbeast Windows pass (2026-12-17 05:08 UTC)

* Exact-source Windows CI `49968062237` completed **success** at 05:07 UTC for
  `wip/duel-s1-bogbeast-priority` SHA
  `ccf8f8f2f65ff0a55dd4c5601d5e599ca1ed4319`. Release build, full units,
  viewer line-build and reference safety all passed. This validates the
  cumulative priority stack through Bogbeast on Windows; its Linux full gate
  and the later attack-token/Kalonian tips remain pending. K16's one-sided
  comparison is still live (305/630 jobs at the last check), with no complete
  matched-pair result.

## 311. K8 replay note attribution (2026-12-17 05:22 UTC)

* The 105-game set4 checker still passes 105/105 with zero errors and 929
  nonfatal notes. A read-only audit found 651 of the 888 card-count notes are
  exactly one card short. Spot checks of Burn and Giants show an expired staged
  card from Light Up the Stage or a similar effect: the engine deliberately
  drops it from playable zones and exports it as split-protocol `limbo`
  (`test/unit/test_duel_proc.cpp` covers that representation). In a Landfall
  replay, the live board loses 17 permanents at an Opalescence interaction;
  the opposing hidden graveyard receives them at the next `SYNC`, accounting
  for that transient 17-card deficit. The review guide now names those
  limitations while retaining the warning that all 929 notes have not been
  individually audited.
* The 24 unnamed hand-move notes were individually classified. Thirteen are
  `HOLD` frames immediately following a named cast or land play, where the
  state snapshot catches up. Eleven are repeated Mill-game overlaps: projected
  Tasha/Surgical exile advances in the active side's sampled view while the
  opposing real hand view is stale until `SYNC`. The owner's real library/hand
  effects are applied there (`DuelChannel.cpp`, ExileUntilMv/ExileName). The
  guide avoids describing the projected cards as real hand exiles.
* All 17 live-zone overlap notes were traced: six repeat one Merfolk card
  appearing in stale graveyard and live exile until owner `SYNC`; eleven are
  the Mill hand/exile overlaps just described. An independent conservation
  check at every owner `SYNC` found 555/565 complete 60-card snapshots; the
  remaining ten are each short one card in Burn/Giants staged-exile games.
  No owner synchronization snapshot had a larger deficit. The review guide
  records this evidence; it still makes no claim that every intermediate
  transition has been audited.
* The one-sided K16 extension remains live at 312/630 jobs, B fixed K8. The
  fixed final-capture Linux build is at 355/521 and the separate reanimation
  build near 288/521. Attack-token Windows advanced to full unit tests while
  Kalonian was still compiling. No gate or K16 win-rate verdict changed.

## 312. Attack-token exact-source Windows pass (2026-12-17 05:29 UTC)

* Windows CI `49970852258` completed successfully at 05:29 UTC for
  `wip/duel-s1-create-token-priority` SHA
  `9a3fb8803ff2902869d8856b6c5113dfbb1d933b`: Release build, full units,
  viewer line-build and reference-safety check all passed. The source-pinned
  Linux full gate still waits behind Bogbeast's serial Linux gate. Kalonian's
  exact-source Windows run `49979185061` is still compiling. No priority tip
  is ready to land from this result alone.

## 313. Cumulative Linux tip gate prepared (2026-12-17 05:31 UTC)

* `logs/duel/s1-double-team-priority/cumulative_gate.sh` pins the Kalonian
  Hydra tip (`095ad7f5c`, `src` `e67cb27bb4a246d467daf4ee6fb9d540a10966b6`,
  `test` `bde0c137c8ba0f3bed0d9bf48a55c76181df40b4`) for one full Linux
  Release build and unit suite. It requires an exact-source successful Windows
  marker for CI `49979185061` and the final-capture fast-gate success before
  starting. `bash -n` passed. The new gate is prepared, not launched. The older
  Raggadragga-to-Hydra serial Linux chain remains queued; if the Hydra Windows
  result is green, supersede that still-waiting chain before launching this
  cumulative gate so the same tip does not incur five redundant full builds.
  If a serial branch gate has already started building, assess its progress
  before superseding it; do not cancel a live build blindly.

## 314. Cumulative tip gate waiter live (2026-12-17 05:34 UTC)

* The source-pinned `s1-double-team-priority/cumulative_gate.sh` is now live
  in unified exec session `33743`, PID `2997322`, waiting for its exact Windows
  success marker (`build/scratch/duel/s1_double_team_cumulative_gate/WINDOWS.OK`).
  It has no `build.log`, `ALL.DONE`, or `STOPPED`; no Linux verdict is claimed.
  The earlier `nohup` attempt exited without running the script, and its stale
  `watch.pid` was corrected to the verified live PID. Once Windows CI is
  terminal, write the exact marker only if it succeeded. Before doing so,
  inspect the Raggadragga serial gate PID `2905699`; if still only waiting,
  supersede that chain to avoid duplicate full builds. The final-capture fast
  gate, K batch and viewer remain live.

## 315. M1 Force fixture correction (2026-12-17 05:39 UTC)

* A read-only revisit of the stopped `m1forcesurvival/focused.log` found two
  focused failures solely on an expected `pitch Opalescence` option. The menu
  correctly offered `pitch Force of Vigor` instead: Opalescence costs white and
  cannot pay Force of Vigor's green-card alternative cost. On clean child
  `wip/duel-m1-force-survival-fixture` at `4733b4992` (pushed), both test
  fixtures now use green Wild Growth, including the expected label; source
  tree remains `de6cce9ef5ffdb8ba4394424d0e96695eb8e3256` from the
  original M1 survival branch. This is a fixture correction, not yet an M1
  play validation.
* Exact-source Windows CI `49985240837` is queued. A source/test-pinned local
  Release `mtg-test` rebuild and focused `Duel M1:*` suite were launched with
  `box_lane.sh` under `logs/duel/m1-force-fixture/gate.sh`, unified exec
  session `6881`, PID `2999196`. The gate has no result yet; the lane build
  waits behind the two active capture builds. If focused tests pass, rebase
  the M1 menu onto the current primary source before any integration claim,
  because this WIP branch descends from old base `80ae03beed`.

## 316. M1 Force current-base integration WIP (2026-12-17 05:42 UTC)

* `git merge-tree --write-tree` of primary with the corrected M1 branch showed
  one conflict, only in `EnchantedEveningDuel::DuelResponseWindows`: primary's
  beginning-of-combat Wave bit versus M1's Force AfterCast bit. On a new clean
  worktree, branch `wip/duel-m1-force-current` at `228996d8c` merges the two,
  preserving both window bits. It is pushed, with source tree
  `c479294a8e7aa536770cdc6f21ed081142cad152` and test tree
  `395835140772fb51a8d71ad54b22c8f39e350228`; exact Windows CI
  `49985680444` has started. No local build, unit, duel or landing verdict is
  claimed. The separate fixed-fixture gate on old source still supplies a
  narrow check of that test correction.
* A read-only `git merge-tree` of this M1 integration and the final capture
  branch produced a tree without conflicts. After the final capture's own
  gates pass and it lands, merge/rebase M1 onto that exact source, then run
  focused/full units, identity, route and play-changing A/B on the integrated
  M1 candidate. This avoids validating an obsolete source base for landing.

## 317. Overnight safety and live handles (2026-12-17 05:52 UTC)

* Full `python3 scripts/check_references_safe.py` completed with exit 0 across
  **205** worktrees after the current-base M1 worktree was added. Every
  untracked/modified reference is protected on origin or the autosave branch.
  The primary viewer is still PID `2748753` from the primary checkout, and
  primary source remains `4db1d4e630796ad5ed00609a1141e2969ec2e1c3`;
  pre-existing user-owned `test/ref_bench.json` and untracked text files are
  untouched.
* Frozen K16 process PID `2768539` is CPU-active with a fresh duel log and
  **328/630** extension `.wins`; no complete comparison report yet. Final
  capture fast-gate PID `2898764` is compiling near 453/521; the reanimation
  capture build PID `2776771` continues. Kalonian Windows CI `49979185061`,
  M1 fixture CI `49985240837` and M1 integration CI `49985680444` all remain
  in Release compilation at this checkpoint. The cumulative Kalonian waiter
  PID `2997322` and M1 fixture gate PID `2999196` are live without results.

## 318. Force plus final-capture integration WIP (2026-12-17 06:16 UTC)

* The corrected M1 Force branch and final S1 declaration branch have a clean
  merge. The combined worktree is `build/scratch/duel/m1_force_final_wt`, branch
  `wip/duel-m1-force-final`, merge commit `284da5211` (pushed). Exact source
  tree `763692c86f1461b9bf825a0a5c2ebe3bf7760f87`, test tree
  `32b9a38b822270cfffd60e13a5ca72ac3fcb56fd`; `git diff --check` passed.
  Windows CI `49989065382` started on this commit. This is an integration
  candidate only: its parent branches and final-capture identity, route and
  300-game audit have not yet finished. Run focused and full Linux units,
  identity, route parity and a play-changing paired A/B on this exact combined
  tree before considering the Force menu for landing.
* A fresh full `python3 scripts/check_references_safe.py` passed with exit 0
  across **206** worktrees after adding the combined worktree. Primary source
  is unchanged, and the primary viewer still serves the 105-game K8 review
  set. At 06:15 UTC, K16 extension had 339/630 completed jobs, the final
  capture Linux build had reached 501/521, and Kalonian plus both earlier M1
  Windows runs were still compiling. No new win-rate or landing verdict.

## 319. Kalonian Windows pass; redundant serial gates superseded (2026-12-17 06:34 UTC)

* Exact-source Windows CI `49979185061` completed **success** for the
  cumulative Kalonian Hydra priority tip `095ad7f5c7f3b72643c9969ae3c8b8ee0b6b0480`:
  Release build, full units, viewer line-build and reference safety all
  passed. The exact `WINDOWS.OK` marker now releases
  `s1-double-team-priority/cumulative_gate.sh` after the final-capture fast
  gate passes. It has not built on Linux yet.
* The older Raggadragga-to-Hydra serial Linux chain was still waiting, with
  no `build.log` in any of its five gate directories. PID `2905699` was
  stopped and its `SUPERSEDED` marker written; each downstream gate observed
  the parent stop and wrote `STOPPED`. These markers mean the redundant
  serial plan was replaced by the exact-tip cumulative gate, not that an
  engine test failed. Cumulative gate PID `2997322` remains live.
* The final S1 declaration candidate's Linux Release build passed at
  521/521 (`build.DONE` `rc=0`); its full unit suite is running. Identity23,
  split/in-process route parity and the 300-game audit still depend on that
  full unit result. The K16 one-sided batch remains active; do not infer a
  win-rate from its partial jobs.

## 320. Final declaration units and identity pass (2026-12-17 06:49 UTC)

* Final-capture candidate `0f462937a` passed the exact-source Linux Release
  build (521/521) and full unit suite: **4,761/4,761 test cases**, **3,735,820/
  3,735,820 assertions**, `s1_attach_target_ci_fix_fast_gate/ALL.DONE=rc=0`.
  The dependent identity gate then passed **23/23 byte-identical goldfish and
  control `.wins` files** against the frozen base. The slow final case was
  Enchanted Evening's six-game goldfish job, consistent with its prior
  8-9-minute game; the candidate completed it successfully.
* The corrected M1 Force fixture gate on the older M1 source passed its
  focused suite: **3/3 cases, 135/135 assertions**. This verifies the green
  Wild Growth pitch fixture, but does not validate the current-base or
  combined M1 branches. Their Windows runs and the combined tree's local
  checks remain pending.
* Final-capture split/in-process replay parity for seeds 21, 7 and 43 is
  queued in the small-job lane. The 300-per-arm K8 duel audit has the final
  fast-gate prerequisite but waits for the one-sided K16 batch to release
  `BOX.lock`. The cumulative Kalonian Linux gate is queued in the same
  small-job lane. No final-capture source landing verdict yet.

## 321. Combined Force Linux gate prepared (2026-12-17 06:51 UTC)

* `logs/duel/m1-force-final/gate.sh` pins the pushed combined branch
  `284da5211`, source `763692c86f1461b9bf825a0a5c2ebe3bf7760f87` and
  tests `32b9a38b822270cfffd60e13a5ca72ac3fcb56fd`. It polls exact
  Windows CI `49989065382`, records a matching success marker, then waits
  for the already queued cumulative Hydra Linux gate to finish before taking
  the two-slot build lane. It will run Linux Release, full units and the
  focused `Duel M1:*` suite. `bash -n` passed. This gate does not cover
  identity, viewer parity or the play-changing paired duel audit; those
  remain required before M1 landing.
* The gate is now live in unified exec session `93912`, PID `3036549`,
  polling the in-progress exact Windows run. Its output directory is
  `build/scratch/duel/m1_force_final_gate`; it has no terminal marker yet.

## 322. Live follow-up handles (2026-12-17 06:55 UTC)

* The one-sided K16 extension is still CPU active at **365/630** jobs, PID
  `2768539`, with B fixed K8. The yielded K watcher is cell `15851`; it
  checks the exact process/terminal markers every 30 seconds and notifies
  on completion. No complete matched-pair win-rate result yet.
* Final-capture identity is green 23/23. The route parity gate PID `2898767`
  is executing seed 21 in-process; no route verdict yet. Cumulative Hydra
  Linux gate PID `2997322` has started its Release build. Their yielded
  terminal watcher is cell `15875`. Reanimation capture gate PID `2776771`
  has passed its build and is running full Linux units. The final-capture
  300-game audit PID `2898765` waits on K's big-run lock.
* The combined Force gate PID `3036549` waits on exact Windows CI
  `49989065382` and then the Hydra Linux gate; its session is `93912`.
  Primary `src` remains `4db1d4e630796ad5ed00609a1141e2969ec2e1c3`;
  primary viewer PID `2748753` serves `/duel-replay` with HTTP 200. Full
  reference safety last passed 206/206 worktrees after the combined worktree
  was created. Only the pre-existing user-owned `test/ref_bench.json` and
  untracked text files are dirty in primary.

## 323. Ulamog attack-exile priority WIP (2026-12-17 07:07 UTC)

* Branch `wip/duel-s1-exile-top-priority` at `bce2005ed` is pushed from the
  cumulative Kalonian Hydra tip. Worktree:
  `build/scratch/duel/s1_exile_top_priority_wt`; source tree
  `21f4eda19aed0c57674ab653fb455fcd96cc01e4`, test tree
  `52ceea8a68f9cc2741e1c63cf6fc10675b70b313`. Exact Windows CI
  `49997509912` is building. The captured Ulamog attack-exile triggers now
  each open an `InlineTrigger` priority point immediately before their own
  library-exile effect; the declaration snapshot keeps a later trigger after
  its source leaves. A changed response drops the committed line and re-finds
  the declared and token attackers by card number. Goldfish's hook-null
  path retains its previous effect order. Two new tests cover individual
  resolution order with the later source removed and attacker re-finding in
  `GameEngine::CombatPhase`.
* `logs/duel/s1-exile-top-priority/gate.sh` pins that exact source and test
  tree, polls the exact Windows run, waits for the Hydra Linux parent gate to
  pass and the already queued combined Force build to release the lane, then
  builds Linux Release and runs full and focused S1 units. `bash -n` passed
  before launch. This is WIP: Windows and Linux verdicts, identity, duel
  default audit and split-route parity remain required before landing.

## 324. Gate scheduling and safety (2026-12-17 07:14 UTC)

* The Ulamog Linux gate is live in unified exec session `40091`, PID
  `3045223`, waiting on its exact Windows CI, cumulative Hydra Linux pass
  and the combined Force lane release. Neither Windows nor Linux has a
  verdict yet. The 207-worktree full reference safety scan passed with exit
  0 after the Ulamog worktree was added.
* The reanimation capture branch's Linux Release build and full units passed:
  **4,754/4,754 cases**, **3,735,593/3,735,593 assertions**. The next six
  capture-branch serial builds were still queued, with a zero-byte first
  build log. They were superseded before starting because the cumulative
  final-capture source has already passed **4,761/4,761 units** and 23/23
  identity. The first waiter was stopped; its `SUPERSEDED` and `STOPPED`
  markers propagated `STOPPED` through the descendants. Those markers record
  canceled redundant builds, not engine failures. All branches remain
  available for targeted diagnosis if the final 300-game audit finds drift.
* Seed 21 in-process route replay completed 39 frames with `rc=0`; the
  matching split replay is active. The remaining seeds 7 and 43 have not
  run on the final-capture candidate. The K16 one-sided extension is still
  running, with no complete report.

## 325. Force integration Windows fixture repair (2026-12-17 07:18 UTC)

* Current-base M1 Force CI `49985680444` failed in Windows compilation of
  `test_duel_wp10b.cpp`: two M1 test cases still declared the removed
  `duelhook::WindowSite` type. The source compiled past its own files; this
  CI did not run units. On `wip/duel-m1-force-current` the two test declarations
  now use `duelhook::PrioritySite`; commit `be377f672` is pushed. Its source
  tree remains `c479294a8e7aa536770cdc6f21ed081142cad152`, test tree
  becomes `b5e808705d5a2a459d89d2244e8818d4b10fc11c`; exact replacement
  Windows CI `49999031042` is running.
* The same two-line fix was cherry-picked onto a child of the combined
  Force/final-capture branch: `wip/duel-m1-force-final-ci-fix` at
  `dc1d0a4e3` (pushed), worktree
  `build/scratch/duel/m1_force_final_ci_fix_wt`. Its source tree is unchanged
  `763692c86f1461b9bf825a0a5c2ebe3bf7760f87`; corrected test tree is
  `503e9d85534b148a811fd105d21fe35011e220d5`. Exact Windows CI
  `49999187553` is running. The old combined CI `49989065382` was canceled
  because the same stale test type guaranteed its build failure; its Linux
  waiter was stopped before any build and marked `SUPERSEDED`/`STOPPED`.
* `logs/duel/m1-force-final-ci-fix/gate.sh` pins the corrected combined
  source/test and exact CI. After Windows success and the earlier Hydra/old
  gate terminal markers, it runs a Linux Release build, full units and focused
  M1 units. `bash -n` passed; this gate is live in unified exec session
  `62133`, PID `3052564`. The
  combined M1 source still needs identity, route and paired duel A/B before
  any landing decision.

## 326. Overnight gate checkpoint (2026-12-17 07:21 UTC)

* The isolated Force fixture correction at `4733b4992` passed exact Windows
  CI `49985240837`: Release build, unit tests, viewer line-build and reference
  safety all succeeded. Its local focused gate had already passed 3/3 cases
  and 135/135 assertions. This validates the corrected green Force pitch
  fixture on its own branch; the current-base and combined Force CI runs are
  still in progress.
* Final S1 declaration capture route seed 21 passed in-process versus split
  parity: 39/39 frames, identical result and trace, and no split `GAP` line.
  Seed 7 then passed 14/14 frames with identical result and trace and no
  split `GAP`; seed 43 follows. The final candidate's
  23/23 identity gate is green; the 300/arm K8 duel audit waits for the one-sided
  K16 extension to release the big-run lock.
* The one-sided K16 extension has reached 387/630 duel jobs, with A changing
  K8 to K16 and B fixed K8 in both arms. No full paired win-rate estimate is
  available yet. The cumulative Hydra Linux gate is building Release, and the
  Ulamog priority child is awaiting exact Windows CI and its Linux parent gate.
  The full reference-safety scan passed 208/208 worktrees with exit 0. No
  unprotected reference game was found.

## 327. Goblin Guide attack-reveal priority WIP (2026-12-17 07:38 UTC)

* Branch `wip/duel-s1-guide-priority` at `221f98cf1` is pushed from the
  Ulamog child. Worktree `build/scratch/duel/s1_guide_priority_wt`, source
  `ac3c71baf2e1aff9e3621b222e14e702c08a4f61`, test
  `aea83a7fb4f6f834985e422009f83b2ee7c6f483`; exact Windows CI
  `50002385531` is running. Each captured Goblin Guide attack-reveal trigger
  now opens an `InlineTrigger` point before revealing the defender's next
  library card. Its source remains the Guide at declaration even if that
  Guide leaves before resolution. A changed response drops the committed
  line and re-finds the declared and token attackers before later combat
  helpers. The hook-null path remains the former reveal sequence.
* Two tests cover consecutive Guide triggers with the second source removed
  between them and the GameEngine refind path after removing the first
  source. `logs/duel/s1-guide-priority/gate.sh` pins the exact Windows CI and
  source/test trees, waits for the Ulamog Linux parent, then runs Linux Release,
  full units and focused S1 units. This is WIP; Windows/Linux, identity,
  default-duel audit and split-route gates remain before landing.

## 328. Final S1 split parity complete (2026-12-17 07:46 UTC)

* `build/scratch/duel/s1_attach_target_validation/routes/ALL.DONE` is `rc=0`
  on the exact final-capture candidate `0f462937a`. Seeds 21, 7 and 43 passed
  **39/39, 14/14 and 89/89** in-process versus split frames respectively,
  with no first difference and identical result and action trace in each.
  Explicit search of the complete route tree found zero `[duel-split] GAP`
  lines. The candidate already passed exact Windows CI `49953369884`, Linux
  Release and 4,761/4,761 full units, and 23/23 goldfish/control identity.
* Its remaining landing gate is the queued 300/arm K8 duel audit and
  classification of every changed game. The audit waits for the one-sided
  K16 extension's big-run lock; no default-duel identity claim is made yet.
* After adding the Guide worktree, the full reference-safety scan passed
  **209/209** worktrees with exit 0 and no unprotected reference game.

## 329. Queued hook-null identity for priority children (2026-12-17 07:56 UTC)

* `logs/duel/s1-exile-top-priority/identity23_gate.sh` now pins Ulamog's exact
  source/test trees, the 23-job manifest and card JSON, and the shared verifier
  hash. After the Ulamog Linux gate passes, it runs the goldfish/control batch
  through a two-slot lane and requires 23/23 byte-identical `.wins` files
  against the final-capture candidate's green identity batch.
* `logs/duel/s1-guide-priority/identity23_gate.sh` uses the same fixture and
  verifier. It waits for both Guide Linux and Ulamog identity success, then
  requires Guide's 23/23 `.wins` to match Ulamog's. The comparison tool is
  `logs/duel/s1-priority-identity/verify23.py`. These gates are prepared and
  syntax-checked; no identity result is claimed yet. Default-duel and route
  checks still follow for either child before landing.

## 330. Live handles after priority identity queue (2026-12-17 07:58 UTC)

* Both identity scripts are launched and waiting on their source-pinned Linux
  parent gates: Ulamog PID `3076738`, unified exec session `75669`; Guide PID
  `3076737`, session `69258`. Their checks have not produced identity verdicts.
  Guide Linux gate PID `3065388` (session `59930`) waits exact Windows CI
  `50002385531`, then Ulamog Linux. Ulamog Linux gate PID `3045223`
  (session `40091`) waits exact Windows CI `49997509912`, then cumulative
  Hydra Linux. Both Windows jobs remain in Release build.
* Final-capture route parity is green for seeds 21/7/43, 142/142 total
  matched frames, zero split gaps. The one-sided K16 extension is at
  404/630 jobs, PID `2768539`; the final-capture 300/arm audit PID `2898765`
  waits its big-run lock. Hydra cumulative Linux gate PID `2997322` is at
  173/521 Release build steps. Combined M1 Force Linux gate PID `3052564`
  (session `62133`) waits Windows CI `49999187553` and the Hydra gate.
* Primary `src` is still `4db1d4e630796ad5ed00609a1141e2969ec2e1c3`,
  with only the pre-existing user-owned `test/ref_bench.json` and text files
  dirty. The primary viewer remains PID `2748753`. The most recent full
  reference-safety scan passed 209/209 worktrees. No worktree removal is
  underway.

## 331. Automatic changed-game trace preparation (2026-12-17 08:01 UTC)

* `logs/duel/s1-attach-target/changed_trace_gate.sh` is prepared for the
  final-capture 300/arm K8 audit. It waits for the audit's exact terminal
  marker, verifies source, manifest, card data and frozen PGO binary hashes,
  and uses `prepare_changed_trace.py` to select every game with changed
  `.wins` **or** deterministic `[duel]` row. A zero-change audit finishes
  without an extra batch.
* For moved games it serializes both frozen audit binaries under `BOX.lock`,
  writes combined duel traces with `--game-trace-dir`, and uses
  `verify_changed_trace.py` to require each traced `.wins` to reproduce the
  corresponding full audit game. The resulting traces still need manual
  taken-option classification before landing. Scripts have syntax checks;
  this stage has no verdict yet. The trace gate is live as PID `3078512`,
  unified exec session `23588`, waiting for the audit.

## 332. Combined Force exact Windows CI and early Linux gate (2026-12-17 08:35 UTC)

* `wip/duel-m1-force-final-ci-fix` at `dc1d0a4e3` passed exact Windows CI
  **49999187553**: Release build, full unit tests, viewer line-build and
  reference safety succeeded. The original Linux waiter had created its
  source-pinned `WINDOWS.OK` but was only sleeping on the Hydra gate; it had
  no `build.log` or local build. PID `3052564` was stopped before any build,
  and its output has `SUPERSEDED`/`STOPPED` markers explaining the change.
* The machine had about 23 GB available and two unused small-lane slots while
  K's full-core batch and Hydra's two-slot build ran. The source-identical
  `logs/duel/m1-force-final-ci-fix/early_gate.sh` now verifies the exact CI,
  stopped old waiter, and unchanged source/test trees, then uses those two
  slots for Linux Release, full units and focused M1 units. The new gate is
  prepared and syntax-checked; it has no Linux verdict yet.
* Guide's exact Windows CI `50002385531` has completed Release build and is
  running unit tests. Ulamog `49997509912` and current-base Force
  `49999031042` are still in Release build. The one-sided K16 extension has
  reached 436/630 jobs. No shared source landing is implied by CI success.

## 333. Guide Windows pass and early M1 build live (2026-12-17 08:36 UTC)

* Exact Guide CI **50002385531** for `221f98cf1` completed successfully:
  Windows Release, units, viewer line-build and reference safety all passed.
  Its source-pinned Linux gate has `WINDOWS.OK`, but it still waits for the
  Ulamog Linux parent, then identity and duel/route gates. Ulamog Windows
  `49997509912` and current-base Force `49999031042` remain in Release build.
* The combined Force early Linux gate is live at PID `3088043`, unified exec
  session `5031`. `build/scratch/duel/m1_force_final_ci_fix_early_gate/build.log`
  shows the two-slot lane admitted it alongside Hydra's existing two-slot
  build; memory available was about 24 GB. The old combined waiter is gone
  and marked superseded before any build. The one-sided K16 batch is at
  437/630 jobs, and Hydra's cumulative build is at 259/521. All source trees
  remain pinned; no Linux verdict is claimed yet.

## 334. Ulamog Windows pass (2026-12-17 08:46 UTC)

* Exact Ulamog CI **49997509912** for `bce2005ed` completed successfully:
  Windows Release, units, viewer line-build and reference safety all passed.
  Its Linux gate has a source-pinned `WINDOWS.OK` and waits for the cumulative
  Hydra Linux gate. Guide CI `50002385531` is also green but its Linux gate
  waits for Ulamog Linux. Their identity and duel/route gates remain pending.
* Current-base Force CI `49999031042` has completed Release build and is
  running units. The corrected combined Force CI is already green and its
  separate early Linux gate is building. K's one-sided extension is at
  448/630; Hydra cumulative Linux is at 276/521. No landing decision follows
  from these Windows passes alone.

## 335. Four exact Windows candidates green (2026-12-17 08:55 UTC)

* Current-base Force CI **49999031042** for `be377f672` has completed
  successfully: Windows Release, units, viewer line-build and reference
  safety all passed. Together with combined Force/final capture CI
  `49999187553`, Ulamog CI `49997509912`, and Guide CI `50002385531`, all
  four corrected WIP Windows runs are green. Each is exact-commit pinned.
* Hydra cumulative Linux is still compiling at 297/521. The combined Force
  early Linux gate is compiling at 17/521 in the other two small-lane slots.
  The one-sided K16 batch is at 455/630; its full paired report is pending.
  Neither S1 child nor M1 is approved for landing by Windows CI alone.

## 336. Continuation checkpoint (2026-12-17 09:13 UTC)

* All four corrected WIP Windows CI runs remain green. The final-capture
  candidate has passed its own Windows/Linux full units, 23/23 identity and
  all three in-process/split routes with 142/142 matching frames and zero
  gaps. Its 300/arm K8 audit PID `2898765` and changed-game trace gate PID
  `3078512` are queued behind the K batch. The batch remains active at
  469/630 jobs, PID `2768539`, frozen one-sided A K8 versus K16 with B K8.
* Hydra cumulative Linux gate PID `2997322` is building at 339/521; combined
  Force early Linux gate PID `3088043` is building at 110/521. Ulamog and
  Guide Linux gates and their 23-job identity gates are queued behind Hydra
  and each other. None of those Linux gates has a terminal verdict. The
  primary viewer remains on port 8080 with `/duel-replay` HTTP 200, and the
  K8 review guide links to 105 already checked replays.
* Primary shared source is unchanged at
  `4db1d4e630796ad5ed00609a1141e2969ec2e1c3`. The only primary dirty
  files remain the pre-existing user-owned `test/ref_bench.json` and untracked
  text files; no new reference is dirty. A fresh 209-worktree full reference
  scan passed with exit 0 and no unprotected reference. No worktree is being
  removed. The next gate reader must use each branch's exact `ALL.DONE` or
  `STOPPED` marker, then classify any changed duel before landing via the
  shared branch push queue.

## 337. Session checkpoint after full safety scan (2026-12-17 09:22 UTC)

* The full reference scan passed **209/209** worktrees with exit 0. Primary
  viewer HTTP `/duel-replay` remains 200, and primary `src` is unchanged.
* One-sided K16 extension is at **475/630** jobs; its strict 420-pair report
  has no terminal marker yet. The final-capture 300/arm audit and targeted
  changed-game trace gate remain queued behind it. Hydra cumulative Linux
  is building at **351/521**, combined Force early Linux at **128/521**.
  Ulamog and Guide Windows runs are green, with their Linux and identity gates
  queued in dependency order. No shared-source landing has occurred.

## 338. Targeted S1 child route parity queued (2026-12-17 09:37 UTC)

* Prior merged replays contain a Goblin Guide attack on the 1 Drop Burn seed
  `8100002`, game index 1 (`set4_child_human`, A seed `8200171`), and a
  Ceaseless Hunger attack on the Unpredictable Cyclone seed `8100020`, game
  index 19 (`set3`, A seed `8200018`). The human route takes one game index
  for both sides, so the new fixture uses the recorded **B** index to retain
  the opponent's seed/index deal; A's deal and human choices may differ.
* `logs/duel/s1-priority-route/trace_e2e_gi.py` is a copy of the earlier
  route tracer with explicit `--game-index`. The source-pinned
  `logs/duel/s1-guide-priority/targeted_route_gate.sh` waits for exact Guide
  Linux success, runs in-process and split replays for both seed pairs at K8,
  compares all decision frames/results/traces with the frozen comparator and
  rejects any `[duel-split] GAP`. It pins source, tests, card data, deck lists,
  profiles and helper hashes. The fixture must still be inspected for actual
  trigger coverage; no parity or coverage result is claimed yet.

## 339. Targeted route gate live and safety passed (2026-12-17 09:49 UTC)

* The targeted Guide/Ulamog route gate is live, PID `3111690`, unified exec
  session `38127`, waiting for Guide Linux. It has no route verdict yet.
  The game-index-aware tracer passed Python syntax check; the gate passed
  shell syntax and staged whitespace checks. The exact scripts and handoff
  were committed on primary at `ffee6cb83` and pushed to the overnight
  backup branch.
* A fresh full reference-safety scan passed **209/209** worktrees with exit
  0 and no unprotected reference. Primary `src` remains
  `4db1d4e630796ad5ed00609a1141e2969ec2e1c3`, and primary references
  are clean. The one-sided K16 extension is at **492/630** jobs; Hydra
  cumulative Linux is at **436/521** build steps and combined Force early
  Linux at **185/521**. No terminal gate changed during this continuation.

## 340. Attack-trigger coverage queued (2026-12-17 09:55 UTC)

* The Guide/Ulamog route comparison could pass without exercising either
  attack, so `logs/duel/s1-priority-route/verify_trigger_coverage.py` now
  checks each in-process and split trace for the exact B seed/game index and
  a B attack declaration containing the intended creature. Ulamog also
  requires the corresponding `exile-top 20` effect in the same round. This
  checker passed against the historical set3 fixtures (three Guide attacks
  and two Ulamog attacks per copied route), and Python and shell syntax
  checks passed. `trigger_coverage_gate.sh` waits for the source-pinned
  parity route gate before checking its actual output. No result on the new
  Guide/Ulamog candidate is claimed yet.

## 341. Coverage gate live and full safety pass (2026-12-17 10:04 UTC)

* The coverage checker and waiter were committed at `37313e0d0` and pushed
  to `backup/duel-overnight-20261217-0335`. The waiter is live as PID
  `3122807`, unified exec session `57655`, and will mark `coverage/ALL.DONE`
  or `coverage/STOPPED` after targeted route parity finishes. There is no
  actual candidate coverage verdict yet.
* The full reference-safety scan completed with exit 0 across **209/209**
  worktrees. Primary `src` is still
  `4db1d4e630796ad5ed00609a1141e2969ec2e1c3` and primary references
  are clean. The one-sided K16 extension is at **499/630** jobs, Hydra
  cumulative Linux at **469/521** Release build steps, and combined Force
  early Linux at **209/521**. None has a terminal result yet.

## 342. Combined Force identity gate prepared (2026-12-17 10:06 UTC)

* `logs/duel/m1-force-final-ci-fix/identity23_gate.sh` pins the corrected
  combined Force source/test trees, the 23-job manifest, card JSON and
  verifier. It waits for its exact Linux gate, verifies the candidate binary
  provenance, then runs 23 goldfish/control jobs through a two-slot lane and
  requires byte-identical `.wins` files against the green final-capture
  baseline. Bash syntax and all fixture hash checks passed. This identity
  stage is prepared, with no batch result yet; route and paired duel audits
  still follow before any landing decision.

## 343. Combined Force identity live and K8 split parity queued (2026-12-17 10:08 UTC)

* The source-pinned combined Force identity gate is live as PID `3132367`,
  unified exec session `79081`, waiting for its Linux gate. It has no
  identity result yet.
* The historical M1 ten-pair Anti-Lifegain in-process/split manifest has
  been cloned to `build/scratch/duel/m1_force_final_ci_fix_parity/manifest.json`
  with both sides set to K8. All 20 job names are distinct, ten request
  `split`, all deck/profile paths exist, and the fixture hash is pinned.
  `logs/duel/m1-force-final-ci-fix/parity20_gate.sh` waits for combined Force
  identity, checks exact source/test/deck/card/manifest/verifier inputs and
  binary provenance, then runs the 20 games through a two-slot lane.
  `verify_parity20.py` requires exact ten-pair `.wins`, `[duel]` fields and
  forecast lines, plus ten zero-gap split rows. Python and shell syntax
  checks passed; a preflight correctly refused the incomplete batch. This
  checks route parity only; any actual Force option taken still needs trace
  review before landing. No parity result is claimed yet.

## 344. Jorn attack priority WIP (2026-12-17 10:26 UTC)

* A child of the Guide priority branch is pushed as
  `wip/duel-s1-jorn-priority` at `7986b8546` in
  `build/scratch/duel/s1_jorn_priority_wt` (source
  `ed49828d49c2acec377cbadcff7e7d79c2fc8581`, test
  `8c2785f2af6a1c05265caac18780dd579886e011`). It opens one
  `InlineTrigger` point per captured Jorn attack before the existing
  `AttackUntapSnowFires` check, preserves the declaration source after
  source removal, and re-finds surviving attackers after a changed response.
  An integration test covers source removal, attacker refinding and the
  retained snow untap. The hook-null path remains unchanged; the test has
  not run locally yet. Exact Windows CI `50031058793` is in progress.
* `logs/duel/s1-jorn-priority/gate.sh` is prepared with exact source/test
  and Windows pins, waiting for Guide Linux before its own Release build,
  full units and focused S1 units. The current engine applies Jorn's untap
  after combat damage because it taps attackers there. A real priority
  exchange can expose that deferred timing, so this child stays WIP until
  that interaction is reviewed and corrected, as well as passing identity,
  route and default-duel checks. No landing verdict is claimed.

## 345. Jorn timing correction queued (2026-12-17 10:32 UTC)

* The first Jorn point exposed a real timing issue: a blanket post-damage
  untap would undo a snow permanent tapped by a later priority response.
  Its local waiter was stopped **before any Linux build** and marked
  `SUPERSEDED`/`STOPPED`; stale Windows run `50031058793` was canceled.
* On the same pushed WIP branch, commit `19d19513f` changes the real-duel
  path to untap snow permanents when each captured Jorn trigger resolves.
  The combat core now suppresses its legacy late attacker tap only for snow
  attackers present at that resolution and still untapped when damage is
  dealt. A later tap stays tapped; the hook-null goldfish/rollout path keeps
  its old behavior. The source tree is
  `38b9aba67eed50934b0c0f683b1d773baab3e43e`, test tree
  `93c310d277a5b6ea905d8a97a71452d2ccdba16f`.
  The integration test now checks that a snow land untaps before the
  after-attackers window, a later tap persists, and a surviving snow attacker
  stays untapped. A direct two-damage-step test checks the same attacker tap
  rule. These tests are written, not yet run locally.
* Exact replacement Windows CI `50032264805` is pending. The replacement
  source-pinned `timing_gate.sh` checks that the old waiter never built, then
  waits for exact CI and Guide Linux before building Release and running full
  and focused units. No corrected gate result or landing claim exists yet.

## 346. Jorn identity waiter and reference safety (2026-12-17 10:38 UTC)

* `logs/duel/s1-jorn-priority/identity23_gate.sh` is prepared for the
  corrected `19d19513f` source and test trees. It waits for the corrected
  Linux gate and the Guide identity baseline, then compares the same 23
  hook-null outcomes using the pinned manifest, card data and verifier.
  The script passes syntax and provenance preflight; no identity result yet.
* The full reference safety scan passed over all **210** current checkouts
  and worktrees. Every untracked or modified reference game is on origin or
  the autosave branch. The primary checkout's user-owned scratch files remain
  untouched.

## 347. Combined Force causal K8 comparison prepared (2026-12-17 10:45 UTC)

* The exact final-capture control binary at `0f462937a` has Release provenance
  for source tree `775e11b4660ee339f8a265f726a427e56879dc18`. The
  combined Force candidate differs from that source in four Force files;
  the baseline has the same deck tree and card JSON. This provides a causal
  control for the current combined Force change.
* A frozen manifest of 60 matched K8 Anti-Lifegain games is at
  `logs/duel/m1-force-final-ci-fix/ab60_manifest.json`. The source-pinned
  `ab60_gate.sh` waits for Force's K8 in-process/split parity, checks both
  Release binaries and the manifest/verifier hashes, runs both arms in the
  two-slot lane and requires all 60 `.wins` and duel rows before reporting
  paired win flips, interval and CPU ratio. The script passes shell syntax;
  the verifier passes Python compile and correctly rejects the incomplete
  candidate arm. Both arms write game traces so Force choices and individual
  win flips can be inspected after completion. The first waiter was stopped
  while still waiting so trace capture could be added before any game ran.
  This is a queued experiment, with no win-rate result yet.

## 348. Cumulative Hydra Linux gate passed (2026-12-17 10:47 UTC)

* `wip/duel-s1-double-team-priority` at `095ad7f5c` now has exact Windows
  CI and Linux `ALL.DONE=rc=0`. Its Release build and full `mtg-test` suite
  passed **4,779/4,779 cases and 3,736,162/3,736,162 assertions**, followed
  by the focused S1 checks. The source-pinned Ulamog child has entered its
  two-slot Linux Release build; Guide and corrected Jorn remain queued behind
  it. No child identity, route or landing verdict is implied by this pass.

## 349. Force chosen-action trace audit queued (2026-12-17 10:50 UTC)

* `scan_ab60.py` checks all 60 paired outcomes and both side traces in both
  Force A/B arms, then scans candidate response lines for an actually selected
  after-cast Force of Vigor and the next logged response window in the same
  turn. It prints the associated paired win flip for each choice and labels
  a two-window result only as a candidate for trace review. `scan_after.sh`
  waits for the paired batch and writes a separate terminal audit marker.
  Python and shell syntax passed; preflight rejected the unfinished batch.
  No Force selection or two-window success is claimed yet.

## 350. Attack coverage verifier corrected (2026-12-17 11:02 UTC)

* Review of the queued Guide/Ulamog coverage gate found a fixture-format
  error: the interactive `duel_s*.json` route file contains decisions and an
  opponent log, but **no merged `DECLARE_ATTACK` steps**. The old coverage
  waiter PID `3122807` was stopped before any candidate route ran and marked
  `SUPERSEDED`/`STOPPED`. Its planned verifier could not have established
  attack trigger coverage. The independent in-process/split route parity
  waiter remains live and unchanged.
* `logs/duel/s1-guide-priority/attack_probe_manifest.json` freezes three
  K8 candidate batch games: one Goblin Guide seed and two historical Ulamog
  seeds. The corrected `verify_trigger_coverage.py` reads the **merged batch
  replay** for each, requires the B seed/index deal, a real Guide attack,
  a real Ulamog attack and an exile-top-20 effect in the same round. It passed
  a three-fixture historical replay preflight. The source-pinned
  `attack_probe_gate.sh` waits for Guide Linux, runs those candidate games
  with merged trace capture and verifies coverage. No candidate result yet.
* For corrected Jorn, a separate pinned 15-game K8 Snow cohort was drawn
  from the one-sided K16 experiment's B control arm. Its batch probe waits
  for Jorn Linux and requires at least one actual Jorn attack in a merged
  candidate replay. A one-file verifier passed on historical set3 Jorn
  attacks and correctly rejected the newer set4 line with no Jorn attack.
  These batch probes establish trigger execution; the separate route parity
  checks transport consistency. Neither is claimed to prove the other.
* The obsolete `trigger_coverage_gate.sh` entrypoint now exits with a
  superseded message pointing to the batch probe. It cannot silently run
  the invalid interactive-trace assertion again.

## 351. Replacement attack probes live (2026-12-17 11:07 UTC)

* The corrected Guide/Ulamog batch coverage waiter is live as PID `3163586`,
  unified exec session `29656`; the Jorn Snow cohort waiter is live as PID
  `3163585`, session `22442`. Both passed syntax and exact source/fixture
  preflight and wait for their respective Linux gates. The historical
  Guide/Ulamog three-replay preflight found three Guide attacks and four
  Ulamog attacks, each with the exile-top-20 effect; those are fixture
  checks, not candidate results.
* The invalid interactive coverage entrypoint has been retired in a separate
  commit. K16 is still incomplete and no child landing verdict changed.

## 352. Final capture merge preflight refreshed (2026-12-17 11:15 UTC)

* A read-only `git merge-tree --write-tree` of current primary
  `feature/control-mode` with final-capture candidate `0f462937a` completed
  without conflicts. The proposed tree's `src`, `test` and `decks` trees
  exactly match that validated candidate (`775e11b4...`, `1fe9c7fb...`,
  `01c14fa5...`), and `git diff --check` passed. The candidate's 300/arm
  default-duel audit and changed-game trace review still wait behind K16;
  this merge preflight alone is not a landing verdict.

## 353. Post-probe reference safety pass (2026-12-17 11:17 UTC)

* The required full `python3 scripts/check_references_safe.py` scan completed
  with exit 0 over **210** checkouts/worktrees after the new attack-probe
  scripts were committed. Every untracked or modified reference game is on
  origin or on the autosave branch. Primary `references/` is clean; the
  user-owned scratch files remain untouched. K16 is still running and no
  source landing has occurred.

## 354. K8/K16/K32 choice-pattern audit (2026-12-17 11:26 UTC)

* Re-reading the completed 100-state `kprobe/report2.final.csv`, K8 and K16
  choose the same root in **86** states. Of the 14 changes from K8 to K16,
  K16 matches K32 in **10**; in **1** state K8 matched K32 and K16 moved
  away; in **3** all three choices differ. Another **17** states have K8 and
  K16 agreeing with each other but differing from K32. Thus K16 moves toward
  the K32 choice more often than away, but there is no strict per-state
  convergence; K32 is a sample-size comparator, not a correctness oracle.
  The one-sided K16 game batch still lacks its full matched-pair outcome.

## 355. Full K8 replay-note audit (2026-12-17 12:04 UTC)

* Re-running `check_replay` over all 105 set4 merged traces found **zero
  errors** and the same 929 nonfatal notes: 888 card-count, 24 unnamed-hand,
  and 17 live-zone overlap notes. Of the card-count notes, 873 are deficits
  and 15 are surpluses. The largest deficits occur in three Landfall games
  (17, 17, and 14 cards) and one Elementals game (11 cards). In each case the
  missing B permanents are all present in B's graveyard at the next owner
  `SYNC` (17/17, 17/17, 14/14, and 11/11). The review guide now names these
  examples precisely; this audit does not classify every other note.
* Of 565 owner `SYNC` snapshots, the ten with a card-count note are each one
  card short and occur only in Burn/Giants variants with staged exile. The
  guide's 555/565 conservation claim remains correct. This is a replay
  accounting observation, not a complete game-rules proof.

## 356. Force build, Jorn Windows CI, and scratch retention (2026-12-17 12:27 UTC)

* Corrected Jorn at `19d19513f` completed exact Windows CI `50032264805`
  successfully. Its Linux timing gate still waits for Guide's Linux gate;
  no local Jorn unit or route verdict exists yet.
* Combined Force at `dc1d0a4e3` passed the exact Linux Release build
  (`build.DONE=rc=0`) and entered its full unit suite. Ulamog remained in
  its exact Linux Release build. Neither branch had its full local gate yet.
* With the workspace's host filesystem reporting little free space, the
  obsolete `s1_attach_target_wt`, `s1_utvara_capture_wt`, and
  `s1_attack_tokens_capture_wt` worktrees were each confirmed clean and
  removed through `safe_worktree_remove.sh`, including its per-worktree
  reference safety check. The remaining worktrees were left in place because
  those removals did not materially alter the reported host free space.
  Historical copies in `build/scratch/duel/viewer_proc/bin` were archived
  to `viewer_proc/bin.tar.gz` (72 files, SHA-256
  `2cd4d4f82306bbef05edf4f69f0cbbb58df20c647242ae8486c97147619c94cf`);
  the archive passed gzip and member-count checks before the originals were
  removed. No live process or current gate script used those copies.

## 357. Combined Force exact Linux and identity gates passed (2026-12-17 12:47 UTC)

* Combined Force at `dc1d0a4e3` completed its exact Linux gate with
  `ALL.DONE=rc=0`: **4,764/4,764** full cases and **3,735,955/3,735,955**
  assertions, plus **4/4** focused M1 cases and **190/190** focused
  assertions. The 23-game hook-null goldfish/control identity check then
  passed **23/23 exact `.wins`** outcomes against the final-capture baseline.
* Its pinned K8 in-process/split-route parity batch is running from that
  Release binary. The 60-pair Force A/B with traces and chosen-action audit
  remain queued behind parity. No Force performance or landing verdict yet.
* The one-sided K16 extension had 605/630 outcomes written at this checkpoint
  (310/315 K8 control, 295/315 K16). These are completion counts only; a
  win-rate estimate from the partial batch would be biased by game duration.

## 358. Corrected Jorn viewer-route parity queued (2026-12-17 12:53 UTC)

* `logs/duel/s1-jorn-priority/targeted_route_gate.sh` pins corrected Jorn
  `19d19513f` (source `38b9aba6...`, tests `93c310d2...`), the Snow and
  Enchanted Evening deck/profile bytes, card data, trace driver and route
  comparer. It waits for the Jorn Linux and 23-game identity gates, then runs
  one K8 Snow seed through in-process and split viewer routes and requires
  exact route parity and no split GAP. The historical set3 merged replay for
  that seed had one real Jorn attack in round 5; the fixture verifier passed.
* The route waiter is live as PID `3208803`. This is transport evidence only:
  the separate 15-game candidate batch attack probe must still demonstrate
  that Jorn's attack trigger actually executes in a merged replay. The
  interactive viewer route cannot itself prove that from its decision log.
