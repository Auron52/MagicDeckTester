# DecisionProviders.cpp, lines 45777-61035: first half of what the earlier reviewer skipped

Read-only; nothing was built or run. READ = read in the code or docs, COUNTED = by grep or script, INFERRED = reasoned, not run.
A line number without a file name is `src/ai/DecisionProviders.cpp` in the review2 snapshot. "Doc" is under `docs/design/`.

**Overall.** The unread stretches from 45900 to 54400 are mostly discard rules, plus Bruna's two tutors and Worldfire's keep ranking.
I found no unreachable function. The main result is that several discard rules do not do what their own comment and design document say.
Dragons, Pirates and Snow each have a case where the wrong card goes first. In Bruna and Stompy (and, on a constructed hand, Pirates),
the real cleanup and the rollout can shed different second cards.

These rules matter more than real discards suggest: the Dragons doc counted 661,269 sheds inside the search against 66 in real play
over 200 games, and the first card of the ranking decides each one. The discard buckets are USER-approved policy. Items 1-3 restore the
written rule rather than propose a new one, but each still moves play, so do each deck as its own play change.

| # | What | Kind | Value | Effort |
|---|---|---|---|---|
| 1 | Dragons: four places where the code differs from the approved discard rule | bug | high | S |
| 2 | Pirates: among uncastable threats the best one is shed first | bug | high | S |
| 3 | Snow: draw cards lose their slots whenever another bucket is short | bug | medium | S |
| 4 | Bruna, Stompy, Pirates: ranking wrongly declared stable; executor and rollout can differ | bug | medium | S |
| 5 | Worldfire: the "generic" put-back branch returns the buckets | bug | medium | S |
| 6 | Pirates: curve plan tries every assignment, up to 4^8 and more | inefficiency | medium | S |
| 7 | Bruna: duplicated helpers, a 328-line function, subset search that allocates | refactor | medium | M |
| 8 | Worldfire: one mana count written three times; land facts recomputed in a sort | refactor | medium | S |
| 9 | Shared small helpers: new sites | refactor | low | S |
| 10 | Diagnostics and dead code to delete | dead code | low | S |
| 11 | Comments that state the wrong rule | docs | medium | S |

---

## DecisionProviders_cpp_4x-1. Dragons' discard rule differs from the approved design in four places
- **Theme / value:** bug / high. **Where:** `DragonsProvider::CleanupDiscardCandidates`, 48273-48439; doc `dragons-discard-policy-proposal.md`.
- **Evidence (READ):**
  1. **The cost reducer has no effect on the payoff order.** 48368-48370 sort payoffs by `mv(a) - discount < mv(b) - discount`. The same
     constant is taken from both sides, so it cancels and the order is always plain mana value. The doc (State-dependent rules) says a resolved
     reducer "can promote Utvara above a 5-drop" and calls it "the one place it must stop agreeing" with max-MV. The comments at 48365-48367 and 48424 claim this happens.
  2. **Sol Ring is the first surplus rock shed.** `rocks` is sorted best first (48356), and 48430 sheds the unkept ones in that same forward order.
     The lists around it walk backwards (48425-48429). With the land quota met, no rock is kept, so Sol Ring goes before Mind Stone and Fire Diamond.
  3. **Lightning Bolt takes the enabler slot from Dragon Tempest.** Everything unclassified at mana value 2 or less is an enabler (48344), sorted cheapest
     first (48372-48376). Bolt costs 1, so it is kept and Tempest is shed. The doc ranks Tempest first ("the reason this bucket exists") and puts Bolt in a separate bucket 5, reach.
  4. **The doc's payoff order is not implemented.** It lists Scourge, Glorybringer, Lathliss, Atsushi, Inferno, Utvara. The code uses mana value, so Atsushi (4) is kept above Scourge,
     and Lathliss and Inferno (both 6) tie on hand order.
  - The tie-break "a rock outranks a pure trick" (48375) can never fire: rocks went to their own bucket at 48343.
- **Change:** walk `rocks` backwards; give reach its own list after the enablers; sort payoffs by distance to castable
  (`max(0, mv - discount - reach)`), then by the doc's value order expressed through card parameters. Delete the dead tie-break.
- **Before coding 1 and 4, ask the USER one question:** is the doc's Dragon order still wanted, and does distance come before it? The doc gives both without saying which wins.
  Items 2 and 3 need no question.
- **Size:** about 20 lines. **Play:** changes (Dragons only). **Risk:** the deck ships a value leaf fitted to rollouts that used the present ranking, so measure it held-out.
  There is no unit test for this function (COUNTED: `test_dragons_eng.cpp` has none on discards); add one per case above. **Effort:** S.

