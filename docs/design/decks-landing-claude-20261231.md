# Deck landings: Planeswalkers, Curses, Triple Triad (Claude checkpoint)

Owner: Claude session started 2026-12-31 10:50 UTC, taking over from
`codex-to-claude-handoff-20261231.md` (on `wip/cantrips-ckpt-20261228`).

Tree: `.claude/worktrees/triple-land-scry-lazy-20261231-codex`, branch
`wip/decks-land-20261231-claude` (pushed). Scratch: `build/scratch/claude-land/` in PRIMARY.

## What changed against the Codex plan

- The candidate was 153 commits behind the shared branch. It is rebased FIRST, so profiles, cost and
  quality runs are measured on the code that lands. Codex planned to profile the frozen old source.
- The archive-before-overwrite step is not needed: nothing old is overwritten. The old worktrees are
  untouched and the V7 build tree is kept as `build/wt/triple-land-scry-lazy-20261231-codex.v7-evidence`.
- Pre-rebase candidate: `wip/decks-pre-rebase-20261231-claude` (local); V7 payloads are also on
  `origin/wip/triple-land-scry-v7-20261231`.

## Done

- **Triple memory growth, measured.** Seed 23261666 gi436, d5 b20, one worker, same binary:
  `MTG_PB_LAZY_LAND_SCRY=0` passes 7 GB in 22 s and aborts; `=1` finishes the game (no win by T8) in
  181 s at a 1.32 GB peak. Output: `build/scratch/claude-triple-mem-20261231/`. One game, one worker:
  the 1000-game profile run still has to prove it fits.
- Rebased onto `70f62f589f`; 18 conflicted files resolved, syntax-clean.

- Release and unit builds pass. Lazy-storage parity: 14 paired jobs, digests and units identical. Storage verifier:
  about 121 M entries, 0 mismatches. Scenarios 935 / 935.
- Smoke (`MTG_PGO=0`): only FiveColour moves (Oko / opponent lock; no searched game slower) + 4 new Curses keys.
- Unit suite: my cast-discard barrier expanded every lazy fan on the default-true deck trait; fixed in `a2207e65eb`
  (site scan first). Two test repairs in the same commit.
- PW discard buckets, bucket bottoming, action compaction and the lock bound are merged and default ON (the ledger line
  saying the buckets are not built is stale).

## Cleanup owed after landing

- `MTG_PB_LAZY_DIG`: upstream runs the cast-trigger target axis last, so no `kFanCastTrigger` fan exists when the dig
  axis runs and its lazy branch cannot fire. The trigger axis holds the product instead. Delete the dead path.

- `./build.sh pgo` on the whole suite: `gen_grozoth` (d5 b20, no keep table) ran two games for ~55 min each and took the
  training batch past a 17 GB cap (2026-12-31 13:30 UTC). ~80% of Grozoth's time is mulligan bottoming. Until it has a
  keep table, either train on named decks or cap that job. This landing trains on five named decks.

## LANDED (2026-12-31 23:50 UTC, `ff56655c50`)

Curses (with suite rows), Planeswalkers and Triple Triad engine support are on the shared branch. PW and Triple have NO
suite rows: PW measured 4.449x Hinata (before its performance work), Triple is unmeasured. Smoke + regression GT
accepted (FiveColour moves because Nicol Bolas +3 now counts as opponent land removal). Unit 6,230 / 6,230, scenarios
935 / 935. PRIMARY is on `primary/phase-1-2-20261231` tracking the shared branch; the old branch is kept and pushed; the
user's untracked files are copied to `logs/primary-refresh-20261231/`.

## Open: Triple upkeep walk that does not end (found 2026-12-31 23:55 UTC)

The Triple Stage 4 profile finished 998 of 1,000 games; the last two ran 4.5 h and 1.9 h inside one `BoundaryFan` upkeep
walk under `ChooseDeclaredAttackResponses`, at 92 MB. Suspected cause: the first pass suspends the soft budget and the
equal-board fold stands down in nested crossings, so tap / untap ORDERINGS are walked. Core dump with the seed and all
results: `claude-land/hang/`. A fresh agent owns the fix on `wip/triple-perf-20261231-claude`. No Triple profile, cost
ratio or quality A/B until it is fixed.

## Running (2026-12-31 15:00 UTC)

- PGO build done (src `3ef809c271`). Curses profile done (43 min, rc 0; one real discard in its games).
- Planeswalkers, then Triple Triad profiles: one chained task (`ADM=60`, `claude-land/pw-prof.sh` then `triple-prof.sh`),
  each from its own checkout (`.claude/worktrees/{pw,triple}-profile-run-20261231-claude`). `starve-watch.sh` reports a run
  that drops under 8 cores. Two earlier PW runs starved: at 25% on unpurged jemalloc pages (now purged by default in
  `scripts/analyze_deck.py`), at 35% because 32 workers keep about 200 MB of live caches each (6.4 GB with one game
  running), which is above that line on its own. Use an admission line of at least 60% of a 17 GB cap with 32 workers.
- Blinked Aura return modelled and committed (`fd4972d01e`); scenarios 935 / 935, mismatch checks on Curses clean.
- Chained behind the profiles: `after-prof.sh` (copies both profiles here, then the pooled cost gate `cost/run.sh`, 12
  threads), then `qual/run.sh` (one pooled batch: Triple levers on / off, 120 games an arm; PW lock window 1 / 2, 200 games
  an arm; results `qual/out.txt`, marker `qual/done`).
- Unit suite 6,229 / 6,229. Curses: mismatch, invariants (20 games) and viewer audit pass. Triple and PW: hard invariants
  pass (12 games each). `play_invariants.py` had been replaying one game per seed; fixed and all three decks rerun on
  distinct games. Deferred find: `pending-land-aura-colour-phantoms.md`.

## Next, in order

4. PGO build, then the Stage 4 profiles one at a time: Curses, Triple Triad, Planeswalkers.
5. Cost bar (at most 0.65x Hinata wall), held-out A/B, slower-game recovery, budget-0 rows.
6. Claude-play sweep, viewer checks, `verify_deck.py`, suite rows, then land through the push queue.
7. After all have landed: Coin Flip Fiery target, then bucket bottoming, then mulligan profiles.
   USER 2026-12-31: "this is certainly pointing more toward us needing to work on the mulligan profiles. Maybe we should
   also try to enable the discard heuristic bottoming for any tough decks like this in the meantime?"
   Policy already written, so measure and opt in: Donate, Buyback, Coin Flip, Recursion. Draft awaiting USER review: Last
   Stand. Drafts awaiting USER review: Panglacial Ramp, Flicker, Grozoth (`discard-bucket-drafts-panglacial-flicker-grozoth.md`, 2 questions each). Not started: Firebreathing, Cipher,
   Green Stompy, Modern Auras. Gods is as slow (85-140 s/game in smoke) but spends 0% on bottoming.

## 18:55 UTC: Planeswalkers profile done, Triple Triad running

- Planeswalkers Stage 4 finished (rc 0); `Planeswalkers.profile.json` is copied here and committed.
- The run then spent 1h42m in the discard stage's shed census. That 40-game count had no `budget_ms`, so it searched
  without a limit. Fixed in `scripts/analyze_deck.py` (`_ShedCensus` now uses 10 ms, like the evidence run); the batch
  was stopped by hand, so the log's discard verdict reads ERROR. The count is being re-run at 10 ms in the small-job
  lane: `build/scratch/claude-land/census/pw.{out,err}`.
- Triple Triad's profile started 18:49:40 UTC with the same fix applied in its checkout. Cost gate, then quality A/B, follow.

**19:00 UTC correction.** At 32 threads the Triple Triad profile peaked at 16.78 GB of its 17 GB cap within 5 minutes, so
it was stopped and relaunched at 18:55 on 22 cores (`CPUS=0-21 ADM=60 triple-prof.sh`; results do not depend on the thread
count). The watcher now also covers the `mtg` batches of the later stages and a log silent for 20 minutes. The
Planeswalkers 40-game shed count passed 6 GB with two games in flight and aborted; it still has no result. Planeswalkers
60-game nonconv/fd check (seed 7001, d3 b10) is running: `build/scratch/claude-land/pw-nonconv.txt`.

**19:05 UTC.** 22 cores also crossed the 17 GB cap (79 s in; 17 games in flight, about 1 GB each; admission only holds
games that have not started). Relaunched on **11 cores** (`CPUS=0-10 ADM=60 DT=11`), i.e. 1.5 GB per game against a
measured single-game peak of 1.35 GB. The cost gate and quality A/B are queued behind it at `T=11` for the same reason.
Rule for Triple Triad: at most 11 engine workers under a 17 GB cap.

**19:55 UTC.** Triple Triad: card scores down to the last 3 games (memory peak 8.3 GB on 11 cores); cost gate and quality
A/B follow automatically. Planeswalkers: nonconv/fd check, 60 games d3 b10 seed 7001, 0 flags; the d5 b20 seed 8001 half
is running (`pw-fd.txt`). Planeswalkers viewer audit (seed 7001, 12 games): one HARD_MISS, Liliana of the Veil -2
`sacrifice`. Not a wiring gap: it is asked only when she targets us and we have two or more creatures, as for Consuming
Vapors. Pinned by a new unit test and registered in `STATE_GATED_TYPES`. Planeswalkers cost lead: seed 7025 gi24 (406 s)
and seed 7024 gi23 cost ~240 us per work unit against 75-110 for most other slow games.

## 20:50 UTC: cost gate, Curses and Planeswalkers

One pooled batch with Hinata, `mtg-5`, 12 threads (`claude-land/cost2/`), before the sweep fix `efda79b167`:

| Deck | wall ms/game (play settings) | vs Hinata 13,872 | Verdict |
|---|---|---|---|
| Curses | 1,419 | 0.102x | PASS |
| Planeswalkers | ~61,700 | 4.449x | FAIL (units ~5.4x Hinata's, wall per unit slightly lower) |

- Planeswalkers performance: agent on `wip/pw-perf-20261231-claude` (checkout `pw-profile-run-20261231-claude`), record in
  `docs/design/planeswalkers-cost-20261231.md` on that branch. No suite rows until it passes.
- `efda79b167`: the full plan cache is swept once per decision for every deck (was Last Stand only). Planeswalkers seed
  7025 gi24 327 s -> 298 s, same units and result.
- Triple Triad: two of the 1,000 card-score games have been running for well over an hour; its gate runs when they end.
- Smoke + regression running on the current source (`claude-land/both.log`, `MTG_PGO=0`, cap 13).
- Landing plan: Curses with suite rows; Planeswalkers and Triple Triad as playable decks without rows until under the bar.

**20:55 UTC.** Memory squeeze, no kills: the regression tier started compiling its unit target at `-j32` while the
Planeswalkers agent was building at `-j6` (22 of 23 GB used, 5 GB swapped, recovered within a minute). Run a tier with
`MTG_BUILD_JOBS=6` while any other build may be active. Triple Triad's last two card-score games are still running (89 MB,
two cores): both sit in the upkeep-response menu (`CollectUpkeepResponses` / `CollectActions`). Their seed was random and
not logged, so rerun with `--analyzer-seed` if this profile has to be repeated.

**21:15 UTC.** Triple Triad performance started in its own checkout, `.claude/worktrees/triple-perf-20261231-claude`
(branch `wip/triple-perf-20261231-claude`, patch script `claude-land/triple_perf_patch.py`, build queued). Three exact cuts
in the upkeep-response menu, no play change intended:
- `CollectActions(priority_only)` skips the ability blocks, whose rows its only caller always dropped
  (`MTG_PRIORITY_COLLECT_VERIFY=1` runs both forms and throws on a difference).
- A scripted choice at rank r is validated against the first r + 1 menu entries, not the whole menu
  (`MTG_UPKEEP_DRAWN_VERIFY=1` compares with the full menu).
- `ApplyMainPreparation` no longer builds the first menu twice for a whole script.
Next: run 12 fixed-seed games with both verify flags, compare units and results with `mtg-5`, then measure wall.
Planeswalkers agent: patch written (per-turn main 2 `MTG_PW_M2_RESTRICT`, round-win stop), uncommitted, building.

## 22:30 UTC: two performance agents, tier running

- **Tier** (`claude-land/both.log`, smoke + regression, `MTG_PGO=0`): 200 of 929 jobs at 22:19, 32/32 workers, slowest decks
  first. origin/phase-1-2-deck-analyzer had no new commits at 21:12, so this run can serve as the landing validation for Curses.
- **Planeswalkers**: nonconv/fd check complete (60 games d3 b10 seed 7001, 60 games d5 b20 seed 8001), 0 flags. Repeat it if
  the main-2 change is adopted. Agent branch `wip/pw-perf-20261231-claude`: `ed29623406` = restricted second main
  (`MTG_PW_M2_RESTRICT`) and round-win stop (`MTG_PW_ROUND_WIN_STOP`), both default ON, NOT yet reviewed or measured here.
  It is now testing a plan-list price (play-changing: needs held-out A/B and recovery before adoption). Full unit suite owed.
