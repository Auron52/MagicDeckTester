# s11fix-cyc: Cyclone vs Merfolk fixes from the set11 review

Branch `wip/s11fix-cyc` off `origin/wip/s11fix-vote` (d0adc4ca5b: int13j + the s11fix-vote / vote2 fixes, i.e. NOWIN_TOPS,
IDLE_YIELDS, NCK_LAND_SWAP, NCK_OWN_LIFE_TIE, LIFE_EOT_CRACK_PRICE all ON). Fix agent for
`logs/duel/set11-review/Cyclone-Merfolk.md`. Inference + `g++ -fsyntax-only` (logs/duel/s11fix-cyc-syntax.sh) + trace
replays of the int13j binary through the small-job lane (scripts under build/scratch/s11fix-cyc/). Nothing built, no unit
test run (written: test/unit/test_s11fix_cyc.cpp, registered in CMakeLists.txt).

## Flags

| flag | default | kind |
|---|---|---|
| MTG_NCK_CTT_REVEAL_FOLD | **ON** (=0 keys the rank as before) | sound identity fold of the NC-K root key (item 2) |
| MTG_NCK_OWN_LIFE_WALK | **ON** (=0 counts the walk's life) | scope of the vote's own-life tie key, an ORDER among exact ties (item 1b) |
| MTG_NCK_HONEST_TWIN (+ _CAP, 2) | **ON** | completeness: candidates added, none removed (item 3) |

Syntax: `logs/duel/s11fix-cyc-syntax.sh test/unit/test_s11fix_cyc.cpp src/ai/AIEngine.cpp src/ai/TurnSolver.cpp` -> RC=0.

## Item 1: CM00 seq 62, Brainstorm over Cyclone + Wraith at 3 life

### (b) What picked Brainstorm, and the own-life key's scope (FIXED in scope, MTG_NCK_OWN_LIFE_WALK ON)

The review guessed a later tie key (own life, or the declared value). Neither is right for int13j. The seq-62 `[nc-k]` summary
reads `cands=22 rounds=20 landtie=0 drtie=0 drm=147`. landtie=0 and drtie=0 mean that no land/cost key and no survival
(death-turn) key changed the pick. cand 0 `{Brainstorm}` and cand 3 `{Unpredictable Cyclone + Street Wraith}` were equal on
every key nck::Pick has (wins 1/8, summed turn, alive count, surv, land key, cost key, future damage), so CANDIDATE ORDER
decided it. cand 0 is world 0's own proposal. int13j had no vote own-life key at all (NCK_OWN_LIFE_TIE is in the s11fix-vote
base, not in the set11 binary).

The base this branch sits on makes it worse. NCK_OWN_LIFE_TIE (s11fix-vote, ON) adds our life after the candidate's turn to
the cost key `cost*64+life`. The Wraith cycle costs 2 life (3 -> 1), so in the combined build the same exact tie goes to
Brainstorm on a key that says "Brainstorm saves 2 life". That is the wrong scope under the USER's ruling: *"Any life you can
save without costing something else"*. Life spent on a Street Wraith cycle while a Cyclone draw-replacement is live is the
price of the walk, not saveable life: the line that does not pay it does not walk.
Fix: `nck::WalkCycleLife(plan, state)` (NcK.h) returns the cycling life a plan pays for creature cycle seeds while a
Cyclone replacement is live (`deck_has_cycle_draw_replacement`, and a `cycle_draw_exile_shared_type_freecast` permanent on our
battlefield, or cast earlier in the same plan). The NCK_OWN_LIFE_TIE block adds that life back before the key is formed
(AIEngine.cpp, beside the unmeasured-line fetch-life fallback). A BLIND Wraith cycle (no Cyclone live) still counts its 2
life, so "hold the Wraith" still wins an exact tie when nothing walks (item 4). Flag `MTG_NCK_OWN_LIFE_WALK`, DEFAULT ON
(=0: count the life as before). It only changes an ORDER among candidates equal on every earlier key. Unit tests:
test_s11fix_cyc.cpp (Cyclone cast + Wraith seed = 2, blind Wraith = 0, Cyclone on battlefield = 2, Curator seed = 0, no
replacement deck = 0).
With the fix the seq-62 tie falls back to candidate order, as in int13j. That is still a coin flip, which is why (a) matters.

### (a) Why the Emrakul worlds score no-win for the Cyclone candidate (REPORTED; the right shape is the built ADAPT_K lever)

