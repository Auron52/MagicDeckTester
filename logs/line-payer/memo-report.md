# Line payer: per-game memo of the backtracker's negative verdicts (2026-12-24)

Branch `wip/line-payer-perf-20261224` (worktree `.claude/worktrees/line-payer-perf`), on top of the three byte-identical
perf commits (`29878462e`, `6b29c3a19`, `99f9663a2`; report `logs/line-payer/perf-report.md`). Flag
`MTG_LINE_PAYER_MEMO` (DEFAULT ON; `=0` is byte-identical to the branch's previous head). Code: `src/ai/LinePayProbe.cpp`
("THE HOOK-A VERDICT MEMO"), declarations in `LinePayProbe.h`, the per-game clear and the observer swap in
`TurnSolver.cpp`, unit test in `test/unit/test_line_payer.cpp`.

## 1. Design

**What is memoised.** HookA (the line backtracker at a dropped cast) returns realised / root-infeasible / exhausted /
capped / error. Only the backtrack's NEGATIVE verdicts past the root bound are kept: exhausted and capped. Never a
realisation (it pins payments and restarts the apply), never an error. Root-infeasible is not memoised: it costs the
root bound's one summed payment, which is cheaper than a lookup (see section 4, the first version).

**The key = HookA's whole input.**
- Per line record: the mana snapshot before the payment (`pre`) and, for every record but the last, the snapshot after
  it (`post`; the last record's `post` is never read and holds a reused record's stale board); the bill (ManaCost
  `operator==`), the paying spell (Card `operator==`; it feeds `SpellSubtypePayScope`), the sacrifice victim,
  `for_creature`.
- The haste demand flag (MTG_LINE_PAYER_HASTE) and the NC guard's fixed prefix (`Run::fixed`, already computed from the
  records' `after_hidden` and the guard state).
- The caps: `CapsOn()` (the thread's `g_unbudgeted_play`) and the node cap, so a capped verdict is only ever served under
  the same caps. A capped verdict is a deterministic function of the input and the caps (the cap counts the run's own
  payer calls, which do not depend on cache state).
- The payer's thread context: `PayContextDigest()` (every thread-local the refine memo already keys: line hold, holds,
  budgets, heuristic arm, reserved sources...) plus what it does not fold and a payment can read: the line-keep context
  (`g_line_keep_bound`, `g_line_reducer_credit`, `g_line_noncreature_mv`, `g_line_noncreature_left`,
  `g_line_haste_takers`, `g_line_hold_has_acts`, `g_line_unseen_carried`), the bound line sequence (`g_line_seq`: valid,
  cursor, realised order, and every action's kind / name / def / cost / flags / hand index), `t_pay_self_tap_src`,
  `t_bind_drop`, `InRolloutPlayout()`, `t_suppress_lrk > 0`.

**Exactness.** Snapshots are interned per game: a cheap hash buckets them and `GameState::operator==` (defaulted, every
member) decides, so two records match only if their boards are equal field for field. Records cache their interned id
(stamped with the store's generation, reset whenever the snapshot is rewritten or the store is cleared / swapped). The
bills, spells and flags are compared directly. Only the thread context is a 64-bit digest, as in the existing refine
memo (`ManaOracle.cpp` RefinePayment).

**Why the verdict is a function of that input.** The backtracker's payer calls run on copies of the record snapshots
(`TapForCostDirect`), its delta model (`Transfer`) and bound (`RestBound`) read only those snapshots, its own state
(`Run`) starts empty for every call, and the thread context above is everything the payer reads besides the board and
the bill. The caches the payer touches (mana cache, refine memo) are exact by their own contracts. The verify mode is
the empirical check of exactly this claim.

**Scope.** Per thread, cleared at every game start (`TurnSolver::ClearPerGameCaches`) and swapped aside under the
observer isolation (`SwapAll`, as the refine memo). Bounded: past `MTG_LINE_PAYER_MEMO_MB` (default 256) of stored
snapshots in one game the memo empties and refills (never reached in the measurements below: `full=0`).

**Dead-board skip (task 2).** Inside one backtrack, an option whose next board is already in the run's own dead set
(`Run::dead`, keyed (step, Key)) skips `RestBound` and moves on: `Dfs` at that step would return false at its own memo
check (the step is past the NC fixed prefix, where nothing is ever recorded dead). Same verdict for the option; it only
removes the bound's payer calls (and so can only delay a cap). Sub-switch `MTG_LINE_PAYER_MEMO_DEADSKIP` (default on,
read only with the memo on).

**Verify mode.** `MTG_LINE_PAYER_MEMO_VERIFY=1` recomputes every hit (the backtrack runs as if there were no memo) and
counts / prints a verdict that differs (`[linepay-memo] ... verified=N mismatch=M`, `MISMATCH job= gi=` lines).

## 2. Soundness (verify mode)

| run | games | verified hits | mismatches |
|---|---|---|---|
| corpus (13 decks x 40, seed 7310001), first version (memo before the root bound) | 520 | 433,330 | 0 |
| corpus, final version | 520 | 75,916 | 0 |
| held-out A/B block (15 decks x 400, seed 8700001), final version | 6,000 | 860,413 | 0 |
| Elves x400 on the ab5 block (seed 8500001: the heavy hook-A games, gi186 among them), final version | 400 | 43,766 | 0 |

No mismatch in 1.41 M verified hits. The `full` counter (memo restarts at the byte cap) was 0 everywhere.

## 3. Identity of everything else (`MTG_LINE_PAYER_MEMO=0`)

Corpus (13 x 40, seed 7310001, 2 threads): with the memo off, every deck's digest AND work units equal `mtg.r3`
(`99f9663a2`, the branch's previous source head; `cp.new.dig` from the perf work), 13/13, for both builds.

## 4. Held-out A/B (task 3)

15 decks x 400, seed block 8700001 (disjoint from the tiers, the 81-85xxxxx line-payer blocks and the corpus), each deck's
shipped play settings, one pooled `mtg --batch` per arm, 32 threads, `MTG_PGO=0`, one binary, all arms back to back in
one hold of the big-run lock: on, off (`MTG_LINE_PAYER_MEMO=0`), lp0 (`MTG_LINE_PAYER=0`), off2, on2, then the verify arm.

**Play: identical.** Every deck's play digest is the same with the memo on and off (0 games faster, 0 slower, net 0 for
every deck). Work units moved in two decks only, by a hair: hinata 30,409,069 -> 30,409,297, walls 8,202,776 ->
8,203,148 (the counted payer work the memo skips reaches the priced ceiling there, without changing a single game).
Both pairs are deterministic (on == on2, off == off2 digests and units). **Slower games to recover at d8 b0: none.**

**CPU per deck** (batch per-job cpu, s; on and off are the means of their two arms; cut = share of the line payer's
added CPU removed, (off - on) / (off - lp0)):

```
deck                          lp0      off       on   off/lp0    on/lp0    on/off    cut  on~on2
accomplished_alchemist      703.9    792.6    823.3    +12.6%    +17.0%     +3.9%   -35%   -1.2%
bruna                       458.3    494.5    507.6     +7.9%    +10.8%     +2.6%   -36%   +8.0%
burn                         41.1     43.4     45.2     +5.5%     +9.8%     +4.1%   -77%   +5.6%
elves                        48.7     61.0     59.2    +25.2%    +21.6%     -2.9%    15%   +7.9%
five_colour                1085.8   1245.4   1199.0    +14.7%    +10.4%     -3.7%    29%   +4.6%
hinata                     4058.8   4119.8   4189.1     +1.5%     +3.2%     +1.7%  -114%   -1.0%
jumbo_cactuar               131.3    152.9    146.5    +16.5%    +11.6%     -4.2%    30%   +9.2%
maze_s_end                  905.2   1005.3   1017.5    +11.1%    +12.4%     +1.2%   -12%   -2.8%
nivmizzetcombo              806.0    876.3    886.4     +8.7%    +10.0%     +1.2%   -14%   -1.3%
sea_creatures               440.4    508.9    505.4    +15.6%    +14.8%     -0.7%     5%   +0.7%
selesnya_lifegain            85.8     96.6     95.6    +12.6%    +11.5%     -1.0%     9%   +7.5%
shades                      271.4    274.0    275.7     +1.0%     +1.6%     +0.6%   -63%   -2.1%
stompy_surprise              84.8     92.1     90.6     +8.6%     +6.8%     -1.6%    21%   +6.9%
unpredictable_cyclone      1457.0   1493.9   1512.7     +2.5%     +3.8%     +1.3%   -51%   +1.6%
walls                       447.7    453.7    462.6     +1.3%     +3.3%     +1.9%  -146%   -2.2%
ALL                       11026.1  11710.5  11816.4     +6.2%     +7.2%     +0.9%   -15%
```

Run-to-run noise in the same window: off vs off2 differ by 1.1% in total CPU, on vs on2 by 0.4%, and single decks
swing up to 9% between two identical arms (`on~on2`). **The total CPU difference (+0.9%) is inside the noise: the batch
CPU cannot resolve the memo on this block.** The per-deck on/off figures are noise-level too (the decks that moved most
are also the ones with the largest on~on2 spread).

**The direct measurement is the backtracker's own clock and counter** (`[linepay-live]` `us=` and `nodes=`, summed over
contexts; same arms):

```
arm    hookA s   payer calls in hookA
off      439        59.10 M
off2     430        58.91 M
on       322        33.11 M
on2      314        32.94 M
```

The memo removes 27% of the backtracker's time (-117 s of 435 s) and 44% of its payer calls on this block: about 1% of
the 11,700 s total, which is why the batch CPU cannot see it. Per deck: five_colour 104 -> 32 s, sea 48 -> 38 s, niv
44 -> 37 s, jumbo 12 -> 6 s, shades 6 -> 2 s, walls 5 -> 2 s, elves 8 -> 5 s; alchemist (42 s, almost all
root-infeasible walk drops) and maze (90 -> 86 s, few repeats of an equal input) are where the rest of the
backtracker's time is. Memo stats (on): 1.75 M lookups, 0.86 M hits, 0.42 M stores. Max RSS 7.07-7.28 GB on vs
6.86-7.13 GB off.

**The first version** (lookup before the root bound, every negative verdict memoised) cost MORE than it saved: on vs off
+4.4% CPU on the same block (alchemist +16.8%, hook-A time 42 -> 96 s). Alchemist and hinata make millions of walk drops
that the root bound refuses with one summed payment; a lookup (context digest, a hash and an equality test per snapshot,
an interning copy on a miss) costs more than that. Moving the lookup past the root bound and caching each record's
interned id took lookups from 10.7 M to 1.75 M and stores from 2.9 M to 0.42 M.

## 5. The heavy hook-A games (Elves, ab5 block)

The block where the line payer cost Elves +58-73% (perf report): Elves x400, seed 8500001, `mtg.m2`, 8 threads, under
the big-run lock, arms off, on, lp0, on2, off2 back to back.

```
arm    cpu s   hookA s   payer calls in hookA   digest
off     49.3     14.0        6.03 M              88f029b91221b6a9
on      41.5      7.3        1.89 M              88f029b91221b6a9
lp0     30.3       -           -                 22cd81bc5b0db821 (line payer off)
on2     40.9      7.1        1.89 M              88f029b91221b6a9
off2    47.0     13.4        6.03 M              88f029b91221b6a9
```

Memo on vs off: Elves CPU -14.4% (48.1 -> 41.2 s), the line payer's added CPU 17.9 s -> 10.9 s (39% of it removed),
the backtracker's payer calls -69%, its time -47%; same digest and units (886,302) with the memo on and off. Verify mode
on this block: 43,766 hits, 0 mismatches. (The census's upper bound was ~80% of hook-A's work; the exact key and the
root-bound gate leave 69% of the payer calls.)

## 6. Unit test (task 4)

`test/unit/test_line_payer.cpp`, "Line payer memo: ...": the Remote Farm line with the node cap pinned to 1
(`linepay::NodeCapForceForTest`, a test seam) is a capped verdict past the root bound. Memo off gives the fresh board;
memo on stores it on the first apply and serves it on the second (hits up, stores unchanged), both on the fresh board;
the verify mode recomputes the hit with no mismatch; a different input (the default cap, which is in the key) is not
served the stored verdict and the line is realised; after `TurnSolver::ClearPerGameCaches` the memo is empty and the
same apply misses and stores again.

Final build (`cbb342a40`): the line-payer / servant / niv unit cases 35/35, the full unit target 5,415/5,415 test cases
(3,893,204 assertions) pass. The test seam is inert (`t_node_cap_force = 0`): the final binary reproduces the measured
`mtg.m2` on the corpus, memo off and on, digest and units, 13/13 decks.

## 7. Verdict and what remains

The memo is a sound identity fold (0 mismatches in 1.41 M verified hits). On the Elves heavy block it cuts Elves CPU by
14% and removes 39% of the line payer's added CPU there (69% of the backtracker's payer calls); on a fresh 6,000-game
block it removes 27% of the backtracker's time and 44% of its payer calls, about 1% of total CPU, below the batch CPU's
resolution. It moves no game (identical play digests in all 15 decks and on the Elves block; no slower game to recover
at d8 b0). It ships default ON per the parent's ruling (a memo returning exactly the fresh verdict). As a play change it
moved only work units in two decks (hinata, walls; by 228 and 372 units) without moving a digest; the parent owns GT
acceptance (expected: smoke/regression digests unchanged, units possibly by a hair).

Remaining hook-A time is mostly root-infeasible walk drops (alchemist, hinata: one summed payment each, not worth a
lookup) and maze's backtracks, whose inputs rarely repeat exactly. Not investigated: whether maze's near-repeats differ
only in board fields the payer never reads (a narrower, proven key would be needed to fold them).

Scratch: `/workspaces/MagicDeckTester/build/scratch/line-payer-perf/` (`memo_*` scripts and manifests, `mc1.*` / `mc2.*`
corpus, `mab.*` A/B (first version in `mab1_old/`), `me.*` / `mel.*` Elves, binaries `mtg.m1` (first version), `mtg.m2`).
