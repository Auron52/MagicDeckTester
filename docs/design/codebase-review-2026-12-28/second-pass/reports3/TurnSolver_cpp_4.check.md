# Check of TurnSolver_cpp_4x.md and TurnSolver_cpp_4y.md

Line numbers are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named. Nothing was built or run. "Deck X holds card Y" comes from
the top-level lists in `decks/` of the shrines-rb worktree (archived lists not counted) plus `cards.json` in the snapshot.

**Result.** All 24 findings point at real code; none is refuted. Fourteen stand as written (some with an added fact) and ten need a correction. Three corrections change what to do:

- **4y-7:** the Phenax comparison is a recorded USER policy. Do not remove it.
- **4x-3 and 4x-1:** no current deck can show either bug, so neither needs an A/B and both drop to low value.
- **4y-1:** the suggested live cases are wrong for Rolling Earthquake. The best live case is a different one: Green Sun's Zenith after a land Aura.

A keyword search of the merged lists found none of these already recorded, except where the reports say so themselves.

## Report 4x

### 4x-1. Chandra's nested cast: CORRECTED (hybrid half real, rest narrower, latent)
- **Confirmed.** The encoder (49671-49712) drops `hybrid_count/pair`, and `ChandraPaidCastOptionPayable` (173731) judges the rebuilt cost. A hybrid
  card that only its second colour can pay is therefore refused.
- **Phyrexian and two-brid are not affected.** `Card.h:271-295` says the payer never sees those pips: enumeration has already stripped them, and
  `phyrexian_life` and `twobrid_colored` are both encoded.
- **Missed field:** `snow_pips`. Losing it goes the other way: a {S} pip becomes plain generic, so an unpayable cast can be offered.
- **Effect 2 is mostly impossible.** The nested board's hand holds only the revealed card (58185-58186). A pitch card, a Remand or a trick aimed at
  another hand card needs a second card. Emerge and awaken remain possible.
- **Reach: none today.** Midrange Burn is the only deck with this Chandra. It has no hybrid, snow, emerge or awaken card. **Value** low. Do the small fix with its test.

### 4x-2. Post-combat tail key: CONFIRMED (latent)
- `M2TailActionKey` hashes kind, name and `sac_source_id` only. The Eye's activation is deferred (`DecisionProviders.cpp:89844`) and carries its target in `tutor_target`.
- The narrowing always leaves one target and withholds fail-to-find, so it cannot show at defaults. `MTG_UNPRUNE=tutor` also opens it, not only `MTG_UNPRUNED`.

### 4x-3. Saproling Burst projection: CORRECTED (real, but no deck can show it)
- **Confirmed.** `cda_gain` is in the three peaks and in none of the four damage functions, and only three landmarks are tested against the optimistic read.
- **Reach.** The Mycotyrant is the only card with `pt_equals_creatures_you_control_subtypes`, and it is in **no** current deck. The Fungus list does not hold it.
  So "can move Fungus" is wrong for the missing term: `cda` is 0 there. No A/B is needed for that part. A unit test is enough.
- The second part (a third scan for a kill between the landmarks) does not depend on that card. It **can** move Fungus and does need an A/B.
  It also widens a menu whose shape the USER ruled on, so report it to them first.
- **Value** low for the term; medium at most for the scan.

### 4x-4. Condemnation filter: CORRECTED (the copies already disagree)
- 231 lines and 88 comment lines recounted: correct.
- "They agree today" is wrong. The real test requires `from_hand` (51037); the histogram (51025) and the probe (50996) do not. With a castable library top
  or exile card, the histogram counts `g_wn_reached` for a card the rule never judges. This strengthens the case for one verdict function.
- The probe is also missing `BpPlanMadeACast` and the tail exemption. The histogram's extra `BpSiteAddedMana` test is harmless: `BpSlotIsAfterSite` starts with it (7331).
- `MTG_CONDEMN_WHO` has a **third** reader at 129541, for lands. Move all three together.

