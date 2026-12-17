# Slot-bounded candidate stream: focused convergence checkpoint

**2026-12-17.** Private source branch
`wip/mana-proto-a-candidate-stream-20261217` at `17ad75418` (source tree
`649ea39a2f463d8833a38f248a164fee7be05c55`) extends the
[first persistent-stream probe](../narrow-candidate-stream-probe-complete/report.md).
The new comparison-only levers limit reserve to nodes with at most one
unscanned base and at most four known breakpoint slots, and limit the second
breakpoint depth to search turn three. The tested stream uses cadence 3,
burst 16, a 1% cap on early wave work, and a 10% reserve. These settings
are default off. The source branch is private and pushed; no shipped default
or shared branch changed.

| Focused source and setting | Hydras 1541284 | Goblins 1526322 | Blood Sun 1542373 | Storage 1542271 / 1542473 |
|---|---:|---:|---:|---:|
| Reserve off, depth 2 only on turn 3 | T6 | T3 | T7 | T6 / T6 |
| Reserve 10%, unrestricted known slots | T6 | T3 | T6 | T6 / **T7** |
| Reserve 10%, at most 4 known slots | **T6** | **T3** | **T6** | **T6 / T6** |
| Same, at most 5 known slots | T6 | T3 | T6 | T6 / T6 |
| Same, at most 6 known slots | T6 | T3 | T6 | T6 / **T7** |
| Four slots, without early wave cap | T6 | T3 | **T7** | T6 / T6 |

The four-slot arm also preserves sampled EDF T3 and Elves T3. Every
focused win digest matches the corresponding previously verified winning
line. The failures at six slots and without the early cap demonstrate that
both bounds matter on these selected seeds. The threshold was chosen from
the focused controls and may overfit them.

Restricting reserve to one unscanned base alone does not close Storage
1542473: it delays the reserve from base 53/55 to 54/55 but still turns
its T6 into T7. Restricting depth two to turn three restores the original
Goblins T3 digest with 1,657 work units, versus 1,802 with global depth
two. On the 34 A-earlier fresh seeds this turn scope preserves all A win
turns and digests and costs 291,095 versus 283,254 units (+2.77%) against
reserve-off A. These are focused scheduling diagnostics, not a broad CPU
result.

The final four-slot setting preserves **all 34** archived A-earlier win
turns and digests, including Blood Sun T6. On the same current source and
binary, the A trial with its original cadence-off reserve uses 332,275
units; the candidate uses 338,669 (+1.92%). The reserve-off baseline
uses 283,254 but loses the Blood Sun T6, so it is not the right
gain-preserving cost comparator. Short Release `cpu=` sums are excluded
from a cost verdict because these small arms ran at different times during
PGO build co-load.

This checkpoint passes the seven focused controls and 34 gain seeds. It
does **not** establish a useful-coverage rate. A candidate recommendation requires the
known changed-win-turn set and fresh paired 69-deck sample; a focused
threshold that moves the deficit to another deck fails the convergence
gate. The prototype has added several diagnostic flags and 123 net lines
since the extraction checkpoint, all in `TurnSolver.cpp`; that control
surface must shrink before integration.

Raw manifests, `.wins`/`.units` rows, batch output and runner scripts are
stored here. Run `python3 verify.py` and `sha256sum -c SHA256SUMS` after the
archive is finalized.

## Broad-screen falsification and depth-one separation

