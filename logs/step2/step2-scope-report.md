# Step 2 scoping: the payer as the only payability authority (2026-12-27)

Branch `wip/step2-scope-20261227` (worktree `.claude/worktrees/step2-scope`), based on `origin/phase-1-2-deck-analyzer`
`2c4e0f781` (src tree `66510f31`, the same tree as the census1227 binary). Plan: `docs/design/line-payer-plan-2026-12-24.md`,
"Direction" item 2. Nothing is landed. Commit `a5e2ef9ce` adds two flags, both default OFF:

- `MTG_GATE_ATTRIB`: a diagnostic. It is read only inside the oracle's observe-mode enumeration, so it never affects play.
- `MTG_EF_ADMIT_ANY`: the first-site prototype.

## 1. Inventory: about 75 payability sites in five layers

Line numbers are for `src/ai/TurnSolver.cpp` (TS) on the base commit, before `a5e2ef9ce` (that commit shifts the core
enumerator by about 40 lines). DP = DecisionProviders.cpp, MP = ManaPayment.cpp. Three read-only Opus agents mapped
the layers; I spot-checked the core chain myself. Abbreviations: OBS = whether the oracle's observe mode lifts the
site (only lifted sites can show up as ENUM-GAP); LP = whether the line payer is consulted.

### 1a. The core enumerator (`EnumeratePlansCoreOnBoard`): 27 mana refusals and rescues