- **Triple Triad**: `35098e3675` on `wip/triple-perf-20261231-claude` = exact upkeep-menu cuts, 8 games unit-identical, only
  ~3% user time. Real cost (seed 2215002 gi1, 129-158 s at 54,215 units): unbilled payability tests in plan enumeration;
  112,530 line-payer walks, 93,435 refused at the root. Agent WIP `a31caa2fbd` (local, not pushed, not compiled): one-pass
  untap-host scan, summed-bill pretest (`MTG_PAY_SUM_PRETEST`; review soundness: mana-making casts and cost reducers earlier in
  the line), realised-line memo (`MTG_LINE_PAYER_MEMO_REALISED`). It is at ~222K tokens and may hand off
  (`docs/design/triple-triad-cost-20261231.md` on its branch).
- Triple Triad's Stage 4 profile is still on its last two games; cost gate and quality A/B wait on it.
- USER question (not blocking, default OFF): `MTG_ENUM_CHARGE`, 767 -> 299 s on 64 games (2026-12-20) for ~0.13 turns.

## 23:20 UTC: smoke + regression reviewed (source `efda79b167`)

- 929/929 jobs. Smoke: only the FiveColour rows move, plus the new Curses rows. Regression: 96 existing keys move, 21 games
  slower and more faster; many of those baselines date from 12-21 / 12-27, so attribution runs against origin's own source
  (`claude-land/bin/mtg-origin`, `slower/origin.json`). References 1,176: 0 drift, 0 broken; REQUIRE-BEAT 2/2.
- Recovery (`claude-land/slower/ladder.out`): 18 of 21 at b80 or b320. Not recovered there: cyclone d3 s3003 gi1, fivecolour
  d5 s2002 gi84 (d8 b0 running, `slower/d8.out`), and gods2hg d5 s1011 gi11 (still T6 at b320; d8 b0 owed; replay it as
  seed 1012 --game-index 11, that job starts at index 10).
- **OPEN engine bug, not from this branch:** cantrips d0 seed 2036 gi 34 wins T6 as the first game of a job and T7 as any
  later game of the same job (games 33-34 are enough; 1 or 6 threads alike). The 12-31 00:26 PRIMARY binary does the same.
  A game must not depend on its position in a job. Repro: `slower/dep4.py`.
- Hinata d5 s3003 gi102: 1.5 h in the tier; 93 min on 12-26 against 1-6 min up to 12-22. Pre-existing slowdown, to look at.
- Triple Triad `MTG_PAY_SUM_PRETEST`: reviewed, guards look sound; two of 25 games (seed 2002 gi13, gi23) moved units with the
  same win turns, cause under test. Wide `_VERIFY` run owed before adoption.
- Bucket bottoming: Donate, Buyback, Coin Flip and Recursion have discard rules but no `HasCleanupDiscardPolicy` opt-in; each
  needs its empty-board check and that override before the A/B.

## Checkpoint 2027-01-01 00:50 UTC

- **Bucket bottoming, comparison opt-ins:** `wip/bucket-optin-20270101-claude` (worktree `.claude/worktrees/bucket-optin-20270101-claude`).
  Buyback, Coin Flip and Donate answer `HasCleanupDiscardPolicy`; none ships it. Donate's follows `MTG_DONATE_KEEP_BUCKETS`
  (default off), so its arm must set that too. Build and unit test queued, no result yet. Next: the A_c vs C_c comparison, Standard and 2HG.
- **Recursion must NOT opt in:** its discard buckets shed first what the deck wants in the graveyard; a bottom puts those
  cards in the library. It needs its own bottom rule (USER-owned, to be drafted).
- **Curses tie-break** was started with 12 threads on a 2-slot lane reservation, against the lane rule. Pinned to 2 cores
  at 00:39; a waiter restores all threads once it holds `claude-box.lock`. It lost no work.
- **Planeswalkers perf agent** passed 250K context and was asked to hand off (`logs/planeswalkers/pwperf-handoff.md` in
  its worktree). Its interim report: cost down a lot, units still about 4x over the bar. Game 3011's unit change is still unexplained.

## 2027-01-01 01:30 — suite speed comes first (USER)

USER: pause other work until smoke (< 15 min) and regression (< 45 min) fit this machine with room to spare (my target:
about 12 and 35 min). Order: engine slowdowns, land Donate's keep table, discard-based bottoming for costly decks without
a keep table (Flicker first, its draft needs USER review), and only then specific row cuts, each brought to the USER.

Measured (scratch `build/scratch/claude-suitespeed/`):
- The 12-31 pooled smoke + regression was 56.1 CPU-hours: 64% decks with a keep table, 19% bottoming in decks without
  one, 17% their remaining play.
- Cause 1: the Cantrips landing (`25402952e2`) gave every `cast_scry` card one cast per scry disposition. Hinata,
  Niv-Mizzet Combo and Donate had no prune for Preordain. Hinata seed 3105 gi 102: about 90 min (T6) -> 88 s, 163,618
  units (T5) with the twins off. Fix built on the branch below: `MTG_PREORDAIN_SCRY_PRUNE` (provider heuristic, lossy;
  lands only if the A/B is net <= 0 per deck and the slower games recover; report to the USER).
- Cause 2: the breakpoint cache re-walked up to 8,192 entries after every nested decision, 23% of the Gods game. Fix:
  `MTG_BP_SWEEP_LOG` (same evictions; `_VERIFY` aborts on a difference). Not yet built or run at this time.
- Open: with the walk off, Gods seed 2005 gi 3 still takes 18.1 s against 10.1 s on the 12-28 engine. Switch-by-switch
  test running (`g-lv-*.err`).

Branch `wip/bucket-optin-20270101-claude` holds both fixes, Donate's validated K17 keep table and the discard-bottoming
opt-ins. Running: `build-sweep.log` (build), `scry_ab.{out,err,done}` (scry on/off, 1,240 games), PW lock window
(`claude-land/qual/pw.done`), Curses tie-break. Next: check both fixes, read the A/B, land as one batch with smoke +
regression GT, then time both tiers on an idle machine.

## 2027-01-01 02:50 — suite speed: corrections and state

Timed smoke alone (landed engine, Release, at most 5 cores of other work): **24.5 min, all pass** (limit 15). 657 CPU-min, of
which 161 is bottoming in decks without a keep table. Regression not yet timed alone.

Corrections to the 01:30 entry:
- **Scry prune rejected.** Held-out pairs, off vs on: Hinata +4 turns/200, 2HG 0/60, Niv +23/200, Donate +14/160. Searching
  Preordain's scry wins games (part of that may be clairvoyance). Removed; patch in scratch `scry-prune-rejected.patch`.
- **The breakpoint-cache walk was already fixed** in the landed engine (`efda79b167`); the profile was of an earlier build.
  Rewrite dropped. What remains in Gods: `MTG_DISCARD_SET_FOLD` rebuilt its list on every call (memoised in `163305d3ca`, -2%) and
  `MTG_BP_CACHE_KEEP_CURRENT` (off: -17% instructions, same play). All-deck on/off panel queued (`kp0/kp1`).
- **`MTG_ENUM_CHARGE` at W=64/256 is no fix**: at least one unit per enumeration, so both rates act alike; 0 faster / 4 slower
  of 940 and more CPU. Runaway Hinata games do expensive work that no charge covers; being profiled (`h3g1w*.data`).

Bucket bottoming, confounded (interim): Buyback net -5 turns/200 in each format and 2.3x faster; Coin Flip net +5/115, 1.6x.

Landed `c0b6a5fd4d`: Windows CI fix (two libstdc++-only capacity witnesses in `test_land_scry_storage.cpp`). CI run 53077640230.