The global depth-two setting is **rejected** by the completed published
69-deck, 69,000-game screen: 24 games became later or lost relative to A,
and 9 decks became worse overall. A same-PGO-binary replay of the first
16 losses with only `MTG_BP_DEPTH=1` restores every
published A win turn and digest. The five initially examined losses include
Soldiers 1541909, Landfall Elementals 1541205, Stompy Surprise 1541937,
Unpredictable Cyclone 1541030 and Prevent Damage 1541318. On Soldiers,
removing the stream, reserve, slot bound or early cap individually does
not restore T4; removing the second breakpoint depth does. The
remaining 8 new losses were included in the complete 24-game depth-one
ablation: **23/24** recover the exact published A turn and digest. The
exception is Treefolk 1541796 (A T5, depth one T6). A same-PGO-binary
ablation restores the exact T5 line when the stream cadence is disabled;
disabling reserve, early cap, slot bound, or unscanned bound individually
leaves T6. The full-game traces agree through turn one's actions and
diverge at turn two's first main phase: with cadence, the AI only plays
Forest; without cadence, it forestcycles Generous Ent, casts Treefolk
Harbinger and puts Dungrove Elder on top, then wins on turn five. This is
a finite-budget scheduling loss in an already-correct play line, not an
unavailable payment. It is a direct example of repair
churn: the focused Goblins gain displaced previously correct lines in
unrelated decks under the same finite budget, and the depth-one stream
still has one residual moved loss.
The depth-one candidate replays Treefolk 1541796 at depth 8/unlimited
to the exact published A T5 win and digest. Thus this one slower play game
passes the recoverability requirement, while its finite-budget churn
remains open.

Depth one with the same stream/cap/reserve/slot settings passes Hydras T6,
Blood Sun T6, both Storage T6s, sampled EDF T3 and Elves T3. Goblins
returns to its pre-existing A T4 loss; it needs a separate charged
continuation repair. All 34 fresh A-earlier win turns and digests are
preserved, at **332,275 units**, exactly matching the same-source A trial
on those games. This is a coherent narrower component, not yet a full
per-deck quality or CPU result. Its PGO exact-depth replay and the full
published 69-deck screen are the next gates.

The independent 248-game replay of every previously changed-win-turn
witness finds zero new later turns versus archived A and zero forecast
divergences. It does not cover the previously unchanged games where the
global depth-two regression appeared. The 12-game depth-two exact-depth
diagnostic also retains every expected win turn, including all nine
fresh A-later recoveries and three EDF gain seeds. The same-PGO-binary
depth-one exact replay also passes **12/12** expected win turns, with all
12 game digests matching the depth-two replay. Several unlimited Release
replays are slow compared with the archived PGO runs, so that
cross-compiler comparison is only a cost warning.

The completed depth-one published screen uses the same source tree, PGO
binary and 69-deck, 69,000-game manifest as the rejected depth-two arm.
Relative to published A it has **four newly earlier games** (Blood Sun,
Bruna, Hydras and Unpredictable Cyclone) and **one newly later game**
(Treefolk 1541796). Against the published original arm, 10 decks are
better, 58 tie and Treefolk alone is worse by one summed turn. There are
no new forecast divergences. The older published A result was 7 better,
61 tied and Hydras alone worse; thus this stream closes Hydras and
improves three additional games while moving the one-deck deficit to
Treefolk. That is a much smaller churn surface than global depth two,
but it still misses the per-deck no-worse bar. The published A CPU result
comes from an earlier source revision, so the fresh same-source paired
block must decide causal CPU cost.

The separate depth-one replay of those same 248 changed-turn witnesses
also has **zero** new later turns versus archived A and zero forecast
divergences. It is earlier than archived original in 205 games and later
in 38, one more later than the depth-two arm. That one is the known
Goblins 1526322 T4 versus original T3; depth two recovers T3 there.
The current-source depth-one candidate separately recovers that Goblins
T3 and original digest at depth 8/unlimited. Its play-budget loss is
therefore a search allocation issue, not missing reachability.

The freshly built Release `mtg-test` target passes the funded Cyclone
fixture, `resource solver: a verified cantrip continuation preserves filter
fuel` (one test case, 22 assertions), on this source tree.

**Design consequence:** scope second-breakpoint admission to the
candidate that needs it, or repair Goblins' charged continuation work
independently. A global turn-three depth increase spends the node's finite
budget in unrelated decks and fails the churn/convergence gate. The
fixed-cadence stream remains an experimental schedule; the completed
published quality screen leaves Treefolk worse, and the completed fresh
paired screen below rejects it on quality, forecast and CPU.

The same-PGO-binary cadence-off replay of the seven focused controls
retains Blood Sun T6, both Storage T6s, EDF T3 and Elves T3, but returns
Hydras to T7; Goblins remains T4. A late wave handoff before the last
three bases restores Hydras T6 and Treefolk's exact T5 while retaining
both Storage wins, but loses Blood Sun's useful T6 to T7. This rejects
the fixed late split as a replacement schedule. Changing one global
handoff point trades which deck loses; it does not close the issue list.

