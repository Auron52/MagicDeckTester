# W1-1 handoff 3 (Wizards + typecycling + bounce, E5/E6/E7) -- 2026-12-24

Supersedes `w1-1-handoff.md` (read that one too for the per-card status, the sub-batch history, and the original
open-questions text; everything still true there is not repeated here). Written on the parent's 250K handoff request.
(There is no `w1-1-handoff-2.md`; the parent asked for this file name.)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/control-w0`, branch **`wip/ctl-w1`**, **pushed at c98c927db**.
**Do NOT rewrite 39638cb25 or anything before it**: four write-ahead agents (W1-2, W1-3, W1-4, P1a) branch off it and
are cherry-picked onto the validated tip later.

## Done (this agent)
1. **First build: clean.** The parent's 10-job burst build (`build/scratch/ctl-w1/build_burst.out`) finished at
   21:15 UTC, rc=0, **no compile errors, no fixes needed**. Binaries at `<wt>/build/Release/{mtg,mtg-test}` were built
   from **39638cb25**.
2. New commits on top of 39638cb25 (all pushed):

| hash | what |
|---|---|
| ecec15e70 | **Q3**: the Naban + Archmage ETB-pin fan cap is now a PRICE, not a cut. Past 128 combinations: stage 1 = each instance alone (the old list, kept as the admission order), stage 2 = every joint tuple in odometer order, each priced 1 decision unit (`unitsite::kPlanPrice`) and admitted while the decision budget lasts. `g_decision_budget == nullptr` or Unlimited -> the full cross product (the MTG_EQUIP_ROUTE_NODE_UNITS shape). Test hook `EtbInstanceTuplesForTest` (no header). New unit case "W1-1 per-instance pins: the 128 fan cap is budget-staged" (unlimited / large / spent / under-cap). Disclosed: at unlimited budget the worst case (6 instances, Sage-width looks) is ~8^6 tuples -- bounded, and only with two Archmages + Naban out. |
| 8f2e3e650 | **Q4**: comment only, `src/ai/DecisionProvider.h` `EtbModalBounceMayHaveTarget` + the EtbChoiceCandidates branch: the goldfish restriction is a sound weak-dominance fold (a passive opponent's permanent bounced is a no-op for turn-to-win; token and draw add something; token is always there), and it does NOT apply in the duel (DuelBase `SearchesOpposingEtbTargets()` = true: opposing permanents count, the mode is offered, BounceTriggerLegal keeps them for the mandatory instance). Confirmed by code reading; a duel probe of the mode has not been run. |
| 43ae137c1 | **E7(b)** + temporary selector **`MTG_HAND_CYCLE_SEARCH`** (see the E7 section). New unit case "W1-1 E7(b): ..."; the existing "W1-1 E7" case is pinned to mode 1. |
| c98c927db | `tools/play/DECISIONS.md` rows: Sage of Epityr's no-shuffle reorder (A) and Thassa's Oracle's keep-on-top dig (D). |

**None of ecec15e70 / 8f2e3e650 / 43ae137c1 is compiled yet** -- that is the queued r2 rebuild (below).
8f2e3e650 touches DecisionProvider.h (~98 TUs), so r2 is a large incremental build on 2 lane slots.

## E7 / the parent's (b) amendment -- findings
- **(b) is NOT already searched on the base.** On acdce2a69, inside the window, a non-Cyclone deck's in-window legacy
  dig loop (`ApplyPlanDirect`, `while (dig_choice == 1 || ShouldConsiderDig(state))`) picks its source with ONE
  `ResolveProvider(state).SelectDigSource(...)` call per iteration: the first affordable hand cycler in hand order
  (GenericProvider -> `::SelectDigSource`), or Fluctuator's own ranking. The dig/no-dig decision is searched
  (MTG_DIG_SEARCHED_CHOICE no-dig twin, plus dig-while-affordable for DigDecisionSearched decks), but WHICH of several
  distinct cyclers is a greedy pick. So (b) was implemented.
- **Shape of (b)** (commit 43ae137c1): E7's seeds (one per distinct hand cycler), but a PLAIN hand-cycle seed cycles
  only where `HandCycleSeedGateOpen` holds: the provider's `ShouldConsiderDig` read at the seed's own apply position
  (after the plan's casts -- where the legacy loop asked it, so "cast Birds, then cycle the Triome" stays findable;
  a gate read at the enumeration root would have lost exactly that line, see test_dig_searched_choice's Birds case), or
  the provider is CyclesAreSearched (Cyclone) or DigDecisionSearched (its searched dig-while-affordable world already
  ignored the gate: Fluctuator, Auras, Dragons ...). Typecycling is never gated. Rollout = `cycle_chain_step`; executor
  = `AIEngine::UseSurplusLandAbilities` uncommitted seed path; one reader. A refused seed applies as its no-seed twin
  (post-apply dedup drops it) -- some wasted enumeration, disclosed.
- **Selector `MTG_HAND_CYCLE_SEARCH`** (TurnSolver.cpp `HandCycleSearchMode()`, `EnvInt`, default 2; unit-test override
  `g_hand_cycle_mode_test`): **0 = pre-E7 byte-identical** (every E7 site gated: seeds, ComputePlanTraits hold, the
  in-window sac-only restriction, the DigOfferFor collapse, the executor stop), **1 = E7 as written (d618bc1fd)**,
  **2 = (b)**. It is a temporary measurement device: delete it once the USER rules, keeping the chosen shape.
- **Dropping E7 cleanly:** `git show d618bc1fd | git apply -R --check` succeeds at the tip, and no commit after
  d618bc1fd references any E7 symbol (checked). To land without E7: drop d618bc1fd AND 43ae137c1 together (or set the
  selector default to 0). NOTE: d618bc1fd touches `SpellEffects.h` (a byte-identical split of `::SelectDigSource`),
  so a revert is a full rebuild; the selector at 0 gets the same play without one.

## Validation v1 (binary built from 39638cb25, i.e. W1-1 as handed over: E7 ungated, no Q3/Q4/(b))
Ran 00:2x-00:30 UTC (2026-12-25) in one lane admission; outputs `build/scratch/ctl-w1/val_v1/`. **The binary is
39638cb25's** (frozen before r2 started; `val_v1/HEAD.txt` says c98c927db only because commits landed meanwhile).
- **Goldfish identity (W0's 12-game set): ONE digest moved, `ID__Hinata__4242002` c0f985a098952b7e -> c74888c97f520a7f
  (avg 5.0000 both).** Attribution: E6 (Preordain's cast scry), the only expected mover. Every other row identical,
  including Cyclone (CyclesAreSearched, so E7 leaves it alone), Merfolk (Vial, no ETB-choice creature: E5 inert),
  StompySurprise, MidrangeBurn, and the two IDD duel rows.
- **Duel identity (10 games, small set, both seats): all 10 digests identical.**
- **W1-1 units (`mtg-test -tc='W1-1*'`): rc=1, 7304 assertions, 12 failed in 9 cases** (`val_v1/unit_w1.out`):
  1. test_wizards_etb_choice.cpp:387 "W1-1 E5: a duel end-step Vial put of Trufflesnout is one option PER MODE" --
     `REQUIRE(puts.size() == 2)`, got 0 (no end-step Vial put offered at all).
  2. test_wizards_etb_choice.cpp:571 "W1-1 Aether Channeler: a provider that searches opposing targets offers the
     opponent's permanent; goldfish folds it" -- the opposing Elf is not in `reps` (the duel side of the Q4 claim: CHECK
     THIS FIRST, it is exactly the "does not apply in the duel" property; the code reading says it should hold, via
     BounceTriggerLegal's `opp_fold = fold && !(mandatory && SearchesOpposingEtbTargets())`).
  3. test_wizards_w1c.cpp:253-254 "W1-1 C: Boomerang resolves identically in the rollout and the executor" -- in the
     rollout the target (card 11) stayed on the battlefield.
  4. test_wizards_w1c.cpp:358/362 (x2) "W1-1 C: Islandcycling -- one searched seed per Island class" -- the found
     Island is not in hand (0 == 1), rollout hand != executor hand.
  5. test_wizards_w1c.cpp:417 "W1-1 E7: ..." -- after the Lonely Sandbar seed, hand size 0 (expected 1: the cycle's
     draw). With 4 and 5 together: the seed path discards but neither draws nor finds in these fixtures -- suspect a
     shared cause in `cycle_chain_step` under the test fixture (library / seed pins), not two bugs.
  6. test_wizards_w1f.cpp:249 "W1-1 F: Azami -- one plan variant per body class" -- `idle_kept` false.
  7. test_wizards_w1f.cpp:373 "W1-1 F: Triskaidekaphile -- {3}{U}: draw is ONE emission" -- `idle_kept` false.
     (6 and 7: the idle "do nothing more" plan missing from the list the test inspects -- a hard repo rule; check
     whether the test reads the right list before assuming an engine defect.)
  8. test_wizards_w1f.cpp:529 "W1-1 F: byte-identity guards" -- `ModeActs(acts, PayDraw)` not empty for a card that
     should emit none (a byte-identity guard: a PayDraw emission leaking onto another card -> could move other decks;
     goldfish identity did not move, so it may be fixture-only, but verify).
  None of these is fixed yet. The full `mtg-test` has not run yet (post2.sh does it on the r2 binary).
- **Probes: ABORTED by the RSS cap after 3.5 min, 0 of 36 jobs finished** (`val_v1/probe/batch.err`): the two first
  jobs scheduled, `DU__W1Wizards__StompySurprise__B gi=1` and `DU__W1ProbeUW__StompySurprise__B gi=1`, drove the
  process to rss 12.73G > the 12G cap (`MTG_RSS_CAP_GB`) at ~205-211 s. **A memory blowup in a W1 deck vs Stompy duel
  (seat B) -- a real defect to root-cause before the probes can run.** Repro: those two jobs from
  `build/scratch/ctl-w1/probe_manifest.json`, one at a time under the lane (`--cap-gb` large enough, or
  `MTG_RSS_CAP_GB` lower to fail fast), with a trace. The goldfish probes (GF__*) never started; consider running them
  separately first (they are independent of the duel blowup).

## RUNNING / QUEUED JOBS
- **r2 rebuild: FINISHED 01:08 UTC 2026-12-25, rc=0, no compile errors** -- `<wt>/build/Release/{mtg,mtg-test}` now hold
  c98c927db (Q3 + Q4 + E7(b) + selector). Step 1 below is done; go straight to step 0's unit fixes / the post2.sh round.
  (Original entry:) `bash build/scratch/ctl-w1/build.sh r2`, wrapper PID **459606**
  (lane `--slots 2 --cap-gb 4`, queued behind post.sh v1). Output `build/scratch/ctl-w1/build_r2.out`, **DONE marker
  `build/scratch/ctl-w1/build_r2.rc`** (exit code). It compiles ecec15e70..c98c927db; it started ~00:30 UTC and is a
  near-full rebuild ([47/543] at 00:33 UTC, 2 slots: expect a few hours). It was launched with nohup from this agent's
  shell: if this agent is TaskStopped the build may die with it (memory note TASKSTOP-KILLS). If PID 459606 is gone with no
  `.rc`, relaunch the same command. Make no `src/` edits while it runs.
- post.sh v1: FINISHED 00:30 UTC (POST.DONE present).

## REMAINING, in order
0. Fix the 9 failing W1-1 unit cases and root-cause the Stompy-duel memory blowup (v1 section). Unit fixes can be
   written while r2 builds ONLY if they touch test files that r2 is not compiling at that moment -- safer: wait for
   `build_r2.rc`, then edit, then `build.sh r3`. Then rerun the probes (goldfish first) and continue below.
1. When `build_r2.rc` lands: non-zero -> fix the compile errors (new code is in TurnSolver.cpp `EtbInstanceTuplesWith`,
   `HandCycleSearchMode` / `HandCycleSeedGateOpen` near `InWindowHandCycleSearched`, AIEngine.cpp
   `UseSurplusLandAbilities` (+ two extern declarations above it), test_wizards_naban.cpp / test_wizards_w1c.cpp tail),
   commit, rebuild with `build.sh r3`.
2. Then ONE lane admission: `nohup bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- bash build/scratch/ctl-w1/post2.sh &`
   (already written, read it first). It runs: freeze -> FULL `mtg-test` (`val_v2/unit_all.out`) -> goldfish + duel
   identity on the r2 binary (`val_v2/id_after`, `val_v2/dd_after`; compare `digest=` lines with `val_v1/id_before`,
   `val_v1/dd_before` and with `val_v1/id_after`, `dd_after`) -> full smoke at the default mode 2 (`val_v2/smoke_M2`)
   -> smoke of the hand-cycler decks under mode 0 (`smoke_M0`) and mode 1 (`smoke_M1`). Markers `val_v2/UNITS.DONE`,
   `IDENT.DONE`, `SMOKE_M2.DONE`, `SMOKE_M0.DONE`, `SMOKE_M1.DONE`, `POST2.DONE`. **No --accept.** Estimated ~2.7 h
   full smoke + ~25 min per subset at 2 threads (smoke = ~5.3 CPU-h; the cycler subset ~0.8 CPU-h).
   Hand-cycler smoke decks (static, `build/scratch/ctl-w1/tools/cycler_decks.py`): mill(+2hg), th(+2hg),
   whiteknights(+2hg), cyclone(+2hg), fivecolour(+2hg), fluctuator(+2hg), edf(+2hg).
3. Attribution: smoke_M2 vs GT = E5 + E6 + (b) + anything else; modes only differ on the cycler decks, so a moved
   non-cycler deck is E5/E6 (expected: Hinata, NivMizzetCombo, Worldfire for E6; E5 none) or an identity bug to find.
   smoke_M0 on the cycler decks must equal GT except where E6 touches them (none expected) -> "lands without E7".
   (b) alone = M2 vs M0 on the cycler decks; E7 alone = M1 vs M0. **E7 cost on Fluctuator** = fluctuator rows'
   `units=` (deterministic) and `cpu=` in `smoke_M1/batch.log` vs `smoke_M0/batch.log` (and M2). th / cyclone must
   be identical in all three modes (TH prunes its dig to its gate; Cyclone is CyclesAreSearched).
4. Any unit failure from E7/(b) in the older tests that count plans with a cycler in hand (EDF Cloud of Faeries, mill
   Fractured Sanity, speaker Basri, boars/attack Zagoth Triome, Jetmir's Garden): fix where the new count is right and
   say so. The default is now mode 2, so a test written for E7-ungated behaviour may need `g_hand_cycle_mode_test`.
5. Viewer audit with the sweep: `python3 scripts/audit_viewer_decisions.py "<probe .cod>"` (no `--no-sweep`) for
   `logs/control-decks/probe/W1 Wizards` and `W1 Probe UW`, through the lane.
6. `{"Wizards","Wizards"}` in `test/unit/test_pirates_provider.cpp` routing: only when `decks/Wizards` exists on a
   branch (it does not yet).
7. Final W1-1 report to the parent; write `w1-1-handoff-4.md` (or a final file) at completion. Do not accept GT.

## Parent rulings on the handoff questions (2026-12-24, binding for this batch)
- Q3 (fan cap): "the repo's completeness rule decides this. A cap that makes lines unfindable at UNLIMITED budget is
  not allowed. Convert it to a budget-staged or priced shape that is inert at unlimited budget (`budget == nullptr` ->
  the full per-instance fan), like `MTG_EQUIP_ROUTE_NODE_UNITS`. Under a finite budget, keep the current
  one-instance-at-a-time staging as the admission order. Test both shapes." -> done (ecec15e70), test not yet run.
- Q4 (Channeler goldfish bounce restriction): "keep it in the engine. Against the passive goldfish opponent it is a
  sound dominance fold: bouncing their permanent is never better than the token or the draw. Make its code comment
  state that soundness argument, and confirm it does not apply in the duel." -> done (8f2e3e650).
- Q2 (Treasure Hunt): unchanged, per the USER's 2026-10-14 ruling.
- Q5 (Kitesail Larcenist Vial put) and Q6 (Brinelin/Hullbreaker duel opposing bounce): out of scope; the parent adds
  them to the engine-fix list. Do not implement.
- Q1 (E7 vs the USER's 2026-09-29 dig ruling): a USER question the parent is asking. Until answered: keep E7 as its own
  commit (d618bc1fd); measure it (which smoke digests move, the cost on Fluctuator); do NOT accept GT; make sure the
  rest of W1-1 does not depend on E7; if cheap, also produce identity/smoke results with E7 reverted.
- Parent amendment on Q1: "(a) Keep d618bc1fd (E7 as written) as its own droppable commit, measured but not adopted.
  (b) Check whether the legacy gate path still makes a single SelectDigSource pick among distinct cycler names inside
  the search window. If it does, add a SEPARATE commit that keeps the gate but, when it fires, offers each distinct
  cycler name as a searched option (the SearchedCycleSources shape, restricted by the gate). (c) Report the smoke
  digests moved by (b) alone and by E7 alone. If (b) turns out to be already searched on the base, say so; then the
  only thing E7 changes is lifting the gate, and that waits for the USER."
- Constraints: no `--accept`; push only `wip/ctl-w1` (never feature/control-mode, phase-1-2-deck-analyzer or any
  shared branch); never raw cmake / `timeout` / `pgrep -f` / `pkill -f`; no `cd X && ...`; no `rm` on variable paths;
  multi-step shell work in a Write-tool script; wait on long jobs with a background waiter on a PID or DONE marker;
  builds/units/games through the lane (`scripts/box_lane.sh --slots 2 --cap-gb 4|6|8`); never take
  `build/scratch/claude_box.lock` or `build/scratch/control-mode/BOX.lock`; no src edits while a build runs; handoff at
  ~250K (400K never-exceed).

## USER rulings (verbatim, copied from w1-1-handoff.md, binding)
- Legend rule (Wizards, Archmage of Echoes token copies): "Yeah, I think it's fine to just keep the card when you have
  a legend. I don't think there is any benefit to keeping the token in the deck." / "Technically that should probably
  be a provider prune rather than a forced decision, though, since it is possible some other deck could have a reason
  to keep the token." -> engine offers both; only WizardsProvider restricts to the card.
- No greedy pick inside the search window: heuristics live only in a DecisionProvider, only to restrict or order;
  "do nothing more" is always an option; a lossy prune needs data + the USER's agreement, so a NEW prune ships default
  OFF unless it is a sound fold.
- Q20 default (cycling): new decks are searched; E7 converts existing decks.
- The USER's 2026-09-29 generic dig ruling (GenericProvider comment, `docs/design/generic-dig-gate.md`): *"that would
  be mostly just when using clairvoyance. I believe a non-clairvoyant engine would not want to do so (or only very
  rarely)."* and *"We shouldn't cycle when we have a lot of useful things in hand"*, *"It's mostly to find something
  useful when you have none."*
- USER 2026-10-14 (Treasure Hunt): a dig prune is fine in the provider "if the deck desires it"; "the deck wants its dig".

## Open USER questions (with the default taken)
1. **E7 vs the 2026-09-29 dig ruling** (the parent is asking). Default on the branch: selector mode 2 = (b) -- the gate
   kept as the provider restriction, WHICH cycler searched. Modes 0 and 1 remain one env var away until the USER rules,
   then the selector is deleted. Measurements: pending (post2.sh).
