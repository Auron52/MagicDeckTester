# Set8 fixes, group `burn`, round 2 (Midrange Burn's play)

Branch `wip/s8fix-burn2`, off `origin/wip/s8fix-burn` a6c41f450 (record: `logs/duel/s8fix-burn.md`). Brief:
`logs/duel/set8-review/FIX-BRIEF.md`; review: `logs/duel/set8-review/MBurn-Merfolk.md` (games 1-6 below =
S8__MBurn__Merfolk__00..02, S8__Merfolk__MBurn__00..02), skim of EE-MBurn.md. Inference only: syntax-checked with
`g++ -fsyntax-only` (every touched .cpp and the new unit test). No build, no unit-test run. Two single-game replays of
S8__Merfolk__MBurn__00 on the small lane with the set8 binary, print-only traces, each stopped once Burn's round-4 turn was
logged (item 3c; both reproduced the original life totals 17/15, 15/17, 17/14).

## Summary

| item | verdict | change | kind / default |
|---|---|---|---|
| 1 Fireblast before Incinerator | defect: the cast ORDER inside a plan was never searched (CastOrderLess realises it; MidrangeBurn ranks the Incinerator last) | the Incinerator ORDER axis: searched_order twins with the Incinerator moved past each face-damage cast | completeness play change, `MTG_INC_ORDER_AXIS` default ON |
| 2a Rift Bolt target pinned a turn early | defect: the crossing node pins at the end of the previous turn; nothing re-decides at the cast | the executor's suspended-burn RESOLUTION node (the rebound node's pattern), at the real cast from exile | play change, no flag |
| 2b no window for the free cast | defect: CastOffSuspend resolved the burn inline | the real AfterCast duel window (the rebound arrival's shape) | rules fix, no flag |
| 2c T1 suspend never voted | NOT a missing candidate: it is enumerated and scored in every world; it ties or scores slower | none | USER lever question (below) |
| 3a Hexcatcher tax with Islet untapped | not settled statically | log-only: the exchange line now prints every choice node that took option 0 (`{X: do not pay (of 2)}` / `{X: do not pay (only option)}`) | log only |
| 3b Grove life invisible to Burn | defect: the responder's own life payments in a window stayed on Y's path state | mirrored into X's view (life, `opponent_lost_life_this_turn`) and the turn's Diff baseline | rules/sync fix, no flag |
| 3c unsick Incinerator never attacked | defect: the vote key `<pass>` dropped the attack-hold codes; world 0's pass variant HELD the Incinerator and the agreement shortcut played it (confirmed by replay: `[ah] real=1 ... held=[Chandra's Incinerator]`) | the pass key carries its hold codes (`<pass> #refl...`) | identity split in the vote key, `MTG_NCK_PASS_HOLD_KEY` default ON |
| 4 PoP via the vote | the vote's Pick never read `Action::eval` | the exact-tie cost key gains a LAST bit: a plan holding a net-negative cast sorts after one that does not | order-only tie key, `MTG_NCK_NEG_CAST_TIE` default ON |

Commits: 5530120ab (items 1, 2a, 2b, 4), 0a36a8efe (3b first cut, 3a log), c05dd22be (item 1 made symmetric; unit
tests), bc2bb9445 (3b measured per act in the exchange), f3b9c9a25 (3c), plus this record.

## Item 1. Fireblast cast before Chandra's Incinerator (game 1 seq 57-59)

