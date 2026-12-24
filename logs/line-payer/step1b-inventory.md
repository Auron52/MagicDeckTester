# Step-1b inventory: payer rungs the line backtracker would replace (2026-12-24)

Read-only inventory of `src/ai/ManaPayment.cpp` (MP), `src/ai/TurnSolver.cpp` (TS) and `src/ai/EngineFlags.h` at
`93cf0c56d`. Verdicts:
- **(a)** subsumed: the rung only protects mana for later casts of the known line;
- **(b)** partly: it also serves something outside the known line (an activation, a later phase, a provider hold-up,
  hand demand past a breakpoint, or a context with no line);
- **(c)** not a line patch: it stays.

## Where line state is bound

- `ApplyPlanDirectBody` (TS 85764-85780), the one applier, binds every input these rungs read: the unpaid cost, the
  reducer credit, `LineKeepBound`, opens-unseen, the haste takers, the noncreature casts left, and `LineSeqScope`.
- The same set is bound by three payability walks: `SubsetPayableAsExecutedImpl` (TS 13995), `SeqWalkFixedOrder`
  (TS 15088) and `OrderPrepaysWholeTurnImpl` (TS 17267). In the walks the haste takers are 0 and there is no sequence.
- Continuations bind them too: `BindContinuationLineSeeds` (TS 82866; `MTG_CONT_LINE_KEEP` and `MTG_CONT_LINE_SEQ`,
  both ON).
- **Consequence for step 1b.** These rungs decide what the walks call payable, and the walks feed the enumerator. The
  backtracker must therefore run wherever the line is bound: in the walks and the continuation sections as well as the
  applier. Otherwise enumeration and apply disagree, which is exactly the 32% class.

## Rungs

