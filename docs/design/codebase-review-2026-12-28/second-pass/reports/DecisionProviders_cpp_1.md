# src/ai/DecisionProviders.cpp, lines 1-15258

Read-only; nothing was built or run. Line numbers are in the review2 snapshot. "READ" = read in the code or docs,
"COUNTED" = counted by script, "INFERRED" = reasoning not checked by a run. Paths are relative to the snapshot.
Items already in `docs/design/codebase-review-2026-12-28/providers.md` are not repeated.

## Outline and overall state

- About 554 functions and blocks. 4,544 of the 15,258 lines are comment-only (30%) and 560 are blank (COUNTED).
- 170 distinct `MTG_*` flags are read as code in this range (COUNTED).
- No function without a caller: I counted every name defined here across `src/`, `test/unit/` and `tools/` with comments
  stripped; each has at least one use besides its definition and declaration. The dead code is inside functions.
- Copy-paste is low: a 7-line clone scan found 7 pairs starting in the range (findings 8 and 9).

| Largest | Lines | Size |
|---|---|---|
| `LandfallProvider::CleanupDiscardCandidates` | 8776-9167 | 392 |
| `ManaSourceRankBase` | 11596-11940 | 345 |
| `AntiLifegainProvider::FetchCandidates` | 13235-13563 | 329 |
| `GaladrielProvider::ScryKeepOnTop` | 12404-12708 | 305 |
| `DecisionProvider::LightPawsAuraCandidates` | 7176-7424 | 249 |
| `GenericProvider::CastOrderRank` | 10835-11042 | 208 |
| `DecisionProvider::BeginCombatAttach` | 5723-5921 | 199 |
| `TripleTriadProvider::TutorCandidates` | 103-274 | 172 |
| `LandfallTitanAllowed` | 6890-7054 | 165 |
| `StuffyLethalProjection` | 4693-4854 | 162 |
| `HoldManaSourceForCollapsedMain` | 10253-10408 | 156 |

## Findings, most valuable first

### DecisionProviders_cpp_1-1. A fetch order builds a whole `CardParams` and ranks the library twice (inefficiency, high)
- **Evidence (READ).** `FetchParamsForSpec` (2573-2579) default-constructs a `CardParams` to fill one field. The struct is
  `src/cards/CardDatabase.h:38-6332`; a grep finds about 299 lines in it starting `std::vector`, `std::string` or
  `std::optional<Mana...>`. It is returned by value and destroyed on each call.
- `OrderFetchPicksByProvider` (2585) calls `prov.FetchCandidates`, then `FetchPicksWidthByProvider` (2605) calls it again with
  the same inputs. `src/core/LandSearch.h:294` and `:307` make the two calls back to back.
- For these providers (AntiLifegain, FiveColour, Morph, macro at 2609-2622) `LandSearchPickOrderKey` returns false, so
  `LandSearch.h:467-473` bypasses the memo every time. AntiLifegain's ranking is the 329-line function.
- **Change.** (a) Keep one `thread_local`/static `CardParams` per (subtype, subtype_alt), or pass the two subtype names. (b) Have
  the order step remember the ranking for the width step, or add one hook returning order and width together. (c) Later, give
  the three providers a real key so the memo works; that needs every input they read, so it is separate.
- **Size** ~25 lines for (a) and (b). **Play:** byte-identical. **Risk:** low; (c) medium. **Effort:** S; (c) M.
- **Verify:** units and digests identical on Anti-Lifegain, Five Colour and Morph; time them before claiming a gain. I did not
  measure the share of run time.

### DecisionProviders_cpp_1-2. Delete levers whose own comments or docs record a settled result (dead-code, high)
All are default OFF except the last row (an off switch for a rule that is on), so removing the losing side is byte-identical. References were grepped over the snapshot.