**Mechanism.** Main 2 picked `spells[Chandra's Incinerator, Fireblast]`. A plan is a SET of casts; the order they are
cast in is realised by `CastOrderLess` (ManaPayment.cpp) from the provider's `CastOrderRank`, and MidrangeBurnProvider
ranks the Incinerator 1000 (`MTG_MIDRANGE_INC_ORDER`), i.e. always last. The full-order expansion
(`OrderingSearchEnabled`) and the rfx expansion are off for this deck, so the in-plan order was never a searched axis.
Fireblast went first, at Hexcatcher; the Incinerator then entered with no damage left to convert. Incinerator first
({2}{R} after Rift Bolt's 3) and Fireblast face is strictly better: 4 more face damage, same Hexcatcher kill via the
trigger. The order matters only for Incinerator-trigger cards: what resolves before it is its discount (CR 601.2f),
what resolves after it is its trigger ("Whenever a source you control deals noncombat damage to an opponent").

**Fix** (TurnSolver.cpp, `AppendIncineratorOrderVariants`, called from `EnumeratePlansCore` after the dedup and
before the early return). For each plan casting an `incinerator_damage_trigger` card together with a cast whose
`Action::direct_damage > 0`, offer `searched_order` twins with the Incinerator moved to just BEFORE each face-damage
cast canonically ahead of it and to just AFTER each one canonically behind it (so the axis is complete whatever rank a
deck gives the Incinerator). The base plan is kept. Each twin is applied once and dropped when its end-of-phase state
equals the base plan's or an earlier twin's (`BuildDedupKey`, the ordering expansion's own identity fold). Twins then
take the subdecision axes like any plan, so the trigger's target fans per twin (`IncineratorTargetProbe`). Both apply
worlds already play a `searched_order` plan verbatim. Gated off where it cannot matter or would be wrong: no opposing
creature / animated permanent / planeswalker (the trigger has no legal target, CR 603.3d), `deck_tracks_noncombat_damage`
false, human play, the full-order expansion (already permutes), an rfx plan, and plans holding a Vial put / graveyard
cast / Garth activation / sac-land cast (the explicit route would move those too).

**Kind.** Completeness play change: adds candidates, removes none, at every budget. `MTG_INC_ORDER_AXIS=0` restores the
single canonical realisation (A/B only), **default ON**. Goldfish is untouched (no opposing creature). Expected moves:
game 1 seq 57-59 (Incinerator, then Fireblast to the face, the trigger kills Hexcatcher). Any Midrange Burn duel turn
casting the Incinerator beside face burn with an opposing creature out gets the twin.

**Repro.** `S8__MBurn__Merfolk__00`, round 4, Burn's main 2. Unit test: `test_s8fix_burn2.cpp` "item 1" (both orders
enumerated vs an opposing Silvergill).

## Item 2. Rift Bolt off suspend

### 2a. The target is pinned a turn early (game 5 r3; game 1 seq 51)

**Mechanism.** `TurnSolver::ChooseRealCrossingSuspendBurn` (called from `AIEngine::DecideCrossingFetch`) pins the
arrival's target rank into `scripted_suspend_burn_targets` at the END of the previous turn, on that board. In a duel the
opponent's whole real turn runs in between (new creatures, a counter, ours dead). `CastOffSuspend` then read the pin
with no re-decision. The rebound arrival had already solved exactly this (`CastOffRebound` calls
`t_real_rebound_node` when unpinned OR on a duel real state).

**Fix.** The same pattern for a fixed-burn suspend arrival: `t_real_sburn_node` (SpellEffects.h), installed with the
other real upkeep nodes in `GameEngine::UpkeepStep`'s `RealStutNodeScope`, calls `AIEngine::DecideResolutionSuspendBurn`
-> `TurnSolver::ChooseRealResolutionSuspendBurn`. The node runs only on the real state (`&state ==
t_real_sburn_state`), with more than one legal target, outside ripple, and when the arrival is unpinned or the state is a
duel side's real state. It searches one copy per `FixedBurnCandidates` rank: the copy re-enters `CastOffSuspend` with
rank r pinned at the arrival's ordinal (so the one body the real cast uses applies the target, its triggers and its
resolution), finishes the other arrivals and the upkeep (`FinishSuspendArrivalsForNode`, `SimulateUpkeepAfterArrivals`),
then `SimulateToEnd` under iterative deepening (`CrossingPassCeiling`). The rebound node's shape exactly. Ties keep
rank 0. The blind/nc view is applied by the AIEngine wrapper (tag `SBRN`), and a non-zero rank clears the committed
line. `MTG_SUSPEND_BURN_NODE_TRACE=1` prints `[suspend-burn-node]` with every rank's win turn. The crossing node is
unchanged (its pin still serves the goldfish and the search's own lines).

**Kind.** Play change, no flag (a searched decision at the point the rules make it; CR 702.62a / 601.2c). Duel real
games only, plus a goldfish arrival that reached its upkeep with no pin.

**Repro.** Any Midrange Burn duel game with a Rift Bolt arriving while the opponent has a creature, with
`MTG_SUSPEND_BURN_NODE_TRACE=1`. Unit test: "item 2a" (the node runs for a pinned duel-real arrival and its rank is used;
it does not run for a non-duel pinned arrival or on a copy; the node picks the lethal face; depth 0 returns -1).

### 2b. The free cast gives the opponent no window (game 1 seq 51, game 3 seq 37-38)

**Mechanism.** `CastOffSuspend` fired the cast triggers and resolved the burn inline. The only AfterCast hooks were in
the hand-cast paths and the rebound arrival. A Rift Bolt cast from exile is cast (CR 702.62a) and goes on the stack, so
the opponent gets priority (CR 117.3c): Vodalian Hexcatcher's tax was never offered against it.

**Fix.** After the cast triggers flush, on a duel side's REAL state only (`duelhook::t_real == &state`,
`t_priority` set), the other side's AfterCast window with the spell as a `StackEntry` (`cast_from_hand = false`). A
counter moves the card (MoveCounteredSpell) and the burn does not resolve; `TurnOver` returns. Same shape and guards as
`ApplyReboundOption`'s window.

