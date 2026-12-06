# Keep Mana: the main-2 deferral as a timing rule on one plan + the split-tap (Simic Growth Chamber) bank rule (2026-12-05)

Branch `keepmana-m2` (local, from `keepmana-search` d68a60d8d). Code: `TurnSolver::SplitPostCombatTail` /
`AttachPostCombatTail` / `TakePostCombatTail` and their two call sites (`ApplyPlanDirect`'s entry, `SimulateCombat`'s
end) in `src/ai/TurnSolver.cpp`; the executor twin in `AIEngine::TakeTurn`; `KeepManaProvider`'s deferral section in
`src/ai/DecisionProviders.cpp`; `PreCombatHoldSplitTapLands` in `src/ai/ManaPayment.cpp`; unit cases in
`test/unit/test_keep_mana_provider.cpp`. Supersedes the shape in `keepmana-provider.md` section 2.

**STATUS (2026-12-05, m2 #4): B+U is the DEFAULT.** One lever, `MTG_KEEPMANA_M2_DEFER_OMNATH` (heurarm of the same
name), DEFAULT ON, `=0` -> single-main play: on turns an Omnath of ours can attack, the plan's Eldrazi casts, the Eye
tutor and the untappers go after combat. Variant A (`MTG_KEEPMANA_M2_DEFER`, every turn) and the separate untapper
lever (`MTG_KEEPMANA_M2_DEFER_UNTAP`) are DELETED: the USER, of A vs B, *"Either are fine, but I think we should
include the untappers and eldrazi there whenever we do main 2."* -- the data picked B+U (section 5). Two defects found
on the way are fixed (section 6): the split-tap rule wasted the Chamber's {U} when the tail could be paid either way,
and the executor's tail re-entry stamp leaked across games (the "cross-job cache leak"). Sections 2-5 are the history
that led here; where they say "variant" / "default OFF", read section 6.

USER rulings, verbatim:
- 2026-12-04: *"We could try just putting the Eldrazi and Eldrazi search in main 2 all of the time or exactly when
  Omnath might need it, but I guess even that has some potential issue with Omnath + Simic Growth Chamber. Still
  potentially a solid way to handle this without any significant increase in the search cost."*
- 2026-12-05: *"I think we should be doing the main 2 thing I mentioned since Omnath likes to be able to attack with
  power."* (adopt the deferral; WHICH variant is the USER's call)
- 2026-12-05: *"Arguably we could even put the untappers in main 2."*
- 2026-12-05: *"Simic Growth Chamber is the only difficult one because the blue will be wasted. If we need the mana for
  later and don't have lethal we should keep it up. Otherwise we can tap."*
- 2026-12-05: *"So, to be clear reducing its cost by reducing the cost of search is a great thing, because it helps
  everywhere. What I don't want to do are changes that only impact the performance before the mulligan profile."*
- 2026-12-05: *"We just need to find a way to avoid heavy cost there, and in theory that should be possible if we are
  smart about it."* and *"Since we are splitting items that go in one and the other phase."*

## 1. Where the old shape's +0-17% units came from

The 2026-12-04 shape (`keepmana-provider.md` section 2) refused the Eldrazi casts and the Eye tutor in main 1
(`CollectedActionAllowed`) and opened a RESTRICTED post-combat main (`RestrictedSecondMainLive` /
`RestrictedSecondMainAdmits`) whenever one was payable. Two costs follow from that shape, both structural:

1. **A second searched frame.** At every simulated turn whose post-combat state could pay a deferred action, the
   rollout and FSLineWin ran a post-combat solve (`SolveSecondMainInSearch` and the m2 plan loops): its own
   enumeration, plan copies, dedup keys and a recursion per m2 plan. Every main-1 plan of that turn re-branched on
   cast / pass after combat, so the turn's line count became (main-1 plans) x (m2 plans) instead of base's single
   enumeration in which "cast the Eldrazi" is one more main-1 plan. It also opened on turns where no line would cast
   it (payable is not chosen).
