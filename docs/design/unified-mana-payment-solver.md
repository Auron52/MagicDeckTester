# Unified mana payment: redesign options, a recommended solver, and a prototype spike

Status: **Historical proposal, 2026-12-10; not adopted.** Prototype A is now implemented
on the private redesign branch. Its current evidence and remaining requirements are in
`mana-resource-coverage.md` and `mana-proto-a-report.md`; the proposal below records the
original options and rationale rather than the current implementation status.

> USER 2026-12-10: *"I'm starting to wonder if we need a different design for Mana ... this has
> already taken weeks of development and we are very far from completion and I'm not so confident we
> will even get there. The alternative goal would be a design that can meet all of our needs more
> easily, but where mana is still not fully searched and hence is not terrible for performance."*
>
> USER 2026-12-10: *"I think we absolutely need to prioritize any redesign options that seem promising
> and don't have to make significant negative concessions even expecting some performance losses."*
>
> USER 2026-12-10: *"The size of the performance losses are something we will have to discuss. For now
> we can prototype some solutions and make a call based on what we find."*
>
> USER 2026-12-10, on prototype criteria: *"they don't need to 100% work out of the box against the
> oracle for the options we prototype, but it should be apparent that fixing the issues will be doable
> without extreme effort. From what you were saying of the previous design it sounds like it was too
> inflexible for what we need and that is a big reason why we were unable to get it to converge in
> around 1.5 months."*

## Contents

1. Summary
2. The problem: evidence and an inventory of the code that decides payability
3. The mana mechanics the decks use, grouped by how a solver models them
4. What earlier design docs decided
5. Redesign options compared (A to E), with a flexibility analysis and a recommendation
6. The recommended design in detail: the resource-time solver
7. How it respects the CLAUDE.md play rules
8. Performance expectations
9. The prototype spike: one shared harness, two or three prototypes in parallel
10. Migration plan and risks
11. Open USER questions

---

## 1. Summary

**Today.** The question "can this line of casts be paid, and how?" is answered by about fifteen
separate pieces of code. Each one approximates a different part of the real payment:
- flat and colour-blind pool counts;
- colour-presence and Hall-matching gates;
- same-turn credits;
- three families of sequential "walks";
- three cast-order deciders;
- a whole-phase batch prepay;
- a per-cast greedy payer with about fifteen hold/reserve rungs;
- a complete per-cast backtracker;
- a line-keep repair rung that calls the mana oracle's minimal-payment table;
- four separate memos.

Each mana-oracle defect class is a disagreement between two of these:
- **ENUM-GAP**: a gate or walk refuses what the payer pays.
- **APPLY-DROP**: a per-cast payer strands a later cast in the line.
- **APPLY-DROP-ORDER**: the order decider keeps an order that does not pay.

Every fix so far has made one approximation agree with another, and each such fix has opened another
disagreement. The most recent Sea Creatures fix shows the pattern:
- It made the walks bind the applier's line context, at **+23% to +57% CPU**.
- That opened a memo-key gap: 62 refused-but-payable verdicts on 64 Sea games.
- A walk upper bound was found refusing payable walks: 836 on 64 EDF games.

28 of the 69 gated decks are mana-clean after about six weeks of work.

**Proposal.** Recommendation (§5): **one exact payment solver over a resource-over-time model, used by
every caller, and the applier executes the solver's payment instead of re-deciding it.** This is
option A. Its parts:
- **Model.** Sources, conversions, one-shots and untaps are resources with a time window. The line's
  casts and activations are demands at steps.
- **Algorithm.** Most of the model is a max-flow problem. The few mechanics that are not flow (filter
  modes, a land Aura host tapped before versus after its Aura, a scaling source's tap time, a few
  all-of-one-colour sources) become a small, exact, bounded choice search with a flow relaxation as
  its bound.
- **One memo.** Its key is the serialized model itself, so whatever the solver reads is in the key by
  construction.
- **Tapping is never a game-tree branch.** Cast order, Aura hosts and chosen colours stay searched
  plan variants, as they are today. Choosing among valid payments uses a fixed objective under the
  standing mana-payment exemption. That objective is an open USER question.

**Why this converges.** Every miss becomes one of two kinds, and both are mechanically detected and
localised:
- The model disagrees with the engine's rules for one mechanic. The certificate replay catches a false
  "payable"; the oracle catches a false "unpayable".
- The choice search lacks a choice point.

Either kind is fixed in one place. No second approximation needs to be made to agree.

**What it gives up.**
- It adds a second model of card effects, the resource model's per-mechanic effect functions. This is
  the main risk, and the spike measures it directly.
- It moves ground truth (GT) on most decks.
- The per-call cost is unmeasured. Section 8 gives estimates and the reasoning behind them; the spike
  measures them.

**The spike (§9).**
- First build **one shared harness**:
  - a query/verdict interface;
  - shadow hooks inside the existing oracle audit and at today's payability sites;
  - a **certificate checker** that replays any "payable" verdict through the engine's own scripted-pay
    route;
  - per-site CPU timers;
  - one pooled driver and report.
- Then build **two prototypes in parallel**, with an optional third as a diagnostic baseline:
  - **A**, the resource-time solver;
  - **D**, a complete line search built on the engine's own apply and the oracle's minimal-payment
    table ("no second model");
  - optionally **B-min**, "the enumerator asks today's payer".
- They are compared on the same decisions from Sea Creatures, Eldrazi Displacer Flicker, Jumbo Cactuar,
  Elves, NivMizzetCombo and Accomplished Alchemist.
- Each prototype's report groups its residual misses by root cause, with a rough fix size per group.
  The decision is based on how **fixable** each prototype is, not on a performance threshold.
  Performance is measured and reported for the USER to decide.

---

## 2. The problem

### 2.1 Evidence

| Fact | Source |
|---|---|
| 28 of 69 gated decks are mana-clean (the latest run is clean on at least 5,000 fresh games). 4 decks were never run; Extra Turns is parked (about 1,000-plan menus make the oracle intractable). | `test/mana_clean.json`, `scripts/mana_clean.py status` |
| Sea Creatures took 16 recorded oracle runs over weeks. The latest official blocks: 128000–132999 had 8 issues; 133000–137999 had 1 (ENUM-GAP 30137005 T6). | `test/mana_clean.json`, `docs/design/handoff-mana-chain-to-claude-2026-11-17.md` |
| The latest Sea ENUM-GAP fix (`MTG_WALK_LINE_SEQ`, `MTG_SPWF_LINE_HOLD`, branch `wip/sea-enumgap-20261209`) makes the payability walks bind the applier's line sequence and Aura-host scopes. First build: Sea +55%, EDF +76%, Jumbo +92% CPU. After three rounds of exact cuts: **Sea +22.7%, EDF +46.9%, Jumbo +56.9%**, Alchemist +11.9%, Beasts +3.5%. About 98% of retried walks stay refused, and a retry costs 3–6x a plain walk. | `docs/design/sea-enumgap-walk-retry-cost.md` (on that branch), commits 522f23d8d, e78b98beb, d515e7e86 |
| The fix opened a memo-key gap. The cross-enumeration walk memo (SPSX) key lacks `InRolloutPlayout()`. `MTG_SPS_XMEMO_VERIFY=1` on 64 Sea games found 62 refused-but-payable verdicts. | same; `wip/sea-walk-sound-20261209` |
| A walk upper bound (`MTG_LINE_KEEP_SEQ_WALK_BOUND`) refuses payable walks: 25 "firing" walks in the first census and 836 on 64 EDF games in the later one. | same |
| There are 83 `docs/design` files with `mana` or `pay` in the name. 222 match by name or mention mana/payment at least 25 times. | `ls`/`grep` count, 2026-12-10 |
| The oracle is expensive on the hard decks, and mostly gives no verdict there. CPU per game with the oracle on (`ms_on / games`): Sea 0.7 s, Jumbo 1.5 s, Niv 16.8 s, Elves 50 s, EDF 161 s, Alchemist 177 s. On EDF, 229,236 of 670,720 issues are CAPPED-DECISION and 356,311 are UNMODELED. Niv has 314,441 CAPPED-DECISION; Alchemist 181,311; Elves 21,748. | `test/mana_clean.json` latest runs |

### 2.2 Inventory: every place in `src/` that decides payability or chooses a payment

Line numbers are for HEAD f795a00c2 of `phase-1-2-deck-analyzer`. "Walk" means a real sequential payment
on a scratch copy of the board through the engine's payer.

**A. Enumerator supply gates.** These decide which subsets of candidate actions reach the menu. Both
`Solve::consider` (TurnSolver.cpp:69886; the d0 and horizon playout pick) and `EnumeratePlansCore`
(TurnSolver.cpp:94192; the search menu) run this chain.

| Function (file:line) | Question it answers | What it approximates or omits |
|---|---|---|
| `AvailableManaPool` / `BuildNonCreaturePool` (ManaPayment.h:578) | The board plus float, as one flat pool | Every multi-colour source becomes one `wild` unit. Conversions are booked net. Side counters: `wild_c`, `wild_phantom`, `wild_conv`, `snow_units`. |
| `ManaPool::CanPay` / `CanPayFlat` (core/ManaPool.h:86/100) | Total count plus per-colour pips, with `wild` covering any shortfall | Colour-blind for multi-colour sources. Hybrids expanded 2^h. No Phyrexian (pre-stripped into variants). |
| `BigOnlySubsetPayable`, `SubtypeOnlySubsetPayable` (TurnSolver.cpp:22763/22854) | Restricted-mana splits | Split pools only |
| Same-turn credits: `SequencedRitualCredit`, `ColourExactRitualCredit`, `SameTurnReducerGenericCredit`, `SameTurnAffinityGenericCredit`, rock/mint/land-put/sac-fodder credits, `CostReframe` | Credit in-subset producers and reducers | Rituals are credited as wild. Reducer credit assumes the reducer resolves first. Each credit is all-or-nothing. |
| `ComputeAvailableColors` + `SubsetPayable` (9201/9420) | Presence: does some untapped source make each demanded colour? | Ignores count, contention and filter yield. Widened by domain, in-hand land Auras and floats. |
| `ColorFeasibility::Payable` / `HallFeasible` (ManaPayment.cpp:9661; `MTG_COLOR_EXACT`) | Count-exact colour assignment by Hall's condition over 31 colour sets | A necessary condition only. Over-approximates Karoos, domain sources and conversions. Disabled on a board with a scaled land. Generic and {C} are not modelled. |
| `aura_exact` re-gate (TurnSolver.cpp 69760–69790) | Re-asks presence and Hall without the in-hand Aura credit | Four default-ON flags |
| `exec_feas_rescues` (96534), `range_rescue` (70546), filter-board rescue (70611 / 96949–97000), `SacFodderSubsetOrderPays` (ManaPayment.h:465), `SubsetSpendsUnneededSacForMana` (13103), `DropProvablyUnpayablePlans` (79899) | Rescue a gate-rejected subset with a walk, or drop a provably unpayable one | Domain-gated by mechanic. Two filter cases are admitted *unwalked* on an optimistic total. |
| Solve mana-verdict cache (69649) | Reuse a verdict across mana-inert bits | One entry |

