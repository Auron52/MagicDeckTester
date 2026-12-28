# TurnSolver.cpp 14538-29075, second pass, first half of the unread stretches (15345-23421)

Line numbers are the snapshot's `src/ai/TurnSolver.cpp` unless a file is named.
READ = seen in the code. COUNTED = from a grep or script. INFERRED = reasoning. Nothing was built or run, so no bug below has a
reproduced game.

**What this half holds:** the payable-order entry points, the attack-damage projection, `EvalCard`, and the subset gates.

**Main message.** The code is careful and well argued. Its weak point is the attack projection: it has grown one term per lost game, so
some terms were added in one place and not in the place beside it (items 1, 2 and 4). Its 15 settled `MTG_ATTACK_*` switches can go (item 5).
The projection decides `wins` in `Solve` (76282), which no rollout checks (74849-74857), so an over-credit there is a wrong decision at depth 0
and in every playout.

---

## TurnSolver_cpp_2x-1. The attack projection's cache ignores a life-gain sacrifice, and can return another subset's answer (bug, high)
- **Evidence (READ).** `ProjectPlanWalk` prices a selected `SacCreatureOutlet` (Brindle Boar, Martyr of Sands): the body leaves and
  the life gain feeds the counter watchers (19620-19652). But `BuildAttackTapCtx` sets walk flags only for hand casts and for the
  `TapLifegain` / `SacLifePerCreature` abilities (19968-19990). A `SacCreatureOutlet` candidate always has `cand_walk` = 0.
- **Two effects.**
  1. The cache key takes a non-cast member only if its `cand_walk` is not 0 (20162-20167). So {lifegain cast, Martyr sacrifice} and
     {lifegain cast} share one key in `memo2`. Whichever is scored first decides the attack for both.
  2. A subset whose only life gain is the sacrifice never starts the walk, so the gain is not projected at all.
