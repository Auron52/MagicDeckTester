# Mana prototype A: adoption review (provisional, 2026-12-16)

**Recommendation: hold adoption and rethink the current search integration
boundary now.** The user's rule requires every deck to be net no worse on
a large held-out sample; `+1` is not neutral. The corrected reserve source's
[new 69-deck block](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-fresh1542000-complete/report.md)
is **6 better / 62 tied / 1 worse**, with Storage Lands +2. A uses 10.44%
more thread CPU for 0.07% more search units. The [same-binary
ablation](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-storage-ablation-complete/report.md)
proves the guard itself causes both new Storage Lands T6→T7 losses.
The [nine A-later exact depth-8/unlimited recoveries](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-fresh1542000-recover-complete/report.md)
all pass: eight match the original turn and one improves it. The
separate published Goblins +1 remains. Keep the prototype and all levers
comparison-only. No shared default, profile, ground truth, clean-deck
ledger or reference has changed.

The preceding [alpha-1.26/Bloom fresh block](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-alpha-bloom-1541000-complete/report.md)
was 7 better / 61 tied / 1 worse, with Hydras +1 and A CPU +8.36%.
The combined branch before it repaired an EDF unlimited recovery miss
and two targeted Jumbo games in focused controls; its fresh block still
had three net-worse decks. These are different sources and seed blocks,
not a causal CPU trend.

A [corrected A-only reserve source](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-all69-1541000-complete/report.md)
now makes that same fresh-seed block **7 better / 62 tied / 0 worse** in a
full A-arm replay. Hydras 1541284 is the sole changed win turn/digest,
improving T7→T6; no known gain is lost and no A-only forecast divergence
appears. This is a same-seed quality closure, but its 454 changed unit
rows required a new paired held-out block and same-source CPU check; the
new block below failed the per-deck bar and measured a 10.44% CPU premium.
The [same-binary PGO control](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-hydras1541284-pgo-complete/report.md)
reproduces the T6 Hydras repair. A [published Goblins control](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-goblins1526322-complete/report.md)
still gives original T3 versus A T4 with exact published digests and units.
The new paired block keeps Hydras neutral but exposes the reserve-caused
Storage Lands +2. Published Goblins +1, CPU cost and coverage usefulness
remain open. **HOLD** adoption.

## Churn and convergence

The redesign has **not yet demonstrated the goal of faster, lower-churn
repairs**. The [historical convergence ledger](../../logs/mana-proto-a/convergence-ledger-1017.md)
counts 60 production fixes through report §164: eight break events affecting
23 seeds, and 26/60 fixes (43%) touching shared logic. Five of those 26
repair pre-existing original-engine defects; excluding them leaves 21/60
(35%). Only two of 19 payment-mechanic ports broke games, and the last 24
fixes kept their own accumulated witness control exact. This supports the
claim that adding payment mechanics is relatively contained. It does not
show that the complete solver/search integration is low-churn: its
certificate/continuation boundary needed ten shared reworks and accounts
for three of the eight break events. The ledger ends on 2026-12-12 and is
not a measured wall-clock speed comparison against the old development
process.

The recent fixed-candidate diagnosis confirms the remaining integration
cost. On the 210 known changed-win-turn seeds, keeping the old exact gate
with a narrow Apex exception repairs eight deficits but discards 20 gains.
The later emission-stage rescue still loses a known EDF gain and leaves a
Dragonstorm deficit. These are rejected comparison-only probes, not landed
fixes. They show that a local repair can move a narrow failure to another
deck, requiring broad witness replay and fresh held-out validation. The
then-current six-block candidate had three net-worse decks and one
unresolved depth-8 recovery. The isolated EDF mirror closes that recovery
miss in the proposed source while preserving the known gains in a full
69-deck sixth-block screen. It touches shared TurnSolver logic and took
multiple focused probes plus broad replay to validate. At that stage no
net-worse deck had been repaired. The later fixed-source Jumbo replay below
closes one published deck deficit, but the remaining list and fresh
failures still prevent a lower-churn verdict for the complete design. A
[current-source coverage rerun](../../logs/mana-proto-a/bpcomp1057-depth-guard/current-source-coverage-conv896-complete/report.md)
finds the older selected enumeration/apply/oracle gap counts flat on the
same 66-deck cohort, with one newly capped Blood Sun decision in both
arms. Source-level play quality is moving; broad payment coverage has
not yet shown comparable convergence.

### Convergence check and time horizon (updated 2026-12-16)

The list is moving, but **the current closure rate does not yet justify a
two-to-three-week positive decision forecast**. The EDF 1534977 recovery miss is now
closed in a comparison-only source: a [verified 69-deck same-seed screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf-mirror-all69-1534000-complete/report.md)
changes only that EDF win turn (T4→T3) among 69,000 A games, with no new
forecast divergence or non-EDF game-row change. A [six-block matching
original-arm control](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf-mirror-original-six-complete/report.md)
checks the mirror in both arms over 6,000 EDF seeds: A remains net −22
summed turns, all five later games recover at depth 8/unlimited, and no
new original-only forecast divergence appears. This is one verified
source-level issue closure. At that stage the three net-worse decks
remained open, and two recent gate mitigations
failed because they discarded useful gains. Repeated diagnosis of those
seeds is not counted as closure. Heavy/capped coverage and the older
Alchemist unlimited tail remain unresolved. The later combined-source
fresh block recovers all six of its A-later games at exact depth 8/unlimited,
but there is still no demonstrated CPU reduction below the candidate's
6.90% pooled premium.

Use these dated checks to decide whether the design is converging. They
are decision gates, not forecasts from measured throughput. The latest
paired block has **Storage Lands +2**, **+10.44% A CPU**, and no selected
coverage-count reduction. The known Hydras deficit closes on its seed
block and stays neutral on the new block, but its scheduling repair
causes both new Storage Lands losses. Published Goblins remains +1.
EDF recovery, Jumbo and Dragonstorm are verified source-level closures;
they do not erase this new finite-budget regression. This is a measured
failure of shared scheduling convergence, so the narrower boundary
review starts now instead of waiting for another patch cycle.

| Checkpoint | Evidence of progress required | Reconsider the design if |
|---|---|---|
| 2026-12-19 | The nine exact recoveries are complete; inventory useful A-only lines and selected coverage gaps the narrower boundary must retain; name its first priced-candidate comparison | The reserve has already moved the loss to Storage Lands, so the narrower review starts now |
| 2026-12-22 | Compare a bounded narrower prototype with known gains and losses, or show a different gain-preserving current-boundary repair with a measured CPU path | Another shared search repair moves the loss or cost remains flat: continue the narrower prototype |
| Around 2026-12-29 | Decision-ready evidence: no net-worse deck on pooled published seeds or a fresh 69-deck held-out block; every A-later game recovers at exact depth 8/unlimited; CPU cost and useful coverage are measured, with a credible path for any small residual | The adoption bar or cost case still needs open-ended patching: choose a narrower or replacement integration design |
| By 2027-01-06 | Outside limit for the go/rethink decision, only if December 29 leaves a concrete, small residual list with a measured resolution path | The residual list is not small and bounded: stop extending prototype A in its current form |

The working target is a go/rethink decision around 2026-12-29, roughly
two weeks from this checkpoint. **2027-01-06 is the hard outside limit,
three weeks from this checkpoint; do not extend the prototype-A decision
window past it.** The user wants a credible signal sooner: December 19
is an early readout and December 22 is the first decisive gate. The fresh
Storage Lands attribution has already started the narrower design review.
Completing integration can follow a positive
decision, but the decision itself requires evidence that the remaining
work is bounded. A positive decision is not adoption; adoption still
requires the full per-deck and unlimited-recovery bar.

The December 22 gate needs an actual quality closure, not another cache
ablation. In Goblins 1526322, 7,290 of 7,443 same-key repeat continuation
derivations in A are `why=0x230`: they read a budget predicate, charge the
decision, and cannot be stored under the current cache contract. The
existing breakpoint cache has zero clears in this witness. Serving those
whole lists for free restores its T3 win but makes budgeted play depend on
cache residency; charging a stored first-run cost leaves the T4 deficit and
has overcharged warm hits elsewhere. The earlier once-per-key price probe
also lost an EDF gain despite 83/83 repeated lists matching exactly. A
budget-safe split of reusable plan construction from the charged search
could still help, but it is an unproven refactor, not a demonstrated short
repair path. The reserve-caused fresh Storage Lands loss has already
started the narrower integration review. The December 22 comparison
must preserve useful gains while measuring a credible CPU path.

A [default-off within-enumeration staging probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/hydras1541284-walk-stage-rejected/report.md)
also leaves Hydras 1541284 at the same T7, digest and 77,389 units. It
defers A-only wide selections within each enumeration, while the decisive
budget is charged for the full enumeration before breakpoint waves are
scored. It is rejected as a local repair; no broad validation or CPU gain
is claimed for it.

An [early model-refusal cut probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/walk-cut-20261216-probe/report.md)
likewise leaves the Hydras game and its turn-six charged units exact even
after skipping 5,668 empty odometer entries. The existing no-plan credit
already forgives their price. It saves 4–5% Release CPU in two matched
ten-seed Cyclone runs, with exact game rows, but is flat for Gods and
slower for Blood Sun. It remains isolated and default-off: a local cost
signal does not establish a same-cohort PGO population saving or close
the finite-budget deficit. The December 22 gate is still open.

