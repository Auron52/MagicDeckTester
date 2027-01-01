# SpellEffects.h 29539-44307: the stretches the first reviewer skipped, second half

Read-only review of the snapshot; nothing was built or run. Line numbers are `src/core/SpellEffects.h` unless a file is named
(TS = `src/ai/TurnSolver.cpp`, DP = `src/ai/DecisionProviders.cpp`, MP = `src/ai/ManaPayment.cpp`). Deck contents come from the current
`decks/` folder, archived lists skipped. "Same play" is from reading, still to be proven by smoke.

**Overall.** About 4,820 lines read: day/night, state-based sweeps, legend rule, exile-all, draw pings, coin flips, combat-paid doublers, trick
payloads, scaled mana, land bonuses, Soulfire, refloat, blink. This is one of the better parts of the file: small functions, both worlds on one
body, keys that include the coin-flip and phasing state. I found no large dead block and no wrong play that I can show in a shipped deck.
The gains are one completeness limit (1), one settled lever with real weight (2), avoidable work at every combat (3), and drifted copies.

## A. Most valuable

### SpellEffects_h_3y-1. Soulfire Eruption cannot target yourself at 9 life or less, at any budget, even by hand
- **Theme:** bug (completeness). **Value:** medium. **Deck:** Hinata.
- **Evidence (READ).** `SoulfireTargetOrder` (42529) and `SoulfireTargetCount` (42460) include your own face only when life is above 9. Above 9 the
  automatic line always includes it. The search varies only the number of own creatures (TS 53235-53252). So "target myself" is never a searched choice.
- The human chooser receives the same list (42586, 42601), and a pick outside it is rejected (42607), so the viewer cannot make this legal choice either.
- **What it hides.** One more target is one more card exiled and, with Hinata, {1} less to cast. At 9 life or less that line cannot be found.
  The limit is an engine rule in a header, not a provider prune. The comment (42458) explains the danger (a mana value 9 card), but the danger depends on life:
  at 7 life only a card of mana value 7 or more is lethal.
- **Also.** The card says "creatures, planeswalkers, and/or players" (`cards.json:3275`); planeswalkers are never offered. No effect against today's opponents.
- **Change.** Always put yourself in the human's legal list, last and not preselected when life is 9 or less. For the search, add a yes/no for the self target,
  and let `HinataProvider` prune it. Both cost sites must use the same answer, since the count drives the discount (42569, 42588, 54699). About 25 lines.
- **Play:** human part none for autonomous play. Search part may move Hinata. **Risk:** medium: the discount is computed in several places. **Effort:** S, then M with an A/B.
- **Tell the user:** the rule dates from the June-July 2026 Soulfire work. I found no recorded ruling on it, so ask before changing the default.

### SpellEffects_h_3y-2. The old "approximate" doubler payment is a settled lever: about 60 lines, 3 `GameState` fields
- **Theme:** dead-code. **Value:** medium. **Deck:** Morph only.
- **Evidence.** `MTG_DOUBLER_COMBAT_PAY` is default ON (`EngineFlags.h:250`). `analysis-Morph.md:1164-1190` records it as a correctness fix with a finished A/B: the final
  build has 0 slower games in 1,000 Morph games, and one in 300 two-headed games. With it ON these are never used: `NoteDoublerDeferPayableApprox` (TS 79806-79862); the
  `!exact` test at 40131; the `dbl_defer_n` arm of the choice at 40228; `GameState::dbl_pay_turn`, `dbl_pay_max_spells`, `dbl_pay_ok`
  (`GameState.h:2181-2186`; a grep finds no other reader).
- **Change.** Delete the lever, its heurarm slot, the approximate probe and the three fields. **The tests are the real work:** `test_morph_doubler_exalted.cpp`
  sets the slot to 0 in 11 places (135, 150, 165, 180, 195, 208, 221, 271, 345, 444, 480) and uses the helper at 88-94. The cases at 271 and 444 test the old probe and can go; most
  others test general rules (order, power change, two targets) and must be rewritten to arm a combat payment, not deleted. No script sets the flag. Correct the comments at `GameState.h:2174` and 40077.
- **Keep** `MTG_DOUBLER_AFTER_EXALTED`: it carries your rule, and is a separate decision.
- **Size:** about -60 engine lines, plus the tests. **Play:** same at defaults. **Risk:** low; `GameState` changes size, so update the size check and notes in `Dominance.h` (776). **Effort:** M, because of the tests.

