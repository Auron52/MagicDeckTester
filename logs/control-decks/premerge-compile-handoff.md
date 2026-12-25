# Control-deck pre-merge -- first-compile handoff (2026-12-25, ~06:40 UTC)

Worktree /workspaces/MagicDeckTester/.claude/worktrees/ctl-premerge, branch wip/ctl-premerge (pushed), tip e869c4072.
Full detail of every change: logs/control-decks/premerge-notes.md, section "## First compile".

## Done (commits on top of 67cd97047)
- 50cfcab57 item 1: PermAbilityMode availability bits widened to 128 (PermModeBits, two words; no mode renumbered);
  item 5: dead ReanimateGyPin + TypedDestroyGyPin deleted.
- cb8ce7cd2 coordinator pick w1-3 4d5a56779 (prefix fold per pin class), composed with P1a/P7's (name, pin) runs.
- a3c2f3ea0 item 2: sizes MEASURED (GCC 13): Player 224, GameState 2000, Permanent 344, StackEntry 424, Plan 872;
  item 4: StackEntry::modal on the duel wire; item 3: FcDiagMembers.inc gains the merged members (rule and the
  base-era omissions left in place are in the notes).
- item 6: every PushFreeCast caller audited -- no change needed.
- cb2a76e3e GCC bit-field CHECK fixes (test_ctl_p14 x3, test_ctl_p15 x1); wiring items 8-11 closed (P2->P9
  cant_regenerate, P4 Dawn Charm regenerate wired to P9 GrantRegenShield + card bracket, one Farewell body = P2's,
  P4 ModalOptions sets cast_def).
- f7fb72252 a0f9d4bd9 4b6dd4a90 3a72aa347: wip/ctl-w1's base unit-test fixes (c98c927db..3174e7653). 4b6dd4a90 also
  carries a25c73517's engine price on AppendRaggaInstanceVariants (inert at b0).
- 2ae88fdb5 coordinator pick wip/ctl-p7 53670e280 (P7 test helper resolves the stack).
- ed7473bd2 kicker census 6 -> 7 (P11 Orim's Chant).
- e869c4072 coordinator pick wip/ctl-p11 3dbb8f1e6 (P11 CI fix: the cast-lock test reads the land drop off the plan
  menu; Orim's Chant in the kicker census). Conflict in the census resolved: count 7 (P1a Shattering Pulse sixth, P11
  Orim's Chant seventh, P11's own comment text kept). Syntax-checked, NOT yet built. (p10 814680738 skipped: a P11
  replay, per the coordinator.)

## Build / unit result (burst pm1, built tree = 2ae88fdb5, i.e. before ed7473bd2)
- **COMPILED: yes** (GCC 13 Release, 606/606, linked mtg + mtg-test). Log:
  build/scratch/duel/stage3_stack/burst_pm1.build.out; tests: burst_pm1.test.out.
- **Unit: 5474 / 5477 test cases pass, 3 fail** (3 of 3,777,723 assertions):
  1. test_kicker_additional_cost.cpp:205 `with_kicker == 6` got 7 -- FIXED (ed7473bd2 + e869c4072; confirm at pm2).
  2. test_ctl_p11.cpp:232 "P11 CollectActions: a cast-locked player is offered no cast; the land drop stays":
     `REQUIRE(HasLandPlay(open))` false. EXPECTED FIXED by e869c4072 (P11's own CI fix: the test read the land drop off
     the wrong list); confirm at pm2. If it still fails, it is NOT root-caused. Suspects: a land-play
     gate added by another branch (P6 land_from_gy threading, P3 turn_player_locks, P16 ActivationBlocked), or the
     fixture lacking a deck stamp a later branch's land route now requires. Start: read the test (line ~221-240), then
     the CollectActions land-play emission and `git log -L` its gate across the picks.
  3. test_ctl_w1_2.cpp:352 "W1-2 PG5: a deathtouch equip is offered onto every host vs a live opponent, and not vs
     the goldfish": `CHECK(hosts == std::set<int>{...})` -- the host set differs (the line is interleaved with a
     [ctrl-inject] trace in the log; rerun the one case to see the values:
     `./build/Release/mtg-test -tc="W1-2 PG5*"` from the worktree). Suspects: the equip host fold / target admission
     changed by another branch (P15 artifact grant, P9 regen, P14 enchant-player, W1-4 artifact activations).
  Both are merge interactions until shown otherwise: root-cause, fix a merge defect, record a design clash.

## Remaining, in order
1. Rebuild (fresh burst tag pm2, with `test`) to confirm the kicker / P11 fixes and get the PG5 failure's values;
   a single-case rerun of the existing binary is fine through the lane first:
   `bash scripts/box_lane.sh --slots 1 --cap-gb 6 -- env -C <wt> ./build/Release/mtg-test -tc="P11 CollectActions*"`.
2. Root-cause and fix failure 3 (W1-2 PG5) above, and failure 2 if pm2 still shows it.
3. Notes items still owed (premerge-notes.md "Integration wiring owed"): 12 (Orim's Chant / Oriss self-target drop,
   parent rulings ON), 13 (no-greedy closures P1b / P18), 14 (Well of Lost Dreams cap -> price, kDothPinMaxOrd,
   Misfortunes "find nothing"), 15 (P3 central LoseLife migration), 16-19, 20 (duel smoke byte-identity: P20 W3
   deferral, P16/P15 EE), 21 (rerere P14 record is BAD -- forget before reuse).
4. Owed from this session: the duel channel's Destroy message does not carry cant_regenerate (item 8 note);
   FcDiagMembers base-era omissions (duel_hex_search, duel_fc_hex, deck_has_etb_doubler, scripted_suspend_burn_*) --
   integrator's call; Windows CI will be the first MSVC check of the new size asserts (MSVC Permanent/GameState may
   differ: the GCC-only guards are #if'd, Dominance.h's are not).
5. Optional include hygiene: DamageReflection.h / DamageEvents.h only compile after SpellEffects.h (the PCH hides it).

## Running jobs
None of mine. Burst pm1 is finished (DONE marker build=0 test=1). The lane syntax pass is finished.
Scratch helpers: build/scratch/pmc/ (fcd_members.py, syn1.sh/synall.sh = syntax-only pass with lane, probe.cpp = sizeof
probe via static_assert values).

## Rules the brief binds (verbatim from the parent)
No greedy pick inside the search window. Heuristics only in providers. "Do nothing more" is always offered. Caps are
budget prices, not gates. Executor and rollout in lockstep. Duel in-process and split routes agree. The open USER
questions in the checkpoint keep their recorded defaults. Never edit a source file while one of your bursts is running
(stale PCH). Full builds via build/scratch/duel/stage3_stack/burst_build.sh <wt> <tag> [test]; never raw cmake, no
timeout, no pgrep -f / pkill -f, no `cd X &&`. Never push feature/control-mode; push wip/ctl-premerge at milestones.
git rerere holds a BAD record for the P14 conflict (`git rerere forget src/ai/TurnSolver.cpp` before reuse).
