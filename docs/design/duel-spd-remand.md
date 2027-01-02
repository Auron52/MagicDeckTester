# spd-remand: Unpredictable Cyclone's self-Remand prune (`MTG_DUEL_CYC_SELF_REMAND`)

Branch `wip/spd-remand` (base `wip/spd-prunecyc` 6be8e51038, on `wip/ctl-int13kf`). Code, unit tests and this design.
No build and no games were run (IDEAS-BRIEF hard rule). One `-fsyntax-only` check of the touched TUs was queued through
the small-job lane (section 7).

## 0. The USER rulings this implements (verbatim)

* 2027-01-02 ~13:30Z: *"4. I would probably prune unnecessary uses of remand on your own cards. This is generally a bad
  idea except for specific cases. The top one would be remanding cyclers when they are cast by Cyclone. That is a good
  use of Remand. Most other cases you should be able to hold it to slow the opponent and get the card anyway."*
* ~13:35Z: *"Good point. Remanding our own spell in reponse to a counter may occasionally be correct. Particularly if the
  Remand on the counter would not stop them from recasting it."*
* ~13:40Z (correction): *"I mean if they are paying the alternative cost that might be okay actually because those costs
  are very expensive in terms of cards, but having mana to recast it is more what I was thinking of."*
* ~13:50Z: *"Another advantage of remanding our own card is that the target goes away so, for example, against dismiss
  or Cryptic Command where they chose counter + draw the spell may fizzle."*
* 12-22 Q10 (context): Remand the top threat, prefer costly (built as `MTG_DUEL_RETURN_COUNTER_TOP`, OFF).
* 12-22 prune rule: *"Prunes can definitely remove lines if the data shows them to be safe and I agree with the
  ruling."* The USER agrees in principle; the prune needs its census and A/B before it can default ON.

## 1. Where Cyclone offers a Remand on its own spell

Every site is a `DecisionProvider` restriction hook that `CycloneProvider` already implements. Human play and the
unpruned gate skip them.

| Site | Hook | What the line is | Goldfish rule today |
|---|---|---|---|
| Hand-cast rider (`CollectActions`' remand post-pass, TurnSolver.cpp ~65140) | `AdmitRemandRider` | cast X from hand, Remand X: X back to hand, draw 1 | MV <= 1 (`MTG_CYCLONE_REMAND_MAX_MV`): Ponder, Brainstorm |
| Remand-only cast (TurnSolver.cpp ~65193) | `AdmitRemandOnlyCast` (asks `AdmitRemandRider`) | cast an inert card only to Remand it | OFF (`MTG_CYCLONE_REMAND_INERT`) |
| Remand on Remand (TurnSolver.cpp ~62678, hand post-pass) | `AdmitRemandOnRemand` | A on X, B on A: X resolves, A back, B draws | A's MV under the ceiling: Remand (MV 2) is refused at the default ceiling 1 |
| Take-and-Remand of a Cyclone walk hit (seed pin `kCycFcTakeRemand`, TurnSolver.cpp ~62723; `CycleFreeCastRemand`, SpellEffects.h ~84518) | `AdmitRemandOnFreeCast` | Remand the free-cast hit: back to hand, draw 1 | every hit except a counterable Ulamog (targeted cast trigger) |
| In response to an opposing counter on our spell | none | | **not offered anywhere**: the duel's counter war skips the holder's own objects (`OpponentResponses.cpp` `ExchangeMenu`: `if (t.gone \|\| t.ctrl == holder) continue;`) |

A Remand on an OPPONENT's spell reads none of these hooks. It comes from the response menus (`CounterOptions`,
`AnswerOptions`, `ExchangeMenu`) and the leaf's held counter (`PlayoutCounters`).

