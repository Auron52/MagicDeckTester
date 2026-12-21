# Can prototype A pay partial lines and 1v1? Static design study (2026-12-21)

Read-only study of `src/ai/manasolve/` at `c9708fa0e`. Nothing built or run. Line numbers are in `ResourceSolver.cpp`
unless another file is named. Written by a subagent; saved by the parent session (the subagent's harness refused report
writes).

USER, verbatim: "One problem for me is that a full line payer does not replace smart payment on smaller lines. This is
especially true for the non-clairvoyant player using the viewer and non-clairvoyant 1v1 play which is currently being
started in another branch." / "For the full known line case the question would be whether we can adapt it to be useful
for 1v1 or partial lines. i.e. use our knowledge of full lines are available from our hand or possible cards we can draw
to choose how to handle partial lines. If it can handle that well it has potential." / "the idea is to minimize the work
involved and especially ensure don't have to churn a whole lot to complete the incremental work."

## 0. Short answer
- A's core can serve levels 2 and 3 without a second description of any mechanic. Level 2 is a layer ABOVE the level-1
  solve: the continuation is a set of weighted scenarios (hand + one draw class + board activations); each scenario is a
  level-1 query on the board left after the prefix; pick the prefix payment keeping the most scenario weight payable.
- KEY FINDING: A has nothing today that values what it leaves untapped. Per-unit costs cover only the hard tiers
  (one-shots, attackers, life, energy, haste; l.80-84, l.2719-2829); every untapped land costs 0, so which land a
  single cast leaves untapped is the shortest-path visit order (l.273-307). The certificate's tap sort (l.2988, l.3111)
  orders taps but does not choose them. A never reads the provider's `ManaSourceRank` / `HoldValue`. Statically, A pays
  a single cast with no line WORSE than native (flexibility rank, `MTG_M2_PAYLOAD_RESERVE`). This answers the Dec 22
  doc's "check how it pays a single cast with no line": level 2 must build this objective; nothing exists to reuse.
- Level-3 time axis is half there: `LineQuery::reserve` (LineQuery.h:112-122) is a demand at `kReserveTime` (l.72,
  l.2406), and the certificate leaves a group untapped when it serves only the reserve (l.2964-2966). No caller in
  `src/` fills `reserve`. Missing: float expiry at the turn boundary, one-source now-vs-held exclusivity, summoning
  sickness at the later time.
- Churn: levels 2/3 add none of their own (level 2 is new code above the flow; level 3 is one time-slot rule, the same
  class as R4 energy, which landed contained). Remaining churn is A's existing churn: its second description
  (`EffectOf*`, ~1,080 lines) and its seams. Level 2 consults A's coverage more often, but a hole then costs quality,
  not legality, since the prefix payment is always certified.

## 1. Core vs glue
Core ~3,870 lines: header/time grid/objective 1-85; model structs 86-258; flow engines 259-375 (min-cost max-flow,
Dinic); network build 376-503 (`LaneServes`, `RunFlow`); board sources 504-912 (mechanic text); forward-pass
`EffectOf*` 913-1580 (mechanic text); board model 1581-1719; memo keys 1720-2029 (R4b lived here); colour pick
2030-2079; forward-pass driver `BuildLineCore` 2221-2688; `GroupsFor` 2689-2862; choice search 2863-2967; certificate
2968-3335; memo 3468-3532; solver core routes 3620-3642, 3775-4035, 4132-4221; ideal order 4278-4510. Plus
`LineQuery.h/.cpp` (822) and `Certificate.h/.cpp` (508, the agreement checker).

| Glue | Parts | ~lines | If A were the only payer |
|---|---|---|---|
| Coexistence with native (augment) | `SolveAugmentUncached` 4222-4277, ideal wrapper 4511-4524, prefilter 4525-4884 + 5130-5299, walk extra / fast memo probes 5079-5129 + 5300-5376, scaled refusal memo 5377-5495; `Play.cpp/.h` | 847 + 976 | delete |
| Engine proofs patching model holes | scaled/conditional detection + `PrefixLease` 2080-2220, life repair 3533-3619, scaled `Solve` wrapper 3643-3700, `SolveBills` 3701-3774, life-budget prototype 4885-5078 | 554 | keep until modelled |
| Diagnostics | trace 3336-3467, order search/census 4036-4131, stats 5496-5584 | 317 | keep |

32 `hard_unmodeled`, 16 `soft_unmodeled`, 2 `refusal_unknown` sites.

