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

## Round 2 (2026-12-31 PM): speculative stage 1, the vote's phase wall, the parallel completeness round

USER (2026-12-31, verbatim): *"The duel running needs to be fast enough for a Human to play against at minimum. That
means it cannot take several hours to play 1 game."* / *"We can have some budget, but I don't think we should do 20 ms for
1v1. That sounds like we will make it really stupid since 1v1 play is very complex. The main thing is to avoid it being
notably slower than a human."* / *"It does need to maintain determinism."* K >= 8 (USER 12-30). Changing play or defaults
is the USER's call: built default OFF, numbers below.

Scratch: `build/scratch/duel-parworlds2/` (run_meas.sh, meas.json = EE vs Stompy seed 01 panelB job 1 shape, b20, turn
budget 100 ms, K = 8, stop after round 2; panel.json = five panelA repros cut at round 1-2). Every run below: batch
`--threads 1`, no `--game-trace-dir`, `MTG_PGO=0`, nice 10, on a box at load ~24 of 24 cores (a 10-thread A/B and the
small-job lane beside it), so walls are noisy (+-20% between identical arms is normal here).

### 1. Speculative stage 1 (identity; `MTG_DUEL_PW_SPEC`, default ON in the parallel-worlds mode, `=0` = off)

**What worlds 1..K-1's stage-1 searches consume of world 0's search: nothing.** Each one runs on `state` blinded by its own
key (`blindsearch::Key(state, tag0)` mixed with k), at `m_lookahead_depth` (NOT world 0's reached depth `searched_depth`,
which only world 0's own cells use), with a fresh `DecisionBudget()` (a pure function of `m_budget_ms` and the forecast-turn
pool, which keeps the vote sequential when armed), on world k's forecast (`nck::InstallSample(k)`, which also clears the
per-game caches). World 0's line, depth and FIT depth are read only after stage 1 (candidate keys, stage 2).

What world 0's search CAN change is the thread state a lane starts from: the decision scopes (`g_unbudgeted_play`, the
root filters, P6's overrun base, the FIT floor) and the tier-1 ledger's CARRIED categories (TT, FSL -- the per-game
categories are reset by the lane's own `ClearPerGameCaches`). Both return to their entry values when world 0's search
returns (scopes restore; the FSL cache and the per-call TT are RAII), unless a game-persistent table is on
(`MTG_LEAF_CACHE`, default off). So the lanes are now opened BEFORE world 0's search and post worlds 1..K-1's stage 1 at
once; after world 0 the vote re-reads that state (`PwCtx::Same`) and the gate. Equal: the speculative results are used.
Different: the speculation is discarded (`Lanes::Discard`: its log counters and game units are not merged) and stage 1
runs after world 0 as before. Not under `MTG_FCAST_AFFORD` (its admission reads whether a forecast game was already
played, so a discarded speculation could move the redone stage 1). The game-work meter base and the instrumentation
counters a lane starts from are not a play channel (the existing lanes already start them from the capture).
Exit line: `[parworlds] ... spec_kept=N spec_discarded=M`.

Verified byte-identical (game digest of EE vs Stompy, meas.json):

| arm | digest | spec kept / discarded |
|---|---|---|
| sequential (`MTG_DUEL_PAR_WORLDS=1`) | 26af66938b3f61f1 | - |
| 4 lanes + spec | 26af66938b3f61f1 | 4 / 0 |
| 8 lanes, spec off | 26af66938b3f61f1 | - |
| 8 lanes + spec | 26af66938b3f61f1 | 4 / 0 |

and on the five panel repros at 8 lanes + spec (13 votes, 13 kept): every digest equals the sequential panelA reference
where the cut matches (Stompy__Merfolk__00 r2 dddde8f3005a8fd3, Stompy__Cyclone__01 7e9967099b1b2dcc, MBurn__Stompy__02
b48f0aece6f43d10, EE__MBurn__02 b59bb4e024e60d9b). Unit test tiny shape (1 vs 3 lanes, a vote with a completeness round):
see section 4.

### 2. Where EE's decision wall goes now (`[nc-k-wall]`, MTG_DUEL_DCOST=1, log only)

New per-vote line: the wall of each phase on the deciding thread and the add-counterfactual (`fc_add`) forecast CPU read
on that thread in it: `w0` world 0's own search, `s1` the further wait for worlds 1..K-1's stage 1, `s2` the stage-2
score, `comp_search` / `comp_score` the completeness rounds' proposal searches / scoring, `post` fidelity + re-scores +
death rank + pick, `join` the lanes' join (+ the lanes' merged fc_add CPU).

