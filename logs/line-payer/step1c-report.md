# Line payer step 1c: report (2026-12-24)

Branch `wip/line-payer-20261224`. All arms `MTG_PGO=0`, rollout flag off. "corpus" = 13 decks x 40 (seed 7310001);
"ab3" = held-out 15 decks x 400 (seed 8300001), play settings. Scratch: `build/scratch/line-payer/`.

## A. Payability walks agree with the live applier

`SubsetPayableWithFiltersImpl`, `SeqWalkFixedOrder` and the in-place `SubsetPayableAsExecutedImpl` path now run the
line backtracker when `MTG_LINE_PAYER` is on (`MTG_LINE_PAYER_WALKS`: 2 live (default under the flag), 1 count-only,
0 off). Pass 1 is the native walk with nothing recorded; pass 2 (a recorded walk under a walk LiveScope, restarted
with pins on a realised line) runs only after a *repairable* failure: an earlier paid cast in the walk, no unmodelled
cast (tap-ahead/doubler), unique card numbers. `OrderPrepaysWholeTurnImpl` is the apply's own batch prepay (a summed
bill) and needed no change. No oracle code is used.

| check | result |
|---|---|
| flag off vs lp2 (corpus digests) | identical (c1, c2) |
| WALKS=0 vs lp2 flag-on | identical |
| WALKS=1 (count) vs WALKS=0 | identical; **26,151** walk refusals the backtracker realises (alchemist 9,601, niv 6,450, five_colour 3,580, maze 3,255, sea 1,886, cyclone 917, bruna 447, elves 15) |
| WALKS=2 (live) | 28,122 walk restarts, 16,342 verdict flips to payable (rest fail later for other reasons), 19 stale; `w_would` after the exact pass-2 cut still 26,151 (cut is exact); pass-2 re-walks 998,714 -> 632,379 |
| oracle cross-check 6x20 (`MTG_MANA_ORACLE=2`) | classes identical to step 1b's live arm (APPLY-DROP 15, APPLY-DROP-ORDER 47, PHANTOM 302, ENUM-GAP 10, CONTINUATION-DIFFERS 118, DROP-COVERED 284); game digests w0 == w2: walks admit no unpayable line |
| unit test | `OrderPaysSequentially` on the stranded Remote Farm line: false flag-off, true flag-on; no-Sanctuary board stays false |

Held-out A/B ab3, w0 (`MTG_LINE_PAYER=1 MTG_LINE_PAYER_WALKS=0`) vs w2 (`MTG_LINE_PAYER=1`), binary c2:

| deck | delta | fast | slow |
|---|---|---|---|
| accomplished_alchemist | -0.0025 | 1 | 0 |
| maze_s_end | 0.0000 | 1 | 1 |
| nivmizzetcombo | +0.0075 | 0 | 3 |
| unpredictable_cyclone | +0.0050 | 0 | 1 |
| 11 others | 0 | 0 | 0 |
| ALL (6000) | +0.0007 | 2 | 5 |

CPU (user s): 9,847 -> 10,543 (**+7.0%**; alchemist +19%, jumbo +24%, sea +22%). Slower-game recoveries at d8 b0:
see "A recoveries" below.

A recoveries (`rec_ab3w2`, w2 at d8 b0): **5 / 5 recover** (niv gi17 5->4, gi129 5->4, gi168 6->5; maze gi132 5->4;
cyclone gi350 7->5). Step A meets the bar: every slower game recovers; net +7 over 6,000 games is niv +3, cyclone +1
(seed noise of a search that now admits more lines, all recovered).

## Overhead: the fixed per-apply cost paid on demand

Frames and cast records come from a thread-local pool (`TakeFrame`/`GiveFrame`, `RecList` reusing its records); the
apply's rewind snapshot is copy-assigned into a per-depth warm buffer (`EntryLease`) instead of a fresh `GameState`.
Both are byte-identical by construction; measured:

| check | result |
|---|---|
| c3 flag off vs lp2 (`k2.off`) | digests identical |
| c3 `WALKS=0` vs lp2 flag-on (`k2.live`) | digests AND units identical |
| c3 walks on vs c2 walks on | identical |
| corpus CPU, flag-on over flag-off | lp2 (k2): 617.4 / 569.6 = **+8.4%**; c3: 644.8 / 617.0 = **+4.5%** |

(Corpus CPU noise is about +-7% run to run, so the held-out figure below is the one to read.)

