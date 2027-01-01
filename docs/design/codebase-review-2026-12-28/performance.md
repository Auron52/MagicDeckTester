# Runtime performance and memory: engine-wide review

Snapshot read: `.claude/worktrees/review-1227` at 4df8cc9d7. All `file:line` are in that snapshot unless marked
(shrines). No game, build or profiler was run for this report.

Labels: **MEASURED** = a number in an existing log, doc or sample (source given). **READ** = seen in the code.
**ESTIMATED** = my arithmetic or judgement; treat as unproven.

Evidence used most:
- Stack samples: `build/wt/shrines/scratch/shr/i10/k_s{103,114,121,2169}*.txt` (490-766 samples each, four slow
  Shrines games). They show shares inside slow games of ONE deck, not of a tier.
- Batch heartbeats: (shrines) `logs/shrines/held8.err`, `held10.err`, `cost10.err`.
- Committed `test/suite_cost.json`, `test/job_cost.tsv`; the older profile docs cited per item.
- The box in those logs: 10,952 MB RAM, 12 threads.

## Ranked list

| # | Title | Kind | Effort | Can change play? |
|---|---|---|---|---|
| 1 | Stop copying the libraries on every payment scratch board | performance | S, then M | No |
| 2 | Give the plan pool the RAM still reserved for two pools tier 1 replaced | performance / memory | S | No by contract; check it |
| 3 | Make the payment backtracker's fail-memo a flat table | performance | S | No |
| 4 | Count payment-solver work, then refit the price table | measurement first | S + M | Step 1 no; step 2 yes |
| 5 | Schedule batches by CPU time, and known monsters first | process / performance | S-M | No |
| 6 | Size a lane job's caches from its own memory cap | safety | S | No by contract |
| 7 | Report, then trim, the warm board pools no gauge sees | memory | S-M | No |
| 8 | Raise the allocator's 512-byte cutoff: `Action` is now 680 bytes | performance | S | No |
| 9 | Move the cold fields of `Action` and `Plan` out of line | performance / memory | M-L | No |
| 10 | Find out why 12 threads do only 2.5x the work of one | measurement | S | No |
| 11 | Let idle cores run a game's bottom trials | performance | L | Yes |

---

## 1. Stop copying the libraries on every payment scratch board

**Kind:** performance.

**Evidence**
- MEASURED (i10 samples): `GameState` copy or assign is on the stack in **15.4%** (seed 103), **6.3%** (114), **11.0%**
  (121) and **12.7%** (2169) of samples. `memcpy` is the leaf in 6-11%.
- MEASURED (same samples): nearly all callers are payment code: `manaoracle::RefinePaymentImpl`, `ReachesByTapping`
  (`ManaOracle.cpp:3586`), `MeasureFace` (`:1384`), `PayEnum::PayAndRecord`, `UoDfsMemo::Insert`,
  `UnlockOrderDfsRec`, and `GenEnum::Next` / `ExpandPretaps` in `LinePayProbe.cpp:1246`.
- READ: `Library::operator=` (`src/core/Library.h:72`) copies every live card, at 136 bytes each. A state holds our
  library, the opponent's (a real list in every deck now) and, in 2HG, a third.
- READ: `OracleScratch` (`ManaOracle.cpp:1337`) assigns the whole state into a warm board each time. The memory is
  reused, the cards are still copied.
- The fix exists in one place already. `linepay::SnapCopy` (`LinePayProbe.cpp:434`) swaps the libraries out before the
  copy; its comment says they are "most of a copy's bytes" and that full copies were ~13% of the probe's CPU.
- Other decks, MEASURED in docs or reports: EDF ~10% on state copies (`edf-generation-cost-2026-10-17.md`), Cyclone
  4.1%, Bruna 2.2%. `per-decision-work-census.md:745` counts 156.9M board copies on Snow that ended in "no".
- `passive-opponent-actual-deck.md` (~line 111) names a copy-on-write library as "the follow-up if it shows". It was not
  built. The numbers above are it showing.

**Costs today:** 6-15% of CPU in the sampled games is state copying. Libraries are about 60% of the bytes of a full
board (ESTIMATED: ~7 KB for a 53-card library against ~21 KB for a full board).

