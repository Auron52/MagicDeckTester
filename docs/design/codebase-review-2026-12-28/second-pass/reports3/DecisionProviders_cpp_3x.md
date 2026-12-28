# Review, third pass: src/ai/DecisionProviders.cpp, stretches the first reviewer did not read closely (first half)

Read-only. Nothing was built, run or changed. "DP" = `src/ai/DecisionProviders.cpp` in the snapshot; "TS" = `src/ai/TurnSolver.cpp`.
**READ** = read in the code or a document; **COUNTED** = by grep or script; **INFERRED** = reasoning, not run.

Which stretches these are is in the coverage section at the end. In short: Shades (from the land rules), Walls, Spirits, the shared fetch helpers, Gods,
Buyback, Coin Flip and Black Drain. Most of it is healthy. The best results are three rules that do not do what their own comment says,
and about 170 lines that a stricter, adopted switch has made unreachable.

| # | Finding | Changes play | Effort |
|---|---|---|---|
| 1 | Two more name-only card reads: Buyback's keep buckets and Spirits' discard | yes | S + A/B |
| 2 | Fiery Gambit cannot stop at exactly 5, 7, 9 or 11-15 wins | yes | S |
| 3 | Walls does not count a Flooded Strand as a land drop or a colour source | yes | S + A/B |
| 4 | Gods: about 85 lines behind two switches that always refuse first | no | S |
| 5 | Buyback: four older switches replaced by stricter USER rulings | no | S |
| 6 | Walls: a second Arcades is valued like the first | yes | S + A/B |
| 7 | Spirits: Millicent is moved ahead of its rank even when the rank order pays | possible | S + A/B |
| 8 | Small exact duplicates | no | S |
| 9 | Walls: up to five library scans for one Zenith policy | no | S |
| 10 | Hand-order ties in two more discard rules | yes | S, your order |
| 11 | Comments that no longer match | no | S |

---

## DecisionProviders_cpp_3x-1. Bug: two more places ask a name-only card for its subtype

**Theme:** bug. **Value:** high. **Changes play:** yes (Buyback, Spirits). **Effort:** S, plus an A/B per deck.

This is top item 1 of `merged-bugs.md`; these two sites are not in its table. READ: `CardHasSubtype(const Card&, ...)` (`SpellEffects.h:13766`)
looks only at `c.m_subtypes`, with no fallback to the definition. A hand or library card is built from its name alone
(`DeckLoader::MakePlaceholder`), so the answer is always false.

| Site | Code | Effect |
|---|---|---|
| DP 34846, Buyback `KeepKeys` | `if (fetch \|\| CardHasSubtype(c, "Forest")) { forest_soon = true; }` on a hand card | A Forest or Breeding Pool in hand does not count as a coming host. Only a fetchland does |
| DP 32671-32672, `SpiritsSoulsBlackAccess` | `CardHasSubtype(c, "Plains") \|\| CardHasSubtype(c, "Island")` on library cards | A Flooded Strand never gives black access. The whole library loop (32669-32675) can only return false |

**Buyback, what goes wrong.** Take a hand of Forest, Island, Utopia Sprawl, Brainstorm and no fetchland, with no Forest in play. `forest_host`
and `forest_soon` are both false. So:
- Sprawl scores 0 in the early accelerator pick (34923-34926) instead of 3, and is left out;
- its mana priority becomes 15 instead of 70 (34937-34938), below every land.

The USER's words above the function are "Early we should keep at least one acceleration source". `KeepKeys` also ranks Brainstorm's put-back and the
Anvil imprint, so this is not only a cleanup matter: the put-back fan admits only the pairs the keys allow.

**Spirits, what goes wrong.** With Lingering Souls and a Strand but no black land, Souls should be the first threat shed (the comment at
32609-32612 says so). It is ranked as an ordinary threat instead. The deck plays 4 Strand, 2 Godless Shrine and 1 Watery Grave. The deck's
own note measured that the discard ranking rarely fires (1 game in 300 at d3), so expect a small effect.

**Change.** Use the definition: `CardHasSubtype(ZoneCard(c), ...)` at both sites. Two lines. At 34846 `d` is already in hand.
**Test:** `test_spirits_discard.cpp:20-60` fills zones with full definition cards, so it cannot see this. Build them with `MakePlaceholder`.
COUNTED: no unit test or scenario names Semblance Anvil, so Buyback's buckets have no test at all; add one for this hand.
**Safer still (S):** let `CardHasSubtype` fall back to the definition when `m_subtypes` is empty. That would close the class, but it needs a check
that no caller relies on a stripped permanent (a land that lost its types, a face-down card).

