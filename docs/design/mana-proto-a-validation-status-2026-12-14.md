# Mana prototype A validation status — 2026-12-14

Prototype A is still experimental on `wip/mana-proto-a-20261210`. **Recommendation:
hold adoption.** The user's two adoption gates are: every later A game must recover
at depth 8 with unlimited budget, and every deck's paired win-turn total must be
nonpositive on a large held-out sample. Current evidence does not meet those gates.
No shared-branch defaults, ground truth or clean-deck ledger have changed.

## Completed population evidence

Eight fresh 69-deck populations (`fresh1036`, `fresh1045`, `fresh1047`,
`fresh1049`, `fresh1051`, `fresh1055`, `fresh1057`, `fresh1059`) cover 8,000
held-out seeds per arm per deck. [Recomputed pooled totals](../../logs/mana-proto-a/fresh1059-complete/pooled-eight.json):
9 deck means improve, 58 tie and 2 are worse. Elves gains 135 summed turns,
EDF 36, AccomplishedAlchemist 23 and Bruna 15; JumboCactuar loses two turns
and UnpredictableCyclone loses one. NivMizzetCombo is now one turn better
pooled. Both Jumbo later games recover with identical play at depth
8/unlimited, so they are finite-budget effects, but **+2 is still worse, not
neutral** under the user's bar. Across these mixed i134/i135/i137 runs, A uses
1.0713 times original thread CPU.
The [current-i137-only cohort](../../logs/mana-proto-a/fresh1059-complete/pooled-i137-five-report.md)
comprises five populations, 5,000 paired seeds per deck. It independently
recomputes 8 better / 59 tied / 2 worse decks and a 1.06841 A/original
in-game thread CPU ratio. The two worse decks remain JumboCactuar +2 and
UnpredictableCyclone +1. This estimate uses only the frozen source being
validated; its exact per-deck CPU and turn sums are in
`pooled-i137-five.json`.
The [handoff](handoff-mana-redesign-to-codex-2026-12-14.md) and each published
`logs/mana-proto-a/fresh*-complete/` directory retain the per-population receipts.

The sixth population, [`fresh1055`](../../logs/mana-proto-a/fresh1055-complete/),
is complete: three deck means improve, 65 tie and NivMizzetCombo worsens by two
summed turns. Its four later games all [recover](../../logs/mana-proto-a/fresh1055-complete/recover/)
at depth 8/unlimited, with no new later game in Hinata. Its nine forecast
divergence seeds all occur in both arms; A/original thread CPU ratio is 1.0638.
The seventh population, [`fresh1057`](../../logs/mana-proto-a/fresh1057-complete/),
is complete: 69 decks,
1,000 seeds per arm each, six better deck means, 63 ties and no worse deck mean;
35 earlier and one later game; A/original thread CPU ratio 1.0678. Its sole later
game, AccomplishedAlchemist 1522482, [recovers](../../logs/mana-proto-a/fresh1057-complete/recover/f1057a/)
at depth 8/unlimited. All seven forecast divergence seeds occurred in both arms.
The eighth population, [`fresh1059`](../../logs/mana-proto-a/fresh1059-complete/report.md),
is complete on seeds 1523000–1523999: 5 better / 62 tied / 2 worse decks,
28 earlier, 7 later and 1 recovered A game; A/original thread CPU is 1.0754.
Its nine forecast-divergence seeds all occur in both arms. Cyclone 1523884's
A loss (T5→T6) recovers to T5 in both arms
at depth 8/unlimited, with different play digests; the [replay receipt](../../logs/mana-proto-a/fresh1059-complete/recover/f1059a/report.md)
is archived. The first [two-worker Alchemist replay](../../logs/mana-proto-a/fresh1059-complete/recover/f1059b-2worker-cap16/report.md)
hit its 16 GiB RSS cap after two hours without completing a game. The
[A-only, one-worker 30 GiB retry](../../logs/mana-proto-a/fresh1059-complete/recover/f1059b-trial30/report.md)
also exited 137 on the first seed, 1523401, with zero completed win/unit pairs,
six correct depth-8/unlimited CLI banners and no forecast divergences. All
six recovery verdicts remain **inconclusive**. A guarded, profiled 36 GiB
retry of the first seed is now running on the same frozen binary; it will
capture periodic heap profiles to identify the memory owner if it also reaches
its cap. No depth-8 recovery result is claimed from either cap exit.
A [paired play trace of Alchemist 1523401](../../logs/mana-proto-a/fresh1059-complete/recover/f1059b-playtrace-1523401/report.md)
matches the published original T4/A T5 results and has identical actions and
boards through T4 draw. Original then uses Living Wish for Galvanic Alchemist
and wins with Combo Off; A selects other T4 plays and wins T5. A diagnostic
route trace finds the same T4 winning route in both arms during a forecast,
so the route exists in A's move set. This does not settle the depth-8 recovery
or the cause of the play-budget selection difference. A paired 20/40/80 ms
replay retains original T4/A T5 and the same digests throughout; simply
doubling or quadrupling this game's budget does not restore T4.
EDF seed 1523110 is a separate A gain: original is unwon by turn 8 and A wins
on turn 8 at play settings, and the [depth-8/unlimited replay](../../logs/mana-proto-a/fresh1059-complete/recover/f1059c/report.md)
retains the same result with no forecast divergence. This is a held-out
A-only line that the original cannot recover at the user's backstop; useful
lines of this kind must survive any cost or search-scheduling change. The
existing EDF 1519700 shared completeness gap remains unresolved.