**Proposed change**, in order; stop when the gain is taken:
1. **(S) Skip on equal seal.** `Library` already carries `m_seal`: equal and nonzero means equal live contents
   (`Library.h:128`). In `operator=`, when both seals match and are nonzero, copy only `m_cast_visibility` (it is not
   part of the seal) and return. This helps only sealed boards, and today the sole `Seal()` caller is
   `SeqWalkFixedOrder` (`TurnSolver.cpp:15211`). So also seal the board once where a payment search begins. `Seal()`'s
   rule applies there: no mutable reference into the library may be outstanding.
2. **(S-M) Use `SnapCopy`'s swap** in the scratch boards that are tapped and thrown away.
3. **(M) Copy-on-write library**, detaching in the mutators the SEAL comment already lists.

Step 2 has a trap. Some payment code does read the library: `UsefulColorMask` (`ManaOracle.cpp:1515`), the core key
(`:1648`), and the refine memo's mid-turn key (size and front card, `:4024`). Those must be computed on the full board
first. Step 1 has no such problem.

**Benefit:** ESTIMATED 4-9% CPU on payment-heavy games, 1-3% on ordinary decks. It also shrinks every entry in item 7.

**Risk:** none to play or GT if exact. A missed library read in step 2 would be a real bug.

**Verify:** smoke digests AND units identical; a debug check comparing the skipped copy card by card for one run (the
`MTG_LINEPAY_PROBE_SNAPCHECK` pattern); then thread CPU on the same games, both arms alone on the box.

**Conflicts:** origin/wip/line-payer-* and shrines-analysis edit the same functions. Step 1 touches mainly `Library.h`.

---

## 2. Give the plan pool the RAM still reserved for two pools tier 1 replaced

**Kind:** performance / memory.

**Evidence**
- READ: `src/core/MemBudget.cpp` splits one cache budget: 1/3 to the transposition table (`:109`), 2/5 to the full-line
  cache pool (`:117`), and to the plan pool at most min(100 MB x workers, 1/4) (`:128`).
- READ: with tier 1 on (the default), the first two shares are never used. `TranspositionTable::Store` takes the
  fixed per-thread allocation instead of the cap (`TranspositionTable.h:133`), and `FslPoolAcquire` returns before it
  reads the pool (`TurnSolver.cpp`, `if (tier1::On())`, ~138829).
- MEASURED: every heartbeat in the three logs prints `fsl=0M/0M(of 990M)`.
- MEASURED: in the same logs the plan pool peaked at **618 of 619 MB**. One monster game running alone sat at 615-617 MB
  while the process held 1.9 GB of a 9.09 GB cap.

So about 73% of the cache budget (1/3 + 2/5) is set aside for nothing while the one pool that binds is full.

**Costs today:** a refused plan-list store is recomputed. MEASURED before (`budget-rebalance-followups.md`): Melira's
worst line took 1,473 s under a 3 GB cap and 644 s at 20 GB, and the doc credits the small pool with about half. The
share of the Shrines tail due to refusals is not known.

**What is new:** the 1/4 limit (`plan-cache-ignores-mem-budget.md`, 2026-10-18) was set so that three pools fit
together. Two of the three have since stopped existing.

**Proposed change:** when `tier1::On()`, subtract tier 1's own fixed allocation (80 MB x workers) from the cache budget
and give the plan pool most of the rest. On this box that is ESTIMATED at 1.5-1.9 GB instead of 619 MB. Do not make it
unbounded: that was killed at 20 GB on Melira. Stop printing the dead `fsl` gauge under tier 1.

**Benefit:** ESTIMATED zero on ordinary decks (their pool never fills), and possibly large on the few games that set a
batch's end. More plan lists also stay resident, so peak memory rises.

**Risk:** play-neutral only while plan-cache hits are charged like misses with exact keys; `DeterminismReport` states
those conditions. Memory: check against the RSS cap with several monsters at once.

**Verify:** replay one known pool-filling game at 619 MB and at 1.8 GB. Digest and units must match; compare CPU and
the refusal count printed at exit. `MTG_PLAN_CACHE_KB` does this today with no code change, so **run it first**.