Curses tie-break: 116 better / 63 worse, net -82 turns of 12,000; keep the default ON. PW lock window 1 vs 2: 1 / 1 of 200, no
difference (USER's call; unchanged). Still owed: Curses `verify_deck.py` and its play sweep.

## 2027-01-01 04:55 — suite speed: cause found, PGO next

**Why smoke is slow.** Smoke CPU on this box: 129 min (Dec 6, 275 rows, PGO) -> 188 (Dec 11, PGO) -> 356 (Dec 24, Release) ->
526 (Dec 28) -> 657 (Jan 1, 353 rows). History tool: scratch `hist.py`. Same games (`ver_el8.json`, same digest), one thread,
on a FULLY LOADED box: Dec 6 PGO 45G cycles, Dec 5 Release 86G, now Release 135G; idle box, now Release 51G. 67% of cycles under
load are front-end stalls (47% idle). So: (1) PGO is worth ~1.9x under load (measured on the December engine only); (2) the
engine is ~1.45x slower per step since Dec 5, spread over hundreds of small functions plus twice the state copying
(text 22 -> 28.5 MB, GameState 1800 -> 2112 bytes); (3) ~160 CPU-min is bottoming in decks without a keep table.
No gain: large pages for text; `MTG_BP_CACHE_KEEP_CURRENT=0` (smoke 657 -> 657 min, 353 digests equal; the 26% panel gain was
Grozoth starving the pool). Small gain: `src/core/ColdDiagnostics.h` force-included (cold fprintf/fputs/getenv), 3-7% under
load, same digest; worktree `colddiag-20270101-claude`, uncommitted, needs a CMake hook.

**Regression** (timed from 03:54 with builds alongside) was past 53 min and waiting on Hinata seed 3003 gi 102 = `--seed 3105
--game-index 102`: ~90 min alone by default, 57 with the cache rule off, 41 with a 2 GB plan cache, all T6 at 680,248 units.
It alone can hold the tier over the limit. Profile THIS game next (the earlier profile was another game under a charge).

**Committed, not landed**, `wip/bucket-optin-20270101-claude` @ `1d86bc1f53`: Donate K17 table, discard-set memo, Buyback bucket
bottoming default ON, cache rule default OFF, Coin Flip land fix (hand cards are name-only placeholders: every land ranked 300
instead of 860, in live discards too; bottoming tests 4/4). Do not edit src there while the PGO build runs.

**Card-type fixes** (~40 sites, many decks' rules): `wip/handtype-20270101-claude` @ `95a574b5f9`, handoff
`logs/handtype/handoff.md`; 16/19 tests pass, an agent is repairing the tests and then runs the old/new comparison.

Queued on locks: card-type build -> PGO build (`build-pgo.log`, -> `mtg-7pgo`); regression -> card-type comparison / Coin
bottoming rerun (`coin3.*`, 400 deals a format; order not guaranteed). Then: smoke timed with PGO, including build time; decide
how the tiers use it; land one batch; Flicker and other drafts need USER review. No suite row cuts proposed yet.
Windows CI green on `c0b6a5fd4d`.

## 2027-01-01 05:15: regression breakdown (run still going), and next work

Regression passed 60 min with 180 of 576 rows done: 1,668 CPU-min so far (45 min x 32 threads is 1,440 in total).
Tool: `build/scratch/claude-suitespeed/regbreak.py` (rerun when it ends).
* **Bottoming by trial games: 432 CPU-min (26%)**: Flicker 168, Donate 44, Recursion 42, Coin Flip 41, Buyback 31,
  Panglacial 26, Cipher 22, Firebreathing 21, Modern Auras 15. Donate's table and Buyback's rule (both ready) remove 75.
* **Budget-0 backstop rows: 157 CPU-min, designed for 5.** Games already recorded in GT as abandoned at 2M units
  (Hinata, Cyclone, Donate, Melira, Creature Giving) cost about 94 of it. Row changes go to the USER first.
* By deck: Flicker 201, Hinata 166, Creature Giving 104, Five Colour 99, Donate 90, Cantrips 82, Coin Flip 81.

Running: regression (box lock); PGO build waits for it; card-type A/B (agent a0e51255063787a6c; its 19 tests pass) and
Coin Flip bottoming rerun queued on the box lock; Flicker + Panglacial drafted rules being built default OFF by an agent
in worktree `colddiag-20270101-claude`, which also carries the CMake hook for `ColdDiagnostics.h`.

## 2027-01-01 05:10: USER PRIORITY, the Cantrips scry regression

USER: the Cantrips landing "made the search try every scry choice as a separate cast and it messed up the performance
for a number of decks." Confirmed. `25402952e` removed the burn-only limit on cast-scry twins, so each Preordain became 5
casts in Hinata, Niv, Donate and Worldfire. Root cause and fix: `wip/h102-fix-20261228` (`logs/h102/report.md`), never landed.
* Cherry-picked here as `4e19946567` (`MTG_CAST_SCRY_OPT_IN`, a provider opts in; only Cantrips does), on top of the
  `wip/bucket-optin` speed commits. NOT BUILT. This worktree is now the landing batch.
* First sample (`scry_ab`): the fix needs 0.47-0.55x units, but costs turns: Hinata +4/200 (se 0.021/game), Donate +14/160
  (se 0.030), Niv +23/200 (se 0.028). Rejecting it for ALL decks on that was wrong; decide per deck.
* Running: `scry2.json` on fresh seeds (`scry2.py` reads it; `all` pools both). Stuffy identical; Worldfire -2 in 400 at 0.9x.
* If a deck really gains from searching the scry: opt it in, and move the choice to a plan-level fan like Ponder's
  (`AppendSubdecisionAxes`, ponder block), which does not multiply the subset walk (the 90-minute Hinata gi102 cost).
* Regression timing run died at 68 min on the 12 GB memory cap (rc=137), with Hinata gi102 still in flight.
* `gods-pbs-20261231` waits for this batch before landing (Gods: 0.60x search work, neutral quality).

## 2027-01-01 06:00: scry fix decided per deck and built

Table and decision: `docs/design/searched-scry-disposition.md`, last section. Hinata / Worldfire / Stuffy off; Donate, Niv, Cantrips
opted in. Build `mtg-land1` (rc 0, `mtg-cast-scry-test` 4/4). Hinata gi102: T5, 163,618 units, digest b13668255bdb1fc6 = pre-Cantrips.
* Coin Flip bottoming with the fixed land rule: pooled +13 turns / 800 games (se ~0.018/game), about half the time. Stays OFF
  (bar is net <= 0); numbers go to the USER with the CF-1..7 draft.
* Cost bar side effect to report: Hinata is the 0.65x yardstick and is now ~2x faster. Recorded ratio vs the slow Hinata:
  Cantrips 0.533 (about 1.1 after). Decks gated since 12-26 need a fresh `suite_gate.py --cost`. Report only, USER decides.
* Running: timed smoke (`claude-suitespeed/smoke-land1.log`). Next: timed regression, PGO rebuild + timing, queue, land.
* Card-type A/B stopped twice for higher priorities; rerun after regression (`claude-handtype/m2.json`, mtg-3 vs mtg-new).
* Flicker/Panglacial rules: agent acdc20143ace8106f building in `colddiag-20270101-claude`, measures on the box lock after.


## 2027-01-01 07:45: LANDING IN PROGRESS (this session holds the push lease)

Landing worktree HEAD `e01cef2f00`, rebased on `f3844bdbf5`, built (`claude-suitespeed/mtg-land2`), focused tests pass. Batch: scry opt-in
(`MTG_CAST_SCRY_OPT_IN`), Donate K17 table, Buyback bucket bottoming ON, Coin Flip land read, bp-cache default OFF, discard-set
memo, `ColdDiagnostics.h`. **DO NOT edit or commit src here while the tiers run.**
* Running: `push_queue.py hold -- landval.sh` = `regression.sh --both`, log `claude-suitespeed/land-both.log`.
* Then: review changed rows (expected only Hinata, Donate, Buyback, Coin Flip, Worldfire), accept BOTH tiers, `check_gt_logs.py`,
  commit GT, `push_queue.py land`, watch Windows CI. `gods-pbs-20261231` waits for this landing.
* First smoke on the pre-rebase batch: 657 -> 539 CPU-min, 1154 s batch (19m14s); +6 min per-game audit only when rows change.
* Buyback (`bb3.py`): real draws visible +26/300 std, +10/200 2HG; hidden -3/300, -1/200; half the time. Ships.
* PGO of the same source: worktree `bucket-optin` (detached), `build-pgo.log` -> `mtg-2pgo`. Then time smoke with it, incl. build cost.
* **Flicker + Panglacial drafts built, default OFF** (`wip/colddiag-20270101-claude` @ `3bbdbbd2dd`; results in the draft doc and
  `logs/flicker-buckets/result.txt`). Net turns / 100 mulligan games, visible | hidden draws: Flicker +24 | -5, 2HG +20 | -3;
  Panglacial +39 | -14, 2HG +29 | -19; about 46-149 s -> 3-11 s per game. ASKED THE USER: turn both on for bottoming (recommend yes)?
  Raise Debt / Thragtusk (recommend no)?
* After landing: PGO timing, card-type A/B rerun, backstop row proposal to the USER (157 CPU-min vs 5 designed), cost re-gate of
  decks added since 12-26 against the faster Hinata (report only), then PW / Triple.

# Landing checkpoint 2027-01-01 09:10 UTC (append to decks-landing-claude-20261231.md at landing)
S=build/scratch/claude-suitespeed, F=build/scratch/claude-flicker (PRIMARY). Landing worktree HEAD e01cef2f00; push lease HELD since 08:42.
- Combined tiers died at the 13 GB cap after 74 min (30 Extra Turns games at once); 308 rows kept ($S/part1), other 621 run with --resume, 22 threads ($S/part2). All 929 rows in: 885 identical, 44 changed, only hinata/donate/buyback/coinflip/worldfire. CPU 530 min smoke, 1,440 regression (bottoming 115 + 341). $S/cmpall.py.
- RUNNING bt2932ysa: $S/landval2.sh = regression.sh --both with MTG_BIN=$S/mtg-replay (replays recorded rows iff the manifest is identical; the rest runs on mtg-land2) -> $S/land-final.log. Side stages rc 0.
  AFTER --accept: logs/snapshots/{smoke,regression}-baseline will be the replay script: replace with the real $S/mtg-land2 (harness_install_bin), keep .meta.
- Donate d5 s30301 (b0) now 3/3 abandoned: gi2 is the keep table's different hand (without the table: GT digest in 16 s). Accept with a one-line note; tell USER in the backstop proposal.
- RUNNING bw27weomc: $S/rec_now.sh, 58 slower Hinata/Worldfire games at d5 b300 and d8 b300 -> $S/rec.log; list $S/slower.json.
- Hinata without scry twins: about +0.03 turns/game over 900 games (told USER).
- USER rulings today: use the USER's own Panglacial buckets (origin/shrines-land), not the agent draft; prune scry (Niv: rule alone = drop SearchesNonBurnCastScry, next batch; Donate: needs a better rule first, bring a draft with numbers); Flicker order (verbatim in discard-bucket-drafts-*.md).
- NEXT BATCH branch wip/colddiag-20270101-claude (worktree colddiag-20270101-claude): Panglacial port, Flicker order, both default ON. mtg built = $S/mtg-next1. Panglacial tests 28/28; Flicker 8/9, the ninth was a test bug (KlArms braces -> parens, UNCOMMITTED), rebuilding in b0az76akt.
- QUEUED byd3wxflv: $F/run2.sh user1.json -> $F/user1/ (1,816 games, arms B/Bc/Ac + As/Acs checks). Merge with recorded A/Ac of $F/full (drop its old B/Bc) then $F/an.py. Bar (USER): no significant loss with draws hidden.
- PGO training failed at 6 GB (gen_coinflip gi7, gen_grozoth gi4 in bottoming >1 h); rerun on next batch without those games.

## 09:15 UTC
- Recovery: 38/58 slower Hinata/Worldfire rows do not recover at d5/d8 b300; all 58 match old GT digests with MTG_CAST_SCRY_OPT_IN=0 (attr.log). Cause = scry prune only. Accept note: build/scratch/claude-suitespeed/accept_note.txt.
- Flicker: USER's second-Birds ruling built in (colddiag worktree, UNCOMMITTED until tests pass), engine mtg-next2, comparison requeued (run3.sh -> claude-flicker/user1).
- On landing report end: accept both tiers with the note, swap snapshot baselines to mtg-land2, check_gt_logs, refs check, commit, land.
# Checkpoint 2027-01-01 11:15 UTC (append to decks-landing-claude-20261231.md at the next landing)
S=build/scratch/claude-suitespeed, F=build/scratch/claude-flicker (PRIMARY).
- LANDED 5b5ec3ee07 (speed batch; Windows CI passed) and 6467931b9a (Flicker order, Panglacial buckets, Niv scry prune, PGO training fix; smoke 353/353). Push queue empty.
- Hidden-draw results: docs/design/discard-bucket-drafts-panglacial-flicker-grozoth.md. All 58 + 93 slower games match old GT with the switches off.
- Suite, quiet box: both tiers 65.5 min wall, 59 min games, 1,772 CPU-min (smoke 476, regression 1,296 incl. backstop 73; bottoming 203). Smoke alone 16m06s games.
- NEXT BRANCH wip/keeporders-20270101-claude, worktree triple-land-scry-lazy-20261231-codex: Firebreathing keep order (USER's reorder), both flags default ON. Build+tests = $S/firebuild.sh -> $S/mtg-fire, log $S/firebuild.log, tests $S/firetest.log.
- RUNNING: thread test $S/thr/run.sh (32/16/24/8 threads, mtg-land3, $S/thr/*.log). THEN launch $F/firechain.sh (prepass + A/B/Ac/Bc, prints the table) if the tests passed; then PGO in colddiag worktree: MTG_RSS_CAP_GB=10 PGO_FRACTION=0.05 PGO_THREADS=20 PGO_COMPILE_JOBS=3 ./build.sh pgo, compare digests, time smoke.
- Slow games: same game alone vs in the tier 2.3-3.9x slower (h63 59->228 s, h102 117->331, x52 124->304, c59 411->955). Hinata: uncounted enumeration/payability, WalkOrchardDomain >=14% in gi102, though the USER ruled Orchard never searched in goldfish (12-18): find out why, bring numbers. Extra Turns / Coin Flip: mana payment. Profiles $S/prof/report.txt. 191 games over 1 min = 434 CPU-min. An overrun guard lets a decision use 25x its budget (kOverrunBudgetMult).
- Other costs: references 38 CPU-min (Kitty 18, one game 307 s); scenarios 7; per-game audit 3.9 min wall and unit compile 1.8 min wall not overlapped with the games: overlap them.
- USER 2027-01-01: may cut game counts later "if absolutely necessary"; other ideas first.
- OPEN USER questions: Cipher draft (first cipher spell before Tower? Stolen Identity above Last Thoughts at six mana?); Firebreathing: Rage before second threat, second threat below Bolt?; Flicker: "missing" colour = no source at all?; Flicker keep rule: one land + Birds now or wait for the mulligan profile (recommend wait).

## 2027-01-01 12:00 UTC
- Branch wip/keeporders-20270101-claude @ 2d713d1a1c (pushed): Firebreathing order (ramp combination, spare Myriad/Lens, Lens over Bauble at 4+ Mountains), profile cache cap 3 -> 128, audit replays 8 at a time, regression unit stage beside the games.
- Firebreathing hidden draws (200 games): std -0.275 (se .050), 2HG -0.155 (.051); visible +0.080 / +0.160; CPU/game 16.5 -> 1.6, 37.8 -> 5.1 s. PASSES the USER bar: adopt.
- Threads: 8/16/24/32 = 71/53/52/54 s, same results. Four 8-thread processes cost the same CPU: SMT, not in-process contention. Leave 32.
- Hinata h102: list derivation 81 of 106 s; 12,952 derivations, 5,653 keys, ~1,000 boards; path fold (plan_casts) only 29% of the visits, the rest is exact physical-card keying (soundness). Little in x52, none in c59.
- Queued on claude-box.lock (order not guaranteed): PGO build + timing (bquz1xxe3, pgo.sh -> pgo.log), listing-share census (btrgtg5wd -> thr/share.*), validation tiers (bjo5dpdlp, val4.sh -> val4.log, val4.audit.*). CI watch bzgpefg8h.
- Do not edit or commit src/test in the triple worktree until val4 finishes.
- Next: review val4, accept GT, land the batch; PGO verdict; census verdict on the Hinata work.

## 12:48 UTC
- Cipher keep order reviewed by the USER and built (keeporders branch `d4e232f4bf`, 17/17 keep-order cases). Chain `claude-suitespeed/ciphthenval.sh`: comparison (`claude-flicker/ciph/`), then both tiers (`val4.log`).
- PGO, clean timing of 900 games: 41.7 s -> 30.6 s wall, CPU 847 -> 509 s, same results; build 2,970 s, 24 min of it two Coin Flip training games (bottom trials now off in training). Not the default for tiers.
- Listing census over 900 games: 11.4% of CPU, 88% of lists unique -> Hinata list reuse DROPPED.
- Firebreathing Rage vs second threat (USER: "You can play around with that"; depends on the first threat): branch `wip/firerage-20270101-claude` in colddiag (uncommitted switch `MTG_FIREBREATHING_THREAT_FIRST`), run `claude-flicker/rage/chain.sh` once `ragebuild.sh` prints RAGE_OK.
- Push queue head: another session (`shrines-int`); our landing will rebase over it.

## 12:56 UTC (before compaction)
- USER rulings: Flicker "missing" colour = *"we are missing enough colours on the field to cast a creature in the deck even if we leverage all of our mana sources"*; Flicker keep rule (1 land + Birds) WAITS for the mulligan profile; Firebreathing Rage vs second threat *"depends on what our first threat is. If the first threat is a strong firebreather then Temur Battle Rage has potential to save us a turn... You can play around with that."*
- Tasks: `beuh16xgk` = Cipher comparison then val4 (both tiers, triple worktree @ d4e232f4bf: no src/test edits there); `bidx0qd19` = `claude-flicker/rage/chain.sh` (box lock); `bzdn1o9ii` = `flickbuild.sh` in colddiag (commits the Rage switch on `wip/firerage-20270101-claude`, applies `flickpatch.py` uncommitted, builds, tests -> `mtg-flick2`, FLICK_OK); `bzgpefg8h` = Windows CI run 53130174798.
- Next: on FLICK_OK commit the Flicker rule, run `claude-flicker/col/chain.sh` (R = old rule, T = USER's; slower games + how often it triggers). If good, cherry-pick onto keeporders after val4 ends and re-run Flicker's rows (`--deck=`). Rage: read `an.py` split by first threat, propose a rule.

## 13:07 UTC
- CIPHER COMPARISON DONE (`claude-flicker/ciph/`, order d4e232f4bf; + = slower). Hidden draws n=200: std 32 faster/33 slower +0.025 (se .049), 2HG 34/41 +0.070 (se .060) -> no significant loss, meets the USER's adopt bar. Visible draws n=100: +0.440 (.074) / +0.510 (.070), the trials' lookahead. Kept hands n=200: std -0.030 (.021), 2HG 0.000 (.019). CPU/mulligan game 29.8->2.8 s std, 33.8->3.2 s 2HG.
- To look at, worst in BOTH formats with hidden draws: gi241 (5>8, 5>8), gi280 (6>9, 6>9); also gi530 (6>9, 6>8), gi468 2HG 5>9.
- val4 tiers started 12:55:33 (builds at 6 jobs in colddiag run beside them: the wall time reads slightly high). Rage comparison waits behind them.

## 13:20 UTC — Cipher order only breaks even; cause = Ponder
- USER: "it shouldn't be slower with draws hidden. That is a bit concerning." / "If we see results like that I recommend iterating a bit to understand why we are losing out." / "Ideally we would be able to win there even if we lose to the final mulligan profile." => new bar for a bucket order: BEAT the trial games with hidden draws.
- USER (overnight): "I'll let you continue with this autonomously overnight. Feel free to rebaseline the overnight or run a mulligan profile if you run out of work."
- Found (scratch claude-flicker/{losers,ponder,rest}.py): rule bottoms Ponder where trials keep it: n=109 (55 distinct hands) +0.39 turns (se .10); all other hands n=291 -0.08 (se .04).
- Running: suitespeed/pondbuild.sh (colddiag worktree: commits Flicker rule, adds A/B flags MTG_CIPHER_PONDER_A/_B) then claude-flicker/pond/chain.sh: A trial games, R current, P1 Ponder before first creature, P2 after it, P3 after first cipher; old 200 hands + 400 fresh per format. Adopted order must come back to the USER with numbers.
- Queued on the box lock: val4 tiers (running), rage, Flicker colour rule (col), Ponder.
- USER 13:2x: "What if we are missing one of the pieces? It should at least fill in a ponder." / "So if you have ponder it moves to fill any empty spots." / "There might be arguable cases where we want more ponders than the order allows if we are missing crucial pieces. There might be a case to replace one of our lands ... I think we'll have to do some testing on it." => arms F/F3 (MTG_CIPHER_PONDER_FILL) and L/L3 (+ MTG_CIPHER_PONDER_LAND: Ponder above the third mana when no creature / no cipher spell at all). If good, audit the other decks' orders for skipped empty buckets.
- USER: "there are a number of lands in the deck and most cantrips will hit them intentionally or unintentionally ... we are highly likely to draw a land with 2 ponders even if we try to aim for our missing pieces instead." => L/L3 now keep up to TWO Ponders above the third mana when no creature or no cipher spell; pond/gen.py adds a set of up to 150 fresh two-Ponder hands per format ("two").
- USER: "I was actually more thinking that one replaces the third land and the other replaces a missing piece. If we are missing another piece that should not be moved behind them in the order. This is more of a replacement than an insertion in the list." => L/L3 rewritten (stand_in in DiscardKeepLines.cpp): with 2+ Ponders and a piece missing, one IS the third mana, the other takes the missing piece's own place. Build = suitespeed/pondbuild2.sh; Flicker rule committed 3c20543671 (18/18 tests).

## 14:20 UTC — tiers on d4e232f4bf finished; agent on Coin Flip
- val4: 3,919 s wall (games 3,750 s; 6-job builds ran beside it); only Firebreathing + Cipher rows changed (suitespeed/rows.py). CPU 466 min smoke, 1,292 min regression: run apart ~15 and ~40 min. Bottoming 148 CPU-min: Coin Flip 51, Recursion 49, Modern Auras 21, Green Stompy 13, Grozoth 9, Last Stand 4. Audit 1 vs 8 jobs: same output, 172->62 s and 165->50 s. NOT accepted yet: waiting for the Ponder result so Cipher's rows are accepted once.
- Ponder engine built, 19/19 tests, committed in colddiag (wip/firerage-20270101-claude). Box queue: rage (running since 14:10), Flicker colour, Ponder.
- Opus agent: Coin Flip ranking (worktree coinbucket-20270101-claude, wip/coinbucket-20270101-claude, report + numbers only, nothing adopted).
- Push queue: shrines-int head, wip/maze-amulet-20270101 second; we have not joined.
- RAGE RESULT (700 first-differing hands/format): second threat first is SLOWER for every first threat (Moltensteel +0.56, Titan +0.31, Stalker +0.26, Akroma +0.25 n=24, Star Mounts +0.22; pooled both formats). Rage stays first; no split rule. Reported to USER. The switch commit d94d331fea need not land (delete the lever).
- FLICKER COLOUR RULE RESULT: 232 of 80,000 d0 games differ (0.3%); at real settings std -0.130 (se .049, 18 faster/6 slower), 2HG -0.145 (se .044, 21/5). Cherry-picked onto the landing branch; rerun Flicker rows with Cipher's.

## 15:10 UTC — Ponder result; Cipher's order shipped on the landing branch
- pond results (claude-flicker/pond, resid.py; per hand averaged over formats): L3 (fill + land stand-in + Ponder after the first cipher spell) vs trials: 400 fresh -0.054 (se .030); old 200 -0.052; two-Ponder 129 hands +0.031 (.049). vs old order -0.080 (.017), two-Ponder -0.233 (.049). Chosen, committed without switches. Still loses where a (second) Ponder is bottomed (n=81, +0.30) and when Stolen Identity is kept (n=99, +0.13): next iteration.
- Push queue joined 14:47 (waiter b0bn2pl3x). Next: suitespeed/land4build.sh, then Cipher+Flicker rows, accept, land.

## 16:50 UTC — shrines-int has held the lease since 12:39 (alive); we are 3rd, waiter b45a461q9. Running: val5now.sh (Cipher/Flicker/Firebreathing rows + flags-off attribution, outside the box lock beside Coin Flip s2's tail, cap 10), then pond2/chain.sh (Cipher round 2: I = Identity late, T = second Ponder above the payoff). Landing build LAND4_OK, d4867d94f7.

## 17:10 UTC — batch ready to land
- Rows for Cipher/Flicker/Firebreathing accepted on d4867d94f7 (both tiers); 41 slower searched games, all 41 reproduce the old digest with the new flags off (suitespeed/attr4.py). d0 net -281 turns. gt_logs consistent.
- Waiting for the push queue (3rd; shrines-int, then wip/maze-amulet). At our turn: fetch, rebase, rebuild, smoke under `hold` (template suitespeed/land3.sh, this worktree), check_gt_logs, check_references_safe on PRIMARY, land, CI watch.
- Coin Flip agent: trial games cost ~110 CPU-s per mulligan hand vs 8-16 by the ranking; finding on hidden flips pending.
## 18:20 UTC — Cipher round 2
- Shipped order vs trial games on 400 more unused hands: -0.072 (se .030); pooled with the first 400: about -0.063 (se ~.021). Identity late: -0.005 (.007) on fresh, -0.022 (.018) on 204 Identity/Ponder hands: not worth a rule. Second Ponder above the payoff: 0 games changed; it cannot trigger with seven cards (both Ponders already have a place whenever mana < 4). Both dropped; branch wip/cipher2-20270101-claude not landed.

## 21:06 UTC — third batch LANDED (Firebreathing/Cipher/Flicker keep orders, audit + profile-cache speed); smoke 353/353, our decks' regression 20/20 after rebase.

## State for compaction (after the 21:05 UTC landing)
- Landed: 533d16c726 on phase-1-2-deck-analyzer. CI run 53199575975 (Windows) watched by bdscq50rh -> suitespeed/ci-land5.log.
- Coin Flip agent ae1d2e453ea92d4f8 (251K context: should hand off or finish): V2 order on wip/coinbucket-20270101-claude, MTG_COIN_BUCKETS_V2 default OFF. Interim: -0.051 (se .023) vs trial games with flips hidden, 1,200 hands pooled (some may be tuning hands: get fresh-only numbers); MTG_CONFOUND_BOTTOM3 does not hide coin flips, the peek is worth 0.063 (se .022). Needs USER approval of the full order + CF-1..7 before default ON.
- Recursion agent a6754b25d358d6f84 (236K context): wip/recbottom-20270101-claude, MTG_RECURSION_BUCKET_BOTTOM default OFF; one-card bottoms beat trials on the tuning probe; two-card probe running. USER reviews the order.
- Next for me: clean standalone timing of smoke, then regression, on an empty box (targets ~12 / ~35 min; limits 15 / 45); then Modern Auras (21 CPU-min), Green Stompy (13), Grozoth (9) bottoming; payment cost in Extra Turns / Coin Flip; other decks' orders audited for skipped empty buckets. Filler if out of work (USER ok): overnight rebaseline first, then a mulligan profile.

## 22:50 UTC 01-01
- USER: "We should probably also do this for Blood Sun and get it into the suite if possible." Plan: bottom by B14 buckets (existing MTG_BLOODSUN_BUCKET_DISCARD, USER 2026-11-22) vs trial games w/ hidden draws; same-run cost vs Hinata (<=0.65x excl bottoming); restore rows from 2bbac47e2e (small entry set), 15/45 min suite limits. Report numbers to USER before any default ON.
- Branch wip/auras-stompy-bottom-20270101-claude (colddiag worktree, uncommitted until built): MODERN_AURAS_*, GREEN_STOMPY_*, BLOODSUN_BUCKET_BOTTOM switches, all default OFF. Build task bt0vyx8xh -> claude-suitespeed/mtg-bottoms.
- Scratch claude-auras/: mulls.json (hands), p1 = every one-card bottom x 4 reshuffles x 2 formats, 120 hands per deck (ma/gs/bs), engine mtg-land; score orders offline like claude-recbottom/score.py.

## 00:00 UTC 01-02
- USER: "If you recommend changes to the buckets feel free to show them side by side and I'll rule on them." Also: exception for Blood Sun planned IF still faster than Hinata; early same-run probe (80 games each, heuristic bottoms, busy box): wall 0.26x, CPU 0.32x, units 1.98x (Hinata's value leaf undercharges units). Needs default (wall) mode on an empty box with the buckets on.
- CI for the third landing PASSED (run 53199575975).
- p1 probe (120 one-card hands/deck, every bottom x 4 reshuffles x 2 formats; claude-auras/score.py, lose.py, bsproto.py, marg.py, marg2.py, gsproto.py). Gap to noisy best: Modern Auras approved buckets 0.044; Green Stompy draft 0.190 -> 2nd version ~0.105 (-0.084 se .020, tuning hands); Blood Sun B14 0.561 -> colour fix 0.325 (-0.236 se .080), + Emrakul for 2nd drop card a further -0.055 (.023).
- Cause in Blood Sun: B14 code counted a Lotus in hand as a red/black source before Blood Sun. Switches MTG_BLOODSUN_KEEP_COLOUR, MTG_BLOODSUN_KEEP_EMRAKUL, MTG_GREEN_STOMPY_V2 (all OFF, uncommitted in colddiag until built).
- Running: task bxfqy1nkd = go2.sh: build -> claude-auras/ab (150 fresh hands/deck x 2 formats, A = trial games, hidden draws; arms in ab.py). Then side-by-side orders to USER. Coin Flip s6 on the box since 23:53, Recursion working+fresh runs queued.

## 2027-01-02 02:15 UTC: CORRECTION to the 00:00 entry (Blood Sun cause)
The "Lotus in hand counts as a colour source" cause is WRONG (that fix changed 0 of 120 hands). Real cause, a CODE
defect, not a gap in the USER's buckets: their B14 ruling already says "Lands prioritizing the mana for blood sun and/or
grim tutor". CleanupDiscardCandidates computed that priority, then gave all kept lands rank 3 and broke the tie with the
generic order, so the only red source could go first.
Compiled full order vs B14 code, 120 scored hands: F -0.232 (.080), F2 (one Emrakul over 2nd drop card) -0.278 (.082);
Green Stompy G2 vs G -0.081 (.020). Check passed; 150-fresh-hand comparison vs trial games (2,700 games) queued on the
box lock behind Coin Flip s6 (task bfff52ucg).

## 2027-01-02 ~02:50 UTC: suite shrink (USER)
USER: "We'll have to fix Cantrips and yes, I think I would rather pull it for now." / "I think we'll need a slight shrink of
the number of games ... across the board or at least for a number of different decks." / "But I don't want to heavily cut any
one deck." / "(unless they are like Cantrips and need to be pulled pending more optimization work)" / "We should probably be
retesting them on a notable set" / "I would rather have the choice be based on the speed of the deck in general."
- Cantrips pulled: d34d3e56dc on wip/suite-shrink-20270102-claude (landing worktree), pushed, NOT landed; needs full smoke.
- Retest on FRESH seeds (not suite seeds): build/scratch/claude-suitespeed/retest (go.sh, an.py; 300 1v1 + 150 2HG each of
  Hinata, Coin Flip, Gods, Cantrips, Five Colour, Extra Turns; Grozoth 60 + 30), queued on the box lock. Decide pulls of
  Coin Flip / Gods / others from that, not from suite rows. USER decides.
- Cut options modelled: claude-suitespeed/shrink2.py. Coin Flip + Gods pulled: smoke -10%, regression uncut -> ~11.8 / ~33 min
  (estimates). Both kept: smoke -20%, regression -10% -> ~12.0 / ~33.7.
- Then: Cantrips over-budget decisions = next speed target; clean smoke + regression timing on an empty box before landing.
- USER 01-02: never drop single slow games; "we can switch the set of seeds if we have an unusual number of them." Compare suite rows with the fresh retest, list rows to move (next block, fixed in advance), show USER first.

## 2027-01-02 02:50 UTC status
Coin Flip s6 DONE (7,200 games); its agent ae1d2e45 is analysing. Recursion n1 running under the box lock, then (any order) f1, my ab (bfff52ucg) and the cost retest (bf3wz81dh). Cantrips speed agent launched: worktree cantrips-perf-20270102-claude, scratch claude-cantrips-perf. Push queue head still shrines-int; we have not joined.

## 2027-01-02 ~02:55 UTC: Coin Flip order FINAL, awaiting USER ruling
wip/coinbucket-20270101-claude 8c566f5dfc, MTG_COIN_BUCKETS_V2 default OFF. 800 untouched hands vs trial games: -0.055 (.024) draws+flips
hidden, -0.036 (.027) draws only. vs the live ranking, 2,000 hands: 410 bottoms change. Groups (draws+flips hidden): old sheds
Stitch/Fiery/Yusri/Thumb, new sheds a land: 105 hands, 26 faster/5 slower, net -34 turns. CAUSE: CoinCleanupRanking's keep_luck never
checks that Chance Encounter is IN HAND, so it protects a 4th land (830) for a card we do not hold (code defect vs USER 12-10 ruling).
Yusri kept: 85 hands, 21/4, -0.306 (.092). Thumb shed: 96 hands, 16/4, -0.198 (.069). Land-for-land by colour: 119 hands, 5/2, ~0.
On yes: default ON + ShipsBucketBottoming for Coin Flip + unit tests, smoke/regression. Bottoming per mulligan game 103->12 s std, 138->20 s 2HG.

## 2027-01-02 ~03:30 UTC: bottoming orders vs trial games, 150 FRESH hands per deck (claude-auras/ab, abread.py), draws hidden
- Blood Sun F (USER buckets, colour lands fixed) -0.237 (.087), 41 faster/22 slower; F2 (+Emrakul over 2nd drop) -0.267 (.084); F2 vs F
  -0.030 (.028); old B14 code -0.103 (.098). CPU/mulligan game 91.7 -> 10.2 s. -> bring to USER for ruling.
- Modern Auras USER buckets as is: -0.050 (.031), 24/14; CPU 34.1 -> 2.7 s. -> recommend ON.
- Green Stompy G2 +0.003 (.036): a tie; std +0.060. Draft G +0.080 (.044). ITERATING: Stampede right after the 2nd threat (probe -0.026
  (.013), 7/1). Trial arm G3 via MTG_GREEN_STOMPY_RAMP under V2; go4.sh -> gs2 (500 untouched hands, A/G2/G3). If it wins fold into V2, drop trial flags.
- Retest (claude-suitespeed/retest) running since 03:19.
- 03:38: Blood Sun spare 2nd Sun -> first to go (built mtg-v5; test sun2_old/sun2_new, 90 two-Sun hands, go5.sh). Cantrips agent interim: 3 tail games CPU 0.61x / units 0.70x, same wins; truncation fix alone 0.63x; twin fold unproven; 2 unit tests fail. Asked USER: adopt Coin Flip V2, Modern Auras buckets, Blood Sun F.

## 2027-01-02 ~03:58 UTC: deck speed retest (fresh seeds) 2,697 of 2,790 games; rc=137 = own 17 GB cap (Grozoth pile-up at the end)
CPU vs Hinata, no bottoming, 90% range. 1v1 / 2HG: Cantrips 2.84 (2.1-3.9) / 2.26 (1.5-3.7); Coin Flip 1.33 (.86-1.9) / 1.79 (.98-3.1);
Gods 1.18 (.85-1.7) / 1.44 (.91-2.4); Extra Turns .50 (.36-.68) / 1.05 (.65-1.8); Five Colour .43 (.30-.60) / 1.31 (.85-2.1).
Missing 93 (Coin Flip 8, Extra Turns 7, Cantrips 1, Grozoth 77) likely slow -> those understated; rerunning on 12 threads (go2.sh -> out2, appended to out).
Suite rows clearly unlucky vs fresh: hinata_regression_d5_s3003 1.96x, extraturns_regression_d5_s3003 2.10x, gods2hg_smoke 4.05x (10 games),
gods_smoke 3.81x (10 games, chance .008). Lucky: coinflip2hg rows .14x/.27x. Proposal: pull Coin Flip + Gods; switch seeds of Hinata + Extra Turns s3003. USER decides.
Green Stompy Stampede check passed (-0.023), gs2 queued on the box lock.
- 04:05: spare-2nd-Blood-Sun fix is a WASH: 90 two-Sun hands +0.006 (.044), 39 changed, 7 faster/8 slower. My premise (2nd copy does nothing) was WRONG: it draws a card on entering. Ask nothing; keep USER rule "1 Blood Sun".

## 2027-01-02 ~04:20 UTC: USER APPROVED: "Sounds good. Let's take your recommendations. The only one I'm less sure about is switching the seeds on the Hinata slow row. Do we have any data on how unusual that row is?"
=> ON: Coin Flip V2 (discard + bottom), Modern Auras existing buckets for bottoming, Blood Sun KEEP_LINES (discard + bottom). Pull Coin Flip + Gods
(all tiers). Extra Turns s3003: switch seeds IF still slow with the last games (b456rr68x). Hinata s3003: NOT approved; measuring (retest/goh.sh, han.py:
the row, s2002, 6 x 150 fresh). Integrating on wip/suite-shrink-20270102-claude (landing worktree): cherry-pick coinbucket top 3 + colddiag top 4.

## 2027-01-02 ~04:35 UTC: integration state (before compaction)
Landing worktree, wip/suite-shrink-20270102-claude: Cantrips rows out; cherry-picked Blood Sun/Stompy/Auras + Coin Flip; approved orders turned ON;
WIP commit NOT COMPILED. NEXT, in order:
1. Tests: test_discard_keep_lines.cpp: kCoin.bottom -> COIN_BUCKET_BOTTOM; rewrite "Coin Flip V2: default OFF ..." (now ON; =0 restores
   CoinCleanupRanking); add Blood Sun (name list, colour land kept, spare 2nd Sun first) + Modern Auras bottoming (no trial games).
   test_bloodsun_perf.cpp B14 cases: re-derive under the new order.
2. Pull Coin Flip + Gods from ALL tiers (same script pattern as Cantrips: rows, backstops, DECK_FILE/PROF, GT, .wins, job_cost); notes in their ledgers
   with restore commit 533d16c726. Keep Blood Sun out until its cost is measured.
3. Smoke -10% searched games (shrink2.py mk(.9,0)); regression uncut. Extra Turns s3003 seeds switch only if b456rr68x confirms; Hinata row only
   after USER sees han.py output (bskm5nyjc).
4. Green Stompy: gs2 (bv90uttlt) -> if G3 beats trials, bring the side-by-side to USER; its switches stay OFF (MTG_GREEN_STOMPY_RAMP is a trial alias).
5. ./build.sh, keep-line + bloodsun unit tests, smoke, regression of moved decks (modernauras), accept, join queue, land, watch CI.
6. Blood Sun vs Hinata wall cost on an EMPTY box -> suite re-entry / USER exception.
Background: bv90uttlt (gs2), b456rr68x (93 speed games), bskm5nyjc (Hinata row), agents a84faff31e3f124a9 (Cantrips speed), a6754b25d358d6f84 (Recursion f1).

## 2027-01-02 ~04:45 UTC: Coin Flip + Gods SPEED work goes to another machine (USER: "I would like another agent (on another machine) to take Coin Flip and Gods leaving Cantrips to this machine.")
Handoff pushed: branch wip/coinflip-gods-speed-20270102-claude, docs/design/coin-flip-gods-speed-handoff-20270102.md. We still land the Coin Flip order and the suite removal of both.
Cantrips agent: its two changes cause a unit-test failure (seed 83002, bottoming 2); cause unknown; adopt nothing from 6af15d7021 yet.

## 2027-01-02 ~05:00 UTC
6e4b9cb481 (pushed) on wip/suite-shrink-20270102-claude: tests updated, Coin Flip + Gods out of all tiers, searched smoke rows -10% (17,725 -> 15,880 games; GT NOT yet accepted), Blood Sun board fix (Lotus = 3 mana; big lands first once colours covered, Sun out).
Build berv80pgw (b7.sh: mtg, mtg-analyze, mtg-test) -> then t7.sh (focused units) -> smoke + regression under the box lock. Smoke rows that only got shorter must match the old .wins game by game (prefix).
Extra Turns s3003 seeds and Hinata row: waiting on b456rr68x / bskm5nyjc, both behind the box lock.
- Cantrips agent: MTG_PREP_TRUNC_EXACT stored wins all replay (0 mismatches, 4 games; stored no-wins unchecked). OLDER shared bug: the sim cache key holds library card NAMES, but a mid-game shuffle orders by card NUMBER, so two boards can share one entry. Fix MTG_SIMKEY_SHUFFLE_IDS (off while measured; any deck that shuffles mid-game may move). Possibly related: the open cantrips d0 seed 2036 gi34 job-position bug.
- Cantrips 450 fresh games, CPU vs off: truncation fix 0.83x / 0.84x (1v1/2HG), 2 faster 0 slower; + twin fold 0.74x / 0.82x, 7 faster 1 slower. Leaves it ~2x Hinata (bar 0.65x). Typical (median) games barely change: next agent works on ordinary turns. wip/cantrips-perf 5bcae8c9e8 = card-number keys, NEVER compiled. Handoff: logs/cantrips-perf/handoff.md (its worktree).
- mtg built OK from 6e4b9cb481; mtg-test building; val7.sh (smoke + modernauras regression) queued on the box lock; compare with prefix7.py <wins dir>.
- 05:00: first Cantrips speed agent stopped at its handoff. Twin fold alone breaks the bottoming test (not the truncation fix). New agent launched from the handoff: twin fold OFF, make truncation fix + shuffle-id key landable, then whole-window memo, then median-game profile. Other machine's handoff corrected (wip/coinflip-gods-speed-20270102-claude).
- 05:05: unit tests for 6e4b9cb481 pass (u7.sh: keepline 30, bottoming 4, deck files 301). val7.sh next on the box lock after the 93 speed games.
- Green Stompy gs2 DONE (500 untouched hands x 2 formats, draws hidden): new order + Stampede line (G3) vs trial games -0.040 (se .018), 90 faster/65 slower; without the Stampede line -0.025 (.019); Stampede line itself -0.015 (.005), 13/1. CPU 10.2 -> 1.1 s. AWAITING USER RULING (side-by-side in the message). On yes: fold Stampede into V2, delete trial flags, default ON discard+bottom.
- 05:10: 93 speed games: 80 done, rc=137 again (Grozoth hits its 17 GB cap: no verdict for it). Extra Turns s3003 confirmed slow (1.78x fresh, chance 0) -> row moved to seed 3153. Final CPU ratios vs Hinata 1v1/2HG: Cantrips 2.98/2.26, Coin Flip 1.36/2.14, Gods 1.18/1.44, Extra Turns .58/1.14, Five Colour .43/1.31. val8.sh = smoke + regression of modernauras + extraturns. Hinata row check running since 05:01:44.
- 05:20: Cantrips agent 2 stopped (278K, no results). 2c25baf7a7: twin fold OFF, shuffle-id key gated by deck text (OFF), rollout verify counters, window memo (OFF); never built by it. MAIN session runs build + handoff steps 1-4 (claude-cantrips-perf/step1.sh); then `full.sh mtg-n2 sample` (22 decks x 60); then a NEW agent from logs/cantrips-perf/handoff.md with the results (not before).
- 05:45 Cantrips 2c25baf7a7 built (mtg-n2, ut-n2): 123/123 cantrips unit tests. CACHE BUG CONFIRMED: leaf-verify 314 of 58,749 win hits wrong (all key collisions), 0 of 69,035 with MTG_SIMKEY_SHUFFLE_IDS. Truncation fix: rollout-game-cache no-wins 0 bad of 700, wins 1 (collision); leaf-table stale no-wins 20 vs 18 off, one seed (97610002), cause open. Running: step2.sh (no-wins with key on, gi34 repro rep34.py, memo verify), full2 (22 decks x 60 + 5 tail games x B/X/XK/XKM) queued on the box lock.
- HINATA ROW: 15.8 s vs 10.0 pool in ONE run (1.58x, chance 1/290; 5 games >120 s vs ~1). Recommended to USER: leave it. Default = leave.
- 05:50 RECURSION DONE, AWAITING USER RULING: 9b318d075f on wip/recbottom-20270101-claude (MTG_RECURSION_BUCKET_BOTTOM OFF; doc docs/design/bottom-order-draft-recursion.md on that branch). 400 untouched hands, draws hidden: -0.121 (se .025); std -0.133, 2hg -0.110; CPU 40->3.7 s std, 74.6->7.2 2HG. Cleanup discard unchanged. Q: approve + ON? Looting ahead of Reunion ok? No saved Recursion references exist.
- Cantrips: with the key fix on, truncation fix has 0 bad stored results (4 games); gi34 no longer reproduces; window memo NOT sound (469/210,630 boards differ). Agent 3 launched: split the two shared fixes onto wip/cachekey-20270102-claude (from 533d16c726), then fix the memo.
- val8.sh (smoke, then regression modernauras+extraturns) started 05:46:12.
- 05:55 wip/cachekey-20270102-claude pushed: ca0daaa2d3 (truncation fix + counters), e43276c482 (shuffle-id key, default ON). Syntax-checked only. NOT to land before full2 (22 other decks). Watch: unit tests with unstamped hand-made states count as "can shuffle". Memo cause candidate: karoo_deferred missing from the key.
- 06:25 PUSH LEASE HELD (HEAD since 06:13). Shrines landed (origin a9b63d9b00). Rebased as ONE commit b89fc0fb00 on wip/suite-shrink-20270102-claude (old history: local branch backup/suite-shrink-prerebase-20270102 = origin wip 281f8fff5b). Running land9.sh under `push_queue hold` (build, then smoke) task bmda53mm1. Then: prefix compare vs origin GT (not 533d16c726), accept, `push_queue.py land`, watch CI.
- val8: smoke 899 s wall with a compile beside it, 348 CPU-min (was 466) => ~12 min alone. Only Modern Auras play moved in 105,570 games.
- Extra Turns: new block 3153 cost 11.4 s/game, same as 3003 (11.5): NOT unusual, row put BACK. 300 fresh games understate the deck's tail; its true ratio vs Hinata is nearer 0.8x than 0.58x. TELL USER.
- Window memo cause confirmed: held-back bounceland (karoo_deferred) missing from the key; fix e7f044e393 being verified.

## 2027-01-02 06:25 UTC
- Landing b89fc0fb00 on a9b63d9b00 (Shrines): lease held since 06:13, build then smoke (land9.sh).
- full2 read: card numbers in the simulation key change 0 of 1,320 games over 22 decks, CPU +1.6%.
- The "[library-ids]" warning in Slivers, Burn and Galadriel was a false alarm: the simulated opponent's fetch land
  shuffles the OPPONENT's library. The warning now watches our own library only. Shared fixes are on
  wip/cachekey-20270102-claude (b7b176ca4b), rebased on the landing; build, unit tests and tiers still to do.
- Cantrips window memo: e7f044e393's narrower key is being built and verified (step4.sh 4).

## 2027-01-02 06:45 UTC
- Landing smoke OK: 106,599 games compared with a9b63d9b00, only Modern Auras moved; accepted; re-running its regression rows, then `land`.
- Cantrips window memo DROPPED (not landed): e7f044e393 still shows board mismatches on fresh games (vf_4.err) and saves only ~4% CPU.
- Order audit: claude-auras/order-audit-20270102.md. Confirmed: hand cards are name-only, so Curses / Planeswalkers / Extra Turns orders never
  see a land in hand. Agents A and B fix on wip/orderfix-{a,b}-20270102-claude (brief claude-auras/fix-brief.md); A/B measurement is mine.
- Next on the quiet box: claude-bloodsun/run.sh (Blood Sun vs Hinata, then clean regression timing).

## 2027-01-02 07:40 UTC
- LANDED 6776e24ecc (suite shrink + approved orders), CI run 53262201517.
- Blood Sun vs Hinata, 800 games one batch, quiet box: wall 0.77x (1v1) / 0.79x (2HG); CPU 0.80x, 90% 0.65-0.97. Over 0.65x, faster than
  Hinata: USER's exception call, asked.
- Clean regression: 40m56s wall (batch 40m22s, 1,113 CPU-min). 267 games over 30 s = 362 CPU-min. Two Worldfire games changed play at the same
  score (d5 s3003, d3 s30401): inherited from the Shrines landing (payment rules), which accepted only scoped rows; accept at next landing.
- Several slow games cost 1,300-2,500 us/unit (normal ~100): uncharged work. Maze's End d0 s2002 gi384 = 193 s at depth 0. Profiles:
  build/scratch/claude-slowgames/.
- Agents A (type reads) and B (per-deck faults) have code committed, builds running one after the other.

## 2027-01-02 08:40 UTC
- Fresh-seed real CPU per game vs Hinata (140 games each, 6776e24ecc, shipped settings): Grozoth 7.84x (+91 s bottoming; default cache), Shrines 3.65x,
  Snow .81, Melira .67, Donate .59, Niv .59, Five Colour .58, Cyclone .56, Maze's End .53, Recursion .43 (+9.6 s bottoming), others <=.28.
  Shrines passed its gate on 50 suite seeds only; repeating on 300 fresh seeds (claude-slowgames/shr).
- linepay agent on wip/linepay-perf-20270102-claude: identity batch running.

## 2027-01-02 09:45 UTC (before compaction)
- CI for 6776e24ecc PASSED on Windows. Shared tip is now e4143cbedb (other session's mana / cast-order batch).
- Order fixes: agents A and B finished. Combined branch wip/orders-land-20270102-claude in worktree orderfix-b-20270102-claude (958edfb30a, rebased on
  e4143cbedb; shared fixes + A without its mana commit + B). Build + 4 unit sets: claude-orderfix/l1.sh, task bi0wgwteg -> L1_DONE, mtg-l1.
- A/B over 35 decks (old base 6776e24ecc): base done; x1 = all fixes, x2 = x1 + mana commit 0464d093ca; task b71n79vkt prints both cmp tables
  (claude-orderfix/ab/cmp.py). Watch Dragons and Zombies (+27% search work). Drop or repair any deck that is net slower; then smoke + regression, accept,
  land. The guard refuses tiers while ManaPayment.cpp:10945/13667 and SpellEffects.cpp:4802 are raw: take the mana commit, or mark them
  `zone-read-ok: <why>`.
- Payment checker: agent a5a916fb9b6949d96, wip/linepay-perf-20270102-claude 752179ffac (v6), identity batch running.
- Shrines on 300 fresh seeds: 1.54x Hinata CPU (90% 1.11-2.10), 2.2x over all 440; median 3.1 s vs 3.9 s, rare 3-5 min games.
- USER questions open: Blood Sun exception (0.77x/0.79x wall); pull Shrines (recommend yes), Grozoth after a 2 GiB-cache retest; Recursion bottoms ON (yes);
  Looting before Reunion (keep); Green Stompy order ON (yes); Hinata row seeds (leave); World War Hulk's bucket; Modern Auras only enabler vs extra Coronet;
  second legends dead in Five Colour, Spirits, Firebreathing, Minotaur, Dragons?; Curses bottom-1 example: Mountain or Birds (code: Birds, revision 1);
  Curses wipe clock re-measure?; Blood Sun out: spare Scorched Ruins / Lotus land before or after a spare one-mana land?; Martyr Lifegain section 5i buckets;
  Blood Sun mulligan to five: lands before Time Warp / first land-drop card?
- Later: smaller audit items (Mirrorwing, Black Drain, Auras, Knights, Landfall, Hinata, Vampires) to a fresh agent; cost gate should use 300+ fresh games (propose).

## 2027-01-02 ~11:00 UTC
- USER asked "What are the questions for me in detail?" -> answered with 16 numbered questions (Recursion ON, Looting/Reunion, Green Stompy ON, World War Hulk, Coronet enabler, second
  legends, Blood Sun five-card hand, Blood Sun spare land, Martyr buckets, Grozoth x2, Blood Sun exception, Shrines pull, 300-game cost bar, Hinata row seeds, Curses transmute amendment,
  MTG_ENUM_CHARGE). Their reply may use those NUMBERS: 1 Recursion, 2 Looting, 3 Stompy, 4 Hulk, 5 Coronet, 6 legends, 7 BS five cards, 8 BS spare land, 9 Martyr, 10 Grozoth, 11 BS exception,
  12 Shrines, 13 300 games, 14 Hinata seeds, 15 Curses Bloodletting, 16 enum charge. Curses wipe clock = mine to re-measure, not a question.
- A/B base -> x1 (35 decks, old base): searched -68 turns / 8,300 games (68 faster, 29 slower); d0 -287 / 70,000. Curses -55 searched, CPU 0.71x. Two decks net slower, both root-caused and
  repaired in orderfix-b worktree (UNCOMMITTED until l2 passes): Cipher d0 +63 (Stolen Identity default became the artifact when a hand creature is seen; USER rule = a creature first) and
  Stuffy Doll +3 searched (scry-only Loran's Escape dropped when a reflector is only in hand). l2.sh builds + tests; re2.sh re-checks both decks (l1 vs l2). Arm x2 (mana commit) still running.

## 2027-01-02 10:55 UTC
- LANDING BRANCH is now wip/linepay-perf-20270102-claude (worktree linepay-perf-20270102-claude) = orders-land + Cipher/Stuffy repairs (d700fee9e1) + payment checker (126 jobs identical, CPU -14%)
  + its pre-tap skip at every budget (can move budgeted play: tiers decide). Built as claude-orderfix/mtg-l3; unit tests 13 + 224 pass. Backup of the pre-rebase linepay branch: backup/linepay-prerebase-20270102.
- Waiting: x2 (mana commit 0464d093ca) table in task b71n79vkt, then re2.sh (task barb74biq). Then mana commit in or `zone-read-ok` on ManaPayment.cpp:10945/13667, SpellEffects.cpp:4802; join queue;
  rebase onto wip/cantrips-order-20270101's landing (queue head since 10:20: mana fixes incl. Cipher); smoke + full regression; land.

## 2027-01-02 ~11:10 UTC (before compaction)
- USER on question 1 (Recursion bottoms): "Is this not using my discard buckets? You are testing 1v1?" -> answered: separate order, both formats; it moved Fateful Showdown to the end, Looting over
  Reunion, one cycler early, Buried Alive later, none of it tested against the USER's keep buckets. USER: "I would try to make the changes more surgical and beyond that only make adjustments
  that are backed up by data." / "Obviously not throwing our recurring creatures back into the library makes sense and I'm in favour of that." / "But the rest of the changes don't clearly add
  anything." / "(unless you can back them up with data)". => baseline = USER keep buckets (K1 Buried Alive, K2 Showdown + Reunion, K3 four mana, K5 to six) + recurring creatures kept. Each other change
  alone, kept only with clear data; list EVERY difference. Questions 1 and 2 are WITHDRAWN until then. Same rule applies to the other drafts (Green Stompy Q3 etc.). Memory saved.
- Recursion run: task bnv030jop = claude-recbottom/u1.sh (build, then run u1 on the 400 hands of f2; u1read.py prints S = USER strict, M = USER + first two mana ahead, vs A trial games and N agent
  draft). TRIAL CODE, uncommitted, in worktree recbottom-20270101-claude (MTG_RECURSION_BUCKET_BOTTOM = 2 / 3). Next: single-change arms (Looting over Reunion; whole-hand cycler after the fourth
  mana; a recurring creature earlier) on the 600 older hands (mulls.json), confirm on new hands.
- Curses wipe clock re-measured (4,000 games, claude-orderfix/cw): N=3 +0.027 (.007) worse, N=5/6 identical to 4; 2HG N=4/6/7 no better than 5. KEEP 4 / 5. Closed, no USER question.
- Mana commit 0464d093ca: 0 of 78,300 games changed (binaries really differ); IN. Guard passes.
- Cipher repair confirmed (d0 -63, searched -1). Stuffy Doll repair restricted to searched decisions; vs old engine -7 d0, -2 searched, 0 slower.
- LANDING BRANCH wip/linepay-perf-20270102-claude @ 49d8ba8701 (pushed), on e4143cbedb. Full regression running: claude-orderfix/reg1.sh -> reg1.log, REG1_DONE (after the Recursion run, box lock). Do NOT edit
  src/test/decks or rebase in worktree linepay-perf-20270102-claude while it runs. It gives the new regression wall time (was 40m56s, goal ~35).
- Push queue: we are number 1, behind wip/cantrips-order-20270101 (head since 10:20; mana fixes incl. Cipher, Wild Pair, Lotus Bloom); gods-return-20270102 is behind us. Waiter task bjtcyq03y.
  At our turn: rebase, build, smoke + regression of what moved, accept (expect the order-fix decks + 2 inherited Worldfire games), fold checkpoint sections after 06:25 into the repo doc, land, CI watch.
- USER questions still open: 3-16 of the numbered list (see ~11:00 entry).

## 11:15 UTC 01-02 Recursion bottoms: the USER's buckets measured
- 400 fresh mulligan hands x std + 2HG, vs trial games: USER keep buckets + recurring creatures kept -0.066 (.027) [std -0.100, 2HG -0.033]; agent draft -0.121 (.025). Draft ahead of USER buckets by 0.055 (.014), 49 hands to 20.
- "First two mana ahead" = 0 hands changed at 5+ cards kept (only matters after 3 mulligans): DROPPED.
- Running (task bo1ha8au0): each remaining change alone on the USER baseline (L Looting over Reunion, W whole-hand cycler after 4th mana, R recurring creature before cyclers, T recurring creature before mana 3-4), 1,207 hands; d0 prefilter v0 then searched v1. Scripts build/scratch/claude-recbottom/{v0gen,v1gen,v1read,v1patch}.py. Trial code uncommitted in recbottom-20270101-claude.
- Landing branch 49d8ba8701 full regression running since 11:10 (claude-orderfix/reg1.log). Queue: number 1 behind cantrips-order.
- 11:30: single changes on 1,207 hands: L -0.02(.08)/50 hands, W -0.10(.07)/66, R/T 0.00(.07)/144 -> none clears. Draft's lead decomposed: whole-hand cycler (Defiance/Showdown) bottomed INSTEAD of a recurring creature (Defiance<-Horror -0.50 (.09)). New candidates P (1st recurring creature ahead of the whole-hand cycler, 32), Q (Reliquary Tower behind it, 64), X (two small cyclers satisfy K2, 128), combos + N on the other 807 hands: w0/w1 in claude-recbottom (v2patch.py).
- Landing: first regression aborted on ONE unit test (Triple Triad budget test expected a reported cut on a completed walk; our d4ea1d88e2 fixed that). Test corrected = 1829017c2b (pushed). Regression restarted 11:27 (task br9j771c1, reg1.log).

## 11:45 UTC 01-02 USER rulings on questions 2-4 (VERBATIM)
- Q2 (Looting / Reunion): "This is in line with the other discussion. Both Looting and Reunion require 2 cards to throw, so there is no difference there. The only difference is 1 mana vs 2. Maybe we could keep Looting above if we are likely to play a bounceland and not be able to cast our 2-drop or arguably if we are lacking in other action and will likely need the flashback. Otherwise Reunion is often better because we draw an extra card." -> Reunion first (the USER's buckets); test the two conditions one at a time.
- Q3 (Green Stompy): "Can you show me the whole bucketing original and new next to each other?" -> shown; single-change tests from the December draft owed.
- Q4 (World War Hulk): "That makes sense. Hulk is an enabler like Natural order, but likely still worse since dropping a creature from your deck is usually better. The only time it would be better is if we have a good set of things in hand including Ghalta." -> enabler bucket behind Natural Order; ahead only with Ghalta + other good creatures in hand; protects one big creature. TO BUILD after the landing.
  -> CODE WRITTEN (uncommitted, unbuilt) in worktree orders2-20270102-claude, branch wip/orders2-20270102-claude (on 3a745ec748): MTG_STOMPY_HULK_BUCKET + tests in test_order_fixes.cpp; build after smoke, then A/B d0 + searched on Stompy Surprise.
- LANDING: our turn came 11:34; rebased onto d5b674269a = 3a745ec748 (one conflict, Lotus Bloom as a payer source + our doomed-pre-tap cap, both kept). build/unit/smoke/regression = claude-orderfix/land2.sh, task b3vd6vil8 (holds the lease until ~13:34).
- 11:55 w1 (807 independent hands) vs USER buckets, per affected hand: P (1st recurring creature ahead of Showdown/Defiance) -0.103 (.061)/97; Q (Reliquary Tower behind it) -0.167 (.105)/36; P+Q -0.141 (.055)/110; X +0.033 (.077)/45 DROPPED; whole draft N -0.050 (.043)/201. CONFIRM P, Q, PQ + the USER's Looting exceptions (B bounceland + <=2 other lands, A no other action) on 15,000 new openings: y0 (d0 prefilter) -> y1.json -> `bash run.sh y1 mtg-y 1; python3 y1read.py` AFTER the landing tiers.

## 11:58 UTC 01-02 USER rulings on questions 5-6 (VERBATIM)
- Q5 (Modern Auras): "Honestly, we should keep an aura that enables Daybreak Coronet over the first Coronet in most situations. Maybe if the aura is very weak we should not, but keeping a potentially useless card is relatively risky. If it is 2 coronets that makes it even more obvious."
- Q6 (second legends): "Duplicate planeswalkers always have some small benefit in multiples, but they are also relatively easy to cut whenever we need space. So this means that Jared has some small benefit. For example you can always create an extra 3/3 and maybe use his counter placing ability to add 10 power to the board. Those are solid lines so he is by no means completely dead as a duplicate. Nicol Bolas can activate another ability leading to a quicker lock so that is marginally useful in goldfishing. (much more useful in 1v1, but still not a typical 8 mana play) Cosmic Spider-Man, Geist, Neheb are not useful in multiples. Sethron is marginally useful because he creates a token when entering, but not the most amazing 5 mana play. Atsushi has an ability when dying that triggers that is somewhat useful. Inferno is useless in multiples, whereas Lathliss creates a 5/5, which is weak but at least does something. So the overall trend is that most are useless or weak. There are more of them that do something than you might expect, though."
  -> DEAD 2nd copy: Cosmic Spider-Man, Geist of Saint Traft, Neheb, Inferno of the Star Mounts. WEAK (first of the live cards to go, not dead): Jared, Nicol Bolas, Sethron, Atsushi, Lathliss. Akroma (Firebreathing) not mentioned. Build on wip/orders2-20270102-claude.
- 12:00: worktree orders2-20270102-claude (uncommitted, UNBUILT): MTG_STOMPY_HULK_BUCKET, MTG_SECOND_LEGEND_BUCKET (secondlegend: dead Spider-Man/Geist/Neheb/Inferno, weak Jared/Bolas/Atsushi/Lathliss; Sethron already priced by Minotaur's copies-ahead mana), MTG_MODERN_AURAS_CORONET_ENABLER (1 always, 2 = lone Coronet stays ahead of Keen Sense/Spirit Link), Green Stompy V2 as bits (2,4,8,16,32,64). Tests in test_order_fixes.cpp (target mtg-orderfix-test). Build after smoke; then A/B.
- 12:02 USER on second legends (VERBATIM): "Honestly, Jared is probably the most useful as a duplicate because the -3 is pretty strong and his +1 can enable it. Likely Lathliss comes in second and Atsushi in third. As a side note, though, Inferno is not useless with Lathliss in play. We sometimes need to consider lines like that. Overall, though, these plays are mostly good when we have nothing else all that effective to use our mana for. Aside from perhaps Jared they generally would not replace other effective plays."
  -> coded (orders2): Jared = LATE (behind the other live threats), weak order Inferno-with-payoff < Atsushi < Lathliss; a second Inferno is weak (not dead) with a Dragon-entry payoff in play. SEARCH GAP fixed: DuplicateEntryOrDeathHasUpside ignored dragon_ping_on_enter (Scourge of Valkas / Dragon Tempest), so a second legendary Dragon beside one was never offered.
  -> OWED: Atsushi's modal death trigger is unmodelled ("unreachable": FALSE, the legend rule kills a second copy; {R}{R} with Incubator -> three Treasures). Implement (both modes) + correct docs/design/analysis-Dragons.md deferral item 2.
  -> ASK: second Akroma (Firebreathing) left a normal threat (face-down 2/2).

## 12:04 UTC 01-02 STATE AT COMPACTION
- LANDING: lease held since 11:34 (max ~13:34). Branch wip/linepay-perf-20270102-claude @ 3a745ec748 (rebased on d5b674269a; units 1,263 pass). Task b3vd6vil8 = land2.sh under `push_queue.py hold`: smoke (since 11:52:48, clean box) -> smoke2.log / SMOKE2_DONE, then regression -> reg2.log / REG2_DONE (claude-orderfix). Waiter byg8fy98y reports smoke. Do NOT edit/commit in the linepay worktree until REG2_DONE. Then: review slower games (d8 b0), accept (order-fix decks + 2 Worldfire games d5 s3003, d3 s30401 gi0), check_gt_logs, check_references_safe on PRIMARY, fold checkpoint sections after "06:25 UTC" into docs/design/decks-landing-claude-20261231.md, `push_queue.py land`, CI watch.
- AFTER the landing tiers: (1) Recursion confirmation: in claude-recbottom `bash run.sh y1 mtg-y 1` (4,528 games, ~15 min; y1.json ready, 4,230 new hands) then `python3 y1read.py` (arms P, Q, PQ, B bounceland Looting, A no-action Looting vs S = USER buckets). (2) build orders2 worktree (mtg, mtg-analyze, mtg-orderfix-test), run tests, A/B each: Stompy Surprise (STOMPY_HULK_BUCKET), 5C/Spirits/Minotaur/Dragons/Firebreathing (SECOND_LEGEND_BUCKET), Modern Auras (CORONET_ENABLER 0/1/2), Green Stompy V2 bits 2/4/8/16/32/8+64 alone. (3) Atsushi death trigger.

## 12:25 UTC 2027-01-02 — second Jared
- USER (verbatim): "Yeah, the second Jared really is not bad at all. The first Jared can create a 3/3 and then if you play a second Jared next turn you can create a 3/3 first and then pump both to 8/8s attacking with one of them that turn and both the next for lethal. That is actually a pretty good line. I don't think any of the other cards are anywhere near that level."
- orders2: second Jared LIVE at his own rank (MTG_SECOND_LEGEND_BUCKET=2 = behind other threats, A/B arm); MTG_FIVECOLOUR_LEGEND_KEEP (default on) keeps the fresh Jared in playouts/d0. Scenarios fivecolour_second_jared_two_kavu (T7, 29 damage possible) and fivecolour_one_jared_control (T8). Unbuilt.
- Smoke of 3a745ec748: 817 s total, 294/345 unchanged; searched 6 slower / 12 faster, d0 76 / 215. d8 b0: flicker gi50, stuffy gi20, gi27 recover; curses gi14, gi32 do NOT (cause being looked at). Regression running since ~12:07.
- USER on Jared (verbatim): "Well, I'm hoping you can win before turn 7 with that line as well because of acceleration." / "Oh, fair enough. That is true. The second Jared doesn't add as much as might be hoped if you can just pump your 1 Kavu twice." / "To be fair, you could also -3 with both Jareds as well, though." / "Though that may not often get you earlier lethal unless you had a threat on board already."
- Scenario results: at 20 life one Jared (T3/T4/T5: -3 twice on one Kavu, 21) wins the same turn as two; 30 life: two win a turn earlier with accel (T5 v T6, T6 v T7) and with Archangel in play. So A/B MTG_SECOND_LEGEND_BUCKET 1 (Jared own rank) v 2 (behind other threats), standard AND 2HG, keep the better.
- Curses gi14 (std + 2HG), gi32: bottoming now keeps 2-3 lands where it kept 1 (placeholder fix). Curses net over A/B: -55 turns. Accept.
- Atsushi death trigger: agent, worktree atsushi-20270102-claude, branch wip/atsushi-20270102-claude off f9dbf70e76.
- USER (verbatim): "For example birds -> Faeburrow elder -> Jared +1 -> New Jared and both -3 + attack with Faeburrow would be a lethal case. There are likely also cases with Mana Cannons which brings up another use of casting duplicate legends, even Cosmic Spider-Man has a use in that situation."
- FOUND: plans cast first, board loyalty abilities after -> a second walker's cast lost the old copy's ability (both -3 unfindable). Fix MTG_WALKER_TWIN_AFTER_ACT (default on, every deck). Second Spider-Man beside Mana Cannons was never offered -> DuplicateCastHasUpside reads Cannons; he is Weak, not Dead, with a Cannons in play. 3 scenarios. Unbuilt; A/B o2/o2a.json, o2g.json via o2/go2.sh after REG2_DONE.
- Atsushi agent handed off (254K tokens); its 2 commits cherry-picked onto orders2 (a693f8427e), reviewed by eye; MTG_DIES_CHOICE default on. Dragons A/B arms off/on/dies.

## 12:55 UTC 2027-01-02 — landing of 3a745ec748
- Smoke 13 min 37 s (6 slower / 12 faster searched). Regression 38 min 50 s (11 slower / 30 faster searched, 76 / 221 depth 0), 966 scenarios and 1,176 references pass.
- d8 b0: every slower game recovers except Curses hands whose bottom changed (a land kept for a spell) and Curses 2HG s2002 gi3 (still running at the landing).

## 12:50 UTC 2027-01-02 — LANDED 66276e984 (order fixes, bottoming, payment checker)
- Next: orders2 (a693f8427e) building via o2/go.sh, then o2a/o2g A/B; Recursion y1 after. CI watch in background.

## 13:10 UTC 2027-01-02 — Recursion confirmed; orders2 built
- Recursion y1 (4,230 NEW mulligan hands, draws hidden, std + 2HG, turns per affected hand vs USER buckets): P (first recurring creature ahead of the whole-hand cycler) -0.138 (.025)/520; Q (Reliquary Tower behind the first recurring creature) -0.233 (.035)/247; both -0.179 (.022)/627 = -0.027 per mulligan hand. Looting with Carnarium -0.019 (.061)/80 and Looting without action +0.011 (.064)/47: no effect, not adopted. USER to rule on P and Q (rec yes). z1.json = P+Q vs trial games, 500 hands, queued.
- orders2 @ 231a12928d: 240/240 orderfix tests, 9 scenarios pass (both -3; Birds/Faeburrow T4; Spider-Man + Cannons; Atsushi both modes). Third Atsushi works (17 v 15 damage with Scourge). A/B o2a then o2g running since 13:03.

## 13:15 UTC 2027-01-02 STATE AT COMPACTION
- LANDED 66276e984 (smoke 13m37s, regression 38m50s). CI run 53299561282 watched by task bkwn11i0y. Push queue now with gods-return; then Cantrips-order session.
- orders2 worktree, wip/orders2-20270102-claude @ 231a12928d (pushed, built, 240/240, 9 scenarios pass): based on 3a745ec748, so REBASE onto origin before landing (the GT accept + docs commit are on origin). Do not edit decks/ or cards.json there while o2 batches run (cwd).
- Running: o2/go.sh (task b8volkrrf): o2a (one change at a time, 12 decks, std+2HG searched and d0) then o2g (Green Stompy V2 bits 2,4,8,16,32,72 on 500 unused hands) -> o2/DONE. Reader for o2a: o2/read.py (task bvsn38rc0 prints it). o2g reader: adapt claude-auras/gs2read.py (names gs_<std|2hg>_<v>_<gi>).
- Then Recursion z1 (P+Q vs trial games, 500 hands; task bg2wwsegw prints z1read.py).
- OPEN to USER: Recursion A (first recurring creature ahead of Showdown/Defiance) and B (Reliquary Tower behind it), rec yes. Looting exceptions: no benefit, leave Reunion above.
- After A/B: review slower games d8 b0, decide Jared own rank (1) v late (2), redo Jared tables with both -3 findable, smoke+regression, land. Atsushi: viewer prompt, decision audit, coverage check, reference replay not run yet.

## 2027-01-02 13:30 UTC: Recursion, USER rulings on the bottom order
USER (verbatim): *"Ideally we probably would keep even two recurring creatures prioritizing keeping Squee or Master of Death to put above
Krovikans. I would like to see how it fits in the full order with your change. Also, this should only apply for bottoming not for discard
where we do want to discard our recurring creatures."* and *"Technically Buried Alive takes a recurring spot in the starting hand."*
-> two recurring places, Buried Alive fills one; bottoming only (discard buckets untouched).
Trial in `wip/recbottom-20270101-claude` (uncommitted until built): MTG_RECURSION_BUCKET_BOTTOM = 2 + mask; 96 = A+B; 8 = second creature ahead of
the whole-hand cycler only without Buried Alive (=106, the USER's version); 16 = with it too (=114); 4 = second is a Krovikan when it can be (110).
Scratch claude-recbottom: x0 (d0 bottoms), x1 (searched, x1read.py), z2 (A+B and the USER's version against trial games, z2read.py; replaces z1). Binary mtg-x.
USER added: *"You need the three buckets Recurring, land and draw/discard cards."* -> the 104/106/110/114 masks above were dropped unbuilt. Now
MTG_RECURSION_BUCKET_BOTTOM = 112 (recurring 1 [Buried Alive > Squee > Master > Krovikan], draw/discard 1 [Reunion > Looting > Showdown > Defiance > Cavalier],
mana to 4, recurring 2, draw/discard 2, mana to 6), 113 = recurring 2 ahead of the 4th mana, 114 = draw/discard 2 ahead of recurring 2,
116 = recurring 2 prefers Krovikan; compared with 98 (A+B) in x1 and, 98 and 112, with trial games in z2. Markers X1READY, X1DONE.
USER: "We should definitely not prioritize all 4 lands over other effects." -> 112 now = 3 mana, recurring 2, draw/discard 2, then mana 4-6; +1 two mana before recurring 2; +8 control (4 mana first).
USER: "Particularly as the draw/discard itself tends to draw lands." -> arms vs 98 in x1: 112; 113 (rec 2 before the 3rd mana); 114 (draw 2 before rec 2); 115 (both second cards before the 3rd mana); 116 (112 with the USER's K3 land order: fetches last, my trial had them first); 120 control (4 mana first).
USER: *"If we are tight on land looting is indeed better in the first draw/discard spot. Your idea seems pretty good, but we might want 1 or 2 lands before the other two buckets jump in. We don't often go to 2, but holding Buried Alive and Reunion with no lands seems pretty weak."* / *"Maybe 1 land and try to keep looting."*
-> FINAL 112: land 1; draw/discard 1 (Looting first when the hand has < 3 mana, else Reunion); recurring 1; Sol Ring + mana to 3; recurring 2; draw/discard 2; mana 4; mana 5-6. 113/114/115/116 as above; 120 = control, Reunion first even when tight (the "4 mana first" control is gone).
USER: *"For Recurring 2 Krovikan is totally fine if we already have a Squee or such. It is probably better than Master of Death particularly in that case."*
-> recurring 2 = Squee > Krovikan > Master once a Squee/Master is kept, else Squee > Master > Krovikan (Buried Alive alone is not counted as cover). 127 = control, Master ahead. x1read.py also compares every arm with 112 (T).
USER: *"Tight on land for me is more about whether we can cast Reunion on curve. If we have 2 lands that can cast it on turn 2 I would keep it first."*
-> tight = not (a red non-Carnarium land AND (a second non-Carnarium land OR Sol Ring)). Replaces the "< 3 mana" reading.
USER (confirms the rule, no change): *"If we have one mountain and a bounceland I would keep looting."* / *"Basically the Reunion is a stronger early play to get us out of a potentially light hand by drawing the extra card. Beyond the bounceland situation the deck doesn't do much on T2 either. But Faithless Looting is still a good alternative if the Reunion doesn't work out."*

## 13:26 UTC: USER: *"Please continue autonomously overnight."*
Running: o2 chain (b8volkrrf), Recursion x0 -> x1 (bz0abyskw) -> z2 (bbqybfx93), o2a table (bvsn38rc0), Windows CI (bkwn11i0y). Next: o2g reader, Atsushi leftovers, then rebase + land orders2.

## 13:58 UTC: o2a read (300 searched + 4,000 d0 games per arm and format)
Dragons Atsushi trigger: searched 17 faster / 0 slower (net -18), d0 23/2 (net -23). Walker twin after ability (every walker deck): d0 net -24 over 9 decks, searched only Planeswalkers 2 faster 1 slower of 60.
Jared own rank vs late: identical outcomes (0 in 8,600) -> keep own rank (the USER's view). Hulk, Spirits: no outcome change. Minotaur d0 -4. Firebreathing d0 +1.
Coronet rule: d0 2HG +8 (1 faster, 7 slower), std searched +1 -> all through BOTTOMING, none through discards. Testing on fresh hands: o2/cor0 (d0 finder), then searched.
Cantrips perf agent (4th) running from its handoff.

## Green Stompy one change at a time (o2g, 500 new mulligan hands, both formats, draws hidden, turns per hand vs the base order)
second accelerant before first threat (2) -0.027 (.008) | Greaves right after the first threat, for a threat of 3+ mana (4) -0.033 (.008) | threat ranking with Primalcrux low (8) -0.016 (.006)
leftovers order (16) +0.001 | Stampede line (32) -0.009 (.007) | ranking with Primalcrux second (72) -0.005 (.003). -> keep 2, 4, 8 (=14). Confirming on ~1,200 fresh hands + trial games: claude-auras/gs3*, gs3read.py.

## 14:35 UTC: Recursion x1 (4,230 hands, searched, both formats, draws hidden; turns per AFFECTED hand)
The USER's order as ruled (112) vs A+B: **-0.083 (.028)** on 503 hands. Variants against 112: rec 2 before 3rd mana +0.121 (.080)/87; draw 2 before rec 2 +0.112 (.039)/236; both second cards before 3rd mana +0.067 (.032)/404;
Reunion always first +0.120 (.066)/71 (so the USER's Looting rule helps); Master ahead of Krovikan 0.000/30; the USER's land order +0.045 (.041)/220, split: Carnarium 3rd land -0.017/121, fetch bottomed ahead of a basic +0.145 (.063)/76.
Testing fetch-first on fresh hands (f0, fx1; 116 vs 126). z2 = 98 and 112 against trial games.

## 14:42 UTC: Coronet rule (cor1, 674 hands, searched, draws hidden): always-on is +0.097 (.018) slower: one Coronet in hand +0.183 (.023)/413, two or more -0.038 (.029)/261; arm 2 (weak Auras excepted) no better.
Default changed to arm 3 (two or more Coronets in hand only) in orders2 (built next, then measured as arm 3 on the same hands). OPEN USER QUESTION: agree that a LONE Coronet stays ahead of the other Aura? (rec yes)
std searched gi256 (one Coronet) does not recover at d8 b0 under arm 1; arm 3 removes the case.

## 15:05 UTC: joined the push queue with orders2 (behind Lotus Bloom, Gods). Green Stompy gs3 (1,200 fresh hands, both formats)
2+4 vs base -0.047 (.008); adding 8: -0.016 (.005); all three (=14) vs base -0.062 (.009). vs trial games: base +0.053 (.014), 14 -0.010 (.012) = TIE, CPU 1.1 s vs 10.4 s a game. Iterating: gs3why.py (cards bottomed differently).

## 15:55 UTC: Recursion z2, 500 hands vs TRIAL GAMES: the USER's order (112) **-0.103 (.022)** (std -0.086, 2HG -0.120), CPU 41.9 -> 3.8 s, 2HG 76.7 -> 7.4 s. ADOPTED default ON.
Ported clean into orders2 (uncommitted while building: o2/build4.log, mtg-o4; tests in test_discard_keep_lines.cpp; doc docs/design/bottom-order-recursion.md with @LANDTEXT@/@FETCHROW@ placeholders and the land list in
BottomShedOrder `single_lands` to settle from fx1 = fetch-first vs the USER's fetch-last). Then commit, smoke, regression, land. cor2 = Coronet two+ arm queued; gs3why = Green Stompy losses queued.
## 16:02 UTC: fx1 (fresh): fetches first vs the USER's fetch last -0.125 (.032)/392 -> adopted (single_lands already has it); Carnarium at the USER's place. Doc filled in. TELL THE USER.
## 16:10 UTC: Green Stompy gs3why: order 14 loses to trial games where it bottoms Overwhelming Stampede (vs 3rd/4th Forest +0.28/29, vs Primalcrux +0.27/15). gs4 = 14 vs 46 (=14+32, Stampede line) vs trial games on ~1,200 fresh hands; gs4read.py.
