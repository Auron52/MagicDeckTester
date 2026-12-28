# Review: DecisionProviders.cpp 30518-45776, second half of what the first reviewer did not read closely

Read-only. Nothing was built or run. Line numbers are in the snapshot; "DP" = `src/ai/DecisionProviders.cpp`.
Labels: **READ** = in the code or a doc; **COUNTED** = by script; **INFERRED** = reasoning, needs a run.

Code read: Jumbo Cactuar, the detection chain, Mirrorwing's trick and order hooks, the Critter Lifegain and Angels cast orders, the Dragons order,
and Fluctuator's order and dig rules. It is mostly healthy: no unreachable function, no greedy pick by the engine, no fold that forgets state.
The one finding to act on first is item 1.

| # | Finding | Theme | Value | Changes play | Effort |
|---|---|---|---|---|---|
| 1 | Mirrorwing's Gold Rush gate hides real casts at every budget | bug | high | yes | S + A/B |
| 2 | Mirrorwing's cast order still ties, and one tie loses a measured line | bug | high | yes | S + A/B |
| 3 | Fluctuator copies the whole game state for results it cannot use | inefficiency | medium | only through work units | S |
| 4 | Old cast orders kept behind adopted switches | dead-code | medium | no | S-M |
| 5 | Comments above the wrong function, or no longer true | docs | medium | no | S |
| 6 | Four small helpers written out again and again | refactor | medium | no | S |
| 7 | Dragons: fallback ranks collide with the user's slots and use a compiler-dependent hash | bug | low | not today | S |
| 8 | Avoidable work in the order and trick hooks | inefficiency | low | no | S |
| 9 | Mirrorwing code used only by archived lists, with no suite row | tests-tooling | low | no | S |

---

## DecisionProviders_cpp_3y-1. Mirrorwing's Gold Rush gate hides real casts at every budget

**Theme:** bug (completeness). **Value:** high. **Changes play:** yes. **Risk:** medium (more plans to search). **Effort:** S, plus an A/B.

`MirrorwingProvider::TrickCastSensible` (41560-41688) decides whether Gold Rush is offered at all. `TurnSolver.cpp:51294-51298` skips the card
when it returns false, for search, playouts and depth 0 alike, so no budget brings the cast back. The gate was written on 2026-08-12, for the first
list. Four things are missing for the list we ship now. All READ:

1. **Token attackers count as nothing.** Line 41577 is `if (d && CanAttackFull(...)) { atk_power += ... }`. `d` is the card definition, and a creature
   token named "1/1 Soldier Token" has none (names are built at `SpellEffects.h:13133-13135`; COUNTED: `cards.json` holds six token entries and no
   Soldier or Goblin). So Frontline Heroism's hasty Soldiers add nothing to `atk_power`. Clause (e) at 41683 needs `atk_power > 0`,
   and the lethal check (b) at 41633 may not run at all. The sibling hook at 41396 says "tokens included" and handles them correctly.
2. **Frontline Heroism is not treated as a copier.** Clause (a), 41571, accepts only `copies_solo_targeted_spells` (Zada, Mirrorwing). With Heroism
   out, Gold Rush makes a hasty Soldier and copies itself onto it (`SpellEffects.h:40710-40732`): two Treasures, so it pays for itself. The gate still
   prices it as "a net mana LOSS".
3. **A magnet cast in the same plan is not considered.** `TrickTargetCandidates` offers a magnet in hand as the target (41504-41518), but the gate only
   looks at the battlefield.
4. **The "optimistic ceiling" is not optimistic.** Its comment says it projects board and hand together. It counts Fists, copy and haste tricks, but not
   Fortifying Draught, Ancestral Anger or Oracle's Restoration, which the shipped list runs.

Two boards where the gate says no (worked by hand from the clauses, INFERRED until replayed):

