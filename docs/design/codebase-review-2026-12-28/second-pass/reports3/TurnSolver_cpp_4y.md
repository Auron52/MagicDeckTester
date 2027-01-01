# TurnSolver.cpp, second half of the unread stretches in 43613-58150

All line numbers are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named. Nothing was built or run, so cost and
play effects are reasoning unless a measurement is cited. Deck names come from a name search of `decks/` in the shrines-rb worktree.

**What this stretch is.** Lines 51360-56380 are most of the hand loop of `CollectActions`: about 45 card families, each turning one
card in hand into one or more `Action`s. Of these 5,021 lines, 1,542 are comment lines. There are 50 `kind = CastFromHand` assignments. The structure
is regular and most branches are sound. The problems are in three places: how the largest payable X is sized, how equal targets
are folded, and a few fans that are wider than they need to be.

## Findings

### TurnSolver_cpp_4y-1. The largest payable X is worked out twelve ways, and some ways hide lines
**Theme** bug. **Value** high. **Where** the table below.

Each {X} or repeat-cost branch computes "how much could this turn pay" itself. An X left out here is never offered at any budget.
Later payment checks only reject; they never add. So a missing credit breaks the "findable at large budget" rule.

| Card family | Lines | Credit for mana made by other casts of the same plan |
|---|---|---|
| Walking Ballista type | 51522-51550 | land-tap bonus and untapped land searches (`XPotentialFromSamePlanProducers`) |
| Finale of Devastation | 51640-51661 | land Auras only |
| Chord of Calling, Green Sun's Zenith | 51733-51759, 51807 | **none** (human play adds land-untap abilities) |
| Tuck removal | 51881-51884 | none |
| Rolling Earthquake | 51916-51920 | **none** |
| Exsanguinate, Debt to the Deathless | 51962-51980 | same as Ballista, plus rituals, plus mana rocks |
| Diabolic Revelation | 52038-52042 | growing mana dorks only |
| Genesis Wave | 52302-52311 | growing mana dorks only |
| Draw X (Stroke of Genius) | 52391-52398 | none |
| X burn (Crackle) | 52437-52487 | rituals and sacrifice-for-mana |
| {X} tricks | 54147-54197 | Treasure makers only |
| Multikicker, squad | 53678-53688 | growing dorks, plus 1 for a pending land |

- **Evidence that this matters.** The comments record the same defect fixed one family at a time: Ballista (51532-51539), Exsanguinate and
  Sol Ring (51969-51972), Crackle and Tinder Farm (52460-52465, "unfindable at any budget").
- **Likely live cases.** Rolling Earthquake (Prevent Damage) and Green Sun's Zenith (Jumbo Cactuar, Walls, Prevent Damage) after a
  same-turn mana rock or ritual. I did not construct a game. Whether each deck holds such a producer needs checking first.
- **The reduction rule differs too.** Finale and Chord/Zenith never add `XSpellUnabsorbedReduction` (the part of a cost reduction that
  comes off X). The nine other {X} families do.
- **Change.** One function, `XBudget(state, def, source)`, returning the board pool plus every same-plan credit as an upper bound,
  used by all twelve. Over-crediting is safe: each comment above says the subset payer rejects what a plan cannot pay.
- **Order of work.** First move the existing sums into the function unchanged, with one option set per family (same play). Then turn on the
  missing credits family by family.
- **Families that take only the largest X.** Where the provider returns one X (Genesis Wave, X burn, draw X), the smaller X must be
  offered as well, as 52329-52337 and `lesser_credits` already do. Otherwise a credit hides the X payable without it.
- **Lines** about -100. **Play** can change in the second step. **Risk** medium: wider fans. **Effort** M.

### TurnSolver_cpp_4y-2. Three hand-written "same target" keys leave out state
**Theme** bug. **Value** medium. **Where** 54665-54678 (tricks), 55612-55617 (Felidar Guardian), 55656-55664 (Kitesail Larcenist).