| # | rung (MP lines) | default flags | verdict | what the backtracker must provide first |
|---|---|---|---|---|
| 1 | **Line-keep** `LineReducerKeepHold` 12998-13560, helpers 12435-12997 (`MakeLineKeepOption` 12700, `LineKeepCritGate` 12801, `LineKeepCritLaterAuraHostUp` 12780, `LkrFloatAlonePays` 12967, `PutLineKeepRock` 12530); dispatch in Core 14786-14840 | `LINE_REDUCER_KEEP`, `_KEEP_ROCK`, `_KEEP_CRIT` (+`_MULTI`, `_FILTER`, `_HOST_FLOAT`), `_KEEP_RITUAL` (+`_TIGHT`), `_KEEP_SUSPEND`, `LINE_NC_LEFT`, `_KEEP_SEQ_WALK` (+`_BOUND`), `LKR_FLOAT_EXIT_EXACT`, `LKR_PLAYOUT_OFF`, `LKR_SIGNET_PAIR`, `LKR_NO_SAC_ACTION`, `CONT_LINE_KEEP`: all ON. `LINE_KEEP_ALL` OFF | (a) | The line's cast order, including paid suspends, and the real reducer discount at each cast instead of a credit estimate. The 3,035 `last` firings protect an activation or a later phase, so check them first. |
| 2 | **LineSeqRest walk** 15131-15640 (`LineSeqRestPays(On)`, `LineSeqRestMakesMana`, `LineSeqRestAmountBound`, land-Aura helpers) | `LINE_SEQ_REST`, `_ORDER`, `_KEEP_MAKER`, `_LAND_AURA`, `CONT_LINE_SEQ`: ON | (a): it is a judge, and the backtracker pays the rest instead of judging it | Rungs 1 and 3 and the on-demand strand check must stop calling it. Keep the `rec_line_hold` stamp (TS 87906, 92635) until committed-line replay migrates. |
| 3 | **Owed-float keep** `KeepOwedFloatPay` 15760-15880 | under `LINE_SEQ_REST` | (a): which units float | Float-unit alternatives (the generic enumeration's set-aside move). |
| 4 | **Leftover swap** `SwapLeftoverForLine` 15675-15755 | `LEFTOVER_LINE_SWAP`, `_SWAP_WIDE`: ON | (a) | Same as 3. |
| 5 | **Any-colour filter feed route** `AnyFilterFeedRouteHold` 13571-13620 | always armed | (a) | Nothing more. Counter: `MTG_ANY_FILTER_ROUTE_STATS`. |
| 6 | **Ramp feed route** `RampFeedRouteRepay` 11128-11393 | `RAMP_FEED_ROUTE` ON | (b): in human play it fires on a strand alone, with no line | Keep or relocate the human branch. Counter: `MTG_RAMP_ROUTE_STATS`. |
| 7 | **Provider hold-up** `ProviderHoldUpHold` / `PayProviderHoldUp` 11540-12430 | provider hook `PaymentHoldUp` | (b), close to (c): the demand is outside the line | A "later demand" pseudo-cast. Counter: `MTG_PROVIDER_HOLD_STATS`. |
| 8 | **Scaled-land route** `ScaledLandRouteHold` 13783-13983 | `SCALED_LAND_ROUTE`, `_ROUTE_ACTS`, `_GROWTH_BOUND`, `DEVOTION_ROUTE_OWN`, `_FED_OVERPAY`: ON | (a) once the line includes activations | The plan's trailing activations in the line. Counter: `g_slr_*`. |
| 9 | **Haste keep** `HasteKeepUnits` 11395-11494 | `SERVANT_HASTE_KEEP` ON | (b): losing haste is not a mana failure | A "creature X gets the tagged {C}" requirement. No counter. |
| 10 | **On-demand crack sub-rungs** (~17190-17640, `OnDemandLandHold` 15009) | `ONDEMAND_KEEP_COLOUR`, `_LUMP_KEEP_OWED`, `_VISIBLE_LUMP` (+3): ON | Crack mechanic (c); keep-colour / keep-owed (a); visible-lump (b) | Crack vs plain tap, and the crack's colour, as alternatives. No counter. |
| 11 | **Worldfire named-card rules** (26 `MTG_WF_*`) ~16190-17240 | ON | (b): hand demand, including drawn cards | Stays unless a later-demand input exists. |
| 12 | **Visible closer** `VisibleCloserKeepPay` 15884-16165 | `VISIBLE_CLOSER_KEEP` ON | (b): past a breakpoint | Stays. |
| 13 | **Unseen scarce float** `UnseenScarceNamedMask` 15640-15675 | `UNSEEN_KEEP_SCARCE` ON | (a), with a breakpoint caveat | No counter. |
| 14 | **Line-spare tap order** `LineSpareSourceMask` 1170-1340 | `LINE_SPARE_GENERIC_FIRST`, `_TIGHT`, `_DEPLETION`, `_FILTER_FEED`: ON | (a), but it shapes the payer's FIRST choice, in human play too | Delete only if the backtrack count and CPU stay low. Otherwise keep it as first-choice ordering (permitted). |
| 15 | **Line-float tap-first** `LineFloatTapFirstPlan` 18340-18760 | `LINE_FLOAT_TAP_FIRST` (+3), `LINE_SPARE_STORAGE`, `DIG_FLOAT_HAND_DEMAND`, `PREPAY_WILD_REPLAY`: ON | (b): the dig hand demand is outside the line; the rest is (a) | As 14. |
| 16 | **Greedy hold masks** (rmask 18989-18996) | `SCARCE_COLOR_HOLD` (a); `ACT_LINE_HOLD` (a, once activations are in the line); `LINE_C_HOLD` (OFF, a); `M2_PAYLOAD_RESERVE` (b); OneShot / PlanReserve (c) | mixed | `LINE_C_HOLD` can go any time. |
| 17 | **Restricted attack hold** `RestrictedMayHoldForAttack` 1810-1900 | none | (b): combat value | Stays. |
| 18 | **Face / hybrid order** `AuraLinePipColor` 1957, hybrid float order 18836-18870 | `AURA_LINE_COLOR`, `HYBRID_FLOAT_ORDER`: ON | (a): output faces | As 14. |
| 19 | **Exact line float** `ExactLineFloatAfter` 14198-14258 | gated on X spell + land Aura + untapper | (a) | The float alternatives of multi-unit taps. |
| 20 | **Pain-aware hand hold** 1565-1640 | `PD_*`: ON | (b)/(c) | Stays. |
| 21 | **Pay rollback** `payroll::TryRescue` 14862 | `PAY_ROLLBACK` OFF | (a): a one-step proto-backtracker | Trivial delete. |
| 22 | **Refiners and amounts** (`PayRefineAfter`, `ScaledFed*After`, `StorageFitAfter`, `StorageTrimToBill`) | ON | (c) | The storage trim needs a line-rest input. |
| 23 | **Excess release** (TS ~81540-81600, `BatchPrepayMainCasts` shrink) | `PAY_EXCESS_RELEASE`, `PREPAY_SHRINK`: ON | (c): a dominance that helps casts outside the line too | Stays. |
| 24 | **Sink hold** `SinkCostWithLineHold` 10635 | ON (`NO_LINE_HOLD` turns it off) | (b): it chooses an amount, not a payment | Stays. |

**Oracle use by the payer.** Rung 1 is the payer's only oracle use:
- `MakeLineKeepOption` calls `manaoracle::PerformPayTaps` and toggles `manaoracle::t_float_only` (MP 12703-12716);
- `LineReducerKeepHold` calls `manaoracle::MinimalPayments` under `NoSacActionRouteScope` (MP 13507-13523).

Deleting rung 1 restores independence. `PayRefineAfter`'s `RefinePayment` and the `ScriptedPay` hook also touch the
oracle; both are row 22 and stay.

**Counters.** Rows 3, 4, 9, 10, 11, 13, 14, 15, 18 and 19 have no fire counter. Each needs one before it is deleted.
`g_line_unpaid_cost` stays (177 uses). The deletable globals are `g_line_keep_bound`, `g_line_reducer_credit`,
`g_line_noncreature_mv` / `_left`, and later `g_line_seq`.

## Deletion order

Delete one rung at a time. Measure each with the probe's hook-B misses, the census APPLY-DROPs, a GT A/B on the decks
that move, and the backtrack count and CPU.

0. **Prerequisite:** the backtracker runs in the walks and continuations as well as the applier.
1. Pay rollback (21).
2. Any-colour filter feed route (5).
3. Line-keep (1), in this order: crit mode, then rock / full mode, then reducer-credit mode. Then remove
   `LineKeepBound`, the credit, mv and nc-left globals, `MakeLineKeepOption`, `LineKeepCrit*` and `Lkr*`.
4. Owed-float keep (3) and leftover swap (4).
5. LineSeqRest walk (2).
6. On-demand keep-colour / keep-owed (10, the line part).
7. Exact line float (19).
8. Scaled-land route (8) and `ACT_LINE_HOLD` (16), once activations are in the line.
9. Ramp feed route (6), engine side.
10. First-choice orderings (14, 15, 16-scarce, 18): only if the backtrack count and CPU allow.
11. Haste keep (9).

**What stays** unless the backtracker grows a later-demand bill input: rows 7, 11, 12, 13 (its breakpoint part), 15
(its dig part), 16 (payload), 17, 20, 22, 23 and 24. That input would cover the provider `PaymentHoldUp`, hand demand
past an opener, the main-2 payload and attack value. Even then, the provider hold-up and the Worldfire rules depend on
draws that cannot be known when the payment is made.