### SpellEffects_h_3y-3. The legend rule builds strings and lists at every combat, although a free test exists
- **Theme:** inefficiency. **Value:** medium.
- **Evidence (READ).** `EnforceLegendRule` (38607) copies the name of every legendary permanent into a `std::string`, with a one-element vector each (38617-38630), before it knows whether
  there is a duplicate. `HasDuplicateLegend` (38753) answers that without allocating, and its comment says it is the guard to use. Only `LegendRuleSbaCheckpoint` (38914) uses it.
- The start of combat calls the full function directly in both worlds (`GameEngine.cpp:1813`, TS 99345), so every simulated combat pays. So do unguarded put sites such as
  `SpellEffects.cpp:1353, 1475`. Gods has the most legends.
- **Change.** Inside `EnforceLegendRule`, after the world-rule pass: if there is no duplicate, clear `g_legend_keep_asked` as 38675 does, and return. All callers benefit.
  Then group by `InternedName` instead of `std::string`.
- **Size:** 5 lines. **Play:** same; the two tests use the same conditions (38621-38626, 38759-38765). **Risk:** low; keep the reset. **Effort:** S. The gain is unmeasured.

### SpellEffects_h_3y-4. `AddManaCosts` forgets hybrid pips of its second argument
- **Theme:** bug (estimate) and refactor. **Value:** medium. New site of a known slip (TurnSolver_cpp_5, TurnSolver_cpp_8x), and the most used one: about 45 calls in `src/`.
- **Evidence (READ).** 43567-43574 copies `a` whole, then adds only seven plain fields of `b`. A hybrid pip is stored as its first colour plus a side table (`Card.h:257-269`). So `a`'s {W/U} may be paid
  with blue and `b`'s may not: the result depends on argument order. In running sums (`sum = AddManaCosts(sum, next)`) only the first cost keeps its choice, and none does
  when the sum starts empty. Snow, two-or-colour and Phyrexian data of `b` are lost the same way.
- **Reach.** It only makes a cost look harder, so no illegal play. About 20 current decks run hybrid cards. The Displacer planner avoids it by calling `ResolveHybrids` first (DP 58897, 59285).
  I did not find a current deck where a wrong answer changes a choice; most callers handle decks or costs without hybrids.
- **At least six functions do this sum:** this one, `AddManaCost` (MP 10169), `AddCostCarryingHybrids` (TS 24756, the correct one, with a comment on a real miss), `BuybackAddCost` (DP 34219),
  `CertAddCost` (DP 63147), and the strict lambda in MP 5060-5080 that carries everything. Hand-written sums exist at 40-odd more lines.
- **Change.** One `ManaCost::Add` in `Card.h` that carries the side tables while there is room. Make the six call it, one at a time: first those that already carry, then this one.
- **Size:** about -40 lines for the functions. **Play:** may move decks with hybrids. **Risk:** low-medium: `CanPay` tries 2^n choices, and the table is limited to 6 pips. **Effort:** M.

### SpellEffects_h_3y-5. "Can this permanent make mana?" is written out 36 times, in two versions
- **Theme:** refactor. **Value:** medium.
- **Evidence (COUNTED by script over `src/`).** Land, or untapped-able dork, or mana rock: 12 in this header, 2 in `SpellEffects.cpp`, 4 in DP, 8 in MP, 10 in TS. In my stretch: 42322, 42814, 42957, 43054, 43222, 43322.
  The comment at 52895 says itself that "there is no IsManaSource(perm) helper to change".
- **The versions differ.** 42322 asks for `tmpl == BasicLand`; the five refloat copies ask `card.IsLand()`. That also counts the 14 `custom` lands (fetch lands, Maze of Ith, Eye of Ugin). `ManaProducedPerTap` never
  returns less than 1, so the refloat copies would credit a fetch land with one mana. Hinata, the only user of that path, has none, so nothing is wrong today.
- **Change.** `inline bool IsTapManaSource(const GameState&, const Permanent&, const CardDefinition&)` with the template version, plus a named wider form if one is really needed. Convert in groups, checking the
  extra terms at each site (sacrifice sources, energy). `IsManaSourceNow` (`ManaOracle.cpp:4472`) is a different, much heavier question: pick a clearly different name.
- **Then** `RitualRefloatMana` (42804), `RitualRefloatPool` (42946) and `RitualUntapSources` (43043) can share one "best N sources by output" list: about 35 lines less.
- **Play:** same if each site keeps its version. **Risk:** low-medium. **Effort:** M.