## DecisionProviders_cpp_4x-2. Pirates sheds its best uncastable threat first
- **Theme / value:** bug / high. **Where:** 46977.
- **Evidence (READ):** `threats` is sorted best first (46816). Line 46977 lists the uncastable ones in that forward order, so the most valuable goes first.
  Off-plan threats, three lines later (46980), are walked backwards, weakest first, which matches "lowest value first" in the header (46661).
- **Example:** one Spirebluff Canal in play and no land or Vial in hand (the board of the unit test at `test_pirates_provider.cpp:630`), holding Corsair Captain (104),
  Adaptive Automaton (100) and Kitesail Larcenist (72), all uncastable. The Captain is discarded and the Larcenist kept. The USER said this mana-screwed
  case is "the main reason for the discard heuristic" (`pirates-discard-policy-proposal.md`, USER revision).
- **What the USER did and did not say:** uncastable cards go first. Nothing was said about the order among them, so this looks like an oversight, not a choice. State it when changing it.
- **Change:** iterate `threats.rbegin()` to `rend()` on that line. The existing test compares only 3-drops with cheap cards and still passes; add a check that the Captain outlasts the Larcenist.
- **Size:** 1 line. **Play:** changes (Pirates only). **Risk:** low. **Effort:** S.

## DecisionProviders_cpp_4x-3. Snow: draw cards get no slot when any other bucket is short
- **Theme / value:** bug / medium. **Where:** 53970-53977.
- **Evidence (READ):** the USER's rule is "2 land ... 1-2 accelerants 2 threats and draw filling in whatever remains if any". The comment above the code says draw "takes EVERY slot the
  three hard buckets left". The code fills draw only if all three needs reached zero, so one missing threat removes draw's claim to every free slot.
- **Example:** two lands and no accelerant in play; hand of 2 lands, 3 accelerants, 1 threat, 2 Frost Augur. Kept: 2 lands, 2 accelerants, 1 threat. Two of the seven slots are free,
  yet the first card shed is a Frost Augur (S3, 53996), ahead of the third accelerant (S4, 53998). By the rule both Augurs fill the free slots and the third accelerant goes.
- **Change:** drop the `if` at 53974. `take` already stops at seven cards. Correct the S3 comment (53994-53995), which says a draw card gets there only when the hard buckets were full.
- **Size:** 2 lines. **Play:** changes (Snow only). **Risk:** the rule was adopted after a measurement of the present code, and Snow has a keep table, so re-measure held-out. **Effort:** S.