**Conflicts:** none found.

---

## 3. Make the payment backtracker's fail-memo a flat table

**Kind:** performance.

**Evidence**
- READ: the memo is a node-based `std::unordered_set` (`src/core/SpellEffects.h:68691`; the thread's instance is at
  `SpellEffects.cpp:4931`). Each insert allocates a node. Each payment clears it, and above a bucket cap it is swapped
  for a fresh table that must grow again (`:4960-4982`).
- MEASURED (i10 samples): its hashtable frames hold **15.6%** of seed 114's samples, 2.2% of 103, 0.5% of 121 and none of
  2169. A separate flat profile of 114 agrees (about 10.6% in its four largest hashtable symbols).
- READ: it is only asked "is this key present?", so order and iteration do not matter.

**Costs today:** up to ~15% of CPU on games dominated by the backtracker, near zero elsewhere.

**Proposed change:** open addressing with a generation stamp per slot, so clearing is one increment. `UoDfsMemo`
(`TurnSolver.cpp:14808`) already has this shape. Keep the full-key comparison.

**Benefit:** ESTIMATED at most 10% on backtracker-heavy games. Boards with many flexible sources are the likely
gainers: five-colour, creature-mana and Treasure decks.

**Risk:** none to play if exact. Bound the table's growth as the current cap does.

**Verify:** smoke digests and units identical, backtracker node counts identical, then CPU on seed 114.

**Conflicts:** low; shrines-analysis works around the backtracker, not in this container.

---

## 4. Count payment-solver work, then refit the price table

**Kind:** measurement first; a later step is a play change.

**Evidence**
- READ: `kPriceNs` (`src/core/WorkCounters.h:42`) turns work counts into the nanoseconds the decision ceiling reads. It
  was fitted on **2026-11-04**. The line payer landed on 12-24 to 12-27.
- READ: a payment is one flat price, 2,561 ns per `TapForCostSharedCore` call (`ManaPayment.cpp:12965`). There is no
  count for line-payer nodes, refine scripts, backtracker nodes, unlock-order nodes or cast-dominance comparisons.
- MEASURED: CPU per unit is 121 us for Modern Auras, 150 for Zombies, 525 for Panglacial and 774 for Hinata
  (`suite_cost.json`). Slow Shrines games run at 1,600-2,400 us at the median and **45,571** at the worst (s2169: 1,082 s
  for 23,753 units).
- MEASURED: seed 103 took 220 s, of which the line payer's own timers account for 101 s.

**Costs today:** the priced ceiling is meant to stop one decision at about 45 s of real work at b20. It cannot see most
of the work in these games. Units also mis-rank decks and jobs (item 5).

**Proposed change**
1. **(S)** Add count-only kinds for those five loops, priced at 0, and print measured against priced time per game.
2. **(M)** Refit with `scripts/cost_fit.py` and bring the result to the USER.

**Limit from a ruling:** the unlock-order search stays on and UNPRICED (USER, 2026-11-24). Step 1 respects that. The
refit must leave that row at 0 unless the USER says otherwise. This does not propose changing the 100x ceiling.

**Benefit:** step 1 makes the hidden work visible in every deck. Step 2 might shorten tails; size unknown.

**Risk:** step 1 none, if the increments are cheap. Step 2 moves budgeted play and GT where the ceiling binds, so it
needs a held-out A/B. It must not make a line unfindable at unlimited budget, where the ceiling is not read.

**Verify:** step 1 by identical digests and units. Step 2 by the fit's residual per deck, then the A/B.

**Conflicts:** the counters sit in functions both line-payer and shrines-analysis edit.

---

## 5. Schedule batches by CPU time, and known monsters first

**Kind:** process / performance.

**Evidence**
- READ: `BatchRunner.cpp` (~1872) sorts by job weight, then depth, budget and profile. Every game in a job has the same
  weight. `test/lib/job_cost.py` fills it from mean UNITS per game.
- MEASURED: units mis-rank wall time by orders of magnitude (item 4).
- MEASURED (held10): busy workers by heartbeat were 12, 12, 6, 2, 1, 1, 1, 1. Slow games total 19,726 CPU-s, about 27
  minutes spread over 12 cores, but the run was past 80 minutes.
