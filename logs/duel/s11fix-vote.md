# s11fix-vote: the NC-K vote's candidate set, idle-vs-play, survival vs a lone win, the early land drop

Branch `wip/s11fix-vote` off `origin/wip/ctl-int13j` (1488e2f33e, code d84df32520). Fix agent, review round 11
(logs/duel/set11-review/Cyclone-Stompy.md, EE-MBurn.md). No build, no replay was run (inference + syntax only):
every changed TU passes `g++ -fsyntax-only` (logs/duel/s11fix-vote-syntax.sh: AIEngine.cpp, TurnSolver.cpp,
EnchantedEveningDuel.cpp, CycloneDuel.cpp, StompyDuel.cpp, MerfolkDuel.cpp, MidrangeBurnDuel.cpp,
test/unit/test_s11fix_vote.cpp). The unit tests are written, not run.
Census scripts: build/scratch/s11fix-vote/nwtop.py (item 1) and votecensus.py (items 2/3), over set11 S11/S10r jobs.

## Flags (all heurarm slots, so one pooled batch can A/B them)

| flag | default | kind |
|---|---|---|
| MTG_NCK_NOWIN_TOPS | **ON** | completeness: adds candidates, removes none |
| MTG_NCK_IDLE_YIELDS | **ON** (USER-ruled "do nothing should usually lose out"; =0 control) | ORDER among equal-wins candidates |
| MTG_NCK_ADAPT_SUSPECT | OFF | adds worlds (CPU) |
| MTG_NCK_ALIVE_LAMBDA (+ MTG_NCK_ALIVE_LAMBDA_PM, 500) | OFF | USER design decision |
| MTG_DUEL_EARLY_LAND (+ MTG_DUEL_LAND_ALWAYS 2 / _IDEAL 3 generic) | OFF | lossy prune: needs A/B + d8 b0 + USER |

## Item 1: the candidate-set gap (FIXED, MTG_NCK_NOWIN_TOPS ON)

Mechanism (AIEngine.cpp NC-K block): candidates = each world's own winning proposal (`own[k]`, `<none>` for a no-win
world) + `<pass>` + land-only twins. A no-win world's search returns no line, so it contributed nothing; and when only
ONE distinct winning proposal existed the vote did not run at all (`n_prop == 1` shortcut).
* S11__Cyclone__Stompy__00 seq 12: world 0 "won" T6 with `land=(defer)` (pass 4 = d1 rollout); worlds 1-7 no win, each
  with `land=Scalding Tarn ...` first. `NC-K: all 8 worlds proposed the same plan; PLAYED {<pass>}`.
* S11__MBurn__EE__01 seq 47: 7 no-win worlds' first option `Foothills + crack + Parallax Wave`; only world 4's
  Opalescence family was scored.

Fix: the full-line search offers each OUTERMOST pass root's first scored 'p' option to a thread-local capture
(NcK.h `RootTopCapture` / `RootTopScope` / `RootTopOffer`; TurnSolver.cpp FSLineWin + the FDTRACE 'p' site), armed only
around each world's own search in the vote (and world 0's). With >= 1 winning proposal, each no-win world's top (the
last pass's first option = FSLineWin's own order, which a no-win never displaces) joins the candidates (deduped) with its
land-only twin, its line the plan alone (LandTwinLine shape); the vote runs whenever one was added
(`vote_on = n_prop > 1 || lone || n_nwtop > 0`). Also in the adaptive-futures worlds. The super-majority shortcut
(OFF) is skipped when a no-win top was added.