**Scan result, so nobody repeats it.** I scanned `src/` for loops over hand, library, graveyard and exile with a direct type, cost, subtype or
power read, then opened the hits not already known. Everything else already reads through the definition. One more site needs a look outside my
range: DP 4055-4060 (Stuffy Doll `hand_reflector`), which puts a hand card into a probe permanent, asks `CardHasSubtype(c, sub)`, then reads its
combat power. I did not trace that one to an effect.

## DecisionProviders_cpp_3x-2. Bug: Fiery Gambit cannot stop at 5, 7, 9 or 11-15 wins

**Theme:** bug (a fixed list hides a line at every budget). **Value:** medium. **Changes play:** yes, Coin Flip only. **Effort:** S.

READ, `CoinFlipProvider::FieryStopCounts` (DP 35297-35315): stops 1, 2 and 3 are always offered, and larger ones only when the count is 4, 6, 8,
10, 16 or 32. The loop ends at the first lost flip. A lost flip means the spell does nothing (card text; `EffectHandler.cpp:496-517`).

Each won flip also makes two Treasures per Tavern Scoundrel and one luck counter on Chance Encounter (`SpellEffects.h:39775-39793`). So more wins
are worth more even past the third.

**Example.** Tavern is in play and the flips are win x5, then a loss. The list offers 4. Stopping at 5 gives the same spell and two more Treasures,
and it is never offered. The function has no `DecisionUnpruned()` exit, unlike `FreneticStackCounts` just above (35250), so neither a large
budget nor the unpruned audit finds it.

**Change.** Remember the last winning count and add it when the loop ends, if it is not already in the list. Three lines and at most one more
option. The smaller milestones could then go, but only if nothing wants fewer flips used (the later flips of that card number shift); leave them.
**Human play** has its own list (TS 55104-55121: 1, 2, 3 and the luck need) and has the same gap. A viewer user cannot choose 5 either.
**Risk:** low. Check with a unit test on a seed whose tape wins five times, then the Coin Flip rows.

## DecisionProviders_cpp_3x-3. Bug: Walls does not count a Flooded Strand as a land drop or a colour source

**Theme:** bug. **Value:** medium. **Changes play:** yes. **Effort:** S, plus an A/B.

READ in `cards.json`: Flooded Strand has `"produces": []` (so has Arid Mesa), while Windswept Heath lists W, B, R, G. The deck plays 2 Strand and
4 Heath, and a fetchland cracks on play for this deck (`analysis-Walls.md`, "Fetch-hold review"). Its Strand can find Temple Garden, Hallowed
Fountain, Breeding Pool or Spara's Headquarters. Two functions treat empty `produces` as "makes no mana":

| Where | Effect when Strand is the only untapped land in hand |
|---|---|
| `WallsBuildShedPlan`, 31954-31955 | `land_in_hand` stays false, so next turn's mana is one too low and threats are judged uncastable. Its colours are missing, so it is never the coverage land |
| the land sort, 32091-32100 | Strand has 0 colours, so it sorts below every basic and sheds first. The comment there says a basic "sheds before a dual / fetch / triome" |
| `PutTargetPolicy`, 32309-32316 | `land_drop` stays false, so available mana A is one too low. A decides the Jaddi, Blossoms and withdraw rules, and this is a hard gate at every budget |

The Spirits code handles the same card by hand (`SpiritsIsStrand`, mask 7 at 32714), which shows the data gap is known in one place only.

**Change.** One helper in this provider: a land with `fetch_land_types` counts as one untapped source, with the colours of the lands it can still
find. Use it at the three places. About 15 lines. Do not change `produces` in the card data: many readers treat it as "taps for mana".

**Same function, second gap (READ).** `mana_avail` (32280-32295) counts untapped permanents only and ignores `s.floating_mana`. After Overgrown
Battlement has been tapped for {G}{G}{G}, the rules see less mana than the player has, and the "nothing payable" withdraw test (32440-32455) can
miss a target the float would pay for. I did not find a game that shows it. Add the green and any-colour float to A in the same change.