| Board | Hand | Why refused | What is lost |
|---|---|---|---|
| Heroism, two untapped Soldier tokens, 3 lands | Gold Rush, Elvish Mystic | gas 1 is not over 3; one copy; attack power reads 0 | A mana-neutral cast that adds a hasty body and pumps two attackers |
| 7 mana, no attacker | Zada, Heroism, Gold Rush | gas 7 is not over 7; (e) needs 9 | Zada, then Gold Rush on her, whose Treasures help pay for the rest |

**Change:** drop the `d &&` at 41577; return true when `HeroismCopiesLive(s, me) > 0` (`SpellEffects.h:55915`) or when a magnet or Heroism in hand is
payable together with Gold Rush; count the three missing pumps in (b). About 15 lines. This widens a prune; it adds no new heuristic.
**Same fault at 43900:** `XCandidates` skips every permanent without a definition, so token attackers are left out when it picks X for Luxurious
Libation. Only the archived v2 list plays that card. I scanned all of DP for this shape: the other two hits (30871 Shades, 45723 Fluctuator) are in decks
where I know of no creature tokens.
**Check:** a unit test per board above, then a held-out Mirrorwing A/B. The note at 41665 records that a *tighter* gate cost lines before.

## DecisionProviders_cpp_3y-2. Mirrorwing's cast order still ties, and one tie loses a measured line

**Theme:** bug (against the "no ties" ruling of 2026-12-26). **Value:** high. **Changes play:** yes. **Effort:** S for the code, plus an A/B.

`MirrorwingProvider::CastOrderRank` (43719-43745) has three ties in the shipped list, and the provider sets neither `CastOrderTotalByName` nor
`CastOrderTiesByName`, so plan order, and through it hand order, decides (`ManaPayment.cpp:5232-5251`):

| Rank | Tied cards |
|---|---|
| 5 | Zada, Mirrorwing Dragon |
| 10 (generic) | Elvish Mystic, Ignoble Hierarch |
| 14 | Ancestral Anger, Oracle's Restoration |

The third one matters. `docs/design/cast-order-drafts-2026-10-14/Mirrorwing Dragon.md` section 4 measured one board at 88 damage (a kill) with Anger
first and 82 with Oracle first, and found no line reaching 88 even with an unlimited budget, because `MTG_BP_NEW_ONLY` drops the split that would show it.
The question went to the user as Q112 (`cast-order-review-2026-10-14.md:713`). I found no answer, and the code is unchanged.

**Change:** one rank per card, for example land 0, Zada 5, Mirrorwing 6, Heroism 7, Hierarch 8, Mystic 9, Anger 14, then Oracle. The ruling already
requires *some* order; which one is the user's, so show the full list one per line. Q113 (Gold Rush after Fists, 50 damage against 46 measured) is a separate
open question about the same table and is worth asking together. Also give Heroism a line in `CastOrderTierName` (43767): rank 6 has none, so the report calls it
"(unclassified)", as the draft noted. The funding ladder `{15, 13, 6}` (43825) must move with the ranks.
**Risk:** small and confined to one deck.

## DecisionProviders_cpp_3y-3. Fluctuator copies the whole game state for results it cannot use

**Theme:** inefficiency. **Value:** medium. **Changes play:** no line changes; see the note on units. **Effort:** S.

`FluctuatorProvider::ArrangeCastOrder` (45204-45279) runs at every site that orders a set of two or more casts. Line 45255 copies the full `GameState` and pays the
set for real. The first report listed that copy as "a payment trial"; what it did not say is that the answer often cannot matter. When the set is unpaid,
the only effect is to move Unearth (slot 1) and Enlightened Tutor (slot 2) to ranks 328 and 336, behind slots 3-5. With no card of slots 1-2, or none of
slots 3-5, the re-sort returns the same order (READ: 45266-45276; slot 6 and unranked cards already sit above 336).

