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
   **Replay with the lever ON (build/scratch/s11fix-cyc/R3: int13j, job flags `{"MTG_NCK_ADAPT_K": true}`, stop round 4).**
   Play matched R1 up to seq 62 (T1 escalated to K=16 with the same pick; T2, T3 and the T4 main-1 vote did not escalate and
   picked the same). At seq 62 the vote escalated twice (`[nc-k]   adapt ... T4 k0=8 K=16 steps=2`) and the extra eight worlds
   split the tie: `{Unpredictable Cyclone + Street Wraith}` 3/16 (worlds 4, 12, 14) against `{Brainstorm}` 1/16 (world 4).
   Summary `K=16 cands=15 rounds=4 pick=2 landtie=0 drtie=0`; the r4 A turn `cpu_ms=663401` (the `#ctt` duplicates are still
   there in int13j; the item-2 fold removes them). The game then did exactly what the review hoped: the walk went Ponder,
   Island, Brainsurge, **Emrakul** (extra turn); in the extra turn Brainstorm, a Curator cycle walked into **Ulamog CH**
   (exiled Merfolk Mistbinder and Master of the Pearl Trident), and Emrakul's attack (annihilator 6, 15 damage) took Merfolk
   from 16 to 1 with most of its board gone, A at 1 life with Emrakul and Ulamog in play. The replay stops at round 4, so
   the result is not recorded; in int13j the same game was a Merfolk win on r5.
   One game is not a verdict. It shows the mechanism: the escalation the USER described separates a ~15% line from a ~2%
   line that 8 worlds cannot.
4. **The USER's item-12 ruling fits a provider ORDER key, not built.** *"Wraith should be cycled on our turn if we have a decent
   chance of hitting Emrakul with Cyclone so the opponent doesn't get to go again."* A CycloneDuel hook could rank, among
   candidates exactly tied after every vote key, a plan that casts a Cyclone (or has one out) and cycles a creature first,
   when Emrakul's share of the library's creatures is at least a threshold. It is an order among exact ties, so it is sound
   at every budget, but the threshold is an evaluation number the USER owns. I did not build it (USER question 3).

Trace check (replay build/scratch/s11fix-cyc/R1: int13j, `MTG_NCK_TRACE=1`, stop round 4; reproduces the set11 game):
* seq-62 summary `cands=22 rounds=20 dropped=0 pick=0 changed=1 nowin=155 landtie=0 drtie=0 drm=147`; the r4 A turn
  `cpu_ms=454826`.
* `cand 0 {Brainstorm}`, `cand 2 {Brainstorm + Unpredictable Cyclone}`, `cand 3 {Unpredictable Cyclone + Street Wraith}` and
  `cand 4..21` (the same plan, `#ctt1..#ctt18`) all read `nw nw nw nw 4 nw nw nw`.
* Cand 3's per-world scores: worlds 0-3 and 5-7 `want_depth=6 reached=6 win=16 got {<none>}` (no win at full depth), world 4
  `want_depth=1 win=4` (the walk wins this turn). Cand 0 is the same shape.
* Death lines: `death c=0 k=0 ... surv=4` and `death c=3 k=0 ... surv=4`, with identical `tb`. So the survival key is equal,
  as argued in point 2.
* Not in the trace: which card each world's walk hits. Point 1 (one Emrakul hit leaves Merfolk at 1 and A dies in the next
  Merfolk turn) is inferred from the board: 15 damage into 16 life, annihilator 6 of 8 permanents, A at 1 against an
  islandwalk board. It fits every observed number, but no per-world walk result was printed.

## Item 2: completeness rounds re-finding one plan (FIXED, MTG_NCK_CTT_REVEAL_FOLD ON, a sound identity fold)

