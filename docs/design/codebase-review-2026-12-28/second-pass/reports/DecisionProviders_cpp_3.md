# Review: src/ai/DecisionProviders.cpp lines 30518-45776

Read-only. Nothing was built, run or changed. Line numbers are in the snapshot; "DP" = `src/ai/DecisionProviders.cpp`.
Labels: **READ** = read in the code or a doc; **COUNTED** = by a script or grep over the snapshot; **INFERRED** = reasoning, not run.

## Outline

468 top-level definitions in 15,259 lines, of which 3,930 are comment lines and 537 blank (COUNTED). By provider:

| Lines | Provider | Largest parts (lines) |
|---|---|---|
| 30518-31653 | Shades | `ShadesWinTurn` 156, `ShadesDiscardKeepOrder` 105, `ShWBuild` 63 |
| 31655-32498 | Walls | `WallsBuildShedPlan` 280 |
| 32500-32907 | Spirits | `SpiritsShed` 137 |
| 32912-33182 | Modern RW Burn, and shared fetch helpers (32955-33133) used by every deck | |
| 33186-33948 | Gods | `CollectedActionAllowed` 166, `LoamTargetSearchCandidates` 117, dredge rule 113 |
| 34054-35233 | Buyback | `KeepKeys` 193 |
| 35242-36494 | Coin Flip, with the go-off route | `TavernVictimCandidates` 171, `CoinCleanupRanking` 108 |
| 36529-37267 | Black Drain | `BdBuildShedPlan` 143 |
| 35237, 36496, 37269-39159 | Prevent Damage | `CleanupDiscardCandidates` **739**, `TutorCandidates` 276 |
| 39166-39534 | Merfolk, Cipher | shed order 118 |
| 39537-39936 | Jumbo Cactuar | |
| 39938-41364 | `DetectDecisionProvider` **1,403**, `SelectDecisionProvider` | |
| 41382-44349 | Mirrorwing, Critter Lifegain, Angels (interleaved) | discards 386 / 285 / 335, trick targets 163 |
| 44356-44980 | Minotaur | `CleanupDiscardCandidates` **563** |
| 45026-45776 | Dragons, Fluctuator | |

**No function in the range is uncalled** (COUNTED: identifiers of every file-local definition against `src/` and `test/unit/`; the only
name used once is the enum tag `ShWKind`). The dead weight is inside functions, behind flags.
The range names 179 `MTG_*` flags: 137 default on or carry a non-zero value, the rest off.

---

## DecisionProviders_cpp_3-1. Bug: Coin Flip and Buyback ask a hand card for its own type, which is always empty

**Theme:** bug. **Value:** high. **Changes play:** yes. **Effort:** S for the code, plus an A/B and ground truth.

Every library, hand and graveyard `Card` is built from its name alone (`DeckLoader::MakePlaceholder`, `src/deck/DeckLoader.cpp:160`), so
`c.IsLand()` on a hand card is false for every land. `SpellEffects.h:57-72` and `docs/design/placeholder-card-reads.md` state this. The
2026-10-29 audit fixed the sites that existed then. These arrived later (`git log -S` dates the route site to 5321741fb, 2026-12-12). READ:

| Site | Code | Effect in a real game |
|---|---|---|
| DP 35787, `CoinCleanupRanking` | `if (c.IsLand())` | No land gets its rank (860 / 830 / 600 / 100). All fall through to the default 300. The USER's "hitting 3 mana" bucket is not in force: a needed land goes before Krark (400) and Yusri (350), and a surplus land (meant to be 100) is kept over a dead Chance Encounter (250) |
| DP 36183, `coinroute::Inventory` | `if (c.IsLand()) { ++v.land_hand; ...}` | `land_hand` is always 0, so `drop` at 36451 is 0 and `CoinRoutePiecesInPlace` refuses a go-off that needs this turn's land drop |
| DP 36318, `coinroute::LandChoices` | `!c.IsLand()` -> skip | Always empty, so `WinningLand` never tries a land. The whole "land-drop variants" half of the route is dead |
| DP 34378, Buyback `OffersCastNow` | `c.IsLand() && (CardHasSubtype(c, "Forest") \|\| ...)` | `hand_hosts` is always 0. With Birds in hand, Utopia Sprawl is refused even when this turn's land drop would make it mana-neutral, the case the comment at 34360-34366 says must stay. The prune is wider than ruled, at any budget |