- MEASURED (held8): 12 of 12 for five beats, then 10, 4, 1, 0. The longest game was 4,283 s; the slow games total
  48,060 s, or 67 minutes over 12 cores.
- READ: held6, held8 and held10 replay the same 200 seeds, and each `.err` already lists its slow games.

**Costs today:** in held10, close to an hour of a mostly idle box. Current tiers are mostly fine: recent smoke logs hold
12/12 until the last beat or two. This matters for probes, held-out A/Bs and new heavy decks.

**Proposed change**
1. Store CPU-ms per game beside units in `job_cost.tsv` (the runner has it, `BatchRunner.cpp:2210`) and use it as the
   weight.
2. Accept an optional prior `.err`, and start the games it names as slow first.

**Limit:** the end time cannot beat the longest single game. For held8 that floor is 71 minutes and
the run took about 90 (nine 10-minute beats), so better ordering could save at most ~20 minutes there (ESTIMATED). For held10, one game still running at 73 minutes sets the end whatever the order;
only making that game cheaper helps.

**Risk:** none to results; the runner's comment notes that order is lossless. CPU-ms from a contended run is noisy, but
only the order matters.

**Verify:** replay the two `.err` files through a small list-scheduling script and compare predicted end times before
changing the runner.

**Conflicts:** none found.

---

## 6. Size a lane job's caches from its own memory cap

**Kind:** safety.

**Evidence**
- READ: `scripts/box_lane.sh:77` exports `MTG_RSS_CAP_GB` but neither `MTG_MEM_BUDGET_MB` nor `MTG_PLAN_CACHE_KB`.
- READ: `MemBudget.cpp` sizes pools from total RAM and `Workers()`, the CPU affinity count, not `--threads`.
- MEASURED: `c_s103_10.err` shows a lane job with `rss_cap=2.00G`, `workers=12` and a 619 MB plan pool, although it ran
  `--threads 1`.

**Costs today:** a small-cap job may fill a pool sized for the whole box and be aborted by its own cap. I found no log of
that happening. **Item 2 would make it likelier, so land this first or together.**

**Proposed change:** in `MemBudget`, use min(RAM / 2, RSS cap / 2) as the budget when the cap is set explicitly. That
covers every launcher, not only the lane.

**Risk:** none to play by the same contract as item 2; a lane job may recompute more.

**Verify:** the startup budget line for a 2 GB lane job; digest and units unchanged.

**Conflicts:** same file as item 2.

---

## 7. Report, then trim, the warm board pools no gauge sees

**Kind:** memory.

**Evidence**
- READ: `UoDfsMemo` (`TurnSolver.cpp:14808`) keeps up to 2,048 whole `GameState`s per nesting level per thread. `Begin()`
  resets the count; the boards are never freed. Neither the tier-1 ledger nor the heartbeat counts them.
- READ: other uncounted per-thread boards: `LinePayProbe.cpp:680, 1081, 1580`, `ManaOracle.cpp:1341`,
  `ManaPayment.cpp:10725`, `TurnSolver.cpp:14912, 14934, 86451, 86572`. Also two memo stores: `linepay::memo::t_store`
  (`LinePayProbe.cpp:2009`) and `t_refine_memo` (`ManaOracle.cpp:4091`).
- MEASURED: with no worker busy and the plan pool at 0, RSS stayed at **1.1 GB** (held8) and **1.3 GB** (cost10), about
  90-110 MB per idle worker. The allocator may keep up to 64 MB per thread of that by design.

**Costs today:** ESTIMATED worst case for `UoDfsMemo` alone is ~43 MB per level per thread, ~0.5 GB over 12 threads. On a
10 GB box that competes with item 2's pool. How much is held in practice is unknown.

**Proposed change:** first add a heartbeat gauge for these pools. If it shows real memory, trim them at game start, where
the other per-game caches are cleared, down to a small warm set. Item 1 shrinks each entry anyway.

**Risk:** none to play. Trimming too hard brings allocation cost back.