2. **A fleet fold switched off, deck-wide, every turn.** `KeepManaProvider::MayOpenRestrictedSecondMain` returned
   true whenever a lever was on, and `TurnSolver::KillOnlyNoM2Parity` requires it false: the sound kill-only rollout
   fold (`MTG_LEAF_KILL_ONLY_NOM2`, fleet-wide since 2026-11-27) was off for the whole game under A or B, including
   every turn with nothing deferred.

## 2. The shape now: one plan, its deferred actions timed after combat

Main 1 is enumerated and searched exactly as single-main play searches it: the same `CollectActions` menu, the same
plan set, the same idle pass. Nothing is filtered. A plan's deferred actions (`DecisionProvider::DefersToPostCombat`)
execute after combat instead of in main 1. Evaluating a plan, in both worlds, runs:

1. the plan minus its deferred actions (`ApplyPlanDirect` on the head; the executor executes the head);
2. the pre-combat bank (`PerformPreCombatGreenBank`, with the split-tap rule of section 3);
3. combat, with Omnath pumped by the green main 1 did not spend;
4. the deferred tail, paid from the retained pool plus the untapped sources (`SimulateCombat`'s end in the search;
   the executor's main 2, which opens exactly while a tail is pending and takes the tail as its plan, no new solve).

`TurnSolver::SplitPostCombatTail` is the one split for both worlds. The tail rides the state (`GameState::m2_tail`,
a shared pointer: one pointer copy per state copy, null on every other deck) from the split to the combat that
consumes it, and is folded into the sim / dedup key and the dominance key while it is pending (a plan whose tail is
pending is not the plan without it). Each action goes before or after combat, never both, so the plan set and the
branching are base's. There is no post-combat frame in the search: `MayOpenRestrictedSecondMain` is false again and
the kill-only fold stays on.

- **Deferred set.** Every Eldrazi creature hand cast and the Eye of Ugin {7},{T} tutor. Under the untapper lever
  (`MTG_KEEPMANA_M2_DEFER_UNTAP`, section 4) also every untapper.
- **Variants.** A `MTG_KEEPMANA_M2_DEFER` every turn; B `MTG_KEEPMANA_M2_DEFER_OMNATH` only while an Omnath of ours
  can attack this turn (summoning sickness only, read on the plan's pre-apply state). All default OFF.
- **The tail's breakpoints are searched (fixed 2026-12-05, handoff 2).** Kozilek's draw and the Eye's tutor happen in
  the tail. The plan's breakpoint pins (`bp_choice` / `bp_at` / `bp_all` / `bp_pre`) ride BOTH halves, and the plan's
  breakpoints are numbered ACROSS them: the tail's count starts where the head's stopped
  (`M2DeferredTail::bp_seen0`, written at the head's end -- the `ApplyPlanDirect` wrapper in the rollout, the
  `bp_seen_exec` guard in `AIEngine::TakeTurn` -- and read by the tail's apply / the executor's main 2). So a variant
  that targets a breakpoint the tail opens resolves it after combat exactly as single-main play resolved it in main
  1, in both worlds. The pins (and `bp_seen0`) are folded into the tail's key, so the post-apply dedup cannot skip a
  tail-targeting variant as a copy of its base plan.
  **The defect this fixed** (the Emrakul-loop unit case, variant A: executor T5, search T6): the first cut cleared the
  pins on the tail, so in the rollout every tail breakpoint resolved EMPTY ("done acting") -- the Eye -> Emrakul turn
  was scored as "tutor, cast nothing", losing the extra turn -- while the executor's main 2 re-solved there and cast
  the found Emrakul. Played != scored, and every Kozilek / Eye line was under-valued in the search.
  **Reporting the tail to the search loops.** Those loops read an apply's breakpoint channels right after it returns
  (`g_bp_any_last` / `g_bp_classon_last` for the wave-0 collapse, `g_bp_cands_last` for the rank skip,
  `g_bp_seen_last` for the walker's nested slots), but a tail's breakpoints fire only after combat. Unreported, a base
  plan whose only breakpoint is in the tail reads as breakpoint-free (its variants collapse as duplicates) and a tail
  rank past W is never opened -- unfindable at any budget. So when the tail opens a breakpoint (`PlanOpensBreakpoint`
  on the tail), the wrapper plays combat + the tail once more on a COPY after the head's apply has unwound, which
  writes the channels as a single-main apply would have. That probe is the deferral's one added cost (one combat +
  tail apply per split apply whose tail opens a breakpoint); section 5 measures it.
- **No greedy.** The tail is part of the plan the main-1 search chose and scored with the tail after combat; its
  breakpoints resolve by the plan's own searched pins (an untargeted one by the shared canon / EMPTY default, as in
  main 1); nothing is picked outside the search. The tail carries no land and no recorded continuation casts (those
  are the head's).
- **Removed hooks:** the old shape's restricted-main hooks are gone from `KeepManaProvider`
  (`CollectedActionAllowed`, `RestrictedSecondMainAdmits`, `MayOpenRestrictedSecondMain`); `RestrictedSecondMainLive`
  now answers "is a tail pending for this turn", which only the executor's main 2 ever sees true.
- **Not kept inside the one plan (disclosed).** A deferred action inside a mid-plan breakpoint CONTINUATION (the
  re-solve after a fetch or land search, in either world) executes where the continuation runs, in main 1: the split
  is of the plan the main-1 search chose, not of its re-solves. And the order-condemnation stamp
  (`StampM1Hand`) reads the WHOLE plan (tail included) as main 1's decision, in both worlds.

### Soundness against single-main play (goldfish), and what can still be lost

Nothing in the deferred set reads combat: the Eldrazi have no haste; their cast triggers are timing-neutral within
the turn (Emrakul's extra turn follows this turn from either main; Ulamog exiles goldfish permanents; Kozilek's
four cards are castable post-combat; the Eye's find lands in hand). The untappers' every effect is a trigger at an
upkeep or at our end step, both after this turn's post-combat main, and neither has an ETB. Combat reads Omnath's
power and the attackers, and the tail moves only mana out of Omnath's way. The mana is all-generic for the Eldrazi
and the Eye ({15}, {10}, {10}, {7}); Omnath keeps green across phases; Kruphix / Horizon Stone keep everything.

What can still be lost (each survives `--budget-ms 0`, so the variants are LOSSY narrowings and stay default OFF):

1. **Simic Growth Chamber** banked makes {G}{U}; the {U} empties. The split-tap rule now holds the Chamber when the
   tail needs it and the attack is not lethal, so this is lost only when holding cannot pay the tail either.
2. **Breeding Pool** banked as {G} (USER 2026-12-05): a Kruphix a tail Kozilek draws can lack its {U}.
3. **Main-1 leftovers**: a two-mana tap paying a one-mana main-1 spell floats one that empties at the end of main 1.
4. **Variant A on a turn with no attacking Omnath**: nothing reads combat, so A only moves the casts (costs only).
5. **Kozilek's draw no longer feeds the attack**: a drawn land / Search for Tomorrow could have added {G} that the
   bank turns into Omnath power; in the tail the cards arrive after combat.

The untappers (section 4) add nothing to this list beyond (1)-(3) for their own mana.

## 3. The split-tap rule (Simic Growth Chamber), generically

`PreCombatHoldSplitTapLands` (ManaPayment.cpp). A SPLIT-TAP land: one tap makes 2+ mana (`produces_amount >= 2`)
including a {G} and a non-{G} part, and that part empties at the boundary (no convert retainer -- Kruphix / Horizon
Stone -- of ours). Before combat every free {G} source banks as {G} -- Breeding Pool included, also with a main 2
coming (the USER's ruling replaces the old pure-{G}-only rule there) -- except a split-tap land, which is HELD
(left untapped) iff both:

- **(a) not lethal**: `TurnSolver::ProjectedAttackDamage` of the board with every free {G} source banked (the split-tap
  lands included; Omnath pumped by the pool) is below the opponent's life (the team's in 2HG); and
- **(b) needed after combat**: a post-combat main is coming -- a real one (`uses_second_main`), human / claude-play's
  (`HumanPlayActive`), or THIS turn's tail (`GameState::m2_tail`) -- AND it would offer an action payable with the land
  held and not with it banked. The pools compared are the post-combat ones (untapped sources plus the retained pool,
  of which only {G} survives under Omnath alone), once with the split-tap lands banked, once held. The action: for a
  tail, its actions in order (held iff holding pays a longer prefix -- or, since m2 #4 (section 6.1), the same prefix
  with more {G} left over, i.e. the tail spends the land's {U}; costs are the plan's own `Action::cost`); for a real /
  human main 2, any non-land hand card at its effective cost.

Otherwise it banks as before. Holding is a HEURISTIC restriction the USER ruled (it gives up +1 Omnath power for the
post-combat mana), not a dominance; the bank fold's comment says so. One function, read by both worlds' pre-combat
bank (GameEngine::CombatPhase and the rollout's CombatPreDeclare) on the same state.

**Re-opened case (claude-play seed 77015 T5):** the old pure-{G}-only rule existed because a Breeding Pool banked as
{G} before a human main 2 left Kruphix ({3}{G}{U}) off the main-2 menu. Under the USER's ruling the Pool banks as {G}
again with a main 2 coming, so that case is back: a Kruphix in hand with the Pool as the only blue source is not
castable after combat that turn. The split-tap rule does not cover it (the Pool is not split-tap: it makes one mana).

## 4. The untappers (`MTG_KEEPMANA_M2_DEFER_UNTAP`, heurarm `KEEPMANA_M2_DEFER_UNTAP`, default OFF)

Defined generically (`keepmanaprune::IsUntapperDef`): a non-creature, non-land permanent spell (not an instant or
sorcery) whose card params carry `end_step_untap_lands` (Wilderness Reclamation) or `each_upkeep_untap_all`
(Awakening). On top of A or B they join the tail. Soundness against single-main play is the Eldrazi argument: both
triggers fire after this turn's post-combat main, neither card has an ETB or reads main 1 or combat, so the only
change is that their mana ({2}{G}{G}, {3}{G}) stays in the pool through combat -- Omnath power -- and is spent after.
What can be lost is the mana that empties between phases (losses (1)-(3) above) and nothing else.

## 5. Measurement

Binary 7a827ac9e (`bin/mtg-new2`), one pooled batch, 150 games per shape per arm, the three gate shapes:
d3 b10 s84001 (`--ignore-play-profile`), d5 b20 s85001, 2HG d5 b20 s86001 (30 life, 2 heads). Arms: base (all levers
off), A (`MTG_KEEPMANA_M2_DEFER`), B (`..._OMNATH`), A+U and B+U (`..._UNTAP` on top). Paired per game against base;
unwon counts as 9. Units are the cost metric (the run shared its cores with a build and smoke, so ms is not quoted).

| arm | d3 avg win turn | d3 faster/slower | d3 units | d5 avg | d5 f/s | d5 units | 2HG avg | 2HG f/s | 2HG units |
|---|---|---|---|---|---|---|---|---|---|
| base | 5.9333 | | 127,427/g | 6.0800 | | 194,769/g | 6.2867 | | 275,367/g |
| A | -0.0133 | 3/1 | 1.008x | +0.0067 | 0/1 | 1.008x | +0.0333 | 2/4 | 0.993x |
| B | -0.0133 | 2/0 | 1.002x | +0.0067 | 0/1 | 1.014x | +0.0067 | 2/2 | 1.007x |
| A+U | -0.0400 | 10/4 | 0.967x | -0.0267 | 6/2 | 0.993x | +0.0067 | 5/4 | 0.989x |
| B+U | -0.0400 | 10/3 | 0.965x | -0.0200 | 6/3 | 0.964x | -0.0133 | 4/2 | 0.995x |

Both USER candidates (A+U, B+U) meet the cost goal: units at or below base on every shape. Summed over the three
shapes, A+U moves avg win turn by -0.060 and B+U by -0.073; B+U has the lower units on d3 and d5 (A+U on 2HG by
0.006x), fewer slower games (8 vs 10) and fewer play-moved games (269 vs 408 of 450). The untappers carry the gain:
A and B alone are flat or slightly worse.

Pilot (24 g/shape, A vs base, before the A/B): units 1.009x / 1.030x / 0.998x -- not above base, so no probe remedy.

Base identity: the base arm of this binary against the pre-change binary (`bin/mtg-pre`, 30 g/shape) -- 88/90
identical. The two others (d3 gi17, d5 gi29; same win turn) are identical when run alone or in a small batch on
either binary: the divergence is a CROSS-JOB CACHE LEAK in the pooled batch, not a base-play change. Isolated: a base
game played on a thread right after the SAME seed under A+U spends 163,714 units instead of 163,514 (same play); after
a different seed under A+U, or after a base game, it is exact. So some cross-game, state-keyed cache does not fold the
m2 levers into its key, and a pooled A/B whose arms share seeds lets one arm's entries reach another arm's games
(here: 2 of 90 base digests, no win turn). Owed: fold the per-job heurarm arm (or these levers) into that cache's
context, or clear it on a job change; until then a pooled arm comparison carries this small cross-arm noise.

### Slower games at `--depth 8 --budget-ms 0` (CLAUDE.md adoption bar: every slower game must recover)

(Binary 7a827ac9e / 6643fe5ca. Every B+U row below is re-run on the fixed binary in section 6: all recover.)

Each A+U / B+U slower game, replayed at d8 b0 on all three arms (pooled, `build/scratch/kmm2/bk/`; logs for the
unrecovered B+U games in `build/scratch/kmm2/r8log/`). Win turn base / A+U / B+U (budgeted -> d8 b0):

| game | budgeted | d8 b0 | verdict |
|---|---|---|---|
| d3 gi11 | 5 / 6 / 6 | 5 / 6 / 6 | NOT recovered (both). Different KEPT HAND: the mulligan's bottom is chosen by full-game playouts that run with the lever on; B+U bottoms Simic Growth Chamber where base bottoms Kruphix. B alone recovers (T5). |
| d3 gi14 | 7 / 7 / unwon | 7 / 7 / unwon | NOT recovered (B+U). Same hand and identical play through T6 main 1; no Omnath, so no deferral turn and no tail (`M2DeferTurn` false). From that identical state B+U chooses to crack Myriad Landscape after combat on T6 (base keeps it); the search's shuffle changes every later draw and the game is unwon at T8. Presumably a valuation shift (the rollouts sample future Omnath turns, which do defer), not a deferred action. Root cause owed. |
| d3 gi61 | 6 / 7 / 6 | 6 / 6 / 6 | recovered |
| d3 gi133 | 8 / unwon / 8 | 8 / unwon / 8 | NOT recovered (A+U). Not inspected yet. |
| d3 gi148 | 5 / 6 / 6 | 5 / 6 / 6 | NOT recovered (both). Different kept hand again (B+U keeps Kruphix, base Emrakul). |
| d5 gi74 | 5 / 6 / 6 | 5 / 6 / 5 | B+U recovers; A+U NOT. Not inspected yet. |
| d5 gi100 | 5 / 6 / 6 | 5 / 6 / 6 | NOT recovered (both). Same hand. T4: base plays Breeding Pool and casts Awakening in main 1 (5 mana, one green floats for Omnath); B+U plays Myriad Landscape (enters tapped), attacks, casts Awakening after combat -- a mana short, so no T5 Emrakul. B alone is not slower here: the UNTAPPER deferral changed the land choice. Root cause owed (does the search score the Pool line's tail correctly?). |
| d5 gi144 | 6 / 6 / 7 | 6 / 6 / 6 | recovered |
| 2HG gi58 | 6 / unwon / 6 | 6 / 6 / 6 | recovered |
| 2HG gi133 | 6 / 7 / 7 | 6 / 6 / 6 | recovered |
| 2HG gi134 | 5 / 6 / 6 | 5 / 5 / 5 | recovered |
| 2HG gi148 | 6 / 7 / 6 | 6 / 6 / 6 | recovered |

Neither candidate meets the bar yet: B+U leaves 4 unrecovered (gi11, gi148: kept hand; gi14: a post-combat Myriad
crack on a non-deferral turn; gi100: land choice), A+U 5 (gi11, gi148, gi133, d5 gi74, gi100). The two kept-hand games are
the mulligan's playout bottoming seeing the lever's play, not an in-game loss.

## 6. m2 #4 (2026-12-05): the two root causes, their fixes, and the adoption

### 6.1 d5 gi100 (seed 85101): the split-tap rule wasted the Chamber's {U} -- FIXED

T4, board Breeding Pool x2 + Simic Growth Chamber + Omnath (can attack), hand Breeding Pool / Myriad Landscape /
Awakening / Emrakul. Base casts Awakening in main 1 (the Chamber's {U} pays a generic) and keeps one {G}, which with
Awakening's opponent-upkeep untap makes the T5 Emrakul. Under B+U, Pool + Awakening-in-the-tail banked the Chamber
(the tail is payable either way, so the old rule -- "hold iff holding pays a LONGER prefix of the tail" -- banked): its
{G} pumped Omnath and the tail ate it, the {U} emptied, and the line ended a mana short (`MTG_FSW_TRACE` at T4: the
Pool line scored tail=9, i.e. no T5 Emrakul; the search then took Myriad tapped, which holds the Chamber because there
the held Chamber IS needed). Scored as played (one function, both worlds), so not a scoring defect: the bank rule's
encoding missed "we need the mana for later" when the tail can be paid either way.

**Fix (`PreCombatHoldSplitTapLands`, ManaPayment.cpp):** when the same prefix of the tail pays held and banked, hold iff
the held pool leaves more {G} after paying it (`green_left`: the largest k with `CanPay(prefix + k{G})`), i.e. the tail
spends the land's non-{G} part. That is exactly single-main play's mana (its main-1 cast spends the {U} too), so with
it the deferral loses nothing to the Chamber that single-main play keeps; it gives up the Chamber's +1 Omnath power,
which is the USER's trade (*"If we need the mana for later and don't have lethal we should keep it up. Otherwise we can
tap."*). Lethal still banks first. Unit case: `Keep Mana split-tap rule`, subcase "a tail payable either way".
**For the USER:** this reads "the mana for later" as including the {G} the tail would otherwise eat (it carries to the
next turn under Omnath); the parent takes that reading to the USER.

### 6.2 d3 gi14 (seed 84015) and the cross-job leak: ONE defect, the executor's tail re-entry stamp -- FIXED

`AIEngine::TakeTurn` opens main 2 "for the rest of THIS post-combat main once a tail ran here" through a static
thread-local stamp (engine address, TurnSeq). Nothing cleared it, so it outlived its game: a later game on the same
thread whose engine reused the address opened a main-2 solve at that TurnSeq with no tail pending.
- **gi14** (no Omnath, never a deferral turn): the stale stamp (from the mulligan's bottom playouts on the thread)
  opened the T6 main 2, whose search cracked Myriad Landscape; the shuffle changed every later draw. With the fix the
  B+U game is byte-identical to base (digest 71f0ceb5dd74c895).
- **The cross-job leak** (section 5): a base game after the same seed under the deferral paid an extra main-2 solve that
  chose nothing -- same play, +200 units. Repro `build/scratch/kmm2/idchk/m2.json` (`--threads 1`): base g17 now spends
  163,514 units after the A+U g17, exactly its isolated count.
It was never a cache: no cache key needed the levers. **Fix:** the stamp is cleared by its engine's next main-1 call
(every turn and every game starts there). Unit case: `Keep Mana main-2 deferral: the executor's tail re-entry stamp
dies at the engine's next main 1` (the stamp still opens a re-entered main 2; after a main 1 it does not; a fresh
engine never does).

### 6.3 Every B+U slower game at `--depth 8 --budget-ms 0`, fixed binary (one pooled batch, `build/scratch/kmm2/r8b/`)

| game | budgeted base / B+U (old) | d8 b0 base / B+U (fixed) | verdict |
|---|---|---|---|
| d3 gi11 | 5 / 6 | 5 / 5 | recovered |
| d3 gi14 | 7 / unwon | 7 / 7 | recovered (identical to base) |
| d3 gi148 | 5 / 6 | 5 / 5 | recovered |
| d5 gi74 | 5 / 6 | 5 / 5 | recovered (identical to base) |
| d5 gi100 | 5 / 6 | 5 / 5 | recovered |
| d5 gi144 | 6 / 7 | 6 / 6 | recovered (identical to base) |
| 2HG gi133 | 6 / 7 | 6 / 6 | recovered |
| 2HG gi134 | 5 / 6 | 5 / 5 | recovered (identical to base) |

**Kept-hand games (gi11, gi148), both readings:** natural mulligan under B+U -> 5 / 5; with the BASE arm's kept hand
forced (`force_mulligan` "2:38,32" and "2:15,31") -> 5 / 5, and each forced B+U digest equals the natural one: on the
fixed binary B+U keeps base's hand in both games. The old kept-hand difference went with the two fixes (the bottom
playouts run the same executor and the same bank rule).

### 6.4 Validation and the held-out confirmation A/B (B+U default + amended buckets, 2026-12-06)

**Validation** (binary built from 00f89e91c + the test-only fix bf777b792; `mtg` byte-identical to `bin/mtg-def`):
Keep Mana unit cases 38/38; full `mtg-test` 4589/4589 cases (3,774,932 assertions); `test/scenarios.sh` 698/698;
smoke (`MTG_PGO=0`, 6 threads) 266 passed / 5 failed, and the 5 are exactly the known pre-existing movers with the same
`got` digests as the pre-change smoke: gods d0/d3/d5 s1001, gods2hg d5 s1001, cyclone d5 s1001. Keep Mana has no
smoke rows, so nothing of ours moves in smoke. GT not accepted.

The one unit failure on the way was a test assumption: the Emrakul-loop case gained an Omnath (so every turn is a
deferral turn), and Omnath attacking with the held green killed 45 life after one extra turn instead of two. The case
now runs at 85 life. Measured on its board: 70-105 life takes exactly two extra turns, 110+ three, all won in round 5
in both worlds (the legend rule bins the tutored Emrakul, its trigger shuffles it back, the post-combat Eye finds it).

**Confirmation A/B** (`build/scratch/kmm2/cf/`, one pooled batch, 150 g/shape, fresh seeds, SAME binary; base =
`{"MTG_KEEPMANA_M2_DEFER_OMNATH": false}`, new = default; both carry the amended buckets; unwon counted as 9):

| shape | avg win turn base -> new | faster | slower | play moved | units/g base -> new |
|---|---|---|---|---|---|
| d3 b10 (s90001) | 6.0267 -> 5.9933 (-0.0333) | 6 | 1 (gi124 5->6) | 76 | 125,866 -> 122,667 (0.975x) |
| d5 b20 (s91001) | 6.0933 -> 6.0267 (-0.0667) | 11 | 1 (gi40 5->6) | 83 | 271,819 -> 257,009 (0.946x) |
| 2HG d5 b20 (s92001) | 6.3333 -> 6.2800 (-0.0533) | 8 | 0 | 97 | 341,708 -> 333,232 (0.975x) |

Two unwon base games (d5 gi131, 2HG gi71) win on T8 under new. Wall (`ms`) is not a usable cost signal in this run:
the host was shared (load 32), and identical games (same units: 2HG gi54, gi64) took 2x the wall in one arm.

**Slower games at `--depth 8 --budget-ms 0`** (`build/scratch/kmm2/r8cf/`, one pooled batch, `bin/mtg-def`):

| game | budgeted base / new | d8 b0 base / new | verdict |
|---|---|---|---|
| d3 gi124 (seed 90125) | 5 / 6 | 5 / 5 | recovered (different line, new 5,273 units vs base 9,781) |
| d5 gi40 (seed 91041) | 5 / 6 | 5 / 5 | recovered (identical digest) |

B+U with the amended buckets passes the adoption bar on this sample: net faster on every shape, every slower game
recovers at d8 b0, units lower on every shape.