### 4x-5. Stamping in a destructor: CONFIRMED
- Read in full. The loop body has about 240 `continue;` statements, some of them inside inner loops. The process ends only if the body throws **and** the
  destructor then throws; both throws are "no definition" errors, so this is a structure problem and not a live crash.
- `ManaPayment.cpp:5105` does test `tooth_and_nail`, as stated.

### 4x-6. Evoke fold list: CONFIRMED (latent)
- `SelfSacHasDeathPayoff` also has the Lurrus and reanimator clauses. Landfall Elementals is the only deck with Foundation Breaker, and it has no such card.
- When sharing the predicate, leave out that function's tests on the dying creature itself (persist, undying, its own leave trigger), or pass its definition in.

### 4x-7. Madness check: CONFIRMED, cost unmeasured
- The board part (`MadnessFanCosts`, `MadnessBooksBoard`, `MadnessConvokeContention`) does not read the selection. The fast path calls it only at marked positions
  (23623), so the saving is for selections holding a madness discard of a convoke creature. Vampires is the only madness deck.
- The Orchard copies run only for the two providers that override `RestrictsSelectedPrefixActions` (Hinata and Stuffy Doll). Low value there.

### 4x-8. Shared count-vector walk: CONFIRMED
- Same recursion, order and slot filling. `MTG_STEAL_REC_PRUNE` occurs only at 47883-47885 and in `vampires-search-cost-2.md`. Its off side reaches only leaves that fail `left == 0`.
- The two leaves also store different extra fields (`lost_pw` and `arrivals` against `cost`), so the callback must build the whole record.

### 4x-9. Ripple menus: CONFIRMED
- `caps` is `{ -1 }` (48352) and is never extended. Only `ShadowbornProvider` overrides `RippleFixed`. Five test files return `false` (int1, 2, 3, 5, 9).
- Keep the second part as a question: the comment at 48227 names `MTG_UNPRUNED` as the remaining user of these menus.

### 4x-10. Land-Aura fold: CONFIRMED
- The code keeps up to `keep` members per class. The comment, the design document and the message of commit 7a4c517f3 all say one. The same commit added both the text and the
  loop, so the mismatch dates from day one and is not a later change of mind.
- **Correction to the reach.** `keep = 1` is not limited to Fungus and Eldrazi Displacer Flicker. Wild Growth or Utopia Sprawl is also in Accomplished Alchemist, Beasts, Bruna, Buyback,
  Cipher, Enchanted Evening, Green Stompy, Jumbo Cactuar, Sea Creatures, Shrines and Triple Triad. The A/B must cover the decks that move.
- `alchemist-untap-loop.md:138` prices the one-per-class fold at 3.7x and says it was "surfaced to the USER, not adopted". So `keep = 1` is an open USER item. Fix the text now and ask about the code.

### 4x-11. `OptimisticTurnMana`: CONFIRMED
- The two comment blocks contradict each other, and one land drop is credited.
- The live reader is the madness gate (49105), so only Vampires is affected.
- **Extra:** the forward declaration at 45131 is unused. Every caller is below the definition at 45757. Delete it.

### 4x-12. Comments and repeats: CONFIRMED
- Checked: 45133, 46116, 46553, 46336, 51437, the eleven-term test, the three Saproling tests, the graveyard search and the colour letters. All are as described.
- `g_search_candidate_enum || g_condemn_root_turn < 0` is on 35 lines of the file, not 8. Name it once for all of them.

## Report 4y

### 4y-1. Twelve X sizings: CORRECTED (pattern confirmed, live cases replaced)
- **Confirmed** by reading Ballista, Finale, Chord/Zenith, tuck, Earthquake, Exsanguinate, Revelation, Genesis Wave, draw X, burn, tricks and multikicker. The credits differ as the table says,
  and Finale and Chord/Zenith do omit `XSpellUnabsorbedReduction`.
