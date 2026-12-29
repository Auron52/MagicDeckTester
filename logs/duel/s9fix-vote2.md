# s9fix-vote2: the NC-K vote / pass root / fallback (set9 review items)

Agent s9fix-vote2, 2026-12-29. Branch `wip/s9fix-vote2` off `origin/wip/ctl-int13` e5f3cc098 (int13d2). Inference
first: no build, no unit-test run. All changed translation units (TurnSolver.cpp, AIEngine.cpp, test_s9fix_vote2.cpp; NcK.h through both) pass `g++ -fsyntax-only` (RC=0) with the ctl-int11 flags
(`logs/duel/s9fix-vote2-syntax.sh <files>`). Replays on the frozen set9 binary through the small-job lane (listed per
item). `nck::RootKey`'s key axes are untouched (the slow-merfolk agent owns the vote-key cost regression).

| item | verdict | change | kind / default |
|---|---|---|---|
| 1 EE "no-win fallback played a line no world proposed" | NOT an in-window greedy pick; every line was dead to the visible board, the fallback is SolveWithLookahead's no-committed-pass tie order | none (see the mechanism; one open design point) | - |
| 2 idle pass at -1 at the full-line root | the -1 sentinel survived at three hosts (FSLineWin pre-combat, FSLineTail main 2, NcRootPlans); but it did NOT decide the cited plays: those were SolveWithLookahead exact ties where the pass is already 0 | pass valued 0 at the three hosts (s8fix-burn 1b completed) | play change (order among exact ties), no flag |
| 3 unpayable Seething Song plans winning | uncovered case found: a dropping (or life-spending) incumbent that reaches an IN-HORIZON win ends the FSLineWin root at once, so the dropped-cast / life-twin tie never runs | the held tie end (`MTG_FS_HELD_TIE_END`) | play change (order among equal win turns), DEFAULT ON |
| 4 land drop lost on a summed-win-turn tie | key (2) of the vote is win-turn optimisation between equal win counts; a land-drop "fold" is NOT sound | none | USER question |
| 5 land-only scored with per-world main 2 | strategy fusion: the deferral candidate borrows each world's own main 2 | none (design below) | proposal |
| 6 second Worldly Tutor for the card already on top | exact tie, candidate order; the cost key priced life spent for nothing but not a card | spare-instant bit in the vote's cost key (`MTG_NCK_SPARE_INSTANT_TIE`) | play change (order among exact ties), DEFAULT ON |

---

## Item 1. S9__EE__Merfolk__00 seq 38 (and S9__EE__Merfolk__01 seq 39): the no-win fallback

**What ran.** `[nc-k] seed=10400011 T3 pre=1 K=8 agree0=8 proposed=0 cands=0`: no world's full-line search found a win,
so every world's line is `<none>` (empty phases, `nck::RootKey` -> "<none>"), there is nothing to vote on, and the
decision falls to the K = 1 fallback: `SolveWithLookahead` on sample 0 (AIEngine.cpp, the `FALLBACK lookahead` branch;
`MTG_DUEL_WINPROB` / `MTG_NCK_MAIN2` are OFF, so it is the one-sample call). Its record is the `[search] A T3 main1 d5:
no pass committed (a forced or single line)` line (DuelRunner prints that text for `sub_depth < 0`, i.e. no pass of
the iterative deepening committed a candidate).

**Why no pass committed.** In SolveWithLookahead's candidate loop a candidate whose first notional opponent turn kills
us (`SimulateEndAndStartNextTurn` returns false) leaves the ranking (`++candidates_done; continue;`). EE was at 9 with
no creature and no instant-speed answer, facing Kumena's Speaker 4/3, Merfolk Mistbinder 3/3 and Lord of Atlantis 3/3
(10 power, two lords). EE had THREE lands after the fetch (Forest, Plains, the fetched land; Sterling Grove is not a
land). Neither line puts a Wave on the battlefield before that attack: the worlds' line (Grove, then sacrifice Grove for
Parallax Wave) puts the Wave on TOP of the library (drawn next turn), and Idyllic Tutor -> Wave leaves no mana to cast
it. So every one of the 316 SolveWithLookahead candidates (122 full-line root options) died on Merfolk's turn 4, no pass committed, and `best_plan` stayed
`candidates.front()` (the s8fix-cyc site-2 rule then probes front() for a dropped cast / own death this turn; front()
was clean). The real game agrees: Merfolk attacked for 16 and EE died at -8.

