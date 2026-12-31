# s10fix-exec: mid-turn re-searches on a blind duel side's real turn (set10 review, executor group)

Branch `wip/s10fix-exec` off `wip/ctl-int13i` 240fc0995b. Worktree `.claude/worktrees/s10fix-exec`.
Reviews: `logs/duel/set10-review/EE-Stompy.md` (G2 seq 97-100), `Cyclone-Stompy.md` (G3 seq 66-70),
`Cyclone-MBurn.md` (seq 16-17, 34-37, Cyclone__MBurn__01 seq 19), `Merfolk-Stompy.md` (seq 83-84).

## Summary

The two game-deciding findings have ONE root, in two halves: on a blind (non-clairvoyant) duel side's real turn, the
phase is decided by the K-sample vote (NC-K, eight worlds), but every decision AFTER a mid-turn breakpoint was made
on ONE sampled view, or not at all.

1. **EE (S10__Stompy__EE__00 seq 98-100): no re-solve at all after Idyllic Tutor.** Two defects stack.
   - `AIEngine::TakeTurn`, the CLEAN cast loop (the `else` branch of the `opaque` test): a plan none of whose casts
     carries an `OrderingOpaque` param (a lone Idyllic Tutor: `tutor_to_hand` is not one) runs this loop, and only the
     two OPAQUE loops call `arm_acq_deferred` for the deferred acquisition / put sites (`acq_deferred(...) ||
     put_deferred`). The rollout arms the same deferred re-solve inside `apply_one` (`MTG_ACQ_RESOLVE`,
     TurnSolver.cpp `if (AcqResolveEnabled() && def.params.tutor_to_hand ...) deferred_cantrip_resolve = true`)
     whichever loop the plan takes. So every world's line scored `Idyllic Tutor -> [bp child] cast Parallax Wave`, and
     the executor never reached a breakpoint.
   - Even when an arm exists, a blind duel plan WITHOUT breakpoint records ran COMMITTED
     (`CommittedPlanReplaysRecords` makes only record-bearing plans uncommitted), and a committed plan's breakpoint
     realises nothing in blind mode: the inline sites call `replay_segment()` (empty), the deferred arms require
     `!fd_plan_committed`, and the end-of-main catch-all replays records the plan does not have.
   Result: Wave in hand, exactly {2}{W}{W} open, END_TURN with no search record.
2. **Cyclone (S10__Stompy__Cyclone__00 seq 70): the breakpoint re-solve is ONE SolveWithLookahead on ONE view, and
   its no-commit fallback is `candidates.front()`.** After Brainstorm #1 (put back Mountain, Emrakul) the twelve
   put-back searches (the resolution chooser, K worlds) all chose `Unpredictable Cyclone + Curator cycle (win T5)`.
   The executor then reached the plain-cantrip breakpoint and ran `resolve_draw_breakpoint` ->
   `TurnSolver::SolveWithLookahead(blindsearch::View(state, ...), ..., &bp_budget = DecisionBudget(), true, ...)`:
   one sampled view, one decision budget. Its record: `no pass committed`. In `SolveWithLookahead`,
   `Plan best_plan = candidates.front();` stands when no pass commits, and pass 0 can be ROLLED BACK by the overrun
   guard (`gate && budget->Exhausted() && candidates_done > 0` with `way_over && finish_expensive`; unlike the pass
   ceiling, it had no `sub_depth > 0` condition). The front plan is the enumeration's busiest plan by static value:
   `Brainstorm + Unpredictable Cyclone` v=400 over `Unpredictable Cyclone + Curator` v=100. That second Brainstorm
   spent the {U} the cycle needed. A greedy pick inside the search window (hard rule).
   Which no-commit cause fired at seq 70 is NOT confirmed by a trace: the int13h binary has no diagnostic, my int13h
   replay of the full game was stopped to free the lane, and the fixed game diverges at r2. The two candidates are the
   pass-0 rollback (a fresh DecisionBudget, overrun by expensive Cyclone-walk rollouts) and "every candidate died on
   the notional opponent turn" (Elderscale 10/10 trample against 5 life). Both are covered: fix A removes the one-view
   decision altogether on a blind duel real turn, fix D removes the rollback everywhere.

## The fix (no levers)

