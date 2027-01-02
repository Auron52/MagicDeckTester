# Duel speed: human-play response time and replan reuse (spd-latency, 2027-01-02)

Agent `spd-latency`, branch `wip/spd-latency` (base `wip/ctl-int13kf` 6fa7ac7463). Inference only: no build, no game.
Code: the world line cache (R1, `MTG_DUEL_WORLD_LINE_CACHE`, default OFF, with a verify mode that measures the redone
work exactly), its unit test, and `scripts/duel_latency_proj.py` (the wall model of section 5, pure arithmetic over
`scripts/duel_move_cost.py --csv`). Data: set 11 control population (S11 + S10r + the AB `ctl` arm, 955 AI turns, 277
response half-turns, int13j), the parworlds / cfcost / reuse / move-time docs.

## USER rulings this works within (verbatim)

* 2027-01-02: *"I mean if it is taking anywhere near 60 seconds I would hope it wouldn't plan less than a full turn. But
  yes, you are right that if I do something and it needs to respond then that potentially causes a replan, though we
  should try to minimize work that we redo where possible. 60 seconds honestly is going to be too slow for normal play,
  though. You are correct that we might need to utilize multiple threads for human play even if it is suboptimal."*
* 2027-01-02: *"We can enable any reuse that is truly lossless and not redoing playouts we have already done is one of
  those."* / *"If these give us the same decisions with less time then sure."* / *"I would rather not cut the
  counterfactuals in any significant manner."*
* 2026-12-31: *"Ideally the median would be closer to 5 seconds, but we can make do with 10 if needed. I also agree that
  we don't want it taking longer than a minute to make its plays."* / *"If we do set a budget it should be relatively
  permissive to ensure we only sacrifice on quality in cases that are really difficult. (and maybe flag those as
  potential cases to prune)"* / *"It does need to maintain determinism."*
* Earlier: avoid re-solving work after draws, "only cases that diverge because of the draw"; never fewer or shorter
  forecasts; K >= 8; no greedy pick in the search window; "do nothing more" never pruned.

## 0. Summary

* **Where a move's CPU goes** (set 11 control AI turns, 154.6 CPU-h): counterfactual (CF) forecast games **69.9%**, vote
  stage 2 (cells, completeness rounds, re-scores, death rank) **14.2%**, the K stage-1 world searches **9.6%**, main
  forecasts **6.3%**. Response half-turns (the AI's windows during the human's turn) are another 5.5 CPU-h, p95 306 s.
* **Redone work is small; the cost is new work.** Work that repeats playouts the same move already did, and that a
  lossless carry could skip: stage 2 re-searching subtrees the same world's stage 1 completed (**~3-9% of turn CPU**,
  central ~6%; R1 measures it exactly), re-solves after a draw / window / main 2 (**~2%**, but not losslessly carryable:
  the world determinisation is re-keyed from the new state, so every key misses), the MBurn re-entry loop (**0.8%**,
  fixed by idea-mburn's stop), CF games that equal another up to a renaming of copies (**~12% of EE-vs-Cyclone CF
  units**, idea-reuse R1, verify-gated). Everything already cached per forecast (CF sets, main forecasts, resumed rounds)
  is not redone. A further ~85% of EE's addition CF games re-derive an output the vote already had (duel-cfcost), but no
  sound rule detects them before playing (cfcost Task 2): outcome-redundant, not reusable.
* **Parallelism is already the largest lever and it flattens at 8 threads.** The viewer runs the K worlds on lanes with a
  speculative stage 1, prefetches the main forecasts and (since duel-cfcost) the CF games. Modelled wall per AI turn
  (section 5; calibrated on the measured 2.2x at 8 lanes): p50 **43 s at 8 threads, 33 s at 24**; p95 513 / 344 s. It
  flattens because the lanes stop at K = 8 and two serial pieces remain: the slowest world's chain and the completeness
  rounds' searches (serial by construction today).
* **After my items alone (no prunes):** R1 + the speculative parallel completeness round (P3) + per-sample window lanes
  (P2), projected: AI turn p50 **~29 s at 8 threads / ~22 s at 24**, p95 **~405 s / ~180 s**; response p95 306 s ->
  **~57 s**. Against the target (median 5-10 s, ceiling 60 s) the prunes and the other speed work must still deliver
  **~3-6x at the median and ~3-7x at p95** (section 5.3). There is no route to 5 s through reuse and threads alone.
