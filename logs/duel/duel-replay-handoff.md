# Duel replay viewer: handoff (first agent, 2026-12-09 ~23:20 UTC, parent session 9343bb0f)

Worktree `.claude/worktrees/duel-replay`, branch `wip/duel-replay` (pushed). Base = cand11 integration tip `6b3f7afb3`
(local branch wip/duel-cand11, not yet on origin) + the two duel-handoff doc commits replayed on top. When cand11
ff-lands on `feature/control-mode`, `git rebase origin/feature/control-mode` (never merge); the doc commits should drop
out or replay cleanly.

## USER messages (VERBATIM)

* 2026-12-09: "Another thing I think is necessary before I play games against the engine is a replay viewer that shows
  one card played at a time for 1v1. I would like to evaluate the play of each player before I play against them as we
  need that feedback first."
* 2026-12-09 (addition): "The speed should be configurable in case it runs too slowly of course."

Also from the brief (parent rulings): feedback is USER work under `references/` (commit-only, never delete/rewrite);
viewer runs only from the primary checkout (refsafe gate, never bypass); engine change must be LOGGING ONLY with an
identity proof (same digests trace on vs off vs pre-change binary, ~20+ duels, several decks); pre-generate ~2 duels per
opponent deck (one EE win, one EE loss), Breaching excluded, ONE pooled batch, traces on the build volume; do NOT push
feature/control-mode (parent lands it); never phase-1-2-deck-analyzer; CI watch with `--interval 60` after pushing
src/ or tools/play/; worktree builds via `box_lane.sh --slots 2`; big batches under
`flock build/scratch/control-mode/BOX.lock`; no timeouts; 250K handoff rule.

## Done (commits on wip/duel-replay)

* `df86f90d6` WIP: engine recorder + viewer + routes + picker + checker.
* `bca03333b` TURN snapshot taken before the active view is set; server route check; README + duel-references s.10.

What exists:
* **Engine (log only)** `src/core/GameLogger.{h,cpp}`: observer (`SetObserver`, called after every pushed action via
  `PushAction`, at StartPhase and CommitPhase; `LastActionJson()`, `ToJsonString(indent)`; action serialisation moved
  into friend `GameLoggerJson::ActionJson`; `WriteToFile` = `ToJsonString(2)`, same bytes). `src/duel/DuelRunner.cpp`:
  `ReplayRec` (after `t_resp`), `Trace()` (formats, fputs to stderr unchanged, appends to the pending "why"),
  `RespFlush` RAII in CombatResponse / AnnihilatorHook / CycleResponse / EndStepResponse, `BlockHook` wrapper around
  `BlockHookImpl` (DECLARE_ATTACK + BLOCK steps), `Side::idx`, wiring in RunDuel (rec created iff trace_dir set; TURN,
  END_TURN, SYNC, MULLIGAN/KEEP, GAME_OVER steps; writes `<job>_gi<gi>_duel.json`, format `duel-replay-1`, header with
  seeds/gameIndex/onPlay/digests/result). [duel-block], [duel-dev], FoV pitch, end-of-turn crack/gifts, extra-turn
  lines now go through Trace (crack/gift lines also become END_STEP_ACTION steps via `PromoteWhy`). The end-of-turn
  [duel-turn]/[duel-msg]/[duel-resp] dumps stay plain fprintf (resp lines become steps via FlushResp instead).
* **Server** `tools/play/duel_replay.js` (routes `/duel-replay`, `/api/duel-replays`, `/api/duel-replay?file=`,
  `/api/duel-replay-feedback` GET/POST, `/api/duel-replay-generate` POST/GET), wired in `tools/play/server.js`
  (`duelReplay` created before the http server, first route check; exported). Replay root
  `<ROOT>/build/scratch/duel/replays/<set>/index.json` (MDT_DUEL_REPLAY_DIR overrides). Feedback append-only at
  `references/duel/review/replay_feedback/vs-<Opp slug>/<job>_gi<n>.json` + `refsafe.protect`.
* **Page** `tools/replay/duel.html`: picker, B top / A bottom, hide-opponent-hand, ←/→, Space auto-play, speed select
  (5 s / 3 s / 1.8 s / 1 s / 0.5 s / 0.15 s, localStorage `mdt.duelReplay.v1`), stop-at-A / stop-at-B, next turn (N),
  next decision of A/B (a/b, Shift = previous), timeline, why panel, verdict buttons (keys 1-4) + note + overall note,
  on-demand generate box.
* **Scripts/tests**: `scripts/duel_replay.py pick|index`; `test/duel_replay_check.py <trace dir>` and `--syntax`
  (syntax passes); `test/duel_replay_server_check.js` (PASSES: page, list, fetch, traversal refusal, append-only
  feedback, protect, bad verdict refused, unreadable file never overwritten).
