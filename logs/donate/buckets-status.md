# Donate buckets continuation (Codex, 2026-12-10)

The rc1 recovery and blind batch is complete: 127/127 jobs under
`build/scratch/claude-donate-buckets/rc1/`. Its paired verdict is in
`buckets-handoff3.md`. The optimized engine builds on 42ecbdf1c; the
`mtg-test` build and scenario suite are in progress. The added
`test_donate_buckets.cpp` assertion checks that Persecutor sheds first in a
hand containing Persecutor, Illusions and Donate. This implements the USER's
2026-12-10 direction to shed Persecutor on an Illusions donation line.

## Blind diagnostic

`MTG_SEARCH_BLIND_NOOP=1` on ho gi18 (seed 7025, index 18, d3 b10) gives
T5, digest `ec83a11f90be2315`, 2,338,205 units for both salts 0 and 1.
The actual blind baseline gives T5 at salt 0 and no win within the horizon at
salt 1. The no-op test thus reproduces the clairvoyant game regardless of
salt. It does not show a mechanical discrepancy in the blind wrapper; the
blind's hidden-library choice itself is consequential. This does not yet
prove which clairvoyant line is illegitimate.

## Cheap bucket regression trace

On training gi0 (seed 2002, d5 b200), current-binary prune-only (`P`) wins
T5 and prune+keep-buckets (`PB`) T6. The first visible split is T1 main 1:
P plays Watery Grave, passes; PB plays Polluted Delta, casts Brainstorm, and
puts back Watery Grave and Persecutor. P plays Brainstorm T2 after developing
mana. PBO (bucket ordering without the Ponder/Preordain/cleanup restriction)
also lost a turn in rc1, so the Ponder keep restriction alone cannot explain
this case. Isolate the ordering consumer that changes the T1 choice before
amending the USER's bucket rule; the search can change its opening plan in
response to a later look/put-back order.

The complete traces show why the clairvoyant comparison needs care. P casts
two Brainstorms on T2, draws Illusions then Donate from unknown future library
positions, and wins T5. PB casts Brainstorm on T1, draws Illusions on T5, and
wins T6. In rc1's known-top blind ensemble the P line averaged about 7.83
turns while PB/PBO averaged about 7.0, so this single clairvoyant T5 edge is
not evidence that the bucket preference improves real decisions. Keep the
ordering consumer isolated and judge the adoption on paired blind games.

Do not adopt the bucket or put-back levers yet. The control prune was clean in
rc1 and is now DEFAULT ON: held-out ab2 improved average win turn from
5.520/5.400 to 5.400/5.320 at d3/d5 and cut units to 0.70x/0.68x.
Its only slower normal-budget game (ho gi24) recovered at 10x and was one
turn faster than base. The pre-adoption optimized binary passed 17/17 Donate
unit cases (1,252 assertions), all 4,778 unit cases (3,854,307 assertions),
and 722/722 scenarios. Rebuild and repeat the tests with the new default.

## Fetch and upkeep arms

The first paired batch (`build/scratch/claude-donate-buckets/fetch_pay_ab.*`)
used prune ON, keep buckets ON, bucket restriction OFF, seed 83010 x10,
d3 b10 and d5 b20. Fetch-first OFF/ON and Illusions-pay OFF/ON formed four
arms per depth (80 games). Every arm had the same win turns and digest at
each depth (average 5.50 at both); the maximum unit difference was 0.15%.
The initial manifest with keep buckets OFF was stopped before completion
because fetch-first would have had no consumer in it. A fresh seed 84008
x25 used the same eight arms to see whether these rules affect less common
states.

