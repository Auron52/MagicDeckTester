# Review: MANA PAYMENT

Analysis only: no build, test or game was run. Labels: **READ** = seen in the code. **RECORDED** = a number already in
a commit message, doc or committed report. **INFERRED** = reasoned from the code, not run. Nothing here was measured by
this review.

Line numbers are the shrines worktree at 934f52e2f, in `src/ai/TurnSolver.cpp` unless a file is named. The payer is in
`src/ai/ManaPayment.cpp` and `src/ai/LinePayProbe.cpp`, its backtracker in `src/core/SpellEffects.cpp`.

Terms used below:
- **Filter walk**: `SubsetPayableWithFilters` (13534-14036). Pays a set of actions on a scratch board, producers first.
- **Sequenced walk**: `SubsetPayableSequential` (about 15380-16785). Pays them in cast order.
- **Prepay**: `BatchPrepayMainCasts` (from 80087). Pays the whole turn's casts in one solve.
- **As-executed check**: `SubsetPayableAsExecuted` (14215-14284). Prepay, then the filter walk.
- **Line payer**: re-pays earlier casts differently when a later one cannot be paid. Inside the walks it is "pass 2".
- **Apply**: the code that really pays and casts (AIEngine and `ApplyPlanDirect`).

## Short answer: can the duplicated answers be reduced to one?

Yes in design, but only in stages. The line-payer plan (`docs/design/line-payer-plan-2026-12-24.md`) already names this
as its step 2 and lists it as not started. What this review adds:
- the two walks and the apply still differ on six rules (table in item 5), so they can disagree on the same line;
- one of those differences switches off the line payer inside the walks (item 1);
- a safe order for merging them (item 5).

Replacing every walk with a full line replay is not the way. The plan tried it and dropped it (RECORDED: +235% on Sea
Creatures, +9,550% on Jumbo).

## Ranked recommendations

### 1. Give every permanent a walk adds to its scratch board its own number
- **Kind:** bug (a payable line is refused, at any budget).
- **Evidence (READ):**
  - Pass 2 runs only after `NoteWalkPayFail`, which both walks skip unless `linepay::BoardNumbersUnique` holds (13834,
    15750). `LinePayProbe.cpp:1763` likewise declines a board with "duplicate-numbers".
  - c05e805bc numbered land Auras only (`NumberWalkAura`, 13518). Everything else is still added with number 0:
    - filter walk: creatures and devotion or enchantment growers for a scaled land (13837-13867), new rocks and land-tap
      sources (13884-13892);
    - sequenced walk: most of the `joins_for_mana` group (rocks, reducers, haste givers, growers; 15985-16075), and Lens;
    - both: permanents an ETB puts in (`PushEtbPutPhantoms`, 9552).
  - So two such casts in one line turn pass 2 off for the rest of it. The apply uses real card numbers, so its line
    payer could still have paid.
- **Decks with the shape** (READ from lists; how often it bites is INFERRED): Shrines itself (two Shrines with Serra's
  Sanctum up); Goblins and Merfolk Turns (Three Tree City plus two creatures); Beasts and Black Drain (Nykthos);
  Dragons, Hinata, Niv-Mizzet and Buyback (two rocks); Dragonstorm (two Ruby Medallions); tribal decks with two reducers.
- **Cost today:** missed lines. RECORDED (review-1227 `logs/payer-strands/report.md`, 51 decks): refused-but-payable cases
  stayed at 145 light / 147 heavy while dropped casts fell 29 to 6 and 18 to 4. How many of those are this cause is not
  known.
- **Change:** one helper for every permanent added to a scratch board. Use the hand card's real number when known, else
  a base plus the action's index, so a restarted walk gives the same number. Replace `NumberWalkAura` with it: that one
  numbers by battlefield size, which can repeat if a permanent leaves between two Auras (INFERRED, narrow).
- **Benefit:** fixes the whole class rather than one card type, and makes step 2 possible.
- **Risk:** changes play and ground truth. It can only admit more lines, each paid by the real payer. More pass-2 runs
  cost time; `LinePayProbe.h:229-233` gives that as part of why such boards were skipped.
- **Effort:** S.
- **Verify:** unit test with Serra's Sanctum up, two Shrines, and a third spell payable only by re-paying the first.
  Re-run the payer-strands census, then a held-out A/B on the decks above with work units reported.
- **Conflicts:** shrines-analysis edits the same lines; do it there or right after it lands.

### 2. Pay an ability as an ability in the filter walk
- **Kind:** bug (an unpayable line is admitted).
- **Evidence (READ):**
  - The walk sets `for_creature = def && def->card.IsCreature()` and the spell-subtype scope from the card, without
    looking at `a.kind` (about 13778).
  - Every collected action has `def` filled in (63454), abilities included. A creature's ability is therefore paid as a
    creature spell.
  - The apply pays with `for_creature=false`, and for sacrifice outlets under the creature-ability scope (96068-96078).
