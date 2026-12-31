# Check of ai_rest.md

Every finding was checked against the snapshot. Nothing was built or run. Greps cover `src test scripts tools docs .claude`
unless stated. History comes from the `shrines-rb` worktree. Paths are under `src/ai/` unless given.

| Id | Verdict | In one line |
|---|---|---|
| ai_rest-1 | corrected | Hooks are uncalled, but the deck that lost is **Burn**, not Treasure Hunt |
| ai_rest-2 | corrected | All readers are dead; `ChooserOn` is a lost feature, not a leftover; two flag slots must stay |
| ai_rest-3 | corrected | Dead as stated, but the test it wants restated was already deleted |
| ai_rest-4 | confirmed | |
| ai_rest-5 | confirmed | |
| ai_rest-6 | confirmed | |
| ai_rest-7 | confirmed | |
| ai_rest-8 | corrected | `MTG_EXEC_DROP_REPLAN` has a verdict and can no longer act: it can go too |
| ai_rest-9 | corrected | **Do not delete `enum BounceRule`**; 12 of the 85 hooks are overridden in tests; counts are not new |
| ai_rest-10 | confirmed | |
| ai_rest-11 | corrected | One of the two copies is unreachable: delete it instead of sharing code |
| ai_rest-12 | confirmed | One performance reason is overstated |

## ai_rest-1: the four hooks have no caller, but the consequence is in Burn
- **No caller: confirmed.** Each name appears only as base declaration, overrides and comments. The parent of `1d53c873c` has the calls.
- **Treasure Hunt's lethal hold is covered.** `test/unit/test_th_held_drop.cpp`, last case ("a held drop that is marginal Land's Edge
  ammo for lethal stays held"), pins it at depth 0: no land played, opponent at 0 or less. The reason is order: the applier fires Land's
  Edge at the end of its apply (TurnSolver.cpp:99203-99257), before AIEngine.cpp:6638-6673 can ask for a second pass.
- **The proposed replay does not test it.** The cited game (seed 1 gi0) is documented at d3/d5 with b200-b4000, not at d0.
- **Depth-0 ground truth, before and after the one applier** (`f5d834e63^` against `f5d834e63`, compared per game):

| Cell | Games | Slower | Faster |
|---|---|---|---|
| burn smoke d0 s1001 | 1000 | **17** | 0 |
| burn regression d0 s2002 | 1000 | **9** | 0 |
| th smoke d0 s1001 | 1000 | 3 | 6 |
| th regression d0 s2002 | 1000 | 0 | 5 |

  Burn's d5 cells checked (smoke s1001, regression s2002) have no win-turn change.
- **Likely cause, not proven.** `HeldDropOpensDrawContinuation` played Burn's held land before Light Up the Stage's continuation.
  AIEngine.cpp:5712-5713 says it was "not ported ... (Solve plays its own drop)". Two other places say the d0 Solve plays no land:
  AIEngine.cpp:6641 and `docs/design/burn-cast-order-2026-10-15.md`, which records a missed kill from exactly this
  (seed 11699747 gi 246).
- **Better change.** Replay some of the Burn losers at d0 first (smoke gi 52, 62, 112, 135, 137, 168) with the land played before the
  continuation. If they recover, restore that hook. It is part of the user's Burn order work, so report it to the USER.
  The two Treasure Hunt holds and `PostDrawKeepLandName` can then go. I did not prove that `HoldDeferredDropForFurtherDig` is covered.
- **Not in the first review.** providers.md (its line 157) says no clearly dead virtual hook was found; these four correct that.

