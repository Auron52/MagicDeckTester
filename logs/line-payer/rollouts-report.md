# Line payer in the beyond-horizon rollouts (2026-12-24)

Branch `wip/line-payer-rollouts-20261224`, based on `a995b08f1` (shared-branch head: line payer default ON in search
and real play, rollouts OFF). All arms `MTG_PGO=0`, same binary both arms, one pooled `mtg --batch` per arm at each
deck's shipped play settings. Scratch: `/workspaces/MagicDeckTester/build/scratch/line-payer-rollouts/`.

USER on rollouts (verbatim): "I would probably split them to start, since our primary target is the search. Then we can
make a call on whether the rollouts should be impacted based on the data and on other costs."
Bar (verbatim): "+1 is not neutral. 0 is neutral." Every slower game must recover at `--depth 8 --budget-ms 0`.

## 1. Held-out A/B: `MTG_LINE_PAYER_ROLLOUT=1` vs the landed default

Binary `mtg.r0` = `a995b08f1` unchanged. 15 decks x 400 games x 2 fresh seed blocks (8600001, 8700001; never used
before), 12,000 games per arm. Mean turn with unwon = 9; net = game-turns summed over the deck's 800 games.

| deck | off (landed) | on - off | faster | slower | net | work units | CPU |
|---|---|---|---|---|---|---|---|
| accomplished_alchemist | 4.8900 | +0.0000 | 0 | 0 | 0 | +0.00% | -0.3% |
| bruna | 4.8438 | +0.0000 | 0 | 0 | 0 | -0.17% | +5.2% |
| burn | 4.3050 | +0.0000 | 0 | 0 | 0 | +0.00% | -1.9% |
| elves | 4.2150 | +0.0000 | 0 | 0 | 0 | -0.07% | +20.5% |
| five_colour | 4.7900 | +0.0000 | 0 | 0 | 0 | +0.00% | +14.9% |
| hinata | 5.4700 | +0.0000 | 0 | 0 | 0 | +0.28% | +10.0% |
| jumbo_cactuar | 4.0675 | +0.0000 | 0 | 0 | 0 | +0.00% | +11.4% |
| maze_s_end | 5.4162 | +0.0000 | 0 | 0 | 0 | -0.35% | +2.5% |
| nivmizzetcombo | 4.4925 | -0.0025 | 6 | 4 | **-2** | -1.80% | +26.6% |
| sea_creatures | 5.7263 | +0.0000 | 0 | 0 | 0 | +0.00% | -1.4% |
| selesnya_lifegain | 4.5362 | +0.0000 | 0 | 0 | 0 | -0.01% | +29.4% |
| shades | 5.2862 | +0.0000 | 0 | 0 | 0 | +0.00% | +10.0% |
| stompy_surprise | 4.0488 | +0.0000 | 0 | 0 | 0 | -0.00% | +7.3% |
| unpredictable_cyclone | 4.6813 | -0.0013 | 1 | 0 | **-1** | -0.01% | +3.6% |
| walls | 4.5900 | +0.0000 | 0 | 0 | 0 | -0.34% | +7.7% |
| **ALL (12,000)** | 4.7572 | -0.0003 | 7 | 4 | **-3** | -0.14% | **+9.0%** |

Per block: niv 8600001 2 faster / 2 slower (0), niv 8700001 4 / 2 (-2), cyclone 8600001 1 / 0 (-1).
Total user time: off 23,109 s, on 25,142 s (+8.8%); wall 15:03 vs 15:47. Per-deck CPU is the batch's per-job CPU
(the step-1b noise band is about +-7% per run; elves and selesnya are small decks, 133 s and 232 s off). The
absolute cost sits in hinata (+800 s), niv (+485 s) and five_colour (+341 s).

Every deck is net <= 0, so the bar's first half holds.

### Slower games at `--depth 8 --budget-ms 0` (both arms)

| game | play off | play on | d8 b0 off | d8 b0 on |
|---|---|---|---|---|
| niv s8600001 gi33 | 4 | 5 | 4 | 4 |
| niv s8600001 gi79 | 4 | 5 | 4 | 4 |
| niv s8700001 gi64 | 4 | 5 | 4 | 4 |
| niv s8700001 gi277 | 5 | 6 | 5 | 5 |

