# duel-s0 (WP-S0 census) handoff -- 2026-12-13

## UPDATE 2026-12-14 00:27 UTC (successor #2) -- READ THIS FIRST
* Commit **dfc00707b** (pushed to origin/wip/duel-s0): fixed the build error (test missing `core/DuelResponseHooks.h`);
  PARAMS-FIRST census traits (`ApplyCensusParams` in CardDatabase.cpp, run right after `ClassifyCensusOracle`: flash from
  the parsed keyword, `cycling_cost`/`channel_cost` -> HandAbility + hand_cost, `firebreathing_cost`/`team_pump_cost` ->
  Ability, no {T}); unit pinning that no play path reads `CardDefinition::census` (static scan of src/ for
  `(\.|->)census\b`, allowed only in duel/DuelCensus.cpp, cards/CardDatabase.{h,cpp}); `Side::census` renamed
  `census_tally` so the scan is exact. Build rc=0 (bin/HEAD.txt).
* GATES SO FAR: **U** pass, 4694/4694 test cases, 0 failed. **I** 23/23 .wins identical (parent set3 bin vs S0 bin
  with MTG_DUEL_CENSUS=1).
* RUNNING: chain.sh (PID 186220, setsid) is in its last stage: `cen/` = 63 census duels, started 2026-12-14 00:26 UTC,
  ~4.5 h on 2 lane slots. Markers: `build/scratch/duel/s0/cen/DONE` (rc), then `RESULT.txt` + `ALL.DONE` (gates.py:
  I and D lines, census line count = 2 per duel expected). Log `chain.log`.
* REMAINING: steps 3-5 below (census_report.py on cen/batch.err; write the tables into duel-stack-priority.md 1.6 / 3.9;
  commit; push wip/duel-s0; report U / I 23/23 / D identical count / tables / mixed-turns verdict).