* **Code on this branch:** R1, the world line cache (default OFF; `_VERIFY` plays byte-identically to off and prints the
  exact redone units). **Designed, not built:** P3 the speculative parallel completeness round (identity; the best
  wall item left), P2 per-sample window lanes (identity), P4 cell-level speculation beyond K lanes (identity), P5
  pondering on the human's clock (identity), B1 the human-play budget policy with the full-turn floor.

Top 3 for the current 5 decks: **P3** (identity, removes the serial completeness searches from the wall: the dominant
phase in 387 of 955 modelled turns), **R1** (lossless-valued carry, measure with `_VERIFY` in set 12), **P2** (the
human's wait in the AI's response windows, p95 306 -> ~57 s).

## 1. Where the wall of one move goes

### 1.1 A move, and what it is made of

One human WAIT (timectl's unit (a)): the AI's whole turn from the human's pass until it hands back, plus each response
window the AI searches during the human's turn. Inside an AI turn (`DuelRunner.cpp` X's half, `RunDuelTurn`):

| piece | what it is | cached / shared across | thread shape in the viewer today |
|---|---|---|---|
| main forecasts (F) | K games of the opponent's next turns from its state at the half's start (`MakeForecast`, lazy, S8FIX LAZYFC) | the whole half-turn (`fc`, `fck`) | prefetched on parallel threads (`ParWorldsPrefetch`) |
| stage 1 (W) | world k's own search on its blinded view under forecast k (`AIEngine` NC-K vote) | nothing: every world switch clears the per-game caches (`InstallNcKSample` -> `ClearPerGameCaches`) | K lanes; stage 1 of worlds 1..K-1 speculative, beside world 0 (`MTG_DUEL_PW_SPEC`) |
| CF games (C) | set counterfactuals a line reads (`RemovalCounterfactual`), keyed by set, played on first read | the forecast object (`ForecastRemovalAlt::cache`, never erased while the forecast lives); additions resumed from the main game's snapshot (`FC_ADD_RESUME`, `FULL_RESUME`) and truncated (`ADD_TRUNC`) | dry twins post them to a prefetch pool (`MTG_DUEL_CF_PREFETCH`): 78-80% leave the reading thread |
| stage 2 (S2) | cells (candidate c on world k, root restricted), completeness rounds, deciding-cell re-scores, death rank | the CF cache; nothing of the searches (each cell clears) | cells on lanes (wavefront); rounds' SEARCHES serial on the deciding thread; scoring on lanes |
| re-solves | a later decision of the same half: main 2, a breakpoint after a draw, a window re-solve after the other side responded (`m_window_resolve`), a drop re-solve | the forecasts and CF cache (same half) | a full new vote |
| responses | the AI's windows in the human's turn: an exchange (`exch::Exchange`) per sample of the human's hand (fov_k), leaves = `FovForecast` games | leaf memo per sample search only (`Exchange::memo_`) | **sequential** (one sample after another, `decide_uncapped`) |

Set 11 control, AI turn CPU by component: F 6.3%, W 9.6%, S2 14.2%, C 69.9% (`duel_move_cost.py --csv`, then this
doc's arithmetic; timectl's slow-turn split was 71% / 14% / 9% / 6%). Decisions per turn: 710 turns 1, 206 turns 2, 26
turns 3, 7 more, plus the 6 MBurn loop turns (54-63).

### 1.2 Phase walls measured in the viewer shape (duel-parworlds round 2, EE vs Stompy, 8 lanes + spec)

EE T2 (396 s wall): w0 86 (of which 76 s CF), s1 191, s2 15, completeness searches 80, completeness scoring 23. EE T1
(230 s): w0 44, s1 5, s2 24, comp 74 + 34, post 49. The completeness searches took the same wall on 8 lanes as
sequentially (80 / 74 vs 80 / 70 s): they are the serial block. With the CF prefetch the CF read on the searching
threads fell from 669 to 102 s CPU in EE T2 (duel-cfcost), so the remaining critical path is the slowest world's own
search and the serial rounds.

## 2. Redone work: what a re-solve repeats, and what can be carried

### 2.1 Classification

