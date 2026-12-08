# WP6 handoff (cross-side triggers by param scan, G7) -- 2026-12-08

Worktree `.claude/worktrees/duel-wp6`, branch `wip/duel-wp6` (NOT pushed yet). Brief: parent session 9343bb0f; recipe
`logs/duel/audit2/WP_BRIEF.md` (primary checkout), rulings `logs/duel/audit2/RULINGS.md`; spec = this branch's
`docs/design/duel-audit-round2.md` section 1, rows R2-26..R2-29 (sec 2.5), G7 (sec 4), WP6 row (sec 5).

## Base (deviation, surfaced to parent)
Parent said "origin/feature/control-mode (tip 563018c70)". origin/feature/control-mode is actually at 0ac96ba5a, which does
NOT contain 563018c70 (it holds only docs commits on top of ad0f13ef3; no src change). 563018c70 is on
origin/wip/duel-integration-next. I branched from **563018c70** (the stated intent). Expect a rebase later.
Old-arm binary provenance: `563018c70:src == 263485bb5:src == 182cfc1a3ded` (wip/duel-wp14-liveonly); the binary
`build/scratch/duel/wp14/ablation_liveonly/mtg.liveonly.release` (mtime 12-07 18:45) predates the last src commit
c37e03be7 (18:51) so it was built from the WIP that became it -- not provable from the binary. Planned check: the A/B
includes 30 unaffected burn jobs; if NEW == OLD byte-for-byte on those, old binary == base src on those paths.

## Commits
* `bfed10fb1` WP6 WIP -- all code + unit test file + CMake entry. **UNBUILT / UNTESTED at commit time.**

## What is implemented (all in bfed10fb1)
* `src/cards/CardDatabase.{h,cpp}`: new derived byte `CardDefinition::duel_cross_side` via `DuelCrossSideFromJson`
  (key whitelist: kWatch = on_cast_trigger_damage, land_tap_damage_each_player, each_player_draw_cap_per_turn,
  any_creature_enters_lifegain, opp_creature_enters_life_loss, any_creature_enters_self_counters_power,
  opp_dies_life_loss, endstep_sac_if_no_creatures; kInert = on_cast_trigger_max_mv, on_cast_trigger_any_mv,
  own_creature_enters_lifegain, etb_opp_creatures_debuff, ping_all_cost, ping_all_amount, protection_from_colors;
  template custom/vanilla_creature only). Qualifies exactly: Massacre Wurm, Pyrohemia, Auriok, Soul/Essence Warden,
  Soul's Attendant, Suture Priest, Hamletback, + the old E3 four.
* `src/duel/DuelChannel.cpp`: `CrossSideCard` = old test || duel_cross_side; `ArmCrossSide` sets
  `deck_has_creature_enter_watcher` for cross-side enter watchers; `Snapshot` copies `copy_printed_name` (Image);
  `Diff` sends new `MsgKind::Counters` (+1/+1 counters on a present projection; Hamletback); `Apply` handles Counters
  (AddPlusCounters) and sets quiet markers: `g_duel_quiet_entrant` around Gift / Return (and in `ReturnUnlinked`),
  `g_duel_quiet_dead` around Destroy/Exile/Bounce/Tap/Sacrifice/Dies ApplyOwnerOp. Header: enum + docs.
