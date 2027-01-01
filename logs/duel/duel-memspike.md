# duel-memspike: the set10 RSS-cap kill (2026-12-31) and keeping duel memory down

Branch `wip/duel-memspike` (off `origin/wip/ctl-int13i` 240fc0995b). Scratch: `build/scratch/duel-memspike/`.

## 1. What happened (evidence)

set10 (`build/scratch/duel/set10/`, binary int13h 60be9a4cce, `MTG_RSS_CAP_GB=20`, 20 workers) died rc=137 at
2026-12-31T09:00:45Z. The watchdog read rss=20.42G. The plan pool was at 178M/2400M, fsl 0, t2 0.

* **Timing.** The run started at 10:42:09Z, so the last heartbeat ("slowest 22.26h", rss=6.6G, plan=138M) was at
  ~80,136 s. The cap fired at 80,307 s (every in-flight job from t=0 shows 80307s). **RSS went from 6.6G to 20.4G in
  under 171 s.** That is about 80 MB/s, sustained, while the accounted pools stayed flat. So the growth was
  OUTSIDE every accounted pool.
* **Before that, nothing unusual.** Over 22 h, RSS followed the worker count: 4-15G at 20 workers (the 3/4 warning,
  15.0G, fired once at 11.26h), then 6.6-10.4G with 7 EE games left. Within single long decisions it swung by
  about 3G. There was no monotone creep, so this is not a slow leak.
* **Which game.** Six of the seven in-flight games had printed nothing for 4+ hours (each sat inside one long
  decision). Only `S10__EE__Cyclone__01` changed phase in the final window. Its round-4 EE turn (side A) finished
  right before the last heartbeat (`[duel-turn] ... round=4 side=A ... cpu_ms=31238584`). The game then entered
  **Unpredictable Cyclone's round-4 turn (side B)**, and the process died 171 s later with no further line. The
  other six cannot be excluded outright, but the prior points strongly at Cyclone's turn-4 search (see section 2).
* **Replay (partial).** `S10__EE__Cyclone__01` was replayed alone, cut after round 4 (`stop_after_round` 4,
  `--threads 1`, the same binary and cards, jemalloc heap profiling with `prof_gdump`). It ran 15 h in the lane and
  reached round 3 A. The parent stopped it at 2027-01-01T08:30:45Z (rc=143), before round 4 B. Do not relaunch: it wrote 31k heap dumps (2.6 GB, r2/prof).
  Its RSS stayed 0.4-0.8G after a 1.5G peak at 17:58. It made 1,529 addition/removal counterfactual games
  (`MTG_DUEL_CF_TRACE`) without any visible memory cost. **So the CF game cache is not what grows.**
* **The heap profile at that 1.5G peak** (`r2/prof/h.967690.31021.u31021.heap`, `jeprof --cum`) puts 1.19 GB live,
  with 95% under `FullSearchLineHybrid`:
  * 67% (797 MB) is under `BpEnumEntryFor` -> `BpDeriveContinuationList` -> `PbAxesAndTwins` ->
    `AppendSubdecisionAxes`.
  * 400 MB of that is `TurnSolver::Plan::Plan` copies: the axes' eager clones.
  * The plan pool reported **44 MB** at the same heartbeat.

  So the live memory of one Cyclone/EE game is dominated by **candidate-plan working sets that no budget sees**.
  It is not the caches.

## 2. The mechanism

**Candidate plan lists are built as whole `TurnSolver::Plan` objects on the searching thread, and nothing bounds or
accounts for that working set.** `sizeof(Plan)` is 552 B, plus an action vector at 544 B per `Action`, so about
1-2 KB per plan. A list of a few million plans is 5-15 GB, allocated by one thread in seconds.

* **Where the lists come from.** `AppendSubdecisionAxes` (src/ai/TurnSolver.cpp, about 111.5k-120.6k lines) clones
  the plan list once per axis option, so a list's size is the PRODUCT of its axes. On Cyclone these are mostly
  Brainstorm/Brainsurge put-back clones and Ponder clones. `docs/design/analysis-Unpredictable Cyclone.md`, "Memory:
  M1/M3", measured **8,942,286 plans stored by the Cyclone bp continuation cache**, and the pool reached a 17.8 GB
  high-water mark on 2 threads with it bounded at 20 GB.
* **M1/M3 (`MTG_PB_LAZY_CANDS`, `MTG_BP_LAZY_CANDS`) hold most fans lazily, but two paths still build whole Plans:**
  1. **Eager cross products the layout cannot hold** (the note above `PbLazyCandsOn`): the tutor fan and the Ponder
     keep-vs-shuffle pair are cloned by every later axis, plus every fan of a non-lazy caller. These are built
     directly in `all`. The replay profile's 400 MB of `Plan::Plan` is this path.
  2. **Whole-list consumers MATERIALISE a lazy list.** `PbLazyMaterialize` (about line 5790),
     `PbLazyMaterializeOrdered` (about line 6010) and `CandSeq::Materialised` (about line 5920) each
     `reserve(total)` and synthesise every entry. There are 30+ call sites (the combat-pin share, the
     put-bounce/ETB/ETB-counter folds, the land-deferral filter, the axes that do not skip a clone, the m2 memo
     return, `EnumerateBreakpointPlans`). A lazy list of P = millions becomes millions of Plans in one call.
