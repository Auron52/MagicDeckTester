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

Verdicts: section 2 (all 14 together meet the A/B bar), section 3 (the full unit target finds four holes the 15-deck A/B
cannot see, so 5 of the 14 stay live) and section 4 (the final 9 retired, re-measured).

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

### 2b. Per-candidate arms (12,000 games each, the two the plan names)

| arm | faster | slower | net | decks whose digests moved | CPU |
|---|---|---|---|---|---|
| bit 1 `MTG_SERVANT_HASTE_KEEP` alone | 0 | 0 | 0 | niv | +1.9% (niv +8.5%, inside the +-5..8% band) |
| bit 2 `MTG_RAMP_FILTER_C_FEED` alone | 0 | 0 | 0 | bruna, niv | +0.9% |

The other twelve single-bit arms were not run: the combined arm already met the bar, and the box was shared.

## 3. The full unit target finds four holes the A/B cannot see

The 16383 tree's full `mtg-test` (5,416 cases): 33 failing cases. The 15 A/B decks do not include Dragonstorm, Dragons,
Merfolk Turns, EDF, Auras, Shadowborn or Worldfire, which are where most of these rungs were born, so the unit target
is the only standing check on them. Attribution by rebuilding with one rung live at a time:

| rung | failing block(s) | level | mechanism | verdict |
|---|---|---|---|---|
| scaled-land feed route (64) | test_mazes_end_f6 g1483, test_merfolk_turns x2, test_beasts_cards Nykthos | payer | `MTG_SCALED_ROUTE_ACTS` keeps Baldur's Gate's fed mode for the line's ACTIVATION (Maze's End `{3}`); activations are not in the line payer's demand | **stays** |
| line-float tap-first (4096) | test_dragons_eng `MTG_DIG_FLOAT_HAND_DEMAND`, 5 Dragonstorm line-float blocks | payer | the plan also carries the dig's held-card demand (a Bolt in hand, not in the line) and `MTG_LINE_FLOAT_UNSEEN_GUARD` (cards the line will reveal) | **stays** |
| scarce-colour hold mask (8192) | test_line_generic.cpp:107 EDF | **apply** (1 spell cast, not 2) | {Cloud of Faeries, Wild Growth onto Mariposa}: Wild Growth's `{G}` takes Yavimaya Coast, the only `{U}`; the line payer does not model a land Aura's host hold (the payer's `reserved_host` / Aura-host exclusion), so it never repairs the drop | **stays** (payer gap) |
| line-spare generic-first (2048) + tight (8) | test_mana_oracle.cpp:1172 Auras Kor draw | **apply** (the continuation's Rancor dropped) | a one-cast plan's breakpoint continuation [Light-Paws, Rancor]: Light-Paws' `{1}` takes the board's only `{G}`; the one-cast demand does not realise a rest that ends in a creature Aura (suspected: the rest walk stops at the targeted Aura cast; not traced) | **stays** (payer gap); spare-tight keeps its step-1c live-frame drop |

The remaining failures were payer-level blocks that call `TapForCostDirect` with the line scopes bound by hand (no apply
frame, so the line payer cannot act): owed-float keep / leftover swap (Dragonstorm x2, Dragonstorm line keep x4,
Worldfire x2, Bruna), unseen keep scarce, on-demand keep colour (Shadowborn Lake), any-colour filter route (Fluctuator),
Jumbo's Zenith X payment, the prepay float pool (niv hole 1) and one oracle classification precondition (an APPLY-DROP the
line payer now realises). Fifteen blocks pin `linepay::LiveForce rung_pin(0)`: they test the rung as it runs under NC and
with the line payer off, exactly as the line-keep step pinned 18 blocks.

## 4. The final set, re-measured (`MTG_LINE_PAYER_RETIRE=1975`)

Retired outside NC: haste keep (1), ramp-filter `{C}` feed (2), ramp feed route (4), prepay float pool (16), any-colour
filter route (32), owed-float keep + leftover swap (128), on-demand keep colour / lump keep owed (256), unseen keep scarce
(512), exact line float (1024). Same binary (`mtg.r1`), same 12,000 games, base = the branch default:

| deck | base | retired | faster | slower | net | work units | CPU base s | CPU retired s | CPU |
|---|---|---|---|---|---|---|---|---|---|
| accomplished_alchemist | 4.8838 | 4.8838 | 0 | 0 | 0 | -0.12% | 1556.9 | 1468.1 | -5.7% |
| bruna | 4.8300 | 4.8300 | 0 | 0 | 0 | +0.04% | 918.0 | 945.9 | +3.0% |
| burn | 4.2850 | 4.2850 | 0 | 0 | 0 | +0.00% | 79.1 | 77.3 | -2.2% |
| elves | 4.1850 | 4.1850 | 0 | 0 | 0 | +0.00% | 148.3 | 147.1 | -0.8% |
| five_colour | 4.7213 | 4.7213 | 0 | 0 | 0 | +0.00% | 2127.0 | 2137.2 | +0.5% |
| hinata | 5.3900 | 5.3900 | 0 | 0 | 0 | -0.00% | 8292.3 | 8063.7 | -2.8% |
| jumbo_cactuar | 4.1350 | 4.1350 | 0 | 0 | 0 | +0.00% | 301.4 | 296.3 | -1.7% |
| maze_s_end | 5.3525 | 5.3525 | 0 | 0 | 0 | -0.03% | 2076.3 | 2005.0 | -3.4% |
| nivmizzetcombo | 4.4575 | 4.4575 | 0 | 0 | 0 | -1.00% | 2549.5 | 2601.4 | +2.0% |
| sea_creatures | 5.7387 | 5.7387 | 0 | 0 | 0 | +0.00% | 1108.1 | 1029.7 | -7.1% |
| selesnya_lifegain | 4.6450 | 4.6450 | 0 | 0 | 0 | +0.00% | 272.5 | 269.3 | -1.2% |
| shades | 5.3238 | 5.3238 | 0 | 0 | 0 | +0.00% | 602.1 | 583.6 | -3.1% |
| stompy_surprise | 4.0950 | 4.0950 | 0 | 0 | 0 | +0.00% | 204.5 | 199.5 | -2.5% |
| unpredictable_cyclone | 4.6650 | 4.6650 | 0 | 0 | 0 | -0.00% | 3112.7 | 3007.0 | -3.4% |
| walls | 4.5625 | 4.5625 | 0 | 0 | 0 | +0.00% | 957.6 | 925.0 | -3.4% |
| **ALL** | 4.7513 | 4.7513 | **0** | **0** | **0** | -0.09% | 24306.2 | 23756.2 | **-2.3%** |

(`/usr/bin/time` user 24,111 s base, 23,572 s retired.) **0 faster, 0 slower, every deck net 0**; digests moved in
alchemist (1 block), bruna (2), maze (1) and niv (2): a line changed, no win turn did. No slower game, so nothing to
recover. The CPU saving (-2.3%) is the retired rungs' own trial payments; the per-deck spread is box noise.

## 5. What was deleted, and the identity of the deletion binary

Commits on this branch: `469225a10` (measurement mask), `144f5475d` (all 14 retired; drop mask deleted), `9682469da`
(scaled-land route and tap-first back), `98b4e13f1` (scarce hold and line-spare generic-first / tight back; 15 unit pins).
Net against the shared head (`git diff 461e7e8bc -- src`):

* `linepay::LineKeepRetired()` is renamed `linepay::RungsRetired()` (= `LiveOn() && !NcGuardOn()`) and now also gates
  the nine retired rungs: `HasteKeepUnits` (Core), the `RAMP_FILTER_C_FEED` relabel block (EnumeratePlans),
  `RampFeedRouteRepay` (Core), the prepay float-pool branch (`BatchPrepayMainCasts`), `AnyFilterFeedRouteHold` (Core),
  `KeepOwedFloatPay` and `SwapLeftoverForLine`, `MTG_ONDEMAND_KEEP_COLOUR` and `_LUMP_KEEP_OWED`,
  `UnseenScarceNamedMask`, and `ExactLineFloatAfter`. Each rung's non-NC path is unreachable with the line payer on; the
  rung code itself stays for NC and for `MTG_LINE_PAYER=0` (the native payer, byte for byte).
* `MTG_LINE_PAYER_DROP` keeps only bit 16 (`kDropSpareTight`, default); bits 32 (`kDropFloatPool`) and 64
  (`kDropRampFeed`) are deleted, subsumed by `RungsRetired()`. `MTG_LINE_PAYER_RETIRE` (the measurement mask) is deleted.
* Nothing else was plumbing-only: `g_line_haste_takers` / `NoteLineHasteTakerCast`, the `LINE_SEQ_REST` judge and the
  heurarm slots all still serve the NC path.

| identity check | games | result |
|---|---|---|
| `mtg.x3` default vs `mtg.r1` `MTG_LINE_PAYER_RETIRE=1975`, the 12,000-game A/B set | 12,000 | digest- and unit-identical on all 30 jobs |
| the same, 520-game corpus (13 x 40, seed 7310001) | 520 | identical |
| corpus with `MTG_LINE_PAYER=0`, x3 vs r1 | 520 | identical (the native payer untouched) |
| NC A/B (`MTG_NC_SEARCH=1`), x3 default vs r1 default, 5 decks x 100, seed 9300001 | 500 | identical (section 6) |
| scenarios (x3) | 797 | 797/797 pass |
| full `mtg-test` unit target (built at `98b4e13f1`, run through `box_lane`) | 5,416 cases / 3,893,351 assertions | all pass |

So the deletion IS the measured arm: its play-change measurement is section 4's table.

## 6. NC (`MTG_NC_SEARCH=1`)

bruna, elves, five_colour, selesnya_lifegain and stompy_surprise x 100 games, fresh seed 9300001. Base = `mtg.r1`
default (the shared head's NC play), deletion = `mtg.x3` default. Every rung retired here is gated on `RungsRetired()`,
which is false under the NC guard, so NC play cannot change by construction; the A/B confirms it.

| deck | avg (both arms) | faster | slower | net | CPU base s | CPU deletion s |
|---|---|---|---|---|---|---|
| bruna | 5.1800 | 0 | 0 | 0 | 7,829.9 | 7,428.9 |
| elves | 4.1900 | 0 | 0 | 0 | 5,057.3 | 5,000.6 |
| five_colour | 5.0800 | 0 | 0 | 0 | 16,171.3 | 15,415.6 |
| selesnya_lifegain | 4.5300 | 0 | 0 | 0 | 1,635.7 | 1,633.0 |
| stompy_surprise | 4.1400 | 0 | 0 | 0 | 3,867.0 | 3,727.0 |
| **ALL** | | **0** | **0** | **0** | 34,561.2 | 33,205.1 |

All 5 jobs digest- and work-unit-identical: NC play and the NC guard semantics are unchanged. With identical work, the
-3.9% CPU is run-to-run noise (the base arm's five_colour tail ran beside other lane jobs).

## 7. Order independence

`mtg.x3` on `build/scratch/line-payer/leak/{snowfull,wide}.json` at `--threads 1` and `--threads 4`: Snow 150 games and
four wide decks (niv, five_colour, alchemist, extra turns) 160 games. Per-game `[win]` lines and job digests are identical
between 1 and 4 threads for both manifests. No new state is set around an apply (the retirements are pure gates), so the
RAII lesson does not apply here.

## 8. Recommendation

* **Adopt `98b4e13f1`** (the deletion = the measured `MTG_LINE_PAYER_RETIRE=1975` arm, digest- and unit-identical on
  12,000 + 520 games). Nine native line-protection rungs stand down outside NC: Servant haste keep, the ramp-filter `{C}`
  feed relabel, the ramp feed route, the prepay float pool, the any-colour filter feed route, the owed-float keep +
  leftover swap, on-demand keep colour / lump keep owed, unseen keep scarce and the exact line float. 12,000 fresh held-out
  games: **0 faster, 0 slower, every deck net 0**; user CPU **-2.3%**; NC identical on 500 games; scenarios 797/797;
  full unit target 5,416/5,416; order independent. It is a play change (digests moved in alchemist, bruna, maze and niv
  without a win-turn change), so smoke/regression GT must be accepted when it lands. I did not accept GT.
* **Five rungs stay**, each with a named reason, not by default:
  * the scaled-land feed route and line-float tap-first carry demands outside the line payer's line (activations; the
    dig's held card and the unseen guard). Their LINE parts could be split off and retired in a later round;
  * the scarce-colour hold mask and line-spare generic-first + tight cover two line-payer GAPS the unit target exposed:
    a land Aura's host hold (EDF) and a one-cast plan's continuation whose rest ends in a creature Aura (Auras Kor draw).
    Fixing those two in the payer is the next convergence step; then both rungs can be re-tested for retirement.
* **Lesson for the next stand-down:** the 15-deck A/B does not contain the decks most of these rungs were written for
  (Dragonstorm, Dragons, Merfolk Turns, EDF, Auras, Shadowborn, Worldfire). The all-14 arm passed the A/B with -2.1% CPU,
  yet four of the rungs had uncovered holes that only the full unit target showed. Run the unit target BEFORE the A/B.

## 9. Files

* Code: `src/ai/LinePayProbe.{h,cpp}` (`RungsRetired`, `MTG_LINE_PAYER_DROP` bit 16 only), `src/ai/ManaPayment.cpp`
  (the gates), `src/ai/TurnSolver.cpp` (float pool, `{C}` feed relabel), `src/ai/EngineFlags.h` (comment); 15 unit pins
  in `test_bruna`, `test_dragonstorm_followups`, `test_dragonstorm_line_keep`, `test_jumbo_cactuar`, `test_mana_oracle`,
  `test_niv_payment_holes`, `test_shadowborn_lakeprof`, `test_worldfire_cont_line`.
* Tools: `logs/line-payer/cpu_table.py` (per-deck CPU per arm).
* Scratch (`build/scratch/line-payer-standdown/`): `ab.{base,all,b1,b2,r3,x3}`, `rec_all.*`, `cs.{r3,lp0}`,
  `csx.{x3,x3lp0}`, `nc.{base,x3}`, `ordx3.*`, `scen_x3.log`, `unit_t1.log` (14-rung tree), `unit_t2sub.log`,
  `unit_t3.log`, binaries `mtg.{r1,x1,x2,x3}`, `mtg-test.{t1,t2,t3}`.