A [fresh1059 CPU outlier](../../logs/mana-proto-a/fresh1059-aa-c81-cpu/report.md)
in AccomplishedAlchemist c81 has 1,374,619 ms A versus 81,193 ms original
thread CPU for a 1.085× deterministic-unit ratio. Seed 1523817 accounts for
most of it: the A per-game counters attribute 1,050.7 seconds to payment
repair. Across all 69 fresh1059 decks, A/original CPU is 1.0754. The c81 win turns tie, so this is
a separate cost concern, not a c81 quality loss. An independent archived
fresh1051 Alchemist chunk also costs 11.96× original thread CPU with 275.3
seconds in payment repair on one paired seed; the tail recurs across seed
blocks on the same i137 binary.
The complete 1,000-seed Alchemist slice uses 2.123× original thread CPU for
1.014× charged units; its A payment-repair timer sums to 1,219.7 seconds,
about 70% of the deck's 1,745.8-second CPU increase. The compressed 2,000
per-game counters and 200 job lines are in the outlier archive.
An exact one-game 19 Hz `perf` replay of seed 1523817 reproduced A's win,
digest and units, with 10,810 samples and no lost samples. Direct samples
cluster in mana flow, hashing, memory moves and allocation; inclusive stacks
place 59.48% through `AskImpl` and 49.36% through `SolveModel` (overlapping
paths). Deep stack attribution to the ordinary `CheckScript` probe is
incomplete and conflicts with its direct timer, so this profile does not yet
justify removing or rescheduling that check. The verified symbol tables and
raw-data SHA are archived with the CPU report.

A [focused play-budget sweep](../../logs/mana-proto-a/loss-budget1060/report.md)
replays both Jumbo later seeds and both fresh1055 Niv later seeds on frozen
i137. The 20 ms controls exactly reproduce the published games. Every A loss
reaches the earlier turn at 40 ms, but Niv 1521226's original arm worsens
T6→T7 at 40 ms before returning to T6 at 80 ms. This is a diagnostic of
budget-sensitive search, not a play-setting fix; the shipped 20 ms pooled
bar still fails for both decks.

A [Cyclone budget sweep](../../logs/mana-proto-a/cyclone-budget1061/report.md)
on its held-out later seed 1523884 confirms original T5/A T6 at 20, 40,
80 and 160 ms. A reaches T5 only at 320 ms, spending 879,016 units versus
146,592 at 20 ms. All ten jobs are complete, their 20 ms controls match
fresh1059 exactly, and none has a forecast divergence. Raising the global
budget to repair this one game would be a substantial cost change without
a full-deck quality result. The shipped Cyclone pooled deficit remains +1.

## Composite breakpoint candidate

