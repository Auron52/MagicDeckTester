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

## Update 2026-12-23 16:10 UTC

* Claude-play sweep DONE (11W/8L/1 hang): `docs/design/duel-claude-play-sweep-triage.md`. Fix agents on
  `wip/duel-sweep-s1..s4` (worktrees `.claude/worktrees/duel-sweep-s{1..4}`, brief
  `build/scratch/duel/claude_play/FIX_BRIEF.md`); s3 handed off at 351K (`logs/duel/s3-handoff.md`, WIP 10610664a) and
  a fresh s3 agent continues. WP-S5 (identity folds) not yet dispatched.
* 3ab gate: build + focus rc=0; units queued. Tera trial: build + focus8 rc=0; focus4/units/replays continue.
* Horizon fcost probe DONE rc=0 (18 games, n=2 per side/matchup, small): develop_turns 5-6 (HFd) vs 3 (HF3) paired
  CPU/round 0.60x-1.53x, mostly 0.94-1.43x. Readout `build/scratch/duel/horizon/fcost_readout.md`. Horizon Part 2
  (`run_hz.sh`, 312 jobs, ~10-13 h, both box locks) waits for the locks after WP-A; launch horizon agent #3 from
  `.claude/worktrees/duel-horizon/logs/duel/horizon/horizon-handoff.md` when `horizon/hz/hz.DONE` lands (its leaf
  cost probe `cost.DONE` rc=1 needs a rerun with --ignore-play-profile, step 2).
* Big-lock order: whichever is ready first after WP-A (horizon Part 2 vs final PGO build + final census) takes the box.

## Update 2026-12-23 19:55 UTC

* WP-A pooled A/B DONE (535/535, rc=0). Readout in `logs/duel/review-set1/wp-a-findings.md` section 9 and
  `logs/duel/review-set1/wpa-ab-report.txt`. M0 (model off) within noise (flips 7:11) -> delete the `=0` path at
  landing per the USER's 12-13 ruling. LH (loop hold) moves every flip toward the opponent (0:7) but Cyclone CPU 2.95x,
  10-17x on side B even on byte-identical games (likely the known no-win own-turn search cost, unproven). HX (hex tax
  order) +2.5pp Merfolk, gate check byte-identical elsewhere, CPU 1.09x. LH and HX defaults are USER questions.
* Horizon Part 2 (`run_hz.sh`) took the big box at ~18:55 after WP-A (PID 2347504, 24 threads); final PGO build + census
  queue behind it (or run when it is in a long tail).
* Chain Lightning agent stopped before its tests ran (work UNCOMMITTED in `build/scratch/duel/chain_response_wt`);
  `build/scratch/duel/chain_full.sh` (PID 2363547) waits on its focused test, then runs full mtg-test, writes
  `chain_full.DONE`. Parent then commits + pushes `wip/duel-chain-response`.

## Update 2026-12-23 22:15 UTC (pre-compaction)

* NEW BASE for the combine: `wip/duel-call-watcher` **de7092348** = 3ab32ec33 + colour-need draw sampler seeded from
  content (it was seeded from object addresses, so the full unit run tied Steam Vents/Island). Gate
  `build/scratch/duel/call_watcher_seed/` ALL.DONE rc=0, 4975/4975. Pushed; Windows CI run 51447959347 in progress.
* 18:19 box_lane.sh mv-swap on 9p killed every pre-swap lane waiter at 20:08 (ENODATA). Re-queued: 3ab units (superseded
  by the seed gate), tera `gate_replay_resume.sh` (PID 2369992; focus4 + units rc=0, replay8 running, then replay4 ->
  replay6.sh -> width/lower comparisons). Agents told to re-queue.
* Agents: Chain Lightning (ae478bdc209d6cddc, ~229K) waiting on its verify job (rebuild+focused+full mtg-test) then
  commits/pushes `wip/duel-chain-response`; found in-process `gw_*` counters never copied to SideCost (fixed). s1
  (a9d9c04ce15421b62), s2 (a16c72dfb6f5b8f95), s3 (afe199f28d73c9ab0) running. s4 handed off at 214K (tip 1ec9f2686,
  `.claude/worktrees/duel-sweep-s4/logs/duel/s4-handoff.md`); fresh s4 agent a0fa3da33088412c6 running. s4 fixes:
  MTG_OWN_DEATH_RANKS_LAST (default ON, may move goldfish GT -> smoke at landing), MTG_NC_BP_RESOLVE (default ON);
  new levers MTG_DUEL_ATTACK_HOLD / MTG_DUEL_DEATH_RANK default OFF -> A/B pooled with the final census, then USER Q.
* Horizon Part 2 131/312 at 22:13, 24/24 busy, RSS 17.4G (watch the 20 GB cap; resume if it aborts).
* Open USER Qs: LH (MTG_DUEL_WAVE_LOOP_HOLD) and HX (MTG_DUEL_HEX_TAX_ORDER) defaults (numbers in section above);
  MTG_DUEL_LIFE_TIE default; Ghalta choice offering. Terastodon cap numbers pending the trial.

## Update 2026-12-24 03:50 UTC (after the ~03:35 power failure)