Mechanism. S11__Cyclone__Merfolk__00 seq 62: candidates 3-21 are `Unpredictable Cyclone + Street Wraith` tagged `#ctt1` ..
`#ctt18`. The tag is `Plan::cast_trigger_target_choice`, the whole-turn RANK of a targeted cast trigger (Ulamog CH's "exile
two target permanents", Ulamog IG's "destroy target permanent"). TurnSolver's cast-trigger axis (AppendSubdecisionAxes,
"SEARCHED CAST-TRIGGER TARGETS", Cyclone phase 3) gives it to every plan whose CYCLE SEED can walk to such a card
(`CycleSeedCastTriggerTargets`: any library card of a shared type, no cap), one variant per rank. NcK.h `AppendPlanAxes` keyed
the rank (`#ctt<n>`), so each rank was its own candidate; the completeness round's exclusion (`nck::FilterScope(false, cand)`,
by key) removed only the ranks already scored, and every round's eight world searches returned the NEXT rank of the same plan
(no win, the top of FSLineWin's order). 20 rounds, 19 identical columns, `drm=147` death-rank cells for them; the r4 Cyclone
turn cost 420 s (455 s in the R1 replay, where all 22 rows and the 147 death lines are reproduced).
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
* Confirmed by the T2 root dump (build/scratch/s11fix-cyc/R2, int13j, `MTG_FS_ROOT_DUMP=2`): `land=Cascade Bluffs: Ponder`
  IS enumerated in every world, but only at the cheap `scan` stage (`win=-1`, `val=100`, 25 scan lines, no `tail` and no
  `bp-child` line at all). `Cascade Bluffs: Seething Song + Ponder + Brainsurge` declares `val=600` (it counts the casts its
  apply drops) against the honest plan's `val=100`, and it is the one that reaches the deep search (inferred: the admission
  order reads the declared value; I did not trace the admission code line by line). So the dropping plan takes the slot and gets the deep search (`bp-child win=16` mostly, a few
  `win=3`/`win=4`), and the honest subset is never searched. `MTG_DROPPED_LOSES_TIE` cannot help: it breaks a tie between
  two searched lines, and here the honest line was never one of them.
* The T2 vote in the same replay: `cands=4 rounds=0 dropped=1 pick=2`: cand 0 `{Bluffs + Curator cycle}` 5/8, cand 1
  `{Bluffs + Song + Ponder + Brainsurge}` 8/8 (dropped), cand 2 `{Bluffs}` 6/8 (PLAYED), cand 3 `<pass>`. No Ponder candidate.
  (The 8/8 are mostly imaginary wins from the Merfolk-lethal forecast gap owned by s11fix-lethal.)
* The vote's proposals are each world's top (`own k=1/2/6`: the Song plan; `own k=0/3/7`: the Curator cycle; `own k=4/5`:
  `{Bluffs}`). The completeness rounds exclude by key and find the NEXT plan of each world, again by the same admission;
  the no-win tops only fire on no-win worlds. No route adds `{Bluffs + Ponder}`.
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
Follow-up (not built): the root's admission order could read a dropping plan's HONEST value (declared value minus the
casts its apply drops), so the honest subset is admitted inside each world too. That is a budget-order change inside
TurnSolver, nothing refused at unlimited budget, but it touches every deck's root ordering, so it needs the normal play-change
validation; the vote-level twin above is the narrow fix.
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

## Repros for the combined build

All on the set11 cards (`build/scratch/duel/set11/cards.json`), one thread, `MTG_NCK_TRACE=1`, stop with
`duel.stop_after_round` in the manifest (scripts: build/scratch/s11fix-cyc/m1.json / run1.sh as the pattern).
| item | job | stop round | expected trace signature on the combined build |
|---|---|---|---|
| 2 | S11__Cyclone__Merfolk__00 | 4 | r4 seq-62 re-vote: ONE `Unpredictable Cyclone + Street Wraith` candidate (no `#ctt<n>` tags); `rounds=` well below 20; the r4 A turn's `cpu_ms` far below 420 s |
| 1b | S11__Cyclone__Merfolk__00 | 4 | same vote, if it still reaches a 1/8 vs 1/8 tie: `landtie=0` (the own-life cost component does not split Brainstorm from Cyclone + Wraith); with `MTG_NCK_OWN_LIFE_WALK=0` the same vote shows `landtie=1` and picks `{Brainstorm}` on the 2 life |
| 3 | S11__Cyclone__Merfolk__00 | 2 | r2 T2 (seq 23): `[nc-k]   honest twin of cand <c> {land=Cascade Bluffs + 0:Seething Song + 0:Ponder + 0:Brainsurge} (drops Seething Song,Brainsurge, world <w>): {land=Cascade Bluffs + 0:Ponder}`, `honest=1` on the summary, and a `cand <n> {land=Cascade Bluffs + 0:Ponder} wt:` row |
| 3 | S11__Merfolk__Cyclone__00 | 2 | r2 B T2 (seq 17): the same twin line and row for B |
| 1a | S11__Cyclone__Merfolk__00 | 4 | with job flags `{"MTG_NCK_ADAPT_K": true}`: the seq-62 vote escalates past K=8 (`[nc-k]   adapt ... k0=8 K=12|16 steps=1|2`; `K=` on the summary line) |

