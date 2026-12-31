# Duel: the NC-K worlds on parallel lanes (checkpoint, 2026-12-31)

USER (2026-12-31, verbatim): *"One thing that we absolutely need to deal with is those super slow games. The duel running
needs to be fast enough for a Human to play against at minimum. That means it cannot take several hours to play 1 game."*
/ *"So this means we are lacking necessary prunes."* / *"I mean obviously it helps if the system is only doing one player,
but even then an 8 hour game just becomes 4 hours. Still obviously way too slow."*

Branch `wip/duel-parworlds` (base `wip/duel-speed` 360278a7ed). Scratch: `build/scratch/duel-parworlds/`.

## What

An IDENTITY-CLASS speedup (no play change, so no USER ruling): the human route's AI decision runs its K joint-sample
worlds in parallel instead of one after another.

* `MTG_DUEL_PAR_WORLDS=<threads>` (`src/duel/DuelParWorlds.h`; value-carrying; 0/1 = the sequential path, byte-for-byte the
  old code). Unset: 0 in the batch (it fills every core with games), and on the human route (`main.cpp RunClaudeDuel`)
  min(hardware threads, K) -- also exported to the split route's opponent-server child.
* World k's work runs on LANE k (`parworlds::Lanes`, a fresh thread per decision, at most <threads> running at once):
  stage 1 (the K-1 proposal searches), stage 2's leader cells and the main sample-major loop, the deciding-cell
  re-scores, and the death-rank measurements. The completeness rounds' proposal searches stay on the deciding thread
  (each world's exclusion list depends on the earlier worlds' proposals in the same round); MTG_NCK_COMMON_FIDELITY
  (default off) stays sequential.
* The side's main forecasts (one per joint sample, lazily played on first read, S8FIX LAZYFC) are PREFETCHED on parallel
  threads for the span of the side's real turn (`ParWorldsPrefetch`): they are pure functions of frozen inputs, charged
  to no budget, so when they are played cannot change any reader's result (the LAZYFC contract). This alone removes most
  of the opponent-forecast wait (8 Enchanted Evening forecast games of ~10 s each per Stompy decision).

## Why it is byte-identical

1. Every unit of world work starts with `nck::InstallSample(k)`, which clears the thread's per-game search caches
   (`TurnSolver::ClearPerGameCaches`, the same boundary that makes a batch game independent of whatever ran before it on
   a reused worker) and installs world k's forecast. A lane runs world k's cells in the same order as the sequential
   loop, so its caches see the same history between installs.
2. The vote's control flow stays on the deciding thread and makes every decision from the same values. The main loop is
   a WAVEFRONT: the sequential loop decides (c, k) world-major, and that decision (`decide`: skip / the sound bound /
   score) reads only candidate c's values on worlds before k (the leader is fixed before the loop; `bounded[c]` is set
   only by c's own decisions). So (c, k) is decided once (c, k-1) is settled, and lane k receives its cells in candidate
   order. Results are committed on the deciding thread; every commit effect is order-free (sums, the lowest-world line).
3. The leader phase runs every unscored world at once and commits in world order up to the first world the leader is
   absent on (the sequential stop). A discarded cell leaves no cache (each cell opens its world) and any forecast game it
   played is a pure function charged to no budget -- EXCEPT under `MTG_FCAST_AFFORD`, whose admission reads whether a
   game was already played (a played game reads free), so there the leader runs world by world.
4. Budgets are per search in units (`SearchBudget`), never a wall clock. Where accounting is shared across worlds the
   decision falls back to the sequential path: `MTG_FCAST_POOL` (one allowance for the whole decision), an armed game work
   ceiling / wall deadline / published progress (`gamework`), an armed forecast-turn pool (`fcastpool`), and the replay
   labels / `[nc-k]` / `[fd]` traces (output order).
5. A lane holds the deciding thread's state: the duel runner's capture (`DuelRunner.cpp ParWorldsCapture`) COPIES every
   thread_local the side's setup and real turn put on the side's thread (InstallThreadSettings' values, the deck
   numbering, the searched-play flag, `DuelSwitches` incl. `t_lookahead` and its forecast, every `duelhook` hook, the
   per-turn duel pointers, the human-play / blind-chooser / reveal-logger globals, the tier-1 memory ledger's totals,
   the game work meter), and each task re-opens the decision's own scopes (`g_unbudgeted_play`, the unexec root filter,
   `DeckShapeScope`, `SearchLeafDepthScope`, the FIT floor scopes, P6's overrun base). The lanes' log counters
   (`t_lookahead` instrumentation, `[duel-dcost]` accumulators) and game units are merged back in lane order.

### Thread-local audit (1,584 `thread_local`s in src/)