A [depth-one breakpoint-wave reserve probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-reserve-changed248/report.md)
recovered Hydras 1541284's exact original T6 line and preserved all 248
selected changed-win-turn games. The [full 69-deck same-seed
replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-reserve-all69-1541000-complete/report.md)
**rejects that fixed 10% reserve**: seven decks are net worse, Blood Sun
is +43 and Cyclone +16, and one A-only forecast divergence appears.
Hydras remains +1 because a new T6 loss replaces the repaired T7 loss.
It changes 1,406 A game rows. This is direct evidence that a narrow
witness repair can create broad churn. A [private bounded
variant](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-focused-rejected/report.md)
restores ten selected witness rows, but Blood Sun 1541895 is T5 with
reserve on versus the published T4 with reserve off on the same binary.
Both bounded cuts occur after budget exhaustion. A further private source
only reserves while budget remains positive. Its [full 69-deck
same-seed screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-all69-1541000-complete/report.md)
is **7 better / 62 tied / 0 worse**: Hydras alone improves, all known A
gains remain, no game becomes later, and there is no A-only forecast
divergence. This meets the December 19 early quality readout on the
published seeds, but the [new fresh paired block](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-fresh1542000-complete/report.md)
finds Storage Lands +2 caused by the reserve and a 10.44% A CPU premium.
No CPU reduction is claimed; **HOLD** adoption.
The [narrower integration review](mana-proto-a-integration-rethink-2026-12-16.md)
sets out the fallback boundary and its December gates, including preservation
of genuinely useful A-only payment lines.

Count convergence by *closed mechanisms*, not by how many probes or seed
replays ran. From the latest baseline (Storage Lands +2 fresh, Goblins +1
published, 10.44% fresh A CPU premium, and selected coverage counts flat), a repair
counts only if the fixed witness improves, the known A gains stay, and a
fresh held-out block finds no replacement net-worse deck. Record the number
of source revisions and newly broken seeds for each closure; a string of
shared search edits that moves the +1 between decks is churn, even if the
current block ties. For the CPU case, require a same-cohort A/original
measurement that reduces the premium without losing useful lines, plus
an explanation of where the remaining premium is spent. For coverage,
classify the selected gaps by whether they hide an earlier obtainable win;
a lower raw report count alone is not a quality result. The reserve has
already reopened a fresh deck loss, so the narrower boundary review
starts now. Use the December 22 gate to compare its first bounded
prototype against useful gains and a measured CPU path.

The [combined seven-block Dragonstorm screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/la-bloom-seven-complete/report.md)
now gives an early convergence signal: adding the 1.26 lookahead start gate
to Bloom ordering moves the six published blocks from +2 to **0**
A-minus-original summed turns, while a seventh fresh block ties. It
preserves the known A-earlier seed, leaves one A-later seed that recovers
at exact depth 8/unlimited, and introduces no forecast divergence. This
is a second source-level deck closure after Jumbo, conditional on other
decks staying unchanged under both levers. The matched Dragonstorm
A/original CPU premium is 17.05% at alpha 1.26 versus 12.75% at 1.10;
this is not a measured CPU reduction. Dragonstorm's source repair is ahead
of the December 22 check, while CPU, Goblins and coverage remain open.
The December 29 go/rethink date remains a decision target.

The subsequent [fresh all-deck held-out block](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-alpha-bloom-1541000-complete/report.md)
provides the necessary broader check on that source: seven decks improve,
61 tie, and **Hydras is +1** over 1,000 paired seeds per deck. Dragonstorm
improves by two summed turns in this new block, while Goblins ties. All
five A-later games recover in [exact current-source replays](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-alpha-bloom-1541000-recover-complete/report.md),
with no A-only forecast divergence. A same-binary alpha-1.10 control
reproduces Hydras 1541284's slower A result and both arms' digests and
units exactly; the new alpha setting did not create this deficit. This
is a real new held-out **failure of the literal all-deck bar**, despite
the improving Dragonstorm and Jumbo witnesses. It adds Hydras to the
finite-budget residual list alongside published Goblins. Its A/original
CPU ratio is 1.08360 (+8.36%) and search units are +0.12%; no measured
CPU saving exists. To keep the December 29 decision credible, the
Hydras/Goblins residual and a cost path must become bounded by the
December 22 check. Repeatedly finding a new +1 deck in fresh blocks
would argue for rethinking the search integration sooner.

A [focused Hydras action and search trace](../../logs/mana-proto-a/bpcomp1057-depth-guard/hydras1541284-decision-host-complete/report.md)
locates the fresh +1 game's first committed difference. Both arms play
identically through Garruk's turn-six draw; original then casts Nissa,
animates a Forest and attacks for lethal, while A casts two ramp spells
and leaves the opponent at 3 life. Their isolated turn-six search traces
are identical until original alone records a winning Nissa breakpoint
wave. A [same-binary budget and decision census](../../logs/mana-proto-a/bpcomp1057-depth-guard/hydras1541284-wave-budget-probe/report.md)
now identifies finite-budget displacement: turns 1–5 use identical units,
but A's turn-six enumeration charge is **8,324 units higher**, leaving
209 fewer breakpoint-wave units before the 20 ms stop. At 40 ms A finds
the original T6 line and exact digest; at 80 ms the two arms' wave counts
match. This shows the line is reachable, but doubling a deck's budget is
not a cost reduction or a gain-preserving source repair. Hydras remains
open and the CPU case remains unproven. The existing print-only walk check
finds 14,931 model-refused selections above the old scalar bound with zero
emitted plans in this game; an early exact cut is a candidate to measure,
not yet a verified saving.

A [group-aware walk-bound source probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/hydras-group-bound-probe/report.md)
then tested a narrower optimistic capacity calculation based on mutually
exclusive action groups. It preserves the off/on Hydras T7 digest and all
per-turn work counters exactly; the first widened bound remains 21 versus
the original's 12. The extra capacity on this witness comes from actions
that can coexist, so this simple lossless tightening does not repair the
search displacement. The probe remains isolated and default-off. It is a
failed candidate, not another closure.

A [provider-owned Garruk/fetch order probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/hydras-garruk-fetch-order-probe/report.md)
also fails the focused witness: off and on both win T7 with the same per-game
digest and 77,389 units. It changes neither the first turn-six plan sequence
nor the finite-budget outcome. The transient source rule was removed; this
does not count as a Hydras closure or a lower-churn repair.

The fresh block's per-deck CPU receipts localize **2,887,802 of the
5,759,429 ms** A-minus-original premium (50.1%) to six decks: EDF,
Unpredictable Cyclone, Gods, Snow, Accomplished Alchemist and Blood Sun.
Their individual premiums are 552,383, 527,481, 520,581, 435,865,
430,284 and 421,208 ms. This gives the cost work a finite concentration
target, but it does not identify a safe saving yet. The two proven gainers
in that six, EDF and Alchemist, also show why a global suppression of A's
extra work would be a poor shortcut.
Four of those six—Unpredictable Cyclone, Gods, Snow and Blood Sun—have
**zero win-turn changes** across the 1,000 paired seeds each, yet account
for 1,905,135 ms (33.1%) of the whole-block CPU premium. That makes them
good cost-triage targets, not evidence that A's lines can be disabled for
those decks: the sample does not prove the absence of useful lines.

A [per-game CPU-route audit](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-alpha-bloom-1541000-cpu-routes/report.md)
of all 69,000 A lines puts 1,590.4 seconds in the measured A gate against
the 5,759.4-second total premium. Even if that gate time vanished with all
other costs fixed, A would still carry a 6.05% CPU premium. The four
zero-win-change cost decks above account for 1,905.1 seconds of premium
but only 341.0 seconds in the gate; they record 124.07 million prefilter
rebuilds. Repeated prefilter or walk setup is the next CPU target, with a
same-cohort timing and line-preservation check. Optimizing only work timed
inside the gate cannot make the cost case.
A [current PGO Gods profile](../../logs/mana-proto-a/bpcomp1057-depth-guard/gods-cpu-profile-1541804/report.md)
on one exact paired seed puts 9.72% of A's sampled CPU under
`AugmentWalkExtra`; A uses 5.236 versus original's 4.502 CPU seconds for
identical win turn, digest and 90,503 units. This is a concrete optimization
target, not a measured block-wide saving.
The [walk-capacity census](../../logs/mana-proto-a/bpcomp1057-depth-guard/walk-capacity-census-1541-sample/report.md)
then tested the apparent cheap exit. In ten spaced Gods seeds, all 151,302
walk calls have zero candidate contribution, but 221 still widen from the
board; in ten Blood Sun seeds, all 93,659 have zero candidate contribution,
but 13,998 widen from the board. Hydras' losing seed and one EDF A-earlier
seed have thousands and hundreds of positive candidate contributions,
respectively. All 25 focused game rows match the published population.
A candidate-only skip would discard board-only capacity, so it is rejected
without a proof that those positions are useless. No CPU saving or quality
closure follows. The earlier isolated [Gods StepKey batching probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/gods-stepkey-batch-rejected-complete/report.md)
also failed to show a reliable end-to-end CPU saving. The December 22 cost gate
remains open.