EDF 1519700 is the one known i137 later game that does not recover at
depth 8/unlimited. The cause is a multi-breakpoint continuation gap in the
shared TurnSolver: which compound line is reachable depends on continuation
list order in **both** arms. The `bpcomp1057` candidate opens composite lines
at unlimited budget. [Focused EDF receipts](../../logs/mana-proto-a/bpcomp1057-edf-focused/)
show it restores A 1519700 from turn 6 to turn 5 at play and depth 8, while
preserving A's earlier wins on EDF 1519243 and 1519309.

The complete [q1 paired sample](../../logs/mana-proto-a/bpcomp1057-q1/report.md)
uses 880 manifest jobs identical to `fresh1049` (4,400 games per arm). It finds
only three improved and two worsened win turns versus i137: EDF 1519426 improves
in both arms, EDF 1519700 improves for A, and Gods 1519162 worsens in both arms.
Candidate deterministic work increases 7.4% per arm. Its measured job CPU rises
23.5% pooled, with extra candidate census logging and different concurrent load,
so this is not a production CPU estimate.
The [per-deck q1 unit breakdown](../../logs/mana-proto-a/bpcomp1057-q1/report.md)
shows a 22.0% increase in NivMizzetCombo, 11.1% in Dragonstorm, 10.6% in
MeliraPod and 9.9% in EDF; these are deterministic costs on the matched q1
jobs, not a full-population estimate.

The same candidate causes a new finite quality regression in **both** arms:
Gods 1519162 changes from turn 7 to turn 8 when `MTG_BP_DEV_SEQ_ALL` is enabled.
An [on/off replay with traces](../../logs/mana-proto-a/bpcomp1057-gods1519162/)
isolates the lever and the first changed action on turn 3. The lever-on run
uses 79,930 units versus 57,019 with it off. The candidate's q1 quality sample
is complete. A [budget sweep](../../logs/mana-proto-a/bpcomp1057-gods1519162/report.md)
restores the exact turn-7 play digest with the lever on at 40 ms and above;
the shipped Gods setting is 20 ms. This supports a finite-budget displacement,
and the [turn-3 pass ledger](../../logs/mana-proto-a/bpcomp1057-gods1519162/report.md)
localizes it: the depth-4 hybrid pass costs 16,042 units with the lever on
versus 3,281 off, and the committed depth falls from 4 to 3. The exact added
compound work remains to be identified. It is not ready to cherry-pick.
The [after-apply composite dump](../../logs/mana-proto-a/bpcomp1057-gods1519162/budget-sweep/devseq/dump-on20/report.md)
preserves the failing outcome but records 41 composite candidates only at
turns 5 and 7, depth 1. It does not establish an exact turn-3 H4 origin or a
safe pruning rule.
The [wave-shape replay](../../logs/mana-proto-a/bpcomp1057-gods1519162/budget-sweep/shapes/report.md)
also preserves the on/off outcomes. Whole-game breakpoint-wave applies grow
from 12,243 to 19,663, but its node-level counters do not isolate the
turn-three H4 pass.
A [matched cache-toggle diagnostic](../../logs/mana-proto-a/bpcomp1057-gods1519162/budget-sweep/cache/report.md)
restores Gods T7 at 20 ms with the game line cache disabled, while disabling
the in-window cache alone retains T8. Cache toggles change finite-budget
search scheduling; this is a lead for candidate repair, not a validated
global cache setting or proof of a cache bug.
A [game-line-cache verification pair](../../logs/mana-proto-a/bpcomp1057-gods1519162/budget-sweep/glc-verify/report.md)
also restores T7 with the verifier on and finds no material disagreement
among 798 verified hits in the composite-on game. It does not verify 1,965
early returns, so it leaves the candidate's cache-sensitive scheduling
unresolved. The candidate remains on hold.
A [per-pass handout ledger](../../logs/mana-proto-a/bpcomp1057-gods1519162/budget-sweep/p17-handouts/report.md)
on a print-only diagnostic build exactly reproduces the Gods on/off outcomes.
The costly turn-3 H4 pass hands out zero composite variants in either arm;
all 437 candidate-on handouts occur in other passes. Clearing decision caches
makes H4 cost 16,042 units in both arms, but the candidate-on run still spends
on a later deferred pass and commits depth 3 rather than 4. This narrows the
cost lead to cache history and search scheduling; it does not prove a safe
cache or pruning change.
A follow-up [deferred-pass trace](../../logs/mana-proto-a/bpcomp1057-gods1519162/budget-sweep/p17-handouts/report.md)
pinpoints the candidate's turn-3 selection: it replaces a held T7 forecast
from depth 4 with a T6 forecast from depth 3, and the game ultimately wins
T8. Both forecasts are beyond their respective searched horizons. This is
a specific target for comparable-depth repricing, not a validated fix; the
candidate remains on hold.
A [comparison-only deferred-depth guard](../../logs/mana-proto-a/bpcomp1057-depth-guard/report.md)
now keeps the deeper held line when a finite-budget deferred pass offers only
a shallower, unverified forecast. In focused controls it restores both Gods
arms to T7 at 20 ms and preserves all three EDF witnesses at play settings
and depth 8/unlimited, byte-identically for EDF. The flag is default off on
the private candidate branch. A [completed guard-on q1 sample](../../logs/mana-proto-a/bpcomp1057-depth-guard/q1-complete/report.md)
uses the exact archived 880 jobs / 8,800 games. Versus guard-off, only Gods
1519162 changes win turn: T8→T7 in both arms, restoring frozen i137's digest;
all five forecast-divergence lines are unchanged. Versus frozen i137, only
EDF 1519426 improves T5→T4 in both arms and A 1519700 improves T6→T5; no
q1 game worsens. EDF's paired turn sum improves −4→−5, with all other deck
sums unchanged. Candidate units rise 7.385% original and 7.426% A. The q1
CPU runs had different concurrent load, so broad CPU remains unmeasured.
The next [candidate population manifest](../../logs/mana-proto-a/bpcomp1057-depth-guard/full-prep/report.md)
is prepared for 69 decks and 1,000 fresh seeds per arm (1524000–1524999),
with both composite and deferred-depth-guard flags on. Its 13,800 jobs match
fresh1059's templates exactly except for the 1,000-seed shift; the source,
binary and manifest hashes are pinned. The full candidate run started at
14:16 UTC with 28 workers and an 18 GiB process cap, beside the depth-8
long tail. It has no terminal quality or CPU result yet.

