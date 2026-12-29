# s8fix-cyc: Unpredictable Cyclone's set8 review items

Agent: s8fix-cyc, 2026-12-29. Branch `wip/s8fix-cyc` off `origin/wip/ctl-int12` f8d8f09d1 (the set8 binary).
Inference only: no build, no unit-test run. Every changed translation unit passed `g++ -fsyntax-only` with the ctl-int11
compile flags (`build/scratch/s8fix-cyc/syn.py`). Reviews: `logs/duel/set8-review/Cyclone-{MBurn,Stompy,Merfolk}.md`.

| item | verdict | change | kind / default |
|---|---|---|---|
| 1 cycles no search chose (dig loop) | mechanism confirmed in source | `AIEngine::UseSurplusLandAbilities` mirrors the rollout's in-window loop | play change (no-greedy correctness), no flag |
| 2 Ponder keep vs shuffle | mechanism found (replay): rollout wins past the 3-round forecast decide it | none (design fork) | open: needs a horizon decision that also binds the NC-K vote |
| 3 unpayable Seething Song plans | dedup kept the plan that drops; site 2 took front() | honest dedup representative; tie-prune exception; site-2 drop rule | play change; `MTG_DEDUP_CLEAN_REP` ON, the rest under `MTG_DROPPED_LOSES_TIE` (ON) |
| 4 cycling to redraw a put-back Eldrazi | plateau (theme 1) + USER-owned life tie | none | - |
| 5 end-step Brainstorm offered, pass chosen | window leaf prices hand quality at zero (Gap A) | none | deferred design (Gap A) |

---

## Item 2. Ponder shuffling away needed lands / the cycler

**Replay** (1 of 5 used): S8__MBurn__Cyclone__00, `MTG_BLIND_TRACE=1 MTG_DUEL_STOP_AFTER_ROUND=1`, set8 binary,
`build/scratch/s8fix-cyc/r1/err.txt`. B's r1 Ponder (seq 4-5, top Street Wraith / Steam Vents / Xander's Lounge):

    [blind-choose] seed=10300091 T1 Ponder count=2 K=8 pick=1 values=7,6,7,6,16,5,16,7;7,6,7,6,10,15,16,6

**Mechanism.** The decision IS searched: `AIEngine::BlindChooseDrawSpell`, K = 8 joint samples (s7fix-cyc item 2,
`MTG_DUEL_CHOOSER_K`), over Cyclone's `ReorderKeepShuffleOnly` pair (candidate 0 = keep in the provider's order,
1 = shuffle), each valued by the executor's own full-line search on the sample, picked by `nck::PickOverSamples`
(samples won, then the sum of win turns; 16 = no win, `max_turns` 15).
- Keep: wins on 6 of 8 samples, at turns 5-7 (mean 6.3). Shuffle: 7 of 8, at 6, 6, 6, 7, 7, **10, 15** (mean 8.1).
- Shuffle was picked on ONE sample's turn-10 "win" (sample 4) -- and its turn-15 "win" on sample 5 replaced keep's
  turn-5 win there.
- Against Burn those late wins do not exist. The duel lookahead plays the opponent's FORECAST (`[duel-dev] ... turns=3`)
  and "nothing happens beyond the forecast" (`DuelChannel.cpp` `one_turn`: no forecast turn -> no burn, only board
  attackers). So a rollout that survives three forecast rounds then goldfishes to a win by turn 15 against an opponent
  whose burn has stopped. Samples won counts it exactly like a turn-5 kill.
- The reverse instance (Cyclone-Merfolk G5 seq 22-24, keeping three lands on top with six lands) is the same rule
  reading late or noisy wins; it is not a land-blind heuristic. There is no heuristic in the pick (the provider only
  narrows the fan to keep/shuffle and orders candidate 0).