- **Path that reaches it:** Goblins with Three Tree City, Cavern of Souls and Siege-Gang Commander out, where Cavern is
  the only red source.
  1. The action is marked noncreature, so the flat pool refuses {1}{R}.
  2. The untapped City counts as a filter source (17824), so 106381 asks the filter walk.
  3. The walk takes red from Cavern and says yes. The apply cannot, and drops the activation.
  - Pashalik Mons and Twinshot Sniper's Channel have the same shape. Bruna can reach it through Somberwald Sage.
  - I looked for an upstream check: only the human-play discard outlets have one. I did not trace every later gate.
- **Cost today:** a plan promising an activation that never happens uses search time and can be committed. No illegal play
  results. Frequency unknown.
- **Change:** set `for_creature` and the spell scope only for casts. For abilities use the scope the apply uses.
- **Risk:** changes play on the few decks holding both pieces. It removes only lines the apply cannot pay.
- **Effort:** S.
- **Verify:** unit test on the board above (walk says no; still yes with a Mountain added); phantom-plan census on Goblins.
- **Conflicts:** same function as item 1. Do them together.

### 3. Use the fixed give-back in the main prepay too
- **Kind:** bug (payment quality).
- **Evidence (READ):**
  - c87f8e834 found that holding back one useless source can make the solve tap another useless one instead. It fixed this
    only for the first stage of the land-Aura solve (82262-82290), by also holding everything the solve left untapped.
    The charge-counter version (82598 on) does the same.
  - The general give-back (about 82500-82560) still holds the candidate alone. When triggered by excess mana or a scaled
    land it requires a strict subset of the old taps, so such a re-solve is rejected and the extra tap stays.
- **Example (INFERRED from the search order):** a bill of 3 with Sol Ring and Forests A, B, C, first solved as A + B +
  Ring. Holding A can return B + C + Ring, which is rejected; the same happens with B. Ring + B was enough.
- **Affects:** any deck with sources making two or more mana: Sol Ring, bounce lands, land Auras, Arbor Elf effects.
- **Change:** try "candidate plus everything left untapped" first, then today's pass. Put the three copies in one function.
- **Benefit:** a source stays up for a later cast, activation or attack.
- **Risk:** small play and ground-truth change. The first pass only releases taps. Adds up to one solve per candidate when
  it fails, so watch work units.
- **Effort:** S.
- **Verify:** unit test on the example; smoke; A/B on the multi-mana decks.
- **Conflicts:** shrines-analysis. Its commit is the model to follow.

### 4. Let the payment clean-up notice waste when floating mana was spent
- **Kind:** bug (payment quality).
- **Evidence (READ):** after each payment, `PayRefineAfter` (`ManaPayment.cpp:12398`) looks for a cheaper one using a
  subset of the same taps. Without a life, energy or scaled-land reason it looks only if two or more sources were tapped
  and the floating total went up. One floating mana spent beside one wasted tap leaves the total level, so it never looks.
- 87300df3f found this (RECORDED: seed 9102 T4) but worked around it only inside the charge-counter pass. The trigger
  itself is unchanged for every other payment.
- **Example (INFERRED):** one mana floating, a bill of 3, three lands tapped. One of the four units is left over, so the
  float is 1 before and 1 after, and the wasted land is not given back.
- **Affects:** any deck that pays with mana already floating: rituals, sacrifice-for-mana, untap effects, prepay leftovers.
- **Change:** compare mana made with the bill instead of float before and after. The scaled-land branch of the same
  function already computes this.
- **Benefit:** the clean-up's own test still keeps only a payment that is no worse, so it can only leave more untapped.
- **Risk:** changes play and ground truth. It also runs a costly step more often: RECORDED in
  `docs/design/blood-sun-pipeline.md` (about line 2080), it was 19% and 76% of wall in two profiles. Count the extra
  triggers and how often they find something before enabling it.
- **Effort:** S for the change, M with the cost check.
- **Verify:** unit test on the example; `MTG_PAY_REFINE_STATS` before and after; A/B on ritual and untap decks.
- **Conflicts:** none in the function itself; shrines-analysis edits its neighbour `SpareCounterAfter`.

### 5. Start step 2: make the two walks share one step, then one order
- **Kind:** simplification, and the root of items 1, 2 and 6.
- **Evidence (READ):** the same line gets different rules depending on who is asked.

