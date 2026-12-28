# int10 integration (wip/ctl-int10)

Base: origin/feature/control-mode cc19633d4 (int9d + GT + docs). Method: cherry-pick (linear, no merges), branches in the
order below. Built + tested through `build/scratch/duel/stage3_stack/burst4.sh`.

## Picks (old -> new)

| # | branch (tip) | picks | new hashes |
|---|---|---|---|
| 1 | wip/duel-burnbugs (0310834d7) | 4 | 5d42a09a1 f30fe8432 8ccd2cb41 321569c7d |
| 2 | wip/duel-holdtie (4de9bba1c) | 2 | e6e594a1f 1628108b8 |
| 3 | wip/duel-replaylog (61231274d) | 4 | 96eab025e 3cf7680fc 8543b9090 2add4cd0e |
| 4 | wip/ee-fix (bd858caf8, based on af0d607cb) | 7 | 63a16f1fc 2574737fe 828c53105 bc8af81cb* e60895dc2 64f0b2655 f1fe3f96c |
| 5 | wip/duel-eeplay (644f13819) | 8 | 5748e3eb3* 45c17ab85 3d029ff1a 99c823a94 4da77a3c7 c0e20c94c 7b06c6932 560a4e421 |
| 6 | wip/duel-combat (b22cb8b86) | 12 | 5edd21d61 59f7a2a34 fc4100312 91f6b6850 0d8955a5c afdd7b15d 4f5601218 4abc27da7 c427a4560 fba2d8bfa b13e6f697 3ce7b1c6e |
| 7 | wip/duel-winprob (683fdc2c6) | 8 | d4ff39d09* 527f7bdb2 b5166c843 d747f4abe f90f3569c b7bec73b0 fbe5f7c2d ac0ff3cf7 |
| 8 | wip/duel-nckeep (c1f26f891) | 7 | 654b5b010* 4880e560c a5f61d1c5 34c7350d9 5ee74b254 df3ecf9e1 ef4d69333 |
| 9 | wip/duel-keeppolicy (e62f4728e) | 10 | dfd437056* 80775b387 6d631263d 3c2d999ff d491fc2c6* 9c2ea1b33 6f566c986 d3d06c4b5 b1e756d5b 945683bf8 |
| 10 | wip/duel-landchoice (f7b70d8cf, tip at integration time) | 6 | f6eb55067* 8bc6797f5 37d5c4dea 3d5906361 02709629a 0e5f45922 |
| 10b | wip/duel-landchoice final tip 23f1094d0 (delta: docs only) | 1 | d6c2feedc |
| 11 | wip/duel-forecast (8bae914db, based on 18efb911a; scope added by the parent) | 8 | ecbe3a991* a3f41a2e6 23ef6eb54 604556030 624260cc0 5341a3f0d de5a51113 cd88824d3 |
| 12 | wip/routefix-20261227 3d246d288 (parent's fix for the base's red test_ctl_routing) | 1 | 8203fe0ff |
| - | int10 integration fixes | 3 | 24cee980a (test_ee_fix bool() around the bit-field), f2224edff (test_duel_nckeep: public Resolve), f336507d4 (nckeep reveal-fix test vs F3) |

`*` = pick with a conflict (below). wip/duel-forecast was first out of scope, then added by the parent after int10b.

## Conflicts and resolutions

1. **bc8af81cb (ee-fix MTG_DUEL_LA_TRACE) x int9d W3-ZN, src/duel/DuelChannel.cpp**: both appended a new block at the same
   spot (W3-ZN `DefenderGraveyardClasses` / `ClassMultisets` / `DefenderPickChoice`; ee-fix `t_la_trace_k`, `LaTraceOn`,
   `LaBoard`). Purely additive: kept both, W3-ZN first.
2. **5748e3eb3 (eeplay set6 C) x ee-fix, src/ai/HeuristicArm.h + src/ai/Blocking.cpp**: slot append (EE_WAVE_RESERVE_AHEAD,
   EE_LETHAL_WAVE_FIRST, EE_ANSWER_LOOP vs EE_SELF_HARM_BACK, CTRL_TRADE_CASCADE) in the enum and the name table: kept
   both, in the same order in both lists. Blocking.cpp: both added `#include "HeuristicArm.h"`; kept one include with
   both comments.
3. **d4ff39d09 (winprob), 654b5b010 (nckeep), dfd437056 (keeppolicy), f6eb55067 (landchoice), src/ai/HeuristicArm.h**:
   the same slot-append conflict each time; kept every slot, enum and name table in the same order. Final tail order:
   ... DUEL_DEATH_RANK, EE_WAVE_RESERVE_AHEAD, EE_LETHAL_WAVE_FIRST, EE_ANSWER_LOOP, EE_SELF_HARM_BACK,
   CTRL_TRADE_CASCADE, EE_ORING_HOLD, DUEL_WINPROB, DUEL_NC_KEEPCOND, DUEL_NC_LANDMISS, DUEL_NC_REVEALFIX,
   DUEL_EE_HANDEVAL, DUEL_BASICS_VS_PUNISHER, DUEL_LAND_NEED.