A [matched PGO sample of Blood Sun, Gods and Cyclone](../../logs/mana-proto-a/bpcomp1057-depth-guard/cpu-three-deck-profile-1541-sample/report.md)
now checks ten preselected seeds per deck in both arms with the full fresh
block flags. All 60 raw game rows match that block. The A walk helper's
inclusive sampled CPU is 0.89%, 1.44% and 2.56% respectively, against
ten-seed A CPU premiums of 3.25%, 2.55% and 18.74%. Cyclone's A `AskImpl`
tree adds 2.05% of its sampled CPU; even treating both trees as removable
would leave most of this sample's premium. Its print-only funnel run has
fewer A entered subsets and projected odometer positions, so a broader
candidate walk is not the demonstrated Cyclone cost explanation here.
These ten seeds are too small to forecast deck CPU, especially for Gods;
they rule out presenting a walk-only shortcut as a sufficient cost plan.
No cost reduction has been measured, and the December 22 gate remains open.

The December 22 EDF mirror check and source-level deck closure are now
complete: the [matching fixed-source six-block Jumbo replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-candidate-combined-six-complete/report.md)
changes only 1533316 T5→T4 among 6,000 A games and moves Jumbo's published
sum from +1 to 0, with no new later game. A separate fresh full 69-deck
block still has three net-worse decks, and the published pooled Dragonstorm
and Goblins deficits remain. The [coverage inventory](mana-proto-a-coverage-inventory-2026-12-16.md)
lists the selected reports by deck and the heavy/capped unknowns. The
current-source rerun completed the same 66-deck cohort: all prior
non-cap selected counts are unchanged, and repeated Blood Sun reports
raise `CAPPED` from 14 to 21 per arm. The observed coverage list has not
shrunk. A [Merfolk per-game screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/merfolk-current-coverage-wins-complete/report.md)
now places all 52 oracle gaps per arm in one T5-winning game: 48 occur at
T5 and cannot improve that game's win turn from those decisions. A
[current-source structural replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/merfolk-current-t4-objective/report.md)
matches the archived forced-line board, opponent life and next draws for
the four T4 oracle gaps and one T4 apply drop. Its eight-damage T4 upper
bound against 17 life makes these five reports **no earlier objective gain
in that sampled position**; their payment and board disagreements remain
open. A [four-seed Mirrorwing ablation](../../logs/mana-proto-a/bpcomp1057-depth-guard/mirrorwing-fresh-hold-cause-complete/report.md)
pins all 18 shared enumeration gaps per arm to the existing fresh
Treasure hold. Releasing that hold removes the reports but leaves the
four shipped-setting win turns and digests exact; turning off total-mana
pruning alone leaves the reports. All four also retain their win turns
and digests at exact depth 8/budget 0 under the broad hold release.
Their individual earlier-win potential remains
unproved. Thus the selected list is better classified, but its useful
residual and underlying payment disagreements are not closed. The
mirror's PGO-to-published-Release CPU ratio does not measure its source
cost; the earlier same-binary EDF comparison found no reliable CPU
saving. There is still no measured CPU reduction; the fresh combined-source
block has a descriptive 9.45% A/original premium under partial co-load.
An isolated `StepKey` batching probe on the exact Gods slice preserves all
200 A-side game results but has no reliable CPU saving; its four-pass
CPU variation exceeds the apparent gain. That hotspot alone does not
provide the measured CPU reduction path required at the December 22 check.

A [matched seven-block Dragonstorm PGO screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm-bloom-pgo-seven-complete/report.md)
tests an isolated, provider-only turn-one Bloom ordering change in both
arms. It repairs one A-later game and preserves the known A earlier game;
both remaining A deficits recover at depth 8/unlimited. The fresh block
ties, but across the six published blocks A is still **+2 summed turns**
versus the matching original arm. Its Dragonstorm CPU is +12.9% over
those blocks. This is a useful witness repair, but it has not closed
Dragonstorm as a net-worse deck, reduced the three-deck failure count,
or established a lower-churn repair process. The later Jumbo replay,
rather than this Dragonstorm probe, satisfies the December 22 source
closure checkpoint.

A subsequent [single-Apex gate-bound probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm-apex-gate-bound-four-complete/report.md)
made original and A agree on all four changed Dragonstorm seeds, but lost
the original turn-4 line on 1525413 and turn-7 line on 1534904 under the
shipped 20 ms budget. It is rejected. This is another concrete example of
the remaining churn: fixing a known false gate refusal can still displace
useful finite-budget search, so equality between arms is not convergence.
The published Dragonstorm deficit and adoption hold remain open.

An isolated [lookahead start-gate alpha probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/la-alpha-four-complete/report.md)
permits a deeper complete lookahead pass at alpha 1.26. It repairs the
known A loss at Dragonstorm 1534904 to the original T7 digest while
preserving the other three changed Dragonstorm seed rows in both arms.
A [same-binary PGO screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/la-alpha-changed210-complete/report.md)
then reproduces the current combined-candidate baseline on all 210
published changed A games at default alpha 1.10. At 1.26, only that
Dragonstorm loss improves; no known A win gets later, no same-turn
digest changes, and no forecast divergence appears. Bruna 1525724
keeps its T6 digest but spends 8,353 more deterministic units. This is
the first gain-preserving known-witness repair of a remaining
Dragonstorm mechanism, but it has not yet closed the deck on pooled
seeds or shown a CPU saving. A matched pooled Dragonstorm comparison,
including the previously tested Bloom ordering, was the next gate.
That [matched seven-block comparison](../../logs/mana-proto-a/bpcomp1057-depth-guard/la-bloom-seven-complete/report.md)
is now complete on one PGO+LTO binary. The alpha-1.10 control exactly
reproduces the previous Bloom archive across all 14,000 game rows.
Alpha 1.26 changes only one win turn among 14,000 game rows and moves
Dragonstorm's published pooled A-minus-original sum from +2 to 0.
The seventh Dragonstorm block stays tied. The one remaining A-later game
recovers at depth 8/budget 0. A later [new full 69-deck block](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-alpha-bloom-1541000-complete/report.md)
shows Dragonstorm −2 and Goblins 0, but Hydras +1. Thus the targeted
Dragonstorm repair survives fresh sampling; the overall candidate still
fails the all-deck gate and has higher CPU cost.

## Quality evidence

| Population | Play setting | Decks better / tie / worse | A earlier / later / recovered / lost | Failing deck |
|---|---|---:|---:|---|
| [Fresh 1524000](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-complete/report.md) | Shipped profiles | 5 / 64 / 0 | 35 / 6 / 1 / 0 | None in this block |
| [Fresh 1525000](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-1525000-complete/report.md) | Jumbo comparison-only 24 ms; others shipped | **4 / 64 / 1** | 37 / 10 / 0 / 0 | **Dragonstorm +2** summed turns |
| [Fresh 1526000](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-1526000-complete/report.md) | Same comparison-only settings | **3 / 65 / 1** | 15 / 5 / 0 / 0 | **Goblins +1** summed turn |
| [Fresh 1532000](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1532000-complete/report.md) | Shipped profiles | 6 / 63 / 0 | 27 / 2 / 1 / 0 | None in this block |
| [Fresh 1533000](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1533000-complete/report.md) | Shipped profiles | **3 / 64 / 2** | 28 / 9 / 0 / 1 | **Alchemist +1; Jumbo +1** summed turn |
| [Fresh 1534000](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1534000-complete/report.md) | Shipped profiles | **6 / 62 / 1** | 28 / 4 / 0 / 1 | **Dragonstorm +1** summed turn |

The isolated [EDF mirror all-deck screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf-mirror-all69-1534000-complete/report.md)
replays the sixth population's 69,000 A games and matching original-arm
EDF 1,000 games with the mirror enabled. Its archive verifier checks
every raw game row and the depth-8 receipts. All 68 non-EDF decks have
identical win turns, digests, search units and fingerprints to the
published A source. EDF improves 1534977 T4→T3 and has 46 changed
digests and unit rows, 44 changed fingerprints, and no other win-turn
change. The original EDF arm changes no win turn. Against matching arms,
the sixth block remains 6 better / 62 tied / 1 worse (Dragonstorm +1);
its four A-later games all recover at exact depth 8/budget 0. The
[matching original EDF six-block control](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf-mirror-original-six-complete/report.md)
finds one original-arm gain, 1526339, so the mirror-on pooled EDF
advantage is −22 rather than the mirror-on A versus original-off −23.
Its five later games are exactly the five archived recoveries. These
are same-seed source comparisons, not a new held-out population.

The fourth full population uses **all shipped play profiles**. Its complete
archive verifies 13,800 jobs and 138,000 games, including Jumbo Cactuar at
20 ms. Its 26 forecast-divergence lines cover 13 games in both arms, with
none A-only or original-only. The two A-later Accomplished Alchemist games
recover under exact candidate depth-8/unlimited replays, as reconciled by
the [all-deck checker](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1532000-recover/all-deck-summary/report.md).

