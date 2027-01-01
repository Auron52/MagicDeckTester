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
