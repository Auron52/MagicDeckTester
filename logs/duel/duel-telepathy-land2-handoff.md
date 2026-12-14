# duel-telepathy-land2 handoff (2026-12-14 ~01:30 UTC; Claude landing agent -> Codex, on the USER's request)

Self-contained. Repo `/workspaces/MagicDeckTester` (primary checkout, branch feature/control-mode). Read its `CLAUDE.md`
first (no `timeout`; no `cd X && ...`; no `rm` on variable paths; no `pgrep -f`/`pkill -f`; never edit a running shell
script in place; detached work via `setsid -f bash script.sh </dev/null >log 2>&1`; wait on a PID with `kill -0` or on a
DONE marker; never push feature/control-mode or phase-1-2-deck-analyzer yourself -- the parent session lands).

## Goal
Make the Telepathy work land-ready on feature/control-mode: rebased onto origin/feature/control-mode (tip e6ef20b6d),
rebuilt, re-gated at the new default K = 4, pushed as branch **wip/duel-telepathy-land2** (the old wip/duel-telepathy-land
is NOT force-pushed). The parent session lands it.

* Worktree: `/workspaces/MagicDeckTester/.claude/worktrees/duel-telepathy-land`, branch **wip/duel-telepathy-land2**.
* Scratch (build volume): `S2=/workspaces/MagicDeckTester/build/scratch/duel/tpland2`.
* Reference ("set3") binary = landed control-mode code (src tree 8413c095b):
  `/workspaces/MagicDeckTester/build/scratch/duel/replays/set3/bin/mtg`.

## Done (commits on wip/duel-telepathy-land2, on top of origin/feature/control-mode e6ef20b6d)
```
aac476bf3 duel Telepathy: opponents_play_with_hands_revealed in the NC model, start_perms fixture, agreement metric (MTG_DUEL_AGREE)
a116df734 duel Telepathy fix: the other side's PROJECTION ("Telepathy (opp)") reveals the hand
3c71d5043 duel agreement metric v2 (log only, MTG_DUEL_AGREE): oracle probe, knowledge fields, extra-turn cut, report script
b1368f9cc duel Telepathy: a revealed hand is marked at every window of the turn
e12fba6d3 duel-nc.md 7.8: Telepathy agreement measurement (K = 1)
27c454a55 duel-telepathy: handoff 3
7a74f74f9 duel-nc 7.8.1: window-scorer diagnostic
2c6a77064 duel Telepathy in the split viewer process (whole revealed hand in the export, start_perms over the wire)
72b945a60 duel-telepathy-land: handoff (previous landing agent)
817f88a28 duel Telepathy split: the forecaster's own Telepathy reveals the exporter's hand before the exporter sees it (reveal_hand)  <- NEW, this agent
(+ this handoff commit)
```
* Rebase: the old branch's 5fe64189e (Silvergill triggered-draw DRAW log) and 7050acb1f (its smoke GT) dropped as already
  applied (control-mode has them as 521d2a8ed / e859c2ff0). Conflicts in `src/duel/DuelRunner.h` and
  `src/runner/BatchRunner.cpp` resolved keeping BOTH sides: control-mode's `kDefaultNcK = 4` defaults for
  `nc_k`/`a_nc_k`/`b_nc_k`/`fov_window_k`/`a_fov_k`/`b_fov_k`, plus the branch's `start_perms` /
  `a_start_perms`/`b_start_perms`. No other conflicts (duel-nc.md auto-merged).

## The diverging pair (diagnosed and fixed in 817f88a28)
* **Symptom:** gate 4 (split viewer process == in-process) on the first rebased binary (72b945a60 content):
  3/4 identical at K = 4; `PAR__merfolk__e001_g02` differed (same outcome, win turn 6, different digest), 0 gaps.
* **Diagnosis** (`$S2/d1`, manifest `$S2/m/diag1.json`): K = 1 inproc == split; K = 2 inproc != split; the same pair
  WITHOUT Telepathy at K = 4: inproc == split. In every Telepathy PAR pair the FIRST `[duel-dev]` forecast line differed
  between inproc and split, at K = 1 too (where it did not change play; K > 1 makes the decision read more forecasts).
* **Root cause:** in-process, `MakeForecast` projects the forecaster's current board (`xv`) into Y's state and THEN
  determinises, so X's Telepathy keeps Y's whole hand. In the split, Y's export decided `HandRevealed` on Y's OWN state,
  which holds X's board as of Y's last turn -- before Y's first turn, none of it -- so Y's hand crossed as a sample.