* **Why no budget catches it.** The plan pool (`MTG_PLAN_CACHE_KB`, 2400 MB here) prices only what a cache STORES,
  and only after the list exists. `BpEnumEntryFor`'s store calls `plancache::Fits(psz)` / `Acquire` at about line
  156,870, after `BpDeriveContinuationList` has built the list. A refused store just drops a list that was already
  allocated. The tier-1 ledger (`core/Tier1Ledger.h`) holds no plan lists, and `MemBudget.h`'s
  `reserve = workers x 250 MB` assumes that "transient search" memory is small. The RSS watchdog is the only guard,
  and it kills the whole batch.
* **Why it fits set10.** The process grew by one ~14 GB working set on one thread inside 171 s with every pool flat.
  That matches one multi-million-plan list built (or materialised, and `reserve` plus copy needs both copies at
  once) right at the start of Cyclone's turn 4, against an EE board that had grown through round 4.

**Ruled out:**
* The addition/removal counterfactual game cache (`ForecastRemovalAlt::cache`, DuelChannel.h: "Entries are never
  erased") and the counter-replay cache (`ForecastCounterAlts::done`). Both are unbounded in count, but each entry
  costs a whole forecast game (~95k units, seconds). They cannot produce 14 GB in 3 minutes, and the replay made
  1,529 of them at flat RSS.
* The TT, FSL, m1 memo, game line cache and mana cache. Each is tier-1 bounded per thread: 8/16/8/24/24 MB.
* The plan pool and tier 2: accounted, and flat at the crash.

**Not confirmed:** the exact consumer and list on Cyclone's turn-4 board. The replay that would show it needs about
18 more hours of serial play from the start, because there is no mid-game start. The commit below makes the next
occurrence name itself.

## 3. The change on this branch (log only, play unchanged)

`[pb-big-list]` (`MTG_PB_BIG_LIST_NOTE`, DEFAULT ON, threshold 1,000,000 entries, value-carrying, 0 = off; never
read by play):
* It prints one stderr line BEFORE any plan list of at least the threshold is built as whole Plans. The points are
  `PbLazyMaterialize`, `PbLazyMaterializeOrdered`, `CandSeq::Materialised` (with the caller's line via
  `__builtin_LINE()`), and after the eager axes in `PbAxesAndTwins` (`axes-eager` / `axes-eager-bp`).
* The line carries the entry count, the real-entry count, the batch job (`heurarm::t_job_name`) and the current RSS.
* It prints at most 50 lines per process.
* The next set that trips the cap therefore names the site, the list size and the game before it dies. This is the
  confirmation set10 could not give.

This is NOT a bound: set11's EE-vs-Cyclone games are no safer under 20G with it. A bound needs one of the options
below, and each of them is either restructuring or a USER decision.

## 4. Proposed fixes for the spike (in order of preference)

1. **Restructure so that no consumer materialises a huge list (no play change, byte-identical by construction).**
   * Extend M3's layout to hold the two remaining eager cross products: the tutor fan and the Ponder
     keep-vs-shuffle pair. This needs a product-of-fans block, so that a later axis clones a prototype instead of
     every member.
   * Port the whole-list consumers that `[pb-big-list]` names to `CandSeq` (position reads), the way M1 ported the
     bp post-steps.
   * `MTG_PB_LAZY_CANDS_VERIFY` already checks a lazy list against the full one at every index.
   * This is the fix the USER's direction asks for ("adjust how we do things to avoid unreasonable spikes"). Its
     size is set by which consumers fire, so it waits on one `[pb-big-list]` reading.
2. **A deterministic per-game SIZE VALVE, as a safety net: USER decision.** When a single list would exceed N
   entries (a count, e.g. 4,000,000, about 6-8 GB), abandon the GAME (gamework, a new cause next to `kUnits`, and
   report it as an ABANDONED-SIZE row). Today the RSS cap kills the PROCESS and all its in-flight games.
   * It is deterministic: a count on the game's own data.
   * It changes nothing in any game that stays under N.
   * It is not "inert at an unlimited budget": such a game would also be voided at budget 0. But at that size it
     cannot finish under any cap we run, so the valve converts a process kill into one voided, labelled game.
3. **A re-price (inert at an unlimited budget): a partial measure, not a memory fix.** Charging the decision's units
   per materialised entry would make big lists rarer at a finite budget. It cannot bound one list's size, so it
   does not prevent the spike.

Not recommended: spilling plan lists to disk or mmap. Lists are built and read by position in tight loops, so the
laziness above is the right way to avoid holding them.

## 5. Is set11 safe under a 20G cap?

**Not guaranteed.** The spike's trigger (a multi-million-plan list on Cyclone's side against a grown EE board) is
untouched by anything landed. Until option 1 or 2 lands:
* **Run set11 on a binary with this commit**, so a kill names its list.
* **Keep `--resume`**: finished rows survive a cap kill, and the batch can continue.
* **Keep EE-vs-Cyclone (both seatings) to as few concurrent games as the manifest allows.** A spike is one game's
  working set plus everyone else's baseline, which is about 1 GB per EE game at 0.4-0.8G each plus shared pools.