## B. Smaller corrections

### SpellEffects_h_3y-6. Three Tree City cannot count an animated Mutavault, though the code tries to
- **Theme:** bug (latent). **Value:** low.
- **Evidence (READ).** 42276-42278 requires `card.IsCreature()` and then allows `AnimatedAllTypes()`. That second test is true only when `is_animated` is set (`Permanent.h:1071`). Animating Mutavault sets only that flag
  (TS 97431) and leaves the card a land, so the first test has already refused it. Elsewhere the pair is `IsCreature() || is_animated` (for example 37866, 38841). `ScaledDorkCount` (41095) has the same gap for an animated Elf.
- **Reach.** None today: Three Tree City is in Goblins and Merfolk Turns, Mutavault in Kithkin and Slivers.
- **Change.** `(card.IsCreature() || is_animated)` at both; in `ScaledDorkCount` add the all-types test for the subtype form only, not for the defender form. 4 lines. **Risk:** low. **Effort:** S.

### SpellEffects_h_3y-7. A flickered token comes back as a real card
- **Theme:** bug (human play). **Value:** low.
- **Evidence (READ).** `ApplyBlink` (43495-43554) never looks at `is_token`. It erases the permanent and pushes a new one with `is_token` false. By the rules a token that leaves the battlefield ceases to exist (CR 111.7).
- **Reach.** Felidar Guardian in Melira Pod: the human list (18425-18431) offers every other permanent, so a Voice of Resurgence token can be picked. Autonomous play is safe there: `MeliraPodProvider::FlickerTarget`
  (DP 76102) ranks only properties a token does not have. For Eldrazi Displacer I did not trace whether a token can be a target.
- **Also.** Attached Auras and Equipment stay on the returned permanent. The comment (43472) says so and says no current deck attaches to a creature there; with `permanents_ok` it covers lands too. Melira Pod has no Aura.
- **Change.** If the target is a token, run the leave trigger and return without the push. 3 lines. **Play:** human only, unless a Displacer line uses it. **Risk:** low. **Effort:** S.

### SpellEffects_h_3y-8. Keranos: three gaps in the damage branch, and two literals
- **Theme:** bug (latent). **Value:** low. **Deck:** Gods.
- **Evidence (READ 39492-39587).**
  1. The unarmed player branch (39571-39577) does not call `MarkPlayerDealtDamage`, although the Niv-Mizzet ping 160 lines above does (39412). Its recent repair cites the shared pattern but missed this step.
  2. The permanent branch (39580-39585) adds 3 marked damage. The `SbaCheckpoint` it then calls checks players only (`DamageEvents.h:169`), so a lethally damaged creature waits for the next general check.
     The executor has one after a resolution; the comment at 38899 says the rollout has none. The choice is searched, so the two worlds can briefly differ.
  3. `BurnPermanentTargetLegal` (22315) also admits planeswalkers. They would get marked damage instead of losing loyalty; `DealPermanentAbilityDamage` (22252-22281) does it right.
- **Literals.** The damage is the number 3 at five places, and the card is looked up by name (39550).
- **Change.** Call `DealPermanentAbilityDamage` or the same helpers for both branches, with the amount as one constant. About -10 lines.
- **Play:** may move Gods only if a creature is ever the best target. **Risk:** low. **Effort:** S.

### SpellEffects_h_3y-9. `SoulfireDig` kills creatures by hand and skips death duties
- **Theme:** bug (latent). **Value:** low. New site of a known pattern (merged bugs, "leaves the battlefield").
- **Evidence (READ).** 42749-42761 pushes the card to a graveyard and erases it. It has no token test, no `OnCreatureDies`, and does not clear `equipped_to` / `aura_attached_to`. The Orchard Spirit it often kills is a token, so
  its card lands in the opponent's graveyard. Hinata's own creatures have no death trigger, so nothing changes today.
- **Change.** Convert with the shared helper; do not patch alone. **Play:** probably none. **Effort:** S with the helper.
- **Same list, second site of SpellEffects_h_1x-7:** `ResolveExileAllModes` (38825) empties the two players' graveyards but not `opponent2_graveyard`.

