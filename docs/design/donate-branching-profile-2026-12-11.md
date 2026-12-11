# Donate branching profile (2026-12-11)

This is the working diagnosis for the search-cost gate. The first set of
measurements comes from `analysis-Donate.md` section "Task 2" and its saved
single-game traces. They precede some adopted provider pruning. The current
profile below uses the standard PGO binary and today's default provider on
the most expensive game in the seed-86008 cost batch. It is a tail-case
profile, not a whole-deck percentage.

## Measured shape

| Site or axis | Observation | Consequence |
|---|---:|---|
| Nested lookahead candidates in three expensive games | 2.22 million | Main cost pool under the expensive root candidates. |
| Post-combat lists at rollout nest 1, depth 1 | About 90% of those candidates | A main-2 solve repeats under each main-1 rollout candidate; about 35,946 main-2 lists versus 682 main-1 lists at T+1. |
| Brainstorm put-back variants | 36% of those nested candidates | The biggest named choice axis. A single list reached 13,796 candidates. |
| Ponder / look-top fans | 5% of those nested candidates | Smaller direct share; their earlier choices still affect later Brainstorm and shuffle lines. |
| Cross-list duplicate post-apply states | 1.40 million / 3.29 million (42.6%) in four traced games | Potential exact reuse, provided the depth and cutoff context match. The existing fold did not save net time, so this is a bound, not a ready optimization. |

The old `build/scratch/claude-donate/g12/bfdump.txt` captured a 664-plan T5
pre-combat list and a 573-plan post-combat list with two Brainstorms and
Thoughtseize in hand. Thoughtseize was subsequently pruned by default; those
particular widths should not be quoted as current widths. The current default
control policy suppresses Thoughtseize and Memory Lapse, and offers Innocent
Blood and Toxic Deluge only while we control Abyssal Persecutor.

## Current expensive game

`MTG_BF_CENSUS=1 MTG_LA_HIST=1 MTG_ROLLOUT_STATS=1` on seed 86008,
game index 0, d5 b20 (PGO, one thread) recorded 111,805 candidate lists and
1,301,396 candidates. The game won on turn 5. The uninstrumented pooled
cost run priced it at 2,982,624 search units and 115,054 elapsed ms, the
largest unit count among its 25 d5 Donate games. Do not compare that elapsed
time to the instrumented wall clock.

| Current branch measure | Count | Share of candidate mass |
|---|---:|---:|
| Nested post-combat depth-1 lists | 938,779 candidates in 96,167 lists | 72.1% |
| Nested pre-combat depth-1 lists | 318,951 candidates in 8,967 lists | 24.5% |
| Lists with width 33 or more | 713,166 candidates in 8,047 lists | 54.8% |
| Largest candidate list | 2,824 candidates | -- |
| Exact repeated plans | 2,656 / 1,301,396 | 0.2% |

The existing branching census also counts each cast action appearance in a
candidate; one candidate may name more than one card, so these rows overlap.
Ponder appeared 523,271 times, Brainstorm 424,145, Dig Through Time 225,909,
Gitaxian Probe 146,287, Preordain 94,349, and Toxic Deluge 85,733. Donate
appeared 8,300 times (0.64% of candidate count), Innocent Blood 8,248, and
Puca's Mischief 4,307. This points first at cantrip/delve sequences in
nested post-combat lists. A Donate-target cut can simplify its own menu, but
its direct exposure in this tail game is small. Toxic Deluge is the largest
remaining control action; 63,724 candidates name a positive X for it.

`MTG_BF_DUMP=1000` on the same game shows why one T5 list reaches 2,824
plans: we control Persecutor and hold Brainstorm, Ponder, two Toxic Deluges,
and a fetchland. Brainstorm occurs in 2,696 plans, Ponder in 1,850, and the
Deluge axis offers X=0 through X=6 because the generic death-set fold opens
the full fan when a second Deluge is in hand. A second T5 post-combat list
has 1,729 plans formed from Brainstorm, Ponder, Preordain, and Gitaxian
Probe. These are combinations of distinct actions and cantrip choices, not
duplicate physical-card permutations. The full dump is saved in
`build/scratch/codex-donate/branch-widest.err`.

## Measured cuts and remaining avenues

