# W1-1 handoff 4 (agent #3) -- 2026-12-25 ~04:00 UTC

Supersedes `w1-1-handoff-3.md` for state; read that file for the E7 / (b) background, the parent rulings on Q1-Q6 and
the USER rulings (copied verbatim again below). Worktree `/workspaces/MagicDeckTester/.claude/worktrees/control-w0`,
branch **`wip/ctl-w1`, pushed at 3174e7653**. Nothing at or before 39638cb25 was rewritten; new commits only.

## Done (commits on top of c98c927db, all pushed to origin/wip/ctl-w1)

| hash | what |
|---|---|
| 54b72b421 | `test/viewer_linebuild_check.js`: Sea Gate Oracle's `dig_take_one` prompt IS a dig; the not-a-dig wording guard rejected it while the same check required "top 2 cards" (self-contradiction). `node test/viewer_linebuild_check.js` rc 0 (coordinator's P6 finding). |
| f1685979c | Unit fixes, tests wrong: w1f Azami/Trisk `idle_kept` read EnumerateMainPlans (base list; with the drop spent it has no pass) -> read a root's list (`NcRootPlansForTest`, which appends the pass); w1f byte-identity guard: CollectActions emits single-emission modes whatever the pool (affordability is the subset enumeration's test) -> guard = only Trisk emits PayDraw and no plan carries it without mana; etb_choice E5 duel Vial put: the Vial had no projection in X so `Unusable()` hid it -> project it; etb_choice Channeler: Brinelin's "may" form keeps the passive fold in the duel since 39638cb25 -> the stale CHECK was inverted. |
| a25c73517 | **Memory blowup fix** (engine, TurnSolver.cpp `AppendRaggaInstanceVariants`) + w1c `OnePlan` fix (tests wrong: an unpinned plan's breakpoint continuation is greedy, so it re-cast the Boomerang-bounced AEthermage / played the cycled-into or Islandcycled Island; now `bp_choice = kBpEmptyChoice, bp_all = true`). New unit case "W1-1 instance fan: past the free allowance clones are priced; unlimited emits every tuple" (test hook `RaggaInstanceFanForTest`, no header). |
| 3174e7653 | E7 test re-base (CI at c98c927db + r3 failed them under MTG_HAND_CYCLE_SEARCH 1/2; pass at 0): `Dig searched choice: MTG_TH_DIG_PRUNE=0 ...` (cycle = seed plan, pass keeps the land; old twin shape asserted under pinned mode 0) and both `Fluct drawn land` cases (E7 has no in-plan chain; walks seed -> seed -> "drop Capital City + cast Stinger" -> seed at successive roots; mode 0 keeps the hook-iff check). All 6 pass at modes 0, 1, 2. |

### Memory blowup: root cause and fix
- Repro (v1 binary, `DU__W1Wizards__StompySurprise__B` alone, 1 thread, under gdb): RSS 0.2 -> 5.6 GB in ~4 s at 160 s,
  inside Stompy's forecast of the Wizards turn (PlayForecast -> FSLineWin -> SimulateToEnd -> SolveWithLookahead ->
  ApplyPlanDirect -> BpEnumEntryFor -> BpDeriveContinuationList -> EnumeratePlansWithLand -> AppendSubdecisionAxes ->
  **AppendRaggaInstanceVariants**, cloning Plans). Breakpoint census: ~4,700 fans with 2-4 instances (w 5-14, mostly
  w=9 inst=2) in one decision, the `extra` vector at ~1.3 GB of Plan objects. Repro scripts/outputs:
  `build/scratch/ctl-w1/blowup/{repro.sh,repro_bp.sh,wizB,wizB_bp}`.
- Cause: the per-instance target fan (Raggadragga / Hullbreaker / Brinelin, and since W1-1 B Aether Channeler's
  mandatory bounce mode) is eager and unbounded: prod(w)-1 clones per base plan, summed over thousands of base plans
  (4 Channelers, cast + Vial put, Naban doubling), and in the duel `w` also counts the opponent's nonland permanents.
- Fix (a price, not a cut): in one list, each clone past `kInstanceFanFreeClones` (4,096) costs one decision unit
  (`unitsite::kPlanPrice`) and is admitted while `g_decision_budget` lasts; no decision budget (b0 / no frame) -> never
  read, every tuple emitted. Under the allowance nothing changes (existing decks byte-identical unless a list passes
  4,096 clones under a finite budget; smoke will show).
