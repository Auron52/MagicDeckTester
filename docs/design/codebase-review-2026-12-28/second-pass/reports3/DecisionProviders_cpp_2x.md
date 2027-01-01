# DecisionProviders.cpp, second pass: the first half of what the earlier review did not read

Line numbers are `src/ai/DecisionProviders.cpp` in the snapshot unless another file is named. TS = `src/ai/TurnSolver.cpp`.
**READ** = I read the code. **INFERRED** = reasoning only. Nothing was built, run or measured. Line savings are estimates.

## Overall picture
- This stretch (Auras, Treasure Hunt, Knights, Slivers, Soldiers, Burn, Hinata) is in good order. The discard functions are long, but they are split into clear numbered steps.
- I found no serious bug. The best items are one rule with a wrong constant, one comment that describes a withdrawn rule, some code that cannot run at defaults, and four questions for the USER.
- The earlier reviewer suggested a shared skeleton for the discard functions. In the five I read (Auras, Knights, Slivers, Soldiers, Burn) I would not build one. Knights and Slivers already share the
  curve fill, and the rest is each deck's own policy. Only small helpers are worth sharing (2x-6).

## Findings

### DecisionProviders_cpp_2x-1. Treasure Hunt's scry treats "10 lands in hand" as lethal, whatever the opponent's life
- **Theme** bug (heuristic). **Value** medium. **Effort** S. **Play** changes, Treasure Hunt only.
- **Evidence (READ)** 16188: `if (le_def && lands_in_hand >= 10)`. The comment at 15999 calls that lethal at 2 damage a land, so it assumes 20 life. The code never reads the opponent's life.
  In 2HG the opponents have 30 life, so 10 lands is not a kill. Once the opponent has taken damage, fewer than 10 are enough.
- **Effect** The branch returns early, so a wrong answer skips all the later keep rules (first Reliquary Tower, missing blue).
- **Change** Compare `lands_in_hand * le_def->params.discard_land_damage` with the opponent's life. About 2 lines.
- **Risk** low. It is a measured policy, so run a Treasure Hunt A/B, including 2HG if the deck plays it.
- **Also here** 16066 allows a card with no definition (`tdef` null) to count as a land, then 16209 and 16227 use `tdef` without a check. Return early when it is null. I know of no card that reaches this.

### DecisionProviders_cpp_2x-2. Burn: the Shard Volley comment documents a rule that was withdrawn
- **Theme** docs. **Value** medium. **Effort** S. **Play** none.
- **Evidence (READ)** The comment at 19075-19081 and 19099-19101 lists exception (c) as "pumps a PROWESS attacker" and says the rule loses without it. The code has no prowess test. Its (c) is "the staged card
  expires this turn" (19149-19155). `docs/design/shard-volley-hold.md:110-142` retracts the prowess version and shows expiry beating it (-0.00025, t = -5.00).
- **Why it matters** A reader would conclude that the code lost an exception, and might put the withdrawn rule back.
- **Change** Rewrite (c) and its measurement as three lines that point to the document. Remove the unused `sac_is_staged` (19124, 19137, 19156). About 20 lines.
- **Same area** 19277 says `MTG_BURN_BLOOD_FIRST` is "default OFF". The reader at 19214 defaults it ON pending the USER, as 19209 correctly says.

### DecisionProviders_cpp_2x-3. Burn's land-light Volley options: four switches and one adopted rule do nothing at defaults
- **Theme** dead-code. **Value** medium. **Effort** S-M. **Play** byte-identical at defaults.
- **Evidence (READ)** `MTG_BURN_VOLLEY_NOLAND_RANK` ships ON and sets `volley_lands = n` (19694), so `volley_no_land` is always empty. It follows that:
  - `KEEP1`, `KEEP2`, `KEEP_FLOOR` (19572-19583, 19695-19696) and `NOLAND_LATE` (19589-19593, 19771, 19807) have no effect. The comment at 19565 says so for `KEEP1`, `KEEP2` and `NOLAND_LATE`; `KEEP_FLOOR` is only read when the rank is off.
  - `KEEP_OVER_DRY_BLAZE` (19542-19546, 19766-19788) never runs either, although the USER adopted it. The rank gives the same result, because a Volley (rank 3) already outranks a dry Blaze (rank 4).
