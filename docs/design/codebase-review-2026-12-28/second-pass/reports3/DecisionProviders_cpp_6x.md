# DecisionProviders.cpp 76295-91553, second look, first half (to line 82250)

Read-only review of the snapshot; nothing built or run. READ = read in code or docs. COUNTED = counted by script or grep. INFERRED = my reasoning, not tested.
Line numbers are in `src/ai/DecisionProviders.cpp` unless another file is named. My half covers what the first reviewer skimmed or only outlined before :82250:
Melira Pod, Colossus Hammer, Clerics, Martyr, the first part of Niv-Mizzet, the Lifegain Heliod and Midrange discards, 1 Drop Burn, and most of Shadowborn.
My colleague (6y) has the rest.

| # | Finding | Kind | Changes play? | Effort |
|---|---|---|---|---|
| 1 | Melira Pod: Reveillark never returns two copies of the same card | bug | yes | S + A/B |
| 2 | 1 Drop Burn: the Vexing Devil rule switches off when Needle Drop is in the plan | bug, small | yes | S + A/B |
| 3 | Two lifegain discard functions share about 160 lines | refactor | no | M |
| 4 | Settled switches: 2 that nothing names, about 20 more to retire | dead code | no | S per deck |
| 5 | Provisional defaults that still wait for the USER | question | depends | S |
| 6 | Midrange Burn discard states each card's numbers twice, by name | refactor | no | S-M |
| 7 | Niv-Mizzet: two looked-at lands both count as "usable now" | bug, small | yes | S + A/B |
| 8 | Martyr: Ranger of Eos fills its second slot in library order | bug, small | rarely | S |
| 9 | Shadowborn's Demon timing function: split it, and drop a detour | refactor | no | S |
| 10 | One rule, several copies (small list) | refactor | no | S |
| 11 | Comments that are wrong or above the wrong function | docs | no | S |

---

## DecisionProviders_cpp_6x-1. Reveillark never returns two copies of the same card

**Theme:** bug. **Value:** high for Melira Pod. **Changes play:** yes, Melira Pod only. **Risk:** low. **Effort:** S plus an A/B.

- **Card (READ).** "Return up to two target creature cards with power 2 or less from your graveyard." `cards.json`: `ltb_return_creatures` 2.
- **Code (READ).** `MeliraPodProvider::ReviveCandidates` skips a name it has already seen (:76456, `seen.insert(...)`). The consumer returns **one card per listed name**
  (`src/core/SpellEffects.h`, `PerformReturnFromGraveyardToBattlefield`, the loop after `int done = 0;`). The base version (:3161) lists every copy, so it does not have this fault.
- **Result.** With only two Murderous Redcaps eligible in the graveyard, one comes back and the second return is lost.
  With two Redcaps and a mana creature, the mana creature takes the second Redcap's place, although the ranking gives Redcap +60.
- **How reachable (READ).** The list plays 2 Redcap, 3 Melira, 4 Carrion Feeder, 4 Ignoble Hierarch and 2 Birds, all with power 2 or less, and 1 Reveillark.
- **Also affected:** `LtbEvokeEval` (`TurnSolver.cpp`, near 21458) prices the evoke from the same list, so it undervalues it in these states.
- **Change.** List copies, not names, but apply the "missing piece" bonuses only to the first copy: +100 for an enabler and +80 for an outlet should not go to a second Melira
  (legend rule) or a second Feeder. Redcap's +60 should stay for both. In `LtbEvokeEval`, mark graveyard cards as used; its value is already right when both copies are the same card.
- **Size** about 10 lines. **Test:** two Redcaps in the graveyard, Reveillark leaves, expect both back. I found no unit test for this ranking.

## DecisionProviders_cpp_6x-2. The Vexing Devil rule switches off when Needle Drop is in the plan

**Theme:** bug. **Value:** medium. **Changes play:** yes, 1 Drop Burn. **Risk:** low. **Effort:** S plus an A/B.

- **Rule (READ).** `OneDropBurnProvider::ArrangeCastOrder` (:81098-81126) casts Devil before a new haste creature when Devil is the only thing that can turn on Skewer's spectacle.
  Otherwise the opponent sees the attack coming, declines the 4 damage, and Skewer is not cheap. The USER approved this change of creature order (`handoff-mana-chain-to-claude-2026-11-17.md:767`).
