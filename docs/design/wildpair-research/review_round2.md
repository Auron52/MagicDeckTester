# Wild Pair Stage 2d -- adversarial review, round 2 (B5, B6a, B6b + tests)

Worktree `.claude/worktrees/wildpair-20261225-claude`, commits 6f8b168ea be209f4ef (B5), 68f5caf83..4bee1461a (B6a),
4bee1461a..8e180d79c (B6b). Read-only review: nothing built, run, or edited. Line numbers are at 8e180d79c.

## BUG

### 1. BUG -- B6a changes the Garruk emblem's fallback pick, which moves four other decks
`src/core/SpellEffects.h:26201` (inside `ResolveCreatureCastTutorEmblem`, not Wild Pair).
* **What it does:** the B6a diff rewrote `const int r = (pin >= 0 && pin < kLandSearchPinMask) ? pin : 0;` to
  `const int r = pin >= 0 ? pin : 0;` in TWO places. The Wild Pair copy (26394) is intended. The emblem copy is not:
  the emblem still rides the land-search stream, where `pin > kLandSearchPinMask` encodes an Indrik target
  (`GarrukEmblemIndrikPin`, decoded by `GarrukEmblemIndrikPinTarget`).
* **What it should do:** if an Indrik-coded pin finds no Indrik in `uniq`, `pick` stays empty. The old code then fell
  back to rank 0, the provider's front. The new code uses the whole encoded value as a rank, and that clamps to the
  LAST name.
* **Failing scenario:** Beasts / Green Stompy / Hydras / Shades (every deck holding Garruk) with one Indrik
  Stomphowler. A plan casts two creatures under the emblem. The fan unions the Indrik codes into every emblem
  ordinal (`union_into(v_cast, emblem_values())`), so the variant (Indrik, Indrik) exists. The first trigger fetches
  the Indrik, and the second resolves with the Indrik gone, so it takes the last name instead of the front.
  Byte-identity breaks on decks the batch claims not to touch.
* **Fix:** restore the original line in `ResolveCreatureCastTutorEmblem`.

## RISK

### 2. RISK -- a pin-less breakpoint continuation reads the OUTER plan's champion pins, and the probe fans its events as outer ordinals
`src/ai/ContPinScope.h:64`, `TurnSolver.cpp:84681` (`ContPinFrame`), `:86319` (`apply_continuation_plan`, applied inline
at the outer `g_apd_depth`), probe `TurnSolver.cpp:~113139`.
* **What it does:** `ContPinFrame` installs a champion scope only when the continuation's `champion_pins` is
  non-empty. The all-front leaf of a continuation's own fan has empty pins, so when the nested search picks that
  leaf, its inline replay consumes the OUTER cursor at the outer depth and scope. The probe's `Note` accepts those
  ordinals, because depth and scope both match, and the outer fan branches them.
* **Why it is wrong:** the nested search evaluated that leaf in its own `ApplyPlanDirect` (`_spc` with null pins),
  that is at the FRONT. The replay inside an outer child leaf instead reads that child's non-front code. So the
  continuation is chosen on a premise its replay does not keep, and the same event is fanned twice, once by the
  continuation's fan and once by the outer one. The B6a header note ("fanned by that continuation's own derivation")
  holds only when the chosen leaf is non-front.
* **Reachable:** yes. Griselbrand's pay-7 (site-10 continuation, the B6b scenarios) draws a creature that is cast
  under a live Wild Pair, or is cast as an Emissary / Rider / Dreadnought.
* **Fix:** on the Wild Pair deck bits (or always), make `ContPinScope` open a fresh champion scope even when the
  continuation's pins are empty. Add a scenario: Griselbrand activation, then the drawn Horror under Wild Pair, with
  `MTG_WILDPAIR_AXIS_STATS`.