- `flags_a.md` lists the four switches. The inert adopted rule is new.
- **Change** Delete the five switches, the `volley_no_land` / `dry_blaze_up` code and the variant history. Keep one sentence recording both USER rulings. About 45 code and 45 comment lines.
- **Check first** The code says NOLAND_RANK is ON by "USER direction 2026-10-14". `docs/design/burn-discard-policy-proposal.md:265` still asks which arm to take and says all ship OFF. Correct the document, or confirm with the USER.
- **Also changes** `HeuristicArm.h`, `test/unit/test_burn_discard.cpp` and `scripts/burn_volley_ab/`.

### DecisionProviders_cpp_2x-4. Knights' cast order leaves creatures tied, so hand order decides
- **Theme** refactor (policy gap). **Value** medium. **Effort** S for code, plus a USER review. **Play** changes Knights and White Knights.
- **Evidence (READ)** `VialProvider::CastOrderRank` (17400-17430) ranks only Worthy Knight (8) and Acclaimed Contender (9 or 12). Every other card takes its generic tier. Neither `KnightsProvider` nor
  `WhiteKnightsProvider` overrides the rank or `CastOrderTotalByName` (grep of `DecisionProviders.h`). The siblings Slivers (17470) and Soldiers (18873) are total by name.
- **Rule** USER 2026-10-14: "Let's fully order the cards in each list". The 2026-12-26 rule in `CLAUDE.md` bans ties in any drafted order.
- **Change** Draft a one-card-per-line order for both decks and put it to the USER. `docs/design/cast-order-drafts-2026-10-14/WhiteKnights.md` exists; I did not read whether it was answered.
- **Meanwhile** The last two returns in the function (17427, 17429) are the same call, so one can go.

### DecisionProviders_cpp_2x-5. Treasure Hunt counts the top of the library for every candidate plan
- **Theme** inefficiency. **Value** medium. **Effort** S. **Play** byte-identical.
- **Evidence (READ)** `ExtraLethalDamage` (17231-17321) scans the battlefield, the hand and the run of lands on top of the library before it looks at the plan. TS 76256, 163013 and 163028 call it on candidate casts.
  The library count is used only when the plan casts Treasure Hunt with Land's Edge in play or in the same plan (17282, 17318).
- **Change** Count the library only when it is first needed. About 6 lines.
- **Tidy at the same time**
  - 17318 multiplies by a fixed 2; use the card's `discard_land_damage`.
  - The same library count is written again at 17331-17339. Share one helper.
  - In `ArchetypeCardValue`, the "no max hand size" branch (17360) and the fallback (17362) return the same value. Remove the flag and the branch.
- **Not measured** The land run is short, so expect a small gain.

### DecisionProviders_cpp_2x-6. Small repeated blocks, with line pairs
- **Theme** refactor. **Value** medium. **Effort** S. **Play** byte-identical.

| What | Where | Change |
|---|---|---|
| "Do we control another Knight" scan, comparing subtype strings | 17417-17424, 17888-17894 | One helper using `CardHasSubtype`. The second copy's comment says the two must agree. The first is inside a cast-order rank, which sorting calls repeatedly |
| "Hinata in play or in hand" | 21159-21168, 21355-21363, 21432-21440 | One helper |
| Slivers card value | 18613-18622, 18671-18675 | Give `base_value` a "grants are covered" argument, so the two lists cannot drift |
| Move Gamble later | 20601-20617, 20619-20634 | One lambda with a flag for mana creatures |
| Count my lands | 19169-19174 | Call `CountLandsInPlay` (19846), after moving it up |
| Fold same-named dig results | 18291-18298, 46524 | One helper |

- About 70 lines removed.

### DecisionProviders_cpp_2x-7. Hinata: the old Crackle hold is unreachable at defaults, and `MTG_LEGACY_MAGMA` is an old rule
- **Theme** dead-code. **Value** low-medium. **Effort** S. **Play** byte-identical at defaults.
- **Evidence (READ)** `XCandidates` returns at 21549 whenever `MTG_HINATA_HOLD_LETHAL_BURN` is on. It is on by default, and `docs/design/reality-spasm-crackle-classification.md:131` labels it "correctness, DEFAULT ON".
  Lines 21551-21570, the older approximate lethal test, therefore never run. With the switch gone the whole override reduces to the generic call and can be deleted.
- `MTG_LEGACY_MAGMA` (21617) is off and no test or script uses it; one viewer document mentions it.
- **Change** Remove both. About 35 lines. `test_hinata_crackle_count.cpp` and `TurnSolver.cpp` also name the first switch.
- **Risk** low. Check the uses in `TurnSolver.cpp` before removing the first one.

