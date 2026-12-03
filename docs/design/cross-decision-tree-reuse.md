# Reusing the searched tree across a game's decisions (2026-10-27)

**Status (2026-10-27): the VALUE cache is BUILT, verified sound and DEFAULT ON** (`MTG_GAME_LINE_CACHE`, `=0`
disables; results in "The game line cache" at the end). It is answer-identical at unlimited budget and removes
0.3-9.9% of units there. Under a budget it moves play like any sound cut; smoke and regression GT were accepted
for it, and the overnight GT is accepted by the 2026-10-27 overnight run (USER-authorised for that day).

## The idea (USER, 2026-10-27)

*"Sometimes I wonder if we should be caching some part of the searched tree for subsequent turns. So, for example,
if we searched 3 full turns deep and didn't find a win next turn we could start with 2 turns already fully
explored (naturally keeping only the part that is relevant given the decisions we made in the previous turn)."*

## Why it can be EXACT here, not approximate

* Goldfish: between two decisions nothing changes except our own committed play and the draw, and the search
  already played those draws (its keys fold the full ordered library). The next decision's root and its subtree
  are states the previous decision already searched.
* Precedent: `MTG_LEAF_CACHE` (a game-persistent ROLLOUT-leaf cache, `src/ai/TranspositionTable.h`) was verified
  on every hit -- 0 stale out of 283,014 (`MTG_LEAF_VERIFY`). It did not pay only because recurring rollout
  leaves are mostly intra-decision (~0.14pp added hit rate); the interior was never tried.
* The interior memo `FSLineCache` is already keyed by (state, remaining depth); it is discarded at the end of
  every FullSearchLine.

## What it would buy -- the exact overlap

The previous decision (turn t, depth d) searched every child at turn t+1 with d-1 turns remaining. The new
decision needs depth d from t+1. So, by key:

1. **The warm-up passes are free.** The old entries ARE the new decision's pass d-1 (LandfallElementals b20:
   warm-ups are 12-14% of units).
2. **Move ordering.** Last decision's best line orders the new passes (`MTG_ID_ORDER_HINT`: 0.928x units on
   Landfall when carried pass to pass).
3. **Proofs carry upward.** A verified in-horizon win at d-1 is the answer at any greater depth; a no-win proof
   bounds the deeper query (`FSLineEntry::nowin_bound` already qualifies a no-win by its cutoff).
4. (The case where the previous decision found a verified WIN is already handled: the committed line is replayed,
   not re-searched.)

**The larger prize is "2 turns already explored" in the STRUCTURAL sense.** In the new depth-d pass every node at
turns t+1..t+d-1 already exists: its plan enumeration and plan applications (the `fs_pre` / `fs_bp_wave` units,
61% + 19% of a LandfallElementals staged decision) are identical; only the VALUES change, because the leaves moved
one turn deeper. Caching EXPANSIONS (child states per node) rather than values leaves only the new deepest ply as
fresh work. That is the "leaf-independent interior child-state cache" `escalation-interior-reuse.md` lists as
un-built. At a ~6x growth ratio per ply the re-derived interior is roughly 15-20% of a pass, so with the warm-ups
the plausible saving is 20-30% of a decision.

## Costs and rules that apply

* Memory: child-state caches hold GameState copies; batch workers run 32-wide under `MTG_RSS_CAP_GB=20` on the
  small box. Needs a per-game cap and an eviction rule that cannot change answers (a miss recomputes).
* Determinism: per GAME only (cleared with the other per-game caches in `TurnSolver::ClearPerGameCaches`), never
  per worker -- see `batch-run-to-run-nondeterminism.md`.
* Truncated work: only entries from COMPLETED (non-truncated) subtrees may be reused as answers; the existing
  truncation watermark (`g_fs_trunc_events`) is the test.
* Budget: a hit frees budget and the start gate spends it on depth. That is a play change, adopted by a held-out
  A/B on the decks that move (NO UNBUDGETED-ONLY CHANGES; COLLAPSE WASTED SEARCH -- judge on work removed).

## First step (do this before building anything)