| source | share of AI-turn CPU | repeats earlier playouts? | lossless carry possible? |
|---|---|---|---|
| CF games | 69.9% | no (cached per forecast; resumed; a new half-turn has new frozen inputs) | beyond the cache: only copy-renamed sets (idea-reuse R1, ~12% of EE-Cyclone CF units, verify-gated). Outcome repeats (~85% of EE add games) have no sound detector |
| main forecasts | 6.3% | no | across half-turns the inputs differ; within one they are already shared |
| stage 2 re-searching stage-1 subtrees | part of 14.2% | **yes**: a cell (c, k) re-searches c's subtree on world k's view and forecast, which world k's stage 1 searched; a completeness search on world k re-searches the non-excluded options | **yes: R1** (section 3) |
| later decisions' stage 1 (re-solves) | ~2.1% (estimate: stage 1 split evenly over a turn's decisions) | partly (main 2's state is a node of main 1's search) | **no, losslessly**: the blind view is keyed from the state (`blindsearch::Key(state, tag)` mixed with k), so after any change world k's library order differs and every line-cache key misses. A carry needs a CONSISTENT determinisation (world k after a draw = world k minus the drawn card when it drew it), which is a different sample, i.e. a play change (section 2.3) |
| MBurn main-2 re-entry loop | 0.8% (6 turns) | yes, identically | fixed by idea-mburn's `MTG_PHASE_REENTRY_NOPROG_STOP` (ON) |
| window re-solve after the human responds | rare in set 11 (engine opponents); every human response in the AI's turn in the viewer | the vote restarts from a changed board | the forecasts and the CF cache carry already; nothing else is valid (changed state) |

So the redone share a lossless carry can reach is roughly **6% (R1) + ~5% (copy fold, EE-heavy) of turn CPU**, about
10-12% in all; the 2% of re-solve stage 1 is reachable only with the consistent-determinisation play change.

### 2.2 Why nothing is carried across world switches today

`InstallNcKSample` calls `TurnSolver::ClearPerGameCaches()` because a cache filled under another world's forecast or
library may not answer under this one. The game line cache (`MTG_GAME_LINE_CACHE`, adopted for goldfish 2026-10-27 as a
sound re-price, 7.5-11.5% of units) therefore never lives past one cell in a duel. But the clear is broader than the
reason: world k's OWN later searches (same view, same forecast) lose world k's entries too. R1 restores exactly the
entries whose context is unchanged.

### 2.3 After a draw (the USER's "only cases that diverge because of the draw")

Today a breakpoint re-solve re-deals every world (the key includes the new state). The USER's reading needs world k to
keep its library when its sampled draw equals the real one (and re-deal only the worlds that drew something else).
That changes which sample world k is, so it is a play change, not a carry. Design (`MTG_NCK_DRAW_CONSISTENT`, not built):
at the breakpoint, world k's view is its previous view with the real drawn card moved to hand when the card was on
top of world k's library; other worlds re-deal. With R1's slots kept across the re-solve for the consistent worlds,
their line-cache keys hit. Value ~2% of CPU plus better sample continuity; needs the A/B + DPE check and the USER's OK.
Listed, not built.

## 3. R1: the world line cache (CODE, `MTG_DUEL_WORLD_LINE_CACHE`, default OFF)

### 3.1 Mechanism

* After world k's stage-1 search returns, on the thread that ran it, `TurnSolver::WorldLineCache::Take()` copies the
  thread's game line cache (the copy leaves the thread's own cache untouched) with the FIT-floor state it was made under:
  world 0 on the deciding thread (after its own search), worlds 1..K-1 in the speculative lane tasks, the non-speculative
  lane tasks or the sequential loop.
* Once stage 1 is committed (after the lanes joined; the speculative results if they were kept, else the re-run) the
  deciding thread builds the vote's store: slot k = world k's snapshot. It is never written again.
