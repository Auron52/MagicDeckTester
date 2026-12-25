> **SUPERSEDED (USER 2026-12-25): never wait on Windows CI and never use it as the compile oracle.** CI results are notifications only. Compile locally (lane or burst build). An agent whose only remaining work is "waiting on CI" reports and stops.

# CI fix group A: handoff (2026-12-25)

Brief: `logs/control-decks/ci-fix-brief.md`. Branches cut from `wip/ctl-w1` 39638cb25 (base Windows failures: run
51662941956; I saved its TEST CASE list at `build/scratch/cifixA/base.tc`, and the failed logs I read are in the same
directory). Nothing local is unpushed in any of the three worktrees. All background waiters are stopped.
Waiter script you can reuse: `bash build/scratch/cifixA/wait.sh <branch>=<fullsha> ...` (polls every 5 min, exits when
any of the runs completes).

## wip/ctl-routing (worktree .claude/worktrees/ctl-routing)
- Latest pushed: 32be41d1f. CI run 51689227022, in_progress at handoff.
- Fix 32be41d1f: test_ctl_routing.cpp:199 `FAIL("..." + folder)` became `FAIL("no embedded list for ", folder)`.
  doctest expands this to `mb * __VA_ARGS__`, so a `+` expression did not compile (MSVC C2678). This was the
  branch's only compile error (run 51673390747).
- Still unknown: whether the ROUTING tests pass. This run is the first that compiles them.

## wip/ctl-w1-2 (worktree .claude/worktrees/ctl-w1-2)
- Latest pushed: 25947c1e3. CI run 51703506400, queued at handoff.
- 25129649d: `sizeof(GameState)` 1896 -> 1920 (Dominance.h). The two Players are +8 each (the new
  emblem_draw_life_loss; the Player assert of 224 passed on MSVC). The new bool deck_has_attack_alone overflows the
  bool run before m_provider, which costs +8. Run 51689210026 confirmed that it compiles on MSVC.
  **INTEGRATOR: confirm 1920 on GCC.**
- 25947c1e3 fixes the 3 W1-2 tests that failed in run 51689210026:
  * PG5 "deathtouch equip offered onto every host": in TurnSolver.cpp the provider consolidation (`s_consolidate`)
    collapsed the rider hosts to one host after the `rider_open` exemption. I exempted the deathtouch equip vs a
    live opponent there too. Goldfish behaviour is unchanged. I added an INFO that prints the hosts.
  * Sharpshooter "own creature is a ping target only while ...": TapPingOwnDeathPays (SpellEffects.h) admitted the
    pinger targeting itself. Its death untaps the other Sharpshooter, which is one ping for one ping and a lost body.
    The death-untap clause now requires victim != pinger, which is what the test intends. This is a small behaviour
    change, limited to decks with untap_self_on_any_creature_dies.
  * Master "both legal attack sets": the do-nothing plan is the host's idle-pass append, because EnumerateMainPlans
    holds no empty plan once the land drop is spent. The test now reads
    `TurnSolver::IdlePassAppendViewForTest(s, true, EnumerateMainPlans(s,true), false, n)`.
- Remaining: wait for 51703506400. The other 12 failures in 51689210026 are all base-inherited.

## wip/ctl-w1-3 (worktree .claude/worktrees/ctl-w1-3)
- Latest pushed: f40f54175. CI run 51690726809, pending at handoff.
- Runs 51674489755 (756a78ad7) and 51675791818 (bdc84cec0) compiled. The only failures not in the base list were
  3 W1-3 tests. f40f54175 (test-only) addresses them:
  * Consuming Corruption life == 23: the target was Keldon Marauders, whose ltb_damage_any pings the caster when it
    dies, so life read 22. The target is now "Linvala, Shield of Sea Gate" (params {}, a 3/3).
  * Imperial Recruiter: the generic tutor axis puts the pick on `Plan::tutor_choice` (an index into
    RankedTutorCandidates), not on Action::tutor_target. The test now checks that the candidate names are
    {Thallid, Recruiter of the Guard} and that the tutor_choice set is {-1, 1}. An INFO lists the plans. If the set
    comes back empty, the idle/axis path may need `TurnSolver::SetSearchedPlay(true)` (the Beasts Bellower test
    uses that scope).
  * Increasing Ambition `pkgs.size() == 3`: **the root cause is NOT found.** By static reading,
    PushGyCastWithVariants (TurnSolver.cpp ~45257) emits 3 packages at wave 0 (kWave0PerX = 4), and both plan
    signatures key `#IA`. I added two things: an emitter-level check (`CollectActionsForTest` must give 3 packages)
    and an INFO that lists every plan holding a graveyard cast (n / tutor_target / tutor_choice / bp_choice). The
    next run's output tells you whether emission or enumeration loses the packages. Fix the code (not the test)
    once that is known.
- The other failures are base-inherited (W1-1 E5, Aether Channeler, W1-1 C Boomerang/Islandcycling, E7, W1-1 F
  Azami/Triskaidekaphile, Dig searched choice, Fluct drawn land, ...).