**Change:** before the copy, return unless the set holds a slot 1-2 card *and* a slot 3-5 card. About 6 lines. In the same edit, let `Key` hold a pointer to the
interned name instead of a `std::string` copy per cast (45209), and use one comparator instead of two identical lambdas.
**Note:** the note at 45812 says payments on copies are counted as work, so skipping some may free a little budget and can shift budgeted games. Compare at
unlimited budget for identity, then accept ground truth as usual. INFERRED: the gain is limited to this deck; I did not measure how often the sets qualify.

## DecisionProviders_cpp_3y-4. Old cast orders kept behind adopted switches

**Theme:** dead-code. **Value:** medium. **Changes play:** no. **Effort:** S-M. **Lines:** about 60 of code here, plus their tests and comments.

Each order below is adopted and on by default; its "off" side is the pre-review order. None is in the dead-code page's Batch 5.

| Switch | Off side | Conditions |
|---|---|---|
| `MTG_MW_ORDERED` (43651) | 43708-43716, 43741-43744, and the tests in five more hooks (43749, 43764, 43769, 43820, 43844) | Named in no test or script. `PromoteCantripsInCastOrder` (43839) then returns false always and goes whole, with the already listed `MW_CANTRIP_ORDER` |
| `MTG_DRAGONS_ORDER` (45026) | the first line of three hooks | Named in no test or script |
| `MTG_CRITTER_WATCHER_ORDER` (42013) | 42010-42021 | Consulted only when `MTG_CRITTER_ORDER=0`: a switch inside an off branch. `test_critterlifegain_cast_order.cpp:268, 310, 339` compares with the old order; restate or drop those three |
| `MTG_LEGEND_KEEP_LOYALTY` (41704) | one line | Named in no test or script |

Leave `MTG_ANGELS_ORDER`, `MTG_FLUCT_ORDER` and `MTG_FLUCT_ORDER_FUNDED` for now: unit tests use both sides, and the comment at 45249-45251 says the last one
is on but **still awaits the user's word**. Put that question to the user again: it moves Unearth and the Tutor behind Hollow One when a set cannot be paid.
**Risk:** low. Losing `=0` means an old order can only be measured from git.

## DecisionProviders_cpp_3y-5. Comments above the wrong function, or no longer true

**Theme:** docs. **Value:** medium: several would mislead someone editing the hook. **Changes play:** no. **Effort:** S.

Above the wrong function (READ):

| Lines | Describes | Sits above |
|---|---|---|
| 45346-45352 | `DigResolveEvenOnLand` (45394) | the hold-up comment and `PaymentHoldUp` (45359) |
| 45437-45448 | `FluctuatorCastRouteReachable` (45491) | `FluctuatorRouteReachableWith` |
| 45650-45674 | which card to cycle, `SelectDigSource` (45874, 200 lines on) | `HoldFuelWhileComboing` |
| 45675-45696 | `FluctuatorWantsSecondThreat` (45752) | `HoldFuelWhileComboing` |

No longer true:

- 43679-43680: `MwBodyCount` is "byte-identical for every shipped decklist: Goblin Instigator is the only card ... above 1". The shipped list has no
  Instigator and runs four Frontline Heroism, which score 2.
- 43648-43650: `MTG_MW_ORDERED` is "Default OFF"; the function below reads it default on and says it was adopted.
- 41547-41556: "ONE Treasure out ... never a this-turn mana play" ignores Heroism (item 1).
- 39663-39665 / `analysis-Jumbo Cactuar.md:54`: a tutor's rank is said to sit "just after the hand copy's rank (... Surrak 70)", but the Surrak tutor is 95,
  behind Nylea (80) and Tooth and Nail (90). Either the text or the rank is off. The rank is the user's: ask, do not change it.
- 39973, 39975, 39976, 39984, 40105: "routes to Generic" / "rode Generic" for Stompy, Minotaur, Dragons, Fungus and Breaching. Each returns its own provider.
- 41068-41340: 33 lines repeat "carried by no other deck" or "the position is free", and several ("a new deck earns its own provider only once ...") state the rule
  that the block at 41050 calls retired. COUNTED: 809 of the function's 1,403 lines are comments. If detection becomes a table (first review, item 1), each reason
  belongs on its row, once.

