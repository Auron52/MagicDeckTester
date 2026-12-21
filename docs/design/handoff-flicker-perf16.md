# Flicker perf pass 16 -- handoff (2026-12-21, stopped by USER to hand to Codex)

Worktree: `/workspaces/MagicDeckTester2/.claude/worktrees/flicker`, branch `flicker-analysis` (LOCAL ONLY, never pushed).
Do not touch `.claude/worktrees/flicker-panh` (branch `flicker-fetch`) or the provider fetch code.
Scratch: `build/scratch/flicker/perf16/` (on the build volume; regenerable).

## Done (commits)

- Start point: `9575e60a6` (perf 15 ledger) on top of `5f9746b83` (`MTG_FREE_TURN_ENDSTEP_CERT`, sound, ON).
- **WIP commit `<see git log: "Flicker perf 16 WIP">`** -- the two cuts below, BUILT but **UNVALIDATED** (no
  scenarios, no A/B, no ko-verify yet). Both default ON. Treat as a candidate, not a landed change.
- This handoff, also at `docs/design/handoff-flicker-perf16.md` (committed).

## Gate at the start (perf 15 HEAD)

Hinata d5 b30 = 71,142 units/game. Flicker d5 b20 = 313,384 (**4.41x**), d3 b10 = 155,187 (2.18x).
About 32% fewer units at d5 b20 are needed to reach 3x.

## Cost breakdown (work item 1) -- census at HEAD, Flicker d5 b20 seed 2002, 30 games, 1 thread

Run: `build/scratch/flicker/perf16/cen1/` (binary `perf16/mtg.base` == HEAD; aggregator `perf16/tools/cen.py tc_a.tsv`).
Total 7,926,287 units (turn-census) / 7,926,305 (rollout-stats).

- By phase: **bottom trials (probe=1) 77.9%** (8,454/row), real game 22.1% (10,970/row).
- By root: FS hybrid (root 2) 76.0%, root 1 24.0%. By decision site: site 1 94.5%, site 2 5.5%.
- By turn: T3 24.3%, T2 21.4%, T4 18.8%, T1 18.1%, T5 9.6%, T6 5.5%, T7 2.2%.
- **By unit site (the layer split):** `la_cand` **43.6%**, `rollout_step` 17.6%, `greedy_fallback` 14.5%,
  `fs_pre` 8.5%, `la_bp_wave` 6.8%, `dead_cross` 5.5%, `fs_bp_wave` 1.6%, `enum_charge` 1.5%, `fs_bp_node` 0.5%.
- Counters: cand_scored 3.46M, rollout_calls 4.28M, rollout_steps 1.40M, fan_cross 4.53M, fan_open 1.06M,
  w_dead_x 0.94M, la_lists 235,630, la_cands 7.61M, la_deep_lists 36,281.
- `[rollout-stats]`: **slack-0 kill-only ARMED turns n=74,170, units 1,221,055 = 15.4%** (the solve on a turn whose
  only possible score is a this-turn kill); `[leaf-kill-only]` armed_turns 74,170, candidate_rollouts_skipped
  1,024,870, m1_cands 1,025,366, **fsl_edge_no_reach=0**; units_after_budget_spent 25.6%; ladder decisions 697,
  commit 5.44M, warm 0.59M.
- (A second process, seed 2032 gi 30+, was killed after 3 games to free a thread; its partial rows are in
  `cen1/` but its rollout-stats were lost. Use only process a.)

**New biggest bucket:** `la_cand` (depth-1 lookahead candidate scoring) at 43.6%, almost all inside bottom trials.
The two targets the census makes actionable as SOUND cuts: (a) the 15.4% spent solving armed kill-only turns that
cannot kill; (b) the 5.5% `dead_cross` where `FslEdgeNoReach` never fires (0) on Flicker.

## Work item 2 finding -- the NextTurnMayShareRound / free-turn-gated prunes on Flicker (static analysis)

All inert on Flicker for reasons OTHER than the free-turn certificate, except one:
- HorizonM2/M1NoReach: need provider opt-ins Flicker lacks.
- EchoEdgeFold, LastPlyFold: need a constant leaf (no value model) -- not Flicker's case.
- WinlessCertificateActive and the Q13 sites: label-search only.
- KO m2 no-reach: inert, Flicker has no main 2.
- **FslEdgeNoReach: the real opportunity.** It needs the `PostCombatCannotKillOptIn` provider vouch AND the free-turn
  gate (turn-start hand certificate, holds on ~1% of Flicker states). fsl_edge_no_reach=0 while dead crossings are
  ~5% of units. -> cut (A) below.