Each fold keeps one target per key. The comments call the trick and Larcenist folds "lossless". Neither is, because attached cards are missing.

| State | Trick key | Guardian key | Larcenist key | `RemovalSelfTargetFoldKey` |
|---|---|---|---|---|
| Attached Aura or Equipment | no | no | no | yes |
| Token or card | no | **no** | yes | yes |
| Charge counters | no | **no** | yes | yes |
| Damage, animated, chosen colour or type | no | no | no | yes |

- **Wrong result.** Two creatures share a name, and the second wears an Aura or Equipment. The trick is offered only on the first. The
  same holds for the other two keys.
- **Guardian.** Blinking a token exiles it for good, while blinking a card returns it. A token copy that shares a name with the card, and
  comes first, hides the card.
- **Change.** Use the full key (`SpellEffects.h:72548`), which this function already uses at 55481, 55535 and 55990. I read it to the end:
  it lists every Aura and Equipment attached to the permanent (72603-72618). It omits the controller, so add that where both sides are targets.
- **Tricks** run on a hot path. `CastTriggerTargetFoldKey` (`SpellEffects.h:25053`) gives a 64-bit key and already serves the sibling branch at 54403. I found no
  attachment test in its first 48 lines, so check that before choosing it over the full key.
- **Lines** about -25. **Play** may move decks with tricks and Auras or Equipment; rare. **Risk** low, slightly wider fans. **Effort** S.

### TurnSolver_cpp_4y-3. Finale of Devastation offers dominated casts for every X below 10
**Theme** inefficiency. **Value** medium. **Where** 51663-51708. **Deck** Jumbo Cactuar.

- **Read.** For each X from 0 to the maximum, the loop offers every creature with mana value X *or less*, plus "find nothing" (`N`, and
  `Z` when the graveyard has no eligible creature). Finale's extra effect starts only at X = 10 (`SpellEffects.h:44802`).
- **So** below 10, a creature of mana value 2 is offered at X = 2, 3, ... 9. All but the first buy the same result for more mana. The
  Chord branch folds exactly this and explains why (51714-51716).
- **Size.** With 15 distinct creatures averaging mana value 4 and a maximum X of 9: about 90 library variants instead of 15, for each copy in hand.
- **Change.** For X below 10, offer only creatures with mana value equal to X, and `N`/`Z` only at X = 0. Keep the full list from 10 up.
  Build the distinct library and graveyard names once, before the X loop; today both zones are rescanned and rehashed for every X.
- **Check.** An identity fold in the rules sense: the board after resolution is equal, with at least as much mana left. If the deck holds a
  payoff for mana spent or for the X value, exclude it.
- **Lines** about +5. **Play** can change only through freed budget. **Risk** low. **Effort** S.

### TurnSolver_cpp_4y-4. Tooth and Nail builds every pair of pairs before asking the provider
**Theme** inefficiency. **Value** medium. **Where** 54812-54878. **Deck** Jumbo Cactuar.

- **Read.** `subsets(library)` makes every set of 0, 1 or 2 creature names. In the entwined mode, for each such set, the code copies the hand
  list, adds the two cards and builds all subsets again. Each result then goes to `ToothAndNailCandidateOk`.
- **Size.** 15 distinct creature names give up to 121 library sets. With three more creatures in hand, up to about 16 put sets each: roughly 1,900 candidate pairs,
  each with several string copies, sorts and hashes. This happens on every call with the card in hand.
- **No cost test comes first** in this branch. Entwined it costs nine mana, so most calls on early turns do the whole job for a cast nobody can pay.
- **Change.** (1) Skip a mode whose cost exceeds the `XBudget` upper bound of finding 1. (2) Ask the provider about the library set before
  expanding the put sets. (3) Pass indices or `InternedName`, not `std::string`.
- **Play** the same for (3). (1) is safe only with a true upper bound; `turn_pool()` alone is not one. **Risk** low. **Effort** S-M.
  Not profiled: count calls first.