## DecisionProviders_cpp_3y-6. Four small helpers written out again and again

**Theme:** refactor. **Value:** medium. **Changes play:** no. **Effort:** S each.

1. **The definition of an action.** `ActionCastDef(a)` exists at `TurnSolver.h:1198`. COUNTED: the same expression is written out on 51 lines of DP, and wrapped in seven
   private functions (37030 `BlackDrainActionDef`, 41852 `CritDefOf`, 42799 `AngelsActionDef`, 54925, 74909, 81631, 88298). Six are exact copies (READ) and
   can go; 81631 also filters by action kind and stays, calling the shared one.
2. **Move one entry of an order.** `erase` + `insert` by hand at 39712-39714, 39732-39734, 39778-39780, 39856-39858, 43040-43042, 43123-43125. An
   `OrderMove(order, from, to)` removes about 12 lines and the "does the index shift?" question at 39780, where the target lies *after* the source.
   Three of the Jumbo rules then share one shape, "try the move, keep it if `OrderPaysSequentially`", which can be a second helper.
3. **`CritPips` (41795-41817) repeats `ManaCostDevotionPips` (`SpellEffects.h:16114`)**, the function that `DevotionTo` uses. For one colour the two agree, except that
   the copy counts a hybrid whose *both* halves are that colour twice, which no card has. Replace it with
   `ManaCostDevotionPips(mc, DevotionColourMask(colour))`: 20 lines go, and Heliod's placement can no longer drift from the rule it predicts.
4. **Fluctuator's "can the chain finish" sum.** `HoldFuelWhileComboing` (45717-45732) and `FluctuatorWantsSecondThreat` (45757-45769) are declared exact complements but
   each has its own board loop and formula. One `FluctChainTally` (Stingers, swing, enabler, closes) makes that true by construction. The "a Stinger is in the
   graveyard" loop has a third copy at 45785-45789, besides the two in the first report's item 7.

## DecisionProviders_cpp_3y-7. Dragons: fallback ranks collide with the user's slots and use a compiler-dependent hash

**Theme:** bug (latent). **Value:** low. **Changes play:** not for the shipped list, whose cards all get distinct slots (READ). **Effort:** S.

The comment at 45051-45053 promises that a decklist change cannot bring ties back. It can (45031-45064):

- An unlisted card gets `generic rank * 64 + mana value + (hash & 31)`. Adding two numbers of the same size lets different cards meet, and generic rank 10
  (creatures) lands in slot 10, a real Dragon slot. Fluctuator does this correctly: unlisted cards start above every slot (45163).
- Creatures take slot `9 + (mv - 4)` with no upper limit: a 9-drop shares slot 14 with Lightning Greaves and a 10-drop slot 15 with Bolt.
- `m_name_hash` is `std::hash<std::string>` (`Card.h:625`), whose value differs between compilers, so a tie would break one way on Linux and another on Windows.
  The same `& 0x1F` tie-break is at 4647 and 20335.

**Change:** base unlisted cards above slot 15, clamp the creature slot to 13, and return true from `CastOrderTotalByName` instead of hashing. About 8 lines. Do 4647 and 20335
when those decks are next touched; there the ranks may be live, so compare orders first.

## DecisionProviders_cpp_3y-8. Avoidable work in the order and trick hooks

**Theme:** inefficiency. **Value:** low (one deck each; INFERRED, not profiled). **Changes play:** no. **Effort:** S.

- `TrickTargetCandidates` runs in action collection and builds up to three `std::unordered_set<std::string>` per call (41392, 41474, 41507), plus a joined string per
  magnet (41401). The sets hold at most a few names. A small array of (interned name, can attack) does the same without allocating.