## 6. Keeping duel memory down in general (USER 2026-12-31)

USER: *"we should look into how to keep memory down in general, since this will be a problem in the future. Ideally
we would be able to cache what we are able to and drop what we are not. We could even store some things to a file
or memory mapped file if absolutely needed, but preferably we can just adjust how we do things to avoid
unreasonable spikes."*

### 6.1 Inventory: per-game / per-decision memory holders in a duel

| Holder | Lifetime | Bound today | Accounted? |
|---|---|---|---|
| TranspositionTable (win + no-win) | per solve | tier-1 8 MB / thread (`MTG_TIER1_TT_MB`) | tier-1 ledger |
| FSL line cache | per decision | tier-1 16 MB / thread | tier-1 |
| m1 memo / game line cache / mana cache | per game | tier-1 8 / 24 / 24 MB / thread | tier-1 |
| solve memo (`solvememo`) | per game | entry-count cap | tier-1 stats only |
| bp continuation cache, m1/m2 enum memos | per game / epoch | global plan pool 2400 MB (min(workers x 100 MB, cache/4)) | plan pool (admission AFTER build) |
| tier-2 overflow | per thread | 768 MB global | t2 |
| **Candidate plan lists (eager axes clones, materialised lazy lists)** | per enumeration | **none** | **no** |
| **Forecast removal/addition CF cache** (`ForecastRemovalAlt::cache`) | per forecast (a real turn, K of them) | **none: entries never erased** | **no** |
| **Counter-replay cache** (`ForecastCounterAlts::done`) | per forecast | **none** | **no** |
| Lazy ForecastAlt alternatives, lazy forecast bodies (K = 8) | per real turn | count = board size x K | no |
| NC-K views (K GameStates) + lines | per decision | K (<= 16) | no (small) |
| FcSnapStore (`MTG_DUEL_CTR_RESUME`, off) | per recorded game | 2 snapshots / game | no |
| Pooled side / scratch threads (`t_side_pool`) | process | grows to peak concurrency per calling thread; each holds up to its tier-1 allocation (~80 MB) while it runs a game, cleared per game | partly (per-thread ledger, but the thread count is unbounded) |
| `g_mull_cache` (shared mulligans) | process | a few hundred entries per experiment | no (small) |
| In-memory game logs / traces (duel `log: true`) | per game | grow with the game | no |
| ColourNeed memo | thread | cleared at 16,384 entries | bounded |

### 6.2 The rule this suggests

* **Every CACHE lives under an accounted, evictable budget, with admission BEFORE the bytes exist.** "Cache what we
  can, drop what we cannot": a refused or evicted entry is recomputed, so residency must be a deterministic
  function of the thread's own game (the tier-1 ledger's rule: fixed per-thread byte allocations and portable
  sizes). The forecast CF and counter caches should join it. An entry is a pure function of its key, so eviction
  only costs recompute. Two details must move with it:
  * the charge's once-per-decision identity (`CfRead::id` is the entry pointer), which should become the key's
    hash;
  * returned references (`&entry->turns`), which should become `shared_ptr`.
* **Every non-cache WORKING SET is bounded by construction, never by the RSS cap.** A candidate list's size must not
  be a product of axes held as whole objects. It is held lazily (prototype + count), read by position, and never
  materialised whole. Where a consumer truly needs whole objects, it takes them in bounded chunks.
* **Nothing that can grow with the board goes unmetered.** Each such holder reports bytes to the heartbeat
  (`MemReport`), so a spike shows up as a named pool, not as "rss went up".
* **The RSS cap stays a last resort.** A deterministic per-game valve (section 4, option 2) should fire first, so a
  pathological game costs itself, not the batch.

### 6.3 Where restructuring (not spilling) avoids spikes

1. **Candidate lists:** section 4, option 1 (product-of-fans layout; `CandSeq` consumers). This removes the largest
   spike class measured.
2. **Forecast CF / counter caches:** move them under a per-forecast or per-thread accounted LRU, as in section 6.2.
   The entries are already pure functions of their keys.
3. **Bp continuation cache admission:** price the lazy list (`BpLazyFullBytes`) before deriving it where its size is
   known early (the layout's P), so a list that cannot be stored is not built only to be refused.
4. **Pooled threads:** cap each calling thread's `t_side_pool` at its observed concurrency, or share one pool, so
   the per-thread tier-1 allocations do not multiply with thread count.

Disk or mmap: none of the holders above needs it. If one ever does, the only candidate is the forecast CF/counter
cache, whose entries are large, immutable and keyed. Moving it under an evicting budget comes first.

## 7. Open items

* A `[pb-big-list]` reading from a run that trips it (set11, on a binary with this commit). That decides the scope
  of section 4, option 1.
* USER decision: the per-game size valve (section 4, option 2). Should it exist, and at what N? Default if
  unanswered: do not add it; do option 1.