**Verify:** the gauge on a Shrines batch and one other deck; idle RSS before and after; CPU unchanged.

**Conflicts:** `UoDfsMemo` is active code in shrines-analysis.

---

## 8. Raise the allocator's 512-byte cutoff: `Action` is now 680 bytes

**Kind:** performance.

**Evidence**
- READ: `src/core/PoolAllocator.cpp:54` pools blocks up to 512 bytes. The limit has not changed since 2026-07-14.
- MEASURED (debugger, and disassembly of an existing Release binary): `sizeof(Action)` was 448 in October, 568 on
  November 5, and is **680** now. So even a one-action vector goes to malloc. The file's comments still describe a pooled
  496-byte one.
- MEASURED: `operator new` is 1.8-4.1% inclusive in the Shrines samples and 4% in the Shades profile.

**Proposed change:** raise the cutoff to 1,024 or 2,048 bytes. Add a `static_assert` that one `Action` fits, so the next
growth is noticed.

**Benefit:** ESTIMATED about 1% CPU. It is a small gain for a small edit.

**Risk:** none to play. More size classes hold more memory per thread; the 64 MB retention cap still bounds it.

**Verify:** `MTG_POOL_ALLOC` on and off for identity; CPU and idle RSS on one pooled smoke.

**Related, do not "fix" in passing:** the size constants in `Tier1Ledger.h` are also old (`kActionB` 544, `kPlanB` 552,
against 680 and 880), so tier 1 holds ESTIMATED 1.25-1.6x the bytes it reports. They are deliberately portable numbers
and drive admission, so changing them can move play. Correct the memory report, not the constants.

**Conflicts:** none.

---

## 9. Move the cold fields of `Action` and `Plan` out of line

**Kind:** performance / memory.

**Evidence**
- MEASURED (same method as item 8, plus the `static_assert` at `Dominance.h:769`): `Plan` grew 408 -> 552 -> 848 -> 880
  bytes, `Action` 448 -> 680, `GameState` 1,072 -> 2,016.
- READ: much of the growth is fields for one card or one deck, including about 15 vectors and strings in `Plan` that are
  empty in most plans.
- MEASURED (`the-budget-is-denominated-in-the-wrong-unit.md`, section 6a): about 8 us per plan on Kitty. The doc proposes
  cheaper plans, but nobody has shown that size or allocation is the cause.

**Costs today:** every plan copy and plan-pool entry carries the empty fields. A smaller plan fits more lists in the
pool of item 2.

**Proposed change:** group the rarely set fields into one block that is null when unset. Start with `Plan`. First count
how often each field is set in one tier, and move only those that are nearly always empty.

**Benefit:** ESTIMATED 30-50% smaller plans; CPU gain unknown, perhaps 1-3%. Do items 1, 2 and 8 first and measure again.

**Risk:** high churn. Equality, dominance and memo keys must cover the moved fields, and one missed there is a silent
wrong merge. The size asserts in `Dominance.h` help but do not prove it.

**Verify:** digests and units across smoke and regression; unit tests for equality and keys on each moved field.

**Conflicts:** nearly every branch. Do it between large landings.

---

## 10. Find out why 12 threads do only 2.5x the work of one

**Kind:** measurement.

**Evidence**
- MEASURED (`analysis-Shades.md`, ~818-942): a rollout takes 0.76 s alone and 3.27 s with 12 running, so 12 threads give
  about 2.5-2.8x. The box is a 15 W laptop part with 2 fast cores and 8 slow ones.
- The same doc calls this "memory-bound" in one place and "hardware-bound" in another. Neither was tested.

**Why it matters:** if memory-bound, items 1 and 9 are worth more than their single-thread numbers suggest. If it is
power and core type, nothing in the code will help and the matter can be closed.

**Proposed change:** on a quiet box, run one fixed set of games at 1, 2, 4, 8 and 12 threads. Record throughput, clock
speed and, if the VM exposes them, cache misses.

**Rule until then:** keep the default at all threads (USER ruling). Never compare CPU-ms between runs under different
load.

**Risk / conflicts:** none; it needs the box alone.

---

## 11. Let idle cores run a game's bottom trials