* **Fix (817f88a28):** the forecast's export request carries `reveal_hand = ViewRevealsHand(xv)` (remote `"export"` call
  and the emulating peer, `src/duel/DuelSplit.inc`); `wire::ExportOf(..., reveal_hand)` exports the whole hand when asked
  (or when its own state reveals it) and flags it (`ExportSeat::hand_revealed`, on the wire only when true);
  `proc::ImportScratch` keeps a flagged whole hand out of its Determinise when its imported battlefield does not show the
  revealer. New helper `duel::ViewRevealsHand(const PublicView&)` (DuelChannel). New unit test in
  `test/unit/test_duel_proc.cpp` ("a hand revealed by the requester's board crosses the split whole before the exporter
  sees it"). No Telepathy in play: nothing changes (none of this runs in-process).

## Gates (landing criteria) and status
Binaries: `$S2/bin/mtg` = 72b945a60 (pre-fix), `$S2/bin2/mtg` = 817f88a28 content (built from the working tree just
before that commit; `$S2/bin2/HEAD.txt` shows 72b945a60 + the then-uncommitted src files = exactly 817f88a28).
Cards: ours `$S2/cards_wt.json` (worktree cards.json, adds Telepathy), set3 `$S2/cards_cm.json`
(origin/feature/control-mode cards.json). Manifests `$S2/m/`: `x.json` = 23 identity (goldfish/control, `ID__`) + 21 duel
smoke (`ON__`, no nc_k keys -> default K = 4, nc_known on) + 4 Telepathy PAR pairs (`PAR__*__inproc` / `__split`);
`y.json` = ID + ON only; `agree.json` = 18 TP (both sides start with Telepathy) + 18 NO twins.

| # | gate | status |
|---|---|---|
| 1 | units | **PASS** on bin2: 4693/4693 (`$S2/units2.log`); bin: 4692/4692 (`$S2/units.log`) |
| 2 | identity 23/23 byte-identical vs set3 bin | **PASS on pre-fix bin** (`$S2/x` vs `$S2/y`: 23/23). bin2 re-run RUNNING (`$S2/x2`) |
| 3 | 21 duel smokes at K = 4 byte-identical vs set3 bin | **PASS on pre-fix bin** (21/21). bin2 re-run RUNNING (`$S2/x2`) |
| 4 | split == inproc, 4 Telepathy PAR pairs at K = 4, 0 gaps | pre-fix bin: 3/4 (the pair above), 0 gaps. bin2 re-run RUNNING (`$S2/x2`) |
| 5 | agreement at K = 4 (MTG_DUEL_AGREE=1, traced) | QUEUED after x2 (`$S2/ag`) |

**Running now: `$S2/chain2.sh`, PID 260803 (setsid, detached; read it, do not edit it).** Steps (log `$S2/chain2.log`):
build2 (done) -> units2 (done) -> wait for y (done) -> **x2** (`$S2/x2/`, marker `$S2/x2/DONE`; mtg PID 283249 under lane
job 280744; started 2026-12-14 ~00:07 UTC; ~2.3 h at 2 threads) -> **ag** (`$S2/ag/`, trace `$S2/ag/tr`, marker
`$S2/ag/DONE`; the K = 1 run of the same manifest took ~5.75 h at 2 threads, one giants NO duel alone 3.8 h; K = 4 can
be several times that) -> `$S2/chain2.DONE` (or `$S2/chain2.STOPPED` on a build failure). Every step runs through
`scripts/box_lane.sh --slots 2 --cap-gb 3` (2 threads, RSS cap 6 GB); the lane is shared and often queued.
Wait: `while kill -0 260803 2>/dev/null; do sleep 60; done` (run_in_background), or on the DONE markers.

**Read the results:**
* `python3 $S2/compare.py` -- identity and smoke (x2 vs y), split vs in-process (x2 PAR pairs), split gap lines (each
  `[duel-split] ... gaps=N` must be gaps=0; the script counts every such line, so "4 lines" with gaps=0 is a pass),
  AGREE=0 PAR inproc vs AGREE=1 TP twins (log-only check), and a `[duel-dev]` forecast-line comparison per PAR pair
  (must be identical=True after the fix).
* Agreement: `python3 /workspaces/MagicDeckTester/.claude/worktrees/duel-telepathy-land/scripts/duel_agree_report.py TP=$S2/ag/batch.err@$S2/ag/tr NO=$S2/ag/batch.err@$S2/ag/tr`
  (arms are selected by job prefix TP__ / NO__). K = 1 numbers to report beside it (prior landing run, binary
  7c59801f2 src): TP model seq 160/210 (76.2%), hand fully known 156/173 (90.2%); NO 12/234. (duel-nc.md 7.8.1's
  agreeT3 table: TP 163/214 76%, 157/174 90%; NO 11/216.)
* **What K = 4 does to the metric (say this in the report and doc):** the draw-step probe (`AgreeProbe`,
  src/duel/DuelRunner.cpp) plays X's rest of turn on a pooled scratch thread where `nck::t_k` is its default 1 and no
  K forecasts are installed, while X's REAL turn decides with K = 4 joint samples (`nck::t_k` is set only on X's own
  thread, DuelRunner.cpp ~4547). So at K = 4 the probe (model AND oracle) is a K = 1 engine: `oseq` (oracle == real) is
  no longer ~100% by construction -- it now also measures K = 4 vs K = 1 -- and `seq` (model == real) mixes information
  with that. **`mo` (model == oracle, both K = 1 copies) is still the information gap alone** and is the number to
  compare with the K = 1 run. Report seq, oseq and mo. Whether to make the probe run at X's K is a design question for
  the parent (not taken here).

