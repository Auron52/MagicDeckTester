# s10fix-nowin: no-win ranking by survival, and suspended burn counted (set10 review items)

Branch `wip/s10fix-nowin` off `origin/wip/ctl-int13i` (240fc0995b). This was inference-only work. No build,
no unit-test run and no lane replay were done. The changed TUs were checked with `g++ -fsyntax-only`, using
the int13i-heldup compile flags (`logs/duel/s10fix-nowin-syntax.sh`; result at the end).

Files: `src/ai/NcK.h`, `src/ai/AIEngine.cpp`, `src/ai/TurnSolver.cpp`, `src/ai/HeuristicArm.h`,
`test/unit/test_s10fix_nowin.cpp` (new, registered in `CMakeLists.txt`).

## Item 1: among no-win candidates, survival ranks before progress

USER: *"Yes, certainly. Even if none find the win the longer you can survive the better chance you have of
turning things around. We should try to stabilize by clearing their board, removing their combo etc. even if
we are unlikely the win in the long term."*

### Mechanism (why survival lost)

There are two separate routes to a no-win decision, and both were wrong.

1. **Every world finds no win (S10__Merfolk__EE__01 seq 62).** Each world's FS returned `<none>`, so the
   NC-K vote has nothing to count (AIEngine.cpp ~6180, "the play falls to the no-win choice"). The fallback
   (AIEngine.cpp ~6640-6800) is `SolveWithLookahead` on **sample 0 alone**. The K-world plateau loop only
   runs under `MTG_DUEL_WINPROB` or `MTG_NCK_MAIN2`, and both are OFF. In that one world all 9 root rows had
   the same graded leaf (`...226` = `kOppDeathBase - 5`: dead on the same turn). The tie therefore went to
   `plan.value`: Presence+Grove v=200 beat Opalescence v=100. SWL already ranks the graded death turn ahead
   of `plan.value`, but one world cannot tell "dies in every world" from "dies in this world only".
2. **Some worlds win (the vote runs).** `nck::Pick` already had a survival key (3a, summed DR survival
   turn), but it compared a plain sum. Worlds where the line stays alive past the opponent's next turn were
   not separated from worlds where it dies a turn later.

### Fix (default ON, escape lever `MTG_NCK_NOWIN_SURVIVAL=0`, heurarm slot `NCK_NOWIN_SURVIVAL`)

* **Plateau K-world survival pick** (AIEngine.cpp ~6656-6800). On a pre-combat main where every world
  found no win, the plateau loop now runs (`nowin_surv`) even with `MTG_DUEL_WINPROB` off. It is the same
  machinery: the outermost SWL of each world records `(plan, win, tb)` for its committed pass's candidates,
  and `WpTable::Add` now also carries `surv = nck::SurvivalTurn(tb)`.
  `nck::SvPick` (NcK.h ~989) ranks sample 0's candidates by, in order:
  1. rollout-win share;
  2. **alive share**: the fraction of measured worlds whose survival turn is past `now`, i.e. alive after
     the opponent's forecast turn;
  3. **mean survival turn** (a later own death is better; alive counts as max+1);
  4. mean win turn.

  An exact tie keeps sample 0's own SWL choice. So `plan.value` / PROGRESS_TIE still decides among lines
  that survive equally, and survival only ranks ahead of it. Candidates measured in fewer than half the
  worlds are skipped (the existing WpPick sparse rule).