### 3. RISK -- probe fidelity is assumed, not checked; a probe that sees a SMALLER menu than the real resolution hides options silently
`TurnSolver.cpp` `champion_probe_fan` (`ApplyPlanDirect(copy, nd.plan, is_pre_combat)` with default arguments).
* **What it does:** it sizes each event off one probe apply. The candidate loop's real apply can differ: other
  arguments (bp_capture / bp_resume / passive recorder), and the shared `TurnSolver::DecisionBudget()`, which the
  probe's nested breakpoint solves consume first. A budget-bound nested solve can then pick a different continuation
  in the real apply, and so a different event sequence.
* **What is missed:** census kind 0 fires only on an EXHAUSTED list. When the real resolution has MORE ranks than the
  probe recorded, ranks >= the probed count are unreachable and nothing counts it. That is a lossy cut at the shipped
  budget. When it has fewer, the pins clamp and produce duplicates.
* **Cost (also RISK):** every leaf costs one extra full apply, including its nested breakpoint solves. Every plan
  that casts a creature with Wild Pair live is probed even when no event has a choice. The probes are eager, ahead of
  the candidate loop, so a budget can neither cut nor price them.
* **Fix:** add a verify mode (record (ordinal, ranks, decline) per leaf and compare at real resolution in
  `ConsumeChampionStreamPin`, counting mismatches in the census). Consider running the probe with nested breakpoint
  solves front-only, or charging the probe to the budget.

### 4. RISK -- the CastOrderRank dominance argument assumes joint allocation, which B5's prepay decline turns off in exactly this deck's case
`DecisionProviders.cpp:1054-1072` (rank 9) together with `TurnSolver.cpp:79172-79203` (B5 decline).
* **The argument:** (a) says order does not matter because "the mana solver allocates the plan's sources whatever the
  order".
* **The conflict:** B5 declines the joint prepay whenever an untapped Ancient Tomb hurts now and the plan casts a
  creature. Every Wild Pair + creature plan with a Tomb therefore pays PER CAST, Wild Pair first.
* **Failing scenario (unless the per-cast payer reserves for later casts):** Tomb, Swamp, Swamp, Forest, Forest and a
  cracked Lotus Bloom (GGG). Wild Pair {4}{G}{G} is paid first, pain-last, from Bloom GGG + Forest + Forest + Swamp.
  That leaves a Swamp and the Tomb, and the Horror's {B}{B} fails. Creature-first pays both. The line becomes
  unfindable (completeness).
* **Fix:** confirm that the per-cast fallback reserves the remaining plan's pips, and add exactly this test.
  Otherwise keep the joint solve for the colour split, or drop rank 9.

### 5. RISK (low) -- the B5 lethal refusal is unsound for a TRIGGERED pain source when a damaging cast trigger exists
`src/core/DamageEvents.h` `ManaTapKillsUs`.
* **Ancient Tomb is fine:** its damage is part of the mana ability, so the state-based check after casting kills us
  before any trigger is put on the stack (CR 117.5, 704.5a).
* **City of Brass is not** (`tap_self_damage_is_trigger`). Its damage is a triggered ability that goes on the stack
  WITH the spell's cast triggers, in the order we choose (CR 603.3b). A cast trigger that deals lethal damage to the
  opponent could resolve first and win.
* **Today:** not reachable. Blood Sun's cast triggers (Emrakul's extra turn, Ulamog's exile) deal no damage.
* **Fix:** guard the refusal on `!tap_self_damage_is_trigger`, or on the deck having no damaging cast trigger, and
  note it in the comment.

## NIT

6. NIT -- `UntappedTapDamagePotential` / `PaymentLethalTapPossible` (`DamageEvents.h`) sum the PRINTED damage. City
   under Blood Sun and a Tomb under an Emissary on Land still open the "lethal zone". The hold gate then drops them,
   the fail memo keys on life and the cache key splits, which moves Blood Sun play at low life where nothing can be
   refused. Sound, but this is play movement beyond the stated scope. Use `EffectiveTapSelfDamage`.
