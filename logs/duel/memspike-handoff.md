# duel-memspike handoff (2027-01-01, first agent stopped at ~270K context)

Branch `wip/duel-memspike` (off `origin/wip/ctl-int13i` 240fc0995b), worktree `.claude/worktrees/duel-memspike`.
The full record is `logs/duel/duel-memspike.md` (mechanism, evidence, fix options, memory inventory, general rule).

## Done
* **b8b981c3db**: `[pb-big-list]` note (`MTG_PB_BIG_LIST_NOTE`, DEFAULT ON, threshold 1,000,000 entries, 0 = off).
  * LOG ONLY; play is unchanged.
  * It prints one stderr line before a plan list of at least the threshold is built as whole `TurnSolver::Plan`s.
    The points are `PbLazyMaterialize`, `PbLazyMaterializeOrdered`, `CandSeq::Materialised` (with the caller's
    line) and after the eager axes in `PbAxesAndTwins` (`axes-eager` / `axes-eager-bp`).
  * The line carries the entry count, the job (`heurarm::t_job_name`) and the RSS. At most 50 lines per process.
  * Syntax-checked with `g++ -fsyntax-only`, using int13i-heldup's compile_commands with the include path
    repointed (`build/scratch/duel-memspike/syn.sh`): clean.
  * **Not built, not unit-tested.**
* Record: `logs/duel/duel-memspike.md`, in the same commit.

## Root-cause hypothesis (strong, not fully confirmed)
Candidate plan lists are built as whole Plans (about 1-2 KB each) on the searching thread, and no budget sees that
working set. Two paths:
1. The eager axes cross products (the tutor fan and the Ponder keep-vs-shuffle pair, which the lazy layout cannot
   hold).
2. Whole-list consumers that materialise a lazy list (`reserve(total)` plus synthesising every entry).

The plan pool prices only STORED cache entries, and only after the list is built (`plancache::Fits` around
TurnSolver.cpp:156,870). Tier 1 holds no plan lists. The Cyclone bp cache has stored 8.9M plans
(`docs/design/analysis-Unpredictable Cyclone.md`, "Memory: M1/M3"), which is about 13 GB.

Evidence:
* set10: RSS went from 6.6G to 20.4G in under 171 s (the last heartbeat was at ~80,136 s and the cap fired at
  80,307 s). The pools stayed flat (plan 178M, fsl 0, t2 0).
* Only `S10__EE__Cyclone__01` changed phase in that window. It had just finished its round-4 EE turn (cpu_ms
  31,238,584) and entered Cyclone's round-4 turn.
* The replay's heap profile at its 1.5G peak showed 67% of live heap under `BpEnumEntryFor` ->
  `BpDeriveContinuationList` -> `PbAxesAndTwins` -> `AppendSubdecisionAxes`, including 400 MB of `Plan::Plan`
  copies. The plan pool reported 44 MB at the same time.

Ruled out: the forecast CF and counter caches. They are unbounded in count, but each entry is a whole forecast
game, and the replay made 1,529 CF games at flat RSS. The TT, FSL and other tier-1 caches are bounded.

## Measurements
* Replay `build/scratch/duel-memspike/r2/`. The parent stopped it at 08:30:45Z: 14.9 h on one thread, round 3 A
  reached, RSS peak 1.5G then 0.4-0.8G. Round 2 A took cpu_ms 8.04M (the original run took 6.64M; profiling adds
  ~20%). It made 1,529 CF games.
* **Do NOT relaunch it, and delete `r2/prof` (31k heap dumps, 2.6 GB)** when convenient, via a fixed-path command,
  not a variable `rm`. To reach round 4 B takes ~18 h more of serial play (no mid-game start exists).

## Remaining, in order
1. Build b8b981c3db (`./build.sh` in the worktree) and run the unit tests. Land it, so the next batch (set11) runs
   with the note. Subagents do not push the shared branch: the parent lands it.
2. Read the first `[pb-big-list]` lines from a run that trips it. They name the consumer or eager axis and the list
   size, and that scopes fix option 1.
3. Fix option 1 (preferred, byte-identical by construction):
   * extend the M3 lazy layout to product-of-fans blocks (the tutor fan, the Ponder keep/shuffle pair);
   * port the named whole-list consumers to `CandSeq` position reads;
   * verify with `MTG_PB_LAZY_CANDS_VERIFY`.
4. USER decision (surface it, do not block): a deterministic per-game SIZE valve, i.e. abandon the game when a
   single list would exceed N entries (e.g. 4M), reported as ABANDONED-SIZE. Default if unanswered: no valve; do
   option 1.
5. General memory work (USER direction, record section 6):
   * move the forecast CF and counter caches under an accounted, evictable budget (key-hash identity for the
     once-per-decision charge; `shared_ptr` returns);
   * price bp lists before they are built;
   * bound `t_side_pool`.

## Is set11 safe under 20G?
No, not guaranteed. The note does not bound anything. Run set11 on a binary with b8b981c3db and `--resume`, and
keep EE-vs-Cyclone concurrency low.

## USER rulings given in the brief (verbatim)
* "It does need to maintain determinism."
* "we should look into how to keep memory down in general, since this will be a problem in the future. Ideally we
  would be able to cache what we are able to and drop what we are not. We could even store some things to a file or
  memory mapped file if absolutely needed, but preferably we can just adjust how we do things to avoid unreasonable
  spikes."
* Handoff past ~250K context; never exceed 400K.
