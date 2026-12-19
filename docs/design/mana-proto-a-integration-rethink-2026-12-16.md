# Mana prototype A: narrower integration option

**Status 2026-12-17: fixed-cadence stream rejected; test a genuinely candidate-level boundary; keep adoption on HOLD.** The
working go/rethink decision is around December 29, with January 6 the
outside limit. December 19 is an early readout and December 22 is the first
decisive quality and cost gate. The user wants evidence that remaining work
is converging within two to three weeks, including repair churn, not only a
plausible path to eventually integrate the solver.

## Why a narrower boundary is warranted

The current alpha-1.26/Bloom candidate's [fresh held-out block](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-alpha-bloom-1541000-complete/report.md)
has 7 better / 61 tied / 1 worse decks, with Hydras +1, and A uses 8.36%
more thread CPU. Published Goblins remains +1. Every fresh A-later game
recovers at exact depth 8/unlimited, so the residual deck deficits are
finite-budget scheduling failures. The selected coverage gap counts have
not fallen on the current-source cohort. EDF recovery, Jumbo and
Dragonstorm have source-level closures, but the last two deck deficits and
the CPU premium have not closed.

The paired fresh block's 5.76 million ms of extra A thread CPU is spread
across decks. EDF, Cyclone, Gods, Snow, Accomplished Alchemist and Blood
Sun contribute 2.89 million ms (50% of the total excess); no single-deck
special case can establish a block-wide cost path. The same block has only
0.12% more deterministic search units, so the +8.36% CPU ratio is primarily
a per-unit cost question rather than simply more charged search.

The [historical convergence ledger](../../logs/mana-proto-a/convergence-ledger-1017.md)
shows payment-mechanic ports were comparatively contained (two of 19 broke
games), while the certificate/continuation boundary needed ten shared
reworks. A [fixed 10% depth-one wave reserve](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-reserve-all69-1541000-complete/report.md)
repaired the one Hydras witness but moved the loss to another Hydras seed
and made seven decks net worse, including Blood Sun +43 and Cyclone +16.
It also produced one A-only forecast divergence. The selected 248 changed
win-turn games had missed 1,406 changed rows in the full same-seed screen.
This is a measured example of shared scheduling churn, not a successful
quality closure.

The [Goblins witness](mana-proto-a-adoption-review.md) has a separate cost mechanism: 7,290 of 7,443
same-key repeat continuation derivations read a budget predicate, charge
the decision and cannot be cached under the present contract. Free reuse
restores its T3 win but makes play depend on cache residency; charging a
stored first-run cost keeps the T4 deficit and overcharges warm hits
elsewhere. A narrower boundary should separate reusable plan construction
from charged search rather than add another cache-price exception.

A [bounded reservation](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-focused-rejected/report.md)
based on known breakpoint slots passed ten selected Release controls, but
Blood Sun 1541895 still changed T4→T5. The reserve-off
same-binary control returns the published T4 and digest. Its bounded cuts
occurred with zero budget remaining. A [positive-remaining
guard](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-all69-1541000-complete/report.md)
then passes the full same-seed screen: 7 decks better, 62 tied, none worse,
with Hydras 1541284 the only changed win turn/digest and no A-only
forecast divergence. This is a source-level quality closure on known
seeds. Its 454 changed search-unit rows make a fresh paired block and
same-source CPU measurement necessary before the design earns a positive
decision. The [new paired 1542000 block](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-fresh1542000-complete/report.md)
is **6 better / 62 tied / 1 worse**: Hydras stays neutral, but Storage
Lands moves two T6 wins to T7 and becomes net +2. A uses **10.44%** more
thread CPU for **0.07%** more search units. [All nine A-later games recover
or improve](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-fresh1542000-recover-complete/report.md)
at exact depth 8/unlimited. The new loss meets this review's trigger;
a [same-binary reserve-off control](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-storage-ablation-complete/report.md)
restores both Storage Lands T6 wins with exact original digests and units.
The reserve itself caused the new loss, so another shared scheduling
exception should not be treated as the default next step.

## Proposed narrower boundary

Keep the new resource solver as a complete payment proof and execution
component, but move its integration point away from a separate, deferred
search schedule. The first comparison prototype should give the original
search its existing base action order and budget accounting, then admit
distinct A payment outcomes through an explicit, priced candidate stream
at that same search node. The stream must retain every payment rank at
unlimited budget and must not use a greedy choice inside the searched
window. A candidate is charged for the work it actually causes, whether
it came from the original or A path. This is a design hypothesis, not a
claim that it will preserve current A gains or lower CPU.

Before implementation, inventory the A-only earlier wins and the
[selected coverage gaps](mana-proto-a-coverage-inventory-2026-12-16.md):
mark which lines are genuinely unavailable to the original at depth
8/unlimited, and which are finite-budget ordering effects. The funded
Cyclone T6 continuation and EDF depth-8 gains are concrete useful-line
controls. This prevents a payment-only shortcut from silently discarding
capability the prototype has already demonstrated.
The new fresh block's 34 earlier games are concentrated in Elves 18,
Alchemist 6, EDF 5, Bruna 2, and Beasts, Blood Sun and Niv-Mizzet Combo
one each. Their raw win turns establish play gains, but do not by
themselves identify whether a payment line or search order caused them.
The first narrower comparison must retain these gains before claiming
that it preserves the prototype's useful capability.

**December 17 inventory:** the [original-arm exact d8/b0 replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-original-unlimited-fresh1542000-complete/report.md)
completed all 34 fresh A-earlier games. Original search still misses A's play
win turn in **28** (all 18 Elves, four Alchemist, three EDF, and one each in
Bruna, Beasts and Niv); it reaches the same turn in six. This is a stronger
preservation control than the play rows alone. It does not yet attribute each
miss to a distinct payment; rank-addressed breakpoint composites can also
change with the expanded menu. The first private, default-off same-node
priced-stream experiment interleaves old-admitted and A-added candidates
within existing win/provider-priority tiers while charging every candidate
through the normal search loop. It must pass the focused controls below
before a broad quality/cost run.

**First bounded comparison, December 17:** the [verified same-binary
comparison](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-priced-stream-first-complete/report.md)
rejects this ordering-only stream. It retains both Storage T6 controls and
all 34 flag-off gain-sweep win turns, but Hydras remains T7, published Goblins
remains T4, and the reserve-off baseline loses Blood Sun 1542373's fresh T6
gain. A same-PGO-binary ablation proves that the 10% reserve restores that
Blood Sun T6 (75,426→124,447 units), while the earlier Storage ablation proves
it takes away both T6 wins there. The stream changes no win turns across the
34 gain seeds, one same-turn Bruna digest and 15 unit rows, without repairing
the hard controls. This is an early falsification of **base-plan reordering as
the integration fix**, not of a priced breakpoint candidate stream. Do not
spend a broad block on this variant. The next prototype must give breakpoint
wave candidates explicit same-node prices while retaining old base-plan
access, and address the Goblins continuation-derivation charge separately.

The [isolated reserve/wave trace](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-wave-witness-trace-complete/report.md)
locates the scheduling conflict: Hydras cuts its T6 depth-1 base queue at
75/78 with 1,132 units left, then directly finds the T6 wave win 386 units
later. Storage cuts a T2 queue at 83/85 with only 158 units left and later
wins T7. Blood Sun cuts a T1 queue at 31/32 with 882 left and later wins T6;
there is no T6 direct-wave-win trace for it. Each witness has one reserve cut
on its independently replayed game. The next implementation must therefore
handle an early-turn allocation as well as the final-turn Hydras wave; a
single turn gate or reserve percentage cannot express the needed choice.

An [existing-lever depth-2 probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-depth2-probe-complete/report.md)
tests earlier admission without another source edit. With reserve off and the
same PGO binary, `MTG_BP_DEPTH=2` restores published Goblins 1526322 from A
T4 to the original T3 digest in 1,800 units, and keeps both Storage T6 wins.
It leaves Hydras and Blood Sun T7. All 34 fresh A-earlier seeds keep their
depth-1 win turns/digests, but their pooled units rise **13.0%** and CPU
**4.4%** on this small selected sample. This is evidence that nested admission
can repair one real deficit, and that a global depth increase spends broadly
without closing the reserve conflict. The next design should admit the
specific candidate as the node discovers it, with an explicit price, rather
than globally increasing wave-0 fan-out.

### First bounded wave scheduling comparison

The [default-off, two-tranche wave probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-wave-tail-probe-complete/report.md)
tests the boundary with the existing base order and search price. Moving the
deferred wave walk just before the last three base plans restores Hydras
1541284 T6 while keeping both Storage T6 digests and all 34 fresh A-earlier
win turns/digests. The selected gain set costs 0.77% more search units.
Flag off exactly matches the prior seven focused rows. This is useful
convergence evidence for the boundary: one lost line recovers without
moving the two previously fragile wins.

The fixed split is insufficient. Blood Sun remains T7 and Goblins remains
T4. Adding reserve 10 moves both Storage wins to T7; adding depth two
recovers Goblins T3 but returns Hydras to T7. The three levers together
still lose both Storage wins and Hydras. These interactions rule out the
coarse split as a complete repair. A candidate-level admission rule must
use the actual price and discovery of each breakpoint slot. Do not screen
the full 69-deck cohort for this failed combination; first pass the
focused controls below. The next Dec 22 gate should report how many of
the remaining focused losses that rule closes, whether it retains the 34
gains, and its CPU cost. Repeated migration of the losses by that date is
evidence to rethink the integration boundary.

### Persistent candidate-wave comparison

The [verified first persistent-walker probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-candidate-stream-probe-complete/report.md)
admits each scanned base's breakpoint slots to one walker and prices its
rank handouts between base candidates. The refactor and flag-off controls
match seven prior win/digest/unit rows exactly. Cadence 3 with a burst of
16 restores Hydras T6 at 67,041 rather than 77,389 units, keeps both
Storage T6 digests, and retains all 34 fresh A-earlier turns/digests at
depth one. Adding depth two restores published Goblins T3 while retaining
Hydras T6 and both Storage wins; its selected 34-gain units rise 13.08%
and their short-sample thread CPU 5.58%. This closes two different
focused losses without migrating either to Storage when reserve is off.

Blood Sun remains T7 in that combination. A cap on early wave work lets
reserve 10 restore its T6 at depth one, but reserve still turns both
Storage seeds T7, and depth two loses Blood Sun even with reserve.
Restricting reserve to turn one leaves one Storage seed T7 and still
does not rescue depth-two Blood Sun. Its T1 trace shows the reserve-only
cut at 31/32 with 882 units left; the subsequently scored T1 waves all
have tail 9. The T6 improvement therefore needs a search-order/budget
explanation beyond a directly winning T1 wave. Do not broaden this
combination yet. The next comparison should isolate Blood Sun's T1
decision and replace the broad depth-two admission with a priced,
candidate-specific mechanism before the December 22 gate. The selected
cost is already material; the 69-deck CPU case is still missing.

