# Line payer CPU, round 3 (2026-12-25)

Branch `wip/line-payer-cpu3-20261225`, from the shared head `84b7734ad` (batch 4). Scratch:
`/workspaces/MagicDeckTester/build/scratch/line-payer-cpu3/`. Base binary `mtg.base` = `mtg.g2` from the gaps round
(`8f9342561`; `src/`, `decks/` and `src/cards` are identical to `84b7734ad`). All arms Release, `MTG_PGO=0`.

USER, verbatim (2026-12-25): "Remember that we still need to be careful about the non-clairvoyant case, but otherwise I
tend to agree with this route. We can try to see if there is additional headroom to optimize, but I do expect to pay some
cost for this no matter what we do and 15% is not totally out of the realm of expectation."

## 1. Where the overhead is now (profile first)

`perf record` (dwarf call graphs, `--no-inline`) of a Profile build of `84b7734ad` on `prof.json` (6 decks, seed 9600001,
96 games), payer on and off, then single-deck profiles of hinata, niv and maze with 64 KB stack captures (the 16 KB
captures of round 2 truncate HookA's deep stacks, so its callers were lost). Instructions retired (`perf stat`, prof.json,
2 threads): payer off 478.4e9, on 613.5e9 (+28%; cycles +22%). Shares of each deck's own samples:

| category | niv | maze | hinata | note |
|---|---:|---:|---:|---|
| payer calls made by the line payer (HookA, one-cast, demand walks) | 7.2% | 12.2% | 2.1% | counted work (`workctr::kPay`): cutting it re-prices the search |
| HookA in total (any caller) | 14.5% | 15.6% | ~2% | inside it: payer 40-60%, board copies ~16%, pre-taps / offers 6-16%, CKey 5%, Transfer 6% |
| demand walks (`LinePayDemandWalk`) | 2.5% | 0.2% | 5.0% | half of it payer calls and HookA; the rest the walk's own board copy and recording |
| record snapshots (`SnapCopy`) | 1.9% | 0.5% | 1.7% | |
| the Restart exception (`__cxa_throw` / unwind) | 1.4% | ~0 | 0.3% | |
| the apply wrapper (entry copy, scopes) | 0.7% | 0.2% | 0.6% | |
| known-rest building (`LinePayKnownRest`) | 0.1% | 0.1% | 0.5% | Action copies |

So most of the cost is the payer's own search (counted payer calls, plus the boards each one needs); the bookkeeping
around it is a few percent of a deck at most.

## 2. What landed (commit `89e3a53e4`, all exact)

| cut | what it removes |
|---|---|
| poisoned-frame snapshot skip | once a frame PAID a cast the backtracker does not model (`Rec::unmodeled`: untap ritual tap-ahead, doubler), the records after it take no pre/post snapshot: every later line holds that record and HookA answers "unmodeled" from its tag before reading a board. The haste strand test reads a new per-record `haste_pre` (equal to `HasteFloatUnits(pre)`: floats only). Off under the probe, `MTG_LINEPAY_PROBE_OUT`, `MTG_LINEPAY_PROBE_SNAPCHECK`, and in an attempt with pins (PinPay reads `Key(r.pre)`). Applies to a demand walk whose parent frame is poisoned. Hinata (tap-ahead) is the deck it hits. |
| HookA float stats | `float_line` / `float_pre` (two `TappedBy` vectors per line step) are printed by the probe summary only: computed under the probe / `Out()` only. `InitRun` (per-step strings and vectors) moved past the "unmodeled" and "single" exits. |
| `NumbersUnique` | a warm buffer instead of a vector per call (two calls per record per HookA). |
| known rest | the one-cast existence test stops at the first cast of the rest (it only asks "empty?"); the rest and its `ord` live in warm per-depth buffers (copy-assigned Actions). |
| GenEnum root's known payment | the enumeration's root node (nothing pre-tapped, held or set aside) is the payer's own payment of the cast on its board, which Dfs has just made (stage 0, or the last cast's first try). The root now takes that outcome (the board, or the failure) with the payer call's work counters replayed (`workctr` every kind, the replayed share too) and the call counted (`Run::calls`, the enumeration's cap). Only when that call made exactly one `kPay` (no nested payer call) and the root's float clamp is a no-op. Verify mode `MTG_LINE_PAYER_ROOTPAY_VERIFY=1` re-pays and compares. |

The root fold needed the single-call guard. Without it the verify mode found 551 of 101,211 roots (prof.json) whose
repeat cost less than the first call (`kPay` and `kSimKey`): the payment refine's verification payments leave a table
entry the repeat hits. Every one of the 551 had nested payer calls; 0 of the 100,482 single-call roots differed; the
boards were identical in all 101,211. With the guard: 415,477 root checks on the 520-game corpus, 0 mismatches.