## DecisionProviders_cpp_3x-4. Gods: about 85 lines behind two switches that always refuse first

**Theme:** dead-code. **Value:** medium. **Changes play:** no, at defaults. **Effort:** S.

READ, `GodsProvider::CollectedActionAllowed` (DP 33728-33893). Two default-on rules return false for a whole action kind at the top:

- 33744: `if (no_bank && a.kind == BankManaTap) return false;`
- 33777: `if (pharika_skip && a.kind == PharikaExile) return false;`

Everything below that handles those two kinds can never run:

| Lines | Switch | About |
|---|---|---|
| 33802-33813 | `MTG_GODS_PHARIKA_CLASS` | 12 |
| 33814-33830 | `MTG_GODS_PHARIKA_NOGOD` | 17 |
| 33831-33859 | `MTG_GODS_PHARIKA_GOD_ONE` (also a slot in `HeuristicArm.h:855, 2093`) | 29 |
| 33860-33875 | `MTG_GODS_BANK_FACE` | 16 |
| 33713-33741 | their declarations, written twice | 11 |

COUNTED: none of the four names is in `test/`, `scripts/` or `tools/`. The skip and the bank prune were adopted later than the four finer rules
(`analysis-gods.md:341` and `:367`, against `:118-139`), so the finer rules were simply left behind.

**This corrects the earlier advice.** The first review and its check said not to delete `MTG_GODS_PHARIKA_NOGOD` because it "remains an experiment
pending a larger comparison". That note (`analysis-gods.md:135`) is older than the skip. Setting the flag today changes nothing.

**Change.** Delete the four blocks and flags. `=0` on either adopted switch would then restore the full menu, not the finer one; say so in its
comment. The document's record of the four stays as the evidence. **Risk:** low. Do it with the shared rules object already proposed in
DecisionProviders_cpp_3-8.

## DecisionProviders_cpp_3x-5. Buyback: older switches replaced by stricter USER rulings

**Theme:** dead-code. **Value:** medium. **Changes play:** no, at defaults. **Effort:** S.

READ. The USER's prunes of 2026-12-13 are on, and each contains an older, looser rule that is still coded:

| Older switch | Where | Why it cannot act |
|---|---|---|
| `MTG_BUYBACK_CAPSIZE_PRUNE` | 34346-34359 | `MTG_BUYBACK_NO_CAPSIZE` already returned false at 34334. `analysis-Buyback.md:1090`: "that exception is gone" |
| `MTG_BUYBACK_CAPSIZE_TARGETS` (known) | 34588-34601 | Same. Capsize is never cast |
| `MTG_BUYBACK_SELF_COUNTER_PRUNE` | 34567-34586 | The test is `prune \|\| BuybackNoSpellBurstOn()`; the second is on (`:1091` says it closes the rider by itself) |
| `MTG_BUYBACK_HEATH_FIRST` | 34523-34527 | It is the `else` of `MTG_BUYBACK_LAND_TYPES`. The land-type pick already applies the rule at 34498-34499 |
| the non-instant `fallback` in `AnvilImprintCandidates` | 35102, 35108-35110 | `MTG_BUYBACK_ANVIL_INSTANT_ONLY` is on |
| `MTG_BUYBACK_ANVIL_FODDER=0` branch | 35073-35086 | Used only when the fodder order is off |

About 55 lines and four flags (two with slots in `HeuristicArm.h`). COUNTED: the names are in no test, script or tool.
**Keep** the dominance argument at 34576-34582: it is the reason the Spell Burst prune is safe. Move it to `BuybackNoSpellBurstOn`.
**Same pattern in Shades:** `MTG_SHADES_LILIANA_PLUS1` (31384) is read only when `MTG_SHADES_LILIANA_LETHAL_ONLY` is off. The every-turn rule
contains the entry-turn rule.
**Risk:** low. These replace agent rules by the USER's own, so nothing is pending; the only loss is the older `=0` baseline.

## DecisionProviders_cpp_3x-6. Walls: a second Arcades is valued like the first

**Theme:** bug (value estimate). **Value:** low-medium. **Changes play:** yes. **Effort:** S, plus an A/B.

READ, `WallsProvider::ComboCardValue` (DP 31709-31774). A second Assault Formation is worth 0 while one is out (31734), added after a play sweep saw the
plan cast two. Arcades has no such line: with one already in play, `is_arcades` still earns its body plus the toughness of every defender
(31761-31770). The new copy dies to the legend rule at once.