Two separate things, and only the second is a defect of the vote.
1. **One Emrakul hit is not a win inside the horizon.** Emrakul's cast trigger gives an extra turn. Its attack (annihilator 6,
   15 damage) leaves Merfolk at 1 life with 2 permanents. Merfolk then untaps and kills A at 1 life (an islandwalk lord or a
   flier gets through). The line wins only when the extra turn finds a SECOND hit: a Curator cycle walking into Emrakul #2
   (another extra turn and the kill) or Ulamog CH (exiles both survivors). So per world, Cyclone + Wraith wins on roughly
   P(Emrakul) x P(second hit) plus the Ulamog paths: about 15% by the review's own estimate, against about 2% for Brainstorm
   (the last Seething Song). The worlds' "nw" for the single-Emrakul worlds is CORRECT play-out, not a scoring bug.
2. **The survival key cannot see the difference.** Both lines die on the same turn NUMBER: `GameState::AdvanceTurnCounter`
   does not increment `turn_number` for an extra turn, so `SurvivalTurn` (the drtie key) reads T4 death for Brainstorm and T4
   death for the Emrakul line (A dies in Merfolk's turn after the extra turn). The extra turn is invisible to the key.
3. **8 worlds cannot resolve 15% against 2%.** The expected wins in 8 worlds are 1.2 against 0.16. Here the Cyclone line got
   world 4 only, and Brainstorm got world 4 too (a stacked world: Brainstorm draws the Song AND the walk double-hits). With
   one win each, the tie went to order. This is the USER's item 14 shape exactly: *"Even if we want to do 16 futures some of the
   time we could only do that when we can't come to a reliable consensus."* The lever is built and OFF: `MTG_NCK_ADAPT_K`
   (KMAX 16, STEP 4, MARGIN 1) escalates the worlds while a rival is within the margin of the leader. At 1/8 vs 1/8 it would
   escalate to 16, where the expected counts are 2.4 against 0.3.
4. **The USER's item-12 ruling fits a provider ORDER key, not built.** *"Wraith should be cycled on our turn if we have a decent
   chance of hitting Emrakul with Cyclone so the opponent doesn't get to go again."* A CycloneDuel hook could rank, among
   candidates exactly tied after every vote key, a plan that casts a Cyclone (or has one out) and cycles a creature first,
   when Emrakul's share of the library's creatures is at least a threshold. It is an order among exact ties, so it is sound
   at every budget, but the threshold is an evaluation number the USER owns. I did not build it (USER question 3).

Trace check: see "Replays" below.

## Item 2: completeness rounds re-finding one plan (FIXED, MTG_NCK_CTT_REVEAL_FOLD ON, a sound identity fold)

Mechanism. S11__Cyclone__Merfolk__00 seq 62: candidates 3-21 are `Unpredictable Cyclone + Street Wraith` tagged `#ctt1` ..
`#ctt18`. The tag is `Plan::cast_trigger_target_choice`, the whole-turn RANK of a targeted cast trigger (Ulamog CH's "exile
two target permanents", Ulamog IG's "destroy target permanent"). TurnSolver's cast-trigger axis (AppendSubdecisionAxes,
"SEARCHED CAST-TRIGGER TARGETS", Cyclone phase 3) gives it to every plan whose CYCLE SEED can walk to such a card
(`CycleSeedCastTriggerTargets`: any library card of a shared type, no cap), one variant per rank. NcK.h `AppendPlanAxes` keyed
the rank (`#ctt<n>`), so each rank was its own candidate; the completeness round's exclusion (`nck::FilterScope(false, cand)`,
by key) removed only the ranks already scored, and every round's eight world searches returned the NEXT rank of the same plan
(no win, the top of FSLineWin's order). 20 rounds, 19 identical columns, `drm=147` death-rank cells for them; the r4 Cyclone
turn cost 420 s.
Why it is a fold, not a loss. The rank matters only if the walk reaches an Ulamog. WHICH card the walk reaches is revealed by
the walk itself, and a player picks Ulamog's targets then: a post-reveal pin, like Ponder's keep / the Chandra +1's cast pin,
which the key already leaves out ("Left out, as before: post-reveal pins"). Folded, one candidate covers every rank, each
world's restricted search (`FilterScope(true, {key})` admits every rank) takes its own best (the targets its own hit wants),
and the exclusion round removes all ranks at once. The ranks stay searched variants inside every world; nothing is removed.
A plan that casts the trigger card FROM HAND keeps the rank in its key (the source is known at the root: a root decision on
public targets), as does any plan without a cycle seed (Raggadragga / Leveler per-instance digits share the field).
Code: NcK.h `CttIsPostReveal` / `CttRevealFoldOn`; `AppendPlanAxes`. Unit test: test_s11fix_cyc.cpp (ranks fold with a seed;
hand-cast Ulamog and seedless plans keep them).
Expected change: seq 62's vote has ONE `Unpredictable Cyclone + Street Wraith` candidate; the completeness rounds go on to
other plans or stop (`rounds=` well below 20); the turn's cpu falls accordingly.

## Item 3: the honest Ponder plan never enters the vote (FIXED, MTG_NCK_HONEST_TWIN ON, completeness)

Cases: CM00 seq 23 (`{Bluffs + Song + Ponder + Brainsurge}` 8/8, dropped; played `{Bluffs}`), MC00 seq 17-19 (same plan 7/8,
dropped; played `{Bluffs + Curator cycle}`).
Mechanism. The dropping filter (`MTG_NCK_DROPPING_NOT_PLAYED`, ON) correctly refuses a candidate whose root apply dropped a
declared cast (Seething Song declared on two lands: the enumeration credits the ritual's mana to casts it cannot pay for). Its
record argued that the honest subset "is its own (clean) plan in every world's enumeration". It is enumerated, but nothing
PROPOSES it:
* inside each world the dropping plan's line reads the win turn of what its apply really did (Bluffs + Ponder, Song and
  Brainsurge dropped), so it and the honest `{Bluffs + Ponder}` read the SAME win turn;
* FSLineWin prefers the non-dropping plan only on an exact tie (`MTG_DROPPED_LOSES_TIE`), and the two are not always exact
  ties (the declared value / plan order differ), so each world returns the Song plan as its top;
* the vote's proposals are each world's top, the completeness rounds exclude by key and find the NEXT plan of each world
  (other lands, other casts), and the no-win tops only fire on no-win worlds. No route ever adds `{Bluffs + Ponder}`.
Fix: after the land-swap twins, for each scored candidate whose line dropped casts (`root_drops > 0`, not bounded out), take
its world's view, compute the casts its apply drops (`TurnSolver::DroppedCastNames`, a probe apply with the thread-local drop
recorder pointed at a local list), remove them from the plan (`nck::HonestReduction`: the LAST copy of each dropped name), and
look up the plan with the same plays (`lifetwin::SpellsKey`) in that world's root enumeration, its own land group first, then
basics, other lands, fetches (`nck::LandSwapOrder`). The first such plan joins the candidates and is scored on every world like
any other (the sound bound still drops it when it cannot reach the leader). Nothing is removed. Real duel turns only (the
dropping filter's arming, `exec_unpaid_is_drop`). Bounded: `MTG_NCK_HONEST_TWIN_CAP` (default 2) twins per decision, each one
probe apply, one enumeration and K restricted searches; nothing when no candidate drops. Trace: `[nc-k]   honest twin of cand
<c> {<key>} (drops <names>, world <w>): {<key>}`, and `honest=<n>` on the `[nc-k]` summary line.
Flag `MTG_NCK_HONEST_TWIN`, DEFAULT ON (=0 off). Unit tests: test_s11fix_cyc.cpp (HonestReduction: {Song, Ponder, Brainsurge}
minus {Song, Brainsurge} = {Ponder}; last copy first; a cycle seed and an empty list unchanged).
Whether the twin then WINS the vote is a play question: it is scored against `{Bluffs}` and the Curator cycle on the same
eight worlds. The point of the fix is that the Ponder line is in the comparison at all.

## Item 4: cyclers burned before a Cyclone is found (REPORTED; no code)

Cases: S11__Merfolk__Cyclone__00 T1 (seq 6-8: `{Crypt + Wraith cycle}` 8/8 vs `{Crypt}` 8/8, summed win turn 41 vs 44) and
T2 (seq 17-19, Curator cycle after the unpayable-Song plan was dropped: that one is item 3), __01 T1 (seq 11-16, Wraith into
the known Brainsurge). Every world "wins" because of the known Merfolk-lethal forecast gap (owned by s11fix-lethal), so the
pick falls to the summed win turn of imaginary wins.
* `MTG_CYCLONE_KEEP_LAST_CYCLONE` is NOT the shape: it rules only the cycling of the Cyclone ITSELF (the only Cyclone in hand
  with none out; DecisionProviders.cpp `CycloneDropLastCycloneCycle`). Here no Cyclone is in hand at all.
* The existing cycler rule (`MTG_CYCLONE_CYCLER_RULE`, ON) already keeps Street Wraith while a Cyclone is in hand or KNOWN on
  top, and its "last cycler" clause needs a Cyclone too, exactly as the USER ruled 2026-10-28: "No we do need a Cyclone. That
  is the most common case where you may need to go all in." So a "cycler conservation" prune with NO Cyclone in hand would
  contradict a recorded USER ruling; I did not build one.
* What can act without a ruling: (1) the forecast gap fix (s11fix-lethal): with honest Merfolk kills the T1/T2 worlds stop
  reading T3-T10 wins and the win-turn tie-break among them disappears; (2) the vote's own-life key already orders a BLIND
  Wraith cycle (no replacer live, item 1b keeps its life counted) after holding on an exact tie -- MC00 T1 was not an exact
  tie (41 vs 44), so it did not act there. Re-read these seqs on the combined build after s11fix-lethal lands.
* USER question (below): if the forecast fix does not cure it, should a free creature cycler (Street Wraith) be held while
  no Cyclone is in hand or known, up to some turn / life threshold (a lossy prune, default OFF, A/B + DPE first)?

## Item 5: three smaller cases (DIAGNOSED; no code, none is cheap and sound)

**(i) MC01 seq 29-39, Brainstorm #2 redrawing the put-back Ulamog CH + Emrakul.** Every world read no win; the pick was the
`[wp-k]` no-win survival pick (s10fix-nowin). The graded no-win leaf counts the extra card in hand and does not know that two of
the three cards Brainstorm draws are KNOWN (the pair it just put back). So "Brainstorm now" reads as +1 card at no cost against
holding an instant. A fix is either a known-top term in the no-win leaf (an evaluation change, needs a held-out A/B) or a
provider hint "do not Brainstorm into a known put-back top without a shuffle in between" (a lossy prune, USER-owned, item 5 of
the Brainstorm put-back buckets). Not cheap; reported.

**(ii) MC01 seq 51-57, Blood Crypt over Scalding Tarn.** The vote summary has `landtie=0 drtie=0`: both candidates scored `nw nw
nw T12 nw nw nw nw`, and candidate order decided (cand 0 = world 3's own proposal, Crypt). Inside world 3 the root ranking's
life twin (`MTG_DUEL_LIFE_TIE`, the FSLineWin same-SpellsKey twin) chose Crypt over Tarn: the two plans have the same plays
(Brainstorm), and the twin treats the land drop as a pure mana/life difference, so the Tarn crack's 1 life loses. It cannot see
that the crack shuffles away a KNOWN junk top before the Brainstorm draws. That is a case of the USER's own-life ruling's
exception (*"if nothing else changes for the worse"*: here the draw quality changes). A sound fix would make the twin not a
twin when the fetch shuffles a known top before a draw in the same plan (a SpellsKey token for "fetch shuffle before a
draw with a known top"). It needs the known-top bookkeeping at the root and a careful definition of "before"; not cheap. Note
also that the vote-level NCK_OWN_LIFE_TIE (s11fix-vote base) would now push the same exact tie to Crypt at the vote level too,
for the same reason. Reported; USER question 5.

**(iii) CM01 seq 38, end-step pass with Brainsurge and 3 mana open.** The end-step window scored pass at
`0/0/8/8/-7005/-264/-104` and the best alternative (Brainsurge) at `0/0/8/8/-8000/-216/-100` (FovScore keys
outcome/won/tier/clock/clock2/board/life). All 8 determinisations were lost (outcome 0). clock2 differs by ONE determinisation
(-7005 vs -8000), which is noise. The deeper reason is structural: the window leaf does not price cards in hand, so a draw
spell at the end step can only beat pass by noise. Casting a draw spell in the opponent's end step is the textbook use of open
mana, but the USER's item 12 ruling says it *"really depends"*. A fix is either an end-step draw hint (provider, lossy order
or prune, USER-owned) or a hand-value term in the window leaf (evaluation change, A/B). Reported; USER question 6.