Why tests miss it: `test/unit/test_coin_route.cpp:52` fills the hand with `DefCr(name).card`, a full definition card. I found no test naming
the Buyback Birds/Sprawl rule.

**The same pattern outside my range** (COUNTED with the same scan over all of DP; confirm each by hand): 10077 and 10172 (Extra Turns
discard), 67267 (Shrines `ProvenNoWinThrough`, `HasSupertype(Legendary)`), 80770 (Midrange Burn paid Fireblast), 83257 and 83932 (Maze's End),
86209 (Blood Sun discard). In the two discard rankings it means the land rules never apply.

**Change:** use `CleanupDiscardIsLand(c)` (`SpellEffects.h:666`) or `ZoneCard(c)`; at 34378 also pass the definition card to
`CardHasSubtype`. About 12 lines. Then stop the class returning: (a) unit fixtures should build zone cards with `MakePlaceholder`; (b) add
the audit's scan as a script check, failing on a direct characteristic read of a hand / library / graveyard card with no definition fallback.
**Risk:** the settled A/Bs for these rules measured the broken version, so re-measure per deck. The audit also warns that a corrected read can
expose a weak heuristic, so check slower games at d8 b0. Bounced permanents and staged cards may carry real types, which is why it can look
intermittent.

## DecisionProviders_cpp_3-2. Minotaur discard: 12 rejected or superseded arms, about 200 lines

**Theme:** dead-code. **Value:** high. **Changes play:** no. **Effort:** S-M.

The first review lists `MTG_MINOTAUR_DISCARD_*` as a family; this is the item list and the evidence that it is settled. The adopted model is
`MTG_MINOTAUR_EV_DISCARD` (44576, on), which forces `EVHARD`, `DUPES` and `EV2`. All others default off. From
`docs/design/minotaur-discard-policy-proposal.md`: round 1 (Vial, playability) measured worse or null; round 4 (learned values) was stopped by
the USER with no adoption.

| Delete | Where |
|---|---|
| `_REDUCER`: flag, `hand_red_amt` scan, the `eff_mv` branch | 44553-44567, block after `copies_ahead`, second `if` in `eff_mv` |
| `_CSVAL`, `_CSNOP`, `_CSDUP`: flags, `learned_marginal`, the `cs_val` sort branch, the `cs_dup` block, `cs_nop` | 44583-44630, in `threat_ev`, in the `byval` sort |
| `_V2`, `_VIAL`, `_PLAY`, `_PLAY2`: flags, `deficit_bucket`, `kFillV2`, the `v2_vial` choices | 44682-44725, and the keep-ladder tables |
| `_EV`, `_EVHARD`, `_DUPES`, `_EV2` as separate flags: always true once adopted. Drops `kSoft` and the 6-bucket return | 44567-44582, in `threat_ev` |
| The pre-EV `else` in the threat sort (`da` / `db`), if `MTG_MINOTAUR_EV_DISCARD=0` is retired too | threat sort |

Also remove 12 slots and names in `HeuristicArm.h` (96-109 and 1367-1380, keeping `MINOTAUR_EV_DISCARD`). COUNTED: no name appears in
`test/`, `scripts/` or `tools/`. Keep a two-line pointer to the design doc.
**One check first:** `_VIAL` and `_PLAY` were the USER's own doctrine (2026-09-01). The doc shows the USER then replaced the playability sort
with the EV formula, but records only "levers exist, all default OFF" for the Vial half. Name that one to the USER when deleting.
**Risk:** low. After this the function is about 330 lines.

## DecisionProviders_cpp_3-3. Prevent Damage discard: the replaced 2026-09-28 ladder is still a 120-line `else`

**Theme:** dead-code. **Value:** high. **Changes play:** no. **Effort:** S-M (the unit cases).

`MTG_PD_DISCARD_USER` (38761) is on and selects "THE USER'S LADDER (USER doctrine 2026-10-09)". The `else` at 38934-39055 is the older
agent ladder: `land_key_less`, a second copy of the greedy colour cover, `take_drain`, `fill_engine_slot`, the nine-slot `kFill` switch.
**Change:** delete the `else`, the flag, its slot, and what only it uses (`board_vito`, `board_sink`, `hand_sink`, `board_fuel_perm`,
`is_sink`, `is_fuel_perm`, the second `overflow_buckets` list). About 135 lines. `test/unit/test_prevent_damage_discard.cpp:93-99`
has a helper that switches to the old ladder for proposal boards T1-T11, so those cases must be dropped or restated for the shipped ladder.
**Risk:** low; `=0` stops working. This is the USER's own rule replacing an agent's draft, so nothing is pending.
**Next step (refactor, M):** split the remaining 600 lines at its own numbered comments: `PdCensus`, `PdClassifyHand`, `PdTutorReach`,
`PdKeepLadder`, `PdEmitShed`, passing one struct. Today about 20 lambdas share about 30 locals.

## DecisionProviders_cpp_3-4. Off by default and settled: deletable flags in the rest of the range

**Theme:** dead-code. **Value:** high. **Changes play:** no. **Effort:** S each.

| Flag | Where | Evidence that it is settled | Lines |
|---|---|---|---|
| `MTG_SHADES_TUTOR_NEXTTURN_NIRKANA` | 30730-30763 (`ShadesTutorRuleNames`), 30791, reading 2 at 31172 | "kept for comparison"; lost 8 unrecovered games (`analysis-Shades.md:1111`); the USER settled on castable-now (same doc, :163) | 45, + 1 test case (`test_shades_cards.cpp:1422`) |
| `MTG_COIN_GEYSER_SPLIT` | 35856-35908 | A/B: all four digests identical, "no effect" (`analysis-Coin Flip.md:588`) | 65 with comment; the `DrawXCopyOffered` hook goes too if nothing else overrides it |
| `MTG_COIN_GEYSER_FORCE_CAP`, `_FORCE_KEEP` | 35639, 35676 | "Neither is a play candidate" (comment above 35621) | 10 + 2 slots |
| `MTG_PD_QUAKE_NO_UNDERSHOOT` | 37356 and `under` / `floor_x` / `lo` / `hand_ceil` | "REFUTED" (`analysis-Prevent Damage.md:1742`); the hand scan exists only for `lo` | 25 |
| `MTG_PD_LEAF_OWN_LIFE` | 37269 | "Measured neutral; inert" (ledger P14) | 5 + base hook and its reader |
| `MTG_PD_M2_ROOT_ONLY` | 37542 | "Diagnostic arm" (`HeuristicArm.h:308`) | 5 + hook |
| `MTG_BUYBACK_CAPSIZE_TARGETS` | 34588-34601 | "did not yield a compelling full-game saving" (`handoff-buyback-2026-12-12.md`) | 14 |
| `MTG_GODS_WINLESS_REACH5` | 33256-33267 | "did not clear the leaf tail" (`analysis-gods.md:399`). It also reads the top 12 library cards | 12, + a test that skips itself when the flag is off, i.e. always |
| `MTG_GODS_PHENAX_TARGET` | 33715, 33732, 33876 | Replaced by `MTG_GODS_PHENAX_MASS` (`analysis-gods.md:103`) | 3 |
| `MTG_GODS_PHARIKA_NOGOD` | 33718, 33735, 33814 | experimental; -6.2% CPU, +7.3% memory, not adopted (:135) | about 12 |
| `MTG_GODS_LOAM_GREEN_HOLD` | 33195-33211 | 2 later wins, 0 earlier, +12.1% time in 5,000 games | 17; first check `gods-loam-line-green-hold-2026-11-16.md` for open work |
| `MTG_MW_CANTRIP_ORDER` | 43829-43847 | "DEAD under this ruling" (`cast-order-ideal-with-ranges.md:379`), and unreachable: 43843 returns false first while `MTG_MW_ORDERED` is on | 18; the hook has no other override |
| `MTG_MW_GR_LADDER_POSITIVE` | about 43785-43810, 43822 | "provably inert" either way (its own comment) | 25 + a slot |
| `MTG_TUTOR_RANKED_DEFAULT` (local copy) | 37945-37961 | Off, in no test, script or doc; its only effect here is a second slow path | 12 here, plus 2512-2521 |
| `MTG_NO_TRICK_RIDER_FALLBACK` | 41530-41533 | The fallback fixes a missing line; no doc or test names the flag. Its negative name is against the convention | 4 |
| `MTG_PD_BESEECH_DEBUG`, `MTG_SHADES_WINTURN_TRACE` | 38204, 31067 | leftover prints, named nowhere else | 15 |

Total: about 300 lines here plus slots. **Risk:** low; grep manifests before each deletion.

**Do not delete without asking (USER-owned or open):**
`MTG_PD_ALL_M2` (37537, 37550: the USER's own rule, waiting on the end-of-main-2 pain sweep, Q13 of `cast-order-review-2026-10-14.md`);
`MTG_PD_WISH_LAND_CAST` (38096, amendment draft); `MTG_PD_WISH_VITO_OVER_DINA` (38053, "USER call");
`MTG_PD_QUAKE_TWO_TURN` (37401) and `MTG_PD_PYRO_MAX_SAFE` (37472), both USER requests for which I found no recorded verdict;
`MTG_CRITTER_HELIOD_FIRST` (41876, "the USER's call"); `MTG_ANGELS_GIADA_FIRST` / `_SEARCH` (42948, 43063: the doc prefers SEARCH, so FIRST can
go when the USER rules); `MTG_MERFOLK_SINK_SPELL` / `_TIDE_KICK` (switches back from USER rulings);
`MTG_SHADES_TUTOR_WINTURN` (see item 5).

## DecisionProviders_cpp_3-5. Shades win-turn projection: about 280 lines behind an off flag; ask the USER once

**Theme:** dead-code. **Value:** medium. **Changes play:** no. **Effort:** S.

`ShWClassify`, `ShWBuild`, `ShadesWinTurn` and `ShadesTutorWinTurnNames` (30813-31115) run only under `MTG_SHADES_TUTOR_WINTURN=1` (30788). It is
a second small game simulator (land drops, rituals, doublers, Liliana, extort) that must track the engine but has no lockstep check. It measured
close to the shipped reading at 9-11% less CPU, with one unrecovered slower game. `analysis-Shades.md:163` records the USER's settlement as
castable-now, with win-turn "available behind" the flag, so it is not an agent's to remove.
**Question for the USER:** keep it as an option, or delete it? Recommended: delete; git keeps it.

## DecisionProviders_cpp_3-6. One shared shed builder for the discard policies

**Theme:** refactor. **Value:** medium. **Changes play:** no, if done exactly. **Effort:** M (S to add, then a deck at a time).

COUNTED over the file: the lambda `auto put = [&](int i)` with its own `listed` vector is written out 20 times, the
`if (ShedStats::Enabled())` tail 12 times, and `def_of` 51 times. In my range:

| What | Copies |
|---|---|
| `put` + `listed` + `shed` | 39061, 42620, 43552, 44166, 44952 |
| `ShedStats` tail | 39147-39158, 42650-42661, 43579-43590 |
| Removal pass, "surplus lands reversed", "ladder backwards" | 42628 on = 43560 on |
| Greedy colour cover over lands | 38895 on, 38952 on (the second goes with item 3), 32064-32077 (Walls), 32736-32754 (Spirits) |

A shared tail already exists at DP 5004-5016 and these sites do not use it. **Change:** a `ShedList` (`put`, `put_unkept`, `finish`) beside that
helper, then convert when a deck is next touched. About 25 lines saved per deck. **Risk:** the variants differ in bounds checks and in whether
`put` tests `keep`; compare shed orders before and after.

## DecisionProviders_cpp_3-7. Fluctuator: two copies of the colour-and-count land check

**Theme:** refactor. **Value:** medium. **Changes play:** no. **Effort:** S.

`FluctuatorRouteReachableWith` (45451-45490) and `FluctuatorCanPayNow` (45504-45533) are the same function apart from two things: the second
skips tapped permanents, and the first accepts one extra land. Pairs: 45460-45468 = 45515-45523, 45483-45489 = 45526-45532. The "a Stinger is in
the graveyard, and Unearth in hand is payable" scan is also written twice (45406-45418, 45591-45604).
**Change:** one function with `untapped_only` and `extra_land`, one `StingerInYard` helper; colours as a 5-bit mask instead of ten bools.
About 45 lines go. **Limitation worth a comment:** neither counts pips ({W}{W} passes with one white source) nor non-land mana, so "executable
route" is optimistic for a double pip.

## DecisionProviders_cpp_3-8. Gods: one rules object instead of duplicated flag lists and numbered modes

**Theme:** refactor / dead-code. **Value:** medium. **Changes play:** no. **Effort:** S-M.

- `RestrictsCollectedActions` (33713-33723) and `CollectedActionAllowed` (33730-33743) each declare the same ten flags with the same defaults:
  a 10-line identical block. A default changed in one place only would silently disable the filter or add cost. Put them in one
  `static const GodsRules& Rules()`.
- `GodsDredgeCandidatesForRule` (33282-33394) implements rules 0-7. The default is 4 (33190); `analysis-gods.md:83` rejects 2 and :409 shows 5
  worse. Keeping 0 (the unpruned menu) and 4 cuts it from 113 lines to about 45. `test_gods_dredge.cpp:81` reads the variable and needs editing.
- `LoamTargetSearchCandidates` (33514-33630) ships mode 9 (33524). Modes 1-8 are earlier trials. Removing them drops the `mode == 2`, `mode == 7`
  and threshold branches, about 15 lines. `mana-clean-pass-checkpoint.md:465` notes mode 7 already disagrees with the key hook, which is one more
  reason to drop it.
- `EnumerationContextKey` (33638-33676) must repeat every input that function reads. Its Magus and graveyard-land scans are hand-copied from
  33540-33549 and 33602-33618. Share the helpers so a new input cannot be added on one side only.

## DecisionProviders_cpp_3-9. Prevent Damage: the engine roles are defined five times, and one Wish scans the board up to five times

**Theme:** refactor / inefficiency. **Value:** medium. **Changes play:** no. **Effort:** M.

Roles (gain / drain / amp / fuel), from `CardParams`: `PdEngineRole` (37697); the `engine` lambda in `EtbDestroyTargetPick` (37630);
`is_gain` .. `is_fuel_perm` in the discard (38476-38494); inline in `ManaSinkActivationCounts` and `FodderSacUseful`; inline in
`PdRankEngineTutor::note`. A new engine card needs all of them changed. **Change:** one `PdRoles(const CardParams&)` bit mask.
Scans: `PreventDamageProvider::TutorCandidates` walks board + hand in `PdRankEngineTutor::note`, again in `PdTamanoaMana` (called there and again
in the trim), again in the trim's `see`, and again under `WISH_LAND_CAST`. The comment at about 37947 says this list is rebuilt on every greedy
tutor resolution in rollouts and was a profiled cost. One census struct built once would serve all. INFERRED: a modest gain on this deck only.

## DecisionProviders_cpp_3-10. Shades copies the whole GameState to read one number

**Theme:** inefficiency. **Value:** medium. **Changes play:** no. **Effort:** S-M.

COUNTED: 8 full `GameState x = s;` copies in the range. Three are combat or route trials that need one (36383, 36388, 43623) and one is a payment
trial (45255). The other four are Shades: 30638 (tap one Swamp, take the difference of two pools), 30717, 30895 and 31154 (untap our board).
A live tutor resolution with Exsanguinate present takes up to four copies: `ShadesThisTurnUpper` -> `ShadesSwampTapYield`, then
`ShadesNextTurnMana` -> its own copy plus another `ShadesSwampTapYield`, then the Nirkana test. Each copies both libraries and every permanent.
**Change:** compute the yield once per resolution and pass it down. Use the direct count already written at 30645-30652 if a debug comparison
shows it always equals the measured value; otherwise reuse one scratch state. **Risk:** the yield must stay exact, because the lethal test
depends on it. I did not measure its share of a Shades game; take a profile first.

## DecisionProviders_cpp_3-11. Card-name comparisons on hot paths: use the interned form

**Theme:** inefficiency / style. **Value:** low-medium. **Changes play:** no. **Effort:** S.

COUNTED in the range: 182 comparisons with a string literal. Three styles are in use: `BB_NAME("...")` (Buyback), `static const InternedName`
(Fluctuator 45363), and raw strings (the rest). The worst: `CoinCleanupRanking`'s `is(i, "...")` (`m_name.str() == nm`, up to 13 compares per hand
card plus `first_of` rescans, on every simulated cleanup); Mirrorwing's `copies_of` (10 passes over the hand, 44239-44276); Gods' Loam ranking
(33581-33588). **Change:** move `BB_NAME` to a shared header under a neutral name and convert these three. INFERRED: small, since hands are short;
the gain is one convention.

## DecisionProviders_cpp_3-12. Discard ties that still end on hand order

**Theme:** bug (against the "no ties" ruling). **Value:** medium. **Changes play:** yes. **Effort:** M, per deck.

The first review covers cast order. The same USER rule (2026-12-26) names discard orders. READ:

- Coin Flip: Muddle and Recruiter both 450; an unlisted card gets 300, equal to Fiery Gambit without a target; sorted by
  `stable_sort` on rank alone (35809), so hand order decides.
- Walls: `threats` sorts by castable and value only (32043). A Zenith's value is another card's minus 1 and can equal a third's.
- Prevent Damage: `value_rank` returns 2 for every other C_OTHER / C_NEG card, then hand index (`value_less`, 38719).
- Mirrorwing: `spare_bodies` and unkept mana inside a tier follow hand order (44192, 44230).

Angels, Critter and Buyback also end on the index, but there equal keys are mostly copies of one card or functional twins (Soul Warden / Soul's
Attendant). **Change:** list the tied distinct cards per deck, propose a full order to the USER, end every comparator on name before index.
**Risk:** small play changes; the order is the USER's.

## DecisionProviders_cpp_3-13. `[static_cast<std::size_t>(i)]` 471 times

**Theme:** style. **Value:** low. **Changes play:** no. **Effort:** S.

COUNTED: 471 `static_cast<std::size_t>` in the range. It is what makes the Prevent Damage, Walls, Spirits and Minotaur discards hard to read.
Angels and Critter use a one-line `at(i)` lambda and read far better. Make `at` one inline function and use it when a function is next edited.
Do not sweep the file: that would conflict with every branch.

## DecisionProviders_cpp_3-14. Comments that no longer match the code

**Theme:** docs. **Value:** low. **Changes play:** no. **Effort:** S.

- 30583-30607: the first screen of the Shades tutor rule describes the retired next-turn reading; the live one starts 170 lines later. Goes with item 4.
- 42232-42234: the banner "AngelsProvider::CleanupDiscardCandidates" sits above `ManaSourceRank`, inserted between it and its comment.
- 43836: "DEFAULT OFF -- adoption is the USER's call" on the Mirrorwing cantrip order, five lines above "SUPERSEDED ... USER review 2026-08-18".
- `MTG_BUYBACK_CAPSIZE_PRUNE` is read twice, cached at 34346 and uncached at 34592. The second read goes with item 4.
- `MTG_COIN_ROUTE`, `MTG_COIN_SMART_DISCARD` (35817 and 35825) and most Gods flags have no per-job slot, so they cannot be A/B'd in one pooled
  batch. Add slots only when needed.

---

## Healthy, or left alone

- No uncalled function; no `std::function`; no `dynamic_cast`; only 3 ordered containers.
- The per-deck policies carry the USER's wording beside the code, which is what made it possible to tell settled levers from open ones. Keep that.
- The Angels / Critter pair already shares `MarkDuplicateLegendsInHand`, `BucketShedIsRemoval` and `LifegainBucketsValue`. Their ladders differ by
  design; do not merge them.
- `coinroute::WinningLandMemo` uses complete state equality, not a hash, so it is sound.
- Known gap, already in the deck's ledger (P5): Prevent Damage drops Earthquake X >= our life using life at enumeration, so a line that gains life
  first is not offered at any budget (37338-37342). It belongs with the completeness rule; no new evidence here.
- `DetectDecisionProvider` (1,403 lines, 542 of them code): 102 signals, each used. The first review's item 1 is the right fix, so I add nothing.

## Suggested order

Items 2, 3 and 4 in one byte-identical batch (about 650 lines with slots), then 7 and 8. Item 1 on its own, one deck at a time, since it moves play.

## Coverage

- **Read closely:** Shades tutor rules and projection; Prevent Damage X and count menus, engine ranking, tutor list, cast order and the whole
  discard; Angels and Critter discards; Minotaur discard; Coin Flip draw menu, discard, copy split and route entry points; Gods dredge / Loam / key
  hooks; Fluctuator reachability helpers.
- **Read without comments, or in part:** Mirrorwing trick targets and first 320 lines of its discard; Walls shed plan (most); Spirits shed (first
  half); Buyback flags, Sprawl rule and discard wrappers; detection chain (declarations, first signals, all returns).
- **Outline, flag and pattern scans only:** Shades land / Liliana / discard rules; Walls Zenith rules; Spirits cast order; shared fetch helpers;
  Buyback `KeepKeys`, land rules and cantrip plans; Coin Flip Tavern victims and `NextLink`; Black Drain; Merfolk; Cipher; Jumbo; Critter and Angels
  cast orders; Mirrorwing cast order; Dragons; most of Fluctuator's dig rules.
- The scans (callers, flags, 7-line duplicate blocks, zone-card reads) covered the whole range. Line numbers marked "about", and line totals, are
  estimates from reading, not from a trial edit.
