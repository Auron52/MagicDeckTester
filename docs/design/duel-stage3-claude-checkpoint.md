# 1v1 small set, stage 3: Claude session checkpoint (from 2026-12-23 ~11:45 UTC)

Short, current-state checkpoint for the Claude session that took over from Codex checkpoint #16 in
[duel-claude-handoff.md](duel-claude-handoff.md) (read that section first for the full history; stage
definitions are in [duel-small-set-stages.md](duel-small-set-stages.md), gaps in
[duel-small-set-cross-audit.md](duel-small-set-cross-audit.md)).

## Source line (linear, nothing landed on `feature/control-mode` past c40293560 yet)

`c0d2ff679` (integrated stage-3 tip: every earlier duel branch) -> viewer diagnostics -> `c29c93dd9` (Terastodon
pre-enumeration skip) -> Call/Terastodon trigger-time work -> **`wip/duel-call-watcher` `3ab32ec33`** = current
final-source candidate. Superseded heads whose content is already in it (patch-equivalent or ancestor):
`wip/duel-vial-image-faces` c66a91a5f, `duel-vial-image-active` 3418e53bf, `duel-int-stage3-linear` bc8a03d7b, f7be65aa0.

## Gates and runs

| What | Where / PID | Marker |
|---|---|---|
| Exact-head Linux gate of 3ab32ec33 (build, focused Terastodon/Call/Ghalta/Q9, full units) | `build/scratch/duel/call_watcher_3ab/gate.sh` PID 2213168, worktree `build/scratch/duel/call_watcher_wt` | `call_watcher_3ab/ALL.DONE` |
| Windows CI of 3ab32ec33 | run 51319852890 | `gh run view` |
| Terastodon cap 8/4/6/3/2 matched trial (frozen 500583301; selector text-identical to the line) | `build/scratch/duel/tera_small_500/` PIDs 1924409, 1932678, 2098423 | `*.DONE`, `width_comparison.md`, `lower_comparison.md` |
| WP-A pooled A/B (big lane, 8 threads) | PID 2019984, `build/scratch/duel/review-set1/wpa/ab` | `batch.DONE` (535 jobs) |
| Chain Lightning passive {R}{R} copy (stage-2 gap) | Claude subagent in `build/scratch/duel/chain_response_wt`, branch `wip/duel-chain-response` (from 3ab32ec33) | agent report / `logs/chain-copy-handoff.md` |
| Viewer non-EE E2E diagnostic | `build/scratch/duel/viewer-five/f_only.sh` PID 2118707 | `f_only.DONE` |
| Horizon fcost probe | `build/scratch/duel/horizon/fcost.sh` | `fcost.DONE` |

Retired by Claude 11:50 UTC (agent-started gates on superseded heads; `SUPERSEDED.claude` written in each dir):
`vial/image_faces`, `vial/image_active`, `vial/image_resp`, `dpe/followup_units`, `call_postput_f7`.
Horizon leaf-cost probe `horizon/cost.DONE` rc=1: 0 games, the depth-0 manifest conflicts with the deck's enabled
`value_play` (needs ignore-play-profile). Research probe, not on the stage-3 path; rerun with that fixed when the lane
is free.

## Remaining stage-3 work, in order

1. 3ab gate + CI green.
2. Chain Lightning copy lands on top (agent); then Image copy faces for Ghalta, Terastodon and Opalescence-animated EE
   enchantments (same worktree, incremental build).
3. Terastodon cap: read the trial, bring numbers to the USER (default 8 stays until the USER picks).
4. Final exact-head gate on the combined head -> `stage3_current/build_final_pgo.sh` (big lane, after WP-A) ->
   `run_final_tip.sh` 200-game census -> `scripts/verify_duel_small_set_census.py` + per-interaction reading.
5. Claude-play duel sweep, 20 cells (`stage3_current/codex_play_matrix.json`), Claude agents.
6. Land on `feature/control-mode` via push queue (`MDT_SHARED_BRANCH=feature/control-mode`), viewer E2E on the
   integrated binary, restart viewer from the primary checkout (reference scan first), curated review links.

Open USER questions: none waiting on input right now (Q2-Q6, Q9-Q15 answered; WP-A and Terastodon cap pending data).

## Update 12:15 UTC (pre-compaction)

* Viewer non-EE E2E `viewer-five/f_only.DONE` rc=0 (Merfolk vs Midrange Burn through the real routes, 18 frames); rerun
  on the final integrated binary before stage 4.
* Claude-play duel sweep helper: `build/scratch/duel/claude_play/duel_session.py` (start/pick/show/picks/stop) keeps one
  `--interactive` child per game; depth 0 for the human side; decks are `.cod`. Tested on `int/bin/mtg.int`.
* Chain Lightning subagent (Opus): code written in `chain_response_wt`, its build queued in the lane; it resumes on the
  build notification (fix compile errors, focused tests, full suite, push `wip/duel-chain-response`). Next in the same
  worktree: Image copy faces (Ghalta, Terastodon, Opalescence-animated EE enchantments).
* Hold-Remand (USER-ruled): options exist (Remand response, end-step instant draws in `OpponentResponses.cpp`); open item
  is whether Cyclone's own-turn search VALUES the hold -- check with a targeted scenario.
* USER question surfaced: `MTG_DUEL_LIFE_TIE` default (TIE vs OFF 51/100 each, 0 pp, CI [-5.57,+5.57], 4/4 flips, CPU
  0.97x); recommended ON; stays OFF until the USER answers.
* Waiter: `logs/duel/claude-watch.sh 6600` (re-arm after each wake); session cron 1b2d44cc (2-hourly :07); CI watch of
  run 51319852890 (3ab32ec33 Windows).

## Update 2026-12-23 13:55 UTC

* 3ab32ec33: Windows CI run 51319852890 GREEN; local gate build.DONE rc=0 (focus/units running in lane).
* Terastodon cap trial `tera_small_500`: build.DONE rc=0 (head 500583301); gate_replay.sh continues (focus8/4, units, replay8/4).
* Claude-play sweep LAUNCHED 13:55 UTC: 5 Opus agents (one per pilot deck, 4 cells each from
  `stage3_current/codex_play_matrix.json`), brief `build/scratch/duel/claude_play/BRIEF.md`, frozen binary
  `build/scratch/duel/claude_play/bin/mtg.3ab` (+ `cards.3ab.json`, commit 3ab32ec33). Reports land in
  `logs/duel/claude-play-sweep/<pilot>.md`. Runs OUTSIDE the lane: each agent holds one interactive
  single-game child that idles on stdin between picks; at most 5 children, opponent searches bursty
  (<= ~5 cores intermittent, measured box headroom ~10 cores beside WP-A + lane).
* Chain Lightning agent: build still queued in the lane behind 3ab build + horizon fcost; resumes itself.