**Set-11 occurrences** (idea-cyclone's `remand_scan.py`, 83 Cyclone games, 4 distinct self-Remands):

| Case | Line | Under this prune |
|---|---|---|
| S11__Cyclone__EE__00 r6 seq 93 | Remand on a surplus free-cast Cyclone (Cyclone won r7) | **pruned** (surplus replacer) |
| AB__cPB__Cyclone__EE__00 r6 seq 109 | Remand rebuying a free-cast Curator of Mysteries (EE won r8) | **kept**: exception (a) |
| AB__ctl__Cyclone__Stompy__01 seq 118 | hand-cast Ponder + Remand at r8 (Cyclone won) | **pruned** (rider) |
| AB__cIW__Stompy__Cyclone__01 seq 109 | hand-cast Brainstorm + Remand at r8 (Cyclone lost) | **pruned** (rider) |

## 2. The prune: mechanism

`MTG_DUEL_CYC_SELF_REMAND` (heurarm slot `DUEL_CYC_SELF_REMAND`, **DEFAULT OFF**). It lives in `CycloneDuel`, so it applies
wherever that provider searches: Cyclone's own votes, and every forecast game that plays Cyclone's turns with it. Set 11
puts 38.8% of all CPU in "forecasting Cyclone" (spd-prunecyc section 1.1). When on:

* `CycloneDuel::AdmitRemandRider`: the goldfish answer, then refused. A hand cast is never Cyclone's free cast, so no
  exception applies. The plain cast of X stays offered. `AdmitRemandOnlyCast` asks this hook, so it is refused as well.
* `CycloneDuel::AdmitRemandOnRemand`: the goldfish gate (the ceiling on A), then refused. A is a Remand, never a cycler.
* `CycloneDuel::AdmitRemandOnFreeCast`: the surplus prune (its own lever), then the goldfish rule, then refused unless
  **exception (a)** holds.
* The take and the decline of a walk hit (`FreeCastTakeDominated`, `TakeFreeCast`) are untouched. So are "do nothing
  more" (the idle pass) and the plain cast of every card: the prune only removes a Remand added on top of a cast.

The rule is in `src/ai/duel/SpdPrunes.h` (P4), the wiring in `src/ai/duel/CycloneDuel.{h,cpp}`, and the census is
`[spd-prune-census-remand]` under `MTG_DUEL_PRUNE_CENSUS=1`.

### 2.1 Exceptions (each is a reopen: the Remand stays offered and searched, never forced)

* **(a) A Cyclone-cast draw cycler (the USER's "good use").** The walk hit has cycling that draws
  (`cycling_cost` present, not `cycling_is_channel`, no `cycling_search_subtype`; read from card data, never names) and
  is not a SURPLUS replacer. Back in hand it cycles again under the live Cyclone, so the deck gets another walk. In this
  list that means **Street Wraith** (free, 2 life) and **Curator of Mysteries** ({U}).
  * **Unpredictable Cyclone is itself a cycler, but I excluded it when it is surplus (one is already ours).** Cycling a
    Cyclone walks to the next **artifact**, and the only artifacts in the list are Cyclones. So the rebuy buys a walk
    to another Cyclone, or past the rest of the library if none is left. This is exactly the set-11 seq 93 line and
    the old `MTG_DUEL_CYC_SURPLUS_REMAND_PRUNE` case. A Cyclone hit is effectively always surplus, because the walk
    needs a Cyclone on our battlefield. **USER question Q1.**
* **(b) Recast by mana (USER 13:35Z + 13:40Z correction).** An opposing counter targets our spell, and its controller
  has enough untapped mana to **hard-cast** it again (`SpareUntappedMana(opp) >= printed MV`). If so, Remanding the
  counter would only delay it, whereas Remanding our own spell returns it to our hand, makes the counter fizzle to the
  graveyard, and draws us a card. An alternative-cost recast (Force of Will's pitch, etc.) does not count. The mana
  total is colour-agnostic, which is optimistic: it reopens when in doubt.
* **(c) Fizzle the rider (USER 13:50Z).** An opposing counter targets our spell, carries value beyond the counter, and
  has our spell as its **only** target. Remanding our spell makes every target illegal, so the counter does not resolve
  at all (CR 608.2b) and its rider is lost. Cases:
  * Dismiss (draw) fizzles.
  * Cryptic Command with counter + draw fizzles (the draw is untargeted).
  * Cryptic Command with counter + bounce does NOT fizzle: the bounce keeps a legal target, so (c) is shut.
  * Archmage's Charm has a single mode, so it has no extras when it counters.
  * An unpinned modal cast (empty `ModalPlan`) reopens, because the modes are unknown there.
  * Extras and targets are read from the counter's params (`draw`, delayed draws, `untap_lands_on_resolve`) and from the
    cast's chosen modes (`ModalPlan`), never from names.
* (b) and (c) are independent ORs (`spdprune::SelfRemandReopenVsCounter`). **Neither has a site today** (section 1,
  last row). `CycloneDuel::CounterFactsOf` and the predicate are built and unit-tested, so whoever adds "Remand our own
  spell in response to a counter" to the exchange menu consults them. In the current 5-deck set the point is moot: the
  only counter-like cards facing Cyclone are Merfolk's Vodalian Hexcatcher (an activated ability with a {1} tax) and
  Sink into Stupor (a bounce, not a counter). Both matter for the next set: Delver Counterspell runs Counterspell,
  Dismiss, Cryptic, Memory Lapse and Spell Pierce; Indestructible Control runs Memory Lapse, Force Spike and Spell
  Pierce. **Engine gap, stated:** offering a counter at the holder's own stack object is a completeness change to
  `ExchangeMenu` (design only here, section 5).

Candidates I considered and did **not** make exceptions (so the prune removes them):

* Remand as a cantrip on our own uncounterable Emrakul hit. It spends our only counter as a 2-mana "draw a card".
* A Ponder/Brainstorm rebuy against a deck with no Remand targets, e.g. Stompy, where a held Remand "slows" little.
  The USER's rule covers "most other cases". This is left for the census/A/B to show, not pre-emptively exempted
  (**Q2**).
* Saving a spell from a non-counter answer. Nothing in the pool answers a spell on the stack except counters, and
  Merfolk's Sink into Stupor already returns it to hand.

### 2.2 Folding `MTG_DUEL_CYC_SURPLUS_REMAND_PRUNE`

The new prune supersedes it: with `MTG_DUEL_CYC_SELF_REMAND=1`, every surplus-Cyclone take-and-Remand is refused,
whatever the old lever says. I kept the old lever and did not delete it, because it is a strict subset the USER has
already been asked about (idea-cyclone Q2 / FIX-QUEUE #21). **Recommendation:** if the USER adopts
`MTG_DUEL_CYC_SELF_REMAND`, delete `MTG_DUEL_CYC_SURPLUS_REMAND_PRUNE` in the same change (the CLAUDE.md "delete, don't
lever" rule). Until then the two are independent and both OFF.

### 2.3 Interaction with spd-prunecyc P2 (take the free cast)

P2 drops the decline pin and leaves the take-and-Remand pin alone. With both on, a walk under a held Remand emits `take`
plus `take-and-Remand`, and the second only when some library hit is a non-surplus draw cycler (the seed's
`remand_ok` scan asks `AdmitRemandOnFreeCast` per hit). A walk whose only hits are Eldrazi or a Cyclone emits `take`
alone. The two compound.

**P2 add-on (USER ~14:05Z, recorded in duel-spd-prunecyc.md Q2):** *"I can't think of any reason to decline honestly ...
Maybe an example could be something weird with Confusion in the Ranks, but even then I would usually rather cast my
creature"*. This adds confounder **C3**: a control-exchange watcher (`enters_exchange_control_shared_type`) on either
battlefield keeps the decline pin. The census tag is `fc_reopen_exchange`. P2 stays OFF pending its census and A/B.

### 2.4 Soundness class

This is a **lossy provider prune** that needs the USER's OK: a Ponder rebuy or an Emrakul-cantrip line becomes unfindable
at any budget. It restricts options only, so the search still branches over the rest, and it never touches the idle
pass (CLAUDE.md NO-GREEDY / "do nothing more").

## 3. Held-Remand valuation (Gap A, FIX-QUEUE #21)

* **Does the prune make the valuation fix unnecessary here?** For the self-Remand lines it removes (hand riders,
  Remand-on-Remand, non-cycler hits), yes: the search can no longer spend Remand on our own spell there, so an
  under-valued held Remand cannot pick those lines. This is the 12-31 pattern in reverse (prune first, because the USER
  ruled on the line), and it is consistent with *"Most other cases you should be able to hold it"*.
* **Where Gap A still matters:**
  1. **Inside exception (a).** Remanding a Cyclone-cast Street Wraith or Curator still spends the Remand, and the search
     weighs that against holding it with the same under-valued held Remand. The AB__cPB seq 109 Curator rebuy, in a lost
     game, is the live example. Before adopting, re-run that spot under the prune with `MTG_DUEL_CYC_REMAND_RANK=1`.
  2. **Remand on an opponent's cheap spell versus holding it for a threat** (a 1-drop elf against a later Natural Order
     or Opalescence). This is the ordering `MTG_DUEL_RETURN_COUNTER_TOP` (the USER's 12-22 Q10 "top threat, prefer
     costly") covers at the leaf. A root-side held-Remand value would cover it in search.
  3. **Put-back / discard keep rank** (`MTG_DUEL_CYC_REMAND_RANK`, OFF, USER-owned).
* **Design (not built):** a held-counter term at the horizon leaf for Cyclone. While the opponent's public list holds
  Remand targets (`RemandTargetsInList >= kRemandTargetCopies`), credit an untapped {1}{U} plus a Remand in hand with
  the expected tempo of one Remand on the top forecast threat. That means reusing `ReturnCounterThreatScore`, with no
  new estimator. It is a budget-neutral leaf term, so it needs a held-out A/B on the Cyclone pairings. It is not trivial
  because the duel leaf's counter policy (`PlayoutCounters`) already spends the Remand inside the playout, so double
  counting has to be ruled out first. Recommended only if the census shows exception (a) lines losing.

## 4. Unit tests (`test/unit/test_spd_remand.cpp`, in `mtg-test`; not built here)

* The lever defaults OFF. A draw cycler is read from card data (Street Wraith, Curator and Cyclone yes; Ponder, Remand
  and Emrakul no).
* Exception (a): Street Wraith and Curator are kept. A surplus Cyclone and Emrakul are not.
* Lever ON: Ponder and Brainstorm riders are refused. Street Wraith and Curator free-cast Remands are kept. Emrakul and a
  surplus Cyclone are refused. Remand-on-Remand and the Remand-only cast are refused.
* Lever OFF: every hook answer equals `CycloneProvider`'s, over ten cards, with and without a Cyclone out.
* Take and decline are untouched: `FreeCastTakeDominated` and `TakeFreeCast` give the same answers ON and OFF.
* A Remand on the opponent's spell is untouched: the leaf's held counter still Remands EE's Opalescence with the lever ON.
* (b): Counterspell with 2 untapped Islands opens, with 1 it does not. Force of Will (pitchable, MV 5) does not open.
  Nothing opens when the counter is not aimed at our spell.
* (c): Dismiss opens; Counterspell does not. Cryptic with counter + draw opens; Cryptic with counter + bounce does not.
* P2 C3: Confusion in the Ranks on either side reopens the decline.

## 5. Validation plan

1. **Census** (`MTG_DUEL_PRUNE_CENSUS=1`, prune OFF, log only). Run it on the set-11-like Cyclone pairings (Cyclone vs
   EE / Stompy / Merfolk / MBurn, both seats), pooled into the next scheduled duel batch rather than a batch of its own.
   Read `sr_rider_cut`, `sr_fc_cut`, `sr_fc_kept` and `sr_chain_cut` per game. Pair the search-side cost with the
   per-move cost from `scripts/duel_move_cost.py`, comparing moves whose root held a Remand against the rest.
2. **The 4 repro spots** (section 1), replayed with the prune ON. Expected:
   * seq 93: no surplus-Cyclone Remand.
   * seq 118 and seq 109 (Stompy): the Ponder/Brainstorm rider is not on the menu, and the held Remand is then used on
     the opponent or kept.
   * AB__cPB seq 109: the Curator Remand is still offered. Check what the search picks with `MTG_DUEL_CYC_REMAND_RANK`
     off and on (Gap A item 1).
3. **A/B**, one pooled batch with both arms via the manifest `heurarm` field (`MTG_DUEL_CYC_SELF_REMAND` 0 / 1), on
   held-out seeds:
   * Measure win % per Cyclone pairing, both seats, sized to the effect. The line occurs about 4 times per 83 games, so
     the quality effect is small and the A/B is mostly a safety check.
   * Also record wall time per move for Cyclone-side and forecasting-Cyclone moves.
   * Bar: every pairing net >= 0 on win % (the USER: *"+1 is not neutral. 0 is neutral."*).
4. **Any loss (or lost game that flipped):** run a DPE / d8 b0 check on the flipped games.
   * If the best line was a pruned self-Remand that a player without knowledge of hidden cards would play, root-cause
     it (12-22 rule). The fix is either a new exception or a Gap A valuation fix.
   * A win that needs knowledge of hidden cards is not a regression.
   * Confirm any loss on a second seed set before acting (variance), and check the opponent's response (USER 12-22:
     *"The bug is not always for the current player."*).
5. **Forecast coverage check:** in a census run, confirm that the `sr_*` counters move inside forecast games. Split by
   `bindlog::t_in_forecast` if needed, or run a single-game trace of an EE-vs-Cyclone move.

## 6. Risks

* Exception (a) can keep a poor Curator rebuy (Gap A). The prune does not make it worse than today.
* Excluding the surplus Cyclone could lose a rebuy-as-removal-insurance line (USER item 6's "extra cyclone to mitigate
  removal"). Taking the second Cyclone is still searched, and that line gives the same insurance on the battlefield.
* (b)/(c) are inert until the exchange menu offers own-object counters. If that site is added without consulting
  `SelfRemandReopenVsCounter`, the prune would not even see it (the hooks above are not asked there). Whoever adds the
  site must route it through the prune.
* `SpareUntappedMana` is colour-agnostic, so (b) may reopen when the opponent lacks the colour. That is the safe direction.

## 7. Files

* `src/ai/duel/SpdPrunes.h`: P4 rules (`SelfRemandHit`, `SelfRemandKeepFreeCast`, `CounterFacts`,
  `SelfRemandReopen{Recast,Fizzle,VsCounter}`), the `sr_*` census, and P2's C3 (`TakeFacts::exchange_watcher`,
  `fc_reopen_exchange`).
* `src/ai/duel/CycloneDuel.{h,cpp}`: `SelfRemandOn`, `DrawCycler`, `SelfRemandHitOf`, `CounterFactsOf`,
  `SelfRemandCut`, the `AdmitRemandRider` / `AdmitRemandOnRemand` overrides, `AdmitRemandOnFreeCast` extended, and
  `TakeFactsOf` C3.
* `src/ai/HeuristicArm.h`: slot `DUEL_CYC_SELF_REMAND` (appended).
* `test/unit/test_spd_remand.cpp` and `CMakeLists.txt`.
* `docs/design/duel-spd-prunecyc.md`: Q2 answered, C3 added.
* Syntax check: `build/scratch/spd-remand/syntax.out` (DONE marker `build/scratch/spd-remand/DONE`).

## 8. Questions for the USER

* **Q1. Should a Cyclone-cast SURPLUS Unpredictable Cyclone count as exception (a)?**
  * Cyclone is a cycler, so a literal reading of "remanding cyclers when they are cast by Cyclone" includes it.
  * But cycling a Cyclone only walks to the next artifact, and the only artifacts in the list are Cyclones. So a
    rebuy buys a walk to another Cyclone, or past the whole library if none is left.
  * The rebuy does keep a Cyclone safe in hand against removal. Taking it onto the battlefield is still searched, though.
  * This is the set-11 S11__Cyclone__EE__00 seq 93 line, and the old surplus prune's case.
  * **My default (built):** excluded, so it is pruned. Say if you want surplus Cyclones kept as a Remand target.
* **Q2. Should there be an opponent-aware exception for a hand-cast cantrip rebuy?**
  * The case: against a deck whose list has no Remand targets (no nonland card of MV >= 4, no lock piece), allow a
    Ponder/Brainstorm + Remand rebuy.
  * Against such a deck, holding Remand "to slow the opponent" buys little.
  * Set 11's only Stompy-side rebuy (AB__cIW seq 109) came in a lost game.
  * **My default (built):** no exception, so it is pruned. I will revisit only if the A/B shows a loss on a creature
    pairing.
* **Q3. Adoption.** Once the census, the A/B (every Cyclone pairing net >= 0 on win %) and DPE on any flipped game are in,
  should `MTG_DUEL_CYC_SELF_REMAND` default ON, with `MTG_DUEL_CYC_SURPLUS_REMAND_PRUNE` deleted at the same time?
  **My default:** yes, if the data is clean. It stays OFF until then (12-22 rule).
