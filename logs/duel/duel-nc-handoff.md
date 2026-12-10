# duel-nc handoff (agent for parent session 9343bb0f, 2026-12-10)

Worktree `.claude/worktrees/duel-nc`, branch `wip/duel-nc` (pushed), cut from origin/feature/control-mode a3b7e50ae.

## USER ruling (verbatim, 2026-12-10)
"I didn't use the replay viewer as much for goldfishing, but that was because it was clairvoyant and would take weird
lines. My hope is that the non-clairvoyant 1v1 play will be much closer to human play and hence be easier to evaluate."
then: "Okay, we need to fix that. You can't play fairly vs the opponent unless you hide your library."
Clarification (verbatim): "Beyond any cards you actually know like those that were revealed by Ponder or other effects
and those that we put back with Brainstorm etc."
(Parent's gloss: known positions stay known through later events; a shuffle (fetch/tutor) erases them; a draw consumes
the known top; known cards put on the bottom are known on the bottom. Unit tests owed for Ponder kept-on-top, Brainstorm
put-back, shuffle-erases-knowledge -- WRITTEN, not yet compiled/run.)

## Done
* 45ae6ea67 -- the whole implementation + audit/design doc + unit tests (NOT YET COMPILED):
  * Audit + design: `docs/design/duel-nc.md` (sections 1-5; section 6 "Status/measurements" is empty, fill it in).
  * Design: one primitive `nclib::BlindCopy` (SpellEffects.h; re-randomise unknown library positions keyed by card
    numbers + key, re-key shuffle salts) + per-side switch `SideConfig::nc` -> `gamesetup::t_setup.blind_salt=1` on the
    side's OWN threads only (InstallThreadSettings(c, own_side=true): side thread + mulligan helper), which turns on the
    existing goldfish "known-respecting blind search" (blindsearch::View etc.) for that side. Manifest duel "nc" on|off
    (a_nc/b_nc), default ON via EnvOn("MTG_DUEL_NC", true); struct default OFF; mulligan share keys get "|nc=1";
    human duel route takes the same default.
  * Duel scratch scorers under nc: FovForecast (Y blinded BEFORE pays, no full Shuffle; X salts re-keyed),
    PlayForecast (salts re-keyed after Determinise), SearchPitch / SearchBoundary (BlindCopy instead of Shuffle/ShuffleByKey).
  * AIEngine gaps closed: BlindChooseDrawSpell blinds its trial copy first (seen cards marked known); extracted
    BlindValueFrom; d0 Solve x3 on View; TrySecondMainStrandedKill probe blinded; site-9 continuations (pe / s9)
    re-solve on View under NoReplay.
  * New BlindOutcomeChooser (SpellEffects.h; pointer in GameLogger.h, nulled by RevealLogPause): reveal-time choices
    searched at the reveal -- ChooseTopDisposition scry/surveil (+ Galadriel chain via `after`=FireScryWatchers;
    ScryChainPolicyBind stands down), ResolveOneLookTop land, PerformLookTakeDig pick, PerformLookTopPutCreature
    (Turntimber). AIEngine::BlindChooseOutcome evaluates; installed by TakeTurn and by GameEngine::RunDuelTurn
    (AIEngine::BlindRealTurnScope, phase read off state.phase).
  * GameEngine::MainPhase: NC redraw loop also when BlindSearchSalt()>=0.
  * Library::BlindUnknownOrder keeps KnownBottom fixed. Herald's Horn miss / Galadriel nonland / Scrying Sheets whiff
    marked known (only when BlindSearchSalt()>=0).
  * Tests: test/unit/test_duel_nc.cpp (registered in CMakeLists.txt): BlindCopy multiset-invariance, Ponder keep,
    Brainstorm put-back, shuffle erases + known bottom, invariance of TakeTurn / BlindChooseOutcome(scry) /
    BlindChooseDrawSpell(Ponder) to permuting the unseen library, NC duel determinism.
* Two read-only audit agents' findings are folded into duel-nc.md section 2.

## Running job
* Build (queued in the small-job lane, NOT started compiling at handoff time; it was waiting for lane slots):
  PID 2840012 (`box_lane.sh --slots 2 -- env -C <wt> ./build.sh release -- --target mtg mtg-test`), parent shell 2840011.
  Log `build/scratch/duel/nc/build1.log`, marker `build/scratch/duel/nc/build1.DONE` (contains rc=N).
  UPDATE: build1 FINISHED rc=0 with no compile errors (it built 45ae6ea67 content; mtg + mtg-test under the worktree build/Release/). Step 1 is now just the copy into bin/.

## Remaining, in order
1. Wait for build1.DONE; fix compile errors (rebuild via the lane). Copy `build/wt/duel-nc/Release/mtg` and `mtg-test`
   into `build/scratch/duel/nc/bin/` (check where build.sh put them).
2. Run `build/scratch/duel/nc/gates.sh` (written, not run): units (lane), goldfish/control identity 23 jobs vs
   cand11/identity/gold (lane, 2 threads), smoke 21 duels = cand11's smoke manifest with NC default on. Identity must be
   23/23 byte-identical; units must pass (debug the new tests if needed: invariance tests are the claim).
3. Cost: per-duel a_cpu_ms+b_cpu_ms vs cand11 smoke (build/scratch/duel/cand11/smoke/log/batch.err), then on the A/B.
4. A/B: `build/scratch/duel/nc/ab.sh` (written, not run; ONE pooled batch under BOX.lock, 1200 screen jobs renamed
   N9__..., nc on, log on). Old arm = cand11's full A/B `build/scratch/duel/cand11/ab/batch.err` (B9__ jobs; it was
   RUNNING at handoff, ~61/3100 done at 00:14 UTC, it holds BOX.lock). Pair with
   `python3 build/scratch/duel/nc/pair_nc.py <nc ab/batch.err> <cand11 ab/batch.err>` (pairs by name after first "__",
   prints per-deck EE win%, delta, se, flips, CPU ratio). Check `[batch] heartbeat` in the first 10 min.
5. Replay 3-4 moved games (log on): each loss must be explained by not knowing the draw, not a bug.
6. Fill duel-nc.md section 6; write `build/scratch/duel/nc/READY.txt` (binary sha, commit, HEAD:src, units, identity,
   smoke, cost, A/B). Push wip/duel-nc; watch CI with `gh run watch <id> --interval 60 --exit-status` in background.

## Known gaps / open items (state as defaults, not blockers)
* K=1 sample per decision (PIMC); averaging over K samples is a USER-owned cost/quality setting (doc section 5).
* Not covered (no gauntlet card): miracle choice, Dimir Machinations, Expressive Iteration, stages_cards draws.
* Off-turn reveals (Phase::Ending / opponent's turn) keep the resolution's own rule.
