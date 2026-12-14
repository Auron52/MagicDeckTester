# Mana redesign handoff to Codex — 2026-12-14

The user requested this handoff (2026-12-14 ~01:35 UTC). Prototype A (the redesigned mana payment
solver) is **not adopted**; it is being validated. The user's aim: *collect evidence over the next few days
that this approach is going to work.* Continue from here. Do not redo completed experiments.

## Where to work

- **Worktree:** `/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a`, branch `wip/mana-proto-a-20261210`.
  Push this private branch directly. It does not go through the push queue.
- **Do not:**
  - land on the shared branch `phase-1-2-deck-analyzer`;
  - change heuristic defaults, accept ground truth or update the clean-deck ledger. Adoption is the user's call.
- **Branch head at handoff:** `c14a29305`, then this handoff commit.
  - `HEAD:src` = `af72a96edba169359c4d9b0ca5653be1109c6c9a`.
  - The last source commit is `c2d7d3ff5`. Every commit after it is docs or logs.
- **Scratch:** `S8 = /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8`, on the build volume. Binaries and
  per-game logs live here, never on the 9p repo mount.
- **Current binary:** `S8/mtg-i137-fd`, a Release build of `af72a96e`.
  - sha256 `9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af`.
  - Full unit suite on it: 4,866 cases / 3,858,732 assertions pass.
  - Windows CI is green for `a0818eb31`, which holds all current source.
- **Other worktrees:**
  - `mana-proto-a-fd`: now on branch `wip/mana-proto-a-bpcomp-20261214` (see "In flight").
  - `mana-proto-a-cpu` and `mana-proto-a-mem`: finished agents. Their work was cherry-picked; leave them alone.

## Read first

1. Root `CLAUDE.md`, including the **Codex IDE equivalent** paragraph on waiting for long jobs. Key rules here:
   no greedy pick inside the search window, completeness at large budget, the adoption bar, one big run at a
   time, never `timeout`, never `pgrep -f`/`pkill -f`.
2. `docs/design/mana-redesign-checkpoint.md`. Its 2026-12-13/14 sections are the live log. Older sections are
   history.
3. `docs/design/mana-proto-a-report.md` for A's design. Read targeted sections, not the whole file.
4. `docs/design/handoff-mana-redesign-to-claude-2026-12-12.md`: the previous handoff. It holds earlier verbatim
   user rulings, and they still apply.

## User rulings (verbatim, all still binding)

From the earlier handoff, still binding:

> Yes, at this point the only cost of finding a better way to pay is CPU, which is easily measured. My concern was additional branches that would impact quality.

> As long as we can find examples of cases where the original solution could not recover those lines at depth 8 budget 0 (unlimited) we do need to apply a solution. This is in line with the no unrecoverable rule, except the other way around.

> So that is primarily what we are looking for to justify any notable costs by finding real lines that we need to support. Ideally we can optimize it if the costs are notable, though.

> Okay, I'll let you keep working on it. Obviously we want to optimize, but not to give up useful lines.

On Weather the Storm in Accomplished Alchemist, **SETTLED 2026-12-13**:

> 1. Yes, Weather the storm is a special case. It should be cast as late as we can, but before the Alchemist tap or alternatively after one other spell should also work. We should adjust it one of these two ways and these only. Putting it either last or first is not correct.

> But yes, the more general rule is "cast it before tapping alchemist". You can always keep that as the bar even if we end up choosing a cheaper option.

> Sure, if the after one spell results are looking good then we could use that positioning.

- **Decision:** keep the "after one spell" default, which is already active.
- `MTG_MANA_IDEAL_WEATHER_LATE` stays a comparison-only arm.

## The adoption bar

1. Every game that wins later under A must recover at `--depth 8 --budget-ms 0` (unlimited).
2. Every deck must be net ≤ 0 on a large held-out sample. *"+1 is not neutral. 0 is neutral."*

User's memory note, 11-24: adopt if many decks gain at play settings, mitigate the few worse afterwards, and
ignore seed noise and clairvoyant losses.

The fresh-population method used to check this:

- **Size:** 69 decks × 1,000 fresh seeds per arm, run as one pooled batch.
- **Arms:** each job's flags come from the manifest's templates. `trial__` is A; `old__` is the original engine.
- **Per game:** win turn, digest and units. Units are the deterministic budget currency, so a change in units is
  a play change.
