# duel-cfcost: the addition-counterfactual cost on an NC-K world's critical path (2026-12-31)

Branch `wip/duel-cfcost` (base `wip/duel-parworlds` ba3a072905). Scratch: `build/scratch/duel-cfcost/`.

USER rulings this work is bound by (verbatim):
* *"I don't think cutting the forecast games or turns is a particularly good idea because it misses too much."* -> never
  fewer or shorter forecast games, never fewer worlds.
* *"Ideally the median would be closer to 5 seconds, but we can make do with 10 if needed. I also agree that we don't
  want it taking longer than a minute to make its plays."*
* Collapse wasted search unconditionally (sound folds default ON); lossy prunes default OFF until A/B + USER agreement.

## The problem (from docs/design/duel-parworlds.md, Round 2)

EE vs Stompy T2 (EE's vote): the addition-counterfactual forecast games are 646 of ~860 s of the decision's CPU (788
games, ~0.85 s each). A set game is played on its FIRST read, while the reading search waits, and one world's search
reads its sets one after another, so the vote's critical path (the slowest world's own stage-1 search, w0 + s1 = 277 s of
396 s at 8 lanes + spec) is mostly a serial chain of set games. Cyclone vs EE T1: world 0's own search 528 s, of which
439 s fc_add; the completeness round's scoring cells another 2,432 s (their lanes read 1,311 s of fc_add).


## 1. Task 1: the counterfactual prefetch (identity; `MTG_DUEL_CF_PREFETCH`, DEFAULT ON where it runs)

Code: `src/duel/DuelCfPrefetch.h` (header comment = the contract), `src/duel/DuelLandForecast.cpp` (namespace `cfpf`: the
pool, the registry, `DryRead`, `Claim`; the two hooks in `RemovalCounterfactual`), `src/ai/AIEngine.cpp` (the twins in the
NC-K vote).

**Prediction: a dry twin of the search itself.** The sets a search will read are the line states at its crossings, which
only the search can produce, so the predictor IS the search: beside every world's real stage-1 search (world 0 included)
a DRY TWIN runs the same search (same view, same depth, a fresh decision budget) on a second, always-discarded set of
lanes. In the twin, `RemovalCounterfactual` never plays: a set whose game is already prefetched and played is read; any
other is POSTED to the vote's prefetch pool and the line reads as if it had removed / added nothing (no wait). So the twin
runs at search speed (seconds) and enumerates the sets the real search will reach, and the pool's workers play them in
parallel while the real search is still on its first ones. The twin repeats its search up to `MTG_DUEL_CF_PREFETCH_PASSES`
(default 2) times while its world's real search is running (a later pass reads the games played meanwhile, so its lines
follow the real ones further), and stops after a pass that posted nothing new. Every vote cell posted to a lane (stage 2,
the completeness rounds' scores, the leader phase, the deciding-cell re-scores) gets a twin too (`post_cell`), because
Cyclone vs EE spends 2,432 s of its T1 vote in completeness-round scoring cells whose lanes read 1,311 s of fc_add.

**Gate.** With the speculative stage 1 (`MTG_DUEL_PW_SPEC`, itself only in the parallel-worlds mode: the human route,
or `MTG_DUEL_PAR_WORLDS >= 2`) and not under `MTG_FCAST_AFFORD`. Workers: `MTG_DUEL_CF_PREFETCH_THREADS` (default =
the CPUs this process may run on), spawned on demand, per vote; the pool is dropped (queued games discarded, running
ones joined) when the vote ends.

**Why the real search is byte-identical** (the soundness argument):
1. The real read path is the old one: the canonical cache entry (`ForecastRemovalAlt::cache[key]`) is created by the same
   reader at the same point and built inside the same `std::call_once` with the same `removed` vector. The only change is
   the SOURCE of the build: `cfpf::Claim` looks up a prefetched game of the same forecast object and key, and uses it only
   when its `removed` is EQUAL to the reader's -- every entry's num / dest / pos / at, and each addition's projection
   compared as a whole `Permanent` (its defaulted `operator==`, all fields; the card's mutable definition-lookup memo
   `m_def` is cleared on both copies first). So the 24-bit `FcAddKey` hash's collision risk and any field the hash omits
   cannot leak in: an unequal prefetched game is ignored and the reader plays its own.
2. The maker (`ra.make_u`) is a pure function of the forecast's frozen inputs (a copy of the forecast side's state and
   engine, its config, seed and sample) and `removed`: it plays on a pooled scratch thread prepared by
   `PrepareForecastThread` (the side's thread settings + the goldfish setup's thread-local side effects) and clears its
   per-game caches after, and it charges no budget. That is the LAZYFC contract the main-forecast prefetch
   (`ParWorldsPrefetch`) and the parallel lanes already rest on; a worker calls the very same maker.