## DecisionProviders_cpp_4x-4. Three rankings are declared stable but change after a shed
- **Theme / value:** bug (executor and rollout out of step) / medium. **Where:** `DecisionProviders.h` 1339 (Bruna), 3266 (Stompy), 7266 (Pirates).
- **Evidence (READ):** `CleanupDiscardShedStable()` defaults to true (`DecisionProvider.h:1293`). When it is true the rollout ranks once and takes the first k cards (`SpellEffects.h:1013-1030`).
  The real cleanup picks one card per call and ranks again each time (`AIEngine.cpp:9047-9050`). The two agree only if the ranking really is stable. These three do not override the default:
  - **Bruna:** `reach` counts hand lands (48185-48187) and decides the -30 for a far payload (48200).
    Example: two one-mana lands in play; hand of 4 one-mana lands, 2 Colossification, 1 Mythic Proportions, 2 Mother of Runes (9 cards, 2 to shed).
    Both paths shed a land first. The rollout then sheds the second Mother (35 against Mythic's 56). The executor ranks again with reach 5, Mythic drops to 26, and Mythic goes.
  - **Stompy:** `reach` counts all hand mana (54160-54163) and decides `route_live`, `dead_lasts` and the mana target.
  - **Pirates:** shedding the last other Pirate removes Daring Buccaneer's reveal and raises its cost from 1 to 3 (46787-46797), which can make it uncastable.
- **How often:** only cleanups of two or more cards, so real play is rarely affected. That is why this is not ranked higher.
- **Change:** override the hook in the three providers to return "bucket rule off", as `GiantsProvider` does (48536). About 12 lines.
- **Wider check:** COUNTED, 20 provider classes define their own ranking without overriding the hook themselves. Besides these three: ExtraTurns, PreventDamage, AntiLifegain, Hinata, FiveColour, Mirrorwing,
  Equipment, Dragons, Snow, Fungus, LifegainHeliodCombo, Gods, Hydras, PanglacialRamp, Minotaur, CoinFlip, EldraziFlicker. Some inherit an override or argue stability in a comment (Fungus has a test).
  Run one pooled batch over these decks with the existing `MTG_DISCARD_SHED_VERIFY=1`; it does this comparison on each batched cleanup. Dragons and Snow looked stable in my reading.
- **Better default:** return false in the base class and let a provider opt in. The base comment (`DecisionProvider.h:1281-1288`) says the default is "true of every bucket rule in the suite" and Treasure Hunt is
  "the one deck that says false"; dozens now override it. A forgotten override would then cost a little time, not correctness.
- **Play:** can change on multi-card sheds. **Risk:** low. **Effort:** S.

## DecisionProviders_cpp_4x-5. Worldfire's "generic" put-back order is really the discard buckets
- **Theme / value:** bug / medium (off arm only). **Where:** 49980-49997.
- **Evidence (READ):** with the discard buckets on and `MTG_WORLDFIRE_BRAINSTORM_RULE=0`, the comment says the put-back stays on "the GENERIC shed order". The code calls
  `DeckProvider::CleanupDiscardShedOrder`. Neither `DeckProvider` nor `GenericProvider` overrides it, so the base body (`DecisionProvider.h:1042-1044`) runs and calls the *virtual* `CleanupDiscardCandidates`.
  That is Worldfire's own version, which returns the one bucket pick (50018-50019). The result is that card, then hand order.
  Donate's copy describes this exact trap and avoids it (90883-90885); Cyclone's copy (52657) is also right.
- **Why it matters:** shipped play is not affected, because the rule is on by default. Any "discard rule alone" arm measured this mixture, not the generic order.
  The per-rule comparison at `analysis-Worldfire.md:339` should be read with that in mind. The adopted combination is unaffected.
- **Change:** call `DeckProvider::CleanupDiscardCandidates`. Better, move the loop into one helper, `PutBackFromGenericOrder(s, controller)`, and use it in all three providers; the earlier
  report paired only the Cyclone and Donate copies. About -25 lines. If the lever is retired, the whole branch goes. **Play:** default byte-identical. **Risk:** low. **Effort:** S.

## DecisionProviders_cpp_4x-6. Pirates' curve plan enumerates every assignment
- **Theme / value:** inefficiency / medium. **Where:** 46919-46952.
- **Evidence (READ):** each castable threat is given turn 0-3 through a recursive `std::function`, and feasibility is tested only at the leaf. The comment says "<= 4^7 for a 7-card hand", but a cleanup happens above seven cards:
  eight castable threats are 65,536 leaves and nine are 262,144. Each leaf repeats `def_at`, `need_bits`, `vial_puts` and `eff_cost` for each planned card, and `eff_cost` scans the hand for a Buccaneer.
  This runs in rollouts. Typical hands hold fewer castable threats, so the average cost is unknown.
- **Change:** precompute cost, colour bits and value per threat; carry mana spent, Vial uses and value down the recursion; stop a branch when it overspends or when its value plus the remaining values is not above the best.
  Keep the visiting order and the strict `>`, so the first best plan still wins. One care: today a card that fits the Vial uses it before mana, in list order; keep that test in the same order.
- **Size:** about 30 lines. **Play:** byte-identical. **Risk:** low; compare both versions over random hands in a unit test. **Effort:** S.

## DecisionProviders_cpp_4x-7. Bruna: one set of Aura helpers, and split the Wish rule
- **Theme / value:** refactor / medium. **Where:** 47161-48019.
- **Evidence (READ):**
  - `is_payload` (48012-48019) repeats `IsWishPayloadAura` (47161-47165) test for test. `colour_bit` / `prod_bits` (47994-48011) repeat `WishColourBits` (47168).
  - `BrunaAurasSuffice` (47403-47428) computes flat, setter and colour gains by hand; `gain_of` (47607-47619) is the same formula. `board_power` is summed in both (47430, 47603), and both can run for one Wish.
  - `BrunaWishCandidates` is 328 lines (47448-47775). It unpacks 14 census fields into locals and scans the battlefield again for the body check, board power, hosts and ready attackers.
  - `best_cast_gain` (47621-47638) walks up to 2^10 subsets for every host and builds a new vector for each one.
- **Change:** move `gain_of` to file scope and use it in both places; put `board_power` in `BrunaCensus`; delete the two duplicates. Then split at the existing section comments:
  `ClassifyWishPool`, `WishLethalReach` (47574-47674), `AssembleWishSet`, and the proof features. In the subset search, compute (mana, flat, best setter, colour grants) per affordable subset once and reuse it for each host.
- **Size:** about -45 lines, plus moves. **Play:** byte-identical. **Risk:** low; keep the `aura_etb_tap_host` filter that separates `cast_auras` from `hand_auras`. **Effort:** M.

## DecisionProviders_cpp_4x-8. Worldfire: one turn-mana count, and cache the land facts
- **Theme / value:** refactor / medium. **Where:** 48590-48635, 49029-49047, 50042-50058; 49586-49682.
- **Evidence (READ):** `OffersSuspend` and `StorageActivationAmount` hold the same count line for line: `LooseManaCeiling`, +1 for an open land drop, each ritual's net, each Lotus Bloom.
  `WorldfireTutorNeedOf` is a third version. It leaves out the land drop on purpose (48559-48562) and does not skip staged cards; the other two do.
- `WorldfireKeepRank::Of` calls `WfLandOf` again and again for the same card, including inside the sort comparator (`adj_order`, 49589-49601), and `WfLandOf` can scan the battlefield comparing subtype strings
  (`WfControlsSubtype`, 49180). `ordered` takes two `std::function` arguments for each of its calls.
- **Change:** one `WorldfireTurnManaCeiling(s, me, count_drop)`; keep the tutor's difference as the argument, and decide on staged cards explicitly. Store `WfLand` in `Item` when the pool is built and read it from there.
  Make `ordered` a template. That also gives the 500-line function its first clean cut: (1) pool and board census, (2) go-off projection to 49507, (3) one function per bucket.
- **Size:** about -25 lines. **Play:** byte-identical if the staged difference is kept. **Risk:** low. **Effort:** S (the split itself is M).

## DecisionProviders_cpp_4x-9. Small shared helpers: new sites of known patterns
- **Theme / value:** refactor / low. All byte-identical; do them when the code is open. COUNTED over the whole file unless noted.

| Helper | Sites |
|---|---|
| Colour to WUBRG bit, and "colours this cost needs" | switches at 46687, 47168, 47994; cost ladders at 46806 and 46828 (twice in one function), 47192, 48107; elsewhere 12471, 31871, 32395, 38433 |
| Hard castability table {1, .70, .35, .10, .03, .02} | 24349, 44752, 53190, 53580 |
| `legend_dead` (copy in play or earlier in hand) | 52980 and 53456 are the same body; also 66269, 72684 |
| One-colour pick of basics | `CyclonePickColour` 50638 and `LfePickColour` 52725 are identical |
| Count R/G/U sources from `produces` | `ReadLfeSources` 52695-52701 and 52713-52719, one function apart |
| Bit count loop | 46835, 48111, 27142, 38474 |

  Do not merge the bit helpers that use `static_cast<unsigned>(Color)` (27141, 31858) without checking the enum order.

## DecisionProviders_cpp_4x-10. Dead code and one-off diagnostics
- **Theme / value:** dead code / low. Checked by a search of the whole snapshot for each name.
  - **Pirates `reach` and `board_sources`** (46706, 46714-46715, 46741): `reach` is never read, and `board_sources` only feeds it. About -3 lines, byte-identical. The later code uses `board_lands` instead, so a mana rock would not count; the list has none.
  - **`MTG_LFE_HARB_FORCE`** (52844-52856): forces one named tutor target on one turn, "DIAGNOSTIC ONLY". Only `lfe-narrowing-rules.md:79` names it. Its study ended in the adopted 2026-10-23 rules. -13 lines; drop the doc line too.
  - **`MTG_FLUCT_ST_TRACE`** (45912-45922): a counter for a rule since measured. Only `analysis-Fluctuator.md:809` names it. -11 lines.
  - **Bruna proof printing:** the `wishproof` feature block (47747-47773), `g_tutor_proof_set` / `TakeTutorProofSet` (47888-47890), the printing in `TutorCandidates` (47897-47927), and the reader at `SpellEffects.cpp:598-602`. About -65 lines.
    `MTG_WISH_FULL_WIDTH` and `MTG_ARMORY_FULL_WIDTH` are control arms with unit tests and should stay. Remove the printing only if no further Wish or Armory study is planned.
  - **Giants' dead-rock branch** (`MTG_GIANTS_ROCK_AFTER_LANDS=0`: `rocks_live`, `dead_rocks`, 53041, 53052, 53059-53075, 53293). The USER replaced that rule on 2026-10-10. About -20 lines and one `HeuristicArm.h` slot; `test_giants_discard.cpp` G11 tests the off arm.
  - **Bruna `value`** (48205): the accelerant case cannot be reached, because `accel` is never in `overflow` (48210).
- **Play:** byte-identical at the defaults. **Risk:** low. **Effort:** S.
- **Not dead:** `MTG_FLUCT_KEEP_NEEDED` is an open USER question (`fluctuator-cast-order-2026-10-14.md`, question 6). `MTG_WORLDFIRE_BOLT_RACE` and `MTG_EE_GROVE_PRELOCK` also wait on the USER.

## DecisionProviders_cpp_4x-11. Comments that state the wrong rule
- **Theme / value:** docs / medium, because several are what a reader would check the code against.

| Where | Says | Code or doc today |
|---|---|---|
| 49061 | Worldfire keep order: "every consumer is DEFAULT OFF until the USER approves" | discard, Brainstorm, Ponder and Preordain rules are all on, adopted 2026-11-22 (49782-49811) |
| 46607-46663 | Pirates: pending review; four mana sources; Vial while at most two lands; floor of three threats; near and far threats; Mimic 92 | the USER revised it 2026-09-27: three lands; Vial on turn 1 or when short of mana; curve plan, no floor; Mimic 85 after turn 1 (46766, 46872, 46963) |
| 46895 | "a 7-card hand" | eight cards or more (item 6) |
| 48365-48367, 48424 | Dragons: a reducer changes the payoff order | it does not (item 1) |
| 52814-52824 | Harbinger: Smokebraider only when short on mana; another Harbinger never offered | both offered early since 2026-10-23 (52912-52931) |
| 47539 | `pool_body_d` is "trace only" | it decides Shusher's condition (47712) |
| 47966-47969 | Bruna overflow values include accelerants at 30 | they shed earlier, as S4 (48230) |
| `DecisionProvider.h:1281-1288`, `SpellEffects.h:898` | Treasure Hunt is the only unstable ranking | dozens are (item 4) |

- For Pirates and Worldfire, replace the header with the current rule in a few lines and one link; the doc has the history. About -60 lines. **Play:** none. **Effort:** S.

---

## Healthy
- **Fluctuator discard** (46178-46494) follows its written ladder, declares itself unstable, and has a full unit file. **Giants** (52941-53306) and **Sea Creatures** (53397-53834) match their headers in my reading;
  both read cards through their definitions. Giants' value table avoids `std::pow` for Windows parity.
- **Enchanted Evening** (48712-48971) is short and restricts without choosing. The Grove rule is applied to whole plans, as the header says.
- **Landfall Elementals fetch rule:** the order key holds every source count the rule reads, capped where the rule stops looking.
- **Cyclone's ranking key** (51326) covers the hand, board, life and land-drop inputs I checked in `CycloneGoOff` (50898-51060) and `CycloneShortOnRed`. I did not trace the rest of the scorer.
- I found no greedy pick inside the search window. `best_cast_gain`'s ten-Aura cap and Worldfire's four-turn horizon affect only which options a provider offers.

## Suggested order
1. Item 2 and items 1.2 / 1.3 (small, clear). Then item 3. One held-out A/B per deck.
2. The verify batch in item 4, then its overrides.
3. Item 5, with items 8 and 9 while the Worldfire code is open.
4. Items 6, 7, 10 and 11 at any time; none moves play.

## Coverage
**Unread stretches of the range, in file order** (from the earlier coverage note): 45900-46500, 46560-46990, 47160-48838, 48882-50060, 50460-50722, 51285-51556, 52060-52272, 52665-53300, then from 53935 on:
Stompy, Five Colour, Kitty, and the unread parts of the Eldrazi route. About 11,400 lines, so the half-way point falls near 54400.

- **Read in full:** 45900-46990, 47150-50062, 50455-50724, 51285-51560, 52058-52275, 52665-54410. This includes the Sea Creatures and Snow bodies that were only partly read before.
- **Also read:** 45781-45873, 50883-51060, the shed loop in `SpellEffects.h`, the executor's discard step in `AIEngine.cpp`, the Pirates and Worldfire discard tests, and parts of the Dragons, Pirates, Giants and Fluctuator documents.
- **Left for the colleague:** 54405 onwards (Stompy tutor and cast order, Five Colour split, Kitty, Eldrazi Displacer).
- **Not checked:** no claim was reproduced by a run. The examples in items 1-4 were worked out by hand. I did not look for a USER ruling outside the named documents that would make the Dragons or Pirates order deliberate.