| site (TS line) | encodes | can refuse a payable line? | OBS |
|---|---|---|---|
| **odometer** `mana_bound` = `ManaPruneBound` 68183, used at 107187/108011/108130/108170 | a whitelist of supply terms: rituals and the Rite triangle, rocks, mint, ETB-untap, land Aura, Lens, devotion, metalcraft, growth... | **yes**: a whitelist fails closed. Four recorded past misses. Measured below: odo-bound | yes |
| **odometer** selection-exact gate `BuildManaGateIndex` 68433, tested at 108126/108166 | per-selection terms (cost, gain, gy, block) | **yes**: it has no metalcraft or devotion term and no bail for them. Measured below: odo-selgate is the largest class | yes |
| odometer `SelGateExactRefuses` 68609 (`MTG_SEL_GATE_EXACT`) | soft reducer discount | **yes, knowingly**: single Apex plus a member funded from its float (68560 comment) | yes |
| odometer `land_growth_refuses` 107237 | scaled lands | upper bound if the growth term is complete | yes |
| `pre.` filters 104178-104340: `SubsetRitualUnfundable`, ritual-spends-nothing (granter half), `PayFodderOverspent` | rituals, fodder | claimed sound, never measured | **no** |
| flat `mana_ok` 105043 (+ big-only and subtype-only splits) | a simultaneous model of the whole subset | yes, by design. Everything below exists to rescue it | via 105823 |
| rescues: domain widen 105069, fresh-mint 105183, filter walk 105698, existing-filter 105723, fresh-ramp-filter 105733, human-untap-land 105742, cost reframe 105764 (OFF) | per-mechanic patches | rescues only | n/a |
| **`exec_feas_rescues`** 105271, the path into the walk: ef-aura-solo 105398, ef-aura-scalar 105485, **ef-no-interact 105492**, **ef-scalar 105590**, ef-total 105673, ef-walk-fail 105677 | an interaction WHITELIST decides whether the walk runs at all; then pip and total ceilings, each extended after its own ENUM-GAP | **yes**: ef-no-interact (measured) and ef-scalar (refund term OFF, recorded EDF gap) | yes |
| mirror-walk 105684 (Mirari's Wake) | the walk's verdict | limited to the orders the walk tries | yes |
| colour-exists 105868, ritual-colour 105880, colour-exact 105895 | colour presence / Hall matching on the pre-cast board | yes for colours that arrive mid-line; each has the walk as its rescue | yes |
| irencrag-order 105959, deck-order 106013 (Dragonstorm provider) | restrictor float; a USER order | deck-order refuses other orders by design | **no** |
| sacfod-walk 106232, sacfod-wave 106247 | fodder order decider; a budget wave | exact for the shapes it judges; the wave is staging only | yes / n/a |

### 1b. The `Solve::consider` twin (TS 74563): about 12 gates

The pre-filters, credited pool, flat `CanPay`, filter / Aura-range rescues, `SubsetPayable(have)`, `colour_feas`,
`aura_exact`, irencrag, Dragonstorm order and `XCastBelowMax` all have a twin here. This chain runs **only beyond the
horizon or in the d0 runner** (`GreedyPermit`), so it shapes leaf values and never a searched choice. It is the hottest
site (about 20M subset visits in one Snow decision). It deliberately has no `exec_feas` (rollout cost). Step 2 should
leave it until last and judge it on leaf CPU.

### 1c. Candidate generation (`CollectActions` and the breakpoint machinery): about 30 sites the oracle cannot see

- **X ladders.** About 12 sites (51012-53633, 59778), each crediting a different, incomplete set of same-plan
  producers. `XPotentialFromSamePlanProducers` (49301) counts only land-tap bonus and land-put. An X value that is never
  emitted cannot be found at any budget.
- **Count caps.** Multikicker 53164, replicate 55339, reveal-top 58885, blink 59052, team pump 61117/61245,
  `ManaSinkActivationCounts` 59472. All use the flat pool.
- **Activation candidates.** About 10 sites, 59425-62591. They use the flat pool minus the source, with no credit for
  mana made earlier in the plan.
- **Breakpoint openers.** `SnowLookFoundPlayable` 39255, `ActAffordable` 39627, and the `BpAvailablePermAbilityModes`
  snapshot 7891. These hide a whole continuation.
- **Other ceilings.** Strive 53995 (its own comment says ritual-funded K is never emitted) and the madness fan 48595.
- **Provider and engine checks.** `Main2CastAllowed`, `RestrictedSecondMainAdmits`, `ExtraTurnChainFinisherPlanAllowed`,
  the combo `PregateRefuses`, the Fluctuator / Cyclone `CyclingPayable`, and GameEngine upkeep options 830 and 904.

Observe mode lifts none of these, so **the census undercounts this layer by construction**.

### 1d. The payability walks: 9 functions plus 3 pre-test bounds

- `SubsetPayableSequential` (16607 → Impl 16678 → Tail 17263) tries several orders:
  - rank order plus the deck arrangement;
  - the site-1 decider permutation;
  - `UnlockOrderSearch` in 13 domains (exhaustive up to 7 casts);
  - Wake-first;
  - the human untapper hoist.

  It refuses SacForMana, Suspend and activations as "unmodelled" (16693).
- `SubsetPayableWithFilters` (13896) pays in **selection order with a producer pass**, an order that is neither the
  engine's nor the rank order. `SubsetPayableAsExecuted` (14016) runs the prepay and then that walk.
- `SeqWalkFixedOrder` (15176) and `OrderPaysSequentially` (17522) re-encode about 15 mechanics: host hold, tap-ahead,
  unlock equips, growth, Treasure, Bellower, Fleshbag...
- `OrderPrepaysWholeTurn` (17481) and `BatchPrepayMainCasts` (79695) are the applier's own joint prepay.
- All per-cast walks are wrapped in `linepay::WalkLinePay` (pass 2 = the line backtracker), **except inside the
  unlock-order DFS**, which cannot restart (the Wake + Plains miss).
- Pre-tests that refuse before the line payer is asked: `SeqWalkProvablyShort` 16214, `SpwfProvablySupplyShort` 12799
  (it has lost a USER reference line, Sprawl + Alchemist 2026-10-21) and `LineSeqRestAmountBound` MP:15635.

### 1e. The order deciders (the applier's order chain, TS 95059-95295)

- `CastOrderLess` (MP:5724) → `LandSlotWatchersFirst` → provider `ArrangeCastOrder` (18 overrides) →
  `ApplyCastOrderRangeLadder` (MP:8993) → `ApplyEnablerWipeRecheck` → `ApplyPayableCastOrder` (MP:8944) →
  `LineSeqRealisedOrder` binds the order for the line payer.
- **The aggregate-pool projection is `PayableCastOrderCoreImpl` (MP:8148)** over `FirstUnpayablePos` (MP:6936) and
  `ExactOrderWalk*` (MP:7062-7331):
  - It projects one flat pool in which multi-colour sources become `wild` (the Sprawl bonus too, MP:6311; it never got
    the walks' colour lock).
  - It tries the given order, then the maker hoist, then **every permutation for n ≤ 7**, inside domain gates.
  - The site-0 fallbacks (`UnlockPayableOrder`, `AuraPayableOrder`, `DamagePayableOrder`) each search the nearest
    permutation within their domain.
- **APPLY-DROP-ORDER has three mechanisms:**
  1. the projection over-credits (wild Sprawl, an unfed Signet), so the given order is kept;
  2. the domain gate does not admit the order;
  3. the projection under-credits (unlocks, sacrifice rituals, reducers, growth), so no permutation "pays".

  The walk admits a subset when any of its orders pays, while the apply uses only the site-0 decider's order.

**How many sites re-encode each mechanic** (admission side): land Auras ~16 functions, filters ~10, Utopia Sprawl's colour
~6, rituals ~8, reducers ~6.


## 2. Which gate produces each ENUM-GAP (measured, not inferred)

**Method.** `MTG_GATE_ATTRIB=1` is set beside `MTG_MANA_ORACLE=2`.
- In the oracle's observe pass, the body records the first gate that would have refused each admitted subset in
  normal mode. It also re-asks the odometer's per-selection tests: the scalar bound, the selection-exact gate and its
  reducer refinement, which observe mode lifts before the body runs.
- It prints `[gate-attrib] t pre hand <gate>: <actions>`. `build/scratch/step2/join.py` joins each ENUM-GAP flag to that
  line by game seed, turn, main phase, hand size and action multiset.

**Corpus.** Every game holding an ENUM-GAP in census1227-light (36 games, the 10 light decks with gaps), one game per batch
job. The base arm reproduces **exactly the census's 145 ENUM-GAPs**. The heavy decks ran partially (Accomplished
Alchemist 25 flags) before I stopped them for cost; the heavy census1227 had not landed.

| gate (first refusal) | light | AA (partial) | decks and the mechanism the gate misses |
|---|---:|---:|---|
| **odo-selgate** (`BuildManaGateIndex` per-selection terms) | 52 | 0 | Storage Lands 42: Crackle X + Seething Song + Fall + sac Tinder Farm (sac-land and storage-counter mana have no term). Mirrorwing 6: Gold Rush's Treasure. Goblins 4: Skirk Prospector eating creatures. |
| **ef-no-interact** (`exec_feas_rescues` whitelist) | 47 | 0 | Mirrorwing 38: an instant/sorcery Treasure maker (Gold Rush) funding a later cast. Goblins 7: a cast Skirk eats itself or a token for {R}. Elves 1: Lodge/Marwyn. Stuffy Doll 1. |
| **odo-bound** (`ManaPruneBound`) | 10 | 21 | AA 21: lifegain-to-mana (Alchemist after Nourish / Feed the Clan / Weather). Cyclone 4. Boars 2: creature-only mana (Somberwald Sage). Keep Mana 2: Awakening's untap. Mirrorwing 2: an existing Treasure. |
| ef-walk-fail | 4 | 0 | Storage Lands: the walk's own mechanics (sac land) |
| odo-selexact (`SelGateExactRefuses`) | 3 | 0 | Beasts 2: Nykthos devotion with Garruk / Warchief. Goblins 1. |
| colour-exact | 2 | 0 | Mirrorwing: Treasure colour |
| UNATTRIBUTED | 27 | 4 | No mana gate in the body refused them. They are offered by the subset body but missing from the menu, so a later menu-assembly step removes them: duplicate-action or sibling folds, fan materialisation, X-value variants (Elves 6 with two Priests; Mirrorwing 13 with targeted Gold Rush; Cyclone 4 dig; Wellwisher 4). This is not a payability gate. It is the oracle's next attribution step. |

**Read-out.**
- **The odometer, not the body, is the largest single source: 65 of 145 light gaps (45%), 21 of 25 AA.** The body's
  whitelist is 47 (32%).
- Every gate fails for the same reason. It is a whitelist of supply terms, and the line uses mana that arrives mid-line
  from a mechanism the list does not name: a creature eaten for mana, a spell that makes a Treasure, a sac land,
  lifegain turned into mana, an untap-all, creature-only mana, devotion.
- APPLY-DROP-ORDER is 5 in these games (37 in the full light census). Its mechanisms are in section 1e.

## 3. First prototype: `MTG_EF_ADMIT_ANY` (the whitelist as a relaxation), and why it barely moves ENUM-GAP

**The change.** In `exec_feas_rescues`, a subset with no listed interaction goes straight to `SubsetPayableSequential`,
skipping the ef-* ceilings. The walk already pays natively, then with line payer pass 2. Default OFF.

**Results:**
- **Oracle, same 36 games:** ENUM-GAP 145 → 142, PHANTOM 468 → 468.
  - All 47 ef-no-interact gaps became `ef-any-walk-fail`: **the walk refuses every one of them as well.**
  - The 3 fixed are UNATTRIBUTED (Wellwisher), moved by the menu change.
- **Play, 12 light decks × 12 games, held-out seed 8800001, oracle off:**
  - flag-off build vs the census1227 binary: **all 12 digests identical** (byte-identity PASS);
  - flag on: Wellwisher's digest moved, avg turn identical (4.25);
  - CPU within noise. User seconds: off 89.7, on 81.6, ref 80.8; off and ref run identical code, so the box contention
    alone is about ±10%.

**What it shows.** The walk is not the payer. `SeqWalkFixedOrder` (TS 15176) is a second applier with its own model of
about 15 mechanics. It has no model of a cast creature eaten for mana during payment, or of a Treasure made by an
instant or sorcery's resolution (it knows ETB Treasure). Line payer pass 2 only re-chooses payments *within* the walk's
model. So relaxing a gate in front of the walk buys nothing while the walk itself is a re-encoding. The prototype stays
on the branch as evidence. I do not propose adopting it alone.

## 4. Proposed plan, ordered

**The principle:** "ask the payer" has to mean the one applier itself, not a walk. That means a trial apply of the
subset as a plan on a scratch board, in the engine's order, with the line payer live (`linepay::LiveScope`,
Restart/PinPay), exactly as the committed apply. Call it `LinePays(state, plan)`. It is an applier trial. It adds no
search branch: it answers yes or no for a candidate the enumerator already produced, and the payer chooses nothing
the search does not see.