| Lever | Where | Recorded result | Other references to clean |
|---|---|---|---|
| `MTG_AL_FETCH_ATK` | 13281-13316 | "MEASURED REJECTION ... WORSE than stock on EVERY salt" (13294) | none in src/test/scripts |
| `MTG_AL_RED_ENABLER` | 13719-13735 | "MEASURED INERT" (13729) | docs only |
| `MTG_AL_PHASE_ROOT` | 13808-13818 | "MEASURED AND REJECTED" (13810) | override at `DecisionProviders.h:1577`; keep the base hook, two other providers use it |
| `MTG_AL_BP_CONDEMN` | 13794-13806 | "MEASURED INERT ... NOT adopted" (13801); already named in providers.md item 5 | override at `DecisionProviders.h:1583`; a `TurnSolver.cpp` comment |
| `MTG_SEA_MAIN1_KRAKEN_ATTACKER` | 1038-1042, 1054-1068, 1105 | "measured identical and stays OFF" (1032) | `HeuristicArm.h:969, 2207`; `test_sea_main_phase.cpp:99, 120-141` |
| `MTG_SNOW_ORDER_DRAW_EARLY`, `..._TAPDRAW_EARLY` | ~12980-13021, 13077 | "IT IS A WASH, AND THE REASON IS STRUCTURAL" (`breakpoint-condemnation-status.md`, section 2026-09-18) | two `HeuristicArm.h` slots |
| `MTG_SNOW_SCRY_USER_ABLATE` | 12157-12170; uses at 12228-12267 | "DIAGNOSTIC ONLY"; its attribution is done | none in tests |
| `MTG_STUFFY_LETHAL_PULL_LEGACY` | 4390-4395 and the pull credit in `StuffyLethalProjection` | old gate, replaced by the fix described at 4384-4389 | slot |
| `MTG_STUFFY_LETHAL_ORCHARD_LEGACY` | 4732-4745 | "caused false lethal predictions" (4735) | slot; `damage-reflection-pipeline.md` |
| `MTG_NO_EXALTED_ATTACK` (the exalted rule is ON) | 14069, 14080, 14122, 14130 | "Net win: +2-3% d0 wins ... 0 regressions" (14062-14067) | none in tests |

- `AL_FETCH_ATK` also removes a board scan inside the function finding 1 calls twice.
- **Size** about 170 lines with their comments. Keep a one-line note where the rejection stops someone repeating the idea.
- **Risk:** low; a manifest naming a removed slot throws, which is the wanted behaviour. **Effort:** S per row.
- **Verify:** byte-identical smoke for the named decks.

### DecisionProviders_cpp_1-3. `MTG_BOARS_HASTE_DORK_RANK` is unreachable (dead-code, high)
- **Evidence (READ).** `BoarsProvider::CastOrderRank`, 1643-1663. The first block (`greaves_hand_dork`, default ON) tests
  `tmpl == ManaDork && mv > 1` and returns when Greaves is on the board or in hand (1651). The second block has the same test and
  needs Greaves on the board (1660-1662), a case the first has already returned for. It runs only with
  `MTG_BOARS_GREAVES_HAND_DORK_RANK=0`.
- An A/B on `MTG_BOARS_HASTE_DORK_RANK` therefore compares a build with itself. `boars-greaves-hand-order-2026-11-16.md`
  describes the newer rule and calls the older rank "prior".
- **Change.** Delete 1653-1663. Correct the stale "E1" text at the same time and make the first scan one helper.
- **Also:** the dork now returns `kBoarsEquip`, the same rank as Lightning Greaves. The right order rests on "Lightning Greaves"
  sorting before "Somberwald Sage" and "Zhur-Taa Druid" by name. A rank between `kBoarsEquip` (2) and `kBoarsCounter` (3) is
  needed for the "distinct rank" rule; renumber the constants at 1611-1618.
- **Size** -11 lines. **Play:** byte-identical for the deletion; also for the renumbering while names keep the order (INFERRED).
- **Risk:** low. The order is USER-approved, so tell the USER about the renumbering. **Effort:** S.