Cost (set11 traces, nwtop.py): 202 decisions had both winning and no-win worlds. After dedupe the no-win tops add **at
most ONE new key per decision** (plus its land twin): 0 new in 108, 1 new in 94. Of the 68 real votes, 28 get +1
candidate (= +8 restricted searches, +8 for a twin; inside the existing pool, which the completeness rounds then use
less of, since they stop at `extra >= pool`). Of the 134 "all worlds proposed the same plan" shortcuts, 66 become votes
(+ pass + twins: ~3-4 candidates x 8 worlds, each a decision budget, bounded by the sound bound). **56 of those 66 are ONE
step**: S11__Merfolk__MBurn__00 seq 72 (Burn T5 main) re-ran the 8-world decision 56 times in a row, each
`PLAYED {<pass> dig}`. That loop is a separate executor/re-solve defect (not mine; flag to the exec owner), and this
fix would multiply its cost: it needs a look before int13k.
Which set11 seqs it should change: Cyclone__Stompy__00 seq 12 (a vote now runs; with item 3a the land twin should win if
it ties the pass on wins), MBurn__EE__01 seq 47 (the Wave line is scored; under wins-first Opalescence 1/8 still wins
unless Wave also wins a world, or item 2's lambda is on).

## Item 2: survival against a lone win (LEVER built, OFF; USER decision)

`MTG_NCK_ALIVE_LAMBDA`: first key = wins + lambda x alive (no-win worlds alive after the opponent's forecast turn, the DR
survival search), lambda = `MTG_NCK_ALIVE_LAMBDA_PM`/1000, default 0.5 (a candidate that dies in two more worlds loses one
world's win). Survival is measured only for candidates that could reach the leader (`AliveLambdaReach`), one decision
budget per no-win cell, charged to `extra`. Remaining order = Pick's.
Measured on set11 (votecensus.py): the traces do not carry per-cell alive data, so the exact flip count needs a replay
with MTG_NCK_TRACE. Upper bound: **17 of 139 votes** pick a candidate winning <= 2 worlds over a lower-wins rival; only
these can flip. On public facts: MBurn__EE__01 seq 47 (Opalescence 1/8 vs Wave, with item 1) looks RIGHT to flip if
Opalescence dies where Wave lives (the reviewer: ~2 life); Cyclone__Stompy__01 seq 23 (cycle the only Cyclone, 1/8) would
flip only if the cycle dies in 2+ more worlds than holding: plausible-right; MBurn__EE__00 seq 31 (Presence 1/8 vs
O-Ring) looks right if O-Ring keeps EE alive more; EE__MBurn__00 seq 27 (Presence 2/8 vs O-Ring 1/8) the USER prefers
Presence first: a flip there would be WRONG by the USER's "presence first"; Merfolk__EE__01 seq 21 (Forest + Sprawl 1/8
vs pass) a flip to pass would be wrong. So lambda needs care where 1-2 worlds win honestly.
Alternative considered: discount a win resting on ONE world found by a shallow (d1 rollout) pass. Seq 12's world-0 win
was exactly that. Not built: with item 1 + 3a seq 12 no longer needs it.
**Recommendation:** keep OFF; run the 17-vote replay with MTG_NCK_TRACE first, then an A/B at 0.5 on the small set.

## Item 3: T1 land skip (SEARCH FIX built ON; PRUNE built OFF)

Shape A = item 1. Shape B (S11__Cyclone__Stompy__01 seq 4): `land=Scalding Tarn` nw nw nw T4 T14 nw T9 nw vs `<pass>`
nw nw nw T7 T5 nw T8 nw: 3/8 each; Pick's key (2) summed win turn (20 vs 27 incl. no-win as 16) chose the pass. The
PROGRESS_TIE / land key (3b) ranks AFTER the summed win turn, so it never saw it.

(a) Search side, MTG_NCK_IDLE_YIELDS (ON, USER-ruled): after Pick, if the pick is `<pass>`, a play winning EXACTLY as
many worlds is played instead unless (i) a HOLD HINT holds (src/ai/duel/HoldHints.h, below), (ii) the play is useless or
worse (its exact-tie cost key is non-zero: dropped cast, life spent for nothing, net-negative cast, spare instant), or
(iii) the futures CONSISTENTLY favour the pass (`nck::IdleConsistent`: the pass better -- wins where the play does not,
or wins earlier, or both no-win and alive where the play is dead -- in >= 2 worlds and the play better in none). In MAIN 1
only LAND-ONLY plays qualify (a cast the pass defers is USER X-1's call; the vote cannot see combat relevance). Seq 4:
the land is better in world 3, so not consistent -> the Tarn is played. The land-drop-over-idle dominance argument: a
land-only play spends no mana, keeps every card that could be held and only adds options; the only real costs (a
landfall turn, a put-back) are hints. Census: on set11's 139 vote tables the pass was played 11 times; the yield fires in
**1** (exactly seq 4). With item 1 seq 12 becomes a vote where it can fire too.
Seeded hold hints (extensible; per-card facts via duel_card_roles.json / duelroles::Find):
`kInstantAnswer` (play spends mana while an uncast instant/flash counter/removal/burn/bounce/protection card is in hand),
`kSweeper` (adds a creature to a board with power x2 >= opp life vs a decklist with creature sweepers),
`kTrickWindow` (casts an instant-speed pump/protection or flash creature in main), `kVialWindow` (hard-casts a creature
our Aether Vial could put), `kLandfallBurn` (Searing Blaze with no landfall this turn while a land is in hand),
`kLandfallHold` (land-only play while Searing Blaze is in hand and this is the only land).
(b) Escalation, MTG_NCK_ADAPT_SUSPECT (OFF): a second trigger of the adaptive futures -- while the leader is the pass and
`IdleRival` finds an equal-wins play (no hint, no cost flag, no consistent evidence), add MTG_NCK_ADAPT_STEP worlds up to
the cap, same deterministic world indexing. Fire count on set11: the same condition as the yield before the main-1
land-only restriction; on the vote tables <= 11 votes (pass picked), so <= 11 x 4 worlds x (cands + own search) searches
over the whole set -- small. Anything outside the hint list goes here rather than being decided either way.
(c) The PRUNE, MTG_DUEL_EARLY_LAND (OFF), three thresholds per USER design (DuelBase.h `duelland`): with L = our lands on
the battlefield, no land played this turn and a land in hand: L < always -> the no-land plans (casts and the no-land idle
pass) are pruned; always <= L < ideal -> pruned unless the opponent's decklist holds a land-drop punisher
(`LandDropPunisher` hook per opposing card, default `DefaultPunisher`: Land Tax / Burgeoning / Archive Trap -> Unknown ->
search, nothing else); L >= ideal -> searched freely. "Play the land, do nothing more" stays; WHICH land stays searched.
Rides the existing NoLandPlanDominated / LandDropBeforeIdlePass hosts (EE's P1/P2 call it first). Exceptions encoded:
human play, the unpruned audit, the landfall hold. Considered, not encoded: a fetch held for landfall (played uncracked it
keeps landfall), Brainstorm/Ponder put-back fodder, Cyclone's LTP land counts (LTP puts a land on top; a drop now does not
change it). Small-set punishers: none (checked decklists: Land Tax / Burgeoning / Archive Trap appear only in Blood Sun,
Blue Lifegain, Maze's End, Mill; Spreading Seas and Price of Progress punish WHICH land, not playing one).
Proposed thresholds (USER question): Cyclone {3, 5} (Cyclone is 5 mana or 3 + Song, plus a cycle); EE {3, 4}; Stompy
{2, 3}; Merfolk {2, 3}; Midrange Burn {2, 4} (Fireblast wants two Mountains; Chandra 4).
Evidence to turn it ON: the A/B over the small set (both seats) shows no deck net worse; a d8 b0 check of every game whose
line changes, confirming no removed no-land line was the game's best; and a census (MTG_LANDDROP_TRACE) of how often it
fires per deck and turn.

Repros for the combined build (prune OFF, search fix ON): S11__Cyclone__Stompy__00 stop_after_round 1 (A's T1: expect a
land, `nwtop=1 yield=1` on the `[nc-k]` line), S11__Cyclone__Stompy__01 stop_after_round 1 (A's T1 seq 4: expect
`land=Scalding Tarn`, `yield=1`).

## Item 4: cycling the only Cyclone (CONFIRMED, not fixed here)

S11__Cyclone__Stompy__01 seq 23-25: cand 0 (Tarn crack + cycle Cyclone) wins world 5 only (T7, a d5 no-leaf pass);
`<pass>` and `land=Scalding Tarn` nw in all 8. Wins-first -> the cycle. Same "one world decides" mechanism as items 1/2.
Item 1 adds nothing here: every no-win world's FIRST option is the same Tarn + cycle plan (cycling has static value 1, a
draw). Item 3a does not apply (the pick is not the pass). It would change under item 2's lambda only if the cycle dies in
2+ more worlds. The direct guard is prunes-cyc's MTG_CYCLONE_KEEP_LAST_CYCLONE (OFF in int13j).
4b, the Mountain fetch with two Mountains in hand: candidate 4 is `land=Scalding Tarn>Mountain + Cyclone`; no
`land=Mountain + ...` variant is ever a candidate: the vote's land variants are only the proposals' land-only twins. This
is the item 5 mechanism (below).

## Item 5: the own-life tie cannot act (DIAGNOSED in part; NOT fixed -- owed)

S11__MBurn__EE__00 seq 31: all 7 candidates are Foothills lines; world 7 (the one winning world) scored 97 root options
and its top 8 are all Foothills; the basic-Forest twin never became a candidate because the vote's candidates are
proposals (one per world) + land-only twins, and the LIFE twin tie (LifeTwin.h, MTG_LIFE_TWIN_TIE) only ranks EXACT ties
among candidates already present. Inside world 7's own search the life tie at the pass root fires only on an equal
in-horizon WIN against an incumbent that spent life; whether `land=Forest + Presence + Sprawl` was enumerated and scored
there is not visible in the top-8 trace (needs one MTG_FSW_TRACE replay). Seq 16: the fetch's 1 life is paid by the
end-of-turn crack rule outside the plan, so root_life_lost = 0 and no twin logic can see it.
Proposed fix (not built): a LIFE-SWAP TWIN for the vote's PICK -- same actions with the fetch / paid land replaced by each
other distinct untapped-producing land in hand (dropping that fetch's crack activation), scored on every world; LifeTwin's
TwinWasteBits then prefers it on an exact tie. Bounded: <= (distinct hand lands - 1) x K searches, only when the pick
pays life for its land (or plays a fetch the EOT rule will crack: price the EOT crack as 1 life in root_life_lost when
the plan leaves a fetch uncracked and no landfall/hold reason applies). Covers item 4b too.

## USER questions (defaults taken)

1. MTG_NCK_ALIVE_LAMBDA (item 2): adopt wins + lambda x alive, and at what lambda? Upper bound 17/139 set11 votes could
   change; 2 of the visible ones would flip WRONG (EE__MBurn__00 seq 27 Presence-first, Merfolk__EE__01 seq 21).
   Default: OFF; recommend a traced replay of the 17 then a small-set A/B at 0.5.
2. Early land-drop thresholds (item 3b): Cyclone {3,5}, EE {3,4}, Stompy {2,3}, Merfolk {2,3}, Midrange Burn {2,4}?
   Default: those values, prune OFF until its A/B + d8 b0.
3. MTG_NCK_IDLE_YIELDS is ON in this branch on the USER's "do nothing should usually lose out"; it is restricted to
   land-only plays in main 1 (USER X-1). Default: ON; say if it should wait for its A/B.

## Successor (s11fix-vote2): items 5 + 4b (land-swap twin, end-of-turn crack price) and the re-solve loop

Same branch, on top of 1e60b329ef. Inference + `g++ -fsyntax-only` only (logs/duel/s11fix-vote-syntax.sh: AIEngine.cpp,
TurnSolver.cpp, test/unit/test_s11fix_vote.cpp); ONE trace replay through the lane (item A, below). Nothing built or unit-run.

### Flags added (all default ON; each is a completeness addition, a sound fold, an ORDER among exact ties or a lockstep fix)

| flag | default | kind |
|---|---|---|
| MTG_EXEC_SECTION_AFTER_MERGE | **ON** (=0 restores the pre-merge snapshot) | executor lockstep fix (B) |
| MTG_BP_RESOLVE_NOPROG_FOLD | **ON** | sound fold: a no-progress breakpoint re-search is a repeat (B) |
| MTG_LIFE_EOT_CRACK_PRICE | **ON** | ORDER: a played fetch the EOT rule cracks owes its life (A) |
| MTG_NCK_LAND_SWAP (+ MTG_NCK_LAND_SWAP_CAP, 2) | **ON** | completeness: candidates added, none removed (A) |
| MTG_NCK_OWN_LIFE_TIE | **ON** where DuelBase::OwnLifeTieBreak holds (USER-ruled MTG_DUEL_LIFE_TIE) | ORDER among exact ties (A) |

### Item B: the re-solve loop (FIXED: a lockstep defect in the executor's section window)

Mechanism. S11__Merfolk__MBurn__00 r5, Burn's T5 (seq 69-72): Light Up the Stage exiled Rift Bolt + Mountain ("may play",
staged). batch.err holds 58 `[nc-k] seed=11510081 T5 pre=1` lines: main 1 ran the 8-world decision 58 times (LUtS, the
post-reveal re-search `land=Mountain dig`, then 56 x `<pass> dig`), and main 2 ran its fallback search 58 times
(`[search] B T5 main2 ... chose <pass>`). 57 re-entries = GameEngine::MainPhase's breakpoint bound `library + hand + 8`
(48 + 1 + 8) taken after the first pass: AIEngine::BpReSolveRequested was set on EVERY pass, by a plan that did nothing.
Chain: AIEngine::TakeTurn takes the section-window hand snapshot (`exec_hand_at_section`, MTG_BP_HAND_ENTRY) BEFORE
`MergeStagedIntoHand` appends the staged cards. Every pass's search bumps the thread-local `g_hand_entry_seq` (rollouts draw
on copies; the counter is only a pre-filter by design, core/HandEntry.h), so the section test reached
`SectionHandGainedACard(snapshot, state)`, which found the staged Rift Bolt missing from the snapshot -> "the hand gained a
card" -> `section_fallback` -> `resolve_draw_breakpoint(0)` -> on a blind duel side's real turn the phase re-search
(`m_bp_resolve`, s10fix-exec). The next pass merged the staged card again: same thing, until the bound. The rollout twin
(ApplyPlanDirect) keeps staged cards in hand throughout (MergeStagedToHandEnd), so its `hand_at_section` holds them and it
never arms there. The dig in `<pass> dig` was never realised either: a pending re-search skips the end-of-main dig gate.
Census over every set11 trace (steps with >= 5 re-runs of a decision): **4 games, all Midrange Burn holding a staged card**:
S11__Merfolk__MBurn__00 seq 72 (56 votes + 58 main-2 searches; staged Rift Bolt), S11__Cyclone__MBurn__01 seq 49 (61 full
votes of 9 candidates; staged Lightning Bolt; SLOW-GAME 5,861 s), S11__EE__MBurn__01 seq 37 (59; staged Grim Lavamancer),
S11__MBurn__EE__01 seq 55 (54; staged Fiery Islet). Outside the duel the same defect cost an inline re-solve per pass that
the scored line never had.
Fix (AIEngine.cpp, right after MergeStagedIntoHand): the section snapshot is re-taken on the merged hand
(MTG_EXEC_SECTION_AFTER_MERGE, ON). Backstop (MTG_BP_RESOLVE_NOPROG_FOLD, ON): `exec_pass_stamp0 =
execdrop::ProgressStamp(state)` at the same point; resolve_draw_breakpoint's phase re-search branch does not request the
re-search when the stamp is unchanged (nothing cast, played, tapped, moved, no life change, no hand-size change since the
pass began): the re-search would root the same search on the same position, a proven repeat. Every legitimate arming
follows a resolved cast, an activation, a land or a hand entry, each of which moves the stamp. Prints
`[exec-bp-noprog] seed= T pre= job=` when it fires (it should not, after the fix; a line means another spurious arming).
Play change: yes (goldfish decks that stage cards lose a spurious inline re-solve per pass; duel staged turns lose the loop).
Repro for the combined build: S11__Merfolk__MBurn__00 stop_after_round 5: expect `grep -c "[nc-k] seed=11510081 T5"` = 2
(LUtS, then the post-reveal `land=Mountain`), ONE main-2 search at T5, no `[exec-bp-noprog]`; same check on
S11__Cyclone__MBurn__01 r4 (`seed=11510092 T4` lines: a handful, not 62), S11__EE__MBurn__01 r3, S11__MBurn__EE__01 r5.

### Items 5 + 4b: the end-of-turn crack's life and the land-swap twin (BUILT, all ON)

Three parts, each an ORDER among exact ties or an addition of candidates; no plan is removed anywhere.
1. **The owed life** (TurnSolver.cpp `EotCrackLifeOwed`, MTG_LIFE_EOT_CRACK_PRICE ON). At FSLineWin's pass root, after each
   root plan's apply: every untapped life-paying land-search land of ours that the plan put onto the battlefield (not on
   the root's battlefield) and that the duel's end-of-turn rule will crack (`DuelEotFetchHold == 0`: no landfall payoff,
   life affordable, no known top worth holding) owes its `land_search_activation_life_cost`. Kept in a NEW field
   `SearchLine::root_life_owed` (p_life_owed at the root), so it reaches only (a) the root's life-twin tie
   (`best_twin.life_lost` = paid + owed; its HOLD now also holds an in-horizon win that plays an uncracked fetch while
   cheaper twins are tried) and (b) the vote's TwinWasteBits and own-life key. Deliberately NOT root_life_lost: that feeds
   nck::WastedLife and, through the cost key, the idle yield's "useless or worse" exclusion, and a played-and-held fetch
   is not life for nothing (it buys a land): pricing it there would have undone item 3a's seq 4 yield (`land=Scalding Tarn`
   vs the pass). Goldfish providers answer -1: nothing priced. Seq 16's mechanism (the crack paid outside the plan) is this.
