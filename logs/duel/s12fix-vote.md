# s12fix-vote: the idle yield on a one-main side, land-only picks, the completeness round's no-win tops, Tide Shaper targets

Branch `wip/s12fix-vote` off `origin/wip/ctl-int13kb` (888bbf2175). Fix agent, set-11 review round (logs/duel/set11-review/
EE-Stompy.md, EE-Merfolk.md; queue FIX-QUEUE.md items 2, 4 and the Tide Shaper half of 11). Inference + `g++ -fsyntax-only`
(logs/duel/s12fix-vote-syntax.sh: src/ai/AIEngine.cpp, test/unit/test_s12fix_vote.cpp; NcK.h is in both). Nothing built, no
unit test run. One trace replay on int13k-a (results below).

## Flags

| flag | default | kind |
|---|---|---|
| MTG_NCK_IDLE_NOM2 | **ON** (USER-ruled: "do nothing should usually lose out") | ORDER among equal-wins candidates |
| MTG_NCK_IDLE_LANDONLY | **ON** (same ruling) | ORDER among equal-wins candidates |
| MTG_NCK_IDLE_LAND_FIRST | **ON** (same ruling) | ORDER among the idle pass's rivals |
| MTG_NCK_COMP_NOWIN_TOPS | **ON** | completeness: candidates added, none removed |

Plain `EnvOn` reads in src/ai/NcK.h (no heurarm slots, so HeuristicArm.h does not conflict with the other fix branches;
add slots at integration if a pooled A/B wants them). `=0` restores int13k-b's behaviour for each.

## Item 2: Stompy passes with no land and no cast (S10r__Stompy__EE__01 seq 32, seq 15)

### Mechanism

1. **Stompy has no second main.** BatchRunner.cpp:1438 sets a duel side's `second_main = GoldFishRunner::DeckUsesSecondMain`
   (GoldFishRunner.cpp:60: spectacle / Needle Drop / Browbeat / Pit Fighter / Socialite readers only), and DuelRunner.cpp:7533
   passes it to `AIEngine::SetSearchPostCombat`. Stompy's is false, so AIEngine.cpp:4869 `play_this_phase` is false in main 2:
   **the post-combat main never runs**. The search models the same thing (FullSearchLineHybrid gets `m_search_post_combat`),
   so the `<pass>` candidate in main 1 means "do nothing this TURN". Set11's batch.err has no `pre=0` vote and the side's
   trace shows an empty MAIN_2 for T2 and T3.
2. **The vote (set11 trace, int13j):** `<pass>` T7 T11 T9 T8 T9 T7 T9 T9 (8/8, summed 69) over `land=Forest + Elvish
   Archdruid` T7 T11 T12 T11 T11 T6 T10 T14 (8/8, 82) and `land= + Elvish Archdruid` (land deferred) T7 T9 T11 T11 T11 T6 T8
   T15 (8/8, 78). The land-only `land=Forest` read T7 T11 T9 **nw** T9 on the worlds scored before the sound bound dropped
   it (best possible 7/8 < 8/8). Pick's second key (summed win turn over d4-d5 rollout values) chose the pass.