- **Forecast divergences:** `MTG_FD_ORACLE=1` emits `[fd-diverge]` lines. Classify each one as A-only,
  original-only, or in both arms.

## Evidence so far

| Population | Seeds | Binary | Decks better / tie / worse | Games earlier / later | CPU A/orig | A-only FD |
|---|---|---|---|---|---|---|
| fresh1036 | 1516000+ | i134 (b1d449e4) | 5 / 64 / 0 | 30 / 1 | 1.071 | 0 |
| fresh1045 | 1517000+ | i135 (777a527e) | 7 / 62 / 0 | 38 / 4 | 1.080 | 1 (fixed later) |
| fresh1047 | 1518000+ | i135 | 5 / 64 / 0 | 33 / 2 | 1.083 | 0 |
| fresh1049 | 1519000+ | **i137** | 5 / 62 / 2 | 29 / 5 | 1.066 | 0 |
| fresh1051 | 1520000+ | **i137** | 6 / 62 / 1 | 28 / 4 | 1.069 | 0 |

- **Consistent gainers:** Elves (about −0.013 to −0.020 per population, se ~0.004), AccomplishedAlchemist (AA),
  EldraziDisplacerFlicker (EDF), Bruna.
- **Worse decks** (each one game, +0.001):
  - **JumboCactuar:** 1519021 and 1520125, its only turn changes across all populations, so net +2 pooled. Both
    games are **identical across arms at d8/b0**: a budget effect, where A spends more units at play settings.
  - **NivMizzetCombo:** 1519097 recovers at d8/b0, and the deck nets 0 pooled.
- **d8/b0 recovery:** every later game in fresh1045, 1047, 1049 and 1051 recovers **except EDF 1519700** (see
  below). EDF 1517114 from fresh1045 was a forecast divergence that `c2d7d3ff5` fixed.
- **Published results:** `logs/mana-proto-a/<name>-complete/`, each with a `recover/` subdirectory. These were
  added with `git add -f` because `logs/` is gitignored.

## Integrated on this branch in the last session

| Commit | What it is | Evidence |
|---|---|---|
| `1bf14b45a` | CPU micro-optimisations in `src/ai/manasolve/ResourceSolver.cpp` | −0.73% instructions; cpupop1043: 34,500 games, 0 differing |
| `f24fe08eb` | Per-thread byte budget for A's thread_local caches, default 128 MB (`MTG_MANA_CACHE_MB` overrides); `MTG_MANA_MEM_STATS` and `MTG_MANA_MEM_RELEASE` diagnostics, off by default | memcap1046: 34,500 games, 0 differing; heartbeat RSS 7.8 GB vs 24.8 GB uncapped on the same jobs |
| `c2d7d3ff5` | Forecast-divergence fix in `Play.cpp` `AddedPlanPaymentScript`: when the recorded plan's complete apply provably consumes the certificate, it keeps the certificate its search paid with. Plus a unit test | 1,800-game identity check; only EDF 1517114 changes, and it wins T4 again |

Known gap in `c2d7d3ff5`: plans with nested continuation records on their main actions still use the old fallback.

CPU levers that are left need a design decision:

- the AskImpl gate subset count, about 1,248 s on fresh1036;
- WalkExtra, an estimated 1,400–2,000 s, which almost never admits;
- EDF 1517033 alone spends 382 s in 7.38M full-solve refusals.

These are why JumboCactuar loses its two games at play budget.

## Open defect: EDF 1519700 (a completeness gap in both arms)

At d8/b0 the original wins T5 and A wins T6, with no forecast divergence. Root-caused by the edf1053 agent; its
handoff is `logs/mana-proto-a/fresh1049-complete/recover/edf1053-handoff.md`.

- **The gap is in TurnSolver, and both arms have it.** A main-loop plan with several breakpoints (mid-turn
  draws, spell resolutions) builds its `bp_all` variants as **rank k at every breakpoint**, plus a fixed default
  continuation. So "rank 1 at breakpoint 0, rank 2 at breakpoint 1" can't be built at any budget, and which
  lines are reachable depends on list order.
  - Code: `BpDeriveContinuationList` post step, about `src/ai/TurnSolver.cpp:148100`; `BpUnbranchedCanon`, about
    line 155530.