The fresh run completed 200/200 games. With prune ON, keep buckets ON and
restriction OFF, all four arms had the same win turn in every paired game:
average 5.32 at d3 b10 and d5 b20. Fetch-first alone changed the play digest
and used 0.951x/0.957x the baseline search units at d3/d5; it is now DEFAULT
ON (`=0` restores hand order). Illusions-pay alone left both digests identical
and used 0.994x/0.995x units; it remains DEFAULT ON by the USER's upkeep
ruling. The combined arm also preserved every win turn and used 0.943x/0.954x
units. Batch: `build/scratch/claude-donate-buckets/fetch_pay_fresh.{json,out,err}`.

## Fresh known-top blind put-back comparison

`build/scratch/claude-donate-buckets/blind_putback.{json,out,err}` completed
96/96 paired jobs: seed 85008 x8, three blind salts per hand, d3 b10 and d5
b20, control prune/keep buckets/fetch-first ON, bucket restriction OFF. `B0`
used generic Brainstorm put-back and Dig take ordering; `B1` used the bucket
order. An unwon game counts as turn 9 in these averages.

| depth | B0 avg | B1 avg | B1 faster / slower | B1 units / B0 |
|---|---:|---:|---:|---:|
| d3 | 7.292 | 6.792 | 7 / 6 | 1.035x |
| d5 | 7.000 | 6.625 | 6 / 5 | 0.940x |

The bucket order improves mean win turn under the blind at both depths and
uses 0.980x units pooled, but d3 alone costs 3.5% more and six d3/five d5
salts are slower. Keep `MTG_DONATE_PUTBACK_BUCKETS` DEFAULT OFF while those
losses and the d3 cost are unresolved; the USER's adoption condition requires
cheaper blind play with no unexplained slower game.

Traced slower pair d5 gi0 salt 0: B0 wins T6, B1 T7. Both reach T4 Brainstorm;
B0 puts back Memory Lapse and Treasure Cruise, B1 puts back Memory Lapse and
Thoughtseize. B1 then casts Preordain and Probe on T4 and delays Illusions to
T6. The bucket's dead-control-before-fuelled-delve ordering made a real
put-back difference, but this one outcome does not establish which choice is
better over hidden future draws. Traced faster pair d5 gi5 salt 1: B0's T1
Brainstorm puts back Ponder and Illusions and it has no win by T8; B1 leads
with Ponder, finds Illusions, uses T2 Brainstorm to return dead Thoughtseizes,
and wins T5. In that pair the bucket rule changes the searched opening plan
before the first put-back resolution. These two mechanisms explain why a
fixed put-back rank can both help and hurt under a budget; no bucket-rule
amendment has been adopted from them.

## Main-2 x bucket ordering check (Codex, 2026-12-10)

`docs/design/analysis-Donate.md` has the complete paired tables and manifests.
With bucket restriction OFF, the keep-bucket order combined with main-2-only
improved 31 of the 42 selected blind pairs versus base across d3/d5, with
zero slower pairs. A fresh 30-salt-per-depth blind sample had 12 d3 and 10 d5
slower pairs. The fresh blind mean improved 7.000 -> 6.400 at d3 and
7.133 -> 5.767 at d5; CPU was 0.988x/1.030x base. This is a quality lead,
not a cost solution under the blind.

Two independent same-run Hinata cost probes disagree on gate admission:
the combined arm is 2.32x Hinata at its worst searched shape on seed 90008,
but 4.39x on seed 91008. The latter fails the 3x rule. On seed 91008 the
four-arm normal factorial attributes the cost reduction to main-2-only and
the quality benefit to bucket ordering: bucket-only avg turns 5.36 -> 5.28
(d3), 5.36 -> 5.20 (d5), but nearly the same CPU; the combined arm averages
5.56 at both depths, 0.20 later than base. The main-2 restriction still has
real slower cases even with the bucket order. Keep both levers DEFAULT OFF;
continue performance work before suite admission.

## Bucket isolation and restriction verdict

The 60-game seed-89008 blind extension in `bucket-only-fresh-blind.*` rejects
the ordering-only bucket as a standalone adoption: versus A, mean turns are
7.000 -> 7.367 at d3 and 7.133 -> 7.567 at d5, with 12 slower and 9 faster
salts at each depth. Units rise 1.671x/1.252x. The normal seed-91008 quality
gain for bucket-only does not generalize to this blind sample.

