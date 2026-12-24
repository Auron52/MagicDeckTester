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
(both binaries already pool, so this is noise). Before/after on the same 6,000 held-out games (MTG_PGO=0, 32 threads,
one process at a time; lp2 flag-on and c3 walks-off flag-on are digest-identical):

| binary | flag off | flag on (walks off) | overhead |
|---|---|---|---|
| lp2 (before) | 9,570 user s | 10,042 | +4.9% |
| c3 (after) | (= lp2 off) | 9,925 | **+3.7%** |

So pooling removes about a quarter of the fixed per-apply cost (1.2 of 4.9 points). What remains is mostly the
recording itself (SnapCopy of the pre/post boards per cast in restartable frames). Walks on add +6% more (A above).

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

### Rule 2 (the up-front K-world choice) and the 1v1 sampler interface: designed, not built

The class is not ~0, so rule 2 is the next NC step if the NC A/B shows the guard costing games (the `ong0` arm, guard
lifted, bounds what rule 2 can recover). Shape, per the USER rulings:

* **Trigger (computable before any reveal):** at an NC apply's entry, the plan has a paid cast, then an action that
  opens hidden information (`CastOpensUnseen`, a draw, an opponent's window in 1v1), then another paid cast. Read off
  the plan and the entry board only.
* **Choice:** for worlds k = 1..K from the sampler, apply the plan on world k's board with the line payer unguarded
  inside that world, and record the pre-event casts' payments of each realised line. Pin, for the real apply's
  pre-event casts, the payment vector realised in the most worlds (ties: the native payment). The real world is never
  one of the K and nothing seen in the real apply filters or weights them. After the event the ordinary guarded
  restart applies.
* **Budget:** the K world applies are charged as payer work; K shrinks only under a finite budget (`CapsOn()`), never at
  `--budget-ms 0`.
* **Interface the 1v1 branch plugs into (`origin/feature/control-mode` must supply the implementation):**

```cpp
namespace linepay {
struct WorldSampler {
    virtual ~WorldSampler() = default;
    // K for this board under the current budget (0: no sampler -> rule 1 + native before an event).
    virtual int Worlds(const GameState& s) const = 0;
    // World k: a copy of s whose hidden information (our library below anything known, opponents' hands and
    // libraries, an opponent's pending decisions) is redrawn from the information set ALONE. Must not read the
    // real order of any hidden zone; deterministic in (information set, k).
    virtual void Sample(const GameState& s, int k, GameState& out) const = 0;
};
void SetWorldSampler(const WorldSampler* w);
}
```

  On this branch the only hidden zone is our library, and NC search's own resampling (`ReshuffleAvgChoosePlan`'s
  reshuffled worlds) is the natural goldfish sampler. The 1v1 branch must supply: a sampler for the opponent's hidden
  zones and decisions, and a call to `linepay::NoteHiddenEvent()` wherever an opponent decision or response that the
  board does not show is applied (so a restart never crosses it).
* **Library-order independence:** the existing unit test generalises: two boards identical but for the hidden order
  must give identical pinned pre-event payments (the sampler never sees the real order).

### MTG_PAY_ROLLBACK: deleted

Read `docs/design/mana-payment-rollback.md` first. The lever was default OFF. Its dig-reveal site re-paid an earlier
pip after seeing the dug card, and its "dominant swap" test only required that the freed source B cannot make the
needed colour, not that A pays every cost B could. So a later card that needs B's colour turns the swap into a loss,
and the swap is not dominant in every world. The every-world dominance case (A's units pay a superset of B's costs in
this deck) would be the first-class NC case. It is not cheap: it needs a production-dominance predicate over the
backtracker's recorded snapshots, enumeration at the fixed steps, and its own NC A/B. I did not build it. Its value is
bounded by the `ong0` gap below.

Deleted: `PayRollback.h`, `PayLedger.h` (the `MTG_PAY_ROLLBACK_AUDIT` instrument), `GameState::pay_ledger` (-104 bytes,
`Dominance.h` size assert 2088 -> 1984), its 14 untap-effect stamps in `SpellEffects.h`, the combo route signature's
ledger elements (`RouteSig`), the payer snapshots' ledger copies, the mana oracle's forced-on rescue probe (one fewer
engine apply per oracle census), the heurarm slot, the viewer's "would recover it" line, the oracle report's `rescued`
column, `test/mana_tap_order_ab.sh`'s rollback arms, and three unit assertions on `pay_ledger.untap_effect`. The doc
now opens with a status banner pointing to the line payer.