## Remaining, in order
1. When `$S2/x2/DONE` exists: `python3 $S2/compare.py`. Must hold: identity 23/23, smoke 21/21 (x2 vs y), split vs
   inproc 4/4 with gaps=0 and forecast lines identical. If the PAR pair still differs, diff the `[duel-dev]` lines of
   the pair in `$S2/x2/batch.err` (inproc vs split) and find the next input the scratch import lacks.
2. When `$S2/ag/DONE` exists: run the agreement report (above); confirm the PAR-inproc vs TP twin check in compare.py.
3. Update `docs/design/duel-nc.md` 7.8 (in the worktree) with: the landing gates and numbers (units 4693/4693; identity;
   smoke at K = 4 vs set3 bin; split parity incl. the reveal_hand fix and its root cause); the K = 4 agreement numbers
   next to the K = 1 ones, with the probe-K caveat above. Commit (message ends with
   "Co-Authored-By: ..." per the repo's attribution rule), push `wip/duel-telepathy-land2`
   (`git -C <wt> push origin wip/duel-telepathy-land2`; wip/* branches may be pushed freely).
4. Report to the parent: branch tip, commit list (above + doc commit), each gate's numbers, agreement numbers, CPU used
   (from the batch.out `cpu=` fields), anything odd.

## Measurements so far
* x (pre-fix bin, 52 jobs, 157 games): rc=0, finished 18:52 UTC 12-13. y (set3 bin): rc=0. d1 diagnostic: K1 pair
  identical, K2 pair differs, NO-Telepathy K4 pair identical; DK2 split 277 s CPU vs inproc 316 s; K = 2 inproc chose a
  different T1 than K = 1 (life 20 vs 17 after EE's T1).
* Old gates (previous landing agent, old base, K = 1) all passed: identity 23/23; smoke K=1 off/on 21/21; AGREE 0 vs 1
  18/18; split == inproc 4/4 (their forecast lines were NOT compared; the reveal_hand bug was latent there).

## Odd / notes
* The lane (4 slots) was congested all day (other agents' builds and viewer e2e runs); each step queued 0.5-2 h.
* Never touch `references/` or replay_feedback. Stashes are repo-wide: never `git stash drop` by index.
* `compare.py`'s "split gap lines" counts the `[duel-split] gaps=` summary lines; read the gaps= values.

## USER rulings (verbatim, as given to this agent)
* "Q6: I assume this is correct, since the two have different information? They cannot fully simulate the same lines as a result, though they should match when all information is known. A good test could be for both players start with a copy of Telepahthy out. (which makes the opponents hand be visible) In that case, they should have close to the same information. (except for topdecks after casting cards like ponder."
* "Also note that what we see from discard or other things that reveal the opponents hand should be remembered and not resampled."
* "Yes, we shouldn't read the opponent's hand. We should, however, know how many cards they have and do some rollouts under uncertainty."
* "We do need the duel-viewer to act the same as normal play."
* "Delete, don't lever."
* On K / per-sample budget: "The last item should not be a question yet."
* K = 4 interim default (USER 2026-12-13, from duel-nc.md 7.7): "I'm not entirely sure what samples per decision means here, but if it means the number of unknown card samples we take it has to be higher than 1. It's not clear to me whether even 4 is enough, but it would be much closer. We may need something higher like 8, but this is something we need to spend time testing and determining based on results and I'll also provide my own feedback on once I'm looking at games. I don't want to see a lot of bad decisions caused by not sampling enough."
* The brief's rules: build/run only through the lane, at most 2 slots / 2 threads, RSS cap <= 6 GB, check `free -g`; do
  NOT take BOX.lock (a 24-thread A/B holds it); push only wip/*; the parent lands.