### TurnSolver_cpp_4y-5. Two branches read `ap.hand[-1]` when the card is not in hand
**Theme** bug. **Value** medium (latent). **Where** 52003-52004 and 51968 (Exsanguinate); 55580 (Semblance Anvil).

- **Read.** The loop also visits the library top and cards playable from exile. For those, `i` is -1 (50785-50794). These are the only two
  places left in the stretch that index the hand with `i`; every other branch uses `source_card`.
- **Failure.** With Exsanguinate on top and a "cast from the top of your library" permanent, this is an out-of-bounds read.
- **A second fault in the Exsanguinate branch.** It never checks `mana_waived`. Every sibling forces X to 0 for a free cast; this one offers
  the full range. `StampSource` then resets the cost to the additional costs only (50841). The result is a large X for no mana.
- **Reach today: none found.** The cards are in Shades, Panglacial Ramp and Buyback; the top-casting permanents are in Triple Triad and Merfolk
  Turns. A new list could combine them.
- **Change.** Use `source_card`, `source_hand_index` and `spell_cost`; force X to 0 when waived; do the same in the Anvil test. Add an assertion that
  `i` is valid wherever the hand is indexed.
- **Lines** ~6. **Play** the same today. **Risk** none. **Effort** S.

### TurnSolver_cpp_4y-6. Twinflame's strive ceiling drops payable casts at every budget
**Theme** bug. **Value** low today. **Where** 54509-54518, 54556-54571.

- **Read.** The number of extra targets stops at "own mana sources + floating mana + 2". The comment says so itself: "a ritual-funded strive
  count is never emitted". `MTG_STRIVE_CEILING` is on by default.
- **Also missed.** `others` counts only creatures already on the battlefield (54494-54498), so "cast a creature, then strive over it too" is not offered.
- **Status.** `docs/design/search-recoverability-audit.md:189-192` says no live deck plays the card (only the archived Mirrorwing v1 list)
  and leaves the switch waiting.
- **Change.** When finding 1 is done, replace the ceiling with `XBudget` and delete the switch. Until then, leave it.
- **Name clash.** The local `mana_ceiling` (54510) hides the function-wide `mana_ceiling` (declared near 50627), which means something else.
- **Lines** -20. **Play** none for shipped decks. **Effort** S.

### TurnSolver_cpp_4y-7. Phenax: the engine decides between milling and attacking
**Theme** bug. **Value** medium. **Where** 56293-56358. **Deck** Gods.

- **Read.** With `UsesPhenaxGodMassMill()` on (the default for Gods), single taps are not offered at all (56324). One "all Gods mill"
  action is offered, and before combat only when `mill_turns < combat_turns`, two estimates computed in the engine.
- **Why it matters.** That comparison removes an option inside the search window, at every budget. It is a judgement in the engine, not the
  provider. `combat_turns` assumes unchanged attackers every turn, and `mill_turns` ignores Gods added later.
- **What is settled.** `docs/design/analysis-gods.md:106` supports the *mass* action on cost (158 MB against 977 MB) with equal results on nine
  games, and adds that this "does not prove equivalence on all boards". I found no record of the comparison being tested alone.
- **Change.** Keep the mass action. Always offer it when `mass_amount > 0` and let the search compare it with attacking: one extra action per frame.
  If that costs too much, move the comparison into `GodsProvider`.
- **Lines** about -25. **Play** may move Gods. **Risk** low. **Effort** S plus an A/B.

### TurnSolver_cpp_4y-8. Fans that offer identical or pointless copies
**Theme** inefficiency. **Value** medium. A compact list, all sound folds unless marked.

| Where | Now | Better |
|---|---|---|
| 55677-55692 Fleshbag Marauder | one variant per own creature | fold equal tokens with the full key |
| 55182-55201 Boros Charm, double strike | one per creature on either side, and one per creature *card* in hand | fold equal bodies and equal names |
| 55161-55174 Boros Charm, 4 damage | the search also offers our own face and our own planeswalkers | keep for human play; a provider rule should drop them for the search (a prune, not a fold) |
| 53977-53983 clone targets | one per creature | fold equal creatures |
| 55387-55389 Expropriate | one per opposing permanent, times two votes | fold equal permanents |
| 53739-53754 awaken | one per own land | fold equal lands, as `FoldInterchangeableAuraHosts` does for land Auras |
| 55052-55061 Surgical Extraction | 2^n subsets of copies, by card number | copies in one zone are equal: counts per zone suffice |