**B. Payability walks** (TurnSolver.cpp). None of these charge search units.

| Function (line) | What it walks | Omits | Memo |
|---|---|---|---|
| `SubsetPayableWithFilters(Impl)` (12901/12521), `…InPlace` (13038) | One fixed order: producers first, then each cast through `TapForCostDirect` | No line hold of its own at HEAD; other orders | `paymemo::Probe(SPWF)` |
| `SubsetPayableAsExecuted` (13021) | Binds the line, runs `BatchPrepayMainCasts`, then the in-place walk | — | none |
| `SubsetPayableSequential` → `SpsCrossEnumMemo` → `…Body`/`…Impl`/`…Tail` (15223–15829) | Rank order, then the decider's order, then the unlock-order search, then the human untapper hoist | **Refuses SacForMana, Suspend and activations outright** ("unmodelled kind") | SPSX (game-scoped) + `paymemo::Probe(SPS)` |
| `SeqWalkFixedOrder` (14045) | The core sequential walk. Per cast: live cost, Aura host hold, `TapForCostDirect`, ritual float, land-Aura bonus, unlock equips | At HEAD it does not bind `LineSeqScope` or the host scopes; that is the ENUM-GAP fix | `paymemo::AuraHoldProbe` |
| `UnlockOrderSearch` / `…Tree` (15712/15640) | All permutations of cast *classes*, nearest first, with prefix pruning | **Exhaustive only up to 7 casts; beyond that, single-move neighbours** | DFS prefix memo |
| `OrderPaysSequentially`, `OrderPrepaysWholeTurn` (~16068/16037) | A given order, sequentially or by whole-turn prepay | Unmodelled kinds count as false | OPS / OPWT probes |
| `SpwfProvablySupplyShort`, `SeqWalkProvablyShort`, `LineSeqRestAmountBound` | Supply upper bounds that skip a walk | Not applied to several kinds. The latter is the bound found refusing payable walks. | — |

**C. Order deciders** (ManaPayment.cpp). These choose the order in which the applier and executor
realise a plan.

| Function (line) | What it does | Omits |
|---|---|---|
| `FirstUnpayablePos` (6676), `PoAnyOrderPays` (6646) | Aggregate-pool walk: `CanPay`, then `PayFromPool`, crediting cast output | Aggregate, colour-blind `wild`; generic spent before colour; no live costs |
| `ExactOrderWalkImpl` (7034) and friends | The above plus positional reducers, graveyard rituals, impulse float, every Aura-host release order | Same aggregate pool |
| `PayableCastOrderCoreImpl` (7888) / `ApplyPayableCastOrder(At)` (8670/8707) | Keep the given order if it projects as payable; otherwise hoist a maker; otherwise the nearest payable permutation | **Domain-gated** (only orders with certain producers). Exhaustive only up to 7 casts. |
| Provider `ArrangeCastOrder` / `CastOrderRank` (DecisionProvider.h:1854/1927) | The deck's user-owned cast order | — |

**D. The payer**, where sources are actually chosen. Applier and executor both funnel here.

| Layer (ManaPayment.cpp unless noted) | Role |
|---|---|
| `TapForCostShared` (15937) | Entry point: unseen-closer keep, owed-float keep, up to ~15 trial-then-commit rungs on scratch copies, on-demand sacrifice cracks, the oracle's `ScriptedPay` hook, `PayRefineAfter` → `manaoracle::RefinePayment` |
| `TapForCostSharedCore` (14486) | Outermost hold-outs: `RampFeedRouteRepay`, `HasteKeepUnits`, `AnyFilterFeedRouteHold`, `ScaledLandRouteHold`, `ProviderHoldUp*`, and **`LineReducerKeepHold`** (12781), the line-keep rung. If the greedy strands the rest of the line, it re-pays holding sources out, or takes the first keeping option of `manaoracle::MinimalPayments` (capped at 64 options). Its judge is the backtracker on the summed bill, or an in-order walk of the rest of the line: a walk nested inside a payment nested inside a walk. |
| `TapForCostSharedImpl` (18402) | Fail-fast bound, then the reservation ladder (`ActLineHoldMask`, `ScarceColorHoldMask`, `OneShotHoldMask`, `PayloadReserveMask`, …) |
| `TapForCostSharedOnceImpl` (1962) | Per-pip greedy (float first, then sources ranked by provider `ManaSourceRank`). On failure, the backtracker; then `PayShrink`. |
| `TapForCostBacktrack` (SpellEffects.cpp:6942) | **Complete per-cast DFS** over sources, ordered and pruned by a max-flow oracle (`TapFlowInfeasible`, SpellEffects.cpp:3676). Fail memo only when there are at most 64 sources. |
| `g_mana_cache` (SpellEffects.cpp:6140) | Memo of the batch-prepay solve; 128-bit source-config key |
| `BatchPrepayMainCasts` (TurnSolver.cpp:74714), `LineJointPrepayCore` (79275) | Whole-phase joint prepay into the float; many declines |
| `payroll::TryRescue` (`MTG_PAY_ROLLBACK`, default OFF) | Retroactive one-swap repair |
| `manaoracle::PlanPaymentScript` (`MTG_REAL_PAY_SCRIPT`) | The executor may replay a dominating oracle payment script |

**E. Applier and executor.**
- `ApplyPlanDirect` (TurnSolver.cpp:80335) is the applier.
- `AIEngine::TakeTurn` / `CastSpellFromHand` (AIEngine.cpp ~9155) is the executor, its lockstep twin.
- Each binds the line scopes, runs `BatchPrepayMainCasts`, reorders with `ApplyPayableCastOrder`, and
  pays each cast through the payer. A cast that fails is **dropped**.
- Each has its own pre-pass for SacForMana, suspend and convoke.

**F. The oracle's own model** (ManaOracle.cpp). `BuildSources` (1702) and `MinimalPayments`
(ManaOracle.h:364) form the complete per-payment model: typed units, folded identical sources, fed
conversions. It is reused in play by the line-keep rung and `RefinePayment`.

**Where they disagree** (mechanism, then the class it produces):
1. Gates admit what no payment realises (colour-optimistic `wild`, reducer optimism, unwalked filter
   admits) → PHANTOM / APPLY-DROP.
2. Gates and walks refuse what the payer pays, because walks try fewer orders, refuse unmodelled kinds,
   or bind different line scopes from the applier → ENUM-GAP.
3. The decider projects with an aggregate pool and a domain gate, so it keeps an order that does not
   pay → APPLY-DROP-ORDER.
4. The per-cast payer is not line-complete, so it strands later casts → APPLY-DROP. The line-keep rung
   is the patch.

The oracle's class definitions (`scripts/mana_oracle.py`:41–64; ManaOracle.cpp:415):
- **ENUM-GAP**: *"a mana gate kept this plan off the menu, yet an order and payment realise it,
  reaching a board no menu entry reaches."*
- **APPLY-DROP**: *"the menu offers the plan; the engine's payment drops an action that a legal payment
  pays"*, in the same order.
- **APPLY-DROP-ORDER**: *"as APPLY-DROP, but the payable realisation needs a different cast order."*
- **DOMINATED-CREATURE / ONESHOT / HASTE / OTHER** (failing) and **DOMINATED-LIFE** (disclosed only):
  another payment of the same plan keeps a resource the engine's payment spends.

### 2.3 Cost structure of the current approach

Each step below multiplies the cost of the one before it:
1. The enumerator's odometer over **subsets**.
2. Each subset that a gate rejects runs one or more **walks**. Each walk is a `GameState` copy plus k
   sequential payments.
3. Each walk may run the **order search** (up to 7! leaves).
4. Each payment runs **rungs**, each on a scratch copy, then the greedy, then the **backtracker** (DFS
   over sources).
5. The line-keep rung runs **`MinimalPayments`** (up to 64 options), and judges each option with a
   **rest-of-line walk**.

Measured costs:
- `TapForCostShared` is 38% of a slow EDF game. The `kPay` work counter is 19.6% of fitted cost.
- On Snow, `mana_pay` is 41.5% of a heavy game: 215.9M payment calls, the greedy about 12%, the cache-key
  wrapper 3.57%, the recursive DFS only 1.05% (`snow-payment-solver-cost.md`).
- On Jumbo g49 (33.1 s), the line-keep rung takes 15.3 s, of which 12.4 s is 328,747 walk-mode searches
  at about 38 µs each. `LineReducerKeepHold` is 42.9% inclusive, and `GameState` copies are about 20%.

**The cost is call volume times per-call overhead (copies, rungs, keys). It is not search depth.**

---

## 3. The mana mechanics the decks actually use

This section covers all 75 shipping decklists (933 unique cards), read from `src/cards/data/cards.json`
`parameters`. It is grouped by how a resource-time solver models each mechanic. "Flow" means the
mechanic is an edge or capacity in a bipartite or max-flow network. "Choice" means a small exact
enumeration around the flow. "Objective" means it affects only which valid payment is preferred.
"Line" means the plan supplies it as a pinned step or variant.