`main2-bucket-restrict-blind.*` compares the stricter bucket against the
ordering-only combined arm on the same 60 states. The restriction cuts units
to 0.776x/0.805x at d3/d5 and improves d3 blind mean 6.400 -> 5.800, but
d5 has a new no-win-by-T8 salt where the ordering-only arm wins T6 (game 2,
salt 1); d5 mean is 5.767 -> 5.800. Its seed-91008 normal cost probe gives
5.60 average turns at both depths versus A's 5.36, and 3.45x Hinata at the
worst searched shape. The 3x gate and quality bar both fail. Keep buckets
OFF; the restriction remains inactive while they are OFF.

## Breakpoint cache cap probe

`docs/design/analysis-Donate.md` records the seed-92008 default versus
32,768-entry breakpoint continuation cache probe. Donate kept the same
digests and search units and used about 13-15% less CPU in the paired sample,
but Hinata also benefited and the worst Donate/Hinata ratios remained 3.63x
at d3 and 3.03x at d5. The larger cap increased peak cache occupancy on a
costly hand from 35 to 62 MB. Keep the 8,192-entry default and the suite gate
closed.

## Combined cache/axis and main-2 depth probes

The seed-92008 combined `MTG_NESTED_EXH_AXIS=1` plus 32,768-entry cache
sample worsened Donate d5 win turn (5.60 -> 5.70) and search units, while
greatly reducing Hinata's units. Its same-run largest-cost ratio was 5.30x.
The `MTG_M2_CAP1` Donate-only sample kept the d5 digest and units identical
and saved just 0.15% d3 units. Its 2.99x CPU observation is too close to the
gate and unsupported by a work reduction. Keep all three default settings
unchanged; no suite entry follows.

## Solve-memo capacity lead

Donate's searched-main-2 memo clears on costly hands, but an alternating
single-hand check refuted the apparent large CPU win from separate runs. The
pooled 250-game 16k/64k A/B saved only 1.2%/1.8% Donate CPU at d3/d5 and
left the 64k arm 3.61x Hinata at the largest searched shape. The
`MTG_DONATE_SOLVE_MEMO_64K` arm is DEFAULT OFF; the 3x gate stays closed.

## Strict buckets without main-2-only

The isolated `BR` arm keeps the main-2-only restriction OFF and turns on
keep buckets plus their strict Ponder/Preordain/cleanup restriction. In the
seed-91008 normal same-run probe it improves average win turn at d3/d5
(5.36 -> 5.24 / 5.28) and uses 0.65x/0.68x units, but its largest CPU
cell is 4.85x the pinned Hinata cell. On the 60-state fresh blind sample it
improves mean and wins but has seven slower states at each depth and uses
1.46x/1.22x baseline units. A T5 -> no-win-by-T8 loss persists at 10x
budget; fetch-first OFF alone does not repair it. Keep strict buckets
DEFAULT OFF; see the full table and trace in `docs/design/analysis-Donate.md`.
These blind outcomes preceded the single-disposition chooser fix below and
cannot establish the corrected strict-bucket quality.

## PGO gate and greedy-walk charge

The six-thread PGO+LTO build trained on a 1% sample of all 360 suite jobs
(1,756 games). In its direct same-run cost probe, Donate's largest cell used
15,185 CPU ms/game and pinned Hinata's largest used 4,861: **3.12x**, still
over the 3x admission rule. A paired `MTG_SOLVE_CHARGE=1`, W=16 test made
Donate 10-12% more CPU expensive and 8-9% higher in search units, with
identical play digests. Keep charge OFF and the suite gate closed. Full
measurements are in `docs/design/analysis-Donate.md`.