## Fresh paired block: fixed cadence rejected

The same-source, same-PGO-binary paired 1542000 block completed all
**69 decks × 1,000 seeds × two arms**. Its original arm reproduces every
archived original win turn and digest. The depth-one candidate is **6 decks
better, 60 tied, 3 worse** versus original: Hydras, Mazes End and
Unpredictable Cyclone are each +1. It has 34 earlier and 10 later games,
with one A-only forecast divergence at Mazes End 1542066. Every raw win,
unit, per-deck sum, batch CPU row and forecast record was independently
reconciled from the 13,800-job archive.

Relative to archived A, depth one restores Storage Lands 1542271 and
1542473 from T7 to their original T6 digests, but newly delays Hydras
1542488 T6→T7, Mazes End 1542066 T6→T7 and Unpredictable Cyclone
1542744 T4→T5. The current published screen had only one worse deck;
this fresh screen has three. Thus the fixed cadence moves rather than
closes the finite-budget deficit across cohorts.

Paired thread CPU rises from **72,274,582** to **79,860,371 ms**
(**+10.50%**), while charged search units rise from 1,586,329,796 to
1,587,799,899 (**+0.093%**). This is a per-unit CPU premium as well as a
quality failure, not a useful cost path for the fixed schedule.

A same-binary focused replay of Cyclone 1542744 repeats T5 and shows that
cadence off and the late-three split both restore the archived T4 digest.
The candidate's depth-8/unlimited replay also restores that T4.

The two full-game traces have the same opening hand and first diverge at
turn one's Ponder reveal. The cadence arm shuffles away the revealed
Scalding Tarn, Remand and Toxic Deluge, then draws Toxic Deluge and wins T5.
Without cadence, Ponder keeps that order, draws Scalding Tarn and wins T4.
The moved decision occurs at the first main phase, before the Cyclone payoff.

## Winning-candidate origin check

A same-binary `MTG_FD_TRACE` replay identifies the final useful Hydras
1541284 T6 plan as breakpoint rank `0@1` on an old-admitted base plan
(`mana_added=0`). The global depth-two Goblins 1526322 T3 control also
commits breakpoint rank `0@1` on an old-admitted base. These tags describe
the base plan, not whether a later continuation uses A's payment proof.
They rule out an early-wave filter limited to `mana_solver_added` bases as
the repair for these two controls. A narrower admission experiment must
measure the second breakpoint that the base actually reaches and price that
candidate at its node. The global depth-two screen has already shown that
emitting rank `0@1` for every eligible base moves many unrelated wins.

## Exact coverage across all fresh A gains

The current-source depth-one candidate completed depth 8/unlimited replays
of all **34** fresh A-earlier games. It keeps A's play win turn in **34/34**;
30 exact game digests match the play line, while four choose a different
line on the same turn. Against the archived original-arm depth-8/unlimited
replay on the same `(deck, seed)` pairs, the candidate is earlier in **28/34**
and ties in six. Thus the narrower candidate still exposes useful win turns
that original search cannot reach even at unlimited budget on these controls.
This does not prove that each of the 28 depends on a distinct A payment;
expanded continuation menus can also change reachable composites.

The engine completed all 34 jobs. Its first post-processing script failed
because it keyed original exact rows by seed alone, colliding across decks;
the separate checker reconciles the unchanged raw files by `(deck, seed)`.
Blood Sun 1542373 alone used 2,040,040 ms of exact replay thread CPU, so
this unlimited-depth cohort is a coverage control, not a play-cost estimate.

The two additional fresh heldout losses also recover at depth 8/unlimited
on the current PGO source: Hydras 1542488 returns the original T6 digest;
Mazes End 1542066 finds T5, one turn earlier than the original and archived
A play line. The Mazes End normal-budget A-only forecast divergence remains
an open correctness signal despite exact recoverability.

## Observed second-slot probe: focused rejection