## CPU and decision path

The remaining large A cost sites measured on fresh1036 are about 1,248 s in
AskImpl gate work and 1,400–2,000 s in ResourceAugmentWalkExtra. EDF 1517033
alone spent about 382 s on 7.38 million full-solve gate refusals. Reducing
which gate subsets or extra walks are considered could change useful lines,
so those levers need a quality design decision. Exact caching or lazy work
that preserves the candidate set remains the preferred optimization target.
The candidate itself increases deterministic work by 7.4% across q1's matched
play-settings seeds; its full-population CPU and quality costs are pending.
In a separate [depth-3/5 backstop](../../logs/mana-proto-a/bpcomp1057-backstop/),
the candidate uses 10.63% more units on 1,602 games completed in both builds
and hits the two-million-unit cap on three additional games. It improves two
Fluctuator win turns in that backstop; this is a cost signal, not a substitute
for the play-settings population.

## Decision to revisit

1. Finish the six AccomplishedAlchemist depth-8/unlimited replays; the other
   fresh1059 later game, Cyclone 1523884, already recovers. Archive the six
   verdicts and retain the all-arm forecast-divergence classification.
2. Explain and repair the composite candidate's Gods regression, then measure a
   69-deck held-out population and its CPU.
3. Address JumboCactuar and NivMizzetCombo's finite-budget losses without
   removing useful lines; recheck every deck's net total on a large held-out
   sample after the change.
4. Investigate the Alchemist payment-repair CPU tail. Most ordinary-payment
   probes complete; any optimization must preserve A-added lines and their
   search/executor payment agreement. Remeasure CPU and quality afterward.

EDF 1519700 should be treated as a shared engine completeness defect and fixed
for both arms; its current failure is not evidence that A alone lacks the line.
The recovery gate still needs to hold on the final candidate. Until these
checks pass, the recommendation remains **hold adoption**.