Identity of the deletion (c7 = the deletion + the default flip, corpus 520 games): `MTG_LINE_PAYER=0` == c3 flag off,
digests identical, so the deleted ledger was dead state in play. (A first build, "c6", failed on `main.cpp`'s oracle JSON
field and left the old binary in place, so its "identical" reading proved nothing; c7 is the real check.)

## C. Rung deletions (`MTG_LINE_PAYER_DROP`)

A set bit stands a rung down ONLY where the line payer can repair the payment it protected: inside a live, restartable
apply (or a walk's pass 2) on that board, outside the NC guard. Everywhere else the rung runs as before: rollouts (the
line payer stays off there), walk pass 1, an apply past its restart guard, and NC play, where the casts before a hidden
event cannot be re-chosen, so the forward rungs stay. Bind-time bits (crit, rock) read through `BindDropScope` at the
apply's and the sequential walk's line-keep bind; the others are read per payment (`t_cast_live`, set in CastPre). With
the mask 0 the corpus digests are identical to c3.

Held-out ab5 (15 decks x 400, seed 8500001, play settings, binary c5). Base = `MTG_LINE_PAYER=1
MTG_LINE_PAYER_DEMAND=2` (11,149 user s). One arm per rung:

| bit | rung | decks moved (digest) | faster | slower | net | d8 b0 recoveries | CPU vs base |
|---|---|---|---|---|---|---|---|
| 1 | LINE_KEEP_CRIT | hinata, selesnya, cyclone, walls | 0 | 0 | 0 | - | +1.0% |
| 2 | LINE_KEEP_CRIT_MULTI | selesnya | 0 | 0 | 0 | - | -1.8% |
| 4 | LINE_KEEP_ROCK | none (no rock line in these decks) | 0 | 0 | 0 | - | -2.1% |
| 8 | LINE_KEEP_SEQ_WALK | none | 0 | 0 | 0 | - | -1.8% |
| 16 | LINE_SPARE_TIGHT | elves, maze | 0 | 0 | 0 | - | -2.4% |
| 32 | PREPAY_FLOAT_POOL | maze, niv | 0 | **2 (niv)** | **+2** | **1 of 2** | -2.3% |
| 64 | RAMP_FEED_ROUTE | none | 0 | 0 | 0 | - | -2.0% |
| 128 | the whole line-keep rung | hinata, niv, selesnya, cyclone | 0 | 0 | 0 | - | -1.9% |

(Run-to-run CPU noise is about +-3% here. Every arm reads slightly cheaper than base, which ran first.)

* **Adopt:** crit, crit-multi, rock, seq-walk, spare-tight, ramp-feed and the whole line-keep rung. None slows a game
  on 6,000 held-out games, and the unit evidence agrees. With the line payer on, the four PINNED-DEFECT blocks that
  pin these rungs off (`test_angels_cast_order` spare-tight/rock/crit, `test_mana_oracle` crit, `test_niv_payment_holes`
  crit-multi/filter and ramp-feed/rock/seq-walk) see the hole closed by the backtracker (step 1b "Tests"). Rock and
  ramp-feed do not occur in these 15 decks; only the unit tests cover them.
* **Do NOT adopt PREPAY_FLOAT_POOL.** niv gi104 (`--seed 8500105 --game-index 104`) is slower at play settings and stays
  slower at d8 b0: T5 with the rung down against T4 for base at d8 b0. gi220 recovers (T4). The whole-turn prepay from a
  floating pool finds a joint allocation that the per-cast line backtracker misses. The likely cause is float
  allocation across casts, the area step 0 flagged. It stays a rung until the backtracker covers it (kill-criterion
  count: 1).
* The whole line-keep rung (bit 128) standing down with no slower game is the point of B: line-keep's role (protect
  the known line) is now the line payer's. `MinimalPayments` (the oracle-code use) is still reached by line-keep in
  the rollouts and in NC play, so it cannot be deleted from the tree until the rollouts run the line payer and NC has
  rule 2.