A separate default-off source comparison records an actual second
breakpoint reached by a rank-zero wave-0 apply, then admits only its rank
zero at the next base-loop boundary. The same Release binary tests current
cadence, cadence off and this observed-slot rule on nine controls. Flag off
reproduces the known cadence wins and digests. The observed arm has exactly
the cadence-off win turns and digests on all nine: it restores Treefolk T5
and Cyclone T4, but Hydras remains T7 and Goblins remains T4. Only Blood
Sun and Cyclone change charged units (−10 and +27 respectively).
The probe does fire, but this root rank-zero observation point does not
deliver the required `0@1` lines. It fails the focused gate; no broad run
is warranted. Its source remains private and comparison-only.

## Hosted-child second-slot probe: focused rejection

A second private default-off comparison admits rank zero of the next
breakpoint only when a node-hosted base's searched first child reports it.
The same Release binary again tests current cadence, cadence off and the
new rule on the nine controls. Cadence reproduces all prior win turns and
digests. The hosted arm has exactly the cadence-off win turns and digests
on all nine. It changes units only in Blood Sun (124447→124424) and
Cyclone (46494→46512), confirming that admission fired, but Hydras stays
T7 and Goblins stays T4. This node-host observation point also fails the
focused gate. The next causal check should examine the ordinary base
apply's second-breakpoint reach, rather than another global schedule.

## Ordinary-base observation: wrong signal, no handouts

A third default-off probe reads `g_bp_seen_last` after the ordinary base
apply and would admit rank zero at its second breakpoint. Its nine focused
win turns, digests **and units** are all exactly cadence off. The source
explains the zero effect: `g_bp_seen_last` is updated only when the plan
already carries a breakpoint choice; ordinary base plans count reachable
sites in their local `bp_seen_shadow` instead. This is a failed observation
method, not evidence that no ordinary base reaches a second breakpoint.
The next probe should publish that existing shadow count after the apply.

## Base shadow-count probe: focused rejection

The fourth private comparison publishes that local `bp_seen_shadow` at the
end of an ordinary base apply and uses it to offer the observed second
breakpoint's rank zero. The flag-off controls match cadence and cadence off.
The new arm retains all nine cadence-off win turns and digests; only Cyclone
changes units (46494→46506). Hydras remains T7. The base count is a real
signal in Cyclone, but it does not expose the useful Hydras candidate early
enough. Goblins' verified winning `0@1` is recorded in phase 5, outside
the modified `FSLineWin` main-phase root. Further changes need to trace
the actual rank and phase that creates each winning slot.

## Hydras winning wave origin trace

A same-PGO-binary turn-6 trace replays cadence and cadence off on Hydras
1541284. All 22 committed plan records from turns 1–5 match exactly.
At turn 6, cadence scores a deferred `bp=0@1` candidate for the
Forest / Search for Tomorrow / Garruk, Primal Hunter base; that apply
directly kills (opponent life 17→0) and the game wins T6 in 67,040 units.
Cadence off scores no `0@1` wave candidate on its T6 trace and wins T7
in 77,389 units. Its root trace scans 156 plans across its passes versus
90 for cadence, but those counts span search passes and are not one
node's candidate order. The visible difference is when the second-site
wave is reached, not the existence of a payment line. The earlier
base, hosted-child, and first-rank probes did not hand out this winning
candidate soon enough; the next design comparison must trace its actual
slot creation and price across search passes.

## Winning slot type: compound sequence, not ordinary nesting

A default-off print-only probe preserves the exact cadence T6 and
cadence-off T7 digests. Both arms report the same 18 ordinary nested-slot
origin records on turn 6. The cadence arm's only `0@1` handout is instead
`compound=1`, with slot `at=1 pre=[7,]`, on the Search for Tomorrow /
Garruk base. It means choice 7 at the first breakpoint followed by choice
0 at the second. Cadence off never hands out that compound slot on turn 6.
The four earlier admission probes promoted ordinary second-site slots,
which could not reach this candidate. The next bounded comparison should
promote a **measured compound seed** when its prior searched apply creates
it, price its rank-zero handout at the same node, and leave all other
ranks in the ordinary walk. It must preserve Storage and the other known
wins on fresh seeds; this trace alone cannot predict that outcome.

## Priced compound-seed comparison: focused pass, broad gate pending