A read-only instrument: a game-persistent set of the FSLineWin node keys (state hash + remaining depth) each
decision computed, and per decision count (a) nodes whose key the previous decision of the same game already
computed at the same remaining depth, (b) nodes whose STATE it computed at any depth (the expansion-cache
overlap), and (c) the units charged under each. One pooled batch on LandfallElementals and NivMizzetCombo at play
settings. If (b) is near the arithmetic above, build the expansion cache; if only (a), the cheaper value cache.

## Measured overlap (2026-10-27)

**Instrument:** `MTG_TREE_REUSE_PROBE=1` (TurnSolver.cpp, `namespace treereuse`). It is read-only: probe on vs off
gives byte-identical digests and units on all four arms below. It prints one `[tree-reuse] job=<job> turn=<t>`
line per batch job and decision turn. Each FSLineWin node reached inside a decision (the outermost
FullSearchLineHybrid) is looked up in per-game sets of the earlier decisions' keys:

* **exact** -- the same (state, remaining depth) key. Its units are the inclusive per-game-meter delta under the
  TOPMOST exact hit. This is what a game-persistent VALUE cache could answer.
* **re-expanded** -- an interior node whose state an earlier decision already EXPANDED (searched at depth >= 1, at
  any depth). Its units are the node's OWN units (its delta minus its children's): the plan enumeration and
  applies an EXPANSION cache could skip.
* **leaves** -- a leaf node's own units (the rollout or leaf evaluation).

The shares are an UPPER bound. Keys are recorded at node entry, so truncated subtrees are included; a real
cache could reuse only completed ones.

Setup: one pooled batch, seed 600000, 500 games per arm, d5. Shares are of all units in the arm's decisions.

| arm | units | exact (value cache) | re-expanded own (expansion cache) | leaves' own |
|---|---|---|---|---|
| LandfallElementals live b20 (rollout ladder) | 8.72M | 12.1% | 1.2% | 90% |
| NivMizzetCombo live b20 (rollout ladder) | 11.95M | 7.8% | 0.6% | 90% |
| NivMizzetCombo emulnl b20 | 13.07M | 15.4% | 1.0% | 89% |
| LandfallElementals staged b16 (model leaf) | 11.82M | 25.6% | 18.7% | 17% |

By decision turn, staged LandfallElementals (turn 1 has no earlier decision, by construction):

| turn | decisions | units | exact | re-expanded own |
|---|---|---|---|---|
| 1 | 500 | 7.24M | 0 | 0 |
| 2 | 235 | 2.85M | 61% | 40% |
| 3 | 91 | 1.29M | 76% | 63% |
| 4 | 39 | 0.43M | 69% | 60% |

**Reading.**

* On the rollout shapes the work is the leaf rollouts (~90%). Re-expanding the interior is ~1%, so an expansion
  cache buys nothing there. The exact overlap (8-15%) is the warm-up arithmetic predicted above: the previous
  decision's pass k searched this decision's root at depth k-1.
* On the model-leaf shape the interior is the work (83%), and most of it in a turn-2+ decision was already
  computed. The exact overlap is 66% of turn-2+ units, 26% overall. That is the doc's 20-30% estimate, and it
  is concentrated where staged pays its premium. At b16 here staged spends 11.82M vs live b20's 8.72M; a 26%
  cut would bring it to ~8.75M.