### SpellEffects_h_3y-10. More draws that never reach the saved log
- **Theme:** bug (log only). **Value:** low-medium. The list in SpellEffects_h_1y-4 is not complete.
- **Evidence.** A script finds 30 places that feed `g_play_draw_sink` by hand. I read these; each counts the draw and none calls `LogDraw`: 16688 and 16728 (forced draws, one block twice), 26067 (`ResolveCastTriggerDraw`),
  32185 (Yusri's coin wins), 32206 (attack draws), 32235 (Leviathan), 33016 (attack modal draw). `FlushKeranosTriggers` (39499-39511) does it right, by hand.
- **Change.** Give `TrickDraw` (39164) a clearer name such as `DrawCardsReported`, let it return the number drawn, and use it here and at the sites already reported. Two behaviours to keep: some loops stop at an empty library,
  and 16688/16728 serve the opponent too.
- **While there.** It fills a vector of names on every draw, also in rollouts where nobody listens (39168). Pass null when neither the sink nor the logger is set, as 26061 does.
- **Size:** about -50 lines. **Play:** none; digests of affected decks change once. **Risk:** low. **Effort:** M with the earlier list.

## C. Repeats and allocations

### SpellEffects_h_3y-11. Land-mana bonuses: repeated walks and copied lists
- **Theme:** inefficiency / refactor. **Value:** medium for Accomplished Alchemist, Hydras and Panglacial Ramp; none elsewhere.
  1. **Two walks where one would do.** `LandTapBonusOfLand` (41569), `LandTapBonusAddToPool` (41580), `LandTapBonusColorMask` (41590) and `LandTapBonusForDef` (41608) each run `ForEachLandTapBonus` and then `LandTapMirrorBonus`. Both walk the whole
     battlefield, look up every card, and differ in one flag (41496 / 41547). Collect both in one walk. The additions do not depend on order.
  2. **The memo covers only the count.** `LandAuraMemo` (41862) saves the bonus of a land, but the typed credit and the colour mask walk again. Those two are asked for the same land in the same pool walk.
  3. **Copied host lists.** Every reader builds an `UntapLandHosts` vector, and a memo hit copies it (41930). `LandAuraBonus` (41996-41998) copies it to read one total. Return a `const UntapLandHosts&` into the memo.
     The memo keeps only two such sources (`kHostSlots`, 41865); a third is recomputed each time. This is speed only, no line is lost.
  4. **Four copies of "Auras on this land"**: 41640, 41672, 41702, 41745 (four more in `ManaOracle.cpp:1595`, MP 17541, DP 47262, 68744). One `ForEachLandAura(state, land, fn)`.
  5. **Two identical five-colour tables** (41417, 41446) and four copies of the "colour list to bit mask" loop (41597, 41601, 41755, 42077).
- **Size:** about -50 lines. **Play:** same. **Risk:** low-medium: the memo's rules are strict (41858). **Effort:** M.

### SpellEffects_h_3y-12. Small deletions and one-line gains
| Where | What | Size |
|---|---|---|
| 42866-42895, 42938-42942, and the tests at 53972-54445 | `MTG_REFLOAT_STATS` counters. No script or test names the flag. `analysis-Eldrazi Displacer Flicker.md:2466` records the A/B it answered; the levers are adopted | about -60 |
| 39122-39131 | `LargestAttackerHasDoubleStrike` repeats the double-strike half of `LargestAttackerScore` (39095). Let the score function call it | -5 |
| 40827-40836 | `LookTakeDigLegalNow` promises "the SAME predicate" as `PerformLookTakeDig`, but it is a copy of the loop in `SpellEffects.cpp` (from 1525). Extract `LookTakeDigMatches(card, types, max_mv)` | -8 |
| 42539 | `SoulfireFaceDamage`: unused third argument; one caller passes it (TS 53249) | -1 |
| 38808 | `ResolveExileAllModes`: unused `controller` | -1 |
| 38811-38818 | second copy of the token-number test at 7222 (also in SpellEffects_h_1x-9) | -6 |
| 42253-42272 | `ScaledManaCreatureCount` searches for "the first scaled land" twice when no source is given; the first search (42229-42237) already has it | -10 |
| 42701-42702 | copies the top card, then erases it from the library; `DrawTop()` moves it | -1 |
| 43261 | copies a whole 368-byte `Permanent` for each permanent only to clear `tapped`. Split the tapped test out of `RitualTapAheadSource` | -1 |
| 43271-43290 | two more colour switches. Give `ManaPool` and `ManaCost` an `Of(Color)`; a script counts 29 such switches in `src/` | -18 here |
- **Play:** same for all. **Risk:** low. **Effort:** S each.

## D. Comments

### SpellEffects_h_3y-13. Comments above the wrong function, or no longer true
**In the wrong place**

| Lines | Describes | Sits above |
|---|---|---|
| 38075-38081 | the "tapped and attacking" token triggers (code from 38323) | Militia's Pride (38083) |
| 38879-38889 | `LegendRuleSbaCheckpoint` (38908) | the type-statics comment and function (38890, 38900) |
| 39470-39474 | `ResolveDrawTriggers`, "THE FLUSH" (39589) | Keranos globals and `FlushKeranosTriggers`, 115 lines earlier |
| 41453-41456 | `ForEachLandTapBonus` (41540), which has its own comment | `LandTapBonusQualifies`, whose comment then repeats the same text |
| 42851-42864 | `AddRefloatContribution` (42906) | the statistics counters |
| 43556-43566 | `SpendSurplusOnDamageSinks` | `AddManaCosts` (43567) |

**No longer true**
- 38570 says the world rule runs at "every legend-rule SBA site". It does not at `LegendRuleSbaCheckpoint`: that calls in only for a duplicate legend (38914). Harmless today: the cast, Genesis Wave and combat all call the full function.
  Item 3's change does not alter this; either add a world test there or correct the sentence.
- 38564 and 38609 give CR 704.5m for the world rule. That is the Aura rule, as 38484 says; the world rule is 704.5k. Same at `EffectHandler.cpp:413`.
- 40851-40854 leaves the Aether Vial trade-off "to a future bounded search branch". That branch exists, was measured and is off by your decision (`MTG_VIAL_AXIS`, `EngineFlags.h:2987-3030`). Point to it.
- 40988-40990: "nothing reads exiled cards". `GameState::exile` exists and linked exiles are read from it (37915). The fuel card is erased, not exiled (two similar sites are in SpellEffects_h_2x-14).
- 42804-42824 belongs to a "FLOATING mana (NOT a literal untap)" model; the literal untap has been the default since 2026-09-01 (42979). The number is now only the planner's credit.

**Play:** none. **Effort:** S. One comment-only commit.

## Checked and healthy
- **Draw pings (39193-39636).** Iterative, bounded by the kill, no recursion, and the watermark makes a second flush free. The table of 8 is safe: only the two legendary Niv-Mizzets have the ability.
- **Coin flips (39674-39861).** Keyed by card and flip number, and folded into both the search key and the dominance key (TS 136331-136341, `Dominance.h:1548-1559`). Prediction and result differ only in blind mode, on purpose.
- **Combat-paid doublers (39954-40230).** Dense but consistent. Two targets and four sources are fixed limits; a third target cancels the credit, it does not invent one.
- **Day/night boundary (38046).** The two steps match the rule for an opponent who casts nothing.
- **`ApplyCastLifegain`.** The storm loop ignores the landfall upgrade and the opponent-target exit ignores copies (38975, 39005), but Weather the Storm is the only storm card and has neither.
- **`TapAheadUndo` (43394).** Restores the float, the taps and the pending Spirits on every exit.
- **`ApplyTrickPayload` (40292).** Counts are re-read for each copy, in printed order.
- **`MTG_TRICK_TRACE`, `MTG_SOULFIRE_TRACE`.** Keep: both are described in design documents as lockstep tools.

## Suggested order
1. Items 3, 7 and 12, then the comment commit (13): small and safe.
2. Item 2, as its own commit with its tests.
3. Item 11, then 5, with an identity check on the decks named.
4. Items 4, 6, 8 and 9 as play-changing work, 9 with the shared leave helper. Item 1 after asking the user.

## Coverage
- **My half.** The gaps in the first report add up to 9,642 lines; the second half starts at 37884. I read all of it, comments included: 37884-38087, 38481-40445, 40798-41331, 41361-42364, 42399-42770, 42796-43093, 43158-43594, 44301-44307.
  I also skimmed 37860-37883 and 41332-41360 for context.
- **Outside the stretch,** only what a finding needed: callers, the providers named, `Library.h`, `ManaPool.h`, `Card.h`, the doubler probe in TS, the Morph notes.
- **Not traced:** whether Eldrazi Displacer can target a token; every caller of `EnforceLegendRule`; the effect of item 4 deck by deck.
- **Counting limits.** Pattern counts come from regular expressions and are close, not exact. No speed claim here was measured.