**Kind.** Rules fix, no flag. Duel real games only (search copies and goldfish never see it; the search's own model of
the free cast is unchanged, as for the rebound). Expected: game 1 seq 51 and game 3 seq 37-38 now show a window line
for each free Rift Bolt; Merfolk may tax it.

### 2c. A T1 suspend never reaches the vote, and loses main-2 ties (game 1 seq 11-12, game 4 seq 6-7)

**Not a missing candidate.** World 0 lists `Mountain: Rift Bolt` (the suspend) tied at T4 with the land-only plan;
land-only is listed first, so every world proposes it, and the vote's candidates are the worlds' proposals. The suspend
is enumerated and scored in each world's list. In main 2 (one world) it scored SLOWER in two samples (T5 vs the pass's
T4; T6 vs T5) and tied once (game 2 seq 42, the pass listed first). So it is offered and searched; it loses on the win
turn or on list order. Per the brief: a valuation change that credits the suspend's future damage is a lever for the
USER (not made); vote candidate formation (one proposal per world, so a tied second plan never reaches the vote) is the
-vote group's area. The two slower-than-pass scores are not root-caused (the suspend costs only {R} on T1; slower is
surprising, possibly the rollout's pinned arrival target, which 2a now re-decides in the real game but not in the
search). Noted, not changed.

## Item 3. S8__Merfolk__MBurn__00 r4 (game 4 seq 39-42)

### 3a. Hexcatcher's {1} tax countered PoP with Burn's Fiery Islet untapped

**What the code says.** The tax is X's choice node (`Exchange::ChoicesOf`, DuelExchange.cpp): "pay {1}" is offered iff
`Space::XCanPay` -> `opresp::CanPayGenericActive` (an exact `PayMana` on a copy). The responder's Hexcatcher counter is
offered whether or not X can pay (OpponentResponses.cpp: only the ACTIVE side's tax counters carry the can-pay prune,
so the review's reading of that prune does not apply here). In the real-path loop a choice node that takes option 0
leaves no path label, so `unanswered` means EITHER "pay" was not offered (`PayMana` refused the Islet) OR it was offered
and X's search chose "do not pay" (option 0 also wins an exact tie). Neither `PlanSourceReserveScope` (changes which
source pays, never whether) nor the Islet's life-payment guard (`life <= 1`) refuses it at Burn's life. Not settled
statically, and the set8 binary has no trace that tells the two apart.