**All 4 slower games recover** (the on arm reaches the off arm's play-setting turn at d8 b0). They are horizon noise,
not lines the rollouts' payer makes unfindable. No slower game is unrecovered and no deck is net > 0, so there is
nothing to root-cause under the bar.

### Where the extra CPU goes

The live line payer now runs in the rollouts' applies (`[linepay-live]` totals over 12,000 games):

| | off (landed) | on |
|---|---|---|
| live (restartable) applies | 29.0M | 76.9M |
| restarts | 0.90M | 1.78M |
| applies ineligible as rollouts | 138.4M | 0 |
| applies ineligible as one-cast plans | 82.7M | 172.8M |
| backtracker time | 982 s | 1,606 s |

So of the +2,033 user s, ~624 s is the backtracker's own search; the rest is the re-applies of 0.88M extra restarts
and the per-apply entry snapshot in 48M more live applies. Most of the growth is in niv (applies 1.36M -> 9.51M,
restarts 0.22M -> 0.81M), hinata (5.5M -> 29.7M applies) and walls (1.3M -> 6.0M).

## 2. Default ON (commit `81c96500e`)

`MTG_LINE_PAYER_ROLLOUT` is DEFAULT ON (`EnvOn(..., true)`); `=0` restores the landed default.
* `mtg.d2` (the default-ON tree) default == `mtg.r0` with `MTG_LINE_PAYER_ROLLOUT=1`: digest-identical on all
  12,000 A/B games (the `ab2.on` arm re-ran block 8600001+8700001; every job's digest equal to `ab.on`).
* `mtg.d2` with `MTG_LINE_PAYER_ROLLOUT=0` == `mtg.r0` default (`a995b08f1`): corpus (13 decks x 40, seed 7310001),
  see section 6.
* Scenarios: 797/797 on `mtg.d2` default and 797/797 with `MTG_LINE_PAYER_ROLLOUT=0`.
* Unit tests: section 6.

## 3. Where the line-keep rung still runs (`MTG_LINE_REDUCER_KEEP_STATS`, new per-context split)

Corpus 13 decks x 40 (seed 7310001), 520 games. `why` = why the line payer cannot repair the payment there
(`linepay::LiveFrameWhy`): 3 no apply frame (a payment outside any apply), 4 the innermost frame is another board's
(a scratch copy inside an apply, e.g. a payability walk's pass 1, which records no frame), 5 the frame records nothing
(a one-cast plan: ineligible `short`), 8 a demand walk (step 1c B: the known rest of a line walked across a breakpoint
opener; kind 3), 9 the NC guard. "live" = a live restartable frame where the rung still runs (a payment
outside `CastPre`, e.g. an activation). Fired = the rung changed the payment; tables = `MinimalPayments` asks.

| arm | context | calls | tables | fired | fired by why (live/3/4/5/8/9) |
|---|---|---|---|---|---|
| line payer off (`MTG_LINE_PAYER=0`) | rollout | 4.34M | 5,727 | 11,530 | (payer off) |
| | search | 4.82M | 31,495 | 18,830 | (payer off) |
| landed default (rollouts off) | rollout | 4.34M | 5,813 | 11,122 | all in non-live rollout frames |
| | search | 1.80M | 7,795 | 5,449 | 57/24/735/4,208/425/0 |
| | real | 39 | 0 | 2 | 0/0/0/2/0/0 |
| **rollouts ON** | rollout | 1.31M | 3,759 | 5,384 | 0/534/22/2,035/2,793/0 |
| | search | 1.80M | 7,746 | 5,562 | 57/24/739/4,317/425/0 |
| | real | 39 | 0 | 2 | 0/0/0/2/0/0 |
| rollouts ON, NC (`MTG_NC_SEARCH=1`, 5 decks x 15/5) | rollout | 34.65M | 55,574 | 113,615 | 0/1,779/32,902/9,462/0/69,472 |
| | search | 146K | 100 | 1,114 | 0/0/0/258/0/856 |

Turning the rollouts on halves the rung's rollout firings (11,122 -> 5,384) and cuts its rollout calls by 70%, but
**`MinimalPayments` stays reachable outside NC**: 3,759 rollout tables and 7,746 search tables per 520 games. The
remaining firings are all in frames the line payer cannot restart today:
* **one-cast plans** (why 5): the biggest class in search (4,317) and second in rollouts. The "line" there is the
  single cast plus what the line hold carries after it (the bound continuation across a breakpoint opener,
  activations); the backtracker has no earlier payment to re-choose, so the frame is ineligible by design;
* **demand walks** (why 8): the walk of a line's known rest across a breakpoint opener pays that rest on a scratch
  board with the rung on (2,793 in rollouts, 425 in search);
* **scratch-board payments** (why 4: 739 in search; walk pass 1 and other copies paid inside an apply) and **payments
  outside any apply** (why 3: 534 in rollouts);
* **activations inside a live frame** (live: 57) -- the line has no activation demand.
Under NC the rung runs everywhere (the drop mask is inert under the NC guard): 69K of its 114K rollout firings are
in live frames the guard holds, and the rest are the same classes as above.

## 4. Standing line-keep down inside the rollouts (`kDropRolloutLineKeep`, measurement bit 256)

`MTG_LINE_PAYER_DROP=511` (the adopted 255 + bit 256): with the rollouts live, the whole line-keep rung stands down in
EVERY beyond-horizon playout frame, live or not (never under the NC guard). Same 12,000 games, binary `mtg.d2` both
arms (rollouts ON default vs + bit 256):

| | faster | slower | net | decks whose digests moved | CPU |
|---|---|---|---|---|---|
| rollouts ON + rung down in rollouts | 0 | 1 | **+1 (niv)** | niv (1 block), walls (1 block) | -2.2% (24,543 vs 25,096 user s) |

Only two of 30 jobs moved at all: after the rollouts run the line payer, the rung's remaining rollout role is small.
But niv s8600001 gi290 is slower (T5 -> T6), so niv is net **+1** and this stand-down does NOT meet the bar
("+1 is not neutral"). It recovers at `--depth 8 --budget-ms 0` (T5 both arms).

**Mechanism (gi290, `MTG_LKX_TRACE`, a print-only firing trace).** The games split at the real T3 main 1: with the
rung, the search plays Ponder, attacks with Generator Servant, then Ponder and Cascade Bluffs in main 2 (T5 win);
with the rung down in rollouts it plays Island, Izzet Signet, Ponder, Ponder in main 1 (T6). During the T3 root's
search the rung fires in exactly 3 rollout payments, all the same: a projected T5 **one-cast plan** (Tandem Lookout,
`{2}{U}`, with the line hold owing `{2}{U}{U}`, i.e. `{U}` more after the Lookout), `why = 5`, crit-bound
(`LINE_KEEP_CRIT`), no activation in the hold, and the hold's line casts a breakpoint opener (`g_line_opens_unseen`):
the `{U}` is a cantrip the enclosing line still owes, not a cast of this apply's own plan. A one-cast plan is
ineligible for the line payer (no earlier payment to re-choose), so with the rung down the payer's per-cast choice
strands that `{U}` in those rollouts, the candidate's projected value changes, and the budgeted root picks the other
line. The rung's role here is not a lost line at any budget (d8 b0 recovers); it is the rollouts' estimate of a
one-cast plan whose line hold extends past its one cast.

**What would close it in the line payer's own terms.** Give a one-cast plan's payment the same DEMAND step 1c B gave
a breakpoint opener: when the line hold owes more than the plan's casts, pay the cast so that the rest of the hold
stays payable, with the line payer's generic per-cast enumeration (native's choice first, nothing else searched when
native already leaves the rest payable). That is exactly what the rung does with `MinimalPayments` today, so it is the
step that lets the rung (and the oracle-code use) go from the one-cast frames. Not built here.

### The rung down everywhere outside NC (`kDropLineKeepAll`, measurement bit 512)

`MTG_LINE_PAYER_DROP=767` (255 + 256 + 512): the rung never runs outside the NC guard (search, real play, rollouts),
so the payer never asks `MinimalPayments` outside NC (the corpus stats read 0 calls in every context). Same 12,000
games, binary `mtg.d3` both arms (`ab3.on` digest-identical to `ab.on`):

| | faster | slower | net | decks whose digests moved | CPU |
|---|---|---|---|---|---|
| rollouts ON + rung down everywhere outside NC | 0 | 1 | **+1 (niv)** | alchemist, niv (2 blocks), sea, selesnya, cyclone, walls (1 block each) | +0.3% (25,722 vs 25,646 user s; noise) |

The only game that changes outcome is the same niv s8600001 gi290 (T5 -> T6), which recovers at d8 b0 (T5). So
deleting the rung outside NC costs exactly the one-cast rollout estimate above and nothing else measurable on 12,000
held-out games; with the one-cast demand built, the expectation is net 0, and then the rung and the payer's last
`MinimalPayments` use can be deleted outside NC. The rung costs no measurable CPU here, so the case for deleting it
is convergence (one payment description), not speed.

## 5. NC A/B of the default flip (`MTG_NC_SEARCH=1` both arms)

The default flip also changes NC play: under NC the rollouts now run the line payer behind the NC guard (rule 1 +
native before a hidden event, unchanged; nothing about NC semantics changed). Binary `mtg.d2`, the five decks that are
tractable under NC at play settings (step 1c), 100 games each, fresh seed 8900001; off = `MTG_LINE_PAYER_ROLLOUT=0`.

| deck | off | on - off | faster | slower |
|---|---|---|---|---|
| bruna | 5.0200 | -0.0100 | 1 (gi89 7 -> 6) | 0 |
| elves | 4.2300 | 0 | 0 | 0 |
| five_colour | 5.0000 | 0 | 0 | 0 |
| selesnya_lifegain | 4.5800 | 0 | 0 | 0 |
| stompy_surprise | 4.0700 | 0 | 0 | 0 |
| ALL (500) | 4.5800 | -0.0020 | 1 | 0 |

No slower game, every deck net <= 0. (CPU is not comparable here: to avoid idling the box through the off arm's
five-game NC tail, the on arm ran beside that tail on 24 threads; user s 34,105 off vs 32,947 on.)

## 6. Identity and tests

* `MTG_LINE_PAYER_ROLLOUT=0` on the default-ON binary is byte-identical to `a995b08f1`: corpus 13 decks x 40 (seed
  7310001), `mtg.d2` with the flag off == `mtg.r0` default, every job digest equal.
* Default ON == `a995b08f1` with `MTG_LINE_PAYER_ROLLOUT=1`: corpus and all 12,000 A/B games (`ab2.on`, `ab3.on`
  == `ab.on`).
* The diagnostic / measurement commits change nothing by default: `mtg.d1` (stats split) == `mtg.r0` on the corpus in
  both rollout settings; `mtg.d3` (+ bit 512) == `mtg.d2` on the corpus.
* Scenarios: 797/797 default, 797/797 with `MTG_LINE_PAYER_ROLLOUT=0` (`mtg.d2`).
* Unit target (full `mtg-test`, built from this branch's head, default = rollouts ON): **5414/5414 test cases,
  3,892,993 assertions pass** (includes `test_line_payer.cpp` and the four pinned native-hole blocks).

## 7. Recommendation

1. **Adopt `MTG_LINE_PAYER_ROLLOUT` default ON** (commit `81c96500e`). It meets the bar on 12,000 fresh held-out
   games: 7 faster / 4 slower, every deck net <= 0 (niv -2, cyclone -1), all 4 slower games recover at d8 b0; NC
   A/B 1 faster / 0 slower on 500 games. Cost: **+8.8% user CPU** overall (hinata +800 s, niv +485 s, five_colour
   +341 s of the +2,033 s; ~624 s of it the backtracker's own search, the rest re-applies and entry snapshots in
   48M more live applies). That is a USER trade-off ("I would rather cost CPU than quality"; the USER asked to make
   the call "based on the data and on other costs"), so it is surfaced, not decided: the quality gain is small
   (net -3 of 12,000), the main value is convergence (the rollouts and the search now pay lines the same way).
   GT is the parent's (a play change: smoke + regression GT to accept).
2. **Do not stand the rung down in the rollouts or everywhere yet.** Both stand-downs are net +1 on niv (one
   game, recovers at d8 b0). The mechanism is a one-cast plan whose line hold owes more than its cast (a cantrip the
   enclosing line still owes); the line payer does not run there.
3. **Next step for deleting line-keep and `MinimalPayments` outside NC:** the one-cast DEMAND (section 4), then
   re-run the bit-512 arm; at net 0 delete the rung's non-NC paths.
4. **NC:** the rung runs everywhere under the NC guard (the drop mask is inert there), so it and `MinimalPayments`
   stay for NC until NC has a forward payment that needs no hidden information. Deleting them from NC needs either
   rule 2 (the K-world up-front choice, designed in step 1c, not built; the step-1c guard-lifted arm found nothing for
   it to recover on the tractable decks) or a guard-safe demand: the same one-cast/opener demand above uses only the
   line's known casts and the board, never the library, so it is NC-safe by construction and could replace the rung
   under NC for payments before the first hidden event. NC semantics are unchanged here.

## Files

Scratch `/workspaces/MagicDeckTester/build/scratch/line-payer-rollouts/`: `ab.{off,on}` (main A/B, `mtg.r0`),
`ab2.{on,lk}` (bit 256, `mtg.d2`), `ab3.{on,all}` (bit 512, `mtg.d3`), `ncab.{off,on}` (NC), `rec*.{on,off,lk,all}`
(d8 b0 recoveries), `cs.*` (corpus identity + line-keep stats), `nc.d1.on` (NC line-keep stats), `lkx290/` and
`rep290/` (gi290 traces), `scen_{def,off}.log`, `unit.log`. Manifests `ab.json`, `ncab.json`, `corpus.json`, `rec*.json`.

## Commits (branch `wip/line-payer-rollouts-20261224`)

* `807b78f77` line-keep per-context stats (`MTG_LINE_REDUCER_KEEP_STATS`) + measurement bit 256 (print-only / off by default)
* `81c96500e` **`MTG_LINE_PAYER_ROLLOUT` default ON** (the play change)
* `6c9cefe67` measurement bit 512 (off by default)
* `864136c04`, `dbf8cd482` `MTG_LKX_TRACE` (print-only firing trace)