* **Vote alive key** (NcK.h `Agg::alive`, `Pick` key 3a'). Within equal win count and equal summed win
  turn, the share of no-win worlds still alive after `now = state.turn_number` ranks ahead of the summed
  survival turn. It sits ahead of the land, cost and index keys.
* Order-only. Every candidate is still scored in every world, the idle pass stays a candidate, and the
  result is a choice among searched plans. There is no greedy pick.
* Cost: on main-1 all-no-win decisions only, K-1 extra SWLs (one DecisionBudget each, budget-charged as the
  existing plateau loop is). The replay trace gets K `[search]` records per such step.

### Are stabilizing lines visible to the key?

* **Clearing their board: yes.** Beyond its own turns, the forecast keeps attacking with the opponent's
  existing board (DuelChannel.cpp ~4760). Killing a creature therefore shows up as a later death turn or as
  survival, and both keys above see it.
* **Removing a combo piece or a future threat: only inside the forecast window** (about 3 opponent turns).
  After that the opponent adds nothing, so any two lines alive at the horizon tie on these keys.
* What would make them visible beyond the window is a horizon clock key: for alive-at-horizon lines, our
  life divided by the opponent's on-board power, then our life. That is a valuation, so it is a USER
  question below. I did not add it.

### Expected repro changes

* **S10__Merfolk__EE__01, r4 B main 1 (seq 62).** The plateau now runs (`[wp-k] ... nowin_surv=1` under
  `MTG_NCK_TRACE=1`). Opalescence is picked over Presence+Grove if any worlds' forecasts kill the no-blocker
  lines on r5 while Opalescence lives. If the forecast under-statement (s10fix-forecast's item) keeps every
  world dying on the same turn, they still tie and Presence+Grove stays. Repro: stop after round 4 and read
  the `[wp-k] cand` lines (`s<surv>` per sample).
* **R14__EE__Merfolk__02, seq 40-44: not changed.** That is a 6/8 vs 6/8 win-count tie decided by the
  summed win turn, which ranks before survival. See the USER question below. The 6/8 optimism itself is
  the forecast agent's item.
* The window scorer `FovScore` (DuelChannel.h:740) already orders loss > win > leaf clocks, so it needed no
  change.

## Item 2: a suspended spell valued at nothing

USER: *"Why does that happen? Don't we look ahead enough to see the damage? But yeah, if there is anything
considering the damage we should be considering it for next turn."*

### (a) Root cause: mostly a tie, sometimes a genuine option difference; no search defect found

* In the set10 traces the suspend **ties** the pass far more often than it loses: 227 tied FS root rows.
  The rows that read "slower" are mostly `no better than` tie-prune labels, or FS first-win leftovers, and
  not measured losses.
* The real worse vote cells are S10__MBurn__EE__01 seq 14 (worlds 3, 5), seq 28 (world 3: T9 vs T6) and
  S10__MBurn__Cyclone__00 seq 7 (world 2). In each of them, SUS's exhaustive d4 no-leaf pass found no win
  where BASE's found one, and budget was left over (a rollout pass followed), so this was not a budget cut.
  The vote key is main-1 only, and land-only's continuation includes this turn's main 2: it can still
  suspend then, cast Bolt instead, or keep the Rift for a creature. In options, "land now" contains
  "suspend now", so a slower SUS cell is a real flexibility or mana-use difference.
* The set8 main-2 "slower" rows (`<pass>` T4 vs `(no cast)` T5). `(no cast)` **was the suspend,
  mislabelled**: `PlanDesc` (TurnSolver.cpp ~3794) did not list Suspend actions. Fixed (log text only;
  every PlanDesc caller was checked and is log/trace). The remaining one-turn gap is most likely timing
  (an upkeep arrival before Swiftspear, so no prowess, against a later hard cast). I could not prove that
  without a replay, which I did not spend.
* Noted but not changed: the arrival's burn fan (`CastOffSuspend` -> `FixedBurnCandidates(all_legal=true)`,
  SpellEffects.h ~40363) also enumerates self and own-creature targets, even though MidrangeBurn has
  `PrunesOwnFixedBurnTargets`. This costs work and does not change the outcome. USER question below.

### (b) Plain answer for the USER

Yes, the look-ahead sees the damage. A suspended Rift Bolt arrives at our next upkeep
(`ProcessSuspendArrivals` -> `CastOffSuspend`). It is cast at the opponent's face by default, or at the
target the boundary fan searches, and the 3 damage is in every line that reaches that upkeep. The search
values it as nothing when **that damage does not change the turn we win** (or, now, how long we survive).
Two lines with the same win turn tie, and the tie used to fall to `plan.value` and list order, where
"pass" came first. Three things make that tie common:

1. holding keeps every option open (cast it main 2, Bolt instead, hold for a creature);
2. the forecast does not model EE's land destruction, so "use the mana now or lose it" is invisible
   (S10__MBurn__EE__00 seq 95, Opalescence/Verse);
3. in blind mode the voted line commits main 1 only, and main 2 is re-decided on one sample, where the
   suspend tied the pass and lost on list order.

### (c) Fix: exact-tie key for committed future damage (default ON, escape lever `MTG_NCK_FUTURE_DMG_TIE=0`, heurarm slot `NCK_FUTURE_DMG_TIE`)

`nck::CommittedFutureDamage(plan)` (NcK.h ~1027) sums `params.damage` over the plan's Suspend actions whose
card is DirectDamage with Any/Player targeting.

* **Vote** (`Pick` key 3c'): applies only after every measured key ties (wins, win turn, alive, survival,
  land, cost). The higher committed damage wins, and the index decides after that.
* **SWL root** (TurnSolver.cpp ~149584, ~151280, ~151490): at the duel hex search root (outermost,
  non-rollout), after every graded key and before `plan.value`. The candidate with more committed damage
  ranks ahead, and a higher-damage twin is exempt from the "no better than" tie-prune so it gets scored.
* It is order-only: it never overrides a measured difference.

### Expected repro changes

* **S10__MBurn__EE__00, r8 A main 1 (seq 95):** cand 3 {Mountain + suspend Rift} is played over cand 1
  (exact tie, now decided by key 3c').
* **R14__EE__MBurn__01, r3 B main 2 (seq 42):** the suspend is chosen over `<pass>` (both T5).
* **S10__MBurn__Cyclone__00 seq 45, S10__MBurn__Stompy__01 seq 5:** the suspend is chosen.
* **Not covered:** the FS pass-root agreement path (R14__EE__MBurn__01 seq 23-24). Every world agreed on
  Swiftspear-only, and FS's first-win exit means the "Swiftspear + suspend" twin was never scored. A
  tiefix-style hold for an "incumbent + suspend" twin would cover it; I left that out of this change.

## Unit test

`test/unit/test_s10fix_nowin.cpp` covers:

* the `Pick` alive key (and that a win count or win turn still ranks first);
* the `Pick` damage key (never over a measured difference, after cost and land);
* `SvPick`: the seq-62 shape, tie keeps prefer, rollout win first, alive beats mean survival, sparse rule;
* `WpTable` surv carry and the `SurvivalTurn` constants;
* `CommittedFutureDamage` (Rift Bolt suspend = 3, two = 6, Lightning Bolt cast = 0);
* the heurarm slots.

It has NOT been run (no builds in this pass).

## Syntax check

`g++ -std=gnu++20 -fsyntax-only` (int13i-heldup flags) on `test/unit/test_s10fix_nowin.cpp`, `src/ai/AIEngine.cpp`, `src/ai/TurnSolver.cpp`: **RC=0, no diagnostics**. Not linked, not run.

## USER questions (each with the default taken)

1. **Survival before the summed win turn when win counts are equal?** In R14__EE__Merfolk__02 seq 40-44,
   two lines both win 6/8 worlds. The faster summed win turn decided it, although the other line survives
   longer in its no-win worlds. Default: unchanged (the win turn ranks first).
2. **A horizon clock key for lines alive at the forecast horizon?** It would be our life divided by the
   opponent's on-board power, then our life. It makes stabilizing (a removed combo piece, fewer future
   threats) visible beyond the ~3-turn forecast window. It is a valuation, so the USER owns it. Default:
   not added.
3. **Suspend arrival burn fan: drop self and own-creature targets for decks with
   `PrunesOwnFixedBurnTargets` (MidrangeBurn)?** The s9fix-suspend record says the USER limited self-target
   prunes to the control decks, so I left it. Default: unchanged (all_legal).