Instructions retired on prof.json (2 threads, digests and units identical in every arm): base 613.46e9, first four cuts
611.64e9 (-0.30%), plus the root fold and `NumbersUnique` 609.77e9 (-0.60%). That is -2.7% of the payer's +135e9.

## 3. Byte-identity proofs (`mtg.fin` = `89e3a53e4` vs `mtg.base`)

- Corpus (13 decks x 40, seed 7310001, 520 games): every job's digest and work units identical. The root-pay verify arm
  (`MTG_LINE_PAYER_ROOTPAY_VERIFY=1`) is identical too, with 415,477 checks and 0 mismatches.
- prof.json (6 decks, 96 games): identical (the c1 and c2 intermediates too).
- Held-out `ab.json` (15 decks x 400 x seed blocks 9960001 and 9970001, 12,000 games): 30/30 jobs, digests and units
  identical (fin vs base, and base2 vs base).
- Order independence (`--threads 1` vs `--threads 4`, per-game `[win]` lines sorted, job digests and units):
  identical on `leak/snowfull.json` (Snow d5 s3003, 150 games; digest `e763bfee5230de9c`, the same as the gaps round's) and
  `leak/wide.json` (alchemist, extra turns, five colour, niv; 160 games).
- Scenarios (`MTG_BIN=mtg.fin bash test/scenarios.sh`): 797 passed, 0 failed.
- Full `mtg-test` (`./build.sh release -- --target mtg-test`, run in full): 5417/5417 test cases, 3,893,629/3,893,629 assertions passed (Release, `mtg-test` built from 89e3a53e4)
- Windows CI (`.github/workflows/build.yml`, run 51801740967 on `89e3a53e4`): green.
- NC: section 5 (5/5 digests and units identical).

## 4. CPU per deck (held-out `ab.json`: 15 decks x 400 x seeds 9960001 and 9970001, 12,000 games per arm)

Arms back to back in one lock hold, 32 threads: base, fin, off (= `mtg.fin` with `MTG_LINE_PAYER=0`), base2. CPU is the
sum of per-job `cpu=` (ms), shown in seconds.

| deck | base | fin | base2 | off | fin/base | base2/base | fin/off | base/off |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| accomplished_alchemist | 1803.9 | 1794.6 | 1828.0 | 1483.5 | -0.5% | +1.3% | +21.0% | +21.6% |
| bruna | 914.4 | 893.2 | 920.3 | 833.1 | -2.3% | +0.7% | +7.2% | +9.8% |
| burn | 84.2 | 83.3 | 85.9 | 79.2 | -1.1% | +2.0% | +5.2% | +6.3% |
| elves | 150.4 | 148.4 | 151.0 | 120.9 | -1.4% | +0.4% | +22.8% | +24.4% |
| five_colour | 1862.9 | 1762.3 | 1916.6 | 1644.8 | -5.4% | +2.9% | +7.1% | +13.3% |
| hinata | 8448.1 | 8444.8 | 8582.4 | 7663.0 | -0.0% | +1.6% | +10.2% | +10.2% |
| jumbo_cactuar | 333.6 | 332.7 | 337.5 | 317.5 | -0.2% | +1.2% | +4.8% | +5.1% |
| maze_s_end | 2136.8 | 2047.2 | 2057.0 | 1707.7 | -4.2% | -3.7% | +19.9% | +25.1% |
| nivmizzetcombo | 2980.9 | 2913.8 | 2943.4 | 2016.5 | -2.3% | -1.3% | +44.5% | +47.8% |
| sea_creatures | 1115.9 | 1052.7 | 1055.4 | 966.2 | -5.7% | -5.4% | +9.0% | +15.5% |
| selesnya_lifegain | 214.7 | 212.3 | 223.1 | 200.7 | -1.1% | +3.9% | +5.8% | +7.0% |
| shades | 638.6 | 644.8 | 624.0 | 597.2 | +1.0% | -2.3% | +8.0% | +6.9% |
| stompy_surprise | 196.5 | 192.2 | 197.6 | 184.6 | -2.2% | +0.6% | +4.1% | +6.4% |
| unpredictable_cyclone | 3074.8 | 3057.3 | 3258.8 | 2888.2 | -0.6% | +6.0% | +5.9% | +6.5% |
| walls | 1016.6 | 1014.5 | 984.8 | 921.3 | -0.2% | -3.1% | +10.1% | +10.3% |
| **TOTAL** | **24972.2** | **24594.3** | **25165.7** | **21624.2** | **-1.5%** | **+0.8%** | **+13.7%** | **+15.5%** |

(`/usr/bin/time` user: base 24,746 s, fin 24,355 s, base2 24,936 s, off 21,430 s.) fin vs base and base2: 30/30 jobs,
digests and units identical.

**Noise band.** The repeat of the base arm came out +0.8% overall (decks -5.4%..+6.0%). fin ran between the two base arms
and beat both: -1.5% vs base, -2.3% vs base2, -1.9% vs their mean. Per deck it is within the band except that fin is below
both bases on 12 of 15 decks. Read it as about -1..-2% of total CPU. That matches the instruction count (-0.6% of all
instructions on prof.json, a sample where the payer is a larger share) only roughly; the copies these cuts remove are
memory traffic, which costs more cycles per instruction than the average.

**The line payer now costs +13.7% CPU over `MTG_LINE_PAYER=0`** on this sample (base: +15.5% vs the same off arm; the
mean of the two base arms: +15.9%). `off` plays different games on 24 of 30 jobs (the payer changes play), so this is the
cost of the payer's play, not pure overhead. niv (+44.5%), elves (+22.8%), alchemist (+21.0%) and maze (+19.9%) carry the
most.

## 5. NC

`MTG_NC_SEARCH=1`, `ncab.json` (bruna, elves, five colour, selesnya lifegain, stompy surprise; seed 9300001, 100 games
each, play settings), `mtg.fin` against `nc.g2` from the gaps round (the same base binary and manifest; `decks/` and the
card data unchanged since):

| deck | avg base | avg fin | digest | units | CPU base s | CPU fin s |
|---|---|---|---|---|---:|---:|
| bruna | 5.1800 | 5.1800 | same | same | 7,292.8 | 7,467.8 |
| elves | 4.1900 | 4.1900 | same | same | 5,003.1 | 5,033.9 |
| five_colour | 5.0800 | 5.0800 | same | same | 15,183.5 | 15,584.9 |
| selesnya_lifegain | 4.5300 | 4.5300 | same | same | 1,614.6 | 1,620.8 |
| stompy_surprise | 4.1400 | 4.1400 | same | same | 3,703.2 | 3,800.7 |

5/5 digests and units identical, so every NC game played the same line. (The CPU columns are from two sessions hours
apart, not back to back: +2.2% is box drift, not the change.) The NC guard is untouched: nothing here rewinds, the
snapshot skip only drops boards no reader opens, and the root fold reuses a payment Dfs made on the same scratch board.
Neither reads a library.

## 6. What headroom remains, and where

The exact headroom is close to used up. This round removed about 1-2% of total CPU. What is left is mostly the payer's
own search: payer calls (each counts `workctr::kPay`, so the budget sees them), and the boards each call needs. In
order of size:

1. **HookA's search (niv 14.5%, maze 15.6% of each deck).** 40-60% of it is payer calls: the enumeration's payments, the
   rest bound's summed bill (the root bound alone is the larger part: 226 of 283 RestBound samples were the root call), and
   inside each payer call the payment refine (`PayRefineAfter`, 10-20% of HookA) and the provider hold-up (maze 15%). Cutting
   these is re-pricing. Candidates, none measured yet: (a) cache the GenEnum classification (`EnginePreTapOfferFor` and the
   one-face pre-tap test) and `ApplyPreTapImpl`'s offer lookup per board across the Dfs nodes of one HookA (exact if the
   offer code is pure; pre-taps and offers are 6-16% of HookA); (b) the walk verdict memo (parked in round 2 at ~0.5%).
