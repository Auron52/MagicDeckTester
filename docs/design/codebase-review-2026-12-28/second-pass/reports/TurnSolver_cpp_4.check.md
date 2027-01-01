# Check of TurnSolver_cpp_4.md

Read-only, by reading and grep over the whole snapshot. Nothing was run. Line numbers are `src/ai/TurnSolver.cpp` unless a file
is named. All 13 findings were checked. None is refuted outright; findings 1, 2, 6, 7, 11 and 12 need the corrections below.

## 1. Worldfire levers: CORRECTED (structure right, benefit evidence wrong)
- **Confirmed:** 77 distinct `MTG_WF_*` names in `src` (45 in TurnSolver.cpp, 32 in ManaPayment.cpp, 1 in EngineFlags.h, one shared), all
  default ON, none in `HeuristicArm.h`; 40 getters below line 44000; `tapmode_choice` 2-8 are searched payment siblings (117304-117740).
- **Wrong:** "one order variant gave 11 faster and 5 slower (line 59)". Line 59 of `worldfire-residual-cpu-2026-11-30.md` measures
  `MTG_PLAN_PUTBACK_KEEP`, a Brainstorm put-back rule. It is not a `WF_` lever or an order variant, and adds no searched branch.
  The first `WF_` order lever, `MTG_WF_PONDER_OVERMASTER_ORDER`, had no faster or slower game in 2,000 + 500 (line 95).
- **Wrong:** "40 changed digests, 3 faster, 3 slower, +1 turn (line 317)" is an intermediate build of `MTG_WF_BAZAAR_VENTS_BLUE_PAY` that
  was narrowed before landing. The final form changed 15 digests in 10,000 games, with no win turn changed (last paragraphs of the section).
- **Effect:** the documented play benefit of the `WF_` levers I read is about zero, which strengthens the case for removal. Their
  recorded benefit is payment-oracle flags cleared. Do not use the 11/5 figure to justify keeping the order group.
- **Omitted cost:** `test/unit/test_worldfire.cpp` names 36 of the flags on 45 lines; those tests go or change too.

## 2. Equipment host widths: CORRECTED (haste half stands, rider half is much narrower)
- **Confirmed:** both `resize` calls (57289-57294) run at every budget. Haste width is 1, or 2 for `EquipmentProvider`. The `kept`
  gate re-admits only the named exceptions.
- **Rider width 3 rarely binds:**
  - `MTG_EQUIP_ONE_HOST` is default ON (33624) and already reduces ordinary riders to one host unless the frame has a double-strike source.
  - For `EquipmentProvider`, the consolidation doctrine (a USER rule, 2026-08-14) then replaces the rider list with at most a few hosts.
  - `equip_sacrifices_prior_host` pieces skip the cap (`rider_open`).
  - So it binds mainly on decks without that doctrine, in a frame with a double-strike source, or for haste/shroud pieces with a rider.
- **Priority:** the haste cap. Removing the rider cap alone would change little. Both USER rules must stay.
- The haste width is a provider hook, so its location is legal. The objection is that it is a count cap that no budget lifts.
- `DecisionProviders.h` (above 3031) records width 2 equal to all hosts over 100 Kitty games, so the cost and gain are mainly Five Colour.

## 3. Nicol Bolas -2: CONFIRMED
- One action, one `steal_target`; the resolver (`SpellEffects.h:21037`) uses that pinned id. Only one card in cards.json has the effect.
- **Add:** a second value gate, `if (ev <= 0) continue`, drops the ability when `ExpectedAttacks(state) - 1` is 0. Fix it in the same change.
- Keep the human-play path: it needs one representative action, and the click chooses the target.

## 4. `MTG_LOOKUP_INTERNED`: CONFIRMED
- Both arms are identical. `CardDatabase.h:6809` also forwards `Lookup(InternedName)` to `LookupInterned`, so even restoring the
  "old" spelling would not restore a string lookup. Not in the first review (its three do-nothing flags are different ones).

## 5. `MTG_CANTRIP_ORDER`: CONFIRMED
- Off by default, no script or test sets it, and both cited documents record the deleted T4 win.
- **Add:** `g_cantrip_order_site` is also read at 72781, 132556, 132870, 137757, 137944, 163823, 164041, 164604 and 165306 (memo bypasses and
  keys). Drop the always-null tests, but keep the positional key fields' layout or bump their version.
- Renaming `CantripOrderScope` touches `test_triad_permissions.cpp:2631` and `test_mazes_end_f1.cpp:479`.
- It is a USER design. State the deletion and the lost win to the USER when proposing it.
- The "v1 scope" comment (44020-44023) is also stale: the drawn-card exemption it calls missing exists at 50950-50955.

## 6. Off-by-default table: CORRECTED (all eight rows are deletable, with side conditions)
- **Confirmed:** the three callerless functions; `MTG_BLOODSUN_X_DIAG` (seven card names, not six); `MTG_UNLOCK_HOST_GREEDY`; the
  `MTG_PHASE_CLASSIFY` force arm; the three `own_creatures` counters; `MTG_EDF_ETB_CREDIT`; `MTG_LEGACY_STAGED_SUSPEND`.