* Every later search of world k in the vote opens `WorldLineCacheReadScope(wlc, k)`: `cell_search` (leader cells, the
  main loop, deciding-cell re-scores, the dig-fold verify, and the cells' CF dry twins, which copy `cell_search`) and
  both completeness-round searches (the parallel variant's `xsearch`, the shipped sequential loop).
* `FSLineWin`: after a miss in the thread's own game line cache, the node's key (`gamelc::Tag`, plain tag only) is looked
  up in the frozen slot with the game line cache's rules: a win answers any query (order-exact key, order signature),
  a no-win only a query no wider than its bound. Reads happen only when the reader's FIT floor / past-probe state equals
  the snapshot's (a re-score under a raised FIT floor reads nothing). No dev-seq first-pass answers, no leaf-free or
  leafless cross-leaf reads from the slot.
* Observer isolation (`ObserverIsolationScope`) also hides the frozen read.
* Worlds an adaptive escalation adds have no slot (they read nothing).

### 3.2 Soundness class and determinism

* Entries are those the game line cache's store admits: a completed non-root node (no truncation, no budget bind, no
  decision ceiling, line not truncated), a win only within its cutoff. The slot's entries were made on world k's view
  under forecast k and the same answer context the key folds (leaf, escalation beam, coarse-m2, labeller) plus the FIT
  floor check. So a hit answers what a fresh search of that node would, by the same argument the goldfish cache was
  adopted on (0 material of 31,781 verified hits there).
* Under a budget a hit frees units and the cell / round deepens: it changes play like any sound cut. Class: **sound
  re-price** (the game line cache's class), not a byte identity. Default OFF on this branch; per the USER's ruling on
  lossless reuse it goes ON once (a) the verify run shows 0 material disagreements and (b) it passes the play-change
  validation (held-out A/B of the decks that move + d8 b0 on any slower game), exactly as the goldfish cache did.
* **Thread-count invariant by construction**: slot k is a function of world k's committed stage-1 search alone (the
  speculative result is used only when it is identical to the sequential one; parworlds' identity), written once on
  the deciding thread before any reader exists, then read-only. 1 lane and N lanes read the same slot.
* `MTG_DUEL_WORLD_LINE_CACHE_VERIFY=1`: every frozen hit is re-searched, compared and the FRESH answer used, so play is
  byte-identical to the lever off. Exit line: `[world-line-cache] takes= entries= win_hits= nowin_hits= verified=
  DISAGREE= MATERIAL= unverified(early return)= redone_units=`. `redone_units` is the exact gamework units the
  re-searched hits cost: **the measurement of the redone work this section estimates.**
* Memory: at most K x `MTG_GAME_LINE_CACHE_MB` (tier-1 gamelc allocation, 24 MB default) per deciding side, during
  one vote only. K = 8: <= 192 MB. The copies cost one map copy per world per vote.

### 3.3 Expected effect

Stage 2 is 14.2% of turn CPU. Cells search to world k's reached depth, the depth world k's stage 1 completed for
every root option, so a cell's interior below the root child was largely completed by stage 1 (its warm-up passes are
12-14% of units on their own, cross-decision-tree-reuse.md). The completeness searches re-search the non-excluded root
options. Estimated hit share of stage-2 CPU 20-60% (central 40%): **~3-9% of turn CPU**, on the wall's critical path
(the serial completeness searches). `_VERIFY`'s `redone_units` replaces the estimate.

### 3.4 Files

* `src/ai/TurnSolver.h`: `GlcSnapshot`, `WorldLineCache` (`On`, `VerifyOn`, `Take`, `Slot`), `WorldLineCacheReadScope`,
  `WorldLineCacheProbe` + `WorldLineCacheProbeForTest`.
* `src/ai/TurnSolver.cpp`: after `namespace gamelc` -- the snapshot, `gamelc::t_frozen`, counters, `FrozenUsable`, the
  `[world-line-cache]` reporter, the class bodies; `FSLineWin` -- the frozen lookup after the game line cache block,
  the verify compare before the store; `observeriso::Stash` / `SwapAll` -- `t_frozen` swapped; the test seam.
* `src/ai/AIEngine.cpp` (the NC-K vote): `wlc` declared before `cf_twin` (outlives the twins), `spec_glc`, the
  `post_stage1` snapshot parameter, `w0_glc`, `pw_glc` / `seq_glc`, the store after `pclk.Lap(1)`, the read scopes in
  `cell_search` and both completeness searches.
* `test/unit/test_spd_latency.cpp` (registered in CMakeLists.txt): default OFF; null store / empty slot inert; the
  warm re-search from the frozen stage-1 snapshot returns the cold answer at unlimited budget (next-turn kill, a kill
  one turn later with the read firing and fewer leaf visits, a past-window win staying a no-win).

### 3.5 Validation plan (parent)

1. Build; `test_spd_latency.cpp`.
2. Identity of the verify mode: EE vs Stompy `duel-parworlds2/meas.json` shape, 8 lanes + spec, `MTG_PGO=0`: defaults vs
   `MTG_DUEL_WORLD_LINE_CACHE_VERIFY=1` -> digest `26af66938b3f61f1` both; read `verified`, `MATERIAL` (expect 0) and
   `redone_units`. Second repro Cyclone vs EE T1 (`cyc.json`, reference `3e271879b3081a7d`).
3. Thread invariance of the lever itself: `MTG_DUEL_WORLD_LINE_CACHE=1` at `MTG_DUEL_PAR_WORLDS=1` vs 8 -> equal digests.
4. Set 12: add `MTG_DUEL_WORLD_LINE_CACHE_VERIFY=1` to one arm's env (play-neutral) for the set-wide redone share.
5. Then the play-change validation for ON: held-out A/B per pairing (both seats, win%), d8 b0 on slower games.

### 3.6 Risks

* A context the key misses (a thread-local read inside the search that differs between stage 1 and a cell). The verify
  mode is built to catch exactly this; the FIT-floor check covers the one known per-task scope that changes search.
* Cells' dry twins read the slot too: their searches skip the same subtrees the real cells skip, so they post the same
  CF sets the real cell would read (fewer). No identity impact (a twin's results are dropped).

## 4. Parallelism for one move (human play)

### 4.1 What exists (viewer default: `MTG_DUEL_PAR_WORLDS = min(hardware threads, K)`)

Lanes per world (stage 1 speculative, stage-2 cells wavefront, scoring, re-scores, death rank), main-forecast prefetch,
CF prefetch (dry twins + a pool of `MTG_DUEL_CF_PREFETCH_THREADS` = CPUs). All identity-class; byte-identical to the
sequential path (digest `26af66938b3f61f1` on EE vs Stompy, 5 panel repros). The batch keeps everything off (its workers
already fill the box; prefetched work nobody reads would be waste).

### 4.2 New items (designed; none built here)

**P3. Speculative parallel completeness round (identity; the top wall item).** Today world k's round search excludes
`cand` as it stands when it starts, including what worlds 0..k-1 proposed in the SAME round (and their no-win top
admissions), so the K searches are serial. Speculate: post all K searches at once with the round's starting exclusion
list E0 (on the lanes). Commit in world order on the deciding thread. World k's speculative result is EXACT when no
world before it in the round added to `cand` (then its sequential exclusion list equals E0 and its search, which starts
from cleared caches under the same `PwCtx`, is the same search). At the first world j that adds a candidate, discard
worlds j+1..K-1's speculation and re-post them with E0 + the additions; repeat. Worst case K waves (today's serial
cost), typical 1-3: the LAST round adds nothing by definition, so its K searches are always exact in one wave. Unlike
`MTG_NCK_PAR_COMPLETENESS` (built, OFF, a play change: every world excludes only E0), this keeps the shipped semantics
and needs no USER ruling. Constraints: not under `MTG_FCAST_AFFORD` (a discarded search may play a CF game), the trace
sinks force sequential (as today), `excl_fold_after` / `comp_admit_top` / `round_own` run at commit in world order.
Files: `AIEngine.cpp` the sequential round loop (after `for (int k = 0; k < K && !s_par_comp; ++k)`), `pw` lanes,
`make_pw_task`. Validation: digest identity 1 vs 8 lanes on EE vs Stompy meas.json and the 5 panel repros (votes with
3-4 rounds), plus `[nc-k-wall] comp_search`. Expected: comp_search 80 s -> ~15-25 s in EE T2.

**P2. Per-sample window lanes (identity).** `GenericWindowY` `decide_uncapped` runs the decider's fov_k samples one after
another, each `exch::Exchange::Search` over its own determinisation, combined by `exch::Combine` (per-key sums in sample
order). Each sample's Result is a function of its inputs if (a) each sample has its own `Exchange` (memo_, scored_,
transposed_, max_level_ are members), (b) its own `WindowSpace` copy (`det_only`, `k_dets`), (c) its own `RespCtx` copy for
the fields leaves write (`fc_n`, `probe_added_perms`, `probe_owner_ops`, the `XBlindY` swap), and (d) the leaf games are
history-free on their pooled scratch threads. Then samples run on `parworlds::Lanes` (capture at the window's start),
results are combined in sample order, and per-sample counters (`duelcensus::OnExchange`, `FovCpuMark`, `[duel-resp]`
fields) are merged in sample order. Fallback to sequential: `r.win_pool.Armed()` (shared pool), a human decider (asked,
never searched), trace sinks. The one thing to prove before coding is (d): `FovForecast` runs plies on `PooledThread`s
after `PrepareForecastThread`; if a pooled thread carries per-game caches from an earlier leaf, the sequential result
already depends on that history and a parallel one would depend on scheduling. The fix there is a
`ClearPerGameCaches()` at each ply's start (a play change if it was not there; measure first). Files:
`DuelRunner.cpp` `decide_uncapped`, `DuelExchange.h` (Exchange copyable per sample), `WindowSpace`. Expected: response
half-turn p95 306 s -> ~57 s at 8 threads (fov_k = 8 samples; no gain beyond 8).

**P4. Cell-level speculation beyond K lanes (identity).** Stage-2 cells are independent searches (each opens its world
with `InstallSample(k)`, which clears the per-game caches; R1's slot is read-only), so a lane need not own a world. The
only order is the wavefront decision (the sound bound on (c, k) reads c's values on worlds < k). Speculate: run cells on
N threads in candidate-major order, commit in the sequential decision order, discard a cell the decision skips (it leaves
no state except pure CF games in the forecast cache, charged to nobody; not under AFFORD). Lets stage 2 use 24 threads
instead of 8. Needs the per-lane merges (game work meter, dcost) keyed by task, not lane. Medium value (cells are ~20%
of stage-2 CPU), after P3.

**P5. Pondering on the human's clock (identity, viewer only).** While the human thinks in their last phase (main 2 /
end step with nothing on the stack), the AI's next half-turn inputs are nearly fixed: post `MakeForecast` for the state
"the human passes now" to a background pool. The forecast is a pure function of its frozen inputs (LAZYFC contract), so
it is used only when the real inputs at the AI's turn start are EQUAL (compare the frozen state and seeds); otherwise it
is discarded. Saves the main-forecast wait (6.3% of CPU, prefetched today but still on the path at the turn's start)
whenever the human's last act was predictable; costs idle CPU. Files: `DuelRunner.cpp` (the human side's frame
boundary, `DuelHuman.h` HalfLive), a keyed forecast slot consumed at the next half's `MakeForecast`.

**Root-split stage 1 (NOT identity; listed only).** Splitting one world's stage-1 search by root option over threads
would scale past K, but each part would get its own budget share and TT: a re-price, a play change. Not proposed.

### 4.3 Determinism

Every P item commits results on the deciding thread in the sequential order and discards speculation that the
sequential path would not have run; each task starts from cleared per-game caches and a captured / re-opened thread
state (`ParWorldsCapture`, `PwCtx`). R1 is read-only after a single write. So the result is the same at any thread
count, which byte-identical GT needs. The batch keeps all of them off (no gain at 20 busy workers; CPU cost).

### 4.4 Memory per thread (the 12-29 OOM lesson: paused jobs keep their RSS)

Set 11 ran ~20 games in flight at ~15 GB RSS: ~0.75 GB per busy game thread. A viewer move at N threads holds K lanes
(each: its decision TT, FSL lines, a 1/8 plan-pool share = ~300 MB cap on the 47 GB box), K dry twins, the CF pool's
scratch games, and with R1 <= K x 24 MB of slots. Estimate: ~6-8 GB at 8 threads, ~12-18 GB at 24. Rules for the viewer:
lanes = min(threads, K, floor(available GB / 0.75)); the CF pool = threads - lanes (>= 2); `MTG_RSS_CAP_GB` set for the
viewer process; never pause (SIGSTOP) a viewer with a move in flight. On the 12-thread / ~11 GB laptop: 8 lanes fit
only with the CF pool at 2-4.

## 5. Projected per-move wall (reuse + parallelism, no prunes)

### 5.1 Model (`scripts/duel_latency_proj.py`)

Phase 1 (overlapped): max of the slowest world's chain `(W + 0.15 C) x 2.0 / L`, the CF pool's throughput
`0.85 C x 1.27 / (0.7 N)`, and the main-forecast prefetch `F / min(N, K)`; then stage 2 `S2 x (0.20 / (0.5 L) + 0.45 +
0.25 / (0.5 L) + 0.10)` (cells, completeness searches SERIAL, completeness scoring, post; split from EE T1/T2's
sequential `[nc-k-wall]`). L = min(N, K). Constants: slowest / mean world 2.0 (2.9 measured on a fully loaded box);
0.15 of CF read on the searching threads and +27% CPU with the prefetch (duel-cfcost); lane efficiency 0.5 (EE T1/T2
0.4-0.7). Check (EE T2, sequential 896 s: own search 111 s, CF 646 s, stage 2 140 s; no CF prefetch then, so all CF on the searching threads): model 8-lane wall 282 s at imbalance 2.0, 367 s at the 2.9 measured on that loaded box, vs 396 s measured -- the model is if anything optimistic. R1 scales S2
by (1 - hit); P3 divides the completeness-search term by (0.5 L) in the rounds' final wave (modelled like the
par-completeness row, an upper bound); P2 divides a response half-turn by min(N, 8) / 1.5.

### 5.2 Results (set 11 control: 955 AI turns, 277 response half-turns; seconds of wall)

| AI turn | p50 | p75 | p90 | p95 | max | > 10 s | > 60 s |
|---|---|---|---|---|---|---|---|
| batch, 1 thread (= CPU) | 179 | 457 | 1,143 | 2,173 | 24,110 | 82% | 68% |
| 8 threads, today | 43 | 148 | 327 | 513 | 4,896 | 68% | 45% |
| 8 threads + R1 (40%) | 35 | 113 | 254 | 431 | 4,756 | 68% | 39% |
| 8 threads + R1 + P3 (completeness searches parallel) | **29** | 80 | 184 | **407** | 4,649 | 66% | 31% |
| 24 threads, today | 33 | 120 | 243 | 344 | 1,866 | 67% | 40% |
| 24 threads + R1 (40%) | 27 | 85 | 176 | 259 | 1,726 | 66% | 34% |
| 24 threads + R1 + P3 | **22** | 57 | 135 | **182** | 1,618 | 65% | 24% |

Thread curve (today, p50 / p95): 2 threads 123 / 1,644; 4: 69 / 861; 8: 43 / 513; 12: 38 / 433; 16: 36 / 389; 24:
33 / 344; 32: 33 / 334. It flattens past 8 because the lanes stop at K; past that only the CF pool scales (P4 would add
stage-2 cells).

| response half-turn | p50 | p75 | p90 | p95 | max | > 60 s |
|---|---|---|---|---|---|---|
| today (any N: samples sequential) | 0.2 | 62 | 188 | 306 | 1,528 | 26% |
| 8+ threads + P2 | 0.0 | 12 | 35 | **57** | 287 | 5% |

Sensitivity: if the identity CF levers already in int13kf (full resume, add resume / trunc, copy fold when ON) cut CF
CPU by 40% (`--cf-scale 0.6`, an assumption, not a measurement), 8 threads + R1 + P3 gives p50 25 s / p95 264 s; 24
threads 20 / 164 s.

### 5.3 What the prunes must still deliver

Target median 5-10 s, ceiling 60 s. From 8 threads + R1 + P3 (p50 29 s, p95 ~405 s): **~3-6x at the median, ~7x at
p95**; from 24 threads (22 / 182 s): ~2-4x and ~3x. The cuts must land in CF games (70% of CPU; the prunes narrow the
lines whose sets are read) and in the candidate count (stage 2 and rounds scale with it). The budget (section 6) can
cover the remaining tail only as a flagged re-price.

## 6. B1: budget policy for human play (design)

1. **Currency**: priced work (`duelspeed::PricedNow`, timectl's ledger), never a clock, so a move is the same on any
   machine and thread count. The wall target becomes a priced cap for a REFERENCE viewer (8 lanes on this box; timectl Q2).
2. **The full-turn floor (USER 01-02).** No cut before every world's stage-1 search has COMPLETED its depth-1 pass (the
   whole current turn, idle pass at the root) and every proposed candidate has a depth-1 cell on every world. A cap that
   trips earlier is deferred until the floor is met and logged `floor=1`. Forecasts and CF games are never cut or refused
   (charged, never refused); K >= 8.
3. **What a bind cuts, in order** (timectl 3.5): optional vote work (extra completeness rounds, re-scores, death rank),
   then stage-2 deepening past the floor, then stage-1 deepening past the floor, then escalation depth (never the
   escalated worlds). It re-prices; at an unlimited budget nothing binds.
4. **Logging = the prune-candidate list (USER 12-31).** Each bind prints `[move-bind] job= side= round= kind=turn|window
   cap= spent= phases= floor=0|1 cands_unscored= rounds_declined=`, the viewer marks the move, and
   `duel_move_cost.py --binds` tabulates them per deck and decision.
5. **Defaults.** 10 s target: priced cap = 10 s x 8 lanes x 0.5 efficiency = ~40 CPU-s per AI turn; 5 s: ~20 CPU-s.
   Today either cap would bind on ~70% of AI turns (set 11: 72% over 48 CPU-s), which is not "relatively permissive".
   So: ship the ledger in SHADOW in the viewer now (log only: what it would cut at 5 / 10 / 60 s); make a **60 s
   ceiling binding** (~240 CPU-s at the reference) once the prunes bring the 8-thread p95 near 120 s, when it binds on
   <= 5% of turns; tighten to 10 s only as the bind rate allows.
6. **Hard cases** (the forecasts alone exceed the cap; the floor alone exceeds it): the move runs past the ceiling, is
   flagged `kind=forecast-over` / `floor-over`, and is a prune candidate by definition. The viewer shows a progress line
   (phase, worlds done, rounds) so a long move is visibly working.
7. **Replans inside the AI's turn after a human response**: they draw on the same move ledger (a replan does not reset
   it) with a floor of one decision's stage 1, so a human who responds repeatedly cannot multiply the wait unboundedly,
   and R1 + the CF / forecast caches make the replan's cost its new work only.

