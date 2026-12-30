# tiefix: equal-valued plans, and the tie went to the plan with more casts

Branch `wip/tiefix` off `origin/wip/ctl-int13g` (098f9e8f5a). No build, no games (brief): every TU touched passes
`-fsyntax-only` (`logs/duel/tiefix-syntax.sh`, flags from `build/wt/ctl-int11/compile_commands.json`). Evidence is the
existing int13e repro logs (`build/scratch/int13e_repro/m4/{batch.err,trace/*_duel.json}`, binary int13e 233d648319).
Line numbers below are int13g's (unmodified tree) unless marked "tiefix".

## Summary

| defect | exact tie? | where the tie fell | fix | flag (DEFAULT ON, `=0` old) |
|---|---|---|---|---|
| 1 S9__Stompy__MBurn__01 r4 A: two Worldly Tutors for one Craterhoof | the one-Tutor plan was **never scored**: the first in-horizon win ended each world's node. set9 measured both plans: T6 on all 8 worlds, an exact tie | FSLineWin pass root, the breakpoint-node child's in-horizon exit (TurnSolver.cpp 141368-141389); the agreement shortcut then played it with no vote (AIEngine.cpp 5649 / 6418) | the spare-instant HOLD and tie at the FSLineWin pass root | `MTG_FS_SPARE_INSTANT_TIE` (heurarm `FS_SPARE_INSTANT_TIE`) |
| 2 S9__EE__MBurn__01 r2 B main 2: Fireblast for both Mountains on turn 2 | **yes**, on every scored key | SolveWithLookahead's root ranking, the last key `plan.value` (TurnSolver.cpp 151294) | the spare-instant order before `plan.value` | `MTG_SWL_SPARE_INSTANT_TIE` (heurarm `SWL_SPARE_INSTANT_TIE`) |

Both are the vote's already-shipped spare-instant bit (`MTG_NCK_SPARE_INSTANT_TIE`, s9fix-vote2 item 6, DEFAULT ON) at the
two roots where one search takes a plan without the vote: between two plans equal on every scored key, the one whose plan
is the OTHER plus one or more INSTANT casts ranks second. Same helper, same keys (`nck::SpareInstantReducedKeys`).

## Defect 1: the NC-K agreement path (S9__Stompy__MBurn__01 r4 A main 1)

**Record (int13e `trace/S9__Stompy__MBurn__01_gi9861_duel.json` step 42):** every world:
`passes: 1=d1/no-leaf/16 opts/no win, 2=d2/no-leaf/16 opts/no win, 3=d3/no-leaf/1 opts/win T6*`, root options
`win T6 v=400 [bp child] land=(defer): Worldly Tutor + Llanowar Elves + Worldly Tutor`; then
`NC-K: all 8 worlds proposed the same plan; PLAYED {...}` and `[nc-k] ... agree0=8 proposed=1 cands=1 rounds=0`
(batch.err 366900).

**Mechanism.**
1. FSLineWinBody (TurnSolver.cpp) scores the root plans in move order (declared value, so the two-Tutor plan, v=400,
   precedes the one-Tutor plan). The two-Tutor plan pends at the first Tutor's breakpoint; its first node child reaches
   T6 at the d3 horizon edge, and the node-child in-horizon exit (141368-141389) returns at once: the only holds there are
   the static-index tie (`idh_hold_for`) and the held tie end `tie_owed_end()` (140540), which is owed only to a
   dropped-cast or life-spending incumbent. Neither applied, so pass 3 scored ONE option ("1 opts"); the one-Tutor plan's
   T6 was never measured. (The progress tie and the life-twin hold live only on the plain-plan exit, 141851ff, and would
   not have held for a Tutor anyway: no life, no opponent damage.)
2. All 8 worlds therefore proposed the same key, so `n_prop == 1 && own[0] == cand[0]` (AIEngine.cpp 5640-5657): no vote,
   world 0's line played (6418). `MTG_NCK_SPARE_INSTANT_TIE` lives only in the vote's cost block (AIEngine.cpp ~6221-6245),
   so it was never read.
3. In set9 the same decision reached the vote (cands 8 and 11, T6 on all 8 worlds), which is where vote2 item 6 measured
   the exact tie.

