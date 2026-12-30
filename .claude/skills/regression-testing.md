# Regression Testing Skill

Authoritative guide for running the simulator's regression suite, reading its
results, updating ground truth, and A/B-testing changes. Read this before
running any regression, changing the test matrix, adding a deck to the suite, or
rebaselining ground truth.

> **The one rule that keeps getting skipped:** never `--accept` (or commit new
> ground truth) on the basis of an aggregate fingerprint or a plausible
> *explanation* of why it moved. Every ordinary `regression.sh <mode>` run
> auto-prints the per-game audit at the end so the evidence is in front of you (see
> **"Before `--accept`: analyze every changed game"** below). The audit **reports,
> it does not block** — the accept decision is a **human judgement on the NET
> loss-penalized delta** (avg win turn with an unwon game scored `max_turns+1`).
> Review ALL searched-depth (d>0) SLOWER games; a couple of d0 examples suffice. An
> explanation is not a measurement — and for slower games the measurement is
> generated for you by `test/classify_turn_later.sh <mode>`.
>
> **Depth priority (USER 2026-11-11, verbatim):** *"I also am okay with some small regressions on depth 0. It is
> even possible at some point I could accept losses at depth 3 in exchange for wins at play depth. However, I would
> prefer not to do this when possible. But essentially in importance play depth > depth 3 or mulligan settings >>>
> depth 0."* So a small d0 (greedy-runner) slowdown does not block an otherwise sound change (report it); a d3 or
> mulligan-setting loss traded for a play-depth gain is the USER's call (surface it, prefer a change with neither).

The harness lives in `test/`:

| File | Role | Committed? |
|------|------|-----------|
| `regression.sh` | runs a mode, compares to ground truth, and (with `--accept`) promotes a run into ground truth. `--deck=<name>` restricts the run to one deck's cases (safe with `--accept` — updates only that deck's GT). | yes |
| `tier_cost.py` | per-deck cost of a tier from its last `batch.log` (`tier_cost.py overnight`): share, worker-h, ms/game, depth split, units share. Thread-wall, so compare shares within a run. Used to size a deck's overnight FULL set ("Sizing a deck's overnight rows") | yes |
| `regression_deck.sh` | runs ONE deck across modes (`regression_deck.sh <deck> [smoke regression overnight]`) — the per-deck counterpart; each mode still prints its audit and is accepted separately | yes |
| `audit_changed_games.py` | **the pre-`--accept` report you must read**: per-game SLOWER / faster / play-changed breakdown split by depth. Metric = loss-penalized avg, so a game going from a win to unwon is not special — it is just the maximal slowdown, folded into SLOWER. REPORT-ONLY (always exits 0); auto-run by `regression.sh` on every run. The accept decision is yours, on the net delta. | yes |
| `classify_turn_later.sh` | auto-classifies each searched-depth SLOWER game (`churn` = recovers at 4x/16x budget vs `PERSISTS` = variance/real), re-running that one game — the generated form of the slowdown classification | yes |
| `explain_game.py` | old-vs-new **per-turn diff** of ONE changed game (kept-hand/draw divergence + aligned lines + classification hint). Called inline by `audit_changed_games.py` for every searched SLOWER game; also runnable standalone. Baseline = `logs/snapshots/<mode>-baseline` (saved by `--accept`) or `--old-bin`. | yes |
| `regression_cases.sh` | the test matrix (deck × depth × seed × games × budget) + deck metadata — **single source of truth** | yes |
| `regression_gt.txt` | ground truth, **aggregate**: `<deck>_<mode>_d<depth>_s<seed>=<avg_win_turn>[/<play_digest>]` (avg = mean turn-to-win, an unwon game scored `max_turns+1`, so a game going from a win to unwon shows up directly as a worse avg). The **play digest** (a per-case fold of per-game decision-stream hashes) makes a play change that keeps the same avg still FAIL — the coarse avg cannot see it. Legacy entries without a digest match on avg alone until re-accepted. | yes |
| `gt_logs/<key>.wins` | ground truth, **per-game**: one `<game_index> <win_turn> <play_digest>` line per game (`-1` = loss; digest = 16 hex chars). Committed old-side baseline for the per-game audit — `--accept` promotes it with `regression_gt.txt`. The digest column is optional to every reader, so pre-digest logs still parse. | yes |
| `TIMINGS.md` | measured per-case wall times; sizing reference for the matrix | yes |
| `viewer_protocol_check.py` | **reference reproducibility gate**, run `--strict` in **regression mode only**, CONCURRENTLY with the game batch on shared tokens (see "Where a tier's wall goes") (`VPC_ALWAYS=1` forces it in smoke/overnight, `VPC_SKIP=1` skips it): replays each saved `references/<deck>/claude_*.json` by INTENT (content-anchored picks; engine defaults for decision points the ref predates — see `docs/design/reference-intent-replay.md`). `play-drift` (a recorded human line now ends differently), `ENUM-GAP` (a plan vanished for an identical state) or `BOARD-DIVERGED` (identical hand, different board -- an upstream payment/decision diverged) FAILS the suite; `repaired` is informational (no action -- NEVER ask the user to re-save); `shuffle-dead`/`mull-drift` do not gate, but a reference that stops replaying is an AGENT's to root-cause and restore (USER 2026-10-06: *"I shouldn't need to re-save a reference. It is up to you to fix it if the reference broke."*). **`references/suboptimal/` is replayed too** (USER 2026-10-22), where an EARLIER win than recorded is `beaten` (passes), and `ref_bench.py --suboptimal --require-beat` (beside the sweep) FAILS the suite unless the search strictly beats each one; a suboptimal game with a proper reference for the same game is superseded and skipped by both (`references/suboptimal/README.md`). | yes |
| `results/<mode>.env` | last run's fingerprints (what `--accept` promotes) | no (gitignored) |
| `logs/<mode>/<key>.log` (+ `.err`) | full binary output per case | no (gitignored) |
| `logs/<mode>/wins/<key>.wins` | **this run's** per-game outcomes (same `<index> <win_turn>` format); diff against `gt_logs/<key>.wins` for the per-game audit | no (gitignored) |
| `logs/<mode>/mtg.run` | snapshot of the exact binary that produced this run (`+ .meta` records its git hash/state) | no (gitignored) |
| `regression_result_<mode>.txt` | last run's summary table | no (gitignored) |