3. The units the canonical entry records are the game's own (`stats[2]`), equal for an equal game, so the default-off
   charges that read them (`MTG_FCAST_CF_CHARGE`, `MTG_DUEL_FC_ADD_CF_CHARGE`, `_AFFORD`) see the same price. The
   `MTG_FCAST_AFFORD` "was it already played" read keys on the canonical entry, which only the real reader builds (and the
   prefetch is off under that lever anyway, because a twin's ForecastAlt / counter reads would set their played marks).
4. The twin touches no canonical entry (it only looks one up under the map lock) and runs on its own lanes: its budgets,
   caches, counters, game units and log accumulators are its lanes' thread state, which `Lanes::Discard` never merges.
   What else a twin can do is first-read another lazy game of the forecast (a ForecastAlt, an H5 counter replay, the main
   forecast) -- the same pure-function contract, exactly what the existing lanes do concurrently.
5. A queued game the reader reaches first is taken back (the reader plays it itself, the worker skips it); a game a
   worker is playing is waited for; a failed or dropped one is played by the reader. No path returns anything but the
   maker's output for an equal `removed`.
What it changes: CPU (twins + games nobody reads), the `[duel-dcost]` fc_add attribution (a prefetched game's CPU is
booked on the worker, reported in `[cf-prefetch]`), and the `[duel-cf]` trace's `pf=1` flag.

### 1b. Results (EE vs Stompy, the parworlds2 `meas.json` shape, stop after round 2; 8 lanes + spec; `MTG_PGO=0`)

**Identity: digest `26af66938b3f61f1` with the prefetch ON, equal to the reference (`duel-parworlds2/par8spec`, and its
sequential arm).** `[cf-prefetch] unequal=0 failed=0 dropped=0` -- no prefetched game was ever rejected by the content
compare.

Whole run: `pools=4 posted=963 played=825 used_played=647 used_waited=110 taken_back=138 wasted=68 canonical_misses=48
worker_cpu_s=1392.1`.

| | reference (prefetch off) | prefetch ON |
|---|---|---|
| canonical addition games built from a prefetched game | 0 | 757 of 943 (80%; 647 already played, 110 waited on) |
| games the reader still played itself | all 943 | 186 = 48 never posted by a twin + 138 taken back from the queue |
| prefetched games nobody read (wasted) | - | 68 of 825 (8%; ~60 s CPU) |
| EE T2 vote: fc_add CPU on the READING threads (deciding thread w0 + lanes) | 76 s + 593 s = 669 s | 14 s + 88 s = 102 s (171 of 788 games) |
| EE T2 vote: worker CPU | - | 728.5 s (680 played, 63 wasted) |
| EE T1 vote: games from the prefetch | 0 | 82 of 91, 0 wasted |
| process CPU (whole run) | 1,573.5 s | 2,004.9 s (**+431 s, +27%**: twin searches + wasted games + CPU-time inflation on a loaded box) |
| wall | 872 s | 5,322 s (NOT comparable, below) |

**Wall is not measured.** The replay ran beside another session's big job (load average ~40 on this box) at `nice 10`
through `box_lane.sh` with 2 slots; it got ~0.4-0.6 of a core on average, so every wall figure is ~5x stretched and the
pool's 24 workers were mostly waiting for CPU (`reader_wait_s=3411.7` is that queueing, not a property of the design).
What the counters do show load-independently: 617 of the 788 EE T2 addition games (78%) and 80% over the run no longer
run on the reading search's thread, so the serial chain the critical path was made of becomes a wait on games that
started earlier and in parallel. The wall A/B owed is: quiet box, `MTG_PGO=0` on both arms, `MTG_DUEL_CF_PREFETCH=0` vs
default, the same `meas.json` and the Cyclone vs EE T1 job (`cyc.json`), reading `[nc-k-wall]` w0 / s1 / comp_score.
The Cyclone vs EE identity replay (reference `3e271879b3081a7d`) was not run either: at this load it is ~6 h.

## 2. Task 2: exact reuse via a read-set memo -- NOT BUILT: read tracking cannot be complete

The idea: an addition-CF game that read nothing the additions touch would give the same output as the game of the same
forecast without them (or with a different addition set), so record what each game READ and reuse a played game whenever
a new set differs only in objects outside that read set. For that to be sound (verify-mode 0 mismatches by construction,
not by sample) every read of the battlefield that can change the game's output has to be recorded. In this engine it
cannot be, and the paths that escape are structural, not a list of call sites to instrument:

1. **Whole-state hashing.** `BuildSimKeyBase` (TurnSolver.cpp, the TT / dominance / plan-cache key) folds EVERY permanent
   of both sides into the key. An extra permanent the line "never looks at" still changes every TT key, so the
   transposition hits, dominance folds and plan-cache hits of the forecast side's own search all change. A read-set that
   records this is the whole battlefield, i.e. no reuse at all.
2. **Plan-cache byte admission.** `Fits()` (TurnSolver.cpp, `Held() + add <= ViewLimit()`) admits an entry by the byte
   size of the stored state, so one more permanent changes WHICH plans are cached, and later lookups miss or hit
   differently. No object-level read happens at all.
3. **Battlefield index shifts.** Actions, targets and the odometer address permanents by battlefield index; inserting an
   addition renumbers everything after it, changing enumeration order and therefore tie-breaks and first-found plans.
4. **Evaluation sums.** The leaf / board evaluation and the race hook sum over all permanents (power, toughness, counts,
   mana sources); every addition enters every leaf value.
5. **Enumeration by scan.** Targeting enumeration (Terastodon's noncreature destroy, Ulamog's exile, Sink into Stupor's
   bounce, Flash of Vengeance / Oblivion Ring-style targets), "count your X" conditions, `RefreshTypeStatics`, SBA and
   trigger scans all iterate the battlefield. Recording "the scan read object N" is possible per site, but the scan's
   RESULT also depends on absence (an object that would have matched), so the read-set must include the predicate, not
   just the objects seen -- per site, across the whole card pool.
6. **Budgeted search.** The forecast side searches under a unit budget. Any change in work (a cheaper or dearer TT
   probe, one more legal action) moves where the budget runs out, and so can change the chosen line even when every
   "semantic" read is identical.

So the sound version of the memo collapses to "identical state", which is exactly the existing canonical cache. No
verify-mode memo can be made default-ON on soundness grounds; one could only be shipped as a LOSSY lever (section 3).

**What reuse is there to win (upper bound, measured offline on the trace).** `MTG_DUEL_CF_TRACE` now prints, per
canonical game, the full output signature (`CfOutputSig`: every turn's combat/end views with per-permanent `FcAddKey`,
attackers, events and hits, extra turns), its units, its addition tokens and the cards it hit; `ana_rs.py` replays a
vote's trace and asks, per addition game, whether an EARLIER game of the same forecast (main game included) produced the
same output.

(`ana_rs.py` parses 908 of the trace's 943 canonical-game lines; all 788 of EE T2's.) Measured on the prefetch-on replay's trace (`build/scratch/duel-cfcost/pf_on/batch.err`, the EE vs Stompy shape of the
parworlds2 `meas.json`, digest-identical to the reference; per-vote rows from `ana_rs.py`):