## What was built (uncommitted at stop -> committed as WIP, UNVALIDATED)

**(A) Post-combat no-kill AUDIT** (`MTG_POSTCOMBAT_NOKILL_AUDIT`, heurarm POSTCOMBAT_NOKILL_AUDIT, default ON):
- `CardDefinition::postcombat_nokill_audited` (CardDatabase.cpp): whitelist of param keys (lands, fetches, cycling,
  ETB draw / choose-one / tokens / bounce / destroy-land, ETB doubler, end-step blink, devotion creature,
  `creature_exiled_self_counters`, ETB lifegain, LTB tokens, loyalty), loyalty effects in {blink_own_permanent_until_end_step,
  creatures_unblockable_this_turn, emblem_spell_cast_exile_target}, templates {custom, vanilla_creature, mana_dork,
  basic_land}, keywords {Flying, Deathtouch, Defender, Indestructible, Cycling} (token keywords too -> no haste).
  A scan of every `decks/*/*.cod|.txt` found ONLY `decks/Flicker/Flicker.cod` qualifies.
- `GameState::deck_postcombat_cannot_kill` (padding, offset 890) and `deck_strip_mv[4]` (padding before m_provider;
  min MV in deck of [0] ETB land destroyer, [1] ETB doubler, [2] end-step blinker, [3] blink walker). sizeof stays 1976
  (offsetof probe `perf16/probe/off2.cpp`; note added at Dominance.h's static_assert). Stamped in GoldFishRunner
  (`DeckPostCombatCannotKill`: every mainboard card + wishable sideboard audited).
- TurnSolver: `PostCombatCannotKill(s) = provider vouch || (deck audited && lever on)`, used at the KO m2 site and in
  `FslEdgeNoReachHere`, whose free-turn gate now uses the after-turn certificate
  (`FreeTurnMayFollowAfterTurn`) when `AfterTurnCertArmed` and no main 2 can open (second_main / untap / dig / provider
  m2), else the old turn-start certificate. `FslEdgeNoReachHere` gained a `second_main` parameter.

**(B) KO WINLESS certificate** (`MTG_KO_WINLESS_CERT`, heurarm KO_WINLESS_CERT, default ON), TurnSolver.cpp
`KoWinlessCert` + site right after the `KillOnlyScope` block in the rollout loop: on an armed kill-only turn, if the
deck is audited and (sum over our attack-capable permanents of power + `creature_exiled_self_counters` x reachable
blink-walker activations) < opponent life AND `freeturn::FreeTurnMayFollowThisTurn(s, mana)` is false, return
max_turns+1 (kInvalid publish) without the solve. Declines on: lever off, deck not audited, extra-turn deck, human
play, 2HG, opponent library dealt/decked, emblem out. Counters print as `[ko-winless] checks= certified=
damage_fail= free_turn_fail=` under MTG_ROLLOUT_STATS.
- `FreeTurns.h`: `TurnLandStripBound(state, mana)` (whole-turn land-destruction bound: destroyers/doublers/end-step
  blinkers/blink walkers on battlefield, returning from exile, castable from hand, unbounded library copies at
  `deck_strip_mv` when the hand can draw; kInf on unknown card or 0-cost class) and
  `FreeTurnMayFollowThisTurn(state, mana)` (requires `deck_postcombat_cannot_kill`; otherwise conservative true).
- MTG_LEAF_KILL_ONLY_VERIFY covers (B) automatically: the kov fork's child runs unarmed (t_ko_suppress -> ko_turn
  false -> cert not consulted) and the comparison happens in the `kov::FrameGuard` wrapper at frame return, so the
  early return is checked.
- Soundness points to re-check in review: the arm point is the rollout loop head (after SimulateEndAndStartNextTurn,
  i.e. untap/draw done) or a mid-turn first iteration (over-counts only); tapped creatures are NOT excluded (sound);
  creatures that entered / changed control this turn are excluded (no haste in an audited deck).

## Remaining steps, in order

1. Build: `build3` was finishing at stop (`build/scratch/flicker/perf16/BUILD3_DONE`, rc in `build3.rc`, log
   `build3.log`). If rc != 0 fix the compile error. Then `cp build/Release/mtg build/scratch/flicker/perf16/mtg.c1`.