### DecisionProviders_cpp_1-4. Boars reads the environment inside its fetch hooks (inefficiency, medium)
- **Evidence (COUNTED).** Five uncached `EnvOn(...)` calls: 791, 807, 818, 827, 828. `EnvOn` is `getenv` plus a `std::string`
  build when the variable is set (`src/core/EnvFlags.h:24-29`). `LandSearchPickOrderKey` (824-833) is part of every memo lookup,
  so two `getenv` calls are paid on hits as well.
- Other uncached reads in the range: 9808 (`MTG_ET_T3_MYRIAD_PREFER`) and 13838 (`MTG_AL_DORK_M1`, only after its other
  conditions). Every other `EnvOn` in the range is a function-local `static`.
- **Change.** Use the file's usual pattern, `static const bool e = EnvOn(...)` plus a `heurarm::Flag` slot. The unit tests set these
  Boars flags with `setenv` (`test/unit/test_boars_fetch_rank.cpp:32-35`), so move them to the slot first.
- **Size** ~25 lines. **Play:** byte-identical. **Risk:** low; the tests need the change. **Effort:** S.

### DecisionProviders_cpp_1-5. `LightPawsAuraCandidates` still carries four retired ranking modes (refactor, medium)
- **Evidence (READ).** 7176-7424. `MTG_AURA_RANK_MODE` has values 1-4 and has defaulted to 4 since the 08-25 USER request (7244-7247);
  `viewer-feedback-2026-08-25.md:534` records it as "now the default". Modes 1-3 live at 7382-7383, 7393-7397 and 7402-7406.
  `MTG_LEGACY_LIGHTPAWS_STATIC` (7185, 7189) is an older rank again.
- The comparator at 7387 recomputes `scales`, `contrib` (which counts board units), `mv`, `another_aura_soon` state and, on the
  optional arms, `later_fetch_reaches` for every comparison.
- **Do not delete** `MTG_LP_FETCH_USER_RULE` or `MTG_LP_FETCH_MV_AWARE`: they are the USER's open question Q20
  (`auras-cast-order-2026-10-14.md`, "Questions for the USER"). Put Q20 to the USER again; the answer removes one or both arms.
- **Change.** Drop modes 1-3 and the static rank; compute one key tuple per candidate, then sort the keys (as
  `BounceLandCandidates` does at 7827-7832). `test/prepay_recheck.py:71, 76` names mode 1 and the test must be updated.
- **Size** -25 code lines plus ~40 of history comment. **Play:** byte-identical if the stable sort is kept. **Risk:** low.
  **Effort:** S-M.