**Change (log only).** The exchange line now prints every choice node that took option 0, e.g.
`window AfterCast exchange: unanswered {X: do not pay (of 2)}` (offered, declined) or `{X: do not pay (only option)}`
(not offered). The parent's combined-build replay of game 4 seq 39-41 settles which. If it is "(of 2)", the next
suspect is an exact tie in X's scorer falling to option 0 ("do not pay" is listed first).

### 3b. Merfolk's Grove life loss reached Burn's view only at the next sync

**Mechanism** (confirmed by design). In `DuelRunner::GenericWindow` Y's side runs on `ys`, a copy of Y's real state.
Y's `pay_active` writes only PROJECTIONS into X's state (taps, sacrifices). Life Y paid as a COST (Waterlogged Grove:
"{T}, Pay 1 life") changed `ys` only, so X's view kept Y at 15 while Y was at 14, and X's
`opponent_lost_life_this_turn` stayed false: Light Up the Stage's spectacle (CR 702.137a) looked unavailable. It reached
X at the next turn's SYNC (`[duel-turn] side=B life=17/14 opp_view=15`).

**Fix.** The exchange measures, per Y act on a tracked path (DuelExchange.cpp `Exchange::Act`, the Y branch), the
life Y paid as a cost in its own state (`Fin::y_cost_life`: the card cast, `pay`, pitches) and the part its projection
(`pay_active`) mirrored into X's view (`Fin::y_cost_life_seen`; e.g. a pitch option that already projects its life).
After the real path's finalize (DuelRunner.cpp `GenericWindow`), the unmirrored difference is taken off X's view of Y,
and X's `opponent_lost_life_this_turn` is set when Y paid any life on X's turn. The correction is booked in
`RespCtx::y_window_life_paid` and taken off `X.given.life` before the turn's Diff, so the next SYNC does not apply it
twice. A responder whose life does not count (`y_life_counts` false) keeps the old view (the flag is still set). X's own
objects' damage to Y is applied to X's view by the exchange and never to Y's path state, so it is not involved.

**Kind.** Rules/sync fix, no flag. Expected: game 4 seq 41-42 (LUtS by spectacle castable for {R} after the counter).

### 3c. An unsick Incinerator never attacked (game 4 seq 39-42)

**Replays** (set8 binary, `S8__Merfolk__MBurn__00`, one slot each). r1 with `MTG_CTRL_HOLD_TRACE=1
MTG_REAL_PAY_ATK_TRACE=1`: the REAL declaration after the post-counter re-solve is `[rp-atk] T4 declare pinned=0
natural=[]` (not a scored-combat pin; the heuristic declaration itself declared nothing) and no `[ctrl-hold]` line (the
control-mode hold-back is not reached: Silvergill 3/2 + Hexcatcher 1/1 cannot kill a 6/6, so `MayDieToABlock` is false).
r2 with `MTG_DUEL_AH_TRACE=1`:

    [ah] job=S8__Merfolk__MBurn__00 real=1 seed=10310081 T4 me=0 life=17 opp_life=15
         held=[Chandra's Incinerator{kill=1 surv=1 stop=3 dmg=6 threat=4}] atk=[] mine=[Chandra's Incinerator 6/6]
         opp=[Silvergill Adept (opp) 3/2, Vodalian Hexcatcher (opp) 1/1]

**Mechanism.** The Incinerator was held by an ATTACK-HOLD CODE (`dmgrx::AttackHeld`, refused in
`DecisionProvider::AttackWith`): the duel attack-hold fan (`MTG_DUEL_ATTACK_HOLD`, default ON, USER D-6) gives each plan
variants that keep a would-attack blocker home, and the executor installs the committed plan's codes for the real
declaration. The committed plan came from the post-counter re-solve's vote: `[nc-k] T4 K=8 agree0=8 proposed=1 cands=1`,
every world proposing `<pass> dig`. `nck::RootKey` keys EVERY empty plan as `<pass>` (+ the dig token) and returns before
`AppendPlanAxes`, so the pass's hold codes were not in the key, while a non-empty plan's are (`#refl`). "Pass and attack"
and "pass and hold the Incinerator" were therefore one candidate; with all worlds agreeing on that key the shortcut plays
sample 0's own line (`chosen = line`), and world 0's best pass variant was the hold. No vote ever compared the two. (In
the forecast games the same board attacks: `[ah] real=0 ... atk=[Chandra's Incinerator]`.)