**Why no code here.** The chooser deliberately uses the NC-K vote's objective (`Pick` order), and the vote counts the same
post-forecast rollout wins (set8 votes show `T8`/`T9` cells against Burn). Capping counted wins at the forecast horizon
in the chooser alone would make the resolution choice and the root decision optimise different things; doing it in
both is a model change to every duel decision (and the forecast length is a cost setting). That needs a design call and
an A/B, so I left it. Options, for the parent / USER:
- (a) count a sample's win only when it lands within the forecast's rounds (+ our next turn), in the vote and the
  resolution choosers alike (a lever, default OFF until A/B);
- (b) lengthen the forecast for life-pressure opponents (Burn) so late wins are priced (cost);
- (c) as (a) but only as a tie-break key after samples won (smaller effect: here 6 vs 7 samples, so it would not flip).
Repro for whichever lands: the line above (seq 4-5) must pick 0 (keep).


---

## Item 1. Cycles no search chose: the reactive dig loop at a real root (NO-GREEDY)

**Cases.** S8__MBurn__Cyclone__01 seq 29-35 (r2: both Street Wraiths, Tarn -> untapped Blood Crypt to pay the cycle of
the only Unpredictable Cyclone, 10 -> 3 vs Burn, Cyclone in hand throughout); S8__Cyclone__MBurn__02 seq 26-27 (r2: the
only Wraith, Cyclone in hand). Both no-win fallback turns (`[nc-k] ... proposed=0`), executed on the uncommitted path.

**Mechanism (confirmed in source; no replay needed, the path is unique).** The only executor code that cycles a card
without a recorded dig or a plan seed is `AIEngine::UseSurplusLandAbilities` (AIEngine.cpp, called from `TakeTurn`'s
tail when `!fd_plan_committed`; the committed replay at ~8091 and the seed at the top of the function are searched).
- Cyclone's `DigOfferAt` is empty, so no plan carries a dig sibling: `Plan::dig_choice` stays -1, and the loop ran the
  reactive gate (`CycloneProvider::ShouldConsiderDig` -> Generic: >= 2 lands, nothing castable, a cycler held) and
  `SelectDigSource` (Generic: first affordable cycler; no cycler rule), chaining through drawn lands
  (`DigContinueAfterResolve` true). The payer cracked the Tarn for the Cyclone's {2}.
- The rollout that scored the plan (`ApplyPlanDirect`) runs NO in-window legacy loop for a `CyclesAreSearched`
  provider (`legacy_dig_ok = plan.horizon_leaf || !CyclesAreSearched()`), and for other decks takes only a
  sacrifice-to-draw source where hand cycling is the seeds' (`legacy_sac_only` + `InWindowHandCycleSearched`). So the
  executor realised cycles the search never scored, and bypassed the USER cycler rule (which lives in the seeds'
  admission, `CycleSeedAdmissionSets` / `SearchedCycleSources`): a greedy pick inside the search window.