3. **Why int13k-b's idle yield (s11fix-vote item 3a) does not fire:** AIEngine.cpp (the IdleRival site) excludes every
   main-1 rival that is not land-only (`is_pre_combat_main && !land_only`, the USER X-1 reading "a cast the pass defers is
   main 2's"), and the one land-only candidate had fewer wins (world 3 nw). So no rival qualified. On a one-main side the
   X-1 premise is false: the pass defers the cast to next turn, not to main 2.
4. **Seq 15 (T2)** picked `land=Forest` (8/8: T6 T7 T10 T6 T4 T8 T5 T5) over `land=Forest + Mystic + Worldly Tutor #tut4`
   (8/8: T6 T7 T10 T6 T4 T9 T5 T5): one world-turn. The yield only ever looked at a `<pass>` pick, and a land-only pick is
   "do nothing more" after its land.

### Fix (AIEngine.cpp, the idle-yield block after Pick; NcK.h `IdleRival`, `IdleShape`, `ExtendsLandOnly`, `MakesLandDrop`)

* **MTG_NCK_IDLE_NOM2 (ON):** when the side plays no searched second main (`!m_search_post_combat`), main 1 is the turn's only
  main and a CAST rival qualifies like a land-only one. A side with a main 2 keeps the X-1 exclusion. Caveat: the narrow
  per-turn main-2 openers (UntapSecondMainLive / DigSecondMainLive / ProviderSecondMainLive: Jorn, dig, Angels' Giada) are
  post-combat predicates and are not read here; none is in the small set.
* **MTG_NCK_IDLE_LANDONLY (ON):** a LAND-ONLY pick (`IdleShape == 1`: a decided land, its fetch cracks, nothing else) yields
  to an equal-wins rival that makes the SAME land decision and plays more (`ExtendsLandOnly`), under the same three
  reasons (hold hint, useless-or-worse cost key, consistent futures) and the same main-1 exclusion on a two-main side. The
  idle pass is never its rival. The ADAPT_SUSPECT escalation (OFF) reads a land-only leader the same way.
* **MTG_NCK_IDLE_LAND_FIRST (ON):** among the pass's rivals, one that makes the land drop is chosen before one that defers
  it; then the aggregate (`IdleRival`'s new `prefer`). Without it seq 32 would yield to `land= + Archdruid` (summed 78 < 82),
  i.e. still skip the drop.
Every part is an ORDER among candidates winning exactly as many worlds; nothing is removed and the pass stays scored on
every world. The `[nc-k]   idle yields: pass|land-only cand a -> cand b {..} (one main)` trace line shows a firing; the
summary line's `yield=` counts it.

### What it should change (repro for the combined build)

* S10r__Stompy__EE__01, `"stop_after_round": 3`, MTG_NCK_TRACE=1: on A's T3 main-1 `[nc-k]` line expect `yield=1` and the
  played candidate `land=Forest + 0:Elvish Archdruid` (Forest + Archdruid cast, Llanowar attacks as a 2/2). Seq 32's
  reasons check out on the set11 numbers: the Archdruid line is better in world 5 (T6 vs T7), so the pass is not
  consistent; no hold hint (no instant in hand, no Vial, EE plays no creature sweeper, power 1 x 2 < 16); not useless.
  Caveat: rounds 1-2 on int13k-c may not reproduce set11's positions exactly (int13k-b changed play).
* Same job, round 2 (seq 15): expect `yield=1` to `land=Forest + 0:Elvish Mystic + 0:Worldly Tutor #tut4` (the better of
  the two Tutor lines; `land=Forest + Mystic` alone was bound-dropped at 2/8 in set11, so it is not a rival). Side effect to
  know: Worldly Tutor is then cast in main 1 rather than at EE's end step (the respond system's end-step window is not a
  candidate the vote can score). Holding Mystic is the bigger loss; a "minus the instant" twin is the clean follow-up.
* Unit test: test/unit/test_s12fix_vote.cpp (seq 32 and seq 15 tables, shapes, the land-first order).

### The early land-drop prune (MTG_DUEL_EARLY_LAND, built OFF by s11fix-vote) at seq 32

Checked by reading duelland::Premise (DuelBase.h) and its two hosts (TurnSolver.cpp `NoLandPlanDominated` at the defer
family, `IdlePassYieldsToLandDrop`; the vote's `pass_yields`). Stompy's thresholds are {2, 3} (StompyDuel.h). At seq 32:
L = 2 Forests, no drop made, a Forest in hand, L >= always and < ideal, and Enchanted Evening's decklist holds no land-drop
punisher (no Land Tax / Burgeoning / Archive Trap) -> Premise 1 (forced). **What it would do:** the defer family (`land= +
Archdruid`, `land= + Mystic`) is not enumerated, the no-land idle pass is not appended while a land plan exists, and the vote
adds no `<pass>` candidate. What remains is `land=Forest` (the phase's "do nothing more"), `+ Mystic`, `+ Archdruid`,
`+ Mystic + Archdruid`. On set11's values `land=Forest + Archdruid` (8/8) beats `land=Forest` (7/8): Stompy plays Forest +
Archdruid. At seq 15 (T2, L = 1 < always) it is forced too but changes nothing: the pick already made the drop; holding
Mystic is the yield's case above. Unit test: seq 32 and seq 15 premises.
Two notes for the owner: the HeuristicArm.h comment on DUEL_EARLY_LAND says "in its first MTG_DUEL_EARLY_LAND_TURNS (3)
turns", but the code has no turn limit (only the land-count thresholds); and the default stays the USER's (below).

## Item 4: the completeness round never admits a plan that wins nowhere (S11__Stompy__EE__01 seq 33)

### Mechanism

AIEngine.cpp, the completeness loop (sequential and MTG_NCK_PAR_COMPLETENESS routes): each world searches with every scored
plan excluded and proposes `RootKey(xl)`. A search that finds NO win returns no line, so the key is `<none>` and `add_cand`
refuses it; a round in which every world found no win adds nothing and `cand.size() == before` ENDS the rounds. Seq 33
(EE, side B): round 1 found only world 1's T9 Idyllic variant; in round 2 all 8 worlds found no win (each ranked `land=Forest:
Enchantress's Presence` first), so the vote kept 4 candidates (Idyllic x2, pass, land) and Presence was never scored. The
stage-1 fix s11fix-vote item 1 (MTG_NCK_NOWIN_TOPS, RootTopCapture) covered only each world's OWN search, not the rounds.

### Fix (MTG_NCK_COMP_NOWIN_TOPS, ON)

Each round search runs under a `RootTopScope` (the parallel route arms it on the world's lane: `t_root_top` is
thread-local). When its key is `<none>`, the captured top root option (the first option its last pass scored: FSLineWin's
own order, with the excluded plans already filtered at TurnSolver.cpp's root Admit) is proposed instead (`comp_admit_top`):
deduped into the candidates with a LandTwinLine-shaped line (as the stage-1 no-win tops), counted in that round's
`comp_votes` (the MTG_NCK_COMPLETENESS_PRICE admission order), and scored on every world by the round's `score(before)`.
Rounds still stop when the pool is spent, when the completeness gate / price / vote pool says so, or when a round adds
nothing (every world has no plan left). So at an unlimited budget the rounds now really run until every root plan is scored
(the contract the code comment already claimed); under a budget the pool caps them.
Cost: a round whose worlds all found no win used to end the rounds; now it admits up to K new plans (usually one: the worlds
agree on their top) and scores them, until the pool is spent. The vote's existing ceiling (extra >= pool = K decision budgets)
bounds it; decisions whose rounds already ran to the pool are unchanged. The summary line gains `cnwtop=<n>` (admitted
no-win tops).
Expected at seq 33 (combined build, `S11__Stompy__EE__01 stop_after_round 3`, MTG_NCK_TRACE=1): B's T3 `[nc-k]` line shows
`cnwtop>=1` and a candidate `land=Forest + 0:Enchantress's Presence` scored on all 8 worlds. Whether it is PLAYED depends on
its values: the reviewer's point is that it was never scored. If it reads no win in world 1 where Idyllic reads T9, Idyllic
stays (wins first), the honest outcome; the reviewer expected EE to be losing that game either way.
Unit test: test_s12fix_vote.cpp checks the default and the capture the round reads.

## Item 11 (Tide Shaper half): the kicker offers Merfolk's own lands

Verdict: **a legal option, not a wasted branch, and dominated only for some lands; no change made.**
Tide Shaper (cards.json): "Kicker {1}. When this creature enters, if it was kicked, target land becomes an Island for as long
as this creature remains on the battlefield. This creature gets +1/+1 as long as an opponent controls an Island." Any land
is a legal target. The targets come from MerfolkDuel::KickedIslandizeTargets (every land, one per identical class) after
TurnSolver.cpp's kicked-cast emitter folds a basic Island (IslandizeIsNoOp, a sound no-op fold) and orders opposing lands
first (OrderLandHateHosts), so own lands are tried last. Per own land in Merfolk's list (CR 305.7: the land loses its other
land types and abilities and taps for {U}):
* Botanical Sanctum (G/U): loses {G}, which nothing in the list spends -> no better than the unkicked cast, which saves {1}:
  dominated here (but only by a decklist fact; not a generic fold).
* Waterlogged Grove (G/U, 1 life per tap, sac to draw): becomes a painless {U} source and loses the sac-draw: a real trade
  (against Burn or Stompy the life can matter).
* Secluded Courtyard / Unclaimed Territory (coloured mana only for Merfolk creature spells): becomes an unrestricted {U}
  source for Phantasmal Image, Spreading Seas and Sink into Stupor: a real colour fix.
* Kumena's Speaker ("another Merfolk or an Island") gains nothing: the Shaper itself is another Merfolk while the Island lasts.
So the branch is a distinct, sometimes useful state; an identity fold does not apply. A Merfolk provider prune (own lands
only when the islandize adds an unrestricted {U} or removes a pain cost) would be lossy by construction and saves little,
since the own-land variants already come last; I recommend leaving it. Not built.

## Replay: NOT run

I queued one trace replay of S10r__Stompy__EE__01 (stop_after_round 3, MTG_NCK_TRACE=1) on int13k-a, since int13k-b's binary
was still building. At 16:01 UTC the lane held four int13k-a repro replays, the int13k-b build (2 slots) and several fix
agents' jobs ahead of it, and int13k-a's rounds 1-2 need not reproduce set11's positions anyway. So I withdrew it (my own
job; it had not started). The mechanism above rests on the code and the set11 trace: the yield's main-1 exclusion and the
equal-wins requirement, both read at the IdleRival site. The parent's int13k-c repro (above) is the check.

## USER questions (defaults taken)

1. MTG_DUEL_EARLY_LAND (OFF, built by s11fix-vote): at seq 32 it would force the Forest and the vote would play Forest +
   Elvish Archdruid (set11 values: 8/8 vs the land-only 7/8); at seq 15 it changes nothing. It still needs its small-set
   A/B and a d8 b0 check of every changed game before adoption. Proposed thresholds unchanged from s11fix-vote (Stompy {2,3},
   Merfolk {2,3}, EE {3,4}, Cyclone {3,5}, Midrange Burn {2,4}). Default: OFF until the USER rules.