The general duplicate-legend prune does not catch it. It covers vanilla and lord templates, or cards whose data proves them inert
(DP 4915-4950); Arcades is a `custom` card with an enter trigger. The deck plays 4 Arcades. `EvalCard` returns this value directly (TS 20916).

INFERRED: the search can still see that the cast is poor where it plays the turn out. The cost is in the playout past the horizon and at depth 0,
where four mana can go into a dead card, and in plan order.
**Change:** `if (is_arcades && arcades_bf) { out = 0; return true; }`, beside the Formation line. The cast stays offered.

## DecisionProviders_cpp_3x-7. Spirits: Millicent is moved ahead of its rank even when the rank order pays

**Theme:** bug (against the USER's order). **Value:** low. **Changes play:** possibly. **Effort:** S.

READ, `SpiritsProvider::ArrangeCastOrder` (DP 32562-32596). When a Vialed White Orchid Phantom will destroy one of our own untapped lands, it moves
Millicent in front of the Vial put if the new order can be paid. It never asks whether the original order could be paid.

The comment gives the reason as "the preferred Phantom-first order is then not the payable order". With spare mana both orders pay, and the USER's
order ("Millicent last") is changed for nothing. The callers do not check first: TS 19442 and TS 96093 call it right after the rank sort.
**Change:** return early if `OrderPaysSequentially(s, actions, order)` already holds. One line; the probe is memoised.
**Risk:** low. The usual gain of the late slot is Millicent's affinity, so I expect few games to move.

## DecisionProviders_cpp_3x-8. Small exact duplicates

**Theme:** refactor. **Value:** low-medium. **Changes play:** no. **Effort:** S each.

| What | Copies | Suggested |
|---|---|---|
| "First three distinct names, protected cards only when all are" | 32188-32200 (Walls) = 36941-36953 (Black Drain) | `FirstDistinctNames(hand, ranked, protected, width)`; -14 lines |
| "Nothing is attached to this permanent" | 35449-35457 = 35556-35565, both inside `TavernVictimCandidates`; near copies at 979 and 33766 | one inline `HasNoAttachments(s, p)`. 8482, 8583 and 9431 test Auras only: leave them |
| "Does a card of ours on the board or in hand have property X" | 36558, 36587-36618 (four loops), 37113, 37242-37246 | one `AnyOwn(s, me, zones, pred)`; about -35 lines |
| The Consuming Vapors test | lambda in `BlackDrainEdictSetup`, `BlackDrainIsVapors` (37038), inline in `OffersCastNow` | use the function; move it up |
| Colour bits from `produces` or a cost | 5046, 29096, 31858-31875, 37708-37721, 47168, 60914 | one `ColourMask(vector)` and `ColourMask(ManaCost)`. 5046 drops {C} and 60914 keeps it, so give that choice a parameter |
| Spirits land slots `kSlotCol` / `kSlotN` | 29113-29114 = 32701-32702 | one pair of constants, so the fetch rule and the discard cannot drift |
| `BuybackPoolInLibrary` | 34613-34618 is `BuybackLibraryHas(pl, "Breeding Pool")` (34441); `KeepKeys` writes the scan a third time | call the helper |
| The Green Sun's Zenith test | `WallsIsGsz` (31877) written out at 32307 and in the Jaddi block | call the helper |

`FillSlots`, the Walls shed plan and the Black Drain shed plan are long but read in clear numbered steps. I would not split them.

## DecisionProviders_cpp_3x-9. Walls: up to five library scans for one Zenith policy

**Theme:** inefficiency. **Value:** low. **Changes play:** no. **Effort:** S.

READ, `WallsProvider::PutTargetPolicy` (DP 32258-32459). It is computed once per action enumeration that sees a Zenith (TS 51770). Inside one call
the library is walked for a 0/4 defender, for Arcades, for Tree, and for the payable-target test, and the hand is walked three times. The scans depend
only on which of six card classes the library holds.
**Change:** one pass that records a class mask, and the lowest mana value per class, then plain tests. About 25 lines fewer. The gain is on this deck
only and I have no profile. By the deck's note a Zenith is part of 23% of emitted plans, so it is worth doing when item 3 opens the function.

## DecisionProviders_cpp_3x-10. Discard ties that end on hand order: two more decks

**Theme:** bug (against the "no ties" rule of 2026-12-26). **Value:** low-medium. **Changes play:** yes. **Effort:** S once you give the order.

More sites of DecisionProviders_cpp_3-12. READ:

- **Gods**, `GodsDiscardTier` (33432-33446) with a `stable_sort` on the tier alone (33480). All 22 God cards share one tier, all land names share tier 8, and
  Looting, Careful Study and Magus share tier 7. The order also drives the put-back ranking and cleanup keeps a single candidate (33507), so hand
  order really decides.
- **Spirits** lands (32704-32760): Hallowed Fountain, Godless Shrine and Watery Grave share a class, as do Plains and Island. When they fill the
  same slot, hand order decides.

Shades and Black Drain are fine. In Buyback the ties are deliberate: tied names are offered together. The missing orders are yours to give.

## DecisionProviders_cpp_3x-11. Comments that no longer match the code

**Theme:** docs. **Value:** low. **Changes play:** no. **Effort:** S.

- 36751-36752: Black Drain's discard is "DEFAULT ON pending the USER's approval of the draft". `analysis-Black Drain.md` records your two last
  answers as CLOSED and the adoption bar as met.
- 37003 and 37033: Toxic Deluge is matched by NAME because "its params are being written in parallel". The parameter now exists
  (`pay_x_life_all_creatures_minus_x`) and `OffersCastNow` (36665) already uses it. Use it in `BlackDrainIsDeluge` too.
- 36586: the comment above `BlackDrainLifegainPayoffAvailable` stops in mid-sentence; the rest is inside the function.
- 34346: "=0 restores full autonomous casts" is not true while `MTG_BUYBACK_NO_CAPSIZE` is on. Goes with item 5.

---

## Healthy, or left alone

- **Shades.** The land, Myriad, Liliana and Gauntlet folds each state their proof, and check it against the live list. The discard order is complete
  and has no hand-order tie between different cards.
- **Black Drain.** The cast order gives each card its own rank, and the main-2 restriction has a matching plan filter.
- **Fetch helpers (32955-33133).** One predicate each and used by both the executor and the search. The only engine-side name test is
  `LegacyImmediateOutsideMill` (32970-32979): two card names and the provider name "Mill". It belongs with the other provider-name tests in `merged-style.md`.
- **Spirits' boast window** and its completeness argument: read, no gap found.
- **Coin Flip go-off route.** `NextLink` reads correctly apart from the known land bug. Its memo outlives the game; `safety.md` already has that.
- `MTG_PANGLACIAL_CARRY_FETCH` (33066) is off but is one of the open questions in `analysis-Panglacial Ramp.md:168`. Do not delete it.
- `MTG_COIN_COMBO_VALUE` (36034-36092) is off and rejected, as already listed.

## Suggested order

Items 4, 5 and 8 in one byte-identical batch (roughly 200 lines). Item 1 together with the other name-only sites, one deck at a time. Items 3, 6 and 9
together, since all three open the same Walls code. Item 2 with the Coin Flip fixes.

## Coverage

The first reviewer listed these stretches as read only in part or in outline. By my count they are about 9,600 lines; in file order the first half ends inside Black Drain, and I
finished that provider.

- **Read in full:** 31221-31653 (Shades land rules, Liliana, Gauntlet, discard); 31655-32498 (Walls, all); 32500-32907 (Spirits, all); 32912-33184
  (Modern RW Burn and the shared fetch helpers); 33396-33512 and 33678-33946 (Gods tutor, discard, action filter, target ranks); 34054-35233
  (Buyback, all); 35242-35593 (Coin Flip stacks, tutor, Tavern victims); 35920-36494 (Coin Flip legend rule to the end of the route); 36496-37267
  (Prevent Damage hold, Black Drain, all).
- **Not read, for the colleague with the second half:** 37439-37775 (Prevent Damage counts and helpers), 39161-39936 (Merfolk, Cipher, Jumbo),
  39938-41364 (deck detection), Mirrorwing's trick targets, cast order and the rest of its discard, the Critter and Angels cast orders, Dragons, and
  the rest of Fluctuator.
- I did not re-read what the first reviewer covered closely, except Shades 30524-30830 as context.
- Line totals are estimates from reading. No claim here was tested by running a game.