### DecisionProviders_cpp_1-6. Snow scry keeps the three losing variants (dead-code, medium)
- **Evidence (READ).** `SnowScryVariant` (12122-12134) selects 0-3. The comment at 12126 records the adoption ("USER: try both and
  choose the best option"), and `MTG_SNOW_SCRY_USER` defaults ON. Variants 1 and 2 are the rest of
  `SnowProvider::ScryKeepOnTop` (12752-12804).
- **Change.** Delete variants 1 and 2 and `MTG_SNOW_SCRY` / `MTG_SNOW_SCRY_OUTLOOK`, with their slots. Keep one off switch only if the
  generic rule is still wanted as a baseline.
- **Size** about -70 lines. **Play:** byte-identical at default. **Risk:** low. **Effort:** S. **Verify:** Snow smoke.

### DecisionProviders_cpp_1-7. Stuffy Doll copies the whole game state for every offered Orchard tap (inefficiency, medium)
- **Evidence (READ).** `CollectedActionAllowed` (4498) calls `StuffyOrchardTapHasReader(s, is_pre_combat)` for each Orchard bank tap.
  That function does not take the action, so the answer is the same for every tap in one menu. In main 1 with a sweeper in hand it
  copies `GameState` at 4470, before it knows whether any tap exists, and then may apply the taps.
- The sweeper path builds the same tap list again (4510-4526) and copies the state again (4528), once per sweeper cast.
- **Change.** Move the shared list into `StuffyOrchardTaps(s)` (the clone at 4471-4484 / 4510-4525). Copy only when it is not empty; with
  no taps, use `s` directly. Then compute the verdict once per menu, which needs a small hook or a memo keyed on the state.
- **Size** -13 lines for the first part. **Play:** byte-identical. **Risk:** low; medium for the memo. **Effort:** S / M.

### DecisionProviders_cpp_1-8. Three `BounceUserRulePick` versions repeat their inputs (refactor, medium)
- **Evidence (READ and clone scan).** Base 8312-8418, Hinata 8424-8509, Landfall 8523-8616. Pairs: candidate loop 8472-8489 /
  8573-8588; colour mask 8329-8341 / 8451-8463 / 8547-8553 (the third in a shorter form); Karoo test 8347 / 8465 / 8562; "is this
  land enchanted" 7780, 8351, 8480, 8581; colour demand over all zones 8431-8444 / 8527-8542; copies count 8492 / 8598.
- Hinata and Landfall walk the library, hand, graveyard, staged, suspended and battlefield cards at each bounce to total pips.
- **Change.** Helpers `LandColourMask(s, p, include_auras)`, `LandCarriesAura(s, number)` (5 textual copies in the whole file by grep)
  and `ForEachOwnedCard(s, controller, fn)`, plus one shared candidate loop that takes the rank as a callback. Leave the three ranks as
  they are: they are USER rules. Keep the one real difference explicit: Hinata's mask ignores land Auras.
- **Size** about -90 lines. **Play:** byte-identical. **Risk:** medium (small differences between copies). **Effort:** M.

### DecisionProviders_cpp_1-9. Small exact duplicates (refactor, low)
- `TripleSingleLandPicks` (573), `SeaSingleLandPicks` (1315) and `SpiritsSingleLandPicks` (29174) are the same function. Keep one.
- The `ShouldAttackWith` bodies at 14059, 14074 and 14128 are identical, and Boars (14120) adds one line. Once the switch in finding 2
  goes, each is `return ExaltedAwareShouldAttack(s, p);`.
- Triple Triad's big-creature name list is written at 125, 183, 262, 289 and 295. One `IsTripleThreat(name)` covers four of them; 183 is
  the shorter Eldrazi-only list.
- "First legal name from a fixed list" is a hand-written loop at 1815, 1824 and 2236.
- `EquipmentEtbAttachHost` / `AttackDigAttachHost` share 5649-5656 / 5687-5694.
- The Extra Turns value functions share the lens and snow-Island count at 9849-9856 / 9998-10005.
- **Size** about -60 lines. **Play:** byte-identical. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_1-10. The Lackey dominance prune compares only a few fields (bug, medium; no wrong case known)
- **Evidence (READ).** `DecisionProvider::CombatCheatCandidates`, 5415-5453, is a base-class prune, default ON. It removes card b when a has the
  same cost, power, toughness and four lord fields, the same `etb_damage_any`, and a grant (`grants_haste` or
  `reduces_spell_subtype`) that b lacks.
- The comment (5413) promises "a strict superset of grant flags", but nothing compares keywords or any other parameter. A card b with, say,
  an ETB tutor, a token maker or a draw would be removed at every budget. Goblin King / Goblin Chieftain, the case it was written for, is
  correct.
- **Change.** Compare the remaining parameters: copy both, clear the two grant fields and the names, and require equality; or move the
  prune to the Goblins provider, where the pair is known. Precompute the result per definition pair, since `CardParams` is large.
- **Play:** may move play only if a deck has such a pair; I did not search `cards.json` for one. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_1-11. Conditions that can never hold (dead-code, low)
- `MillProvider::SurgicalTargetCandidates`: 2278-2280 removes every target the caster owns, so the owner tests at 2293, 2304 and 2312 are
  always true and tiers 3 and 6 (2319, 2321) are unreachable.
- `MerfolkTurnsProvider::SeahunterCandidates`: returns at 1779 when `prophets_out`, so the `!prophets_out` tests at 1794, 1811, 1820 and 1831
  are always true.
- `MerfolkTurnsProvider::ProphetsMerfolkVictimWidth`: `(cast || put) &&` at 750 is inside `if (cast || put)`.
- `SeaFetchMazeAdmitted`: every caller (1354, 1367, 1383) passes `maze_present = true`. Drop the parameter.
- `HinataProvider::AutomaticOrchardPreparations` 8230: the list was just filled, so the return is always true.
- `SnowProvider::CastOrderRank` has a second order at 13026-13044 for `MTG_SNOW_CAST_ORDER=0`. Its default-ON helper flags `FIXER`, `SPLIT`
  and `WATCHER` say in comments that they are for attribution; they can go together once the USER-reviewed order is final.
- **Size** about -30 lines. **Play:** byte-identical. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_1-12. Hinata's joint-eval arm overlaps the adopted plan-owned preparation (dead-code, medium)
- **Evidence (READ).** `MTG_HINATA_ORCHARD_JOINT_EVAL` is called a "Temporary measurement arm" (7892) and an "unadopted provider
  proposal" (`hinata-soulfire-without-hinata-proposal.md:3`). `MTG_HINATA_SOULFIRE_ORCHARD_PREP` is ON and handles the same Soulfire
  payoff. The arm accounts for 7892-7899, 8242-8268 and the conditions at 8236 and 8282.
- **Not deletable:** `MTG_HINATA_PAYOFF_ORCHARD_PREP`. The Coin Flip ledger says "The USER asked for them ON; a root cause and amended
  rule are owed". Everything it guards (about 7918-8129 and 8159-8190) is waiting on that work.
- **Change.** Confirm the proposal is superseded, then delete the joint arm and its slot; `test_rfx_pipeline.cpp` refers to it. Correct
  `coin-final-default-adoption.md:11`, which describes both defaults as ON, so nobody reads it as current.
- **Size** about -40 lines. **Play:** byte-identical. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_1-13. Galadriel's scry rule: split it, and get the open answers (refactor, medium)
- **Evidence (READ).** `ScryKeepOnTop` (12404-12708) mixes the shipped USER rule with seven OFF arms: `AMEND` and its clauses `PAIR`, `SOL_MANA`,
  `UNTAPPED` and `CRACKLE_HELD`, plus `ACCEL_HAND` and `NONEED`. `analysis-Galadriel.md:376-384` lists them as open USER questions:
  `AMEND` "better in both modes on 24k held-out games", `ACCEL_HAND` neutral, `NONEED` "measured worse".
- **Change.** Ask the USER the three questions again with those numbers. Whatever the answers, split the function into "Galadriel out"
  (up to 12463), a struct for colour and land counts, and the pre-Galadriel verdict. Drop the losing arms after the answers.
- **Size** -60 to -100 lines. **Play:** the split is byte-identical; adopting `AMEND` moves play. **Risk:** medium. **Effort:** M.

### DecisionProviders_cpp_1-14. Comments that are out of date or detached from their code (docs, low)
- 777-778 describe naming Boar for Herald's Horn but sit above `FetchLineRankEnabled`. The code is at 1520.
- 1107-1114 ("MAIN 2 under the rule") belong to `Main2CastAllowed` (1147) but run straight into the comment on Kiora's steal (1115).
- 14085-14091: the `MorphProvider` banner and its first line sit above a Boars helper; Morph's function is at 14128.
- 2434-2437 say every archetype hook is exclusive to one deck family "(verified)". Providers now inherit from each other and many hooks are
  shared, so this misleads a reader about what a change to a default affects.
- 2512-2514 explain `MTG_TUTOR_RANKED_DEFAULT` by a tutor width that was deleted on 2026-11-22. The flag has no doc or test; two comments
  (`DecisionProvider.h:658`, `SpellEffects.h:18857`) cite its reasoning. Decide it: an A/B on decks with put-onto-battlefield tutors, or
  delete it and move the reasoning to those two places.
- **Size** ~20 lines moved or removed. **Play:** none. **Risk:** none. **Effort:** S.

### DecisionProviders_cpp_1-15. Fetch target list hashes strings (inefficiency, low)
- **Evidence (READ).** `AllLegalFetchTargets` (2639-2658) walks the library with an `unordered_set<std::string>` and compares subtypes as strings.
  `GenericTutorList` (2464, 2485-2487) already replaced the same pattern with interned-pointer comparison, after profiling showed it at
  5.7% of a d5 game (comment at 2447).
- **Change.** Use the same `std::vector<const std::string*>` test here. **Size** 4 lines. **Play:** byte-identical. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_1-16. Four testing-only discard fans (tests-tooling, low)
- **Evidence (grep).** `MTG_LANDFALL_DISCARD_FAN` (9164) and `MTG_MODERN_AURAS_DISCARD_FAN` (15021) are marked testing or evidence only. Four more
  are later in the file: 27126, 69226, 78694, 83132.
- **Change.** One shared `MTG_DISCARD_FAN`, applied where the ranking is returned, so the next deck does not add a seventh.
- **Size** about -15 lines. **Play:** byte-identical at default. **Risk:** low. **Effort:** S.

## Default-off levers that are not dead (do not delete)

| Lever | Why |
|---|---|
| `MTG_LP_FETCH_USER_RULE`, `MTG_LP_FETCH_MV_AWARE` | open USER question Q20 |
| `MTG_GALADRIEL_SCRY_AMEND` and clauses, `..._ACCEL_HAND`, `..._NONEED` | open USER questions |
| `MTG_LANDFALL_TITAN_MIXED` | "a proposal for the USER" (6881) |
| `MTG_AURA_RATE_MARGINAL` | "the USER decides" (15107) |
| `MTG_SEA_SPRAWL_GREEN_NEED` | "pending the USER" (859, 1453) |
| `MTG_STUFFY_ESCAPE_SCRY_PRUNE` | "the USER decides adoption" (4297). It makes a line unfindable at any budget, so recommend against it; the staged form `..._SCRY_LAST` is on through `heuristic_defaults.env` |
| `MTG_HINATA_PAYOFF_ORCHARD_PREP` | USER asked for it ON; root cause owed |
| `MTG_ANTILIFE_TUTOR_BRANCH` | proof arm; its paired A/B is still owed (`antilifegain-tutor-single-pick-defect.md:4`). Run it, then delete |
| `MTG_CB_BROWBEAT_M2_RESTRICT` | not decided here: its own status note (3493) says it is not an identity, and tests use it |

## Healthy

- Flag reading is consistent: nearly all flags use the cached `EnvOn` form with the default stated beside it.
- The memo keys I checked cover the matching inputs without overlapping bits: Triple 5-13, Sea 5-11, Boars 20-21, base 0-4, 22-27 and 32-63.
- `GenericTutorList`, the unprune mask and `BounceLandCandidates` have already been optimised sensibly.
- Lossy prunes generally name the USER ruling or the measurement behind them.

## Coverage

- **Read closely:** 48-409, 535-870, 1010-2030, 2100-2835, 4366-4396, 4441-4531, 5279-5362, 5405-5455, 6448-6547, 7765-7888, 7890-8310, 8312-8616,
  9737-9779, 14059-14133.
- **Read as code with comments removed:** 7176-7424, 10835-11042, 11596-11940, 13023-13102.
- **Outline, flags, comments and selected lines only:** 409-535, 870-1010, 2834-4366, 4532-5279, 5455-6448, 6547-7176, 7424-7765, 8616-9737, 9779-10835,
  11042-11596, 11940-13023, 13102-14059, 14133-15258. The four largest discard, attack-hold and fetch functions there
  (8776, 10253, 13235, 14888) deserve their own pass, as does `BeginCombatAttach` (5723).
- **Not checked:** run time of any finding; whether any deck holds a pair that finding 10 would prune wrongly.