### DecisionProviders_cpp_2x-8. Hinata's payoff gate still computes three retired rules
- **Theme** dead-code. **Value** low. **Effort** S. **Play** byte-identical at defaults.
- **Evidence (READ)** `merged-dead-code.md` already lists `IRENCRAG_PAYOFF` and `_FINISHER`. When they go, this site shrinks too: `after`, `after_finisher`, `after_payoff` (19978-19980, 19985, 19987, 19992) and the four-way choice at 20010-20015 become one test on `after_needs_float`.
- **Change** About 12 code lines, plus the parts of the 50-line comment above that explain the retired rules.

### DecisionProviders_cpp_2x-9. Hinata's discard rule names cards, while the scry rule beside it uses card data
- **Theme** style. **Value** low. **Effort** S. **Play** should be identical; confirm with the discard test.
- **Evidence (READ)** `CleanupDiscardCandidates` compares 13 card names (20818-20821, 20896-20899, 20979-21002). `SituationalCardRank` (21144-21156) identifies the same payoffs, Spasm, cantrips, ritual and Sol Ring from parameters.
- **Change** One `HinataRole(def)` used by both. Keep the four never-cast cards as a name list, because that is a deck decision.
- **Risk** A card with matching parameters would now be recognised. On the current list that should change nothing.

### DecisionProviders_cpp_2x-10. Hinata: repeated lookups in the tutor ranking and the untap choices
- **Theme** inefficiency. **Value** low. **Effort** S. **Play** byte-identical.
- **Evidence (READ)**
  - 21406-21412: each tutor candidate scans the library for its name, then `SituationalCardRank` recounts the hand and battlefield, although those counts are the same for every candidate.
  - 21057-21070: the recursive walk looks up two source names by scanning the battlefield, for every earlier source, at every node.
- **Change** Compute the board facts once and pass them in. Resolve the source names into an array before the walk. About 30 lines.

## Questions for the USER (not deletable without an answer)
1. **Soldiers discard rule** (18919-19067). It ships ON but is marked "PROVISIONAL, awaiting USER review" both in the code and in `docs/design/soldiers-discard-policy-proposal.md:3`. Two points to raise with it:
   - A second copy of a legend in hand is not treated as dead, although the Knights rule does so (17998-18007).
   - `castable_next` (19009-19012) checks blue, black, green and red mana but not white.
2. **`MTG_AURA_RATE_MARGINAL`** (15504-15561, off). `docs/design/final-ab-2026-10-13.md:212` reports 4 games faster and 0 slower against the USER design over 80,000 depth-0 games, and no change at the two searched settings. "The USER decides."
3. **`MTG_AURAS_ORDER_SEARCH`** (15733-15803, off). Open question Q19, with an agent recommendation of no.
4. **`MTG_BURN_M2_NARROW`** (off) and **`MTG_BURN_BLOOD_FIRST`** (on). Both are marked in the code as USER questions.

## New sites of known patterns
- **`THLegacyScry`:** `merged-dead-code.md` lists the reader. The branch it guards is 16257-16273 (17 lines).
- **Named-negative off-switches:** 17292, 21479 and 21507 are already listed. I found no others.
- **Settled off-switches for approved orders and discard rules:** `MTG_AURAS_ORDER`, `KNIGHTS_ORDER`, `SLIVERS_ORDER`, `SOLDIERS_ORDER`, `BURN_ORDER`, and the Knights, White Knights, Slivers and Burn `BUCKET_DISCARD` switches.
  Each is two to six lines. Remove them together once nobody needs the generic arm for comparison.

## Looked at and healthy
- The curve fill (17555-17859): bounded, no heap allocation, per-thread scratch, clear comments. Its DP and schedule read consistently with each other.
- `KnightsCurveShed` and the Slivers rule: both place every non-staged hand card.
- The Auras cast order: every class has its own band, with the name as the last key.
- The Hinata order fan tries a few named alternatives, all behind options, and always keeps the standard order first.

## Coverage
- **How I split the unread code** I left out what the earlier review read: 16349-17230, 20100-20570 and 24500-25931, plus the Vampires flag block and the Shades folds. That leaves about 11,500 lines, and the first half ends near 22590.
- **Read in full:** 15259-16348 and 17231-20099.
- **Read as code with comments removed:** 20571-21654. I skipped the tier-name function at 20745-20782.
- **Not reached: 21655-22590** (Dragonstorm: mana ranking, put order, extra lethal, cast order and its search). I stopped at the context limit. Someone should still read this.
- **Not checked:** the snapshot has no `decks/` folder, so I could not compare the rules with the current decklists. The `USER` rulings are quoted from comments and documents.
- **Slip:** one read-only `git log -S` search ran past two minutes and moved to the background. It has ended and wrote nothing to the tree.