- **Gap (READ).** Any other cast with `direct_damage > 0` cancels the rule (:81117). Needle Drop gets `direct_damage` 1 through the general path (`TurnSolver.cpp:55087`),
  so it cancels it too. But Needle Drop cannot be the first damage: it needs a target already dealt damage this turn, and it is ranked after Devil.
- **Second gap (READ).** The rule asks for Skewer. A plan of haste creature, Devil and Needle Drop depends on Devil's damage in the same way and is not covered.
- **Evidence it occurs.** The same hand-off (line 778) records 7 leftover misses per 5,000 games, "all a separate Needle Drop/Skewer order". INFERRED: this may explain some of them; I did not replay any.
  `MTG_PO_DAMAGE_ORDER`, which could repair such orders later, is off by default (`TurnSolver.cpp:15362`).
- **Change.** Do not count a `target_dealt_damage_this_turn` cast as other damage, and let such a cast trigger the rule as Skewer does. About 4 lines.
  It extends an order the USER approved, so report it to the USER with the A/B. I found no unit test for this function.

## DecisionProviders_cpp_6x-3. Two lifegain discard functions share about 160 lines

**Theme:** refactor. **Value:** medium. **Changes play:** no, if done exactly. **Risk:** medium (the USER's rules live here). **Effort:** M.

- **COUNTED.** `CritterLifegainProvider::CleanupDiscardCandidates` (:43305-43589) and `LifegainHeliodComboProvider::CleanupDiscardCandidates` (:80321-80624).
  With comments, spaces and very short lines removed, 163 of the first's 193 lines appear in the second, in the same order. The longest shared runs:

| Critter Lifegain | Heliod Combo | What it is |
|---|---|---|
| 43396-43485 | 80431-80509 | land, watcher and payoff picks; the distance model |
| 43498-43514 | 80535-80551 | fill order: copies, 4+ drops, value |
| 43543-43579 | 80586-80622 | writing the shed order |

- **Why it matters.** A fix to one (the distance model, the staged-card rule) must be made twice. The generic shed-builder proposal does not cover this pair, whose whole ladder is shared.
- **Change.** One static `LifegainShed` with the shared state and helpers (`pick_land`, `top_up_lands`, `top_up_watchers`, `top_up_payoffs`, `ev_of`, `sort_fill`, `emit`).
  Each deck keeps its value table, its ladder sequence and its fourth-land test. Heliod adds only `take_combo`.
- **While there:** `lifegain_each_own_creature_counters` in Heliod's `is_payoff` and `payoff_rank` (:80336, :80402) is inherited from Critter's Archangel; `fill_value` does not know it. Drop it or handle it in both.
- **Size** about 150 lines fewer. **Check:** the shed order must match on every hand of a discard trace for both decks.

## DecisionProviders_cpp_6x-4. Settled switches in this stretch

**Theme:** dead-code. **Value:** medium. **Changes play:** no at the defaults. **Effort:** S per deck, each with its `HeuristicArm.h` lines.

COUNTED: 94 different switches are read with `EnvOn` between :76295 and :83139. Those already listed in the first report (Heliod order, Martyr split, Niv order, fireblast and lavamancer folds) are left out here.

**Delete first: no test, script or document names them**

- `MTG_MARTYR_PRUNE_KAMI` and `MTG_MARTYR_PRUNE_FARM` (:77807-77822). Added so that the USER could "pick a variant". The USER's ruling of 2026-11-11 became `MTG_MARTYR_PRUNE_FARM_AT30`,
  which replaced the choice. The umbrella `MTG_MARTYR_PRUNE_SACS` stays. About 16 lines and 2 slots.

**Settled by a USER ruling or an adoption; the off side can go, with its test arms**

| Switch (all ON) | Where | Why it is settled |
|---|---|---|
| `MTG_NIV_CANTRIP_AMEND`, with the constant `kNivCantripAmendDefault` | :79024-79033, read in `NivOrderTier` and `NivKeepLook` | `analysis-NivMizzetCombo.md:105-109`: part of the USER-adopted package, "so it stays ON" |
| `MTG_COLOSSUS_TUTOR_HAMMER`, `_LIZARD_FIRST`, `_LIZARD_EQUIP_COUNT` | :78342-78375 | USER rulings of 2026-10-18, quoted beside each |
| `MTG_COLOSSUS_AID_LETHAL`, `MTG_COLOSSUS_NO_PATH` | :78069, :78188 | same day, quoted |
| `MTG_MARTYR_JITTE_GAIN`, `_GAIN_GATE`, `MTG_MARTYR_TUTOR_PRUNE` | :77479, :77594, :77622 | USER rulings of 2026-11-11 |
| `MTG_ONEDROPBURN_ORDER`, `_DEVIL_SPECTACLE_ORDER` | :81036, :81105 | approved 2026-11-18 and 2026-12-08. The first removes the most: the whole onboarding order and about ten guards |
| `MTG_SB_RITUAL_AFTER_STONE`, `MTG_SB_RITUAL_PAYOFF` | :81624, :81542 | USER rulings, measured |
| `MTG_POD_PUT_NARROW`, `MTG_POD_FODDER_GATE` | :76348, :76402 | USER rulings of 2026-09-05; no per-job slot |
| `MTG_MIDRANGE_INC_ORDER`, `_SPECTACLE_ORDER`, `_LEGEND_KEEP`, `_SELF_BURN_PRUNE`, `_PASSIVE_BURN_PRUNE` | :81295, :81300 and :81317, :81329, :80652, :80663 | default ON, no per-job slot, no test names them. Three have no mention in `docs/` either, so check their commits first |

- `MTG_SB_CAST_ORDER` and `MTG_SB_MAIN1_RULE` are USER rules too, but three test files arm their off sides. Do these two last.
- `MTG_NIV_PONDER_SINGLE` (off) is documented as "the agent's narrower prune, not the USER's" (:79254), and the adopted keep-or-shuffle pair replaced it. The comment "pending its A/B" (:79016) is out of date.
  The same switch for Worldfire measured worse (`analysis-Worldfire.md:344`). Candidate to delete; `test_cantrips.cpp:2477, 2601` arm it.
- **Keep:** `MTG_COLOSSUS_TUTOR_OTHERS` (a measured departure from the USER's first "never") and `MTG_MARTYR_TUTOR_FARM` with `_DRY` (an open USER decision, `analysis-Martyr Lifegain.md:324`).

**Size** about 200 lines including comments, before tests (estimate).

## DecisionProviders_cpp_6x-5. Provisional defaults that still wait for the USER

**Theme:** docs. **Value:** medium. **Effort:** S to ask.

These are live now, belong to the USER by the project's own rules, and their code or documents still say provisional. I could not check whether the USER answered in a conversation.

| Item | Where | What to ask |
|---|---|---|
| Clerics cast order | :77400-77451 | Only "watchers first" is defined. Everything else uses the generic order, and two watchers tie. The rule of 2026-12-26 asks for a full order with no ties. Draft one, with Heliod's slot named |
| Clerics second main: Prophet, Well, Westvale | :77279, :77318, :77324 | Confirm that each may open the second main |
| Speaker's second main (Colossus, Martyr, Clerics) | :77199 | Confirm, once for all three decks |
| Shadowborn discard buckets | :82779 | "Pending the USER's adoption" since 2026-11-03. Its evidence run was 6 of 6 |
| Colossus discard buckets (off) | :78488-78701, about 210 lines | Approve, amend or drop. If dropped, the block and its tests go |

Send them as one short list. After each answer, remove the word "provisional" and, where the answer is yes, the switch.

## DecisionProviders_cpp_6x-6. Midrange Burn's discard states each card's numbers twice, by name

**Theme:** refactor. **Value:** medium. **Changes play:** no. **Risk:** low. **Effort:** S-M.

- **Evidence (READ).** `MidrangeBurnProvider::CleanupDiscardShedOrder` (:80791-80990, 200 lines) goes through the hand twice with two `if name ==` chains. The first builds mana and damage
  for the Incinerator estimate (:80838-80849), the second builds tier, damage and cost (:80879-80897). COUNTED: 46 comparisons with a quoted card name between :76295 and :83139; most are here and in 1 Drop Burn's order.
- **The two chains differ.** Rift Bolt costs 3 in one and 1 in the other. Fireblast is counted when the board plus one land drop has two Mountains in one, and when board plus hand has two in the other.
  Both can be justified (next turn against later), but nothing says so, and a reader cannot tell design from slip.
- **Change.** One table row per card: name, tier, cost, damage, cost for next turn. Compute the conditional rows once. Write down why Rift Bolt and Fireblast differ. Compare interned names and drop the `.str()` copies.
- **Split** into three: classify, estimate the Incinerator, build the keep list.
- **Size** about 40 lines fewer.

## DecisionProviders_cpp_6x-7. Niv-Mizzet: two looked-at lands both count as "usable now"

**Theme:** bug. **Value:** low. **Changes play:** yes. **Effort:** S plus an A/B.

- **Evidence (READ).** `NivValueLook` (:79054-79077) re-counts the hand after each pick to value the next card, but asks *when* a card is usable from the starting census (`base`, :79072).
  With the land drop open and no land in hand, every land in the look gets turn 0.
- **Effect (INFERRED).** Ponder shows two Islands and a Tandem Lookout castable next turn. Both Islands land in tier 1 and the Lookout in tier 2, so the second Island is drawn before the Lookout, although it can only be dropped next turn.
- **The file's own reading differs.** The Brainstorm rule's comment, at :79278, counts "a second land with this turn's drop spoken for" as not usable this turn.
- **Change.** Pass the running land count to `NivTurnsUntilUsable`, for lands only. About 3 lines. **Before changing:** confirm with the USER that the wording also applies to Ponder's order, since the order rules are theirs.

## DecisionProviders_cpp_6x-8. Ranger of Eos fills its second slot in library order

**Theme:** bug. **Value:** low. **Changes play:** rarely. **Effort:** S.

- **Evidence (READ).** `MartyrLifegainProvider::TutorHandPutList` (:77743-77768) takes the admitted names, then their second copies, then "the remaining legal cards in library order".
  Which card is fetched last therefore depends on the shuffle: two identical boards can fetch Mother of Runes or Thraben Inspector.
- **Why it matters.** The rest of the engine avoids this on purpose (see the note on shuffle-independent ranking above `PerformReturnFromGraveyardToBattlefield`), and the USER wants no order that depends on draw order.
  It applies only when too few of Serra, Martyr and Speaker are left.
- **Change.** Rank the filler cards. Draft an order for the USER: Thraben Inspector (draws), Curious Farm Animals, Mother of Runes, Kami of False Hope. About 6 lines and one test.

## DecisionProviders_cpp_6x-9. Shadowborn's Demon timing function

**Theme:** refactor. **Value:** low. **Changes play:** no. **Effort:** S.

- **`SacNamedTimingFilter`** (:81920-82050, 131 lines) mixes three jobs: is this an attack turn, does Jetmir raise this turn's attack, and which list goes to which main. Extract the middle (:81982-82024) as `JetmirRaisesAttack(state, controller, jet, &bodies_short)`.
- **Detour.** Lines :81984-81995 find the Apostle's name through a lambda, then look the card up again by string to read `sac_named_count`. The first loop (:81925-81929) already had that definition.
  The lambda's fallback, `s.battlefield.front()`, can never run, because an attack turn requires an Apostle on the battlefield. Keep the definition from the first loop; about 10 lines go.
- **`Main1PlanAdmitted`** receives its facts through a thread-local that `Main1PlanFoldLive` fills (:81717-81731). I checked its only caller (`TurnSolver.cpp:129071-129081`): the two calls are adjacent and the pointer guard is sound. Leave it.

## DecisionProviders_cpp_6x-10. One rule, several copies

**Theme:** refactor. **Value:** low. **Changes play:** no. **Effort:** S. All READ.

- **"Is this the kill Equipment?"** `equip_power_bonus >= 10` is written out at :78224, :78286, :78401 and :78432, while `IsKillEquipment` (:78494) exists below them. Move it up and use it.
- **Speaker's life gate.** `StartingLife() + tap_token_min_life_above_start` at :77518, :77558 and :77921. `MartyrLifeThresholdOf` already returns it.
- **No-land fold.** `StorageLandsProvider::NoLandPlanDominated` (:81609) and `ShadowbornProvider::NoLandPlanDominated` (:82052) run the same loop. Only the first skips staged cards and excludes bounce lands.
  Shadowborn has neither today. One shared helper with the stricter test.
- **Reveal-outlet clause.** `SbMain1JetmirCanFollow` (:81483) and `Main1PlanFoldLive` (:81753) each count Apostles, granters, attackers and Jetmir on the board. One `SbBoard` struct would serve both, and `SbJetmirArrivedThisTurn`.
- **Sacrifice classes.** `SbVictimRank` uses class numbers times 4, and callers pass `5 * 4` (:81886) and `2 * 4` (:82131, :82152). Name them: `kSbClsApostle`, `kSbClsDemon`.
- **Storage Lands in the wrong place.** Three of its hooks (:81548-81623) sit between two Shadowborn functions; the rest of that deck is at :23280 and :89344. Move them.

## DecisionProviders_cpp_6x-11. Comments to correct or move

**Theme:** docs. **Value:** low. **Effort:** S. No code changes. All READ.

| Line | Problem |
|---|---|
| 81032 | "40 Fireblast: LAST". Rank 28 has been the default since 2026-11-19 (`MTG_ONEDROPBURN_FIREBLAST_EARLY`), before Needle Drop and Skewer. This block is the record of the USER's order, so correct it first |
| 81003 | The Chandra's Incinerator rule sits above the 1 Drop Burn order. It belongs to `MidrangeBurnProvider::CastOrderRank` (:81293) |
| 77307-77317 | One block describes Westvale Abbey and then Well of Lost Dreams, above the Well function. Split it |
| 78707, 79026 | Call the cantrip amendment "the open item" and "the one-line switch"; it was settled on 2026-10-23 |
| 77654, 77667 | "One of the three" roles; the function returns a fourth, Curious Farm Animals |
| 81425, 81431 | "See the default note at the read": there is no such note |
| 76293 | Pod's Ranger of Eos: the comment puts spare outlets before "the rest"; the code adds them after everything (:76317-76337). No effect on this list, which has no third kind of one-drop |
| 77891 | A bracketed correction in the middle of a sentence says that the line called unfindable is now reachable. Rewrite as one current statement |

---

## Checked and healthy

- **Melira Pod discard** (:76572-77155). It is 584 lines, but its steps follow the written policy one by one, and I found no card that escapes the final order. The split proposed in the first report fits.
- **Post-combat windows** for Speaker, Prophet and Westvale. Each tests the same facts as the enumerator, admits only what the comment says, and leaves the pass available.
- **Combat-draw counter** used by the Clerics Well rule is part of the state key (`GameState.h:1810`).
- **Colossus Hammer** order, tutor rule and Sigarda's Aid choice. Distinct ranks for the whole list, and the expensive attack projection runs only in the conflict case the USER described.
- **Storage Lands' three folds.** The arguments are complete, and I found no gap in them.
- **Shadowborn's victim choice and fallback plan.** The one approximate case, a plan with a land drop or an activation, is refused and explained.
- I found no string building or allocation in this stretch that looks worth a change for speed alone. The hooks that run most often are small scans.

## Coverage

By line count the unread stretches split near :82250, where my colleague starts.

- **Read closely:** :76295-77155 (Pod); :77156-77460 (Speaker, Clerics); :77460-78015 (Martyr); :78017-78701 (Colossus); :78703-79125 (Niv classification and look values); :80296-80624 (Heliod discard);
  :80626-80650; :80757-81345 (Midrange discard and order, 1 Drop Burn); :81360-82250 (Shadowborn order, main-1 rule, sacrifice rules).
- **Also seen, not my half:** :79138-79290 (Niv order, for item 7) and :82250-83139 (Shadowborn mana, tutor, discard). My colleague reports on the latter.
- **Left to the first report:** :79290-80295 and :80651-80756, which it read closely.
- **Not done:** no replay of any game, no `git log`. Switch status comes from comments, `docs/design` and tests. Line totals for deletions are estimates.
