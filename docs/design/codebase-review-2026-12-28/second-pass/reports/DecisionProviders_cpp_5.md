# DecisionProviders.cpp, lines 61036-76294 (review 2, part 5)

Read-only. Nothing was built or run. All paths are in the snapshot; `DP` = `src/ai/DecisionProviders.cpp`. Line spans are what I
read; "about N lines" is an estimate from those spans. "Byte-identical" means I expect no play change; none was tested.

**What is in the range.** About 430 function and type openings (brace scan), 155 distinct `MTG_*` names, 82 `heurarm::Flag(` reads,
and 4,506 whole-line comments in 15,259 lines (30%). In order: end of the Eldrazi Flicker (EDF) combo route; the equip-chain route;
the EDF, Snow and Fungus "winless" certificates; Fungus, Hydras, Shrines, Panglacial and Green Stompy policy; the Accomplished
Alchemist (AA) wish, discard, cast order and combo route; Selesnya discard; EDF blink, combo-off, order, tutor and discard; the start
of Melira Pod.

**No function is without a caller.** I listed the free functions and variables my pattern picked up in the range and counted each name
over `src/` and `test/` with `//` comments removed. None had only its definition. The dead weight here is settled levers and code for
cards a deck no longer plays.

| Largest functions | Lines |
|---|---|
| `EldraziFlickerProvider::ProvenWinlessThisTurn` (63259) | 843 |
| `SelesnyaLifegainProvider::CleanupDiscardCandidates` (72547) | 647 |
| `EldraziFlickerProvider::CleanupDiscardCandidates` (75554) | 545 |
| `FungusProvider::DevourCountCandidates` (65249) | 385 |
| `AccomplishedAlchemistProvider::ComboOffPossible` (70471) | 377 |
| `FungusProvider::ProvenWinlessThisTurn` (65758) | 360 |
| `aaroute::Dfs` (71489) | 324 |
| `equiproute::RunSearchRec` (62158) | 281 |

## Findings

### DecisionProviders_cpp_5-1. The Fungus certificate and the Mycoloth code serve a list the deck no longer plays
- **Theme / value:** dead code, high.
- **Evidence**
  - The certificate gives up on any card outside a fixed name list, `FungusCertKnownDef` (DP:64874-64895, 15 names).
  - The shipped list is in `docs/design/v1-vs-current-fungus-kitty-whiteknights.md`, "Current list" (adopted 2026-10-16). Nine of its
    15 nonbasic names are missing from the certificate's list: Ancient Tomb, Brightcap Badger, Hickory Woodlot, Saproling Burst,
    Saproling Migration, Concordant Crossroads, Undercellar Myconid, Shroofus Sproutsire and Sol Ring. That is 27 of 60 cards.
  - Every hand, graveyard and own-battlefield card is checked (65778-65796, 65829-65853). With 10 cards seen, the chance that all are
    known is C(33,10)/C(60,10) = 0.12%. So the certificate almost always gives up.
  - Giving up is safe. The proof's own premises are out of date, though: "NOTHING GRANTS HASTE" and "14 distinct mainboard cards"
    (64672-64684), while the deck now runs Concordant Crossroads.
  - No card in the shipped list has `devour`, a shrink outlet or a sacrifice-to-draw outlet (I read their `parameters` keys in
    `cards.json`). Its only sacrifice outlet is Utopia Mycon, a mana outlet. So these do nothing for the shipped list:
    `DevourCountCandidates` (65249-65633), `FodderSacUseful`'s two rules (65081-65125), `AnyDeathPayerAvailable` (65058),
    `DeferSacOutletPreCombat` (65149-65217, which returns false for a mana outlet) and `FungusHasteRouteForEntrant` (65664-65703).
- **Change**
  1. Decide whether the certificate is worth re-proving for the current list. Its header credits it with 1.90x on label work, a gain
     the deck no longer gets. If not, delete it: 64664-64991 and 65758-66117, about 690 lines, plus the `FungusCertReasonReport` call
     (`TurnSolver.cpp:141293`) and declaration (`DecisionProviders.h:3907`).
  2. Delete the five default-off levers that only concern cut cards: `MTG_FUNGUS_SHRINK_SAC_PAYER`, `MTG_FUNGUS_SAC_DRAW_CLOCK`,
     `MTG_FUNGUS_DEVOUR_BIG_EXEMPT`, `MTG_FUNGUS_DEVOUR_LANDMARKS`, `MTG_FUNGUS_M2_ROOT`. About 90 code lines and their comments.
  3. Leave the default-on devour and second-main rules unless the USER agrees. They are USER rulings, and the archived v1 and v2 lists
     still use them.