### Candidate-level hypothesis and remaining work

`FSLineWin` historically completed its base-plan loop before constructing
`BpWaveWalker` and scoring deferred continuation ranks. An order-only change
to `pre` cannot alter that boundary. The persistent-walker probe now admits
scanned bases and prices wave ranks between base candidates; its fixed
cadence and burst still do not produce a unified original/A payment queue.
The next rule should compare candidate-specific work and priority at the
node, preserve the base subsequence and every wave rank at unlimited budget,
and keep the node's nested/compound slots and no-win/truncation bookkeeping
attached to the candidate actually run. It must not rely on an unmeasured
global depth increase or a reserve that moves the loss to Storage.

Gate the incremental stream default-off and check its flag-off digest first.
The first flag-on test is the three isolated reserve witnesses, published
Goblins, funded Cyclone and EDF depth-8 gain controls, then the 34 earlier
gains. Only if that set passes should it get the paired 69-deck cost and
quality block. A wave schedule by itself may still leave Goblins's charged
continuation-cache problem; report that separately rather than treating a
different deck regression as its repair.

Use the existing 69-deck same-seed and fresh paired harness, all known
changed-win-turn witnesses, and exact depth-8 recovery as the acceptance
tests for the narrower prototype. Compare same-cohort thread CPU and
deterministic units; report the extra CPU per useful earlier line rather
than raw coverage count alone.

The first bounded comparison should use one search node budget and its
existing base-action order, then price A payment variants at that node.
It should have these controls before another broad run:

| Control | Required observation |
|---|---|
| Storage Lands 1542271 and 1542473 | Keep both T6 wins; the reserve-off A rows and original rows are identical |
| Hydras 1541284 | Keep the T6 closure without moving another deck loss |
| Goblins 1526322 | Preserve original T3 while testing whether charged continuation work can be reused safely |
| Funded Cyclone T6 and EDF depth-8 gain seeds | Keep the distinct A payment lines at unlimited budget and at their verified play settings |
| All known changed-win-turn witnesses | No A-only forecast divergence; every A-later game recovers at exact depth 8/unlimited |

If the priced stream cannot keep those useful lines while restoring the
two Storage wins, the boundary hypothesis is falsified early. A focused
success still needs the full paired 69-deck checks and a measured CPU
case before a positive decision.

| Check | Continue current integration only if | Start narrower prototype if |
|---|---|---|
| By December 19 | The nine exact recoveries are complete; inventory A-only earlier lines and selected useful coverage that the narrower boundary must preserve; name the first priced-candidate comparison | The fresh block has already moved the loss to Storage Lands, so start the narrower design review now |
| By December 22 | Compare a bounded narrower prototype against the known gains and losses, or demonstrate a different gain-preserving quality and CPU repair on the current boundary | Quality and CPU remain flat or another shared search edit reopens lines: continue with the narrower prototype |
| Around December 29 | Per-deck bar and CPU case support a go/rethink decision | The current boundary still needs open-ended exception repair |

No default, profile, ground truth, clean-deck ledger or shared branch
changes follow from this review. A positive prototype decision is distinct
from adoption, which still requires every deck net no worse on a large
held-out sample and every A-later game recoverable at depth 8/unlimited.

## December 17 convergence checkpoint and time limit

The [slot-bounded follow-up](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/report.md)
passed the selected Hydras, Goblins, Blood Sun and Storage controls with
global depth two. The published 69-deck screen then found 24 newly delayed
or lost A games and nine worse decks. Depth one eliminated 23 of those
24 new losses but left Treefolk 1541796 T6 instead of T5. A cadence-off
ablation restored its exact T5. This was the first sign that the apparent
focused closure moved a loss to another seed.

The complete [fresh, same-source paired block](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/heldout_depth1/result.json)
now rejects the depth-one fixed cadence as well: **6 better / 60 tied / 3
worse decks** versus original over 69,000 paired seeds. Hydras, Mazes End
and Unpredictable Cyclone are each one turn worse in aggregate. Relative
to archived A, depth one restores two Storage Lands T6 wins but newly
delays Hydras 1542488, Mazes End 1542066 and Cyclone 1542744. One Mazes
End game also produces an A-only forecast divergence. The old-arm win
turns and digests match the archived old arm on every seed. The paired
CPU premium is **+10.50%** for only **+0.093%** charged search units; the
earlier same-source A block had a +10.44% CPU premium. Cost has not begun
to converge.

At exact depth 8/unlimited, the candidate retains all 34 fresh A-earlier
play win turns and beats original exact search on 28 of those pairs. The
three new fresh delayed games also recover: Hydras returns its original
T6 digest, Mazes End finds T5, and Cyclone returns its archived T4 digest.
These are useful coverage controls, but exact recovery does not repair
finite-budget churn or the Mazes End forecast divergence.

A private [observed second-slot probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/observed_nested_focused/result.json)
admits a nested rank only after a rank-zero wave actually reaches it.
It fires on two of nine focused cases, but every observed-arm win turn
and digest equals cadence off. Hydras remains T7 and Goblins remains T4.
This root observation point fails the focused gate, so it should receive
no broad screen. A separate [node-hosted child probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/hosted_nested_focused/result.json)
also fires in two cases but has the same nine win turns and digests as
cadence off; Hydras and Goblins remain open. The winning Hydras and
Goblins controls both use
breakpoint `0@1` on base plans tagged `mana_added=0`; filtering only
A-added bases would miss them. An [ordinary-base probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/base_observed_focused/result.json)
has no effect in any of nine cases because the chosen `g_bp_seen_last`
channel only counts choice-carrying plans. Ordinary bases keep a local
`bp_seen_shadow`; the next comparison must expose that existing count
before deciding whether the base can supply a candidate-level signal.
The [shadow-count comparison](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/shadow_observed_focused/result.json)
does expose it, but changes units only in Cyclone and leaves all nine
win turns and digests at cadence off. Hydras stays T7. The Goblins
winning `0@1` is in phase 5, outside this `FSLineWin` root experiment.
The next source change needs to follow the actual candidate's phase and
rank of discovery rather than assume that any one root-side occurrence
creates both wins.
The [turn-6 Hydras trace](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/hydras_rank_trace/result.json)
shows the cadence arm directly winning from a deferred `0@1` apply,
while cadence off never scores that wave in its turn-6 search. Their
22 committed plan records from turns 1–5 match. Goblins' `0@1` remains
a separate phase-5 case. The next prototype needs to account for both
phase placement and the actual slot creation order across search passes.
The [slot-type trace](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/hydras_slot_type/result.json)
identifies the Hydras winner as a **compound** slot, `at=1 pre=[7,]`:
searched choice 7 at occurrence 0, then rank 0 at occurrence 1. Both
arms create the same 18 ordinary nested-slot records; only cadence
hands out this compound candidate. This explains why promoting ordinary
second-site slots failed. A [priced compound-seed comparison](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/compound_early_focused/result.json)
now admits rank zero of a compound slot created by an actually scored
predecessor, with a normal search price and the base candidate subsequence
preserved. It recovers Hydras T6 at the original digest in 65,561 units;
cadence took 67,040 and cadence off took 77,389. Storage, Blood Sun,
Treefolk, Cyclone, EDF and Elves keep their selected control wins. The
[34 fresh A-earlier games](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/compound_early_gains34/result.json)
retain all 34 win turns and digests. Goblins T3 remains open because its
candidate is in phase 5. This was a focused improvement only.
The published screen has since found Mazes End 1541424 T5→T6. A
[same-PGO-binary, flag-only replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/maze_replay/result.json)
confirms that `MTG_MANA_COMPOUND_EARLY` causes the loss: off T5 in
62,531 units, on T6 in 62,501. The [FD trace](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/maze_trace/result.json)
shows a different turn-5 line within the finite budget. This current
compound rule fails the no-new-loss gate. The completed
[69-deck screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/published_compound/result.json)
has 8 better, 60 tied and 1 worse deck versus the published original.
Only three game outcomes differ from prior A: Blood Sun and Hydras each
gain a turn, while Mazes End loses one. There is no new A-only forecast
divergence. The A-only CPU total is +11.38% versus the separately run
published original arm, a screening signal rather than a same-source
paired estimate. A fresh paired CPU gate on this rejected source version
is not warranted.

A comparison-only sidecar now keeps early compound work outside the
finite search allowance, saves its candidate until the original deferred
walk has finished, and gives each pass its own walker. The first two
sidecar variants still moved Mazes End from T5 to T6. A turn-5
[walker trace](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/compound_now_maze_fsw/result.json)
showed the on arm never handed out the rank-10 Manor Gate continuation
that wins in the off arm; the early pass had advanced the shared walker.
The [isolated-walker focused replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/isolated_walker_focused/result.json)
restores Mazes End T5 while retaining Hydras T6. Eight other controls
keep their win turns, and the [34 fresh A-earlier games](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/isolated_walker_gains34/meta.json)
all retain their exact win turn. This clears a focused gate, not the
per-deck or CPU gate. The complete [same-source PGO published screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/published_isolated_walker_sidecar/result.json)
then found **7 better, 61 tied and 1 worse** deck versus published original.
Only two game outcomes differ from prior A: Hydras 1541284 gains T7→T6,
while Blood Sun 1541874 loses T6→T7, becoming the one worse deck. Mazes
End 1541424 keeps T5. No new A-only forecast divergence appears. This
isolated variant fails the no-new-loss population gate, so its A-only CPU
total is not a paired cost verdict and a long off/held-out comparison is
not warranted. The focused controls had missed the Blood Sun seed.

