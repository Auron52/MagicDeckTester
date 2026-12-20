# Land-drop prune (EE duels): handoff, 2026-12-19

The first agent handed off at about 280K context. Branch `wip/duel-landdrop`, worktree
`.claude/worktrees/duel-landdrop`, base origin/feature/control-mode 6cda3bc06. The landtie fix 646e1f3ae is already on the base.
Scratch: `build/scratch/duel/landdrop/` (`$S` below). Findings go to `logs/duel/landdrop/findings.md`, which is NOT written yet.

## Done
* **Commit 2773ecc30** (pushed to `wip/duel-landdrop`). **WIP: it has not compiled yet.** The first build is running in the
  pipeline. If the build fails, fix the error, rebuild with `$S/build.sh b1` (it deletes and rewrites `b1.DONE`), and
  relaunch `$S/pipeline.sh`. Its stages resume from their markers.
* **Levers.** Both are default OFF and are per-job heurarm slots, so ONE pooled manifest can carry all arms through
  `"flags": {...}`:
  * `MTG_EE_LANDDROP_P1` (`heurarm::EE_LANDDROP_P1`): `EnchantedEveningDuel::NoLandPlanDominated` returns true when the
    premise holds. It reuses the existing Shadowborn hook, which removes the enumeration's no-drop family
    (`add_for_land("","")`). Every host still appends the pure idle pass (IdlePassMissing), so P1 is rule-compliant.
    Which land to play stays searched.
  * `MTG_EE_LANDDROP_P2` (`heurarm::EE_LANDDROP_P2`): P1 plus a new hook, `DecisionProvider::LandDropBeforeIdlePass`.
    The new `TurnSolver::IdlePassOwed(state, plans)` replaces `IdlePassMissing` at the 4 host sites (FSLineWin, NcRootPlans,
    EnumerateEarliestWins, SolveWithLookahead), the test view and `HoldPassAppendedForTest`. Under P2 the pass is not
    appended while the list holds a land-drop plan. The plan "land only, do nothing more" remains. In AIEngine's NC K
    block, `add_cand("<pass>")` is skipped when the hook is true on `views[0]`. The code comments say P2 conflicts with
    the hard rule "DO NOTHING MORE IS ALWAYS AN OPTION" and that adopting it is a USER question.
* **Premise and exceptions** (`EnchantedEveningDuel::LandDropPruneReason`, a new provider hook that returns -1 by default):
  * Returns 0 (not applicable) in human play, under unpruned, when `lands_played_this_turn > 0`, or when the hand holds
    no land.
  * Returns 2 (discard exception) when the opponent's `OpponentProfile::hand_disruption` is set. This is a NEW field,
    together with `discard_cards`. `DeriveOpponentProfile` sets it from `endstep_each_player_discards_hand` (Sire of
    Insanity) or `combat_damage_each_discards > 0` (Neheb). No other opponent-discard params exist in cards.json; Nicol
    Bolas PW's -9 and Cephalid Coliseum are not counted. It is not part of Bits(). **None of the 21 k16 opponents has
    discard** (only Shadowborn, Minotaur, Five Colour and Gods do), so this exception never fires in the A/B. It is
    covered only by the unit test.
  * Returns 3 (enough mana) when `eeprune::CensusOf(s,me).total >= MTG_EE_LANDDROP_ENOUGH`. The default is 6. CensusOf
    counts each land as 1, an uncracked fetch as 1, and adds each land Aura's extra mana. Reason for 6: the deck's dearest
    card is Enchanted Evening (5) and its lock pieces cost 4 (Opalescence, Parallax Wave). At 6, any one card can be cast
    with a 1-drop or land Aura beside it. The hold reasons that the landtie study found matter past that point: lands in
    hand are the mana after an EE + Opalescence wipe (9 mana), and Calming Verse checks for an untapped land.
  * Returns 1 otherwise: the premise holds, and the prune fires when an arm is on.
* **Diagnostics.** These never affect play.
  * `MTG_LANDDROP_TRACE=1` prints, at each real main-phase root, a line of the form
    `[landdrop] job= seed= T pre= reason= p1= p2= line= land= casts= {land}`. Here p1 and p2 are what the hooks answered.
  * `[nc-k] seed=...` now ends with `job=`.
  * `SideConfig::job_name` is set by BatchRunner for side A only. `InstallThreadSettings` puts it into
    `heurarm::t_job_name` on OWN-SIDE threads only. Forecast and scratch threads print `job=-`, so filter those out.
* **Unit test:** `test/unit/test_duel_landdrop.cpp`, registered in CMakeLists. It checks the arms off, P1, P2 and every
  exception, and the hand_disruption result on the Shadowborn, Minotaur and Stompy lists. It has NOT run yet.
