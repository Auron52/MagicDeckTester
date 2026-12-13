# Buyback perf part 3 -- handoff (2026-12-13, Claude perf agent)

Worktree `.claude/worktrees/buyback`, branch `buyback-analysis` (LOCAL commits only; the parent session lands; do NOT push,
do NOT join the push queue). Ledger: `docs/design/analysis-Buyback.md`, section "PERF, part 3".

## Done (commits)
* `b1df9e3fe` -- the USER prunes of 2026-12-13, all DEFAULT ON, human play / MTG_UNPRUNED keep everything:
  MTG_BUYBACK_NO_CAPSIZE, MTG_BUYBACK_NO_SPELL_BURST, MTG_BUYBACK_LAST_SPROUT_BUYBACK (new hook
  DecisionProvider::DropsPlainBuybackCast), MTG_BUYBACK_ANVIL_INSTANT_ONLY, MTG_BUYBACK_HEATH_FIRST,
  MTG_BUYBACK_LAND_TYPES (LandPlayOffered), MTG_BUYBACK_HOLD_NEEDS_DRAW (PlanListAdmit); every Buyback provider name
  literal interned once (BB_NAME, byte-identical: 10/10 digests+units vs 49fda11c2 with the prunes off, CPU -17%);
  MTG_BB_AXIS_CENSUS print-only probe; fixtures (all buyback_* scenarios pass).
* Later commit(s): ledger text (census, proposals, gate numbers).

## Measurements
* perf3/id: identity proof above; ab8 g30 6 -> 8 (LAST_SPROUT_BUYBACK alone; T1 root valuation change; b100 7, b200 7);
  ab9 g28 7 in every arm.
* perf3/cen (30 games d5, traced): up 6.933 avg / 20.1 s / 189.6K units vs pre 7.467 / 25.5 s / 268.6K.
* perf3/g1: THE GATE (960 jobs, 120 fresh seeds 14000+g, d5+d3, arms up/pre/c4/c4h, Hinata b30 same seeds).
  Read: `python3 /workspaces/MagicDeckTester2/build/scratch/buyback/ana.py perf3/g1/out.txt x pre`.
  RESULT: up d5 3.18x / d3 2.86x Hinata (pre 3.90x / 3.31x); net -37 at each depth (33 better / 9 worse); CPU -18% d5.
  Isolation d5: card prunes -8% CPU net -31; + hold rule -10% more; + A/B -1% more.
* perf3/rec: b100/b200 replays of the 9 slower d5 games (DONE marker perf3/rec/DONE); result in the ledger if read.

## USER rulings (verbatim)
* "I don't see a justification to stop working on Buyback? Even on the other seeds you still have it above 3x."
* "Have we pruned everything at this point? Maybe we are allowing to much unnecessary branching? For example we could
  drop Capsize and Spell Burst from the cast list. I think we could also drop casting our last sprout swarm for a token
  without buyback."
* "No, it should not be cast unless it can imprint an instant. Then you don't need that silly bouncing or useless anvils."
* "Yes, I wouldn't imprint the last Sprout Swarm. The only case I could see that being a consideration is if we knew we
  would draw another off the top. (because we have been using cantrips, not because of clairvoyance)"
* "Are the fetches pruned to always choose one option?"
* "I would probably heath before delta while we have breeding pools, since extra Islands are typically more useful to
  fetch. Is play no land actually ever better than playing without the shuffle? I don't think it would be. The only
  effect that is relevant in most situations is whether we play a fetch or a regular land. Unfortunately, this case is
  not super simple because of breakpoints. We may benefit from holding the land if it is a different type (fetch or
  regular or bounce being the primary differences, the colours are relevant as well, but the best decision there could
  be considered in the heuristic, so really only the 3 types are important to differentiate)"
* "The imprint nothing option should never be used by search. We should either not cast it or imprint something." /
  "Birds is a better T1 play, just like Sprawl is a better play later, since it can potentially be cast without losing
  mana." / discard heuristic = KEEP BUCKETS.
* Standing: trial-only shortcuts do not count; never change mulligans/keep policy/discard buckets for the gate; do not
  change play depth/budget; lossy prunes only in BuybackProvider with held-out A/B and recovery; USER-directed prunes
  default ON; sound folds default ON with b0 byte-identity proof; delete an agent lever that measures worse.

## Remaining, in order
1. perf3/rec is in the ledger: 6 of 9 slower games recover; g29, g70, g59 (seeds 14029/14070/14059, gi = g, d5 b20)
   do not. Name each one's prune (one flag on at a time, as for ab8 g30 in perf3/g30) and the first divergent turn
   (--log-dir game logs), and bring them to the USER.
2. If d5 is still > 3x: profile the `up` arm (`./build.sh profile`, perf to /tmp) to see what replaced KeepKeys/
   InternedName at the top; consider a per-state KeepKeys memo only if still hot.
3. USER proposals in the ledger (convoke free bodies first = 18% of rollout units; third reducer; Exploration with no
   land; Karoo return rule) -- implement only on a USER ruling.
4. Full scenario suite (SCEN_JOBS=6 bash test/scenarios.sh) and smoke THREADS=6 for the engine hook
   (DropsPlainBuybackCast, default false) before the parent lands.
