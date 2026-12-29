# Shrines, area C: the remaining cards, legend rule, provider, deck-level work

Source: worktree at 231a54ffc, oracle text from `scryfall.json`. Nothing here was built or run: every claim is from reading code.
Everything marked PROVISIONAL needs the USER's sign-off. Paths: TS = src/ai/TurnSolver.cpp, MP = src/ai/ManaPayment.cpp,
SEh / SEc = src/core/SpellEffects.h / .cpp, DP = src/ai/DecisionProviders.cpp (.h = DPh), GE = src/core/GameEngine.cpp.

Deck census: 24 lands, 36 enchantments (19 Shrines, 10 different ones), 15 castable names. No creatures, instants or sorceries.

## 0. Findings that change the plan
1. **Vivid Meadow is NOT a pure data entry.** SEh:58487-58495 returns hard-coded {U} for any counter land whose first colour is not
   {C} and whose counters are gone (`kU`). A spent Vivid Meadow would tap for blue. One-line fix below.
2. **The list resolves to EnchantedEveningProvider today**: DP:40357 sets `enchanted_evening` from Sterling Grove's
   `grants_other_enchantments_shroud`; routed at DP:41090, ahead of `anti` (fetchlands, DP:41295). That provider's
   TutorCandidates (DP:48851) offers only lock pieces, one mana Aura and Presence, so the Grove would never find a Shrine, and its
   PlanListAdmit (DP:48916) refuses a second Grove. Its own provider is required before any measurement.
3. **Sanctum of All shuffles in upkeep**, so a card a Grove put on top in the previous main phase is lost whenever we search the
   library. The Grove belongs in the upkeep AFTER the Sanctum of All trigger. The window exists and is in the right place (section 5).
4. Serra's Sanctum has no exact precedent: Nykthos / Three Tree City need a {2} feeder. The closest is the scaled mana dork family.

## 1. Serra's Sanctum
Entry: types Land, supertypes Legendary, template `basic_land`, `produces ["W"]`, new `mana_per_own_enchantment: true`.

