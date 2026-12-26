# EE fix agent: handoff (2026-12-25, ~23:15 UTC)

Worktree `.claude/worktrees/ee-fix`, branch `wip/ee-fix`, based on af0d607cb (origin/wip/ctl-integrated).
Report being fixed: `.claude/worktrees/ee-census-losses/logs/duel/ee-census-losses.md`, sections 3 to 5.
**Read big files by line range.** Run `grep -n` first. DuelChannel.cpp is about 3.5K lines, DuelRunner.cpp about 7K,
SpellEffects.h about 80K and TurnSolver.cpp about 160K.

## Done (commit b43add6f7, pushed). NOT YET BUILT OR TESTED
- **F1** `src/ai/duel/EnchantedEveningDuel.cpp`, `DuelResponseMenu`.
  - What it does: the new lambda `leaving_wave_spends` (just before `switch (c.window)`) handles a Wave of ours that is the target of the active side's spell. It offers `OppExileOption` of the top-k opposing creatures (sorted by power, then mana value, then card number), for k = min(counters, n) down to 1, with Counter::None.
  - Where it is called: the AfterCast `all_ours` branch, before the `st.player && !st.pin` return.
  - Not built: the combined "exile theirs, then blink the Wave" option (with Opalescence the WP10e loop sweep covers it). Also not built: a Wave threatened by a sweeper instead of being targeted.
- **F3** `src/core/HandEntry.h`, `AttemptOneDrawIntoHand`.
  - What it does: `public_top = t_track_public && KnownTopRun()>=1 && RawAt(0).m_public_known` is taken before `DrawTop`, and the mark is restored after `EnterHand`.
  - Why: `NotePublicEntry` (same file, about line 258) clears the mark for any Draw/DrawStep. The tutor-to-top mark is set at SpellEffects.cpp:528. The `Library::DrawN`-into-hand route is used only by KeepModelTrainer, so it was left alone.
- **F2** `src/duel/DuelChannel.cpp` and `.h`.
  - New `int WaveReserveAhead(const GameState&)`, just above `WaveLoopNeed` (about line 1903). It applies when Opalescence is in hand, no Opalescence is on the battlefield, a Wave has counters, there are fewer than 2 Groves, and mana sources (lands + land-Aura extras + 1 if a land is in hand) are at least Opalescence's mana value. It returns groves + 2.
  - `WaveLoopNeed` returns it in the no-opal branch only under heurarm `EE_WAVE_RESERVE_AHEAD` / `MTG_DUEL_WAVE_RESERVE_AHEAD`, **default OFF**.
  - Consumers: the WP9b refund in `SearchWaveBlocks` (`prune->wave_loop_need`; "if left >= need, lw = base"). It is set at three sites: DuelRunner.cpp about line 6370 (`Y.block.prune.wave_loop_need = WaveLoopNeed(Y.st)`), DuelSplit.inc about line 1480, and the lookahead in DuelChannel.cpp about line 3305 (`pr.wave_loop_need = WaveLoopNeed(s)`).
  - **Why it is not "order only":** `SearchWaveBlocks` already enumerates subsets smallest first, and ties keep the earlier subset. A pure ORDER change is therefore a no-op, so the only lever with any effect is the scoring refund. That is why it ships OFF; it is a USER question (below).
- **F4b** `EnchantedEveningDuel::PlanMoveOrderFront` (.h and .cpp, section "F4b", just before the land-drop prune section).
  - What it does: when the opponent's on-board attack power is at least our life, a plan that casts Parallax Wave is tried first among its peers. When we hold no Wave in hand or on the battlefield, a plan with a SacTutorTop Grove action whose `tutor_target` is "Parallax Wave" is tried first instead.
  - Lever: heurarm `EE_LETHAL_WAVE_FIRST` / `MTG_EE_LETHAL_WAVE_FIRST`, **default ON** (a pure ORDER, a plan-trial tier).
  - Not built: no "publicly known lethal" from hand cards.
- **F9** `GameLogger::NoteOffPhaseAbility` (.h/.cpp). It is log-only: it holds the entry and pushes ABILITY actions at the next `StartPhase`, never into the digest. `m_off_phase` is cleared in `StartGame`. It is called from `GameEngine::CastUpkeepTutor` (GameEngine.cpp about line 950).
- heurarm slots added at the end of the enum + kNames in `src/ai/HeuristicArm.h`: `EE_WAVE_RESERVE_AHEAD`, `EE_LETHAL_WAVE_FIRST`. Manifest `"flags"` sets side A; `"duel": {"b_flags": {...}}` sets side B.
- Unit tests: `test/unit/test_ee_fix.cpp` (registered in CMakeLists.txt after test_duel_wp10b.cpp). It covers F1 (2 cases), F3, F2 (`WaveReserveAhead` direct), F4b and F9 (digest unchanged). **Never compiled.** Possible fragile points:
  - the F4b test's power for Kumena's Speaker / Hexcatcher / Tide Shaper (it REQUIREs >= 3);
  - F1 return-as-summoning-sick, checked via `entered_this_turn` after `ReturnExiledUntilLeaves`.