2. Quick checks (`perf16/p1/run.sh`, prepared, 2 threads): single game seed 2010 gi 8 d5 b20 with MTG_ROLLOUT_STATS
   (perf 15 baseline 706,724 units, armed share 19.9%) -- read `[ko-winless]` and `fsl_edge_no_reach` (expect > 0);
   and MTG_LEAF_KILL_ONLY_VERIFY=1 MTG_FREE_TURN_REACH_AUDIT=1 at d3 b0 on Flicker s9001 x6 + PD s9001 x2:
   **MISMATCHES 0, UNSOUND 0**.
3. Scenarios: `perf16/scen.sh mtg.c1 2` -> expect 843/843.
4. A/B: `perf16/ab1/run.sh 2` (manifest `perf16/ab1/m.json`, 12 jobs, ~2.3 h at 2 threads; use 4 threads once
   `.claude/worktrees/flicker-panh/build/scratch/flicker/fetch/ab/DONE` exists). Compare against perf 15 `ab1` `_on`
   rows (`build/scratch/flicker/perf15/ab1/out` + `[win]` lines in `err`; template `perf15/onoff.py`):
   - identity: `flicker_gate_d3_b10_s3003_idoff` (both levers off) must equal `ce377861d82be3d2` / 7,621,033;
     Hinata d3 b10 s2002 `6a9bf64f...` / 3,723,502; PD d5 b20 s7007 `65f2a317baec7bef` / 2,258,381.
   - baselines (`_on`): gate d5 b20 s2002 23,450,662 (6.5667), s3003 14,155,418 (6.3833); d3 b10 s2002 11,001,372
     (6.6000), s3003 7,621,033 (6.4167); held-out d5 b20 s7007 21,095,132 (6.3000), s8008 22,415,829 (6.4000);
     d3 b10 s7007 10,788,365 (6.3667), s8008 11,489,661 (6.4667).
   - `flicker_gate_d5_b20_s3003_Aonly` (KO cert off) attributes (A) vs (B).
   - Bar: held-out net <= 0 turns per deck; units down.
5. Every slower game: single-game repro at `--depth 8 --budget-ms 0` (RSS cap 4) must recover.
6. Census: searched-frame 0, and `MTG_FD_ORACLE=1 MTG_ENDSTEP_BLINK_STATS=2` shows 0 fd-diverge.
7. Split the WIP commit into (A) and (B) commits with proper messages (or amend), note any other deck whose play
   moves (only Flicker passes the audit, so only Flicker should; the FslEdgeNoReach gate change can reach a deck with
   the provider vouch + free turns + AfterTurnCertArmed -- PD identity row checks one).
8. Gate units after (gate.py pattern in `perf15/gate.py`), ledger "Perf pass 16" section in
   `docs/design/analysis-Flicker.md`, checkpoint line in `docs/design/checkpoint-flicker-analysis.md`.
9. Next bucket after these: `la_cand` 43.6% (depth-1 candidate scoring inside bottom trials) -- the perf 14 branching
   census of depth-1 lists is the starting point.

## Running jobs at stop

- Only the build (`./build.sh` -> ninja -j 1, pids 3194754/3194755/3194906), marker
  `build/scratch/flicker/perf16/BUILD3_DONE`, rc `build3.rc`. It is left to finish; no batches were started.

## USER rulings (verbatim, from the brief)

- "To be clear, I don't want to make an exception for the suite entry without a lot more effort. Exceptions should be very rare as my goal is to have almost all decks notably faster than Hinata after the keep table is active."
- "And getting just close to Hinata in normal play is not great because Hinata is extremely slow. That is why it is used as a benchmark with 3x when bottoming costs tend to be over that. I don't want a whole lot of decks as slow as Hinata is."
- "Search cuts cut the cost of mulligan trials so I reject that premise." -- NEVER change mulligan/keep policy or bottom-trial settings.
- "So essentially our goal here is to make these decisions close to as easy for the search as they are for the human."
- "I do indeed want to collapse unnecessary search as much as possible even if it causes us to search further. Wasted work is wasted work regardless of the situation."
- "Deferrals of clearly goldfish-inert effects are one thing, but ignoring how the rules are meant to function is pretty much guaranteed to bite us sooner or later."
- No play budget/depth cuts.
- (Coordinator, 2026-12-21) "we are stopping and handing the Flicker work to Codex."

## Resources (from the brief)

At most 2 threads until the flicker-panh `fetch/ab/DONE` marker exists, then up to 4. Every engine run carries
MTG_RSS_CAP_GB (12 batch / 4 single game); `free -g` first. MTG_PGO=0; compare units, not ms. One pooled --batch.
