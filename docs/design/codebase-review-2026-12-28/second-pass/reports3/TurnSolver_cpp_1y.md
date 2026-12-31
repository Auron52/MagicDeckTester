# TurnSolver.cpp, lines 1-14537: second half of the stretches not read before

Read-only review of the snapshot. Nothing was built or run. Lines are `src/ai/TurnSolver.cpp` unless a file is named.
**READ** = seen in the code. **COUNTED** = grep or script. **INFERRED** = my reasoning, not reproduced.

Which half: the unread stretches total about 8,300 lines. The second half starts at 9531. I read 9531-9880, 10111-10836, 10905-12911,
12914-13606, 13998-14205 and 14357-14537 (4,165 lines, 1,154 of them whole-line comments).

General state: this is one of the healthier parts of the file. The walk cuts, the depth-first odometer, the payment memo and the
supply gate each state why they are exact. The faults are at the seams: one rule written for casts is applied to every action,
and small helpers were copied instead of shared.

## Findings

### TurnSolver_cpp_1y-1. "Spells cost less" is also credited to abilities, and by abilities -- bug
- **READ, the discounted side.** `SameTurnReducerDiscountFor` (10718-10810) never tests that the action is a cast. The colour test (10760-10764)
  and subtype test (10770-10803) use only `cands[j].def`. `CollectActions` stamps `def` on **every** action (63790), so an activated
  ability with generic mana gets a discount meant for spells.
- **READ, the reducing side.** `CountSameTurnReducers` (10680-10710) limits buyback and Anvil to `CastFromHand`, but calls `credit(d)` for any
  action with a def. An ability of a reducer already on the battlefield counts it a second time, although `a.cost` already holds
  its discount.
- **Cases, from `cards.json` (INFERRED from the two facts above):**
  - Goblin Warchief cast this turn takes {1} off Siege-Gang Commander's `{1}{R}, Sacrifice a Goblin` and off Pashalik Mons' `{3}{R}`.
  - Dragonspeaker Shaman takes generic mana off Lathliss's `{1}{R}`; Krosan Warchief off Migloz's `{1}` / `{2}` / `{3}`.
  - Cid, Freeflier Pilot takes {1} off every Equip, because an Equip action's def is the Equipment card.
  - Cid's own `{2},{T}` (`GraveyardReturnAbility`, 58712, card name = Cid) discounts every Equipment cast again. Eye of Ugin's `{7},{T}`
    (60477-60479, `a.def = sd`) does the same for Eldrazi, {2} each. The comment at 10603 says that cannot happen ("never sits in a cast subset").
- **The colored twin has the same gap.** `SameTurnColoredReducerPipCredit` says "only real CASTS pay a cost a reduction can shrink" (10953) but
  tests only for a Vial.
- **Two other callers already do it right:** the prepay skips every non-cast reducer (80955), and `LineReducerCredit` credits only held
  casts (83986), though it still counts reducers from abilities.
- **Effect.** The search's menu (105992, 106747, 106923) and the ritual walk (68401) accept plans the board cannot pay. The apply reprices and drops a
  cast, so the result is wasted offers and a misleading census, not illegal play. The greedy leaf is safe: its switch is off (75689).
  In `LineReducerCredit` the extra credit can also shrink the mana held for the rest of the line.
- **Change.** In `CountSameTurnReducers`, call `credit` only for actions that put the card onto the battlefield: the four
  kinds `AffinityFeedCount` already lists as `enters` (10458: hand, graveyard, Vial, Bronze put). Share that test. In both discount functions, return 0 unless
  the action is a cast from hand or graveyard. Correct the comment at 10603.
- **Check.** Unit tests: {Warchief, Siege-Gang ability}, {Cid, Equip}, {Cid ability, Equipment cast}. The mana oracle's PHANTOM count should fall on Goblins,
  Dragons and Beasts, and ENUM-GAP must not rise.
- **Lines** about 8. **Play** can move, since budget is freed. **Risk** low: it removes only credits no payment can earn. **Effort** S plus an A/B.

### TurnSolver_cpp_1y-2. The same mistake for affinity, already fixed in one branch only -- bug
- **READ.** `AffinityFeedCount` (10442-10505) has two branches. The Blasphemous Act branch tests that the action **puts** the creature onto the
  battlefield (10454-10462); its comment records the real failure that forced this, Stuffy Doll's self-ping priced as a new creature.