## USER questions (defaults taken; nothing blocks on them)

1. **Own-life key scope for the Cyclone walk (`MTG_NCK_OWN_LIFE_WALK`, default ON).** Under *"Any life you can save without
   costing something else"*, I treated the 2 life a Street Wraith cycle pays while a Cyclone replacement is live as the price
   of the walk, not saveable life, so the vote's own-life tie key (NCK_OWN_LIFE_TIE, s11fix-vote) does not count it. A blind
   Wraith cycle (no Cyclone live) still counts its life. Default taken: ON. Related to s11fix-vote's own-life scope question.
2. **Adopt `MTG_NCK_ADAPT_K` for duels?** Seq 62 is a 1-of-8 vs 1-of-8 tie between a ~15% line and a ~2% line; eight worlds
   cannot tell them apart, and the survival key cannot either (an extra turn does not advance the turn number). Your item 14
   ruling (*"we could only do that when we can't come to a reliable consensus"*) is exactly what the lever does (K 8 -> 12 ->
   16 while a rival is within one win of the leader). It is built and OFF. In the seq-62 replay with it ON the vote went to
   16 worlds, scored Cyclone + Wraith 3/16 against Brainstorm 1/16, cast the Cyclone, hit Emrakul then Ulamog CH, and left
   Merfolk at 1 (the game was a loss without it). Adopting it needs a held-out A/B on the small set (cost: more worlds, only
   on close votes; the seq-62 turn went 455 s -> 663 s before the item-2 fold). Default taken: stays OFF until you rule; I
   recommend the A/B.
3. **A "go off now" tie order for Cyclone (not built).** Your item 12 ruling: *"Wraith should be cycled on our turn if we have a
   decent chance of hitting Emrakul with Cyclone so the opponent doesn't get to go again."* A CycloneDuel order key could rank,
   among vote candidates tied on every key, a plan that casts a Cyclone (or has one out) and cycles a creature first, when
   Emrakul's share of the library's creatures is at least X. It only orders exact ties (sound at every budget), but X is yours.
   Default taken: not built. If you want it, what X (I would start at 20%)?
4. **Cycler conservation with no Cyclone in hand (item 4; not built).** Your 2026-10-28 ruling (*"No we do need a Cyclone"*) says
   the cycler rule applies only with a Cyclone. MC00 T1/T2 and MC01 T1 burned cyclers with no Cyclone in hand, but mostly
   because the worlds read imaginary wins (the Merfolk-lethal forecast gap, s11fix-lethal). Default taken: nothing built; re-read
   these seqs on the combined build after s11fix-lethal. If they persist, do you want a lossy prune (hold a free creature cycler
   while no Cyclone is in hand or known, until some turn / life threshold), default OFF with an A/B + DPE check?
5. **Fetch shuffle of a known junk top vs the own-life tie (item 5 ii).** MC01 seq 51: Crypt over Tarn on a life twin, though the
   Tarn crack would shuffle away a known Ulamog/Emrakul top before Brainstorm. Your own-life ruling's exception (*"if nothing
   else changes for the worse"*) covers it. A sound fix (the twin is not a twin when a fetch shuffles a known top before a draw
   in the same plan) is not cheap. Default taken: reported, not built. Is it worth the work now?
6. **End-step draw spells (item 5 iii).** CM01 seq 38 passed the end step with Brainsurge and 3 mana open; the window leaf does
   not price cards in hand, so a draw spell can only beat pass by noise. Your item 12 ruling says it *"really depends"*.
   Default taken: nothing built. Options: a hand-value term in the window leaf (evaluation change, A/B), or a provider order
   "cast a draw spell with otherwise idle mana at the opponent's end step" (an order, USER-owned).