**Step 2.0: build `LinePays` and make the walks thin wrappers (no gate deleted yet).**
- `SubsetPayableSequential`, `SubsetPayableWithFilters` / `AsExecuted`, `SeqWalkFixedOrder` and `OrderPaysSequentially`
  route to `LinePays` in the engine's order.
- The only alternative orders are the USER-agreed ones and the provider `ArrangeCastOrder` rules, which already stand.
- Delete the unmodelled-kind refusal (TS 16693), because the applier models SacForMana, Suspend and activations.
- Delete the selection-order producer pass in SPWF.
- **Measure:**
  - census regressions on the fixed corpus (48 decks, seed 7310001, `--no-identity`): previously correct verdicts
    that broke, per class;
  - ENUM-GAP / PHANTOM deltas;
  - paired play A/B at play settings on the 15-deck held-out set;
  - the walk-call count and wall time, with `MTG_PGO=0` on both arms.
- **Expected:** the 47 whitelist gaps become payable once a gate routes to `LinePays` (step 2.1). ef-walk-fail
  disappears. APPLY-DROP-ORDER's "walk admits on any order, apply uses one" mismatch disappears.
- **CPU risk:** an applier trial costs more than a walk (effects resolve). Mitigations:
  - the existing `SpsCrossEnumMemo` keyed on the mana-relevant board;
  - call only on subsets the flat model refused, which are already rescue-only today;
  - the line payer's own `TapFlowInfeasible` and arrival-aware rest bound before any backtrack;
  - the line-payer verdict memo (`MTG_LINE_PAYER_MEMO`, 74% hits on walks).

  The known failure mode is proving an admitted line unpayable by replay: +235% Sea and +9,550% Jumbo in the D spike,
  at walk sites. **Kill criterion:** any deck over +25% CPU at play settings. The response is a memo or bound in the
  payer's own terms, never a gate.