| vote | add games | exact repeat (same output AND units) of an earlier game of its forecast | same output, other units |
|---|---|---|---|
| EE T1 | 91 | 84 (92%; 84% of add units) | 2 |
| Stompy T1 | 13 | 0 | 4 |
| **EE T2 (the 788-game vote)** | **788** | **682 (87%; 75% of add units)** | 38 |
| all votes | 898 | 767 (85%) | 46 |

So ~85% of the addition games re-derive an output the vote already had -- but only 301 of the 898 (357 by output alone) equal
the no-addition main game; the rest equal some OTHER earlier addition game, so the repeat is not predictable from the
addition list without playing. This 85% is an UPPER bound on what any memo could reuse, and every decidable rule we tried
to reach it mismatches (verify mode, offline, by output signature -- a mismatch is a reuse whose output differs from the
game the engine really plays):

| lossy rule (decided without playing) | EE T2 would reuse | output equal | MISMATCH |
|---|---|---|---|
| A: "unmentioned addition" -- an earlier game of the same removal part whose additions are a SUPERSET and never hit the extras | 326 (41%) | 275 | **51 (16%)** |
| B: every addition vanilla (no kept definition) -> the no-addition game (the blind-deck fold applied to a non-blind deck) | 272 | 228 | 44 (16%) |
| C: same additions by card, any entry round / tapped / fade / charge | 485 | 273 | 212 (44%) |
| D: as C but same entry round | 189 | 85 | 104 (55%) |

(Rule A was 22/22 clean on EE T1, which is why a single-vote sample is not evidence: on the 788-game vote it is wrong one
time in six.) Verdict: **no sound reuse exists beyond the identity cache; nothing built for Task 2.**