- **How A loses 1519700:** A's added Emiel+Cloud plan sorts above plain Cloud of Faeries at breakpoint 1, which
  moves the original's kill out of reach.
- **The reverse cases:** EDF 1519243 and 1519309 at d8/b0. A finds T5 and T3; the original only T6 and T4.
- **The rejected fix:** a reordering lever, `MTG_MANA_AUGMENT_ADDED_BEHIND`, fixes 1519700 but loses 1519243
  and 1519309. It is committed **default OFF** on `wip/mana-proto-a-edf-20261213` (head `c74708243`) and was
  **not** brought into this branch.
- **Instruments it added**, print-only: `MTG_BP_CANON_TRACE=<turn>`, and a `KILL` line under
  `MTG_FSW_TRACE=1 MTG_FSW_TURN=<t>`.
- **Fixture:** `test/scenarios/edf_mana_a_added_behind_bp_all_t5.json`.

## In flight at handoff

Both jobs below were started by the Claude session. **If that session closes, both stop.** Check them before
doing anything else.

1. **fresh1055**, the sixth population, in the big-run slot.
   - Setup: seeds 1521000–1521999, i137, 28 workers, `FRESH_RSS_CAP_GB=30`.
   - Started 2026-12-14 00:19 UTC; at 01:32 UTC it had 15,816 games done, 28/28 workers busy, RSS 11 GB.
   - Expected finish: about 02:20–02:40 UTC.
   - Status: `S8/fresh1055.log` (look for `fresh rc=`, `fresh1017 analysed:`, `final rc=`) and the heartbeat in
     `S8/fresh1055/batch.err`. Results go to `S8/fresh1055/result.json`.
   - **If it died before `final rc=0`**, resume it:

     ```
     cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a
     FRESH_NAME=fresh1055 RESUME_WORKERS=20 RESUME_RSS_CAP_GB=30 python3 logs/mana-proto-a/fresh1017-prep/resumeN.py
     FRESH_NAME=fresh1055 python3 logs/mana-proto-a/fresh1017-prep/analyze1017.py
     ```

     `resumeN.py` re-runs both arms of every incomplete chunk.

2. **bpcomp1057 agent**, a Claude subagent working on the real fix for the gap above.
   - Where: worktree `mana-proto-a-fd`, branch `wip/mana-proto-a-bpcomp-20261214` (started at `c74708243`),
     scratch `S8/bpcomp1057/`.
   - Brief: `S8/bpcomp1057/brief.txt`, copied to `logs/mana-proto-a/fresh1049-complete/recover/bpcomp1057-brief.md`.
   - Goal: make composite multi-breakpoint lines reachable regardless of list order at unlimited budget. The
     added work is budget-staged: a finite budget first spends on what it reaches today. It applies to both arms.
   - Evidence it must bring back: 1519700, 1519243 and 1519309 in both arms at play and at d8/b0; a branch
     census; units and CPU; and a quality sample at play settings.
   - **If its result never reaches you**, check:
     - its branch log (`git -C .claude/worktrees/mana-proto-a-fd log`);
     - `logs/mana-proto-a/bpcomp1057-handoff.md` in that worktree, if it wrote one;
     - `S8/bpcomp1057/`.

     Then continue from that brief yourself. Make sure no build of its is still running before you touch that
     worktree.

Status timers: the Claude session's 2-hourly timer dies with it. Per CLAUDE.md, any long run touching
12:30–20:00 UTC needs a waiter plus a 2-hourly status check (Codex: use `yield_control()`/`notify()` with a
PID-based waiter).

## Next steps, in order

1. **When fresh1055 finishes:**
   - Publish it:

     ```
     mkdir -p logs/mana-proto-a/fresh1055-complete
     cp -r S8/fresh1055/{all-games.json.gz,main69-table.md,manifest.json,meta.json,result.json,wall} logs/mana-proto-a/fresh1055-complete/
     ```

   - Replay every later game at d8/b0 by running `recover1019.py` directly; it calls `box_lane` itself, so never
     wrap it:

     ```
     RECOVER_BINARY=$S8/mtg-i137-fd python3 logs/mana-proto-a/fresh1017-prep/recover1019.py f1055 Deck:gi ...
     ```

     It reads the fresh1017 job templates. These were verified identical to fresh1049's for AA, EDF,
     JumboCactuar and NivMizzetCombo; check any other deck the same way.
   - Classify forecast divergences by arm; the snippet in the checkpoint's fresh1051 notes shows how.
   - Update the checkpoint, commit with `git add -f` for logs, push and report.
