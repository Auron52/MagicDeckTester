# Line payer CPU cost: attribution, exact cuts, measurement (2026-12-24)

Branch `wip/line-payer-perf-20261224` (from `a995b08f1`, line payer default ON). Only `src/ai/LinePayProbe.cpp`
changes. Default play is byte-identical to `a995b08f1` (`mtg.c10`): proof below.

Commits:
- `29878462e` warm scratch boards (thread-local lease, no per-node GameState allocation), text (labels, `how`
  strings, cast names) built only under `MTG_LINE_PAYER_PROBE` / the log, per-thread stats (no shared atomics in the
  hot path), pooled `LiveState`, RestBound's carried boards from a warm pool, Dfs passes native boards by reference.
- `6b29c3a19` exact `ClassOf` (scans only the class representatives, the same first match), `Transfer` looks card
  numbers up in contiguous arrays instead of striding 368-byte Permanents.
- `99f9663a2` `GenEnum::Next` reuses its per-node lists and uses the contiguous lookup.

## 1. Where the cost is (task 1)

Baseline (step 1c `fin.on` vs `fin.off`, same binary, ab5 15 decks x 400): CPU +9.2%, units +0.14%.

**Elves (+64.6%)** is a handful of games: 5 games carry 42 s of the 49 s per-400 delta. gi186 (seed 8500187):
payer calls (`workctr kPay`) 3.55M on vs 0.43M off; 51,703 drops, 0 realised, 35,704 exhausted. Profile of gi186
(perf, 1 thread, after the cuts): HookA ~57% of the game, of which the payer itself (`lp::Pay` ->
`TapForCostShared*`) is ~43% and the backtracker's own bookkeeping ~57% (GenEnum::Next copies + visited sets,
Transfer, GenEnum construction / pre-tap expansion, CKey/ClassOf).

**Alchemist (+22.5%) and Sea Creatures (+18.0%)**: walk pass 2 (`SubsetPayableWithFilters` -> recorded walk +
HookA, +4-5 s per 40 games), recording in `ApplyPlanDirectBody` (+2.5 s per 40 alch games: SnapCopy per cast),
and HookA. Walk drops are almost all root-infeasible (alch 2.29M of 2.52M; hinata 1.71M of 1.72M); sea's walks
are mostly exhausted searches (473K).

**Small decks (burn, callgrind 20 games):** +2.5% Ir; the delta is SnapCopy (~43%), the demand walk (~20%,
counted payer calls), CastPre/CastPost, stats, FrameScope/LiveScope.

### Why the biggest costs cannot be cut byte-identically
Every payer call increments `workctr::kPay`, which feeds `t_priced` and the priced decision ceiling, and touches
the mana cache / refine memo whose residency changes later counted work. So skipping, memoising or reordering any
payer call re-prices the search and moves budgeted play. Only the bookkeeping around the payer (copies,
allocations, strings, stats, lookups) can go without changing a game. The cuts here are all of that kind.

### Census: the backtracker mostly re-proves the same thing (proposal, NOT implemented)
Instrumented build (temporary, removed), hash of each HookA's inputs (line boards at Key level, bills, spell,
haste, NC fixed prefix) per game:

| deck (games) | HookA calls | repeats of an earlier identical input in the same game | payer calls on repeats | HookA time on repeats |
|---|---|---|---|---|
| elves (400) | 181,590 | 131,673 (72.5%) | 5.00M of 6.03M (83%) | 24.9 of 31.7 s (78%) |
| sea_creatures (40) | 118,021 | 111,513 (94.5%) | 0.90M of 1.07M (84%) | 3.8 of 4.8 s (78%) |
| alchemist (40) | 165,860 | 156,753 (94.5%) | 0.42M of 0.46M (93%) | 3.3 of 3.6 s (90%) |

Also: 9% of elves' RestBound calls (43K of 488K, 37K payer calls) run on a (step, board) already proved dead.

A per-game verdict memo for HookA (negative verdicts only: root-infeasible / exhausted, never capped; key = a
FULL-content hash of the line's boards + bills + the payer context digest + NC fixed prefix + haste) would remove
roughly 80% of HookA's work on these decks: about 25 of elves' 41 s delta per 400 games, ~3.8 of sea's ~7.5 s
per 40, ~3.3 of alch's ~16 s per 40. It is a sound collapse (same verdict) but a RE-PRICING: the skipped payer
calls no longer count `kPay` nor fill the caches, so budgeted play moves and it would land as a play change
(held-out A/B + GT). Replaying the counted work (`workctr::IncReplayed`) cannot make it byte-identical, because a
repeat's nested work differs from the first's (cache hits). The key must be full-content (Key-level hashing above
may over-merge; the census is an upper bound on the hit rate). The dead-board check before RestBound is the same
kind (exact verdict, fewer counted calls).

## 2. Identity (task 2)
- elves gi186 and elves x80, 1 thread, `MTG_TIER1_STATS`: digests, units and EVERY per-game workctr count
  (pay, simkey, plans, odo, enum, replayed, ...) equal to `mtg.c10` for each commit's binary (p1, p2, p3, p4, r3).
- elves x400 (census build with the ClassOf/Transfer change): digest 88f029b91221b6a9 = `fin.on`.
- ab5 (15 x 400) and corpus (13 x 40, seed 7310001), 32 threads: every deck's digest equals `mtg.c10` / `fin.on`;
  units equal for 13 of 15 decks. **maze_s_end and nivmizzetcombo differ from c10 in units only** (ab5: 12,603,389
  vs 12,604,011 and 10,676,442 vs 10,676,465; same digests). That is NOT this change: `mtg.c10` was built at 15:59
  from the pre-rebase tree, while `a995b08f1` is the rebased commit. The UNCHANGED `a995b08f1` LinePayProbe.cpp built
  in this worktree (`mtg.v0`) reproduces r3 exactly: maze x400 and niv x400 (2 threads, `MTG_TIER1_STATS`), all 800
  games equal in units and every workctr count, and niv units 10,676,442 = r3's ab5 figure. (Bisect trail: maze
  game 1 differs from c10 by one `simkey` with r1, r2, r3, p1-p3, a cold-pool variant, a no-LiveState-pool variant,
  and the original source alike.) So against its own source baseline the branch is byte-identical; c10 is not a
  same-source baseline for those two decks after the rebase.

