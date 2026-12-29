# s8fix-hulk2: World War Hulk chapter I -- the freed Ghalta's hold-back, and the chapter-I axis scope

Branch `wip/s8fix-hulk2` off `origin/wip/s8fix-wwh` (24a004061: the freed creature is a real cast), with
`origin/wip/s8fix-pin` 3380325f0 (NcK `#sch1-2` key + `MTG_RESP_REDECIDE`) cherry-picked first (4dd5621dd, clean, no
conflicts). Inference only: no build, no engine run, no unit-test run. `g++ -fsyntax-only` with ctl-int11's flags
(`logs/duel/s8fix-hulk2-syntax.sh`): OK on src/ai/TurnSolver.cpp, src/ai/AIEngine.cpp, src/core/GameEngine.cpp,
src/core/EffectHandler.cpp, test/unit/test_duel_s8fix_hulk2.cpp (new), test_duel_s8fix_wwh.cpp, test_duel_nck.cpp.
No replay was run: the frozen set8 binary has none of this, and pin replay B (S8__Stompy__EE__00 to R4) already shows
the before-state (cand 5 `World War Hulk #sch11` = free Ghalta, put-all, `nw` on 2/8 worlds).

| item | class | default | what moves |
|---|---|---|---|
| 1 freed Ghalta hold-back searched | completeness (no-greedy rule), play change | always on, no flag | Stompy duels vs a sweeper opponent (OffersPutSubset: EE) with Hulk + Ghalta in hand; RespRedecide also on a freed Ghalta |
| 2 chapter-I variants only where a chapter I can fire | sound fold | ON, `MTG_SAGA_CH1_SCOPE=0` restores the old emission | removes inert `<plan> #sch1k` / `#sch1-2` duplicates whenever a Hulk is in hand; plus the ContPins decline fix (completeness, no flag) |
| 3 chapter-I ranks: rank 0 emitted, no width cap | completeness, play change | always on, no flag | every Hulk plan whose heuristic pick is not the first R/G creature in hand, or with 4+ R/G names in hand |

## Item 1: chapter I's freed Ghalta always put every creature (no-greedy violation)

**Mechanism.** `PerformSagaFreeCast` (src/core/SpellEffects.h) frees the creature and, on wwh, casts it
(`CastSagaFreedCreature`) and resolves it through `PutCardOntoBattlefield`, whose enters triggers run with
`etb_kx = kEtbKxHeuristic` and no carrier. Ghalta's enters trigger (`FireOwnEtbTriggersBody`, "put any number of creature
cards") takes its hold-back from `etb_kx` / the carrier, else from an armed `g_ghalta_put_choice`; nothing armed it at
chapter I, so it took the "unpinned = put all" branch. A cast Ghalta, a Natural Order / Turntimber / Call of the Wild put
and an Image copy all carry a searched hold-back (CollectActions' GHALTA HOLD-BACK post-pass, TurnSolver.cpp ~65990);
the freed one did not. That is a fixed pick at a node with depth remaining. S8__Stompy__EE__00 R4 (hand Archdruid,
Ghalta, Craterhoof): the only "free Ghalta" line was "free Ghalta and dump Craterhoof's enter pump on a non-lethal turn
into the Wave / Opalescence board", which is why it scored below plain Hulk (pin record item 4).

**Fix (one int on the existing axis, so every carrier of `Plan::saga_ch1_choice` carries it).**
- `kSagaCh1GhaltaHold = 100`, `SagaCh1IsGhaltaHold(k)` (SpellEffects.h, beside `kSagaCh1Decline`): `saga_ch1_choice =
  100 + m` (m = 1..11) frees GHALTA BY NAME, whatever its rank in `cand_slots`, with hold-back mask m. The mask is read on
  the hand AT THE TRIGGER (unbound to card numbers, the `GhaltaHoldbackClasses` rule: classes by mana value, highest
  first; 1..7 hold the masked classes, 8 holds every creature, 9 + ci one copy of class ci). Using the existing field
  means the plan hash (fold `+3`), plan equality, the base-plan filters of every other axis (`!= -1`), bp capture /
  resume (`pin_sagach1`), ContPins, the TT key fold and the executor's `ScriptedSagaCh1` scope (AIEngine::TakeTurn)
  all carry it with no new plumbing. The scope is the same `ScriptedSagaCh1` guard as the rank, so it is live wherever
  chapter I fires inside the apply (the Saga's enter, drained by DrainPendingSagaEnters at the end of
  EffectHandler::Resolve / apply_one).
- `PerformSagaFreeCast`: a Ghalta-hold pin picks the Ghalta slot (no Ghalta among the candidates: the heuristic pick
  stands, a duplicate of the base plan). The freed Ghalta's carrier (`"@GH<m>"`, or "" for put-all) goes to
  `CastSagaFreedCreature` (new defaulted parameter) and, around the final `PutCardOntoBattlefield`, a scope installs it
  in `g_ghalta_put_choice` -- and explicitly DISARMS it for put-all, so an outer armed choice can never be consumed by the
  freed Ghalta. The trial-on-a-copy scoring now also suspends any armed choice (a trial Ghalta puts all, as before).
- `CastSagaFreedCreature`: the carrier rides the entry the way a cast Ghalta's does (`chosen_x` = mask, `tutor_target` =
  carrier), so the opponent's window probe resolves the choice the plan made.