EE T2 (65 cells, 4 rounds), wall s (fc_add CPU s read on the deciding thread):

| phase | sequential | 8 lanes, no spec | 8 lanes + spec |
|---|---|---|---|
| w0 (world 0's search) | 67 (60) | 76 (69) | 86 (76) |
| s1 (stage 1 beyond w0) | 690 (586) | 270 | 191 |
| s2 | 27 | 14 | 15 |
| comp_search (4 rounds x 8 searches, serial) | 80 | 71 | 80 |
| comp_score | 33 | 20 | 23 |
| total | 896 | 452 | 396 |
| fc_add CPU, whole decision | 646 | 659 | 669 |

EE T1 (130 cells, 3 rounds): sequential 333 s (w0 30, s1 89, s2 34, comp 70 + 60, post 49) -> 8 lanes + spec 230 s
(w0 44, s1 5, s2 24, comp 74 + 34, post 49).

**The finding: EE's critical path is now the SLOWEST WORLD'S OWN STAGE-1 SEARCH, and it is fc_add.** In EE T2 the add
counterfactual games are 646 of 860 s of the decision's CPU (788 games, ~0.85 s each), and the sequential arm read 586 s of
them inside stage 1: every new set of our permanents a lookahead line adds is a fresh counterfactual forecast game, played
on first read while the reading search WAITS (lazy, joined on read). One world's search reads its sets one at a time, so
the slowest world is w0 + s1 = 277 s of the 396 s. The completeness rounds are the second block (~100 s; they read almost
no new counterfactuals -- 0 s fc_add in the sequential arm's rounds). The same shape is worse on Cyclone vs EE T1 (panel):
world 0's own search 442-528 s, of which 388-439 s fc_add; the slowest stage-1 world ~1,000-1,200 s; the decision 41-62
min. The main forecasts are no longer on the path (prefetched; `fc_main` 5 s in the sequential arm, 0 with lanes).

Next identity lever (not built): play a world's add-counterfactuals ahead of their first read. Their keys (the set of our
permanents a line adds) come from the search itself, so this needs either a speculative enumeration of the likely sets
per root candidate or a per-forecast cache shared across worlds (each world has its own determinisation, so the games
differ: no sharing). Anything that plays FEWER or SHORTER counterfactual games is a play change (USER 12-31: never fewer
or shorter forecasts) -- so the realistic levers are prefetch/parallel play of the sets a search will read, and a faster
counterfactual game.

### 3. The parallel completeness round (`MTG_NCK_PAR_COMPLETENESS`, DEFAULT OFF -- a play change)

Off (shipped): in a completeness round world k's search excludes every candidate known when it starts, including the
proposals of worlds 0..k-1 of the same round, so the round is sequential by construction. On: every world excludes only
the candidates known at the round's START; the K searches run at once (on the lanes when the vote has them, otherwise
the same searches one after another, so 1 lane and N lanes still play alike); the proposals are merged in world order
(`add_cand`, proposing line, votes, units -- the same bookkeeping). Two worlds may now propose the same new plan where
off the later one would have found a different one; the next round finds it. Completeness is kept: a round adds nothing
only when no world finds a plan outside the candidates, so an unlimited budget still runs rounds until every root plan is
scored. Under a finite budget it is a RE-PRICING: each round still costs K searches but can admit fewer new candidates,
and the pool test (`extra >= K budgets`) ends the rounds sooner.

Measured (8 lanes + spec both arms; the same binary):

| game | digest off / on | votes with rounds | candidates off -> on | picks changed | wall s off -> on |
|---|---|---|---|---|---|
| EE vs Stompy 01 (r2) | 26af66938b3f61f1 both | 2 | 20 -> 10, 25 -> 16 (rounds 3 -> 2, 4 -> 3) | 0 | 873 -> 693 |
| Cyclone vs EE 00 (r1) | 3e271879b3081a7d both | 1 | 10 -> 7 | 0 | 4,255 -> 2,793 |
| Stompy vs Merfolk 00 (r2) | dddde8f3005a8fd3 both | 2 | 12 -> 6, 5 -> 5 | 0 | 1,196 -> 509 |
| EE vs Midrange Burn 02 (r1) | b59bb4e024e60d9b both | 1 | 15 -> 9 | 0 | 579 -> 224 |
| Stompy vs Cyclone 01 (r1) | 7e9967099b1b2dcc both | 0 | - | 0 | 176 -> 174 |
| Midrange Burn vs Stompy 02 (r1) | b48f0aece6f43d10 both | 0 | - | 0 | 356 -> 200 (no rounds: load noise) |