The standard PGO+LTO build (360 jobs / 9,526 training games) subsequently
measured 9,036 CPU ms/game for Donate's largest cell and 2,494 for Hinata's:
**3.62x**. Digests and search units matched the 1% training probe. This
supersedes its exploratory 3.12x ratio; the suite gate remains closed.

## T1 Island before Ponder diagnostic

The isolated `MTG_DONATE_T1_ISLAND_PONDER` lever rescues the traced g3 blind
loss at both depths. The first blind run was invalid for strict-bucket quality:
the real-reveal chooser ignored the provider's single Ponder disposition and
could pin a shuffle the provider had removed. The chooser now respects that
restriction (`959fcdc35`). A corrected 120-game paired blind run gives the
T1 arm 27/30 wins against strict buckets' 20/30 at each depth, with ten
faster and zero slower hidden states; the g0/g1 salt-0 losses become T5 wins.
The standard PGO+LTO seed-91008 same-run check (360-job / 9,526-game pooled
training) found T1/Hinata ratios of 7.56x at d3 and 6.10x at d5. T1 reduces
strict-bucket search units at both depths but raises d5 PGO CPU. Its earlier
Release ratio was 5.54x. The T1 diagnostic (`414f0de95`) and buckets stay
DEFAULT OFF; the 3x suite gate remains closed. Full details are in
`docs/design/analysis-Donate.md`.

The joint main-2-only plus corrected T1/bucket PGO arm saves 35.5%/32.6%
search units at d3/d5, but worsens average win turn by 0.36/0.32 and is still
4.10x/3.72x Hinata in the seed-91008 same-run cells. Main-2-only remains
DEFAULT OFF; the opening correction does not recover its play regression.

A narrower second-main gate that opened main 2 whenever our Persecutor
survived combat was also rejected. In a pooled seed-91008 Release check it
saved 17.3%/18.9% units but worsened average win turn by 0.40/0.32 at d3/d5;
its largest same-run ratio was 5.22x Hinata. Its diagnostic source was
removed. The second main can replan after a main-1 cantrip reveals cards even
on a turn with no Persecutor; presence alone is not a safe gate.

## Next cost task

Retain the searched second-main replan after main-1 card selection. Both
main-2-only and the Persecutor-presence gate lose about a third of a turn in
normal play; the latter shows that Persecutor combat is not the only reason
the second main helps. The remaining cost work should reduce the width or
per-candidate work of nested post-combat lists while retaining that replan.
The measured T1/bucket policy improves blind quality, but its standard PGO
cost still fails the 3x gate; keep it default off until a cost-safe
integration is demonstrated.

## 2026-12-11 Brainstorm put-back cost screen

A blind-resolution mismatch for provider single put-back rules was fixed in
`6051e3995`: the real-reveal chooser now honors the provider's single choice.
The Donate single-pair diagnostic was tested with both bucket and generic
ranking, then removed after held-out slower games. The generic rank reduced
normal seed-91008 units to 29%/32% and passed a Release same-run cost check
at 2.54x/2.30x Hinata. Its seed-89008 blind sample improved 27/30 to 29/30
wins with no slower salts, but a second seed's two ordinary slower hands
replayed as six slower salts across d3/d5, including a T5 baseline win that
the single choice missed through T8. Keeping the full fan on turn 1 did not
repair this; later narrowed search changed the opening plan. The standard
PGO cost gate and suite admission remain pending a quality-safe reduction.
See `docs/design/analysis-Donate.md` for the manifests, numbers and traces.

A follow-up provider plan-grouping diagnostic also failed the known slower
hands. A corrected two-group Brainstorm menu and a three-group refinement
passed solver/resolution width verification (zero mismatches over 26,999 and
21,531 checks), but game 4/salt 2 still took T8 rather than the full fan's
T5. Both flags and provider hooks were removed; the default is unchanged.

A nine-choice ordered role-pair refinement also failed game 4/salt 2: T8
versus the full fan's T5, despite retaining the relevant Treasure Cruise /
Donate pair. Exact-width verification found zero mismatches over 85,572
resolutions. Its source was removed. The next performance attempt should
preserve the full Brainstorm decision surface and reduce repeated work.