## Done
* Branch `wip/duel-s0` (worktree `/workspaces/MagicDeckTester/.claude/worktrees/duel-s0`, from origin/feature/control-mode
  269f9cc3e). Commit **ef843fdde** (WIP, NOT YET COMPILED):
  * `src/core/DuelCensus.h`: engine hook `duelcensus::t_census` (thread-local, null outside a duel side's real turn),
    `Note(state, Ev, EvArgs)`. Events: Upkeep (end of UpkeepTail), Draw / BeginCombat / Attackers / EndStep (before the
    existing t_window sites), Blockers + Damage (Combat.cpp; Damage n=2 with a first-strike step), Cast + EtbSpell
    (ResolveStack AfterCast site), Enters (FireEtbWatchers), Landfall (FireLandfallTriggers, exact watcher count),
    Dies (OnCreatureDies, creatures only), Chapter (FireSagaChapter), Loyalty (ApplyLoyaltyAbility), Activated
    (AIEngine trailing activation pass minus SacForMana/BankManaTap/Suspend/Loyalty, deploy_via_vial, cycle site,
    Firebreathe via g_fb_activations_this_turn, PerformFetch).
  * `src/duel/DuelCensus.{h,cpp}` (added to CMakeLists): kinds, holder precheck (PrecheckOther: Y's instants/flash payable
    from sources whose projection is untapped in X's state, alt cost counts; payable hand ability; usable non-mana
    activated ability; fetch apart. PrecheckActive for X at step points), Tally/Row (open, foreign, ypre, yfetch, xpre,
    yspell, yhand, yperm, named, menu), per-turn yturns/mixed, `OnEvent` (address filter `&s == ctx.real`), `OnWindow`
    (GenericWindow: named + menu non-empty = today's searched).
  * `src/duel/DuelRunner.cpp`: install around `X.engine->RunDuelTurn(X.st)` only under `EnvOn("MTG_DUEL_CENSUS")`
    (default off); `Side::census`; `[duel-census] job= gi= active= holder= turns= yturns= mixed= <kind>=10 numbers` at
    duel end; `duelcensus::OnWindow` call in GenericWindow after BuildWindowMenu.
  * `CardDefinition::CensusTraits census` (CardDatabase.h) filled at load by `ClassifyCensusOracle` (CardDatabase.cpp,
    end of file; std::regex over oracle_text, bracket notes + reminder text stripped, line-leading keywords).
  * Deleted the dead `DecisionProvider::DuelWindow` / `DuelResponseMenu(..., vector<int>&)` / `DuelCounterResponseMenu`.
  * `test/unit/test_duel_census.cpp` (registered in CMakeLists after test_duel_wp10e.cpp).

## Running
* Build: `build/scratch/duel/s0/build.sh` (PID 162203, launched with setsid), log `build/scratch/duel/s0/build.log`,
  marker `build/scratch/duel/s0/build.DONE` (`rc=N`); on rc=0 copies mtg/mtg-test to `build/scratch/duel/s0/bin/`.
  At handoff it was still QUEUED in the lane (viewer-c15 build, Telepathy gates, viewer e2e held the slots).
* Lane settings: `--slots 2 --cap-gb 6`. The brief said --cap-gb 12, but box_lane admits only when MemAvailable >=
  slots*cap+2 = 26 GB, and the box has ~23 GB available (47 GB total, K A/B holds BOX.lock), so it would never admit.
* The parent agent's waiters (bwfst37d5 etc.) die with this agent; arm your own.

## Remaining, in order
1. Wait for `build.DONE`. If compile errors: fix in the worktree, commit, relaunch `setsid -f bash build/scratch/duel/s0/build.sh
   </dev/null >build/scratch/duel/s0/build.nohup 2>&1` (remove build.DONE first).
2. Launch `setsid -f bash build/scratch/duel/s0/chain.sh </dev/null >build/scratch/duel/s0/chain.nohup 2>&1`; waiter on
   `build/scratch/duel/s0/ALL.DONE`; log `chain.log`; results `RESULT.txt`. Chain = units (U) -> I: 23 goldfish/control
   jobs `m/id.json` (from ee_defence/gates4/gates.json) on parent `replays/set3/bin/mtg` (`idp/`) and S0 bin with
   MTG_DUEL_CENSUS=1 (`idm/`) -> D + census: `m/census.json` = 63 set3 duels (first 3 per deck by name, from
   replays/set3/manifest_plain.json, K=4) with MTG_DUEL_CENSUS=1 (`cen/`, ~4.5 h on 2 threads) -> `tools/gates.py`
   (compares idp/idm .wins; cen .wins and [duel] fields vs replays/set3/N and N.err; counts census lines).
   Parent binary validity: set3/bin src tree 8413c095 == origin/feature/control-mode:src.
3. `python3 build/scratch/duel/s0/tools/census_report.py build/scratch/duel/s0/cen/batch.err` -> per-kind and per-deck
   tables (today vs new kinds; ypre%; searched today; turns / holder-positive turns / mixed).
4. Write the measured table into docs/design/duel-stack-priority.md section 1.6 / 3.9 (replace the projection), commit.
5. Push `wip/duel-s0` (wip/* only). Report: commits, U, I 23/23, D identical count, the tables, surprises.

## Successor TODO from the coordinator (do before/with step 1 if a rebuild is needed anyway)
* The oracle classifier is census-only. Where cards.json `parameters` already encode a trait (flash keyword, cycling
  cost `cycling_cost`, channel_cost, activated-ability cost params like firebreathing_cost / tap_* / sac_* costs),
  PREFER the params; oracle text only as the fallback.
* Add a unit / static check pinning that NO play path reads `CardDefinition::census` (e.g. grep-based test that
  `.census` / `census.` appears only in src/duel/DuelCensus.cpp, CardDatabase.{h,cpp}).

## Hypothesis to check with the numbers
"Mixed turns": Y's resources barely change during X's turn, so a generic holder precheck is nearly turn-constant
(positive at all points of a turn or none). If `mixed` is a small share of `yturns`, the empty-menu fold saves little
for the new point kinds; cost control must come from menu situational prunes (target exists, lethal) -> S1/S2 costlier
than section 3.9 projects. Compare census ypre with today's `menu` (searched) at the 7 existing windows.

## Deviations
* 63 of 105 set3 duels (3/deck) to limit lane occupancy; in-process route only (the split, DuelSplit.inc, does not
  install the census).
* --cap-gb 6 (above).

## Brief rules (verbatim intent)
* Work and commit only in this worktree; push only `wip/duel-s0`. NEVER push/land feature/control-mode or
  phase-1-2-deck-analyzer (parent lands). Build with ./build.sh in the worktree, never raw cmake.
* Do NOT take build/scratch/control-mode/BOX.lock (24-thread K A/B holds it ~1.5 days). Every build / unit / duel run
  through `bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb <G> -- <cmd>` (max 2 slots/job).
  Scratch under build/scratch/duel/s0/, never the 9p tree.
* No `timeout`; no `cd X && ...` (use git -C / env -C / absolute paths); no `rm` on variable paths; no pgrep -f/pkill -f
  (kill -0 PID or DONE markers); never edit a running shell script in place (.new + mv). Detached work:
  `setsid -f bash script.sh </dev/null >log 2>&1` + run_in_background waiter.
* references/ and replay_feedback are commit-only. Engine stays heuristic-free; S0 adds no search, changes no play;
  env flags via EnvOn (coding-conventions.md). Gates: U, I (23/23), D (byte-identical, logging only).
* Commit messages end `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Never block on a question.
* Handoff at ~250K context (never exceed 400K): finish the step, commit WIP, write logs/duel/duel-s0-handoff.md, push
  wip/duel-s0, stop.