* The two kinds overlap (an exact hit's subtree contains re-expanded nodes), so their shares do not add.

**Restricted to what a cache could actually reuse** (probe as committed now). A key is recorded only when its
subtree completed (no `g_fs_trunc_events` inside it), and the exact key also folds the leaf kind (forced
heuristic / value / constant leaf). Same batch, still byte-identical to probe-off:

| arm | exact: upper bound -> reusable | re-expanded own: upper bound -> reusable |
|---|---|---|
| LandfallElementals live b20 | 12.1% -> **11.4%** | 1.2% -> **1.0%** |
| NivMizzetCombo live b20 | 7.8% -> **7.5%** | 0.6% -> **0.6%** |
| NivMizzetCombo emulnl b20 | 15.4% -> **10.5%** | 1.0% -> **0.8%** |
| LandfallElementals staged b16 | 25.6% -> **10.6%** | 18.7% -> **10.8%** |

Most of staged's upper bound was truncated subtrees: 30% of its units run past the budget, so its passes are
often cut. Part of it was passes on a different leaf. On turn-2+ decisions the reusable exact share is
24-33% on LandfallElementals (both shapes) and 11-25% on NivMizzetCombo.

So the realistic prize is **~7.5-11.5% of all units for the value cache, on every shape**, about half the
20-30% estimated above. The expansion cache pays only on the model leaf (~11%), and much of that overlaps the
value cache.

The key is exact across decisions. `BuildSimKeyBase` folds an ordered digest of the whole live library, so a
real-play shuffle between decisions changes the key: hits are lost, nothing is reused wrongly. The "per-call"
comment on `line_cache` in `FullSearchLine` predates that digest.

**Decision by the rule above: build the exact-key VALUE cache first.** It is the cheaper cache and the larger
share on every shape. The expansion cache only adds what the value cache misses on the leaf shape (subtrees
whose depth changed).

Constraints it must keep (from the costs section):

* Reuse only entries from completed subtrees, under the same leaf kind and the same FSLineCache key semantics.
  That means wins on the order-exact key, no-wins on the canonical key with `nowin_bound`, and the same
  rule as the intra-decision `FSLineCache` that a warm-up pass's entry never answers the committing pass on a
  different leaf.
* Per-game lifetime.
* (Done: the probe's completed-subtree, same-leaf numbers above are the expected ceiling.)

## The game line cache (built 2026-10-27, `MTG_GAME_LINE_CACHE`, default ON)

`src/ai/TurnSolver.cpp`, `namespace gamelc` (block comment above it). A per-thread map, cleared per game, holding
the answer of every non-root `FSLineWin` node whose search completed (no truncation, no budget bind, decision
ceiling not hit, line not truncated). Keyed by the node's `FSLineCache` key folded with the effective leaf, the
escalation beam, the coarse second-main mode and the labeller mode. Read with the per-decision cache's rules: a
win answers any query, a no-win only a query no wider than its bound. `MTG_GAME_LINE_CACHE_VERIFY=1` recomputes
every hit, plays the fresh answer and counts disagreements; `MTG_GAME_LINE_CACHE_MB` bounds its bytes per worker (default 24).

**The bug verify found, and the rule it added.** A node searched under cutoff `c` proves only its best win at or
before `c`. A win it returns past `c` (a horizon rollout that ran on) is a line it met, not its best. The first
build stored such wins; NivMizzetCombo seed 600016 (live, unlimited d3, turn 3, depth 1) stored a turn-7 win
found under cutoff 4, and a later node with no incumbent (cutoff 9) reused it and missed a turn-5 win. The cache
now stores a win only when `win_turn <= cutoff`, and otherwise an empty no-win under bound `cutoff`.

**The per-decision memo does not have this hole in practice (measured).** `FSLineStoreWin` (the intra-decision
`FSLineCache`) has the same shape: it stores any win whatever its cutoff, and a win hit ignores the querying
cutoff. `MTG_FSL_PASTCUT_PROBE` (diagnostic, byte-identical; `_VERIFY` re-searches each suspect hit) counts the
past-cutoff win stores and the later hits on them from a WIDER cutoff. Same four arms: 9,775 such stores at b20
and 3,874 at unlimited d3, and **0 wider hits** in both. Within one decision a repeated key only comes back
with the same or a tighter cutoff, so the hole opens only once entries outlive their decision, which is why
the game line cache needs the cutoff rule and the per-decision memo does not.

**Verification** (500 games/arm at b20 d5 seed 600000; 200 games/arm unlimited d3; arms LFE live, LFE staged b16,
Niv live, Niv emulnl):

* Cache off and verify mode: digests and units byte-identical to the pre-cache binary.
* Verify: 31,781 hits checked, **0 material disagreements** (an answer within the querying node's cutoff that
  differs). The remaining ~1,200 differ only past the cutoff, where the caller reads both as no-win.

**Work removed at unlimited budget** (play identical, every digest equal to cache off):

| arm | units off | units on | change | core-ms |
|---|---|---|---|---|
| Niv live | 146.35M | 131.85M | -9.9% | -7% |
| LFE live | 19.24M | 18.27M | -5.0% | -4% |
| LFE staged | 21.68M | 20.70M | -4.5% | -4% |
| Niv emulnl | 109.76M | 109.45M | -0.3% | ~0 |

**At b20 it changes play**, as a sound cut under a budget does: units fall only 0.2% on the rollout shapes and
5.4% on LFE staged, because freed units buy deeper passes. One seed, 500 games: LFE staged 4.370 -> 4.362, LFE
live 4.416 -> 4.418, both Niv arms unchanged.

**Adoption (smoke, 2026-10-27).** Cache off, HEAD matched GT exactly (149/149, 0 games changed). Cache on: 65
of 149 configs moved, 198 searched games changed play, 20 faster, 4 slower. The slower four: two recover at 4x/16x
budget (churn), Hinata gi11 diverges in its draws from T3 (variance), and AccomplishedAlchemist gi103 (seed 1104,
d3, b10) keeps its draws but its old T5 was itself a truncated-search answer: with the cache OFF the same game
plays T6 at b160 and at unlimited d3 (and T5 at unlimited d5/d8, cache on or off). The cache reaches the
full-budget answer sooner. As a sound re-pricing (no held-out A/B needed; that is for lossy changes) it went
default ON with smoke + regression accepted. Memory: entries are full
lines; the run above never filled the cap (`full_refusals=0`), but RSS is unmeasured at suite scale.

## Re-measured on the whole regression tier (2026-11-10, src `de17f5f35`)

One pooled regression-tier manifest (291 jobs, 83,837 games), Release binary, 24 workers, idle box, run three
times serially: cache ON through the harness, cache OFF (`MTG_GAME_LINE_CACHE=0`), cache ON again standalone
(ON2). ON2 reproduces ON's play on 290/291 jobs (the odd one is Extra Turns gi66, below). Logs and the per-deck
table: `logs/gamelc-ab/` (`on2_vs_off.txt`).

| rows | thread-s OFF | thread-s ON2 | units | avg win turn OFF -> ON2 |
|---|---|---|---|---|
| budgeted (160 jobs) | 15,187 | 16,049 (**+5.7%**) | -3.6% | 4.4149 -> 4.4135 (-0.0014) |
| unbudgeted backstop (84) | 1,137 | 1,093 (-3.9%) | -5.7% | 4.3750 -> 4.3750 |
| all 291 | 16,587 | 17,416 (+5.0%) | -3.7% | 4.9883 -> 4.9877 |

Makespan: OFF 727 s, ON2 763 s, ON (harness) 779 s.

**Reading.** At the shipped budgets the cache does not buy wall: it frees units, the start gate spends them on
deeper passes, and the deeper passes do more UNCHARGED work per unit (ms per charged unit +10%). The cost
concentrates on the decks whose units ROSE: Landfall +29% units / +55% thread time, Snow +11% / +32%, Colossus
+17% / +23%, Dragons, Mirrorwing. Decks where it changes nothing in play are the clean overhead-free wins: Kitty v3
-17%, Giants -17%, Merfolk -15%, Vampires -11% thread time. The play gain is small (-0.0014 turns budgeted).

**At unlimited budget** it is still a sound saving (-5.7% units, -3.9% thread time). Two backstop rows change
digest (Landfall d5 s30311 gi3/gi7, Melira d5 s30001 gi1), every game at the SAME win turn: an earlier decision's
equal-turn win line answers the query, a tie-break inside the cache's contract, not a soundness hole.

**It is missing from `cache-unit-neutrality-audit.md`.** Like #14 (FSLineCache) it DRIFTS by design (a hit skips a
whole completed subtree's charges); cap is F (`MTG_GAME_LINE_CACHE_MB`, per worker, stops storing when full).

**Not the cache: Extra Turns gi66 (seed 2068) is pool-nondeterministic.** Isolated (`--batch` of that one game,
6 reps x cache on/off) it always plays `9eb685ab` (= GT); in the pooled tier it played `1eef57ad` in one of two
cache-ON runs. Its play depends on what shared the process: a G-class cache (shared pool) from the audit, not
the per-game game line cache.