| Convergence measure | December 17 measured state | Next required movement |
|---|---|---|
| Useful A lines retained | 34/34 fresh A-earlier play turns retained at exact depth; 28/34 beat original exact search | Preserve these gains in the next candidate |
| Repair churn | Global depth two: nine worse published decks; fixed depth one: three worse fresh heldout decks; shared-walker compound rule: Mazes End worse; isolated-walker rule: Blood Sun worse; read-only sidecar: **none worse on the published cohort** (both displaced wins traced to one mechanism, probe writes into base search state), but Bruna +1 on fresh 1543000; A-added allowance (December 17 evening): **0 worse decks on both cohorts**, later games 4→2 published and 5→2 fresh, one loss moved (AA 1543088, base-budget leak) | No worse deck or new A-only forecast divergence on a fresh paired block |
| Known deficits | Read-only sidecar (`fe300fd68`) passes the published screen: Hydras 1541284 T6, Mazes End 1541424 T5 and Blood Sun 1541874 T6 together, 0 worse decks, 0 later games; published Goblins T3 remains open (phase-5 candidate) | Hold this on a fresh paired held-out block; close Goblins without reopening another line |
| Cost | Same source, same binary, published cohort: read-only sidecar adds +0.079% units and no measurable CPU; the A premium over original is +8.30% CPU for +0.199% units (unchanged from +8.36% earlier) | The sidecar is cost-neutral. Play-identical local cuts move the A instruction premium only +9.04% → +8.24%; the rest needs integer keys for A (a rewrite) |
| Code churn | Passing read-only sidecar slimmed to **+120/−3** solver lines on frozen prior A `adeeac97f` (experimental branch +504/−255), one default-off switch, focused-identical | Done: slim build byte-identical to the passing candidate on all 69,000 published games |

The **fixed global schedule, shared-walker compound rule, and isolated-walker
sidecar are rejected**. Each compound rule passed its focused gate but moved
a published win to a different deck. There is still no credible falling CPU
signal. This is evidence against claiming repair-churn convergence from
selected controls alone. By December 22, require a measured reduction in
open useful deficits and displaced wins, with a plausible CPU path;
otherwise make the rethink decision then. If a positive path has only a small measured residual,
December 29 is the final go/rethink point and January 6 the outside limit.
The user asked for a decision within two to three weeks at most, preferably
sooner. Continuing requires
convergence in quality, cost and repair churn together, not merely exact
reachability.

### Boundary constraints after the depth-two and compound rejections

`MTG_BP_DEPTH=2` currently makes `AppendBreakpointVariants` fan out a
second rank-zero breakpoint for every wave-zero-eligible base before the
base is applied. The Soldiers ablation and four other new-loss replays
show this global fan-out moves finite-budget decisions. The Goblins T3
witness shows one such earlier nested candidate can be valuable. The
compound experiment proves that a scored host can expose a useful
second breakpoint, but promoting it inside the shared finite budget can
displace an unrelated correct line. The next boundary must preserve the
original candidate sequence and effective budget for those lines while
funding the observed compound candidate. Keep unlimited-depth search at
its existing depth-one behavior; the exact-depth A gains already work
there. Measure any extra CPU rather than assuming this separation is free.

The focused plan-origin probe sharpens that rule: both Hydras 1541284's
useful T6 and global depth-two Goblins 1526322's recovered T3 commit rank
`0@1` on base plans tagged `mana_added=0`. A filter that advances only
`mana_solver_added` bases would miss both controls. The tag says how the
base entered the menu, not whether its continuation later uses A's payment
proof. Admission has to follow the second breakpoint a base actually reaches,
without globally multiplying every eligible base before it is tried.

The observed-root and node-hosted admission experiments are rejected by
their focused controls: each changes search units in two cases without
restoring Hydras or Goblins. The full depth-one stream quality and CPU gates
also reject fixed cadence. The priced compound admission rule now clears
the focused Hydras, Treefolk, Cyclone, Storage, Blood Sun, EDF and Elves
controls and retains all 34 fresh A gains, but Mazes End 1541424 is a
newly displaced win under the same PGO binary. The complete screen shows
one worse deck and only three changed outcomes versus prior A. Seek a
different candidate-level boundary that preserves the original
finite-budget sequence. Do not
add a deck-specific or turn-specific exception to make the focused set
green. The fresh paired gate belongs to a candidate that first passes
the published no-new-loss check.

The later isolated-walker sidecar restores that Mazes End win, but its
published screen displaces Blood Sun 1541874 instead. Its focused replay
did not include that seed. Add the witness to the next focused gate and
trace the finite-budget decision before another population screen. A
candidate that merely trades these two losses has not reduced repair
churn; the December 22 rethink threshold still applies.

### December 17 (Claude): Blood Sun 1541874 diagnosis and the read-only sidecar probe

**Diagnosis.** A [same-PGO-binary replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/bloodsun1541874_trace/result.json)
under the exact published flags reproduces both arms. The off arm equals prior A byte for byte
(T6, digest `50f8c718dd4045e0`, 262,458 units), and the sidecar arm equals the published loss
(T7, `ba60031a9a000fe2`). The two games are identical through turn 5. On turn 6, the off arm commits a
four-phase line whose first phase is itself a **compound** candidate, `bp_choice=0@1 pre=[8]`, which
the ordinary deferred walk hands out. The sidecar arm's root search never finds it and settles for T7
([diff](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/bloodsun1541874_trace/t6-fd-diff.txt)).

The mechanism is a shared-state leak that the walker isolation did not cover. The early "now-only"
pass applied the compound candidate, then ran the wave loop's post-apply dedup,
`LandTwinDup(bp_seen_states, bp_twins, ...)`. That call **inserts** the state into the base loop's
dedup set and opens a land-twin window. The pass then closed that window as `Close(true, max_turns+1)`,
which records a clean evaluation with no win, although it had run only an immediate-lethal check.
Refunding the units does not undo either write. When the ordinary deferred walk later reached the same
candidate, it skipped the candidate as an already-scored duplicate. Hydras gains because its compound
winner is lethal at once. Blood Sun loses because its winner needs a tail search. The Mazes End loss
had the same root cause through another shared object, the walker.

**Structural rule.** The sidecar probe must be **read-only toward every piece of base-loop search state**.
It reads `bp_seen_states` to skip states the base already scored, records its own probed states in a
private `early_seen` set, opens and closes no land-twin window, and does not fill the prefix-snapshot
cache (a cache entry would make the base's later apply cheaper and so move its finite-budget path). No
deck, seed, turn or new flag is involved. Branch `wip/mana-proto-a-pure-sidecar-20261217` commit `fe300fd68`
(`HEAD:src` `297994f3ac5c`), +10/−4 lines on top of `ccf8b83d6`.
The [focused gate](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/pure_sidecar_focused/result.json)
ran on one Release binary: the ten earlier controls, Blood Sun 1541874, and the 34 fresh A-earlier games.
In the sidecar arm, Blood Sun 1541874 returns to T6 at the original digest, Hydras keeps T6 and Mazes
End keeps T5. Every other control is unchanged, and 34/34 A-earlier games keep their win turn and
digest. The off arm reproduces prior A on all 45 games. Focused units are +0.15% (1,114,432 vs 1,112,811).
Goblins 1526322 remains T4 (its candidate is in phase 5, outside this probe), so that deficit stays open.

Remaining known couplings, not yet shown to matter: the probe's units are refunded to the search budget
but still count in the per-decision and per-game work meters (`decisionwork`, `gamework`), which drive
only the overrun and abandonment safety ceilings. The probe also writes a genuine lethal into the line
cache. That entry is a true win at this node, so it cannot mislead.

**Published screen: PASS.** The first launch was interrupted with its PGO build (Codex stopped that session).
The rerun used the **Release** binary of `297994f3ac5c` (sha256 `4f3002ac6e5e`, the focused gate's binary; Release
plays byte-identical games, and this screen judges outcomes only). It ran 69 decks × 1,000 seeds on 32 workers,
2026-12-17 10:15–11:12 UTC. The [archived result](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/published_pure_sidecar_sidecar/result.json)
(independently re-verified from the raw rows by `verify-pure-sidecar-published.py`) is **7 better, 62 tied,
0 worse** decks versus published original. Exactly **one** game outcome differs from prior A: Hydras 1541284
T7→T6, at the original's digest `912008e578e5db59`. No game is later than prior A (0 of 69,000), and there is
no A-only forecast divergence. Mazes End 1541424 keeps T5 and Blood Sun 1541874 keeps T6. This is the first
compound candidate to pass the published no-new-loss gate. 4,493 rows change only their unit count, and
A-only units are 1,594,806,776 (prior isolated walker 1,594,607,760). That is not a paired cost.

**Slimmed source.** Branch `wip/mana-proto-a-sidecar-slim-20261217`, commit `be7f67573` (`HEAD:src`
`5d68a43dfaac`), rebuilds the passing sidecar directly on frozen prior-A source `adeeac97f`. It drops every
rejected lever (wave tail, cadence, persistent walker, burst/early-pct flags, depth-turn scope, observed
nested admission, the moved deferred-wave block), after checking in the code that each was inert at its
passing value. Two values that are not inert are hard-coded: 16 handouts and a 1%-of-budget allowance per probe
pass, and the reserve bounds (at most one unscanned base, at most four known slots). The reserve bounds are
active only with `MTG_BP_WAVE_RESERVE_PCT` > 0. One default-off switch remains, `MTG_MANA_COMPOUND_SIDECAR`.
The retained change is **+120/−3** solver lines against `adeeac97f`; the experimental branch was +504/−255.
The [slim focused gate](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/slim_focused/result.json)
matches the `fe300fd68` focused result on 45/45 games in both arms in win turn, digest **and** units.

**Same-binary cost on the published cohort.** Three arms of `297994f3ac5c` on the same Release binary
(archived and independently verified: [sidecar](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/published_pure_sidecar_sidecar/result.json),
[off](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/published_pure_sidecar_off/result.json),
[original](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/published_pure_sidecar_original/result.json)).
The **off** arm reproduces every published prior-A outcome (0 of 69,000 changed; 302 rows differ in units only,
from the slot-bounded reserve) and keeps prior A's Hydras +1. The **original** arm reproduces the published
original byte for byte, units included.

| Arm (Release, 32 workers) | Units | Thread CPU ms | vs original |
|---|---:|---:|---|
| original | 1,591,633,618 | 96,002,948 | — |
| A, sidecar off | 1,593,547,003 | 105,035,057 | units +0.120%, CPU +9.41% (**contended**) |
| A + read-only sidecar | 1,594,806,776 | 103,971,479 | units **+0.199%**, CPU **+8.30%** |

The off arm overlapped a two-core small-lane build and focused replay (11:20–11:45 UTC), so its CPU is
inflated. The sidecar and original arms ran uncontended, so their +8.30% is the clean A premium on this source.
The sidecar's own increment is **+0.079% units** with no measurable CPU. The A premium is unchanged from
earlier measurements (+8.36% published, +10.44% fresh, both PGO): **no falling CPU signal yet**. The excess is
spread across decks; the top eight (Blood Sun, Snow, Cyclone, EDF, Gods, Alchemist, Melira Pod, Five Colour)
carry 61% of it, while units move by only 0.2%. This is a per-node cost of A's augment generation, not
search width, and it is a separate track from the sidecar.

Exact-depth recovery needs no new run. The sidecar requires `budget != nullptr && !budget->Unlimited()`, so play at
`--budget-ms 0` is unchanged from prior A. No sidecar game is later than prior A, so every A-later game is one
whose d8 b0 recovery was already shown.

**Slim build on the published cohort: byte-identical.** The slim Release binary (`5d68a43dfaac`, sha256
`ec6c052eee6f`) ran the sidecar arm 2026-12-17 13:04–14:00 UTC on 32 workers. All 13,800 per-job `.wins` and `.units`
files are byte-identical to the `fe300fd68` sidecar arm (win turn, digest and units for every one of 69,000 games), and the
forecast-divergence lines match. Thread CPU is 104,096,897 ms against 103,971,479 (+0.12%, noise). The slimmed source
therefore *is* the passing candidate ([archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/published_slim_sidecar_sidecar/result.json),
checked by `verify-slim-sidecar-published.py`).

**Where A's CPU premium goes.** A [function-level profile](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/cpu_premium_profile/report.md)
of the slim source (Profile binary; seven top-excess decks plus Blood Sun; every job reproduced its published digests in both arms)
shows instructions **+9.0%** for units +0.18%: real extra work, not contention or memo misses. Shares of the excess:
`ResourceAugmentWalkExtra` rebuilding a board context and per-candidate summaries on **every** plan enumeration **~33%** (its cache
holds one entry and its key changes every enumeration; ~245M rebuilds over the published run, about five per enumeration-memo miss);
A's per-subset asks **~17%** (much of it string-keyed memo work); the original mana-check chain running on the extra subsets A exposes
~12%; paying the extra lines A finds ~10%; the rest spread. Gods, Melira Pod, Landfall and Prevent Damage pay 8–16% with almost no asks,
which is pure WalkExtra overhead. The first two look cuttable **without changing play** (cache the board summary by board part, memoise
per (board part, candidates), collision-free compact ask keys), a plausible path from ~8.3% toward ~4–5%. That is the first concrete
falling-cost path, but the [measured cut](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/cpu_cut/handoff.md)
recovers much less than that estimate. Branch `wip/mana-proto-a-cpu-cut-20261217` (`c5c499e24`, +235/−100 in `ResourceSolver.cpp` and
`Play.cpp`) adds a faster exact hash for A's string-keyed maps (whole-key compare on hit, so no collision can change an answer), reaches the
augment part through a pointer on the board-part cache entry, avoids fragment copies, reuses the fingerprint buffer, batches key writes, and reads
ask clocks only under stats. On 15 top-excess jobs it is byte-identical in both arms (30/30 `.wins`+`.units` each) and moves the A-over-original
**instruction** premium from **+9.04% to +8.24%**, about a tenth of it. The large term cannot be memoised exactly: each candidate's WalkExtra
fragment reads hand and graveyard state that the board key does not cover, so any key cheaper than the fragments is not exact. The remainder sits
in building and hashing A's string keys (`string::append`, `BoardFingerprint`, `StepKey`, `MakeStep`) and in the original chain and payment work
on A's extra subsets. Closing most of the premium therefore needs a representation change (integer keys for A's board and step summaries),
not a cache, and that is a larger rewrite than a local fix. On the full published cohort the cut build is [byte-identical](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/cpu_cut/published_paired/summary.txt)
(27,600/27,600 files, both arms in one pooled batch), and its same-batch A premium there is **+6.20% CPU** for +0.199% units. The
uncut build has no same-batch figure on this cohort, so the like-for-like effect of the cut is the instruction count above. A separate finding: `MTG_AUGMENT_NO_PLAN_PRICE` refunds 95M plan-less
A-added positions, so "units +0.2%" understates A's extra search width.