- TurnSolver (`AppendSubdecisionAxes`, the SEARCHED SAGA CHAPTER I block): per base plan that CASTS the Saga (kTrSaga1)
  while Ghalta is in hand and the provider's `OffersPutSubset` holds (the gate every Ghalta route uses), the variants
  `100 + m` for the same masks the post-pass offers, sized off the current hand minus the Ghalta: every mask over the
  first min(3, total) classes, 9 + ci for each ci a duplicated class can reach (its rank or above), 8 when more than
  three classes exist. This OVERSTATES the trigger's classes exactly as the rank width overstates the candidates (the
  plan's casts are not subtracted: under a searched cast order a creature may be cast after the Saga); an overshoot is
  an inert duplicate, never a missing line.
- NcK.h `AppendPlanAxes`: the freed-Ghalta hold keys as `#sch1gh<m>` (the plain rank stays `#sch1k`, the decline
  `#sch1-2`), so the vote sees each mask as its own candidate.

**RespRedecide on a freed Ghalta (the pin item 1 path).** It did NOT cover it: `GameEngine::ResolveStack` calls
`AIEngine::RedecideAfterResponse` for an entry on `state.stack`, and the freed creature never sits there (wwh's stated
remainder). Added `duelhook::t_redecide` (DuelResponseHooks.h: fn + ctx + `responded`), installed by ResolveStack around
`EffectHandler::Resolve` of a duel side's real spell (`t_priority` set, `t_real == &state`), carrying ResolveStack's
`responded_to_spell` for the resolving spell (the Saga). `CastSagaFreedCreature` calls it after its AfterCast /
EtbTrigger windows when the freed creature is a Ghalta and either a window on it changed our state or the Saga itself
was responded to; it hands the entry (chosen_x / carrier = the plan's pin, option 0) to the same chooser
(`RedecideAfterResponse`: blind outcome chooser, the main-phase option set, the provider gate) and resolves with the
answer. It prints the usual `[resp-redecide] ... Ghalta, Stampede Tyrant ...` line. Null on every goldfish / search /
rollout / forecast path (the call sits after wwh's real-state-only early return).

**Stated remainder.** WHICH creature chapter I frees (the rank, the decline) is still not re-decided after a response to
the Hulk (pin record's stated gap); only the freed Ghalta's hold-back is. The real-state route through TurnSolver's
apply_one (the human commit, the main-2 kill scan) does not install `t_redecide`.

**Should change:** S8__Stompy__EE__00 seq 48 (R4 T4). **Repro the build must confirm:** replay that job to R4 with
`MTG_NCK_TRACE=1` (pin replay B also set `MTG_NCK_BOUND=0`). The T4 vote must list `World War Hulk #sch1gh1` (free
Ghalta, hold Craterhoof: classes Craterhoof 8 / Archdruid 3), `#sch1gh2` and `#sch1gh3` beside `#sch11` (free Ghalta,
put all); `#sch11` should keep its replay-B values (`nw 12 6 10 nw 8 8 9`), and the hold-Craterhoof line should not be
no-win on the worlds where Craterhoof's pump was the problem. With `MTG_SAGA_TRACE=1` the executed chapter I prints
`[saga] T4 chapter I frees Ghalta, Stampede Tyrant hold=<m>` when a hold variant is played.

## Item 2: chapter-I variants on every base plan (sound fold)

**Mechanism.** The axis block's comment says "Gated on this plan actually CASTING such a Saga", but the gate only found
the Saga's colours from ANY kTrSaga1 plan, then looped `for (const Plan& p : all)` and added ranks + decline to EVERY
base plan. The pin is consumed only by a chapter I resolving inside the plan's own apply, so on a plan that neither
casts nor puts the Saga every variant is an inert duplicate (`Elvish Archdruid #sch11` reached the set8 vote).

**Fix.** The loop is indexed and skips a plan unless `ch1_can_fire(pi)`: kTrSaga1 (casts it), kTrWave (a reveal-and-put
plan may put it), or any non-cast action naming a chapter-I Saga (a Vial put). `MTG_SAGA_CH1_SCOPE` (EnvOn, DEFAULT ON;
`=0` restores the old emission onto every base plan).

**The breakpoint-continuation caveat (pin record item 2).** A continuation that casts the Saga runs under the parent's
pin, but it is a plan of the breakpoint's own derivation list, which fans this same axis (`cont_axes_only` keeps the
saga ch1 axis), and every member of that list is a bp_choice rank of the parent (wave 0, then the deferred waves). Its
pick is installed over the parent's by `ContPinScope`. One hole: `ContPinScope` installed `saga_ch1` only when `>= 0` and
`ContPins::Any()` tested `>= 0`, so a continuation's DECLINE (-2) was dropped and replayed the parent's pin; only a
parent `#sch1-2` could decline in a continuation. Fixed (`!= kSagaCh1Heuristic` in both; completeness, no flag). With
it, "parent variant x continuation" is the same line as "base parent x the continuation's own variant": a fold, at most
re-priced under a budget, nothing unfindable.

**Should change:** every Stompy root with a Hulk in hand and plans that do not cast it (fewer candidates, so budget moves
to real lines; S8__Stompy__EE__00 seq 48's vote loses its `<non-Hulk plan> #sch1…` rows). **Repro:** the same R4 replay:
no `#sch1` token on a candidate whose actions do not include World War Hulk.

## Item 3: chapter-I ranks -- rank 0 was never emitted, and ranks were capped at three (found while there)

**Mechanism.** Ranks were emitted for k = 1..W-1 with W = min(3, names) on the premise "k = 0 is the heuristic's own
pick, which the base plan already carries". It is not: the base plan (-1) is the trial-on-a-copy scoring's argmax, while
rank k names `cand_slots[k]`, the k-th distinct red/green creature in HAND ORDER. So the first creature in hand was
unreachable whenever the scoring preferred another, and a fourth name was unreachable unless the heuristic chose it.

**Fix.** k = 0..W-1 (no rank variant when W = 1: the heuristic is then rank 0) and W = names.size(), no cap (USER
2026-11-22: "I don't like widths period ... My preference is to fully open it up and prune with a heuristic as
needed."). One extra variant per Hulk plan (two names or more), plus one per name past the third. Separable: the
`for (int k = (W >= 2 ? 0 : 1); ...)` line and `const int W = static_cast<int>(names.size());` are the whole change.

## Unit tests (test/unit/test_duel_s8fix_hulk2.cpp, registered in CMakeLists.txt; NOT RUN here)

- a Ghalta-hold pin frees Ghalta by name (even when it is rank 2 in hand order) and holds mask 1 / 2 / 3 correctly;
  consumed once;
- the plain rank still frees Ghalta with put-all; a hold pin with no Ghalta in hand frees the heuristic pick;
- a put-all freed Ghalta never consumes an outer armed hold-back (and the trials do not either);
- after a response: the chooser (a `t_redecide` stand-in) receives the plan's pin (kx 0 / "" for put-all; kx 3 /
  `@GH3` for a pinned mask) and its answer resolves; no response => no call; a response to the Saga alone => call; a
  search copy => no call;
- emission (Stompy vs EE provider, hand Hulk / Archdruid / Craterhoof / Ghalta / Llanowar): ranks 0..3 + decline +
  masks 101..107 on the Hulk plan, no 108 / 109; the Archdruid-only plan gets no chapter-I variant; applying 101 holds
  Craterhoof and puts the rest;
- NcK keys `#sch1gh2` vs `#sch12`; a continuation's decline is recorded (`ContPins::Any`) and installed over an outer
  rank by `ContPinScope`.

## Files

src/core/SpellEffects.h, src/core/DuelResponseHooks.h, src/core/GameEngine.cpp, src/ai/TurnSolver.cpp,
src/ai/TurnSolver.h (ContPins::Any), src/ai/ContPinScope.h, src/ai/NcK.h, test/unit/test_duel_s8fix_hulk2.cpp,
CMakeLists.txt, logs/duel/s8fix-hulk2-syntax.sh.