Unit build selection is part of the tier driver: smoke compiles no C++ unit
target, regression builds and runs the six-source `mtg-regression-test` target,
and overnight builds and runs the complete `mtg-test` target -- except a `--deck=` overnight run, a deck-scoped
GT update, which builds only `mtg-regression-test` (USER 2026-12-09: *"it doesn't make sense to me that a
deck-specific overnight update has to run all of the tests"*; the periodic unfiltered overnight covers the rest). Each target is
built from current sources immediately before it runs, so a previously built
unit executable cannot be mistaken for a current test result. Ordinary
`./build.sh` builds only `mtg` and `mtg-analyze`; build `mtg-test` explicitly
when a full unit run is needed outside overnight.

> **Saved references (`references/`) are irreplaceable user work** — see CLAUDE.md's first Repository
> Convention: the viewer runs ONLY from the primary checkout, new references are committed + pushed at
> once, and `python3 scripts/check_references_safe.py` must pass before any worktree is removed
> (`scripts/safe_worktree_remove.sh`) or a session ends.

All runs are **deterministic and thread-invariant** — same seed + budget ⇒ same
result on any core count. That is what makes ground-truth comparison and A/B
testing valid. Every search run (depth > 0) uses `--lookahead-bottoming`. Build
Release first: `./build.sh` (never raw `cmake` — see CLAUDE.md; a bare `cmake` leaves
`CMAKE_BUILD_TYPE` empty and silently builds at `-O0`).

---

## The three modes

| Mode | Flag | Budget (ceiling) | MEASURED makespan | Cadence | Seeds |
|------|------|--------|--------|---------|-------|
| smoke | `--smoke` | < 15 min | ~4.5-6.5 min PGO, 6.5-11 min Release (2026-11-19, 32 cores) | frequently / before every push | 1001 |
| regression | *(default)* | < 45 min | `--both` (smoke + regression pooled): ~19 min PGO, 22-25 min Release (2026-11-19, 32 cores) | before committing | 2002, 3003 |
| overnight | `--overnight` | full sweep | 73 min game batch on 32 threads (2026-11-30, 843 jobs, 38.8 worker-h; +7 min Release, ~18 min PGO); 10 h 52 m on the 12-thread laptop (2026-11-26, 793 jobs, ~3.3x slower per worker); ~30 min PGO on 29 threads with 578 jobs (2026-11-10) | any time — see below | 4004, 5005, 6006, 7007 |

> **Deck-scoped smoke under the push-queue lease (USER 2026-12-04).** `python3 scripts/landing_scope.py`
> prints `SCOPE deck <list>` when the batch changes nothing but those decks' own files and their GT; the
> lease then runs `bash test/regression.sh --smoke --deck=<list>` instead of the full smoke (the rest of
> origin's tip was validated by the previous holder, and games are deterministic). `SCOPE full` = full
> smoke; `SCOPE none` = no smoke. The deck-local claim is checked by `python3 test/deck_scope_audit.py`
> (strace of every smoke job; exit 0 = every job reads only its own deck/profile directory). It passed
> 271/271 on 2026-12-04; run it again (under `build/.heavy.lock`, about 1.5 h on the 12-thread box) after
> any change to how the engine or the harness locates files. `--reparse` re-classifies an earlier run's
> traces without re-running.

> **The old < 8 h sizing rule was measured on a faster host and a smaller matrix; it is not a ceiling for the current full tier.**
> Measured 2026-09-26 on a
> 32-core box: the full overnight tier is **12 minutes 52 seconds** of batch makespan. Read that
> number before telling a user a tier is theirs to schedule: on 2026-09-26 an agent deferred the
> overnight as "~8 h, so that's yours to schedule rather than mine to launch", quoting this table,
> and the tier had by then gone **six days and ~100 `src/` commits** without a full rebaseline. It
> then took one coffee break. If you have a reason to think a tier is stale, just run it.

Seeds are **disjoint across modes on purpose**, so running more modes covers more
seeds. Budgets are shared across all decks — see "Adding a deck" below.

> **THE ENGINE IS PGO+LTO, AND THE TIER PICKS IT UP FOR FREE** (user, 2026-10-08: PGO+LTO *"for
> everything except maybe quick development cycles"*). `harness_bin` returns `build/PGO/mtg` whenever
> that build is FRESH — its `SRC_TREE` stamp equals `HEAD:src` **and** `src/` is clean — so **smoke
> and regression use it with no build delay when it happens to be fresh, and run `build/Release`
> otherwise**. The **overnight** tier is long enough to be worth a wait, so it calls
> `harness_pgo_ensure` and *builds* a stale PGO first (`test/regression.sh:245-248`). `MTG_PGO=0` pins
> Release; an explicit `MTG_BIN` always wins and skips the whole mechanism.
>
> **This cannot move GT, which is the only thing that matters here.** PGO/LTO change code layout,
> inlining and branch prediction only — no `-ffast-math`, no `-march` — and are measured
> byte-identical on both the rollout and play digests. So **a fingerprint produced under PGO is
> comparable to one produced under Release**, a tier does not need rebaselining because the engine
> build changed, and a digest difference across builds would be a BUG to report, never something to
> `--accept` over. The one number that is *not* comparable is the `ms` column — size and compare work
> in `units`.

```bash
bash test/regression.sh --smoke      # fast gate
bash test/regression.sh              # pre-commit
bash test/regression.sh --overnight  # deep sweep (run later, not inline)
bash test/regression.sh --smoke --regression   # (= --both) BOTH tiers, ONE pooled batch
bash test/regression.sh --both --accept        # accept both tiers' last run (one accept per tier)
```

### Where a tier's wall goes: one pooled batch, side stages on shared tokens (2026-11-14)

USER 2026-11-14: *"Regression is longer than it should be"*, the side stages *"should be a fraction at most"*,
and *"All things that can be should be combined into one batch. This even includes the possibility to run
smoke and regression full together when we intend to."* So:

* **Every stage stamps its wall.** `[stage] <name> <s>` lines go to the console live and into each tier's
  `regression_result_<mode>.txt` just above its `Result:` line ("stage wall times"). Read them; never guess
  where a tier's time went.
* **Scenario sanity runs in parallel, longest fixture first, BESIDE the batch** (`test/scenarios.sh`, `SCEN_JOBS`
  = `THREADS` or `nproc`, one shared token per fixture; output and exit code identical to the serial loop, printed
  in fixture order; per-fixture walls in `test/logs/scenario_times.tsv`). A FAIL kills the batch and aborts the
  tier, as the up-front gate did. Without the jobserver it runs up front.
* **The reference stages run CONCURRENTLY with the game batch** (regression tier, or wherever `VPC_ALWAYS=1`):
  `viewer_protocol_check.py --strict` and `ref_bench.py --suboptimal --require-beat` start before the batch and
  all three processes draw from ONE jobserver FIFO of `THREADS`/`nproc` tokens (`MTG_JOBSERVER`; a batch worker
  holds a token per game, a reference walk one per reference). Total running work never exceeds the token
  count, and whichever side still has work absorbs the tokens the other stopped using. Scheduling only:
  verdicts and digests are what the serial order produced. While the sweep holds tokens the batch heartbeat
  reads below M/M -- that is the sharing, not starvation. `SIDE_STAGES_SERIAL=1` (and any box without
  `mkfifo`) runs them after the batch, the old order.
* **The reference sweep replays through ONE persistent `--interactive` child per reference** instead of a
  fresh process per decision (which re-simulated the whole pick prefix every step, O(N^2): Kitty_Equipment
  references cost 700-1,560 s apiece and the sweep ~360 core-min, half the tier's game batch). Anything
  unusual (child death, an `Error:`, a non-extending prefix, changed side-channel argv) answers that step with
  the stateless replay, which stays the source of truth. `MTG_REPLAY_INTERACTIVE=0` restores the stateless
  chain.
* **Combined tiers** (`--smoke --regression` / `--both`): every game of every named tier in ONE batch under
  `test/logs/combined/`, then each tier gets exactly the files its own run writes (`test/logs/<mode>/batch.log`
  holds its own job lines, `wins/<key>.*` are moved into its own `wins/`, its own results env, result file and
  per-game audit). Each tier PASSes/FAILs on its own keys; the exit code is 0 only when all pass. `--accept`
  with several tier flags simply accepts each tier in turn.

  **Measured 2026-11-14 (same binary for both harnesses; the per-game units, digests and `.wins` of all 525 cells
  and the 837 reference verdict lines were byte-identical old vs new):**

  | stage | old harness (serial) | new harness |
  |---|---|---|
  | scenario sanity (530 fixtures) | 226 s serial loop (~100-140 s of each tier's pre-batch wall) | runs beside the batch; 182 s of its own wall, 0 s of the tier's |
  | reference sweep (837 refs) | 933 s AFTER the batch, 216 core-min, tail = one 926 s EDF reference | runs beside the batch; 178 s, ~18 core-min (engine 16 + Python 2); slowest ref 166 s |
  | suboptimal require-beat | ~3 s after the batch | ~3 s beside the batch |
  | outside the batch, regression tier | ~1,050 s | ~70 s (manifest 10 s + per-tier reports/audits) |

  Read the wall of the batch itself off the `[stage]` line, and compare WORK (`units=` per job in batch.log), not
  wall, across runs: another container on the host can inflate every game's ms uniformly (1.52x on 2026-11-14,
  with identical units).

### The rows test what SHIPS (USER 2026-10-27)

*"I would cut d3 b10 games to run more at play settings. d3 b10 is a nice sanity-check, but of much lower
importance than what we ship."* Play settings are *"the numbers I'm more interested in for both quality and
performance."* So in every tier a deck's searched games are mostly **play rows**, plus one small d3 b10
sanity row.
* **A play row is a depth-5 row.** `regression.sh` drops its depth, so the deck's enabled `value_play`
  block picks it (d4/d5/d6/d7 per deck). Its budget must be the deck's **shipped** `budget_ms` (b20 with no
  enabled block). The row's budget still overrides the block's, so `regression.sh` WARNs about any play
  row whose budget has drifted (`test/lib/play_rows_check.py`). Before this rule, Hinata (b30), Goblins
  (b60), Melira (b60) and Kitty (b14) were tested at b20 in every tier. The overnight tier ran b40/b80
  rows that nothing ships at.
* **Re-tuning a deck's play setting re-tunes its rows** in all three tiers, in the same commit. GT moves
  anyway when play does.
* **Floor: once a deck has its keep table, never fewer play-row games than Hinata** in the same tier
  (hinata2hg's for a 2HG row). USER 2026-10-27: *"If the numbers of games are still less than Hinata we might
  need to upgrade them"*, *"for decks that have mulligan profile and maybe the value-leaf. The low numbers are
  for decks that are in progress."* An in-progress deck keeps its small ENTRY set, and its keep-table adoption
  raises it to at least this floor ("Sizing a deck's overnight rows"). Applied 2026-10-27 to EDF, Landfall,
  Melira, Niv, PD and Snow: all six had keep tables, and Landfall's resize at its 10-20 adoption had been missed.
  The guard WARNs about rows below the floor.
* **Size a deck by its play-row cost**, not by d3. The d3 b10 sanity row is about a third of one former
  d3 row.

### Unbudgeted backstop rows (USER 2026-10-22)

Every other row is budgeted, so a path that runs only at `--budget-ms 0` (`g_unbudgeted_play`,
`Unlimited()`, the lazy leaf) would break with every tier green. The backstop rows are budget-0 rows
(`"<deck> 3|5 <seed> <games> 0"`) at the TOP of `REGRESSION_CASES` and `OVERNIGHT_CASES`. They cover
every deck at d3 and at its play depth, on the 30001-30551 seed range, disjoint between the two
tiers. **They smoke those paths; they do not measure unbudgeted quality**, so keep them small: about
300 core-s per tier, and none in smoke (USER).

* **They were screened to be cheap TODAY.** Unbudgeted play has a real degenerate tail: about 1 game in
  20 on several decks costs tens of seconds or more. Every chosen block finished every game, the
  slowest in under about 15 s. The heavy decks carry 3-5 games, FiveColour/Landfall 10, the rest 20.
* **A row turning degenerate LATER is exactly what they exist to catch.** `regression.sh` caps a
  searched budget-0 game at `abandon_units: 2000000` (~45 s). An abandoned game drops out, the case's
  avg/digest moves and the tier FAILS: root-cause it like any other regression. Never re-screen a block
  away because a change made it slow.
* **The cap is in search units.** A cost the meter does not count (an Alchemist d3 s30011 game ran for minutes
  without reaching it, and kittyv3 spent 5.8 s on 17,914 units) is not bounded. That is one more reason to keep these blocks clean.
* **They are scheduled first** (weight 1). Otherwise budget 0 sorts last at its depth in the batch's
  depth/budget order and puts unbounded games on the tail.
* **Adding a deck:** screen its blocks the same way (budget-0 jobs with `abandon_units`, then
  `MTG_SLOW_GAME_MS=5000` to see the per-game maxima) and add one block per tier.

---

## Reading results

Each line is `STATUS  <key>  exp=<avg>[/<digest>]  got=<avg>[/<digest>]  <wall>s`
(avg = mean turn-to-win, an unwon game scored `max_turns+1`):

- **PASS** — fingerprint matches ground truth.
- **FAIL** — mismatch (a real behaviour change) *or* no output (crash/hang). Open
  `test/logs/<mode>/<key>.log` and `.err` to see what moved: the avg win turn (with
  unwon games folded in at `max_turns+1`) or the per-game outcomes.
- **NEW** — no ground-truth key yet (e.g. first overnight run before it is
  accepted). Does **not** fail the suite.

**Per-game audit needs NO re-run** — the old-side baseline is already committed.
To see *which* games changed (the per-game moves the aggregate hides), diff the
committed per-game GT against this run directly:

```bash
diff <(sort -n test/gt_logs/<key>.wins) \
     <(sort -n test/logs/<mode>/wins/<key>.wins)   # < = committed GT, > = this run
```

That reveals the exact per-game moves a fingerprint conceals — e.g. a net `−0.2`
avg can be **26 games slower vs 15 faster** (some all the way to/from unwon), which
a single number never shows.

**Re-run policy (minimize it):**
- **Never re-run the whole case or suite to learn "what changed vs GT"** — the
  committed `.wins` already hold every per-game outcome; it's a file diff.
- When you genuinely need *decision detail* for a flip (which keep/play differed),
  re-run **only that one changed game** — `--log-dir` (or `MTG_DUMP_WINS`) on its
  exact seed (`base + gi`), one at a time — never the surrounding thousands. The
  committed `.wins` is **outcome-only** (`<index> <win_turn>`, ~6 B/game); the full
  per-game trace (`--log-dir`, ~38 KB/game — turns/casts/reveals/board) is too bulky
  to commit across the matrix. Determinism makes that one-game regen an **exact**
  reproduction, so storing traces would buy nothing over regenerating the single
  game you care about.
- **If the committed logs lack what an audit needs, EXPAND what the harness
  captures** (add the datum to the `.wins`/snapshot it records on every run) rather
  than defaulting to a re-run. Re-running is the last resort, only when we truly
  can't reconstruct what happened from committed logs.
- The one legitimate full A/B re-run is *isolating a code change* from a stale
  baseline (the `MTG_DUMP_WINS` A/B below, rules 5–6) — a different question from
  "what did this run change vs its GT."

The fingerprint is the **loss-penalized `avg_win_turn`** (an unwon game scored
`max_turns+1`), so a game going from a win to unwon moves the avg directly — no
separate win-count is needed (this matters for Treasure Hunt, which does not always
win: ~95% at depth 0, 100% under lookahead). Always glance at the `wall` column — a
sudden slowdown is the cheapest early warning of a perf regression even when the
metric is unchanged.

Exit code: 0 = all pass (NEW allowed), 1 = any FAIL.

---

## Updating ground truth (the accept flow)

Ground truth is **never hand-edited and never regenerated by re-running**. A
normal run already records every fingerprint to `test/results/<mode>.env`. After
you have inspected a run and decided its numbers are correct, promote them:

```bash
bash test/regression.sh --smoke --accept       # promote the last smoke run
bash test/regression.sh --accept               # promote the last regression run
bash test/regression.sh --overnight --accept   # promote the last overnight run
```

`--accept` does **not** run the binary. It merges `results/<mode>.env` into
`regression_gt.txt` in canonical order, touching only the accepted mode and
leaving the others intact (so accepting smoke never disturbs overnight values).
Commit `regression_gt.txt` together with the code/profile change that justified
the new numbers.

Typical rebaseline cycle after a deliberate change:
`run → inspect FAILs/deltas → analyze EVERY changed game per-game → --accept`.
The per-game analysis comes **before** `--accept`, always. Run each tier ONCE —
never re-run a tier to "confirm" or to check it reproduces (user directive
2026-08-26: duplicate runs are a waste; determinism is the engine's contract,
and an unreproducible one-off anomaly is not grounds for a standing 2x tax).

### If your evidence says a tier WILL regress, rebaseline that tier NOW

**The overnight tier is an OCCASIONAL run, usually once a day -- never between fixes or optimizations.**
That was always the user's design (2026-10-10: *"It isn't intended to be run in between each fix (or
optimization)"*; *"That was always the design. Whoever set this rule did not consult me. Overnight is an
occasional thing, usually once a day."*). A fix or optimization is validated with unit tests, scenarios, and smoke +
regression (every changed game explained). Where the adoption bar needs a slower game checked, check
THAT GAME directly (`--seed S --game-index G --games 1` at `--depth <win turn> --budget-ms 100`, then
`--depth 8 --budget-ms 0`), not by re-running a tier. Accept smoke/regression GT for what moved and
leave the overnight GT to the periodic overnight run, which re-measures and accepts everything that
landed since the last one in ONE pooled run, with its per-game audit naming every changed game. Say
in your commit message that the overnight GT is left for that run. (It replaces a rule an agent added here on
2026-08-25 without consulting the user -- "never leave a tier you know is stale; running and accepting
it is your job" -- which turned every play change into another overnight run.) A held-out A/B is still how a LOSSY narrowing or a
heuristic earns adoption -- but as its own pooled batch scoped to the decks that move, sized to the
effect, not a full overnight tier.

**Scope of the periodic run: the FULL tier.** `--deck=<name>[,<name>]` narrows a
run or an acceptance. A filtered acceptance promotes only measured keys for those
decks, even when `test/results/<mode>.env` came from a full run; both aggregate
and per-game promotion use the same filter. Unselected decks and modes remain
unchanged. This was fixed in the harness on2026-10-20; the former warning that a
full results file bypassed the acceptance filter is obsolete. Always inspect the
GT diff and retain binding provenance notes after acceptance.

Record *why* you accepted a known regression, in the ground truth itself:
`bash test/regression.sh --overnight --accept-with-regressions="<note>"` writes an
`# accepted-with-regressions` provenance line into `regression_gt.txt`. A future agent
seeing a red-looking baseline then finds the reasoning instead of re-deriving it.

> **A full accept DROPS that mode's prior notes — carry anything still binding into the new one.**
> `regression.sh` keeps other modes' notes but filters out `^# accepted-with-regressions ($MODE,`
> when the accept is not `--deck`-scoped. That is deliberate (a full re-accept re-measures every
> cell of the mode, so an old partial note describes a baseline that no longer exists) — but it
> silently discards rulings that *do* still bind. On 2026-09-26 it removed a **USER decision** from
> 2026-09-20 about Angels' off-policy d3 cells, whose cells the new accept was still carrying. The
> diff-around-every-accept step below is what caught it. So before a full accept: read the existing
> notes, decide which rationale survives, and paste it into your own note.
> **The note must be ONE LINE.** It is emitted as `echo "# ... : $ACCEPT_ACK"`, so an embedded
> newline writes a second line with **no `#`**, which then parses as a ground-truth key. Flatten it
> (`tr '\n' ' '`) and verify afterwards that every non-comment line still matches
> `^<key>=<avg>(/<digest>)?$`.

The overnight tier is a periodic checkpoint, so a shared branch may advance while its full batch
runs. Preserve and audit the completed batch against the exact source commit it measured. Integrate
the current shared branch, then promote the saved overnight results without replaying them; record
the measured source commit in the acceptance note and commit message and run the ground-truth
consistency gate. If the branch moves again before landing, rebase and re-promote the saved results
when needed to resolve GT overlap. Name any later play changes that this checkpoint did not measure.
They remain for the next periodic overnight run; remote movement alone does not justify discarding
or repeating a completed full batch. Keep smoke and regression current through their normal
per-change checks.

**It has now happened TWICE to the overnight tier specifically, and there is a one-line check for it.**
Every rebaseline in a busy window tends to be `--smoke` + regression, because those are the tiers an
agent just ran; overnight then accumulates the entire window silently. Measured 2026-09-26: **six
days, ~100 `src/` commits, 185 of 309 keys FAILing**, and the GT header already carried the same
diagnosis from the previous occurrence. Before assuming a red overnight cell is *your* change, ask
which commits ever moved an overnight key:

```bash
for c in $(git log --format=%h -25 -- test/regression_gt.txt); do
  printf '%s overnight-lines=%s %s\n' "$c" \
    "$(git show "$c" -- test/regression_gt.txt | grep -cE '^[+-][a-z].*_overnight_')" \
    "$(git log -1 --format='%ad %s' --date=short "$c")"
done
```

A column of `overnight-lines=0` down the whole window means the tier is simply behind, and the right
diff partner is **the prior committed code**, not that stale GT (rule 5). The decisive form is a
paired A/B against the last commit before your own work, run **from its own worktree** — measured that
way, 2026-09-26's session contributed **0 changed win turns in 295,920 games** to a tier showing 185
FAILs, which no amount of reasoning about the GT could have established.

This is not hypothetical either. `8dc20bdc` (dragonstorm's no-win tie-break opt-out) shipped
with the note *"STILL OUTSTANDING: the overnight tier has not been rebaselined … so
overnight WILL show a real per-key regression there"*. Two days later the next agent
found those cells red and spent a session re-deriving evidence that already existed in
that commit message — building GT-era binaries and bisecting to rediscover a cause the
author already knew. A known-stale tier also **masks** the next real regression: it
cannot be distinguished from the one you left behind.

Two smaller traps that same episode exposed:

* **A game-by-game gate must cover every game that moved, not just the one that
  motivated the change.** `8dc20bdc`'s Gate 2 examined only `s5005 gi227` and concluded
  "no regression at all" at the deck's play setting `d5/20`. `d5_s4004 gi188` also went
  T8 → unwon at exactly that setting, and `d3_s6006 gi218` went 5 → 6. Both were
  recoverable, so the adoption still stood — but the claim as written was generalised
  from a single game. Enumerate the movers from the per-game logs; do not reason from
  the motivating case.
* **Different cells of one deck can have GT from wildly different commits.** Dragonstorm's
  d3 baseline was 489 `src/` commits old while its d5 baseline was 71. Before attributing
  a red cell to a recent change, check what its GT actually dates to:
  `git log -1 -S"<key>=<value>" -- test/regression_gt.txt`.

### Before `--accept`: analyze every changed game (the discipline)

This is the step that most often gets skipped — so **the harness surfaces it for
you** on every run. `--accept` does not block (the audit is report-only), so the
discipline is on you: do not `--accept` (or commit new ground truth) until you have
diffed the individual games that changed and explained each one. A plausible-sounding
*narrative* for an aggregate shift is NOT a substitute for measuring it per game.
The accept decision is a human judgement on the **net loss-penalized delta** — a
net-negative avg with every SLOWER game understood, not a top-line number that "looks fine."

**The harness runs the audit automatically — you read and act on it.** Four pieces:

1. **Every `regression.sh <mode>` run** prints the per-game audit at the end (the
   split-by-depth SLOWER / faster / play-changed breakdown + each searched-depth
   SLOWER game), so you see it without a separate step.
2. **The audit prints an inline old-vs-new per-turn DIFF for every searched SLOWER
   game** — the exact thing you must inspect, already at your fingertips (no separate
   `--log-dir` step). Each block shows: the win-turn change (or a win becoming
   unwon, the maximal slowdown); whether the **kept hand** or the **draws diverged**
   (→ a physically different game, not like-for-like); the aligned per-turn line
   (lands / spells + targets / attacks / opponent life); and the classification hint.
   It needs the baseline binary saved by the last `--accept`
   (`logs/snapshots/<mode>-baseline`); without it the block shows the NEW line only +
   how to get a baseline.
3. **`regression.sh <mode> --accept` promotes the last run** and snapshots the
   accepted binary to `logs/snapshots/<mode>-baseline` so the NEXT run's audit can
   diff against it. It does **not** re-run the games or re-run the audit — inspect
   the audit in the RUN output first, decide there, then `--accept`. The optional
   `--accept-with-regressions="gi<N>:<reason>; ..."` records WHY an intended
   slowdown was accepted into the ground-truth provenance header — documentation,
   not a gate.
4. **`test/classify_turn_later.sh <mode>` classifies every searched SLOWER game
   for you**, re-running each at 4x and 16x its case budget: `churn` (recovers →
   benign search-truncation) vs `PERSISTS` (draw-divergence variance if the deck
   shuffles/fetches, else a real same-draws slowdown).

   > **`PERSISTS` does NOT mean "real regression".** It re-runs only the NEW arm, so it
   > cannot see the case where the OLD side's faster win was itself budget luck. Measured
   > 2026-08-01: `goblins_smoke_d5_s1001` gi43 went T5 → T6 and classified `PERSISTS` at 4x
   > and 16x — but the *old* arm also becomes T6 at 4x and stays T6 at **unlimited** budget,
   > so the baseline was the artifact, not the change. **Before calling a searched slowdown
   > real, re-run BOTH arms at `--budget-ms 0`.** Note `0` means unlimited — a large number
   > does not; the budget is a deterministic virtual work-unit count
   > (`SearchBudget::NODES_PER_VIRTUAL_MS`), and `<= 0` disables the limit.

You can also run the raw audit / a single-game diff directly (what the harness invokes):

```bash
python3 test/audit_changed_games.py <mode>          # smoke | regression | overnight
python3 test/audit_changed_games.py <mode> --old-git   # to re-check an accept that already happened
bash   test/classify_turn_later.sh <mode>           # auto-classify searched turn-later games
python3 test/explain_game.py <mode> <key> <gi>      # old-vs-new per-turn diff of ONE game
        # e.g.  python3 test/explain_game.py regression antilife_regression_d3_s2002 206
        # baseline = logs/snapshots/<mode>-baseline (from the last --accept); or pass
        # --old-bin <snapshot> (see test/snapshot_bin.sh) to diff against any build.
```

> **Two ways `explain_game.py` diagnoses the wrong thing** (both measured 2026-08-01, see
> `docs/design/goblins-value-model-ab.md`):
> - It pins `--depth <case depth> --ignore-play-profile`. That is right for d0/d3, whose manifest
>   jobs pin depth too — but the **d5 job OMITS the depth key on purpose so the deck's `value_play`
>   block owns the depth**. Pinning it bypasses the block and diagnoses a configuration the case
>   never ran; where the arms' blocks differ they may not even run at the same depth. Reproduce a d5
>   case by omitting `--depth` and passing only `--budget-ms`.
> - `--old-bin` resolves the DECK from the current tree. Fine for a code change; useless when the
>   change is a deck-sibling data file (`<deck>.value.json`), because the old binary still picks up
>   the new file and reports "no change". A/B a **copy** of the deck folder instead.

It diffs the committed per-game GT against this run and prints, **split by depth**,
the per-game `slower` / `faster` / `play-changed` counts, listing each searched-depth SLOWER
game individually. A SLOWER game is any worse loss-penalized score — a bigger win turn OR a game
that went from a win to unwon (the maximal slowdown); the two are one bucket. `play-changed` = the
per-game **play digest** moved while the score did NOT — a line change (deliberate or a bug) that
the score diff alone cannot see; the audit prints an inline `explain_game` diff for each so you can
tell which. The audit is **report-only (always exits 0)** — it surfaces what to analyze; the accept
decision is yours on the net delta. (Play-changed games likewise must be analyzed before `--accept`.)

**Review bar differs by depth (this is the part that makes the audit tractable):**

- **Searched depth (d>0) — review ALL of them.** Every SLOWER game must be
  classified as one of: *fetch-shuffle variance* (confirm: the two lines' DRAWS
  diverge — an eval change flipped an early land/fetch tie-break, reshuffling the
  game), or *budget churn* (confirm: the game recovers when you re-run that ONE game
  at a higher budget — a marginal deep line the new search just needs a hair more
  budget to find), or a *real slowdown* (draws identical AND doesn't recover at
  higher budget → a bug). This is where engine quality lives; do not sample it. A
  game that went from a win to unwon is the same analysis — just the maximal slowdown.
- **Depth 0 (greedy, no search) — light touch.** d0 has no lookahead, so its swaps
  are the greedy casting-more / attack-order heuristic churning; they are expected
  and are **not** a quality bar. Spot-check a couple of examples for sanity (no
  crash, the swap is a plausible greedy line) and move on — do **not** root-cause
  every d0 change. The script reports d0 separately.

When a run moves **hundreds or thousands** of games (a deliberate engine/horizon/
baseline shift this mode never exercised — e.g. the overnight first seeing
commit-the-line), per-game reading of all of them is infeasible: use the
**"Auditing a LARGE changed-game set"** workflow below (classify → legality sweep →
out-of-horizon reproduction → in-horizon deep-dive), which satisfies this discipline
at scale. The rules below still bind every game it surfaces.

The rules — all of them, every time:

1. **Analyze BEFORE accepting, never after.** The order is
   `run → per-game diff → explain every delta → --accept → commit`. If you have
   already accepted/committed and *then* go analyze, you did it wrong. `--accept`
   *certifies* the analysis is already done.
2. **Aggregates certify nothing.** A flat `avg_win_turn` routinely hides equal
   improvements and regressions cancelling; a *better* aggregate can still hide a
   game that went from a win to unwon (the maximal slowdown); a *reduced*
   `[nonconv]`/`[fd-diverge]` count can be predictions becoming uniformly more
   pessimistic (**masking**), not a fidelity gain. Never reason "the totals look
   fine/better, so it's safe."
3. **Never explain by inference from another mode or deck.** "Smoke and
   regression improved, so the overnight change is the same kind of thing" is NOT
   allowed — measure the mode you are accepting, on **its own seeds**. Different
   seeds expose different games (in practice a game going from a win to unwon
   appeared at exactly one overnight seed and nowhere in smoke/regression).
4. **Surface the maximal moves explicitly — but they are not a separate category.**
   List every `X → -1` (a win became unwon) and `-1 → X` (unwon became a win). Under the
   metric a win becoming unwon is **just the maximal slowdown** (win turn replaced by the
   `max_turns+1` loss score) and is already inside the average — `audit_changed_games.py`
   says exactly this at the top of the file. So surface them as the loudest per-game
   signal an avg can bury, and use them to hunt bugs, but **decide on the NET
   loss-penalized delta**; do not gate an accept on root-causing each one, and do not
   report them as a distinct harm alongside the average (they would be double-counted).
   A cluster of them at `max_turns`/`max_turns-1` is usually knife-edge games at the
   horizon, each costing only +1 or +2, not a new failure mode.
5. **Diff against the right baseline: the prior committed code (the change you
   are certifying), not the stale ground truth.** When the GT is itself stale
   (e.g. it predates an earlier switch), diffing the new binary against the stale
   GT conflates two changes. To isolate the change under test, A/B the new binary
   vs the immediately-prior committed code.
6. **Verify the two A/B arms actually differ before trusting the diff.** The
   classic trap: if your change is already committed, `git stash` stashes nothing,
   both builds are identical, and a clean "0 changes" diff is *meaningless*. Build
   the baseline by checking out the **parent revision of the changed files**
   (`git checkout <C>~1 -- <files>`), and sanity-check that a config you *expect*
   to move actually shows nonzero diffs before believing any clean result.
7. **Space base seeds by AT LEAST the games-per-job, or your sample silently
   collapses.** A game's identity is `base_seed + game_index`, so a job with base
   `B` and `N` games covers effective seeds `[B, B+N-1]`. Base seeds spaced closer
   than `N` make consecutive jobs **replay the same games**. A 2026-08-01 goblins run
   used bases `100001..100100` at 1000 games/job and believed it had 100,000 games per
   arm; it had **1,099 distinct games, each counted up to 100 times**, which inflated a
   1.3σ result into a reported −14.4σ. Use `base = S0 + i*N`, key the analysis on
   `base+gi` rather than on the job, and assert
   `distinct(base+gi) == sum(games)`. **A zero-variance paired result is the tell** —
   an average over exactly `N` games is an integer turn-sum / `N`, so identical
   per-seed deltas across supposedly independent seeds mean one game seen `k` times.

Recipe (isolates THIS change; works whether or not it is already committed).
**Prefer a `git worktree` over checking files out in place** — `git worktree add /tmp/wt_<sha> <sha>`
then `bash build.sh` inside it gives you a second binary without ever touching the working tree,
which sidesteps the hard rule against `git checkout` over uncommitted work:

```bash
# NEW arm = current HEAD (your change). Dump + normalize per-game win turns:
MTG_DUMP_WINS=1 ./build/Release/mtg <deck> --seed S --games N --depth D \
  --budget-ms B --lookahead-bottoming --threads 1 2>&1 \
  | sed -E 's/.*gi=([0-9]+) wt=(-?[0-9]+).*/\1 \2/' | sort -n > new.txt

# BASELINE arm = committed code WITHOUT your change. If the change is already
# committed as <C>, check out its PARENT for the touched files (NOT git stash —
# that is a no-op on committed files and silently gives you two identical arms):
git checkout <C>~1 -- <changed files>
./build.sh
MTG_DUMP_WINS=1 ./build/Release/mtg <deck> ... --threads 1 2>&1 \
  | sed -E 's/.*gi=([0-9]+) wt=(-?[0-9]+).*/\1 \2/' | sort -n > old.txt
git checkout HEAD -- <changed files>; ./build.sh

# SANITY (rule 6): the arms MUST differ for a config you expect to change.
diff old.txt new.txt | grep -c '^[<>]'        # 0 here on an expected-change config => invalid A/B

# Classify every delta; the games going to/from unwon are the maximal moves (rule 4):
awk 'FNR==NR{o[$1]=$2;next} ($1 in o)&&o[$1]!=$2{
       t=(o[$1]<=0&&$2>0)?"faster(from-unwon)":($2<=0&&o[$1]>0)?"SLOWER(to-unwon)":($2<o[$1])?"faster":"SLOWER";
       print t" gi="$1": "o[$1]" -> "$2}' old.txt new.txt | sort | uniq -c
```

Then reproduce each moved game single-game in BOTH builds
(`--seed <base+gi> --games 1 --game-index <gi> --log-dir <dir>`, or
`MTG_NONCONV_TRACE_SEED=<seed>`) and read the log. Confirm **every** moved game
makes sense: faster games win via a legal, genuinely-better line (not a phantom —
verify mana/targets/zones); slower games — including **every** game that went to
unwon (the maximal slowdown) — are an understood, acceptable consequence (not a
real misplay, rules violation, or
**budget starvation** — confirm starvation by re-running that game at a much
larger `--budget-ms`; if a bigger budget recovers the good line, the change
starved the search). Decks with no relevant cards must stay **byte-identical
PASS** — a FAIL there is collateral damage, not an accept-able delta. If any moved
game fails this, fix the root cause before accepting. Acceptance certifies you
have explained the deltas — not that the top-line number looks unchanged.

---

### Auditing a LARGE changed-game set (a baseline/engine/horizon shift)

When a deliberate engine change that this mode never exercised lands between
baselines — a commit-the-line/full-depth default switch, a horizon change
(`max_turns`), a NODES rebase, dig modeling — a single run can move **hundreds or
thousands** of games. Reading every log is infeasible, but the discipline's *intent*
(understand every change, no hidden regression) still holds. Do it in two passes:
mechanical classification, then a legality sweep over ALL games plus a targeted
deep-dive of the concerning buckets. **All of this happens before `--accept`.**

> `max_turns` does double duty: it is both the rollout/search **horizon** and the
> win-acceptance **cutoff** (`won = 0 < win_turn ≤ max_turns`). A stale GT taken at
> a *larger* horizon records wins past the new cutoff; those become `→ -1` and are
> EXPECTED. `MTG_DUMP_WINS=1` emits `[win] gi=… wt=…` to **stderr** (use `2>&1`).

**Pass 1 — classify every changed game** from the `.wins` logs (this run's
`test/logs/<mode>/wins/<key>.wins` vs `test/gt_logs/<key>.wins`), given horizon H:

```python
# buckets: horizon-cut (gt>H -> -1, expected if H was lowered), improvement
# (new<gt, or gt=-1 & new<=H), slowdown (gt,new<=H, new>gt; still a win),
# IN-HORIZON TO-UNWON (gt in 1..H & new=-1; a win within the horizon now unwon =
# the maximal in-horizon slowdown; the loudest), new-win.
for gi in gt:
    g,n = gt[gi], new.get(gi,-1)
    if g==n: continue
    if g>H and n==-1: bucket='horizon_cut'
    elif 1<=g<=H and n==-1: bucket='IN_HORIZON_TO_UNWON'   # root-cause each
    elif g==-1 and 1<=n<=H: bucket='new_win'
    elif 1<=g<=H and 1<=n<=H and n<g: bucket='faster'
    elif 1<=g<=H and 1<=n<=H and n>g: bucket='slowdown'
    elif g>H and 1<=n<=H: bucket='pulled_into_horizon'
```
Report the bucket counts; they must sum to the total changed and each class must
have a single explained cause. Horizon-cut + faster/pulled-in are expected for a
horizon-lowering + search-improvement change; **the in-horizon-to-unwon bucket is
the loudest — root-cause each before accepting.**

**Pass 2a — legality sweep over ALL games (mandatory).** This is how "improvements
and out-of-horizon results" get checked for an illegal/phantom line without reading
every log — a play line that is illegal or that the executor can't realize shows up
as a harness flag. Re-run the SAME manifest with the oracles on:
```bash
MTG_FLAG_NONCONV=1 MTG_FD_ORACLE=1 ./build/Release/mtg --batch <manifest> \
  --threads N 2>flags.err          # full-depth/commit-the-line is the default
```
- `[nonconv]` MUST be **0**. Any non-convergence is a search inconsistency — root-cause; never accept with `nonconv>0`.
- `[fd-diverge]` = commit-the-line predicted a win earlier than the real game realized it. Categorize by `realized-predicted`: **off-by-one** (realized=predicted+1) is the known minor rollout-optimism — note the count (it must not grow run-over-run); **delta≥2, or predicted-but-never-realized** (realized beyond horizon) is SEVERE → root-cause each. Caveat: the oracle only catches *predicted-but-missed*; a game commit-the-line should have won but **never predicted** is NOT flagged here — Pass 1's in-horizon-to-unwon bucket + Pass 2c catch those.

  > **RECORDED BASELINE (2026-08-29, commit `816b96e1`).** "Must not grow run-over-run" needs a
  > number to compare against, and none was ever written down. Measured over the **overnight
  > searched cells** (the 64 d3/d5 jobs of the 8 non-inert decks, 50,000 games) — d0 jobs produce
  > **zero** fd-diverge, so restricting to searched cells loses nothing and is ~5x cheaper than
  > sweeping the full tier:
  >
  > **11 fd-diverge, 0 nonconv.** 9 off-by-one + 2 severe (delta=2), the severe pair being
  > dragonstorm `d5_s4004 gi188` (seed 4192) and `d3_s5005 gi227` (seed 5232) — both **unwon in
  > ground truth as well**, i.e. long-standing, not a live regression.
  >
  > This was run **paired** (new arm vs a worktree built at the previous GT commit `2af96e08`,
  > same manifest) and the two arms produced the *identical* 11 flags — same seeds, same
  > predicted/realized turns. So the number above is a property of the decks, not of any recent
  > change. Compare against 11 next time; a *different set* matters more than a different count.
  >
  > Method note: run the old arm **from its own worktree** (`cd` into it), never the old binary
  > from the current tree — `cards.json` and the deck sidecars load at RUNTIME, so a
  > current-tree run silently gives the old binary new card data and new keep models.

**Pass 2b — out-of-horizon "worse": reproduce at a lifted horizon.** A
`gt>H → -1` game is benign only if its old win still EXISTS. Re-run those cases at
the GT's original (higher) horizon via a per-job `max_turns` override and diff vs
GT:
```python
m=json.load(open('<mode>/manifest.json'));     # per-job override is honored
for j in m['jobs']: j['max_turns']=20          # the GT's old horizon
json.dump(m, open('<mode>_hi/manifest.json','w'))
```
Games that reproduce their GT win (same turn or earlier) at the lifted horizon are
pure horizon-cut (benign). Games that **do not win even at the lifted horizon** are
real regressions the cut was hiding → root-cause.

**Pass 2c — in-horizon-to-unwon games & severe divergences: per-game + engine A/B.**
For each in-horizon-to-unwon game (and each severe fd-diverge): reproduce single-game,
read the log (the per-game recipe above), and decide whether it is a
**commit-the-line (full-depth) regression** by comparing the default engine to
legacy per-turn search on that exact game:
```bash
# default (commit-the-line):
MTG_DUMP_WINS=1                ./build/Release/mtg <deck> --seed $((base+gi)) --games 1 \
  --depth D --budget-ms B --max-turns H 2>&1 | grep '^\[win\]'
# legacy per-turn re-deciding:
MTG_LEGACY_SEARCH=1 MTG_DUMP_WINS=1 ./build/Release/mtg <deck> --seed $((base+gi)) --games 1 \
  --depth D --budget-ms B --max-turns H 2>&1 | grep '^\[win\]'
```
- **legacy wins, default loses ⇒ commit-the-line regression.** The committed line
  misfires on the realized board, OR — because lookahead-bottoming rolls out with
  the same engine — the bottoming kept a worse hand: **compare the two opening
  hands, they can differ** (a real case: default bottomed a flood-prone double-
  Treasure-Hunt hand and lost; legacy kept a leaner hand and won T4).
- **both lose ⇒ not commit-the-line** (horizon-edge or genuinely unwinnable; the
  horizon-edge cost is ~0.1% at suite budget and shrinks with budget).
- Rule out **budget starvation** either way by re-running at a much larger `--budget-ms`.

**Checklist (clear all before `--accept`):** Pass-1 buckets sum and each has one
explained cause; `nonconv=0`; every severe fd-diverge root-caused (off-by-one
count noted); every out-of-horizon "worse" reproduces at the lifted horizon or is
root-caused; every in-horizon-to-unwon game categorized (commit-the-line regression /
horizon-edge / budget / genuinely unwinnable). A net-positive aggregate NEVER
waives a single unexplained in-horizon-to-unwon game or a `nonconv`.

---

## A/B testing a change (the suite IS the A/B — no separate script)

To measure a change (adding `card_scores` to a profile, a search tweak, …):

1. Ensure the **committed** state is the baseline arm and its ground truth is
   current.
2. Apply the change to the working tree (profile or code); rebuild if code.
3. Run `bash test/regression.sh` (and/or `--smoke`). **FAIL on the affected deck
   is the expected signal**, not an error — read `exp` vs `got`: the avg-win-turn
   delta (lower = better) is the A/B result. Inert/unaffected decks must stay
   **PASS** (byte-identical), confirming no collateral change.
4. For more seeds / tighter numbers, run `--overnight`.
5. If positive and accepted: `--accept` the moved mode(s) and commit code +
   profile + ground truth together. If not, revert the change.

Paired seeds mean the only difference between arms is the change itself, so even
~0.01-turn deltas are signal, not noise — the suite compares the same seed on both
arms by construction.

### Measuring WALL in a pooled A/B (2026-11-19)

A game's `ms=` (and `cpu=`) in a pooled batch is **not a property of the game**: it depends on how
loaded the box is while it runs. On this 16-core / 32-thread laptop part the same deterministic game
(Maze's End d3 s192014 gi13: same digest, same units) costs **12.1 s alone and ~24 s inside a
saturated pool**. Play and units do not move with order or concurrency; only the wall reading does.
There is no cross-game cache behind it: two identical copies back to back on ONE thread read 0.997.

So **whichever arm systematically runs later reads faster**. Measured with IDENTICAL arms (150 games,
one binary, `scripts/ab_wall.py`):

| manifest shape | B/A ms |
|---|---|
| arms innermost, `same_seed_inflight: 1`, A always first | **0.844** (replicate 0.840) |
| same, arm order alternated per seed, BALANCED ratio | 0.947 |
| arms innermost, `same_seed_inflight: 0` | **1.004** |
| one job per arm (arm-major, `deck_compare.py`'s shape) | 0.966 |

`same_seed_inflight: 1` serialises a seed's copies, so the second copy of a long game starts when the
first ends, in the draining tail, at up to 2x speed. That is how Maze's End F5 read a "+35-43%" joint-pay
cost that flipped to "-9%" when the arm order was swapped.

**Rules for a wall comparison:**
* Put the arms innermost AND let a seed's arms run **side by side**: `same_seed_inflight` 0, or at
  least the number of arms. Use 1 only where the seeds are memory-heavy (deep, hard seeds holding GBs);
  then alternate the arm order per seed and read the BALANCED column, which cancels the order effect
  only in expectation (0.947 above, not 1.000).
* Alternate or rotate the arm order per seed anyway (`deck_avg_arms.py` and `ref_bench_arms.py` do).
* Read the result with `scripts/ab_wall.py <manifest> <stdout>`: naive vs order-split vs BALANCED, for
  `ms`, `cpu` and `units`, with warnings for serialised pairs and for pairs whose arms differ in
  depth/budget/weight/profile (the LPT sort, not the manifest, then decides which arm starts first; a
  budget ladder is arm-major by construction).
* `deck_compare.py`'s per-arm ms/game is a sizing aid, never a wall A/B (arm-major, last arm favoured).
* Never compare wall across two batches run at different times, or with another heavy job on the box
  (`heavy_run.sh` can admit a second job during your tail); compare `units` across runs. `cpu=` removes
  descheduling but not SMT or clock contention.

---

## Adding a deck to the suite

**This is MANDATORY and it GATES the two expensive stages (user directive, 2026-09-26).**
`scripts/valueleaf.sh run` and `scripts/mullgen.sh run` both refuse (exit 3) for a deck that is not a
regression case — see `analyze-deck.md` Stage 5j. And a deck qualifies only if its per-game cost **ignoring its own mulligan-bottom trials** is ≤ **0.65x** Hinata's, each deck at its **shipped play setting** (USER 2026-12-24: *"I am changing the bar to 0.65 ... Just under 2/3 of Hinata seems okay to me."*; 2026-12-26: *"comparing play settings of the deck to play settings on Hinata is the primary thing"*) — **PINNED to Hinata** (USER 2026-10-22: *"We shouldn't be arbitrarily increasing the limit"*), Hinata measured in the same pooled run. Exceptions are rare and the USER's alone (*"I'm the only one who decides when an exception is required."*). Full rule and the measurement: `CLAUDE.md`, "THE COST RULE". `scripts/suite_gate.py --cost decks/<Deck>` applies it (`--probe <stdout> <manifest>` for a deck not yet in the suite).

The primary ratio is the new deck at ITS shipped play setting (its `value_play` depth/budget; d5 b20 without
a `value_play` block) against Hinata's shipped play row (profile attached, `value_play` depth, b30), real
games only, measured in ONE pooled interleaved batch in wall ms with units and CPU beside them (the v6 modes below);
`MTG_BOTTOM_TRIAL_TRACE` prints each bottom trial's units (`[btrial]`) so they can be taken out. The
same-shape d3 b10 ratio is secondary information. Get under the bar by search and per-node performance,
never by changing mulligan/keep policy or play settings.

```
python3 scripts/suite_gate.py --report               # the cost table (real units + ms per game at each deck's play setting)
python3 scripts/suite_gate.py --measure-all          # refill the table from ONE pooled tier run
```

**Which time, and the two modes (v6, USER 2026-12-28).** Wall is the gate; units are the leeway for a box that
cannot measure wall. The USER's words, verbatim (latest, 12-28): *"I think I already answered this. The real gate is
wall time, but we give some leeway on those numbers if there is contention. We may use units or some other measure
(CPU time?) for the situation where there is contention."*; (12-27) *"If we can accurately measure wall time that is
what matters. Units or CPU time would be only in the case where we can't measure it."*; and on the contended mode
(12-28): *"As I said, wall time is preferred, but we need an approach that can work under contention as well.
Regarding the reprice let's wait on that and find out how it would work after we have dealt with the current decks.
I'll admit that A is kind of an issue. We probably shouldn't allow that. Potentially we could do a wall or CPU time
sanity check on the bar just to make sure we aren't getting messed up by using units or something else that doesn't
effectively track wall time."*; *"To be clear, the sanity check is not guaranteed to be 0.65 because of contention,
but I think we'll assume that it should not be above some other number like 0.8 or 0.9 without there being an issue
at least worthy of a re-measure."*; *"So, essentially, the expectation would be that the deck will still be faster
than Hinata even in the worst case."*; and *"But, to be clear, this is only when running under contention. If we can
get more accurate wall numbers and find they pass the 0.65 bar we just stop."* So `suite_gate.py --cost` has two
modes (constants `MULTIPLE`, `TIME_REMEASURE`, `TIME_FAIL` in the script; v5 had the default the other way round):
* **Wall (the default; a batch with nothing else loading the box, both decks pooled in it):** real **wall ms** ≤
  0.65x Hinata is the gate (exit 4 over it) and a **pass is final** — units and CPU are printed for information
  only. The reference must be from the same batch (a cached one is NOT MEASURED, exit 2). The gate prints each
  deck's wall/CPU ratio over its play rows (~1.0 = workers not descheduled); above ~1.10 it prints a NOTE to re-run
  on a quiet box or use `--contended`. The NOTE never changes the verdict.
* **Contended (`--contended`; only when the box cannot give accurate wall):** real **units** ≤ 0.65x Hinata is the
  gate (exit 4 over it). A **time ratio** from the same pooled batch is a sanity check: **≥ 1.0x FAILS** (exit 4,
  "slower than Hinata in real time") whatever units say; **0.8x–1.0x is the SANITY flag** (exit 5, never the pass
  code): re-measure or investigate before trusting the units verdict; below 0.8x it is just printed. 0.8 is the
  default taken from the USER's "like 0.8 or 0.9"; the USER may move it. The time is real **thread CPU** per game
  (`cpu=` minus `bottom_cpu_msec=` on the batch line), which a descheduled worker is not charged for; a binary
  without `bottom_cpu_msec=` falls back to wall ms with a printed warning. Thread CPU does not remove SMT or
  clock-speed contention, so the check assumes ONE pooled batch whose pool interleaves both decks' games; a cached
  reference from another run is flagged as not evidence.
Why units alone are not enough: units do not track real cost evenly across decks (one pooled batch: Recursion 0.621x
units / ~0.36x CPU; Flicker 0.604x / 0.439x ms; Grozoth ~0.93x units but ~2.3x ms). Repricing units to track CPU is
DEFERRED by the USER: `docs/design/unit-reprice-deferred.md`.

Over 0.65x → report it to the user and make getting it into range the first goal; do **not** add it anyway
and do **not** exempt the deck from the suite.

1. Add the deck + profile and get it implemented/analyzed (see `analyze-deck.md`).
2. Add `[<name>]=...` to `DECK_FILE` and `DECK_PROF` in `regression_cases.sh`.
3. Add cases to `SMOKE_CASES` / `REGRESSION_CASES` / `OVERNIGHT_CASES` — **ALL THREE, or
   none** (USER 2026-09-27: *"we should add to the regression test in all modes or none. None is
   only until we can optimize enough that it fits. Once it fits we add it and leave them
   as-is."*). Size game counts from a quick timing probe (mirror `TIMINGS.md`); keep each
   **mode** within its total budget across **all** decks.
4. If the deck does not fit a mode's budget, it goes in **no** tier until optimization makes
   it fit — never a subset of tiers, never rows parked "for later". Once added, the rows stay
   as added: do not shrink an existing deck's rows to make room. The ONE planned resize is the
   overnight ENTRY set -> FULL set at the keep-table adoption (next section; USER 2026-10-10 amended
   the 2026-09-27 "leave them as-is" for exactly this). `verify_deck.py`'s `regression_tiers` gate
   fails any partial addition.
5. Run each mode, inspect, `--accept`, and commit the new ground truth **in the same change**
   as the rows. For a per-deck run, pass the SAME `--deck=` to `--accept` — without it the accept
   treats the run as full-mode and drops that tier's earlier `accepted-with-regressions` notes (rows without GT strand NEW keys for whoever runs that tier next).
   Scope with `--deck=<name>,<name>2hg` — the `2hg` suffix is a SEPARATE key and is not matched
   by `--deck=<name>`, so omitting it silently leaves the 2HG cases un-run and un-accepted.
6. **Diff `test/regression_gt.txt` around every accept.** A filtered accept once erased another deck's
   provenance note (2026-09-20); the guard for that is in place now, but the diff is how it was caught
   and it costs nothing. Expect exactly your new keys plus the header line to change.
   Also note a **filtered run pollutes the per-game audit**: decks that did not run keep stale `.wins`
   from an earlier run, and the audit diffs those against current GT, so it reports "play differs" for
   decks you never touched. Check `.wins` mtimes before believing any of it — promotion itself is safe.

### Sizing a deck's overnight rows: the ENTRY set, then the FULL set at the keep-table adoption

USER 2026-10-10: *"Maybe having a cheaper set and adding games after the mulligan profile is done?
(rebaselining with the new set without the profile just before we adopt)"*.

**Why.** Most decks get the same overnight game counts (d0 4x2000, d3 4x1000 b20, d5 4x500 b40), so a
deck's share of the tier follows its per-game cost, and a deck WITHOUT a keep table is at its most
expensive: every game that mulligans first plays out each candidate bottom as a full game (Bruna at d5
b20: 68.7% of search units, 62% of wall), which the keep table replaces with a lookup. Bruna, restored on
2026-10-09 at the standard shape, was **28.6% of the 2026-10-10 overnight tier** (6.56 of 22.9 worker-h)
-- more searched games than Hinata (6,000 vs 2,800) at twice the budget. Its play also moves again at the
keep-table adoption, so a big pre-adoption sample buys little.

* **ENTRY set** -- a deck enters the suite with it (and a deck restored to the suite without a keep table
  gets it): overnight `d0 4x2000`, `d3 4x400 b10`, `d5 4x300 b20` (Hinata's shape). Smoke and regression
  rows are their usual sizes.
* **FULL set, just BEFORE the keep table is adopted:**
  1. **Size it by measured per-game cost, not a fixed shape.** The standard shape suits a typical deck; a
     heavy deck stays near Hinata's shape (Hinata, Fungus and Snow are on it or smaller WITH their keep
     tables). `python3 test/tier_cost.py overnight` prints each deck's share of the last run; put the
     deck's projected share in the proposal.
  2. **Edit the rows, run that deck's overnight rows with the profile ABSENT** (play as it is today):
     `bash test/regression.sh --overnight --deck=<deck>[,<deck>2hg]`, then accept with the SAME `--deck=`.
     A GT key is `<deck>_<mode>_d<depth>_s<seed>`; it does NOT encode the game count or the budget, so a
     resized row re-defines an existing key. Accept the re-definition on its own, before anything moves
     play, so the adoption diff that follows is like-for-like.
  3. **Adopt the keep table and measure the adoption on the full set** (`keep_adoption_attribution.py`),
     as usual.
* The expected per-deck worker-hours come from `test/tier_cost.py` on a pooled run. Its numbers are
  per-job THREAD-WALL (they inflate under host contention), so compare SHARES within one run, never
  absolute hours across runs.

The smoke matrix is also where to pin a few **known-troublesome specific games**
(by seed) as decks reveal them, so the fast gate catches the bugs that bite.

### 2HG variant cases (`<deck>2hg`)

A case whose deck key ends in `2hg` (e.g. `"hinata2hg 3 1001 75 10"`) runs the **same
deck file and profile** (regression.sh strips the suffix for the `DECK_FILE`/`DECK_PROF`
lookup — no alias entries needed) at Two-Headed Giant settings: the manifest job gets
`"starting_life": 30, "opponent_heads": 2` (see `core/GameSetup.h`). The suffix stays in
the GT key (`hinata2hg_smoke_d3_s1001`), so 2HG and normal ground truths are separate.
2HG deliberately shares the deck's shipped mulligan profile / value leaf (user decision
2026-09-04 — no per-2HG artifact generation). The gate exists to catch changes that
**obviously ignore 2HG** (second-face targeting, "each opponent" × heads): searched d3
cases for the 2HG-relevant decks (hinata, antilife, minotaur, goblins, knights,
fivecolour) + one hinata2hg d5, and small searched d3 canaries (50 games) for every
other deck (smoke only — d0 canaries were tried and dropped: they cannot see a
search-side 2HG break). The overnight tier adds the six relevant decks at DEFAULT
settings (depth-5 rows, so `value_play` owns the depth) across all 4 seeds at each
deck's own overnight d5 budget, ~1/3 of its sample sizes.
`classify_turn_later.sh` and `explain_game.py` recognise the suffix and re-run single
games under `MTG_START_LIFE=30 MTG_OPPONENT_HEADS=2`, so their repros stay faithful.
Hand-built 2HG interaction pins live in the scenario gate
(`test/scenarios/*_2hg_*.json`), which asserts the mechanisms exactly (both-heads
Crackle lethal, Fanatic ×2, Cutter's "each other player" + partner gift).