2. **The land-swap twin** (AIEngine NC-K, after the completeness / fidelity rounds, before the deciding-cell re-score;
   MTG_NCK_LAND_SWAP ON, MTG_NCK_LAND_SWAP_CAP 2; helpers nck::LandSwapGroup / LandSwapOrder in NcK.h, unit-tested).
   Leaders = every fully scored candidate tied with the best aggregate on worlds won + summed win turn. For a leader whose
   land drop is a fetch or whose root cost (paid + owed) is > 0, the root enumeration of its world's view
   (TurnSolver::EnumerateMainPlans, the blind view: own hand only) supplies every plan with the SAME plays
   (lifetwin::SpellsKey) on another land group (land, fetch target, face / entry mode, crack count + pins); one per group,
   basics first, then other lands, then fetches; a fetch whose life >= the leader's is not offered. Each joins the candidates
   (its line LandTwinLine-shaped until a world scores it) and is scored on every world by `score()` like any candidate
   (the sound bound can drop it). 4b: `land=Scalding Tarn>Mountain + Cyclone` gets `land=Mountain + Cyclone`.
3. **The own-life tie in the vote** (MTG_NCK_OWN_LIFE_TIE ON, read only where DuelBase::OwnLifeTieBreak holds = a duel side
   facing a life-pressure opponent with the USER-ruled MTG_DUEL_LIFE_TIE on). Last in the cost key, before the candidate
   order: among candidates exactly tied on every key, less life (paid + owed) first; an unmeasured line reads its land's
   fetch life. Needed because the life twin flags only a candidate whose OWN cheaper twin is present: at seq 31 five
   Foothills candidates tie exactly (cands 0, 3-6: Presence or O-Ring lines, T7 on world 7 only), and a Forest twin of
   candidate 0 alone would still lose the candidate-order tie to candidate 3. The idle yield reads the cost key WITHOUT
   this component (`cost_nolife`), so item 3a is unchanged.