## 3. Measurement (task 3)
ab5 (15 decks x 400, seed 8500001), 32 threads, `MTG_PGO=0`, all arms back to back under the big-run lock in one
window, order base, new, off, new2, base2 (base = `mtg.c10`, new = `mtg.r3` = `99f9663a2`, off = `mtg.c10`
`MTG_LINE_PAYER=0`). CPU = the batch's per-job cpu (s); base and new are the mean of their two arms.

```
deck                            off     base      new base/off  new/off new/base    cut
accomplished_alchemist        734.1    909.2    886.9   +23.8%   +20.8%    -2.5%    13%
bruna                         440.2    507.1    482.0   +15.2%    +9.5%    -4.9%    38%
burn                           37.5     39.2     38.7    +4.5%    +3.3%    -1.2%    28%
elves                          64.4    111.6    101.7   +73.4%   +58.0%    -8.9%    21%
five_colour                   879.0    996.6    964.3   +13.4%    +9.7%    -3.2%    27%
hinata                       3604.1   3730.6   3672.9    +3.5%    +1.9%    -1.5%    46%
jumbo_cactuar                 178.2    207.4    198.6   +16.4%   +11.4%    -4.3%    30%
maze_s_end                    845.3    924.7    908.6    +9.4%    +7.5%    -1.7%    20%
nivmizzetcombo                855.9    956.4    943.4   +11.7%   +10.2%    -1.4%    13%
sea_creatures                 449.7    521.4    513.1   +15.9%   +14.1%    -1.6%    12%
selesnya_lifegain             118.1    126.5    120.5    +7.1%    +2.1%    -4.7%    71%
shades                        259.8    268.7    263.8    +3.4%    +1.5%    -1.8%    56%
stompy_surprise                88.9     97.5     89.9    +9.8%    +1.2%    -7.8%    88%
unpredictable_cyclone        1480.2   1599.2   1532.1    +8.0%    +3.5%    -4.2%    56%
walls                         426.1    438.9    431.4    +3.0%    +1.2%    -1.7%    59%
ALL                         10461.5  11435.1  11147.9    +9.3%    +6.6%    -2.5%    30%
```
(`cut` = share of the line payer's added CPU removed: (base - new) / (base - off).)

The line payer's added CPU falls from **+9.3% to +6.6%** of the flag-off cost (30% of it removed); elves +73% ->
+58%, alchemist +24% -> +21%, sea +16% -> +14%. Run-to-run noise: the two `new` arms differ by 1.8% in total CPU
(11,249 vs 11,047 s), the two base arms by 2.4%, so per-deck figures under ~3% are not resolved. `off` is
digest-identical to step 1c's `fin.off`.

What stays: the payer calls themselves (counted work, see section 1), SnapCopy recording per cast, the walks' pass 2
and the demand walks. On elves the payer is now ~43% of HookA and the bookkeeping ~57% (GenEnum::Next and its
visited sets, Transfer, GenEnum construction/pre-tap expansion, CKey/ClassOf); further exact cuts there are a few
percent each (hash sets for `seen`/`keys`, a cheaper CKey). The large remaining lever is the HookA verdict memo.

Caveat on the CPU comparison: `base`/`off` are `mtg.c10` (pre-rebase tree), `new` is the rebased tree plus these
commits, so new-vs-base also carries whatever the rebase brought in. The same-source pair (`mtg.v0` vs r3) was only
run on maze and niv (per-game identity, contended lane timings, not usable for CPU).

## 4. Proposals for the parent / USER (not implemented)
1. **HookA verdict memo, per game** (section 1 census): ~80% of HookA's work is a repeat of an identical input. Sound
   (same verdict) but it re-prices the search (fewer counted payer calls, different cache residency), so it lands as
   a play change: held-out A/B on the decks that move + smoke/regression GT. Under the "collapse wasted search" rule
   this is the sound-fold kind (default ON once validated). Key must be full-content (boards + bills + payer context
   digest + NC fixed prefix + haste); memoise negative verdicts only (never capped).
2. **Dead-board check before RestBound** (9% of elves' RestBound calls): same kind, smaller.
3. Further exact cuts (hash sets in GenEnum, cheaper CKey, SnapCopy only for frames that can drop): a few percent of
   the remaining overhead each; not done here.

Scratch (build volume): `/workspaces/MagicDeckTester/build/scratch/line-payer-perf/` (ab3.*, cp.*, pg_*, census
outputs `cen_*`, profile scripts).