| class | handling |
|---|---|
| side settings (heurarm/valuearm arms, job name, gamesetup, NC canon/known, nckeep, deck numbering, g_searched_play) | copied from the deciding thread |
| duel switches (`t_lookahead`, opp-combat hook, land/fetch/EE/Devil/Orchard/gift models) | copied (`DuelSwitches::Read/Install`) |
| per-turn duel hooks (`duelhook::*` incl. response hooks, `t_resp`, `t_annih`, `t_zn`, human pointers, peers, Telepathy, nck::t_k / t_sample / t_view_sample, t_opp_real_hand, leaf models) | copied (pointers to the real turn's objects; they fire only for the REAL state) |
| engine globals read in search (`g_real_resolution`, blind choosers, `g_reveal_logger`, `g_shuffle_eval`, `g_honest_teacher`, `g_tap_speculating`, `g_duel_life_real`, human-play suppress / ordinals) | copied |
| decision scopes (unbudgeted latch, concrete-defer depth, root filters, deck shape, leaf depth, FIT floor, P6 base) | re-opened per task from the deciding thread's values |
| tier-1 memory ledger (per-thread totals decide whether a cache insert FITS; the deciding thread's include its live decision TT) | copied |
| game work meter | lane starts at the deciding thread's count (no ceiling armed: fallback otherwise); lane deltas merged; discarded speculative cells subtracted |
| per-game caches / memos (TurnSolver, SpellEffects, ManaPayment, ManaOracle, DecisionProviders, ...) | cleared by `InstallSample` (ClearPerGameCaches) at every world boundary, as in the sequential loop |
| per-search scratch / epochs (`g_decision_epoch`, plan-pool counters) | opened by the search itself; absolute values are not a play channel (batch determinism across thread history rests on the same fact) |
| log-only (census, traces, dcost) | census off; traces force the sequential path; dcost merged |
| NOT copied on purpose | `ctrlblock::SetDuelBlockHook` (keyed on the real state's address; never fires on a world's copy) |

### The plan-cache pool (closed: the per-thread view)

`plancache::PoolUsed()` is a PROCESS-WIDE byte budget, so a lane's admission would depend on what the other lanes and the
forecast threads hold at that instant: a timing channel. USER 12-31: *"It does need to maintain determinism."* Closed in
cdb0aa01bb: with the parallel-worlds MODE on (`MTG_DUEL_PAR_WORLDS` >= 1, the sequential reference `=1` included, or the
human route's default), `plancache::Fits` / `Binds` admit against the THREAD'S OWN holdings (`t_enum_bytes + t_bp_bytes`)
and `BudgetBytes() / share` (share = 8 in a batch/test; `max(8, K)` on the human route; first set wins). Every world opens
with `ClearPerGameCaches`, which releases both counters, so world k's holdings on lane k equal the deciding thread's while
it worked world k sequentially: admission is a function of one thread's history, identical on 1 lane and on N.
`MTG_DUEL_PAR_WORLDS` unset/0 (every batch, every goldfish run) keeps the global pool byte for byte. The FSL line cache
is already per thread under tier 1 (default on); parallel is gated on `tier1::On()`. Tier 2 (mana overflow) is
play-neutral by its own contract (USER 2026-11-03). Exit report: `[determinism] plan cache refused N stores -- per-thread
view`. Open question for the USER: the per-thread cap is 1/8 of the RAM-derived budget (300 MB per thread on the 47 GB
box); the EE vs Stompy game refused 1 store under it. A larger share costs memory (K lanes x cap).

### Sequential-only levers

`parworlds::SequentialLeverOn()` (DuelParWorlds.h) is the hook for a lever whose per-search allowance depends on earlier
searches of the same vote. MTG_NCK_VOTE_POOL (wip/duel-speed2 b96e206d60, fair share of what is left) is one; its
fixed-allotment variant can run on lanes if its per-search state is set inside the lane task. Wire it at integration.

## Status (2026-12-31 ~11:40Z)

* Commits on wip/duel-parworlds: fdd6096fac (lanes, prefetch, human default), cdb0aa01bb (plan-cache view, gate stats,
  sequential-lever hook, light/heavy test).
* Gate causes at exit: `[parworlds] votes=N parallel=M sequential: traces=... fcast_pool=... work_ceiling=... deadline=...
  turn_pool=... admission=... seq_lever=...`. FINDING: a batch run with `--game-trace-dir` (replay labels, fd sink) keeps
  EVERY vote sequential (`traces`); the human route sets no trace dir, so it is unaffected. Measure without the trace dir.
* Identity: unit test light shape (K = 4, round 1, 1 / 2 / 4 lanes, EE vs Stompy and Cyclone vs EE): PASS, 48 assertions,
  `votes=8 parallel=8`, but 1,111 s -- too slow for the default unit run (shrink or skip by default). Heavy shape on the
  OLD binary (before the view): EE vs Stompy 1 / 4 / 8 lanes x 3 rounds PASS; the Cyclone case and the bundle-on half were
  not completed.
* Measurement, EE vs Stompy seed 01 (panelB job 1, b20, K = 8, levers off, stop after round 2), batch `--threads 1`,
  box fully loaded (load ~24 on 24 cores, nice 10), so walls are noisy:

  | decision | sequential wall (s) | 8 lanes wall (s) |
  |---|---|---|
  | EE T1 (130 cells, 3 completeness rounds) | 263 | 297 |
  | Stompy T1 (agree, 0 cells; forecasts in stage 1) | 379 | 207 |
  | EE T2 (65 cells, 4 rounds) | 821 | 562 |
  | Stompy T2 | 185 | 64 |
  | game | 1,649 | 1,131 |

  Digest 26af66938b3f61f1 on both (the sequential arm: global pool, traced; the 8-lane arm: per-thread view, untraced).
  `votes=4 parallel=4`. CPU 1,707 s over 1,131 s wall (~1.5 cores average): EE's decisions stay dominated by SERIAL work
  -- sample 0's own search before the vote and the completeness rounds (each world's search excludes the candidates the
  earlier worlds of the round proposed, so they are sequential by construction), with the add-counterfactual forecasts
  (`fc_add`, 705 s CPU in EE T2) inside them.

## Next steps

1. Unit test: shrink the default shape to seconds (or skip it by default and run it by name); run the bundle-on half.
2. Re-measure on a quiet box (sequential `MTG_DUEL_PAR_WORLDS=1` vs 8, no trace dir).
3. The serial share: profile where EE's T1/T2 wall goes (sample-0 search vs completeness rounds vs fc_add). A parallel
   speedup of the completeness rounds is not an identity (exclusions grow within a round); any change there is a play
   change for the USER.
4. Traced batch runs: per-lane fd/search sinks merged in sequential order would let traced runs go parallel (log only).