* `src/core/SpellEffects.h`:
  - "DUEL CROSS-SIDE WATCHERS" block before `FireCreatureEnterWatchers`: thread_locals `g_duel_quiet_entrant/dead`,
    `IsDuelProjectionNumber`, `DuelProjectionWatchesEntrant` (projection watcher sees only ACTIVE-player entrants and
    not the replayed one); wired into `FireCreatureEnterWatchers` (R2-28, Wardens/Suture/Hamletback).
  - `FireOppCreatureDies` skips projection watchers; new `FireProjectionOppDies` called from `OnCreatureDies` for every
    creature death (R2-26 EE's-turn case; skips g_duel_quiet_dead); new `FireSbaProjectionDies` (a projection dying by
    SBA in the active state fires the active side's REAL Wurm -- the Wurm-owner's-turn case) wired into
    `SweepZeroToughnessSba`, `SbaKillDeadCreatures`, and `GameEngine::CheckStateBasedActions` (GameEngine.cpp).
  - `PerformEndStepNoCreatureSacrifice`: `NoteDuelLeave(Sacrifice)` (R2-27; def-present Pyrohemia projection now found).
  - `SacrificeTargetedImageCopy` (R2-29) before `DestroyUpToArtEnchPin`; called in `FadeExilePermanent` (Wave, all
    routes incl. duel responses), `ResolveEtbExileNonlandUntilLeaves` (O-Ring), `ResolveDestroyUpToArtEnch` (FoV).
* `src/ai/TurnSolver.cpp` `ProjectEnterLifegain`: same projection-watcher skip (lockstep).
* `src/duel/DuelRunner.cpp`: `InExile` helper; the two Wave-response sites clear `ex.proj` when the target was
  sacrificed (not exiled) so `ApplyResponses` parks nothing.
* `test/unit/test_duel_wp6.cpp` (+ CMakeLists entry): 8 cases -- key scan; Wurm drain on EE's own death (SBA + own
  destroy; two Wurms = 4; own-side death = 0); Wurm-owner's-turn SBA death drains once and the Apply replay is quiet;
  Pyrohemia at EE's end step -> Sacrifice msg -> owner graveyard (control: a creature keeps it); Auriok+Warden+Suture+
  Hamletback on an EE entrant (life 22/19, Counters 3 cross) and quiet for player-1 entrants; gift quiet / its 0/0 death
  drains; Wave on Image copy sacrificed (counter spent, no exile) vs real Adept exiled; O-Ring and FoV on an Image.
  Tests were written before any compile: expect to fix small API slips.

## NOT done (decision taken, surface to parent/USER)
* **Tectonic Giant** ("becomes the target of a spell an opponent controls", EE's FoV under Enchanted Evening): NOT
  implemented. Mode A/B is GNT's choice (needs the WP4 defender-choice route, a fixed pick would be a heuristic), and
  mode B needs an owner-side impulse-exile message. LOW. Default taken: leave unmodelled, report.
* cards.json oracle notes (Phantasmal Image "PARTIAL ... unreachable") NOT edited (keeps cards.json identical to the
  old arm). Update later if wanted.

## Running job
* Lane build: `bash scripts/box_lane.sh --slots 2 -- env -C .claude/worktrees/duel-wp6 ./build.sh release -- --target mtg mtg-test`,
  shell PID 2116512 (box_lane 2116513), log `build/scratch/duel/wp6_build1.log` (appends `rc=N` at the end), was at
  [12/499] -- fresh build dir, 2 slots, expect 1-2 h. Started from the WIP now committed as bfed10fb1 (same content).
  Do NOT rebase/edit src while it runs. Wait with a run_in_background `while kill -0 2116512; do sleep 60; done`.

## Build status (update)
The lane build of bfed10fb1 FINISHED rc=0 with no compile errors (log build/scratch/duel/wp6_build1.log, [499/499]).
Step 1 below is therefore done except the freeze copy; start at the copy, then units.

## Remaining, in order
1. Build finishes -> fix compile errors (rebuild in lane). Then `cp .claude/worktrees/duel-wp6/build/Release/mtg
   build/scratch/duel/wp6/bin/mtg` (freeze).
2. Units: `build/Release/mtg-test` -- WP6 cases (`-tc="Duel WP6*"`) then full suite. Fix, commit.
3. Identity: `bash build/scratch/duel/wp6/ident.sh` (lane, 2 slots; old = mtg.liveonly.release vs new frozen;
   manifest `build/scratch/duel/wp6/identity/manifest.json` = WP5's 20 gf/ctrl jobs + gf_Creature_Giving + gf_Giants;
   result `wp6/identity/identity_result.txt`, marker `ident.DONE`). Expect changed=[]; any move must be explained.
4. A/B NEW arm: `bash build/scratch/duel/wp6/ab_loop.sh` (run_in_background). Manifest
   `build/scratch/duel/wp6/ab/manifest.json` = all base9 jobs (same names B9__...) of creature_giving, critter, giants,
   merfolk, pd (750) + first 30 burn jobs (unaffected control); cards `wp6/ab/cards.json` (= base9 cards, md5
   2221e715...); cwd = the wp6 worktree; `MTG_RSS_CAP_GB=34 flock build/scratch/control-mode/BOX.lock`, --threads
   $(nproc) (=24 here), --resume loop; markers `wp6/ab/DONE` / `wp6/ab/STOPPED`; merged `wp6/ab/batch.err`. Waiter on
   the markers; BOX.lock may be held by another A/B (queueing expected).
5. Pair: `python3 build/scratch/duel/base9/compare.py build/scratch/duel/wp14/ablation_liveonly/full/batch.err
   build/scratch/duel/wp6/ab/batch.err` (OLD = integration candidate, all 2350; pairs by job name) -> per-deck EE
   delta, se, sign counts. Burn control must be identical. Expected direction (WP6 row): down vs CG/CL, up vs PD/MER.
6. Replay 2-3 moved games (job JSON from the manifest, single job, `--game-log-dir`, log on) to confirm the moves come
   from the new triggers (Wurm drains, Warden gains, Image sacrifice, Pyrohemia).
7. Update this branch's `docs/design/duel-audit-round2.md` R2-26..R2-29 + WP6 row (DONE, commit, A/B numbers;
   Tectonic Giant open). Commit, `git -C .claude/worktrees/duel-wp6 push -u origin wip/duel-wp6` (only this branch).