- **Rolling Earthquake has no live gap that I found.** Prevent Damage is its only deck, and it holds no nonland mana rock, ritual, land Aura or mana creature.
- **Best live case: Green Sun's Zenith in Jumbo Cactuar.** The deck has 12 land Auras and four Zeniths. Finale credits an Aura cast first; Zenith, one branch below, does not. The subset check
  already credits such Auras (15784, 15906), so the credit would be usable.
- **Second case: Zenith in Walls.** Overgrown Battlement grows with each defender cast first. Revelation and Genesis Wave use `DorkGrowthXPotential` for that; Zenith does not.
- **Third: Stroke of Genius in Accomplished Alchemist** (Wild Growth, Utopia Sprawl).
- **Not enough by itself in Jumbo Cactuar.** `PutTargetPolicy` (`DecisionProviders.cpp:39592`) chooses the allowed targets from the mana available **before** the Aura. Below 7 mana it allows only
  Arbor Elf, so a larger X still could not name Surrak or Cactuar unless two tutors or Cactuar are in hand. Finale has this gap today. That list is deck policy: raise it with the USER.
- **Tuck** is not cast autonomously by default (51880), so its row has no effect on play. The {X} trick row has no live deck (Luxurious Libation).
- **Value** medium to high. Do Zenith first. No failing game was constructed.

