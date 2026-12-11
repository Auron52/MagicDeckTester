# Donate branching profile (2026-12-11)

This is the working diagnosis for the search-cost gate. The measurements below
come from `analysis-Donate.md` section "Task 2" and its saved single-game
traces. They precede some adopted provider pruning, so they identify the shape
of the problem rather than a current whole-deck percentage. A current PGO
cost comparison and a fresh branch census are pending.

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

## Candidate cuts to measure

1. **Use the discard buckets as an ordering signal.** The implementation
   already supplies bucket-ranked Brainstorm put-backs, Ponder dispositions,
   Preordain scry verdicts, and cleanup discard behind flags. The strict
   Ponder/Preordain restriction and Brainstorm single/grouped put-back cuts
   missed known T5 wins under blind-library tests. Retain the full choice set
   while testing order alone, or make a conditional cut only after explaining
   the missing game-4/salt-2 Brainstorm line.
2. **Narrow Donate targets.** The current provider removes lands but still
   offers every other owned nonland and every same-plan hand permanent. The
   deck's productive targets are Illusions of Grandeur and Abyssal Persecutor
   when its lock blocks a win. Count the extra target variants first, then
   test a provider-only restriction with human play and `MTG_UNPRUNED` open.
3. **Control casts and spare mana.** The existing default control prune has
   already removed most irrelevant casts. A further spare-mana rule would
   mainly affect Innocent Blood or Toxic Deluge when Persecutor is present;
   it must preserve a same-turn lock-breaker line. Measure the residual
   candidates before adding another heuristic.
4. **Main-2 placement.** The main-2-only and damage-only arms reduced work
   but changed chosen lines and slowed held-out wins. A safe cut should focus
   on duplicate work within the nested post-combat solves or change only
   choices for which a same-depth, same-cutoff equivalent is already scored.

The gate is Donate worst-depth CPU time at most three times Hinata's on the
standard PGO shape. The seed-86008 direct baseline was 3.62 times at depth 5;
a separate seed-91008 pooled PGO comparison reached 7.56 times at depth 3.
The current breakpoint-cache-cap A/B has not finished yet. Both samples are
above the gate, and the spread makes a single favorable seed insufficient.