Expected at seq 31 (to confirm in the combined build): `[nc-k] ... swap=1` or 2, a candidate `land=Forest + 0:Enchantress's
Presence + 0:Utopia Sprawl(x1)@... ` scored on all 8 worlds; if it reads T7 on world 7 like candidate 0 (and nw elsewhere),
it is PLAYED (own-life key 0 vs 1). If world 7 reads it worse than T7, candidate 0 stays: the honest outcome (the fetch's
thinning or the Forest's colour would then be what the search measured).
Cost: at most 2 extra candidates x K restricted searches per vote, only when a leader pays life for its land; nothing in a
decision without a fetch / paid land.

### The FSW trace replay of seq 31 (QUEUED, not read)

Launched through the lane at ~22:41 UTC (box_lane pid 1059471, script build/scratch/s11fix-vote2/runA.sh, manifest mA.json =
S11__MBurn__EE__00 with stop_after_round 3, int13j binary, MTG_FSW_TRACE=1 MTG_FSW_TURN=3). At 23:08 UTC it was still waiting
for a lane slot (all four held: duel-memspike 8 h+, duel-cfcost 2 slots, s11fix-lethal m2 then its m3 queued ahead), so it
was not read before this record was written. When `build/scratch/s11fix-vote2/A/DONE` exists, read world 7 of seq 31 in
`A/err.txt`: `grep -n "^\[fsw\] .*T3 d" A/err.txt | grep "land=Forest;Enchantress's Presence,Utopia Sprawl"` (the line's
`tail=` is that plan's win turn; also `[fsw-skip]` lines with the same p= for a declined variant). Present with tail=7
in world 7 -> the base menu has it and the fixes above should play it; present with tail > 7 -> the search measured the
Foothills line better (thinning / colour): no defect; ABSENT from every world's T3 lines -> a menu completeness defect (the
swap would then find nothing either: `swap=0` on seq 31's `[nc-k]` line), to be fixed in EnumeratePlansWithLand.
The combined build answers the same question directly: with MTG_NCK_TRACE=1, seq 31's `[nc-k]   land swap of cand 0 {...}
(life 1, world 7): {land=Forest + ...}` line means the menu has the plan; its `score c=<n> k=7 ... win=` line is world 7's
value.

### USER questions (successor; defaults taken)

4. MTG_NCK_OWN_LIFE_TIE (ON): the vote now applies the USER-ruled own-life tie (MTG_DUEL_LIFE_TIE, "Any life you can save
   without costing something else...") as the LAST exact-tie key, behind every measured key, only vs a life-pressure
   opponent. It ranks life among candidates whose plays DIFFER too (Presence + Sprawl on a Forest over O-Ring + Sprawl on a
   cracked fetch at seq 31), exactly as SolveWithLookahead's root already does under that ruling. Default: ON (the same
   ruling at one more site); say if the vote should rank only true twins (then the swap needs a twin per tied leader:
   raise MTG_NCK_LAND_SWAP_CAP).

### Trace replay result (s11fix-vote2, 2027-01-01 00:06 UTC)

`build/scratch/s11fix-vote2/A/err.txt` (int13j binary, MTG_FSW_TRACE=1 MTG_FSW_TURN=3, S11__MBurn__EE__00
stop_after_round 3) reproduced the original vote exactly (`[nc-k] seed=11500031 T3 ... cands=7 ... pick=0
changed=1`, line 251712).

- **`land=Forest;Enchantress's Presence,Utopia Sprawl` IS in the menu** (~500 `[fsw]` T3 lines at d1-d5 across
  the worlds). No menu completeness defect; nothing to fix in EnumeratePlansWithLand.
- In the one world that finds a win (T7), `land=Forest;Enchantress's Presence,Utopia Sprawl@41,Wild Growth@41`
  reads **tail=7**, the same as the best Foothills lines of that world (line 196274). In every other world all
  four shapes (Forest/Foothills x O-Ring/Presence, + Sprawl) read tail=16 (no win).
- So a Forest twin ties the Foothills leaders on survival/win turn, and the EOT-crack price plus the vote's
  own-life tie (items 5+4b above) are what make it rank first. Caveat: the Forest twin of the PICKED
  candidate (O-Ring + Sprawl) read tail=16 in that world, but only after best=7 was already set, so that
  reading can be a bound cut rather than a real "no win". The combined build's `MTG_NCK_TRACE` land-swap
  line gives the exact scored value.