**Fresh held-out block 1543000 (slim binary, original and A pooled, 2026-12-17 14:01–16:00 UTC, 32 workers):**
[archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/fresh1543000_slim_sidecar/block/result.json).
3 better, 65 tied, **1 worse** (Bruna +1) of 69 decks; 21 games earlier and 5 later; **no A-only forecast divergence**.
Net turns: Elves −13, Eldrazi Displacer Flicker −2, Accomplished Alchemist −1 (6 earlier, 4 later), Bruna +1 (one game).
**All five A-later games recover at `--depth 8 --budget-ms 0`** to the original's turn (Alchemist 1543099/1543227/1543525 T4,
1543419 T6; Bruna 1543641 T5). Replaying all 26 changed A games with the sidecar off gives the **same** turn and digest for
every one ([ablation](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/fresh1543000_slim_sidecar/changed_off_ablation/manifest.json)):
every held-out change, gain or loss, is prior-A behaviour, and the sidecar itself moves none of them. The Bruna loss is the
same kind of residual prior A has shown on each fresh block: 1542000 had StorageLands +2 (and Bruna −2), 1543000 has Bruna +1.
CPU in the same pooled batch: A **+6.83%** thread CPU for **+0.228%** units (99.69M vs 106.49M ms). The small lane ran beside it
(profiling and cut builds, up to 4 cores), so both arms saw the same contention; the PGO 1542000 block measured +10.44%.

Against the adoption bar: every A-later game recovers at exact depth, no A-only forecast divergence, the 34 fresh A-earlier
controls are retained (focused gate), and cost and units are measured on one source and cohort. It **fails** the per-deck
"net ≤ 0" bar on one deck (Bruna +1, one game, recoverable), as the prior-A 1542000 block did (StorageLands +2).

Running now: the sidecar-**off** A arm on the same 1543000 seeds (A jobs only, slim binary), to find any game the sidecar
changes that is not already in the change list (a prior-A loss it repairs to a tie, or a tie it breaks).

**Bruna 1543641 diagnosis (the held-out loss): budget starvation by A-added plans in an earlier, losing sibling.**
[Trace](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/bruna1543641_trace/result.json)
on a print-only build that reproduces both digests and unit totals (branch `wip/bruna1543641-trace-20261217`, `b2269e76b`).
The arms first differ at the turn-2 main-1 root search, ladder pass 4 (18,000 units). Both enumerate the same root menu in the same
order. In the original, candidate 1 (Pilgrim, Sol Ring, Pilgrim) finishes at 16,908 units without a win, and candidate 2 (Pilgrim,
Pilgrim) finds the T5 win in **308** units. In A, candidate 1 costs **1,093 units more** and hits the cap, so candidate 2 is never scored
and A falls back to T6. 1,087 of the 1,093 are lines only A has, all at turn 5 with one ply left (the widest ply), all A-added plans
containing Troyan, Gutsy Explorer that A's payment model admits above the old scalar ceiling: 223 scored (none wins), 317 landing on an
already-scored state, 74 breakpoint waves. A's overhead on shared nodes is only 6 units, so `NO_PLAN_PRICE` works where it applies.
Budget sweep: A wins T5 with the original's exact digest at 21–40 ms; the original loses the same way, to A's exact T6 digest, at 18 ms.
Both arms sit about 5% from the same edge. This is the Hydras 1541284 residual's family (`mana-proto-a-adoption-review.md`), not the
shared-state kind the sidecar fixed. The general rule: A's extra lines land on the frontier ply of every subtree, so under a fixed
per-decision budget spent in candidate order, a losing early sibling consumes what a later winning sibling needed.

Remedy assessment (nothing implemented). Pruning these plans is lossy, because they are A's gains. Making them free just raises
CPU. The budget-sound shape is the boundary this doc already asks for: **charge A-added plans to a separate, capped allowance**, so
the base search keeps the original's sequence and full budget. That allowance is unlimited at budget 0, so nothing becomes unfindable. It is
read-only toward base state, like the sidecar, but an A-added win must still tighten the base cutoff. Catching the 317 duplicate-state
A-added plans before they are applied is a sound collapse worth ~29% of the excess here, but not enough on its own (317 left vs 308 needed).

**Sidecar off vs on, fresh 1543000** ([compare](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/fresh1543000_slim_sidecar/off_arm/compare.txt)):
all 69,000 A games have the same win turn and digest with the sidecar off and on; 4,411 differ in units only (+0.079%, the same as
published). So on held-out seeds the sidecar moves no outcome. Its whole measured value is the published Hydras 1541284 deficit,
achieved with no displaced win. It is a correct, contained fix for one class (an immediately lethal compound second breakpoint), not a
general quality lever. The held-out residuals all belong to the budget-starvation family above. The prototype aimed at that family,
**A-added plans billed to a separate, capped allowance** (branch `wip/mana-proto-a-allowance-20261217`), is being built.

### December 17 evening (Claude): A-added allowance prototype

Branch `wip/mana-proto-a-allowance-20261217`, commit `784cad797` (`HEAD:src` `5f9e911b7d10`, +416/−26 on the slim source,
[handoff](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/allowance_focused/handoff.md)). Switch
`MTG_AUG_ALLOWANCE` (default off) with `MTG_AUG_ALLOWANCE_PCT`. The switch is active only for A jobs at a finite budget, so play at
unlimited budget is byte-identical. When the search scores an A-added plan (`mana_solver_added`) in the main-phase search or its
breakpoint, group or rev waves, that plan's subtree is billed to a per-decision **side meter capped at PCT% of the decision's limit**.
The base budget is restored exactly when the scope closes, so it never refunds or borrows. An A-added win is a real win and updates
best and the cutoff. A-added plans read the base dedup records but write only private ones, which is the Blood Sun lesson. Once the
allowance is spent, further A-added plans at that decision are not scored; they remain findable at larger budgets.
Main-2 (its loop, waves and condemned tranche) is scoped on `wip/mana-proto-a-allowance-m2-20261217` (`8b5be3187`, `HEAD:src`
`b722b88fbcec`, +36/−8 plus moving the allowance block above `FSLineTail`). That is the source the population screens run.
**Not yet scoped:** `SolveWithLookahead`, the reserve's known-slot count and walker seeds.

Focused gate (46 games: the slim 45 plus Bruna 1543641; four arms on one binary):
[25%](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/allowance_focused/p25.compare.txt),
[50%](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/allowance_focused/p50.compare.txt),
[100%](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/allowance_focused/p100.compare.txt).
With the switch off, the build is 45/45 exact against the slim build in both arms. With it on, **Bruna 1543641 returns to T5 at the
original's digest**, with base units 39,230 against the original's 39,229, so the base search follows the original's trajectory there.
At 25%, Elves 1542447 loses its gain (T3→T4). At **50%** and 100%, **34/34 gains, all controls, and Bruna all hold**.
Focused totals at 50%: 1,166,974 units (the slim sidecar arm used 1,178,350) at about the same CPU; 6,554 allowance scopes and 143
refused A plans. A per-game logging oddity (Elves 1542447 records more allowance units than its game total) points to a meter being
counted in two places. It is diagnostic only, but must be fixed before base units are quoted per game.