| Model class | Mechanics (param keys) | Decks (count) |
|---|---|---|
| **Flow: plain units** | Basics, duals, untapped lands (`produces`); ETB-tapped lands (`enters_tapped`); Karoos (`etb_bounce_land`, `produces_amount 2`: two units of *fixed* colours); rocks (`mana_rock`); dorks (`template:"mana_dork"`, summoning sickness = not available) | ~all |
| **Flow: per-unit edge restrictions** | Creature-only and subtype-only colours (`colored_creature_only`, `mana_only_subtype(_abilities)`, `creature_mana_only`: Cavern, Unclaimed Territory, Secluded Courtyard, Ziggurat, Sliver Hive, Haven, Voldaren Estate, Giada, Smokebraider, Somberwald Sage); snow (`{S}` pips, snow sources); `{C}` pips (Displacer `blink_cost {2}{C}`); hybrid pips (15 cards) | 19 restricted; Snow; EDF |
| **Flow: time windows** (a source exists only after step j) | Rocks, dorks with haste, and lands played mid-line; Treasure makers (`etb_creates_treasures`, `creates_treasures`); rituals (`ritual_floating_mana`: a float available after step j); land-put ramp (Nature's Lore, Three Visits) | most |
| **Flow: shared capacity nodes** | A `{T}` ability that competes with mana (Niv-Mizzet `tap_draw_cost`, Mutavault, Maze's End, Westvale): the step consumes the permanent's tap. Convoke (`convoke`): creatures are restricted sources for that spell. Energy (Aether Hub `energy_per_colored_tap`): one shared capacity node. Single-event untaps (Peregrine Drake `etb_untap_lands 5`, Cloud of Faeries, Wirewood Lodge, Staff, Crab Umbra, Amulet): an extra capacity of 1 on the chosen lands or creatures after step j. | EDF, AA, Jumbo, Elves, Selesnya, Wellwisher, Niv, Maze's End, Melira Pod, CMC Burn, Slivers, Vampires |
| **Choice: exclusive tap windows** | Land Auras (`is_land_aura`, `land_aura_extra_mana`; Wild Growth, Overgrowth, Utopia Sprawl, Fertile Ground, Trace of Abundance): the host taps *before* the Aura (base yield) or *after* it (base + extra), not both, unless untapped. Arbor Elf / Voyaging Satyr (`mana_requires_land_subtype` + `untap_target_land`): a re-tap of a Forest's whole bundle. | Sea, EDF, Jumbo, AA, Beasts, Bruna, Enchanted Evening, Fungus |
| **Choice: conversions (gain edges)** | Filter lands (`is_filter`: {hybrid},{T} → two units of a pair); ramp filters (`ramp_filter`, Izzet Signet: {1},{T} → two); any-colour filters (`any_color_filter`, Astrolabe `filter_no_free_colorless`); feeder-scaled lands (`mana_per_creature_feeder_generic 2`: Nykthos, Three Tree City, Baldur's Gate) | 13 filter decks; Beasts, Goblins, Merfolk Turns, Maze's End |
| **Choice: one colour for all units** | Lotus Bloom and sacrifice lands (`sac_for_mana_amount` with a colour); Somberwald Sage (3 of one colour); Gemstone Mine-style any-colour counters. Utopia Sprawl and Coldsteel Heart colours are **pinned** (Line, below). | Dragonstorm, Shadowborn, Storage Lands, Worldfire, Boars, Bruna |
| **Choice: yield depends on when tapped** | Scaling sources (`mana_per_creature_subtype`, Priest of Titania, Archdruid, Marwyn `mana_per_own_power`, Overgrown Battlement, `domain_mana`, Nykthos `mana_per_devotion`, Reflecting Pool `reflecting`); Accomplished Alchemist (`mana_per_life_gained`); Rite of Flame (`ritual_float_gy_self_bonus`); land-tap amplifiers that arrive mid-line (Vernal Bloom, Nissa, Gauntlet, Brightcap Badger `granted_tap_mana_subtypes`) | Elves, Selesnya, Stompy, Wellwisher, Walls, AA, Five Colour, Beasts, Gods, Hinata, Creature Giving, Prevent Damage, Hydras, Fungus, Dragonstorm |
| **Forward pass: costs as a function of the prefix** | Subtype, colour and chosen-type reducers (`reduces_spell_subtype`, `reduces_spell_color`, `reduces_subtype_colored_cost`); dynamic reducers (`cost_less_per_creature_on_battlefield`, `cost_less_per_basic_land_type`, `hinata_cost_reducer`, `cost_less_per_cycle_or_discard`, `cost_less_per_opponent_noncombat_damage`, Training Grounds `reduces_creature_activation` with a floor); affinity (`affinity_for_subtype`); equip discounts | 23 |
| **Objective only** | Pain and life faces (`tap_self_damage`, painland painless `{C}` face, `tap_is_life_payment`); depletion and storage counters (`enters_tapped_with_depletion`, `storage_land`); Treasure and sacrifice-fodder bodies (`sac_outlet_add_mana_amount`); haste-tagged mana (Generator Servant `sac_for_mana_grants_haste`); attack-capable creatures; Grove drip (`tap_opponent_lifegain`); Manabarbs | many |
| **Line (pinned by the plan, not chosen by the solver)** | X (`chosen_x`), kicker / multikicker / squad, Phyrexian life variants, alternative costs (spectacle, evoke, emerge, madness, surge, suspend, flashback), Aura host and Utopia Sprawl colour (already a searched `EtbChoiceCandidates` fan, `DecisionProvider.h`:3880), `SacForMana` activations of Generator Servant (searched today), optional triggered payments (Leaf-Crowned Visionary, Emiel, Lorthos, Militia's Pride) | — |
| **Across phases** | Retained mana (`kruphix_banks_mana`, Omnath `retains_unspent_green_mana`); end-step and upkeep untaps (Wilderness Reclamation, Awakening); attack-time untaps (Raggadragga, Jorn) | Keep Mana, Gods, Boars, Snow |

**The hard ones**, in rough order of difficulty:

1. **Untap and blink loops**: EDF (Peregrine Drake and Cloud of Faeries blinked by Displacer `{2}{C}` and
   Emiel), and Alchemist (Staff of Domination, Crab Umbra, Seedcradle Witch on an Alchemist that taps
   for X).
   - Within one line, each blink or untap is a separate step, so each is a single-event capacity. That
     is flow-representable.
   - The difficulty is the *number* of steps the plan enumerates, not the model.
2. **Land Auras with re-tap untaps**: Sea, Jumbo, EDF, AA.
   - Host-coupled yield, Aura stacking, and an exclusive before/after window per host.
   - Arbor Elf re-taps the whole bundle.
3. **Scaling yields the line changes**: Elves, AA, Five Colour, Beasts. A choice of tap time per
   scaling source.
4. **Conversions**: Niv's Signet feeding Signet feeding Servant, Treasure Hunt, Hinata. Gain edges,
   which are not plain flow.
5. **Restricted and tagged mana**: 19 decks; Niv's haste tag; Snow's `{S}`; EDF's `{C}` and energy. These
   are all flow edges or objective terms. They are easy in a flow model and hard in a count model.
6. **Dynamic cost reducers whose input the payment itself changes**: convoke versus tapping for mana;
   Hollow One counting cycles; Phyrexian life versus Shadow of Mortality. They are rare. The model
   flags them UNMODELED until they are needed.
7. **Across-phase retention**: Keep Mana, Gods. Out of the first version; treated as an initial float.

**Not present in any shipping deck**: Lotus Petal, Black Lotus, Moxen, Spirit Guides, Eldrazi Spawn or
Scion, delve, improvise.

The decks with the hard mechanics (EDF, AA, Niv, Elves, Melira Pod, Hinata, Snow, Blood Sun, Maze's End,
Hydras) are almost exactly the decks whose oracle runs are dominated by CAPPED-DECISION or UNMODELED.

---

## 4. What earlier design docs decided

| Doc | Decision | Why | What it means for a unified solver |
|---|---|---|---|
| `exact-mana-enumeration.md` | DEFERRED 2026-07-29: a Pareto frontier of achievable pools per decision, replacing `wild` | The affordability lookup is only 0.44% (treasure_hunt d3), 1.36% (Hinata2 d5) and 0.52% (Dragonstorm d5) of runtime, against 8.2%, 9.1% and 3.0% for all mana code. *"No richer precomputation can beat 0.5%."* It is still worth doing for correctness and deleted code. | Exactness is cheap at the lookup. The value is correctness and deletion. Time 0 only; nothing mid-line. |
| `colour-blind-subset-affordability.md` | ADOPTED `MTG_COLOR_EXACT` (Hall matching), 2026-08-18 | Fixed Anti-Lifegain 14/876 → 0/863 drops. Held-out −0.37 over 144 keys. Surfaced the Karoo {U}{U} rules bug. | A matching core works and was sound in practice (0 false rejects over 34,733 FiveColour rejections). Conversions and sequencing were never made exact. |
| `color-aware-subset-mana-gate.md` | DEFERRED; superseded by the above | A same-turn rock is credited to the total before it exists | A rock is a resource with a time window |
| `mana-affordability-arc-handoff.md` | Its "LAW": the enumerator may be optimistic, `Solve::consider` must be honest | Tightening the enumerator cost Dragonstorm 6 of 8 held-out keys. *"'unpayable as stated' is NOT 'unreachable.'"* | A prefilter must be a relaxation. Removing PHANTOM plans can move play (§10). |
| `flow-guided-tap-order.md` | PARKED, `MTG_FLOW_ORDER` OFF | Nodes fell 13.6x on FiveColour but runtime moved only about 1%; play was worse (+0.0412) | Max-flow already exists and is exact for infeasibility. *Which* flow assignment you pick is a play decision, so the objective matters. |
| `mana-prune-tight-bounds.md` | The flow oracle made unconditional (0% bail) | *"the tap backtracker is roughly 1% of engine cost"* | A flow model already covers most source shapes. Filters credited gross; *"the tempting net-1 model is unsound."* |
| `snow-payment-solver-cost.md` | Byte-identical cuts only | Cost is call volume and per-call overhead, not depth | The solver must be cheap per query and called less often |
| `mana-source-reservation.md` | Per-payment reservation regressed; whole-turn batch prepay adopted. A searched tap mode (`TapReserve`) measured **3.08x search time for +0.1001 worse play**. | *"a tap choice … happens on essentially every payment, so the branch multiplies the whole tree."* | The strongest evidence that **tapping must never be a game-tree branch** |
| `main2-aware-mana-choice.md` | Superseded by `MTG_M2_PAYLOAD_RESERVE` (a reserve for the best main-2 payload) | It warned *"Do not reach for a full joint m1+m2 solver"* (a scoping choice) | Phase 1 of the solver takes a main-2 reserve as an extra demand |
| `mana-order-and-reserve-overhaul.md` | ADOPTED: 15 levers, static `ManaSourceRank`, hold classes | *"No static rank satisfies both; which sources pay is whole-turn-context-dependent."* Its lesson: honest accounting, never admission gates. | The levers are a hand-built whole-turn optimiser. A real objective replaces them. |
| `lump-mana-sources-as-payment-sources.md` | ADOPTED `MTG_TREASURE_PAY_SOURCE` (1.47x faster); `MTG_SAC_COLOR_FOLD` only for amount ≥ 2 | Folding Treasure colours lost because *"a sequential greedy cannot coordinate colour across 9 sources"*. The source predicate was open-coded in about 10 places. | Colour belongs inside matching. A Lotus is "N of one chosen colour", a third shape. USER: *"It should be on everywhere or off everywhere."* |
| `sac-mana-outlet-as-deferred-source.md`, `sac-for-mana-on-demand.md` | ADOPTED. Sacrifice for mana is on demand, minimal, a last resort. | USER: *"it should be on-demand and only done that way"*. Supply had to be added to six pool builders. | An objective term ("use one-shots last"), and one model instead of six |
| `mana-completeness-oracle.md`, `mana-clean-gate.md` | The oracle is the acceptance test. Its refine (`MTG_PAY_REFINE`) was adopted at about 6–10% wall. | USER: *"what I want to make sure is that the search never misses an option due to mana, even if we largely use heuristics."* | The acceptance test for any redesign. Oracle-on/off identity must hold. |
| `tap-backtrack-blowup.md`, `tap-backtrack-n64-gate-counts-the-wrong-thing.md` | Fixed: identical-source fold; gate on source count, not board size | A 14-hour backtracker game | Fold identical sources as counts; index by source |
| `mana-cache-expansion.md` | Adopted, with four later key holes fixed | Each hole was an input the key did not hash | "One memo" must key on everything the solver reads (§6.5) |
| `mana-payment-rollback.md` | Built, default OFF | 0 of 689 EDF APPLY-DROPs were rescued by a one-swap repair | Repairing a per-cast greedy does not reach line completeness |
| `enumeration-feasibility-via-executor.md` | Scratch-apply gate rejected | Smoke went from 143 s to wedged past 270 s. USER: *"NOTHING slow may live in the rollout."* | Option B's cost risk, measured |
| `fivecolour-payment-query-fold.md` | A payment fold not built | Frontier size and key collapse were too small to matter for speed | Speed is not the selling point |
| `restricted-mana-rank.md`, `feed-aware-tap-choice.md` | Adopted ranks / reroutes | *"The joint assignment … exists, but the greedy settles one pip at a time"* | Textbook min-cost matching cases |

Standing USER rulings that constrain any design (verbatim):
- *"we can't afford to branch on mana decisions"* (2026-08-17).
- *"Lotus colour guess should not be a new branch … We spend it when we need it targeting the most
  relevant colour"* (2026-10-31).
- *"I would use more hedge rules rather than actual clairvoyance in the mana engine"* (2026-11-03).
- *"We want the mana payment to be as close to fully reliable as possible."*

The no-greedy rule's standing exemption covers mana payment. Aura host and Utopia Sprawl colour are
already searched plan variants. Their candidate sets may be restricted by the provider; they may not be
collapsed to one option the search did not branch on.

---

## 5. Redesign options compared

Each option is judged on six things: its chance of converging to mana-clean on all decks, what it gives
up in play quality, its expected performance, (a) where a residual miss gets fixed, (b) how a new mechanic
is added, and (c) what its spike report must show.

### 5.1 Why the current design does not converge (the flexibility baseline)

Take the three worked examples. Count the places that encode each one today. Line counts are from
`grep -E` over `src/`.

**Land Auras.** About 700 source lines across 14 files. Named sites that each had to learn them:
- `AvailableManaPool`;
- `PendingLandAuraColorMask` (presence);
- Hall feasibility;
- the `aura_exact` re-gate (four flags);
- the SPWF producer pass and host reserve;
- `SeqWalkFixedOrder`'s host hold (`AuraHostHoldKeepsLine` + `AURA_HOLD_MEMO`);
- the PO walk's held hosts (`MTG_PO_LAND_AURA_HOLD`);
- `ExactOrderWalk`'s host release orders;
- the decider's domain gate (`MTG_PO_LAND_AURA_DOMAIN`);
- the EDF range rescue;
- the EF rescue (`MTG_SEQ_LAND_AURA`);
- the payer's host scopes (`ScarceHeldOnlyScope`, `PayReservedHostScope`);
- the line-keep rung's host gates (`MTG_LINE_KEEP_CRIT_HOST_FLOAT`, `MTG_LINE_KEEP_SEQ_WALK_HOST_GATE`);
- the oracle's `BuildSources`.

That is **about 14 sites**. The latest Sea defect was that two of them (the walks and the applier) bound
different host scopes.

**Filter lands and conversions.** 236 lines across 11 files. Sites:
- `wild_conv` in the pool;
- Hall's gross credit and `FilterFeedDeduction`;
- the SPWF filter rescue and its two unwalked admits;
- the PO walk's ramp-filter feed hold;
- `RampFeedRouteRepay`, `AnyFilterFeedRouteHold`, `MTG_FEED_FILTER_FIRST` in the payer;
- the backtracker's feed-alt pass;
- the mana cache's feed-alt key bit;
- the flow oracle's gross credit;
- the oracle's feed units.

That is **about 10 sites**.

**Utopia Sprawl's chosen colour.** 250 lines across 14 files:
- the colour lock (`MTG_ETB_COLOR_LOCK`);
- the ETB choice fan;
- Hall's chosen-colour credit;
- the presence mask;
- the bonus-colour function;
- the provider's `EtbChosenColor`.

Each new mechanic must be taught to every approximation, and every pair of approximations must then
agree. A fix in one site is a new disagreement with the others. That is the inflexibility the USER
named.

### 5.2 Option A: one exact resource-time solver used by every caller (RECOMMENDED)

**Shape.**
- The model is built once per board. It is queried per line with the steps in order, and returns
  payable or not plus a concrete payment (the **certificate**).
- The enumerator's gates, the walks, the order deciders and the payer all call it.
- **The applier and executor execute the certificate** through the engine's existing scripted-tap route
  (`ApplyHumanPreTap` / `manaoracle::PerformPayTaps`, which the oracle and `MTG_REAL_PAY_SCRIPT` already
  use). They do not re-decide payment.
- Details are in §6.

**Chance of convergence: HIGH**, conditional on the effect model being kept in one place.
- Enumerator and applier agree by construction, because they make the same call. ENUM-GAP-versus-payer
  and APPLY-DROP-versus-enumerator become impossible.
- APPLY-DROP-ORDER becomes impossible when the solver's order search is exact over the steps that
  matter (§6.3).
- DOMINATED-* goes away to the extent the objective covers the oracle's dominance axes.
- What remains is model-versus-engine disagreement. It is detected two ways:
  - every "payable" certificate is replayed by the engine (the spike checks this every time; production
    checks it in a debug mode);
  - every "unpayable" is compared with the oracle.

**What it gives up in play quality.**
- In principle, nothing: it pays every line some payment pays, within its modelled scope.
- In practice:
  1. The **objective** is a fixed rule, under the same exemption as today's `ManaSourceRank`. It could
     pick a worse valid payment than today's 15 levers in some spots, until it is tuned.
  2. **PHANTOM plans disappear from the menu.** These are plans that no payment realises, which the
     applier currently realises with a drop. The arc LAW doc showed optimism could carry value.
     Measure it; §10.
  3. Whatever the model marks UNMODELED falls back to the current path until it is modelled.

**Performance.** §8. Per-query cost is estimated at single-digit microseconds for typical boards, against
about 38 µs for one walk today. Choice-heavy boards (EDF, AA) are the unknown. The spike measures both.

**(a) Where a residual miss is fixed.**
- A false "payable" (certificate fails to replay) is fixed in **one mechanic's effect or constraint
  function** in the model.
- A false "unpayable" (the oracle pays) is fixed by **one missing choice point or edge**.
- Both are local to the model. Neither requires another approximation to agree.

**(b) Adding a mechanic.** Each mechanic is one `Resource` or `Event` kind: an effect function (what it
adds or changes, and from which step) and, only if it is not flow, a choice-point kind.
- *Land Aura*: an event "host h yields +e of colours c from step j". The shared "exclusive tap window"
  choice kind (before j / after j) applies to it. Untappers reuse the same window machinery.
- *Filter land*: a conversion resource. One choice kind ("which pair, or unused") around the flow; its
  input is a demand node, its output is a timed supply.
- *Utopia Sprawl colour*: **no new code**. The colour is already a pinned plan variant, so the event's
  colour set is `{chosen}`.

Compare about 14 / 10 / 6 sites today.

**(c) Spike report.** Residual misses grouped by mechanic and by kind:
- false-payable (with the failing certificate step);
- false-unpayable (with the oracle's paying script);
- UNMODELED (with the reason).

Each group gets a fix-size estimate (e.g. "one effect function, ~30 lines").

**Main risk.** The effect model is a second description of card effects beside the engine's apply. It is
limited to **mana-relevant** effects, derived from the same `CardParams`, and checked on every
certificate. But it *is* a model, and it can be wrong. The spike measures how often it is wrong, and
whether each wrong case is local.

### 5.3 Option B: one payer used everywhere; the enumerator offers only what that payer pays

**Shape.** Keep today's payer (greedy, rungs, backtracker, line-keep rung) as the single authority. Delete
every gate and walk. The enumerator admits a subset only if the payer, applied on a scratch copy exactly as
the applier would, pays every action (a generalised `SubsetPayableAsExecuted`). A cheap **relaxed**
prefilter (flat totals, Hall) may refuse first, because it is a sound relaxation of the payer's own rules.

**Chance of convergence: LOW for mana-clean; HIGH for "no disagreement".**
- The oracle measures *completeness*: is there any payment that realises this? It does not measure
  agreement. A plan the payer cannot pay but some payment can is still a miss. It stops being
  APPLY-DROP and becomes ENUM-GAP.
- So B removes the gate-versus-payer classes by construction but keeps every case where the payer is
  heuristic. Those are exactly what the line-keep rung, `MTG_PAY_ROLLBACK` (0 of 689 EDF rescues) and
  the ~15 rungs have been chasing.

**What it gives up.** Every line the greedy payer cannot find. Its completeness is bounded by a heuristic
payer.

**Performance.** One full scratch apply per subset that survives the prefilter. This is the measured
`enumeration-feasibility-via-executor.md` shape: smoke went from 143 s to wedged past 270 s, and the USER
ruled *"NOTHING slow may live in the rollout."* Rollout use would need the prefilter to remove almost all
subsets.

**(a) Where a residual miss is fixed.** In the payer's heuristic ladder: another rung or hold. That is the
route of the last six weeks. A heuristic payer is not made complete by local rules, which is why it did not
converge.

**(b) Adding a mechanic.** In the payer (one place) plus the prefilter. Simpler than today, but
line-awareness still needs the line-keep machinery.

**(c) Spike report.** B-min is cheap to build and **diagnostically valuable**. It splits today's residual
misses into "disagreement" (B-min fixes these) and "payer incompleteness" (B-min does not).

**Verdict.** Not recommended as the destination. Worth building as the optional third prototype for the
diagnostic split and as a cost baseline.

### 5.4 Option C: the Pareto-frontier achievable-pool precompute (`exact-mana-enumeration.md`)

**Shape.** Once per decision, compute the Pareto frontier of `ManaPool` vectors the untapped sources can
produce, filters included as conversion edges. A subset is affordable if and only if some frontier entry
dominates its cost.

**Chance of convergence: LOW on its own.**
- The frontier is exact for **time 0, order-free** payment.
- Every hard residual is time-dependent: mid-line rocks and Auras, untaps, reducers, scaling, rituals,
  Treasures made in the line. Those stay with the walks, so the walk-versus-payer disagreements stay too.
- It also models restriction tags only if the frontier vectors carry them.

**What it gives up.** Nothing, as a gate (it is a relaxation-to-exact at time 0). It just does not reach
the residuals.

**Performance.** Measured cheap: the lookup is under 1.4% of runtime today. Frontier size is about
#duals + 1.

**(a), (b).**
- A miss is fixed in the frontier build for time-0 mechanics, and in the walks for everything else (as
  today).
- Land Auras and filters fit at time 0 only. Sprawl's colour fits.

**Verdict.** It belongs **inside A** as one possible implementation of A's relaxed prefilter (time-0 pool
dominance), not as a destination. The spike measures it as A's prefilter. It needs no separate prototype.

### 5.5 Option D: complete line search on the engine's own apply ("no second model")

**Shape.** Promote the oracle's realisation machinery to the single payer.
- To realise a line, apply it with the engine (`TurnSolver::ApplyPlan`) and let the **engine's current
  payment go first**.
- If a step would fail (or would strand the rest, judged by the summed bill), backtrack. Depth-first,
  over that payment's `manaoracle::MinimalPayments` options and then over orders, re-applying with the
  script extended. This is exactly how the oracle's complete side works, but first-solution instead of
  all-outcomes.
- The enumerator asks the same search, with a sound relaxation as prefilter.
- The applier executes the found script.

**Chance of convergence: HIGH for correctness, UNCERTAIN for cost.**
- Effects come from the engine itself, so there is no model to disagree with, and the oracle cannot find
  a payment this misses unless a cap was hit. The two share `MinimalPayments`.
- But the oracle's own record on EDF, AA, Niv and Elves is CAPPED-DECISION. All-outcomes search is not
  first-solution search, but the per-payment branching factor is the same.

**What it gives up.**
- Nothing in completeness, except where a cap binds. Caps must be **priced** by the budget, never lossy
  at unlimited budget (CLAUDE.md completeness rule), so at a tight budget a line may go unfound.
- The objective: the engine's first payment wins unless it fails, so dominated payments remain unless
  `RefinePayment` (adopted) catches them.

**Performance.**
- The common case costs today's payer, since the first payment succeeds about 99% of the time (Snow: the
  greedy alone solves 77.4%; the backtracker most of the rest).
- The failure case costs full applies times options times orders. The line-keep rung already shows that
  shape: 38 µs per walk-mode search, 15.3 s of 33.1 s on Jumbo g49. Subsets refused today would all pay
  this cost in the enumerator.

**(a) Where a residual miss is fixed.** In `MinimalPayments` or the engine's apply, which are shared with
the oracle, so one fix serves both. Otherwise in the search bound.

**(b) Adding a mechanic.** Teach the engine's apply and `BuildSources` / `MinimalPayments`. The oracle
already needs exactly this. No extra sites.
- Land Aura, filter and Sprawl colour: already present in both.

**(c) Spike report.**
- Misses grouped by "cap hit", "`MinimalPayments` gap" or "order bound".
- The cost distribution of failure-case searches, by deck.

**Verdict.** The strongest alternative to A. It trades A's model risk for cost risk. **Prototype it in
parallel with A.** It is also the natural certificate source when the oracle is capped.

### 5.6 Option E: consolidate today's approximations onto one shared supply model

**Shape.** Keep the architecture: gates, walks, deciders, payer. Replace the six-plus open-coded pool
builders and source predicates with one shared supply model and one source predicate, so "who counts a
Treasure" lives in one place.

**Chance of convergence: LOW-MEDIUM.** It removes a class of disagreement (supply accounting), but the
structural ones remain:
- walks try fewer orders than exist;
- the per-cast payer is not line-complete;
- the decider uses an aggregate pool.

This is closest to the path of the last six weeks.

**Verdict.** Not prototyped. Most of its benefit is contained in A, whose model *is* that shared supply
model.

### 5.7 Comparison and recommendation

| | A: resource-time solver | B: one payer everywhere | C: frontier | D: engine-replay line search | E: consolidate |
|---|---|---|---|---|---|
| Converges to mana-clean | High, if the effect model stays local | Low; misses move to ENUM-GAP | Low alone | High, unless caps bind | Low-medium |
| Disagreement classes | Gone by construction; model-vs-engine remains, checked by certificate | Gone | Remain past time 0 | Gone; no second model | Fewer |
| Play-quality concession | A fixed objective (tunable); PHANTOM plans leave the menu | Every line the greedy misses | None as a gate | Capped lines at tight budget | As today |
| Performance | Estimated cheaper per query than a walk; choice-heavy boards unknown | Scratch apply per surviving subset (measured too slow in rollout) | Cheapest; partial | Today's cost when the first payment works; expensive on failures | About today |
| Where a miss is fixed | One effect or choice function | The payer's heuristic ladder | Frontier build or walks | `MinimalPayments` / apply / bounds | Shared model or a walk |
| Land Aura / filter / Sprawl colour | 1 event + shared window / 1 conversion kind / 0 | Payer + prefilter | Time 0 only | Already in engine and oracle | Shared model + every walk |
| Prototype | **Yes** | Optional diagnostic (B-min) | Inside A | **Yes** | No |

**Recommendation: A, with D prototyped in parallel. Optionally build B-min as the diagnostic baseline.**
- A is the only option that is both line-complete by design and cheap per query.
- Its one structural risk, the second effect model, is measurable and local, and the spike is built to
  measure exactly that.
- D is the hedge:
  - if A's model proves non-local (misses that need cross-cutting changes), D's "no second model"
    property wins, provided its failure-case cost can be priced;
  - if both prototypes are promising, D's certificates are the natural ground truth for the decisions
    where the oracle is CAPPED;
  - a hybrid is also possible: A answers, and D verifies when A says UNMODELED.

---

## 6. The recommended design: the resource-time solver (option A)

### 6.1 Rules basis

Five rules shape the model:
- Within one step or phase, mana produced by a mana ability stays in the pool until the end of that step
  or phase (CR 106.4, 500.4). Sources may therefore be tapped at any point in the phase and the mana spent
  later.
- A spell's total cost is locked before mana abilities are activated (CR 601.2f–h). Reducers that resolve
  earlier in the line change later steps' bills; nothing changes a bill mid-payment.
- Hybrid and Phyrexian pips: one of either colour, or the colour or 2 life (CR 107.4e–f; skill
  `mtg-rules.md` lines 59–60).
- A restriction on how mana may be spent stays with the mana (CR 106.6).
- A land tapped before an Aura enchants it produced its mana without the Aura. A land untapped later can
  tap again with whatever is attached then.

Consequences:
- Time matters only for (i) when a resource *exists* and (ii) which yield a tap gets. It does not matter
  for when a unit is spent.
- **A step that neither adds supply nor changes any cost or yield can be moved to the end of the phase
  without changing payability.** This is the order fold in §6.3.

### 6.2 The model

**Inputs.**
- The board (`GameState`, controller, phase).
- The **line**: an ordered list of steps. A step is a cast, activation, land play or `SacForMana`, with
  every plan pin: X, kicker, alternative cost, Aura host, chosen colour, convoke set, Phyrexian life.
- The floating pool, including restricted floats.
- A **reserve**: demands for after the line, such as `MTG_M2_PAYLOAD_RESERVE`'s main-2 payload or a
  provider hold.
- **Hard keeps**: permanents the plan must leave untapped, such as declared attackers or a `{T}`
  activation's source.

**Forward pass.** O(steps). For each step j, compute:
- `bill[j]`: the pips, each with its colour set, plus tags (creature spell, subtype, snow, {C}). The cost
  comes from the engine's own cost function (`CardDefinition` + live reducers), evaluated on the
  **prefix effects** (which reducers, artifacts, creatures and life gained have resolved by step j).
- `events[j]`: what step j adds or changes. Examples:
  - "rock R available from j+1";
  - "host h yields +e of colours c from j+1";
  - "lands L1..L5 regain one tap capacity after j" (Drake);
  - "float k of colour c after j" (ritual);
  - "Treasure T from j+1";
  - "body B from j+1" (sacrifice fodder).

Each event comes from **one per-mechanic effect function** keyed by the card's `CardParams`. This is the
only place mana effects are described.

**Network** (for a fixed assignment of the choice points in §6.3):
- *Supply nodes*: one per source **class**. Identical sources are folded into counts, as the backtracker's
  sibling collapse and the oracle's `BuildSources` already do. Each has a capacity, a colour or face set,
  tags (snow, true-colourless, restricted-to, haste-tag, life-per-tap, one-shot) and an earliest step.
- *Demand nodes*: one per (step, pip class), with its amount and colour set.
- *Edges*: from a supply to a demand when the supply exists by that step and its colours and tags
  satisfy the pip.
  - Generic pips accept anything (except where a restriction forbids it, for example creature-only mana
    on a non-creature spell).
  - `{C}` accepts only true colourless.
  - `{S}` accepts only snow.
- *Shared capacity nodes*: energy, a permanent's single tap (mana versus a `{T}` ability versus convoke
  versus attacking), and per-land untap capacity.

Single-event untaps are pure flow. Take a land L and an untapper U that resolves at step j:
- L has one "pre-j" outlet (capacity 1) and one "post-j" outlet (capacity 1).
- Its total capacity is 1, plus whatever share of U's capacity (for example 5) it receives.

This captures "untap only helps a land tapped before j" exactly, with no enumeration.

**Feasibility** is a max-flow. Every demand must be saturated, reserve demands included.

### 6.3 Choice points: the bounded exact search around the flow

Some mechanics are not flow. Each becomes a **choice-point kind** with a small domain. The search
enumerates assignments depth-first and solves the flow at each leaf. It prunes with the **relaxed
network**, in which every choice takes its most generous value at once. If the relaxed network is
infeasible, the subtree is infeasible.

| Choice kind | Mechanics | Domain | Dominance fold |
|---|---|---|---|
| Exclusive tap window | Land Aura hosts (base before j / bundle after j); Arbor Elf / Satyr re-tap of which Forest bundle | 2 per host with pending Auras (usually 1–2 hosts) | "After" dominates unless a pre-j demand needs it. Try "after" first. |
| Conversion mode | Filters, ramp filters, any-colour filters, feeder-scaled lands | Unused, or each output pair / colour (≤ 4) | Fold identical filters into counts. Only colours some demand can use. |
| One colour for all units | Lotus Bloom, sacrifice lands, Somberwald Sage | Colours that some unmet demand uses | Folded by useful colour, as `MTG_SAC_COLOR_FOLD` does |
| Tap time of a scaling source | Priest, Archdruid, Marwyn, Alchemist, Nykthos, domain, Rite of Flame | The steps where the yield changes (monotone) | Latest-useful first |
| Twobrid mode | Beseech the Queen, Flame Javelin | 2 per pip | — |

The search is **exact**: it is complete over the choice domains. Its size is the product of the small
domains after folds. It charges budget units per leaf (§7).

**Order.** Today cast order comes from the plan: the provider's user-owned `ArrangeCastOrder`, then
`ApplyPayableCastOrder`'s rescue. The solver keeps that contract with two policies:
- `Fixed`: is this exact order payable?
- `NearestPayable(anchor)`: if the anchor order does not pay, find the nearest payable order. This is
  today's decider semantics, made exact.

By the fold in §6.1, only **enabler** steps need permuting. An enabler is a step whose events or prefix
effects change supply, yields or costs for later steps: producers, reducers, untappers, Auras, scaling
feeders, life gain for Alchemist, artifacts for affinity, Elves for Priest. Plain steps go last, in anchor
order. Enablers are usually five or fewer, so the search is exact where today's `UnlockOrderSearch` and
`PayableCastOrderCore` cut off at seven casts or stop at domain gates.

### 6.4 The objective: choosing among valid payments

Feasibility is exact. When several payments are valid, the solver picks one by a **fixed lexicographic
objective**. This is the standing mana-payment exemption and is the same kind of rule as
`ManaSourceRank`. Proposed default order, an open USER question (§11):

1. Satisfy the reserve and the hard keeps (feasibility).
2. Spend no one-shot (Treasure, sacrifice body, Lotus Bloom, storage or depletion counter) unless needed.
   This matches the USER's "on demand" ruling.
3. Tap no creature that could attack, unless needed. This is the DOMINATED-CREATURE axis.
4. Pay the least life (pain, Phyrexian), then spend the least energy. These are the DOMINATED-LIFE and
   DOMINATED-OTHER axes.
5. Spend haste-tagged `{C}` on a creature where possible. This is the DOMINATED-HASTE axis.
6. Leave untapped the source set the provider values most (`ManaSourceRank`, `ManaSourceHoldValue`).
   Providers may **order** here, which the no-greedy rule permits.

Steps 2–5 are min-cost-flow terms. Step 6 is a fixed-charge preference per source, which is not exactly
min-cost flow. Prototype it as a lexicographic tie-break over the flow's residual: try to free each
high-value source in rank order. The spike reports how often step 6 is the only difference from today's
payer.

### 6.5 One memo, one key

- **Board model** (built once per decision node and shared by every query at that node). Key: a canonical
  serialization of the *model itself*. That covers source classes with counts, tapped state, counters,
  attachments, chosen colours, restrictions, tap eligibility, float, life, energy, reserve and keeps.
- **Query memo.** Key = model key + the canonical line (card classes + pins + order policy). The value is
  the verdict and the certificate, stored with source *classes*, so it is replayable on an equivalent
  board.

Because the key is the serialized model, **whatever the solver reads is in the key by construction**.
Earlier caches failed this way: four mana-cache key holes, the feed-alt bit, the lens key, and the SPSX
playout gap. A model input that is not serialized is a model defect, found by the harness's memo
self-check (`VERIFY` mode recomputes and compares).

Memo hits must replay the work counters the miss charged, so budget behaviour does not depend on cache
state. Tier-2 `g_mana_cache` and the line-keep table already do this.

### 6.6 API sketch

```cpp
namespace manasolve {
struct Step   { const Action* action; Pins pins; };          // cast / activation / land / SacForMana + plan pins
enum class OrderPolicy { Fixed, NearestPayable };
struct LineQuery {
    const GameState* board; int controller; Phase phase;
    std::vector<Step> steps;           // plan order (= the anchor for NearestPayable)
    OrderPolicy order;
    Reserve reserve;                   // main-2 payload, provider holds
    std::vector<int> keep_untapped;    // hard keeps (declared attackers, {T}-ability sources)
    SearchBudget* budget;              // nullptr = unlimited; charges units per choice leaf
};
struct Tap  { int source_card; int face; Color colour; int units; int at_step; };  // incl. conversions, cracks
struct Certificate { std::vector<int> order; std::vector<std::vector<Tap>> per_step; FloatPlan floats; };
struct Verdict { enum Kind { Payable, Unpayable, Unmodeled } kind; int fail_step; Certificate cert;
                 Objective obj; std::string unmodeled_reason; Stats stats; };
class BoardModel {
 public:
    static const BoardModel& For(const GameState&, int controller);   // per-node, memoised
    Verdict Solve(const LineQuery&) const;
    bool    Relaxed(const LineQuery&) const;   // sound prefilter: never false when Solve could be Payable
};
bool ExecuteCertificate(GameState&, const Certificate&, int step);   // the applier/executor path
}
```

### 6.7 How each current caller maps onto it

| Today | Becomes |
|---|---|
| Flat `CanPay`, `SubsetPayable`, Hall, subset splits, same-turn credits, the `aura_exact` re-gate (enumerator and `Solve::consider`) | `Relaxed()` as the cheap prefilter, then `Solve(Fixed or NearestPayable)`. Both enumerators make the same call, so the d0 pick is honest. |
| `SubsetPayableWithFilters*`, `SubsetPayableSequential*`, `SeqWalkFixedOrder`, `OrderPaysSequentially`, `OrderPrepaysWholeTurn`, `UnlockOrderSearch`, EF / range / filter rescues, `SacFodderSubsetOrderPays` | `Solve`, deleted as separate paths |
| `FirstUnpayablePos`, `ExactOrderWalk*`, `PayableCastOrderCore`, `ApplyPayableCastOrder(At)` | `Solve(NearestPayable)`. `Certificate.order` is the realised order. |
| `BatchPrepayMainCasts`, `LineJointPrepayCore`, `OwedActsJointPrepay` | Subsumed: the certificate is a whole-line joint payment |
| `TapForCostShared` ladder, `LineReducerKeepHold`, reservation masks, `PayShrink`, `PayRefineAfter`, `payroll::TryRescue` | `ExecuteCertificate`. The per-cast payer remains only for payments **outside** a planned line: an unplanned trigger, an opponent-turn response, a UNMODELED fallback. |
| `TapForCostBacktrack` + flow oracle | Kept for out-of-line single payments; can be re-expressed later as `Solve` on a one-step line |
| `g_mana_cache`, `paymemo`, SPSX, `AURA_HOLD_MEMO`, `LineKeepTable` | The single query memo |
| Viewer "search from here", manual tap-pay | Unchanged. Human taps go through `ApplyHumanPreTap`, then `Solve` on the remaining line with the new float. |
| The oracle | Unchanged. It remains the acceptance test and, in the spike, the reference. |

---

## 7. How it respects the CLAUDE.md play rules

**NO GREEDY PICK INSIDE THE SEARCH WINDOW** (standing mana-payment exemption).
- Feasibility is exact, so no line is refused by a greedy shortcut.
- Choosing *among* valid payments is the exempt mana-payment choice, made by a fixed objective, and
  providers may only order within it.
- The solver makes no game choice. Cast order (beyond the payable rescue that exists today), Aura host,
  chosen colour, X, alternative cost and `SacForMana` actions stay searched plan variants, and the solver
  takes them as pins.
- Strategic mana choices keep their current status: attacking is declared by the plan and combat code;
  sacrifice-for-mana is on demand as the USER ruled. No new game-tree branch is added. The `TapReserve`
  measurement (3.08x for worse play) is why.
- `NearestPayable` keeps today's contract: the user's order wins whenever it pays.

**COMPLETENESS AT LARGE BUDGET.**
- The choice search is complete over its domains. The only limit is a **priced** one: leaves charge
  budget units.
- At `--budget-ms 0` it runs to completion.
- No fixed cap, no "≤7 casts" cut-off, no supply upper bound that can refuse a payable line. A relaxation
  may refuse only what it proves infeasible.
- UNMODELED never means "refuse". It means "fall back to the current path", and the harness counts it.

**DO NOTHING MORE.** The solver decides payability of non-empty lines only. The empty line (the idle pass)
is always payable. That is an explicit unit test and an assertion in `Solve`. No menu entry is removed
except by `Unpayable`.

**COLLAPSE WASTED SEARCH.** These folds are sound and default ON:
- identical-source classes;
- the plain-steps-last order fold;
- relaxation pruning in the choice search;
- the shared board model per node.

They remove the walk retries (98% of which stay refused) and the rung's nested walks. They are judged on
work removed, not on wall time.

**NO UNBUDGETED-ONLY CHANGES.** The solver runs identically at every budget. Only the choice-leaf pricing
reads the budget, and an unlimited budget means "never stop". Smoke and regression exercise it.

**Lockstep.** The applier (rollout) and executor make the same call and execute the same certificate. The
rollout-executor lockstep holds by construction.

---

## 8. Performance expectations

**What is known.**
- The affordability lookup is cheap (0.44–1.36% of runtime; `exact-mana-enumeration.md`).
- The backtracker's own search is about 1% (`mana-prune-tight-bounds.md`; Snow 1.05%).
- The cost is in **call volume and per-call overhead**:
  - `GameState` copies (about 20% on Jumbo g49);
  - rung trials on scratch copies;
  - nested walks (each walk-mode search about 38 µs; a retry 3–6x a plain walk);
  - the greedy's re-ranking (Snow about 12%);
  - cache-key computation (Snow 3.57%).
- `TapForCostShared` is 38% of a slow EDF game. On Snow, `mana_pay` is 41.5% of a heavy game.
- The latest ENUM-GAP fix alone added +22.7% to +56.9%.

**Estimates for A. These are reasoning, not measurements; the spike measures them.**
- **Board model build**: O(sources + permanents), about 1–3 µs. Once per decision node; shared across the
  hundreds of subsets an enumeration asks about.
- **Forward pass**: O(steps). The engine's cost function per step is called today too.
- **Flow**: under ~40 supply classes and ~30 demand nodes, Dinic or push-relabel on a graph of this size
  runs in low microseconds, with **no `GameState` copy**.
- **Choice search**: the flow cost times the number of leaves visited. With folds and relaxation pruning,
  most decisions have 0–2 choice points, so 1–4 leaves. EDF and AA, with stacked Auras, untappers,
  scalers and filters, could reach tens to hundreds. This is the unknown the spike must measure.
- **Executing a certificate**: the same tap calls the applier makes today, minus the rungs and trials.

**Expected shape:**
- Enumerator-side cost goes **down** on decks where walks dominate (Sea, Jumbo, EDF, AA: walks plus
  retries replaced by flow queries).
- Roughly unchanged where the enumerator only runs the flat gate (simple mono-colour decks, where the
  relaxation answers almost everything).
- Possibly **up** where the choice search is large.

The certificate makes the applier cheaper. A possible cost appears on decks whose current flat gate
answers everything and whose PHANTOM plans disappear. Fewer menu plans is cheaper, but play moves.

**D's expected shape.**
- Today's cost when the engine's first payment succeeds.
- On every failure, a search of full applies. The oracle's CAPPED-DECISION rate on EDF, AA, Niv and Elves
  is the warning.

No performance threshold is a go/no-go criterion (USER 2026-12-10). The numbers are reported for the USER
to decide.

---

## 9. The prototype spike

**Goal.** Build A and D (optionally B-min) in parallel worktrees. Compare them on the **same decisions**
through **one shared harness**. Report, per prototype:
- completeness against the oracle;
- agreement with today's payer;
- certificate soundness;
- cost per call and an estimated whole-game CPU change;
- above all, **residual misses grouped by root cause, with a rough fix size per group**.

**Nothing in the spike changes play.** Every hook works on copies, and oracle-on/off and shadow-on/off
play digests must match.

### 9.1 Shared harness: build this first, once

Worktree `.claude/worktrees/mana-spike-harness`, branch `wip/mana-spike-harness-20261210`, off
`origin/phase-1-2-deck-analyzer`. New sources must be added to the explicit source list in
`CMakeLists.txt` (around line 153, beside `src/ai/ManaOracle.cpp`).

| # | Piece | Files | What it does |
|---|---|---|---|
| H1 | Query interface | `src/ai/manasolve/LineQuery.h` | `LineQuery`, `Step`, `Verdict`, `Certificate` (§6.6), and `class IPaySolver { virtual Verdict Solve(const LineQuery&) = 0; virtual const char* Name() = 0; }`, with a name registry selected by `MTG_MANA_SHADOW=<name>`. A builder `LineQueryFromPlan(const GameState&, const TurnSolver::Plan&, bool pre)` that turns a plan into ordered steps with every pin. |
| H2 | Oracle shadow | Hook in `ManaOracle.cpp` `AuditDecision` (8389) / `AuditPlan` (6786, 6999) | At every audited decision, for every menu plan **and** every gate-rejected subset the oracle realises under `t_gate_observe`, call the selected prototype on a copy. Record the engine's verdict (on menu? dropped?), the oracle's verdict (class; payable, unpayable or no verdict; its paying script) and the prototype's verdict, ns, leaves and UNMODELED reason. |
| H3 | Site shadow | Thin wrappers at today's entry points: `EnumeratePlansCore` gate decision (~96300–97480), `Solve::consider` (~70456–70690), `SubsetPayableWithFilters` (12901), `SubsetPayableSequential` (15223), `OrderPaysSequentially` (~16068), `ApplyPayableCastOrder` (8670), outermost `TapForCostShared` (15937) | With `MTG_MANA_SHADOW_SAMPLE=N`, every Nth call builds the equivalent `LineQuery` and runs the prototype on a copy. Records agreement with the current verdict, and cost. **This runs with the oracle OFF**, on the real rollout distribution of calls. |
| H4 | Certificate checker | `src/ai/manasolve/Certificate.cpp` | Replays a prototype's "payable" certificate with the engine: `TurnSolver::ApplyPlan` on a copy, payments served from the certificate through the oracle's scripted route (`manaoracle::ScriptedPay` at ManaPayment.cpp:17441, `PerformPayTaps`, `t_float_only`). Confirms every action resolved. **A false "payable" is caught without the oracle**, so cross-prototype disagreements are resolved even where the oracle is CAPPED. |
| H5 | Site CPU timers | `MTG_PAY_SITE_STATS=1` (thread-CPU per site, plus call counts), same wrapper points as H3 | Gives today's per-site cost per game. Estimated whole-game CPU for a prototype = game CPU − Σ(replaced sites' time) + Σ(calls × prototype per-call cost from H3). |
| H6 | Null prototype | `src/ai/manasolve/EngineSolver.cpp` | Wraps today's engine as an `IPaySolver` (`SubsetPayableAsExecuted` / a scratch `ApplyPlan`). **Harness self-test: it must agree 100% with the site it shadows.** Its oracle-shadow numbers are today's baseline. |
| H7 | Driver and report | `scripts/mana_shadow.py` (one pooled `mtg --batch`, following `scripts/mana_oracle.py`'s pattern; scratch on `build/scratch/mana-shadow/`, summaries to `logs/mana_shadow/<name>/`) | Per deck and prototype: a confusion matrix against oracle and engine, certificate pass rate, UNMODELED reasons, a cost histogram, the estimated CPU change, and a **residual table grouped by signature** (mechanic set + kind + fail step), each row with a repro line in `mana_oracle.py`'s format; and **extra-search uses per site** (choice-point kind, fires per decision, leaves per query), for the USER review in §9.3 item 7. |
| H8 | Corpus | `test/mana_spike_corpus.json` | Decks, seed blocks and a known-miss list (below) |

**Corpus.** The oracle's CPU cost per game is from §2.1. Block sizes target about 10 to 20 minutes of the
box per pass. Use fresh blocks from `mana_clean`'s seed space (`seed = 30000000 + game_index`) that no
official run has used.

| Deck | Games per pass | Known-miss source to seed the repro list |
|---|---|---|
| Sea Creatures | 2,000 | `.claude/worktrees/sea-walk-color/logs/mana_oracle/*/flags.jsonl`, `.claude/worktrees/sea-enumgap/logs/mana_oracle/sea-enumgap-128000/flags.jsonl`; seeds 30137005 T6, 30130115 T3, 30130893 T5 |
| Jumbo Cactuar | 1,000 | `logs/mana_clean/claude-queue-20261130b/report.md` repro lines (ENUM-GAP 171, APPLY-DROP 21, ORDER 5) |
| NivMizzetCombo | 200 | `logs/mana_clean/due-medium-20261108/report.md` (APPLY-DROP 11,368; DOMINATED-HASTE 5,407) |
| Elves | 100 | `logs/mana_clean/claude-queue-20261129b/report.md` (APPLY-DROP-ORDER 11,344; ENUM-GAP 2,856) |
| Eldrazi Displacer Flicker | 50 | `logs/mana_clean/due-slow-20261108/report.md` (EDF entry; UNMODELED 356k) |
| Accomplished Alchemist | 50 | `logs/mana_clean/due-slow-20261108/report.md` (AA entry; ENUM-GAP 26,479) |

Each `report.md` holds repro lines of the form
`MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=<t> build/Release/mtg '<deck>' --profile '<profile>' --games 1 --seed <s> --game-index <gi>`.
The driver harvests them into the known-miss list and runs them first, as a fast targeted pass
(`MTG_MANA_ORACLE_ONLY_TURN` restricts the audit to that turn). These records are a few weeks old, so
some no longer reproduce at HEAD. The harvest marks those and moves on.

On EDF, AA, Niv and Elves most decisions get **no oracle verdict** (CAPPED-DECISION). There, completeness
is judged by **cross-certificates**: a line one prototype pays with a replay-verified certificate, and
another refuses, is a verified miss for the refuser.

**First build steps, in order:**
1. H1 interface and `LineQueryFromPlan`. Unit test: the empty line is payable (the DO NOTHING rule).
2. H4 certificate checker over `ScriptedPay`. Unit test: replay an oracle `PayOption` script from an
   existing scenario, for example `test/scenarios/aa_arbor_sprawl_retap_stroke.json`.
3. H6 null prototype + H2 oracle shadow. Self-test on 200 Sea games: agreement with the engine 100%;
   oracle-on/off/shadow play digests identical.
4. H3 site shadow + H5 timers. Self-test: 100% agreement at every site.
5. H7 driver and report, H8 corpus.
6. Commit; prototype worktrees branch from this commit.

Build with `./build.sh` (Release) and `./build.sh release -- --target mtg-test` for the unit tests. One
big run at a time; small checks through `scripts/box_lane.sh`.

### 9.1.1 The harness as built (H2-H8), and how a prototype plugs in

**Plugging in.** Implement `manasolve::IPaySolver` (`src/ai/manasolve/LineQuery.h`) in your own file, add it to
`CMakeLists.txt` beside `src/ai/manasolve/*.cpp`, and add ONE line to `src/ai/manasolve/SolverList.cpp`:
`RegisterSolver("<name>", &Make<Name>Solver);`. Nothing else is wired by hand: `MTG_MANA_SHADOW=<name>` selects it.
Return a `Verdict` per query; fill `stats.leaves`, `stats.choice_points`, `stats.units`, `stats.memo_hit`, and one
`ChoiceUse` per extra-search site you entered (`kind`, `fires`, `leaves`, `ns`) -- the report lists them for the USER.
A Payable verdict carries a certificate in ONE of three forms (`Certificate.h`): `script` (the oracle's `PayOption`
per outermost payment, tap-ahead entries included -- D's natural form), `per_step` (one `StepPayment` per step in
`order` -- A's natural form; the checker turns it into a script by the rule in `ScriptFromSteps`: 0 payments for a
land / mana action / special step, 1 for a cast with a cost, `activations` for an activation with a cost; set
`StepPayment::payments` where the rule is wrong), or empty (the engine's own payments; only the null prototype).

**Query sources.** H2 (oracle on): every audited menu plan and every gate-rejected plan the oracle realises, built
with `LineQueryFromPlan` (`q.plan` set, `q.site` = `oracle-menu` / `oracle-gate`). H3 (oracle off): sampled calls of
`gate`, `consider`, `spwf`, `sps` (subset sites: a synthetic plan of the subset in the site's order,
`searched_order = true`, NearestPayable), `ops` (Fixed), `apco` (the decider: the engine's chosen order is compared
with `cert.order`), and `tfcs` (ONE outermost payment: one Cast step with `pins.cost` = the bill, NO plan -- a replay
solver may answer Unmodeled, or solve the single payment with `MinimalPayments`). `q.engine_site` is the engine's
answer, for the null prototype only; a prototype must ignore it.

**What "the engine pays" means at a site (R4/R5 of prototype D's report, fixed 2026-12-10).** Three sites answer
"payable" with something that is not a payment, so each sampled line is compared with the engine's FINAL verdict
(`Shadow.h`, `AdmitCheck`; the JSON's `engine`, with the site's raw answer in `site_says`): a reject is final; an
admit at `gate` / `consider` / `apco` counts as engine-paid only when the engine's own apply of the line realises
every action (Apco: in the order it chose; `apply_drop` = 1 otherwise). The gate chains admit on bounds (a same-subset
rock's float credited before the rock is cast: `Utopia Sprawl + Sol Ring` off one Breeding Pool); Apco always returns
an order. `consider` also DEFERS its land-Aura payer and filter-board rescue (`MTG_SOLVE_AURA_PAYER_DEFER` /
`_RESCUE_DEFER`) to would-be bests, so its admit there is provisional (`prov` = 1): the shadow asks those deferred
checks itself, on its isolated caches, with the same expression the engine uses. And `consider` (Solve, the d0 / horizon
playout) judges an UNDECIDED plan, whose apply plays the greedy pre-combat land drop before the casts, on the board
BEFORE the drop: its queries are built on `TurnSolver::BoardWithPlanLandDrop` (`land` = 1 when a drop was played), so a
prototype is asked to pay the line on the board the engine pays it on. The gate needs no land: EnumeratePlansWithLand
enumerates on the board with the land already down (or deliberately deferred), and Apco runs inside the apply after
the drop.

**Flags** (all default off): `MTG_MANA_SHADOW=<name>`; `MTG_MANA_SHADOW_SAMPLE=<n>` (H3, every n-th call per site
and thread, default 64); `MTG_MANA_SHADOW_CERT=0` (skip the H4 check of each Payable certificate);
`MTG_MANA_SHADOW_ORACLE_CERT=0` (skip replaying the oracle's own clean script); `MTG_PAY_SITE_STATS=1` (H5).
Output: `[mana-shadow] {json}` and `[pay-site] ...` lines on stderr.

**Running.** `python3 scripts/mana_shadow.py --solver <name> [--decks sea,jumbo,niv,elves,edf,aa] [--games N]
[--mode oracle|site|both] [--known-misses] [--name RUN]` -- one pooled `mtg --batch` per arm (oracle+shadow, site,
plain), play digests compared across arms, report in `logs/mana_shadow/<RUN>/report.md`. The corpus is
`test/mana_spike_corpus.json` (H8). The null prototype's self-test is `--solver engine --selftest`.

### 9.2 Prototypes, in parallel

| Prototype | Worktree / branch | Implements | First scope | Not in first scope (report as UNMODELED) |
|---|---|---|---|---|
| **A**: resource-time solver | `mana-proto-a` / `wip/mana-proto-a-20261210` | `src/ai/manasolve/ResourceSolver.{h,cpp}`: board model, forward pass, effect functions per mechanic, flow, choice search, objective, memo | Everything in §3's Flow, Choice and Forward-pass rows that the six decks use: land Auras, Arbor and Satyr, rocks, dorks, Drake and Cloud untaps, Displacer and Emiel blinks, `{C}`, energy, filters and ramp filters, Signets, Generator Servant, depletion, scalers (Priest, Archdruid, Marwyn, Alchemist), Staff and Crab Umbra, restricted mana, reducers, X, multikicker and squad | Across-phase retention; payment-dependent dynamic costs (convoke versus mana tapping can be first scope if cheap) |
| **D**: engine-replay line search | `mana-proto-d` / `wip/mana-proto-d-20261210` | `src/ai/manasolve/ReplaySolver.cpp`: DFS over `MinimalPayments` options and orders on `ApplyPlan` copies; the engine's first payment tried first; first solution; relaxation prefilter (Hall + flat); priced leaf charge | All mechanics the oracle drives | Whatever the oracle marks UNMODELED |
| **B-min** (optional) | `mana-proto-b` / `wip/mana-proto-b-20261210` | `src/ai/manasolve/PayerSolver.cpp`: a generalised `SubsetPayableAsExecuted`, the payer as sole authority | — | — |

Each prototype agent gets the harness commit, this document, CLAUDE.md's 250K handoff rule and the brief
in §9.3. Subagents do not push the shared branch.

### 9.3 What each prototype report must contain

1. **Confusion against the oracle**, per deck: on decisions where the oracle has a verdict, count
   "the prototype pays and the oracle pays", "the prototype refuses and the oracle pays" (a miss), "the
   prototype pays and the oracle finds no payment", "the prototype refuses and the oracle refuses", and
   "UNMODELED".
2. **Agreement with today's engine**, from both H2 and H3: plans it pays that the engine refuses (each a
   candidate gain, checked by certificate); plans it refuses that the engine pays (**each a prototype
   defect**, since the engine's payment is itself a certificate).
3. **Certificate soundness**: false-payable count and the failing step.
4. **Residual misses grouped by root cause.** Each group gives: the mechanic(s), a representative repro,
   the fix location (which function), and a rough fix size (lines, and "local" versus "cross-cutting").
   This is the main deliverable (USER: *"it should be apparent that fixing the issues will be doable
   without extreme effort"*).
5. **Flexibility record.** How land Auras, filter lands and Utopia Sprawl's colour were added: files,
   functions and lines touched. Compare §5.1's counts of today's sites.
6. **Cost**: per-call ns (median, p99, max) by site and deck; choice leaves per query; memo hit rate; the
   estimated whole-game CPU change per deck from H5.
7. **Every use of extra search, for the USER to review** (USER 2026-12-10, §11 Q2: *"we want to keep
   this to a minimum. Most cases we want to be solved without any extra search."*). Extra search is
   anything beyond the base solve: a choice-point enumeration around the flow (A), a backtrack over
   payment options or orders (D), a searched tap mode, a new plan option. For each place: the mechanic
   or choice point; how often it fires per decision; the leaves per query (median, p99, max); and why it
   cannot be solved directly. Prototypes need not wait for approval before using extra search (USER:
   *"The review can be done post-implementation and usage so that you don't get stuck waiting on me, but
   it should be surfaced for my review at some point."*), but every site must be on this list. Each
   entry also gives the site's **measured cost share** (its share of the prototype's solve time, and its
   estimated share of whole-game CPU from H5). A costly site names the alternative tried, or the one
   planned (USER: *"Naturally, you may also find a specific addition adds a lot of cost. In that case,
   you would want to look for an alternative anyway."*). The harness's report (H7) counts these uses per
   site from `Verdict::stats`: the per-kind `ChoiceUse` tally (`kind`, `fires`, `leaves`, `ns`), which
   every prototype fills for each extra-search site it has.

### 9.4 How to judge the prototypes (no performance threshold)

A prototype is **promising** if:
- every residual group it reports is **local**: one effect or choice function for A, one
  `MinimalPayments` or apply gap or one bound for D, with a small fix size;
- its certificate false-payable count is 0, or every case is one local group;
- the null-prototype self-tests pass.

It is **not promising** if any of these hold:
- residual groups need cross-cutting changes (for A: "the model has to simulate X in general"; for D:
  "the search cannot finish typical decisions");
- the effect model cannot be kept in one place;
- the cost is dominated by *typical* decisions rather than a tail that a priced bound can handle.

Measured performance is **reported, not gated**. The USER makes the call with the numbers.

---

## 10. Migration plan (if a prototype is promising) and risks

Each step is a play change, validated per CLAUDE.md:
- unit tests, scenarios, smoke and regression;
- a held-out A/B on the decks that move: every deck's aggregate net ≤ 0, and every slower game recovers at
  `--depth 8 --budget-ms 0` (clairvoyant losses aside);
- smoke and regression GT accepted with the change;
- overnight left to its periodic run;
- `mana_clean` re-run on the six spike decks, then the rest.

Migration flags exist only for the A/B and are **deleted at adoption** (the "delete, don't lever" rule).

| Step | Change | Callers moved | Removed afterwards |
|---|---|---|---|
| M0 | Spike (§9). No play change. | — | — |
| M1 | Shadow in play: the solver runs at every site, sampled, logging disagreements. No play change. Fix residual groups. | — | — |
| M2 | **Applier and executor together** (lockstep): execute the certificate for planned lines; fall back to the current payer on UNMODELED | `ApplyPlanDirect`, `AIEngine::TakeTurn` / `CastSpellFromHand`, `ApplyPayableCastOrder` | `LineReducerKeepHold`, the hold ladder for planned lines, `BatchPrepayMainCasts`, `PayRefineAfter` for planned lines |
| M3 | **Enumerators**: `Relaxed()` + `Solve()` replace gates, credits, walks and rescues, in both `EnumeratePlansCore` and `Solve::consider` | Both enumerators | All of §2.2 A and B; the SPSX / paymemo / AURA_HOLD memos |
| M4 | Order deciders → `NearestPayable` | Provider arrangement paths, EDF and Dragonstorm `ArrangeCastOrder` | §2.2 C |
| M5 | Out-of-line payments (triggers, responses) → one-step `Solve`; the backtracker becomes the solver's fallback or is deleted | `TapForCostShared` | Most of `ManaPayment.cpp` |

M2 comes before M3 because an exact enumerator in front of today's payer would turn ENUM-GAPs into
APPLY-DROPs.

**Risks.**
1. **The effect model is a second model** (A only). Mitigations:
   - derive it from the same `CardParams`;
   - one function per mechanic;
   - certificate replay on every "payable" in the spike, and in a `VERIFY` mode afterwards;
   - the oracle for every "unpayable".

   Residual risk: mechanics whose mana effect depends on payment choices (convoke, life-scaled costs).
   These are flagged UNMODELED, and the fallback keeps today's behaviour.
2. **PHANTOM plans leave the menu.** The arc LAW doc showed enumerator optimism carried value on
   Dragonstorm. With an exact solver, the payable sub-plan of a phantom is on the menu itself, but it can
   be pruned elsewhere. Measure it in M3's A/B, and root-cause any loss.
3. **GT moves on most decks.** Every step is a full play change with A/B and recovery checks. This is
   weeks of validation compute even if the solver is right.
4. **The objective is new.** The 15 levers in `mana-order-and-reserve-overhaul.md` encode measured
   preferences (Grove drip, creature-last, fuel dork, colourless-first except EDF). The objective must
   reproduce them, or win an A/B against them. It is a user-owned policy surface (§11).
5. **Choice-search blow-up on EDF and AA.** It is priced by budget, never capped lossily. If typical
   decisions are expensive, the folds need work before migration.
6. **The oracle cannot judge the hard decks** (CAPPED-DECISION). Cross-certificates fill part of the gap.
   The gate's policy may need a USER ruling (§11).
7. **D's cost**: failure-case searches in the enumerator. The line-keep rung already shows this cost
   (Jumbo g49 15.3 s of 33.1 s).
8. **Two months of fixes are not reused.** Most of `ManaPayment.cpp`'s rungs are deleted at M2–M5. The
   oracle, its `MinimalPayments`, the scenario corpus and the unit tests survive, and become the
   solver's test bed.

---

## 11. Open USER questions

1. **The payment objective (§6.4).** Is a fixed lexicographic objective acceptable for choosing among
   valid payments, under the mana-payment exemption? If so, is this order right: one-shots last,
   attackers untapped, least life, then energy, haste-tagged `{C}` on creatures, then provider-ranked
   leftovers? Default until answered: that order, with providers ordering step 6 through
   `ManaSourceRank`.
2. **Strategic mana choices.** Should tapping a potential attacker, sacrificing a Treasure or Lotus, and
   paying life stay **objective-driven** (no new game-tree branch, as today and as `TapReserve`'s 3.08x
   measurement argues)? Or should any of them become plan options? Default: objective-driven.

   USER 2026-12-10, on extra search (searched tap modes or plan options for attacker taps, Treasure and
   life, and more generally any search beyond the base solve): *"With the extra search I think it could
   be okay under some circumstances, but I would want to review them because we want to keep this to a
   minimum. Most cases we want to be solved without any extra search."* So every use of extra search is
   listed by the prototype for the USER to review (§9.3 item 7), and the harness counts them (H7).

   USER 2026-12-10, clarifying when that review happens: *"The review can be done post-implementation and
   usage so that you don't get stuck waiting on me, but it should be surfaced for my review at some
   point."* So a prototype may implement and use extra search where it needs it without waiting for
   approval, but every such site must appear in its report's review list.

   USER 2026-12-10, on cost: *"Naturally, you may also find a specific addition adds a lot of cost. In
   that case, you would want to look for an alternative anyway."* So the review list also shows each
   site's measured cost share, and a costly site names the alternative tried or planned.
3. **Scope of version 1.** One phase plus a main-2 reserve demand (as `MTG_M2_PAYLOAD_RESERVE` does
   today), or a joint main-1 + main-2 solve? Default: one phase plus reserve. Keep Mana and Gods
   retention is out of scope at first.
4. **The mana-clean gate on decks the oracle cannot judge.** On EDF, AA, Niv and Elves the oracle's
   verdict is mostly CAPPED-DECISION. Should a verified cross-certificate (one payer's replayed script
   against another's refusal) count as acceptance evidence there? Default: report it beside the oracle
   and leave the gate policy unchanged until you rule.
Status notes (not questions):
- The Sea chain is already on hold for the redesign
  (`handoff-mana-chain-to-claude-2026-11-17.md`). The spike assumes no new gate, walk or rung fixes
  start until it reports. Fixes to the oracle itself continue, because the spike needs them.
- The size of acceptable performance losses is decided with the USER after the spike reports, per the
  USER's 2026-12-10 note.