Each complete population is 69 decks × 1,000 paired fresh seeds per arm.
Across these four non-overlapping blocks, eight decks improve, 59 tie and
two worsen on summed turns over 4,000 seeds per deck: Elves −63,
EldraziDisplacerFlicker −15, Bruna −7, AccomplishedAlchemist −6,
NivMizzetCombo −3, and Fungus, TreasureHunt and UnpredictableCyclone −1
each; **Dragonstorm +2** and **Goblins +1**. This pooled count mixes
Jumbo's shipped 20 ms setting in the first and fourth blocks with
comparison-only 24 ms in the middle two; Jumbo is tied in all four. The
two failing decks use their shipped budgets in every block.

The fifth complete population adds 138,000 games with all shipped profiles,
including Jumbo at 20 ms. Its 14 forecast-divergence lines cover seven games
in both arms, with none A-only or original-only. It has 28 A-earlier games,
nine A-later games and one A-lost game. Alchemist and Jumbo each finish one
summed turn worse in their 1,000 paired seeds; all other decks are net tied
or better. Across the five complete populations, eight decks improve, 58
tie and **three worsen** on 5,000 paired seeds per deck: Dragonstorm +2,
Goblins +1 and Jumbo +1. Elves improves by 80 summed turns, EDF by 16,
Bruna by seven and Alchemist by five. The middle two populations used
Jumbo's comparison-only 24 ms setting, so Jumbo's pooled five-block number
is mixed-budget evidence; the fifth block itself uses shipped 20 ms.
All ten fifth-block later/lost games have archived exact candidate
depth-8/unlimited recoveries, reconciled against the complete population by
the [all-deck checker](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1533000-recover/all-deck-summary/report.md).

A separate [fresh 5,000-seed paired remeasure](../../logs/mana-proto-a/bpcomp1057-depth-guard/failing-decks-fresh-1527000-complete/report.md)
of Dragonstorm and Goblins uses the same candidate and each deck's shipped
play settings. Both decks are net **0** in that block, with no A-earlier or
A-later game among its 10,000 paired seeds. The [all-later checker](../../logs/mana-proto-a/bpcomp1057-depth-guard/failing-decks-fresh-1527000-recover/all-deck-summary/report.md)
verifies the complete block and finds no new depth-8 replay to run. Across
the five complete populations and this focused block, each deck has
**10,000** non-overlapping paired seeds: **Dragonstorm remains
+2 and Goblins +1** in summed turns. Their budgets are unchanged across
these blocks. The two fresh remeasures show that the deficits are rare;
neither meets the literal net-≤0 per-deck gate.

The 1524000 candidate's clean deck count does not erase the separate
[5,000-seed matched Jumbo result](../../logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-i137five-complete/report.md):
at its shipped 20 ms profile, Jumbo is +2 under A with no offsetting earlier
game. Raising both arms to 24 ms makes those 5,000 seeds net tied, but
[one seed](../../logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-b24-complete/report.md)
worsens from turn 4 to turn 5 in **both** arms. The shipped profile is unchanged.

The composite change itself exposes an additional Dragonstorm turn-4 line to
the original arm at seed 1525305 while A stays turn 5; its other later seed
1525413 already lost under frozen i137. The [explicit flag ablation](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm-frozen-ablation-complete/report.md)
isolates the first change to `MTG_BP_DEV_SEQ_ALL=1`. A higher Dragonstorm budget
does not give a clean fix: at 32–80 ms both arms lose the turn-4 line at
1525305, even though A catches up at 1525413. The
[budget grid](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm-budget-grid-complete/report.md)
retains every exact row.

The third population's complete Goblins deck is original mean 3.718 and A
mean 3.719, one later game and no earlier offset. Frozen i137 reproduces the
same win turns and digests, so this deficit predates the composite change.
That game recovers at depth 8. A focused [60–200 ms grid](../../logs/mana-proto-a/bpcomp1057-depth-guard/goblins-budget-grid-complete/report.md)
is nonmonotonic: A wins turn 3 at 80 and 200 ms, but turn 4 at 60 and 120 ms.
It does not justify changing the deck's profile.

A subsequent [turn-two search ledger and flag ablation](../../logs/mana-proto-a/bpcomp1057-depth-guard/goblins1526322-budget-host-complete/report.md)
locates this seed's budget failure. The original's second-main depth-two
pass reaches a turn-three tail with 47,400 of 54,000 decision units; A
reaches 54,002 units before that tail. Its corresponding pass charges
51,118 enumeration visits versus 44,054 original, with different search
progress. Core augmentation alone drives this result: turning it off
restores T3, while individually disabling each of six support flags
leaves A at T4. This is a diagnosis, not a source repair or evidence
that a Goblins-specific prune would preserve all useful A lines.