**Fix (tiefix TurnSolver.cpp 140490-140508, 140564-140590, 140612-140616, 140852-140863, 141183, 141631):** the spare-instant
tie at the FSLineWin pass root, built on the existing held tie end:
- `spare_root`: pass root (`bp_root`), decision root (`g_rollout_nest == 0`), a duel side (`state.duel_hex_search`),
  `nck::SpareInstantRootOn()`, and not under an NC-K INCLUDE filter (the vote scoring one candidate: every admitted plan
  carries that one key, so none can be owed; the vote's own bit orders those candidates).
- `best_spare` = the incumbent root plan's spare-instant reduced keys (`nck::SpareInstantKeysOf`), stamped with every new
  incumbent (`stamp_root_cost`); cleared where a held this-turn kill replaces `best` directly.
- `spare_tie()`: this plan's `nck::RootKey` is one of `best_spare` (the incumbent = this plan + instants), unless the plan's
  apply DROPPED a cast the incumbent made, or (plain plans, where the progress tie reads it) it leaves the opponent HIGHER
  than the incumbent did. So it ranks after the dropped-cast and progress keys.
- `tie_owed_end()` also holds for an incumbent with a non-empty `best_spare` (both exits use it, so the node-child exit
  now holds too); `cut_best()` searches an owed plan with the inclusive cut; `drop_tie_wins()` lets it take an equal win
  turn; the post-apply skip (`tie_owed`) and the progress hold's node skip keep it.
- Cost guard: while the held end is owed ONLY spare ties (no dropped-cast / life-twin incumbent, no progress hold, no
  static-index tie), a plan that is not owed is skipped BEFORE its apply (the post-apply skip would drop it anyway, after
  paying its apply and, for a breakpoint node, every child).
- An incumbent with no instant leaves `best_spare` empty: the node ends exactly as before.

Effect on the repro: the two-Tutor child's T6 holds the node; the one-Tutor plan (its key is a reduced key: either Tutor
removed) is applied and its child scored with the inclusive cut; T6 takes the tie; its own reduced keys (Elves alone) stay
owed, and if that line does not also win T6 the node ends on the one-Tutor plan. Each world proposes one Tutor, and either
the worlds agree on it or the vote decides (with its own spare bit).

## Defect 2: main 2 (S9__EE__MBurn__01 r2 B, int13e seq 28)

**Record (`trace/S9__EE__MBurn__01_gi9831_duel.json` step 28):**
`[search] B T2 main2 d5: pass 3, 4 scored; chose spells[Fireblast] (no win)`, rows
`no win leaf=9223372036853727225 v=400 spells[Fireblast] <= chosen` / the same `v=400 spells[Fireblast]` /
`... v=0 (no cast)` / `... v=0 <pass>`. Burn 20, hand Chandra, 2x Searing Blaze, Rift Bolt, Swiftspear, Fireblast,
Mountain; after it: no lands.

**It is an exact tie on every scored key.** SolveWithLookahead's ranking (TurnSolver.cpp ~151230-151294): win turn (all
no win) -> own death this turn (none: `MTG_OWN_DEATH_RANKS_LAST`) -> fb-strict / Soulstoke / inf-life (n/a) -> life danger
(`MTG_DUEL_LIFE_LEAF`, OFF) -> graded leaf: all four `9223372036853727225` = `kOppDeathBase - 6` (kOppDeathBase =
INT64_MAX - 2^20), i.e. "Burn dies on turn 6" on every line -> life twin (different plays: not twins) -> own-life tie
(`MTG_DUEL_LIFE_TIE`, the USER's open lever, OFF) -> dropped cast (none dropped) -> `plan.value`: 400 vs 0. One point per
cast, so the busier plan won.

**Fix (tiefix TurnSolver.cpp 149476, 151162-151171, 151226, 151369-151370):** `spare_swl` = the OUTERMOST solve
(`_root_state_scope.old == nullptr`, `g_rollout_nest == 0`: the real decision, the K = 1 fallback, the death-rank
measurement), a duel side, `nck::SpareInstantSwlOn()`. A new key just before `plan.value`:
`nck::SpareInstantPlanOrder(plan, pass_best, &state)` (lazy, once per candidate) -- the candidate whose plan is the other's
minus one or more instant casts ranks first. Fireblast's reduced key (no actions) is `<pass>`, the key of `(no cast)` and
`<pass>`, so `(no cast)` takes the tie and Burn keeps both Mountains. The exact-tie prune (`tie_prune_here`, unbudgeted
root only) exempts a candidate that would take this tie, as it does the life twin. Rollouts are untouched (the playout
policy keeps `plan.value`).

**Same shape as s9fix-life2 item 7?** Yes (a flat no-win plateau, `plan.value` the last key), but item 7's busy part was
two Sterling Grove ACTIVATIONS, not instant casts, so this order does not reach it; item 7's proposal (an EE provider
prune) is still the USER's call.

## Flags

