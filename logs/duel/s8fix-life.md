# Set8 fix group `life`: our life spent for nothing

Agent s8fix-life, 2026-12-29. Inference only: no builds, no unit-test runs. Every changed file passed `g++ -fsyntax-only`
(flags from ctl-int11's compile_commands.json). Base: `origin/wip/ctl-int12` f8d8f09d1 (the set8 binary). Branch:
`wip/s8fix-life`.

Inputs: `logs/duel/set8-review/EE-Merfolk.md` (finding 3: games 2, 3, 5), `Cyclone-Stompy.md` (G2 seq 5, the Turntimber
pays), `Merfolk-Stompy.md` (game 1 seq 9, Waterlogged Grove), `EE-Stompy.md` (S8__EE__Stompy__02 seq 34,
S8__Stompy__EE__02 seq 15-16, added by the coordinator), and `logs/duel/s7fix-vote.md` (the `MTG_NCK_WASTED_LIFE_TIE`
key).

## The theme, and the USER rulings it rests on

EE died at exactly -1, -1 and 0 in three EE-Merfolk games after paying for fetches and shocks whose mana a free land
also gave. The USER (12-28): *"In a deck with shock lands we may choose to be a bit cautious, but it would be rare to
hold back on casting things to avoid the 2 damage. Either way the search can make the decision as to whether we should
hold back to save the life as the damage should be taken exactly when we need to take it to play our spells."*
Objective: win probability (USER 12-26).

So the rule implemented here is narrow on purpose. **Two plans that make the same plays this turn, on a different mana
base, are "life twins". Among twins the search scores exactly equal, the one that spent less of our life ranks
first.** A shock that enables a cast is not a twin of the line without that cast, so "hold back to save the life"
stays a search decision, as ruled.

## Item 1: where life was not priced (mechanisms, with code refs)

There are three sites where a root plan is chosen among equal scores, and none of them looked at our life:

| site | what decided the tie | set8 case |
|---|---|---|
| **SolveWithLookahead's root ranking** (TurnSolver.cpp, the `better` chain after the candidate's rollout). This is the duel no-win fallback ("the play falls to the no-win choice") and every own turn inside a rollout. | win turn, then own death, then the graded leaf, then **`plan.value`**. A fetch crack is an `ActivatePermAbility` / `SacLandSearch` action with `Action::eval = k = 1` (CollectActions' activation table, `a.eval = ... : k`), so a plan that cracks reads **v=101 against v=100** for the same spells off a free land. That is the "+1 leaf bias" the reviewers saw. Between a paid shock and a basic, `plan.value` is equal and the enumeration order decides (the paid entry is listed first). | S8__Merfolk__EE__01 seq 36: every line died on the forecast's turn 4 (leaf `kOppDeathBase - 4` on all 10 options), and `Wooded Foothills -> Temple Garden paid + Enchantress's Presence` (3 life, v=101) beat `Plains + Presence` (0 life, v=100). EE died at exactly 0. |
| **FSLineWin's pass root** (each world's own proposal; FSLineWinBody root loop). | The first plan to reach the best win turn keeps it; every later plan is searched with the strict cut `best - 1` (`cut_best()`), so a twin can never tie it. `MoveOrderPlans` puts the higher `plan.value` first (the crack's +1) and, on equal value, the paid shock first. | S8__EE__Merfolk__02 seq 10: on all 8 worlds `Temple Garden[rad] + Utopia Sprawl` reached T7 first; `Forest + Utopia Sprawl` read only "no better than T7". All worlds agreed, so no vote ran. S8__EE__Merfolk__01 seq 26 (crack to a Forest vs the free land) and seq 42 worlds 1-2 (`TG[rad] + Opalescence` T8/T10 vs `Plains + Opalescence` "no better than"). S8__Stompy__EE__02 world 6 (the unpinned crack to an untapped Temple Garden vs the `>Forest` pin, "no better than T8"). |
| **The K-sample vote's exact-tie order** (AIEngine.cpp NC-K, `nck::CostTieKey`). | death turn, land key, then the realised cost: a dropped cast, then `nck::WastedLife`, which counts only life spent with **nothing cast and nothing else done**. | S8__Stompy__EE__02 seq 15-16: the unpinned crack (Temple Garden untapped, 3 life) tied the pinned `Wooded Foothills>Forest` (1 life) exactly at 1/8 and won on candidate order, because Sterling Grove was cast. |

## Item 1 fix: the life twin (DEFAULT ON, a tie order)

New header `src/ai/LifeTwin.h` (one shared reader for the flag, read by both TurnSolver and AIEngine):

- `lifetwin::SpellsKey(plan, root)`: every declared action except the land drop (`PlayLand`) and the land-search
  activations (fetch cracks). Each action is keyed by its kind, card, X, tutor target and every root axis
  `nck::AppendActionAxes` names. The plan-level choices that are not about the mana base are included too: dig, tutor
  pick, sacrifice pins, reflection / attack-hold pins, tap and freshness modes, the banked-hold and dork-release
  variants. So is whether a land is dropped at all. An Aura whose target is one of OUR lands (battlefield, hand or
  library) is keyed as "a land", so Sprawl on the Temple Garden just played and Sprawl on the Forest just played are the
  same play. Any other target keeps its number.
- `lifetwin::Twins` / `Order`: same key, same dropped-cast status, same number of spells actually cast, both measured.
  Then the plan that lost less life ranks first. An unmeasured plan (a wave variant, a `PassLine`) is never a twin.
- Flag `MTG_LIFE_TWIN_TIE`: DEFAULT ON, `=0` restores the old order at all three sites. **Duel sides only**
  (`GameState::duel_hex_search`): goldfish smoke / regression GT cannot move.

The three sites:

1. **SolveWithLookahead** (`twin_tie`, `twin_order()`): a new key **after the graded leaf and before**
   `MTG_DUEL_LIFE_TIE`, the dropped-cast key and `plan.value`. Our life after the candidate's own turn (`own_after`,
   already measured for WP-L 3) and its spell count (`root_casts`) are compared against the pass's best. It is computed
   lazily, only on a duel side with a different life total. The exact tie prune (`MTG_LA_TIE_PRUNE`, inside rollouts)
   no longer skips a cheaper twin, since that twin can now win a tie.