7. NIT -- the B5 early `return false` in `BatchPrepayMainCasts` (`TurnSolver.cpp:79196`) comes before the
   attribution counters ("count every invocation, and every one that DECLINES"), so those declines are not counted.
8. NIT -- `TapSelfDamageNow` prices each tap at the CURRENT life, not the running total. Two Tombs at 9 with Elderscale
   are priced 2 + 2 but realised 2 + 0. `ReplacePlayerDamageAtLife` is added for this purpose and has no caller.
9. NIT -- `WildPairProvider::OrderSacPowerMenu` builds a `std::vector<Permanent>` copy of the battlefield inside the
   sort key, so every comparator call allocates and copies the board.
10. NIT -- the Rider snapshot is keyed by `m_number`. A permanent that leaves and returns within one resolution is a
    new object (CR 400.7) but would still count as legal. Not reachable with the current list.
11. NIT -- the comment in `test/scenarios/wildpair_griselbrand_m2_frame_repeat_activation.json` says the activation
    draws "Swamp + Horror #1". Griselbrand draws SEVEN. The 14-card `library_top` still makes the line work (7 then 7).
12. NIT -- B6b `DamageReplacementTraitsOf`: "nothing else damages us against a passive opponent" is too broad
    (Fastbond, Price of Progress, ...). It is only true of the ROUTED sites: today the funnel is reached only from the
    four tap-damage sites and armed events. Reword it, and make sure any future funnel site adds its param here.

## Checked and found sound (brief)
* **B5 is not a search branch:** the refusal lives in `usable()`, the backtracker's per-node loop and the flow oracle.
  The pricing reads go through order and band only. The prepay decline is a standing payment rung.
* **Refusal timing for the Tomb** (CR 704.5a before resolution): sound. Monotone in life under the floor and halving:
  yes.
* **Fail memo:** keys the payment state in the lethal zone.
* **Cache key:** life is clamped at floor + pot + 1. Life-payment sources already hash exact life, so a Fiery Islet +
  Grove payment cannot collide.
* **Hold-gate drop:** sound. The counted supply only shrinks, and k still bounds the counted sources taken.
* **Decks that move from the refusal:** the list is complete. Scanning every `decks/**` list for own_death_live plus a
  non-payment damaging source finds exactly Wild Pair, Blood Sun (City), Landfall Elementals (Waterlogged Grove) and
  Vampires (Voldaren: never refused; it moves only through the zone / memo / cache paths).
* **Other decks byte-identical** for the pricing and prepay changes: Stompy is cleared by B6b.
* **Probe-and-fan tree:** -1 and 0 resolve identically for all four kinds (the root leaf equals the padded leaves).
  Forced events are skipped. Decline is offered only when a name / menu exists. Dreadnought unpinned = menu[0]. No
  overflow, no front fallback, census kind 9 for Prophets.
* **Ashen Rider snapshot** at trigger time (CR 603.3d): the enter snapshot is taken before the Wild Pair puts, the
  dies snapshot after the death, and lifetime cleanup is correct in the traced paths.
* **CastOrderRank decline argument:** the decline does no search and no shuffle (the -2 branch never touches the
  library). It holds apart from the allocation issue in RISK 4.
* **B6b split:** `ToOpponent` implies `Any`. The combat sites need only the opponent bit (our halver or floor never
  applies to damage dealt to the opponent). `CanAttackWithRestriction` affects only Rhonas, which only Wild Pair holds.
* **Tests (b5, b6a, b6b, b2/b3/b4 edits):** the APIs used exist (`SubdecisionAxesForTest`, `ManaCacheSizeForTest`,
  `ProjectedAttackDamageForTest`, `SplitPostCombatTail`, `SetChosenCardType`, the InternedName assignment). The
  expectations trace correctly, including the joint-fetch tree in the b6a axis test ({1,0}, {0,-2}, {-2,-2}, {1,-2},
  {-2,1}, no {0,1}, no duplicates).