**Step 2.1: the body whitelist becomes a relaxation.** This is `MTG_EF_ADMIT_ANY`, now pointing at `LinePays`. It is
already prototyped. It targets the 47 measured gaps (Mirrorwing 38, Goblins 7). The ef-* ceilings (ef-scalar,
ef-aura-scalar, ef-total) are deleted one at a time after it, each measured. They are only cheap pre-filters for the
walk, and the payer's own flow bound replaces them.

**Step 2.2: the odometer.** It is the largest share (65 light, 21 AA), and it has the highest CPU risk, because it prunes
whole groups before 2^n subsets are built. Proposed relaxation:
- Invert the whitelist into a bail list. Each candidate gets a per-card upper bound on the mana it can add this turn,
  read from the payer's card model: mana abilities, Treasure creation, sac-for-mana, untap, lifegain-to-mana.
- A candidate whose card the model cannot bound bails the bound for its group (unbounded), instead of contributing 0.
- That makes the bound sound by construction. CPU then depends on how many decks bail: Storage Lands, Goblins and AA
  will.
- For those decks, the alternative that keeps CPU is the payer's own supply bound per selection (`UntappedManaUpperBound`
  plus the summed rest-of-line flow), applied at the emission test instead of the group early-out.
- **Measure:** enumeration counts and wall per deck at play settings, plus the census.
- Order inside the step:
  1. odo-bound (the AA lifegain term);
  2. odo-selgate (sac lands, Treasure, eat);
  3. odo-selexact. Its documented Apex loss is recovered today by a breakpoint continuation; delete it once the payer
     prices the Apex float.