New param `bool mana_per_own_enchantment = false;` (CardDatabase.h next to `mana_per_devotion`, ~6126; parse at CardDatabase.cpp:3567;
list it in src/cards/LandAbilityClasses.h:35-36 as a mana key, or Blood Sun's classification has an unknown key).

Recommended route: **widen the scaled-dork predicate, not IsScaledManaLand.** IsScaledManaLand (SEh:41936) means "feeder > 0 and a
chosen colour", and its readers subtract a feeder. IsScaledManaDork (SEh:40808) means "one free tap yields a live count", which is this
card. Its comment records that widening this one predicate taught every downstream site Accomplished Alchemist.
- SEh:40808 `IsScaledManaDork`: return true for the param BEFORE the `IsCreature()` test.
- SEh:40846 `ScaledDorkCount`: for the param, count permanents we control with PermanentIsEnchantmentNow (SEh:7311). Auras count
  (Utopia Sprawl, Wild Growth, Paradox Haze) and tapped state is irrelevant. The Sanctum itself is not an enchantment.
- SEh:40828 `ScaledDorkCountsCard`: for the param, `c.IsEnchantment()`.
- SEh:41875 `PermanentManaYield`: the scaled branch omits LandAuraBonus (creatures cannot carry a land Aura). Add it for a land. A Wild
  Growth on the Sanctum is legal and is a searched host.
- SEh:41904 `CastGrowsScaledDork` and SEh:41883 `FeedsLiveScaledDork`: replace the creature gate by ScaledDorkCountsCard.
- **Zero enchantments = not a source.** Add to SEh:40986 `ManaSubtypeGateLive`: param set and count 0 -> false. The payers and the
  feasibility oracle already read it: SEc:4063, 5689; MP:1167, 1466, 1897, 2577, 11861, 19725; SEh:69933.

Free once the predicate is widened: greedy tap MP:828, backtracker SEc:6278, max-flow oracle SEc:4071, bounds SEh:69205 (which adds the
Aura bonus itself), colour cap (SEh:69308), viewer pre-tap output MP:20031, tap-last rank 61 (DP:11637).

Sites that also test "is a creature / ManaDork" and must be opened (each is a silent miss otherwise):
- **SEc:7223, the payment memo key**: requires `tmpl == ManaDork`. Drop that test for this param, or a payment stored at 3 enchantments
  replays at 5 or at 2 (phantom mana). MOST IMPORTANT correctness site.
- SEc:5057 (yield sort) runs over dorks only: no change.
- **TS:127547-127553, the land signature**: append e.g. "en", or the Sanctum folds with a Plains as a land play.
- TS:82212, batch prepay grown-scaler decline: `if (!b.card.IsCreature())` skips lands, so the prepay taps the Sanctum at its
  plan-start count. Let a param land fall through to the `batch_feeds` test.
- TS:19449, 78277 (traits), 45435 (emission ceiling: `hd->card.IsCreature()` at ~45441).
- TS:102350-102361 (the ceiling's plain-member whitelist): refuse a param land being played, as it refuses IsScaledManaLand.
- SEh:43011, 63548, 69494, 69644 already decline scaled dorks. MP:9370 stands the colour-exact test down; MP:9463 (scaled_exact) credits
  {W} without limit. Both sound.
- ManaOracle.cpp:3066-3068 records counted CREATURES: extend to enchantments, or the oracle reports false gaps.

**Mid-turn growth** (cast an enchantment, then tap for one more):
- Flat credit: ScanDorkGrowthGroups TS:24110 picks the land up through the predicate (group on a new `ench` marker, `Counts()` tests
  IsEnchantment). Remove the `IsCreature()` gates at TS:104608 (subset credit) and TS:106952 (odometer bound).
- Payment walks: SubsetPayableWithFilters tests IsScaledManaLand at TS:13574. Add an enchantment-growth arm that sets
  `scaled_land_growth`, sorts cheapest first (as TS:13620), and pushes the resolved enchantment onto the scratch board (as
  TS:13795-13804). Skip land Auras, which their own branch attaches, or they count twice.
- Sequential walk: same arm at TS:15825-15849 (`grows_scaled_land`).
- Supply gate SpwfProvablySupplyShort TS:12868-12885 and the exec-feas ceiling TS:105363: add +1 per persisting enchantment cast per
  untapped Sanctum. Both are upper bounds, so over-counting is safe and under-counting makes a line unfindable.
- Leaf bound TS:76902: same addend.
- Order: a twin of DevotionOrderDomain (TS:9776, used at TS:105112), so the payable-order search tries other cast orders.
- ScaledLandCreaturePersists (TS:13463) already refuses a duplicate legend. Use it for every growth credit.
- The Grove's cost is paid before it is sacrificed, so tapping the Sanctum for {1} still counts that Grove.
No game-search branching on mana is added: which land taps when stays with the payer.

Legendary: one copy in the list, so the land legend rule never fires here (it is covered anyway, section 4).

## 2. Vivid Meadow
Entry: copy of Vivid Creek with `produces ["W","U","B","R","G"]` (W FIRST: `front()` is the free colour), `enters_tapped`,
`enters_with_mana_counters: 2`.
Code: SEh:58487-58495, return a static one-colour list for `def.params.produces.front()` (table of five plus {C}) instead of `kC : kU`.
Creek (front U) and Tendo Ice Bridge (front C) are unchanged. The other readers use `front()`: MP:953, 20061, 21365.
Note: a counter land switches the payment memo off (SEc:7150, `scaling_bail`), so boards with Creek or Meadow pay uncached. Speed only.

## 3. The three odd cards
**Sphere of Safety {4}{W}.** The opponent never attacks in autonomous or human play, so the tax does nothing. Implement: an enchantment
permanent with the clause bracket-noted. NOT inert: it is an enchantment (+1 Serra's Sanctum) and a legal Grove target. The cast must stay
offered. PROVISIONAL deferral: the attack tax.

**Sanctum of Tranquil Light {W}.** A one-mana Shrine: +1 to every Shrine count, +1 Sanctum mana, counts to six, legal for Sanctum of All.
Its {5}{W} ability (minus {1} per Shrine; generic only, so never below {W}) taps a creature. Nothing reads an opposing creature's tapped
state and tapping our own Spirit is never better. Precedents: Rimescale Dragon (USER-approved 2026-10-04), Shacklegeist and Staff of
Domination (both still provisional). USER-approved 2026-12-29 goldfish deferral: the ability; cost to the user: they cannot choose it in the viewer.

**Sanctum of Shattered Heights {2}{R}.** A Shrine body, plus "{1}, Discard a land card or Shrine card: X damage to target creature or
planeswalker". This is NOT provably inert:
- Targets exist: opponent spawns in 8 of 10 games (PopulateOpponentSpawns) and our own Spirit tokens.
- The cost puts a Shrine from hand into the graveyard, where Sanctum of All can put it onto the battlefield free. That cheats a
  Life's Web or Night's Reach (one copy each) held in hand, which the library search cannot find.
- Killing the opponent's creature gains nothing, and discarding a land has no payoff in this list.
**Implement it.** Params: `discard_damage_cost "{1}"`, `discard_damage_types ["Land"]`, `discard_damage_subtypes ["Shrine"]`,
`discard_damage_per_own_subtype "Shrine"` (X counted at resolution). No {T}, repeatable. Shape: append `DiscardDamageCreature` LAST to
PermAbilityMode (Permanent.h:162) and its mode tables (the SacTutorTop entry at TS:39791 shows where).
- Searched axis: the discarded card, one variant per distinct name. Precedents: Stromkirk Condemned (TS:61339-61373, "Discard a card:"
  cost) and Falkenrath Pit Fighter (`sac_outlet_discard_cost`).
- Target: autonomous = the largest opposing creature, else no activation offered on our own Spirits UNLESS there is no opposing creature
  and a Shrine is being discarded with Sanctum of All ours or in hand (then one Spirit, all identical). Human: every legal target.
- Sound fold, default ON: offer only discards of a Shrine while a Sanctum of All is on our battlefield or in our hand or library.
  Otherwise the activation changes nothing we can use. A deck with a land-in-graveyard payoff must not inherit it: put it in the provider.
- Two Sanctum of All in play is impossible, so one Shrine per upkeep (two with Paradox Haze) comes back: more than two discards per turn
  is only worth it across turns; leave the count to the search.
Calm Waters' discard does the same thing for free; firstmain.md must keep Shrines eligible there.

## 4. The legend rule
- Name-based over every permanent: EnforceLegendRule SEh:38415 groups by supertype and name with no card-type test, so legendary
  enchantments and lands are covered. Checkpoints: spell resolution EffectHandler.cpp:416, land drops LandPlay.cpp:381-447, the general
  SBA pass SEh:38716. A put by Sanctum of All must go through the shared enter cascade so that it reaches one of them (upkeep.md).
- The loser goes to its owner's graveyard (`CardOwnersGraveyard(...).push_back`), so Sanctum of All can see it.
- Choice: searched through the plan pin (LegendKeepPick SEh:12297) and surfaced as `legend_keep` when the copies differ. A new copy
  always differs by `entered_this_turn` (SEh:12275), so the human is asked although nothing on a Shrine reads it. Harmless; leave it.
- **A duplicate cast is worth nothing here.** Triggers need the permanent at the start of a step, so the second copy never triggers, and
  a dead duplicate cannot usefully be fetched while its twin is in play. It is better held as discard fodder (Calm Waters, Shattered
  Heights). The existing sound fold DuplicateLegendCastDominated (DP:4892) does not fire: its key whitelist (CardDatabase.cpp:177) fails
  closed on the new keys and on Grove / Sprawl / Wild Growth. Extend it:
  - STATIC: the upkeep / first-main trigger keys, Sanctum of All's keys, `discard_damage_*`. Argue it in the comment as above.
  - WATCH-FREE: the same plus Grove's three keys, `is_aura`, the land-Aura keys, `etb_choose_color`, `mana_per_own_enchantment`,
    `enters_with_mana_counters`, Haze's keys, and an allowance for keyword "Enchant".
  - Exception to check: a Spirit TOKEN makes the fold decline (DP:4908, `p.is_token`). Tokens here are vanilla; allow a token whose
    definition has no params, or the fold dies as soon as Life's Web triggers.
  - The graveyard argument must be restated: Sanctum of All READS the graveyard. Casting a duplicate puts a copy there; it matters only
    if the copy in play later leaves, which nothing in this deck does.

## 5. Sterling Grove
- Shroud never binds us: our Auras target lands or a player, and no other spell targets an enchantment. Paradox Haze targets a player.
- The tutor is searched in two places already:
  - main phase, one variant per candidate (TS:60011-60060);
  - the upkeep window before the draw: UpkeepTutorOptions GE:728, executor GE:1505-1518, rollout TS:99690-99708, fanned by the
    BoundaryFan (TS:142291), human prompt GE:1479-1507.
- The window is after every upkeep trigger, so it follows Sanctum of All's shuffle. Keep it there. With Paradox Haze, run it once, after
  the LAST upkeep's triggers: activating in the first upkeep risks the second search shuffling the card away. **Contract for upkeep.md:
  all trigger resolution, both upkeeps, happens before GE:1505 / TS:99690.**
- End of the opponent's turn is folded into the main phase. That fold is wrong with Sanctum of All in play (our upkeep search shuffles),
  but the upkeep window covers the need at the same {1}, paid from this turn's lands. No new window required.
- Mana: {1} in upkeep is this turn's mana, and float empties at the draw. The payer should use a land without an Aura; add a test.
- GAP: one activation per upkeep, by source name (GE:763). With two Groves and Calm Waters, the first card is drawn in the draw step and
  a second activation with the Calm Waters trigger on the stack draws the second one. Not reachable today. It needs a window before Calm
  Waters resolves. One Grove gains nothing from it. Suggest: build it with the first-main trigger work, as a completeness route.
- Waste: every main-phase target is emitted twice, with a LEAD twin (`lead_space`, TS:60057) that matters only if something draws later
  in the same main. Nothing in this deck does (Calm Waters resolves before any main-phase action). A provider hook dropping the twin is a
  sound fold and halves the fan.
- Targets: every distinct enchantment name is up to 15 options. Sound removals: a legend already on our battlefield, or already in hand.
  Any narrowing beyond that is the USER's. Draft ORDER: Sanctum of All; Infinite Rage; Stone Fangs; Paradox Haze (if a Shrine is ours);
  Fruitful Harvest; Life's Web; Calm Waters; Utopia Sprawl / Wild Growth (first when mana is under 4); the rest.
- Fetchlands: crack before activating, or the shuffle loses the card. The search sees this.

## 6. Provider: `ShrinesProvider : public DeckProvider`
- Routing: new flag `shrines`, set by params only this deck carries, on at least three cards (upkeep.md / firstmain.md keys, e.g. Sanctum
  of All's search and Honden of Infinite Rage's per-Shrine damage, plus `discard_damage_cost`). Return it ABOVE `enchanted_evening`
  (DP:41090); must also beat `anti`. Do not key on Sterling Grove, Serra's Sanctum or Paradox Haze. Register the instance near DP:34019.
- Name "Shrines"; Certificate NotAssessed (state: damage arrives at upkeep, first main and combat, doubled at six).
- Hooks: CastOrderRank, CastOrderTierName, CastOrderTotalByName, OrderOpaqueCastsByRank (the PanglacialRamp pattern, DP:66796-66831);
  TutorCandidates + TutorNeedsCandidate; EtbChoiceCandidates; FetchCandidates / LandSearchFetchPickOrder; ConsiderFetchHold;
  CleanupDiscardCandidates.
- LegendKeepIndex: default (keep the oldest).
- Second main: not needed. Nothing here gains from combat first (DeckUsesSecondMain false).

### Accepted cast order (USER, 2026-12-29)
No enchantment here has a cast or enter trigger, and this turn's upkeep and first-main triggers are already over when we cast. So the order
only affects mana: Auras first, cheap cards early (each grows Serra's Sanctum), generic-heavy cards last, where Sanctum's {W} can pay.
1. Wild Growth: mana this turn, {G} can pay for Utopia Sprawl.
2. Utopia Sprawl: mana this turn, and the colour we lack. It moves before Wild Growth when that colour is needed and its host would be tapped before its mana could be used.
3. Sanctum of Tranquil Light: one mana, pays itself back through an untapped Serra's Sanctum.
4. Sterling Grove: two mana, and its tutor is available afterwards.
5. Sanctum of All: five coloured pips and no generic; pay it when those colours are available.
6. Sanctum of Stone Fangs: cheapest damage Shrine.
7. Sanctum of Fruitful Harvest: three mana, repays X next turn.
8. Honden of Infinite Rage: three mana, main damage.
9. Paradox Haze: a second upkeep, needs Hondens or Sanctum of All to matter.
10. Sanctum of Shattered Heights: three mana, mostly a Shrine count.
11. Sanctum of Calm Waters: {3}{U}, cards next turn.
12. Honden of Night's Reach: {3}{B}, no effect on the goldfish beyond the count.
13. Honden of Cleansing Fire: {3}{W}, life only.
14. Honden of Life's Web: {4}{G}, bodies that attack a turn later.
15. Sphere of Safety: {4}{W}, last; an enchantment count only.
WHICH cards are cast is always searched. The order matters when a set is payable one way only, and for the d0 runner and playouts.
The nearest payable order rescues a set when the preferred order cannot fund it.

Main-phase activation order follows all casts: Shattered Heights' graveyard setup for Sanctum of All, then Sterling Grove's tutor at the end. Grove also retains its upkeep option. Tranquil Light's tap ability and Shattered Heights' damage-only activations are prunable in goldfishing (USER, 2026-12-29).

### DRAFT lands and fetches (USER-owned)
- A Forest-typed land first (Sprawl host, {G}): Temple Garden, Breeding Pool, Stomping Ground, Overgrown Tomb, basic Forest.
- Vivid Creek / Vivid Meadow on a turn that does not need the land's mana. Serra's Sanctum once two enchantments are ours.
- Fetch: the dual giving a Forest if we have none; then the most missing colours for the hand; {W} first when a Grove is held.
  Every fetch reaches at least four of the Forest duals. An untapped shock costs 2 life, which is nearly free here.
- Basics last, Mountain and Swamp only for a missing {R} / {B}. The best Forest is the one carrying the Auras.
- Fetch hold: nothing here rewards holding, except shuffling. Draft: no hold (Misty Rainforest already has none).
### Utopia Sprawl colour
All five colours are spendable (R: Rage, Heights; B: Fangs, Night's Reach; U: Haze, Calm Waters; W: Grove, Fire, Light, Sphere; G: the
rest), so there is NO sound restriction. Keep all five searched, ORDERED: colours no source of ours makes, needed-in-hand first; then
B, R, U, W, G (fewest land sources first). Hook: EtbChoiceCandidates (copy the shape at DP:67762).

## 7. How the deck wins
Damage: Infinite Rage X each upkeep; Stone Fangs X each first main; Spirits X more 1/1 each upkeep, attacking a turn later. Paradox Haze
repeats the upkeep part. Sanctum of All adds a Shrine per upkeep and doubles the others at six.

Hand-worked fast line (good draw, every trigger checked by hand, not run):
- T1 Forest dual, Sprawl. T2 land, Harvest (3 mana). T3 land; Harvest X=1; 3 lands + Sprawl + 1 = 5: Sanctum of All.
- T4 upkeep: search Stone Fangs (3 Shrines). First main: drain 3 (17), Harvest 3. Land; 4 + 1 + 3 = 8: Rage + Life's Web. 5 Shrines.
- T5 upkeep: Rage, Web and All trigger at FIVE Shrines, so no doubling. All resolves first and finds the sixth. Rage deals 6 (11), six
  Spirits. First main: Fangs triggers at six, so twice: 12. Dead on T5.
Trigger ORDER matters (All before Rage and Web): upkeep.md must resolve All first or search the order.
T4 looks out of reach: at most three Shrines by the T4 first main. Expect T5 at best, T6-T7 typical, and a tail past 8 when neither
Sanctum of All nor Rage / Fangs turns up. That is an estimate, not a measurement.
Horizon: 8 turns (unwon = 9) is the default and fits the fast and typical lines. Decide from data: measure the unwon share in the first
baseline. If it is large, the average is censored and slow cards look alike; then ask the USER about a longer horizon. No per-deck
horizon was found in test/regression_cases.sh, so changing it is a harness decision.
Search depth: a Shrine pays off one or more turns later, so d3 sees two later upkeeps. Watch d0 and shallow play for undervaluing
Shrines: the leaf playout must run the upkeep and first-main triggers.

## 8. Mana
- {W}{U}{B}{R}{G} from duals, Sprawl's locked colour, Wild Growth's {G}, vivid counters: all existing payer features.
- Missing: the two items above (Serra's Sanctum, the Meadow colour) and Fruitful Harvest's X mana of one colour (firstmain.md). Harvest's
  colour is a payment choice: float it so the payer commits it at spend, not as a game-search branch.
- Sprawl hosts: Forest-typed lands only (LandAuraHostOk). Shroud never blocks: our lands are not enchantments.
- Vivid counters: the payer already prefers the free colour. A counter is a real resource over a 5-7 turn game; no new rule proposed.

## 9. cards.json entries (oracle_text = scryfall text + the bracket notes above)
- Serra's Sanctum: types [Land], supertypes [Legendary], mana_cost "", template basic_land,
  {"produces":["W"],"mana_per_own_enchantment":true}
- Vivid Meadow: types [Land], mana_cost "", template basic_land,
  {"produces":["W","U","B","R","G"],"enters_tapped":true,"enters_with_mana_counters":2}
- Sphere of Safety: "{4}{W}", [Enchantment], template custom, {} + [PROVISIONAL: attack tax inert, the opponent never attacks]
- Sanctum of Tranquil Light: "{W}", [Enchantment], supertypes [Legendary], subtypes [Shrine], custom, {} + [PROVISIONAL: tap ability]
- Sanctum of Shattered Heights: "{2}{R}", [Enchantment], [Legendary], [Shrine], custom, {"discard_damage_cost":"{1}",
  "discard_damage_types":["Land"],"discard_damage_subtypes":["Shrine"],"discard_damage_per_own_subtype":"Shrine"}
Empty `parameters` on a custom card makes `watch_free` false (CardDatabase.cpp, "no params acts through code we cannot see"), which turns
the duplicate-legend fold off for the whole deck. Give Sphere and Tranquil Light a reviewed marker key, e.g.
`"inert_abilities_reviewed": true`, listed as STATIC.
New CardParams: mana_per_own_enchantment, discard_damage_cost / _types / _subtypes / _per_own_subtype, the marker.
One shared helper for the siblings: `CountOwnShrines(state, controller)` (permanents with subtype Shrine). Use it everywhere.

## 10. Tests
Unit (test/unit/test_shrines_rest.cpp; model: test_enchanted_evening_simple.cpp):
1. Sanctum + Grove + Sprawl (on a Forest) + Rage: PermanentManaYield 3. No enchantments: 0, cannot pay {1}. An opposing one: not counted.
2. Wild Growth on the Sanctum, nothing else: 1 {W} + 1 {G}.
3. Memo: same lands at 3, then 5, then 2 enchantments, payment of {4}{W}: unpayable, payable, unpayable. Run in one thread.
4. Growth: untapped Sanctum and Plains, three enchantments ours, hand Tranquil Light {W} + Cleansing Fire {3}{W}. The board makes 4,
   the pair costs 5. Plains pays Light, then the Sanctum makes 4 and pays Fire: the plan is enumerated and both resolve. With two
   enchantments ours it is not.
5. Vivid Meadow: extend test_mana_payment.cpp:1313: 2 -> 0 counters on {R}, then {R} and {U} fail and {W} pays.
6. Legend rule: a second Honden of Infinite Rage: one stays, one in the graveyard; same for two Serra's Sanctums by land drop.
7. Duplicate fold: Rage ours, Rage in hand: no autonomous cast; human play still offers it. Repeat with a Spirit token out.
8. Shattered Heights: 3 Shrines, opposing 3/3, hand Life's Web + Forest, {1}: Web to the graveyard, 3 damage, creature dies. No creature
   on either side: not offered. No Sanctum of All anywhere: not offered autonomously, offered to the human.
9. Grove in upkeep with Sanctum of All searching the library: the Grove's card is the card drawn. With Haze: same, one activation.
10. Grove upkeep {1} with a plain Island and a Forest carrying Wild Growth: the Island taps.
11. Routing: the list resolves to "Shrines"; the Enchanted Evening list still resolves to "EnchantedEvening". Also update the routing
    table test in test_pirates_provider.cpp:427.
12. Cast order total: 15 names, 15 distinct ranks.
Scenarios (test/scenarios/shrines_*.json, `expect_win_turn`):
- `shrines_fangs_six_lethal`: turn 5 at main start triggers, opponent 12, six Shrines incl. Fangs and All: win 5. Opponent 13: not 5.
- `shrines_grove_finds_rage`: upkeep resume, opponent at N, Grove + one {1} source, Rage only in the library: wins one turn earlier than
  with the Grove removed. Set N once upkeep.md's semantics are built.
- `shrines_sanctum_growth`: a turn whose lethal set needs the grown Sanctum.
- `shrines_heights_cheats_web`: Life's Web in hand, uncastable, Heights + All ours: discard now, Web enters next upkeep.

## 11. Viewer decisions
| Choice | Surface | Status |
|---|---|---|
| Grove target, main phase | `main_phase` variant (`sac_tutor_top_cost`) | exists |
| Grove in upkeep, target or hold | `tutor_etb` (upkeep activation) | exists |
| Utopia Sprawl host and colour | plan variant; `choose_color` | exists |
| Wild Growth host | plan variant | exists |
| Legend keep | `legend_keep` | exists |
| Fetch target, shock payment | land drop / activation | exists |
| Sanctum / Meadow manual tap | pre-tap faces (MP:19820, 20031) | free; test it |
| Heights: which card, which target | new `main_phase` ability + `target` | NEW: add rows to scripts/audit_viewer_decisions.py and tools/play/DECISIONS.md |
| Tranquil Light tap; Sphere tax | none | Tranquil Light goldfish deferral approved; Sphere tax provisional |

## 12. Order of work
Meadow fix and entry; Sanctum count and payer sites with tests 1-3; growth sites with test 4; provider and routing (after the siblings'
params exist); Heights; duplicate-legend fold; lead-twin fold. Riskiest: the growth and memo sites of section 1.

## 13. For the USER
1. Cast and activation order accepted 2026-12-29; Wild Growth before Utopia Sprawl, with the payable colour fallback above.
2. Tranquil Light's tap ability deferral approved 2026-12-29. Sphere's attack tax deferral remains provisional.
3. Any limit on Grove targets beyond dropping legends we already have? Default: none.
4. Land, fetch and Sprawl colour preferences as drafted?