A private, default-off variant promotes rank zero of a compound slot
created by a scored host predecessor, then prices that handout through
the ordinary wave scorer before the next base candidate. Later ranks
and EMPTY remain in the walker. With cadence off, the same Release binary
tests nine controls. It restores Hydras 1541284 T6 with its exact cadence
digest in **65,561 units**, versus 67,040 for cadence and 77,389 for
cadence off. Both Storage Lands seeds stay T6 with their original digests;
Blood Sun stays T6. Treefolk restores T5 and Cyclone restores T4 with
their prior A digests. EDF and Elves remain T3. Goblins stays T4 because
its winning `0@1` occurs in phase 5, beyond this root-only comparison.

All **34/34** fresh A-earlier control games retain their A play win turn
and digest under this variant, with **332,275** total search units, equal
to the prior depth-one gain-preserving candidate. This is the first
focused repair that improves the Hydras line without moving Treefolk,
Cyclone or Storage in the selected set. It is not a population result:
the published 69-deck screen and fresh paired CPU/quality block remain
required before claiming convergence.

## Same-binary Mazes End displacement: compound rule fails the no-new-loss gate

The published screen exposed Mazes End seed 1541424 changing from prior
A's T5 to T6. A one-game replay on the **same PGO binary and source**,
changing only `MTG_MANA_COMPOUND_EARLY`, isolates the cause. Flag off
wins T5 with digest `393fc7072cd37a15` in 62,531 units; flag on wins T6
with digest `b0e705b7086934b9` in 62,501 units. The flag-on result
matches the published screen. A separate print-only FD trace keeps both
outcomes: at turn 5, the off arm finds the T5 line, while the on arm
commits a two-phase T6 line. The earlier priced compound work changes
which continuation is found within the finite budget.

This **rejects the current compound admission rule** under the stated
no-new-displacement gate, despite its Hydras repair and 34/34 gain
preservation. Use the complete published screen to measure the spread;
do not treat this selected-set improvement as broad convergence or run
the longer fresh paired CPU gate for this rejected source version.

The completed [69-deck published screen](published_compound/result.json)
independently verifies all 6,900 jobs and 69,000 raw game rows. Versus
the published original it has **8 better, 60 tied, 1 worse** deck; Mazes
End is the worse deck. The only play outcome changes versus prior A are
Blood Sun 1541511 T6→T5, Hydras 1541284 T7→T6, and Mazes End 1541424
T5→T6. Another 2,259 games change only search-unit counts; there are no
new A-only forecast divergences. The prior fixed depth-one cadence
screen had 10 better, 58 tied, 1 worse deck. Thus this admission rule
does not improve the broad quality tradeoff enough to justify its extra
repair path.

The A-only screen totals 1,593,798,230 search units and 76,734,345 ms
summed CPU. Relative to the published original-arm run, that is
+0.136% units and +11.38% CPU; the CPU comparison crosses separate
runs and is only a screening signal. A fresh same-source paired CPU
measurement would be required for a candidate that first clears the
quality gate. This candidate does not.

## Isolated compound sidecar: focused gate passes; population and cost pending

Two sidecar probes refunded early compound work from the local finite
search allowance and held the compound candidate outside the base
incumbent, yet Mazes End 1541424 still moved T5→T6. An FSW trace of
the immediate-lethal-only probe found that the off arm hands out a
rank-10 Manor Gate continuation with the turn-5 win, while the on arm
never reaches that handout. The early pass had advanced the persistent
walker also used by the original deferred wave. Giving each pass its own
walker and leaving baseline ordering intact removes this displacement
in the [same-Release-binary focused replay](isolated_walker_focused/result.json).

On ten controls, Hydras 1541284 changes T7→T6; Mazes End stays T5;
the other eight keep their win turn. Hydras uses 77,744 units versus
77,389 off, and Mazes End uses 62,815 versus 62,531 off. The
[34 fresh A-earlier games](isolated_walker_gains34/meta.json) retain
all 34 A win turns. These are selected controls. The variant adds
120 and removes 8 solver lines versus the frozen source, including
comparison flags and the rejected predecessor rule. It does not yet
show reduced code churn or CPU cost. The same-source PGO population
screen will decide whether this search boundary is viable.