2. **FSLineWin pass root** (`life_tie_root`, `life_tie()`): while the incumbent spent our life, a later twin (key
   computed once per plan, lazily) is searched with the **inclusive** cut, and an equal win turn replaces the incumbent
   when its apply spent strictly less life. This is the same mechanism as s7fix-vote's dropped-cast tie
   (`drop_tie_wins` now covers both). The incumbent's record is set in `stamp_root_cost`. The three held this-turn-kill
   sites (`idh` holds) invalidate it. The extra cost is only the inclusive searches of twins behind an incumbent that
   paid life.
3. **The vote** (AIEngine NC-K): each aggregated candidate gets a twin record from its line's `root_*` stamps. A
   candidate with a cheaper twin takes the "life spent for nothing" bit of `nck::CostTieKey`, applied after the land and
   dropped-cast keys and before the `MTG_NCK_VALUE_TIE` re-rank. Exact aggregate ties only.

**Classification: a play change, sound in the sense the brief asks for. It is a tie order: it removes nothing at any
budget, a strictly better line still wins everywhere, and "do nothing more" is untouched (the pass is a twin only of
another plan that plays nothing on the same land status).** It is not a mathematical dominance: the two lands are
different objects (a Temple Garden on the battlefield taps for W next turn, the Forest kept in hand does not; a fetch
thins the deck). But between plans the search scored exactly equal, those differences were measured as worth nothing,
and the USER's ruling says the life should not be paid then. Hence DEFAULT ON. Smoke / regression cannot move (duel only),
so it needs the duel set A/B, not a GT accept.

### Relation to `MTG_DUEL_LIFE_TIE` (the USER's open question, still OFF)