- **Play:** (1) can only move Fungus games where the certificate still fires; the last-ply fold (`TurnSolver.cpp:148938`) consults it at
  every budget. (2) none at defaults.
- **Risk:** low. `test_fungus_revision.cpp` and `test_fungus_discard.cpp` use the cut cards 49 times by name. **Effort:** S for 2, M for 1.

### DecisionProviders_cpp_5-2. Nine Accomplished Alchemist cast-order levers lost to the adopted V2 order
- **Theme / value:** dead code, high. The first review named `MTG_AA_CAST_ORDER` as a candidate; this is the whole family.
- **Evidence:** `MTG_AA_CAST_ORDER_V2` is on, adopted by the USER 2026-11-19 (69667-69678), and "overrides MTG_AA_CAST_ORDER and the
  generic arms while on". `CastOrderRank` returns from the V2 branch first (69892-69897), so these are never consulted at defaults:
  `MTG_AA_CAST_ORDER`, its `_AURAS_FIRST`, `_WEATHER_LAST`, `_WISH_AFTER_LIFE`, `_LIFE_FIRST`, `_WISH_LATE`, and
  `MTG_AA_GENERIC_WEATHER_LAST`, `_ONLY_LAST`, `_FLEX`.
- **Change:** delete
  - the proposal comment (69545-69612) and the nine readers (69615-69666);
  - the 32-arm position table and arm index (69724-69767), and the generic ranks (69884-69888);
  - the non-V2 branches in `CastOrderRank` (69899-69911), `CastOrderTierName` (69940-69951), `CastOrderTotalByName` and
    `LandDropCastOrderRank`.

  `AaWeatherFlexActive()` becomes `AaCastOrderV2On()`. Keep `AaCastOrderSlot` and `AaCastOrderSlotName`; V2 uses both. `=0` on V2 then
  means the plain generic order.
- **Size:** about 200 lines here, nine slots in `HeuristicArm.h` (from 647), and their cases in `test_accomplished_alchemist.cpp` (from 3446).
- **Play:** none at defaults. **Risk:** low; check `ManaPayment.cpp` and `TurnSolver.cpp`, which also name the FLEX lever. **Effort:** M,
  mostly the tests.

### DecisionProviders_cpp_5-3. Losing levers in the equip-chain route
- **Theme / value:** dead code, high.

| Lever | Where | Why it can go |
|---|---|---|
| `MTG_EQUIP_ROUTE_LATEMAIN_UNITS` | 61692-61731, 62142-62145, 62528-62531 | Default 1 does nothing. Measured **1.031x slower** at 4, with 92 win turns moved (`slow-rollout-tail-and-the-uncharged-greedy-walk.md:1477-1488, 1574-1580`). The code comment still presents it as the promising option. |
| `MTG_EQUIP_ROUTE_TOPMAIN` | 62719-62733 | The USER ruled its shape out (CLAUDE.md, completeness at large budget); it also cost a reference a turn (`kittyv2-win-turn-repair-2026-10-03.md:230`). |
| `MTG_EQUIP_ROUTE_PAYLOAD`, `_CHAIN` | 61509-61513, 61759-61763, 61874-61881, 62000-62024, 62628-62660, 62858-62859, 62896-62897 | "DEFAULT OFF -- measuring" since 2026-10-04. The search adopted that day replaced both. I found no mention in `docs/design` outside the first review. |

- **Change:** delete all four. `Adv` keeps `MostCasts` and `Search`; `PayloadScore` stays because the search sorts with it. Correct the
  essay at 61564-61609, which describes four policies.
- **Size:** about 190 lines with comments. **Play:** none at defaults. **Risk:** low. **Effort:** S-M.

### DecisionProviders_cpp_5-4. Instruments whose question has been answered
- **Theme / value:** dead code, medium. The first two only print; the last two can change play when set.