A. **Breakpoint = phase re-search on a blind duel real turn** (`resolve_draw_breakpoint` entry, and the site-9
   post-entry twin `pe_blind`). When `m_window_resolve_live && m_lookahead_depth > 0 && blindsearch::NoReplay()`, the
   breakpoint sets `m_bp_resolve`, clears the committed line and returns; `window_broke()` (now `m_window_resolve ||
   m_bp_resolve`) skips the rest of the plan exactly as the window re-solve does; TakeTurn returns true; GameEngine's
   main-phase loop re-enters the phase (`BpReSolveRequested`, bounded by library + hand + 8). The re-entry in main 1 is
   the same NC-K vote the phase opened with (FullSearchLineHybrid on every world, the idle pass offered:
   IdlePassOwed), rooted on the post-breakpoint board. Main 2 re-enters its own fallback search. The end-of-main drip
   / pain sweeps, the reactive dig and the drop re-arm loop stand down while a re-search is pending. Off a blind duel
   real turn nothing changes (clairvoyant play keeps the index replay / mirror / inline re-solve).
   - Cost: a pass with an UNKNOWN draw already re-entered the phase for a K-vote (GameEngine `nc_redraw`), after the
     inline one-view re-solve had acted. Now the inline re-solve is gone and the re-entry comes at the breakpoint, so
     a draw breakpoint costs about the same. New K-votes: breakpoints with no unknown draw (a tutor, a put such as
     Natural Order) and a continuation chain with nested breakpoints (each level is a pass). Every one is
     budget-charged (the vote's per-decision budgets).
B. **Blind duel real-turn plans always run uncommitted** (the `CommittedPlanReplaysRecords` call site): with A, every
   breakpoint is a re-search, so a plan without records no longer hides its breakpoints.
C. **The clean loop arms the deferred tutor / put site** exactly as the opaque loops do (`acq_deferred || put
   deferred`, uncommitted plan, paid cast, depth > 0). This is a goldfish fix too: a clairvoyant no-commit fallback
   plan with a clean-set tutor now plays the continuation its search scored (index replay at the end of main). It
   moves goldfish play wherever such a turn occurs: the parent's smoke / regression run is needed (play change; accept
   the GT through the normal flow).
D. **SolveWithLookahead never rolls back pass 0.** The overrun guard now requires `sub_depth > 0`, as the pass
   ceiling already did ("Pass 0 ... is never armed: cutting it would leave the root with no completed ranking"). A
   budgeted root therefore always commits a completed ranking (which includes the idle pass where it is owed). It
   re-prices nothing at an unlimited budget (the guard is gated on `gate`). Play change wherever pass 0 used to abort.
   The remaining no-commit case, every candidate dying on the opponent's notional turn (no pass best), is a tie on
   the searched measure among scored candidates; its order (OWN DEATH RANKS LAST site 2 + DROPPED LOSES TIE, then
   value order) is unchanged and is not an unsearched pick.
E. Diagnostic `MTG_SWL_NOCOMMIT_TRACE=1` (print only, default off): `[swl-nocommit]` per budgeted root that commits
   nothing or whose pass 0 overran: the last pass, aborted / died counts, budget, front and pick.

## The other set10 items in this family