## 3. Task 3: lossy options (none built; each would be default OFF until an A/B and the USER's agreement)

None of these plays fewer or shorter forecast games in the sense the USER ruled out (every set still gets an answer), but
each answers some sets with a game that was NOT played for them, so each is lossy:
1. **Rule A memo with a verify mode** (`MTG_DUEL_CF_ADD_REUSE`, not built). Reuse a superset game whose extra additions
   were never hit. 41% of EE T2's addition games, 16% wrong. Cheap to build on the `CfTouched` record this branch already
   computes; the trace machinery here would be its verify mode. Only worth it if an A/B shows the 16% does not move
   decisions -- and note the prefetch already takes most of these games off the critical path, so its wall value is now
   small (it saves CPU, not wait).
2. **The existing add-CF re-price / staged admission** (`MTG_DUEL_FC_ADD_CF_CHARGE`, `MTG_DUEL_FC_ADD_CF_AFFORD`, both
   already on the branch, default OFF). AFFORD plays an addition game only when the reading decision can pay its units and
   otherwise reads the no-addition answer: lossy at a finite budget, inert at an unlimited one. The prefetch is compatible
   with both (a prefetched game records the same units, and AFFORD reads `base_units` and the budget, not a played mark);
   under AFFORD the twins would post sets the real search then declines to read, i.e. more wasted worker CPU.
3. **Snapshot resume (`CTR_RESUME`, wip/duel-prunes Q1).** Resume the main game's recorded state at the addition's entry
   round instead of replaying from the start. Sound only if the forecast side's search before that round is independent
   of the addition -- which escape path 1 (whole-state TT keys) breaks for any addition that exists from round 0. For
   later-round additions it is an identity on the prefix and only the suffix is replayed; a real but structural change
   to the maker (needs the per-round state snapshot), not built.
4. **Card-class folds.** Extend the blind-deck fold (`MTG_DUEL_FC_ADD_BLIND`) to additions the opponent's deck provably
   cannot interact with (a per-matchup "cannot target / cannot be blocked by / no count reads" predicate). Rule B is the
   crude version of it and mismatches 16%, mostly through blocking, evaluation and Terastodon/Sink targets, so the predicate
   would have to be per card pair. Opt-in per deck pair, like the shared prune categories.
5. **Cross-world sharing.** The K worlds' forecasts are different objects (different samples), so a set game is never
   shared across worlds today. Sharing one sample's game across worlds is a sample change, i.e. lossy, and it narrows the
   vote's world diversity, which the USER's "never fewer worlds" ruling argues against. Not recommended.

## 4. Flags and defaults

| flag | default | what |
|---|---|---|
| `MTG_DUEL_CF_PREFETCH` | **ON** (only where it can run: `MTG_DUEL_PW_SPEC` in the parallel-worlds mode, not under `MTG_FCAST_AFFORD`) | the dry twins + the vote's prefetch pool; identity (section 1) |
| `MTG_DUEL_CF_PREFETCH_THREADS` | 0 = the CPUs this process may run on | worker cap per vote, spawned on demand |
| `MTG_DUEL_CF_PREFETCH_PASSES` | 2 | twin re-runs of a world's search while the real one runs |
| `MTG_DUEL_CF_TRACE` (existing, log only) | off | now also prints each canonical game's output signature, units, additions, cards hit, `pf` |

Batch tiers that run one world per thread (no `MTG_DUEL_PW_SPEC`) never run the prefetch, so their play AND CPU are
untouched; it costs CPU only in the latency-bound parallel-worlds mode (the human route), where spare cores are the point.

## 5. Questions for the USER (with the default taken)

1. **Keep `MTG_DUEL_CF_PREFETCH` default ON in the parallel-worlds mode?** It is an identity (digest equal, 0 unequal
   claims), so by the collapse-wasted-work rule it is ON. But it is not a collapse: it spends ~27% MORE CPU (twin
   searches + 8% wasted games) to take ~80% of the addition games off the reading thread. Default taken: ON. The wall
   gain is not yet measured on a quiet box (section 1b); if it turns out small, the cheaper fallback is to drop the cell
   twins (how many hits they carry versus the stage-1 twins is not split out yet) before the whole prefetch.
2. **A lossy add-CF reuse (rule A, 41% of EE T2's games, 16% wrong) is not built.** Default taken: not built, because the
   prefetch already removes those games from the critical path, so its remaining value is CPU, and a 16% wrong-answer rate
   needs an A/B the USER would have to agree to. Build it (default OFF, with the verify mode this branch's trace provides)
   only if CPU, not wall, turns out to be the limiter.