- `CritterLifegainProvider::CastOrderRank` calls `CritFlipActive`, a full board scan, for every watcher or payoff it ranks. `CastOrderLess` ranks both cards on
  every comparison, and `ArrangeCastOrder` ranks them all again. Compute the flip once in `CritTotalSort` and pass it down.
- `AngelsProvider::RestrictedSecondMainAdmits` (43219-43228) finds Giada and builds two mana pools again for each candidate action (`TurnSolver.cpp:64138`). Both depend on the
  state alone. Test the cheap card conditions before looking for Giada, or compute the pair once per menu.
- Jumbo's `OrderPaysSequentially` walk is run up to five times per set. Each rule needs its own answer, so I would leave it.

## DecisionProviders_cpp_3y-9. Mirrorwing code used only by archived lists, with no suite row

**Theme:** tests-tooling. **Value:** low. **Changes play:** no. **Effort:** S.

COUNTED over every list in `decks/`: Twinflame and Expedite are only in `v1-twinflame-anger`; Luxurious Libation and Impolite Entrance only in `v2-instigator-entrance`. So these
serve no shipped deck: the Twinflame half of `TrickTargetCandidates` (41441-41485), `LegendKeepIndex` with its two combat simulations (43608-43636),
`XCandidates` (43879-43931), `StriveCountMaxOnly` (43849), and the `grants_temp_haste` / `token_copy_of_target` terms of the Gold Rush gate. About 150 lines of code.
The suite has no rows for the archived lists (`regression_cases.sh:67`), so nothing notices if they break; the token fault at 43900 (item 1) is one such case.
**Do not delete:** the deck-update comparisons replay the archived lists. Either add one unit case per hook, or mark each block "archived list only" so that readers of
the live policy can skip it.

---

## Checked and healthy

- **Jumbo Cactuar.** The narrow tutor targets, the four-host limit for land Auras and the omission of Voyaging Satyr are each measured or approved
  (`analysis-Jumbo Cactuar.md:237-311`). Ranks are distinct, and three of the four set rules move a card only when the new order is proved payable. The fourth (Chariot,
  39697) moves without that proof, as the user worded it.
- **Critter Lifegain order.** Total by name, one arrangement function for executor and search, and Heliod's hard case is searched rather than picked.
- **Angels order.** `AngelsNameOrdinal` has room for 4,094 names; there are 1,122. The Giada second main offers only casts that need her mana, and the argument at 43156 that
  everything else was available earlier reads correctly.
- **Detection chain.** Every flag is set and returned. I found no signature that shadows another shipped deck, but I checked by reading, not with the routing test.
- `CritterLifegainProvider::CastOrderTraceNote` is already listed under `MTG_USER_ORDER_TRACE`; `MTG_DBG_JUMBO_OG` under one-off traces.

## Suggested order

Item 5 with item 6 (no play change); then 1 and 2 together, since both need a Mirrorwing A/B; then 3. Items 4 and 7 when those decks are next touched.

## Coverage

The first report's unread stretches run to about 8,400 lines. By line count the halfway point is near 39,500, just before Jumbo Cactuar, and I took everything after it.

- **Read in full, with comments:** 39534-39937 (Jumbo), 41366-41718 (Mirrorwing trick hooks, Critter legend rule), 41720-42180 (Critter order), 42663-43303 (Angels order and second main),
  43591-43956 (Mirrorwing legend, order, X), 44277-44356 (end of the Mirrorwing discard), 44982-45792 (Dragons order; Fluctuator order, hold-up and dig rules).
- **Detection chain, 39938-41364:** all code, and nearly all comments.
- **Skimmed:** 43957-44120 (Mirrorwing discard, already covered by the first reviewer).
- **Not read:** 44120-44276 beyond the first report's notes. Everything before 39534 belongs to the colleague with the first half.
- Card facts were read from `cards.json`, and list contents from the worktree's `decks/` (the snapshot has none).