**Kind:** performance; lowest rank because of cost and risk.

**Evidence**
- MEASURED: before a keep table exists, bottom trials are **87%** of all units in cost8 and cost10, 79% of ms for
  Panglacial, 62% for Modern Auras, and 52-99.9% of each Triple tail game (its tail-cost doc).
- READ: `AIEngine::BottomCards` (`AIEngine.cpp:2750`) plays each candidate as a full game, one after another, on one
  thread. A single game therefore holds one core while others idle.

**Why it is hard**
- READ: trials share a transposition table (`:2947`) and per-game memos. `bottoming-rollout-cache-carry.md` is still open
  on what that sharing changes. Isolating them can change results.
- READ: the turn cut and strict stop (`:2889`, `:3248`) end a trial using the best one so far. Trials run side by side
  lose part of that saving, so total work rises.

**Proposed change:** design only. Offer trials to other workers ONLY when the game queue is empty, so the extra work uses
idle cores. Results must not depend on whether a trial was offloaded, which forces isolated caches in every trial.

**Benefit:** ESTIMATED large for the final stretch of a pre-keep-table batch, none in the middle or for decks with keep
tables.

**Risk:** changes play once, through cache isolation, so it needs an A/B and new GT. Bottoming POLICY is not touched. It
adds memory per game.

**Verify:** isolation alone first, serially, on held-out seeds. Then identical digests with offloading on and off.

**Conflicts:** none direct. No doc proposing this was found.

---

## Shrines causes that likely affect other decks

Fixes are in progress on shrines-analysis; this only says where else to look. Shares are MEASURED on Shrines games; the
"other decks" column is INFERRED from what the code depends on.

| Cause | Share seen | Other decks likely affected |
|---|---|---|
| Failed payment walks through the unlock-order search | 45.9% of seed 103's samples | Devotion, metalcraft and other decks where a cast unlocks mana |
| Payability label computed for each plan up front | part of 121 | Any deck using the cast-dominance fold |
| All-pairs `CastDominanceFold` | 33% of seed 121 | Only providers that turn that fold on |
| `SubsetPayable*` checks | 34-84% inclusive | Any deck with many castable cards and flexible mana |
| Line payer | 18-46% inclusive | Niv (14.5%) and Maze (15.6%) in its own CPU report |
| Payment refine tables | 10-21% inclusive | Boards with many different mana sources |
| Land-Aura payment bound | not separated | Other decks with land Auras |

These shares overlap and must not be added. Not addressed by the current fixes, as far as I could see: about 16% of seed
121 spent on payment inside `SolveUncachedBody`.

## For the USER to consider

1. **Unlock-order search is unpriced (ruling of 2026-11-24).** On Shrines, one 23,753-unit game took 1,082 s, and failed
   unlock-order walks were 45.9% of seed 103's samples. The fixes in progress may remove this. If long games remain
   afterwards, is a price still unwanted? Until told otherwise it stays unpriced.

Items 4 (step 2) and 11 would each come back to you with an A/B before any adoption.

## Checked and found sound, or already settled

- **State key hashing:** `BuildSimKey` is only ~3% of the samples. `perf-pass-2026-09-11.md` already found that the fold
  cannot be made cheaper without changing keys.
- **Keep tables:** on disk, not resident. **Plan pool:** already one shared pool, with releases at thread exit.
- **Transposition and full-line caches:** bounded per thread and cleared per game.
- **Allocator retention:** capped at 64 MB per thread.
- **Batch work pool:** one queue, no barriers; the per-cell drip is a cap, not a wave.
- **Environment flags:** hot reads appear to be cached in statics. I did not check every raw `getenv` site.
- **Not proposed, because ruled out:** lower ceilings or budgets, reverting payment-quality rules, changing bottoming or
  keep policy, reserving cores, moving the repo off the host drive.

## Limits of this review

- The stack samples come from one deck's slow games. Items 1 and 3 should be re-sampled on two other decks before the
  gains are quoted.
- Struct sizes come from existing binaries, the latest being the shrines Release build, not the review snapshot.
- No gain in this report has been demonstrated; every "Benefit" line is an estimate.