**Fix (b05fb70fd).** At `m_lookahead_depth > 0` the executor's loop is now exactly the rollout's in-window loop: none
for a `CyclesAreSearched` provider; a hand cycler replaced by `SelectSacDrawDigSource` where
`InWindowHandCycleSearchedAt` (new one-reader export of TurnSolver's predicate). The plan's cycle seed (searched) still
runs first, and its "stop, then re-solve" is unchanged. The depth-0 runner keeps the reactive policy (the permitted
greedy). Deleted, not levered: no flag. Under the default `MTG_HAND_CYCLE_SEARCH=0` the sac-only branch is inert, so
the change moves only Cyclone (in duels and in goldfish uncommitted turns) -- every other deck's executor and rollout
already agreed.

**Other acts on that tail, checked:** `TapDripLandsIfUseful`, `TapPainSourcesIfUseful`, `EdfAutoGoOffAfterCasts` and the
Land's Edge pin are lockstep twins of `ApplyPlanDirect` calls (scored); the land is `fold_land` (searched at depth > 0);
`DrawHeldDropReplay` and the drawn-land drop are depth-0 only; breakpoint re-solves are searches. No other greedy act.

**Play change** (no-greedy correctness). Seqs that move: S8__MBurn__Cyclone__01 from seq 29, S8__Cyclone__MBurn__02 from
seq 26 (and any Cyclone game with an uncommitted main 1 holding an affordable cycler).
**Unit test:** `test_cyclone_phase3.cpp` "Cyclone s8fix-cyc: no reactive hand cycle on the in-window executor path; the
d0 runner keeps it" (depth 3: nothing cycled at dig_choice -1 and 2; depth 0: both Wraiths cycled, as hazard R1).
**Repro:** S8__MBurn__Cyclone__01 (B = Cyclone, seed 10300092, gi 9791), r2 main 1: no DISCARD of Street Wraith /
Unpredictable Cyclone unless a `[search]`/NC-K line names the cycle; Cyclone ends r2 with both Wraiths and its life
above 8. S8__Cyclone__MBurn__02 (A seed 10300093, gi 9792) r2: the Wraith is kept.

---

## Item 3. Seething Song in plans that cannot use it

**Why the plan is proposed at all.** By design: `EnumeratePlans` credits a ritual's float SIMULTANEOUSLY
(`MTG_RITUAL_SEQ_CREDIT=1`, sequenced only at the Solve leaf), because tightening the branch list (mode 2/3) was measured
twice and rejected (Dragonstorm 6/8 held-out keys red, 21 reference drifts; the history is at `SeqRitualCreditMode`).
So "Tarn + Seething Song + Brainsurge" on two lands is a candidate, and its apply drops both casts. I did not reopen
that prune (lossy by measurement; a USER-owned adoption).

**The defect is downstream: the dropping plan REPRESENTS the state.** The apply of the dropping plan reaches exactly
the state of its honest subset. `SolveWithLookahead`'s post-apply dedup (`reframe_seen`, and `LandTwinDup` on
`bp_seen_states`) keeps whichever candidate applied FIRST, and move order puts the busier declared plan (v=501) ahead
of the honest one (v=401) -- so the honest twin was SKIPPED before it was scored, and `MTG_DROPPED_LOSES_TIE` (which
prefers a plan that makes its casts on an exact tie) never saw the pair. The no-win fallback then committed the lying
plan; `[exec-drop]` had to re-solve on the real board (S8__MBurn__Cyclone__01 r2: the same plan was re-picked and the
dig loop of item 1 did the damage). A second route: with NO pass committed (every line dead next turn, "no pass
committed" in the record), the fallback took `candidates.front()`, the busiest declared plan:
S8__Cyclone__Stompy__01 r4 cast Song off three lands and then could not pay Brainsurge from the red float.

**Fix (86d0941e5), all ORDER among equals, nothing removed:**
- `MTG_DEDUP_CLEAN_REP` (DEFAULT ON, `=0` = old dedup): `drop_rep_keys` remembers the post-apply keys whose kept
  candidate dropped a declared cast (`g_dropped_cast_count` across the root apply). A later candidate reaching that key
  WITHOUT a drop is scored instead of skipped (`DedupCleanRepTakes`, once per key); same state, same score, and the
  existing tie key hands it the tie. Not for a combat-pin-shared variant (it applied nothing itself). Cost: at most one
  extra (transposition-shared) rollout per dropping representative.
- The exact-tie prune (`MTG_LA_TIE_PRUNE`) no longer cuts a clean candidate while the best dropped a cast (it can win
  the tie on making its casts), under `MTG_DROPPED_LOSES_TIE`.
- Site 2 (no pass committed): the first candidate whose apply drops no declared cast (and on an own-death deck does
  not kill us this turn) is taken; with none such, the own-death rule alone. Front is probed first (one apply when it
  is clean). Under `MTG_DROPPED_LOSES_TIE` (ON).

**Play change** (tie-order correctness; every deck where an optimistic plan represents a state -- Dragonstorm / Hinata
rituals included, so goldfish GT can move; the parent's tiers decide). Seqs that should move: S8__MBurn__Cyclone__01
seq 28-35 (fallback no longer the unpayable Song plan), S8__Cyclone__Stompy__01 seq 39-41 (Tarn + Brainsurge instead
of the stranded Song), S8__Cyclone__MBurn__02 seq 61-68 (the declared Brainsurge after Song), and the Merfolk G1/G4
instances when they are no-win fallbacks. Plans that WIN in some world (the NC-K vote's FSLineWin roots) were already
covered by `MTG_FS_DROPPED_LOSES_TIE`.
**Unit test:** `test_s8fix_cyc.cpp` (the representative rule). **Repro:** S8__Cyclone__Stompy__01 (A = Cyclone, seed
10310052 per `[exec-drop]`, gi 9751) r4 main 1: no Seething Song cast unless a payable follow-up uses its mana; and
S8__MBurn__Cyclone__01 r2: no `[exec-drop]` naming `Seething Song + Brainsurge` on two lands. Check `MTG_DEDUP_CLEAN_REP=0`
reproduces set8 there.

**Not addressed here:** the tapped Xander's Lounge stranding a planned Curator cycle (Merfolk G6 seq 17-19) is the same
family only if the plan read as unpayable; the dedup fix covers it when the honest twin reaches the same state.

---

## Item 4. Cycling Street Wraith / a Cyclone to redraw a put-back Eldrazi

S8__MBurn__Cyclone__02 seq 88 (and Cyclone-Stompy G5 x2, Cyclone-Merfolk G1 seq 55-57). The record is
`[search] ... no pass committed`: every line was dead on Burn's/Stompy's next turn, so the choice fell to the
enumeration's value (`Street Wraith` v=0 over `<pass>` v=-1). Two notes:
- Drawing a KNOWN dead card is not worthless: it clears the top so the next draw is fresh (the put-back left two
  Eldrazi there). A prune of "cycle onto a known dead card" would remove real digs; not done.
- The 2 life is the USER-owned own-life tie (`MTG_DUEL_LIFE_TIE`, OFF), and these turns are the win% plateau
  (`MTG_DUEL_WINPROB`, OFF; theme 1). The real misplay is upstream: Brainsurge putting both Eldrazi on top with no
  Cyclone and no shuffle -- the put-back chooser on a plateau (item 2's K-sample chooser, all samples no-win).
No change.

---

## Item 5. End-step Brainstorm / Brainsurge offered, pass chosen

Not a missing offer (s7fix-cyc item 3) and not a mis-print alone (the window line prints the winner's key on both
sides when pass wins). The window scorer's leaf (`DefenderLeaf` race/board keys at the end of the other side's turn)
does not play our next turn, so it prices a hand improvement at zero; pass wins ties by design. That is Gap A's
missing crossing (`docs/design/duel-own-turn-search-gaps-eot-and-added-permanents.md`), deferred. A "cast wins the
tie" flip is not dominant (holding Brainstorm for our own turn keeps the fetch-shuffle and post-draw information), so
it would be a heuristic default; not done.


---

## Not taken (forwarded instances outside items 1-5)

- Cyclone-Merfolk G4 seq 40-48: a Tarn crack (to cast Ponder after two Song plans were dropped) shuffled away a
  Brainsurge-set Ulamog/Emrakul top with a Wraith in hand. With item 3 the dropped Song plans should no longer lead the
  fallback; whether the search prices the shuffle of a KNOWN top (`Library::KnownAt` through a fetch's
  `ShuffleAfterSearch` on the blind copy) was not checked. Worth a look by whoever owns the blind library model.
- Left as USER/design items, as briefed: cycling the last Cyclone; the held-counter value
  (`docs/design/duel-counter-hold-value.md`); Hexcatcher as a plain lord in forecasts.

## Files

- `src/ai/AIEngine.cpp`: `UseSurplusLandAbilities` in-window rule (item 1).
- `src/ai/TurnSolver.cpp`: `InWindowHandCycleSearchedAt` (item 1); `DedupCleanRepOn` / `DedupCleanRepTakes`,
  `drop_rep_keys` at both pre-combat dedup sites, the tie-prune exception, site 2's drop rule (item 3).
- `test/unit/test_cyclone_phase3.cpp` (item 1), `test/unit/test_s8fix_cyc.cpp` (item 3; registered in CMakeLists.txt).