1. **Use the discard buckets for cantrip pruning.** The discard-ranked
   Brainstorm single pair still missed a known blind T5 win; its full ranked
   fan increased work, so neither arm was adopted. A controlled Brainstorm
   hand-off showed the missed line keeps the ready land and puts a currently
   uncastable Treasure Cruise on top for the next draw. The apparent
   difference in drawn-card order in the old traces was only the logger's
   presentation order: both arms revealed the same three physical cards.
   A default-off next-draw amendment restores that T5 blind win. Its ten-hand
   ordinary screen saves about 60% of search units at both depths, but still
   delays two T5 wins and advances one T6 win. One delayed game recovers
   the exact T5 line at a larger budget; the other depends on a hidden
   library order and is faster under two blind salts. A disjoint 20-hand
   sample has one slower T6→T7 game at both depths: Brainstorm repeatedly
   stacks Thoughtseize and Memory Lapse with no fetch to shuffle them.
   The full fan stages Puca's Mischief and Treasure Cruise for useful next
   draws and wins T6. A default-off no-fetch exception to the one-pair
   cap restores all 20 held-out win turns at both depths, but saves only
   21–22% of search units; the d3 cost gate still looks difficult.
   A second default-off ranking probe keeps the one-pair cap, stages
   Puca's Mischief and delve spells as future draws, and lets an affordable
   Brainstorm precede a nonfetch land. It matches every win turn in a
   disjoint 20-hand d3/d5 screen while saving 68.9%/63.6% of search
   units; the original ten-hand and blind checks are running. The rule
   remains unadopted. Ponder keep/shuffle saved
   work but delayed an ordinary T5 win to T6 in a paired run. The correct
   replay showed that the bottoming trial first chose a different mulligan
   bottom. With heuristic bottoming, both arms bottomed Thoughtseize and won
   T6. Forcing the original Innocent Blood bottom reproduced the control T5
   versus Ponder T6 gap on the same library: Ponder drew a second land before
   Brainstorm despite already holding the next land drop. This visible
   ordering error was repaired by a next-draw rule: Brainstorm first, then
   the nonfetch Drowned Catacomb before Flooded Strand. The corrected
   two-choice keep/shuffle trial matches all ten individual win turns at
   both depths and three blind salts of the pinned opening, while cutting
   search units by 19.6%/26.3%. On a disjoint 20-hand seed it has one
   faster game and no slower games at both depths, cutting units by
   37.1%/32.5%. The full-suite-trained PGO cost batch puts N at 4.54×
   Hinata for d3 and 2.67× for d5, against the 3× gate; the d3 gate still
   fails. One of 25 ordinary d3 games slows T5→T6, but recovers T5 at a
   larger same-depth budget and wins earlier than control on all three
   known-respecting blind salts. All 25 d5 turns match. The Ponder rule
   remains default off pending user review and a full cost solution.
   Preordain's two-choice keep/skip menu
   was tried with three default orders. The rejected Q5 arm kept
   a crucial looked card first, or skipped both first while a combo role was
   missing. It saved 14.4% of d3 and 12.0% of d5 search units on ten hands,
   but delayed a separate ordinary T5 win to T6. All detailed comparisons
   and pinned traces are in `analysis-Donate.md`. No cantrip cut is adopted.
   A separate Dig Through Time first-two-pairs cut matched ten ordinary
   play digests and saved 23–26% of search units, but missed a held-out blind
   T8 win. The T4 decision shuffled away a Dig that Brainstorm had placed on
   top and the player still knew was there. A default-off known-top fetch
   trial left the full Dig fan's play digests unchanged at d3/d5 and raised
   units by 1.9%/2.5%; the combined cap-and-fetch replay has not yet been
   run. The pair cap was rejected without a PGO gate run.
2. **Donate targets and Deluge X have been screened.** Restricting Donate
   targets to Illusions/Persecutor raised d5 CPU by 10.7% on the ten-game
   paired Release sample. Restricting Deluge X to zero or lethal raised it
   by 1.9%, and both together by 19.8%; all averaged the control's 5.6
   turns. The full results are in `analysis-Donate.md`. Both diagnostics
   were removed, leaving the current target/X menus.
3. **Control casts and spare mana.** The existing default control prune has
   already removed most irrelevant casts. A further spare-mana rule would
   mainly affect Innocent Blood or Toxic Deluge when Persecutor is present;
   it must preserve a same-turn lock-breaker line. The Deluge-X screen shows
   that shrinking this visible branch alone did not lower total search work.
4. **Main-2 placement.** The main-2-only and damage-only arms reduced work
   but changed chosen lines and slowed held-out wins. A safe cut should focus
   on duplicate work within the nested post-combat solves or change only
   choices for which a same-depth, same-cutoff equivalent is already scored.

The gate is Donate worst-depth CPU time at most three times Hinata's on the
standard PGO shape. The new seed-86008 pooled PGO comparison reached 5.65x
at d3 and 3.47x at d5 on default settings. The best combined cache arm was
5.07x / 3.41x and also failed. A separate seed-91008 pooled PGO comparison
reached 7.56x at d3 under a different strict-bucket arm. All measured arms
are above the gate; the spread makes a single favorable seed insufficient.