* **Arm side note:** side B gets no flags block (BatchRunner), so B's forecast of EE runs WITHOUT the prune. Only EE's
  own threads (its decisions, and B's model of EE on A-config scratch threads) carry the arm.

## Pipeline: `$S/pipeline.sh`, PID 350743, log `$S/pipeline.log`
1. It waits for build `$S/b1.DONE`. The build runs `./build.sh` in the worktree through `scripts/box_lane.sh --slots 2`
   (log `$S/b1.log`). It is SLOW: the box load is about 45, and it was at step 7/528 at about 20:40 UTC.
2. It copies the binary to `$S/bin/mtg.ld` and writes `bin/head.txt`.
3. Units run in the lane, 2 slots, with output in `$S/units.log` and marker `units.DONE`.
4. **Both box locks:** smoke, with `MTG_PGO=0` and `THREADS=nproc`, NOT accepted. Output goes to `$S/smoke.log` with
   marker `smoke.DONE`. It must show 0 changed.
5. **Both box locks:** the census. `$S/run_batch.sh $S/census` runs 60 jobs: 5 opponents (prevent_damage,
   stompy_surprise, dragons, merfolk, anti-lifegain) x 4 deals x arms ctl/p1/p2. Output goes to `$S/census/out/`, with
   marker `census/batch.DONE`. Then `compare.py` writes `$S/census/report.txt`.
6. It writes `$S/PIPE.DONE`. Any failure writes `$S/STOPPED` with the reason.

The Stompy ST3 A/B (`build/scratch/duel/stompy-st3/pipeline.sh`) held both locks at handoff, with its `ab_off` then
`ab_on` still to run. Our flock may slip in between those two arms, and that is fine. Check the `[batch] heartbeat` line
in `census/out/batch.err` within the first 10 minutes.

Tools:
* `$S/mkman.py <out.json> <deals_per_opp> <arms> [opp,...|all]` builds a manifest from k16_extension's E315B jobs (K8
  on both sides, the template's per-opponent budgets, job names `LD_<arm>__<opp>__<idx>`).
* `$S/run_batch.sh <dir>` runs one pooled batch under both locks with all cores, using `MTG_NCK_TRACE=1` and
  `MTG_LANDDROP_TRACE=1`.
* `$S/compare.py <dir>` prints per-arm wins, each arm against ctl (paired delta, 95% CI, flips, CPU ratio, per opponent)
  and the census, and writes `pairs.csv`. It has not been run on real output yet, so check its parsing on the census.

## Remaining, in order
1. Wait for the pipeline. Use a waiter on `$S/PIPE.DONE` or `$S/STOPPED`, with `kill -0 350743` and never `pgrep -f`.
   Check that the build and units passed and that smoke shows 0 configs changed.
2. Read `census/report.txt`. Look at the reason distribution, how many roots and deals the prune fired at, and how many
   premise roots chose no land in ctl. Size the A/B from that. Per-deal K8 cost by opponent (k16, core-s): 1DB 225,
   MRWB 296, Stompy 414, Burn 614, AntiLG 764, Merfolk 773, Dragons 802 ... Snow 2722, Critter 3174 (one game hit 28k).
   The mean is about 1270. The default plan is `mkman.py $S/ab/manifest.json 5 ctl,p1,p2 all`: 315 games, about 400k
   core-s, about 5 h on 24 cores plus the tail. Use 6 per opponent for 126 deals per arm if the census suggests it.
3. Run `$S/run_batch.sh $S/ab` in the background, with a waiter on `$S/ab/batch.DONE`. This is one pooled manifest,
   never one batch per arm.
4. Run `python3 $S/compare.py $S/ab` for per-arm wins, the paired delta with 95% CI, flips, CPU and fire counts.
5. Root-cause every flipped game: find the first divergent EE decision. `build/scratch/duel/landtie/firstdiff3.py` is a
   template, and the per-game logs are `out/trace/<job>_gi*_A.txt`. Decide whether the prune caused it and whether the
   pruned option was really better. To replay one game with full `[nc-k]` cand lines, make a one-job manifest and run
   it through `box_lane.sh --slots 2`.
6. Write `logs/duel/landdrop/findings.md`, commit it, and push `wip/duel-landdrop` (never feature/control-mode or
   phase-1-2-deck-analyzer). Report a recommendation for P1 and for P2.

## USER rulings from the brief (verbatim)
* *"skipping land drops is the kind of thing we can heuristically prune for many decks as there is little to no benefit
  except perhaps against discard decks and when we already have a good set of lands out. Naturally this does not apply
  to decks like Treasure Hunt except very early in the game."*
* Q3: *"The heuristic should be able to overrule the search (i.e. fully prune options so the search does not consider
  them) however all of these require supporting data and (at some point) user approval. However, if you draft a
  heuristic and it seems to work really well in testing on a sizeable set of games there is likely going to be
  something to it. However, if this is expensive some of them can go through approvals first. (so you draft them or I
  suggest them and only then we go through the testing)"*
* CLAUDE.md hard rule: "DO NOTHING MORE IS ALWAYS AN OPTION": *"This needs to stop reappearing. I say every time that it
  must always be able to do nothing to end the phase."* P2 conflicts with it as worded, so P2 is measured only and its
  adoption is the USER's call.
* NO GREEDY in the search window: *"Only heuristics in the provider are allowed to interfere with the search and there
  just to prune options."* Which land to play stays searched.
* 250K handoff: *"we shouldn't handoff at 150K ... ensure we generally end somewhere in the 250-350 range and never go
  above 400K."*

## Surprising / notes
* A `NoLandPlanDominated` hook already existed (Shadowborn INT-9), and `AppendSwlIdlePass`'s comment already expects
  the host to re-add the pass. P1 therefore needed no engine change.
* Pooled per-arm jobs share seeds, so `[nc-k]` and `[landdrop]` stderr lines could not be attributed to an arm. That is
  why the job name was plumbed in.
* The template's budgets vary by opponent (boars 40, burn 30, creature_giving 30, critter_lifegain 80, the rest 20).
  The manifests keep them.
* This run touches the 13:30-21:00 UTC window (PST), so the parent may owe the 2-hourly CronCreate status timer, because
  the subagent has no CronCreate.

## Update after handoff
Build `b1` finished with rc=0 (528/528, compiled clean), so commit 2773ecc30 compiles. The pipeline (PID 350743) has
moved on to the copy and units stages.
