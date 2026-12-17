# Mana redesign checkpoint — Claude handoff, 2026-12-12

Worktree `.claude/worktrees/mana-proto-a`, branch `wip/mana-proto-a-20261210`.
User requested handoff to Claude. Start with
`handoff-mana-redesign-to-claude-2026-12-12.md`; the redesign is unfinished.
No adoption/default/GT/tier/mana-clean ledger changes.
Scratch `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8` (S8).
Use the report and archived receipts for historical stages; this file owns live work.

## Codex continuation 2026-12-16 19:23 UTC — Hydras wave reservation passes selected screen

A [private depth-one wave-reservation probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-reserve-changed248/report.md)
now repairs Hydras 1541284 at shipped 20 ms: A reaches the exact original
T6 Nissa line at 17,254 of 18,000 decision units with a 10% reserve.
The flag-off control remains exact T7. A same-binary PGO+LTO screen of
all 248 previously changed A games from seven published populations
finds only two row changes: Hydras T7→T6; Niv-Mizzet Combo 1525603
keeps T6 and its digest with fewer units. No selected A gain is lost;
both arms log zero forecast divergences. This is **not yet a full-deck
closure** because previously unchanged games were not screened.

The initial probe source `f1f6e1657` also applies the schedule to the
original arm and logs every reserve hit, so its selected CPU totals
are not a cost comparison. A follow-up private source `fda797e18`
gates the trace and applies reservation only with mana augmentation.
It is building PGO for same-source controls and a full all-deck screen.
Keep the main prototype comparison source and shared defaults unchanged;
adoption remains **HOLD**. The December 22 gate still needs full-deck
quality and a measured cost path, as well as the coverage classification.

## Codex continuation 2026-12-16 18:39 UTC — early walk cut is not a general repair

The [isolated model-refusal cut probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/walk-cut-20261216-probe/report.md)
uses exact published alpha-1.26/Bloom source plus a default-off flag.
Hydras 1541284 loses 5,668 turn-six odometer entries, but its 11,109
enumeration-charge units, 208 breakpoint-wave units and T7 game row are
unchanged: the existing no-plan credit already forgives the rejected
empty selections. The probe does **not** close Hydras. On the ten matched
Cyclone seeds, Release CPU improves 5.40% then 4.08% in reversed run order,
with every raw row exact; Gods is flat (+0.13%) and Blood Sun slows
(+1.46%). All 60 matched sample rows equal the published fresh archive.
This is a localized CPU signal, not a PGO block-wide cost path. Source
`fc1581ced` is isolated and pushed; the main candidate and **HOLD**
recommendation are unchanged. The December 22 quality and cost gate
remains open.

## Codex continuation 2026-12-16 18:19 UTC — decision window fixed

The user clarified that the go/rethink decision should take **two to
three weeks at most**, with a useful convergence signal earlier. The
[adoption review](mana-proto-a-adoption-review.md) now calls for a
December 19 early readout, December 22 quality-and-cost gate, decision
around December 29, and January 6 hard outside limit. If the December
22 curves stay flat, begin the narrower integration design review then;
do not spend another month collecting similar diagnoses. The current
baseline is fresh Hydras +1, published Goblins +1, fresh A CPU +8.36%,
and selected coverage counts flat. No new source repair or CPU saving is
claimed by this calendar update. Adoption remains **HOLD**.

## Codex continuation 2026-12-16 18:06 UTC — CPU walk-only path bounded

The [matched current-PGO three-deck profile](../../logs/mana-proto-a/bpcomp1057-depth-guard/cpu-three-deck-profile-1541-sample/report.md)
uses ten preselected spaced seeds each for Blood Sun, Gods and Cyclone,
both arms, with the fresh block's **global and per-job flags**. All 60 raw
win-turn, digest and unit rows match the published fresh population; six
sample streams have zero lost samples. A's `AugmentWalkExtra` inclusive
sampled CPU is 0.89%, 1.44% and 2.56% respectively. The ten-seed A CPU
premiums are 3.25%, 2.55% and 18.74%; Cyclone's `AskImpl` tree adds 2.05%
of A CPU. A walk-only shortcut cannot by itself explain or remove the
Cyclone premium, and these samples show no measured saving. Gods' sample
underrepresents its 8.03% full-block premium, so do not extrapolate its
1.44% walk share to all Gods seeds. A print-only Cyclone funnel rerun keeps
all 20 rows exact and reports fewer A entered subsets and projected
odometer positions. The cost path remains open for the December 22 gate;
**HOLD** adoption.

## Codex continuation 2026-12-16 17:37 UTC — within-enumeration staging rejected

The isolated, default-off [Hydras walk-stage probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/hydras1541284-walk-stage-rejected/report.md)
replays Hydras 1541284 with the new flag off and on at its shipped
depth-5/20-ms profile. Both A rows are exact T7 with digest
`5fd39a5667e61cd5` and 77,389 units. It prioritizes old-bound
selections inside each enumeration, but the turn-six decision bills the
whole enumeration before its breakpoint-wave work. This scheduling level
does not recover the displaced Nissa line. It stays comparison-only and is
not a CPU path. A decision-level wave reservation or reduction in emitted
enumeration work remains unproven. **HOLD**; December 22 is still the early
quality/cost gate.

## Codex continuation 2026-12-16 17:18 UTC — early decision gate sharpened

The latest user direction sets a **two-to-three-week maximum for the
go/rethink decision**, with an earlier convergence signal preferred. The
adoption review keeps December 22 as the first gate, December 29 as the
working decision target, and January 6 only as a bounded outside limit.
Source inspection of Goblins 1526322's archived cache census confirms that
7,290 of 7,443 A same-key repeat derivations are budget-reading,
decision-charging, unstorable `why=0x230`; neither cache eviction nor a
simple free-hit price is a safe repair. The previously rejected once-price
probe lost EDF 1525080 despite identical repeated lists. Treat a split of
state-only enumeration from budget-dependent search as unproven refactor
work. December 22 must show a gain-preserving Hydras or Goblins source
closure and a measured cost path, or the prototype enters design rethink.
The current recommendation remains **HOLD**.

## Codex continuation 2026-12-16 — group-bound Hydras probe rejected

The [default-off group-aware capacity probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/hydras-group-bound-probe/report.md)
compiled on private source `d69c22eae`. It takes the largest optimistic
yield from each mutually exclusive action group, with all shared growth
terms still overestimated. Hydras 1541284 flag-off and flag-on are exact
in T7 result, digest, total units and every turn-six census counter; the
first widened A bound remains 21 versus original 12. This does not repair
Hydras or provide a cost path. The branch is isolated and pushed; the
review candidate and adoption **HOLD** are unchanged.

The latest fresh 69-deck result's per-deck CPU receipts show that six
decks account for 50.1% of the 5,759,429 ms A premium. This narrows the
next CPU investigation, but no saving is claimed. The December 22 early
check still requires a gain-preserving residual repair and measured CPU
reduction path; December 29 remains the go/rethink target.

## Codex continuation 2026-12-16 — Hydras budget displacement measured

The [same-binary 20/40/80 ms replay and turn census](../../logs/mana-proto-a/bpcomp1057-depth-guard/hydras1541284-wave-budget-probe/report.md)
verifies that A's Hydras 1541284 T6 Nissa line is reachable at 40 ms with
the original T6 digest. At the shipped 20 ms, turns 1–5 charge identical
units; A's turn-six enumeration charge is +8,324 units and it scores 209
fewer breakpoint-wave units before its budget stops. A's extra widened
odometer work displaces the winning continuation at the finite budget.
This is a root-cause category, **not a source repair**: doubling Hydras'
budget would increase cost. The December 22 check now asks for a
gain-preserving Hydras or Goblins source repair plus a measured CPU path;
December 29 remains the go/rethink target, January 6 the bounded outside
limit. Adoption **HOLD**; no shared defaults, GT, profiles or references
changed.

## Codex continuation 2026-12-16 15:40 UTC — Hydras first split pinned

The verified [Hydras 1541284 action and isolated search trace](../../logs/mana-proto-a/bpcomp1057-depth-guard/hydras1541284-decision-host-complete/report.md)
reproduces the full population rows in both arms. The first committed
split is turn-six first main after Garruk's identical eight-card draw:
original casts Nissa, animates a Forest and attacks from opponent life
17 to zero; A casts Search for Tomorrow and Three Visits, attacks to
opponent life 3, and wins T7. The isolated turn-six full-search traces
have 4,568 identical prior lines; original alone records a winning
Nissa breakpoint-wave continuation. This pins the decision host but
does not yet distinguish an A budget cut from a missing A continuation.
Exact A depth-8/budget-0 recovery and the alpha-1.10 identity control
are verified. **HOLD**; source repair and cost path remain open.

## Codex continuation 2026-12-16 15:32 UTC — fresh all-deck block verifies Hydras +1

The new [alpha-1.26/Bloom 69-deck held-out population](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-alpha-bloom-1541000-complete/report.md)
finished at 15:25 UTC on 1,000 paired fresh seeds per deck. All 13,800
jobs and 138,000 raw game rows verify. The result is **7 better / 61 tied /
1 worse**: Hydras +1, from seed 1541284 T6 original/T7 A. Dragonstorm
is −2 in this new block; Goblins ties. A has 33 earlier and five later
games, with 13 forecast-divergence seeds in each arm and none A-only.
The [five exact current-source replays](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-alpha-bloom-1541000-recover-complete/report.md)
all recover the original win turn at depth 8/budget 0. Hydras 1541284's
original and A play turns, digests and units are identical at alpha 1.10
and 1.26 on the same binary, so the new alpha setting did not cause its
finite-budget deficit. Full-block A/original thread CPU is **1.08360**
(+8.36%), with deterministic units **1.00119** (+0.12%). This is quality
convergence on Dragonstorm, but a new fresh deck failure and no CPU
saving. Published Goblins +1, fresh Hydras +1, coverage usefulness and
CPU reduction remain open. **HOLD**; December 29 go/rethink target is
unchanged, with December 22 as the early residual/cost check.

## Codex continuation 2026-12-16 14:07 UTC — fresh alpha/Bloom all-deck screen active

The private combined alpha-1.26/Bloom PGO source `6385e446b` is running a
new 69-deck, 1,000-paired-seed-per-deck held-out block at 1541000–1541999.
The runner is [run-full-alpha-bloom-1541000.py](../../logs/mana-proto-a/bpcomp1057-depth-guard/run-full-alpha-bloom-1541000.py);
the full-row checker is [check-full-alpha-bloom-1541000.py](../../logs/mana-proto-a/bpcomp1057-depth-guard/check-full-alpha-bloom-1541000.py).
Scratch is `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/full-alpha-bloom-1541000`;
live engine PID 1483637 and unified exec session 62054. The 13,800-job
manifest SHA-256 is `94100feee27cf3d47818da28cc50aa3c618d8601105c73caff3d3a442a89de2d`.
The source tree and PGO stamp agree, and all 381 deck/profile input hashes
match the earlier combined population. The run uses 32 workers under the
one-big-run lock. On completion, verify every row, classify every A-later
game, replay those at exact depth 8/budget 0, archive the result and update
the adoption review. The engine is **running**, not an adoption verdict.

## Codex continuation 2026-12-16 13:55 UTC — Dragonstorm published pool neutral in combined source

The verified [matched seven-block Dragonstorm PGO screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/la-bloom-seven-complete/report.md)
combines default-off alpha 1.26 and Bloom provider ordering on private
source `6385e446b`. Its alpha-1.10 control exactly reproduces the earlier
Bloom archive on all 14,000 rows. Alpha 1.26 changes one win turn among
14,000 rows: A 1534904 loss→T7. The six published blocks move from +2
to **0** A-minus-original summed turns; the fresh seventh block ties.
The remaining A-later 1525305 recovers T4 at exact depth 8/budget 0.
All 28 jobs and 28,000 game rows verify, with no forecast divergence.
This is an early source-level convergence signal on a second deck after
Jumbo, not an all-deck adoption result. The Dragonstorm A/original CPU
premium is 17.05% in this screen and deterministic units are +2.47%.
Goblins, fresh all-deck validation, coverage usefulness and the CPU path
remain open. **HOLD**; December 29 go/rethink target unchanged.

## Codex continuation 2026-12-16 13:18 UTC — alpha 1.26 preserves known gains

The PGO+LTO [210-game same-binary screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/la-alpha-changed210-complete/report.md)
of all published changed A games is complete. Alpha 1.10 exactly
reproduces the prior combined-candidate control on every turn, digest
and unit row. Alpha 1.26 changes only Dragonstorm 1534904 loss→T7;
no known A game gets later or changes same-turn digest, and no forecast
divergence appears. Bruna 1525724 keeps its T6 digest but spends 8,353
more units. This is one gain-preserving **known-witness** quality repair,
not a CPU saving or deck closure. Next: combine it with the previously
screened Bloom ordering and run a matched pooled Dragonstorm population.
The private source branch remains default-off; the fixed candidate and
**HOLD** remain unchanged.

## Codex continuation 2026-12-16 13:05 UTC — Dragonstorm start-gate alpha local repair

An isolated default-off [lookahead start-gate probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/la-alpha-four-complete/report.md)
on private source `5c27fd44b` replays the four published changed
Dragonstorm seeds in both arms at alpha 1.10, 1.26 and 1.30. All 24
game rows are verified. At the default 1.10, all published turns,
digests and units reproduce. At 1.26 or 1.30, A seed 1534904 changes
from loss to the original T7 digest; the three other A rows, including
the known T4 gain 1534607, and all original rows stay exact. This is
a **local** source repair of one known loss, not Dragonstorm deck closure.
The branch is pushed; a PGO+LTO same-binary screen of the 210 known
changed A games is the next gain-preservation gate, followed by a
pooled Dragonstorm screen if it passes. The current combined candidate
remains `c02173b86`; **HOLD** adoption, shared defaults unchanged.

## Codex continuation 2026-12-16 12:30 UTC — Merfolk T4 objective bound carried forward

A [current combined-source one-game replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/merfolk-current-t4-objective/report.md)
reproduces Merfolk seed 30005001 in both arms: T5, exact digest and units
from the ten-game coverage screen, with four T4 `ORACLE-GAP` and one T4
`APPLY-DROP` per arm. The structural T4 draw states match the archived
forced-line witness by every physical card in both battlefields and the
hand, with opponent at 17 life; the next library cards match too. Its
eight-damage T4 bound therefore applies to the current source. These five
reports have **no earlier objective gain in this sampled position**. The
oracle and apply correctness disagreements remain, as do other decks'
coverage usefulness questions. Coverage inventory and adoption review are
updated. This advances the December 22 coverage classification but does
not meet its remaining Dragonstorm/Goblins source-repair or measured CPU
path gates. The combined candidate remains `c02173b86`; **HOLD** adoption.

## Codex continuation 2026-12-16 12:13 UTC — global once-price rule rejected

The private `MTG_BP_REPEAT_PRICE_ONCE` probe is now rejected as a general
source repair. The [Goblins local archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/goblins1526322-once-price-probe/report.md)
shows A T4→T3 with exact units and digests across normal and 1 KB plan
caches. A same-binary PGO+LTO [210-game screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/once-price-changed210/report.md)
under the **current combined source flags** finds 14 A games earlier
and one later: EDF 1525080 loses its known T7 gain and wins T8.
No same-turn digests change. A focused [EDF exact-list
audit](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf1525080-once-price-cause/report.md)
finds 83/83 repeat lists identical before repricing; the loss is a
budget/search-path tradeoff, not a changed repeated list. The global
price rule also has no demonstrated CPU saving because it still derives
the lists. Do not run a full held-out population on this rejected rule.

Private source stays `8e2da19ea`; combined candidate stays
`c02173b86`. The December 22 Dragonstorm/Goblins repair and measured
CPU path are still open, as are the fresh-block deck deficits. The
December 29 go/rethink target and January 6 outside limit remain.
**HOLD** adoption; shared defaults, profiles, ground truth and
references unchanged.

Next source priority: inspect Dragonstorm 1525413's committed-line
decision host and Goblins 1526322's projected-turn search schedule for
a gain-preserving quality repair. Treat plan-list reuse as a separate
CPU experiment; a global discount on repeated work has failed the
known-gain screen.

## Codex continuation 2026-12-16 11:53 UTC — once-per-key price probe in progress

Private default-off source `8e2da19ea` on
`wip/mana-proto-a-charged-repeat-audit-20261216` adds
`MTG_BP_REPEAT_PRICE_ONCE=1` as a comparison-only experiment: one
completed, charged, budget-reading exact breakpoint key is priced once
per game while later lists are still derived. The key ledger clears per
game and is independent of the plan-cache byte pool. Release binary SHA
`1218fb231edc17eae3b4160a410b92142f763e80fa975bce72cc9d30e6aae2f4`.
On Goblins 1526322, flag-off reproduces original T3/103,185 units and
A T4/109,782. Flag-on gives original T3/21,444 and A T3/21,552 with
the same original win digest in both arms. A 1 KB plan-cache flag-on
control matches both game rows and units exactly, despite 36,646 muted
recomputations. This is a one-seed research result, not a repair or
proof that the price is sound across decks; raw output is under
`logs/mana-proto-a/bpcomp1057-depth-guard/goblins1526322-once-price-probe/`.

Next: build PGO+LTO on this source under the one-big-run lock, then
replay the pinned 210 changed-win-turn A games with the price flag on.
Check every published gain and loss before investing in a full held-out
population. The combined candidate, profiles, shared defaults, ground
truth, references and **HOLD** remain unchanged.

## Codex continuation 2026-12-16 11:34 UTC — Goblins charged repeats are list-stable

An [isolated exact-list audit](../../logs/mana-proto-a/bpcomp1057-depth-guard/goblins1526322-charged-repeat-audit/report.md)
on source `a80316e31` checks every small charged, budget-reading
same-key Goblins breakpoint derivation. All 7,290 A repeats and 7,949
original repeats match their first complete plan list field by field;
no eligible list or key hits the probe cap. Both arms retain the known
turns, digests and search units. This identifies a plausible CPU path
through reusable state-dependent lists; with equivalent charge replay,
it cannot repair the A T4 quality loss. Safe billing, a source repair
and deck closure remain unproven.
The combined candidate remains `c02173b86` and **HOLD**. The decision
target is around December 29, with January 6 only for a small bounded
residual; the December 22 convergence check still needs a source repair
on Dragonstorm or Goblins and a coverage usefulness call.

## Codex continuation 2026-12-16 09:30 UTC — all fresh recoveries closed

The last fresh combined-source later game, Alchemist 1536753, completed
under the exact PGO binary with `depth=8`, `budget_ms=0` and
`ignore_play_profile=true`: A wins T5, matching original play T5 after
its finite-budget T6. The replay used 60,405,053 search units and about
3,846.8 thread CPU seconds without hitting its 8 GiB RSS cap. The
[all-six recovery archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-candidate-combined-1536000-recover-all-six-complete/report.md)
reconciles every manifest and raw win/unit row against the fresh full
population. All six new A-later games now pass the depth-8 recovery gate;
this does not repair their shipped-budget deck deficits. The older
Alchemist 1523401 unlimited replay remains inconclusive after prior caps.

The [paired fresh action traces](../../logs/mana-proto-a/bpcomp1057-depth-guard/fresh-candidate-1536000-later-traces-complete/report.md)
reproduce all 12 play rows and locate first realized action differences
across Maze T4, Hinata T6 and Alchemist T2–T5. This narrows the new
quality work but identifies no common source fix. A
[same-seed Gods CPU profile](../../logs/mana-proto-a/bpcomp1057-depth-guard/gods-current-cpu-profile-complete/report.md)
replays 200 games per arm with nearly identical deterministic units and
published job results: A thread CPU is +8.58%, sampled user cycles
+7.65%. Its A-side `StepKey`/`AugBuildCand` string construction is a
measured hotspot, not yet a verified optimization. The broader 69-deck
CPU path remains open. Published Dragonstorm and Goblins net-worse decks,
fresh Alchemist/Hinata/Maze regressions and useful payment-gap disposition
still block adoption. December 29 remains the next design gate.

## Codex continuation 2026-12-16 09:07 UTC — current-source coverage census

The [current-source `conv896` rerun](../../logs/mana-proto-a/bpcomp1057-depth-guard/current-source-coverage-conv896-complete/report.md)
completed 140/140 jobs and 1,126/1,126 games on combined candidate
`c02173b86`, with original and A payer arms, oracle mode 2 and the same
seed/deck cohort as §149. The older enumeration, apply and oracle gap counts
are exactly unchanged in both arms. `CAPPED` rises 14→21 in both arms,
entirely seven repeats of one Blood Sun T4 decision that hits the oracle's
768 MiB board cap. The number of decks with no selected observation goes
54/66→53/66. The coverage inventory and adoption review now include this
current-source result. It shows no broad coverage-list shrinkage yet and
does not classify usefulness of the selected reports.

At 09:07 UTC, Alchemist 1536753 depth-8/budget-0 recovery was running
in PID 1351541 with no win row. It completed and was archived in the
newer section above. No default, ground truth, profile or
reference changes were made.

## Codex continuation 2026-12-16 08:48 UTC — fixed-source combined repairs

Private candidate branch `wip/mana-proto-a-candidate-combined-20261216`
at `c02173b86` starts from published fixed-composite `841e0598e` and adds
two default-off source repairs: `MTG_AUGMENT_HASTE_SPLIT` and
`MTG_EDF_EMPTY_M2_MIRROR`. Its PGO source stamp is
`8b8debb67739aa68da565f1373a0bb8537c32a28`; PGO binary SHA-256 is
`427ae0c3ae757e313d3347a4f5f9be35370f133c255e4b3c7340e1748109659f`.
The review branch is `wip/mana-proto-a-20261210`; all completed evidence
through `f862b3c6e` is committed and pushed there. Shared defaults, profiles,
ground truth, clean-deck ledger and references remain untouched.

The combined source's focused controls repair Jumbo 1519021 and 1533316
and EDF 1534977 without a focused new loss. Its fresh 69-deck 1536000
population is complete: 13,800 jobs / 138,000 games, 5 better / 61 tied /
3 worse decks (Alchemist, Hinata, Mazes End each +1), 26 earlier / 6 later
games, 1.09453 A/original paired CPU. All 13 forecast-divergence seeds
occur in both arms. A same-binary flags-off control reproduces all six
later games exactly, so the two repairs did not cause those losses. The
complete current-source unit suite passes 4,867 cases / 3,858,795
assertions. The published six-block Jumbo source replay repairs only
1533316 T5→T4 among 6,000 A games and closes Jumbo's pooled +1 to 0.
This meets the December 22 source-level deck-closure checkpoint; the
December 29 and January 12 gates remain open. See
`docs/design/mana-proto-a-adoption-review.md` and its linked raw archives.

Five of the six new later games have exact candidate-source depth-8,
budget-0 recoveries, archived under
`logs/mana-proto-a/bpcomp1057-depth-guard/full-candidate-combined-1536000-recover-five-complete/`.
At 08:48 UTC, the sixth, Alchemist 1536753, was running in the one-slot lane:
scratch `build/scratch/mana-proto-a/candidate-combined/recovery-fresh1536000/AccomplishedAlchemist-1536753/`,
engine PID 1351541 at 08:46 UTC, 8 GiB RSS cap, no win row or cap event then.
Its command uses the correct PGO binary, composite and repair flags,
`depth=8`, `budget_ms=0` and `ignore_play_profile=true`. Its terminal
T5 result is archived in the newer section above.
The older Alchemist 1523401 unlimited tail is also unresolved in prior
archives. Remaining published net-worse decks are Dragonstorm and Goblins;
fresh Hinata and Mazes End are additional quality issues. The CPU path
and heavy/capped coverage inventory still need disposition before adoption.
The per-deck selected-report and heavy-family inventory is now in
`docs/design/mana-proto-a-coverage-inventory-2026-12-16.md`. Its
current-source refresh is documented in the newer section above;
usefulness classification remains required.

## Codex continuation 2026-12-15 04:02 UTC — focused cost reconciliation

The completed 5,000-paired-seed-per-deck Dragonstorm/Goblins archive's
nine-file SHA receipt, all paired rows and CPU totals were rechecked.
Dragonstorm A/original CPU is 1.17783 versus units 1.02903 (294 games
change units, 144 change same-turn digest, zero change win turn).
Goblins CPU is 1.18400 versus units 1.00605 (578 games change units,
one changes same-turn digest, zero changes win turn). Full report and
receipt: `logs/mana-proto-a/bpcomp1057-depth-guard/failing-decks-fresh-1527000-cost/`.
Units are not a complete instruction count; this does not isolate the
composite's incremental CPU cost or prove no useful lines outside the
sample. Both AA first-seed d8/b0 processes remain live. No defaults
changed.

## Codex continuation 2026-12-15 03:49 UTC — parallel lower-cache AA check

The five lower-cache AA d8/b0 controls are published and byte-identical
in win turn, digest and units to their archived default-cache runs. To
advance the remaining 1523401 gate without disturbing its live default-
cache 24 GiB process, a distinct exact candidate A-only depth-8/unlimited
replay started with `MTG_MEM_BUDGET_MB=8192` and a 12 GiB RSS cap. The
job template, candidate binary/source and composite flags are otherwise
unchanged. Driver PID 857112, engine PID 857130, scratch
`S8/bpcomp1057dg-oldaa-d8-1523401-mem8-cap12/`, exact PID waiter armed.
Preflight had 37.97 GiB available. The two one-worker small-lane runs have
combined hard caps of 36 GiB on a 47 GiB host; no big batch is active.
This is a separate memory-setting diagnostic, not a duplicate default-
cache run. Archive either terminal result with
`archive-old-aa-first.py --mem-budget-mb 8192 --cap-gb 12` and compare it
to the original 24 GiB attempt. Do not claim recovery from the controls.

## Codex continuation 2026-12-15 03:44 UTC — Alchemist cache controls

While candidate AA 1523401 d8/b0 remains CPU active under its 24 GiB RSS
cap, five other exact older AA d8/b0 candidate replays were run with the
existing `MTG_MEM_BUDGET_MB=8192` cache budget and an 8 GiB RSS cap.
All five exited 0 and reproduced the archived default-cache win turn,
digest and deterministic units exactly, with no forecast divergence.
The independent verifier checked the five pinned job templates, source,
binary, CLI banners, outputs and a 21-file SHA receipt. Archive:
`logs/mana-proto-a/bpcomp1057-depth-guard/aa-cache8-controls-complete/`.
This is a scoped memory-tuning control, not a first-seed recovery verdict;
the live 24 GiB process remains untouched. It supports trying a smaller
cache budget only if that run reaches its cap. No shared default changed.

## Codex continuation 2026-12-15 03:38 UTC — failing-deck remeasure complete

The pinned Dragonstorm/Goblins fresh 1527000–1531999 run exited 0. The
independent archive verifier checked all 2,000 jobs, 20,000 win/unit rows,
2,000 play banners, exact shipped profiles, flags, source/binary identity,
CPU and forecast divergence lines. Both decks have **0 earlier / 0 later**
and net **0** summed turns in 5,000 paired seeds each; no depth-8 replay is
needed for this block. The all-later checker independently reconciled all
10,000 paired seeds and verified the nine-file population SHA receipt.
Archives: `logs/mana-proto-a/bpcomp1057-depth-guard/failing-decks-fresh-1527000-complete/`
and `.../failing-decks-fresh-1527000-recover/all-deck-summary/`.
Within-run A/original CPU is 1.17783 Dragonstorm, 1.18400 Goblins.
Across the earlier three 1,000-seed blocks plus these 5,000 seeds, both
decks have 8,000 paired seeds: Dragonstorm +2 and Goblins +1 summed turns.
Those decks' shipped budgets are constant across all four blocks, so the
strict per-deck net-≤0 gate still fails. The older Alchemist 1523401
24 GiB d8/b0 retry remains live. Reference safety scan exited 0 across
148 checkouts/worktrees during this run. No shared defaults changed.

## Codex continuation 2026-12-15 03:06 UTC — fresh failing-deck remeasure

While the exact Alchemist 1523401 d8/b0 24 GiB retry runs, a focused
candidate remeasure is testing the two decks that failed the last three
complete populations: Dragonstorm (+2 pooled turns) and Goblins (+1).
The fresh range 1527000–1531999 was unused in prior archives. It is 5,000
paired seeds per deck, 20,000 games total at each deck's shipped play depth
and budget, cloned from the pinned 1526000 manifest with only seed, game
index and chunk name changed. Both arms share the exact composite binary,
source and flags. Driver PID 843507, engine PID 843559, output
`S8/bpcomp1057dg-failing-decks-fresh-1527000/`; exact PID waiter is armed.
This uses two small-lane workers and an 8 GiB engine cap because the older
Alchemist d8 job occupies another lane slot and can grow toward 24 GiB.
Available memory at launch was 41.63 GiB. The separate
`archive-failing-decks-fresh.py` verifier must check all jobs and 20,000
win/unit rows, CPU, banners, flags and manifest identity before publication.
Any A-later game in this new block then needs an exact candidate d8/b0
recovery replay. `recover-failing-decks-fresh.py` and
`archive-failing-decks-recovery.py` are prepared to verify each exact
paired play seed and retain its replay receipt, including before the full
batch finishes. No profile/default or adoption decision follows from a
provisional run.

## Codex continuation 2026-12-15 02:50 UTC — older Alchemist retry

The exact candidate A-only depth-8/unlimited Accomplished Alchemist seed
1523401 attempt used one worker and exhausted its own 12 GiB RSS cap after
10 hours. Engine exit 137, no win/unit row, no forecast divergence;
the result is inconclusive, not a failed recovery. The pinned manifest,
binary/source identity, CLI banner, metadata and streams passed
`archive-old-aa-first.py --cap-gb 12`; SHA-256 receipt is under
`logs/mana-proto-a/bpcomp1057-depth-guard/old-aa1059-d8/1523401/`.
Preflight for an exact 24 GiB retry passed with 42.91 GiB available; it is
running as driver PID 836536, engine PID 836550 in
`S8/bpcomp1057dg-oldaa-d8-1523401-cap24/`. A PID waiter is armed in the
current Codex turn. Do not start a duplicate replay or call the recovery gate
passed until this one finishes and yields a win row at or before T4. The
adoption recommendation remains hold due to Dragonstorm +2 and Goblins +1
per-deck deficits, independent of this unresolved seed.


## Claude session 2026-12-12 23:00 UTC — evidence plan (LIVE)

User goal for the next few days: *collect evidence that this approach is going to work*.
Verified at pickup: branch clean, src tree05d13aa2, i129/i127/i128 SHAs exact, CI985/1000
watchers live (985 in progress, 1000 pending).

Plan, in order:
1. **fresh1017** -- first FRESH held-out, current-source, all-69-deck paired original-vs-A run.
   Every population result through whole798 reuses seeds 1060000-1060999 (and 1199xxx), which
   development has diagnosed for weeks; the three "failing" decks are each ONE game in 1000.
   USER 2026-11-24: a deck worse only on specific seeds is noise, and the evidence is a re-measure
   on fresh seeds. Seeds 1500000-1501999 (never used here), 2000 games/arm/deck, 276k games,
   canonical i129 PGO, fixed default policies both arms (no AA/EDF hold, no Hollow-first), trial =
   A core + the three augment levers as in whole798/EDF957, balanced arm order, 32 workers, RSS cap
   40 GB. Driver `logs/mana-proto-a/fresh1017-prep/fresh1017.py`; output `S8/fresh1017/`
   (meta.json status, batch.out/err, wins/). Analysis (per-deck paired means, earlier/later/lost,
   FD reports, ab_wall CPU) owed after the engine completes; adapt analyze798.py.