- `MTG_EDF_ETB_CREDIT`: the `getenv` is behind `etb_untap_lands > 0 &&`, so it runs only for those cards, not per candidate.
- `MTG_LEGACY_STAGED_SUSPEND`: the scripts use it to reproduce the engine before a 2026-08 batch, with five sibling switches. Dropping one
  makes their `LEGACY_ENV` incomplete. Retire the scripts' batch or all six together. `prepay-payment-path-recheck.md:45` names it too.
- `MTG_PHASE_CLASSIFY`: the block at `DecisionProviders.cpp:27560` onward says it is kept only for this A/B. Check it for removal as well.
- `MTG_TT_PUT_WIDTH`: deletable. `turntimber-multi-copy-plan-explosion.md:89-95` names `=2` as a proxy arm, but the real fix it stood in for has
  shipped (`MTG_TT_MULTI_DEDUP`, default ON, about 53107). Update that document's two mentions.

## 7. Levers needing a decision: CORRECTED (three of five entries are already settled or misdescribed)
- **`MTG_EQUIP_DRAW_BP_INLINE`: a verdict exists.** `equipment-etb-draw-breakpoint.md:350-370`, "the PARTITION is refuted": six arms, 1,800
  games, every shape plays identically, and the inline shape cost +119.8% against +18.3% held-out for deferred + condemnation. So this
  is a rejected experiment and **deletable** (getter, heurarm slot, inline branch, truncation). Tell the USER, since the shape was theirs.
- **`MTG_SAC_SPAWN_GATE_DRAIN` / `_REFETCH`: already settled.** `searched-choice-audit.md:36-39` (2026-09-03) says the gate shipped default
  ON and the USER decision was taken. The code comment says the USER rejected both refinements. The overhaul document is the older
  record. Delete both flags and correct that document.
- **`MTG_DOUBT_MAIN2`: the quoted figures are superseded.** 4.3267 to 4.3933 comes from the code comment. `card-dependency-map.md:95-110` later
  measured Anti-Lifegain clean; it stays parked for Five Colour (+0.04 to +0.09) and Goblins (+0.04). Still not deletable. Fix the comment.
- **`MTG_LAND_AURA_HOST_PICK` / `_FOLD_KAROO`: confirmed** as unblocked (`regression_cases.sh:98`). Add the later Fungus reading:
  1.019x, same average (`fungus-generation-win-candidates.md:300-307`), "not worth a GT re-accept on its own".
- **`MTG_EMIT_PRUNE`: confirmed**, including the eight test sites. `test_free_cast_sources.cpp:206` also reads the flag.

## 8. Split `CollectActions`: CONFIRMED
- The block boundaries I sampled match, and the parts sum to 4,418 lines. `search.md` item 7 covers only moving the function to its own
  file, so this is new. `s_eqdom_open`, `one_host_id`, `hosts` and similar locals are internal to the Equipment block, so it is a fair start.

## 9. Repeated construction: CONFIRMED
- 160 `kind =` assignments and 98 `hand_index = -1` reproduced for lines 43613-66643. Both exact copies hold (evoke differs only in indent).
- The `sac_victims` copy is only the first ten lines: the second loop then also sets `tutor_target`. Share it with a parameter.
- "-300 lines" is an estimate, not a count.

## 10. Loyalty strings and drift: CONFIRMED
- Counts reproduced (73, 51, 8, 5). `ev` starts at 1 and no final `else` rejects an unknown effect. The watcher differences are as described.

## 11. `StampM1Hand` cost chain: CORRECTED (reach overstated, one concrete gap added)
- The chain and the similar sites are real, and the eight listed cost sums exist.
- **Reach:** the function returns at once unless `CondemnsPassedMainPhase()`, which only Anti-Lifegain and Five Colour override. So a missed
  cost can wrongly condemn a card in those two decks only.
- **Evidence for drift:** compared with the chain at 15670, this one has no `strive_cost`, `reveal_or_pay_cost` or Soulfire own-target
  term. An omitted surcharge understates the plan's bill, which is the direction that over-condemns. I did not find a current case.
- `AddManaCosts` keeps the first operand's hybrid pips and drops the second's, so it is not a plain replacement for every sum.
- The sites differ on purpose (the prepay bill at 80941 declines dynamic costs first). Treat as M-L, not a mechanical merge.

## 12. Small allocations: CORRECTED (one line reference, otherwise fair)
- `ActivationDiscardClasses` does copy on every hit, and the twelve sets are at the cited lines.
- The per-pair battlefield rescan is the shroud test at about 57465-57472, not 57483-57493 (which is the 0-power and dominance filter).
- Low value is right: nothing here has been profiled.

## 13. Comments: CONFIRMED
- `Action::card_name` is an `InternedName` (TurnSolver.h:371). The "NO PLAYOUT CARVE-OUT" comment follows the root-turn stand-down directly.
- **Add:** `TurnSolver.h` calls `MTG_EQUIP_DRAW_BP` "default OFF"; the code is default ON since 2026-08-25 (44185-44193).

## Not checked
The ~1,390 + 750 line estimate in finding 1, the per-row line savings, and block boundaries in finding 8 beyond their first and last lines.