- `RemovalSelfTargetFoldKey` already does this for lands imprinted by the lens (55535) and Islands for buyback (55990).
- The Surgical fan is reached only with the prune switches off: the Mill provider defers the target (`DecisionProviders.cpp:2338`).
- **Play** can change only through freed budget (the Boros row is a prune). **Risk** low, if the full key is used, with the controller added. **Effort** S each.

### TurnSolver_cpp_4y-9. Split the hand loop here, and build each Action once
**Theme** refactor. **Value** medium. Adds detail to TurnSolver_cpp_4-8 and 4-9 for this stretch.

- **Counted.** 50 `CastFromHand` constructions in 51360-56380; each repeats name, hand index, `card_mv` and `is_noncreature`. The first
  finished `Action` for the card (55080-55095) could be built at the *top* and copied by every branch.
- **Repeated work.** In 51360-55250, `a.cost = spell_cost(...)` appears 26 times and `a.eval = EvalCard(...)` 30 times, many inside a
  per-target loop where neither changes: 53055, 53208, 53338, 53493, 53531, 53587, 53992, 54032, 54069, 54100, 54893, 55069.
  Hoist both. `EffectiveCost` reads the whole state, so this saves board scans on wide fans.
- **Natural cuts**, each ending in `continue`:
  - `EmitXSpell` 51514-52711 (1,198 lines), then one function per row of the table in finding 1
  - `EmitTutorCast` 52864-53219
  - `EmitSoloTargetTrick` 54128-54767 (640), itself in three parts: board reads 54163-54299, the artifact-or-creature targets 54383-54484, general targets 54494-54766
  - `EmitCastRiders` 55384-56008: the block from Expropriate to buyback, which takes a finished `Action` and fans it
- **Drift the shared base would prevent.** The clone and Champion branches (53988, 54028) never set `is_noncreature`; they rely on the default.
- **Lines** about -250. **Play** the same if emission order is kept. **Risk** low. **Effort** M.

### TurnSolver_cpp_4y-10. Unreachable or no-effect code
**Theme** dead-code. **Value** low. Play is the same for every row.

| Item | Where | Evidence | Lines |
|---|---|---|---|
| Old tutor axis, two more sites | 53184-53199 and the test at 53046 | With `MTG_TUTOR_AXIS_RESOLVE` on (default, `EngineFlags.h:2901`), 53046 returns first under the same conditions, so `cands.resize(1)` never runs. The lever is already on the deletion list; add these sites | ~17 |
| `mana_waived ? 0 :` | 54149, 54151 | inside `if (!mana_waived ...)` at 54145 | 2 |
| `MTG_LEGACY_SHROUD` test | 53508 | off by default (3751). Belongs with the other `LEGACY` switches, which `TurnSolver_cpp_4.check.md` says to retire together | 1 |
| Devour trace | 55773, 55786-55801 | diagnostic only. Two more readers: `SpellEffects.h:27561`, `DecisionProviders.cpp:65275` | ~18 |
| Garth's Disenchant and Terror | 57746, 57751-57752 | listed, then skipped by name. The mask bit is the position, so keep the slots but drop the string tests | 2 |

`MTG_PONDER_SEARCH` (55912) is **not** dead: `src/main.cpp:14333` sets it.

### TurnSolver_cpp_4y-11. Fixed limits, and small hot-path costs
**Theme** inefficiency. **Value** low.