## Running jobs (leave them running)
- **Burst build `eefix1`** of the b43add6f7 tree + mtg-test: PID 1318951 (`burst_build_v2.sh ... eefix1 test`). It is queued behind the integrator's ctlint4 burst, which holds both box locks.
  - Marker: `build/scratch/duel/stage3_stack/burst_eefix1.DONE` ("build=RC test=RC").
  - Output: `burst_eefix1.{log,build.out,test.out}` in that directory.
  - Waiter PID 1313330 (`build/scratch/ee-fix/wait.sh`; exit 75 after 110 min, so re-arm it).
  - **Do not edit sources until it is done.**
- **Base replays** (base binary = `build/scratch/ee-fix/base_bin/mtg`, a frozen copy of the ctl-integrated af0d607cb Release). Both are queued in the lane:
  - lane PID 1315650: 5 decisive games (`rep/dec5.json`) -> `build/scratch/ee-fix/rep/base/{err.txt,trace/,DONE}`;
  - lane PID 1315649: Stompy__EE__09 with MTG_FD_TRACE=1 -> `rep/s09fd/`.
  - Waiter PID 1315800 (`rep/waitboth.sh`).
  - Runner: `rep/run.sh <bin> <manifest> <outdir> [ENV=..]`. Launch it as `scripts/box_lane.sh --slots 1 --cap-gb 7 -- bash rep/run.sh ...`.

## Remaining, in order
1. When eefix1 is DONE:
   - fix any compile or test errors and rebuild incrementally (lane: `scripts/box_lane.sh --slots 2 --cap-gb 8 -- env -C <wt> env MTG_PGO=0 MTG_BUILD_JOBS=2 ./build.sh`, or a new burst tag);
   - compare mtg-test against base; the only known base failure allowed is test_ctl_w1_9.cpp:942 (Saprolings count).
2. Replays on the tip binary of Merfolk__EE__05, EE__Merfolk__07, Stompy__EE__09, Merfolk__EE__01 and Stompy__EE__00:
   - run `rep/dec5.json` with `rep/run.sh <wt>/build/Release/mtg`;
   - also run once with MTG_DUEL_WAVE_RESERVE_AHEAD=1 for Merfolk__EE__01 (D2);
   - compare each against `rep/base` for the new outcome and whether the defect line changed. Check for a `[duel-resp]` window at r4 in Merfolk__EE__05 offering "before it leaves".
3. **F4 (D3) investigation**, not started beyond this:
   - Prior trace: `build/scratch/eecl/r1/q2.err` lines 370-437. On sample k=1 at depth 4 the Opalescence root returns no win, `score c=1 k=1 ... win=16 got {<none>}`, while the Grove root wins T9.
   - What the code says so far: the forecast is built BEFORE our turn (the ForecastTurn struct in DuelChannel.h about line 749). Its opponent turn could not have fought a non-creature Wave, so the "Altisaur fights the animated Wave" hypothesis needs the FD trace (`rep/s09fd/err.txt`) to confirm or refute. The lookahead's always-sweep is at DuelChannel.cpp about line 3215 (`PerformWaveOpalSweep(s, "the opponent's turn, before its attack")`).
   - Also consider: with Opalescence, EE's attack is the 4/4 Wave alone against 17 life, a clock beyond a shallow horizon, so `nw` may just be the "lock scores as no-win" issue (report D3 point 1).
   - NC-K aggregation: AIEngine.cpp about lines 5240-5470 (`nck::Pick`, samples won then mean win turn).
   - Then fix the real cause; any scoring change goes behind a heurarm lever, default OFF.
4. A/B manifest: **written, not run.**
   - Files: `build/scratch/ee-fix/ab/mk_manifest.py` (already generated `manifest_A.json` with 120 jobs and `manifest_BC.json` with 240 jobs), `run_ab.sh`, `summarise.py`.
   - Seeds: EE 962pdd, opponent 963pdd, game_index 74pdd-76pdd. Census seeds were 95000xx/95100xx.
   - Arms: A = base; B = tip defaults; C = tip + F2 on the EE side.
   - Before the parent runs it: `cp <wt>/build/Release/mtg ab/bin_tip/mtg`, `cp base_bin/mtg ab/bin_base/mtg`, `cp <wt>/src/cards/data/cards.json ab/cards.json`, and write the tip hash to `ab/TIP.txt`.
   - Optional arm D (F4b off: `MTG_EE_LETHAL_WAVE_FIRST: false`) to separate F4b. Adding it needs an edit to mk_manifest.py.
5. Commit and push wip/ee-fix after each step. Never push a shared branch.