The main-2-scoped build gives the [same focused result](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/allowance_focused/m2p50.compare.txt)
at 50%: identical units and scopes, so main-2 scoping is inert on these 46 games.

**Population screens, main-2-scoped allowance at 50%** (A jobs only, 69,000 games each, compared with the archived original arm of
the same cohort):

| Cohort | Decks better / tied / worse | A earlier / later vs original | A-only fd | Units vs original (slim A) |
|---|---|---|---|---|
| [Published 1541000](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/published_allowance_p50/compare.txt) | 7 / 62 / **0** (slim A 7 / 62 / 0) | **36 / 2** (slim A 33 / 4) | none | +0.242% (+0.199%); base meter +0.132% |
| [Fresh 1543000](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/fresh1543000_allowance_p50/result.json) | 3 / 66 / **0** (slim A 3 / 65 / 1, Bruna +1) | **20 / 2** (slim A 21 / 5) | none | +0.283% (+0.228%); base meter +0.162% |

Both cohorts now pass the per-deck bar. On the published cohort every slim-A gain is kept and AccomplishedAlchemist gains three more
(1541249, 1541310 T5→T4, 1541680 T7→T6). Elves 1541515 is repaired. The two remaining later games (AA 1541749, EDF 1541798) have
prior A's digests. On the fresh cohort the allowance repairs AA 1543099, 1543419 and 1543525, and Bruna 1543641. It loses one slim-A
gain (EDF 1543574 is back to the original's T7 **at the original's digest**) and moves one loss: **AA 1543088 is T5 where both the
original and slim A are T4**. AA 1543227 stays T5, as in slim A. All four A-later games (two published, two fresh) [recover at d8/b0](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/allowance_p50_recover)
(AA 1541749 T4, EDF 1541798 T5, AA 1543227 T4 and AA 1543088 T4, both at the original's digest).

**The moved loss is not a cap effect.** A [percentage sweep](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/allowance_pct_probe/probe.log) on the two changed fresh games
(off, 25, 35, 50, 75, 100, 200%) gives identical results at every percentage: off reproduces slim A (AA T4, EDF T6); every on arm gives
AA T5 and EDF T7. In AA 1543088 the **base meter ends the game at exactly 18,000 units** (the decision's ladder limit) where the
original uses 17,748 in total. About 250 units of A work are therefore still billed to the base budget through a site the allowance
does not scope (candidates: `SolveWithLookahead`, the reserve's known-slot count, walker seeds, non-A plans whose subtree visits A
machinery). That is the same starvation family as Bruna 1543641 and Hydras 1541284, through a smaller hole. EDF 1543574 shows the other
side: its slim-A gain was a by-product of A's cost moving the base trajectory, not an A plan winning, so the allowance is right to lose
it. The next step is to find and scope that leak (target: base units equal to the original's on every game where no A-added plan wins),
then re-run both screens.

**The leak is population-wide.** Comparing each fresh game's base meter with the original arm's total units for the same deck and
seed: 59,999 games have the original's digest, no A scope and base exactly equal to the original. But **5,533 games score no A-added
plan at all, keep the original's digest, and still bill more base units than the original** (for example 1DropBurn 1543353), and 369
bill fewer. A's generation, certification, sidecar or ask work therefore reaches the base meter even where no A plan is ever scored;
the allowance only scopes the scoring. The leak agent (branch `wip/mana-proto-a-allowance-leak-20261217`) has the target "base units
equal the original's in every game where no A-added plan wins", including those no-A-scope games.

**Leak fix, first pass** (`wip/mana-proto-a-allowance-leak-20261217` `4fe8cad46`, `HEAD:src` `04cc116d5739`, +350/−60 on
`8b5be3187`; [handoff](../../.claude/worktrees/mana-proto-a-allowance-leak/logs/mana-proto-a/allowance-leak-handoff.md) in that
worktree). A print-only trace (`MTG_AUG_LEAK_TRACE`) located five leaks:
1. A plans took old plans' first-wave fan slots.
2. A entries were interleaved into the continuation lists.
3. Memos written in allowance scope were served to base nodes.
4. The sidecar probe was billed to base.
5. A's widened enumeration visits above the old mana bound were billed to base.

With all five fixed, base units equal the original's exactly in AA 1543088 (back to T4 at the original's digest), Bruna 1543641,
AA 1543259/1543267, 1DropBurn 1543353 and the three A-later AA games, which now all play the original's game. The switch-off gate
is 46/46 identical. Still open:
- EDF 1543574: an A twin of an old plan becomes the dedup representative.
- EDF 1541798: A's widened walk visits inside the bound, and base repeats enumerations.
- NivMizzetCombo 1542367 loses its gain (T4 vs T3).

Patching these one detail at a time inside shared routines is the churn pattern, so the next pass converts base nodes **by
construction**: run the original code path literally (old plan list, old dedup, old walk) and run A's delta separately under
the allowance. Where a site cannot be split that way, the report must name it; that is go/rethink evidence.

**Split by construction, then attribution** (December 18, `wip/mana-proto-a-allowance-leak-20261217`; handoffs 2 and 3 in that
worktree's `logs/mana-proto-a/`).

The second pass ran the original code at base nodes. It covered both the plan-list walks and the base playouts (the Solve consider
chain); A's delta ran under the allowance. Drift fell almost to zero, but it lost 4 gains, and the BloodSun 1541874 control fell to
no win. The third pass made the two components switchable and attributed every loss:

| Item | fix8 | Playouts split only | Lists split only | Both (split1) | Lists split only + two fixes |
|---|---|---|---|---|---|
| Beasts 1542528 | kept | kept | lost | lost | kept |
| BloodSun 1542373 | kept | lost | lost | lost | kept |
| Elves 1542447 | kept | kept | lost | lost | lost (cap; wins at 100%) |
| NivMizzetCombo 1542367 | lost | lost | lost | lost | lost (structural) |
| BloodSun 1541874 control | T6 | T6 | no win | no win | T6, base = original |
| Hydras 1541284 control | T6 | T7 | T6 | T6 | T6 |

- **Two more split leaks were found and fixed.** The delta dropped untagged plans that only A's widened walk can reach (now
  adopted as A's and scoped). A Diabolic Revelation package-wave counter that A's walk advanced was charging base 38 where the
  original charged 10 (now restored after the delta).
- **A in base playouts is A's correctness, not extra search, and costs no base budget.** With the lists split, base units change
  in 1 of 46 games. BloodSun 1542373 and the Hydras control need it. So the candidate splits **only the plan lists**.
- **Candidate:** `d22ef42c3`, `HEAD:src` `a4fe2c369983`, `MTG_AUG_SPLIT_LISTS` on, `MTG_AUG_SPLIT_PLAYOUT` off.
  - 32/34 gains, every control.
  - Base equals the original on Bruna 1543641, AA 1543259/1543267/1543227/1541749 and 1DropBurn 1543353/1543709/1543738.
  - AA 1543088 is +2 and T4; EDF 1543574 is −81. EDF 1541798 now plays the original's T5.
  - Drift over the focused games where A leaves the result unchanged: 2,845 units, 8 of 10 exact.
- **Still open:**
  - Elves 1542447 needs a 100% allowance, so the population screen runs at 100% (quality over CPU).
  - NivMizzetCombo 1542367's T3 line is an original root plan (Preordain) with A's part in an **inner-node breakpoint
    continuation list**. The allowance does not reach it at any tested budget (20–160 ms), although A finds it at d8/b0. That is
    a budget-completeness gap in the route; fix8 had it too.
- **Sites ledger:**
  - Plan generation: converted.
  - Base playouts: switchable, kept with A.
  - Generation-dependent memos: patched.
  - Running channels the delta walk disturbs: patched. The hand-kept restore list grew by two this pass, which is the remaining
    entanglement signal; giving the delta its own per-thread output channels would make it structural.
  - Scoring loops: patched.
  - Inner-node continuation lists: open.

**USER rulings, December 17 (verbatim):**
- *"For the average test you can feel free to try additional seeds and add them together. That way we can distinguish 1 unrecoverable
  game from a larger set. I would focus on play settings if you can, since those are the most important. I don't particularly care to
  prioritize only the regression seeds."* Clarified: *"I'm not talking about unrecoverable games in the d8 b0 sense. If they cannot be
  recovered there that is a bug to fix. This is just for variance in the averages."* So the per-deck net is judged on pooled held-out
  blocks at play settings. Every A-later game must still recover at d8/b0; a non-recovery is a bug.
- *"6% is potentially okay if it solves our problem. My bigger concern is that A might not meet our other needs. It has to show a
  signficantly accelerated development effort and that we can converge toward a solution."* So the go/rethink question is
  development velocity and convergence, not the CPU premium.

Running for pooling: paired blocks 1544000 and 1545000 (`run-allowance-block.py`, both arms, play settings, allowance build). Their
original arms stay reusable for later A candidates.

CPU: a [paired same-batch run](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/published_allowance_p50_paired/summary.txt)
on the published cohort (original and allowance A in one batch, 27,600/27,600 result files byte-identical to the screens) gives an A
premium of **+6.74% CPU for +0.242% units**. The allowance source does not carry the play-identical CPU cuts; the cut build measured
+6.20% in its own same-batch run.

**Pooled screen of the split-lists candidate** (December 18; `d22ef42c3`, binary sha256 `a898670a…`, `MTG_AUG_ALLOWANCE_PCT=100`,
play settings; trial arms of four held-out cohorts, 1541000/1543000/1544000/1545000, 1,000 games per deck each, in one pooled batch;
[table](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/lsplit_p100_pooled/pooled-table.md),
`check-lsplit-pooled.py`). Each cohort is compared with its own original arm.

| Deck | 1541000 | 1543000 | 1544000 | 1545000 | Pooled | m2 p50 pooled |
|---|---:|---:|---:|---:|---:|---:|
| AccomplishedAlchemist | −7 | −6 | −2 | −5 | **−20** | −17 |
| EldraziDisplacerFlicker | −4 | −1 | −2 | −3 | **−10** | −10 |
| Elves | −18 | −13 | −13 | −15 | **−59** | −59 |
| Gods | −5 | −7 | −3 | +2 | **−13** | 0 |
| NivMizzetCombo | −2 | 0 | 0 | −1 | **−3** | −4 |
| Hinata | 0 | +4 | +1 | +2 | **+7** | +1 |
| BloodSun | 0 | −2 | 0 | +4 | **+2** | 0 |
| Snow | 0 | 0 | +2 | 0 | **+2** | 0 |
| FiveColour | +1 | 0 | 0 | 0 | **+1** | 0 |
| JumboCactuar | 0 | 0 | 0 | 0 | 0 | +1 |

Five more decks are −1 pooled (Beasts, Bruna, Fungus, StorageLands; Dragonstorm 0 vs m2's −2). Pooled: **9 better / 56 tied / 4
worse** (the m2 p50 build: 2 worse, one game each). 118 earlier and 21 later games.
- **A-only forecast divergence:** NivMizzetCombo 1541369 (T4→T5) and AccomplishedAlchemist 1544185 (T7→no win; also A-only on m2).
- **Slim-A gains not kept** (1541000/1543000): AA 1541434, Dragonstorm 1541476 and 1541621, EDF 1543574.
- **Hinata** has no earlier game at all and five later ones (1541439, 1543458→no win, 1544019→no win, 1545153, 1545657); three of
  them score fewer than 200 allowance units, so they change through base-side effects of A (A in base playouts) rather than through an
  A-added plan winning.
- **Cost, now honest.** Units are deterministic: base meter −0.35% of the original's, allowance meter +10.4%, total **+9.5–10.0%** per
  cohort. On m2 the A work sat mostly inside the base budget (leak 5), which is why m2 showed +0.24% units. Trial CPU against the
  paired original arms of blocks 1544000/1545000 (same box and worker count, different batch) is about **+21–23%**; a same-batch
  figure has not been run.
- d8/b0 recovery of the 21 later games on the candidate binary (`recover-lsplit-later.py`): the 8-worker run hit its 30 GiB RSS cap
  (exit 137) after recovering **all 14 games it finished**; the seven long ones (Hinata 1541439 and 1545657, Gods 1544095, 1545377 and
  1545677, EDF 1545011, AA 1544185) are re-running in the lane at two workers (`recover-lsplit-later.py rest`).

Reading against the bar: fixing leaks 1–7 by construction made base accounting honest but did not converge the quality picture. The
worse-deck set moved (Hinata/JumboCactuar → Hinata/BloodSun/Snow/FiveColour), two A-only fds remain, four gains are lost, and the real
cost is ~10% units / ~20% CPU at 100%. This is the "moves a loss" pattern the checkpoint set as the rethink trigger, pending the d8/b0
result.

**Inner-node pass** (December 18, `wip/mana-proto-a-allowance-inner-20261218`, HEAD `de29bf40c`, `HEAD:src` `ff1271701dd2`; +136/−40
on `d22ef42c3` in one file; [handoff](../../.claude/worktrees/mana-proto-a-allowance-inner/logs/mana-proto-a/allowance-inner-handoff.md)).
- **Task 1** (+53/−17): A children in both breakpoint-node continuation loops and A tails in the group/Revelation walkers. Niv
  1542367 returns to T3 at p50 and p100 (the sidecar's digest). Focused gate: switch-off arms 46/46 identical, **34/34 gains kept**
  (Elves 1542447 included), every control. Drift over the unchanged-result games falls 2,845 → 757 (8 of 9 exact; the one
  nonzero, Cyclone 1542744, is A-in-playouts and is exact with P on). Witnesses 9 of 11 exact (AA 1543088 now exact); EDF 1543574
  −81 and EDF 1541798 +215 persist with P on, so their source is not located.
- **Task 2** (output-channel frame: a registry of the delta's per-thread outputs, including `groupwave::g_state`, saved/restored at
  every outermost A scope) and **Task 2b** (A child polls `Overrun()` inside its scope; budget read counters and breakpoint-apply
  outputs registered): byte-identical to Task 1 on every focused row, witness and replay. They closed no observable leak.
- **The pooled screen's A-only fd games are unchanged by any of the three:** Niv 1541369 diverges inside T4's committed continuation
  with no refusals (needs its own trace); AA 1544185 is no-win in the sidecar arm too, so it is prior A itself, not the allowance.
- **Entanglement:** ~564 `thread_local`s in TurnSolver.cpp and ~527 more in ai/core headers, unmarked as input or output. A registry
  of 23 scalars caught nothing, and the residuals survive with playouts split, so the remaining leaks are probably shared stores (line
  cache, `dvs_tails`, transposition table) that A subtrees write and base reads. The agent's recommended guard: compare base units
  decision by decision against the original up to each game's first executed A plan (the `[augx]` trace already prints them), which
  covers every game and localises a leak to a turn.
- **Pooled four-cohort screen of `de29bf40c` at p100** (`run-inner3-pooled.py`, binary sha256 `be0bf811…`; archive
  `inner3_p100_pooled/`): the same as the split-lists screen. Over all 276,000 games, **no win turn changes**; 6 game digests change
  (NivMizzetCombo 1541591, 1544668, 1545757 and 1545908, AA 1541434, EDF 1541078) and 2,153 games change units, +0.007% in total.
  Trial CPU +0.8% against the split-lists run (same box, both 4 h 40 min wall). The pooled table, the 21 later games, the two A-only
  fds and the four lost slim gains are identical. **Closing the inner-node gap does not move any pooled loss.** The pooled losses
  are therefore not caused by the missing inner-node A children or by any registered thread-local output; they come from A being
  present at all (A in base playouts, shared stores) or from the allowance's re-pricing of the decision.

**Worse-deck held-out re-measure** (December 18, 14:20–18:33 UTC; `run-inner3-worse-heldout.py`, archive `inner3_worse_heldout/`).
The six decks worse on any pooled measure, on four fresh blocks 1546000–1549000, both arms (original `old__`, A `trial__`) in one
batch on the inner3 binary at p100:

| Deck | 1546000 | 1547000 | 1548000 | 1549000 | Fresh 4 | Earlier | Later | Prior 4 cohorts | Pooled 8 | Units | CPU |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Hinata | 0 | 0 | −1 | 0 | **−1** | 2 | 1 | +7 | +6 | +5.6% | +2.8% |
| BloodSun | −1 | −3 | −2 | −6 | **−12** | 14 | 2 | +2 | −10 | +2.8% | +3.0% |
| Snow | 0 | 0 | 0 | 0 | **0** | 0 | 0 | +2 | +2 | +5.5% | +11.6% |
| FiveColour | 0 | 0 | 0 | 0 | **0** | 0 | 0 | +1 | +1 | +5.2% | +11.2% |
| Gods | −4 | −1 | −19 | −4 | **−28** | 35 | 13 | −13 | −41 | +10.6% | +16.6% |
| JumboCactuar | −3 | +1 | 0 | −2 | **−4** | 5 | 1 | 0 | −4 | +46.3% | +32.6% |

- On fresh seeds **none of the six is worse** and there is no A-only forecast divergence. These decks were chosen because they
  measured worse, so the fresh blocks are the unbiased estimate; the prior cohorts' +7/+2/+2/+1 look like seed variance concentrated
  in single cohorts (Hinata's +4 in 1543000, BloodSun's +4 in 1545000, Snow's +2 in 1544000, FiveColour's +1 in 1541000).
- Pooled over eight blocks Hinata (+6), Snow (+2) and FiveColour (+1) are still above zero; that is the bar as written, so these
  three need either more blocks or a fix for the specific later games (all d8/b0-recovered so far).
- **First same-batch cost:** units +4.5%, CPU **+6.6%** over these six decks (BloodSun, 30% of the suite's CPU, is +3.0%). The
  earlier "+21–23%" compared against old arms from a different batch and overstated the cost; the full-suite same-batch figure is
  running (below).
- 17 later games (Gods 13, BloodSun 2, Hinata 1, JumboCactuar 1) go to the d8/b0 replay.

**USER ruling, December 18 (verbatim), on keeping A in base playouts** (`MTG_AUG_SPLIT_PLAYOUT`, which gates A's generation in
`TurnSolver::Solve`, i.e. the greedy HorizonLeaf rollouts beyond the search horizon): *"Okay, in that case I would probably split
them to start, since our primary target is the search. Then we can make a call on whether the rollouts should be impacted based on
the data and on other costs, with maintenance of the old code being an example. Ideally the eventual solution would have only one
mana system, but I would rather not judge the effectiveness of our new system based on how the rollouts use it."*
So the candidate is now **both split components on** (`MTG_AUG_SPLIT_LISTS=1`, `MTG_AUG_SPLIT_PLAYOUT=1`): A is judged on the
search alone, and whether rollouts should use A is a later call on data and costs. Known from the focused split pass: with
rollouts split, BloodSun 1542373 loses its gain and the Hydras 1541284 control goes T6→T7 (to recover at d8/b0). The P-off runs
below stay as the "A in rollouts" arm of that later call.
USER clarification, same day (verbatim): *"The idea of the split is not that we don't want the new engine in rollouts, but just that
we are evaluating the application separately. If we find there are notable gains from turning it on after the impact in search is
evaluated we will almost certainly do so."* So the split is an evaluation stage, not a rejection: first the search alone, then
rollouts as a second, separately measured step that is expected to be adopted if it shows notable gains.

**Full-suite paired blocks** (started 18:45 UTC; `run-inner3-paired-full.py`; rollouts with A, P off): blocks 1550000 and 1551000 × all 69 decks, both
arms in one batch on inner3, for unbiased per-deck nets and the suite's same-batch CPU/units. The chain then runs
`check-inner3-paired.py` (pooling with the four cohorts and the re-measure). Its d8/b0 replay of the P-off later games was
cancelled before it started, after the ruling above.

USER, same day (verbatim), on the risk of the split: *"Now, to be fair, if we do at some point expect that the split is the cause
of issues we encounter we may have to play around with it a little, perhaps evaluating the other way around. The reason there is
some concern this could come up is that the rollouts not reaching the same set of possibilities could cause it to miss lines that
the search would find, leading to a mismatch. That said, I'm not sure how big a concern this is given how unreliable rollouts are in
the first place and we could potentially compare the other way around (A in rollouts, comparing original vs A in search) for
certainty."*

**Two-way design.** Four arms on the same held-out blocks: O = original; S = A in search, rollouts original (P on, p100); RS = A in
both (P off, p100; the inner3 runs); R = A in rollouts only, original search (P off, **PCT=0**). A in search is then measured both
ways, S − O and RS − R; their difference is the search/rollout interaction, i.e. the mismatch the USER describes. R needs a
budgeted search that sees only the original's lists: `a06ccf523` (`HEAD:src` `42e8ee1e849b`) lets `MTG_AUG_ALLOWANCE_PCT` be 0
(the clamp was 1), which refuses every A plan and skips the delta walk; PCT ≥ 1 is unchanged. The same lever with P on gives an
**identity arm** that must equal the original game for game, the strongest leak test of the split so far (any difference is base
state that A's unbilled executor walks or shared stores disturbed). Big-slot order (`$L/big-chain-1218.sh`): build inner4 →
identity (block 1542000, ~1 h) → S (below, ~9 h). R (blocks 1541000, 1543000–1545000, 1550000, 1551000, ~7 h;
`run-pct0-arm.py reverse`) is **deferred**: USER (verbatim) *"Yes, I would only run step 4 if 3 shows a problem."* It runs only if S
shows a problem (a placeholder directory makes the chain's R step refuse). What counts, USER (verbatim): *"No, only averages should
count here. Unrecoverable games are a problem that doesn't care about rollouts and a bug to fix."* So the trigger is the pooled
per-deck averages at play settings (S worse than the original, or notably worse than A in both); a d8/b0 non-recovery is a bug to fix
whatever the rollouts do, and never a reason to run R. USER: *"(because d8 b0 doesn't even run rollouts)"*: depth 8 covers the
whole 8-turn game, so no search reaches a horizon leaf and the split cannot affect a d8/b0 replay.

**Rollouts-split population screen** (queued behind the paired blocks; `run-psplit-pooled.py`): inner3 at p100 with both split
components on; A arms of seven held-out blocks (1541000, 1542000 = the 34-gains cohort, 1543000, 1544000, 1545000, 1550000,
1551000) plus the original arm of 1542000 in the same batch (same-batch CPU/units, and a re-check that the original arm is
binary-independent). 55,200 jobs, about 9 h.

### Full-suite paired blocks: result (December 18, 23:06 UTC)

`inner3_paired_full/` (rollouts with A, i.e. RS; p100; blocks 1550000 + 1551000 × 69 decks, both arms in one batch on inner3,
27,600 jobs, engine exit 0, 4 h 21 min). Decks that moved (every other deck is +0 on both blocks and pooled):

| Deck | 1550000 | 1551000 | New | Earlier | Later | Prior | Pooled | Units | CPU |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| AccomplishedAlchemist | −9 | −11 | −20 | 20 | 0 | −20 | −40 | +18.3% | **+137.5%** |
| Elves | −19 | −23 | −42 | 42 | 0 | −59 | −101 | +17.7% | +47.0% |
| Gods | −5 | −6 | −11 | 21 | 14 | −41 | −52 | +10.4% | +14.4% |
| EldraziDisplacerFlicker | −4 | −6 | −10 | 10 | 0 | −10 | −20 | +28.3% | +39.6% |
| MazesEnd | −8 | −6 | −14 | 14 | 0 | 0 | −14 | +8.1% | +6.9% |
| BloodSun | 0 | −1 | −1 | 4 | 2 | −10 | −11 | +2.7% | +2.9% |
| Hinata | 0 | −1 | −1 | 1 | 0 | +6 | **+5** | +5.9% | +3.9% |
| Snow | 0 | 0 | 0 | 0 | 0 | +2 | **+2** | | |
| FiveColour | 0 | 0 | 0 | 0 | 0 | +1 | **+1** | | |
| 17 further decks | | | −1 to −3 each | | 0 | | | | |

(Prior = the four inner3 cohorts plus the worse-deck re-measure; Pooled = ten blocks for the six re-measured decks, six for the rest.)

- **On the two fresh blocks no deck is worse** (22 better, 47 tied). Pooled: 23 better, 43 tied, 3 worse (Hinata +5, Snow +2,
  FiveColour +1); all three come from single earlier cohorts and do not recur on fresh seeds.
- **A-only forecast divergences: two new ones**, EldraziDisplacerFlicker 1550546 and Snow 1551632 (the bar says none). To diagnose.
- 16 later games (Gods 14, BloodSun 2), all one turn except BloodSun 1550084 (T5→T7). The P-off d8/b0 replay is cancelled; a d8/b0
  replay does not depend on P or PCT, so they are replayed with S's later games.
- **Suite same-batch cost: units +7.65%, CPU +11.92%** (old 224.1 M ms, A 250.8 M ms). This is the first full-suite same-source
  figure. BloodSun (31% of the suite's CPU) is +2.9%; the delta is concentrated in AccomplishedAlchemist (19% of the delta from 1.7%
  of the CPU), Gods (12%), EldraziDisplacerFlicker (9%) and Dragonstorm (+179%, 5%).
- **New defect: A games whose wall time is far out of line with their units.** Same seed, same budget, old vs A:
  AccomplishedAlchemist 1551042 2,135 s vs 118 s (90 K vs 97 K units); Dragonstorm 1550838 937 s vs 54 s (87 K vs 73 K);
  AccomplishedAlchemist 1551806 776 s vs 31 s; EldraziDisplacerFlicker 1551110 601 s vs 35 s (2.6 K vs 2.0 K units). Seven such games
  account for 4.9 M ms of the 26.7 M ms delta; without them the suite CPU delta is +9.7%. Since the budget is charged in units, this is
  A work the units do not bill, and a budget cannot bound it. Single-game perf repros are running (`$L/wallunits-repro`).

**Wall/units outliers: root cause located (December 19, 00:10 UTC).** All three reproduce alone on one thread with the
batch's outcome digest and units, so they are deterministic: Dragonstorm 1550838 909 s vs 12.5 s, EldraziDisplacerFlicker 1551110
498 s vs 7 s, AccomplishedAlchemist 1551042 2,126 s vs 26 s (A vs original; same digest on both arms in every case). DWARF profile
(Dragonstorm): 83% of A's time is `EnumeratePlansCoreBody → SubsetPayableSequential → SeqWalkFixedOrder → UnlockOrderSearch`,
the original engine's exact sequential payability walk. `MTG_PAY_CENSUS`, same game:

| Site | Original calls | A calls | Original false-verdict Gcyc | A false-verdict Gcyc |
|---|---:|---:|---:|---:|
| SubsetPayableSequential | 64,988 | 1,877,971 (29×) | 61 | 2,108 (35×) |
| OrderPaysSequentially | 149,888 | 7,740,307 (52×) | 5.8 | 264 |
| OrderPrepaysWholeTurn | 8,393 | 280,831 | 0.2 | 8.3 |

Repeats are low (15.6 K of 1.88 M), so these are distinct questions, and 77% come back unpayable at the original's per-call
cost. A's widened generation feeds about 29× more candidate subsets into the exact walk, and the walk is unmetered (an
enumeration charges no units), so neither the decision budget nor A's allowance bounds it. Next: split the calls by context
(kOld walk, kDelta billed, kDelta unbilled in the executor), then either bill the walk to the allowance on A's side (a
re-pricing, inert at an unlimited budget) or stop the widened subsets earlier with a sound bound.

**Chain fix:** `run-psplit-pooled.py` asserted the inner worktree's `HEAD:src` was inner3's (`ff1271701`), but the worktree had moved to
inner4 for the PCT=0 arms, so the screen would have refused to launch. It now runs on `mtg.inner4` (a06ccf523, `42e8ee1e849b`): inner3
plus only the allowance clamp's floor 1 → 0, inert at PCT=100. The pre-launch assertions were dry-checked.

### Identity arm (PCT=0, rollouts split): result (December 19, 00:12 UTC)

`identity_pct0/` (mtg.inner4, `MTG_AUG_ALLOWANCE_PCT=0`, `MTG_AUG_SPLIT_LISTS=1`, `MTG_AUG_SPLIT_PLAYOUT=1`; the trial__ arm of
block 1542000, 69,000 games, engine exit 0, ~1 h). Against the archived original arm of the same block
(`bp-wave-balanced-positive-fresh1542000-complete`, binary tree `b686d64`):

- **6 games differ**, all AccomplishedAlchemist: 1542070 T6→T7 and 1542268 T5→T6 (win turn), and 1542285, 1542343, 1542347, 1542513
  (same win turn, different digest). 68,994 games are identical.
- Units differ in 68 games across nine decks (NivMizzetCombo 25, Gods 22, AccomplishedAlchemist 9, Hinata 6, Bruna 2, one each for
  Beasts, LandfallElementals, MazesEnd and SeaCreatures); total +0.001%.

Not yet attributable: a leak of A into a game whose A is fully refused, or drift of the original arm between binary `b686d64` and
inner4. The rollouts-split screen (running) re-runs the original arm of 1542000 on inner4 in the same batch. If that arm reproduces
these six digests, it is drift and the identity holds; otherwise they are leaks to trace (AccomplishedAlchemist only).

**Identity leak: found and fixed (December 19, 00:30 UTC).** Replaying the six AccomplishedAlchemist games alone on inner4: the
original arm reproduced the archived digests exactly (no drift), and the identity arm reproduced the batch's different ones (incl.
1542070 T6→T7). So it was a real, deterministic leak. First divergence (1542513, T4): after the combo route's "win" ability the
original plays Forest, casts Crab Umbra and untaps the Alchemist before attacking; the identity arm attacks at once. Knocking out the
trial arm's flags one at a time on that game: the difference needs BOTH `MTG_MANA_SOLVER_AUGMENT` and `MTG_MANA_NATIVE_TAIL`. Cause:
`NativeManaTailActive()` was folded into the sim key (`kNativeManaTailTag`) and the plan-cache context bits wherever the native-tail
scope was open, including where A's generation is already gated off (outside every A scope with the rollouts split; inside an
original kOld walk). There the tail changes nothing, and the fold only parts cache entries the original engine shares, so budgeted
play (hit pattern → units → search) left the original's. Fix `623e2715c` (`HEAD:src 59c871ca4d2e`, binary `mtg.inner5`): keys fold
`NativeManaTailMatters()` = active ∧ AugmentOn ∧ ¬GenerationGatedOff. The original arm is unchanged by construction (AugmentOn false →
the scope never activates). All six games now equal the original digest for digest. The fold still separates entries wherever the
tail does change generation (A's delta walks inside a rollout), so no cache answer is shared across different generation.

The rollouts-split screen had started on inner4 at 00:12; it carried the same leak in every A arm, so it was stopped at 25 min
(`psplit-p100-pooled.inner4-aborted`) and relaunched on inner5 behind a full identity re-run: `$L/big-chain-1219.sh` = identity on
inner5 (`$L/pct0-identity-inner5`, ~1 h; checker `check-pct0-identity.py` with `CHECK_OUT`) → S on inner5 (`$L/psplit-p100-pooled`,
~9 h; checker `check-psplit-pooled.py`, written and its reference loading tested). R stays deferred.

**Wall/units: context split (EldraziDisplacerFlicker 1551110, print-only `MTG_AUG_SPS_CTX`, patch in `$L/wallunits-repro/spsctx.patch`).**
1,216 delta walks, all billed to a live decision budget, none refused, none in the executor. SubsetPayableSequential calls: 16,904 in
original walks with no A scope open (the base search), 420,374 in original walks inside an open A scope, 442,581 in A's delta walks.
So the excess is A's allowance subtrees: every node there re-enumerates (original walk, then delta walk), and enumeration charges no
units. The subtree's nodes are billed to the allowance; its enumeration is not, which is why wall time is out of line with units
(this game: 2,558 units in total). The sequential walk is only ~8 s of this game's 248 s; the rest is the same unmetered enumeration
in other forms (plan signatures, sim keys, payment). The fix shape this points to: charge enumeration work done inside A scopes to the
allowance (a re-pricing, inert at an unlimited budget), so the allowance bounds A's real cost and not only its node count.

**Identity arm on inner5: exact (December 19, 01:28 UTC).** `identity_pct0_inner5/` (mtg.inner5, PCT=0, both split components on,
block 1542000): **69,000 of 69,000 games equal the original digest for digest, and units are identical to the unit** (1,586,329,796
both). With A refused everywhere, the split now leaves no trace of A in a game. The rollouts-split screen S launched on inner5 at
01:28 (engine pid in `$L/psplit-p100-pooled/meta.json`, ~9 h).

### Priced allowance: A-scope work billed to the allowance (December 19, 02:40 UTC)

Lever `MTG_AUG_ALLOWANCE_PRICED_NS=N` (inner branch `fd0f1d451`, `HEAD:src 84aabfaf`, binary `mtg.inner6`; default off). Inside an
open `AugAllowanceScope`, the priced work (`workctr::t_priced`: deterministic, cache-residency independent) done since the scope
opened is converted to units at N ns per unit and charged to the allowance alone (`SearchBudget::ChargeAllowance`), on top of the
nodes already billed. So the allowance bounds the work A's subtrees really do, enumeration included, and not only their node count.
It is a re-pricing of a finite budget: at an unlimited budget the allowance is never read, so it cannot make any line unfindable.

- **Off is byte-identical to inner5:** Goblins c0, Hinata c3 and BloodSun c1 of k1550000 (30 games), digests and units equal.
- **On at N = 28,300, the three wall/units outliers (single game, one thread, box loaded):**

| Game | Original | A (inner5 / inner3) | A + priced | Allowance refusals | Outcome |
|---|---:|---:|---:|---:|---|
| AccomplishedAlchemist 1551042 | 26 s | 2,126 s | **30 s** | 0 → 10,970 | original's digest |
| Dragonstorm 1550838 | 12.5 s | 909 s | **25 s** | 0 → 6,726 | original's digest |
| EldraziDisplacerFlicker 1551110 | 7 s | 498 s | 271 s | 0 → 10 | original's digest |

  In the first two the A scopes' plan repair also collapses (Dragonstorm 13,775 repair probes, 852 s → 354 probes, 11 s), because
  fewer A-added plans are admitted at all.
- **EldraziDisplacerFlicker is a second, separate defect: A's plan certification.** Its counters (`pc=`): 342 certificate asks, 338
  solver-payable, **338 failed, 0 passed**, 233-461 s inclusive, i.e. 98% of the game. The asks are made at search nodes
  (`AddedPlanPaymentScript` from `ApplyPlanDirect`) outside every allowance scope and are not billed, which is why the priced
  allowance does not reach them. Trace (`MTG_MANA_SOLVER_PLAY_AUDIT_TRACE`): every T4 plan is the Emiel the Blessed + Peregrine Drake
  loop (with Cloud of Faeries / Overgrowth / Mariposa Military Base), and the certificate replay fails with "a payment of {3} / {5} /
  {G} past the script's end": the whole apply runs the blink loop and pays bills the certificate's step list never contained, so no
  certificate for such a plan can pass. This corrects the context split above: the unmetered enumeration there is ~8 s of the game;
  the rest is this certification.
- **Where the certification's time goes** (print-only sub-timers, `$L/wallunits-repro/pcx.patch`, reverted after the build): of
  565 s over the 338 asks, the solver takes 8 ms, the audit 0.04 ms, the two SAFE replays 0 (never reached), and **the certificate
  replay (`CheckCertificate` → `CheckScript` → `ApplyPlan` under the oracle hook) 565 s, 1.67 s per replay**, where the ordinary
  apply of the same plan (the repair probe) costs ~1 ms. Every replay ends at the hook's frontier (a payment past the script's end),
  whose verdict (ScriptShort, or a tap error) is already a failure the moment it is reached, yet the apply runs on to its end.
- **What the replay does:** a full-stack profile puts ~91% of the game in `BpDeriveContinuationList` (57% under
  `BpCanonFront`/`BpUnbranchedCanon`), reached from `ApplyPlanDirectBody`: the replay re-derives breakpoint continuation lists cold
  (the observer scope starts every replay with empty caches). A post-frontier timer: 252 s of the 590 s is after the frontier, so
  stopping the replay at the frontier would save under half; the derivations before it are as costly.
- **Fix (`b1eb7d349`, `HEAD:src 7e5d6e78`, binary `mtg.inner7`):** the certifications run inside an open A allowance scope, but
  `ObserverIsolationScope` restores `workctr::t_priced` on exit, so the priced allowance never saw them. The scope now adds its priced
  work to a running total read only by the priced allowance's meter. Off: unchanged (Goblins c0, Hinata c3 equal). On at 28,300:

| Game | Original | A + priced (fd0f1d451) | A + priced, observer billed (b1eb7d349) |
|---|---:|---:|---:|
| EldraziDisplacerFlicker 1551110 | 7 s, 1,438 units | 271 s, 2,558 units, 342 certificate asks | **26.5 s, 1,440 units, 2 asks** |
| Dragonstorm 1550838 | 12.5 s | 25 s | 40 s (same allowance counts; 5 runs at once on a loaded box) |
| AccomplishedAlchemist 1551042 | 26 s | 30 s | 81 s (same allowance counts and units; load) |

  Every game keeps the original's digest. Plan: once S finishes, screen S + priced allowance (`mtg.inner7`, PCT=100, P=1,
  `MTG_AUG_ALLOWANCE_PRICED_NS=28300`) against the original in one batch on S's blocks, for outcomes and same-batch CPU.

### Block 1544000/1545000 d8/b0 recoveries finished; two deferred (December 19, 06:25 UTC)

These replay the m2 (p50 allowance, tree `b722b88f`) A-later games of the two extra paired blocks at `--depth 8 --budget-ms 0`.
Of 12 games, 10 recovered to the original's turn or better:

- AA 1544196/1544318/1544473/1544565/1544566/1544773.
- AA 1545067: T5 against the original's T6.
- Bruna 1544959.
- Hinata 1544380.
- Jumbo Cactuar 1544077.

Two did not finish. AccomplishedAlchemist 1544185 (original T7, budgeted A loss) ran ~31 h as a single game, and EldraziDisplacerFlicker
1545011 (original T8, budgeted A loss) ran ~29 h. Each held one lane slot and blocked the queued lsplit replay. I stopped both under
the stuck-run rule. They are **DEFERRED d8/b0 tractability defects under A**, to be repro'd with a probe (`--seed N --game-index N
--games 1 --depth 8 --budget-ms 0`). They are not recovery failures, and per the USER ruling not an R trigger. They are left
out of the lsplit "rest" replay for the same reason. Archive: `$E/block154{4,5}000_allowance_p50/d8b0_recover/recovery.json`.

## Rollouts-split screen S: result (December 19, 10:52 UTC)

S = A in search only (`mtg.inner5`, `MTG_AUG_SPLIT_LISTS=1`, `MTG_AUG_SPLIT_PLAYOUT=1`, `MTG_AUG_ALLOWANCE_PCT=100`). It covers seven
held-out blocks × 1,000 games per deck × 69 decks (552,000 games), with the original arm re-run in the same batch on block 1542000.
Archive: `$E/psplit_p100_pooled/` (`table.md`, `result.json`).

- **S equals RS (A in both).** Over the six blocks RS also ran, S−O = −219 turns and RS−O = −216. Per deck, S is worse than RS only
  on NivMizzetCombo (+1); AA is −3 and Gods −1. **The rollout split does not move the averages, so R (the reverse arm) is not
  triggered** (USER: R only if S shows a problem).
- **Pooled over seven blocks:** 23 decks better, 43 tied, 3 worse. The worse three are FiveColour +1, Hinata +6 and Snow +2, the
  same three as RS. Elves −119, AA −50, EDF −27, Gods −20, Mazes End −16.
- **Against the bar:** the per-deck net ≤ 0 condition still fails on Hinata (+6), Snow (+2) and FiveColour (+1). Earlier games 295,
  later games 38 (25 of them Gods, a deck that is −20 overall).
- **A-only forecast divergences:** four, the same set as RS: NivMizzetCombo 1541369, AA 1544185, EDF 1550546, Snow 1551632. AA
  1544185 is traced (`MTG_FD_TRACE` plus a game-log replay, `$L/fd1544185`). On T4 the search proves a 4-phase T7 kill (the
  original's turn). The divergence is on **T6**: committed phase 3 is Stroke of Genius X=2 + Crab Umbra on the Alchemist + Utopia
  Sprawl, with a breakpoint on the drawn Forest. The executor casts Sprawl ({G}) and Stroke ({4}{U}) and plays the Forest, but
  **never casts Crab Umbra**: it is still in hand, and no blue source is left. So on T7 Staff, Staff and Nourish resolve (life 26)
  with no Umbra on the Alchemist, the K = 2^20 untap loop cannot run, and the game is lost. Defect: the executor's payment
  for the phase's casts spends the blue that the searched line kept for the post-breakpoint Crab Umbra. That is an A
  payment/continuation divergence in the executor. A-only (the original arm plays the same T7 line through).
- **The 34 fresh A-earlier gains:** 33 kept; BloodSun 1542373 lost (old T7, A T6, S T7).
- **Cost:** same batch on 1542000, CPU +13.42% and units +7.62%. Units against the original by block: +7.5% to +9.9%.
- **Original-arm drift: a cross-job leak (December 19, 11:08 UTC).** This batch's original arm differs from the archived original
  (`b686d64`) on **90 of 69,000** games: Gods 35, MazesEnd 13, BloodSun 8, EDF 8, and others. 20 change win turn, net 7 turns
  slower. Re-run alone in an A-off-only batch on the same inner5 binary and env (`$L/drift1542000`), **all 90 reproduce the archived
  original digest-for-digest.** So inner5's A-off path is unchanged, and the drift comes from state that A jobs leave behind for
  later games in a mixed batch. This is a real defect: in deck play every game is an A game, so the same leak makes a game depend on
  which games its worker ran before. The minimal repro is running (`$L/leak1542000`: one thread, an A job, then a drifted original
  game). The 1542000 column of the S table is measured against this contaminated original arm; the other six blocks use archived
  originals.
