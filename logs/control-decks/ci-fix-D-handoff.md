> **SUPERSEDED (USER 2026-12-25): never wait on Windows CI and never use it as the compile oracle.** CI results are notifications only. Compile locally (lane or burst build). An agent whose only remaining work is "waiting on CI" reports and stops.

# CI fix, group D: handoff (2026-12-25)

Brief: `logs/control-decks/ci-fix-brief.md`. Worktrees: `.claude/worktrees/ctl-<batch>`. Every branch below is
clean, with local == origin (nothing unpushed). Base = green Counterspells I1 `wip/counterspells-cards` d79a583d9
(p12 = I1 + P13), so ANY failure on these branches is the branch's own. Failed CI logs are cached in
`build/scratch/cifix-d/<run>.log`. Waiter script: `build/scratch/cifix-d/wait.sh <run-id>...` (polls every 5 min and
exits when one of the runs completes). All my waiters are stopped.

## w1-5: DONE
- e08168b30, run 51688953555: **success** (compile OK, full suite green).
- Fix e08168b30 (tests only): the Jwari Disruption boards needed two Islands ({1}{U}), and I added a one-Island
  not-castable check. Foil's `CHECK(!o->pay_active)` could never hold, because opresp::Menu wraps every noncreature
  spell's pay_active with the prowess hook; the test now applies pay_active to a copy of X and checks no life change
  and nothing tapped.

## p4: DONE
- bc8d7816e, run 51690545934: **success**.
- Fix bc8d7816e (test compile): `EffectiveCost` is an AIEngine member, so the test now calls the free
  `EffectiveSpellCost` (ManaPayment.h). `Library` has no `resize()`, so the test draws down with `DrawTop()`.

## p5: run pending
- 0dbbf60f1, run 51703188219: **queued**. Commits on top of aaf5ca7e5:
  - 2ae309e47 = cherry-pick of p4's bc8d7816e.
  - acf1e70e6: `sizeof(GameState)` 1896 -> 1920. `flashback_grants` (std::array<int,6>) moved to directly after
    `int mv_cast_this_turn`, so it adds exactly 24 bytes with no padding on any compiler. Still not folded in
    dominance::Build(), by the author's design (empty at clean boundaries). **The Linux value must be confirmed at
    the local build.**
  - 0dbbf60f1 fixes the two P5 failures of run 51690667402 (that run compiled):
    - (a) "P5 Commit" (own target never emitted). Root cause: CollectActions' tuck branch, the only emitter of tuck
      targets, sits inside the `if (has_x && !solo_target_trick)` block, and Commit has no {X}. A fixed-depth tuck
      (Removal + tuck_to_library + tuck_fixed_depth > 0) now enters that block. Only Commit has fixed_depth, and
      Unexpectedly Absent is unchanged. This is a src change in TurnSolver.cpp.
    - (b) "P5 grant cast": the board paid Nourish ({G}{G}) with Islands, so the executor could not pay. The board
      now has two Forests.

## p8: diagnostics run in progress (OPEN)
- 282a94da8, run 51692614319: in progress. It compiled in the previous run (51682518176), where 1 test failed:
  "P8 lockstep: the rollout's plan apply and the executor's resolution agree on every pin" (test_ctl_p8.cpp). The
  hand check failed 5 times and the graveyard check once. The library-size check passed.
- 282a94da8 adds INFO lines only (card, pin, plan action kinds, both worlds' hand and graveyard names), so the next
  log shows the actual mismatch. **Next step:** read run 51692614319's log and compare roll vs exec.
- Analysis so far:
  - Rollout: TurnSolver ApplyPlanDirect `else if (oppchoice::IsOppChoiceSpell)` at ~82887.
  - Executor: EffectHandler.cpp ~673, the custom-spell branch.
  - Both call oppchoice::ResolveOppChoiceSpell with the same pin, so in theory they are identical.
  - Library sizes match while the hands differ and the graveyards (minus the cast card) mostly agree. That suggests
    the cast card or a duplicate is in one world's hand. Unconfirmed.
  - Candidates for the one graveyard mismatch: AskBlindOutcome in Fact or Fiction (rollout vs executor), or a
    different evaluator state.

## p13: run in progress
- 33622c77d, run 51692299881: in progress.
- Fix 33622c77d (test compile): `StackEntry::tutor_target` is a std::string, so `.str()` was removed (two lines,
  ~501/512). p12 already carried the same fix, so cherry-picking it onto p12 was empty and skipped.
- **Possible open failure:** "P13 Semblance Anvil same-turn credit" (test_ctl_p13.cpp ~366-393, `CHECK(realised)`
  false; `found` true) failed on p12's run 51689709368. p13's own run had not yet reached tests. If it fails there
  too, it is p13's, and its fix must be cherry-picked to p12.
  - What I checked: the rollout passes the Anvil's imprint pin (chosen_x) to FireOwnEtbTriggers for noncreature
    permanents (TurnSolver ~83364, `HasHandImprint` included).
  - Unchecked: the rollout's cast ORDER (Warchief before Anvil would cost 6 > 5); the reduction in the rollout's cost
    at cast time; whether the plan's Anvil pin is legal at resolution. Adding INFO with each plan's action order and
    the rollout's resulting board is the cheap next step.

## p12: run pending
- 7ccdc6a4b, run 51704328057: pending. (Run 51689760517 on 5ccf14e74 may also still be in the queue.)
- Run 51689709368 (03fbec351) compiled; 2 failures:
  - "P12 cast-copy option ... round-trips": the test checked `kind != CastFromHand` as the failure sentinel, but
    Action{}'s kind IS CastFromHand. Fixed in 7ccdc6a4b: the test now checks `card_name.empty()` and
    `def == nullptr`, which is what every caller relies on (`card_name == imprinted card`). The decoder itself is
    unchanged.
  - "P13 Semblance Anvil same-turn credit": see p13 above. Open; it may be inherited from p13.

## For the integrator
- p5 GameState size 1920: confirm it on GCC.
- p5's TurnSolver change (the fixed-depth tuck entering the {X} block) is a play-enumeration change limited to cards
  with tuck_fixed_depth (Commit only).
- No behaviour change elsewhere: all other fixes are tests only.