**Verdict.** Not a greedy pick of an unscored option: every candidate was applied and its next notional turn played,
and all scored identically ("dead on the opponent's next turn"). front() is the exact-tie order (the enumeration's
declared value), the same last key the pass loop uses. The review's "decided the game" does not hold: no line survives
the visible board. The record shows Grove lines first only because the worlds' FSLineWin lists are sorted in their own
move order; the Idyllic Tutor line is among the "... 114 more" (the review's "Idyllic occurs 0 times" counted the
printed 8 rows only). Game 9 seq 39 is the same shape (the review itself: "no line survives: 12 damage against 8, no
WW").

**Replay** (1 of 3, the only one spent): `build/scratch/s9fix-vote2/r1/`. CONFIRMED on the set9 binary (`MTG_TRACE_SOLVE=1 MTG_TRACE_SOLVE_TURN=3 MTG_FD_TRACE=1 MTG_NCK_TRACE=1 MTG_DUEL_STOP_AFTER_ROUND=3`, 1 thread, 2017 s wall). The replay reproduces seq 37-41 byte for byte (Foothills, crack, Idyllic Tutor paid {2}{W} -> Enchanted Evening to hand). Trace: all 8 worlds `win=16 {<none>}`, `proposed=0 cands=0`, `[fd] T3 pre=1 FALLBACK lookahead`, then `[trace] T3 top-level depth=5 sub_depth=0..4 main1 candidates=316` with NO `-> T3 COMMITTED` line for any of the five passes (every earlier turn's lookahead prints one), i.e. every candidate died on the first notional turn and `best_plan = candidates.front()`.

**Open design point (not a USER question yet; recorded for the duel design).** When every candidate dies on the first
notional turn, the K-sample information is not used at all (the fallback is sample 0 alone) and the tie among
equally-dead lines falls to declared value. A survival-probability order there (the K samples' forecasts differ, so a
line may die in some worlds and not others) is exactly what `MTG_DUEL_WINPROB` (OFF, the USER's lever) computes for
the fallback; no new lever is proposed here.

## Item 2. The idle pass's -1 at the other hosts

**Mechanism.** `Plan::value` defaults to -1 ("nothing castable"). s8fix-burn 1b set the appended pass to 0 in
`AppendSwlIdlePass` (SolveWithLookahead) only. Three other hosts still appended `Plan{}` beside real plans:
- FSLineWin's pre-combat node (`IdlePassOwed` -> `pre.push_back(idle)`): the full-line root's `land=(defer):` row at
  `v=-1` in every set9 record. FSLineWin ranks by win turn (the first plan to reach a win turn keeps it), so value
  matters there only as ORDER: at -1 the pass was outside `IdleBeforeNegativeWinner`'s cast-nothing set
  (`value >= 0`), so on a lethal-board turn a plan valued below zero on purpose (an own-side burn pin, an own Wave
  exile) was still committed before "do nothing more" -- the very case that function exists for.
- FSLineTail's main 2 (`post.push_back(Plan{})`): `MoveOrderPlans` sorts the list by value and the loop keeps the
  first plan to reach a win turn, so the pass sorted behind every -1 plan and lost those ties.
- `NcRootPlans` (the reshuffle-average NC chooser), both mains.

**Fix.** Each appended pass is valued 0 when it is appended beside other plans (the lone pass keeps `Plan{}`, as
1b did). ORDER only: the pass and its clones stay scored, a plan valued >= 0 keeps every tie it had (the pass is last
and comparisons are strict), and only plans valued below 0 now rank behind the pass.

**But this does not move the cited plays**, and the review's reading of them was off by one site:
- S9__MBurn__Cyclone__00 seq 38 (cycling the only Unpredictable Cyclone): the decision is the `[search] B T3 main1 d6:
  pass 1, 2 scored; chose no cast (no win)` record: SolveWithLookahead, where the pass is already 0. Its two rows:
  `no win leaf=... v=0 (no cast) <= chosen` (the cycle; PlanDesc lists casts only) and `no win leaf=... v=0 <pass>`.
  An exact tie on every key (same leaf), so list order decides and the pass is appended last.
- The Street Wraith redraws (R13__MBurn__Cyclone__00 seq 59, R13__MBurn__Cyclone__02 seq 86): same shape (`v=0`
  against the 0-valued pass in SolveWithLookahead). The 2 life is what separates them, and that key is
  `MTG_DUEL_LIFE_TIE` (OFF, USER-owned; s8fix-cyc item 4's reading stands).
- s8fix-cyc item 4: same answer -- not covered by the -1 fix; it is the own-life tie (USER lever) and the no-win plateau
  (`MTG_DUEL_WINPROB`, USER lever).

**Kind.** Play change (order among exact ties), no flag, consistent with 1b. Goldfish can move wherever a plan valued
below 0 meets the pass at these hosts (PoP into zero nonbasics, own-side Searing Blaze pins, EE's own-Wave exile).

**Unit test:** `test_s9fix_vote2.cpp` "item 2": NcRootPlans' pass is 0 beside a castable Bolt in both mains, -1 alone.
**Repro:** a set9 game where FSLineWin's root holds a value-negative kill plan; none of the cited seqs changes. Check that
the full-line records now print the root `land=(defer):` row at `v=0`.

## Item 3. Unpayable Seething Song plans still proposed and winning (s8fix-cyc item 3, new form)

**The uncovered case.** s8fix-cyc added three rules: the honest dedup representative and the site-2 drop rule
(SolveWithLookahead), and `MTG_FS_DROPPED_LOSES_TIE` at the FSLineWin pass root (a clean plan is searched with the
inclusive cut while a dropping incumbent holds the root, and takes an equal win turn). But FSLineWin ENDS a node at the
first in-horizon win (`FsHorizonExitOn() && tail.win_turn <= state.turn_number + depth - 1` -> store and return; under
iterative deepening that win is the global minimum, so only a tie can follow). When the plan that got there first had
dropped a cast, no clean plan was ever tried. The life twin (`MTG_LIFE_TWIN_TIE`) has the same hole: its own comment says
"an early end (a this-turn kill, an in-horizon verified win) still returns at once as before". Only the progress tie
(`MTG_DUEL_PROGRESS_TIE`) held the end, and it skipped every later plan that did not lower the opponent's life, clean
ones included.

**S9__Cyclone__Merfolk__00 r4, seq 55-58.** After Brainstorm + Ponder (paid by Island and the Spreading-Seas'd
Mountain), Cyclone had Xander's Lounge untapped, Scalding Tarn to play, and a KNOWN Ulamog CH / Emrakul top. Every
world's breakpoint re-solve (d2 pass, win T5 in-horizon) returned `land=Scalding Tarn: Scalding Tarn(x1) + Seething Song
+ Curator of Mysteries` (Song {2}{R} and the Curator cast are unpayable from Lounge + the fetched land): its measured
line is "crack the Tarn", a 1-life twin of "play the Tarn" that also shuffles the known top. Declared value (100-101)
sorts it first; it reached T5 first and ended the node; `agree0=8`, no vote. The executor then cracked the Tarn for the
Song, `[exec-drop]` re-solved twice, and the post-drop SolveWithLookahead (`[search] ... pass 0, 65 scored; chose
spells[Seething Song] (win T5)`) still read T5 for it. Seq 58's realised line was Tarn, crack it (seq 59, 7 -> 6 life), cycle Curator off the Lounge (seq 60), then the Song dropped: its measured line is that honest subset, so the T5 it reads is not over-valued. Why SolveWithLookahead's `MTG_DROPPED_LOSES_TIE` (the LAST key of its chain) did not hand the tie to `(no cast) win T5 v=0` is NOT confirmed: the likely reason is a key ranked ahead of it, the graded leaf tie-break (`tb_live && leaf_tb != pass_best_tb`; the Curator cycle draws a card, so the two leaves can grade differently), which is a measurement, not a defect. No replay was spent on it (round 4 of that game is ~1 h of single-thread replay and the lane was full); the parent's repro below shows it.

**Fix: the held tie end** (TurnSolver.cpp FSLineWinBody; `MTG_FS_HELD_TIE_END`, DEFAULT ON, `=0` the old early end).
At the pass root, an in-horizon win whose incumbent dropped a declared cast (`MTG_FS_DROPPED_LOSES_TIE`) or spent our
life (`MTG_LIFE_TWIN_TIE`) is HELD while the later plans are tried, in the plain loop and in a breakpoint node's children.
A later plan that can take the dropped-cast or life-twin tie is searched with the inclusive cut (as those rules already
do) and, on an equal win turn, takes the incumbent; it then ends the node as before, or is held again when it too owes a
tie (a clean plan that still spent life). A plan that can take neither tie is skipped: nothing beats an in-horizon win,
and an equal one keeps the incumbent. A held progress end is armed beside it, so the progress tie's plans stay owed.
With no such tie the held incumbent ends the node exactly as before (store and return, or the COMPLETE-NODES deferral).
A this-turn kill still returns at once.

**Kind.** Play change: ORDER among equal win turns at the pass root (nothing removed, no line made unfindable; a
strictly better line cannot exist at an in-horizon end). Default ON as a completion of two default-ON rules. Cost: the
later plans owed a tie are searched (inclusive cut) instead of being skipped by the early return; plans owed nothing are
skipped right after their apply. Goldfish can move wherever a dropping plan reaches an in-horizon win first (the ritual
decks: Dragonstorm, Hinata), so expect smoke/regression GT movement there.

**What it does NOT do.**
- It cannot choose between two CLEAN equal lines, e.g. "crack the Tarn" (1 life) vs a free Curator cycle; the life twin
  only pairs the same plays. In this game the next clean T5 plan in move order wins the tie; if that is the Tarn crack,
  the life twin then hands it to "play the Tarn" (0 life, same plays). That is the hoped-for r4 line (play Tarn, do not
  crack, stop).
- **Shuffling away a KNOWN top is priced only through the K samples.** `Library::ShuffleKnownIntoUnseen` (the blind
  copy's shuffle) re-inserts the known cards at random, so a world whose walk then misses scores the miss. In this deck
  most creatures are Eldrazi, so all 8 worlds still read T5 after the crack: an exact tie the samples cannot separate.
  A key that prefers keeping known cards on an exact tie is a judgement (it would also hold a Brainstorm put-back the
  player WANTS shuffled away), so it is not added; the held tie end plus the life twin cover this game's instance.
- The vote shape (R13__Cyclone__MBurn__01 seq 21, Cyclone-Stompy G1 r3 / G3 r1-r2): a dropping candidate WINS the vote
  outright on a lucky world. Its measured line is its honest subset's, so it is not over-valued; the harm is that the
  executor then attempts the unpayable cast. The executor's drop re-solve already handles the attempt; the residual is
  the partial step it takes first (a fetch crack or a paid shock to pay the doomed cast). A vote-level "play the honest
  twin of a dropping winner" would need the dropped cast names on the SearchLine (`g_enum_drop_names` exists for a
  labelling caller); recorded here as the next step, not implemented (it touches the executor and the commit path).
- Stompy's Sol Ring analogue (Forest + Sol Ring + Elvish Mystic; Archdruid + Sol Ring): the same subset-optimism family
  (a rock's colourless mana credited for coloured costs). Neither was played; the held tie end applies to it as well.

**Unit test:** none for the held end (it needs a full FSLineWin pass; no seam exists for one without a build). The
parent's build must confirm it with the repro.
**Repro:** S9__Cyclone__Merfolk__00 (A = Cyclone, seed 10410071, gi 9870; set9 manifest), r4 A main
1: after Ponder, no world's proposal declares Seething Song; no `[exec-drop] ... T4` line; the Tarn is not cracked
(or, if a clean crack line wins, it is a searched choice, not a payment for the Song). `MTG_FS_HELD_TIE_END=0`
restores set9 there.

## Item 4. A free land drop lost on a summed-win-turn tie (R13__MBurn__Cyclone__01 seq 14; R13__Merfolk__Stompy__01 seq 16)

**Mechanism.** `nck::Pick`: (1) samples won, (2) the SUM of win turns (no win = max_turns + 1), then the exact-tie keys:
(3a) death turn, (3b) the land key (`LandTieKey`: develop first), (3c) cost, (3d) candidate order. R13__MBurn__Cyclone__01
seq 14: `{<pass>}` `nw nw nw T5 nw nw T5 T4` against `{Scalding Tarn}` `nw nw nw T6 nw nw T5 T5`, both 3/8; the sum
(14 vs 16 over the three won worlds) decided before the land key could. Worlds 3 and 7 differ by one turn, i.e. rollout
detail after the Tarn removes one land from the sampled library. Main 2 cannot replay the held land
(`HeldLandBarredFromMain2`, whose premise -- main 1 searched the land against holding it -- does hold here).

**Is "a land drop dominates no land drop" a sound fold?** No, not in general: an uncracked fetch in play is a
NONBASIC for Price of Progress (Burn's own card, in this very pairing); a land in hand can be put back by Brainstorm;
landfall (Searing Blaze, Steppe Lynx) and discard outlets want the land later. A fetch played and left uncracked loses
little in most decks, but the exceptions are real, so this is not an identity/dominance fold and must not default on.

**What would fix it** is the objective, which is the USER's: key (2) compares win TURNS between candidates with equal
win COUNTS. Under the 12-26 ruling (win probability, not win turn) that key is a tie-break, and here it read rollout
noise. See the USER question at the end. No code.

## Item 5. Land-only scored with each world's own main 2 (S9__MBurn__Stompy__02 seq 36-39; S9__MBurn__Merfolk__02 seq 100-103)

**Mechanism (strategy fusion).** A candidate's value on world k is FSLineWin with the ROOT (main 1) restricted to it;
everything after the root -- combat, then main 2 (FSLineTail) -- is searched freely on that world. The land-only twin
(`nck::LandOnlyTwin`, s7fix-ce item 1, ON) and `<pass>` defer every cast to main 2, so on each world they score that
world's BEST main 2: the per-world maximum over the committed lines. Seq 36: `{land=Mountain}` `T4 T5 T4 T4 T5 T5 T4 T5`
(sum 35) against the elf-kill `{Searing Blaze>Archdruid + Chain}` `T5 T5 T4 T4 T6 T5 T4 T4` (sum 36), both 8/8; land-only
won on key (2) by one turn. Main 2 then ran SolveWithLookahead on sample 0 alone and cast Chain + Bolt face +
Incinerator -- the line the vote had scored `T4 nw T4 nw T5 nw T4 nw`. The executor replays ONE main 2, not each
world's own; the land-only value is an upper bound no executed plan reaches.

**What is sound to do, and what is not.**
- Sound: score a deferral candidate by the main 2 that will actually be played. Shape: for each main-1 candidate c whose
  casts are legal in main 2, a DEFERRED TWIN D(c) = "c's land in main 1, c's casts pinned for main 2", scored on every
  world with main 2's root restricted to c's casts (a main-2 twin of `nck::FilterScope`, read by FSLineTail at the
  root turn's main 2 only). Then the land-only twin's honest value is the best of its deferred twins' AGGREGATES (not
  the per-world best), and a played D(c) commits its main 2 (blind mode would replay the pinned main-2 plan, re-solving
  only if a draw or a reveal intervened). That removes the fusion and gives X-1 (main 2 unless combat) its proper form.
  Cost: one restricted search per deferred twin per world. This is the fix I propose; it needs a build and an A/B.
- Not sound alone: `MTG_NCK_MAIN2` (OFF, its A/B is running) makes main 2 a K-sample vote, which fixes the "main 2 from
  one world" half (seq 39 would have played the 8/8 elf line in main 2, since Blaze still has landfall) but leaves the
  land-only twin's per-world optimism in main 1.
- Not implemented: a "land-only must not borrow per-world main 2" rule without the deferred twins would have to cap the
  twin's value by the committed candidates', which is a heuristic bound, not a measurement.

## Item 6. A second Worldly Tutor for the card the first just put on top (S9__Stompy__MBurn__01 seq 47-50; S9__MBurn__Stompy__01 seq 57-60)

**Mechanism.** The vote: cand 8 `{Elves + Natural Order #sft10 + Worldly Tutor + Worldly Tutor #tut2 #so}` and cand 11
`{... + Worldly Tutor #tut2 #so}` (one Tutor) read T6 on all 8 worlds; cands 0 and 5 (two Tutors) too. The exact-tie
keys: death turn (none: all win), land key (equal), cost key (dropped cast / life for nothing / negative cast): nothing
priced a card cast for nothing, so candidate order chose the two-Tutor plan.

**Fix** (NcK.h `SpareInstantBits` / `SpareInstantReducedKeys`; AIEngine.cpp in the vote's cost block;
`MTG_NCK_SPARE_INSTANT_TIE`, DEFAULT ON, `=0` off): a candidate whose root plan is ANOTHER candidate's plan plus one or
more INSTANT casts, with exactly the same value on every world, takes the cost key's last bit (the same bit the life twin
uses). The reduced keys are the candidate's root key with each non-empty subset of its instant casts removed (at most 4
instants), compared with the other candidates' keys on the same root view. Instants only: a held instant keeps every
option the cast had (later this turn, or on the opponent's turn, with more information); a sorcery-speed permanent cast
now develops the board, which a later window cannot replay. Seq 47: cand 8 takes the bit (cand 11 is its plan minus one
Tutor, identical cells), so cand 11 -- one Tutor -- is played.

**Kind.** Play change, ORDER among exact ties only (no removal; a difference on any world still decides first). Default
ON, as the sibling cost keys (`MTG_NCK_WASTED_LIFE_TIE`, `MTG_NCK_NEG_CAST_TIE`). Note the interaction with X-1 in main 1:
a burn instant aimed at the face that ties the same plan without it now loses that exact tie, so the cast waits for main
2 (or a window) -- X-1's direction.
**Unit test:** `test_s9fix_vote2.cpp` "item 6" (the bit on exact ties only, the reduced keys, no bit for a sorcery).
**Repro:** S9__Stompy__MBurn__01 (A = Stompy) r4 A main 1 (seq 47): one Worldly Tutor cast, the other kept.

---

## USER question (one)

**Vote key (2), the summed win turn between candidates with EQUAL win counts.** R13__MBurn__Cyclone__01 seq 14: Cyclone
held its only fetch on T1 because `{<pass>}` read `T5 T5 T4` and `{Scalding Tarn}` `T6 T5 T5` in the same 3 of 8 worlds
(likely decided the game: it lost the r3 Song + Cyclone line set8 won from). S9__MBurn__Stompy__02 seq 36 is the same
key (land-only 35 vs the 8/8 elf-kill line 36). Under your 12-26 ruling ("win probability, not win turn"), should key (2)
stay a full key, or rank only after the exact-tie keys (death turn, land drop, realised cost), or count only a
difference of at least one full turn in at least two worlds? Default taken: no change (key (2) as shipped). Any of the
three is a lever with an A/B; none is implemented.

## Files

- `src/ai/TurnSolver.cpp`: item 2 (FSLineWin pre-combat pass, FSLineTail main-2 pass, NcRootPlans' passes valued 0);
  item 3 (`MTG_FS_HELD_TIE_END`: `tie_pending`, `tie_owed_end`, the skip after the apply, both exit blocks, the held end
  after the loop).
- `src/ai/NcK.h`, `src/ai/AIEngine.cpp`: item 6.
- `test/unit/test_s9fix_vote2.cpp` (registered in CMakeLists.txt): items 2 and 6.
- `logs/duel/s9fix-vote2-syntax.sh`: the syntax check.