It partly subsumes it. `MTG_DUEL_LIFE_TIE` ranks ANY life spent among ties, including life that bought a different set
of plays, and only against a `pressures_life` opponent. The life twin ranks only twins, against any opponent. What
`MTG_DUEL_LIFE_TIE` still adds: a tie between plans with DIFFERENT plays, such as "shock + an extra 1-drop" tied with
"basic, no 1-drop". Per the ruling ("it would be rare to hold back on casting things"), that one stays the USER's call.
The life twin's key sits before it in the chain, so the two never disagree when both are on.

## Item 2: noise edges (the vote breaks exact ties only) -- lever, DEFAULT OFF

Most reviewer cases are not exact ties. One world differs by noise:

- Merfolk-Stompy game 1 seq 9: Grove + Speaker read T12 on world 1, where Sanctum + Speaker read no-win.
- Cyclone-Stompy G2 seq 5: 8/8 against 7/8 for other fetch targets.
- The Turntimber pays: one world, one turn (world 2 T3 against no-win inside the proposal).
- EE-Merfolk game 2 seq 42: world 2 T10 against no-win.

Inside each world the twin fix turns an exact tie into the cheaper proposal, so fewer worlds propose the pricier land.
The cross-world comparison of two twins on a noisy cell is still a measured difference.

