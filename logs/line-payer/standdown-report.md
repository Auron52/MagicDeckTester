# Line payer: convergence by deletion, the remaining payment rungs stood down outside NC (2026-12-25)

Branch `wip/line-payer-standdown-20261225` (worktree `.claude/worktrees/line-payer-rollouts`), based on `91740a5b0`
(shared head `461e7e8bc` + a plan-status commit: line payer default ON in search, real play, rollouts and walks; one-cast
demand ON; the line-keep rung retired outside NC). All arms `MTG_PGO=0`, the same binary on both arms, one pooled
`mtg --batch` per arm at each deck's shipped play settings, serialised on `build/scratch/line-payer/bigrun.lock`.
Scratch: `/workspaces/MagicDeckTester/build/scratch/line-payer-standdown/`.

Bar (USER, verbatim): "+1 is not neutral. 0 is neutral." Every slower game must recover at `--depth 8 --budget-ms 0`.

## 1. Inventory: payment rungs and levers still active outside NC

What the line payer covers today: the casts of the KNOWN line of an apply (restart backtracker in restartable applies
and walk pass 2; the one-cast demand where the frame cannot restart; the known rest carried across a breakpoint opener),
plus the haste demand (a creature cast of the line that should take Generator Servant's tagged `{C}`). It does NOT cover
activations in the line, hand demand past a breakpoint (cards not yet seen), a later phase's demand, a provider's
hold-up demand, or combat value.

Verdicts: section 2 (every candidate retired together meets the bar) and 2b (per-candidate attribution).

### 1a. Already retired outside NC before this step

| rung | how |
|---|---|
| line-keep (`LineReducerKeepHold`, all sub-modes; the payer's only `MinimalPayments` use) | `LineKeepRetired()`, 2026-12-24 (`onecast-report.md`) |
| `MTG_PAY_ROLLBACK` | deleted in step 1c |
| `MTG_LINE_SPARE_TIGHT`, `MTG_PREPAY_FLOAT_POOL`, `MTG_RAMP_FEED_ROUTE` | stood down in LIVE frames only (`MTG_LINE_PAYER_DROP` bits 16/32/64); their paths in non-restartable frames (one-cast plans, walk pass 1, an apply past its restart guard) still ran |

### 1b. The candidates measured here (`MTG_LINE_PAYER_RETIRE` bit)

| bit | rung / lever | hole it patched | does the line payer cover it? |
|---|---|---|---|
| 1 | `MTG_SERVANT_HASTE_KEEP` (`HasteKeepUnits`) | a noncreature cast drained Generator Servant's haste-tagged `{C}` before a later creature of the same line (niv "crack Servant, Signet, hasty Niv") | yes: the haste demand (`MTG_LINE_PAYER_HASTE`) runs the backtracker on a haste strand; unit test "with the rung off, the line payer keeps the Firemind's haste" |
| 2 | `MTG_RAMP_FILTER_C_FEED` (EnumeratePlans' flat-test relabel) | the flat pool read a ramp filter's feed as coloured, so `{Niv-Mizzet, Brainstorm}` off Servant's `{C}{C}` through Izzet Signet was never offered (an ENUM-GAP) | yes: the refused subset falls through to the payability walk, whose line payer pays the `{C}` feed (unit test, lever off + payer on: offered) |
| 4 | `MTG_RAMP_FEED_ROUTE` beyond live frames | the greedy spent a ramp filter's last feeder; route it through the filter | yes in restartable frames (adopted in step 1c); elsewhere the one-cast demand and walk pass 2 |
| 8 | `MTG_LINE_SPARE_TIGHT` beyond live frames | zero-surplus colour short (Angels: Righteous Valkyrie's generic ate the `{W}` Lightstall needed) | as bit 4 |
| 16 | `MTG_PREPAY_FLOAT_POOL` beyond live frames | the whole-turn prepay declined on a floating pool | as bit 4 (step 1c's niv gi104 case was a haste loss, closed by `MTG_LINE_PAYER_HASTE`) |
| 32 | any-colour filter feed route (`AnyFilterFeedRouteHold`) | the greedy spent a source the rest of the line needs to feed an any-colour filter | yes (later casts of the known line) |
| 64 | scaled-land feed route (`ScaledLandRouteHold`) | a payment left Three Tree City / Baldur's Gate unable to fund the rest of the line (Merfolk Turns) | casts yes; activations in the line no (none of the 15 decks moved, see 2b) |
| 128 | owed-float keep (`KeepOwedFloatPay`) + leftover swap (`SwapLeftoverForLine`) | which floating units a generic pip eats when the rest owes that colour (Dragonstorm Seething Song / Lotus Bloom) | yes: the generic enumeration's set-aside move |
| 256 | `MTG_ONDEMAND_KEEP_COLOUR` + `MTG_ONDEMAND_LUMP_KEEP_OWED` | an on-demand crack / lump crack (Lotus Bloom) that strands a coloured pip of the rest | yes for the line's casts (crack vs plain tap and the crack's colour are pre-tap alternatives) |
| 512 | `MTG_UNSEEN_KEEP_SCARCE` (`UnseenScarceNamedMask`) | a line that opens a breakpoint spent a floating colour the NAMED line still owes | the named line yes (the opener demand); cards not yet seen no (they were never in the rung either) |
| 1024 | exact line float (`ExactLineFloatAfter`) | X spell + land Aura + untapper: the float a multi-unit tap leaves | yes (float alternatives) |
| 2048 | `MTG_LINE_SPARE_GENERIC_FIRST` (`LineSpareSourceMask`) | a generic pip of a colour-short line paid from a non-spare source | yes, as a repair; this is a first-choice ORDERING, so standing it down shifts work to the backtracker |
| 4096 | `MTG_LINE_FLOAT_TAP_FIRST` (`LineFloatTapFirstPlan`) | generic pips spent floating colour the rest owes instead of tapping a spare | as bit 2048 |
| 8192 | scarce-colour hold mask (`ScarceColorHoldMask`) | EDF: Wild Growth's `{G}` took Yavimaya Coast, the board's only `{U}` | as bit 2048 |

### 1c. Not measured: the payer does not cover their hole (they stay)

| rung | why it stays |
|---|---|
| provider hold-up (`ProviderHoldUpHold` / `PaymentHoldUp`) | the demand is outside the line (a cost the deck wants left payable later) |
| Worldfire named-card rules (`MTG_WF_*`) | hand demand including drawn cards |
| visible closer (`VisibleCloserKeepPay`) | past a breakpoint |
| activation line hold (`MTG_ACT_LINE_HOLD`, `ActLineHoldMask`) | activations are not in the payer's line |
| main-2 payload reserve, OneShot / PlanReserve masks | later phase / plan reserve |
| restricted attack hold | combat value |
| pain-aware hand hold (`PD_*`) | life, not mana |
| refiners and amounts (`PayRefineAfter`, `StorageFitAfter`, `StorageTrimToBill`, scaled-fed float) | dominance refiners, not line protection |
| excess release / prepay shrink | a dominance that helps casts outside the line too |
| sink hold (`SinkCostWithLineHold`) | chooses an amount, not a payment |
| dig-float hand demand (`DIG_FLOAT_HAND_DEMAND`) | hand demand past a dig |
| `LINE_SEQ_REST` walk (`LineSeqRestPays`) | a judge, not a rung: its users (owed-float keep, lump keep-owed) are bits 128/256; it stays for NC and for the `rec_line_hold` stamp |
| face / hybrid order (`AURA_LINE_COLOR`, `HYBRID_FLOAT_ORDER`) | output-face ordering; a candidate for the next round |

## 2. The A/B: every candidate stood down outside NC (`MTG_LINE_PAYER_RETIRE=16383`)

Binary `mtg.r1` = `469225a10` (the measurement mask, default 0). 15 decks x 400 games x 2 fresh seed blocks (9100001,
9200001; never used before) = 12,000 games per arm, each deck's shipped play settings. Base = the branch default.
Mean turn with unwon = 9; net = game-turns summed over the deck's 800 games; CPU = summed per-job user CPU.

| deck | base | retired | faster | slower | net | work units | CPU base s | CPU retired s | CPU |
|---|---|---|---|---|---|---|---|---|---|
| accomplished_alchemist | 4.8838 | 4.8838 | 0 | 0 | 0 | -0.13% | 1556.9 | 1494.2 | -4.0% |
| bruna | 4.8300 | 4.8300 | 0 | 0 | 0 | -0.04% | 918.0 | 892.2 | -2.8% |
| burn | 4.2850 | 4.2850 | 0 | 0 | 0 | +0.00% | 79.1 | 79.7 | +0.8% |
| elves | 4.1850 | 4.1837 | 1 | 0 | **-1** | -0.00% | 148.3 | 133.9 | -9.7% |
| five_colour | 4.7213 | 4.7213 | 0 | 0 | 0 | -0.00% | 2127.0 | 2114.2 | -0.6% |
| hinata | 5.3900 | 5.3900 | 0 | 0 | 0 | -0.14% | 8292.3 | 8101.5 | -2.3% |
| jumbo_cactuar | 4.1350 | 4.1350 | 0 | 0 | 0 | +0.00% | 301.4 | 280.6 | -6.9% |
| maze_s_end | 5.3525 | 5.3525 | 0 | 0 | 0 | -0.04% | 2076.3 | 1991.8 | -4.1% |
| nivmizzetcombo | 4.4575 | 4.4575 | 0 | 0 | 0 | -0.58% | 2549.5 | 2637.7 | +3.5% |
| sea_creatures | 5.7387 | 5.7387 | 0 | 0 | 0 | -0.01% | 1108.1 | 1047.5 | -5.5% |
| selesnya_lifegain | 4.6450 | 4.6450 | 0 | 0 | 0 | +0.02% | 272.5 | 270.7 | -0.7% |
| shades | 5.3238 | 5.3238 | 0 | 0 | 0 | +0.00% | 602.1 | 585.2 | -2.8% |
| stompy_surprise | 4.0950 | 4.0950 | 0 | 0 | 0 | +0.00% | 204.5 | 196.8 | -3.8% |
| unpredictable_cyclone | 4.6650 | 4.6638 | 3 | 2 | **-1** | -0.41% | 3112.7 | 3032.6 | -2.6% |
| walls | 4.5625 | 4.5625 | 0 | 0 | 0 | -0.01% | 957.6 | 933.0 | -2.6% |
| **ALL** | 4.7513 | 4.7512 | **4** | **2** | **-2** | -0.17% | 24306.2 | 23791.8 | **-2.1%** |

(`/usr/bin/time` user: 24,111 s base, 23,606 s retired; wall 17:06 vs 16:00.) **Every deck net <= 0.** Digests moved in
alchemist, bruna, elves, hinata, maze, niv and cyclone (2 of 2 blocks each but alchemist, 1). Per-deck CPU swings of
+-5% are the box's run-to-run noise (another session's batches shared the lock queue); the suite total is the signal:
-2.1%, i.e. the retired rungs' own trial payments cost more than the extra line-payer repairs that replace them.

Where the work moved (`[linepay-live]` totals over 12,000 games, every context):

| | base | retired |
|---|---|---|
| live applies | 76.15M | 75.85M |
| cast drops | 48.99M | 48.84M |
| backtracks realised | 2.10M | 2.32M (+10%) |
| backtracks exhausted | 3.79M | 3.79M |
| restarts | 1.98M | 2.24M (+13%) |
| backtracker time | 1,426 s | 1,447 s (+1.5%) |

### Slower games at `--depth 8 --budget-ms 0` (both arms, same binary)

| game | play base | play retired | d8 b0 base | d8 b0 retired |
|---|---|---|---|---|
| cyclone s9100001 gi83 | 4 | 5 | 4 | 4 |
| cyclone s9200001 gi221 | 4 | 5 | 4 | 4 |

**Both recover** (the two arms' d8 b0 games are even digest-identical). No deck is net > 0 and no slower game is
unrecovered, so nothing fails the bar and there is no slower game to root-cause.