| Rule | Filter walk | Sequenced walk | Apply |
|---|---|---|---|
| Cast order | producers first, then selection order (some growth and untap cases differ) | deck order, then payable orders | deck order plus order decider |
| Price | fixed when collected | recomputed live | recomputed live |
| "Still owed" total for the line | never reduced (item 6) | reduced after each cast | reduced after each cast |
| Creature abilities | paid as creature spells (item 2) | kinds it does not model are refused | paid as abilities |
| New permanents that count | rocks, Auras, growers, land-tap sources | also reducers, haste, taxers, Lens | everything |
| Numbers on new permanents | Auras only (item 1) | Auras and some hand cards | real |

  - The comment at 106352-106358 says the as-executed check "can only admit what the apply casts in full". That does not
    hold when the prepay declines, because the fallback is the filter walk, with its own order and prices.
  - Further checks sit in front: the flat pool, two colour checks, several supply ceilings, two order probes, and many
    provider calls into those probes.
- **Cost today:** RECORDED in the plan: about 32% of fix effort went to this area, with land Auras re-encoded at about 14
  sites and filters at about 10.
- **Change, in this order, each landed separately:**
  1. Items 1, 2 and 6, so the walks agree where they should.
  2. One shared function, "pay this action on the scratch board and apply its mana effects", used by both walks.
  3. As-executed check = prepay, then the sequenced walk in the apply's order. Retire the filter walk.
  4. Turn the gates in front into proven upper bounds that never refuse a payable line. Remove them one at a time, each
     with the census before and after.
- **Benefit:** a new mana card is taught once instead of at each site.
- **Risk:** changes play and ground truth. The main danger is cost, so keep a cheap bound and the memo in front.
- **Effort:** L (the shared step alone is M).
- **Verify:** for each stage, log every line where old and new answers differ and check each against the apply; work
  units per deck; held-out A/B.
- **Conflicts:** shrines-analysis, 1b2c10a03 on the shared branch, and any origin/wip branch editing the walks. Start
  after shrines lands.

### 6. Reduce the "still owed" total as the filter walk pays
- **Kind:** bug (two places differ).
- **Evidence (READ):** the as-executed check sets the line's total cost (`LineUnpaidCostScope`), but the filter walk never
  subtracts a paid cast. The sequenced walk (15760) and both applies (for example 90934, `AIEngine.cpp:8342`) do. The
  payer reads this total for tap-ahead colour, the scaled-land route and the land-Aura tiebreak.
- **Cost today:** later casts are paid as if earlier ones were still owed, so the verdict can differ from the real
  payment. Frequency unknown.
- **Change:** subtract each cast after it is paid. **Effort:** S.
- **Risk:** can change verdicts, so play, on lines using those three features.
- **Verify:** count changed verdicts across the suite, then the normal play-change flow.
- **Conflicts:** same function as items 1 and 2.

### 7. Do not re-solve the wrong problem after a two-stage payment
- **Kind:** performance, plus a missed give-back.
- **Evidence (READ):**
  - The mixed solve (81822-81988) runs only after the single solve of the whole bill failed, with no hold included.
  - The give-back afterwards is skipped only for land-Aura turns (`!aura_staged`). It re-solves that same whole bill with
    even more sources held, so it must fail every time. The charge-counter pass has the same guard.
- **Cost today:** when the give-back triggers, up to one failing search per tapped source, and useless taps are never
  released. Applies to decks with creature-only lands: Slivers, Soldiers, Merfolk, Knights, Vampires, Goblins, Elves and
  others.
- **Change:** first skip both passes after a mixed success. Later, give back within each stage.
- **Risk:** the skip should be byte-identical; stage-wise give-back changes play.
- **Effort:** S for the skip, M for the second part.
- **Verify:** smoke unchanged with fewer payment solves. Also check the Troyan staged solve (81760-81820), which looks
  similar; I did not confirm it.
- **Conflicts:** none beyond shrines-analysis in the same function.

### 8. One snapshot object for prepay rollbacks
- **Kind:** safety.
- **Evidence (READ):**
  - The rollback (battlefield, float, life, life-loss flag, energy) is copied by hand at each attempt.
  - The shared branch now also restores the graveyard at five places (review-1227 80693, 81274, 81398, 81469, 81686). The
    rollbacks added by c87f8e834 and 4ecdbb0ee do not.
- **Cost today:** none found. The deck needing it (Deathrite Shaman, Five Colour) does not use the new paths. A future deck
  could keep a graveyard change from an abandoned attempt.
- **Change:** one save/restore object used everywhere. At minimum, add the graveyard to the shrines copies when rebasing.
- **Risk:** none intended; must be byte-identical. **Effort:** S. **Verify:** smoke unchanged.
- **Conflicts:** direct overlap between shrines-analysis and 1b2c10a03. Handle it in that rebase.