**Play-difference rate: 0 of 6 games, 0 of 17 votes (0 of the 6 votes with a completeness round) changed the played plan.**
But the vote saw 30-50% fewer candidates in every vote with rounds, so the identical picks on this small sample say the
extra candidates did not win here, not that they never will. Panel wall 6,565 -> 3,908 s (-40%, partly load noise; the
vote-level completeness phase on Cyclone vs EE T1: 2,457 -> 1,416 s, Stompy vs Merfolk T2: 797 -> 218 s, EE vs MBurn T1:
391 -> 109 s).

**USER decision (data in):** adopt `MTG_NCK_PAR_COMPLETENESS` as the default? For: 0/17 votes changed, -40% panel wall,
deterministic, complete at unlimited budget. Against: at the shipped budget the vote scores 30-50% fewer completeness
candidates per vote (it is a re-pricing of the rounds, not an identity). Recommendation: adopt for the human route and
confirm on a wider held-out sample of duel decisions before it becomes the batch default; a variant that keeps more
candidates is "parallel round, then one sequential top-up search per world that excludes the round's own proposals" (a
second serial pass, so roughly half the win).

### 4. Unit test (task: seconds by default)

`test/unit/test_duel_parworlds.cpp`: the DEFAULT shape is now TINY -- Enchanted Evening vs Stompy only, K = 3, round 1,
one forecast turn, ~100 s on a loaded box, seed 4106 (its first EE vote has two proposals, 7 candidates and a completeness round, so the
speculative stage 1, stage 2 and stage 3 all run), 1 lane vs 3 lanes. `MTG_PW_TEST_SHAPE=light` (both pairings, K = 4,
1/2/4 lanes, full forecasts, ~20 min) and `MTG_PW_TEST_SHAPE=heavy` / `MTG_PW_TEST_HEAVY=1` (K = 8, 3 rounds, 1/4/8
lanes) are opt-in. `MTG_NCK_PAR_COMPLETENESS=1` in the environment checks the flag's own 1-vs-N identity.
`MTG_PW_TEST_SEED_ADD` / `MTG_PW_TEST_ROUNDS` are probing overrides.
Results (2 lane slots on the loaded box): tiny default PASS, 13 assertions, `votes=2 parallel=2 spec_kept=2`, 102 s
(the earlier tiny draft at seed 4100 took 18 s but never reached a vote, so it tested nothing parallel); the same with
`MTG_NCK_PAR_COMPLETENESS=1` PASS, 95 s; the full unit suite PASS (6,341 cases, 4,061,403 assertions, 6,653 s). The
previous default (the light shape) took 1,111 s.

### 5. Whole game, EE vs Stompy seed 01 (meas.json shape, no trace dir)

| arm | game wall s | CPU s | EE T1 | Stompy T1 | EE T2 | Stompy T2 | digest |
|---|---|---|---|---|---|---|---|
| sequential (`=1`, small-job lane) | 1,949 | 1,902 | 333 | 466 | 896 | 252 | 26af66938b3f61f1 |
| 8 lanes, spec off | 916 | 1,508 | 222 | 182 | 452 | 59 | 26af66938b3f61f1 |
| 8 lanes + spec (default) | 873 | 1,574 | 230 | 187 | 396 | 58 | 26af66938b3f61f1 |
| 4 lanes + spec | 797 | 1,490 | 188 | 188 | 350 | 71 | 26af66938b3f61f1 |
| 8 lanes + spec + par completeness (play change) | 693 | 1,316 | 124 | 177 | 316 | 68 | 26af66938b3f61f1 |

(The earlier round: sequential 1,649 s, 8 lanes 1,131 s, on a differently loaded box.) Lanes + spec: 2.2x on the game;
4 lanes beat 8 on this loaded box (the lanes compete with 24 other busy threads). Still ~6.5 min for EE's T2 decision and
~40-60 min for Cyclone vs EE T1: far from "not notably slower than a human". The remaining wall is the counterfactual
forecast games inside one world's search (section 2), not the vote's structure.