| flag | heurarm slot (tail) | site | default |
|---|---|---|---|
| `MTG_FS_SPARE_INSTANT_TIE` | `FS_SPARE_INSTANT_TIE` | FSLineWin pass root: hold + tie | ON (`=0`: the old early end) |
| `MTG_SWL_SPARE_INSTANT_TIE` | `SWL_SPARE_INSTANT_TIE` | SolveWithLookahead outermost root: order before `plan.value` | ON (`=0`: `plan.value` decides) |

Readers: `nck::SpareInstantRootOn` / `nck::SpareInstantSwlOn` (NcK.h). Shared helpers (NcK.h): `InstantCastMask` (the
vote's own instant reading, moved out of AIEngine.cpp; byte-identical there), `SpareInstantKeysOf`, `SpareInstantOrder`,
`SpareInstantPlanOrder`. Kind: an ORDER among exact ties (nothing removed, no unscored pick, the idle pass stays a
candidate), the twin of an already-ruled DEFAULT ON key -- hence ON.

## Expected changes

- Duel sides only; goldfish byte-identical (both gated on `duel_hex_search`), so smoke / regression GT should not move.
- FSLineWin root: wherever the first in-horizon win casts an instant and a plan without it ties. Typical: a second
  tutor / cantrip that adds nothing measured; a burn instant that does not change the opponent's life where the progress
  tie reads it (one that lowers the opponent's life keeps the progress tie: the spare tie ranks after it). Cost: the held
  window scores the owed plans and builds a root key per remaining plan; no other plan is applied (pre-apply skip) unless
  a progress / dropped-cast / life-twin hold already applied it.
- SolveWithLookahead root (main 2 and the no-win fallback): on a tie the leaf cannot split, an instant is held rather than
  cast. For burn decks: a burn spell whose effect the leaf does not see (a saturated "we die on turn N" leaf) is held at
  main 2; the lookahead models casting it at the opponent's end step (W3-HOLD), so holding is not measured as a loss.
- Interaction with the vote: none needed; the vote's bit already orders cross-world ties, and agreement now carries the
  same order.

## Repros

Same jobs as int13e (`build/scratch/int13e_repro/m4/manifest.json`, `MTG_DUEL_STOP_AFTER_ROUND=4 MTG_NCK_TRACE=1`, run
as `build/scratch/int13e_repro/run.sh` does, with a tiefix build):
1. **S9__Stompy__MBurn__01, round 4, A main 1** (int13e seq 41-46; set9 seq 47): ONE Worldly Tutor cast, the other kept.
   Every world's `pass 3 (d3) root options` should list at least two options with the one-Tutor plan chosen; the `[nc-k]`
   line either agrees on it (`agree0=8`) or votes. `MTG_FS_SPARE_INSTANT_TIE=0` restores both Tutors.
2. **S9__EE__MBurn__01, round 2, B main 2** (int13e seq 28): `[search] B T2 main2 ...; chose (no cast)` (or `<pass>`),
   Burn keeps both Mountains. `MTG_SWL_SPARE_INSTANT_TIE=0` restores Fireblast.
Caveat: either game can diverge before the cited seq (the FS rule can change an earlier exact tie of the same kind), as
int13e itself diverged from set9; then judge from the first decision of the same shape.

## Tests

`test/unit/test_tiefix_spare.cpp` (registered in CMakeLists.txt beside test_s9fix_vote2.cpp): the instant mask (Worldly
Tutor, Fireblast instants; Natural Order not), the two-Tutor reduced keys and pairwise order both ways, Fireblast vs the
idle pass (`<pass>`), no order for an added sorcery / a different instant / a different land, the key-form order, and the
two heurarm slots at the enum tail with `=0` / `=1` per-job overrides. Not built or run (brief: no builds).

## Open items for the USER

1. **The graded no-win leaf saturates on a death turn (a valuation, USER-owned; no change made).** Defect 2's four lines
   all read `kOppDeathBase - 6` ("Burn dies on turn 6"), whether EE ends the turn at 16 or 12 and whether Burn keeps two
   lands or none. Under death-rank, lines that die on the same turn are not told apart by anything else, so every such tie
   falls to the tie order. tiefix fixes the order (the cheaper plan wins), but the leaf is still blind to how much each
   line spent. Should the death-turn leaf carry a secondary key among equal death turns (e.g. the opponent's life, or our
   remaining lands and cards)? Default taken: none (that is a valuation with an A/B and your call).
2. **Spare tie vs progress tie at the FSLineWin root (information, ordered as the existing keys imply).** A burn instant
   to the face that lowers the opponent's life is NOT a spare instant there (the progress tie, ON, prefers the lower
   opponent life and ranks first). At SolveWithLookahead (main 2) there is no progress key, so the same Bolt IS held on an
   exact tie. If you want the progress reading at main 2 too, that is a separate key.