### 4y-2. Same-target keys: CORRECTED (keys incomplete, almost no reach)
- **Confirmed.** None of the three keys reads attachments; the Guardian key also lacks token-ness and `charge_counters`.
- **Reach.** Among current decks, only Stuffy Doll holds both a `solo_target_trick` and an Aura or Equipment (Loran's Escape, Guilty Conscience).
  Melira Pod (Guardian) and Pirates (Larcenist) hold neither Auras nor Equipment. **Value** low.
- **Open question answered.** `CastTriggerTargetFoldKey` does cover attachments: it calls `LandfallTargetFoldKey`, which refuses any permanent with something attached (`SpellEffects.h:14139-14152`).
  It also refuses any temporary bonus, damage or charge counter, so tricks after a first pump would no longer fold. For tricks, use the full key or add an attachment part to the present one.
- All three loops look only at our own permanents, so no controller term is needed here.

### 4y-3. Finale below X = 10: CORRECTED (fold sound, size overstated)
- The effect at 10 is confirmed (`SpellEffects.h:44802`), and the fold is sound.
- **Size.** Jumbo Cactuar has 5 distinct creatures, not 15, and its provider allows only Arbor Elf, Surrak and Cactuar. At most turns the list is `N`, `Z` and Arbor Elf per X: about 3 per value of X,
  so roughly 30 variants against 3 or 4. The "90 instead of 15" figure applies only with the tutor prune off.
- **Value** low to medium. The change is still small and worth making.

### 4y-4. Tooth and Nail pairs: CORRECTED (size about ten times too high)
- The structure is as described, and there is no cost test.
- **Size.** With 5 distinct creatures the library gives about 20 sets, not 121, and mode 2 gives a few hundred candidates, not 1,900. The waste is mainly in the pair loop, which runs over
  **copies** (up to 15 cards, 105 pairs), building two strings and a key each time. Remove duplicate names first, keeping a count of 2.
- The provider filters only mode 2. **Value** low to medium. Profile first.

### 4y-5. `ap.hand[i]` with `i == -1`: CONFIRMED (latent)
- A search of the stretch finds only 52003 and 55580 without a guard. The Exsanguinate branch also ignores `mana_waived`, and `StampSource` then sets the cost to additional costs only.
- The free-cast fault does not need the card on top: `FreeHandOrTopCastSourceNumbers` also adds **hand** cards (50770). So the unpaid large X needs only a free-cast permanent.
- No current deck pairs these cards with such a permanent.

### 4y-6. Strive ceiling: CONFIRMED
- Twinflame is in no current list, and the audit document says the switch waits for a deck. Waiting is right. The shadowed `mana_ceiling` can be renamed now.

### 4y-7. Phenax: CORRECTED (the comparison is a USER policy)
- The report says it found no record of the comparison. `docs/design/analysis-gods.md`, "Branching and RSS continuation", has one: "The user's revised policy is `MTG_GODS_PHENAX_MASS=1`: offer one autonomous
  opponent-mill activation that taps all eligible Gods **only when its projected finish beats combat**."
- So "always offer it" would overturn a user decision. It is not an agent's change.
- **What remains.** The arithmetic sits in `CollectActions` (56336-56345), while the rule belongs in `GodsProvider`. Move it there with play unchanged. `MTG_UNPRUNED` already reopens the full menu.
- The two estimate weaknesses (unchanged attackers, Gods added later) are fair to mention to the USER. **Value** low. **Effort** S.

### 4y-8. Unfolded fans: CORRECTED (rows real, conditions added)
- Checked Fleshbag, Boros Charm, clone, Expropriate, awaken and Surgical: all are one variant per object, as stated. Live decks: Zombies, Modern RW Burn, Merfolk, and Extra Turns (two rows).
- **Clone.** `MerfolkProvider::CopyCreatureCandidates` only orders the list; its comment says every target stays visible. An identity fold respects that.
- **Boros double strike.** The loop also offers the opponent's creatures. For a passive opponent that is dominated by any own target, so it can be dropped for the search, as `CastTriggerTargetClasses` does.
- **Fleshbag** also emits one variant per hand creature card; fold equal names there too, minding staged copies.
- **Awaken.** Copy the bounce-land exclusion of `FoldInterchangeableAuraHosts`, not only its key.
- I did not check whether a later pass already merges these plans, so the saving is unknown. **Value** low to medium.

### 4y-9. Split and shared base: CONFIRMED
- Recounted: 5,021 lines, 1,542 comment lines, 50 constructions. My count of repeats in 51360-55250 is 22 for `spell_cost` and 31 for `EvalCard` (the report says 26 and 30). The point is unchanged.
- `is_noncreature` defaults to **true** (`TurnSolver.h:970`), and the clone and Champion branches leave it so although both cast creatures. That is wrong data, not only drift.
- **Effect.** The subset check bills those casts against the noncreature mana pool (75433, 105542). That pool leaves out `creature_mana_only` sources (4099), so a clone that only such mana can pay would be refused.
- **Reach: none today.** Merfolk (Phantasmal Image), Merfolk Turns, Red Elementals and Breaching Dragonstorm hold no such source. Cavern, Courtyard and Unclaimed Territory are a different flag,
  and they still count in that pool because `MTG_CCO_NONCREATURE_POOL` is off (4079). With that switch on, Merfolk would lose targeted Image casts.
- Set the field to false in both branches, as its own step.

### 4y-10. Dead code: CORRECTED (one row incomplete)
- **Tutor axis:** confirmed. `TutorAxisResolveMode()` is only `TutorAxisResolveEnabled()` (35434), and the other conditions at 53046 and 53198 are the same.
- **`mana_waived` tests** at 54149 and 54151, the shroud test, and the Garth row: confirmed.
- **Devour trace:** there are two more readers, 162794 and 163258. At 162794 it is also a condition: when set, it forces the full plan list instead of the lazy one. Remove all five sites together.

### 4y-11. Limits and small costs: CONFIRMED
- The replicate cap, the X = 20 loop and the scry limit are as described. The scry limit cannot bind today: the largest `cast_scry` in `cards.json` is 2 (5 orders), and 126 is first passed at 5 (326). An assertion is enough.

### 4y-12. Pattern sites and comments: CONFIRMED
- Checked 52656, the loyalty table and its final `continue`, the misplaced bestow comment, and the "lossless" claims.

## Not checked
- Whether later plan passes already merge the duplicates in 4y-8.
- Any run-time cost. No finding on speed has a measurement behind it.
- The line-count estimates, except where a recount is given above.