### (a) S10__MBurn__Cyclone__00 seq 16-17: Ponder replaced the voted Curator cycle
Same root as item 2. The vote PLAYED `{Scalding Tarn + 5:Curator of Mysteries}` (8 worlds). The next record is
`[search] B T2 main1 d6: pass 1, 28 scored; chose spells[Ponder]`: a single SolveWithLookahead on one blind view,
rooted after the land drop (no land option on its menu), i.e. the executor's breakpoint re-solve. With the fix this
breakpoint is a phase re-search: the post-land board gets the K-vote. **Verified** (replays to round 3, `build/scratch/s10fix-exec/{h,f}/mbc`). int13h reproduces it exactly: seq 16 vote
PLAYED `{Scalding Tarn + 5:Curator of Mysteries}`, seq 17 `[search] B T2 main1 d6: pass 1, 28 scored; chose spells[Ponder]`
(digest a1db630474628257). The fix (f1 = ef3b3268c3): the same seq 16 vote, then the breakpoint (the Tarn's crack) is a
phase re-search, `NC-K vote over 8 worlds, 2 candidates: PLAYED {crack Tarn + Ponder + Ponder}` with per-world
`T4 T8 T9 nw nw T7 nw nw` against `<pass>` (one world). The Curator cycle is no longer on the menu: no world of the
re-search proposed it (the re-entry vote scores its worlds' proposals; the earlier vote's candidate is not carried in).
That is a searched 8-world choice, not a one-view one. The game then diverges (digest 27280de29907fd3e, r3 stop).

### (b) S10__MBurn__Cyclone__00 seq 34-37: a single sample's post-shuffle library cycled the only Cyclone
Same root: `[search] B T3 main1 d6: pass 1, 12 scored; chose no cast (win T4)` is the post-Ponder breakpoint re-solve,
one view. Is there a leak? No. The view (`blindsearch::View`) keeps what Cyclone knows (the Ponder's kept top) and deals the unknown rest from a salt (`Library::BlindUnknownOrder`, salts re-keyed per world: `nclib::RekeySalts`), so the real order is never read. A shuffle INSIDE the view (`Library::ShuffleKnownIntoUnseen`) keeps the world's sampled unseen order and re-inserts only the known cards at random (common random numbers across lines that shuffle at different moments). So the crack line traded the known Cyclone on top for that world's next sampled unseen cards, and in that one world they won on T4. That is unbiased per world in expectation; it is not a tilt toward shuffling, it is one draw. The defect was that one draw decided. With the fix, the post-Ponder breakpoint is a phase re-search, so the crack-and-cycle line must win on enough of the K worlds to outrank the idle pass. **Verified on int13h** (same replay): seq 36 `[search] B T3 main1 d6: pass 1, 12 scored; chose no cast (win T4)` then
seq 37 the Cyclone cycled away. Under the fix the game diverges at r2 (item a), so r3 is a different board; the same
breakpoint route (post-Ponder, resolve_draw_breakpoint) is the one the fix replaces with the phase re-search.

### (c) S10__Stompy__Merfolk__00 seq 83-84: main 2 from a single world; {Call} ties {Mystic + Call}
NOT this root, and the fix does not change it. Two mechanisms, as the review says:
1. Strategy fusion in the main-1 vote (s9fix-vote2 item 5): a candidate that defers casts scores each world's OWN best
   main 2. The deferred-twin design (D(c): c's land in main 1, c's casts pinned for main 2, every world scored with a
   main-2 root filter) removes it.
2. The deciding half: no world sees the lethal attack. Every world reads "A wins T6-T8" because A's model of B's next
   turn has no 2-power attack into an empty board at 2 life (the forecast under-statement, OPEN since set8). Then
   `{Call}` and `{Mystic + Call}` tie even under deferred twins (Mystic adds nothing on any world), and main 2's own search
   (the single-sample fallback, or the K-sample table under MTG_NCK_MAIN2) also sees no reason to cast Mystic. So
   neither the deferred twins nor MTG_NCK_MAIN2 would change seq 83-84. The forecast is the fix for this game.
Deferred twins: building them needs no USER decision (a play change; validate it as one), but it is a separate change
set (the vote, NcK.h FilterScope's main-2 twin, FSLineTail, and the executor's main-2 commit in blind mode) and it
needs an A/B for cost, since it adds one restricted search per deferral candidate per world. NOT built here (one
narrow change set per agent; it would not change this game). MTG_NCK_MAIN2's default is the USER's call after its A/B.

### (d) S10__Cyclone__MBurn__01 seq 19: a {U} Ponder left two lands tapped
**Mechanism (confirmed on int13h, `h/cmb`, MTG_EXEC_TAP_TRACE):** a payment defect, not the vote. The voted plan was
`Tarn(x1) + Ponder + Brainstorm`. `[exec-tap] T2 after-solve float{u0}` then `T2 before Ponder: float{u2}`: the executor's
whole-plan prepay (`TurnSolver::BatchPrepayMainCasts`, AIEngine.cpp after the land block) tapped Watery Grave AND the
fetched Island for the plan's two {U} casts before the Ponder. The Ponder spent one; `{u1}` floated with both lands
tapped. The post-Ponder decision (the plain-cantrip partition truncates the plan at the Ponder; the continuation is
re-decided) then held Brainstorm: the nc_redraw re-entry vote had `Brainstorm` and `<pass>` tied on win turn in every
world (`all 8 worlds proposed the same plan; PLAYED {<pass>}`), and the {U} drained at the end of the phase, so the
held Brainstorm had no mana in Burn's turn. In the rollout and in clairvoyant play the prepaid float is spent by the
recorded continuation, as scored; it is a defect only where the continuation is re-decided, which on a blind duel
real turn is now every breakpoint.

**Fix (bd7d16fff3):** on a blind duel side's real turn the prepay covers the plan only up to and including its first
breakpoint cast (`equip_bp_truncates` = the plain-cantrip / deferred partition, or `is_draw_engine` = an inline
breakpoint). Every later cast is never cast in this pass (the plan is truncated there, or ended for the phase
re-search), so its mana is no longer tapped ahead of the information. Executor only, blind duel real turn only.
Play change in the duel. Unit test: test 2 now also checks the Mountain (the Goblin Guide's {R}) stays untapped and
nothing floats after the Brainstorm breakpoint.

**Replay:** on the fixed build the game diverges before r2 (fixes C and D also change play inside the per-world searches and the forecasts, so the T2 vote's values move), so the
T2 Tarn + Ponder state is not reached (`g/cmb`: T2 vote played Blood Crypt, digest 3c892bde97d4af47 vs int13h
11f084a1c3eca6f3, both stopped after r2). The unit test is the pin.

**Not fixed, noted:** the vote's tie keys do not price a FLOATING mana that the idle pass throws away (a cast that
uses only floating mana against holding it, with equal per-world values). With the prepay fix this float no longer
arises from the prepay; other floats (a ritual's leftover) could still meet the tie. Information, no change made.

## Verification (replays; `build/scratch/s10fix-exec/<arm>/<job>/`, set10 cards.json, one thread, MTG_PGO=0)

Arms: `h` = int13h (the set10 binary `build/scratch/duel/set10/mtg.kab`), `f` = ef3b3268c3 (fixes A-C+D), `g` =
bd7d16fff3 (A-D + item d). All digests are from `out.txt`; a `stop_after_round` game reports avg 16 (unfinished).

| job | arm | stop | digest | cpu ms | what it shows |
|---|---|---|---|---|---|
| S10__Stompy__EE__00 | set10 | - | 5b3c6148c302868d | - | EE dies r7 after Idyllic Tutor without the Wave |
| S10__Stompy__EE__00 | g | r7 | 1bd3d35278c8b8c1 | 5,891,496 | identical through r6 B (lives 17/20 ... 3/14; EE's r6 = Forest + Enchanted Evening as in set10); then Stompy casts World War Hulk -> Apex Altisaur and kills EE in r6 (set10's Stompy cast Fyndhorn + Archdruid there, vote `T7 T9 T7 ...`: a missed kill). So the r7 Tutor turn is never reached |
| S10__Stompy__Cyclone__00 | set10 | - | 064d4a588672f958 | - | seq 70 Brainstorm #2 under "no pass committed" |
| S10__Stompy__Cyclone__00 | g | r5 | (stopped) | - | diverges in r2 (Stompy's r2 turn: lives 20/18 vs set10 20/19); stopped at r3 to free the lane, since seq 66-70 cannot recur |
| S10__MBurn__Cyclone__00 | h | r3 | a1db630474628257 | 2,140,463 | reproduces (a) seq 16-17 and (b) seq 36-37 exactly |
| S10__MBurn__Cyclone__00 | f | r3 | 27280de29907fd3e | 2,499,144 | (a): the post-land breakpoint is an 8-world vote (above); diverges after |
| S10__Cyclone__MBurn__01 | h | r2 | 11f084a1c3eca6f3 | 1,295,126 | reproduces (d): `float{u2}` before the Ponder, `{u1}` lost |
| S10__Cyclone__MBurn__01 | g | r2 | 3c892bde97d4af47 | 1,418,818 | diverges at the r2 vote (Blood Crypt only), (d) not reached |

So neither game-deciding repro can be re-run to its decision point on the fixed build: both games diverge earlier,
because fixes C and D also change play inside the per-world searches and the opponent forecasts (the EE game
diverges on STOMPY's side, which now finds a kill set10 missed). The behaviours are pinned by the unit tests instead
(below), and item (a) shows the new route live: a breakpoint on a blind duel real turn produced an 8-world vote where
int13h made a one-view decision.

`[swl-nocommit]` (MTG_SWL_NOCOMMIT_TRACE) over the g/f replays: 33 budgeted roots committed no pass, 0 had pass 0
overrun (so fix D did not fire in these games). Every one is the "every candidate died on the notional turn" kind:
pass 0 scored all candidates and all died (e.g. EE at 4 life, T4, 79 candidates, `last_pass=1`, pass 1 then cut by
its ceiling); the pick there is the tie order among equally lost lines.

Cost: per-turn cpu on the EE game, fixed vs set10, same boards through r5: +13%, +30%, +19%, +10%, +8%, +3%, +4%, -7%,
+1% (box load differs between the runs, so this is indicative). The r2 Stompy turn of the diverged Cyclone game cost
3,211 s against set10's 1,274 s for a different board; not comparable. No runaway re-entry: across all replays at most
two `ENTER #1` (one bp re-search pass) per game.

## Unit tests (`test/unit/test_s10fix_exec.cpp`; 3 cases, 135 assertions, all pass on bd7d16fff3)

1. A tutor in a clean set (Idyllic Tutor alone, Parallax Wave in the library) on a blind duel real turn: the Wave
   arrives, `BpReSolveRequested()`, TakeTurn asks for another pass, the committed line is cleared and no inline
   re-solve ran (`BpResolves` unchanged). Off the real turn (`t_real` unset): no request. Pins fixes A, B, C.
2. A draw breakpoint (Brainstorm, then Goblin Guide) on a blind duel real turn: a phase re-search, not an inline
   one-view re-solve; and (item d) the Goblin Guide's {R} was not prepaid (the Mountain stays untapped, nothing floats).
   Pins A, B and the prepay cut.
3. A budgeted SolveWithLookahead root with a 1-unit budget: one recorded solve, budgeted, several candidates, sub_depth
   0 committed, used > limit. Pins D (pass 0 completes past the budget instead of falling to `candidates.front()`).

Full unit suite on bd7d16fff3 (lane, 1 slot): 6339 test cases, 4,061,475 assertions, all pass.

## Other sites with the same pattern

- `resolve_draw_breakpoint` (all its callers: the inline cast sites, the section route, the drop re-arm loop, the
  deferred acquisition / cantrip arms at the end of main): intercepted at its entry (bp_depth 0) on a blind duel real
  turn. Its nested call (bp_depth + 1) and the site-9 post-entry re-solve inside it are unreachable there now.
- Site-9 post-entry twin in the cast loop (`pe_blind`, view tag 0x5045): routed to the phase re-search too.
- Birthing Pod chain site (view tag 0x504F): NOT changed. No small-set deck has a Pod; it still makes a one-view
  decision on a blind duel real turn. Same one-line route applies if a Pod deck enters the duel set.
- Main 2 FALLBACK (`TakeTurn`, the no-committed-play branch, view tag `fb_tag`): main 2 of a blind duel side is
  always this one-sample SolveWithLookahead unless MTG_NCK_MAIN2 (OFF, the USER's call after its A/B). A main-2
  breakpoint re-search re-enters this same fallback. That is item (c)'s first half; unchanged here.
- `SolveWithLookahead`'s remaining `best_plan = candidates.front()` cases: only when no pass has a best, i.e. every
  scored candidate died on the opponent's notional turn (an exact tie on the searched measure, ordered by OWN DEATH
  RANKS LAST site 2 and DROPPED LOSES TIE). Left as is.
- FullSearchLine / FullSearchLineHybrid: not audited for an equivalent pass-0 abort in this change.

## Kinds and what moves

- A, B, item-d prepay cut: play changes on a blind duel side's real turn only (duelhook::t_real is the state). Not
  levers; no flag. Goldfish and clairvoyant play are untouched by these.
- C (clean-loop deferred arm) and D (pass 0 never rolled back): play changes everywhere, goldfish included (C: a
  no-commit fallback plan with a clean-set tutor / put now plays its scored continuation; D: a budgeted root whose pass
  0 overran now plays its completed ranking instead of the static-value front). Goldfish smoke / regression GT will
  move wherever either occurs; accept through the normal flow after the parent's tier run. Not run here (no full-box
  runs in this brief).
- E: diagnostic only.

## int13i

The fix branch is cut from int13i (240fc0995b) and every changed line is the int13i code as it stands, so int13i has
both mechanisms unchanged (the clean loop with no deferred arm, committed blind plans without records, the inline
one-view breakpoint re-solve, the pass-0 rollback, the whole-plan prepay). The two full games were not replayed on
int13i (lane contention; the int13h baseline replays already confirmed (a), (b), (d), and the int13i code at these
sites is identical to int13h's: `git diff 0c6c1f2100 240fc0995b` leaves AIEngine.cpp and GameEngine.cpp untouched, and TurnSolver.cpp's 111-line change does not touch the pass-0 guard). So int13i has the same executor mechanisms as int13h (its search values can differ through the TurnSolver change).