## 2. Mapping (level-1 call today 3-11 us; full-route ask ~27 us)
(i) Soft demand nodes in one flow: REJECT as objective, keep as a bound. A flow sums demands; continuations are
alternatives. Counter-example: prefix {1}; board Taiga + Mountain; next card Bolt {R} or Giant Growth {G}, p=0.5 each.
Tap Mountain -> Taiga casts either (true 1.0); tap Taiga -> 0.5. The soft flow scores both 0.5. ~1-2x level 1.

(ii) Scenarios (recommended as the SCORER). Scenarios: library cards grouped by cost shape, weighted by count;
continuation lines from `TurnSolver::NcRootPlansForTest` (TurnSolver.h:4990); in NC AI play `ReshuffleAvgChoosePlan`
already holds K reshuffled futures with continuation lines; in the viewer, the hand's castable subsets + board
activations. Candidate prefix payments: each scenario's joint level-1 certificate's prefix part, the (iii) payment, and
native's; merge candidates whose leftovers are identical by source class. Score: apply the prefix certificate on a copy
via the `Certificate.cpp` scripted route (engine stays authority), ask A at level 1 on the leftover board, value with
`PlanBaselineEval`. Code: new ~400-600 line file; `has_continuation` must stop forcing Unmodeled at the level-2 entry
(l.3815-3821). No change to `EffectOf*`, `RunFlow`, `GroupsFor`. Sound: the prefix is always a certified level-1
payment; a false/Unmodeled scenario only mis-scores (report its weight share). Standing mana-payment exemption, not an
in-window greedy. Cost: K joint solves + ~CxK leftover checks (~100-250 solves), ~0.3-5 ms per decision. Fine once per
real executor/viewer breakpoint; too heavy for rollouts.

(iii) Price sources from future demand, then one flow (recommended as the cheap PAYER and candidate generator).
c_g = sum_k w_k * u_{g,k}, u = 1 when source g (folded by class) carries continuation mana in scenario k's certificate
(min-cut membership from `Flow::Run`'s residual is a sharper alternative, one BFS). Goes on `Group::cost` (today only
one-shot/attacker costs, l.2719, l.2730): ~20 core lines + ~150 pricing shared with (ii). Memo key must include the
price digest (R4b lesson). Linear approximation: cannot express "keep Taiga, or both Mountain and Forest"; multi-unit
surplus floats within the phase but its colour is fixed at tap time (exposes R14). ~10-20x level 1 (0.1-0.5 ms), ~1x on
a memo hit. Where the price sits relative to the hard tiers is a USER policy call.

Recommended: (iii) as the level-2 payer everywhere; (ii) as the scorer only at real executor/viewer breakpoints, and
only while the experiment shows it beats (iii); (i) only as a bound.

(iv) Level 3. Already there: per-source `avail`/`until`, the `kReserveTime` slot fed from `reserve`, the leave-untapped
certificate rule. Missing: float expiry and one-source exclusivity (single-unit sources: now/held faces sharing the
`Lane::alt` cap; multi-unit sources such as Sol Ring, Karoos, scaled dorks: a new `ChoiceKind::Hold`, or conservatively
"held only if wholly unused now"; otherwise the flow can split 1 now / 1 held unsoundly); summoning sickness (a creature
source cast in the line has no lanes at the opponent's-turn slot unless hasted); no untap step before the opponent's
turn (rituals/pre-pass floats expire; Treasures and filters stay); alternatives (hold for Counterspell or Bolt) via
(ii)/(iii). ~150-300 core lines, all in the flow formulation. ~1-2x level 1 per scenario, x at most 2^m for m held
multi-unit sources. Agree the interface with the 1v1 branch (`origin/feature/control-mode`, `DuelRunner.cpp`, WP10 in
`duel-audit-round2.md`) before it builds its own hold logic.

## 3. Churn
Agreement checks today: H4 certificate replay through `ScriptedPay`; `CheckCompleteCertificate` (strict + both SAFE
contexts) for conditional bills, scaled lines, life (l.3558, 3597, 3674, 3732, 5071); H2/H3 shadows vs the engine's
final verdict and digest identity in `mana_shadow.py`; the `mana_regress.py` per-fix corpus. Every false payable at b0
came from the certificate builder, never the flow.

Where A's churn came from: model fixes (class d) contained (rework 0/7 for R4-R13; replace-gap 14 rows, 0.3-2.6 h each;
breaks were exposures of R2/R11/R14/R1b). Integration (classes b/c/e) was the churn: 59% of commits, rework 25% Dec
10-12 then 75% Dec 13-19. Class c in A was mostly coexistence (9 of 13 rows) + 4 rows translating certificates. Common
root: two appliers.