Held-out (ab3, 6,000 games): c3 walks-off flag-on reproduces c2's digests exactly; CPU c2 9,847 -> c3 9,925 user s
(both binaries already pool, so this is noise). The lp2-binary held-out pair (`ab3lp2.{off,on}`) is queued in chain C
to give the before/after on the same games.

## B. Demand across a breakpoint (`MTG_LINE_PAYER_DEMAND`)

When a cast opens unseen information (`CastOpensUnseen`) and the search holds a known rest of the line
(`g_line_seq`), `DemandCheck` walks that rest (CastFromHand actions matched by name to cards in hand NOW, stopping at
the first unmodelled action, `SeqWalkFixedOrderImpl` under a kind-3 `DemandScope`); HookA composes the apply's records
with the walk's; a realised line pins the apply's casts and restarts the apply once (`demand_done`). Nothing revealed
at the breakpoint is read: the rest is what the search already chose, matched against cards already in hand, so it is
NC-safe by construction (and the casts before it are still under the NC fixed prefix).

| corpus (520 games) | d_walks | strands | realised | restarts | digests vs walks-on |
|---|---|---|---|---|---|
| count (`=1`) | 185,400 | 19,534 | 6,641 | 0 | identical |
| live (`=2`) | 186,167 | 19,903 | 6,865 | 6,865 | 3 decks' digests move, no average moves |

Held-out ab3 (`=2` vs walks-on, c3): **0 faster, 0 slower**, one digest-only deck (niv), CPU -0.8% (noise). B is
outcome-neutral at play settings: the apply's walks (A) already admit these lines, and a demand restart only re-pays
the apply's casts so that the known rest stays payable after the breakpoint. Activations in the line: the walk stops
at the first unmodelled action (activations included); not built further (no measured outcome to buy).

## NC soundness of the restart: hidden-information events since the apply's entry

Measured per realised restart (`HiddenKinds(entry, now)`: our library shrank = draw; otherwise changed / searched =
look; opponents' libraries; coin flips; plus `NoteHiddenEvent()` for decisions the board does not show, the 1v1 hook).
Walks resolve no draws (0 by construction). Clairvoyant play (no NC), c3, walks on:

| run | ctx | restarts | past a hidden event | draw | look |
|---|---|---|---|---|---|
| corpus 520 | search | 11,526 | 5,486 (48%) | 5,399 | 87 |
| corpus 520 | real | 7 | 3 | 3 | 0 |
| held-out 6,000 | search | 100,499 | 45,559 (45%) | 41,470 | 4,089 |
| held-out 6,000 | real | 39 | **8** | 5 | 3 |

So clairvoyant REAL play does restart past a reveal: 8 times in 6,000 games (alchemist 3, walls 3, niv 1, stompy 1).
In search the class is large: niv 16,966, cyclone 13,484, five_colour 4,075, alchemist 3,906, hinata 3,327, walls 2,895
(cantrips / draws inside the line). The class is NOT ~0.

The guard (`NcGuardOn()`: `MTG_NC_SEARCH`, human play, or the test seam; `MTG_LINE_PAYER_NC_GUARD=0` lifts it for
measurement) implements rule 1 + "native pays before an event": CastPre marks a cast `after_hidden` when a hidden event
happened since the entry; HookA fixes the line's steps before the first such cast to their recorded native payments
(`R.fixed`), so a restart replays identically up to the event and re-chooses only payments after it ("back to the
event, never past it"). With no event since the entry nothing is fixed (rule 1). Clairvoyant play is untouched
(corpus and held-out digests identical to the unguarded binary). The trigger (any event since entry) is read before
the payment that would use it.

Unit test (`test_line_payer.cpp`, "NC guard ... independent of the hidden order"): two boards identical except for the
library order (Island on top of 20 Plains vs at the bottom), Sol Ring > Righteous Valkyrie paid, a draw, Lightstall
Inquisitor stranded. Under NC both orders give the same pre-event payments (board numbers) and the same trigger
decision (no restart); NC without a draw restarts; clairvoyant with a draw restarts. A first version of the guard fixed
all but the last step when NO event had happened (the cap `min(k, size-1)`); the test caught it before any NC run.

Oracle cross-check with demand live (`oc3.d2`, 6x20): classes identical to walks-on (APPLY-DROP 15, APPLY-DROP-ORDER
47, PHANTOM 302, ENUM-GAP 10, CONTINUATION-DIFFERS 118, DROP-COVERED 284); game digests identical.
