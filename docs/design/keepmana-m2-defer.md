# Keep Mana: the main-2 deferral as a timing rule on one plan + the split-tap (Simic Growth Chamber) bank rule (2026-12-05)

Branch `keepmana-m2` (local, from `keepmana-search` d68a60d8d). Code: `TurnSolver::SplitPostCombatTail` /
`AttachPostCombatTail` / `TakePostCombatTail` and their two call sites (`ApplyPlanDirect`'s entry, `SimulateCombat`'s
end) in `src/ai/TurnSolver.cpp`; the executor twin in `AIEngine::TakeTurn`; `KeepManaProvider`'s deferral section in
`src/ai/DecisionProviders.cpp`; `PreCombatHoldSplitTapLands` in `src/ai/ManaPayment.cpp`; unit cases in
`test/unit/test_keep_mana_provider.cpp`. Supersedes the shape in `keepmana-provider.md` section 2.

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
- **Kozilek's draw** happens in the tail; the tail's apply takes the default post-combat continuation on the
  post-draw state, which offers the full menu (every drawn card and every old card the new mana makes castable), as
  a main-1 Kozilek's continuation does. In the executor, main 2 stays open after the tail ran (keyed by engine and
  turn) so GameEngine's draw re-entry re-solves there.
- **No greedy.** The tail is part of the plan the main-1 search chose and scored with the tail after combat; nothing
  is picked outside the search. The tail plan carries no land and no breakpoint pins (a breakpoint variant is
  captured off the head's apply, so its pins belong to the head).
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
  tail, its actions in order (held iff holding pays a longer prefix; costs are the plan's own `Action::cost`); for a
  real / human main 2, any non-land hand card at its effective cost.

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

(Filled in below when the pooled A/B lands.)