- Verified: the same job on the fixed binary finished (536 s, peak batch RSS ~5.4 GB with two duel games in flight,
  well under the 12 GB cap; plan cache ~1.6-1.8 GB).
- **OWED / disclosed:** at an unlimited budget such a board still materialises the whole fan (a b0 Wizards duel could
  exhaust memory). The real fix is to hold these clones in the lazy clone layout (PbLazyLayout), as the Ulamog fan is.
- Perf note: Wizards duel games are slow (536 s Stompy B; 2,689 s vs Cyclone B at max_turns), within the existing
  duel range (IDD rows 107-1306 s) but at the slow end. A 400 s perf sample of the fixed binary is flat
  (ComputeLordBonus ~12% self, operator new 4%, no branching hotspot): `build/scratch/ctl-w1/blowup/perf_du/report_*.txt`.

### Results so far
- **W1-1 units on the r3 binary (a25c73517 code): 65/65 cases, 7,406 assertions, 0 failed** (`val_v3/unit_w1.out`).
- **Goldfish probes (16 games, r3): all finished, no RSS issue.** 13 at T6, ProbeUW__0 T11 (271 s, 2.18 M units),
  ProbeUW__2 T8 (550 s, 4.74 M units -- slow, worth a look), ProbeUW__6 T7. `val_v3/probe_gf/batch.out`.
- **Viewer audit WITH sweep (40 games each, r3 binary, scratch profile `build/scratch/ctl-w1/probe_default.profile.json`
  = `{"version":1}` since the probe decks have none): both decks 5h PASS** (`viewer_audit_W1_Wizards.out`,
  `viewer_audit_W1_Probe_UW.out`). Advisory only: Step Through / AEthermage / Lorien typecycling "search" text (carry
  the deferred note).
- `node test/viewer_linebuild_check.js`: rc 0 after 54b72b421.
- Duel probes: running (2 of 20 done at ~04:00).
- The Sea Gate Oracle "no Wizards provider EtbDigPick policy" RED-FLAG still prints (informational; lands with the
  Wizards provider at routing integration, per the brief).

## RUNNING (started by agent #3; leave them)
- **Chain** `build/scratch/ctl-w1/launch3.sh` (PID 680482, nohup) -> lane admission (box_lane PID 686185, 2 slots,
  cap 12 GB) -> `probe3.sh` (PID 686204): froze `val_v3/bin` (r3 binary; `val_v3/HEAD.txt` says c98c927db because it
  was copied before the commits -- the code is a25c73517's), W1-1 units gate (passed), GF probes (done,
  `val_v3/GF.DONE`), **duel probes** (`val_v3/probe_du/`, marker `val_v3/DU.DONE`), then **`post2.sh` unchanged**
  (it re-copies `<wt>/build/Release` = r4 = 3174e7653: same engine code as r3 plus the re-based tests; markers
  `val_v2/UNITS.DONE`, `IDENT.DONE`, `SMOKE_M2.DONE`, `SMOKE_M0.DONE`, `SMOKE_M1.DONE`, `POST2.DONE`), then
  `val_v3/PROBE3.DONE`. Projection: duel probes 3-7 h more (games 9-45 min, 2 threads), then post2 ~3.5 h.
  If the chain is killed: relaunch `nohup bash build/scratch/ctl-w1/launch3.sh &` after deleting nothing (it re-freezes).
  It was nohup'd from this agent's shell: a TaskStop on this agent may kill it (memory note TASKSTOP-KILLS).
- CI: run 51709547079 (a25c73517) in progress, 51710426048 (3174e7653) pending; watcher output
  `build/scratch/ctl-w1/ci_51710426048.out`. The previous wip/ctl-w1 run (c98c927db) FAILED on exactly the unit cases
  fixed above (9 W1-1 + 3 E7 re-base); expect green. Check: `gh run view 51710426048` (use `--interval 60` if watching).

## REMAINING, in order
1. When `val_v3/DU.DONE`: read `val_v3/probe_du/batch.out` (20 games; any rss-cap abort or degenerate game is a
   defect); report digests/outcomes.
2. When `val_v2/POST2.DONE`: attribution as in handoff-3 item 3 (smoke_M2 vs GT: E5 + E6 + (b) + the fan price;
   M0 vs GT on cycler decks = "lands without E7"; (b) alone = M2 vs M0; E7 alone = M1 vs M0; Fluctuator E7 cost =
   `units=`/`cpu=` of fluctuator rows M1 vs M0). Also identity: `val_v2/id_after` / `dd_after` digests vs
   `val_v1/id_after` / `dd_after` (expected identical: the fan price needs > 4,096 clones in one list under a finite
   budget; the test-only commits cannot move play). Full `mtg-test` result in `val_v2/unit_all.out`.
   **Accept NO ground truth.**