**Fix** (NcK.h `RootKey`). An empty plan's key carries its `reflect_targets` pin list (`<pass> #refl...`, before the dig
token, which stays last for `NoDigTwinKey`). The pure pass keeps the key `<pass>`, so every `== "<pass>"` reader (the
pass line, the bound's exemption, the lookahead filter's idle-pass append) is unchanged. Pass-and-hold variants become
their own candidates: worlds that disagree now vote, and each candidate is scored on every world under its own filter
key.

**Kind.** An identity split in the vote key (two different root decisions had one key), not a lossy lever: nothing is
removed; candidates can only be added. `MTG_NCK_PASS_HOLD_KEY` **default ON** (=0 restores the single pass key). Duel
only in effect (only a duel side's fan writes hold codes on a pass, plus the attacks-alone and Guilty Conscience fans,
whose pass variants are now keyed the same way). Expected: game 4 seq 39-42 becomes a vote between the pass with and
without the hold. If every world still prefers the hold, that is the world search's own valuation (holding a 6/6 against
a 4-power crack-back at 17 life), which this fix does not touch; the next look would be that root's per-plan scores.

**Overlap note.** `RootKey` is vote code; if wip/s8fix-vote also edits that function the parent's integration should
keep both.

**Repro.** `S8__Merfolk__MBurn__00` with `MTG_DUEL_AH_TRACE=1`, Burn's round 4 (the `[ah] real=1 ... T4` line; replay output in `build/scratch/s8fix-burn2/r1`, `r2`). Unit
test "item 3c".

## Item 4. PoP through the vote

**Mechanism.** s8fix-burn priced PoP at its net swing in `EvalCard`, which reaches `Action::eval` and the single-sample
pass loop's last key (`plan.value`). The NcK vote's `Pick` never reads either: its exact-tie order is wins, sum,
survival, then the land key and the root plan's cost key (`CostTieKey`: dropped cast, wasted life), then index.
`MTG_NCK_VALUE_TIE` (Plan::value as a tie key) exists but is OFF and USER-owned. So a net-negative PoP kept every vote
exact tie it was listed ahead in.

**Fix** (NcK.h `CostTieKey`, AIEngine.cpp's vote). A LAST cost bit: a plan holding a hand cast with `eval < 0`
(`NegativeCastInPlan`) sorts after one that does not. Key = land*8 + dropped*4 + wasted*2 + negative. The twin of the
pass loop's value key for exactly the casts valued below zero on purpose (a net-negative PoP, an own-side burn pin, an
own-permanent exile). A zero-value cast is not negative.

**Kind.** Order-only tie key, `MTG_NCK_NEG_CAST_TIE` **default ON** (=0 off). Never removes a candidate; changes only
exact ties on every earlier key. **Note:** the four set8 PoPs were all 2-for-2 (net 0, value 0), so neither s8fix-burn
nor this bit changes them (game 4 seq 25-27 was unanimous, value 0). Pricing a zero-net PoP below the pass (its card,
its pain, the Islet) is a valuation choice: USER question below.

**Repro.** Unit test "item 4". A game with a net-negative PoP in a tied vote (none in set8).

## USER questions (defaults taken)

1. **Zero-net PoP.** A PoP dealing 2 to each side (net 0) now values 0, equal to the idle pass, so it keeps ties on
   list order (set8 game 4 seq 25-27, game 1 two PoPs). Should a 0-net PoP be priced below the pass (the card spent,
   or our own pain counted as more than theirs)? **Default: no change** (a valuation lever; it would be OFF until you
   say).
2. **Suspend future damage.** A T1 Rift Bolt suspend ties or scores slower than the land-only plan and loses on list
   order (item 2c). Should the value credit a suspended burn's damage (a tie lever, OFF by default), or should the vote
   carry a world's tied second plan? **Default: no change** (the vote part is the -vote group's).