The combined arm (every adopted bit, `MTG_LINE_PAYER_DROP=223`) runs next; see "Combined" below.

### Combined

Every adopted bit together (`MTG_LINE_PAYER_DROP=223`, i.e. the adopted default) against base, same 6,000 games:
**0 faster, 0 slower, net 0**; seven decks' digests move (elves, hinata, maze, niv, selesnya, cyclone, walls); CPU
+1.2% (noise).

## Adoption batch (commit `57d87a322`)

`MTG_LINE_PAYER` is default ON in search and real play. `MTG_LINE_PAYER_ROLLOUT` stays off. `MTG_LINE_PAYER_DEMAND`
defaults to 2 and `MTG_LINE_PAYER_DROP` to `kDropAdopted` (every C bit except PREPAY_FLOAT_POOL). `MTG_PAY_ROLLBACK`
is deleted. The four native-hole unit blocks now pin the line payer off (`linepay::LiveForce(0)`), because the hole
they pin belongs to the native payer and the line payer closes it.

Identity of the batch binary (c8, corpus 520 games):
* default == c5 run with `MTG_LINE_PAYER=1 MTG_LINE_PAYER_DEMAND=2 MTG_LINE_PAYER_DROP=223` (the measured config);
* `MTG_LINE_PAYER=0` == c3 flag off == lp2 flag off (the tree before this work).

GT is NOT accepted here; the batch is a play change and the parent runs smoke and regression.

## NC A/B (`MTG_NC_SEARCH=1` on every arm): RUNNING at handoff

11 decks x 60 games (seed 8400001; burn, jumbo, sea, shades left out because they make no restarts), binary c4 (NC
behaviour identical to the batch: the drop set is inert under NC). Arms: `nc2.off` (flag off), `nc2.onb` (line payer +
demand = the shipping config under NC), `nc2.ong0b` (the same with the NC guard lifted; measurement only, it bounds what
rule 2 can recover). NC play is slow: about 2-3 h per arm. Results, per-deck net, slower games (to be checked at d8 b0
WITH `MTG_NC_SEARCH=1`) and CPU go here; see `step1c-handoff.md`.

## Final adoption checks (parent, 2026-12-24)

Batch head `fa38573ae` (step-1c batch + float/haste fix `MTG_LINE_PAYER_HASTE`, `kDropAdopted` = 255) + unit-test pins
`cfce72b21`. Full unit target 5407/5407 (unit8 + the two pinned blocks).

**NC A/B, resized** (`MTG_NC_SEARCH=1` every arm, binary c4, seed 8400001). The 11-deck flag-off arm finished only
bruna, elves, five_colour, selesnya and stompy (60 each) in 4.7 h: cyclone NC games take ~3.7 h each and niv,
alchemist, walls, maze, hinata finished none. That is NC search at play settings with the line payer OFF (pre-existing).
The A/B was cut to the five finished decks (300 games):

| arm | faster | slower | net (all) |
|---|---|---|---|
| shipping (`onb`: line payer + demand, NC guard on) | 1 (bruna) | 0 | -0.0067 |
| guard lifted (`ong0b`) | 1 (bruna) | 0 | -0.0067 |

`onb` and `ong0b` are digest-identical per deck although the guard-lifted arm restarts past a hidden draw ~83K times:
rule 2 (K-world choice) has nothing to recover on these decks. Not built; the guard stays.

**Clairvoyant, final batch vs flag off, same binary (c10) back to back, ab5 (15 decks x 400, seed 8500001):**
ALL 6 faster / 6 slower, net +1 game-turn of 6,000 (+0.0002); work units +0.14%; **CPU +9.15%** (elves +64.6%,
alchemist +22.5%, sea +18.0%, others +3..+15%). Per deck: selesnya -2, five_colour -1, niv +1 (2/3), maze +1 (1/2),
cyclone +2 (0/1, gi224 5->7), the rest 0. `fin.off` is digest-identical to `ab5off.off`.
**All 6 slower games recover at `--depth 8 --budget-ms 0`** (niv gi94 3, gi194 4, gi220 4; maze gi194 5, gi303 5;
cyclone gi224 5 -- each equal to the off arm's turn).