2. **Convergence ledger** -- regressions per fix / rework share were last tabulated at session 7
   (0/8). A read-only Opus agent is extending it over reports ~20-164 into
   `logs/mana-proto-a/convergence-ledger-1017.md`.
3. Then: every later/lost game in fresh1017 gets a d8/b0 recovery check (useful-miss vs
   finite-budget boundary) and a clairvoyance check; current-source census of the heavy capped
   families (AA/EDF/Galadriel) if time allows.

**fresh1017 COMPLETE 2026-12-13 01:44 UTC** (summaries `logs/mana-proto-a/fresh1017-complete/`: result.json,
main69-table.md, meta.json, recover/, perf/). Attempt 1 (32 workers) died 137 on the 40 GB cap at 14,541/27,600
jobs; `resume1018.py` (24 workers, recorded exception) re-ran both arms of the 6,530 incomplete chunks, exit 0.
- **Quality, 69 decks x 2000 fresh games/arm (seeds 1500000-1501999):** deck means 7 better / 61 tie / 1 worse;
  games 62 earlier / 6 later / **0 lost**, 0 recovered; 876 same-turn digest changes. Better: Elves -0.0175
  (35 earlier, se 0.0029), AA -0.0075 (16/1), EDF -0.0015 (4/1), Bruna -0.0010 (3/1), MerfolkTurns, Niv (2/1),
  TreasureHunt. Worse: **Goblins +0.0010** (0 earlier / 2 later; it tied on the reused seeds).
  whole798's worse decks on reused seeds -- Gods, Cyclone, EDF -- are tie / tie / better here.
- **All 6 later games recover at d8/b0 with IDENTICAL digests in both arms** (recover1019-a/b/c):
  Goblins1501153 4/4, Goblins1501410 3/3, Bruna1501285 5/5, AA1501577 4/4, EDF1501864 6/6, Niv1501418 5/5.
  Finite-budget effects; no NC check needed (nothing failed to recover).