2. **Keep the big slot busy.** Start the next population as soon as the previous one finishes. Copy the
   fresh1055 launch chain from the checkpoint, use the next seed block (1522000+), and pick a name not used in
   `S8/`. The fresh1055 chain, with only `FRESH_NAME`, `FRESH_SEED` and the log name to change:

   ```
   cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a; S8=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8
   export FRESH_NAME=fresh1055; FRESH_SEED=1521000 FRESH_CHUNKS=100 FRESH_WORKERS=28 FRESH_RSS_CAP_GB=30 \
     FRESH_BINARY=$S8/mtg-i137-fd FRESH_BINARY_SHA=9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af \
     FRESH_SRC_TREE=af72a96edba169359c4d9b0ca5653be1109c6c9a FRESH_SRC_COMMIT=$(git rev-parse c2d7d3ff5) \
     python3 logs/mana-proto-a/fresh1017-prep/freshN.py > $S8/fresh1055.log 2>&1; rc=$?; echo "fresh rc=$rc" >> $S8/fresh1055.log
   n=0; while [ $rc = 137 ] && [ $n -lt 3 ]; do n=$((n+1)); RESUME_WORKERS=20 RESUME_RSS_CAP_GB=30 \
     python3 logs/mana-proto-a/fresh1017-prep/resumeN.py >> $S8/fresh1055.log 2>&1; rc=$?; echo "resume$n rc=$rc" >> $S8/fresh1055.log; done
   [ $rc = 0 ] && python3 logs/mana-proto-a/fresh1017-prep/analyze1017.py >> $S8/fresh1055.log 2>&1; echo "final rc=$? (engine $rc)" >> $S8/fresh1055.log
   ```

   `freshN.py` asserts the source tree matches `FRESH_SRC_TREE`; for a new binary, set all four `FRESH_BINARY*`
   and `FRESH_SRC*` values. A population takes about 2 h on 28 workers (32 cores).
   When bpcomp1057 delivers a candidate binary, the next population should run on that binary instead,
   because its fix changes **both** arms.
3. **When the bpcomp1057 candidate arrives:**
   - Identity and quality checks per its brief.
   - A 69-deck population.
   - d8/b0 on every later game.
   - If it passes, cherry-pick it into this branch and report to the user. It changes the original engine's play
     too, so say that plainly.
4. **JumboCactuar's budget losses** (net +2, both games identical at d8/b0) need the CPU levers listed above.
   Raise the gate-subset and WalkExtra questions with the user as design questions, with numbers.
5. **Smaller open items:**
   - the nested-continuation-records case of the forecast-divergence fix;
   - the EDF 1504558 land-step gap;
   - forecast divergences in the original engine.

## Open question for the user (surface it, never block on it)

- **Should EDF 1519700 block adopting A?** It fails the d8/b0 bar, but the cause is a gap the original already
  has, and A is net ahead on this mechanism (1 game lost, 2 gained at d8/b0).
  - Recommendation: don't block A on it; fix the gap for both arms (bpcomp1057).
  - Asked 2026-12-14; no answer yet.

## Machine rules learned the hard way

- **Builds:** only via `./build.sh`, through the small lane:
  `bash scripts/box_lane.sh --slots 2 --cap-gb 4 -- ./build.sh`.
  - `box_lane.sh` is **not executable** on this mount, so always call it via `bash`.
  - Never nest `box_lane`.
  - Wait about 200 s after editing C++ before building (9p clock lag). Never edit C++ while a build is running.
  - **No PGO builds while other sessions are live** (one OOM'd the box on 2026-12-13). Use Release with an RSS cap
    of about 30 GB.
- **Runs:** one big engine process at a time. Small jobs use at most 2 slots of the lane. Never start the play
  viewer. Never touch `references/`.
- **Session close:** run `python3 scripts/check_references_safe.py`.