| Block | Where | State |
|---|---|---|
| Fungus "what-if" and "ceiling" counters | 64813-64867, 64951-64986, 66062-66112 | They were built to choose the next tightening. `MTG_FUNGUS_CERT_JOINT` shipped on. The report still prints "JOINT SAPROLING BUDGET (admissible, **NOT APPLIED**)" (64979), which is now false. |
| Snow `g_cl_*` breakdown | 64173-64188, 64363-64370, 64596-64658 | It prices the card-pool cap that shipped as `MTG_SNOW_CERT_GAIN` (on), and repeats that function's scan (64289-64326). |
| `MTG_AA_ROUTE_APPLY_CLEARBP` | 72353-72360 | Clears caches to test a 2026-10-21 theory; recorded in the AA ledger, line 2644. |
| `MTG_DIAG_SELESNYA_SHED` | 73157-73184 | Forces a chosen discard, so it changes play when set. One doc mention, no script or test. |

- **Change:** delete, about 260 lines. Keep the plain reason counters. If 5-1 removes the certificate, the first row goes with it.
- **Play:** none at defaults. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_5-5. Rejected or parked EDF levers
- **Theme / value:** dead code, medium.
- **Deletable:** `MTG_EDF_WISH_SINK_FLOOR` and `_SCARCE` (75405-75409 and their uses). The EDF ledger, line 3260: "NULL -- both arms
  rejected at 600 paired games each"; kept only "as the measurement record", which the ledger already is.
- **Confirm, then delete**
  - `MTG_EDF_HAND_GOFF_REFUND` (73514-73522): no reference digest moved; "Inert until that lands".
  - `MTG_EDF_VAL_RAMP` (75234): its partner `VAL_COMBO` was adopted on 2026-09-15. The ledger once listed both as awaiting the USER.
  - `MTG_EDF_FLICKER_COUNTER` and `MTG_EDF_SEARCH_ETB_COUNTER` (73279-73291): switches that only restore an older behaviour.
- **Play:** none at defaults. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_5-6. AA combo route: fixed widths that no budget lifts
- **Theme / value:** possible completeness gap, medium. Not reproduced.
- **Evidence:** 71009-71014 set `kLinks` 6, `kKillWidth` 2, `kLoopWidth` 3, `kSetupWidth` 6, `kNodes` 32 and `kApplies` 128. `Dfs`
  applies them whatever the budget (71501, 71550, 71677-71680, 71704). The equip route dropped the same thing: "NO WIDTH BOUND: a branch
  past a width is a line the search never looks at" (62261). The USER's rule is that more budget must find more.
- **Open question:** a route miss only matters if the ordinary search cannot find the same kill. I did not establish that.
- **Change:** first count, with the existing `MTG_AA_ROUTE_STATS`, how often a width is the binding limit. If it is, let an unlimited root
  drop the widths, as `RunSearch` does (62514-62521), and let the unit price bound finite budgets.
- **Play:** may move play. **Risk:** cost; this walk is a known hot path. **Effort:** M.

### DecisionProviders_cpp_5-7. Equip route: the sort rescans the board on every comparison
- **Theme / value:** inefficiency, medium. Cost not measured.
- **Evidence:** the comparator at 62251-62260 does two hash lookups, two `PayloadScore` calls and two `CastCount` calls. `PayloadScore`
  (61956-61998) walks the whole battlefield and the plan's actions each time. The comment at 61966 calls it "the equip route's hot path".
  The board does not change during the sort.
- **Also in this walk**
  - `PurchaseKey` (61893-61951) builds and sorts a vector of strings per plan, though `m_name_hash` exists and is used at 62057.
  - The clock is read on every node even with tracing off (62164-62167, 62587-62589, 62689).
- **Change:** compute payload, cast count and value once per branch, then sort those records. Count the board's Equipment and artifacts
  once per node. Read the clock only under `Trace()`.
- **Play:** the sort change is byte-identical, since every comparison gives the same answer. A new purchase hash could only differ on a
  collision. **Risk:** low. **Effort:** S. **Verify:** Kitty Equipment digests, plus ms with `MTG_PGO=0` on both arms.

### DecisionProviders_cpp_5-8. The Snow certificate checks the whole library by name at every node
- **Theme / value:** inefficiency, medium. Cost not measured.
- **Evidence:** 64482-64487 look up every hand, graveyard and library card, each through a `thread_local unordered_map`
  (`SnowCertKnownDef`, 64377). The EDF version was changed for this reason: auditing "all ~50 cards per node was the single most
  expensive thing this function did" (63880).