* DONE since 22:15: Chain Lightning `wip/duel-chain-response` 5fc90cc90 (on 3ab32ec33; full mtg-test 4982/4982; its Windows
  CI failed only on the address-seeded test_duel_life_danger tie that de7092348 fixes). s3 `wip/duel-sweep-s3` 806983633
  (4981/4981, CI green). s2 `wip/duel-sweep-s2` d65b05fc8 (NOT pushed; build5 rc=0, in-game Brainstorm check OK; full
  mtg-test rerun after the power loss -> `build/scratch/s2/utfull_pf.log`, then the parent pushes). s1 773f7afa0 handed
  off; s1b agent ac14a1533a03c5063 root-causes the missing opponent clock in EE's forecast of Merfolk (USER: the animated
  Parallax Wave should attack every turn; memory ee-wave-attack-is-free). s4 a0fa3da33088412c6 resumed (tip a40a9537b +
  uncommitted). Windows CI de7092348 green.
* Horizon Part 2 aborted on the 20 GB RSS cap at 01:51 (207/312; `hz/hz.DONE.rsscap1`); resume = `horizon/run_hz_resume.sh`
  (16 threads, marker `hz/hz2.DONE`), queued on the box locks.
* Power failure ~03:35, reboot 03:37: everything died. Relaunched 03:40: K A/B `int/kab/kab_resume.sh` (holds the box
  locks, 25/600 done before), r6 Terastodon A/B `terastodon/r6/queue_after_wpa4.sh` (smoke.DONE rc=0 255/255, A/B next),
  Horizon resume; tera cap trial `tera_small_500/tera_resume_pf.sh` (replay4, appends) + replay6.sh/post_width.sh/
  replay_lower.sh. Stale lane tickets cleared.
* Queued after the agents: goldfish Chandra +1 top-card leak fix (s3 note) with a reference-replay check of Midrange Burn
  s5_gi4 / s8_gi7; seed-202 in-process vs split divergence (B's T2 attack); FIT items from s1 (followups doc).

## Checkpoint 2026-12-24 06:50 UTC

- **s1b DONE:** forecast opponent clock fixed, `wip/duel-sweep-s1` 616fcb272 (+ followups doc f920a9e41). PlayForecast's
  scratch thread never armed `duelhook::t_opp_combat`; forecast now arms it when the modelled side races. Full mtg-test
  4984/4984. Repro forecast time 354 s -> 45 s. AI-vs-AI pair byte-identical (forecast was not their cost).
- **s4 handed off at 327K** (s4b-handoff.md, branch tip 1086d6e2b); flag 16 done, flag 15 test still not fail-off/pass-on.
  New agent s4c continuing (run8 killed by the TaskStop; s4c reruns it).
- **New agents off f920a9e41:**
  - `wip/duel-wave-attack` (`.claude/worktrees/duel-wave-attack`): searched active-side Parallax Wave exile at
    after-blockers + RuleKills/HoldBackAttacker/lookahead awareness + why EE holds Opalescence vs Merfolk. USER ruling:
    EE should attack with the animated Wave every turn unless hexproof creatures / a punisher.
  - `wip/duel-scratch-race` (`.claude/worktrees/duel-scratch-race`): race hook + per-side duel switches in FovForecast,
    SearchVariants, SearchBoundary and any other scratch-thread copy.
- Both are correctness fixes (no levers); fold into the combine step and the pooled census A/B.
- K A/B (int/kab, ~98/600 at 06:15) runs on a binary WITHOUT the forecast fix -> USER question whether to restart it
  on the combined tip.

## Checkpoint 2026-12-24 ~11:00 UTC (pre-compaction #2)
- s4 DONE: wip/duel-sweep-s4 d11cce008 (flag 15 test fail-off/pass-on; full mtg-test 4980/4980); CI s1+s4 green.
- Combine agent: `.claude/worktrees/duel-stage3-final`, branch wip/duel-stage3-final local tip 2fb1076b4 (chain + s1..s4
  replayed onto de7092348, WAVE_MODEL=0 deleted, b_flags unified); build + full mtg-test gate running in the lane; not
  pushed yet. Handoff if it stops: logs/duel/final-handoff.md in that worktree.
- Wave agent #2: `.claude/worktrees/duel-wave-attack` (wip/duel-wave-attack 210101077 never compiled) -> compile, tests,
  split route wiring, sound-or-removed menu prune; handoff logs/duel/wave2-handoff.md (+ build/scratch/wave/).
- Scratch-race agent: `.claude/worktrees/duel-scratch-race` (wip/duel-scratch-race), ~245K, will self-hand-off to
  logs/duel/srace-handoff.md.
- Terastodon widths 4/6/8: 0 winner/digest changes over 20 games, work differs by 158 units of 101M (width_comparison.md);
  caps 3/2 replays queued (lower_comparison.md). rg restored to /usr/local/bin (VS Code copy) after the reboot.
- K A/B ~136/600 at 08:13 on a pre-forecast-fix binary; USER asked whether to stop it (no answer yet).
- Control-deck work in parallel: docs/design/control-decks-checkpoint.md.