`MTG_NCK_LIFE_TWIN_POOL` (DEFAULT OFF, the USER's call): in the vote, a cheaper twin takes, on every world, the better
of its own value and every pricier twin's value (`lifetwin::PoolTwins`). The two then read as one decision, and the
exact-tie bit plays the cheaper one.

- The premise: a per-world difference between twins is search noise, not the land's effect.
- It is lossy where that is false (the untapped dual really does enable next turn's WW).
- Limitation: only fully scored twins are pooled. A twin the sound bound cut has no line to play (seq 42's
  `Plains + Opalescence` was bound-cut after worlds 0-3).

The vote agent's `MTG_NCK_RESCORE_WT` (wip/s8fix-vote) re-scores the win-turn deficit cells. That addresses the same
cases by re-pricing (a sound shape), and should be measured first. This lever is the fallback if it does not.

## Item 3: the two EE-Stompy instances (coordinator addition)

**S8__EE__Stompy__02 seq 34** (r3, an in-play Wooded Foothills cracked to an untapped Temple Garden, 18 -> 15, then
Utopia Sprawl + Sterling Grove). A basic Forest made the same plays for 1 life.

- **Replay 1** (set8 binary, `MTG_TRACE_SOLVE=1 MTG_TRACE_SOLVE_TURN=3 MTG_DUEL_STOP_AFTER_ROUND=3`, one slot on the
  lane, `build/scratch/s8fix-life/r1/`) reproduced the play exactly (life 18 -> 15, the second Temple Garden #41
  untapped).
- All 8 worlds were no-win, so the play fell to the fallback SolveWithLookahead. Its top-level root had 41
  candidates. 33 died on the opponent's first notional turn and were never ranked. The 8 ranked ones all read
  `win=16 tb=kOppDeathBase-4` (dead on turn 4): five `spells[Sterling Grove]` at v=101 (the crack's +1, one per fetch
  pin and unpinned), one at v=100, and two passes. The exact tie went to the first v=101 plan, the unpinned crack, which
  takes the provider's front pick, the untapped Temple Garden.
- This is item 1's first site exactly, with the life twin key ahead of `plan.value`. The crack-to-Forest pin (1 life)
  is a twin (same plays, same land status), so it now takes the tie. If the v=100 plan pays without a drop, it is a
  0-life twin and takes it instead.
- (Log note: the why tool labelled this decision "no pass committed (a forced or single line)". The replay shows the
  fallback committed passes 0-4, so that record belongs to another solve of the turn. It is viewer labelling only, and
  I did not chase it.)

**S8__Stompy__EE__02 seq 15-16** (r2, Foothills -> untapped Temple Garden + Sterling Grove, 3 life, where the
`>Forest` pin cost 1).

- World 6, the only world with a win, reached T8 first with the unpinned crack. The `>Forest` pin read "no better than
  T8" (the FSLineWin strict cut, item 1's second site). Under the fix it is searched inclusively, and an equal T8
  replaces the incumbent.
- In the vote, the unpinned candidate and the `>Forest` candidate tied exactly at 1/8. `nck::WastedLife` did not apply
  (Sterling Grove was cast). The twin bit (item 1's third site) now gives the tie to the 1-life twin.
- Not replayed. The vote table and world 6's option list in the set8 trace are enough to read the mechanism.

## What each set8 seq should do under the combined build

| seq | expected |
|---|---|
| S8__EE__Merfolk__02 seq 10 | each world proposes `Forest + Utopia Sprawl` (T7 reached by the twin under the inclusive cut); no shock on T1 |
| S8__Merfolk__EE__01 seq 36 | the no-win fallback plays a 0-life twin of `+ Enchantress's Presence` (Plains / Forest / uncracked Foothills), not the fetch-and-shock |
| S8__EE__Merfolk__01 seq 26 | each world keeps a twin that does not crack (if it reaches T7); seq 42: worlds 1/2 propose `Plains + Opalescence` if it reaches T8/T10 |
| S8__Stompy__EE__02 seq 15-16 | world 6 proposes the `>Forest` pin; the vote's exact tie goes to the 1-life twin |
| S8__EE__Stompy__02 seq 34 | the fallback's exact tie (all ranked lines dead on turn 4) goes to the crack-to-Forest pin (or a 0-life twin): EE at 17 (or 18), not 15 |
| Cyclone G2 seq 5, Merfolk-Stompy g1 seq 9, Turntimber pays | unchanged by the default (noise edges); `MTG_NCK_LIFE_TWIN_POOL=1` would change them |

## Repros for the combined build

1. S8__Merfolk__EE__01, round 3, B main 1 (single game, `MTG_DUEL_STOP_AFTER_ROUND=3`). The played step is not
   `ABILITY Wooded Foothills`. EE casts Presence off a free land and is at 12 after its turn, not 9.
2. S8__EE__Merfolk__02, round 1, A main 1. The why record shows `land=Forest: Utopia Sprawl` as world 0's proposal,
   and the played land is the Forest (EE at 20, not 18).
3. S8__Stompy__EE__02, round 2, B main 1, with `MTG_NCK_TRACE=1`. If the unpinned crack and the `>Forest` pin are
   still both candidates, the vote plays the pin.
4. S8__EE__Stompy__02, round 3, A main 1, as replay 1 (`MTG_TRACE_SOLVE=1 MTG_TRACE_SOLVE_TURN=3
   MTG_DUEL_STOP_AFTER_ROUND=3`). The top-level block commits a twin that keeps more life: the turn-3 board shows a
   Forest (or no new land), and EE is at 17 or 18, not 15.
5. `MTG_LIFE_TWIN_TIE=0` on any of these restores the set8 play (the control arm).

## Files

- `src/ai/LifeTwin.h` (new): the key, the order, the vote bits, the pooling lever, the flag readers.
- `src/ai/TurnSolver.cpp`: the SolveWithLookahead root ranking (`twin_tie`, `twin_order`, the tie-prune exemption,
  `pass_best_casts`), and the FSLineWin pass root (`life_tie_root`, `best_twin`, `life_tie`, `cut_best`,
  `drop_tie_wins`, `stamp_root_cost`, the three held-kill invalidations).
- `src/ai/AIEngine.cpp`: the NC-K vote's twin records, the pooling lever, the cost bit.
- `test/unit/test_duel_lifetwin.cpp` (new, registered in CMakeLists.txt). Four cases: the key, the order, the vote's
  exact tie, and the pooling.

## Flag defaults

| flag | default | kind |
|---|---|---|
| `MTG_LIFE_TWIN_TIE` | ON | tie order at three sites, duel sides only (a play change; duel A/B) |
| `MTG_NCK_LIFE_TWIN_POOL` | OFF | lossy lever: twins pooled across worlds in the vote (USER's call) |