### 9. Check whether the second payer question for land Auras is still needed
- **Kind:** performance (measure first).
- **Evidence:** 00d1cd8df asks the as-executed check after the sequenced walk says no, for land-Aura lines only.
  c05e805bc has since fixed the numbering that caused such refusals. RECORDED: 26,463 of 26,495 land-Aura walks fail on
  Shrines seed 103, and 122,052 of 122,129 on seed 121. Each failure that passes the new bound now pays for both.
- **Change:** count lines where the walk says no and the second check says yes. If zero after item 1, remove it. If not,
  each one shows a remaining difference for item 5.
- **Risk:** removal could lose lines if the count is taken on too few decks. **Effort:** S.
- **Verify:** count over all land-Aura decks, light and heavy. **Conflicts:** shrines-analysis.

### 10. Merge the separate supply ceilings
- **Kind:** simplification.
- **Evidence (READ):** `SpwfProvablySupplyShort` (12840), `SeqWalkProvablyShort`, the scalar ceilings in the
  `exec_feas_rescues` lambda (from 105930) and the new `AuraLineProvablyShort` (about 103170) each estimate the most mana
  a line could have. Each has its own exception list. The first had to be corrected for Arbor Elf and Accomplished
  Alchemist after it refused a recorded line (its comment, 2026-10-21).
- **Change:** one upper bound with one exception list, built from the newest. Also skip `AuraLineRefused` at once when the
  deck has no land Aura; today it scans the line for every deck.
- **Risk:** a bound that is too low loses lines. Keep the existing verify mode on during the change.
- **Effort:** M (the early exit is S).
- **Verify:** verify mode over the suite shows no payable line refused. **Conflicts:** shrines-analysis; part of step 2.

### 11. Count the cost of sparing charge counters
- **Kind:** performance (measure first).
- **Evidence (READ):** a payment that spends a counter is re-paid up to twice, plus refinement (`SpareCounterAfter`,
  `ManaPayment.cpp:12538`). The batch version can add about two solves plus one per tap. None of it is remembered.
- **Affects:** Shrines, Gods and Storage Lands only. Size unknown.
- **Change:** add a counter first; remember the result only if it is a visible share of payment work.
- **Risk:** none for the count. **Effort:** S. **Verify:** the counter on those three decks. **Conflicts:** none.

## The six fixed commits: where else the same defect can occur

| Commit | Class of defect | Elsewhere |
|---|---|---|
| c05e805bc | scratch permanents share a number | Yes, widely: item 1 |
| c87f8e834 | give-back swaps one useless tap for another | Yes, the main prepay: item 3 |
| 00d1cd8df | the walk refuses what the executor pays | Yes, reducers, ETB untap and haste lines get no second check: item 5 |
| 4ecdbb0ee | a counter spent without need | Not found elsewhere; its rollback lacks the graveyard: item 8 |
| 87300df3f | waste hidden because floating mana was spent too | Yes, every ordinary payment: item 4 |
| 934f52e2f | expensive walks repeated on hopeless lines | Partly: item 7 repeats certain failures; item 10 has the older bounds |

## For the USER to consider
- Whether step 2 (item 5) should be the next payment project. In the recorded census, refused-but-payable lines are now
  far more common than dropped casts, and single-card fixes have not reduced them.
- Not yet: the cast-order proposals (a) to (e), for casts dropped because of their order. They have no win-turn measurement,
  so they are agent work first (`open-proposals-traced.md`).

## Checked and found sound (READ)
- `AuraLineProvablyShort`: only relaxes the real rules, exempts human play, has a verify mode.
- `SpareCounterAfter` and `SparedPaymentDominates`: restore correctly and keep only a board that is no worse.
- Gemstone Mine: sacrificed by state-based actions, not in the payment, so sparing its last counter is right.
- Prepay handling of subtype-only mana (Giada), typed Cavern, Troyan's scope and Smokebraider.
- Graveyard restore in the per-cast payer. Treasure tokens get unique numbers. Rocks that enter tapped are not counted.
- The prepay's own creature test for scaled lands (about 82654) does check that the action is a cast.

## Already recorded; not proposed again
Full replay at walk sites and restart-resume (both dropped or parked); the walk-verdict memo (parked, about 0.5% CPU);
untap-ritual tap-ahead and mana doublers in the line payer; `MTG_EF_SCALAR_REFUND`. Library copies on scratch boards,
the fail-memo table and payment pricing are in `performance.md` (items 1, 3, 4).

## Limits
- Boards for items 1 to 4 were built from the code and never run. Write the unit test first in each case.
- Mana from triggers during a line got only a quick look (the Forbidden Orchard trigger scope in the prepay). No defect
  found, but do not read that as cleared.
- The EnumeratePlans colour gate is not guarded by the flat-pool result the way Solve's is. It may refuse lines that only
  a filter can pay. Not verified.
- Provider callers of the order probes were listed, not reviewed one by one.