## 7. Ranked ideas for the current 5 decks

| rank | item | class | effect | status |
|---|---|---|---|---|
| 1 | P3 speculative parallel completeness round | identity | the serial block of stage 2 leaves the wall: 8-thread p50 35 -> ~29 s, p95 431 -> ~407 s (with R1); EE T2 comp_search 80 -> ~20 s | design |
| 2 | R1 world line cache | sound re-price (verify = byte identity) | ~3-9% of turn CPU, on the critical path; `_VERIFY` measures the redone share exactly | **code** (OFF) |
| 3 | P2 per-sample window lanes | identity | response half-turn p95 306 -> ~57 s | design (prove leaf history-freedom first) |
| 4 | B1 budget policy (shadow now, 60 s binding later) | re-price + log | bounds the tail; every bind a prune candidate | design (timectl's ledger is the mechanism) |
| 5 | P4 cell speculation beyond K | identity | lets stage 2 use > 8 threads | design |
| 6 | P5 ponder on the human's clock | identity (viewer) | removes the main-forecast wait at the turn start when predictable | design |
| 7 | consistent determinisation after a draw | play change (USER) | ~2% CPU + sample continuity | design |

## 8. Questions for the USER (defaults taken; nothing waits on them)

1. **R1's default.** The world line cache is the goldfish game line cache applied inside one duel decision: a world's
   later searches read what its own first search completed. It gives the same answers a fresh search would (verify mode
   checks every hit and plays byte-identically to off), but under a budget the freed work buys depth, so play changes
   the way the goldfish cache's adoption did (2026-10-27: accepted as a sound re-pricing after smoke/regression).
   **Recommended default: ON after the verify run shows 0 material disagreements and the held-out A/B + d8 b0 check pass**
   (your lossless-reuse ruling). Until then OFF.
2. **Consistent determinisation after a draw** ("only cases that diverge because of the draw"). Today every world is
   re-dealt after a mid-turn draw, so nothing of the earlier search can be reused. Keeping a world's deal when its top
   card is the card really drawn (and re-dealing only the others) would let those worlds reuse their earlier search, but
   it changes which samples the vote sees (statistically the same distribution; not the same worlds), so it is a play
   change. **Default: not built; build it as a flagged A/B if you want the reuse.** (~2% CPU by itself; more with R1.)
3. **Memory vs threads for the viewer.** 24 threads cut the modelled p95 from ~405 s to ~180 s (with R1 + P3) but hold
   an estimated 12-18 GB. **Default: lanes = min(threads, K, available GB / 0.75), CF pool = the remaining threads**;
   on the laptop that means 8 lanes and a small CF pool.