- **Who can hit it.** The board needs a life-gain watcher, or a team-wide one on offer (19925-19947). Martyr of Sands is in the Martyr
  Lifegain and Lifegain Heliod Combo lists; Brindle Boar in Accomplished Alchemist (COUNTED in the worktree's `decks/`).
- **Change.** In the `else if` at 19984, also flag a `SacCreatureOutlet` whose card has `sac_outlet_lifegain > 0` and
  `sac_outlet_self_only`. That fixes both effects. Add a case to `test/unit/test_attack_projection.cpp` that scores both subsets
  through one `AttackTapCtx`, in both orders.
- **Size** ~6 lines plus a test. **May move play** (depth 0 and playouts; plan flags in the search). **Risk** low. **Effort** S.

## TurnSolver_cpp_2x-2. An attacker sacrificed to a non-mana outlet still attacks in the projection (bug, medium)
- **Evidence (READ).** Bodies eaten for MANA are removed before the attack is read, since a Goblins game read 19 and dealt 12 (19904-19920, 20045-20080).
  The flag is set only for `Kind::SacForMana` (19910). A `SacCreatureOutlet` (damage, token, draw or life payload) gets neither
  `cand_sac` nor a `cand_bit`; the walk in item 1 removes only self-sacrificing life outlets, and only when it runs.
  I found no other correction: `projected_atk` is assembled at 76213-76239 and 107219, and no line from 74300 to 76400 names `SacCreatureOutlet`.
- **Effect (INFERRED).** A pre-combat plan that sacrifices an untapped attacker for 2 damage is credited with the 2 damage and that
  creature's attack, and may read as lethal. Goblins defers such outlets past combat (`DeferSacOutletPreCombat`); other decks may not.
- **Change.** Give the action's fixed victim (`sac_victim_id`, or the source for a self-only outlet) an attack bit through
  `set_bit`, as Path to Exile's own target already does (19886-19903). First count how often an autonomous pre-combat plan does this.
- **Size** ~15 lines. **May move play.** **Risk** low: it only lowers a credit. **Effort** S-M.

## TurnSolver_cpp_2x-3. An uncast lifegain enabler in hand turns Fiery Justice's gift into 10 extra damage (bug, medium)
- **Evidence (READ).** `NetOpponentSwing` (20890) returns damage + gift when an enabler is live OR only in HAND (`RemedyActiveOrInHand`,
  21494). Line 54796 stores that in the action's `direct_damage`. Both scoring sites add it per subset (75444, 105552) without
  asking whether the subset casts the enabler.
- **The gate does not cover it.** `SubsetHasUnbackedGiftDamage` (21550) drops the subset only when the net swing is <= 0. With an Aria of Flame on
  the battlefield the ping makes the net positive (21573, 21580), so {Fiery Justice} alone is kept.
- **Effect.** Anti-Lifegain, Aria out, Tainted Remedy held but not cast: the subset reads 10 damage where the spell nets 0.
  With the opponent at 10 or less it reads as a win.
- **Change.** Keep the hand-aware value for ordering (`EvalCard`). In the per-subset sum, subtract `2 * gift` when no enabler is live and none is selected.
  `SubsetHasUnbackedAltPayload` relies on the folded value (21801-21804), but only with an enabler in the subset, so it is unaffected.
- **Size** ~10 lines at two sites, best as one helper. **May move play** for Anti-Lifegain only. **Effort** S.

## TurnSolver_cpp_2x-4. Primalcrux's pump is credited even when the deck holds it back (bug, low)
- **Evidence (READ).** `BuildChromaPumpCtx` (20293-20309) tests `CanAttackFull` but not `AttackWith`. Its neighbours test both: Herald
  (20392), Forgotten Ancient (20372), prowess (20627) and the base projection (18894). The pump also ignores double strike, and a
  Primalcrux the plan taps or sacrifices.
- **Change.** Add `&& WantsToAttack(state, q)`. One line. **May move play** for Green Stompy only, if its provider ever holds Primalcrux (not checked). **Effort** S.

## TurnSolver_cpp_2x-5. Retire 17 settled attack-projection switches (dead-code, high)
Each is default ON. Its comment records a wrong projection that it fixed, and `=0` only restores the wrong one. COUNTED: none is named in any
`.sh`, `.py`, `.json` or `.js` file under `test/`, `scripts/` or `tools/`.

| Switch | Read at | What goes with it |
|---|---|---|
| `ATTACK_DOMAIN_DORK_YIELD` | 18233 | condition at 18293 |
| `NO_ATK_TAP_DISCOUNT` | 18308 | condition at 18324 |
| `EXALTED_DS_PROJECTION` | 18979-18988 | the old once-only arm; the block shrinks from 29 lines to about 14 |
| `ATTACK_TAP_NEED_EXACT` | 19134 | `legacy_nc_total` (parameter, argument at both callers, 20110) |
| `ATTACK_TAP_ABILITY_DISCOUNT`, `ATTACK_TAP_ABILITY_KINDS` | 19139, 19246 | conditions at 19774-19784 |
| `ATTACK_TAP_ASTROLABE_CREDIT` | 19155 | 20006, 20120 |
| `ATTACK_TAP_REPROJECT` | 19183 | `lost_base` and its three uses (below) |
| `ATTACK_TEAM_PUMP_ETB`, `ATTACK_PLAN_LIFEGAIN` | 19188, 19193 | 19922-19923 |
| `ATTACK_AURA_HOST_TAP`, `ATTACK_TAP_CREATURE_ONLY` | 19218, 19223 | 19874, 20115 |
| `ATTACK_TAP_PAYER_ORDER`, `ATTACK_REPROJECT_INTENT` | 19251, 19269 | 19847, 20125; 19323 |
| `ATTACK_CANNONS_TRIGGER`, `ATTACK_HERALD_TRIGGER`, `ATTACK_FREECAST_DAMAGE` | 20219, 20338, 20518 | first line of each context builder |

- **What falls out (READ).** With re-projection always on, `lost_base` is only used when nothing was spent, and then it is 0. So 20155 becomes
  `pending_atk - pend1`, the `(reproj ? 0 : lost_base)` terms at 20184 and 20206 go, and `AttackTapDiscountSplit` needs to
  return only its bit mask. (Its `n > 64` fallback is the one exception; the comment says that size is never seen.)
- **Do NOT delete `ATTACK_LORD_CAST`** (19210): it is off by a USER ruling of 2026-11-28 that it may return.
- **Tests.** `test_attack_projection.cpp` has about 15 cases that pin an `=0` arm; delete those and keep the ON cases. `test_boars_herald`,
  `test_selesnya_d0_defects`, `test_shrines_rest`, `test_morph_doubler_exalted` and `test_greenstompy_forgotten_ancient` also name some of these.
- **Size** ~170 lines of source including the slots in `HeuristicArm.h`, plus ~150 of tests (estimates). **Byte-identical** at defaults.
  **Risk** low. **Effort** M. Land items 1-4 first, so an A/B of those fixes can still use the old arms.

**Four plain switches of the same kind in the subset gates:** `MTG_PUMP_WASTE_GATE` (21650), `MTG_UNBACKED_ETB_GIFT` (21720), `MTG_POD_HAND_PAIR`
(22337) and `MTG_FREECAST_X_ZERO` (20485, a rules fix; three test references). All default ON and adopted in their comments. ~25 lines.

## TurnSolver_cpp_2x-6. Five near-identical "projection twins" of attack triggers (refactor, medium)
- **Evidence (READ).** Each finds a live source among the attackers, records indices and numbers, sums the damage, copies the
  board, fires the real trigger, and sums again:

| Function | Lines | Trigger |
|---|---|---|
| `CountAttackGatherPump` | 18358-18393 | Bruna, Arcanum Wings |
| `CountCombatTransformPump` | 18400-18424 | Bloodline Keeper |
| `CountAttackLandSearchPump` | 18631-18665 | Primeval Titan |
| `CountAttackAttachPump` | 18677-18700 | Raubahn |
| `CountAttackReanimatePump` | 18708-18733 | Thunderkin Awakener |

- **They already differ by accident.** Two use the shared `AttackersCombatDamage` (`SpellEffects.h:37139`); three write its sum out by hand.
  One uses a plain scan, two use `RefindByNumberInOrder`. Only the transform twin opens `RevealLogPause`, with the comment
  "a projection never asks a human or logs" (18414). That rule holds for all five, and Bruna's trigger body does contain a human-play multi-pick
  (`src/core/SpellEffects.cpp:2609`), so check that a viewer projection cannot open it.
- **They do not compose.** Each runs on its own copy of the starting board, so Bruna's gather and a Raubahn attach in one combat are
  added separately. Today no deck seems to hold two of them, so this is latent.
- **Change.** One `ProjectAttackTriggers(state, active, attackers)`: collect which triggers are live, copy the board once, fire them in the order
  combat does, measure once with `AttackersCombatDamage`, always under `RevealLogPause`.
- **Size** ~140 lines become ~60. **Byte-identical** with one trigger live, except that the shared sum skips bodies that stop being creatures.
  **Effort** M.

## TurnSolver_cpp_2x-7. Every attack re-projection allocates a fresh whole board (inefficiency, medium)
- **Evidence (COUNTED).** Eight full `GameState` copies in the projection: 18379, 18413, 18655, 18697, 18728, 18837, 20094, 20186. The last two run once
  per distinct set of taps, sacrifices or casts in an enumeration. `PayScratch`, used by the payment code in this same file (17714), exists
  for this. These are new sites of the merged list's "pool of scratch boards" item, not a new idea.
- **Two cheaper wins beside it.**
  - **The sacrifice loop at 19907 is not guarded by `pending_atk > 0`; the five loops before it are.** With no attack on the board, each distinct
    sacrifice set still copies the board to learn that 0 minus 0 is 0. Goblins with a summoning-sick Skirk Prospector is the case.
    Build `cand_sac` after the walk flags, and only when there is an attack or a walk.
  - **Two lookups per scored subset.** `ctx.memo` is searched linearly (20091) and `memo2` is a `std::map` on a four-word tuple (19314). A board with
    several sacrifice sources makes many entries. One hash map would serve both.
- **Change.** Use pooled boards at 20094 and 20186 first. **Size** ~30 lines. **Byte-identical.** **Risk** the board must be fully reassigned
  each time. **Gain** not measured: profile a FiveColour or Goblins depth-0 batch. **Effort** S.

## TurnSolver_cpp_2x-8. The free-cast bank has a fixed width that hides lines at any budget (bug, medium; the USER decides)
- **Evidence (READ).** `MTG_FREECAST_PRUNE` (20461-20468, applied at 63719-63743) offers free casts only for the top (charges + 2) candidates by
  mana value. The projection copies the same floor (20567-20579). Nothing in either place reads the budget.
- **Why raise it.** `docs/design/search-recoverability-audit.md:144` keeps it for ~7% less searched work with no outcome moved in 1,000 games, and says the
  "theoretical hole remains". That was 2026-09-03. The 2026-10-06 ruling (a budget may re-price work, not hide a line) is later.
- **A second defect makes the width smaller than it reads.** It counts variants, not cards (`docs/design/precollect-def-dead-reads.md:157`), so one
  Unite the Coalition with several damage splits can fill every slot.
- **Change.** Put it to the USER with these options: (a) offer the candidates below the floor later, in budget order, so a large
  budget reaches them; (b) at least count distinct hand cards. Recommended: (b) now, (a) with the next free-cast work.
- **Size** ~10 lines for (b). **May move play** for FiveColour only. **Effort** S for (b), M for (a).

## TurnSolver_cpp_2x-9. Split `EvalCard` (492 lines) into one function per kind of card (refactor, medium)
- **Evidence (READ).** 20904-21395 is a flat chain of early returns, so the split is mechanical.

| Piece | Lines |
|---|---|
| Burn, and cards that empty the opponent's library | 20922-20955 |
| Creature: size on entry | 20957-21025 |
| Creature: life-gain counter credits | 21026-21098 |
| Creature: score | 21099-21165 |
| Single-target trick | 21224-21283 |
| Snow threshold, Aether Vial, tokens, team pump | 21291-21393 |

- **"Power x attacks left" is computed three times** with separate haste tests: creature 21144-21149, Vial 21322-21327, tokens 21367-21368. The Vial
  copy omits the card's own "all creatures have haste" grant that the creature branch adds (21146), so Maelstrom Wanderer would score as slow
  under a Vial. One helper `AttacksLeft(card, state)` removes the drift.
- **Small.** `std::max(1, ExpectedAttacks(...))` at 21134 and `attacks > 0` at 21149 are always true: the function returns at least 1 (20855).
  `lord_tb` is unused at 21316.
- **Size** moves ~490 lines. **Byte-identical** for the split; the haste fix moves only a Vial deck holding such a card. **Effort** M.

## TurnSolver_cpp_2x-10. Three "lead activation" passes share one body (refactor, low)
- **Evidence (READ).** `ApplyLandSearchActs` (18433-18456), `ApplyFaceUpLeadActs` (18458-18479) and `ApplySacTutorTopLeadActs` (18487-18503) each loop over the
  plan, check the source is live, open an `ActScope`, pay, apply, and log.
- **Real differences to keep.** Only land search taps its source and re-prices its bill. It also omits the line-hold subtraction,
  which is correct: joint payment refuses land-search lines (85613). Only the face-up pass audits a dropped activation.
- **Change.** One helper taking the action and its cost, returning whether it was paid. Add the drop audit to all three.
  Say in a comment why land search has no hold, because it looks like an omission.
- **Size** ~25 lines saved. **Byte-identical.** **Effort** S.

## TurnSolver_cpp_2x-11. The payable-order search asks one question twice (inefficiency, low)
- **Evidence (READ).** `AuraPayableOrder` calls `GrowingLandOrder` (18041), then `UnlockPayableOrder`, which calls it again on the same
  inputs (18022). On that second call the first answer was either "no", or "yes" for an order that already pays, and then
  `UnlockPayableOrder` normally returned at 18021.
- **Cost.** `GrowingLandOrder` (17816-17974) tries every subset of the casts, up to 16 of them, times every subset of up to four Auras, and allocates a
  vector for each (17906-17908). It runs only with exactly one enchantment-counting land, so only the Shrines and enchantment decks pay.
- **Change.** Pass "already asked" into `UnlockPayableOrder`; make `reach` a fixed array. **Byte-identical.** **Effort** S.

## TurnSolver_cpp_2x-12. Small duplicates and leftovers (refactor, low)
1. **`HasLegalCreatureTarget` (20691) and `HasOpponentCreature` (21478)** are the same function. One caller each (50587, 51429). Keep one. The first also has
   an unused `opp`; the second's comment says the opposite of what it returns.
2. **Filling in missing card definitions** is written three times: 17759-17770, 17982-17989, 18051-18058. The last goes with `MTG_PO_DAMAGE_ORDER`.
3. **`set_bit`** (19760-19773) is written out again at 19832-19840. Split off a `bit_for(number)` lambda.
4. **"Find our permanent with this number"** is hand-written at 19658, 19714, 19748, 20055, 20061, 22245, 22280 and 22359. One `FindOwnPermanent` helper.
5. **`MTG_STRANDED_STATS`** (22159-22188, 22277-22278, 22311-22327): a one-off sizing count from 2026-08-22, named nowhere outside this file. ~50 lines.
   Removing it also removes one condition at 31268 and its mention at 29921. Keep the fallback scan: three other instruments use it.
6. **Definition lookup idiom:** 23 more sites in this range for the known `DefOf(a)` item.
- **Byte-identical.** **Effort** S each.

## TurnSolver_cpp_2x-13. More card names in the engine (style, low)
- **`"Boros Charm"`** (20652, 20665; already noted by the checker). New point: 20652 runs for every selected action of every subset in every
  deck. Ask once per enumeration whether a mode-3 Charm is on offer, using a card parameter, and skip the function otherwise.
- **`"Sprout Swarm"`** (22461) in the convoke body count. "Creates one creature token as it resolves" is a card property; use the token parameter.
- The convoke total at 22471 subtracts one body on the assumption that the caster is itself a creature or Sprout Swarm. True for
  today's four convoke cards; a new convoke sorcery would be refused when it needs every body. Clamp it with `std::max(0, ...)` as 22473 does.
- **Byte-identical** for current decks. **Effort** S.

## TurnSolver_cpp_2x-14. Comments detached from their functions (docs, low)
New functions were inserted between a comment and its code. Move each comment:

| Comment | Sits above | Describes |
|---|---|---|
| 18095-18106 | `ConversionTotalPreserving` | `PendingFilterInHand` (18160) |
| 18773-18780 | `ApplyAttackPutProjection` | `PendingAttackDamage` (18825) |
| 21586-21597 | the pump-waste comment | `SubsetHasUnbackedAltPayload` (21757) |
| 21985 | `SubsetRitualUnfundable` | `RippleGranterOnBattlefield` (22055) |
| 22377-22380 | `SubsetHasComboRouteWithOthers` | `SubsetHasStrandedHandBlink` (23698) |
| 22390-22414 | `SubsetConvokeBodiesInvalid` | the Vampires rules from 22651 on |

- **Stale:** 21854 and 21720 still tell their adoption story in full; one line and a link would do.
- **The numbered points 1-10** for the projection are spread over 19105-19268, between one-line flag readers. After item 5 they can become one
  block above `AttackTapLoss`.
- **Byte-identical.** **Effort** S.

---

## Suggested order
1. Item 1, then 3, 2 and 4: each a small fix with a unit test. Run them as one play change.
2. Item 5, once those are accepted.
3. Items 6 and 7 together, on the smaller code.
4. Item 8 needs the USER. The rest whenever the code is open.

## Checked and healthy
- The base projection (18856-19103) matches combat term by term as its comments describe. Combat prevention, battle cry, exalted, Jitte and the Drana first-strike step are all present.
- `AttackTapLoss`'s cache is otherwise complete: taps, sacrifices, spent sources and every hand cast are in the key, and it declines past 64 candidates.
- The re-projection keeps the provider's original attack intent, matched by index and card number.
- `SubsetRitualUnfundable`, `SubsetWastesAccelerant`, `SubsetLodgeRetokenDead` and the Vampires discard-pump fold decline whenever a member could break their proof.
- Token numbers are unique (`next_token_number`), so matching permanents by number is safe in these functions.

## Coverage
- **Unread stretches found:** about 9,700 lines, of 14,538. In file order: 15345-15378, 17692-18046, 18080-19198, 19216-19999, 20070-20822, 20846-21662,
  21708-22651, 23250-23421, 23470-23600, 23700-23988, 24060-24162, 24230-24435, 24492-25184, 25196-25478, 25512-25676, 25706-26618, 26640-27551, 27760-28092, 28350-29075.
- **My half, read in full:** the first eight, 15345 to 23421 (about 4,970 lines), plus the short gaps between them.
- **Left for the colleague:** 23470 onward (about 4,700 lines).
- **Read outside the range, in part, to check claims:** 54776-54800, 62505-62640, 63712-63745, 74795-74850, 76200-76310, 85571-85712, 104985-105000.
- **Not checked:** which providers hold Primalcrux; whether any deck but Goblins sacrifices attackers before combat; the size of any speed gain.
