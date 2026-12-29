# s8fix-pin: plan identity between the vote and what executes (set8 review)

Branch `wip/s8fix-pin`, off `origin/wip/ctl-int12` (f8d8f09d1 = the set8 binary). Inference only: no build and no unit
run here. Every changed file passed `g++ -fsyntax-only` with ctl-int11's compile flags (`logs/duel/s8fix-pin-syntax.sh`).
Replays: A (S8__Stompy__EE__01 to R3, traces) and B (S8__Stompy__EE__00 to R4, `MTG_NCK_BOUND=0`) on the set8 binary.
Reading a Ghalta carrier: `<name>@GH<mask>#<numbers>` names the cards **HELD** (kept in hand), not the ones put.
`mask` bits are hold-back classes ordered by mana value, highest first; 0 / no suffix = put all; 8 = hold all;
9+ci = hold one copy of class ci (SpellEffects.h GhaltaPutChoicePin / SplitGhaltaPutChoice, the TurnSolver post-pass ~65990).

## Item 1: the pin "lost" after a response (S8__Stompy__EE__02 seq 21-24)

**Mechanism.** The pin was not lost. The vote played `@GH1#60`, which means hold Worldspine Wurm (#60) and put Elvish Archdruid,
and that is what executed. (The review read `@GH1#60` as "put Worldspine".) The real defect is that the pin was never
re-decided. With Sol Ring alive, `@GH1` (put Archdruid) and `@GH2` (put Worldspine) both killed on R3 in 8/8 worlds. The
vote ties went to the first one. EE answered the cast with Force of Vigor on Sol Ring (an AfterCast window,
GameEngine::ResolveStack -> duelhook::t_priority -> DropCommittedLineForCtrlInject). The spell then resolved with its
stale pin: entry.chosen_x / entry.tutor_target, set at cast time. Without Sol Ring the Archdruid put is an R4 kill, while
putting Worldspine (or everything) still kills on R3. CR 608.2: the choices a resolving spell makes are made at
resolution, so after a response the controller re-decides them on the board as it now is.

**Fix (play change, `MTG_RESP_REDECIDE`, default ON, `=0` = control arm).** ResolveStack records whether a window on THIS
spell changed our real state (`responded_to_spell`, GameEngine.cpp ~3032-3057). If it did and the spell was not
countered, it calls `AIEngine::RedecideAfterResponse` (AIEngine.cpp ~2320). That function re-picks the Ghalta hold-back,
both for a cast Ghalta (`etb_put_creature_cards_from_hand`) and for a Ghalta put by Natural Order. It uses
BlindChooseOutcome (the existing blind resolution chooser: each option resolved on a copy, blinded, valued by the
executor's own search on K samples, nck::Pick). The options come from `ai/RespRedecide.h` GhaltaPutOptions: the plan's own
pin first (it keeps exact ties), then put-all, every class mask, the 9+ci one-copy holds and hold-all, deduped by held
set. These are the same options the main-phase enumeration offers, gated by the provider's OffersPutSubset. The rewrite
is in place on `entry`, and it prints `[resp-redecide] ... from={..} to={..}`. Gates: duel real state only
(`duelhook::t_real`), searched play, no rollout, no human or external chooser, not the Ending phase, not under a Call of
the Wild / Hulk Terastodon replay (`g_tera_call_active`).
**Not covered (stated in RespRedecide.h):** Natural Order's own target index, Terastodon's targets and Hulk's chapter I after
a response. These are the same shape of problem, and the same hook could carry them if a review shows one deciding a game.
The model gap upstream is separate: the vote did not anticipate the FoV response, a hidden-hand response to a cast. That
belongs to the defence / leaf work.
**Unit tests:** test/unit/test_duel_s8fix_pin.cpp. Mask semantics on the game's hand; the option list with the pin first and
carriers that read back as their own held sets; the duplicate-class 9+ci options.
**Should change:** S8__Stompy__EE__02 seq 23-24. **Repro the build must confirm:** replay that job. Expect one
`[resp-redecide] ... Ghalta, Stampede Tyrant n=4+ pick=<not 0>` line at R3 after the FoV: to = put Worldspine (`@GH2#8`) or
put-all. The game should then kill on R3, not R4.

## Item 2: World War Hulk's chapter-I decline collided with the heuristic pick (S8__Stompy__EE__00 seq 48)

**Mechanism.** src/ai/NcK.h AppendPlanAxes keyed `saga_ch1_choice` only when >= 0. The decline (kSagaCh1Decline = -2) and the
heuristic pick (-1, the base) were therefore ONE candidate "World War Hulk". Each world scored whichever its search
preferred, and the vote played world 0's variant (the decline).
**Fix (sound fold correction, no flag).** Key every value except -1: the decline keys as `#sch1-2`, a rank k as `#sch1k`.
The Saga resolution code is untouched; that is wip/s8fix-wwh's area. Its 24a004061 keeps the same -1/-2/k axis and does
not touch NcK.h, so the two compose.
**Unit test:** test/unit/test_duel_nck.cpp "root key splits every root decision": -2 and 1 each differ from the base and from
0; the key contains `#sch1-2`.
**Should change:** S8__Stompy__EE__00 seq 48. The decline and the heuristic chapter I become separate candidates with their own
per-world scores. **Repro:** replay to R4 with `MTG_NCK_TRACE=1`. The T4 candidate list must show `World War Hulk #sch1-2`
and `World War Hulk` as separate entries.
Side observation (not changed): TurnSolver's sch1 emission (~115683) adds the variants to every base plan, not only the
Saga-casting ones, so inert duplicates such as `Elvish Archdruid #sch11` reach the vote. A breakpoint continuation could
legitimately cast Hulk under the parent's scope, so trimming them needs that case excluded first.

## Item 3: "the Natural Order target is not in the root key" (S8__Stompy__EE__01 seq 31-32; S8__MBurn__Stompy__02 seq 56-57)

**The target IS in the key.** Natural Order resolves its fetch by index (resolve mode): base plan = the provider's front at
resolution (`tutor_choice = -1`, unkeyed); variants `tutor_choice = k` key as `#tutK` (NcK.h AppendPlanAxes, `tok("tut")`).
The ranked list is built from the side's own state: own hand and board, opponent life, the opponent's profile. It is
therefore the same list in every sample, so the index names the same card in every world. `#sftNN` is the SACRIFICE,
which is a different axis. One limit, by TurnSolver design (~111950, audit gap A4/C6): only the FIRST tutor of a plan is
varied. In `Worldly Tutor + Natural Order #tutK` the K belongs to the Worldly Tutor, and Natural Order takes the provider's
front.

**S8__MBurn__Stompy__02 seq 57 (the coordinator's case).** The vote (143 candidates) compared every Natural Order target that
was offered: base / `#tut1` / `#tut2` crossed with sacrifice, land face and order (e.g. candidates 0, 1 and 5). **Elderscale
Wurm was never offered.** StompyProvider::TutorCandidates (DecisionProviders.cpp ~46332) restricts Natural Order to the
NO-DOCTRINE contender list. With no robust kill that list is the top three threats by doctrine class. On this board, at
6 life with Hornet Queen and a second NO in hand, the order is Craterhoof (class 6) / Ghalta (5, a hand creature to deploy)
/ Worldspine (4, power >= 10) = base / `#tut1` / `#tut2`. The played `#tut1` = Ghalta matches. Elderscale (power 7) is
class 3 and falls outside the three. The doctrine is USER-authored ("pretty much Craterhoof, Worldspine Wurm, Terastodon,
Hornet Queen, Vaultborn Tyrant in that order"; "we should have the 4 potential targets and leave the rest out. In this
situation."). Its own comment marks it GOLDFISH-SCOPED: "vs a real opponent ... this ordering must be re-judged, not
inherited". For the duel only Vaultborn has been re-judged (USER ruling 7, TutorOffersRefillBody).
**Even if offered, the search could not see Elderscale's value.** Only the ETB half is modelled (SpellEffects.h ~19906: life
becomes 7, here +1). The ongoing replacement "damage that would reduce your life below 7 reduces it to 7" is applied only
in DuelChannel ReplayLife (~1118), i.e. to the opponent's real life events. Every projection of our life ignores it: the
forecast's burn (`s.players[0].life -= burn`, DuelChannel.cpp ~4225), the race leaf (~2102), and engine combat damage in
the lookahead. Each world therefore saw Rift Bolt take us 7 -> 4 and a burn topdeck kill us, exactly as it did for the
Ghalta line. This is a rules-modelling gap (CR 614 replacement) in the life projection. It is outside this group's scope;
it fits wip/s8fix-life or wip/s8fix-leaf. Exact sites: DuelChannel.cpp ~4225 (forecast burn), ~2102 (race leaf), and
the engine's damage-to-player path for combat in the lookahead. Each needs `DamageLifeFloor(s, me)` applied the way
ReplayLife does.
**Not changed here.** No key change is needed. Admitting Elderscale (a duel hook such as "low life vs a burn opponent admits
the life-floor body") widens a USER-authored provider prune, so it is the USER's call (open question below). It also buys
nothing until the floor is modelled in the projections.

**S8__Stompy__EE__01 R3 (replay A).** There was no vote: all 8 worlds proposed `land=Forest + Natural Order #sft11` (base
target, win R4; agree0=8, cands=1). The committed `bp_choice=0@0` is the breakpoint continuation after the fetch arrives.
Breakpoint continuations are deliberately unkeyed because they are re-solved at execution. Each world's own search
compared the targets, but FSLineWin keeps the first plan that reaches a win turn and cuts later ones at best-1, so
equal-turn targets were never told apart. The decisive defect is the forecast. In the la-trace (128 Worldspine-board
lines, k=0..7) no line has EE casting Parallax Wave, and no world's forecast of EE's R3 develops one. The forecast is made
before our turn against our pre-turn board (s7fix-tera item 3, the "deploy counterfactual",
docs/design/duel-forecast-deploy-counterfactual.md, unimplemented), so it never answers a creature we deploy this turn.
Left to wip/s8fix-leaf as instructed.

## Item 4: non-monotone scores ("Ghalta puts both" / "free Ghalta via Hulk" scored no-win; S8__Stompy__EE__00)

"Ghalta puts both" was `@GH3#8,60`, which is HOLD both: the Ghalta comes alone. A later win turn than putting both is
consistent, not non-monotone. Misread carrier, same as item 1.
"World War Hulk #sch11" (chapter I's free cast at rank 1 = Ghalta; hand Archdruid, Ghalta, Hoof): no-win on world 0 at
d4/rollout. It was then bound-cut by CannotBeat after that single no-win cell (best case 7/8 against the leader's 8/8), and
the s7fix-vote no-win re-score (MTG_NCK_RESCORE_NW) only reaches fully scored candidates. Replay B re-ran the turn with the
bound off. Stompy's R4 vote (rB/err.txt, `[nc-k] seed=10310001 T4`, rescored=5):
```
cand 1 {land= + 0:World War Hulk}        wt: 8 9 6 9 8 8 8 7      (played)
cand 5 {land= + 0:World War Hulk #sch11} wt: nw 12 6 10 nw 8 8 9  (free Ghalta)
cand 6 {land= + 0:World War Hulk #sch12} wt: 8 9 10 9 nw 8 11 9   (free Craterhoof)
rescore cand 5 k=0 x4: 16 -> 16 ; rescore cand 5 k=4 x4: 16 -> 16
```
The no-win cells of the free-Ghalta line hold at 4x the budget, and the line is also slower than plain Hulk on the worlds
where it wins. So this is **not a budget artefact**, and the bound re-score considered here would change nothing. Nothing
was implemented for the bound.
**Root cause: the freed Ghalta's puts are an unsearched put-all inside the search window.** A cast or Natural Order-put
Ghalta carries a searched hold-back pin (TurnSolver post-pass ~65990: cast, named put, Call of the Wild put, Image copy).
Chapter I's freed Ghalta carries none. PerformSagaFreeCast (SpellEffects.h ~75735; on wip/s8fix-wwh it is
CastSagaFreedCreature) enters it with no etb_kx and no carrier, and nothing arms `g_ghalta_put_choice`, so the ETB
(SpellEffects.h ~19961) takes its "unpinned = put all" branch. That is a fixed pick at a node with depth remaining, the
shape the no-greedy rule forbids. Here it puts Archdruid AND Craterhoof on R4. Craterhoof's enter pump is spent on a
non-lethal turn into EE's Wave / Opalescence board, so "free Ghalta" can only ever be scored as "free Ghalta that dumps the
Hoof". That one forced option is why it reads below "Hulk without Ghalta". Holding the Hoof (mask over {Archdruid,
Craterhoof}) is the option that was never offered.
**Not fixed here (Saga resolution code is wip/s8fix-wwh's).** The fix: (1) a plan pin for the freed Ghalta's hold-back.
Either extend the chapter-I axis (e.g. `Plan::saga_ch1_ghalta_hold`, installed beside ScriptedSagaCh1) or put a
`Ghalta, Stampede Tyrant@GH<mask>#..` carrier on the Saga's cast action. (2) CastSagaFreedCreature wraps the freed
creature's entry in `GhaltaPutChoiceScope(carrier)` when the freed card is Ghalta. The scope must be live where chapter I
actually fires, i.e. at the DrainPendingSagaEnters call that runs it (EffectHandler.cpp ~465, TurnSolver ~89688 /
~90961), not merely around the Saga spell's resolve. (3) TurnSolver emits the masks over
`GhaltaHoldbackClasses(state, me, <Ghalta's hand index>)` for Saga plans whose chapter I names Ghalta, gated on
OffersPutSubset as every other Ghalta route is. (4) NcK.h keys the pin. This is a play change, a completeness fix: no flag,
no A/B needed to adopt it. **Repro:** S8__Stompy__EE__00 to R4. `World War Hulk #sch11 #<hold>` variants holding Craterhoof
should appear in the vote, and the put-all variant should keep its current values.

## Files

- src/ai/NcK.h, test/unit/test_duel_nck.cpp (item 2)
- src/ai/RespRedecide.h (new), src/ai/AIEngine.{h,cpp}, src/core/GameEngine.cpp, test/unit/test_duel_s8fix_pin.cpp (new),
  CMakeLists.txt (item 1)
- logs/duel/s8fix-pin-syntax.sh (the syntax check)

## Open USER question

- **Natural Order's duel target list (S8__MBurn__Stompy__02 seq 57).** Should the Stompy duel provider admit Elderscale Wurm
  as a Natural Order contender when our life is below its floor (7) against a damage-based opponent? It would extend the
  goldfish NO-DOCTRINE, which is a USER-authored prune. Default taken: unchanged, so Elderscale is not offered. It would
  only matter once the life floor is modelled in the life projections (item 3).
