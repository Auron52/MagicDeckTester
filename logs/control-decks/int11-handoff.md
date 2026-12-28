# int11 integrator handoff (2026-12-28)

The previous integrator stopped at ~255K context, at the coordinator's request. The full record is
`logs/control-decks/int11-integration.md`, on the same branch. It covers the picks with hashes, every conflict
resolution (sections 2.1-2.13), the lever table (3), the builds (4), the fixes per branch (5), and the deferred
validation (6, including 6.4 for phase 2). Read it first.

## State

* `wip/ctl-int11b` (worktree `.claude/worktrees/ctl-int11b`) = phase 1 + phase 2, all merged (cherry-pick only, no
  merge commits). Tip: see `git log` (the handoff commit sits on top of bc4a6ba88, the integration-doc commit).
* `wip/ctl-int11` (worktree `.claude/worktrees/ctl-int11`): fast-forwarded to wip/ctl-int11b after int11c finished
  (see below). In ctl-int11, the uncommitted section-6 draft of int11-integration.md was carried into int11b
  first (byte-identical), then dropped there, so the fast-forward could run.
* Merged: phase 1 is fetchhold, rootkey, hiddenhand and 8rack, plus the Liliana correction and the 8rack fixes
  (tip 0eba93017). Phase 2 is cards4 34edae9fc; delver a2e424a06..ea8da0265; indestructible f3ea71424..cf14c1808;
  discardld 6307be4db..4916e6123 and int11 ae20ecf8a; gorgons a428b37a9..ff35f2176; KEEPCOND ON and bit-field tests
  eff719b8a; doc bc4a6ba88. Source-to-int11 hashes are in integration doc section 1 / 1b.

## Builds

* int11a: full build=0 (the tests were useless, cards.json failed to load). Box-lane rerun: 5991 cases, 6 failures,
  all fixed in code since.
* int11b: incremental, test-only.
* int11c (tree 3de00cadc, phase 1 + all 6 fixes): build=0 test=0 (5991/5991).
* int11d: the ONE build of the full merged tree (phase 1 + phase 2, tree bc4a6ba88), LAUNCHED 2026-12-28 from ctl-int11
  after the fast-forward (pid 3140436; nohup output build/scratch/int11/burst_int11d.nohup):
  `nohup setsid bash /workspaces/MagicDeckTester/build/scratch/duel/stage3_stack/burst4.sh /workspaces/MagicDeckTester/.claude/worktrees/ctl-int11 int11d test &`
  Marker: `build/scratch/duel/stage3_stack/burst_int11d.DONE` ("build=RC test=RC"). Logs:
  `burst_int11d.build.out`, `burst_int11d.test.out`, `burst_int11d.log` in the same dir.
  Phase 2 has never been compiled. Expect compile errors. The likeliest sources:
  * bit-field reference binds: Permanent `monstrous` / `petrified` / `petrification_counters` / `tez_animated_44`, and
    Player `emblem_copy_red_is` / `emblem_artifact_tap_draw` used through `auto&` / `std::min` references;
  * the static_asserts in Dominance.h: sizeof(Permanent)==344, sizeof(Player)==256, sizeof(GameState)==2256 (a 38-bit run
    in Permanent; GameState::duel_reaper_scries took pad byte 943);
  * `std::int16_t named_recast_casts` narrowing at its assignment sites;
  * overload resolution between the two `oppdiscard::OwnerChoiceDiscard` signatures (7 args with a bool = 8rack's body;
    5/6 args = the activation-shaped wrapper).

## int11c result

`build=0 test=0`: 5991/5991 test cases, 3953363 assertions, SUCCESS (tree 3de00cadc = phase 1 + all six 8rack fixes).
Phase 1 is green. Record it in integration doc section 4 (not yet there).

## What remains, in order

1. Wait for burst_int11d.DONE (the coordinator watches it). Fix the compile errors in place in ctl-int11, commit, and
   rebuild with a new tag (int11e, ...) via burst4.sh. Never use raw cmake or ./build.sh. Do not edit ctl-int11 while a
   burst is queued or building.
2. Unit failures: rerun small through `scripts/box_lane.sh --slots 1 --cap-gb 8 -- env -C <tree> ./build/Release/mtg-test
   [-tc=...]`. cards.json is read at runtime, so a data fix needs no rebuild. Fix them, rebuild, and repeat until build=0 and test=0.
3. Push wip/ctl-int11 (and wip/ctl-int11b) after each consistent step. Only wip/* branches.
4. Add the int11d (and later) results to integration doc section 4, and any new fixes to section 5.
5. FINAL:
   * write (do NOT run) `build/scratch/land1228/17-smoke_int11.job` and `18-regr_int11.job` (the dir does not exist
     yet). Shape:
     `# comment` then
     `env -C /workspaces/MagicDeckTester/.claude/worktrees/ctl-int11 env MTG_PGO=0 bash test/regression.sh --smoke`
     (no `--smoke` for regr). NO --accept;
   * copy the green binary to `build/scratch/land1228/bin/mtg`;
   * report: the picks with hashes, conflicts and resolutions, build and unit results, fixes per branch, the flag table,
     the deferred-validation section path, and that the job files are ready for prio_run.

## Parent decisions (verbatim, as sent by the coordinator)

* (a) "Self-target prunes default to OFFERED until the USER agrees: Liliana of the Veil -2/-6; Liliana Vess +1 at
  ourselves (DLD-2); Consuming Vapors at our own creature (DLD-5); 8 Rack's discard self-target (already offered). When
  the two branches' hook defaults disagree, take the permissive one. Keep each prune switchable."
  Applied as MTG_EDICT_SELF_PRUNE (default OFF) and MTG_VESS_SELF_PRUNE (new, default OFF).
* (b) "MTG_DUEL_NC_KEEPCOND defaults ON (was OFF)." USER ruling, verbatim: "Mulligans must be taken into account when
  modelling the opponent's hand; revealed cards must be tracked." 4x-nckeep becomes a defect check only.
* Phase-2 brief rule: "DO NOT touch the ctl-int11 worktree while burst int11a is queued or building: no edits, no rebase, no
  cherry-picks ... one build after everything is merged, via burst4.sh with a new tag. Fix compile errors in place and
  rebuild; nothing else runs per agent."

## Other USER rulings carried by the brief (verbatim)

* "Ideally if we do some CPU work it would be on a combined branch. (at the end)"
* "there is little to no reason to handle these separately when it comes to the CPU. Inference yes, we want to do as
  much as we can in parallel, but we only have one CPU."
* "what we are optimizing for here is not the same as goldfishing. We should be optimizing for win% not win turn."
* "against burn we should be using basics whenever possible. (as long as it doesn't mess up our mana)"
* "Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling."

## Rules recap

Builds go only through burst4.sh (nohup setsid). Never use `timeout`, pgrep -f or pkill -f. Never `cd X && ...`. Prefix git
with `-c gc.auto=0 -c maintenance.auto=false`. No merge commits. Never touch references/, the primary checkout,
feature/control-mode, phase-1-2-deck-analyzer or main. Change no flag defaults beyond (a)/(b). logs/ is gitignored,
so commit with `git add -f`.

## Deferred validation

`logs/control-decks/int11-integration.md` section 6 (6.1-6.3 phase 1, 6.4 phase 2).
