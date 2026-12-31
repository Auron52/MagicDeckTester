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

(sections below are filled as the measurements land)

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