Three subsequent [default-off focused probes](../../logs/mana-proto-a/bpcomp1057-depth-guard/goblins1526322-three-probes-complete/report.md)
do not repair the seed. A group-aware capacity bound is inert because
all 380 turn-two enumeration calls have singleton choice groups. Moving
Pashalik Mons plans back changes original search work but leaves A T4;
moving Skirk Prospector plans forward changes neither game row. The
print-only model trace identifies **71 A-only unbounded walk ceilings**,
all caused by `Skirk Prospector`'s conservative `in-line sacrifice outlet
not built` fallback. A lossless split that retains the unbounded path for
plans containing Skirk while bounding plans that omit it is now the
specific design hypothesis. A [three-mode exact replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/goblins1526322-safe-walk-rejected/report.md)
then tests it in isolated default-off source. Verify mode traces at
least 304 safe-only selections above their finite bound and zero
emitted-plan violations. Enabled mode leaves the A T4 result, digest,
deterministic units, T2 budget use and 51,118 charged visits exact.
This rejects the proposed split as a Goblins budget repair on the known
witness; it has no proven pooled CPU benefit. No source repair or Goblins
deck closure has been demonstrated, and the December 22 checkpoint
remains open.

A [per-enumeration attribution](../../logs/mana-proto-a/bpcomp1057-depth-guard/goblins1526322-projected-enum-attribution/report.md)
then locates the remaining 7,064 billed-visit gap in projected turn-three
continuations: original bills 44,054; A generates 81,854 raw visits,
credits 30,736 no-plan visits, and bills 51,118. Turn-two-state
canon-wave enumerations bill 31 in each arm. The capped searches reach
different projected states, so this is not a pool of known duplicate
work. Exact continuation keys repeat within each arm, but the existing
whole-game re-enumeration census classifies most repeats as budget-read
and unstorable, with zero cache clears. This makes budget-safe
continuation reuse or search scheduling the next design question. It
also strengthens the case for the December 22 convergence gate: the
remaining Goblins issue has not reduced to a cheap local bound fix.
The comparison-only free-hit cache mode restores A T3 on this seed,
while the cost-replay mode leaves it T4. Existing cross-deck evidence
rejects free-hit pricing as cache-residency-dependent and cost replay
as overcharging warm hits; the one-game ablation is a direction signal,
not an adoption candidate.

An [exact charged-repeat audit](../../logs/mana-proto-a/bpcomp1057-depth-guard/goblins1526322-charged-repeat-audit/report.md)
now finds that all 7,290 A-side and 7,949 original-side `why=0x230`
same-key repeats reproduce the first complete plan list exactly; the
probe skips no eligible list or key and preserves both baseline game
rows and units. This supports separating state-dependent list reuse
from budget-dependent charging as a focused **CPU** experiment. Exact
charge replay would leave the A T4 quality loss; a search-schedule or
repricing repair remains necessary. This does not change the December 22
closure count.

A [deterministic once-per-key pricing probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/goblins1526322-once-price-probe/report.md)
recovers Goblins 1526322 T3 at both normal and 1 KB plan-cache caps,
with identical win digests and units across caps. It prices a repeated
exact key once per game while still deriving the list; it does not
demonstrate CPU savings. The [corrected 210-game changed-win-turn
screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/once-price-changed210/report.md)
then rejects the global rule: under the current combined candidate's
flags, 14 selected A games move earlier but the known EDF 1525080 gain
moves T7→T8. An [EDF exact-list control](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf1525080-once-price-cause/report.md)
finds all 83 eligible same-key repeats list-identical in the flag-off
game, so list stability cannot serve as a simple safety condition for
repricing. This is another gain-displacing finite-budget repair attempt,
not a deck closure. The December 22 quality and CPU gates remain open.

A [Jumbo 1533316 augmentation ablation and scoped-work trace](../../logs/mana-proto-a/bpcomp1057-depth-guard/jumbo1533316-augment-work-attribution/report.md)
now identifies another finite-budget mechanism. Turning off only core
augmentation restores the original T4, digest and 5,610 units; A stays T5
with 19,520 units. On the same T1 decision, A's depth-4 pass costs 17,783
versus 5,375 units, of which enumeration charge is 17,530 versus 5,036.
Matching projected-state candidate lists expand from 128 to 2,104 visits
at one T3 state and from 411 to 1,199 at one T4 state. The existing
added-behind ordering lever leaves this witness unchanged. This is a
specific search-work source for Jumbo's loss. At that stage no
line-preserving source repair or Jumbo deck closure had been demonstrated;
the fixed-source six-block replay below supplies that closure.

An [isolated haste-pair split on the simplified review branch and seven-block PGO screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/haste-split-seven-complete/report.md)
repairs two Jumbo 20 ms losses (1519021 and 1533316) on that branch without
changing any other win turn among 7,000 matched seeds. Its 69-deck,
1,380-game verification mode reports zero emitted-plan violations; the
same-seed enabled screen changes only two Jumbo unit rows and no game
row. This is a real partial source repair: Jumbo's seven-block shipped
sum moves from +3 to **+1**, with 1520125 still later. The cut shows 2.07% more A thread CPU versus a sequential same-binary
A-only control on Jumbo, even though it reduces deterministic units 2.59%;
that small CPU difference can include drift. A comparison-only 24 ms
budget ties all seven Jumbo blocks but costs 24.6% more A CPU than the
matching original arm. That budget already tied the known witness without
the source cut, so it is a profile-budget alternative, not a source-level
deck closure. These seven blocks use the simplified hard composite scope from review
commit `c1de990b1`, not the published fixed candidate at `841e0598e`; they
cannot be pooled with its six blocks. A candidate-source probe found the
same two focused witness repairs. The new 1536000 full 69-deck run on the simplified
branch finds 7 better / 60 tied / 2 worse decks and 9.34% more A CPU;
[its report](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-hasteship-1536000-complete/report.md)
records the branch mismatch explicitly. That result is not an adoption
comparison for the published fixed candidate.

The [fixed-candidate combined repair control](../../logs/mana-proto-a/bpcomp1057-depth-guard/candidate-combined-focused-complete/report.md)
starts from published source `841e0598e` and enables both default-off
repairs in one PGO binary. Its flags-off 84-game control reproduces the
known losses. Flags-on changes exactly three win turns, all A improvements:
Jumbo 1519021 and 1533316 T5→T4 and EDF 1534977 T4→T3. The 1,380-game
69-deck verification/enable comparison changes no win turn or digest and
reports zero emitted-plan violations. The matching six-block Jumbo replay
below completes the December 22 deck-closure item.

The [fresh complete 1536000–1536999 population on that combined source](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-candidate-combined-1536000-complete/report.md)
passes independent reconciliation of all 13,800 jobs and 138,000 raw game
rows. It has **5 better / 61 tied / 3 worse** decks: Alchemist, Hinata and
Mazes End are each +1 summed turn. A is earlier in 26 games and later in
six, with A/original paired thread CPU **1.09453**. All 13 forecast-
divergence seeds occur in both arms. A same-binary flags-off replay of the
six later games reproduces their win turns, digests and units exactly,
so neither new repair caused these losses. [All six later games](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-candidate-combined-1536000-recover-all-six-complete/report.md)
now have exact candidate-source depth-8/unlimited recoveries. The last,
Alchemist 1536753, took about 69.6 wall minutes and 60.4 million search
units to win T5, matching the original play turn. This is
fresh evidence of useful gains and low *incremental* churn from the two
repairs, but it is not a lower failure count for the complete design.
The December 29 at-most-one-net-worse-deck checkpoint remains at risk.
The [paired action traces](../../logs/mana-proto-a/bpcomp1057-depth-guard/fresh-candidate-1536000-later-traces-complete/report.md)
reproduce all 12 published raw game rows and locate the first realized
differences: Maze at T4, Hinata at T6, and Alchemist at T2–T5 across four
seeds. They narrow the decisions to investigate but do not identify one
common fix.
That fresh block uses 69,612.7 s original and 76,193.2 s A thread CPU,
an extra 6,580.5 s. EDF (+861 s), Alchemist (+528 s), Cyclone (+526 s),
Gods (+513 s) and Blood Sun (+446 s) account for about 44% of the extra
CPU. Gods and Blood Sun have essentially unchanged deterministic search
units, so simply raising budgets or reducing billed units will not explain
their overhead. The run had partial small-lane co-load, and these are
descriptive deck costs, not isolated source-site measurements. A safe CPU
path remains unproved.
An exact [200-seed Gods PGO profile](../../logs/mana-proto-a/bpcomp1057-depth-guard/gods-current-cpu-profile-complete/report.md)
matches all 40 published job results and search units; A uses 8.58% more
thread CPU and 7.65% more sampled user cycles on that slice. `StepKey` and
`AugBuildCand` plus their string construction are concrete A-side
hotspots even though the deck's result barely changes. This is a narrow
attribution, not a verified source optimization or a 69-deck CPU estimate.
An [isolated `StepKey` batching probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/gods-stepkey-batch-rejected-complete/report.md)
replays the same 200 Gods A-side seeds in four alternating PGO passes.
Every job's win average, digest and units match the published candidate.
The variant/base mean CPU ratio is 0.99268, but base passes vary by 4.52%.
Paired retired instructions fall 1.03% while paired user+system CPU rises
1.97%. This is insufficient evidence of an end-to-end saving and too
small to resolve the candidate's Gods cost premium. The variant is
rejected and remains outside the composite candidate; CPU cost is open.

The [matching six-block Jumbo source replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-candidate-combined-six-complete/report.md)
compares all 6,000 A game rows to the published fixed candidate and its
matching original arm. Only 1533316 changes win turn, A T5→T4; no new
later game appears. Jumbo's published pooled sum is therefore **0** rather
than +1, and A deterministic units fall 2.48%. This is one genuine
source-level deck closure with no observed new Jumbo loss. Dragonstorm
and Goblins remain the two net-worse decks on the published six blocks;
the fresh Hinata and Mazes End +1 results add separate quality work.
The [current-source complete unit suite](../../logs/mana-proto-a/bpcomp1057-depth-guard/candidate-combined-unit-complete/report.md)
passes 4,867 cases and 3,858,795 assertions.

The archived per-game telemetry gives original/A thread CPU of
12.595/10.735 s for Dragonstorm 1525305, 7.771/24.680 s for Dragonstorm
1525413, and 2.119/2.236 s for Goblins 1526322. The first A-later game uses
less aggregate CPU under A, so a deck-wide CPU ratio cannot explain each
finite-budget loss by itself. These whole-game totals do not identify the
decision where the winning line was displaced. The raw records are in the
[second](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-1525000-complete/batch.err.gz)
and [third](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-1526000-complete/batch.err.gz)
population engine streams.

The [six paired play traces](../../logs/mana-proto-a/bpcomp1057-depth-guard/failing-play-traces-complete/report.md)
reproduce all three later games with the exact published win turns, digests
and search units, and emit no forecast divergence. They locate the first
action differences: at Dragonstorm 1525305, the original plays Sandstone
Needle on turn 3 and wins turn 4, while A plays Mercadian Bazaar and waits
until turn 5; at Dragonstorm 1525413, both play Mountain on turn 4, but the
original starts with Apex of Power and wins that turn while A starts with
Pyretic Ritual and wins turn 5; at Goblins 1526322, A casts Pashalik Mons in
turn-2 second main, while the original passes there and wins with a turn-3
Matron/Muxus line. The trace pinpoints where the realized plays diverge,
but it does not identify which search or payment decision caused each choice.

The [exact turn-one Dragonstorm 1525413 traces](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1525413-turn1-host-complete/report.md)
locate an earlier search divergence behind its turn-four action difference.
All six diagnostic raw game rows reproduce the published original T4/A T5
turns, digests and units. The original value-play leafless depth-4 pass
completes in 14,293 units and projects T4 from `Dwarven Hold` plus two
`Lotus Bloom` suspends. A's depth-4 pass spends 17,279 units, reaches the
18,000-unit decision limit and is **rolled back** (`P4` status 1); it
commits depth 2. An earlier reading incorrectly called A's pass complete.
The [path and work ledger](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1525413-budget-path-complete/report.md)
shows that A stops after the first two turn-one root plans, before the
original third plan that leads to T4. A charges 13,623 breakpoint-wave
units in that aborted pass, against 9,727 in the original complete pass.
The top-level `SolveWithLookahead` trace emits nothing at turn one; the
value-play leafless search is the relevant host. This is a finite-budget
search-work issue. It does not yet identify a safe way to save the work
without losing useful A lines elsewhere.
An [isolated wave-drop cross-tab](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1525413-wave-drop-complete/report.md)
finds that most additional A duplicate states in this game's turn-four
depth-one wave nodes follow **no failed cast payment** (8,487 of 10,544
extra duplicates). A payment-only prune therefore reaches a minority of
the observed extra work. Those are whole-game counts, not a measured
turn-one-pass saving or a proposed source fix.

The two later full-population deficit examples now have [paired action
traces](../../logs/mana-proto-a/bpcomp1057-depth-guard/failing-play-traces-next-complete/report.md)
that reproduce all four published game rows. Dragonstorm 1534904 first
diverges on turn 2: original plays Unclaimed Territory, while A plays
Mountain, Rite of Flame and Ruby Medallion; original wins T7 and A
loses. Jumbo 1533316 first diverges on turn 1: original plays Forest
and Utopia Sprawl, while A plays Forest only; original wins T4 and A
T5. Both pairs have identical opening hands and no forecast divergence.
The traces locate finite-budget decisions but do not yet explain why
search selected them. The exact depth-8 recoveries and the per-deck
quality deficits remain as reported.

A [separate turn-1 Jumbo search trace](../../logs/mana-proto-a/bpcomp1057-depth-guard/jumbo1533316-fsw-t1-complete/report.md)
narrows seed 1533316: both arms consider `Forest → Utopia Sprawl`.
Original finds a T4 tail from it at depth 4; A's depth-4 pass reports
no win there, then its depth-1 fallback scores Sprawl T6 versus Forest
alone T5. This explains the selected turn-1 action but does not yet
identify the deeper finite-budget cost or branch that makes A miss T4.
For Dragonstorm 1534904, [separate turn-2 search print traces](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1534904-fsw-t2-complete/report.md)
are identical across arms (156 rows), including both the Territory and
Medallion plans and no winning tail. A [follow-up fallback diagnosis](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1534904-fallback-gate-complete/report.md)
finds the decision point: the original completes turn-2 lookahead
rollout depth 4 and finds the T7 Territory line, while A's start gate
stops after depth 3 and selects Mountain → Rite of Flame → Ruby
Medallion from the no-win tie. Separate uncontended census controls
reproduce the published rows and put the full-search root at 1,832
units in both arms; the fallback roots use 24,594 original and 6,843 A
units. At a comparison-only 24 ms budget both arms win T7 on this seed,
but the earlier two Dragonstorm deficits remain at 24 ms. At 32–80 ms
the original T4 line at 1525305 is lost in both arms, so a simple
deck-wide budget increase has no adoption case.

An [isolated print-only fallback pass probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1534904-la-pass-cost-complete/report.md)
reproduces the same original T7 and A loss with the probe on, and the
same A loss with it off. At the shipped 20 ms setting, original's
turn-2 fallback spends 6,357 units through depth 3 and estimates
depth 4 at 11,598.33 units against a 12,807.30 start gate; it enters,
spends 18,237 units and finds the T7 Territory line. A spends 6,843
units through depth 3 and estimates depth 4 at 14,037.52 against a
12,272.70 gate, so it skips that pass. A's extra 21 units at depth 2
and 465 at depth 3 are amplified by the `previous_cost² / prior_cost`
estimate. A comparison-only 24 ms control raises the gate to 16,232.70,
enters depth 4, and reproduces the T7 Territory line. These controls
identify the threshold crossing; they do not establish that A's extra
work can safely be removed or support a deck-wide budget increase.

A [ten-control flag ablation](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1534904-la-flag-ablation-complete/report.md)
pins this seed's extra depth-2/3 work to core
`MTG_MANA_SOLVER_AUGMENT`: turning it off exactly restores the original
pass costs, digest and T7 result, while toggling each of the six
companion flags leaves the gate crossing and loss unchanged. This
identifies the responsible feature for this seed, not which work inside
it can safely be saved.

A [per-candidate fallback trace](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1534904-la-candidate-cost-complete/report.md)
reconciles all 486 extra units: A adds 7 units in each of three pass
candidates at depth 2 and 142, 151 and 172 units in those candidates
at depth 3. The Medallion candidate costs one unit in both arms. These
pass plans may carry different land choices that the current plan
description omits; the nested source of the extra work remains open.

A [scalar walk-widening ablation](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1534904-walk-extra-ablation-complete/report.md)
pinpoints this seed's cause more closely. With core augmentation still
enabled, disabling only its optimistic walk widening restores the
original T7 game row, digest, and depth-2/3 candidate costs. A's
payment gate still makes 7,231 queries and refuses every one; under
the published A arm it makes 6,406 queries and also admits none. The
walk widening creates this finite-budget loss without a positive A
payment admission on this seed. Disabling it generally could remove
resource-funded lines, so this comparison is not a candidate fix.
The [four changed Dragonstorm seeds](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm-walk-extra-four-changed-complete/report.md)
make that tradeoff concrete: walk widening off exactly restores the
original row on all three A-later/lost seeds, but it also removes A's
turn-4 win at 1534607 and returns to original turn 5. A narrower
bound must retain that useful line. These four controls do not measure
the full 6,000-seed off-arm result.
An [exact-gate suspension ablation](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm-walk-gate-four-complete/report.md)
separates the widening effects on all four changed seeds. Keeping the
selection-exact mana gate active while leaving the widened odometer
enabled yields the original turn, digest and unit row for all four;
default and explicit-on arms retain the published A rows. Per-game
payment stats show zero A pay admits throughout. The gain and the
deficits arise from suspending this gate, so keeping it wholesale also
loses the useful T4 line. A selective gate would need to distinguish
that line from the wasted work.
The exact gate's [verification probe and narrow Apex exception](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm-apex-gate-four-complete/report.md)
locate a concrete blind spot. On seed 1534607, verification evaluates
refused selections and finds 804 that emit plans; printed examples
combine Ruby Medallion and Apex of Power. The original arm then wins
T4 too. A comparison-only exception for a hand-cast impulse mana spell
retains that T4 win with the gate active, while the three known later
Dragonstorm seeds match the original win turn. A follow-up
[PGO replay of every published turn change](../../logs/mana-proto-a/bpcomp1057-depth-guard/apex-gate-all-changed-complete/report.md)
shows why this global gate rule cannot be adopted: the default arm
reproduces all 210 A rows, but keeping the gate with the Apex exception
removes 20 A-earlier wins, including 19 on Elves, while repairing eight
A-later/lost games. Both arms exit 0 with no forecast divergence. The
replay does not include the 69-deck tied rows, and its serial CPU totals
are not a full-population cost comparison. The variant is rejected as a
general mitigation; the fixed candidate and HOLD recommendation remain.
An [emission-stage gate rescue probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/emit-gate-pay-focused-complete/report.md)
then kept A's widened odometer and asked A to rescue selections the old
gate would refuse. On ten exact changed seeds, applying only the gate's
selection-exact check changes no game row. Applying its total bound
repairs two Dragonstorm deficits and retains three sampled Elves gains,
but Dragonstorm 1525413 remains T5 and EDF 1525080 loses A's T7 gain
(T8). This focused counterexample rejects the probe before a broad run.

The fifth shipped-settings 69-deck block completed on unused seeds
1533000–1533999. Jumbo Cactuar and Accomplished Alchemist are each
**+1** summed turn on their complete 1,000 paired seeds.
Jumbo's sole later game, seed 1533316, has an
[exact candidate depth-8/unlimited replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1533000-recover/JumboCactuar-1533316/result.json)
that exits 0 and recovers turn 4 with no forecast divergence. Alchemist has
seven later games; its seed 1533165 likewise
[recovers turn 5](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1533000-recover/AccomplishedAlchemist-1533165/result.json)
in an exact replay with exit 0 and no divergence. Its other six later games
also [recover by the original turn](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1533000-recover/AccomplishedAlchemist-pool6/report.md)
in one pinned depth-8 batch with engine exit 0 and no divergence. All eight
Alchemist/Jumbo later games recover. The completed population has two more
EDF later/lost games at 1533865 and 1533883. Their pinned pooled
[depth-8 batch](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1533000-recover/EldraziDisplacerFlicker-pool2/report.md)
exited 0 with no forecast divergence: the original's play turn 8 versus A's
play loss becomes an A turn-7 win, and the original turn 4 versus A turn 5
becomes an A turn-4 win. The final all-deck checker verifies all ten
recoveries against the published paired play rows and receipts.
An [independent complete-deck checker](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1533000-recover/interim-complete-decks/report.md)
reconciles all 1,000 paired seeds for each of Jumbo and Alchemist with the
eight archived depth-8 receipts. Both decks still fail the per-deck rule.

The sixth shipped-settings population completed on unused seeds
1534000–1534999 with engine and analyzer exit 0. Its
[13-file verified archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1534000-complete/report.md)
contains all 13,800 jobs and 138,000 games. Six decks improve, 62 tie and
Dragonstorm is **+1 summed turn** under A. Dragonstorm has one earlier
game, seed 1534607, and one A-lost game, seed 1534904, where the original
wins turn 7. The lost game [recovers turn 7](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1534000-recover/Dragonstorm-1534904/result.json)
at depth 8/unlimited. All 16 forecast-divergence lines occur in both arms
across eight games; none are A-only. Within-run A/original thread CPU is
1.06491. Across all six full blocks, nine decks improve, 57 tie and
**three worsen** over 6,000 paired seeds per deck: Dragonstorm +3,
Goblins +1 and Jumbo +1 summed turns. The middle two blocks used Jumbo's
comparison-only 24 ms setting; the other four used its shipped 20 ms.
Pooled CPU is 615,672.0 s original and 658,129.1 s A, ratio 1.06896;
this measures within-run A/original cost, not the causal CPU cost of the
composite change.

EDF is net **−5** in the sixth block, but its
[1534977 A replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1534000-recover/EldraziDisplacerFlicker-1534977/result.json)
fails the recovery rule: the original play run wins turn 3, while A wins
turn 4 at play settings **and** at depth 8/unlimited. The exact candidate
replay exited 0 with no forecast divergence, so this is a terminal
unrecovered result. A pinned [original-arm depth-8 control](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf1534977-old-d8-control/result.json)
on the same candidate binary and shared flags still wins turn 3, with the
same digest as its original play run. Both replay archives have eight
rechecked SHA-256 files. EDF 1534798, the sixth block's other EDF later
game, [recovers turn 4](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1534000-recover/EldraziDisplacerFlicker-1534798/result.json).
The [sixth all-deck checker](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1534000-recover/all-deck-summary/report.md)
recomputed later/lost outcomes across all 69,000 paired seeds and verified
every replay's SHA-256 receipt and play row. Four of five recover; EDF
1534977 does not. This independently holds adoption regardless of EDF's
net improvement.

The [pinned ablation archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf1534977-ablation-complete/report.md)
attributes this exact failure to A's augmentation switch: turning it off
restores the original turn-3 win and digest, while toggling six other A
support flags individually leaves turn 4. Turning either or both composite
breakpoint flags off also leaves the exact turn-4 row. The frozen i137
pre-composite binary reproduces that row, so this failure predates the
composite change. The turn-2 search trace enumerates a Wastes → Cloud →
Emiel plan under A, but the realized line plays Hub and delays Emiel.
The [pinned mechanism probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf1534977-mechanism-complete/report.md)
locates the missing projection. Both arms' single-main search sees a
verified turn-4 win at pass 4 and stops, although real execution of the
original Wastes line goes off on turn 3 in the executor's empty post-combat
pass. The search omits that empty pass, so its turn-3 go-off does not rank
the Wastes line. A full searched second main (`MTG_EDF_M2=1`) makes the
same pinned A seed choose Wastes and win turn 3 in 417 search units; A's
current turn-4 result takes 4,751 units. This is a one-seed mechanism
control, not a proposed default: the EDF design record preserves the
user's instruction against searching an extra main, and the full-main
budgeted experiment previously regressed another seed. The existing EDF
combo-rule search query and the game line cache controls do not change this
seed. A single-main mirror of the executor's empty pass remains experimental
and is not part of the candidate or the adoption verdict.

An [isolated 12-line mirror probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf1534977-empty-m2-mirror-complete/report.md)
now tests that narrower path, default OFF on its private source branch.
On the same pinned depth-8 seed, flag OFF reproduces both controls exactly;
flag ON makes A select the original Wastes line, win turn 3 with the
original digest, and finish with no forecast divergence. Search finds the
turn-3 line at pass 3 in 145 units versus 4,751 units for A OFF. This is
one-seed repair evidence, not a replacement for the six-block held-out
gate or a pooled CPU result. The shipped composite candidate still fails
both adoption rules.

The [fresh EDF-only mirror screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf-mirror-fresh1540000-complete/report.md)
adds 1,000 unused paired seeds in one 3,000-game pooled batch. A with the
mirror off and on each gains four games, loses two, and finishes **−2
summed turns** against the original. The mirror changes no win turn in
this block, although 40 digests and 39 search-unit rows change. Both
A-later seeds recover at depth 8/unlimited under both A settings, with
no forecast divergence. In-game CPU for A-on/A-off is 0.99791; this
single 0.21% difference is too small for a reliable cost claim.
This exploratory deck screen supports keeping the mirror as a separate
repair candidate. It does not remove the published composite candidate's
three worse decks or its unrecovered EDF 1534977 game.

The isolated mirror also [replayed EDF on all six published held-out
blocks](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf-mirror-heldout-six-complete/report.md):
600 jobs and 6,000 paired seeds at the shipped play setting, checked
against every published original and A game row. Against the published
mirror-off original, mirror-on EDF has 28 earlier and five later/lost
games, net **−23** summed turns. Relative
to published A, it wins one turn sooner at 1526339 and 1534977, with
**zero new later games**. It retains the original turn-3 digest at 1534977.
The only forecast-divergence seed occurs in both A arms and the
original arm. All five
mirror-on EDF later games recover at exact depth 8/unlimited, including
the former A-lost seed 1533865 (T7 versus original play T8). The
[archived raw replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf-mirror-heldout-six-complete/report.md)
has engine exit 0, no depth-8 forecast divergence, and an independent
6,000-play/5-recovery verifier. The later [mirror-on original-arm
control](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf-mirror-original-six-complete/report.md)
finds one original gain at 1526339. With the mirror on in both arms,
EDF has 27 earlier and five later games, net **−22** summed turns;
all five later games still recover at depth 8. This is an EDF-only
source comparison;
the three worse decks in the full populations still block adoption of
either the fixed composite candidate or a candidate that adds this mirror.

## Unlimited recovery gate

All six A-later games in fresh 1524000 have [exact candidate depth-8,
unlimited recoveries](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-complete/report.md).
All ten A-later games in fresh 1525000 recover by the original play turn;
the [all-deck checker](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-recover/all-deck-summary/report.md)
verifies each receipt against the complete population's per-game rows.
The third population's Goblins later game also recovers turn 3 at depth 8.
Three additional Alchemist later games
([1526678](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-1526000-recover/AccomplishedAlchemist-1526678/result.json),
[1526728](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-1526000-recover/AccomplishedAlchemist-1526728/result.json), and
[1526772](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-1526000-recover/AccomplishedAlchemist-1526772/result.json))
recover T5, T4 and T5 respectively under the same exact candidate depth-8,
unlimited setting. Each replay exited 0 with no forecast divergence and has
an archived SHA-256 receipt. EDF 1526635 also recovers T3 from play T4.
The [all-deck checker](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-1526000-recover/all-deck-summary/report.md)
reconciles all five later games against the completed population and their
receipts. Its 31 forecast-divergence lines cover 16 games: 15 in both arms,
one original-only and none A-only.
The fourth population's two Alchemist later games, 1532750 and 1532759,
recover T5 and T4 respectively. The [fourth all-deck checker](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1532000-recover/all-deck-summary/report.md)
verifies both SHA-256 receipts, their exact paired play rows, engine exit 0,
and no forecast divergence. The [fifth all-deck checker](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1533000-recover/all-deck-summary/report.md)
reconciles its nine later and one lost game, including both EDF replays,
against all 69 complete decks. Thus **all 33 A-later or lost games across
the five new full populations recover** by the original turn at depth 8/
unlimited. The sixth [all-deck checker](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1534000-recover/all-deck-summary/report.md)
finds four recoveries and the terminal EDF 1534977 failure among five
later/lost games. Across all six, **37 of 38 recover and one fails**. The
separate older Alchemist seed below remains open.

An older Accomplished Alchemist later game, seed 1523401, remains unresolved:
frozen-i137 attempts hit memory caps without a win row. The exact candidate
depth-8/unlimited [12 GiB attempt](../../logs/mana-proto-a/bpcomp1057-depth-guard/old-aa1059-d8/1523401/receipt.json)
also exited 137 without a win row after 10 hours. A 24 GiB retry and an
8 GiB cache-budget replay under a 12 GiB cap ran concurrently. Both
[exited at their own RSS caps](../../logs/mana-proto-a/bpcomp1057-depth-guard/old-aa1523401-two-cap-exits-complete/report.md)
after 14.5 and 13.5 hours respectively, with no win row or forecast
divergence. Their pinned candidate source, binary, job template and raw
streams are preserved in an 11-file SHA-256 verified archive. Cap exits
are inconclusive, not failed recoveries. Five other older Alchemist
later games have recovered.
Those five exact candidate depth-8 controls also match win turn, digest and
units under a [smaller 8 GiB cache budget](../../logs/mana-proto-a/bpcomp1057-depth-guard/aa-cache8-controls-complete/report.md).
The two first-seed retries have no recovery verdict; the five controls do
not resolve seed 1523401.

## Cost and remaining checks

The candidate source delta in `src/ai/TurnSolver.cpp`, from frozen i137
(`c2d7d3ff5`) to composite candidate (`65b01c460`), adds no
`GreedyPermit` or `TurnSolver::Solve` call in the search path. The default-on
`MTG_BP_DEV_SEQ_ALL` change opens and stages more searched continuation
combinations; `MTG_DVS_DEFER_DEPTH_GUARD=1` compares the two searched passes
at finite budget. The added ordering lever defaults off. This is a source-delta
audit for the candidate, not a proof that every pre-existing search path meets
the no-greedy requirement.

The four complete candidate populations use 6.65%, 7.08%, 6.92% and 7.05%
more per-game thread CPU under A than the original arm, respectively. That
is the A payment-solver cost within one candidate binary, not the incremental
cost of the composite change. Pooled over their 552,000 games, original and
A thread CPU are 408,247.8 s and 436,549.4 s: **A/original 1.06932**, or
28,301.5 s extra. The CPU pool has the same mixed Jumbo budget noted above.
The fifth shipped-settings population adds 97,369.6 s original and 104,381.9 s
A thread CPU, a within-run ratio of **1.07202**. Across all five complete
populations, the totals are 505,617.4 s original and 540,931.3 s A:
**1.06984**, or 35,313.9 s extra over 690,000 games. These are A-versus-
original payment-solver costs within the candidate binary, not the
incremental cost of the composite change.
The largest five deck contributions, pooled from those four published
`result.json` files, are:

| Deck | Extra A thread CPU | A/original CPU | A/original units |
|---|---:|---:|---:|
| EldraziDisplacerFlicker | 3,394.7 s | 1.344 | 1.048 |
| Gods | 2,498.9 s | 1.056 | 1.000 |
| UnpredictableCyclone | 2,475.1 s | 1.166 | 1.003 |
| AccomplishedAlchemist | 2,120.7 s | 1.344 | 1.005 |
| Snow | 2,017.0 s | 1.099 | 1.000 |

These five account for 44.2% of the pooled extra CPU. Units are the
deterministic search charge; their ratios do not explain CPU time by
themselves.
The focused 5,000-seed failing-deck remeasure has within-run A/original
thread CPU ratios of **1.17783** for Dragonstorm and **1.18400** for
Goblins. These are deck-specific candidate costs at shipped settings,
not an all-deck or composite-increment estimate. Its independently
[reconciled deterministic units](../../logs/mana-proto-a/bpcomp1057-depth-guard/failing-decks-fresh-1527000-cost/report.md)
rise only 2.90% and 0.61%, respectively, while CPU rises 17.78% and
18.40%. Neither deck changes a win turn in that block; 144 Dragonstorm
and one Goblins game change same-turn digest. The CPU/unit comparison
does not isolate a code site.
On a focused 200-game serial ABBA screen, the candidate used
[4.98% fewer user-space instructions](../../logs/mana-proto-a/bpcomp1057-depth-guard/instr-match-complete/report.md)
than frozen i137 while deterministic search units rose 3.13%; it is not an
all-deck CPU-time estimate. The [matched 800-game-per-pass CPU replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/cpu-match-complete/report.md)
ran frozen/candidate/candidate/frozen on a core separate from the one-core
Alchemist depth-8 tail. Every game row matched published data. Its candidate/
frozen ABBA ratio is **1.004734**, while the candidate's two repeats differ
by 0.86% and the frozen repeats by 0.20%. The measured +0.47% is smaller
than candidate repeat drift, so this focused slice does not establish a
precise incremental CPU cost or an all-deck estimate. A separate
[matched Jumbo 20/24/24/20-ms CPU replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-budget-cpu-complete/report.md)
on 400 seeds per arm gives a **24/20 CPU ratio of 1.086171**. At 24 ms,
the two known shipped-budget A-later games catch up and the sampled paired
turn sum moves from +2 to 0; the original arm's turns are unchanged in
this slice. The 24-ms repeats differ by about 4%, and the separately
observed seed 1522949 worsens in both arms at 24 ms. This is a focused
cost estimate, not support for changing Jumbo's shipped profile.

Earlier frozen-A profiling on fresh1036 attributed about 1,248 s of added
CPU to `AskImpl` gate checks and estimated 1,400–2,000 s in
`ResourceAugmentWalkExtra`; these are historical site estimates, not a
breakdown of the current candidate's pooled 28,301.5 s excess. Gate checks are
repeated for many board/subset pairs, while `WalkExtra` rebuilds candidate
summaries even when it admits nothing. Cutting the subset questions changes
which lines can enter the search and needs a sound coverage argument. Exact
caching or lazy summary construction could reduce repeated work while keeping
the candidate set; neither optimization is measured in this review. These
remain CPU design work, not grounds to relax the recovery or per-deck gates.

The still-running older Alchemist 1523401 depth-8 tail has a separate,
concrete CPU hotspot. Two 20-second [perf captures](../../logs/mana-proto-a/bpcomp1057-depth-guard/aa1523401-promote-hotspot/report.md)
on the exact candidate process, one with the default cache and one with the
smaller cache, put more than 93% of sampled cycles in composite-slot promotion
and its vector comparison. This is a narrow tail snapshot, not an all-deck
cost estimate. The current candidate binary remains fixed while an isolated
source variant tests an exact negative filter for that scan.
The [source invariant audit](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-source-audit.md)
accounts for both full-slot insertions, the excluded rank-0-only insertion,
exact promotion and tier swap:
a hash miss can skip only an unsuccessful scan, and collisions still use the
original exact comparison. Runtime equivalence remains limited to the
focused tests below.
The isolated variant (`b399ad4c3`) has a [focused identity receipt](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-identity-complete/report.md):
all seven EDF composite play jobs and six depth-8 jobs match the candidate's
win turns, digests, deterministic units and forecast-divergence lines. This
does not establish an all-deck CPU saving or change the adoption candidate.
Its [unit screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-unit-screen/report.md)
passes all 10 breakpoint-sequence cases (246 assertions), but the full suite
has one FIT shallow-rollout case with three failing assertions. The same case
fails alone. A freshly rebuilt [fixed-candidate control](../../logs/mana-proto-a/bpcomp1057-depth-guard/fixed-fit-control/report.md)
fails with normalized stdout identical to the variant's: turn 6 with two
committed phases, where the older test expected one. The hash index did not
introduce this failure. A [revised fixed-candidate test](../../logs/mana-proto-a/bpcomp1057-depth-guard/fixed-fit-replay-control/report.md)
executes both phases and verifies a turn-6 win. With this test-only change
(`841e0598e`), the fixed candidate's complete unit suite passes 4,867/4,867
cases and 3,858,795/3,858,795 assertions. The same test blob on the
[isolated promotion-index variant](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-fit-replay-control/report.md)
also passes its focused case and complete 4,867-case unit suite. Both engine
source trees are unchanged. The variant's AA depth-8 replay subsequently
exited at its memory cap without a verdict; its incremental end-to-end CPU
effect remains open.
Two [short variant perf snapshots](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-perf-samples/report.md)
at about 8 and 20 minutes into its isolated AA replay show no dominant
promotion scan. They were taken at different search stages from the fixed
candidate's hotspot captures, so they do not prove an incremental CPU saving.
Simultaneous [fixed/variant samples](../../logs/mana-proto-a/bpcomp1057-depth-guard/aa1523401-simultaneous-perf/report.md)
at 06:50 UTC likewise put 54.38% of fixed-candidate flat cycles in the
promotion lambda and none of the variant's 385 samples there. The engines
were at different search stages, so this is a hotspot diagnosis rather than
an end-to-end CPU comparison.
The [isolated AA replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-aa1523401/cap6/receipt.json)
exited 137 at its own 6 GiB RSS cap after about 41 minutes of engine time.
Its [12 GiB retry](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-aa1523401/cap12/receipt.json)
also exited 137 at its own cap after 10,277 seconds, with no win row and no
forecast divergence. Both depth-8 verdicts are inconclusive. The variant
reached a different search stage than the still-running exact-candidate
replays, so their RSS differences alone do not isolate the hash index's
memory cost. A same-seed 69-deck variant run has begun with the exact pinned
fourth-population manifest to test broad game-row identity; it is an
exploratory source comparison, not a new held-out quality block. That
[complete same-seed comparison](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-full-shipped-1532000-complete/report.md)
has now finished with engine and analyzer exit 0: all 138,000 win turns,
digests, search units and fingerprints match the fixed candidate exactly,
as do all 26 forecast-divergence records. Its variant/fixed per-game thread
CPU ratio is 0.97937 under different concurrent loads, so it does not
isolate a source-only saving. A pinned serial four-pass CPU comparison is
also [complete](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-cpu-match-complete/report.md),
with every game row identical. Its 1.47964 geometric variant/fixed CPU
ratio is load-confounded: the first fixed pass began before a 28-worker
population, while both variant passes and the last fixed pass ran under a
large population. The fixed repeat rose 68.6%, so the serial ratio cannot
be attributed to the source change.

A separate [like-load 24-worker ABBA replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-cpu-24-abba-complete/report.md)
ran fixed/variant/variant/fixed on the same 80 jobs and 800 games per pass,
after the sixth population finished. The independent archive checker
verified all 3,200 game win turns, digests and search units against the
published fixed candidate; all four passes exited 0 and have matching
forecast-divergence output. In-game thread CPU was 3,997,079 / 4,127,615 /
3,967,112 / 3,973,801 ms, giving a geometric variant/fixed ratio of
**1.01534**. The fixed repeats differ by 0.58% and the variant repeats by
3.89%. This focused sample supplies no reliable CPU saving for the index;
the measured 1.53% excess is smaller than its repeat drift. It does not
estimate all-deck incremental cost or erase the candidate's 6.90% pooled
A/original CPU premium.

An isolated fast-empty promotion-index variant adds one early return when
the pending full-slot hash map is empty. Its
[Release unit archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-fastempty-unit-complete/report.md)
passes the complete 4,867-case suite with normal CPU affinity. A one-core
run failed only the concurrent overflow-store test's expectation that eight
threads fill a shared budget; the focused case and full suite both pass
without that affinity restriction. This source variant remains
comparison-only. Its [like-load 24-worker ABBA archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-fastempty-cpu-24-abba-complete/report.md)
verifies all 3,200 win turns, digests and search units against the fixed
candidate, with four engine exits of 0 and identical forecast-divergence
output. Fixed/fast-empty/fast-empty/fixed CPU is 3,351,927 / 3,385,951 /
3,360,023 / 3,396,410 ms, geometric fast-empty/fixed ratio **0.99966**.
The fixed repeats differ by 1.33% and fast-empty repeats by 0.77%.
There is no reliable CPU saving on this slice, and no reason to add the
one-line variant to the candidate on current evidence.

An isolated [Bloom-filter variant AA replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotebloom-aa1523401/cap10/receipt.json)
of older seed 1523401 reached its own 10 GiB RSS cap and exited 137 after
about 2 hours 12 minutes of wall time, with no win row or forecast
divergence. It is inconclusive. The Bloom source variant remains
comparison-only; its complete unit suite and focused EDF identity pass,
but this cap exit supplies no AA recovery verdict or end-to-end CPU saving.

The older Alchemist depth-8 verdict remains open after the two cap exits.
Until it is resolved and
the per-deck quality deficits are addressed,
the current candidate has no adoption case under the user's stated bar.