- **Change:** a game's card pool is fixed, so check it once per game and keep one yes/no; still check cards that can appear later. A flag
  on `CardDefinition`, set at load, would replace all three certificate maps (63084, 64380, 64878).
- **Play:** byte-identical if the answer is the same. **Risk:** low; library reads here must not become ones the index-carry recorder
  logs. **Effort:** S-M.

### DecisionProviders_cpp_5-9. `EquipRouteApply` asks for the verdict twice
- **Theme / value:** refactor, medium.
- **Evidence:** 62885 calls `EquipRouteTrial`, which calls `TrialPolicy` and throws the policy away. 62893 calls `TrialPolicy` again to get
  it back. The second is normally a memo hit, but it repeats the whole walk under `MTG_EQUIP_ROUTE_MEMO=0` or when a void game skipped the
  memo write (62862). The two calls could then disagree.
- **Change:** call `TrialPolicy` once and derive the verdict from it. Keep the `On()` and in-route guards that `EquipRouteTrial` applies.
- **Play:** byte-identical at defaults. **Size:** 6 lines. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_5-10. Repeated blocks
- **Theme / value:** refactor, medium.

| Block | Copies | Change |
|---|---|---|
| The `ShedStats` ending of a discard policy (rank, compare with generic, count, return) | 11 in the file; 4 here: Fungus 66504-66511, Hydras 68559-68566, Selesnya 73185-73192, EDF 76090-76097 | One `FinishShed(s, required, shed)`. About 75 lines saved. |
| The "shrink-only outlet" test | 65088-65094 and 65181-65185, identical apart from one variable name (diffed) | One `IsShrinkOnlyOutlet(params)`. A new outlet field added to one copy would split the two rules. |
| Reason enum + parallel name array + exit printer | EDF 63156-63236, Snow 64169-64195 and 64344-64373, Fungus 64707-64709 and 64914-64991 | One small counter template with a `static_assert` on the name count. Nothing checks the pairing today. |
| Integer flag from `getenv` + `atoi` | six in the equip route: 61487, 61499, 61685, 61725, 61734, 61743 | Use `EnvInt` (already used at 62967) with a clamp. About 40 lines saved. |
| "Copy, tape, apply" in the AA walk | 71505-71511, 71554-71560, 71715-71722 | One `ApplyLink(child, plan, rec_link)`. |
| Hydras doubler and fetch names | 66749-66751 and again 66778, 66784 | Test the rank (1-2 doubler, 3 fetch) instead of repeating six names. |

- **Play:** byte-identical. **Risk:** low. **Effort:** S each.

### DecisionProviders_cpp_5-11. Splitting the longest functions
- **Theme / value:** refactor, medium.
- **`EldraziFlickerProvider::ProvenWinlessThisTurn` (843 lines).** It is one loop that grows mana and reach until they settle, then prices
  the routes. The section rules already mark the seams: battlefield census (63282-63369), hand (63371-63387), loop pieces and the
  "can the loop start" test (63546-63775), draw and tutor prices (63809-63878), library, tutor and wish (63880-64009), routes (64013 on).
  Put the running values in one struct and make each a member function.
- **`RunSearchRec` (281 lines).** Exactly 100 are trace output in the middle (62264-62363). Move them to `TraceNode(...)`.
- **`aaroute::Dfs` (324 lines).** Pull out the leaf kill (71493-71523), the node trace (71532-71546) and the ranking and interleave
  (71602-71680).
- **Play:** byte-identical. **Risk:** low to medium: a slip in the certificate deletes a real win. Run `MTG_WINLESS_AUDIT` on it afterwards.
  **Effort:** M.

### DecisionProviders_cpp_5-12. Comments that say the opposite of the code
- **Theme / value:** docs, medium, because agents act on these.

| Where | Says | Actual |
|---|---|---|
| 61433 | `MTG_EQUIP_ROUTE`, "default OFF -- measuring" | On (61481) |
| 64197 | `MTG_SNOW_CERT_TOKEN` "(DEFAULT OFF; =1 arms)" | On (64244) |
| 64979 | the joint budget is "NOT APPLIED" | On (64768) |
| 64672-64697 | Fungus list and its premises | The v1 list (see 5-1) |
| 66324 | top of curve is "Mycoloth, Doubling Season" | Mycoloth is cut |
| 66819 | heading "GreenStompyProvider" | Sits above the Panglacial cast order; Green Stompy starts near 68076 |
| 63420 | `(void)known_zone;` | It is used at 64001; delete the line |
| `DecisionProviders.h:3885` | Fungus "EXISTS FOR ONE HOOK" | Corrected 20 lines further down |