## ai_rest-2: dead readers confirmed, two corrections
- All eleven functions have no caller, and no script or test sets the switches except the arm in item 3.
- **`ChooserOn` was traced: do not just delete it.** Its only caller was the `ChooserScope` in the old `TakeTurn`
  (`1d53c873c^`, AIEngine.cpp:6147). Now nothing constructs `ChooserScope` or `DrawChooser` (AIEngine.cpp:2470-2485), so
  `g_blind_draw_chooser` is always null and the branch at `src/core/EffectHandler.cpp:1491` never runs. Blind search
  (`MTG_SEARCH_BLIND_UNKNOWN`, or a manifest's `blind_salt`) therefore no longer re-decides a Brainstorm put-back or Ponder order after the
  reveal, though the comment at 2391-2399 says it does. `scripts/cantrip_rec_diag.py:162` still uses that mode.
  Blind results on cantrip decks since 2026-12-23 are suspect. Fix: install the scope around the live apply again, or
  remove the whole chooser and say so. Default play is unaffected. This is a **bug, medium**.
- **Keep the `M2_FIXPOINT` and `M2_FIX_RESOLVE` slots.** `M2FixModeFor` (DecisionProviders.h:7618) reads both. When `M2FixpointMode`
  goes, `M2FixpointEnabled` (EngineFlags.h:1958) loses its only caller and can go with it.
- `M2FixpointCap`, `BpResolveLandEnabled` and `ChooserOn` have no `HeuristicArm.h` slot, so there is only the function to delete.

## ai_rest-3: confirmed, with one correction
- `m_bp_resolves`, its accessor and the `EXEC_FAILED_CAST_NO_RESOLVE` arm are unused. `handoff-one-applier-to-codex-2026-12-22.md:113`
  already lists `m_bp_resolves` for deletion.
- The third test no longer exists: `1d53c873c` removed 45 lines from `test_dragonstorm_ritual_order.cpp`. The four remaining cases never
  vary that arm. Only the header comment (lines 18-19) and the arm remain. Delete them; a new test is optional, not a restatement.

## ai_rest-4: confirmed
- Only `execgreedy::Record` has a call (6619), always with depth >= 0, so the breakpoint counters cannot move. The duplicate pin is there.

## ai_rest-5: confirmed
- Reproduced: 1,964 lines, 1,191 comment-only, 180 commits since 2026-08-16, 25 since 2026-11-28, both `0x1A65` uses.
- Tests also call `AtCleanBoundary` (double-strike and Searing tests), so those checks need a new home or removal.
- The USER already decided not to adopt it (header, 2026-08-15). Deleting it is a new question, as the report says.

## ai_rest-6: confirmed
- Call sites, 22 parameters, and 28 test files / 48 mentions reproduced. The text says "four routes" but counts the test-only dig: production
  has three. The "executor twin" comments are not wrong while the second body exists.

## ai_rest-7: confirmed
- Function bounds match. It is a pure move and a judgement on priority.

## ai_rest-8: five deletions confirmed, one exclusion wrong
- No script or test sets any of the five. `MTG_LEGACY_2ND_MAIN_LAND` is already in `code-pruning-and-refactor-backlog.md` (860, 890);
  that file wanted the USER asked first, and providers.md:77 notes that CLAUDE.md now lets an agent's own dead lever go.
- **`MTG_EXEC_DROP_REPLAN` does have a verdict.** `greedy-continuation-deletion-route.md:528`: +0.1631 against +0.0965 for the adopted
  set, 44 faster / 58 slower. `auras-put-in-hand-turn-loss.md:362`: does not recover the game.
- **It also cannot act.** `replan_after_drop` (4753) has one call, 5645, inside the external-chooser segment, and it returns false when
  `m_external_chooser` is set. Add it to the list with `m_real_drop_this_pass` (AIEngine.h:381, AIEngine.cpp:8524). About 25 lines, byte-identical.

## ai_rest-9: one part would break the build
- **`enum BounceRule` is in use: refuted.** Only the type name and `kBounceRuleCount` are unreferenced. Its values are used in
  DecisionProviders.cpp (9412-9413, 9467, 9534-9538, 34323) and in over 25 checks in `test_karoo_bounce_search.cpp`. At most, delete `kBounceRuleCount`.
- **Counts.** My script gives 572 hooks (573 includes the destructor), 312 with one override, 85 with none in `src`.
- **12 of the 85 are overridden by test providers**, so they cannot become plain functions without changing tests. Examples:
  `IncineratorTargetCandidates`, `PaysCumulativeUpkeep`, `EtbDestroyK`, `SacExpendabilityRank`, `ProliferateCollapse`.
- **Partly a repeat.** providers.md:157 already gives 561 / 310 / about 95 and judged the ones it read healthy. The new part is the
  uncalled-hook script. A first pass must also count unqualified calls inside providers: a search for `.Hook(` alone wrongly flags
  `SacTutorPutsCommute`, `UntapRitualTapChoices` and others.

## ai_rest-10: confirmed
- Counts match within one line per file; 340 files include TurnSolver.h.
- Add AIEngine.cpp:5712-5713 to the misleading comments: it contradicts 6641 (see item 1).

## ai_rest-11: real duplicate, simpler fix
- `DeckProfileToJson` has one caller, `SaveDeckProfile` (MulliganProfileIO.h:812), and only when there is **no** keep table. So its
  keep-table branch (506-509), the compact dump (515) and `ExhaustiveKeepToJsonObj` (396) are unreachable.
- Delete those (about 45 lines). The header and entry format then exist once. What remains copied is the short head (leaf depths,
  card scores, keep model); share that in one helper. The `mulligan` block is already shared by both routes.

## ai_rest-12: confirmed
- `FallbackTakeAt`: TurnSolver.cpp:156014 already says it "has no callers". `EvalModelToJsonObj`, `kSitePodBp` and the
  `PlanOpensBreakpointForTest` production call are as described.
- `SearchesWalkerCastActivation`: the read is not cached, but it is reached only for a planeswalker with loyalty abilities
  (TurnSolver.cpp:56017-56018). Treat it as style, not speed.
- `NoteHiddenEvent` has no caller. I did not check the control-mode branch.