**Step 2.3: the colour gates** (colour-exists, colour-exact, ritual-colour, the Solve twins `SubsetPayable(have)` /
`colour_feas`). They become relaxations whose refusal routes to `LinePays`. Measured gaps are small (colour-exact 2),
and the CPU risk is low because they run only on survivors.

**Step 2.4: the order decider** (`PayableCastOrderCoreImpl` and the site-0 fallbacks):
- check the given order with `LinePays`;
- remove the n ≤ 7 permutation search and the domain nearest-permutation searches, unless the USER confirms them as
  agreed fallbacks (open question 2);
- keep the provider `ArrangeCastOrder` rules and the range ladder, judged by `LinePays`.

Target: APPLY-DROP-ORDER (37 light) and the wild-Sprawl over-credit.

**Step 2.5: the oracle-blind layers.**
- The `pre.` filters, irencrag-order and the CollectActions X ladders / count caps / activation candidates / breakpoint
  openers.
- The first step is to extend observe mode to them, so the census can see them. Today no measurement shows whether they
  refuse payable lines.
- The UNATTRIBUTED 27 (menu assembly) need oracle attribution first.

**Step 2.6, last: the `Solve::consider` twin.** It is beyond the horizon only, so it affects leaf values. Judge it on leaf
CPU and quality separately.