4. **654b5b010 (nckeep) CMakeLists.txt**: both added a unit-test source after test_duel_nck.cpp
   (test_duel_winprob.cpp / test_duel_nckeep.cpp): kept both.
5. **654b5b010 (nckeep REVEALFIX) x ee-fix F3, src/core/HandEntry.h `AttemptOneDrawIntoHand` -- a REAL semantic
   overlap.** F3 (`MTG_KNOWN_TOP_DRAW_PUBLIC`, default ON, gated on `duelhook::t_track_public`) marks a drawn card public
   when it was a known top carrying `m_public_known`. REVEALFIX G1 (`NcTopSeenByOther`, default ON, gated on
   `duelhook::t_reveal_fix`) marks it public for the same known-top case AND for a continuously revealed top
   (`NcLibraryTopRevealed`, e.g. Courser). Resolution: keep both computations and take the UNION
   (`seen_top = public_top || NcTopSeenByOther(...)`). With both defaults ON the behaviour equals REVEALFIX's superset.
   Caveat for A/B arms: F3's `=0` control arm is only "pre-F3" when REVEALFIX is also off (REVEALFIX covers the known-top
   case by itself), and REVEALFIX's `=0` arm still has F3's known-top mark. Both are inert outside a duel NC side.
6. **dfd437056 (keeppolicy hand evaluator) x eeplay/ee-fix, src/ai/duel/EnchantedEveningDuel.{h,cpp}**: both appended
   methods after `LandDropBeforeSpells` (SELF-HARM LAST + O-RING HOLD vs the hand evaluator) and after the F4b
   `PlanMoveOrderFront` declaration. Kept both; closed the O-Ring hold function before the evaluator block.
7. **d491fc2c6 (keeppolicy bucket policy), same files**: the commit renames the hand-evaluator header/comment; applied its
   rename on top of the kept SELF-HARM / O-RING / F4b code. (A first attempt at this pick committed conflict markers
   through a broken resolver; it was reset and redone before anything was built or pushed.)
8. **Integration fix 24cee980a**: ee-fix's test_ee_fix.cpp had `CHECK(p.hand.back().m_public_known)`; nckeep made
   `m_public_known` a bit-field (doctest binds by reference), so it is wrapped in `bool()` as nckeep's c0a78d9b6 did for
   the other tests.

9. **Integration fix f2224edff**: nckeep's df3ecf9e1 test called `EffectHandler::EnterBattlefield`, which is private (it
   never compiled on its own branch either); it now calls the public `EffectHandler::Resolve` (Llanowar Elves -> its
   resolver -> EnterBattlefield, the code under test).
10. **Integration fix f336507d4 (F3 x REVEALFIX, the overlap in item 5 showing up in a test)**: nckeep's "reveal fix" test
    expected the Worldly-Tutor known top to be PRIVATE when drawn with REVEALFIX off (fix=0 = "the old loss"). With ee-fix
    F3 default ON that case is public in both arms, so the fix=0 expectation is now `true`. No lever default changed.
11. **ecbe3a991 (duel-forecast 41ba8d645) x duel-holdtie x ee-fix LA_TRACE -- the one real three-way code merge.**
    * `src/duel/DuelChannel.cpp`, the lookahead's notional opponent turn: forecast refactored the turn into a
      `one_turn(tf, tprev, main)` lambda (so extra turns of the same round replay through it) plus the non-damage-loss
      check; hold-tie had added `apply_hits(after_combat)` (ForecastHit: our permanents its spells/abilities removed)
      before the combat develop and before the end develop; ee-fix had added `[la-trace]` prints at the sweep and the
      combat. Resolution: forecast's structure, with hold-tie's applier generalised to `apply_hits(tf, main,
      after_combat)` and called at the same two points inside `one_turn` (so an EXTRA turn's hits apply too; the
      struck-spell skip applies only on the round's own turn, since extra turns are not reacted to -- forecast's stated
      model), and both la-trace prints re-inserted at the same spots. The recorder (DuelRunner `play_turn`) already
      sets `rec.mark_x` per turn, extra turns included, so extra turns do carry hits.
    * `DuelChannel.h` ForecastTurn: kept `hits_other` (hold-tie) and `opp_alt_loss` + `extra` (forecast); LookaheadCfg
      keeps `dev_hits` and forecast's `dev_reads/dev_beyond/dev_extra/dev_alt_loss/dev_burn`.
    * `DuelRunner.cpp` / `DuelSplit.inc` forecast log line: `ForecastHitsLog(ft)` followed by forecast's
      ` extra=...` / ` altloss` fields.

## Flag defaults (every MTG_* lever these branches add)

Goldfish column: read from the gating (every lever below is gated on a duel side / duel NC thread / the EE duel
provider / the control-block rule plan, none of which runs in a goldfish game). The smoke/regression GT is the arbiter.
Unflagged changes outside src/duel + src/ai/duel exist (AIEngine, TurnSolver, Combat, Blocking, GameEngine, GameLogger,
HandEntry, SpellEffects, CardDatabase, BatchRunner); smoke/regression will show whether any moves goldfish play.