If A were THE payer inside one applier. Goes: class b and ~1,820 glue lines; class c at level 1 (executor replays the
certificate; at level 2 the prefix is replayed and the continuation is a new decision with new information, not a
re-decision); native's line-keep / line-spare / M2-reserve / Worldfire patches become demands and prices. Stays: class a
(`EffectOf*` is still a second description, e.g. Clue crack policy, Irencrag Feat's cast cap; a disagreement becomes a
script failure at execution, so it needs a fallback payer or a pre-commit check); the 554 proof lines; class e cost
(answering every gate/consider ask measured +128% to +210% CPU; replacement mode -18% to +94%); class d, the work itself.

Holes vs levels 2/3: R1 (breakpoint continuation) IS level 2, becomes scenarios. R1b (tutors) improves (known target
set). R2 (self-funding repeated activations) wider exposure, under-credits only. R11 only when a continuation holds an
untapper. R14 worse at level 2 (surplus floats carry, colour matters); moot at level 3. Ordering cases A-E only
under-credit. Hinata Reality Spasm, Marwyn, BloodSun life cap, EDF Clue crack: more scenarios scored unknown.
Opponent-turn mechanics (Seedborn-type untaps, flash timing, taxes) are new holes. Net: no hole starts producing wrong
payments; holes cost scoring quality only.

## 4. Experiment (~3 days)
- Day 0.5, instrument: default-off `MTG_MANA_L2_STUDY` on a wip branch, digests byte-identical. Hook where the executor
  commits a plan with `has_continuation` (AIEngine.cpp:4884-4900) and the NC redraw loop (GameEngine.cpp:1122-1140).
  Snapshot pre-prefix board S0; copies under `ObserverIsolationScope` + `InShadow` (the `Shadow.cpp` pattern).
  Clairvoyant play supplies breakpoint states cheaply; score non-clairvoyantly (scenarios from library composition, the
  real top card only for scoring); a small `MTG_NC_SEARCH=1` sample at low K/depth.
- Arms: N (engine's payment), A0 (A level 1 today, flexibility-blind control), A3 ((iii) priced flow), A2 ((ii)
  scenario-best), OR (clairvoyant best for the known draw, upper bound).
- Scoring: apply each arm's prefix by script on a copy of S0 (same real draw); enumerate continuations with
  `NcRootPlansForTest`; payability by the ENGINE's verdict, never A's; value by `PlanBaselineEval`; one JSON line per
  breakpoint with ns per arm and Unmodeled share. First filter: share of breakpoints with more than one distinct
  leftover.
- Days 1-1.5, run: one pooled `mtg --batch` over Niv, AA, Gods, Hinata, Jumbo, Elves (~200 games each) + a plain arm
  for the digest check; an `l2` mode in `scripts/mana_shadow.py` or a sibling reusing `run_batch` / `digests`;
  `engine_bin.py` picks the binary.
- Day 2, level-3 fixtures in `test/unit/test_manasolve_resource.cpp` (`Board()`/`Cast()`/`Run()` helpers, minimal
  next-turn reserve slot): two Islands + Mountain + Forest, cast {1}{G} holding {U}{U} -> tap Mountain + Forest; same
  with Sol Ring -> refuse the 1-now/1-held split; a dork cast in the line not counted on the opponent's turn;
  Counterspell or Bolt at p=0.5 each; the (i) counter-example as a regression test. Run via `box_lane.sh --slots 2`.
- Days 2.5-3, report: per deck W/T/L for A3 and A2 vs N, regret vs OR, ns per call, Unmodeled share. Proposed bar:
  never worse than N on any deck, better where leftovers differ, under ~1 ms per executor decision.

## 5. Not determinable statically
How often the payment choice at a breakpoint matters at all; whether `ApplyPlan` on a copy can stop at the breakpoint
with a scripted prefix (TurnSolver.h:1054 mentions a "default continuation that casts nothing", unverified); whether
floating mana survives the executor's re-entry after an NC draw (no pool clear found in `GameEngine.cpp`; `TakeTurn` not
traced); real K and C, so the actual ms per decision; A's coverage of continuation cards per deck; how close native's
rank / `HoldValue` / M2 reserve already come to the clairvoyant bound (if close, A's level-2 benefit is small); the 1v1
branch's response-window API; where the flexibility price belongs in the objective (USER policy).

## Questions for the USER (from the study)
1. Where should the flexibility price sit in A's objective? Proposed: below one-shots, attackers, life, energy; above haste.
2. Agree the level-3 interface with the 1v1 branch now, before it grows its own hold logic?