2. **Demand walks (hinata 5%).** 10.6M walks per 400 hinata games for 30K realised restarts. About half is the walk's own
   payer calls and HookA (counted). The rest is the walk's full board copy (`PayScratch`, libraries included) and its
   recording. A re-pricing fold that is sound: skip a demand walk whose parent frame is poisoned (its HookA can only answer
   "unmodeled"). It needs the held-out A/B; it helps hinata only.
3. **The Restart exception (niv 1.4%, hinata 0.3%).** Every realised line unwinds `ApplyPlanDirectBody` by `throw`. Returning
   a status through the body instead would be exact but touches every return path of the applier. The restart-resume
   idea (round 2) was parked at ~0.2%.
4. **Record snapshots (niv 1.9%, hinata 1.7%, after this round's skip).** A snapshot of only the fields the payer and
   HookA read would be exact if the field set were complete, but `GameState` has ~1,900 lines of fields and the payer reads
   widely (round 2 put it at ~1%).
5. **The apply wrapper (~0.6%).** Mostly the entry copy, libraries included, needed only on a restart (0.6% of applies).

Re-pricing cuts that would matter need the held-out A/B with every deck net <= 0 and d8 b0 recovery. None of the above
looks big enough to be clearly worth that on its own; (1a) and (3) are the exact ones worth trying next, worth about
0.5-1% of total CPU each.