- The subtype branch (10470-10492: Thrumming Hivepool, Millicent) has no such test. An action whose def is a Spirit or Sliver
  creature already in play adds 1, though the board count includes it.
- **Reach.** COUNTED in `cards.json`: Spirits with an ability are Mausoleum Wanderer, Kami of False Hope and Usher of the Fallen. No Sliver
  has a mana or sacrifice ability. So this is small today. I did not check which of the three abilities the engine offers.
- The caller at 81045 filters the kinds itself, so the prepay is right and the enumerator (105966) and Solve (75666) are not.
- **Change.** Move `enters` into the helper shared with 1y-1 and use it in both branches. Then drop the caller's own filter.
- **Lines** about 6. **Play** rare. **Risk** low. **Effort** S. Land with 1y-1.

### TurnSolver_cpp_1y-3. Both payment walks put new creatures on the scratch board without summoning sickness -- bug (latent)
- **READ.** When a scaled land (Three Tree City, Nykthos, Serra's Sanctum) can grow, the filter walk adds the creature it just paid for (13915-13920)
  and leaves `entered_this_turn` at its default, `false` (`core/Permanent.h:555`). `CanTapNow` then answers yes. The sequential walk does the same:
  16085-16128 sets the flag only on its two haste branches, not for `grows_scaled_land`.
- `PushEtbPutPhantoms` (9642) sets it, and its comment says why: "so no mana ability of one can be tapped".
- **Effect (INFERRED).** With such a land out, a mana creature cast in the line could pay for the next cast. The Beasts list in `analysis-Beasts.md:287`
  has no mana creature, so I know of no current victim. An Elves or ramp list with Nykthos would have one.
- **Second fault, same block.** The creature branch at 13912 lacks the `!is_rock` test its neighbours have (13925, 13933). A creature that is also a
  credited mana source (Brightcap Badger) is added twice.
- **Third.** The scan at 13697-13723 stops at the first scaled land that grows. If that is Three Tree City, or Sanctum already set the flag at 13696, a
  Nykthos later on the board never sets `devotion_growth`. Only a deck with two kinds of such lands is affected.
- **Change.** Set the flag at both sites, add `!is_rock`, and collect both facts before leaving the loop. Do it inside the `PushWalkPermanent` helper
  proposed in TurnSolver_cpp_1-8, not separately.
- **Lines** about 8. **Play** none expected now. **Risk** low. **Effort** S.

### TurnSolver_cpp_1y-4. Per-subset board and library scans for facts that do not change -- inefficiency
All READ. These run once per subset in the supply gate, which its own comment counts at 26.3 million calls on a suite sample (12671).

| Scan | Where | Cheaper |
|---|---|---|
| Is there an untapped Nykthos? Whole battlefield, for every deck | `LiveDevotionLands` 9564, from 9707, 9821 | A deck flag, exactly like `deck_has_enchantment_land` in its twin (9680). None exists |
| With a Nykthos out: the same question twice more, then a third loop for its feeder cost | 9819, 9821, 9829-9836 | One `struct { int count, feed; }` from one pass |
| Any life-gain mana source or land untapper? | 12954-12961 | Deck flag, or the same pass |
| Any growing Three Tree City? | 12986-13000 | Deck flag |
| The best land for an untapper | 13006-13012 | Fine: reached only by untap subsets |
| Every legal Woodland Bellower target: whole library, a fresh vector | `EtbPutTargetDefs` 9588, up to twice per Bellower cast in one gate call (through 9819 and 9851) | Compute once per enumeration; keep each candidate's five devotion numbers |

- The last row is already listed as a candidate, about 0.5% on Beasts, "not built" (`beasts-keepgen-cpu-cuts-2026-12-02.md:103, 121`), because each such cut alone was below
  the validation bar. That is the argument for landing these **together**: they are byte-identical and share one check.
- **Change.** Two deck flags beside the existing ones (`GoldFishRunner.cpp:2432, 2849`), then `CastDevotionGrowth` reads a per-enumeration table.
- **Lines** about 60. **Play** byte-identical. **Risk** a flag wrongly false hides mana, so default it to `true` like its neighbours. **Effort** S-M.
  Measure with instruction counts.

### TurnSolver_cpp_1y-5. The payment memo allocates on every question -- inefficiency
- **READ.** `paymemo::Probe` (13355-13366) builds `std::vector<int> canon_ids` on the heap for each call. Its comment explains why it cannot be a
  `thread_local`. It can be a plain local array: line 13349 has already sent every question longer than `kMaxIds` = 14 away. `AuraHoldProbe` does just that (13481).
- The note at 13161 gives 6.24 million calls of one probe in a 24-opener run, so this saves one allocation and release for each.
- **Change.** `std::int16_t key[kMaxIds]`; pass pointer and length to `IdsHash` and `Entry::Same`.
- **Also READ.** The two memo tables repeat the same find, grow and insert code: 13370-13419 and 13504-13544. One
  `OpenTable<Entry>` with those three operations removes about 45 lines.
- **Play** byte-identical (keep the hash values). **Risk** low. **Effort** S.

### TurnSolver_cpp_1y-6. The depth-first walk builds a selection before testing its cost -- inefficiency
- **READ.** In `PlainOdometerDfs` (11575-11596) each of the 2^n combinations of independent actions is written into `sel` in full (automatic part, chosen
  options, independents), and only then compared with the mana bound. On a low-mana board most are refused after the copy.
- **Change.** Fill a table of the cost of each mask once per walk (each entry is an earlier one plus one action), test it first, and build `sel` only
  for survivors. Keep `skip(imask)` and the empty-selection test in place. The emitted order stays the same.
- For large n compute the cost in the loop instead of storing a table. The limit at n >= 32 is already reported (TurnSolver_cpp_5-16).
- `PlainWalkSequenceForTest` (11640) already compares this walk with a reference, so the check exists.
- **Lines** about 12. **Play** byte-identical. **Risk** low. **Effort** S.
- Not measured: a deck with no independent actions gains nothing.

### TurnSolver_cpp_1y-7. Two reveal-cost walks that are one walk -- refactor
- **READ.** `SameSubsetRevealSurcharge` (12398-12502) and `FixedOrderRevealCharged` (12520-12563) each define `HandCard`, build the hand (12413-12417 / 12531-12535),
  define `remove_one` (12418-12422 / 12536-12540), remove suspended and channelled cards, and walk an order looking for another card of the subtype
  (12461-12482 / 12546-12562). The bodies match; the first also adds up the cost.
- **Change.** `RevealHand BuildRevealHand(state, cands, ids)` and `WalkReveals(hand, order, charged)`. The caller sums the charges from `charged`.
- **Lines** about 45 removed. **Play** byte-identical. **Risk** low. **Effort** S.

### TurnSolver_cpp_1y-8. The metalcraft threshold is found by five hand-written loops -- refactor
- **READ.** "Lowest artifact threshold among my permanents" is written at 11049-11057, 11225-11232, 11803-11811 and 34007-34015. The scan at 104474-104480 asks
  only whether one exists. Three of them continue with the same loop over cast candidates, and two count artifact casts the same way (11066-11071, 11822-11829).
- **Change.** `MetalcraftThresholdInPlay(state, controller)` beside `CountControlledArtifacts`; the callers add the candidates they are allowed to count.
- Keep the comment at 34004-34006: that site must read the battlefield only.
- **Lines** about 30 removed. **Play** byte-identical. **Risk** none. **Effort** S.

### TurnSolver_cpp_1y-9. New sites of patterns already reported
- **"Is a cost reducer" (TurnSolver_cpp_1-4).** `SacFodderBoardShort` (12319-12321) promises that a subset with a cost reducer "is never called short",
  but omits `chooses_creature_type` (Urza's Incubator, Herald's Horn), Ragemonger, Hinata, affinity and the Anvil. Its verdict only demotes a
  plan, so this costs order, not findability. Hand lists that should use `IsSpellReducerDef`: 9601, 9615, 10650, 16069-16071, 17284, 68802, 68912,
  68996, 69077-69084, 69105, 80956, 83976, 104410, 106474, 106910. `PushEtbPutPhantoms` (9635) leaves out type-choosing cards; say so if intended.
- **Colour to index.** Four switches in this stretch (10149, 10175, 11971, 12112) and three pool-to-colours ladders (10295-10300, 10310-10315, 11988-11993). Line 10239
  already uses `static_cast<int>(c)`. One `MarkPoolColors(pool, have)` and one index helper remove about 50 lines.
- **String comparison of subtypes.** `AffinityFeedCount` (10473-10476, 10497-10501) and the coloured credit (10959) compare text. `m_subtypes.HasId` is used 300 lines on.
- **A constant where a parameter exists.** 10746 adds `2` for Semblance Anvil; the payer uses `anvil_spell_discount` (`ManaPayment.cpp:4893`). Same value today.
- **Quadratic Vial check** at 105484-105498: for every Vial action it counts all Vial actions of the same charge.
- **Ungated counter.** `castdom::g_asked` was already reported (1-6); nothing new here.

### TurnSolver_cpp_1y-10. Exact cuts with their off switch and audit still attached -- dead code
- **READ.** Each switch below is default on and its comment says the result is identical. COUNTED: none is named in `test`, `scripts` or `tools`, except one mention of
  `WALK_DFS`, whose test calls the walk directly instead. The first review's batch 5 does not list them.

| Group | Switches | Notes |
|---|---|---|
| Walk cuts | `MTG_MC_WALK_BOUND`, `MTG_MC_WALK_CUT`, `MTG_MANA_WALK_CUT`, `MTG_MANA_GATE_WALK_CUT`, `MTG_WALK_DFS` | Keep the carry walk: other modes use it (77836) |
| Payment memos | `MTG_PAY_PROBE_MEMO`, `MTG_PAY_PROBE_CANON`, `MTG_SPWF_CANON_MEMO`, `MTG_AURA_HOLD_MEMO`, `MTG_PAY_PROBE_INPLACE` | Keep the one verifier (13213): it is the check for new action fields |
| Bounds | `MTG_SPWF_SUPPLY_GATE`, `MTG_SPWF_DEVOTION_PREPAID` | Keep its verifier: it found the missing reserve on its first day (12666-12669) |
| Fold cost | `MTG_CASTDOM_LAZY_PAY`, `MTG_CASTDOM_INDEX` | Keep `MTG_CASTDOM_VERIFY` until the fold settles |

- **The audit that can go too:** `MTG_MANA_WALK_CUT_VERIFY` with `ManaCutAudit` and `manawalk` (11302-11313, 11319-11389) and its uses at 77805-77809, 77837, 77879-77881, 77958, 78021. The
  cut it checks compares a sum of non-negative costs with a bound; the comment calls it "exact by inspection" (11278). About 95 lines.
- **Not proposed.** The completeness fixes (`SUBSET_*_COLOR`, `UNTAP_RITUAL_*`, `*_CAST_CREDIT`, `SOLVE_UNTAP_CREDIT` and the like) change play when off. Several have a test of the
  off side, and each needs its own look.
- **`MTG_COST_REFRAME` and `MTG_NO_COST_TRICKS` look dead and are not.** `scripts/analyze_deck.py:899-966` runs the first, and `enumeration-feasibility-via-executor.md:239` keeps the pair as a diagnostic.
- **Lines** about 180 with the audit. **Play** byte-identical at default. **Risk** low. **Effort** M.

### TurnSolver_cpp_1y-11. Comments that are wrong or attached to the wrong code -- docs

| Line | Problem |
|---|---|
| 13157-13160 | Says the three subset probes "are not consulted" by the memo. Two now are: 14091 and 16961 |
| 10430, 10620, 69095 | "A Vial action carries no def". `CollectActions` stamps it (63790), and 13801 relies on that. The name lookups at 10446, 10557, 10626 and 10920 serve only actions built elsewhere |
| 10407 | Cites `SolveWithLookahead` lines "9446/9467", long gone |
| 10336, 11939 | "384-byte Action"; it is 480 (TurnSolver_cpp_1-8) |
| 10385-10394 | Affinity credit explained above `CostTricksEnabled`; the function is at 10507 |
| 10417-10420 | Affinity half explained above `LeafReducerCreditEnabled` |
| 9647-9652 | `DevotionGrowthBound` explained above `CastDevotionGrowth` |
| 11881-11887 | `SubsetPayableWithFilters` explained above the rock-colour switch, 2,150 lines before the function (14035) |
| 12350-12352 | `tap_sources` explained above the reveal surcharge |
| 12696-12697 | `MTG_GRANT_CAST_CREDIT` explained above `LandTapCastCreditOn` |
| 14447-14450 | `DupeSig` explained above `PendDesc` |
| 11250-11251 | `McWalkCredit` is called "the same arithmetic"; it does not skip reconfigure pieces as 11145 does. Safe (it only prunes less), but say so |

- 14405-14406 declares `ProbeColorExactReject` directly above its definition; delete it, and the comment at 14408 that says it is declared elsewhere.
- **Lines** about 30 moved or fixed. **Play** none. **Effort** S.

### TurnSolver_cpp_1y-12. Three clean pieces to move out of the file -- refactor
- **The payment memo and census**, 13018-13572 (555 lines), have one narrow entry each (`Probe`, `AuraHoldProbe`, `Record`). They need `Action`, `ManaCost`, the board key and a few payment globals. Move them to
  `PayProbeMemo.inc`, included in place, together with the reporters of TurnSolver_cpp_1-5.
- **The walk cuts**, 11151-11685 (535 lines), depend on candidates and numbers only. They would make a good first real `.cpp` / header pair, but 11487-11489 records
  +0.2% instructions when one of them stopped being inlined, so keep them in a header.
- **`ComputeAvailableColors`** (10111-10328, 218 lines, 89 of them comments) is one function with seven additions. Splitting it into board sources, `AddHandWidening` and
  `AddFloatingColors` would also let `UntapRitualColors::Widen` (12044) skip its copy of the whole game state: it needs only "ignore tapped" for the first part.
- **Play** byte-identical. **Risk** very low for the moves. **Effort** S each.

## Healthy; leave alone
- `WalkCutDigit` and `BuildWalkCutTables` (11406-11484): exact, and they refuse to run when a cost is negative.
- `StoriedFirstEquipWaiverCredit` and `StoriedWaivedEquipId`: the largest-cost choice is a proven identity, not a greedy pick, and the two functions agree on reconfigure.
- The inert-fodder prune (12091-12159): each premise is tested, and an unaudited card turns it off.
- `SacFodderMenuPrefixOk`, `XMaxSamePlanExactCredit`, `LandPutCrossCredit`: conservative on the correct side, and they say which side that is.
- `paymemo::WalkEquivalent` compares the whole action, so a new field cannot merge two different plans. Copy this pattern elsewhere.
- `SubsetSpendsUnneededSacForMana` (14375): a provider prune that asks the real payer first.
- Default-off `MTG_RESCUE_TAP_SOURCE` and `MTG_EQUIP_DS_GATE_CASTS` await the USER (TurnSolver_cpp_1-3); nothing here changes that.

## Suggested order
1. 1y-1 and 1y-2 together, with the three unit tests, then the mana oracle on Goblins, Dragons and Beasts.
2. 1y-4, 1y-5 and 1y-6 as one byte-identical speed batch with one instruction-count check.
3. 1y-7, 1y-8 and 1y-11: small clean-ups.
4. 1y-3 with the shared `PushWalkPermanent` helper; 1y-10 and 1y-12 with the wider switch and file-split work.

## Coverage
- **Read in full:** 9531-9880, 10109-12911, 12912-13610, 13640-14545. This includes some lines the earlier reviewer had read, for context.
- **Read outside the range to check claims:** 16022-16160, 16935-16965, 34000-34060, 58674-58720, 60455-60500, 63779-63835, 77835-77870, 80945-81056, 83962-83990, 103595-103660, 104400-104492, 105955-106003, 106655-106756.
- **Left to the colleague (first half):** 345-560, 700-878, 1780-2425, 2555-3440, 3480-3606, 5700-6950, 7860-8206, 8345-8522, 8800-9120.
- **Not verified by a run:** everything. In particular the frequency of 1y-1, and all speed effects.
- **Not checked:** the shipped decklists (the snapshot has no `decks/`), so "which deck holds this" comes from documents and card data. I also did not test whether the payment
  memo's captured context covers the line payer's second pass; the memo's verifier would show it.