| flag | branch | default | kind | moves goldfish? |
|---|---|---|---|---|
| MTG_DUEL_WAVE_RESERVE_AHEAD | ee-fix F2 | OFF | scoring (USER: "just measure") | no |
| MTG_EE_LETHAL_WAVE_FIRST | ee-fix F4b | ON (USER ruled ON) | order | no (EE duel provider) |
| MTG_KNOWN_TOP_DRAW_PUBLIC | ee-fix F3 | ON | info model | no (t_track_public) |
| MTG_EE_ANSWER_LOOP | ee-fix F4 | ON | menu option + model | no (needs own legal Wave+Opalescence loop; duel combat) |
| MTG_DUEL_LA_TRACE (+ _K, _CAND) | ee-fix | OFF | print-only diagnostic | no |
| MTG_EE_SELF_HARM_BACK | eeplay | ON | order | no |
| MTG_CTRL_TRADE_CASCADE | eeplay | ON | control-block threat rule | no (ctrl_block runs only when blocking a real attacker) |
| MTG_EE_ORING_HOLD | eeplay | OFF | lossy restriction (USER-owned) | no |
| MTG_DUEL_LEAF_MULTIBLOCK | combat | ON | race-leaf model | no |
| MTG_DUEL_LEAF_BURN | combat | OFF | race-leaf model | no |
| MTG_DUEL_WINPROB (+ _TRACE) | winprob | OFF | objective (USER-owned) | no |
| MTG_NCK_TRACE | winprob | OFF | trace | no |
| MTG_DUEL_NC_KEEPCOND (+ _TRACE, _TRIALS) | nckeep | OFF | NC sampler conditioning | no |
| MTG_DUEL_NC_LANDMISS | nckeep | OFF | NC sampler weight | no |
| MTG_DUEL_NC_REVEALFIX | nckeep | ON | modelling fix | no (t_reveal_fix, duel NC only) |
| MTG_DUEL_EE_HANDEVAL | keeppolicy | ON (USER) | EE duel discard / bottom / keep | no (EE duel provider) |
| MTG_DUEL_BASICS_VS_PUNISHER | landchoice | ON (USER rule) | land choice | no (t_land_life) |
| MTG_DUEL_LAND_NEED | landchoice | ON | land order | no (t_land_life) |
| MTG_DUEL_FETCH_RESPONSE | landchoice | ON | duel response menu | no |
| MTG_DUEL_FC_LIBRARY | forecast | ON | forecast view model | no (duel forecast) |
| MTG_DUEL_FC_EXTRA_TURNS | forecast | ON | forecast indexing | no |
| MTG_DUEL_FC_ALT_LOSS | forecast | ON | lookahead loss model | no |

No lever default was changed during integration.

## Build / test / sanity

* int10a (tip 24cee980a): build FAILED -- test_duel_nckeep.cpp calls private EffectHandler::EnterBattlefield (fix f2224edff).
* int10b (f2224edff): build OK; units 5946/5948 -- (1) test_ctl_routing "no other decklist reaches a control-deck
  provider": PRE-EXISTING on the base cc19633d4 (the USER's batch-5 decks Braid of Fire / Esper Curse Control / Reduce
  Cost Instants route to BlueLifegain / Humility / ReduceCostSorceries; no int10 branch touches routing); fixed by the
  parent's 3d246d288, picked as 8203fe0ff. (2) nckeep reveal-fix test vs ee-fix F3 (fix f336507d4, item 10).
* int10c (cd88824d3, + landchoice docs + forecast): build OK; units 5953/5954, only the known routing test.
* **int10d (8203fe0ff = final): build OK; units 5954/5954 passed, 3952216 assertions.**
  Binary: build/wt/ctl-int10/Release/mtg (sha1 cba0930ed568850b...), copied to build/scratch/land1227b/bin/mtg.
* Job files (NOT run): build/scratch/land1227b/15-smoke_int10.job, 16-regr_int10.job (env -C the ctl-int10 worktree,
  MTG_PGO=0, the same shape as 13-smoke_int9d / 14-regr_int9d).
* Duel sanity on the int10d binary (box_lane 2 slots, --threads 2, census manifest probe_ctlint5; out
  build/scratch/int10/sanity/): both games finished, rc=0, no abort.
  * CEN__Stompy__Merfolk__00 (gi 7040): Merfolk (B) wins round 5 (a_life -5, b_life 8), 163 s. Same winner and length
    as every earlier run of this seed (avg 16 = A no-win); digest differs from earlier builds (expected, play changed).
  * CEN__EE__Cyclone__00 (gi 7020): EE (A) wins round 7 (life 19 vs -3), same win turn (7) as earlier builds. **Slow:
    7051 s wall / 7006 s cpu (SLOW-GAME line), vs 1243-3024 s for this seed on earlier builds. ~6000 s of it is side B
    (Cyclone, b_cpu_ms=5999344), a_cpu 1006 s.** Consistent with the forecast fix's stated cost caveat (logs/duel/
    duel-forecast.md "Cost": Cyclone forecasts now play 3 real turns with extra turns x K=8), but larger than the
    ratios it quotes (2.3x-5.7x here); worth a look in the forecast A/B's wall tip/base column.