3. `{"Wizards","Wizards"}` routing case in test_pirates_provider.cpp: only once `decks/Wizards` exists (not yet).
4. OWED engine items (report to the USER/parent, not done): lazy-layout the instance fan (unlimited-budget memory);
   the slow ProbeUW__2 goldfish game (4.7 M units at b20) and the slow Wizards duel turns.

## Integrator first-compile notes
- New in TurnSolver.cpp (file-local, before its first use): `kInstanceFanFreeClones`, `AppendRaggaInstanceVariantsWith`
  (the old `AppendRaggaInstanceVariants` now forwards with `g_decision_budget`), and the non-static test hook
  `RaggaInstanceFanForTest` (declared in test_wizards_w1c.cpp only). Compiled clean on Linux (r3/r4); Windows pending CI.
- test_dig_searched_choice.cpp now declares `extern int g_hand_cycle_mode_test;` (as test_wizards_w1c.cpp does): delete
  both with the MTG_HAND_CYCLE_SEARCH selector once the USER rules on E7.

## Parent rulings (binding, from handoff-3, unchanged)
Q3 price shape done (ecec15e70); Q4 comment (8f2e3e650); Q2 unchanged; Q5/Q6 out of scope; Q1 = USER question, keep
E7 droppable, selector default 2, measure, no GT accept. Constraints: no --accept; push only wip/ctl-w1 / backup/*;
no raw cmake / timeout / pgrep -f / pkill -f / `cd X &&`; no rm on variable paths; lane for builds/units/games (<= 2
slots); never take claude_box.lock or control-mode/BOX.lock; no src edits while a build runs; handoff at ~250K.

## USER rulings (verbatim, binding)
- Legend rule (Wizards, Archmage of Echoes token copies): "Yeah, I think it's fine to just keep the card when you have
  a legend. I don't think there is any benefit to keeping the token in the deck." / "Technically that should probably
  be a provider prune rather than a forced decision, though, since it is possible some other deck could have a reason
  to keep the token." -> engine offers both; only WizardsProvider restricts to the card.
- No greedy pick inside the search window: heuristics live only in a DecisionProvider, only to restrict or order;
  "do nothing more" is always an option; a lossy prune needs data + the USER's agreement, so a NEW prune ships default
  OFF unless it is a sound fold.
- Q20 default (cycling): new decks are searched; E7 converts existing decks.
- The USER's 2026-09-29 generic dig ruling: *"that would be mostly just when using clairvoyance. I believe a
  non-clairvoyant engine would not want to do so (or only very rarely)."* and *"We shouldn't cycle when we have a lot of
  useful things in hand"*, *"It's mostly to find something useful when you have none."*
- USER 2026-10-14 (Treasure Hunt): a dig prune is fine in the provider "if the deck desires it"; "the deck wants its dig".

## Open USER questions (default taken)
1. E7 vs the 2026-09-29 dig ruling (parent asking): default mode 2 = (b). Measurements pending (post2).

## Marker states at agent #3 stop (03:42 UTC)
`val_v3/GF.DONE` present; duel probes 2/20 done (`DU.DONE` absent); no `val_v2` markers yet; CI 51710426048 still
pending. launch3.sh chain left running for agent #4.

## CI result (arrived after stop) -- RED, Windows only, 3 cases / 5 assertions
Run 51710426048 (3174e7653), full suite 5065/5068 pass. Failures (all pass on Linux r3/r4 at modes 0/1/2 -- a
Windows-vs-Linux divergence, so suspect order/hash-dependent enumeration, not the test logic):
- test_dig_searched_choice.cpp:308 gi1106 "cycle now": CHECK_FALSE(InHand(s, "Zagoth Triome")) -- the seed plan did not
  cycle on Windows (same failure at c98c927db; passes on Linux).
- test_fluctuator_order.cpp:460 CHECK(found) x4 -- the E7 walk (both draw orders, hook 0/1) found no
  "drop Capital City + cast Stinger" plan on Windows.
(At 06:57 UTC: duel probes 9/20 done; DU.DONE and val_v2 markers absent.)
FIRST JOB FOR AGENT #4 (red CI = pivot): find why these differ on MSVC (e.g. the HandCycleSeedGateOpen read, a
std::hash / unordered iteration order, or an uninitialised Plan field) -- the engine behaviour, not just the test.