A draw-aware second-main diagnostic (open after combat damage or an extra
draw) was also rejected. Once wired through deck setup, it lost five of ten
paired games at both depths and raised search units by 5.4%/12.0%. The
initial identical A/B run was invalid because setup still enabled full main
2; the corrected run is `m2-after-draw-screen-v2.*`. Its source was removed.

The existing `MTG_M2_KEY_COARSE=2` memo option was also checked. On a
20-game Donate sample it preserved every digest and unit count, but gained
only 13 second-main memo hits out of 723,894 exact-key misses. The verifier
reported the same 84 mismatches in exact and coarse modes on the targeted
blind game; they are not caused by this option. The default stays exact.

CMC Burn's ten references were replayed on the shared branch: 0/10 search
shortfalls, three faster search wins. The three new files are already pushed
in `71d5a305c`.

A tied Probe/Brainstorm slot was tried inside the full Donate cast order.
It recovered the traced hand-5 T5 win, but the current same-binary 20-game
held-out set averaged 5.30 turns in all three arms (generic, strict order,
tied cantrips) at both d3/d5. The tie used slightly more units than the
strict order and abandoned the requested total order. Its source was removed;
the full order remains DEFAULT OFF. Details: `analysis-Donate.md`.

The viewer decision audit now reports 5h PASS on the seed-20000 four-game
protocol sweep: all ten expected decision types surfaced and the oracle-text
cross-check is clean. Innocent Blood's apparent missing sacrifice prompt was
a false alarm when fewer than two own creatures were present; the auditor now
checks that state. Focused unit tests prove its two-creature chooser and
Puca's Mischief's optional exchange plus both target picks. Puca's protocol
prompt was also reached in targeted game 3. This verification can be reused
when the search-cost gate permits the remaining pipeline.

Four state-conditioned Brainstorm single-pair rules were screened. Keeping
the full fan whenever any combo or delve card was held preserved the two
known blind T5 wins but saved only 1.3% depth-5 units in the ordinary sample.
Keeping it only for both categories or only for delve lost game 4/salt 2
through T8; keeping it for any combo card preserved that line but worsened
the ordinary ten-game mean from 5.40 to 5.50 at both depths. All diagnostic
source was removed; none justifies PGO gate testing or adoption. Current
Donate coverage recheck is clean (zero missing/partial cards). Details are
in `analysis-Donate.md`.

A main-1 card-selection / main-2 other-spells diagnostic looked promising on
ordinary seed-81010 hands: 5.30 -> 5.25 average turns at d3/d5 and
25.6%/19.6% fewer units. Its first paired blind loss was decisive: seed-91008
game 0/salt 2 went from control T5 to no win by T8. Allowing Dig and Cruise
in main 1 rescued only T6. The T2 Brainstorm put-back order changed before
the T3 line; the restriction changed lookahead valuation even though the
relevant T3 selection spells remained legal in main 1. The broad blind
batch was stopped, source removed, and no PGO cost gate was run. Full menus
in both mains remain the default. Details: `analysis-Donate.md`.

A no-mana second-main fast path also failed the cost test. It preserved exact
20-hand play digests at d3/d5, but saved less than 1% of units while raising
CPU 18.6%/23.1%. The default-off diagnostic was removed; details are in
`analysis-Donate.md`.

A 20-hand paired breakpoint-cache capacity repeat tested 32,768 and 65,536
against the 8,192 default. All digests and units matched. The 32,768 cap
saved 1.4% CPU at d3 and 15.4% at d5; 65,536 raised CPU 6.7% and 24.3%.
The standard PGO 3.62x gap is at d5, so 32,768 is a plausible gate lead;
the default stays 8,192 pending a same-run PGO check. Details and scratch
paths are in `analysis-Donate.md`.