8. Final report <= 15 lines.

## USER rulings relied on (verbatim, from RULINGS.md)
* "I suspect there are a lot of these kind of limitations in the engine or in card implementations that do not work
  well in 1v1. We should analyze and fix all of them."
* A4: "Yes, they should both act as duel decks, which means that technically Mill should be able to counterspell or
  kill things. We should work to make that work well."
* (Defender's choices belong to the defender: "Right, the opponent must choose for Annihilator." -- the reason
  Tectonic Giant's mode was not given a fixed pick.)

## Measurements so far
None (nothing built yet). Anchor for context: EE should win >50%, ~60% vs creature decks.

## COMPLETED 2026-12-08 (successor agent)
* Build clean on first compile (the WP6 test file was missed by the first configure; an incremental lane rebuild added it).
  Frozen: `build/scratch/duel/wp6/bin/mtg`.
* Units: WP6 8/8 (115 assertions); full suite 4563/4563 (3,728,684 assertions).
* Identity: 22/22 goldfish/control byte-identical (`build/scratch/duel/wp6/identity/identity_result.txt`).
* A/B (`build/scratch/duel/wp6/ab/`, 780/780 in one iteration, ~1 h): Burn 30/30 byte-identical. EE: CG -0.013 (se 0.019,
  3/5), CL +0.007 (se 0.020, 5/4), GNT 0 (146/150 identical), MER +0.007 (se 0.007, 1/0), PD +0.007 (se 0.007, 1/0);
  total +0.001 (se 0.006, 10/9).
* Replays (`build/scratch/duel/wp6/replays/`, traces under old|new/trace): CL e003_g17n T6 Warden+Auriok +4 on EE's
  Opalescence entrants; CL e017_g12 T2 choice change with Soul's Attendant out; CG e002_g17 T1 fetch change (forecast).
* Docs: duel-audit-round2.md R2-26..R2-29 + WP6 row/paragraph. Pushed wip/duel-wp6.