- FD: 15 forecast/execution divergence pairs, each identical in both arms (Niv 5, Snow 2, Clerics 2, TreasureHunt 2,
  BloodSun, MazesEnd, Worldfire, Gods). (First read as 9: the resumed run split stderr into batch.err + batch.1.err;
  corrected 12-13 by fd1031. result.json's FD list predates the fix in analyze1017.py and holds only the 9.)
- **CPU:** per-game thread CPU (in-game, excludes mulligan) A/orig 1.120 over all games; whole-job CPU
  (ab_wall BALANCED, resumed chunks) 1.087; units 1.000. Per deck 1.05-1.71 (AA 1.705, Merfolk 1.53,
  BreachingDragonstorm 1.47, Slivers 1.41, Goblins 1.39, Bruna 1.38). Largest absolute extra: Gods 2071 s,
  AA 1259, Cyclone 1150, BloodSun 969, EDF 792, MeliraPod 777, Snow 772 (of 13,396 s total extra).
- **Where A's CPU goes (perf on the frozen PGO binary, which carries .symtab; `perf1020.py`):**
  1. *Walk widening, uncounted by the site timers.* `AugmentWalkExtra` (TurnSolver.cpp ~98806, from
     AppendSubdecisionAxes) calls `ResourceAugmentWalkExtra`, which re-runs `AugBuild` (BoardPart/BuildLineQuery,
     string keys) and builds EVERY candidate summary per enumeration scope. Gods1501515 at play settings:
     127k AugBuild rebuilds vs 6.3k gate asks; AugBuild+AugBuildCand ~8% of the A game = ~70% of its +12.5%.
     This is why Gods/MeliraPod/PreventDamage/Landfall/Kitty show +11-17% with ~0 s in the gate/consider sites.
  2. *Gate re-proving refusals.* Goblins1501410 d8/b0 (246 s A vs 65 s orig under perf): gate asks 5.59M,
     99.9% end r=-1 (no override): 3.92M on route 5 (direct route on anchor + rule orders, all fail; 120.8 s)
     and 1.67M stopped at the order-free bound (21.5 s); only 1,190 pays. Memo hits 1,329: the fast memo
     returns -2 whenever `P.scaled` (Goblins' scaled-mana sources; scaled=5.59M), so every ask is a full solve.
  Both are sound-cost targets (byte-identical by construction if done as caching/laziness): (1) build the walk
  summary lazily / only when the base bound would actually cut a position, or cache by board key without the
  string build; (2) memoize r=-1 for scaled boards on an exact key, or a cheaper exact pre-test for route 5.
- fresh1021 (confirmatory re-measure, USER 11-24 noise test): Goblins, Bruna, EDF, AA, Niv on seeds
  1502000-1505999 (4000 games/arm), 24 workers (AA was in flight at fresh1017's 32-worker RSS abort).
  Driver `freshN.py` (fresh1017 parameterised); analyse with `FRESH_NAME=fresh1021 analyze1017.py`.

**Session 2026-12-13 02:00-03:00 UTC results** (summaries under `logs/mana-proto-a/fresh1017-complete/`):
- **earlier1022 -- A's gains are mostly COMPLETENESS gains.** All 62 fresh1017 earlier games replayed at d8/b0 in
  both arms (`earlier1022.py`, one pooled batch): **55/62 the ORIGINAL still misses at d8/b0** (it lands exactly its
  play-setting turn, A lands its earlier turn): Elves 35/35, AA 13/16, Bruna 3/3, EDF 2/4, Niv 1/2, TreasureHunt 1/1.
  7/62 are budget-efficiency gains (original reaches A's turn at d8). By the USER's 12-12 ruling this is the
  justification for A's cost: real lines the original cannot recover.
- **fresh1021 (seeds 1502000-1505999, 4000 games/arm):** EDF -0.0040 (22 earlier/6 later), AA -0.0027 (19/7),
  Bruna -0.0015 (5 earlier, 1 recovered), Niv -0.0003 (1/0), Goblins +0.0003 (0/1). Goblins over 6000 fresh
  games: 0 earlier / 3 later -- a consistent small deficit, not seed noise; all 3 recover at d8/b0 with identical
  digests. Goblins traces (play1023-gob): the arms part on a strategic choice (T1 Lackey vs Vial; T2 pass vs
  Pashalik Mons), not a payment; A arm spends more units in those games (46k->57k, 95k->111k); Goblins units
  +0.9% overall. Mechanism candidate: A's walk widening admits extra positions on scaled-mana boards, spending
  finite budget. Not yet tested.
- **Two fresh1021 later games do NOT recover at d8/b0, both trial-only FD divergences:** AA1505725 (orig T4 at
  play+d8; A T6 play / T5 d8, `fd-diverge predicted 4 realized 5/6`) and EDF1504558 (orig T5; A T7, predicted 5).
  AA T4: same cast set, A orders Weather the Storm before Staff of Domination and never runs the Staff/Stroke
  loop. EDF T4: A casts Overgrowth before the Traces, then Living Wish. A's searched line is not what executes.
  NC check (MTG_NC_SEARCH=1, `recover1019-e-nc`) running; Opus diagnosis agent running (output S8/fd1024/,
  handoff logs/mana-proto-a/fd1024-handoff.md if it hands off). fresh1017 had NO trial-only FD (9 pairs, all
  both arms). Census fresh1025: AA+EDF seeds 1506000-1515999 (10k games/arm), 24 workers.
- 12 other fresh1021 later games recover at d8/b0 (recover1019-d).

**Session 2026-12-13 03:00-06:30 UTC results:**
- **fresh1025 (AA + EDF, seeds 1506000-1515999, 10,000 games/arm, i129):** AA -0.0025 (se 0.0009; 54 earlier /
  27 later / 2 lost), EDF -0.0024 (se 0.0006; 31 earlier / 8 later / 1 recovered). Both net better. Per-game
  thread CPU 1.42 / 1.45. 11 FD lines; three more trial-only FD games (AA1507339, EDF1512041, EDF1513410).
  **later1027** (d8/b0 both arms for the 37 later/lost games, i129 pre-fix): **33 recover**, 2 A-d8-miss = exactly
  the trial-only FD games AA1507339 and EDF1513410 (fixed at play settings by 8a24bb500; HEAD d8/b0 re-check
  `recover1019-head1035`: both now recover, AA1507339 T5/T5 and EDF1513410 T4/T4, identical digests in both arms, no FD), 2 **intractable in BOTH arms**: AA1508115 (play 4 vs 5) and AA1508231 (7 vs 8) ran 5.2 h
  at d8/b0 in both arms and hit the 40 GB RSS cap (exit 137) -- no verdict possible at d8/b0.
- **Trial-only FD root cause (fd1024 agent):** the search realised an A-added plan's ideal order on the PRE-drop
  board (ApplyPlanDirect realises before the apply plays the land) while the executor realises it on the LANDED
  board, so board-dependent order rules (Aura hosts, life-gain rule D, Weather ladder) ranked differently.
  **Fix 8a24bb500** (`RealiseAddedManaOrder` queries the landed board with the land cleared, keeps the land at
  slot 0): cures AA1505725, AA1507339, EDF1504558, EDF1513410 at play settings (all match the original's turn).
- **Fix 1bb6d5635** (fd1028 agent; EDF1512041): the executor certified the land-cleared remainder on the landed
  board, which shifts every breakpoint index by one (site 9 opens for a land that entered this turn), so
  CompletePrefixScript refused the committed records. The certificate is now taken on the pre-drop board with the
  complete plan, as ApplyPlanDirect does. All five trial-only FD games: no fd-diverge; EDF1512041 T4 (was T5),
  d8/b0 T4 same digest as both arms (S8/fd1028/five-on, d8-exp-on).
- **fixpop1029** (trial arm of all of fresh1017 re-run on 8a24bb500, S8/mtg-i130-fd1026, `fixpop1029.py`):
  **0 game changes in 138,000 games** -- win turns identical to pre-fix A on every deck. FD set identical too: the
  same 15 seeds with the same predicted/realised turns as fresh1017, all in BOTH arms. (I first reported 6 "new"
  FDs; fd1031 showed they were in fresh1017's second stderr file, batch.1.err, which my comparison skipped.)
  The 15 both-arm FDs are original-engine defects, not A. fd1031 lead (unverified), Worldfire1500198: the T2
  search committed a 4-phase line (T3 Scalding Tarn->Steam Vents, Brainstorm, Personal Tutor; T4 Worldfire,
  Seething Song x2, Irencrag Feat, Rift Bolt) that the executor replayed after the real fetch shuffle, so Irencrag
  Feat was never in hand; the commit-the-line logic appears to rely on a shuffle outcome it cannot know.
- **fixpop1033 -- the two fixes at HEAD (1bb6d5635, S8/mtg-i131-head Release) on the fresh1021 + fresh1025 trial arms
  (AA 14,000, EDF 14,000, Bruna/Goblins/Niv 4,000 games; `fixpop1033.py`): 6 game changes vs pre-fix A, ALL BETTER,
  0 worse, each to exactly the original arm's turn:** AA1505725 6->4, AA1507339 6->5, EDF1504558 7->5,
  EDF1512041 5->4, EDF1513410 5->4, EDF1514953 6->5. FD: 12 trial lines = exactly the 12 both-arm FDs; all 5
  trial-only FDs gone, none new. Deck means: AA old 4.8806 / A 4.8780 / fixed 4.8778; EDF 4.0477 / 4.0449 / 4.0445.
- **cpu1032 (Opus agent, worktree mana-proto-a-cpu, branch wip/mana-proto-a-cpu-20261213 on 47999f870, not pushed):**
  9bc70701c (walk-widening summaries without a per-candidate query; two-level candidate cache; one BoardPart lookup
  per solve; scaled MayPay exit before candidate builds), ce40c1f69 (scaled prefix board pooled; no line key when
  unmemoized), 29f86ce93 (BoardPart cache holds 1024 boards under the existing fingerprint). The solver charges no
  units (LineQuery::budget unset), so call-count changes cannot move units. 171 trial games: win turns, digests,
  units identical; trial CPU 0.849 of base (Gods 0.795, Goblins 0.879, Bruna 0.889, MeliraPod 0.917, Elves 0.924,
  EDF 0.936, AA 0.942). Rejected: scaled refusal memo in Solve (key costs what it saves). Next Goblins lever (not
  built): refusal memo at AskImpl on the fast-probe key (92-98% of scaled solves repeat); a similar memo was
  reverted before for key-maintenance risk (d9ae2cf26). Agent follow-up: 98 more trial games (fresh seeds) and 28
  OLD-arm games identical. **cpupop1034 (69 decks x 500 fresh1017 trial games, base vs c3, pooled, 32 workers):
  34,500 games, 0 differing (win turn, digest, units); trial in-game CPU 0.960 of base** (per deck 0.85-0.997:
  EDF 0.850, Bruna 0.857, Goblins 0.909, Gods 0.915, MeliraPod 0.959, AA 0.976; BloodSun, 37% of base CPU, 0.995).
  With A at ~1.12x the original, that removes about a third of A's overhead. Summary
  logs/mana-proto-a/fresh1017-complete/cpupop1034/. **Cherry-picked onto wip/mana-proto-a-20261210 as 9d3d37a2f 472f6764e aa1933d01**
  (HEAD:src == 29f86ce93:src, the measured tree).
- **fresh1036 RUNNING (started 2026-12-13 09:13 UTC):** original vs A at HEAD (fixes + CPU cuts; src tree aae181a3,
  Release binary S8/mtg-i132-c3 = cpu1032/mtg-c3), 69 decks x 1000 games/arm, seeds 1516000-1516999, 24 workers,
  MTG_RSS_CAP_GB 30. Driver freshN.py (FRESH_BINARY*/FRESH_SRC_* env), then `FRESH_NAME=fresh1036 analyze1017.py`.
  09:09 UTC the box ran out of memory during my `./build.sh pgo` (stage 3, profile-use -j32 + two parallel LTO links,
  no RSS guard) -- do NOT build PGO on this box for A/B runs; Release plays identical games.
- **fd1028 follow-up gap (not root-caused, win turn unaffected):** EDF1504558 T4 -- the solver answers UNPAYABLE for
  the land-step query on the pre-land board and PAYABLE for the identical line on the landed board (land step's
  synthetic source, ResourceSolver.cpp ~1006, avail=64, shifted bill times). Evidence S8/fd1028/e1504558-rt(-on).
- **USER-owned question (fd1024 agent):** ideal-order rule D ("life gain before plain/untapper when an Alchemist
  is out", ManaPayment.cpp ~5628) ignores storm and overrides the AA deck's Weather ladder
  (AccomplishedAlchemistProvider::ArrangeCastOrder, DecisionProviders.cpp ~61622). Should the ideal arrangement
  defer to the deck's ladder, or exempt storm life-gain? Default: change neither.
- Next after fd1031: a fix population check at the final HEAD (trial arm of fresh1017 + fresh1021 + fresh1025
  populations), then the CPU work (walk-widening laziness, scaled-board r=-1 memo), byte-identical by construction.

**Parked:** the Cyclone1060419 four-node pre-apply identity investigation (report164). It concerns
one game, no cheap exact proof is in view, and the handoff itself says not to grow a generic search
rewrite around one seed. Re-open only if fresh1017 shows a systematic Cyclone/Gods deficit.

**Session 2026-12-13 09:20 UTC -- USER answers and work in flight:**
- **USER ruling on rule D / Weather the Storm (verbatim):** "Yes, Weather the storm is a special case. It should be cast
  as late as we can, but before the Alchemist tap or alternatively after one other spell should also work. We should
  adjust it one of these two ways and these only. Putting it either last or first is not correct." / "Weather the storm
  for 6 life/mana is a good play and should handle our needs generally. Usually you can't cast it after 2 spells anyway.
  I don't think it will lose any lines, though we could compare the two options." / "Maybe in a rare case it could lose
  a line where you need 7 mana from Alchemist, but were able to play a couple of cheap spells early. Something like
  Living wish with only G remaining for the untapper, play the untapper and then untap. Seems unlikely to come up often
  if at all." / "But yes, the more general rule is 'cast it before tapping alchemist'. You can always keep that as the
  bar even if we end up choosing a cheaper option."
- **Implemented (this commit, ManaPayment.cpp PlaceStormGain + LifeScaledOrderWalkTap; heurarm
  MANA_IDEAL_WEATHER_LATE):** with an Alchemist out, a storm life gain takes no rule-D edge; default slot = after one
  other spell if the walk pays and the Alchemist's first tap is after it, else the latest slot that meets that bar;
  MTG_MANA_IDEAL_WEATHER_LATE=1 (comparison arm) = latest slot before the first tap. Never first. Only reachable with
  A's ideal order (trial arm), only AA moves.
- Build: Release i133 in progress (log S8/build-weather.log). Then: copy build/Release/mtg to S8/mtg-i133-weather,
  small-lane smoke `WX_NAME=weather1037s WX_CHUNKS=3 WX_OLD_CHUNKS=3 WX_WORKERS=2 WX_LANE=small python3
  logs/mana-proto-a/fresh1017-prep/weather1037.py`, then after fresh1036 the full comparison (default vs late vs A@HEAD
  = fixpop1033, 14,000 AA games/arm) with `weather1037.py` through heavy_run.
- **USER on the Goblins refusal memo:** "Okay, I'll let you keep working on it. Obviously we want to optimize, but not
  to give up useful lines." An Opus agent is building it in worktree mana-proto-a-cpu (branch
  wip/mana-proto-a-cpu-20261213), scratch S8/memo1038/ (handoff.md there if it hands off). Bar: byte-identical games
  and units, check mode 0 mismatches, real Goblins CPU saving; else rejected.
- The old Claude session (pid 8379) is gone; nothing owed.
- fresh1036 still running (b2h0nloap; cron 9a41a437).
- Note: scripts/box_lane.sh is not executable on this mount; call it as `bash scripts/box_lane.sh`.

**Session 2026-12-13 11:15 UTC -- update:**
- Weather build done: S8/mtg-i133-weather (sha 218dfd1e..., src = 1bd7a5834, no memo). Small smoke weather1037s
  (60 AA games/arm): old arm 60/60 identical, 0 FD, wdef/wlate 0 fingerprints moved (the case is rare in A-added
  plans; 60 games prove nothing). Unit test added ("mana ideal order: Weather the Storm after one spell (default) or
  latest before the Alchemist tap (late arm)"): 6 Forests + Alchemist, Sliver/Sliver/Weather/Staff -> default
  [Sliver, Weather, Sliver, Staff], late [Sliver, Sliver, Weather, Staff]; Weather-last input is moved ahead of the
  tap; no-tap board -> after one spell in both arms. mtg-test manasolve + accomplished_alchemist + mana_payment
  files: 277/277 cases, 20,150 assertions pass.
- Memo agent DONE, KEPT: bff1e0c0f (cpu branch), cherry-picked here as 46e1a0679 (its parent's src tree ==
  bf60f2365's). 183/183 games identical (wt, digest, units) vs c3 over 11 decks; check mode 3,847,880 hits, 0
  mismatches; Goblins CPU 0.842 (63 games), 0.745 on the 10 scaled-query games; other decks noise. Scratch
  S8/memo1038/. Fires only on scaled-land decks (Goblins, MerfolkTurns, Beasts, BlackDrain, MazesEnd).
- fresh1036 first attempt hit the 30 GB RSS cap at 10:51 UTC (exit 137; RSS grew 20.6 -> 27.1 -> 30 GB over 1.6 h at
  24 workers), 8,942/13,800 jobs complete. Resumed with the generalised resume script
  logs/mana-proto-a/fresh1017-prep/resumeN.py (FRESH_NAME=fresh1036 RESUME_WORKERS=20 RESUME_RSS_CAP_GB=30; 4,858
  jobs = 2,429 paired chunks; worker exception = memory), analyze1017 chained (task b8wxcumr4).
- Next: weather1037 full on mtg-i133-weather after fresh1036; build i134 (memo + Weather) for later runs.

**fresh1036 COMPLETE (2026-12-13 11:24 UTC; published logs/mana-proto-a/fresh1036-complete/):** HEAD 2b59bd0ab
(src aae181a3) Release i132-c3, fresh seeds 1516000-1516999, 1,000 games/arm/deck, 69 decks, 138,000 games.
- Deck means: **5 better, 64 tie, 0 worse.** Games: 30 earlier, 1 later, 0 lost/recovered; 451 same-turn digest
  changes. Better: Elves -0.0190 (se 0.0043, 19 earlier), EldraziDisplacerFlicker -0.0060 (6), Bruna -0.0020 (2),
  AccomplishedAlchemist -0.0010 (2 earlier, 1 later), TreasureHunt -0.0010 (1).
- The one later game (AA 1516500, 5 -> 6) recovers at d8/b0: both arms turn 5, identical digest c078b89a893651be.
- FD: 13 games, every one in BOTH arms (original-engine FDs: NivMizzetCombo 4, Clerics 3, AntiLifegain, Auras,
  Bruna, Gods, MazesEnd, TreasureHunt); A adds none.
- Per-game thread CPU A/original 1.071 (wall on the resumed 2,429 paired chunks: balanced 1.074). Top ratios
  BreachingDragonstorm 1.448, Merfolk 1.357, AA 1.307, Slivers 1.297, Pirates 1.267; Goblins 1.195 (before the
  memo).
- Running now (task b7dh2ga8z, log S8/chain1039.log): weather1037 full (i133-weather, 24 workers, cap 30) then
  cpupop1039 (`logs/mana-proto-a/fresh1017-prep/cpupopN.py`, base i132-c3 vs cand i134-memo-weather, 34,500
  fresh1017 trial games each; every non-AA game must be identical; AA differences = Weather).

**cpupop1039 COMPLETE (12:5x UTC; logs/mana-proto-a/cpupop1039/):** base i132-c3 vs cand i134 (memo 46e1a0679 +
Weather 1bd7a5834), 34,500 fresh1017 trial games (500/deck), 24 workers each arm, run one after the other.
- **68 non-AA decks: every game identical (win turn, digest, units)** -> the refusal memo is byte-identical on the
  population. AA: 24 of 500 games differ, ALL same win turn (digest only) = the Weather placement firing (~5% of AA
  games), score delta 0.
- CPU cand/base 1.016 overall (sequential arms; noise level). Goblins 0.967 (206 s base over 500 games) -- the
  memo's population saving is ~3%, much smaller than the agent's 0.842 on its 63 heavier games.
- weather1037 first attempt: RSS cap 30 GB at 11:50 UTC (24 workers, AA-only pool, 25 min, 2,159/2,840 jobs).
  weather1037.py now has WX_RESUME=1 (re-run every arm of a chunk with a missing .wins; FD deduped per (job,
  seed)). Resumed 13:0x UTC at 16 workers: 684 jobs / 342 chunks (task blikt60je, log S8/weather1037.log).
- Note: weather1037 meta 'src_commit' records the worktree HEAD at launch (d67419697), not the binary's source;
  the binary is i133 = 1bd7a5834 src (sha 218dfd1e...).

**weather1037 COMPLETE but CONTAMINATED -- memo key bug found (2026-12-13 13:0x UTC):** results (14,000 AA games/arm,
old arm 400/400 identical, 0 FD): wdef 4.8776 (77 fp moved vs A@HEAD, 2 better 0 worse), wlate 4.8776 (81 moved, 3
better 1 worse: 1506053 5 -> 6), A@HEAD 4.8778, original 4.8806. Replaying wlate's worse game exposed a leak: on ONE
thread, a wlate game followed by the wdef game of 1506053 gives wdef 6 (6a9407b3...) where wdef alone (and in the
population) gives 5 (73b5b392...); d8b0 -> play on one thread does not leak. Cause (mine, 1bd7a5834): the resource
memo t_memo is thread_local and outlives games/jobs; its line key had ManaIdealOrderEnabled() but NOT the new
MTG_MANA_IDEAL_WEATHER_LATE arm, nor state.spells_cast_this_turn, both read by PlaceStormGain (storm count + its
life-scaled walk) -> a memo hit returns a certificate ordered for another arm / spell count. Fix: LineKeyHead keys
(late arm, spells_cast_this_turn) when the ideal order is on AND a pay-per-life source is on the board (the only
boards where the placement runs); ManaIdealWeatherLateEnabled() moved to EngineFlags.h; unit test "the solver memo
keys the Weather arm and the spell count on an Alchemist board". Unaffected runs: fixpop1033, fresh1036, cpupop1039
(no late-arm jobs; the spell-count gap can only matter on AA boards with ideal order). weather1037 must be re-run on
the fixed binary (i135) before the variant report. Both arms' 1506053 recover at d8/b0 (5, 73b5b392...).
- Fix committed 5f8c1cac4 (i135 = S8/mtg-i135-keyfix, sha 777a527e...). Repro after the fix: wlate -> wdef on one
  thread gives wdef 5 (73b5b392...), = alone. AA 500 forward games i135 == i134 (0 differ).
- **weather1041 COMPLETE (i135, 16 workers, no cap hit; logs/mana-proto-a/weather1041-complete/):** every game
  identical to weather1037 (wdef 15,400 / wlate 15,400 / old 440 lines) -> the leak changed no population result.
  14,000 AA games/arm, old 400/400 same, 0 FD. Means: original 4.8806, A@HEAD 4.8778, wdef 4.8776, wlate 4.8776.
  vs A@HEAD: wdef 77 fp moved, 2 better (1510089 A 5 -> 4 = original; 1512798 6 -> 5), 0 worse; wlate 81 moved,
  3 better (+1504094 6 -> 5), 1 worse (1506053 5 -> 6, recovers at d8/b0 in both arms, digest = A@HEAD's).
  vs original: wdef 74 earlier / 33 later, wlate 75 / 34. VARIANT CHOICE IS THE USER'S (reported 2026-12-13).
- **isolation1042 COMPLETE (14:24 UTC; logs/mana-proto-a/isolation1042/):** cpupop1039's 34,500 trial jobs in a shuffled
  order (permutation seed 1042) on i135, 24 workers: 34,000 non-AA games identical to cpupop1039 cand (i134, forward);
  500 AA games identical to i135 forward and to i134. No A game depends on what ran before it on its thread.

**Session 2026-12-13 15:25 UTC -- state at compaction:**
- **(SETTLED 2026-12-13 by USER: default)** Weather variant (default "after one spell" = shipped in A now; late = MTG_MANA_IDEAL_WEATHER_LATE
  comparison arm). Recommendation: default (2 better / 0 worse vs A@HEAD; late 3 better / 1 recoverable worse; same mean).
- **fresh1045 RUNNING** (task bfggfgrno, timer cron 55abfb3a every 2 h at :23): freshN.py on S8/mtg-i135-keyfix (src
  47a85ca6 = 5f8c1cac4), seeds 1517000-1517999, 69 decks x 1,000/arm, 20 workers, cap 30; auto-resume (resumeN.py, 16
  workers, streams kept as batch.<k>) on 137, then analyze1017.py. Log S8/fresh1045.log (stage rc lines). After: publish
  logs/mana-proto-a/fresh1045-complete/, d8/b0 every later/lost game (recover1019.py, RECOVER_BINARY=S8/mtg-i135-keyfix),
  classify FDs by arm, checkpoint, push, report, CronDelete 55abfb3a.
- **Both Opus agents died ~15:20 UTC on a login-expiry API error (not a work failure):**
  - memory agent (worktree .claude/worktrees/mana-proto-a-mem, branch wip/mana-proto-a-mem-20261213 at 5ffef71f1, no
    commits): UNCOMMITTED diagnostic edits in manasolve/Play.cpp/.h, ResourceSolver.cpp/.h, runner/BatchRunner.cpp;
    scratch S8/mem1044/; its Q1 runs (old vs trial RSS, small lane, `logs/mana-proto-a/mem1044/armrun.py q1old|q1trial`,
    pids 215147/215148) were still running at 15:25. Relaunch a fresh agent from that state (read its diff + S8/mem1044).
  - CPU agent (worktree mana-proto-a-cpu, branch wip/mana-proto-a-cpu2-20261213 at 5ffef71f1): no changes; scratch
    S8/cpu1043/. Relaunch with the same brief.
  Their briefs: goals/limits as in the 14:30 UTC launch (memory: is the RSS growth A-specific, per-cache bytes/thread,
  exact byte caps or per-game clears; CPU: top added decks Gods/Cyclone/Snow/EDF/AA/MeliraPod, remove work not lines;
  both: byte-identical games incl. units, small lane <=2 slots, no big runs, no PGO, 250K handoff rule).

**Session 2026-12-13 17:50 UTC -- fresh1045 COMPLETE, agents relaunched:**
- **fresh1045** (S8/mtg-i135-keyfix = 5f8c1cac4, seeds 1517000-1517999, 69 decks x 1,000/arm, 20 workers, no
  RSS-cap kill; published logs/mana-proto-a/fresh1045-complete/): decks 7 better / 62 tie / **0 worse**; games 38
  earlier / 4 later / 467 same-turn digest changes; per-game thread-CPU A/original **1.080**. Better: Elves -0.020
  (se 0.0044), EDF -0.005, Bruna -0.004, AA/Beasts/MazesEnd/TreasureHunt -0.001. FD: 16 games, 15 in both arms
  (original-engine), 1 A-only = EDF 1517114. Largest added CPU: EDF +1,003 s (1.40; 460 s of it is the single
  unwon game 1517033, 660 -> 1,120 s), Gods +566, Snow +466, Cyclone +433, AA +424 (1.38).
- **d8/b0 of the 4 later games** (S8/recover1019-f1045): AA 1517127 (4->6), 1517153 (3->4) recover with both arms
  digest-identical; AA 1517399 (5->6) recovers (both 5, digests differ); **EDF 1517114 (4->5) does NOT recover: d8/b0
  original 4, A 5, and A emits fd-diverge predicted 4 / realized 5 at d8/b0 too** -> an A forecast/execution defect,
  not budget. Diagnosis agent fd1048 launched (worktree mana-proto-a-fd, branch wip/mana-proto-a-fd-20261213, scratch
  S8/fd1048, brief logs/mana-proto-a/fd1048/brief.md).
- **CPU agent (restart) DONE**: kept 55aa72fff on wip/mana-proto-a-cpu2-20261213 (ResourceSolver micro-opts,
  -0.73% trial instructions = ~11% of A's addition; id2 1,000 games + is3 48 games byte-identical; Windows CI green).
  Findings: A's added CPU on fresh1036 = AskImpl gate ~1,248 s (full solves 911), ResourceAugmentWalkExtra est.
  1,400-2,000 s (228.6M board builds, almost never admits: Gods 30 positives in 12,703 probes), plan repair 294 s,
  plan cert 53 s. EDF 1517033: 9.94M gate checks, 7.38M full-solve refusals at ~52 us = 382 s (86% of its +460 s);
  memo keyed on board content so they are distinct (board, subset) pairs; only lever is how many subsets the gate is
  asked (a design/quality question, not identity CPU). Population check owed, after fresh1047:
  `CPUPOP_NAME=cpupop1043 CPUPOP_BASE=$S8/mtg-i135-keyfix CPUPOP_CAND=$S8/cpu1043/mtg-c2 CPUPOP_RSS_CAP_GB=40 python3 logs/mana-proto-a/fresh1017-prep/cpupopN.py`
  (use cap 30, 20 workers while sessions live).
- **Memory agent (restart) RUNNING**: Q1 confirmed A-specific (1 thread: trial p50 1.02 GB vs old 0.26 GB);
  release-every-100-games 500 games 0 diffs; byte-cap build (c128/c8) under test.
- **fresh1047 RUNNING** (task bd5n0ucz8, timer ed315fe1): same as fresh1045 on seeds 1518000-1518999; log
  S8/fresh1047.log.
- **fresh1047 COMPLETE** (same binary, seeds 1518000-1518999; logs/mana-proto-a/fresh1047-complete/): decks 5 better /
  64 tie / **0 worse**; games 33 earlier / 2 later / 423 same-turn digest changes; CPU 1.083; FD 7 games, ALL in both
  arms (no A-only FD). Better: Elves -0.015 (se 0.0038), AA -0.010 (se 0.0035), EDF -0.004, Bruna/Fungus -0.001. Later:
  AA 1518835 (6->7) and EDF 1518349 (5->6) BOTH recover at d8/b0 digest-identical across arms, no FD.
  Three fresh populations (fresh1036/1045/1047, 414K games): 0 worse decks in each; only unrecovered game EDF 1517114.
- **cpupop1043 RUNNING** (task brb1coahb, timer fd1af20b): i135 vs S8/cpu1043/mtg-c2, 20 workers, cap 30.
- **cpupop1043 COMPLETE** (logs/mana-proto-a/cpupop1043/): i135 vs S8/cpu1043/mtg-c2 (55aa72fff), 34,500 games, **0
  differing**, CPU ratio 0.975 (sequential arms).
- **Memory agent DONE** (wip/mana-proto-a-mem-20261213: e8352c96d + docs 62f33da44/2ffa6c1f5): growth is A's caches,
  capped by ENTRY count (memo 200K x ~1.2 KB ~250 MB; aug boards 400K x ~1.2 KB ~520 MB; aug cands 400K x ~1 KB) ->
  ~0.75-1 GB/thread. Fix: per-thread BYTE budget (default 128 MB: 1/2 memo, 1/4 boards, 1/4 cands), MTG_MANA_CACHE_MB
  (measurement), MTG_MANA_MEM_STATS census (off). 1 thread RSS p50 1.02 -> 0.36 GB (original 0.26); identity 3,450/3,450
  at 128 MB, 8 MB and 2 threads, 500 release-every-100; deterministic extra work ~2 s of 4,300 s. jemalloc (not glibc).
- **FD agent fd1048 DONE** (wip/mana-proto-a-fd-20261213: 014c89564): EDF 1517114 mechanism -- the search's
  ApplyPlanDirect certified the A-added plan at bp choice 0 with no records; the executor asked again after the Brushland
  continuation record was attached; PlanCertificateScript refuses records on a selected child (HasRecordedLandTail
  needs choice -1), the empty-child fallback bills Emiel's {3} past the script end -> no certificate installed -> legacy
  payer taps Kitchen for G, Cloud of Faeries unpayable, T5. Fix (Play.cpp AddedPlanPaymentScript): certify the plan with
  records stripped (the pair the search certified) and install it only if CompletePrefixScript proves the recorded
  plan's complete apply consumes it (strict + both SAFE). A-added/cert-on only. Unit test rebuilds the real T4 board.
  Result: 1517114 T4 at play and d8/b0, no FD; identity 1,800 fresh1045 trial games (EDF 1,000, AA 400, Elves/Gods/
  Snow/FiveColour 100): only 1517114 changes. Open: plans whose main actions carry nested continuation records still
  use the old fallback.
- **Integrated on wip/mana-proto-a-20261210 (pushed 2026-12-13 ~20:25 UTC; population checks pending):** 1bf14b45a (CPU, cherry-pick of 55aa72fff),
  f24fe08eb (byte caps, conflict in AugBuildCand finish() resolved by hand: byte cap + CPU's key path), e0ceb10ff/
  ac2953c51 (mem docs), c2d7d3ff5 (FD fix). Binaries: S8/mtg-i136-cpumem (CPU+mem, src 80afd8c6; full unit suite
  4,865 cases / 3,858,715 assertions pass), S8/mtg-i137-fd (+FD fix, src af72a96e, sha 9a0abbc0...; full unit suite 4,866 / 3,858,732 pass).
- **memcap1046 RUNNING** (task bzl3hfjyl, timer 91cdc328): isolation1042.py on i136, 24 workers, shuffled 34,500 trial
  jobs vs cpupop1039 wins-cand (AA vs isolation1042-aa-forward via symlink). RSS 5.3 G at 7 min (isolation1042: 16.9 G
  at 10 min). Next big run: fresh population on i137 (seeds 1519000-1519999) as the integrated quality check.
- **memcap1046 COMPLETE** (logs/mana-proto-a/memcap1046/): i136 (CPU + byte caps), shuffled 34,500 trial jobs, 24
  workers: non-AA 34,000 / AA 500 **0 differing** (vs cpupop1039 cand and vs isolation1042-aa-forward). Heartbeat RSS
  **6.5 -> 7.8 G** (isolation1042 uncapped, same jobs/workers: 16.9 -> 22.4 -> 24.8 G).
- **fresh1049 RUNNING** (task b9gul3di6, timer b8c94a14): freshN.py on S8/mtg-i137-fd (src af72a96e = c2d7d3ff5),
  seeds 1519000-1519999, **28 workers** (memory no longer binds), cap 30. Integrated quality check of all three fixes.
- **USER RULING 2026-12-13 ~21:15 UTC -- Weather variant SETTLED:** *"Sure, if the after one spell results are looking
  good then we could use that positioning."* So prototype A keeps the default "after one spell" placement (already the
  active default; MTG_MANA_IDEAL_WEATHER_LATE stays a comparison arm only). Standing bar: "cast it before tapping
  alchemist". No code change needed. fresh1049 heartbeat 21:19 UTC: 28/28 busy, RSS 8.7 G.
- **fresh1049 COMPLETE 22:19 UTC** (logs/mana-proto-a/fresh1049-complete/; i137 = CPU + byte caps + FD fix): decks
  **5 better / 62 tie / 2 worse**; games 29 earlier / 5 later / 448 same-turn digest changes; thread-CPU ratio **1.066**
  (fresh1045 1.080, fresh1047 1.083). Better: Elves -0.013 (se 0.0036), AA -0.005, EDF -0.004, Bruna -0.003, MazesEnd
  -0.001. **Worse (one game each, +0.001):** JumboCactuar 1519021 (4->5, units 6,283 -> 39,034), NivMizzetCombo
  1519097 (7->8). Other later games: AA 1519980 (6->7), EDF 1519374 (5->6), EDF 1519700 (5->6). FD: 17 lines, every
  one in both arms or old-only (EDF 1519243 old-only); **no A-only FD**.
- **recover1019-f1049 COMPLETE** (logs/mana-proto-a/fresh1049-complete/recover/): d8/b0 both arms. RECOVER: AA 1519980
  (6/6, digests differ), EDF 1519374 (5/5 same digest), JumboCactuar 1519021 (4/4 same digest), NivMizzetCombo 1519097
  (6/6 same digest). **NOT RECOVERED: EDF 1519700 original 5 / A 6, no FD in either arm.** Traces split our T3 MAIN_1:
  original Living Wish -> Mariposa Military Base; A Brushland + Overgrowth + Eldrazi Displacer. Pooled over 5 populations
  Jumbo is net +1 (1519021 only, recovers), Niv nets 0.
- **edf1053 DONE** (branch wip/mana-proto-a-edf-20261213, head c74708243; handoff copied to
  logs/mana-proto-a/fresh1049-complete/recover/edf1053-handoff.md). MECHANISM: a TurnSolver completeness gap, both arms.
  Multi-breakpoint plans build bp_all variants as rank-k at EVERY breakpoint (+ a fixed canon), so (rank 1 @bp0, rank 2
  @bp1) is unbuildable at any budget and reachability depends on list order. 1519700: A's added Emiel+Cloud plan sorts
  above plain Cloud at bp1, moving the original's kill out of reach. Converse: EDF 1519243 / 1519309 A finds T5 / T3 at
  d8/b0, original only T6 / T4. Reordering lever MTG_MANA_AUGMENT_ADDED_BEHIND (modes 1/2) fixes 1519700 but loses
  1519243/1519309 -> committed DEFAULT OFF, not cherry-picked. Instruments MTG_BP_CANON_TRACE, FSW KILL line; fixture
  test/scenarios/edf_mana_a_added_behind_bp_all_t5.json.
- **bpcomp1057 agent RUNNING** (worktree mana-proto-a-fd, branch wip/mana-proto-a-bpcomp-20261214 at c74708243, scratch
  S8/bpcomp1057, brief logs/mana-proto-a/fresh1049-complete/recover/bpcomp1057-brief.md): make composite
  multi-breakpoint lines reachable regardless of list order (budget-staged), both arms; then parent runs a population.
- **fresh1051 RUNNING** (task bffyddhr2, timer 88e95c2d every 2 h at :23): same chain as fresh1049, seeds
  1520000-1520999, i137, 28 workers, cap 30. Log S8/fresh1051.log.
- **fresh1051 COMPLETE 2026-12-14 00:18 UTC** (logs/mana-proto-a/fresh1051-complete/; i137): decks **6 better / 62 tie /
  1 worse**; games 28 earlier / 4 later / 422 same-turn digest changes; thread-CPU **1.069**; FD 12 games, all both arms.
  Better: Elves -0.019 (se 0.0043; CPU 89 -> 142 s), EDF -0.002, AA -0.001 (4 earlier / 3 later), Bruna/Fungus/Niv -0.001.
  Worse: JumboCactuar 1520125 (3->4). Later: AA 1520229 (6->7), 1520449 (4->5), 1520681 (4->5).
- **recover1019-f1051 COMPLETE** (logs/mana-proto-a/fresh1051-complete/recover/): **all 4 recover**, no FD: AA 1520229
  6/6, 1520449 4/4, 1520681 4/4 (digests differ by arm), JumboCactuar 1520125 3/3 identical digest. Both Jumbo losses
  (1519021, 1520125) are budget-only: identical play at d8/b0, A spends more units at play settings.
- **fresh1055 RUNNING** (task blih6nwrl, timer 532991a3 every 2 h at :23): same chain, seeds 1521000-1521999, i137, 28
  workers, cap 30. Log S8/fresh1055.log. (Name 1053 skipped: S8/edf1053 is the agent's scratch.)
- **HANDOFF TO CODEX 2026-12-14 ~01:35 UTC (USER request):** docs/design/handoff-mana-redesign-to-codex-2026-12-14.md.
- **Codex continuation 2026-12-14 02:33 UTC:** fresh1055 is in a long tail (13,799/13,800 chunk results;
  two engine threads running, RSS about 7 GB, 31 GB available). The big-run overlap exception in CLAUDE.md
  applies. fresh1057 was launched on the next unused seeds 1522000-1522999 with the same frozen i137 binary/source,
  28 workers and a 30 GB per-process cap; shell driver log S8/fresh1057.log. `heavy_run.sh` handed over its lock
  at 02:32 UTC after detecting a 1.90-core tail, and fresh1057 began. The bpcomp1057 candidate is still undergoing
  its own quality sample and is not ready for the 69-deck population.
  When fresh1055 finishes, publish it, classify every FD by arm, and replay every later game at d8/b0.
- **Codex continuation 2026-12-14 03:00 UTC:** fresh1055 remains on exactly two Hinata c69 jobs
  (old/trial, seeds 1521690-1521699; slowest game 1521692). All 68 other decks are complete:
  3 better (Elves -0.014, EDF -0.005, Bruna -0.002), 64 tie, NivMizzetCombo worse +0.002;
  23 earlier and 4 later games. The 9 FD seeds so far are all in both arms.
  `S8/recover1019-f1055a/` is running on those four later games, using i137: AA 1521109
  4/4 same digest; AA 1521764 5/5 different digests (A 2.54M d8/b0 units vs original 177k);
  Niv 1521310 4/4 same digest. Niv 1521226 A is still running (original 6).
  Recovery script PID 390632; fresh1055 driver PID 355413; fresh1057 driver PID 387783.
- **Five complete fresh populations pooled (fresh1036/1045/1047/1049/1051, 5,000 seeds per arm per deck):**
  8 deck means better, 60 tied, 1 worse. Summed paired win-turn deltas are Elves -86, EDF -21,
  AccomplishedAlchemist -18, Bruna -11, Fungus/MazesEnd/TreasureHunt -2 each, Beasts -1,
  NivMizzetCombo 0, JumboCactuar +2. Total A/original thread CPU is 1.0733; affected-deck ratios
  include Elves 1.292, EDF 1.308, AccomplishedAlchemist 1.363 and JumboCactuar 1.204.
  These populations span i134, i135 and i137 binaries, so the pooled CPU ratio is historical
  cost evidence, not an i137-only estimate. JumboCactuar's +2 fails the user's strict per-deck
  net <= 0 adoption bar even though both later games recover at d8/b0.
- **recover1019-f1055a COMPLETE 2026-12-14 03:27 UTC**
  (`logs/mana-proto-a/fresh1055-complete/recover/`): all four later games among the 68 finished
  fresh1055 decks recover at d8/b0, with no `[fd-diverge]`. AccomplishedAlchemist 1521109 is 4/4
  with the same digest; 1521764 is 5/5 with different digests (A spends 2,540,195 units vs
  original 177,091). NivMizzetCombo 1521310 is 4/4 with the same digest; 1521226 is 6/6
  with the same digest (A spends 1,609,757 units vs original 1,512,330). The latter A replay
  took 2,148,589 ms wall / 1,971,609 ms thread CPU, so it is expensive but completed normally.
  This closes all known later games in fresh1055; the two Hinata jobs are still pending.
- **Preliminary bpcomp1057 quality finding (2026-12-14 03:38 UTC):** candidate `mtg-bpc1`
  SHA `7b9a54c5571f1154517ce05ada0b71111dcadb6e6f4ee8af71eaf4459f356cc0` is still
  running its q1 sample. The completed Gods seed 1519162 changes **both original and A** from
  T7 on i137 (`fresh1049`) to T8 on bpc1 (`bpcomp1057/q1`); each candidate arm records 437
  composite compound-slot hand-outs and spends 79,930 units vs 57,019 on i137. The old/trial
  Gods c16 manifest jobs are identical in their JSON fields across those runs. This is a
  candidate quality regression
  against the frozen baseline and must be explained or fixed before cherry-picking; it does
  not affect the A-vs-original paired difference on that seed. The q1 sample is incomplete.
- **bpcomp1057 q1 deterministic-work census while running (2026-12-14 03:45 UTC):** comparing
  completed paired per-game `.units` in `S8/bpcomp1057/q1/wins/` with the same seeds in the
  published i137 `fresh1049/all-games.json.gz`, the candidate uses 1.0405x/1.0366x
  original/A units on all 1,000 AccomplishedAlchemist games; 1.0562x/1.0529x on all 1,000
  Elves games; 1.0314x/1.0314x on 200 Gods games; 1.1057x/1.1057x on 200 MeliraPod games;
  and 1.1322x/1.1808x on the first 140 completed EDF games. The EDF subset is completion
  biased and preliminary. Units are deterministic work, not CPU time; q1 and the 69-deck
  candidate population are needed before a total cost verdict.
- **Gods 1519162 candidate lever isolated (2026-12-14 ~03:52 UTC):**
  `logs/mana-proto-a/bpcomp1057-gods1519162/` archives an exact two-arm one-game replay on
  candidate `mtg-bpc1`, with `MTG_BP_DEV_SEQ_ALL=0` versus `=1`. Off reproduces i137: both
  arms T7, digest `acc05fecc262009e`, 57,019 units, zero composite hand-outs. On: both
  arms T8, digest `52fbf903f45d52f8`, 79,930 units, 437 composite hand-outs. No FD.
  The first action difference is turn 3 main: with the lever off, City of Brass plus
  Faithless Looting; with it on, only City of Brass. The full turn-3 search decision still
  needs diagnosis; this establishes the lever causes the finite-quality regression.
- **bpcomp1057 focused EDF receipts archived (2026-12-14 04:00 UTC):**
  `logs/mana-proto-a/bpcomp1057-edf-focused/` preserves the six-job play and d8/b0
  comparisons on identical manifests. Candidate bpc1 restores EDF 1519700 A from T6
  to T5 at both play and d8/b0, matching original T5 and digest. It preserves the
  two reverse d8/b0 cases: 1519243 original/A 6/5 and 1519309 4/3; their play outcomes
  also stay 6/5 and 4/3. This supports the candidate's targeted completeness fix,
  while the Gods quality regression and full-population cost/quality remain open.
- **EDF 1519426 candidate q1 gain classified (2026-12-14 ~04:06 UTC):** bpc1 moves both
  arms from T5 to T4 at play settings versus identical i137 jobs, for only 26/28 more
  original/A units. Both i137 and bpc1 already win T4 at d8/b0, with identical digests
  and units by arm. Thus this is a finite-budget benefit, not an original-arm d8/b0
  missing-line example. Exact q1 play rows and two d8/b0 replays are appended to
  `logs/mana-proto-a/bpcomp1057-edf-focused/`.
- **bpcomp1057 backstop archived (2026-12-14 ~04:24 UTC):**
  `logs/mana-proto-a/bpcomp1057-backstop/` retains the identical 128-job depth-3/5
  manifests, both batch logs and all completed per-game outcomes/units. Among 1,602
  matched completed games, bpc1 uses 22,331,118 versus i137's 20,184,627 units
  (+10.63%); reported total job thread CPU 2,705.000 versus 2,063.648 s (1.311x).
  bpc1 hits the 2M-unit abandon cap on three more games (Cyclone d3/d5 gi1,
  Hinata d5 gi1). Two shared game win turns improve (Fluctuator gi17, T5->T3
  at d3 and T4->T3 at d5), none worsens. The cap and depth make this a cost
  backstop, not a play-settings or uncapped completeness verdict.
- **fresh1055 completed-deck CPU census (2026-12-14 03:41 UTC):** the 68 fully completed decks
  account for 91,312,484 ms original and 97,961,536 ms A thread CPU, ratio 1.07282.
  Hinata's two c69 jobs are excluded, so this is not the final 69-deck ratio. Per-deck A/original
  ratios: Elves 1.2535, EDF 1.3803, AccomplishedAlchemist 1.1361, Bruna 1.2099,
  JumboCactuar 1.2705 and NivMizzetCombo 1.1084. This census reads the 200 complete chunk
  rows per deck from the still-running `S8/fresh1055/batch.out`; the final `result.json` will
  replace it after Hinata completes.
- **fresh1057 partial paired census and first replay (2026-12-14 03:49 UTC):** among 39,360
  paired games across 40 decks then completed or partly completed, 31 are earlier and one is
  later: AccomplishedAlchemist seed 1522482, original T5 / A T6 at play settings. Its job
  templates match `S8/fresh1017/manifest.json` except name and seed/index, so
  `recover1019-f1057a` used the validated i137 binary. At d8/b0 both arms win T5 with the
  same digest, no `[fd-diverge]`, original/A 56,956/65,645 units. Replay manifest, meta and
  batch output are archived at `logs/mana-proto-a/fresh1057-complete/recover/f1057a/`.
  fresh1057 is still running; inspect later paired games again before final publication.
- **04:22 UTC status check:** fresh1055 has 13,798/13,800 chunk results and two active Hinata
  c69 workers; its slowest game is trial seed 1521692 at 3.40 h, with heartbeat RSS 6.7 GB
  and an active plan cache. fresh1057 has 9,905/13,800 chunk results, all 28 workers busy,
  RSS 8.6 GB at heartbeat; 49,690 paired games so far have one later A win, already replayed.
  bpcomp1057 q1 has 758/880 chunk results, both small-lane workers busy, RSS 0.8 GB at
  heartbeat. All three captured engine PIDs remain live. No run was cancelled or restarted.
- Note: recover1019.py calls box_lane itself -- do NOT wrap it in another box_lane (held 4 slots for 25 min).
- **fresh1057 COMPLETE and archived (2026-12-14 04:49 UTC):** `S8/fresh1057.log`
  ends `final rc=0 (engine 0)`; both `meta.json` and `result.json` say COMPLETE.
  All 13,800 jobs and 138,000 games cover 69 decks × 1,000 seeds per arm,
  1522000–1522999. Six deck means improve, 63 tie, none worsens; 35 games win
  earlier and one later (AccomplishedAlchemist 1522482, already replayed at
  d8/b0 as identical T5/T5 digest). A/original thread CPU ratio 1.067787.
  All 14 `[fd-diverge]` lines are seven seeds, each present in both arms:
  Bruna 1522135; Clerics 1522423, 1522705, 1522857; Gods 1522168;
  NivMizzetCombo 1522105, 1522949. `logs/mana-proto-a/fresh1057-complete/`
  now contains the complete manifest, meta, result, all-games, main69 table,
  wall and replay receipts. Binary SHA and source tree match frozen i137.
  Including this sixth complete population, 6,000 seeds/deck pool to 9 better,
  59 tie, 1 worse (JumboCactuar +2); pooled thread CPU ratio 1.072147.
- **fresh1059 launched (2026-12-14 04:51 UTC):** next unused seeds
  1523000–1523999 with the same i137 binary/source, 28 workers, 30 GB cap,
  69 decks × 1,000 seeds per arm. Driver log `S8/fresh1059.log`, manifest and
  meta in `S8/fresh1059/`; fresh1055 remains on its two Hinata tail jobs.
- **bpcomp1057 q1 COMPLETE (2026-12-14 ~04:56 UTC):** the 880 jobs / 8,800 games
  use byte-identical manifests to the same-seed i137 `fresh1049` jobs. Exact
  paired receipts and reproducer are archived at `logs/mana-proto-a/bpcomp1057-q1/`.
  Only five win turns change: EDF 1519426 improves T5→T4 in both arms, EDF
  1519700 improves T6→T5 in A, and Gods 1519162 worsens T7→T8 in both arms.
  Nine other digests change at the same win turn. Candidate work rises 7.4145%
  original and 7.4551% A; measured job CPU rises 22.51%/24.32% respectively.
  The candidate used extra census logging and different concurrent box load,
  so CPU is a q1 observation, not a clean production estimate. Gods remains
  a quality blocker; no candidate source has been cherry-picked. A later
  by-deck recomputation from `result.json` found deterministic unit ratios
  of 1.2197 Niv, 1.1110 Dragonstorm, 1.1057 Melira and 1.0991 EDF; the
  complete table is in q1's `report.md`.
- **fresh1055 COMPLETE and archived (2026-12-14 05:01 UTC):** the two Hinata
  c69 tail jobs finished without a win-turn or digest change. The engine and
  analyzer both exit 0; the 13,800-job manifest covers 69 decks × 1,000 seeds
  per arm, 1521000–1521999. Three deck means improve, 65 tie and NivMizzetCombo
  worsens by two summed turns; 23 games win earlier, four later. All four later
  games were already replayed at d8/b0 and recover; no additional Hinata replay
  is required. All 18 `[fd-diverge]` lines are nine seeds present in both arms.
  A/original thread CPU ratio is 1.063798. Complete artifacts and replay
  receipts are in `logs/mana-proto-a/fresh1055-complete/`; binary/source match
  frozen i137. Across seven complete populations (7,000 seeds/deck), 8 deck
  means improve, 59 tie, 2 worsen: NivMizzetCombo +1 and JumboCactuar +2
  summed turns. Pooled thread CPU ratio is 1.070666. Hold adoption.
- **Gods 1519162 budget sweep (2026-12-14 ~05:07 UTC):** candidate binary bpc1,
  original arm, composite lever off/on at explicit 20/40/80/160/320 ms while
  keeping the profile's depth 6. Off wins T7 at every budget; on wins T8 at
  20 ms but T7 with the exact off-mode play digest at 40 ms and above. At 20 ms
  units are 57,019 off / 79,930 on; at 40 ms, 110,809 / 125,910. No FD.
  Receipts are in `logs/mana-proto-a/bpcomp1057-gods1519162/budget-sweep/`.
  This supports finite-budget displacement, not an unlimited search omission;
  the precise decision point remains unresolved, and Gods' shipped budget is
  20 ms. Candidate quality blocker remains.
- **Gods turn-3 pass ledger (2026-12-14 ~05:11 UTC):** print-only
  `MTG_P16_TRACE=1` receipts at `bpcomp1057-gods1519162/budget-sweep/p16/`
  preserve the same win turns and digests. At 20 ms the top-level turn-3
  hybrid H4 pass uses 3,281 units with composite off, 16,042 on; committed
  depth falls 4→3. At 40 ms on, committed depth is 5 and the T7 digest
  returns. This localizes the quality loss to turn-3 ladder budget displacement,
  though the added H4 work's exact compound-slot origin remains to be traced.
- **Gods dev-seq cost census (2026-12-14 ~05:15 UTC):** print-only
  `MTG_DEV_SEQ_STATS=1` at 20 ms preserves off T7 / on T8 and their exact
  digests/units. The whole-game on cost of 79,930 units partitions into 72,581
  first-pass, 740 in-place second-pass and 6,609 deferred second-pass units;
  off uses 57,019 first-pass units only. The candidate hands out 437 composite
  variants in two-pass main-phase search, only three reaching fresh post-states
  in the after-apply census. Receipts: `bpcomp1057-gods1519162/budget-sweep/devseq/`.
  This is a game aggregate, not H4 attribution. Do not prune pre-apply on
  after-apply duplicate counts without an exact identity proof.
- **Gods P17 H4 attribution (2026-12-14 ~05:39 UTC):** the on/off 20 ms
  turn-3 H4 states have the same key `b6c9479239172ee9`. Print-only P17
  receipts in `bpcomp1057-gods1519162/budget-sweep/p17/` preserve exact
  win/digest/units and account for all 12,761 extra H4 units: breakpoint
  wave +5,452, enumeration +3,493, main-phase search +3,770, breakpoint
  node +46. Nodes rise 246→1,077 and no-win line-memo reads 188→612.
  This attributes charged sites, not an exact pre-apply duplicate proof.
- **Gods composite after-apply dump (2026-12-14 ~07:07 UTC):** candidate-on
  20 ms replay with `MTG_DEV_SEQ_DUMP=1000` and print-only pass ledgers
  preserves T8, digest `52fbf903f45d52f8` and 79,930 units. All 41 dump
  lines are at T5 or T7, depth 1; none is T3 H4. This after-apply dump does
  not identify the compound work behind T3 H4's 12,761 extra units. Exact
  receipts: `logs/mana-proto-a/bpcomp1057-gods1519162/budget-sweep/devseq/dump-on20/`.
- **Gods breakpoint wave shapes (2026-12-14 ~07:15 UTC):** frozen candidate
  off/on 20 ms pair with `MTG_BP_WAVE_SHAPES=1` preserves T7/T8, digests and
  units. Whole-game wave applies rise 12,243→19,663; T3 d3 rises 6→12 and
  neither arm has T3 d4 applies. Shapes are by node, not by hybrid pass, so
  they do not isolate T3 H4's extra wave work. Exact receipts:
  `logs/mana-proto-a/bpcomp1057-gods1519162/budget-sweep/shapes/`.
- **Gods cache-toggle diagnostic (2026-12-14 ~09:13 UTC):** six matched
  candidate bpc1 jobs at 20 ms with game line cache off, in-window cache
  off, or both off. All engine exits 0, CLI/win/unit receipts complete, no
  FD. With game line cache off the candidate-on arm returns T7 and commits
  T3 depth 4 (H4 12,243 units); with only in-window off it remains T8 and
  commits depth 3 (H4 16,042). With both off, both composite modes win T7.
  These settings shift finite-budget work and are not a safe default fix.
  Receipts: `logs/mana-proto-a/bpcomp1057-gods1519162/budget-sweep/cache/`.
- **Gods game-line-cache verification (2026-12-14 ~10:01 UTC):** frozen bpc1
  original-arm off/on jobs at 20 ms, with `MTG_GAME_LINE_CACHE_VERIFY=1`.
  Both win T7 with the same digest. The on job recomputed 798 cache hits:
  213 answers disagreed beyond the queried cutoff, **zero were material**;
  1,965 early returns were not verified. The off job likewise has zero
  material disagreements among 620 verified hits. This is consistent with
  cache-sensitive finite-budget scheduling, not proof of a cache defect or
  safe setting. Exact receipts and coverage caveat:
  `logs/mana-proto-a/bpcomp1057-gods1519162/budget-sweep/glc-verify/`.
- **Composite Gods per-pass handouts (2026-12-14 ~10:55 UTC):** candidate
  commit `f48cb46d1` adds two print-only P17 fields for shipped/composite
  handouts, source tree `27bea7356560f785a129c6887bb02d3722b06b97`.
  Its Release binary SHA is `ee2d41ca02408779af9e5fae82031628fd21fd67acc0fd051345ee75ec05d30c`.
  Exact original-arm off/on T7/57,019 and T8/79,930 controls pass. T3 H4
  costs 3,281 off / 16,042 on but hands out **zero** composite variants in
  either arm; the on game's 437 handouts are in other passes. With
  `MTG_P17_ISOLATE=1`, both H4 passes cost 16,042 and have zero handouts;
  off commits depth 4 at 17,668 T3 units, on adds a deferred H3 pass with
  18 composite handouts and commits depth 3 at 18,073 units. This supports
  cache-history and scheduling diagnosis, not a safe default or pruning
  rule. Full report/receipts:
  `logs/mana-proto-a/bpcomp1057-gods1519162/budget-sweep/p17-handouts/`.
  Follow-up candidate commit `3c5154c32` adds print-only deferred-pass
  selection trace (binary SHA `fea5513a881dc0ec1842b13d2887d10d005666d862231b05fddcdbac092b1ac0`,
  source tree `6f3b3750aeaf200d27f25b7b90a10dd695c0be79`). Four paired
  default/cache-isolated control outcomes and units remain exact. In both
  lever-on jobs, T3 `cd_finish` records `first=7 held=7/c4 second=6/c3
  take=1`: the shallower, beyond-horizon T6 forecast replaces the held
  beyond-horizon T7 forecast, after which actual play wins T8. The immediate
  selection mechanism is identified; a comparable-depth repricing or other
  quality-preserving repair remains untested. Receipts in `p17-handouts/cd-trace/`.
- **Composite deferred-depth guard focused result (2026-12-14 ~11:15 UTC):**
  candidate commit `65b01c460` adds `MTG_DVS_DEFER_DEPTH_GUARD` default off,
  a comparison-only finite-budget guard against taking a shallower unverified
  deferred forecast over the held line. At unlimited budget the guard is
  inactive; no branches are pruned. Binary SHA
  `bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`.
  All 28 focused jobs complete: guard-on Gods 1519162 original and A both
  recover T7/54,410 units, digest `acc05fecc262009e`, from guard-off
  T8/79,930; all six EDF play and six EDF d8/b0 jobs remain identical
  guard-off/on in win turn, digest and units. The existing EDF 1519243
  original-only FD line matches prior candidate receipts in both settings.
  The candidate remains comparison-only pending q1 and broad fresh quality/CPU.
  `run-q1.py` pins the exact next q1 comparison but has not been launched
  while the Alchemist recovery owns the big-run slot. `analyze-q1.py`
  self-tested against all 880 archived q1 jobs / 8,800 games with zero
  changes, identical units/CPU and identical FD lines. Report and exact
  receipts: `logs/mana-proto-a/bpcomp1057-depth-guard/`.
- **Guard-on q1 launched beside the depth-8 long tail (2026-12-14 13:04 UTC):**
  the previous q1's two-worker heartbeat peaked at 2.1 GiB. Frozen Alchemist
  PID 616248 used 2.43 GiB and MemAvailable was 38.26 GiB at launch. A
  guarded `run-q1.py --overlap-profile-pid 616248` preflight verified the
  exact live profile command, candidate source/binary/manifest pins, profile
  RSS <=4 GiB and available memory >=30 GiB. It admitted the two-slot q1 job
  under a 16 GiB per-process cap while the one-worker depth-8 retry remains
  in its long tail. Output: `S8/bpcomp1057-dg-q1-1065/`, 880 jobs / 8,800
  games, guard on in both arms. Both jobs have same-conversation waiters and
  memory monitoring. Q1 has no verdict until terminal analysis.
- **Guard-on q1 complete; full candidate launched (2026-12-14 14:16 UTC):**
  exact 880 jobs / 8,800 games terminal, engine exit 0, five FD lines
  byte-identical to guard-off. Guard-on versus off changes only Gods
  1519162 in both arms, T8/79,930 to T7/54,410. Against frozen i137,
  only EDF 1519426 improves T5->T4 in both arms and A 1519700 improves
  T6->T5; zero q1 games worsen, EDF paired sum -4->-5, other deck sums
  unchanged. Candidate units/i137 are 1.07385 original and 1.07426 A.
  Job CPU across separately loaded q1 runs is confounded; broad CPU is
  pending. Exact report and every win/unit receipt:
  `logs/mana-proto-a/bpcomp1057-depth-guard/q1-complete/`.
  The 69-deck held-out candidate population started under
  `S8/bpcomp1057dgfull1069/` on seeds 1524000-1524999 with 28 workers,
  an 18 GiB RSS cap and both comparison flags on. Launched manifest SHA
  `8807dee4a735f652f01b95fb45bf89a9bcc412b407b018309fbaba4ae21fafc7`
  matches the prepared manifest. At preflight, Alchemist d8 profile PID
  616248 used 10.86 GiB, MemAvailable was 30.31 GiB, and prior frozen
  28-worker populations peaked near 11.2 GiB. This uses CLAUDE.md's
  long-tail overlap exception; both processes have same-conversation
  waiters and memory checks. Full candidate has no terminal verdict yet.
- **Full candidate interim checkpoint (2026-12-14 15:59 UTC):** exact live
  candidate engine PID 641849 has produced 10,259 paired win/unit jobs;
  51/69 decks have all 1,000 seeds in both arms. Among complete decks,
  four improve (Elves -16, Bruna -4, EldraziDisplacerFlicker -8,
  UnpredictableCyclone -1 summed win turns), 47 tie and none worsen.
  This is an incomplete-population observation, not the final quality/CPU
  verdict. EldraziDisplacerFlicker has one later A game, seed 1524845,
  original T3/A T4. AccomplishedAlchemist has five later A games despite a
  net-zero deck sum. The candidate A-only depth-8 replay runner
  `logs/mana-proto-a/bpcomp1057-depth-guard/recover-full-later.py` is pinned
  to the candidate source, binary and full manifest and waits for a terminal
  full result before accepting a later/lost seed. It was committed/pushed as
  `4e3a86e97`; no replay has launched. Frozen Alchemist d8 profile PID
  616248 remains live without a win row; the two engine processes together
  use about 25 GiB RSS, with roughly 14 GiB MemAvailable. The repository
  reference-safety scan passed across 148 worktrees at ~15:50 UTC.
- **Composite full candidate terminal (2026-12-14 ~16:21 UTC):** all 13,800
  jobs / 138,000 games completed with engine exit 0; analyzer verified all
  paired seeds, win/unit rows and input hashes. On fresh 1524000–1524999,
  A has **5 better / 64 tied / 0 worse** deck means, 35 earlier / 6 later /
  1 recovered / 0 lost games, and 426 same-turn digest changes. Candidate
  A/original in-game thread CPU is **1.06650**; deterministic units 1.00134.
  The CPU ratio is within candidate and is not the candidate-vs-i137 causal
  cost. All 15 forecast-divergence seeds appear in both arms. The EDF later
  seed 1524845 original T3/A T4 recovered A T3 at candidate d8/b0, same
  digest as original play, with exit 0, one CLI banner and no FD. The other
  five later games are Alchemist seeds 1524012, 1524063, 1524479, 1524804
  and 1524885; their d8/b0 checks remain owed. Full report, per-game data,
  all 27,600 win/unit receipts, FD classification and EDF recovery:
  `logs/mana-proto-a/bpcomp1057-depth-guard/full-complete/`. Adoption stays
  on hold until every later A game recovers; older frozen-i137 Jumbo losses
  and causal composite CPU also remain unresolved.
- **Composite full candidate d8 gate closed (2026-12-14 ~16:28 UTC):** all
  five Alchemist later games in the new held-out block recovered under
  the pinned candidate binary and both comparison flags, each with exit 0,
  one depth-8/unlimited CLI banner and no FD. Seeds 1524012, 1524063,
  1524479 recovered A T5 from play T6; 1524804 and 1524885 recovered
  A T4 from play T5. Each used one worker and stayed within a 12 GiB cap.
  With EDF 1524845 already recovered, **all six later A games in the
  complete candidate block recover at d8/b0**. Exact manifests, traces,
  win/unit files, streams and SHA-256 receipts are in
  `logs/mana-proto-a/bpcomp1057-depth-guard/full-complete/recover/`.
  Both strict gates pass for this new candidate block, but hold adoption:
  older Jumbo Cactuar play losses, the six frozen-i137 Alchemist d8 checks
  and candidate-vs-i137 causal CPU remain unresolved. The first frozen
  Alchemist profile is still live and has no win row.
- **Known Jumbo losses persist on composite (2026-12-14 ~16:31 UTC):** a
  four-job candidate play replay checked the archived fresh1049/1051
  manifest templates byte-for-byte except job identity/seed fields. On
  seed 1519021 candidate original/A remains T4/T5 with exact frozen-i137
  digest and units in both arms; on 1520125 it remains T3/T4, also exact.
  Candidate d8/b0 both-arm replay exits 0, four CLI banners, no FD, and
  recovers 4/4 and 3/3 with same digest within each seed. The composite
  guard does not repair these finite-budget play losses. Receipts are under
  `logs/mana-proto-a/bpcomp1057-depth-guard/full-complete/known-jumbo/`.
  A matched 5,000-seed candidate Jumbo remeasure on current-i137 blocks
  will determine whether other gains offset the known +2.
- **Matched candidate Jumbo remeasure complete (2026-12-14 ~16:37 UTC):**
  candidate guard-on, seeds 1519000–1523999, 5,000 per arm, one pooled
  1,000-job/10,000-game batch on the exact fresh1049/1051/1055/1057/1059
  Jumbo play templates. Engine exit 0, all paired win/unit rows and input
  hashes checked, no FD. Candidate Jumbo is **net +2**: block deltas
  +1/+1/0/0/0, exactly 1519021 and 1520125 later under A, no earlier
  offset. Mean original 4.0530/A 4.0534, paired delta +0.0004 (SE
  0.000283); A/original CPU 1.2494 and units 1.0728 on this deck.
  Compared per seed to frozen i137, only 1519019 changes win turn, T4→T3
  in BOTH arms; paired deficit remains +2. Full receipt and per-seed diff:
  `logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-i137five-complete/`.
  This large matched sample **fails the user's strict every-deck net-≤0
  adoption bar**, despite the new 1,000-seed candidate full population's
  Jumbo net zero. Hold adoption. The first frozen Alchemist d8 profile
  remains live and unresolved.
- **Comparison-only Jumbo b40 population launched (2026-12-14 ~18:39 UTC):**
  `run-jumbo-b40.py` pins the composite candidate binary/source and exact
  5,000-seed-per-arm matched Jumbo manifest above, changing only the per-job
  play budget to 40 ms. The deck's play depth remains 6. One worker under a
  4 GiB cap is live in `S8/bpcomp1057dg-jumbo-b40/` (runner PID 709646,
  engine PID 709666). `check-jumbo-b40.py` is prepared to validate and archive
  all 10,000 per-game outcomes at terminal status. This tests a possible
  deck-specific budget mitigation; no shipped profile or adoption state was
  changed. The two Alchemist first-seed d8 jobs remain live.
- **Comparison-only Jumbo b40 complete (2026-12-14 ~19:13 UTC):**
  all 1,000 jobs / 10,000 games exited 0 with exact play-depth-6/40 ms
  banners and no forecast divergence. Every one of the 5,000 paired seeds
  has the **same win turn** in candidate original and A: means 4.0514/4.0514,
  net 0, no earlier/later/recovered/lost games. Against the published
  candidate b20 sample, old changed 10 win turns and A changed 12, including
  recovery of both known A-later seeds. Within this b40 candidate batch,
  A/original in-game CPU is 1.2150 and units 1.0641; these are not the
  causal b40-versus-b20 CPU cost. All win/digest/unit rows, 2,000 win/unit
  files, exact manifest, streams, report and SHA receipts were verified and
  archived under `logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-b40-complete/`.
  This meets the Jumbo paired net≤0 bar **at 40 ms only**; the shipped 20 ms
  setting still fails, and b24 plus both Alchemist d8 tails remain live.
- **Focused Jumbo budget grid complete (2026-12-14 ~18:48 UTC):**
  the exact two known A-later candidate seeds, both arms, at play depth 6 and
  budgets 20/24/28/30/32/36/40 ms all completed (28 games), one worker,
  no forecast divergence. Both are +1 at 20 ms and tie at every tested
  budget from 24 through 40 ms: 1519021 old/A T4/T4, 1520125 T3/T3.
  Source, binary, templates, win/digest/unit rows and SHA receipts are in
  `logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-budget-grid-complete/`.
  This locates a local threshold, not a large-sample quality verdict; a
  full matched 24 ms sample is needed before considering the cheaper budget.
- **Comparison-only Jumbo b24 population launched (2026-12-14 ~18:51 UTC):**
  the same pinned composite binary and exact 5,000-seed-per-arm Jumbo
  manifest as b40, changing only each play budget to 24 ms. The budget
  runner and checker now accept `JUMBO_BUDGET_MS=24` while retaining b40 as
  the default. One worker under a 4 GiB cap is live in
  `S8/bpcomp1057dg-jumbo-b24/` (runner PID 712544, engine PID 712562),
  beside the b40 comparison. No shipped profile was changed. The per-game
  net and any new later games must be checked at completion.
- **Comparison-only Jumbo b24 complete (2026-12-14 ~19:19 UTC):**
  all 1,000 jobs / 10,000 games exited 0 with exact play-depth-6/24 ms
  banners and no forecast divergence. **All 5,000 paired seeds tie on win
  turn**, original/A means 4.0528/4.0528, net 0, no earlier/later/recovered/
  lost games. Against the candidate b20 sample, original changes 3 win
  turns and A changes 5; the two extra changes are the known A-later games
  recovering. A/original within-run CPU is 1.2429 and units 1.0709.
  Deterministic work versus b20 rises 12.46% original / 12.26% A, much less
  than b40's 46.61% / 45.41%. Cross-run CPU time is strongly load-confounded
  (the b24 run reports less CPU than b20 despite more work) and is not a
  causal budget-cost estimate. Every win/digest/unit row, 2,000 win/unit
  files, manifest, streams, report and SHA receipts were verified and
  archived under `logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-b24-complete/`.
  This shows a **comparison-only** deck-specific 24 ms mitigation for the
  matched Jumbo sample; shipped b20 still fails the user's strict bar.
  No play profile, source default, GT, ledger or adoption state changed.
- **Independent Jumbo b24 hold-out prepared (2026-12-14 ~19:22 UTC):**
  `run-jumbo-full-b24.py` selects the candidate full 69-deck population's
  1,000 fresh Jumbo seeds (1524000–1524999), both arms, pins its archived
  manifest/source/binary and changes only budget 20→24 ms. The paired b20
  outcomes all tie in that block, but b24 must be checked independently
  before extending the mitigation claim to the full candidate population.
  `check-jumbo-full-b24.py` will verify every per-game row and archive it.
  The runner was held while frozen Alchemist d8 was live and MemAvailable
  was below 8 GiB; its preflight enforced both conditions.
- **Frozen Alchemist first-seed profile terminal, inconclusive
  (2026-12-14 ~20:04 UTC):** exact i137 A-only AccomplishedAlchemist
  1523401 at depth 8/unlimited ran 7 h 23 m, then its own 36 GiB RSS
  watchdog exited 137 with no win/unit pair. It had one CLI banner and no
  forecast divergence. The checker validated all 320 jemalloc snapshots;
  largest symbolized live allocation estimate was 38,239.6 MB, with major
  samples in breakpoint walking and plan vectors. The allocation profile
  does not prove a leak or a recovery result. Exact manifest, streams,
  profile tar, peak text, report and SHA receipts are under
  `logs/mana-proto-a/fresh1059-complete/recover/f1059b-profile36-1523401/`.
  Earlier 16/30 GiB attempts also ended without this game's row. **This
  remains an unresolved d8 gate, not an A loss.** The candidate guard-on
  1523401 d8 replay continues separately at 12 GiB and has no row yet.
- **Independent Jumbo b24 held-out block complete (2026-12-14 ~20:09 UTC):**
  candidate guard-on, fresh seeds 1524000–1524999 from its complete 69-deck
  population, 1,000 per arm, only Jumbo budget changed 20→24 ms. All 200
  jobs / 2,000 games exit 0, depth-6/24 ms banners exact, no forecast
  divergence. **Every paired seed ties**, original/A means 4.0260/4.0260;
  both arms improve seed 1524932 T5→T4 relative to b20. A/original within
  this run CPU 1.2389, units 1.0704; neither ratio measures b24-vs-b20
  causal CPU cost. Full per-game rows, 400 win/unit files, manifest, streams,
  report and SHA receipts are under
  `logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-full-b24-complete/`.
  This independently supports the **comparison-only** 24 ms Jumbo
  mitigation on both the 5,000-seed matched block and candidate's full
  held-out block. The shipped 20 ms profile still fails and was not changed.
- **Second full candidate held-out population launched (2026-12-14
  ~20:14 UTC):** `freshN.py` now accepts an explicit comparison-only
  `FRESH_JUMBO_BUDGET_MS` numeric override; unset keeps all prior manifests
  unchanged. Its preflight produced the prior full candidate's 13,800-job
  manifest exactly with seed fields +1,000 and only Jumbo jobs at 24 ms;
  expected SHA-256 `b02b63dc7dcb9ac20076032ec33404722ddbebb03e8a5fc82aadf8a63d99e8ef`.
  A separate unset-option prep-only run matched the old template after the
  same seed shift, SHA-256 `cc6035a81431987f89ec9fe83c046ae7b322f1b57d3fd86415304f3f5351426e`.
  All 381 input hashes match the archived full run. The new 69-deck × 1,000
  fresh-seed-per-arm batch (1525000–1525999) is live in
  `S8/bpcomp1057dg-full-b24-1525000/`, driver PID 745036, engine PID
  745095, 28 workers and an 18 GiB per-process cap. Guard and composite
  flags are shared across both arms; A flags remain trial-only. The
  candidate first-seed d8 run is the one-worker small lane beside it.
  No result, recovery verdict or adoption follows until the batch and its
  per-game analyzer finish. Shared defaults/profile/GT/ledger are untouched.
- **Jumbo budget tradeoff clarified (2026-12-14 ~20:52 UTC):** archived
  5,000-seed b20/b24 per-game rows show exactly five budget-driven win-turn
  changes. The 24 ms setting fixes the two A-only b20 losses (1519021 and
  1520125); both arms improve at 1520531 T4→T3 and 1522758 T8→T7, and
  both arms worsen at 1522949 T4→T5. The latter is an absolute quality
  regression hidden by the tied A-versus-original paired score. The
  published `jumbo-b24-complete/report.md` and receipt now list every flip.
  An exact single-seed play-depth-6 grid on 1522949, both arms at 20/24/
  28/32/36/40 ms, exited 0 with 12 exact CLI banners, zero forecast
  divergences, and b20/b24 win/digest/unit rows identical to the archived
  5,000-seed populations. Both arms win T4 at 20 ms and T5 at **every**
  tested budget from 24 through 40 ms. The grid, validator and receipt are
  `logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-1522949-grid-complete/`.
  An exact two-arm depth-8/unlimited follow-up then exited 0, with two CLI
  banners, zero forecast divergences and both arms winning **T4** with the
  same digest `48117ae185fa6abf`. The turn-4 line is reachable at
  unlimited budget; the 24–40 ms regression is a finite-budget choice
  effect on this seed. Its manifest, per-game rows, traces, streams and
  12-file SHA receipt are under `logs/mana-proto-a/bpcomp1057-depth-guard/
  jumbo-1522949-d8-complete/`. No profile or default changed.
- **Matched Jumbo budget CPU replay prepared (2026-12-14 ~20:52 UTC):**
  `run-jumbo-budget-cpu.py` selects 400 exact Jumbo seeds per arm, including
  both known b20 A-later seeds, and will run one worker serially in
  20/24/24/20 ms order. `check-jumbo-budget-cpu.py` will verify all 20 ms
  per-game rows against the archived 5,000-seed candidate population,
  verify repeat identity, and archive a geometric ABBA CPU ratio. Its
  preflight holds until the 69-deck b24 population and candidate Alchemist
  first-seed d8 replay are terminal; it has **not launched**. This will
  measure the budget cost on a focused matched slice, not all-deck CPU.
- **Second full candidate population: first A-later replay
  (2026-12-14 ~20:56 UTC):** Unpredictable Cyclone completed its entire
  1,000-seed paired deck slice before the other decks finished. It has one
  A-earlier game (1525042, original T5/A T4) and one A-later game
  (1525752, original T4/A T5), net zero. The completed-deck mode of
  `recover-full-later.py` verified all 200 Cyclone job win/unit files, the
  pinned 13,800-job manifest, source tree and binary, then ran an exact
  A-only depth-8/unlimited replay of 1525752. Engine exit 0, one CLI
  depth/budget banner, no forecast divergence; A wins **T4** with digest
  `4ab612c7214ef17f` and 4,524 units, recovering the original play turn.
  `archive-full-b24-recovery.py` independently checked the play rows and
  replay and published the manifest, trace, streams, win/unit rows and
  eight-file SHA receipt in `logs/mana-proto-a/bpcomp1057-depth-guard/
  full-b24-recover/UnpredictableCyclone-1525752/`. The rest of the 69-deck
  population and candidate Alchemist first-seed d8 replay remain live;
  no all-deck quality verdict follows yet.
- **Second full candidate population: Alchemist deck and recovery gate
  (2026-12-14 ~21:15 UTC):** all 1,000 paired Accomplished Alchemist
  seeds in the 1525000 block are present, with original mean 4.886 and
  A mean 4.884: eight A-earlier, six A-later, net −2 summed win turns.
  The six later seeds are 1525006, 1525162, 1525190, 1525208,
  1525219 and 1525464. Exact pinned candidate A-only depth-8/unlimited
  replays for **all six** exited 0, each with one CLI banner and no
  forecast divergence; A won at the original play turn 4, 6, 7, 5, 4
  and 5 respectively. `recover-full-later.py` now supports exact paired
  chunk or completed-deck preflight before the whole population finishes.
  Each recovery has its own manifest, win/unit row, trace, streams and SHA
  receipt under `logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-recover/`.
  The `aa-summary/` checker independently reconciled the complete deck's
  six later seeds with all six archived receipts. This closes the new
  block's Alchemist d8 gate; the older seed 1523401 candidate d8 replay
  remains live and unresolved. The full 69-deck run is still live, so no
  all-deck verdict follows.
- **Second full candidate population: FD stderr repair (2026-12-14
  ~21:22 UTC):** the live stderr has one concurrent-write interleaving at
  Dragons 1525750. The original-arm `[fd-diverge]` line is split before
  its job name by a full unrelated `[mana-play]` line; its continuation
  begins on the next line with `old__Dragons_fresh_c75`. Naive line-wise
  parsing falsely labels this as an A-only Dragons divergence and an
  original-only divergence in c72. `fd_reconstruct.py` now joins exactly
  this split form, retains both raw lines in a repair record, and the
  analyzer validates every parsed job/seed against the manifest. On the
  current partial stderr it finds eight FD records across four games,
  **all in both arms**, with one repaired record. On the prior complete
  candidate population it reproduces 30 lines / 15 both-arm games with
  zero repairs. `archive-full-b24-1525000.py` will retain and verify the
  raw repair evidence at completion. This is an analysis correction,
  not an engine/source change or a final FD verdict for the live batch.
- **Second full candidate population: Dragonstorm recovery
  (2026-12-14 ~21:53 UTC):** two more A-later games appeared in completed
  paired chunks of the live 1525000 block: Dragonstorm 1525305 and
  1525413, each original T4/A T5 at play settings. Pinned candidate
  A-only depth-8/unlimited replays both exited 0, recovered T4, and had
  no forecast divergence. Their digests are `d2144c6238ea38fb` and
  `e6dd84a21e861709`; units are 7,793 and 23,044. The independent
  archive verifier checked each against its paired play rows and saved
  complete eight-file receipts under `bpcomp1057-depth-guard/
  full-b24-recover/Dragonstorm-1525305/` and `Dragonstorm-1525413/`.
  At 21:52 UTC, 4,757 paired chunks (46 complete decks) had nine
  A-later games, and all nine were archived as recovered. The full
  population and older Alchemist first-seed replay are still live.
- **Second full candidate population complete (2026-12-14 ~22:23 UTC):**
  the 28-worker engine exited 0 after all 13,800 jobs / 138,000 games.
  `analyze1017.py` initially found one missing metric because the already
  identified Dragons 1525724 `[mana-play]` line was embedded after the
  split `[fd-diverge]` prefix in concurrent stderr. The analyzer now
  restores exactly that embedded metric from the preserved raw repair
  record; it requires a finished job and rejects a duplicate game key.
  All job/game, win, unit, source-input and manifest checks then passed.
  The independent full archive verifier retained both raw stderr lines,
  all win/unit files, the complete per-game data and SHA receipt under
  `bpcomp1057-depth-guard/full-b24-1525000-complete/`.
  Deck means: **4 better / 64 tie / 1 worse**. Elves −0.022,
  EldraziDisplacerFlicker −0.004, AccomplishedAlchemist −0.002 and Bruna
  −0.001; **Dragonstorm +0.002** (two A-later games, no earlier offset).
  There are 37 A-earlier and 10 A-later games, no lost or newly recovered
  wins. Within-run A/original CPU is 1.07084; this is not the causal
  Jumbo budget cost. Twelve FD lines form six games, all in both arms;
  one stderr repair was required. The first nine A-later games have
  archived candidate d8/b0 recoveries; NivMizzetCombo 1525603 is the
  tenth and its exact one-worker d8/b0 replay remains live. The older
  AccomplishedAlchemist 1523401 d8/b0 replay is also live. The strict
  per-deck adoption bar fails on Dragonstorm even if Niv recovers, so
  keep the composite candidate comparison-only and do not change shared
  defaults/profile/ground truth/ledger.
- **Dragonstorm full-population deficit isolated (2026-12-14
  ~22:35 UTC):** exact frozen-i137 and candidate one-game replays of
  1525305 and 1525413, both arms, all reproduce their archived play
  turns/digests/units. An explicit four-way candidate ablation of
  `MTG_BP_DEV_SEQ_ALL` and `MTG_DVS_DEFER_DEPTH_GUARD` shows that
  `SEQ_ALL=1` changes **original** 1525305 from T5 to T4 while A stays
  T5; `SEQ_ALL=0` matches frozen i137 exactly in all four per-game rows.
  The guard has no effect on either seed. Seed 1525413 is old T4/A T5
  in frozen i137 and every candidate configuration, so that finite
  deficit predates the composite fix. Both A games recover T4 at
  candidate d8/b0, as archived above. All focused jobs exited 0 at the
  exact depth-5/20-ms play profile with no FD. The checker also retained
  an exploratory unset-flag run as a setup erratum: `SEQ_ALL` defaults
  on in this candidate source, so leaving it unset cannot isolate its
  effect. Valid controls use explicit 0/1. Full manifests, streams,
  per-game rows, report and SHA receipt are under
  `bpcomp1057-depth-guard/dragonstorm-frozen-ablation-complete/`.
  This narrows the new quality gap but does not meet the per-deck
  adoption bar. No shared setting changed.
- **Third full candidate population launched (2026-12-14 ~22:36 UTC):**
  after the 1525000 batch reached `COMPLETE`, the same pinned composite
  guard-on candidate and comparison-only Jumbo 24 ms setting started a
  fresh 69-deck × 1,000 paired-seed batch, seeds 1526000–1526999. Its
  manifest is exactly the previous full b24 manifest with seed and game
  index shifted +1,000, SHA-256
  `b742d457d3f4a15612c88f9b52f59a70575cc122da395830bbed8552f10e88d1`.
  `freshN.py` pinned the candidate binary/source, verified clean source
  inputs and launched 28 workers at an 18 GiB per-process RSS cap under
  `S8/bpcomp1057dg-full-b24-1526000/` (driver PID 779682, engine PID
  779740). Both shared flags are on in both arms; A flags are trial-only.
  The older Alchemist and new NivMizzetCombo d8/b0 replays remain in the
  one-worker small lane. The two serial CPU runners' preflights now also
  require this new big batch to terminate, preserving an uncontended CPU
  comparison. No new population result or adoption follows yet.
- **Third full candidate population and d8 gate complete (2026-12-15):**
  the 1526000–1526999 28-worker batch exited 0. The analyzer verified
  all 13,800 jobs and 138,000 games; the independent archive checker
  pinned the manifest, source tree and binary, compared the shifted
  1525000 job templates, classified every FD line and retained raw
  engine streams, per-game win/unit data and SHA receipts under
  `bpcomp1057-depth-guard/full-b24-1526000-complete/`.
  Deck means are **3 better / 65 tie / 1 worse**: Elves −0.009,
  EldraziDisplacerFlicker −0.001, NivMizzetCombo −0.001 and
  **Goblins +0.001**. There are 15 A-earlier and five A-later games,
  no lost or newly recovered wins. Within-run A/original thread CPU
  is 1.06925; that does not isolate the composite's causal cost.
  Thirty-one FD lines span 16 games: 15 in both arms, one original-only,
  none A-only; no stderr repair was needed.
  Exact pinned candidate A depth-8/unlimited replays of all five later
  games exited 0, recovered by the original play turn and had no FD:
  AccomplishedAlchemist 1526678/1526728/1526772, EDF 1526635 and
  Goblins 1526322. The all-deck checker reconciled every replay receipt
  against the complete population's paired play rows and published
  `bpcomp1057-depth-guard/full-b24-1526000-recover/all-deck-summary/`.
  This closes the third population's recovery gate. The strict per-deck
  adoption bar still fails on Goblins (+1 summed turn here) and on
  Dragonstorm (+2 in the earlier 1525000 population). Older AA 1523401
  and the matched CPU measurements remain open. No shared default,
  profile, ground truth, ledger or reference changed.
- **Dragonstorm play-budget mitigation probe (2026-12-14
  ~22:45 UTC):** exact candidate two-arm, two-seed depth-5 jobs at
  20/24/32/40/80 ms all exited 0, had the expected 20 CLI budget
  banners and no FD. The 20 ms win/digest/unit rows exactly match the
  completed 1525000 population. At 24 ms both A-later games remain.
  At 32, 40 and 80 ms A catches up on 1525413 (both T4), but
  **1525305 becomes T5 in both arms**: the original arm loses its T4
  line, and a paired tie would hide that absolute regression. This
  mirrors the Jumbo budget caveat; the two seeds do not justify a
  simple Dragonstorm budget increase. Report, manifest, all 20 win/unit
  rows, streams and SHA receipt are under
  `bpcomp1057-depth-guard/dragonstorm-budget-grid-complete/`.
  No shared budget/profile/default changed.
- **Third population: first A-later recovery (2026-12-14 ~22:47 UTC):**
  at 1,517 completed win/unit jobs, 758 paired chunks across seven
  complete decks showed one A-later game: Goblins 1526322, original
  T3/A T4. `recover-full-later.py` verified the pinned 1526000 manifest,
  exact paired play rows, source/binary and memory headroom, then ran
  candidate A at depth 8 with unlimited budget. It exited 0 and won
  **T3**, digest `34b1c87e556b9bf2`, 18,810 units, no FD. The
  population-aware archive verifier retained the manifest, play rows,
  replay, trace, streams and SHA receipt under
  `bpcomp1057-depth-guard/full-b24-1526000-recover/Goblins-1526322/`.
  The full population remains live, so no deck-mean verdict follows.
- **Third population: complete Goblins deck slice (2026-12-14
  ~22:51 UTC):** all 100 paired ten-game chunks are present in both
  arms. Original mean **3.718**, A mean **3.719** across 1,000 seeds;
  1526322 is the sole changed win turn (T3→T4), with no A-earlier
  offset. Its A depth-8/unlimited replay recovered T3 as above.
  The strict per-deck adoption bar still fails: a +1 summed turn is
  not neutral even when the later seed recovers at d8/b0. The full
  69-deck analyzer is pending; no other deck verdict is inferred.
- **Third population: Goblins loss predates composite (2026-12-14
  ~22:53 UTC):** one-game frozen-i137 and candidate controls of 1526322
  use the exact depth-7/60-ms Goblins play template, both arms.
  Candidate replays match the population's win/digest/unit rows; frozen
  i137 also gives original T3/A T4 with the same two digests. Search
  units differ slightly between binaries, but neither win turn changes.
  All four jobs exit 0 without FD. Thus this +1 Goblins deficit was
  already present in prototype A and is not introduced by the
  composite candidate. The 1,000-seed deck still fails the strict
  adoption bar. Full focused manifest, rows, streams, checker, report
  and SHA receipt are under
  `bpcomp1057-depth-guard/goblins-frozen-1526322-complete/`.
- **Second population CPU concentration (2026-12-14 ~22:54 UTC):**
  the complete 1525000 result's per-game thread CPU sums are
  99,259.1 s original and 106,290.6 s A, an A/original ratio
  **1.07084** and 7,031.5 s extra in this one 69-deck population.
  Every deck has positive A-minus-original CPU. EDF contributes
  +874.8 s (1.352×), AccomplishedAlchemist +639.5 s (1.410×),
  Cyclone +626.9 s (1.176×), and Gods +626.7 s (1.056×);
  those four account for 39.4% of the summed difference. The top
  eight account for 61.1%. These are within-candidate A-vs-original
  costs, **not** the causal cost of the composite fix versus frozen
  i137 or of Jumbo's 20→24 ms budget change. The serial matched
  CPU runners remain gated on the live long-tail and population jobs.
- **Goblins budget probe is nonmonotonic (2026-12-14 ~23:01 UTC):**
  exact candidate depth-7, two-arm seed 1526322 replays at 60, 80,
  120 and 200 ms all exited 0 with eight matching CLI budget banners
  and no FD. The 60 ms win/digest/unit controls match the third
  population exactly (original T3/A T4). Original stays T3 at every
  tested budget; A wins T3 at 80 ms, returns to T4 at 120 ms, then
  wins T3 again at 200 ms. This one-seed nonmonotonicity is a
  finite-budget search-choice effect, not evidence that a simple
  Goblins budget increase safely fixes the +1 deck mean. All rows,
  streams, manifest, report and SHA receipt are in
  `bpcomp1057-depth-guard/goblins-budget-grid-complete/`.
  No shared profile or default changed.
- **Second candidate population d8 gate complete (2026-12-14
  ~23:03 UTC):** the last pending A-later game, NivMizzetCombo
  1525603 (original T5/A T6 at play settings), completed an exact
  pinned candidate A depth-8/unlimited replay after roughly 51
  minutes. Engine exit 0, one CLI depth/budget banner, no FD; A won
  **T5**, digest `831b5e04db3442ff`, 24,915,996 units. Its independent
  per-seed archive verifier checked the play rows, replay, source,
  binary and manifest and saved trace, streams, win/unit row and SHA
  receipt under `bpcomp1057-depth-guard/full-b24-recover/
  NivMizzetCombo-1525603/`. The all-deck recovery checker then
  reconciled **all ten** later games in the complete 1525000
  population against their archived receipts and exact population
  per-game rows: all ten recover by the original play turn at d8/b0,
  no FD. `full-b24-recover/all-deck-summary/` holds the verified table
  and SHA receipt. This closes that population's d8 gate, but its
  Dragonstorm +0.002 deck mean still fails adoption. The older
  Alchemist 1523401 and third population remain live.
- **Causal composite CPU replay prepared (2026-12-14 ~17:36 UTC):**
  `logs/mana-proto-a/bpcomp1057-depth-guard/run-cpu-match.py` pins both
  source trees, binary hashes and the archived q1 manifest, then selects
  four ten-game chunks per arm in each of its ten decks. It will run one
  worker serially in frozen/candidate/candidate/frozen order and verify
  repeat win/unit identity. The existing q1 cross-run CPU comparison is
  confounded by very different concurrent loads. This focused replay has
  **not launched**: its preflight requires both first-seed Alchemist d8
  jobs and the 69-deck b24 batch to be terminal, plus at least 16 GiB
  available, so it cannot overlap the heavy population. It will estimate
  candidate-vs-i137 cost on 800 matched play-setting games per run, not
  all-deck CPU or the adoption gate. `check-cpu-match.py` is prepared to
  verify every terminal per-game row against the published q1 archives and
  publish the serial CPU receipt; it must not run while the replay is live.
- **Matched CPU measurement launched with isolated background tail
  (2026-12-15):** after the third 69-deck batch completed, the exact
  1523401 Alchemist d8 retry was still using one search thread and about
  6 GiB RSS, with 36 GiB available. Its four threads were pinned from
  affinity `0-31` to sibling CPUs `0,1` on physical core 0; restore its
  original affinity after the CPU measurements if it remains live.
  The serial q1 frozen/candidate/candidate/frozen CPU runner is pinned to
  CPU 2 on a separate physical core. Its revised preflight verifies the
  live Alchemist PID 676305 and exact manifest/binary, both terminal
  full-b24 populations, both source trees and binary hashes, and 80 jobs
  / 800 games per pass. Runner PID 811244; scratch
  `S8/bpcomp1057dg-cpu-match/`. The checker will retain the tail state
  and CPU affinity and report ABBA repeat drift; one background search
  thread can still affect shared-cache timing, so the result is a
  focused matched estimate, not a quiet-machine all-deck CPU verdict.
  The Jumbo 20/24-ms CPU runner has the same preflight and isolation
  policy and remains unlaunched until this sample finishes.
- **Matched composite CPU sample complete (2026-12-15):** four serial
  800-game q1 passes exited 0 in frozen/candidate/candidate/frozen order.
  The checker verified all 80 job rows per pass and every win turn,
  digest and unit count against the archived frozen i137 and guard-on
  candidate q1 data, plus exact within-arm repeat identity. In-game
  thread CPU ms were 1,233,126 / 1,245,515 / 1,234,857 / 1,235,537.
  Candidate/frozen geometric ABBA ratio **1.004734**. Frozen repeat
  ratio is 1.001955 and candidate repeat ratio 0.991443; the observed
  +0.47% difference is smaller than the candidate's 0.86% repeat drift.
  Frozen/candidate deterministic units are 25,610,120 / 27,727,367
  (ratio 1.082672), with zero win-turn and six digest changes. The
  Alchemist d8 tail was still live on physical core 0 while passes ran
  on core 1. This is a focused estimate with recorded background load,
  not a clean-machine all-deck causal CPU verdict. Exact streams,
  per-game rows, verifier result and SHA receipt are in
  `bpcomp1057-depth-guard/cpu-match-complete/`.
- **Matched Jumbo budget CPU sample complete (2026-12-15):** the pinned
  candidate binary ran 400 shipped seeds per arm at 20/24/24/20 ms,
  800 games per serial pass on CPU 2. All four passes exited 0, every
  20-ms win/digest/unit row matched the published 5,000-seed candidate
  archive, and within-budget repeat rows were identical. In-game thread
  CPU ms were 106,753 / 117,751 / 113,067 / 105,712, giving a
  24/20 geometric ABBA ratio **1.086171**. The 20-ms repeat ratio is
  0.990249 and 24-ms repeat ratio 0.960221, so this focused +8.62%
  cost has about 4% observed repeat drift. Original win turns are
  unchanged at 24 ms on these seeds; A's two known b20 losses,
  1519021 and 1520125, catch up, moving the sampled paired turn sum
  from +2 to 0. The separate 1522949 both-arm T4→T5 regression at
  24 ms still blocks a simple Jumbo profile increase. Report, exact
  rows/streams, verifier result and SHA receipt are in
  `bpcomp1057-depth-guard/jumbo-budget-cpu-complete/`.
  Both CPU samples ran while the exact AA 1523401 d8 tail used physical
  core 0; that background is recorded and limits precision. After both
  samples, the still-live AA process and all its threads had original
  affinity `0-31` restored from `0,1`. It remained CPU active at about
  6.5 GiB RSS after 9 h 47 min, with no win row yet. No shared profile,
  default, ground truth or adoption change follows.
- **Reference safety after CPU publication (2026-12-15 02:30 UTC):**
  `python3 scripts/check_references_safe.py` exited 0 after scanning
  148 checkouts/worktrees. Every untracked or modified reference game
  is protected on origin or the autosave branch. No reference file was
  edited for the mana prototype.
- **Matched instruction screen complete (2026-12-14 ~18:30 UTC):**
  `bpcomp1057-depth-guard/run-instr-match.py` pins the frozen and candidate
  Release binaries/source trees and the q1 manifest, selects one ten-game
  chunk per arm in each of ten decks, and runs frozen/candidate/candidate/
  frozen serially under `perf stat instructions:u`, one worker and a 4 GiB
  cap. All four 200-game passes exited 0. The checker verified every win
  turn, digest and unit count against the published frozen/candidate q1
  archives, plus repeat win/unit hashes. Frozen instruction counts were
  2.927123/2.927147 trillion; candidate 2.781327/2.781325 trillion;
  geometric ABBA candidate/frozen ratio **0.950187**. Frozen/candidate
  deterministic units on these same games are 8.391488/8.654012 million
  (ratio **1.031285**), with zero win-turn and four digest changes.
  Instructions and units move in opposite directions on this focused slice.
  This is not an all-deck CPU-time result or quality gate; the serial CPU
  replay above remains owed after the long-tail d8 jobs. Exact perf CSVs,
  four full win/unit sets, report and SHA receipts are under
  `logs/mana-proto-a/bpcomp1057-depth-guard/instr-match-complete/`.
  Both Alchemist d8 retries remain live and unresolved.
- **Jumbo single-flag diagnosis (2026-12-14 ~17:48 UTC):** 18 frozen-i137
  one-game jobs on the two exact later seeds, original/full-A controls and
  seven single-flag A ablations per seed. Exit 0, all win/unit pairs,
  controls exact to published play, no FD. Disabling core
  `MTG_MANA_SOLVER_AUGMENT` restores original T4/T3, digests and units on
  both seeds; disabling each of the other six enabled prototype flags
  separately leaves A T5/T4 and its digest. Thus the single supporting
  levers are not the repair; preserve the core's useful lines while
  reducing or scheduling its work. Focused evidence only, not an
  all-deck quality result. Receipt and report:
  `logs/mana-proto-a/jumbo-flag-ablation-complete/`.
  A separate four-job print-only stats replay reproduces all controls.
  On 1519021, A makes 74,287 gate asks and admits **zero**; 49,242
  prefilter refusals and 24,494 fast memo hits dominate. This game can
  lose a turn through search cost/scheduling without an admitted A line.
  On 1520125, A makes 19,641 gate asks and admits 345; its search can
  also change through added plans. Neither has a Solve-consider ask.
  Exact `[mana-play]` lines and receipts are under the report's `stats/`.
  A separate print-only walk check preserves both A outcomes and finds
  3,918 / 718 subsets beyond the original scalar bound; the augmentation
  model refuses 2,130 / 427 of them, and none of those refused subsets
  emits a plan. The other widened subsets are **not** covered by that
  emission counter and may hold useful lines. This is diagnostic evidence,
  not permission to prune globally. Receipts: report's `walk-check/`.
  Exact frozen play traces also reproduce every control and locate the first
  divergence on T2 in both seeds: 1519021 old Green Sun's Zenith X1 vs
  A Voyaging Satyr (wins T4/T5), and 1520125 old Chariot of Victory vs
  A Nylea after the same three aura casts (wins T3/T4). These are finite
  search-choice differences, not execution/FD failures. Traces and
  receipts: report's `playtrace/`.
- **Composite on older Alchemist later seeds (2026-12-14 ~16:43 UTC):**
  candidate both-arm play replays of fresh1059 AA 1523401, 1523453,
  1523669, 1523850, 1523885 and 1523948 all preserve the frozen-i137
  original/A win-turn pairs (4/5, 4/5, 5/6, 5/6, 4/5, 5/6). Exact archived
  job templates match except identity/seed fields; engine exit 0, all
  12 win/unit rows and traces, no FD. Some units/digests change. This
  confirms the composite does not remove the old later play outcomes;
  d8/b0 on these older seeds is still owed separately. Receipts:
  `logs/mana-proto-a/bpcomp1057-depth-guard/old-aa1059-play/`.
- **Five older AA candidate d8 recoveries (2026-12-14 ~16:48 UTC):**
  exact candidate A-only depth-8/unlimited replays of old fresh1059 later
  seeds 1523453, 1523669, 1523850, 1523885 and 1523948 all finish
  with exit 0, one CLI banner, no FD and A at the original play win turn
  (T4/T5/T5/T4/T5 respectively). Each used one worker under a 12 GiB cap;
  receipts in `logs/mana-proto-a/bpcomp1057-depth-guard/old-aa1059-d8/`.
  Candidate 1523401 d8 remains live separately at 12 GiB. The frozen-i137
  profiled 1523401 run exited 137 under its 36 GiB cap without a win row;
  that is inconclusive. Candidate wins on the other five do not close the
  first-seed d8 gate.
  `bpcomp1057-depth-guard/archive-old-aa-first.py` is prepared to verify
  the candidate's terminal first-seed output, exact play template, binary,
  CLI banner, FD lines and win/unit pair before archiving it. It will
  treat a cap exit without a successful engine completion as inconclusive.
  The verifier now accepts `--cap-gb N` with separate archive paths per
  cap, so a terminal 12 GiB attempt can be retained before a higher-cap
  retry without overwriting evidence. Do not start a retry while the
  current exact process is live.
- **Five frozen-i137 fresh1059 AA d8 recoveries (2026-12-14 ~17:02 UTC):**
  separate exact frozen A-only depth-8/unlimited replays of 1523453,
  1523669, 1523850, 1523885 and 1523948 all exit 0, one CLI banner
  each, no FD, and A recovers at the original play turn (T4/T5/T5/T4/T5).
  One worker and a 4 GiB cap per seed; source, binary and templates pinned
  to the published fresh1059/30 GiB attempt. All five receipts are in
  `logs/mana-proto-a/fresh1059-complete/recover/f1059b-other-five/`.
  Only first seed 1523401 remains unresolved for frozen i137 and the
  candidate. The frozen-i137 profiled attempt exited 137 without a win
  row; the candidate's exact 12 GiB retry remains live. A cap without a
  win row is inconclusive.
  The provisional adoption assessment is in
  `docs/design/mana-proto-a-adoption-review.md`. The current composite
  candidate fails the strict per-deck bar in the completed 1525000 block
  (Dragonstorm +2) and in the complete Goblins slice of the live 1526000
  block (+1). No adoption or shared default change follows from the
  recoveries. Finish the third population, its later-game d8 receipts,
  the first-seed Alchemist retry and the matched CPU replays before a
  final assessment.
- **Composite candidate source preserved (2026-12-14 ~08:10 UTC):** the
  separate clean worktree commit `1a63140c1` was pushed to
  `origin/wip/mana-proto-a-bpcomp-20261214`. Its source tree remains
  `52a5f8bed028212baecd3a60f60c2d49c474fca4`. This preserves the
  exact measured candidate without cherry-picking it or changing A defaults.
- **Jumbo/Niv play-budget sweep complete (2026-12-14 ~05:39 UTC):** 24 one-game
  i137 jobs cover four known later A seeds, both arms, explicit 20/40/80 ms;
  every 20 ms win/digest/unit receipt matches its published population and
  no FD appears. At 20→40 ms, Jumbo 1519021 moves 4/5→4/4, Jumbo 1520125
  3/4→3/3, Niv 1521226 6/7→7/6, Niv 1521310 4/5→4/4. At 80 ms the four
  pairs are 4/4, 3/3, 6/6, 4/4 respectively. Niv 1521226's original arm
  is nonmonotone (T6→T7→T6); merely raising the shipped 20 ms play budget is
  not a validated quality fix. Receipts and report: `logs/mana-proto-a/loss-budget1060/`.
- **Cyclone play-budget sweep (2026-12-14 ~08:34 UTC):** frozen i137,
  held-out seed 1523884, both arms, explicit 20/40/80/160/320 ms at
  profile depth 6. Ten jobs/CLI banners/win/unit pairs complete, engine
  exits 0, no FD. The 20 ms pair exactly matches fresh1059. Original
  stays T5 at every budget; A stays T6 through 160 ms and reaches T5 at
  320 ms, using 879,016 units versus 146,592 at 20 ms. This is a
  finite-budget effect but not a cheap budget-only fix for the pooled
  Cyclone +1. Exact receipts: `logs/mana-proto-a/cyclone-budget1061/`.
- **Fresh1059 provisional later-game recovery (2026-12-14 ~05:45 UTC):**
  Cyclone 1523884 changes original/A T5/T6 at play settings to T5/T5 at
  depth 8/unlimited on frozen i137; the two replay digests differ. Engine
  exit 0, two CLI depth/budget banners, no FD. The replay template matches
  fresh1059 except job identity and seed fields. Receipt:
  `logs/mana-proto-a/fresh1059-complete/recover/f1059a/`. Six newly observed
  AccomplishedAlchemist later games are in a separate d8/b0 small-lane replay.
- **Fresh1059 completed slices (2026-12-14 ~06:05 UTC):** 39 decks have
  both 1,000-seed arms complete: 2 improve (Elves -15, Bruna -1 summed turns),
  35 tie, and 2 worsen (AccomplishedAlchemist +3, Cyclone +1). The remaining
  30 decks and six Alchemist d8/b0 recoveries are still running. These slice
  counts are provisional until the 69-deck terminal artifacts are verified.
- **Fresh1059 Accomplished Alchemist CPU outlier (2026-12-14 ~06:08 UTC):**
  c81's two completed 10-game jobs use 81,193 ms original versus 1,374,619 ms
  A thread CPU, despite just 718,326→779,239 charged units and the same
  average win turn. Seed 1523817 has the same no-win terminal fingerprint in
  both arms; its A per-game counters record 110.2 million budget-bind reads,
  86.5 million augment gate asks, and 1,050.7 seconds in payment repair. The
  exact paired receipts and cost attribution are archived at
  `logs/mana-proto-a/fresh1059-aa-c81-cpu/`. The 39 complete deck slices use
  1.1258× A/original CPU; assess the full 69-deck CPU after terminal analysis.
  An independently archived fresh1051 c22 pair on the same i137 binary uses
  11.96× A/original CPU, with 275.3 seconds of A payment repair on seed
  1520223; the expensive repair tail recurs across held-out blocks.
- **Fresh1059 whole Alchemist CPU slice (2026-12-14 ~06:26 UTC):** the exact
  1,000 games and 100 jobs per arm use 1,554,446 ms original versus
  3,300,285 ms A thread CPU (2.123×), but only 1.014× charged units. Across
  A's games, 564,294 ordinary-payment probes occur and 547,331 complete
  ordinarily; their repair timer sums to 1,219.7 seconds, about 70% of the
  1,745.8-second CPU excess. All 2,000 per-game lines and 200 job lines are
  archived compressed under `logs/mana-proto-a/fresh1059-aa-c81-cpu/whole-slice/`.
  Full-population CPU is still pending.
- **Fresh1059 EDF A-only unlimited win (2026-12-14 ~06:29 UTC):** seed
  1523110 is original unwon/A T8 at play settings; frozen-i137 d8/b0 replay
  remains original unwon/A T8, engine exit 0, two CLI banners, no FD. Both
  play-settings c11 receipts and the replay's per-game wins/units/traces are
  archived at `logs/mana-proto-a/fresh1059-complete/recover/f1059c/`. This
  is a concrete useful A line unrecoverable by the original at the user's
  backstop; it does not neutralize the strict pooled worse-deck results.
- **Fresh1059 late progress (2026-12-14 ~06:53 UTC):** 63/69 whole deck slices
  and 63,540 paired games are complete. The only seven later A games remain
  six Alchemist and one Cyclone; the six Alchemist d8/b0 replays are running.
  NivMizzetCombo's slice is −2 summed turns, so it offsets its historical
  +1 pooled loss if terminal verification holds. EDF is −7 in this slice.
  Full-population analysis remains pending.
- **Fresh1059 terminal population (2026-12-14 ~06:59 UTC):** frozen i137
  engine exit 0, driver final rc 0, result/meta COMPLETE, 13,800 jobs and
  138,000 games. `all-games.json.gz` independently verifies 69 decks × both
  arms × exactly 1,000 matching seeds 1523000–1523999. Five decks improve,
  62 tie, 2 worsen; 28 earlier, 7 later, 1 recovered A game. A/original
  thread CPU 1.07536. All nine FD seeds occur in both arms. Full receipts and
  report: `logs/mana-proto-a/fresh1059-complete/`. Eight populations pool to
  9 better / 58 tie / 2 worse decks over 8,000 seeds per arm per deck:
  JumboCactuar +2, UnpredictableCyclone +1; NivMizzetCombo is now −1.
  Mixed-binary pooled CPU ratio 1.07131. Cyclone's later game recovers at
  d8/b0; six Alchemist later games still require recovery verdicts. Strict adoption
  bar still fails on the two pooled worse decks.
- **Current-i137-only pooled analysis (2026-12-14 ~08:45 UTC):**
  `fresh1049`, `fresh1051`, `fresh1055`, `fresh1057`, `fresh1059` all pin
  source tree `af72a96e` and binary SHA `9a0abbc0`. Their 5,000 paired
  seeds per deck pool to 8 better / 59 tie / 2 worse decks: Jumbo +2,
  Cyclone +1, Elves −81, EDF −21, AA −11. A/original in-game thread CPU
  is 1.068410 (531,151.460 s / 497,141.953 s); the extra is 34,009.508 s
  across 345,000 paired games. The script checks every archived population
  source/binary, per-deck delta and CPU ratio; unwon `wt=-1` scores as turn
  9. Exact script, JSON and report:
  `logs/mana-proto-a/fresh1059-complete/pooled-i137-five*`.
- **Fresh1059 Alchemist d8/b0 memory cap and retry (2026-12-14 ~07:38 UTC):**
  `S8/recover1019-f1059b/` submitted both arms of six later seeds on frozen
  i137 at depth 8/unlimited. The first pair stayed in flight for two hours;
  engine exit 137 at its 16 GiB RSS cap, zero game rows, 12 CLI banners.
  Archive: `logs/mana-proto-a/fresh1059-complete/recover/f1059b-2worker-cap16/`.
  The A-only sequential retry used one worker and a 30 GiB cap on the same
  i137 source/binary and exact original A templates. Its engine (PID 478485)
  exited 137 at 12:41 UTC while still processing seed 1523401. The cap line
  reports 30.00 GiB RSS and 19,737 seconds in flight. There are zero
  completed win/unit pairs, six correct depth-8/unlimited CLI banners and
  zero forecast divergences. Every Alchemist recovery verdict remains
  inconclusive; a cap exit is not an A loss. Exact receipt:
  `logs/mana-proto-a/fresh1059-complete/recover/f1059b-trial30/`.
  Exact per-seed A recovery thresholds and template comparison are archived
  in `logs/mana-proto-a/fresh1059-complete/recover/f1059b-trial30-prep.md`.
  `logs/mana-proto-a/fresh1059-complete/recover/check_f1059b_trial30.py`
  validated and archived that terminal receipt.
  A single-seed 36 GiB retry with periodic jemalloc heap profiles is now
  running under `S8/recover1019-f1059b-profile36-1523401/` (engine PID
  616248 at launch). Its guarded preflight verified frozen source/binary,
  exact job template, terminal predecessor and absent first-seed result;
  `box_lane` admitted one worker at 12:41 UTC. The q1 launcher preflight
  refuses to start while this run is active. Watch profile disk growth and
  engine RSS; after terminal metadata, use `check_f1059b_profile36.py` to
  archive the win/unit verdict or cap and the largest sampled live heap.
- **Fresh1059 Alchemist CPU call-stack diagnostic (2026-12-14 ~12:55 UTC):**
  frozen-i137 A-only seed 1523817 replay under a one-slot 8 GiB lane and
  19 Hz DWARF `perf` reproduced the published no-win digest and 487,906
  units exactly. The finished capture has 10,810 samples, zero lost samples;
  `AskImpl` and `SolveModel` account for overlapping 59.48% and 49.36%
  inclusive sampled cycles. Its ordinary-payment probe timer is 432.1 s,
  while deep sampled stacks attribute only 0.34% to `CheckScript`, so stack
  unwinding is incomplete and the direct timer is stronger site evidence.
  The one-worker CPU is not a replacement for the 28-worker population
  measurement. Verified outputs, symbol tables and raw-data SHA are in
  `logs/mana-proto-a/fresh1059-aa-c81-cpu/perf-1523817/`; analysis in its
  `report.md`. No source change or payment-check suppression follows.
- **Profile archive peak selection corrected (2026-12-14 ~13:23 UTC):**
  `check_f1059b_profile36.py` now ranks every jemalloc interval by `jeprof`
  estimated live MB, not the raw sampled-byte field. A focused check on
  live intervals 14 and 48 showed why: 12,321,099 sampled bytes estimated
  2,757.6 MB at interval 14, but only 733,521 sampled bytes estimated
  3,214.4 MB at interval 48. The old raw-byte maximum would mislabel the
  earlier interval as the live-heap peak. The checker still refuses to
  archive while the engine is running; the terminal receipt is pending.
- **Frozen-i137 heap profiling preflight (2026-12-14 ~11:32 UTC):** a separate
  one-game Gods control with jemalloc periodic profiling exits 0 and exactly
  matches the unprofiled T7 digest/57,019 units. Ten interval profiles plus
  a final profile are symbolizable with `jeprof` against `mtg-i137-fd`.
  A second profiled control, exact A Alchemist 1523401 at fresh1059 play
  settings, also matches T5/digest/85,611 units with no FD; it produced 18
  interval profiles plus the final one. A play-setting profile samples
  `BpEnumEntryFor` heavily, but does not identify the d8 memory owner.
  `prof_gdump:true` and a 1 MiB interval each emitted thousands of files
  in a few seconds, so the active diagnostic retry uses a much larger
  periodic allocation interval and its disk use must be watched. The
  play-setting preflight does not settle the Alchemist d8/b0 run. Receipt:
  `logs/mana-proto-a/fresh1059-complete/recover/profiling-smoke/`.
- **Alchemist d8 memory observation (2026-12-14 ~11:54 UTC):** the exact
  A-only seed 1523401 process (PID 478485) remained live after 4.6 hours,
  around 24.7 GB RSS and 92% CPU, with no completed `.wins` row. Linux
  `smaps_rollup` attributed 24.65 GB to anonymous private memory and zero to
  swap; the latest engine heartbeat showed 23.1 GB RSS at 4.5 hours. This
  establishes that the 30 GiB retry has not yet yielded a verdict and that
  the memory is process heap/state rather than file mappings. The play-setting
  `BpEnumEntryFor` profile cannot assign the d8 memory; the guarded
  36 GiB profiled retry (`recover/f1059b-profile36-run.py`) is prepared but
  must wait for the current process to terminate. Its `--preflight` returned
  `launch_allowed: false` while the process was live. No second big job was
  launched.
- **Fresh1059 Alchemist 1523401 first action difference (2026-12-14 ~10:38 UTC):**
  one-game frozen-i137 20 ms/depth-5 replays reproduce fresh1059 exactly:
  original T4/67,546 units and A T5/85,611 units, with matching published
  digests and no FD. JSON play traces have identical 13 phase entries through
  T4 DRAW. Original uses Living Wish for Galvanic Alchemist then Combo Off to
  win; A casts a second Alchemist and Boar, wishes for Scholar of Athreos and
  wins T5. Print-only AA route diagnostics also preserve both outcomes and
  find an identical six-link T4 winning route in both arms during a forecast.
  A logs 34 later T4 nonwinning route trials. The exact selection cause is
  unresolved; this does not replace the d8/b0 recovery verdict. Receipts:
  `logs/mana-proto-a/fresh1059-complete/recover/f1059b-playtrace-1523401/`.
  A subsequent paired depth-5 20/40/80 ms budget replay keeps original T4
  and A T5 with the same digests at every budget; all six jobs exit 0 with
  no FD and the 20 ms controls match fresh1059. Units grow original
  67,546/121,560/222,316 and A 85,611/157,678/301,639. This does not
  settle depth-8/unlimited recovery.

## Current source and validation

Published host fix **205074f8a4063001192b2c766c4503ea4a27f102**, parent7589.
It mirrors rollout EngineStepSpan in AIEngine Aura payment: explicit scripts can
use the host; ordinary/engine-step host reservation and retry remain. Fresh979
focused41assertions; full9814862cases/3858466assertions/0skips; all716control982
play/work/finalFP exact932 and same26FD. Complete archives and report160 pushed.

Validated engine **adb758cff117e2cec0286e27b4b67bc3f47f13b0**, src tree
**05d13aa249401592b75f83181f08d1891bbc930e** (published through80505c686), adds no Plan/Action data member or strategic branch.
After ordinary and whole-certificate failure, re-prove an empty-child prefix,
observe the existing engine suffix, match every recorded Action (including
traits/holds by value), then prove the complete script strictly and in BOTH SAFE
contexts. ContPins/site9 segment identities stay strict and may reject a port.
Exact EDF1060992T5 has7prefix entries plus325engine steps. New normal committed
execution wins5; original actual8/b0 from identicalT5 scores6 (974/975/978).

Fresh992 engine/unit and focused25assertions pass. Full993 has one failed old
boundary assertion: selected recorded land child was formerly unsupported and
is now fully certified. Corrected996 verifies that actual committed executor,
keeps altered-land rejection, and passes2cases51assertions. Production patch and
Release binary are SHA-exact992; no production edit after controls994.
Full997 COMPLETE own0:4863cases/3858495assertions/0skips. Archive
`prefix986-997-validated` verifies1204members, including red993 and corrected996.

Control994 COMPLETE own0:204jobs756games, one nproc32/RSS28 pool. All716control982
play/work/finalFP exact; original exact in all756. Only EDF1060992 changes6→5,
with holdingOFF/ON, work-2 each. All other38 target-chunk games exact958. Both
new A-onlyFD disappear; remaining26 raw observations exactly match982. No
board/enabler mismatch. This is development Release, no CPU or population mean.

Frozen Release **mtg-i127-prefix** SHA
04869f357ee3cf3bb96ebafea1fc3962b6e7f5a1ec703d8c3e9f7da2432f0569.
Frozen final unit **mtg-test-i128-prefix** SHA
dbc49b184d27d06ce57bb0a3584d9794ed027a07222a6d6f140a447009ac16d3.
`i127-source.json` and `prefix996-final.patch` identify exact production/tests.
Early986 compile1 (CAPTURE syntax) and corrected987 offline21assertions pass are
retained, as are integrated988/992, red993 and corrected996. No debug logging.

## Live owners

| Stage | Owner | State |
|---|---|---|
| full997 | collected unified62843 own0 |4863cases3858495assertions0skips |
| PGO1001→parity1002→CPU1003 | collected unified55823 own0 | all stages complete; i129 SHA590ebeb95ec0320a0dada4394b77bda6fc2aab008fb2ed9b7e9f812b3a037480 |
| Windows1000 | unified56203 | discovering/watch publication80505c686; see ci1000.json |
| control994 | collected unified5249 own0 | COMPLETE as above |
| Windows985 | unified32981, python4097967 | WATCHING host2050, run49028423234 |
| refs1005 | collected unified88283 own0 | all145 safe22:06UTC, following full984; no viewer/reference edits |
| prefix996 | collected unified60979 own0 | fresh build/focused0, production SHA-exact992 |

All prior source/build/local jobs through982 are terminal. Prior source272a
Windows938 PASSED run49013894740. No live subagents or policy population run.

## Current measured cost

CanonicalPGO1001 own0; all360/9526default training played/avg/digest/work exact935.
Parity1002 all756win/digest/work/finalFP exactRelease994, own0. CPU1003 four
serial756-game ABBA blocks complete own0, every source-own outcome/work/fp exact,
0recovered metrics. Observed new/old CPU1.002509overall,1.004458A,
1.000496nonaugment,1.002077unchanged716,1.007421target40. BlocksCPUms
781186/784654/782284/781830; small fixed-sample point estimates, not all-deck
cost or causal precision. Archive pgo1001-cpu1003-validated2828members.
Canonical production validation and temporary diagnostic builds/traces are complete. CI watchers remain live.

## Magus user response and investigation

User requests testing clairvoyance before a timing branch, then line details.
Review990–991 is in `gods-early-magus-continuation-review.md` and archive
`magus990-991-reviewed` (34verifiedmembers). Old whole-policy T5 witness changes
T3/T4/T5 timings and two later Magi; it does not isolate one-ready delay.
990 forces T3upkeep activation + natural draw, then identical-state original8/b0
wins6 under upkeep future policy and5 under existing main future policy. Those
diagnostic choices were informed by the preserved revealed trace: CLI reveal
omission is NOT blind-policy evidence. Erratum preserves raw receipts.
991 is a separate authored exact-deck-composition tactical proof: hand1 known
Replenish, four ready lands, one ready Magus, visible lethal Gods graveyard.
Upkeep draw2/discard3 must discard the known payoff for ANY hidden order; main
holds and casts it, winsT5. A real nonclairvoyant reason to hold, not an exact-seed
reachability, frequency, CPU or broad policy verdict. No new timing site/provider
policy. The proposed one-ready branch still needs narrower isolation/review.

## Quality, CPU and coverage remain open

Whole798 is frozen i106:177000 reused games/87groups; fixed-policy main69 has
7better/59tie/3worse deck means,42earlier/7later/0lost; balanced CPU+10.1%.
All19 original later contexts recover actual8/b0, which does not waive means.
Gods5.541/5.542 and Cyclone4.737/4.738 finite deficits remain. Global tailOFF,
policy-key placement and early-walk-first experiments were evaluated/rejected;
do not repeat those trials or merge policy keys without new evidence.

Source27ba's useful continuation recovery (original8 T7, legalprefeedT6, A6)
passes full931/716controls932 and PGO935/parity936. Incremental control CPU939/941
+0.22% overall/+0.42%A, not all-deck cost. Canonical i119 PGO SHA
1294a720969ce1e8b5d3b2515ee4688e10465d58d4695bad2b923dd8a6d97bd4.
EDF957 complete8000games current-source means original/A4.019/4.015,
4.017/4.013holding,4.032/4.030freshstandard,4.038/4.037fresh2HG; matched EDF CPU
+41.3%. Two1199992 finite later games recover5 actual8 bothpayers/formats960.
992 is not a refreshed EDF population or all-deck CPU result.
Fresh89666-deck raw census remains incomplete in heavy/capped AA/EDF/Galadriel
families. Scoped Beasts/Maze objective bounds do not close legal payment gaps.

## Next steps

1. This handoff publication includes report164 and its65-member archive; no
   source or policy change. Local builds, traces, focused tests and refs1015
   are terminal. All145safe22:45UTC, own0.
   Next narrowly inspect exact snapshot/continuation identity at the four nodes,
   preserving remaining-line holds, record/script cursors and SAFE-hook presence.
   No generic cache-domain merge or board-key-only fold is justified.
2. Collect Windows985/1000 by exact SHA; live watches32981/56203 remain owned.
   Source80505c686 is pushed, both local builds and all measurements terminal.
3. Narrowly evaluate optional Magus activation from visible hand/payoff/source
   information; no new strategic widening before completed review.
4. Continue finite Gods/Cyclone quality and truthful coverage classifications.
   Evaluate suspected waste against retained same-state alternatives; do not
   infer exclusion from preference, a capped audit or a missing selected report.

## Cyclone opening-wave diagnosis complete — report164

No production source changes. Temporary builds1009/1011 both collected0 and
restored exactsrc; default Release artifacts remain diagnostic. Use frozen
i129PGO/i127Release for production. Frozen i131 diagnostic SHA
a402add580d1495a5a7664d46e1eb4f8cd45b8fd1d8dd94737916861d8d5e77a.
Corrected trace1013 two-arm/one-slot run own0 preserves win/digest/work and
all current canonical1012 P16 pass rows/P17counts (first elapsed-ns field per
pass excluded). Both diagnostic focused runs2cases66assertions pass. Initial
ignored positional unit filter started fullsuite; stopped143, no suite verdict.
First description trace1009 NUL truncation corrected, retained with erratum.

Current openingP3 old7495units/4607wave applications versus A7581/4693.
The earlier81-unit gap is historical; current gap86. Every extra application
is in4matching T3/depth1nodes:83morepost-state duplicates,3moreretired.
Botharms have703fresh states globally, and equal observed wholepost-key and
fresh-key sets WITHIN each of those4nodes. Analysis1014 retains concrete
dropped-cast/retained-native pair with same parentstate labels/postkey.
Existing dedup is evidence of redundancy afterapply, not a new full-action/
state or policy-context identity proof beforeapply. No pruning follows.

Archive cyclone1008-1015-reviewed and report164 preserve controls, failed
formatting attempt, patches, builds, focused tests and interruptedtesterratum.
Current quality deficit remains. A cheap exact continuation identity test
would need same capturedprefix, all applied Action/ContPins and paymentcontext,
including BpPrefixSnap remaining-line cost, traits, cursors and exhaustedSAFE;
if no affordable proof emerges, do not expand into a generic search rewrite
for one seed. Return to remaining useful-line coverage. Never repeat global
native-tailOFF / cache-policy merge / failed early-walk experiments.

Fresh refs1015 collected unified58480 own0:all145safe22:45UTC. CI985/1000
PIDs4097967/4128285 still live at22:45; pending, not passed. No local owner
remains after archive1016 completes.

## Mana prototype A composite tail, 2026-12-15

The [provisional adoption review](mana-proto-a-adoption-review.md) still holds
the current candidate: Dragonstorm is +2 and Goblins +1 summed turns over
8,000 paired shipped-setting seeds per deck. All later games in the three new
69-deck candidate populations recover at depth 8/unlimited; older Alchemist
1523401 remains unresolved. Its exact candidate 24 GiB and lower-cache 12 GiB
replays remain live on the fixed `bdf6b271` candidate binary with no win row.

Two attached 20-second perf captures on those exact processes each place
over 93% of sampled cycles in the composite-slot promotion loop and its
vector comparisons; [raw samples and SHA receipt](../../logs/mana-proto-a/bpcomp1057-depth-guard/aa1523401-promote-hotspot/report.md)
are pushed. An isolated source branch `wip/mana-proto-a-promotehash-20261215`
at `b399ad4c3` adds a negative hash filter while keeping the original exact
slot comparison and ordering. Its [first focused replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-identity-complete/report.md)
matches the measured candidate on all 13 EDF composite play/depth-8 jobs,
including deterministic units and forecast divergences. The variant is not
the adoption candidate. Its freshly built [unit screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-unit-screen/report.md)
passes all 10 breakpoint-sequence cases (246 assertions), but the full suite
has one FIT shallow-rollout case with three failing assertions. The same case
fails in isolation. A fixed-candidate unit target is rebuilding to establish
whether this failure predates the promotion index. The isolated variant AA
1523401 d8/unlimited engine began at 05:34 UTC under a 6 GiB cap; its terminal
inconclusive result is recorded below. No main-branch source or shared default changed.
Two [20-second variant perf snapshots](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-perf-samples/report.md)
at about 8 and 20 minutes into that AA replay show no dominant promotion
scan (388 and 390 samples, zero lost). They sample different search stages
from the fixed-candidate hotspot captures and do not establish a causal
CPU saving or a recovery verdict.

- **Isolated promotion-index AA 1523401 cap-6 terminal (2026-12-15 06:13 UTC):**
  The variant engine exited 137 at its own 6 GiB RSS cap after 2,482 seconds
  in the exact depth-8/unlimited A-only job. It wrote no win/unit row and no
  forecast divergence. The pinned [receipt](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-aa1523401/cap6/receipt.json)
  and raw stderr are published. This is **inconclusive**, neither a recovery
  nor a proof of nonrecovery; the fixed-candidate 24 GiB and 8 GiB-cache 12 GiB
  jobs continue independently. The fixed-candidate FIT test build is ongoing.
- **Isolated promotion-index AA 1523401 cap-12 retry (2026-12-15 06:16 UTC):**
  The same pinned variant binary and exact candidate manifest started in
  `S8/promotehash-aa1523401-cap12/` with one lane slot and its own 12 GiB RSS
  cap. MemAvailable was about 30 GiB at launch; both fixed-candidate engines
  remained near 5.5 GiB RSS. Driver PID 909396 and engine PID 909441 were
  verified live, with an exact-PID waiter armed. This remains an exploratory
  variant; the original candidate's depth-8 gate is still pending.
- **Fourth full candidate population launched (2026-12-15 06:29 UTC):**
  With no full batch active and the three single-game depth-8 tails in the
  small lane, a fresh 69-deck × 1,000 paired-seed population started on
  seeds 1532000–1532999. It uses the exact pinned composite/guard candidate
  binary `bdf6b271`, source tree `949c0e3d`, both shared flags on and
  **shipped play profiles for every deck**, including Jumbo at 20 ms.
  Manifest SHA-256 is
  `837f21a25f3dbe08fabc9c3e1550d381a03c2a3d696ad3e0aaa5a101565b8fa9`:
  its 13,800 job templates are the published 1524000 shipped-settings
  manifest shifted by 8,000 seeds. `freshN.py` verified the binary, clean
  candidate source/deck inputs and manifest hash, then started 28 workers
  at an 18 GiB RSS cap in `S8/bpcomp1057dg-full-shipped-1532000/`.
  Driver PID 916139 and engine PID 916201 were verified live; the outer
  launch/analysis shell PID 916137 has an exact-PID waiter. The previous
  full batch peaked at 10.1 GiB RSS; MemAvailable was about 29 GiB at this
  launch. The three depth-8 jobs and one-unit build may contend for CPU;
  this population measures paired quality and an internal A/original cost
  ratio, not a precise incremental composite cost. No result or adoption
  follows until all games and any later-game depth-8 replays are verified.
- **AA 1523401 simultaneous perf check (2026-12-15 06:50 UTC):**
  Two 20-second captures of the exact fixed candidate (PID 836550) and
  isolated promotion-index variant (PID 909441) retained 388 and 385 cycle
  samples with zero loss. Fixed-candidate flat cycles spent 54.38% in the
  `DevSeqOpen` lambda and 33.48% in vector `memcmp`; the variant had no
  sample in that lambda and 1.36% in `__memcmp_evex_movbe`. The
  [raw perf receipt](../../logs/mana-proto-a/bpcomp1057-depth-guard/aa1523401-simultaneous-perf/report.md)
  is pushed. The engines were at different search stages (about 4 h 14 m
  versus 34 m), so this diagnoses the local hotspot only. It does not
  establish end-to-end speedup or a recovery verdict.
- **Promotion-index source invariant audit (2026-12-15):**
  A [narrow static audit](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-source-audit.md)
  accounts for both promotable full-slot insertions into `m_deferred_all`,
  its excluded rank-0-only insertion, its exact-match promotion removal,
  and its tier swap. A missing hash cannot hide an exact promotable slot
  if those count updates hold; collisions still reach
  the original comparison. This does not resolve the open full-unit FIT
  control or establish full-game identity.
- **Fresh fixed-candidate FIT unit control (2026-12-15 ~07:27 UTC):**
  The fixed candidate source tree `949c0e3d` rebuilt all 405 Release
  `mtg-test` steps successfully (binary SHA-256 `4e62c3d0…32db9965`). Its
  isolated FIT shallow-rollout case exited 1 with the same three assertion
  failures and values as the promotion-index variant. Normalizing only the
  worktree path makes their complete stdout identical. The pinned
  [build/test archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/fixed-fit-control/report.md)
  attributes this failure to the fixed candidate baseline, not the hash
  index. The source treats T6 with two committed phases from turn 5 as a
  verified horizon, suggesting a stale test expectation; the returned
  phases still needed an execution check before revising that test. That
  check and the resulting full-suite receipt are recorded below.
- **Fixed-candidate FIT execution and full units (2026-12-15 ~07:43 UTC):**
  Test-only candidate commit `841e0598e` replays the two returned searched
  phases, including combat and turn transition, and verifies the opponent
  loses on the reported turn 6. The focused case passes 12/12 assertions.
  The incremental Release `mtg-test` build exited 0, and the complete suite
  passes **4,867/4,867 cases, 3,858,795/3,858,795 assertions**. The engine
  source tree remains `949c0e3d`; binary SHA and raw streams are in the
  [fixed FIT replay archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/fixed-fit-replay-control/report.md).
  The isolated promotion-index variant still needs this corrected test and
  its own full-suite rerun; no adoption gate changes.
- **Fourth-population first later-game recoveries (2026-12-15 ~07:44 UTC):**
  Fully paired shipped-setting Accomplished Alchemist seeds 1532750 and
  1532759 are A-later at play settings (T5→T6 and T4→T5). Exact candidate
  A-only depth-8/unlimited replays under separate one-slot 8 GiB caps
  exited 0 and won on T5 and T4 respectively, with no forecast divergence.
  [Pinned per-seed archives](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1532000-recover/)
  are published. The population is still running; all later games must be
  found and replayed before its recovery gate is complete.
- **Promotion-index variant full units green (2026-12-15 ~07:59 UTC):**
  Isolated variant test-only commit `d94825c10` carries the same FIT replay
  assertion as fixed candidate commit `841e0598e`; both test blobs match.
  Its Release unit target rebuilt successfully and the focused case passes
  12/12 assertions. The complete suite passes **4,867/4,867 cases,
  3,858,795/3,858,795 assertions**. The variant engine source remains
  `e4b0dd5d`; the [pinned build/test archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-fit-replay-control/report.md)
  holds raw streams and hashes. Its AA 1523401 depth-8 replay and end-to-end
  CPU effect remain open; no adoption gate changes.
- **Fourth-population Dragonstorm/Goblins decks complete (2026-12-15 ~08:16 UTC):**
  Both shipped-setting decks finished all 1,000 paired seeds within the
  still-running fourth all-deck batch. A [pinned interim archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1532000-failing-decks-interim/report.md)
  checks all 400 job summaries, 800 win/unit files and exact seed sets.
  Dragonstorm sums 4317/4317 turns (original/A), Goblins 3727/3727; neither
  has a win-turn change or new later-game recovery to run. Across three
  earlier 1,000-seed populations, the focused 5,000-seed remeasure, and
  these complete fourth-block deck rows, each deck has 9,000 paired seeds:
  **Dragonstorm remains +2, Goblins +1** under A. The strict per-deck gate
  still fails. Fourth all-deck analysis and other later-game checks remain
  pending.
- **Fourth full population and recovery gate complete (2026-12-15 ~08:50 UTC):**
  The exact pinned candidate finished the fourth 69-deck × 1,000 paired-seed
  population at shipped play settings, including Jumbo at 20 ms. Engine and
  analyzer exited 0; the [full archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1532000-complete/report.md)
  verifies all 13,800 jobs and 138,000 games. Six decks improve, 63 tie,
  none worsen; 27 A games win earlier, two later, one recovers a previously
  unwon game. All 26 forecast-divergence lines cover 13 games in both arms,
  with no A-only divergence. The [all-deck depth-8 checker](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1532000-recover/all-deck-summary/report.md)
  verifies both later Alchemist games recover by the original play turn,
  exact paired rows, replay exit 0, no replay divergence and SHA receipts.
  All 23 later games in the four new full candidate populations therefore
  recover at depth 8/unlimited. The older 1523401 AA tail remains open.
  Pooled across the four full populations (552,000 games), eight decks
  improve, 59 tie and two worsen: **Dragonstorm +2, Goblins +1**. Their
  separate 5,000-seed shipped-setting remeasure has no win-turn changes,
  leaving each deficit unchanged over 9,000 paired seeds. A/original
  within-run thread CPU is 1.07053 in this population and 1.06932 pooled;
  this does not isolate the composite's incremental cost. Adoption remains
  on hold, with no shared default, profile, ground truth, ledger or reference
  change.
- **Promotion-index AA cap-12 terminal and broad identity run (2026-12-15 ~08:59 UTC):**
  The isolated hash-index variant's exact AA 1523401 A-only depth-8/unlimited
  replay exited 137 at its own 12 GiB RSS cap after 10,277 seconds, with no
  win/unit row and no forecast divergence. Its [pinned terminal archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-aa1523401/cap12/receipt.json)
  is inconclusive for recovery; both fixed-candidate AA replays remain live.
  A dry-run preflight of the variant's full 69-deck × 1,000-seed manifest
  matched the fixed candidate's exact SHA-256
  `837f21a25f3dbe08fabc9c3e1550d381a03c2a3d696ad3e0aaa5a101565b8fa9`.
  A comparison-only variant run then started at 28 workers and an 18 GiB
  process cap, pinned to binary `df02cab2` and source tree `e4b0dd5d`.
  Driver PID 965607, engine PID 965729 and outer PID 965604 were verified;
  the outer PID has an exact waiter. This run checks broad win-turn, digest,
  unit and forecast-divergence identity against the complete fixed-candidate
  block. It does not add an independent held-out quality sample or establish
  a causal CPU saving. No adoption/default change follows.
- **Compact pending-slot filter experiment (2026-12-15 ~09:25 UTC):**
  An isolated `wip/mana-proto-a-promotebloom-20261215` branch at
  `e3dda2fa6` (engine source tree `df3e80b5`) replaces the hash-count map
  with an adaptive OR-only Bloom negative filter. Every pending full-list
  composite slot is marked before insertion; filter growth rebuilds marks
  from the exact pending list, and promotion still uses the original exact
  slot comparison. Rank-0-only slots remain outside this index. This is a
  [source invariant](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotebloom-source-audit.md)
  to test, not a recovery or adoption result. The branch
  is pushed; its two-slot Release build and a pinned EDF identity replay
  are pending. A live read-only comparison of 28,310 completed games in
  the separate hash-index full run found no win-turn, digest or unit
  differences from the fixed candidate; final fingerprints and all
  forecast-divergence records await that run's completion.
- **Hash-index incremental CPU replay prepared (2026-12-15 ~10:15 UTC):**
  A [pinned ABBA runner](../../logs/mana-proto-a/bpcomp1057-depth-guard/run-promotehash-cpu-match.py)
  is ready for fixed/variant/variant/fixed serial passes on the exact
  shipped-settings fourth-population manifest. It selects eight ten-game
  chunks per arm for each of the five largest pooled A extra-CPU decks:
  EldraziDisplacerFlicker, Gods, UnpredictableCyclone,
  AccomplishedAlchemist and Snow (800 games per pass). It verifies every
  win-turn, digest and unit row against the published fixed candidate,
  and refuses to start until the variant's full 138,000-game identity
  archive reports no game or forecast-divergence difference. This is a
  focused incremental CPU measurement, not an all-deck cost estimate or
  another held-out quality population. It has not run; the variant full
  batch is still active. A read-only interim comparison
  of 73,340 completed variant games found zero win-turn, digest or unit
  differences; the final identity verifier still governs. Before launch,
  the CPU summary parser was checked against all 13,800 published fourth-
  population job summaries, including Cyclone's trailing diagnostics;
  the [archive verifier](../../logs/mana-proto-a/bpcomp1057-depth-guard/check-promotehash-cpu-match.py)
  will independently check all four passes and raw rows.
- **Compact-filter build, unit screen and focused identity (2026-12-15 ~11:00 UTC):**
  Experimental Bloom branch `e3dda2fa6`, source tree `df3e80b5`, completed
  its two-slot Release `mtg`/`mtg-test` build with exit 0. Binary SHA-256s
  are `4424e8e1` and `7c991e68`, respectively. The [unit-screen archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotebloom-unit-screen/report.md)
  retains the build and test streams: the breakpoint file passes 10/10 cases
  and 246/246 assertions, the corrected FIT replay passes 1/1 case and
  12/12 assertions, and the full suite passes 4,867/4,867 cases and
  3,858,795/3,858,795 assertions, all with exit 0. An [independently verified EDF
  archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotebloom-identity-complete/report.md)
  checks all seven play and six depth-8/unlimited jobs against the exact
  fixed candidate: every win turn, digest, unit and forecast-divergence
  line matches. Both replay batches exit 0, and all 35 archived file hashes
  recheck. An isolated Bloom Alchemist 1523401 depth-8/unlimited replay
  started at 10:56:59 UTC with a 10 GiB RSS cap, pinned binary and exact
  fixed-candidate manifest; engine PID 998628 was verified live. This is a
  diagnostic variant run. The two exact candidate Alchemist replays remain
  open. No adoption/default change.
- **Promotion-index full identity and matched CPU launch (2026-12-15 ~11:19 UTC):**
  The isolated hash-index branch completed the exact fixed-candidate fourth
  population manifest, 69 decks × 1,000 paired seeds, with engine and
  analyzer exit 0. The [complete same-seed archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-full-shipped-1532000-complete/report.md)
  independently compares all 138,000 win turns, digests, deterministic units
  and fingerprints and all 26 forecast-divergence records: **zero differences**.
  Its 11 archived file hashes recheck. Variant/fixed per-game thread CPU is
  0.97937 in these differently loaded batch runs; that number is descriptive,
  not an isolated source cost. The pinned 800-game-per-pass
  fixed/variant/variant/fixed [matched CPU runner](../../logs/mana-proto-a/bpcomp1057-depth-guard/run-promotehash-cpu-match.py)
  started at 11:17:54 UTC on core 2, with one worker and an 8 GiB RSS cap.
  Its driver PID 1004623 and engine PID 1004699 were verified live, with an
  exact-PID waiter. This source variant remains comparison-only; the two
  exact-candidate Alchemist replays and the Bloom diagnostic remain open.
- **Bloom full-identity manifest preflight (2026-12-15 ~11:26 UTC):**
  A dry run using the isolated Bloom branch `e3dda2fa6`, source tree
  `df3e80b5` and pinned binary SHA-256 `4424e8e1` prepared the same shipped
  69-deck × 1,000-paired-seed fourth-population manifest. Its 13,800 jobs and
  138,000 games are byte-for-byte identical to the fixed candidate's published
  manifest (SHA-256 `837f21a25f3dbe08fabc9c3e1550d381a03c2a3d696ad3e0aaa5a101565b8fa9`).
  All 381 hashed source/deck inputs, shared flags and budget overrides match.
  The [preflight receipt](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotebloom-full-preflight/report.md)
  retains its metadata and hashes; scratch status is `PREPARED` and no engine
  launched. A broad Bloom identity run
  remains conditional on finishing the matched hash-index CPU replay and on
  whether the Bloom Alchemist diagnostic supports continuing this variant.
- **Failing-seed paired play-trace probe queued (2026-12-15 ~11:34 UTC):**
  Six single-game jobs for Dragonstorm 1525305/1525413 and Goblins 1526322
  were copied from their exact published held-out manifests, with both arms
  at shipped play settings. The pinned fixed-candidate binary and shared
  composite/guard flags are unchanged. A one-slot, 4 GiB-cap trace replay is
  queued behind four occupied small-job slots; its lane PID 1007569 is live
  but no trace engine or game row has started. The
  [archive checker](../../logs/mana-proto-a/bpcomp1057-depth-guard/archive-failing-play-traces.py)
  passes its manifest/source/binary preflight and will require all six win
  turns, digests and units to match the published rows before reporting the
  first differing action. Separately, archived per-game telemetry shows
  original/A thread CPU of 12.595/10.735 s for Dragonstorm 1525305,
  7.771/24.680 s for Dragonstorm 1525413 and 2.119/2.236 s for Goblins
  1526322. These whole-game totals do not localize the finite-budget loss.
- **Fifth fixed-candidate held-out population launched (2026-12-15 ~11:42 UTC):**
  A dry-run 69-deck × 1,000 paired-seed manifest for unused seeds
  1533000–1533999 matches every job in the published shipped-settings
  1532000 block after adding 1,000 only to `seed` and `game_index`. All
  381 hashed inputs, profiles, shared flags and budget overrides match.
  The new manifest SHA-256 is
  `65162ad4b234715505e707282b0de6a0f6de2d5e6f75afcc2c027e4a6ac58103`;
  candidate binary SHA-256 remains `bdf6b271`, source tree `949c0e3d`.
  The [pinned launch chain](../../logs/mana-proto-a/bpcomp1057-depth-guard/run-full-shipped-1533000.sh)
  started 24 workers on cores 4–27 under a 12 GiB process cap, keeping core 2
  free for the serial matched CPU replay. Driver PID 1011073, engine PID
  1011141 and outer PID 1011071 were verified live, with an exact-PID waiter.
  The run will analyze and then require exact depth-8/unlimited recovery for
  every A-later game. It is a new held-out quality block, not an adoption or
  shared-profile/default/ground-truth/ledger/reference change.
  A [read-only paired-row census](../../logs/mana-proto-a/bpcomp1057-depth-guard/scan-full-shipped-1533000.py)
  checks exact ten-seed win/unit sets as jobs finish so later games can be
  replayed early. At 11:52 UTC it verified 4,420 paired games; Boars, Bruna,
  FiveColour and Goblins had all 1,000 pairs and tied, with no turn changes
  in the completed rows. This is interim, not the full-population verdict.
- **Failing-seed play traces complete (2026-12-15 ~12:08 UTC):**
  The queued one-slot probe exited 0 and its
  [six-game archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/failing-play-traces-complete/report.md)
  checks each replay against the exact published win turn, digest and search
  units. All six game traces agree with their win rows and emit no forecast
  divergence. Dragonstorm 1525305 first differs at turn-3 main: original
  plays Sandstone Needle, A plays Mercadian Bazaar. Dragonstorm 1525413
  first differs at turn-4 main: both play Mountain, then original casts
  Apex of Power first and A casts Pyretic Ritual first. Goblins 1526322
  first differs at turn-2 second main: original passes and A casts
  Pashalik Mons. The original turn-3 Matron/Muxus win is absent under A.
  These realized action differences localize the losses but do not prove the
  upstream search or payment cause. The adoption hold remains unchanged.
- **Fifth-population Jumbo later game and recovery queue (2026-12-15 ~12:19 UTC):**
  The [paired-row scanner](../../logs/mana-proto-a/bpcomp1057-depth-guard/scan-full-shipped-1533000.py)
  verified all 1,000 shipped-settings Jumbo Cactuar pairs in the live fifth
  block. At seed 1533316, the original wins turn 4 and A wins turn 5;
  Jumbo's completed deck is net +1 in this block. At this checkpoint, 24
  decks and 24,510 paired seeds have complete win and unit rows; Jumbo is
  the only later/lost game among those completed pairs. This is an interim
  census, not the 69-deck verdict. The batch stream records 79.2 ms of
  original versus 277.8 ms of A game CPU for that seed. The
  [exact-candidate recovery runner](../../logs/mana-proto-a/bpcomp1057-depth-guard/recover-full-later.py)
  passed its complete-deck, binary, source-tree and manifest preflight for
  `JumboCactuar:1533316` at depth 8/unlimited. Its one-slot, 6 GiB-cap
  replay is queued behind the active matched CPU pass; it has no recovery
  verdict yet. This new loss reinforces the adoption hold until the full
  block and its required recoveries are published.
- **Sixth held-out block preflight (2026-12-15 ~12:31 UTC):**
  A [dry-run receipt](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1534000-preflight/report.md)
  pins unused seeds 1534000–1534999 for another 69-deck × 1,000 paired-seed
  shipped-settings block. Its 13,800-job manifest differs from the live
  fifth manifest only by adding 1,000 to every `seed` and `game_index`;
  all 381 hashed inputs, shared flags and budget overrides match. Manifest
  SHA-256 is `801a97342e74300e8e1b65a87356e497d870686af7f11d564ec0abccabc74048`.
  `FRESH_PREP_ONLY=1` exited 0 without launching an engine. The
  [pinned launch chain](../../logs/mana-proto-a/bpcomp1057-depth-guard/run-full-shipped-1534000.sh),
  archive verifier, live-row scanner and depth-8 recovery mappings are
  prepared for use after the fifth population releases the big-run slot.
  This is preparation, not a sixth quality result or adoption change.
- **Fifth-population Alchemist deficit and pooled recovery queue (2026-12-15 ~12:48 UTC):**
  All 1,000 paired Accomplished Alchemist seeds now have complete win/unit
  rows. Its fifth-block summed turn delta is **+1**, from seven A-later
  games (eight turns) and seven A-earlier games (seven turns); the later seeds
  are 1533153, 1533165, 1533463, 1533526, 1533538, 1533689 and 1533838.
  Seed 1533463 is two turns later. The exact candidate's 1533165 depth-8/
  unlimited single-game replay was queued first after a paired-chunk
  preflight. The [pooled six-game runner](../../logs/mana-proto-a/bpcomp1057-depth-guard/run-aa1533000-recovery-pool.py)
  independently validated the full deck, pinned binary/source/manifest,
  and queued the other six as one one-slot, 8 GiB-cap batch. The
  [pool archive verifier](../../logs/mana-proto-a/bpcomp1057-depth-guard/archive-aa1533000-recovery-pool.py)
  and all-later checker will reconcile every replay with the complete
  fifth-population play rows. None has a depth-8 verdict yet. Jumbo and
  Alchemist are two complete worse decks in the still-running fifth block;
  the adoption hold remains in force.
- **Bloom cap exit and first fifth-block recoveries (2026-12-15 ~13:10 UTC):**
  The isolated Bloom AA 1523401 depth-8/unlimited replay exited 137 at its
  own 10 GiB RSS cap after about 2 hours 12 minutes of wall time, with no win row
  and no forecast divergence. Its [cap10 archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotebloom-aa1523401/cap10/receipt.json)
  rechecks all four file hashes. This diagnostic remains inconclusive;
  the two exact-candidate AA replays continue separately. Bloom's lane
  slot passed to the queued fifth-block recoveries. The
  [Jumbo 1533316](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1533000-recover/JumboCactuar-1533316/result.json)
  exact-candidate depth-8/unlimited replay exited 0, recovered the
  original turn 4 and emitted no forecast divergence. The
  [Alchemist 1533165](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1533000-recover/AccomplishedAlchemist-1533165/result.json)
  replay likewise exited 0, recovered turn 5 and emitted no divergence.
  Both archives reconcile exact play rows against the live fifth manifest
  and retain SHA-256 receipts; all hashes were rechecked. The other six
  Alchemist later games are queued in one pooled depth-8 batch. These two
  recoveries do not erase the +1 per-deck deficits.
- **Pooled Alchemist recoveries complete (2026-12-15 ~13:14 UTC):**
  The six-game exact candidate depth-8/unlimited batch exited 0 with all
  six A win rows and traces, six CLI banners and no forecast divergence.
  Its [archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1533000-recover/AccomplishedAlchemist-pool6/report.md)
  reconciles each seed's original/A play win turn, digest and units against
  the complete fifth-block Alchemist deck. The six depth-8 turns are 4, 5,
  5, 5, 4 and 5 for seeds 1533153, 1533463, 1533526, 1533538, 1533689 and
  1533838, respectively; each meets the original play turn. All 24 archived
  file hashes recheck. With the separate 1533165 turn-5 recovery, all seven
  currently known Alchemist later games recover. The full fifth block is
  still running, so the all-deck recovery checker has not run. Alchemist's
  +1 summed-turn deck deficit still fails the adoption bar.
- **Sixth launch resource preflight (2026-12-15 ~13:16 UTC):**
  With Bloom's capped diagnostic no longer occupying a lane slot, a second
  [dry run](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1534000-preflight28/report.md)
  checked 28 workers on cores 4–31 and a 16 GiB process RSS cap. It exited
  0 without launching an engine. Its manifest is byte-for-byte identical
  to the first sixth preflight (`801a97342e74300e8e1b65a87356e497d870686af7f11d564ec0abccabc74048`),
  with the same 381 hashed inputs, shared flags and shipped budgets. The
  [launch chain](../../logs/mana-proto-a/bpcomp1057-depth-guard/run-full-shipped-1534000.sh)
  and archive assertion now pin 28/16. The fifth big run still occupies
  the slot; launch remains conditional on its terminal engine/analyzer
  result and a current memory check.
- **Fifth-block two-deck recovery check (2026-12-15 ~13:19 UTC):**
  An [independent interim checker](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1533000-recover/interim-complete-decks/report.md)
  verified all 1,000 original/A win, digest and unit rows for both
  Accomplished Alchemist and Jumbo Cactuar; their complete-deck turn sums
  are each +1 under A. It enumerated exactly eight later games, rehashed
  all three individual/pooled recovery archives and matched every
  archived play row to the raw fifth-population rows. All eight exact
  candidate depth-8/unlimited replays exited 0 without forecast divergence
  and won by the original play turn. This closes recovery for these two
  complete decks only. The other 67 decks and final all-deck checker remain
  pending, and the per-deck quality gate still fails.
- **Fifth-block EDF complete deck and replay (2026-12-15 ~13:39 UTC):**
  The live paired-row scanner has verified all 1,000 shipped-settings
  Eldrazi Displacer Flicker seeds. A is net one turn earlier in this deck:
  three earlier games, one later game (1533883, turn 4 to turn 5) and one
  lost game (1533865, original turn 8). The other 997 pairs tie. A pinned
  two-game exact-candidate depth-8/unlimited batch is running in one lane
  slot with an 8 GiB RSS cap. Its manifest, full-population play rows,
  candidate binary and source tree passed preflight; it has no replay
  verdict yet. The pool archive verifier and final all-deck checker are
  prepared to reconcile both results once terminal. At this checkpoint,
  50 complete decks and 50,800 paired seeds have verified win and unit rows.
  The fifth population and matched CPU replay remain active. Alchemist and
  Jumbo are each net +1, so the adoption recommendation remains hold.
- **Guarded sixth-block launch chain (2026-12-15 ~13:52 UTC):**
  The [launcher](../../logs/mana-proto-a/bpcomp1057-depth-guard/launch-sixth-after-fifth.py)
  waits on the fifth shell PID 1011071. After it exits, it requires a final
  engine/analyzer code 0, complete fifth metadata and result, all 13,800 jobs
  and 138,000 games, the pinned fifth manifest hash, no live fifth engine,
  no existing sixth output, and at least 18 GiB available memory before
  invoking the pinned sixth script. Its `--check` preflight found the fifth
  shell live and no sixth output, so it did not launch early. The sixth
  remains comparison-only; its completed population still needs archiving,
  all later-game depth-8 recoveries and a final all-deck checker.
  The guard was started at 13:51 UTC as PID 1043394 (session 80462); its
  status stream is `S8/launch-sixth-after-fifth.log`. It is waiting on the
  fifth chain, not running a second big engine yet.
- **Promotion-index serial CPU investigation (2026-12-15 ~14:04 UTC):**
  The first one-core matched pass finished all 800 games and used 5,701,387
  ms of in-game thread CPU under the isolated hash-index variant versus
  2,873,946 ms for the fixed candidate. On the first eight Gods jobs, the
  second variant pass used 987,755 ms versus 995,244 ms in its first pass;
  fixed pass one used 391,188 ms. This is a repeat of the large serial
  slowdown on a narrow slice, not yet a completed ABBA estimate. The same
  80 jobs in the earlier 24-worker full runs used 5,100,888 ms variant
  versus 5,299,077 ms fixed, under different concurrent load and cache
  sizing. The discrepancy needs an explicit run-configuration conclusion.
  An isolated follow-up branch `wip/mana-proto-a-promotehash-fastempty-20261215`
  at `d4eccfea1` (source tree `36a31877593f0a812c37a1d69d38903a914b9dba`)
  adds only an early empty-index return before hashing a candidate promotion
  key. It is unbuilt and unmeasured. The running fixed and original variant
  binaries and their source trees are unchanged; do not treat this follow-up
  as a candidate or ship it without unit, identity and CPU checks.
  The follow-up branch is pushed. A [focused serial runner](../../logs/mana-proto-a/bpcomp1057-depth-guard/run-promotehash-fastempty-gods.py)
  is prepared for eight exact Gods jobs (80 games, seeds 1532000–1532039)
  on core 2. It will require the four-pass CPU control to finish, a clean
  pinned fast-empty source tree and Release binary, then verify every win,
  digest, unit and forecast-divergence row against the published fixed
  candidate. Syntax and manifest selection pass; it has not run because
  the new binary has not been built and all four small-job lane slots are
  occupied by validation work.
- **Fifth population complete; sixth launched (2026-12-15 ~14:07 UTC):**
  The fifth shipped-settings 69-deck block completed with engine and analyzer
  exit 0. Its [verified archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1533000-complete/report.md)
  contains all 13,800 jobs, 138,000 games and 13 SHA-256-rechecked files.
  The 69,000 paired seeds yield three decks better, 64 tied and two worse:
  Accomplished Alchemist +1 and Jumbo Cactuar +1 summed turn. There are 28
  A-earlier games, nine A-later games and one A-lost game. All 14 forecast
  divergence lines are paired across both arms in seven games; none are
  A-only. Within-run A/original thread CPU is 1.07202. Exactly ten games
  need depth-8 recovery; eight are archived and the two EDF games 1533865
  and 1533883 remain in the running pinned pool. The all-deck recovery
  checker must wait for that pool. The guarded launcher verified fifth
  completion and 28.7 GiB available memory, then started the sixth block
  at 14:06:27 UTC. Sixth source output is
  `S8/bpcomp1057dg-full-shipped-1534000/`, launch log is its sibling `.log`,
  runner shell PID 1046990 and initial engine PID 1047055. It is the only
  large engine process; it uses 28 workers, cores 4–31 and a 16 GiB cap.
  The [adoption review](mana-proto-a-adoption-review.md) retains a hold:
  the fifth's two worse decks and the five-block pooled Dragonstorm +2,
  Goblins +1 and Jumbo +1 fail the strict per-deck rule.
- **Fifth all-deck depth-8 recovery gate closed (2026-12-15 ~14:18 UTC):**
  The pinned two-game EDF replay exited 0 and its [verified pool archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1533000-recover/EldraziDisplacerFlicker-pool2/report.md)
  retained both exact traces, win/unit rows, engine streams and 12 rechecked
  file hashes. A wins turn 7 at 1533865 (original play turn 8; A lost at
  play) and turn 4 at 1533883 (original play turn 4; A play turn 5). Both
  meet the original turn with no forecast divergence. The [all-deck checker](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1533000-recover/all-deck-summary/report.md)
  verified all 69 complete decks and reconciled **10/10** later/lost games
  against their exact fifth-population paired play rows and archived depth-8
  receipts; its two-file receipt rechecked. Across the five new full blocks,
  all 33 A-later/lost games recover. The older AA 1523401 tail and sixth
  population remain open; the quality gate still fails.
- **Isolated fast-empty build started (2026-12-15 ~14:20 UTC):**
  With the fifth EDF replay complete, one small-job lane slot opened.
  The pushed follow-up source branch `wip/mana-proto-a-promotehash-fastempty-20261215`
  is building Release `mtg` through `./build.sh` in that one slot on core 3,
  4 GiB cap. Shell PID 1050713, box-lane PID 1050745, output
  `S8/promotehash-fastempty-build.log`, exec session 14643. The source edit
  preceded the build by more than 200 seconds. This clean build may take
  time; it is comparison-only and will be interrupted if a sixth-block
  depth-8 recovery needs that last lane slot. The running fixed/variant
  ABBA binaries and exact old-AA replays are untouched.
- **Fast-empty engine built; unit target in progress (2026-12-15 ~15:00 UTC):**
  The isolated Release `mtg` build exited 0 after 38 steps. Binary
  `mana-proto-a-promotehash-fastempty/build/Release/mtg` hashes to
  `85edd4f200c7371edcc321e7ef2fc0f0d8016f931a416ec7b5558bb3f611439c`
  against the unchanged source tree `36a31877593f0a812c37a1d69d38903a914b9dba`.
  The full unit executable target is now building through `./build.sh` in
  the same one-core lane slot (core 3, cap 4 GiB); shell PID 1059173,
  box-lane PID 1059175, exec session 54576, log
  `S8/promotehash-fastempty-test-build.log`. After build exit 0, run the
  full unit executable and verify a same-row CPU screen before assessing
  this source variant. The sixth heldout run remains higher priority if it
  exposes a later/lost recovery target.
- **Sixth-block Alchemist recoveries (2026-12-15 ~15:06 UTC):**
  The live sixth scanner exposed two A-later Accomplished Alchemist games,
  seeds 1534061 and 1534487, each original turn 4 versus A turn 5 at shipped
  play settings. Both complete paired ten-seed chunks, pinned candidate
  binary/source and manifest passed the one-game recovery preflight. The
  isolated fast-empty unit build was cleanly interrupted at 13/405 steps to
  release core 3; its partial objects remain for later resume. Both exact
  candidate depth-8/unlimited one-game replays then exited 0 and won turn
  4 with no forecast divergence. Their [1534061](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1534000-recover/AccomplishedAlchemist-1534061/result.json)
  and [1534487](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1534000-recover/AccomplishedAlchemist-1534487/result.json)
  archives each have eight rechecked SHA-256 receipt files and exact play
  win/digest/unit rows. Alchemist had 99/100 paired chunks at this check;
  wait for the last chunk before closing its deck census. The whole sixth
  population and final all-deck recovery gate remain open.
  The missing Alchemist pair is trial chunk 46; no other later seed was
  exposed at the 15:08 check. The unit executable build resumed from its
  partial objects on core 3, shell PID 1061183, box-lane PID 1061185,
  session 27331, log `S8/promotehash-fastempty-test-build-resume1.log`.
  Interrupt it again if a new exact-candidate recovery needs the slot.
  At 15:09, trial chunk 46 finished: the complete Alchemist deck is net
  **−6 summed turns** over 1,000 paired seeds, with exactly these two
  A-later games. Both are already recovered; its interim deck-level
  recovery census is closed pending the final all-deck checker.
- **Promotion-index CPU pass three complete (2026-12-15 ~15:13 UTC):**
  The serial ABBA runner's second 800-game hash-variant pass exited 0 with
  all 80 job rows and 5,346,848 ms in-game thread CPU. Its first variant
  pass used 5,701,387 ms, so the variant repeat ratio is 0.93782. The
  first fixed pass used 2,873,946 ms. The runner has started its final
  fixed-candidate pass on core 2. Wait for all four passes and the row/FD
  archive checker before attributing the large serial difference; the
  earlier 24-worker full-population comparison had a different cache
  configuration and concurrent load.
- **CPU comparison load confound found (2026-12-15 ~15:31 UTC):**
  The first fixed pass ran 11:17:54–12:05:54 UTC, while the fifth 28-worker
  full population did not start until 11:42:02. Both variant passes ran
  wholly under that large run or its sixth-block successor. On the first
  eight Gods jobs, in-game thread CPU is 391,188 ms for fixed pass one,
  995,244 and 987,755 ms for the two variant passes, and 958,899 ms for
  the still-running fixed pass two. All eight jobs' `.wins` and `.units`
  files are byte-identical across the four passes. The final first-pass
  Gods win file was written at 11:24:27, before the large concurrent
  load; these data cannot
  attribute the first-pass difference to the source variant. The final
  pass and complete row verifier remain pending. Report run timing and
  load alongside any ABBA ratio, and compare passes under like load.
- **Prepared like-load CPU follow-up (2026-12-15 ~15:39 UTC):**
  A separate [24-worker ABBA runner](../../logs/mana-proto-a/bpcomp1057-depth-guard/run-promotehash-cpu-24-abba.py)
  is prepared for the same 80 jobs/800 games per pass once the sixth big
  population has completed. It requires the complete sixth engine/analyzer
  metadata, pinned source trees and binaries, cores 4–27, at least 18 GiB
  available memory, and an exclusive `claude_box.lock`. It records timing,
  background Alchemist replay PIDs and available memory for each pass,
  verifies every win/digest/unit row against the published fixed candidate,
  and checks byte identity across the four passes. Its own engine RSS cap is
  16 GiB. It has not run; keep it queued until the sixth population is
  terminal and its recovery/archive work has priority.
- **Sixth-block Dragonstorm lost-game recovery (2026-12-15 ~15:54 UTC):**
  The live scanner verified Dragonstorm's full 1,000 paired shipped-setting
  seeds. A wins turn 4 instead of the original's turn 5 at 1534607, but
  loses at 1534904 where the original wins turn 7; the complete deck is
  **+1 summed turn** under A. The unit-test build was cleanly interrupted
  at 118/394 steps to release core 3. Exact candidate depth-8/unlimited
  replay of the lost seed passed pinned paired-row, binary, source and
  manifest preflight, exited 0, and won turn 7 with no forecast divergence.
  Its [eight-file archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1534000-recover/Dragonstorm-1534904/result.json)
  passed an independent SHA-256 receipt recheck. This closes Dragonstorm's
  depth-8 recovery within its complete deck, but the sixth population's
  other decks and final all-deck checker remain pending. The sixth now has
  43 complete decks and 44,410 paired seeds at this snapshot, with three
  later/lost games: the two already recovered Alchemist games and this
  recovered Dragonstorm game. The isolated unit build resumed from its
  partial objects on core 3 (shell PID 1072103, box-lane PID 1072105,
  session 65399, `S8/promotehash-fastempty-test-build-resume2.log`); interrupt
  it again if another exact-candidate recovery needs the slot. Dragonstorm's
  earlier pooled +2 deficit from the first five full blocks is now +3 over
  six blocks at its unchanged shipped play budget. Adoption remains on hold.
- **Sixth-block EDF depth-8 recovery failure (2026-12-15 ~16:00 UTC):**
  The live paired-row scanner exposed EDF later games 1534798 (original
  turn 4, A turn 5) and 1534977 (original turn 3, A turn 4). The isolated
  unit build was interrupted again at step 4/278 in its resumed
  ninja invocation, freeing the one lane slot. Both exact candidate
  depth-8/unlimited A replays passed pinned preflight and exited 0 with no
  forecast divergence. [1534798](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1534000-recover/EldraziDisplacerFlicker-1534798/result.json)
  recovered turn 4, but [1534977](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1534000-recover/EldraziDisplacerFlicker-1534977/result.json)
  won only turn 4: **the unlimited-recovery gate fails.** Both eight-file
  archives passed independent SHA-256 receipt rechecks. A pinned
  [original-arm control](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf1534977-old-d8-control/result.json)
  on the same candidate binary, seed, depth, budget and shared flags exited
  0 and retained the original turn-3 win, with no forecast divergence; its
  eight-file receipt also rechecked. The original play and d8 digests match
  (`69b7d8d4406565e5`); the A d8 digest is `8a3ac248fdf21b83`.
  Original play/d8 units are 2,233/2,232; A d8 units are 4,751.
  This is an A-specific unresolved search-quality/completeness gap in the
  current composite candidate, not a cap exit or an unresolved long tail.
  At this checkpoint the sixth has 49 complete decks, 49,400 paired seeds,
  and five later/lost games: four recovered and this one unrecovered.
  EDF itself is net −5 summed turns over its full 1,000 paired seeds, but
  that does not waive the per-game recovery rule. The full sixth archive,
  all-deck checker and root-cause analysis remain pending; keep adoption on
  hold. The fast-empty unit build remains paused at its partial objects.
- **EDF 1534977 first realized action difference (2026-12-15 ~16:06 UTC):**
  The archived original and A depth-8 traces have the same opening hand,
  turn-1 Brushland and Wild Growth. In turn-2 first main, the original
  plays Adarkar Wastes, casts Cloud of Faeries, untaps Brushland and Wastes,
  then casts Emiel the Blessed. A instead plays Aether Hub, casts Cloud,
  untaps Brushland and Hub, and does not cast Emiel until turn 3. The A
  play and depth-8 digests are identical, as are the original play and
  depth-8 digests; deeper search reduces A's search units but does not
  change its realized line. This locates the play divergence at the turn-2
  land choice, but does not yet establish which candidate search or mana
  decision excluded or down-ranked the original line.
- **Prepared sixth recovery census (2026-12-15 ~16:06 UTC):**
  The [dedicated checker](../../logs/mana-proto-a/bpcomp1057-depth-guard/check-full-shipped-1534000-recoveries.py)
  will recompute all later/lost games from the complete 69,000 paired
  per-game rows, verify every replay's file receipt and exact play rows,
  and report both recovered and unrecovered outcomes. It checks the
  original-arm EDF control for the known failure. Its row-reconciliation
  function was exercised against the fifth complete population and found
  exactly its ten published later/lost games across all 69 decks. The
  sixth archive and actual checker run await the full population's exit.
- **EDF 1534977 attribution ablations (2026-12-15 ~16:15 UTC):**
  The [61-file verified archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf1534977-ablation-complete/report.md)
  pins four focused comparisons on the same seed and depth-8/unlimited
  job. With the current candidate, disabling augmentation while leaving
  the other A flags on restores the original turn-3 win, digest and 2,232
  search units. Disabling each of six other supporting A flags separately
  retains the A turn-4 digest. Switching the composite sequence and depth
  guard flags off, separately or together, also retains the exact A turn-4
  digest and 4,751 units. The frozen i137 pre-composite binary reproduces
  that A turn-4 row. Every ablation exited 0 without forecast divergence.
  The candidate's failure therefore predates the composite breakpoint fix
  and is tied to the augmentation switch for this seed. Turn-2 FSW traces
  show A enumerates a Wastes → Cloud → Emiel plan but realizes Hub → Cloud;
  this narrows the investigation without proving which search or payment
  step loses the turn-3 continuation. A fix must preserve A's useful lines
  in other seeds as required by the adoption bar.
- **Isolated fast-empty unit build resumed again (2026-12-15 ~16:17 UTC):**
  After the EDF exact replays, original-arm control and ablation screens
  finished, core 3's one lane slot reopened. The Release `mtg-test` target
  resumed from the partial objects in the fast-empty worktree, shell PID
  1077684, box-lane PID 1077686, exec session 96585, log
  `S8/promotehash-fastempty-test-build-resume3.log`. Keep recovery work
  ahead of this build if another sixth-block later/lost game appears.
- **Sixth full population and recovery census complete (2026-12-15 ~16:28 UTC):**
  The sixth shipped-settings 69-deck block finished with engine and analyzer
  exit 0. Its [13-file verified archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1534000-complete/report.md)
  contains all 13,800 jobs, 138,000 games, and every play win/unit row.
  Across 69,000 paired seeds, A has six decks better, 62 tied and one
  worse: Dragonstorm +1 summed turn. There are 28 earlier games, four later
  games and one lost game. All 16 forecast-divergence lines are paired in
  both arms across eight games; none are A-only. Within-run A/original
  thread CPU is 1.06491. The [independent all-deck checker](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1534000-recover/all-deck-summary/report.md)
  recomputed every later/lost row from the 69,000 archived pairs, verified
  all five depth-8 replay receipts and exact play rows, and found **four
  recoveries and one unrecovered** (EDF 1534977). Its own two-file receipt
  passed a SHA-256 recheck. Across six complete blocks (6,000 paired seeds
  per deck), nine decks improve, 57 tie and three worsen: Dragonstorm +3,
  Goblins +1 and Jumbo Cactuar +1; the middle two blocks used Jumbo's
  comparison-only 24 ms setting. The six-block A/original in-game CPU
  totals are 658,129.1/615,672.0 s, ratio 1.06896. Across these six blocks,
  37 of 38 A-later/lost games recover and one fails. Both strict adoption
  gates fail, and the older AA 1523401 exact replay remains unresolved.
- **Serial promotion-index CPU comparison complete (2026-12-15 ~16:34 UTC):**
  The four-pass fixed/variant/variant/fixed 80-job/800-game replay finished
  with engine exit 0 for each pass. Its [verified archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-cpu-match-complete/report.md)
  checks all 3,200 win turns, digests and search-unit rows against the
  published fixed candidate and preserves all pass streams and SHA-256
  hashes. In-game thread CPU is 2,873,946 / 5,701,387 / 5,346,848 /
  4,844,955 ms. The geometric variant/fixed ratio is 1.47964, but the
  fixed repeat is 1.68582 times its first pass, and the first eight fixed
  Gods jobs ended before the 28-worker fifth population started. Both
  variant passes ran under a large population; the fixed repeat began
  under the sixth. The archive marks the ratio load-confounded and does
  not treat it as a causal source cost.
- **Like-load promotion CPU pass started (2026-12-15 ~16:35 UTC):**
  After the sixth big engine and serial CPU runner both exited, the pinned
  [24-worker ABBA runner](../../logs/mana-proto-a/bpcomp1057-depth-guard/run-promotehash-cpu-24-abba.py)
  acquired the exclusive big-run lock and started the same 80 jobs per
  pass on cores 4–27, 16 GiB RSS cap. It found 22.36 GiB available before
  launch. Runner PID 1081593, first fixed engine PID 1081653, exec session
  1203, scratch `S8/promotehash-cpu-24-abba-1532000/`. This is the sole
  large engine process now. Wait for all four passes and a full row/FD
  verifier before drawing a CPU conclusion; source variants and shared
  defaults remain unchanged.
- **Like-load promotion CPU comparison complete (2026-12-15 ~16:52 UTC):**
  All four 24-worker passes exited 0. The independent
  [verified archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-cpu-24-abba-complete/report.md)
  reconciles all 3,200 win turns, digests and search-unit rows against the
  published fixed candidate, checks identical forecast-divergence output,
  and preserves the streams, per-game files, load timestamps and SHA-256
  receipts. Its six-file receipt was independently rechecked. Fixed/variant/
  variant/fixed in-game thread CPU is 3,997,079 / 4,127,615 / 3,967,112 /
  3,973,801 ms. The geometric variant/fixed ABBA ratio is 1.01534;
  fixed repeat is 0.99418 and variant repeat is 0.96111. The measured
  1.53% index excess is smaller than its 3.89% repeat drift, so this
  focused screen establishes no reliable CPU saving. It corrects the
  load-confounded serial 1.48 ratio without proving a precise all-deck
  source cost. The fixed composite candidate and adoption status stay as
  before; the small fast-empty optimization is still in an isolated build.
- **Fast-empty promotion unit gate complete (2026-12-15 ~17:09 UTC):**
  The isolated `d4eccfea1` source variant adds an early return before the
  pending full-slot hash lookup when that map is empty. Its Release
  `mtg-test` build completed through the small lane. A full suite pinned
  to core 3 passed 4,866/4,867 cases; the sole failure was a test of eight
  concurrent tier-2 stores expecting the shared budget to bind. The same
  focused case passed 1/1 when run without a one-core affinity mask, and
  the complete unpinned suite passed **4,867/4,867 cases and
  3,858,795/3,858,795 assertions**, exit 0. The
  [nine-file verified archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-fastempty-unit-complete/report.md)
  preserves both outputs, the build log, binary hashes and SHA-256 receipt.
  The one-core failure is a test setup artifact; no candidate source or
  shared default changed. A pinned 24-worker ABBA runner and checker are
  prepared for the isolated variant, pending sufficient available memory.
- **Older Alchemist 1523401 retries hit their own caps (2026-12-15 ~17:19 UTC):**
  The exact candidate's default-cache 24 GiB replay ran 14.5 hours and
  exited 137 at its explicit 24.03 GiB RSS cap. Its 8 GiB cache-budget
  control ran 13.5 hours and exited 137 at its explicit 12.02 GiB RSS cap.
  Neither produced a win row or forecast divergence. The
  [11-file verified archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/old-aa1523401-two-cap-exits-complete/report.md)
  retains both exact manifests, metadata, compressed streams and SHA-256
  receipt; an independent recheck passed. These cap exits leave recovery
  unresolved, separate from the terminal EDF 1534977 recovery failure.
  Their departure freed memory for the isolated fast-empty CPU run.
- **Fast-empty like-load CPU replay started (2026-12-15 ~17:20 UTC):**
  The [pinned four-pass runner](../../logs/mana-proto-a/bpcomp1057-depth-guard/run-promotehash-fastempty-cpu-24-abba.py)
  acquired the big-run lock with 43.09 GiB available, 24 workers on cores
  4–27, a 12 GiB RSS safety cap and no concurrent Alchemist tail. Its
  driver PID is 1091470 and first fixed engine PID is 1091530. It will
  replay the same 80 shipped-setting jobs per pass in fixed/fast-empty/
  fast-empty/fixed order and verify every game row against the published
  fixed candidate. The [archive checker](../../logs/mana-proto-a/bpcomp1057-depth-guard/check-promotehash-fastempty-cpu-24-abba.py)
  is prepared for the terminal run; no CPU conclusion yet.
- **Fast-empty like-load CPU replay complete (2026-12-15 ~17:35 UTC):**
  All four 24-worker passes exited 0. The independent
  [six-file verified archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-fastempty-cpu-24-abba-complete/report.md)
  checks 3,200 win turns, digests and search-unit rows against the
  published fixed candidate, confirms identical forecast-divergence
  output, and preserves all pass streams, load timestamps and SHA-256
  receipt. Fixed/fast-empty/fast-empty/fixed CPU is 3,351,927 /
  3,385,951 / 3,360,023 / 3,396,410 ms; geometric ratio 0.99966.
  Fixed repeat is 1.01327, fast-empty repeat 0.99234. The near-zero
  difference is smaller than repeat drift, so the one-line guard has no
  reliable CPU saving in this focused slice. All passes ran after the two
  Alchemist cap exits, with no concurrent tail. Keep the variant
  comparison-only; the existing candidate and adoption hold are unchanged.
- **EDF 1534977 search mechanism pinned (2026-12-15 ~18:00 UTC):**
  The [59-file SHA-256 archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf1534977-mechanism-complete/report.md)
  retains print-only search/pass traces, cache and rule-query controls, and
  the full-second-main diagnostic on the pinned candidate binary and exact
  depth-8/budget-0 A manifest. Both arms' single-main search projects turn
  4 and stops at pass 4; original real play wins turn 3 when its empty
  post-combat pass auto-blinks. A plays Hub on turn 2 and wins turn 4.
  `MTG_EDF_M2=1` lets the same A seed find the Wastes → Cloud → Emiel
  turn-2 line and a verified turn-3 second-main go-off at pass 3, in 417
  units versus A's 4,751-unit turn-4 control. This is a one-seed
  representability diagnosis only: the user previously ruled out an extra
  searched main for EDF, and a prior budgeted full-M2 case regressed.
  Game-line-cache-off/verify and `MTG_EDF_CO_ROOT/LOOK=1` reproduce the
  turn-4 A row. A new isolated source worktree is testing a single-main
  mirror of the executor's empty post-combat go-off; neither the pinned
  candidate nor the adoption hold changes before that experiment is
  measured.
- **EDF single-main empty-pass mirror exact-seed probe complete
  (2026-12-15 ~18:11 UTC):** The [23-file verified archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf1534977-empty-m2-mirror-complete/report.md)
  pins experimental source commit `1f5a40e80`, its Release binary, exact
  source patch, four raw paired-control streams and SHA-256 receipt. Flag
  OFF reproduces original T3/digest `69b7d8d4406565e5`/2,232 units and
  A T4/digest `8a3ac248fdf21b83`/4,751 units. Flag ON makes A win T3
  with the **original digest** in 145 units, and original still wins T3
  with that digest in 131 units. All engines exit 0 with no forecast
  divergence. Search finds the turn-3 Wastes line at pass 3 and records
  only the executor's empty post-combat go-off, with no second-main plan
  enumeration. This is a causal one-seed repair probe, not a new candidate
  or a pooled cost/quality result. The private composite branch remains
  unchanged and adoption stays **HOLD** under its six-block evidence.
- **Session safety audit (2026-12-15 ~18:22 UTC):**
  `python3 scripts/check_references_safe.py` exited 0 after scanning 152
  checkouts/worktrees: every reference game is protected on origin or the
  autosave branch. The main prototype branch source tree remains
  `af72a96edba169359c4d9b0ca5653be1109c6c9a` and the isolated mirror
  branch is separate.
- **EDF mirror 1,000-seed fresh screen complete (2026-12-15 ~18:42 UTC):**
  Isolated source `0b8259f81` adds a per-job arm for the single-main
  empty-pass mirror; the pooled exact-seed smoke reproduced old T3,
  A-off T4 and A-on T3 with the original digest and no FD. The
  [15-file verified archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf-mirror-fresh1540000-complete/report.md)
  holds one 300-job/3,000-game, 32-worker Release batch on unused EDF
  seeds 1540000–1540999, plus six exact depth-8 recovery jobs. The
  independent checker reconciled every printed job, win, digest, unit,
  CPU and forecast row; the archive verifier re-read 3,000 play rows
  and six depth-8 rows from the compressed raw files; the SHA-256 receipt
  passed. A-off and A-on each have 4 earlier/2 later versus original,
  net −2 summed turns. A-on versus A-off changes zero win turns, 40
  digests and 39 unit rows. Both later seeds, 1540088 and 1540528,
  recover by the original play turn at depth 8/unlimited under A-on,
  with no FD; the only play FD seed is shared by all three arms. A-on/
  A-off in-game CPU ratio is 0.99791, a 0.21% difference too small for
  a reliable saving from one run. The mirror remains an isolated repair
  candidate; the pinned composite candidate and **HOLD** verdict stay
  unchanged.
- **EDF mirror six published blocks and exact recoveries complete
  (2026-12-15 ~19:14 UTC):** The isolated per-job mirror source
  `0b8259f81` ran all 6,000 EDF seeds
  from the six published 69-deck populations in one 600-job, 32-worker
  pooled Release batch. Engine and independent checker exited 0. Every
  printed job, game win/digest/unit row, CPU record and forecast line
  reconciles to archived original/A data. Mirror-on EDF is 28 earlier,
  five later/lost, net **−23** summed turns versus original. Relative to
  published A, it improves 1526339 and the known 1534977 seed, with no
  newly later game. The one forecast-divergence seed is shared by all
  three arms. All five mirror-on later/lost EDF seeds recover by the
  original play turn at exact depth 8/budget 0, including 1533865 T7
  versus original T8; the five-job engine exited 0 with no forecast
  divergence. The [archive verifier](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf-mirror-heldout-six-complete/report.md)
  passed all 6,000 play rows and five raw depth-8 rows against published
  baselines. The session safety audit exited 0 after scanning 152
  checkouts/worktrees. This is EDF-only comparison evidence;
  Dragonstorm +3, Goblins +1 and Jumbo +1 still block adoption under
  the full six-population gate. The main prototype source tree remains
  `af72a96edba169359c4d9b0ca5653be1109c6c9a`.
- **Later Dragonstorm/Jumbo play decisions localized
  (2026-12-15 ~19:20 UTC):** A four-job paired trace batch on the pinned
  composite binary reproduced every published win/digest/unit row for
  Dragonstorm 1534904 (original T7, A loss) and Jumbo 1533316
  (original T4, A T5), with identical opening hands and no forecast
  divergence. The [verified trace archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/failing-play-traces-next-complete/report.md)
  locates the first action split: Dragonstorm turn-2 first main original
  Unclaimed Territory versus A Mountain → Rite of Flame → Ruby
  Medallion; Jumbo turn-1 first main original Forest → Utopia Sprawl
  versus A Forest only. This identifies the finite-budget decisions to
  inspect next, not their search cause. Both A games recover in their
  already published exact depth-8 replays. No profile or default changed.
- **Jumbo 1533316 turn-1 search trace pinned (2026-12-15 ~19:22 UTC):**
  Separate one-job old/A runs with print-only `MTG_FSW_TRACE=1` at turn 1
  reproduce the published T4/5,610-unit and T5/19,520-unit rows.
  The [verified raw trace archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/jumbo1533316-fsw-t1-complete/report.md)
  shows both arms enumerate `Forest → Utopia Sprawl`. Original finds a
  T4 tail at depth 4; A gets no win from that plan at depth 4, then its
  depth-1 fallback scores Sprawl T6 and Forest alone T5. This locates
  A's turn-1 choice after plan enumeration; the deeper budget/branch
  cause is still open. No profile or source changed.
- **Dragonstorm 1534904 turn-2 print trace pinned
  (2026-12-15 ~19:25 UTC):** Separate old/A one-job controls reproduce
  the published original T7 and A loss with matching digests/units and
  no forecast divergence. Their [verified 156-row FSW traces](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1534904-fsw-t2-complete/report.md)
  are identical line for line; both list the Territory and Medallion
  plans, and every printed tail is 9. The turn-2 action choice differs,
  so this print surface does not expose the value/tie decision. Its
  cause remains open; no ordering or profile change is justified.
- **Dragonstorm 1534904 fallback depth gate diagnosed
  (2026-12-15 ~19:35 UTC):** A [verified trace/census/grid archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1534904-fallback-gate-complete/report.md)
  pins the exact candidate binary and reproduces the published original
  T7/A loss win turns, digests and units in every control. Both arms'
  turn-2 full search finds no line and costs 1,832 units, then invokes
  fresh-budget `SolveWithLookahead`. Original completes rollout depth 4,
  finds the T7 Unclaimed Territory line and commits it; A's start gate
  stops after depth 3 and chooses Mountain → Rite of Flame → Ruby
  Medallion from a no-win tie. Single-worker per-decision census shows
  18,000-unit root budgets and fallback costs of 24,594 original vs
  6,843 A units; the original depth-4 pass uses its permitted overrun.
  A 12-game budget grid shows b20 reproduces T7/loss, b24 makes both T7,
  and b32/40/80 remains T7/T7. The earlier Dragonstorm seeds 1525305
  and 1525413 still fail at b24, while b32+ loses the original T4 line
  at 1525305 in both arms. Next: isolate the extra A cost in fallback
  passes; no profile/default change or adoption.
- **Dragonstorm 1534904 fallback start gate measured
  (2026-12-15 ~19:54 UTC):** An isolated 29-line print-only probe on
  private source commit `f53f6daa99f2168a7123ee795a4ec7ad5976ad19`
  recorded pass costs and the start-gate calculation. Its
  [four-control verified archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1534904-la-pass-cost-complete/report.md)
  exactly reproduces the published original T7/46,753-unit and A
  loss/36,908-unit game rows with the probe on, as well as the A row
  with the probe off; all have no FD. With an 18,000-unit fallback root
  budget, original spends 6,357 units through depth 3 and estimates
  depth 4 at 11,598.33 versus a 12,807.30 gate, enters and finds T7.
  A spends 6,843 through depth 3 and estimates depth 4 at 14,037.52
  versus a 12,272.70 gate, so it skips. The difference is 21 extra A
  units at depth 2 and 465 at depth 3, amplified by the pass estimate.
  At comparison-only 24 ms, A's gate rises to 16,232.70 and it enters
  depth 4, finds T7, and matches the earlier budget grid. The extra
  work's source is still open; the fixed candidate, shipped profile,
  shared defaults, references, ground truth and **HOLD** verdict are
  unchanged.
- **Dragonstorm 1534904 augmentation flag ablation complete
  (2026-12-15 ~20:00 UTC):** Ten exact, single-worker controls on the
  isolated print-only binary reproduce published original and A rows,
  with engine exits 0 and no FD. The
  [verified raw archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1534904-la-flag-ablation-complete/report.md)
  shows core augmentation off restores the original T7/digest, 46,753
  total units and depth-2/3 costs of 1,621/4,336; core augmentation on
  incurs 1,642/4,801 and skips depth 4. Turning each of the six
  companion flags off individually leaves the latter costs and loss
  unchanged. Native tail off changes 540 later units only. The extra
  work now localizes to core augmentation on this seed; its candidate
  and nested-rollout source remains open. No candidate, profile,
  default, reference, ground truth or adoption change.
- **Dragonstorm 1534904 fallback candidate costs pinned
  (2026-12-15 ~20:08 UTC):** Isolated print-only private source commit
  `c7e3d3e2b5a1e55e0d5c6b5d24d986764106d9cd` adds a per-candidate
  unit trace at the turn-2 fallback's depth-2/3 passes. Its
  [three-control verified archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1534904-la-candidate-cost-complete/report.md)
  reproduces published original T7/A loss rows, digests and units
  with the trace on, and the A row with it off; all exits 0, no FD.
  Four candidate costs exactly sum to each pass total. The Medallion
  candidate costs one unit in either arm; A's additional 21 depth-2
  units split 7/7/7 across the three pass candidates, and its 465
  depth-3 units split 142/151/172 across those same candidate indexes.
  This pins all 486 extra units to their candidate evaluations. The
  trace's plan description omits land pins and does not reveal the
  nested source of the cost. The fixed candidate, shipped profile,
  shared defaults, ground truth, references and **HOLD** verdict remain
  unchanged.
- **Dragonstorm 1534904 scalar walk-widening cause isolated
  (2026-12-15 ~20:22 UTC):** The pinned candidate's per-game payment
  stats show A makes 6,406 gate asks, **zero pay admits**, and 6,406
  refusals on this seed. An isolated source branch adds comparison-only
  `MTG_AUGMENT_WALK_EXTRA=0` at the scalar bound; unset and explicit on
  arms reproduce the published A loss. The
  [seven-row verified archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1534904-walk-extra-ablation-complete/report.md)
  shows that A with walk widening off exactly restores the original
  T7 digest, 46,753 units, all fallback candidate costs and depth-4
  entry, while still making 7,231 A gate asks with zero pay admits.
  Thus widening is causal for the 486 added fallback units on this
  seed. The mechanism within widening (extra odometer positions or
  exact-gate suppression) remains open. This ablation may lose useful
  lines elsewhere and is not an adoption candidate; the fixed
  candidate, profile, defaults, references, ground truth and **HOLD**
  verdict remain unchanged.
- **Dragonstorm walk-widening tradeoff pinned across all changed seeds
  (2026-12-15 ~20:25 UTC):** The six published held-out populations
  have exactly four Dragonstorm win-turn changes: three A-later/lost
  games (1525305, 1525413, 1534904) and one A-earlier game (1534607).
  The [verified four-seed archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm-walk-extra-four-changed-complete/report.md)
  holds new exact old/A/A-walk-off raw controls for the first two and
  the earlier seed, and rechecks the prior 1534904 controls. All exit
  0, match published original/A turns, digests and units, and have no
  FD. Walk-off matches the original complete game row on every one:
  it repairs all three known deficits **and loses the known 1534607
  T4 A gain**. Blanket disabling of walk widening is therefore not a
  safe mitigation. The full 6,000-seed off arm is unmeasured, and a
  narrower bound must preserve 1534607. The fixed candidate, profile,
  shared defaults, references, ground truth and **HOLD** verdict are
  unchanged.
- **Dragonstorm exact-gate suspension isolated
  (2026-12-15 ~20:39 UTC):** A second comparison-only private branch
  keeps the selection-exact mana gate active while A's scalar walk
  remains widened. Its [verified four-seed archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm-walk-gate-four-complete/report.md)
  has 16 exact rows across default, explicit on, gate kept and walk off.
  Default/on exactly reproduce published A; gate-kept and walk-off
  exactly reproduce original turns, digests and units on all four
  Dragonstorm changed seeds. Every A payment-stat row has zero pay
  admits, including the A-earlier 1534607 T4 game. Thus the changed
  lines on these seeds come from suspending the selection-exact gate,
  rather than from positive A payment verdicts or widened odometer
  positions alone. Keeping that gate wholesale also loses the useful
  T4 line; it is a diagnostic, not a fix. The next task is to identify
  the gate refusal hiding 1534607 and separate it from work on the
  three deficit seeds. Candidate, profile, shared defaults, references,
  ground truth and **HOLD** verdict remain unchanged.

- **Dragonstorm narrow Apex gate exception passes four focused seeds
  (2026-12-15 ~20:51 UTC):** The exact gate's verification mode on
  1534607 finds 804 emitted plans among 5,792 refused selections;
  first examples hold Ruby Medallion and Apex of Power. Original with
  verification wins T4, proving a preexisting gate blind spot. A
  default-off, comparison-only exception for hand-cast impulse mana
  actions was built on isolated private commit `79781f7d2`. Its
  [verified five-arm archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm-apex-gate-four-complete/report.md)
  has 20 exact game rows with exit 0 and no FD. A with the exact gate
  kept plus the exception wins T4 on 1534607 (a different valid digest
  from published A) and matches original win turns on all three known
  Dragonstorm deficits. Original with the exception finds that same
  T4 line, so the benefit does not need a positive A payment verdict;
  every A stats row has zero pay admits. The 1534904 win costs 118 more
  units than original but has the same digest. This is a focused source
  candidate requiring full held-out, CPU, other-deck and d8/b0 checks;
  no fixed candidate, shipped profile, shared defaults, references,
  ground truth or **HOLD** verdict changed.
- **Global exact-gate mitigation rejected on the complete changed-row
  screen (2026-12-15 ~21:20 UTC):** A PGO+LTO binary of the isolated
  Apex-exception branch replayed all 210 seeds with changed win turns
  in the six held-out populations, in both default A and gate-kept plus
  Apex-exempt arms. The [verified archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/apex-gate-all-changed-complete/report.md)
  matches all 210 default A turns, digests and units to publication;
  both arms exit 0 with zero FD. The gate-kept arm repairs eight known
  A deficits (three Dragonstorm, three EDF, Goblins and Cyclone), but
  gives up 20 known A gains: **19 Elves and one EDF**. The preliminary
  eight-seed gainer screen had retained all eight, showing the need for
  full changed-row coverage. Counts on these 210 selected seeds are
  default A 170 earlier / 38 later / 0 tied / 2 lost versus gated
  A 150 / 31 / 28 / 1. Tied seeds were not replayed, so this is not a
  69-deck quality claim; loss of known useful lines already rejects
  the broad gate rule. Every lost-gain game has positive A payment
  admissions, while all four changed Dragonstorm seeds have zero;
  these are game-level counts and do not establish a safe local gating
  condition. The next diagnostic should preserve A-paid selections
  while excluding the zero-admit Dragonstorm work. The fixed candidate,
  profiles, shared defaults,
  references, ground truth and **HOLD** verdict remain unchanged.
- **Emission-stage gate rescue probe rejected on a focused screen
  (2026-12-15 ~22:00 UTC):** An isolated default-off flag kept A's widened
  scalar odometer and tested A payment before rejecting selections at
  the old gate. The [verified ten-seed archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/emit-gate-pay-focused-complete/report.md)
  holds default A, selection-only and full-bound controls, all exit 0
  with zero FD and exact published A baseline rows. Selection-exact
  alone changes no row. Full-bound plus A rescue repairs Dragonstorm
  1525305 and 1534904, preserves its T4 gain at 1534607 and three
  sampled Elves gains, and repairs Goblins/Cyclone; but 1525413 stays
  T5 and EDF 1525080 loses its A T7 gain (T8), with game CPU rising
  14.508→25.612 s. That is enough to reject this variant under the
  user's useful-line constraint. It does not support a deck-wide CPU
  or quality claim. Fixed candidate, profiles, shared defaults,
  references, ground truth and **HOLD** verdict remain unchanged.

- **Churn assessment and Dragonstorm 1525413 trace scope
  (2026-12-15 ~22:20 UTC):** The adoption review now distinguishes
  contained payment-mechanic additions from the still costly
  solver/search/execution integration, using the historical
  [convergence ledger](../../logs/mana-proto-a/convergence-ledger-1017.md)
  and the two rejected gate mitigations. The ledger counts 60 fixes,
  eight break events and 26/60 shared-logic reworks through §164;
  it is not a wall-clock speed comparison. An isolated print-only
  [`MTG_MANA_DIRECT_WIN_TRACE` probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1525413-direct-win-probe-complete/report.md)
  on seed 1525413 reproduced exact
  published original T4/A T5 turns, digests and units, as did gate-kept
  Apex-exempt T4 and emission-gate-pay T5 controls, with zero FD. It
  printed no turn-4 `SolveWithLookahead` menu in any arm, so it gives no
  evidence that A removes an immediate-win candidate at that site.
  Existing `MTG_PLAN_DUMP` also printed no real turn-3/4 root for this
  game; inspect the value-play/committed-line decision host before
  adding another targeted trace. The diagnostic source is isolated on
  `wip/mana-proto-a-direct-win-trace-20261215` at `fe868cf6f`;
  fixed candidate source, profiles, shared defaults, references,
  ground truth and **HOLD** verdict remain unchanged.

- **User convergence horizon (2026-12-15 ~22:25 UTC):** The user expects
  visible closure of the issue list and a decision-ready redesign in
  under a month, with only a small evidence-based overrun; a flat fix
  rate would call for rethinking the design. The adoption review now
  carries dated 2026-12-22, 2026-12-29 and 2027-01-06 checks (the outside
  date was tightened after the user's 2026-12-16 clarification). Count
  verified source repairs preserving known useful lines, full-deck
  quality, depth-8 recovery and measured CPU as progress; diagnosis
  alone is not closure. The isolated EDF empty-second-main mirror has
  six-block EDF evidence but is not yet a 69-deck-integrated candidate.
  Three net-worse decks, older AA tail and heavy/capped coverage remain
  open. The fixed candidate and **HOLD** verdict are unchanged.

- **EDF mirror full-deck integration screen launched
  (2026-12-15 ~22:29 UTC):** A pinned 69-deck, trial-arm-only replay of
  the published shipped-settings 1534000–1534999 manifest is running
  with `MTG_EDF_EMPTY_M2_MIRROR=1` on each job. It uses isolated source
  `0b8259f81` / tree `11553d2f4`, Release binary SHA
  `1e61656971d510ee1ded17c417d87e86aeae57243bcb4ff1a8290b13e91619d3`,
  6,900 jobs / 69,000 games, all 32 available workers, 30 GiB engine
  RSS cap and the one-big-run lock. Engine PID 1190011; output
  `S8/edf-mirror-all69-1534000/`. The [runner](../../logs/mana-proto-a/bpcomp1057-depth-guard/run-edf-mirror-all69-1534000.py)
  pins the exact published manifest hash and copies every trial job
  with only the mirror flag added. The [checker](../../logs/mana-proto-a/bpcomp1057-depth-guard/check-edf-mirror-all69-1534000.py)
  is prepared to reconcile all per-game turns, digests, units,
  fingerprints, CPU and forecast divergences against the published
  paired population. This is a same-seed source screen, not a new
  held-out quality population; no verdict is inferred before engine
  exit and independent checking. The fixed candidate and **HOLD**
  verdict remain unchanged.

- **EDF mirror all-deck run corrected to PGO (2026-12-15 ~22:34 UTC):**
  The first launch used the isolated Release binary, contrary to the
  repo's PGO+LTO rule for long runs. Engine PID 1190011 was stopped
  deliberately with SIGINT; its driver recorded exit −2. Its partial
  output is preserved at `S8/edf-mirror-all69-1534000-release-aborted/`
  and must not be analyzed as a complete population. A full-suite PGO
  build of the exact isolated source is running with
  `PGO_COMPILE_JOBS=2` to limit compile memory and the default 32
  training workers. After the PGO stamp and binary are verified, the
  all-deck runner will be repinned and restarted in a fresh directory.
  No candidate or adoption verdict changed.

- **EDF mirror PGO all-deck screen running (2026-12-15 ~22:57 UTC):**
  The full-suite PGO+LTO build exited 0 with `build/PGO/SRC_TREE`
  `11553d2f4f1c09c445d5637aed82efc909ada9bf`, `TRAINED_ON=suite`
  and binary SHA-256
  `7f1ab7512b29cc1cf476c67db852a68eac43126b04a52a961b1b3932c6903c92`.
  The corrected 69-deck/6,900-job/69,000-game same-seed trial-arm run is
  active at `S8/edf-mirror-all69-1534000/`, PID 1197872, with all 32
  available workers and the 30 GiB engine cap. The five sixth-block
  known later/lost seeds were replayed separately at exact depth 8,
  budget 0 on the same PGO binary: AA 1534061 and 1534487 T4/T4,
  Dragonstorm 1534904 T7/T7, EDF 1534798 T4/T4 and EDF 1534977
  T3/T3 versus original play; engine exit 0, no FD. These are pinned
  known-seed checks, not an all-deck verdict. A matching original-arm
  EDF replay is prepared for after the big run because the mirror flag
  can also affect the original arm. No candidate or adoption verdict
  changed.

- **Dragonstorm 1525413 decision host pinned (2026-12-15 ~23:12 UTC):**
  A [six-row exact trace archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1525413-turn1-host-complete/report.md)
  holds paired original/A P16, top-level SolveWithLookahead, and
  FullSearchLine turn-one diagnostics under the published 20 ms
  composite jobs. All six raw win/digest/unit rows reproduce the
  published T4/15,026-unit original and T5/58,705-unit A, no FD.
  The original T1 leafless depth-4 pass completes for 14,293 units
  and projects T4 under Dwarven Hold plus two Lotus Blooms. A's T1
  depth-4 pass spends 17,279 units and commits depth 2. The top-level
  SolveWithLookahead T1 trace prints nothing; the value-play leafless
  search is the host. The follow-up ledger below corrects this entry's
  mistaken reading that A's depth-4 pass completed. The fixed candidate
  and **HOLD** verdict are unchanged.

- **Dragonstorm 1525413 budget cause corrected (2026-12-16):**
  The [paired path and work-ledger archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1525413-budget-path-complete/report.md)
  reproduces the published original T4/15,026-unit and A T5/58,705-unit
  raw game rows under three print-only diagnostics. `P4:17279/0/0/1/9`
  means the A leafless depth-4 pass **overran and rolled back** at the
  18,000-unit turn-one limit; status 1 is not completion. The original
  `P4:14293/0/0/1/4` completed and found the T4 line. The root trace
  stops A after two `Dwarven Hold` variants, before the third variant
  (`Dwarven Hold; Lotus Bloom; Lotus Bloom`) whose original turn-two
  child leads to T4. The P17 pass ledger charges A 13,623
  `fs_bp_wave` units before overrun, versus 9,727 in the original
  completed pass. This narrows the issue to search work under the
  fixed limit; it is not a missing A projection in a completed pass.
  A safe source repair and held-out proof remain open. Candidate,
  shared defaults, references, ground truth and **HOLD** are unchanged.

- **Dragonstorm wave duplicate cause split (2026-12-16):** An
  [isolated print-only paired archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1525413-wave-drop-complete/report.md)
  reproduces both published exact game rows and crosses each turn-four
  depth-one breakpoint-wave post-apply duplicate with cast-payment
  failures, including nested continuations. A has 15,664 duplicate
  states there, versus 5,120 original; 12,628/4,141 respectively have
  **no failed cast**. Of the 10,544 extra A duplicates, 8,487 have no
  payment failure and 2,057 do. These are whole-game diagnostic counts,
  not a turn-one pass-only ledger. Tightening cast payability alone
  targets a minority of this observed extra work. A default-off
  Dragonstorm provider move-order probe is being tested separately;
  no candidate or **HOLD** verdict changed.

- **Dragonstorm Bloom-first ordering focused screen (2026-12-16):**
  The [verified four-seed archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm-bloom-order-four-complete/report.md)
  replays all published Dragonstorm win-turn changes with exact old/A
  controls and a default-off provider-only plan-order probe. It restores
  seed 1525413 from A T5 to T4, preserving the original T4 digest at
  976 game units versus A's 58,705; its turn-one depth-four pass tries
  `Dwarven Hold; Lotus Bloom; Lotus Bloom` first and finds T4 after 243
  pass units. The known A T4 gain at 1534607 stays T4; the other two
  deficits remain. This is **not** a deck-level closure: unchanged
  seeds, CPU, and fresh held-out quality remain unmeasured. An isolated
  candidate with only the behavior change is at `0a6b9372b`; PGO and
  broad replay are next. Fixed candidate and **HOLD** remain unchanged.

- **EDF mirror integrated quality and pooled control verified
  (2026-12-15 ~23:52 UTC):** The [69-deck same-seed PGO archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf-mirror-all69-1534000-complete/report.md)
  has engine/checker/independent archive-verifier exit 0 for 6,900 A
  jobs / 69,000 games, 100 matching mirror-on original EDF jobs / 1,000
  games, and five exact d8/b0 jobs. All 68 non-EDF decks match the
  published A win turns, digests, units and fingerprints exactly. EDF
  changes 46 digests/units, 44 fingerprints and only one win turn:
  1534977 T4→T3. The original EDF sixth block has no win-turn change.
  Matched sixth-block count is 6 better/62 tie/1 worse (Dragonstorm
  +1); four later games all recover at d8/b0. No extra forecast
  divergences. The [six-block original EDF mirror archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/edf-mirror-original-six-complete/report.md)
  independently verifies 600 jobs / 6,000 original-arm games. It
  finds one original-arm gain at 1526339, so matching A-on versus
  original-on pooled EDF is −22 summed turns (27 earlier/5 later),
  versus −23 compared with original-off. All five later games are the
  archived depth-8 recoveries; no original-on-only FD. This closes
  the EDF 1534977 recovery miss in the isolated mirror source. Three
  net-worse decks, the older AA 1523401 cap-exit verdict, CPU and
  heavy/capped coverage remain open; the fixed candidate source and
  **HOLD** adoption verdict are unchanged.

- **Dragonstorm Bloom ordering matched PGO screen (2026-12-16):** The
  [verified seven-block archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm-bloom-pgo-seven-complete/report.md)
  replays both arms over all six published Dragonstorm seed blocks plus
  one fresh 1,000-seed block on the clean, provider-only source
  `0a6b9372b`. All 14,000 games complete with zero forecast divergences.
  The ordering repairs A 1525413 T5→T4; it also improves 1526060 T7→T6
  in both arms and preserves the known A 1534607 T4 gain. Against the
  matching original-on arm, A still has 1525305 T4→T5 and 1534904
  T7→loss, offset by 1534607 T5→T4: **+2 summed turns** over the six
  published blocks. The fresh block ties on win turns. Both remaining
  A deficits recover at exact depth 8/budget 0 on this source. Matched
  Dragonstorm CPU is +12.9% over six blocks (+11.1% including fresh);
  the pooled 69-deck CPU issue remains open. This repairs a seed without
  closing a net-worse deck, so the December 22 closure condition is not
  yet met. The fixed composite source and **HOLD** remain unchanged.

- **Goblins 1526322 budget host isolated (2026-12-16):** A
  [verified paired trace and eight-flag ablation](../../logs/mana-proto-a/bpcomp1057-depth-guard/goblins1526322-budget-host-complete/report.md)
  reproduces published original T3/A T4 with no FD. In turn-two
  second main, original finds a T3 tail within 47,400 of its 54,000
  decision units; A reaches 54,002 with no T3 tail. The final depth-two
  pass charges 44,054 original versus 51,118 A enumeration visits,
  a 7,064-visit work-path difference. Disabling only core augmentation
  restores T3; disabling any of the six support flags individually does
  not. This identifies the budgeted search host but is **not a source
  repair** or a net-worse-deck closure. The December 22 condition and
  **HOLD** verdict remain open.

- **Goblins conservative walk fallback isolated (2026-12-16):** The
  [verified four-mode exact replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/goblins1526322-three-probes-complete/report.md)
  rejects three default-off focused probes as repairs: grouping mutually
  exclusive candidate yields has no game effect because all 380 turn-two
  enumerations in each arm have only singleton groups; sending Pashalik
  plans back saves original units but leaves A T4; bringing Skirk plans
  forward changes no game row. A alone has 71 unbounded walk ceilings
  among those calls, all from `Skirk Prospector`'s one-step model fallback
  `in-line sacrifice outlet not built`. The next source design should
  preserve unbounded search for selections containing the unsafe outlet
  while retaining a finite proven bound for selections omitting it.
  This was a mechanism target, not a source repair or a net-worse deck
  closure. Three failing decks and **HOLD** remain.

- **Goblins conditional safe walk rejected (2026-12-16):** A
  [verified three-mode exact replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/goblins1526322-safe-walk-rejected/report.md)
  tested that mechanism in isolated default-off source `89758c128`.
  All 71 unsafe scopes use the plain DFS. Their safe-only ceilings are
  0–2 mana; verify mode's full walk traces at least 304 selections above
  those ceilings and zero emitted-plan violations. Applying the cut
  leaves original T3/A T4, digests, deterministic units, A T2 54,002
  budget use and 51,118 charged visits exact. Thus the specific safe-only
  bound does not repair the budgeted Goblins deficit; it has no proven
  pooled CPU effect. Three net-worse decks and the December 22 source
  closure remain open. The fixed candidate and **HOLD** are unchanged.

- **Goblins projected-turn budget gap attributed (2026-12-16):** The
  [verified per-enumeration and cache-census archive](../../logs/mana-proto-a/bpcomp1057-depth-guard/goblins1526322-projected-enum-attribution/report.md)
  shows the decisive turn-two decision bills 31 turn-two-state
  enumeration visits in each arm. The entire 7,064-visit final-pass gap
  comes from projected turn-three continuations: original bills 44,054;
  A generates 81,854 raw visits, credits 30,736 no-plan visits and bills
  51,118. Grouped by broader state identity, A's path reaches 107
  identities absent in original's capped path, while original reaches
  189 absent in A's; shared identities cost 22,623 fewer billed visits
  under A. These path differences are not proven redundant. Exact
  continuation keys recur within each arm, but whole-game re-enum
  census says most repeats read budget state and are unstorable
  (`why=0x230`), with zero breakpoint-cache clears. A cache change
  must separate budget-dependent verdicts from state-dependent plans;
  reusing the current result directly is unsafe. A one-game ablation
  with free cache hits (`MTG_CACHE_HIT_CHARGE=0`) restores A T3 but uses
  a cache-residency-dependent pricing mode; mode 2 retains A T4 and is
  known to overcharge warm hits on other decks. This confirms the
  pricing lever is large, not that either mode is a safe repair. No source repair,
  net-worse deck closure or pooled CPU reduction yet. The December 22
  checkpoint and **HOLD** remain open.

- **Gods key-batching CPU probe rejected (2026-12-16):** An
  [isolated four-pass PGO comparison](../../logs/mana-proto-a/bpcomp1057-depth-guard/gods-stepkey-batch-rejected-complete/report.md)
  preserves all 200 published A-side game rows, but its apparent 0.73%
  mean CPU saving is smaller than the 4.52% spread between baseline
  passes. Paired retired instructions fall 1.03%, while paired CPU time
  rises 1.97%. The source remains outside the combined candidate; no
  measured CPU reduction path is established.

- **Merfolk Turns oracle objective screen (2026-12-16):** A
  [verified ten-seed replay](../../logs/mana-proto-a/bpcomp1057-depth-guard/merfolk-current-coverage-wins-complete/report.md)
  matches the census results and all per-game rows in both arms. All 52
  `ORACLE-GAP` reports per arm occur in one T5-winning game: 48 at T5
  cannot improve the win turn from those decisions; four at T4 remain
  potentially useful. Its one `APPLY-DROP` is also at T4. This narrows
  coverage utility work but closes neither the payment disagreement nor
  the remaining quality and CPU gates. **HOLD** remains.

- **Mirrorwing shared enumeration gaps attributed to fresh Treasure hold
  (2026-12-16):** A [verified four-seed, two-arm
  ablation](../../logs/mana-proto-a/bpcomp1057-depth-guard/mirrorwing-fresh-hold-cause-complete/report.md)
  shows 18 `ENUM-GAP` per arm with total-mana pruning disabled and zero
  with the fresh Treasure hold disabled. The combined disable also has
  zero. All four games retain their shipped-setting win turns and digests
  in every mode; the pruning-only control is exact on search units too.
  An eight-job exact depth-8/budget-0 control also leaves all four win
  turns and digests unchanged with the broad hold release.
  This is an existing shared policy restriction, not an A-only payment
  gap, and the broad release has no measured play benefit in this small
  sample. Selective-line usefulness at larger budget remains unknown.
  Dragonstorm, Goblins and the fresh-block deficits still determine the
  adoption hold.

- **A walk-capacity cost shortcut rejected (2026-12-16):** The
  [verified print-only census](../../logs/mana-proto-a/bpcomp1057-depth-guard/walk-capacity-census-1541-sample/report.md)
  on the current alpha/Bloom flags preserves 25 exact held-out game rows.
  Ten spaced Gods seeds make 151,302 A walk-capacity calls: every candidate
  contributes zero modeled extra mana, but 221 calls still widen because
  modeled board supply exceeds the original scalar ceiling. Ten Blood Sun
  seeds make 93,659 such calls, with 13,998 board-only widenings. Focused
  Hydras 1541284 and EDF 1541001 show positive candidate contributions
  that a generic shortcut must retain. A candidate-only early exit is
  therefore unsafe without a board-supply and usefulness proof. The
  diagnostic is default-off on isolated branch `12efb9d91`; no CPU saving,
  deck closure or adoption change is claimed. The December 22 cost gate
  and **HOLD** remain.

- **Corrected reserve fails a new held-out deck; narrower boundary review
  started (2026-12-16):** The [full same-seed A-arm
  screen](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-all69-1541000-complete/report.md)
  on private source `adeeac97f` closes Hydras 1541284 T7→T6 across
  69,000 known A games without losing a known gain; a same-binary PGO
  control reproduces that T6. The [new paired 69-deck, 1,000-seed
  block](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-fresh1542000-complete/report.md)
  instead has **6 better / 62 tied / 1 worse**, with Storage Lands +2
  from two T6→T7 games, 34 A-earlier / 9 A-later games, no A-only
  forecast divergence, **+10.44% A thread CPU** and **+0.07% search
  units**. [All nine later games](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-fresh1542000-recover-complete/report.md)
  recover or improve at exact depth 8/budget 0 (eight same, one earlier).
  A [same-binary reserve-off
  ablation](../../logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-storage-ablation-complete/report.md)
  restores both Storage Lands T6 rows with exact original digests and
  units; the guard itself caused the new loss. The published Goblins
  +1 remains exact on this source. This is a measured shared-scheduling
  churn event, not a durable quality closure or CPU path. The
  [adoption review](mana-proto-a-adoption-review.md) remains **HOLD**;
  the [narrower integration review](mana-proto-a-integration-rethink-2026-12-16.md)
  starts now, ahead of the December 22 gate. The working go/rethink
  date is December 29, with January 6 the hard outside limit. The
  corrected guard and all other levers remain comparison-only; no
  shared default, profile, ground truth, clean-deck ledger or reference
  changed.

- **Narrower-boundary early readout (2026-12-17):** The
  [verified 34-game original d8/b0 inventory](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-original-unlimited-fresh1542000-complete/report.md)
  finds **28** fresh A-earlier outcomes still unrecovered by original search,
  including all 18 Elves gains; six recover at the same turn. These are
  search-result differences, with payment attribution still open. A
  [default-off, private same-node base-plan interleave](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-priced-stream-first-complete/report.md)
  passes the two Storage T6 controls and retains all 34 *flag-off* gain-sweep
  win turns, but it does not fix Hydras T7 or published Goblins T4. With
  the reserve removed, Blood Sun 1542373 also falls from fresh A T6 to T7;
  a same-binary reserve ablation proves that the reserve restores its T6
  while the prior Storage ablation proves that it harms two wins there.
  An [isolated trace](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-wave-witness-trace-complete/report.md)
  shows Hydras's T6 wave win 386 units after its T6 reserve cut, while
  Storage's harmful cut is at T2 and Blood Sun's helpful cut is at T1.
  A [depth-2 admission probe](../../logs/mana-proto-a/bpcomp1057-depth-guard/narrow-depth2-probe-complete/report.md)
  restores published Goblins 1526322 to its original T3 digest and keeps
  the two Storage T6 controls, but leaves Hydras/Blood Sun T7 without the
  reserve. It preserves all 34 flag-off gain win turns/digests at **+13%**
  pooled units and **+4.4%** CPU on that selected sample; a global depth
  increase is therefore not a demonstrated quality/cost closure.
  This ordering-only version is rejected before a broad block. The next
  comparison must price breakpoint waves at the node and separate charged
  continuation derivation from reusable construction. Adoption stays
  **HOLD**; the December 22 quality/cost gate remains.