## Out-of-scope notes
- F5 (fetch colour): `MTG_DUEL_COLOUR_NEED`, ORDER-only for EE.
- F7: an "unless pays" tax paid by a fetch crack. Not checked.

## Open USER questions (defaults taken)
- F2 cannot be ORDER-only (see above). It is a scoring refund and ships default OFF; arm C measures it. Adopting it is the USER's call.
- F4b is a plan-trial ORDER, not the USER's intra-turn cast order. It ships default ON.

## USER rulings (verbatim, from the brief)
- "Only heuristics in the provider are allowed to interfere with the search and there just to prune options."
- "everything should be findable at unlimited or large budgets. Adding more budget should fill in more of these lines proportionally."
- "Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling." A lossy prune therefore ships default OFF behind `EnvOn("MTG_X")`. A sound fold or a pure ORDER may default ON.
- "This needs to stop reappearing. I say every time that it must always be able to do nothing to end the phase." Pass / do-nothing is always offered.
- EE: "With the combo active we should be attacking with at least Parallax Wave every turn." "(there is no disadvantage to attacking with Parallax Wave unless there is an untargetable creature that can attack or block or some other way we get punished. Most opponents don't have anything like that)"
- "If the prune is lossy on a non-clairvoyant scale then we would need to figure out why that is the case and address it, either by fixing a bug or fixing the prune itself."
- Clairvoyant wins are not regressions.
- Windows CI: "we should NEVER wait on it."
- Executor and rollout stay in lockstep. Caps are budget prices (ChargeDecisionUnits), never gates.
- New env flags follow `.claude/skills/coding-conventions.md` (EnvOn).
- Box: build only via ./build.sh (MTG_PGO=0); no raw cmake, no timeout, no pgrep -f/pkill -f, no `cd X && ...`, no rm on variable paths; git with `-c gc.auto=0 -c maintenance.auto=false`; one big job at a time; small jobs in the lane (at most 2 slots).

## Measurements so far
None. Nothing has been built or run on the fixes yet.

## Update 23:35 UTC: burst eefix1 finished
- `build=1 test=none`. The only compile errors were in test_ee_fix.cpp: `WaveReserveAhead` lives in `namespace duel`. They are fixed in the next commit (`duel::WaveReserveAhead`). Every engine TU compiled, so the next build is incremental and only touches the test TU and the link.
- Next step: rebuild (lane 2 slots, or a new burst tag), then run `build/Release/mtg-test`.

## Update 2026-12-26 ~07:30 UTC (second agent)
- eefix2 (5ef3d84aa) built; mtg-test 5848 cases, 1 failure = the known base test_ctl_w1_9.cpp:942. test_ee_fix all pass.
- 1c3adae89: `MTG_DUEL_LA_TRACE` diagnostic (print-only; `_K=<sample>`, `_CAND=<root-key substring>`).
- 392e236d7: F3 lever `MTG_KNOWN_TOP_DRAW_PUBLIC` (default ON; =0 = pre-F3 model). Needed to reach the base D3 position
  on the tip binary (F3 changes Stompy's r4 play in Stompy__EE__09 via EE's public Grove tutor).
- **F4 verdict.** Both hypotheses REFUTED. Trace `build/scratch/ee-fix/rep/s09lb_err_T6.txt` (base position, sample k=1,
  Opalescence candidates): in every Opal line our T6 attack (animated Wave + Enchantress's Presence) is blocked, and the
  lookahead's FIXED attacker answer (Combat.cpp AttackerAnswerModel -> ctrlblock::AttackerBlockAnswer, USER 12-24 Wave
  attack) spends the Wave's last 2 counters exiling Worldspine Wurm + an Archdruid. The Wave enters the opponent's turn at
  fc=0 (no loop, sweep cycles=0), fades at our T7 upkeep, everything linked returns, and we die on T7 (us=-20..-30).
  Not a horizon effect (rollouts run to T15), not Apex Altisaur.
- **F4 fix (uncommitted at this writing, building as burst eefix5 with tests):** heurarm `EE_ANSWER_LOOP` /
  `MTG_EE_ANSWER_LOOP`, DEFAULT ON. Blocking.h "THE LOOP AS THE ATTACKER'S ANSWER": (1) the real after-blockers menu
  (opresp::ActiveBlockExiles) offers the Wave+Opal loop as an option, first, while legal; (2) the lookahead model uses the
  loop when the single exiles would make a legal loop illegal. Both skip it when the loop would blink an unblocked
  attacker. Tests appended to test/unit/test_duel_wave_attack.cpp ("EE fix F4: ...").
- Replays (frozen tip_bin = 5ef3d84aa, lane): see the report table; base = rep/base, tip = rep/tip.
- A/B: arm D (F4b off) and arm E (F4 off) added; manifest_T.json = B+C+D+E (480 jobs), manifest_A.json (120 jobs);
  run_ab.sh runs both binaries CONCURRENTLY (no barrier). Not run.