- **Fixed limits.**
  - Replicate stops at 8 copies (55868, "past any pool the fleet reaches"). The multikicker cap has a USER ruling: lethal size
    (`TurnSolver.cpp:96-100`). Use the same function for both, or tell the user why they differ.
  - Human Chord and Zenith "find nothing" stops at X = 20 (51837). Loop until the cost exceeds the pool; the `break` at 51845 already does that.
  - The scry fan stops at 126 orders (54466) because `scry_pin` is an `int8_t`. A larger look would silently lose orders. Assert, or widen the field.
- **Costs.**
  - The trick target key (54665-54677) builds a string from a dozen pieces for every creature, for every trick in hand. The integer key in
    finding 2 removes it.
  - "Is there a magnet on the battlefield?" is asked three times per trick: 54166, 54230 and 54532. The function already caches such reads
    lazily (50625-50727); add this one.
  - The Revelation walk computes `EvalCard` for every class (52200-52205) and builds `classes`, `cdefs`, `rdefs` and `gdefs` on every call. One struct per class would do.
- **Not profiled.** Expect small gains. **Play** the same, apart from the limits. **Effort** S.

### TurnSolver_cpp_4y-12. New sites of known patterns, and comments to correct
**Theme** docs. **Value** low.

- **Hand card asked for its type** (merged bug 1): 52656, `!ap.hand[k].IsLand()` in the surge test. Harmless: it over-offers, and the subset
  check removes the cast. Fix it with the others.
- **Loyalty effects matched by string** (TurnSolver_cpp_4-10): 56027-56054, a third copy of the token estimates. Here an unlisted effect
  is *dropped* (`continue`), so "cast the walker, then use that ability" is not offered as one plan for it.
- **Card names compared as strings:** 55655 (`"Treasure Token"`) and 57751-57820 (Garth's six copies).
- **Repeated float line:** `if (!FloatLeftoverManaEnabled()) { pool.AddPool(...) }` at 51917, 52039, 52303, 52395, 53679. Part of the
  recorded `MTG_NO_FLOAT_LEFTOVER` removal.
- **Wrong place:** the bestow comment (53542-53547) sits above the adventure block; bestow starts at 53575.
- **False claims:** "LOSSLESS equivalence fold" (54486) and "(lossless)" in the Larcenist comment (55631 onward): see finding 2. "lossless in practice"
  (54500) is contradicted six lines later.

## Healthy, no action
- The X-burn credit passes (52437-52487) are intricate but correct as read: every other credit gets its own pass, so the smaller X is kept.
- The Exsanguinate lethal fold (51984-51997), the Toxic Deluge fold (51479-51489) and the Fireblast copy pins (52819-52841) are sound as argued.
- The Diabolic Revelation waves (52206-52271) follow the approved pattern: nothing is refused at a large budget, only ordered.
- Garth's reserved X (57797-57808) looks like an engine pick, but the comment quotes the USER's rule of 2026-08-19. Moving such
  picks into providers is already an open question in `merged-refactor.md`.
- Turntimber's second copy (53109-53121) is folded for a good reason, and the comment gives it.

## Coverage
- **How the split was made.** Taking the earlier report's "skimmed" and "not reached" items, the unread stretches in file order are roughly
  45110-45291, 45757-46900, 47080-47540, 47620-50580 (except `EmitSacForManaActions`), 50800-56380 and 57725-57868. That is about 10,300
  lines, and the second half starts at about 51360.
- **Read in full, with comments:** 50581-50864 (for context) and 51360-53645.
- **Read in full, code only:** 53646-56380 and 57725-57868. Comments there were read only where a finding depends on them. In
  55244-56380 and 57725-57868 the plain field assignments (`kind`, `card_name`, `hand_index`, `card_mv`, `is_noncreature`) were filtered out.
- **Not reached:** nothing in my half. 50865-51359 belongs to the colleague's half and was not read.
- **Not checked:** the helpers these branches call (`OrderedTutorTopPackages`, `BuildAttachSpellPairs`, `CopyTokenCandidates`,
  `EmitTargetedDestroyVariants`), and whether a later pass folds the duplicates in finding 8. The plan signature keeps the Boros Charm
  variants apart (102313, 109834); I did not check the others.