* **Docs**: `tools/replay/README.md` "Duel replays" section; `docs/design/duel-references.md` section 10.
* **Set1 picked**: `build/scratch/duel/replays/set1/manifest.json` + `picks.json` (42 duels, 21 opponent decks, one
  base9/cand10 win + one loss each, ~12 CPU-min at the old engine).

## Running

* Worktree Release build, 2-slot lane: PID **2795565** (wrapper; `box_lane.sh --slots 2 -- env -C <wt> ./build.sh`),
  log `build/scratch/duel/replays/build1.log`, marker `build/scratch/duel/replays/build1.DONE` ("exit N"). Full build
  (fresh dir), was at 11/516 at handoff: expect hours. Output binary: `build/wt/duel-replay/Release/mtg`.
  NOTE: the TURN-snapshot edit (bca03333b) landed after the build started; re-run `./build.sh` in the lane after
  build1.DONE (incremental) so the binary matches HEAD.
* Background waiters of this agent (die with it; not needed): CI watch on wip/duel-replay, build monitors.

## Remaining, in order

1. After build1.DONE: check `exit 0` and grep errors (none expected; nothing compiled yet past AIEngine). Re-run the
   build (incremental) to pick up bca03333b. `mkdir -p build/scratch/duel/replays/bin && cp build/wt/duel-replay/Release/mtg build/scratch/duel/replays/bin/mtg`.
2. SMOKE one duel first (lane, 1 slot): a one-job manifest from set1 (e.g. B9__cyclone__e125_g02, has FoV/Wave) with
   `--game-trace-dir`; then `python3 test/duel_replay_check.py <dir>`. Expect to tune the checker: check 1 (logger
   steps == per-side actions, exact) and ATTACK oppLife must hold; checks 3/4 (conservation, moves) are "notes" --
   look at them, fix real recorder bugs, tighten what holds. Verify the why lines attach sensibly and SYNC/TURN boards.
3. Run `build/scratch/duel/replays/run_set1.sh` (written, not run): three 2-slot lane batches over the 42 duels:
   R = new bin + trace + log (THE replays, `set1/trace`), N = new bin plain, O = cand11 bin
   (`build/scratch/duel/cand11/bin/mtg`, built from 6b3f7afb3 = this branch's src base) plain. Marker `set1.DONE`.
   Identity proof = per-job `[duel]` a_digest/b_digest/winner/round equal across R, N, O (from R.err/N.err/O.err)
   and identical .wins. Report the numbers (n duels, n decks, 0 differences). If cand11 lands with more src commits,
   the O binary must be rebuilt from the new base (or compare against the landed feature/control-mode build).
4. `python3 scripts/duel_replay.py index build/scratch/duel/replays/set1 --commit <HEAD sha> --binary <path>`;
   `python3 test/duel_replay_check.py build/scratch/duel/replays/set1/trace` on all; `node test/duel_replay_server_check.js build/scratch/duel/replays/set1/trace`.
5. Fill the numbers into duel-references.md s.10 (identity, set1 contents: which decks got an EE win/loss under the
   new engine), commit, rebase onto origin/feature/control-mode if cand11 has landed, push wip/duel-replay, CI watch
   (`gh run watch <id> --interval 60 --exit-status` in background) and report the Windows result.
6. Tell the parent: viewer route `/duel-replay` on the primary checkout's server after landing; replays must exist
   under the PRIMARY's `build/scratch/duel/replays/` (they do: set1 is generated there; build/ is the shared volume).

## Design decisions (surface to the user; defaults taken)

* Engine-side merged log (not a merge of per-side JSONs): per-side logs lack responses, blocks, per-action boards.
* Snapshot at the event (a cast shows lands tapped, spell not yet resolved; resolution shows on the next step) plus
  TURN / END_TURN / SYNC steps.
* During X's turn the defender's battlefield/life = X's projection (live); its hand/graveyard/exile/library = its own
  state, updated at SYNC (so a Force of Vigor leaves the hand at SYNC) -- documented in the README.
* "Why" needs `"log": true` in the duel block (lines are only built with log on); the set and on-demand jobs set it.
  Own-turn search candidates/scores are NOT shown (TurnSolver reports none; follow-up instrumentation).
* Verdicts: good / misplay / rules-bug / unsure + free note; append-only file per duel.
* Pre-generated set picked from base9/cand10 results (median round, cheapest), so the EE win/loss label may differ
  under cand11.

## Findings for the parent

* `ForeignSig` in DuelRunner.cpp passes `std::optional<int>` (m_power/m_toughness) to `snprintf("%d")` (gcc -Wformat
  warning in cand11's build log): undefined behaviour. It only feeds the `skippable` cost instrumentation, but it should
  be fixed (`p.card.m_power.value_or(0)`).
* A fresh worktree build on 2 lane slots is ~hours (516 objects); reusing a build dir is the bottleneck for small
  logging changes.