- **Play:** none. **Effort:** S.

### DecisionProviders_cpp_5-13. Settled "on" levers in the AA wish rule
- **Theme / value:** dead code, low.
- **Evidence:** `MTG_AA_WISH_ALCH_FIRST` (68829) is read only when `MTG_AA_WISH_COMBO_FIRST` is off (68851), so at defaults it does nothing.
  `COMBO_FIRST`, `ALCH_FIRST_AT2`, `UNTAP_NET`, `LAND_FIRST_AT3`, `LAND_FIRST_AT2`, `ONE_LAND` and `STRANDED_ELF` are all default-on. The code
  attributes the two `LAND_FIRST`, `ONE_LAND` and `STRANDED_ELF` rules to the USER, and marks `ALCH_FIRST_AT2` as adopted by the USER. All
  are environment-only, so a batch cannot compare them.
- **Change:** delete `ALCH_FIRST` now. Hard-wire the others once nobody needs the off side. About 15 code lines, and `AaWishBucketSet` gets
  much easier to follow.
- **Play:** none at defaults. **Risk:** low; three have unit tests that use the off side or name the flag. **Effort:** S.

## Default-off but NOT deletable without the USER

The code or ledger marks each of these as proposed. I did not check whether each has already been put to the USER.

| Lever | Where | Recorded result |
|---|---|---|
| `MTG_AA_ROUTE_BASE_ONLY_PLAYOUT` | 71174 | AA ledger 3404-3412: 0.78x and 0.76x wall; win turn 0.0000 at d3, +0.0050 at d5 (400 games each). **Worth raising first.** |
| `MTG_AA_ROUTE_BASE_ONLY` | 71167 | Same idea inside the search window as well |
| `MTG_AA_WISH_BLUE`, `_TRUFFLE`, `_SPARE_MANA_FIRST` | 68816-68834 | Blue neutral; Trufflesnout mixed; spare-mana result not looked up |
| `MTG_AA_HARB_ALCH_DEFAULT`, `_WITCH_FALLBACK_FIRST` | 69058, 69084 | "still the USER's call" |
| `MTG_AA_DISCARD_STAFF_FIRST` | 69247 | Repairs some seeds; see the ledger |
| `MTG_SELESNYA_WAVE_THREE_TURNS`, `_PAYOFF_DISTINCT`, `_WAVE_HARD_SLOT` | 72822, 72997, 73031 | The last two say "the USER decides"; the first is described as an amendment |

`MTG_AA_ROUTE_MAIN_FIRST` (70910) is different: off since 2026-10-21 because the second pass cost 3.4x and matched on every game tested.
It looks settled, but I did not read all of its users.

## Healthy, no action
- **Shrines** (66830-67384, the parts I read) and **Hydras** (66530-66817): short functions, reasons stated, proofs that stand down when the list changes.
- **AA V2 order** (69796-69878): one array, with a `static_assert` that every step appears once. A good model for other decks' orders.
- **Names:** in this range my search found only a handful of literal card-name comparisons, against 202 lines matching `.m_name == "` in the whole file.

## Coverage
- **Read closely** (long comments shortened): 61236-66520, except parts of the Fungus discard comment and 64072-64160; 66520-66830;
  66910-66965; 67300-67440; 68794-69235; 69545-70074; 71489-71812.
- **Outlined, with flags and selected sites only:** 66831-66909, 66966-67299, 67440-68793, 69236-69544, 70075-71488, 71814-76294. That
  includes the Selesnya and EDF discard policies, `ComboOffPossible` for AA and EDF, and the AA apply and origin code. Of the discard
  policies, only the endings were compared.
- **Not reached:** 61036-61235 (EDF pre-gate, first part) beyond a glance.
- **Limits:** the snapshot has no `decks/` folder, so decklists come from `docs/design`. I could not confirm that the EDF and Snow name
  lists still match their decks. For EDF, Fungus and Snow, `git log` shows no decklist change after the dates used here, apart from an EDF
  rename.