## 5. Extra-search sites this plan would add (for USER review)

None of these adds a branch. Each is a yes/no verdict on a candidate the enumerator already produced.
1. `LinePays` trials at every walk call site (step 2.0), replacing walks. This is more work per call than a walk.
2. `LinePays` on every flat-refused subset with no listed interaction (step 2.1; today those are refused without a
   walk).
3. Per-selection payer supply bounds at the odometer emission test (step 2.2), for decks whose candidates bail the
   group bound.
4. The line payer's backtracker inside those trials: the existing HookA, already USER-listed in step 1.

Removed: the decider's n ≤ 7 permutation search, the 13-domain unlock-order DFS and the per-domain nearest-permutation
fallbacks. Those are cast-order enumeration (pending question 2).

## 6. Open questions for the USER

1. **Is a `LinePays` applier trial (step 2.0) acceptable as the payability verdict?** The walks would be deleted, at
   higher cost per verdict, with the CPU kill criterion at +25% per deck. The alternative, teaching the walk each
   missing mechanic, is the re-encoding the redesign exists to remove.
2. **Do the decider's permutation searches count as USER-agreed fallbacks?** These are `PayableCastOrderCore`'s n ≤ 7
   nearest-permutation search, the `UnlockOrderSearch` domains, and the Sea `LandAuraOrderDomain` search. Only the maker
   hoist is recorded as USER-adopted (`MTG_PAYABLE_ORDER`, 2026-09-27). If they are not agreed, step 2.4 removes them and
   any line that needs another order must get a USER order rule.
3. **Where are two of the agreed order rules in code?** "Usable-host fallback" (rule 1) and "untapped host's Aura first"
   (rule 3) have no site matching the wording. The nearest are listed below. Also: is AA's V2 Sprawl before Wild Growth
   (DP:69028) an exception to rule 1, or is rule 1 Jumbo-only?
4. **May the odometer give up pruning for decks whose candidates cannot be bounded (step 2.2), with an expected CPU
   cost?** Or should it be replaced by a per-selection payer bound from the start?

USER-agreed order rules located (for step 2.4):
- **Wild Growth before Sprawl:** Jumbo `CastOrderRank` DP:39618, fallbacks `JumboOvergrowthAtBreakpoint` DP:39766.
- **Land Auras → untapper → rest:** EDF `CastOrderRank` DP:73939-74060, `EdfRangeAurasBehindUntappers` ~DP:74191.
- **Untapped host's Aura first:** nearest is the Generic rank DP:10964 plus the decider's untapped-host hold MP:6292.
- **Auras → lifegain → Alchemist tap:** AA V2 list DP:69027, Weather ladder DP:69211, `ManaSourceRank` DP:69282.

## 7. Artefacts

- Commit `a5e2ef9ce`: `MTG_GATE_ATTRIB` and `MTG_EF_ADMIT_ANY`, both default OFF. Flag-off play is byte-identical on 144
  games. The flag-off oracle reproduces the census exactly.
- Scratch, in `build/scratch/step2/`:
  - `samples_*.json`, `tr_*.jsonl`: the coarse `MTG_DBG_MULTI` traces;
  - `man{A,B}L.json` and `or_{base,admit}_{A,B}.err`: the oracle arms;
  - `parse.py`, `join.py`: the attribution join;
  - `base.jsonl`, `admit.jsonl`, `base_final_partial.jsonl` (AA partial);
  - `man_play.json`, `play_{ref,off,on}.{out,err}`: the play A/B.
- The census1227-heavy run (another session's) was still running at the time of writing.
  Re-run the attribution there for Accomplished Alchemist / Maze / Shades / EDF with `MTG_GATE_ATTRIB=1`.
