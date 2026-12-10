# Prototype A (resource-time solver) -- handoff 3, 2026-12-10

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a`, branch `wip/mana-proto-a-20261210`, rebased on the
harness `0ab75bbd7` (origin/wip/mana-spike-harness-20261210). Pushed. Nothing touches play (every shadow run: identity
IDENTICAL). The §9.3 report is `docs/design/mana-proto-a-report.md`; its five-deck numbers come from run `a5-five20`
(see "Running"), still partial at handoff.

## Session 5 (2026-12-10) -- IN-PLAY measurement -- READ THIS FIRST
- Lever `MTG_MANA_SOLVER_PLAY` (default OFF; heurarm slot `MANA_SOLVER_PLAY`, so a manifest's `flags` block runs both
  arms in ONE batch): `src/ai/manasolve/Play.{h,cpp}`; hooks in `TurnSolver.cpp` (gate chain in EnumeratePlansCore:
  `const int sv = ...`; Solve::consider: `int sv = -1; ... mc_sv`). Diagnostics: `MTG_MANA_SOLVER_PLAY_STATS=1`
  (per-game `[mana-play]` line: CPU, win turn, final-state fingerprint, gate/consider counters),
  `_AUDIT=1` (engine-apply check of every verdict: downstream waste), `_AUDIT_TRACE=<n>`, `_SLOW_US=<us>`.
- Driver: `scripts/mana_inplay.py --name <run> --games N [--audit]` (one pooled batch, both arms, seeds/gi 950000+).
- Identity: lever OFF == HEAD (mtg-d6) on 96 games, six decks (digests + units identical): `build/scratch/mana-proto-a/ident/`.
- Cost alternatives: `MTG_RESOURCE_AURA_DOM` (default ON, sound: 0 verdict changes Sea / EDF / AA, but it removes
  nothing: every inter-arrival window holds the next Aura's own bill) and `MTG_RESOURCE_ORDER_RULE` (default OFF: v1
  3,672 / v2 663 new Sea refusals of engine-paid lines -> not kept). Corpus runs `c-e1-*`, `c-e2-*`, `c-e3-sea`.
- Binaries: `build/scratch/mana-proto-a/mtg-e1` (lever + aura-dom), `mtg-e2` (+ slow / audit traces), `mtg-e3`
  (+ order rule v2) = the in-play binary.
- RESULTS: report §8 (`docs/design/mana-proto-a-report.md`). In-play run `ip500` (6,000 games, one batch, d5 b20,
  gi 950000-950499): CPU Sea +136%, Jumbo +62%, Elves +24%, Niv +48%, EDF +464%, AA +310%; paired d(turn) Jumbo
  +0.056 +- 0.011, Elves +0.034 +- 0.008, AA +0.045 +- 0.010, others neutral. Audit run `t1` (20 games/deck) gives the
  downstream waste. Logs: `logs/mana-proto-a/inplay/{ip500,t1}/report.md`; scratch `build/scratch/mana-proto-a/inplay/`.
- Nothing is running.
- Remaining, in order: (1) EDF/AA cost: a cycle-breaking order-free bound (no Aura funds itself or an Aura that funds
  it) so unpayable Aura stacks skip the order search -- sound, would remove most of EDF's +464%; (2) Elves: the
  Archdruid-style Elf-count scaler growth (tap window); (3) AA: the activation-count sentinel billed literally (R2);
  (4) Jumbo: check whether the engine apply really resolves [Wild Growth, Jumbo Cactuar, Arbor Elf] on T3 of gi 950027
  (`build/scratch/mana-proto-a/rc/j.err`), then root-cause; (5) re-run `mana_inplay.py` after each; (6) Stage 2 per §8.3
  only if the USER wants option A pursued.

## Session 4 (2026-12-10)
- Commit: see `git log` (one commit on top of a43bd2bb8): R13 (Remand rider), R4b (energy in the memo key), R9 (wild
  stash), R12 (Generator Servant pre-pass + the creature-spell haste take, two passes), trace extras
  (`MTG_RESOURCE_TRACE` now prints the solver's own certificate result, the starting float and the haste stash),
  `scripts/mana_regress.py --breaks`. Unit tests (manasolve / resource / certificate / LineQuery) pass.
- Per-fix binaries + corpus runs (same corpus as session 3): `build/scratch/mana-proto-a/mtg-d1..d6`
  (d1 = b3+R13, d2 = +R4b, d3 = +R9, d4 = +R12 v1, d5 = +R12 v2, d6 = +R12 v3 = HEAD); corpus runs `c-d<k>-{sea,jen,ea}`; per-fix
  regressions `build/scratch/mana-proto-a/var/reg-<base><new>.txt` (`var/regb.sh <base> <new>` = reg.sh with --breaks).
  Driver logs: `var/progress2.txt`, `var/corpus2.sh`, `var/corpus5.log`.
- Report §1.1 (per-fix table + running rework share) and §5 (extra search) are filled; §1.2 rows updated.
- HARNESS CAVEAT found: the site arm is not byte-stable across binaries -- AA game 6's record stream shifted by 10
  records between d2 and d3 (search units 594,178 vs 594,134 on identical-play runs), and every "break" mana_regress
  reports in that game is an alignment artefact. Check `records:` for UNALIGNED and split by game before trusting a
  break count.
- Open groups after session 4, cheapest first: R3 (read `Plan::mihail_pay_choice`; contained), R7 (Lodge step is an
  engine NO-OP when unpayable + best-Elf re-tap; contained), R11 (the engine's ETB untap pick; now the LARGEST EDF
  residual: R9 turned 12,325 EDF Unmodeled records into "already tapped" certificate failures), R14 (AA "set-aside
  exceeds the floating pool" exposed by R6, 550 records, not root-caused), R2 (churn risk), R1/R1b (harness).

## Session 3 (2026-12-10) -- READ THIS FIRST
- Commit `1fca65a1c` (on harness `de86c2059`): R6, R8, R4 fixed; shadow COST mode; per-game site sampling;
  `scripts/mana_cost.py`, `scripts/mana_regress.py`. Unit tests 22/22.
- Report `docs/design/mana-proto-a-report.md` rewritten. If it still holds the placeholders PERFIX_TABLE / XSEARCH:
  fill PERFIX_TABLE from `build/scratch/mana-proto-a/var/reg.sh b0 b1`, `reg.sh b1 b2`, `reg.sh b2 b3` (corpus runs
  `c-b<k>-{sea,jen,ea}`, progress in `build/scratch/mana-proto-a/var/progress.txt`, runner PID in var/run2.pid) and
  XSEARCH from `python3 build/scratch/mana-proto-a/var/xsearch.py <worktree>/build/scratch/mana-shadow/c-b3-sea/site.err`.
- Key findings: Sea new harness: 0 solver refusals of engine-paid lines at every site; all 11,765 disagreements are
  solver-pays with certificate pass. MEASURED cost (run k1): solver on every call = +210% Sea, +171% Jumbo, +128% EDF
  game CPU; volume at gate/consider/spwf dominates; the session-2 "-31%" estimate was wrong (left out gate/consider).
  Optional: re-run `mana_cost.py --name k2` with the new mtg-b3 for the outer-only tfcs split.
- USER/coordinator rulings this session (verbatim in the brief): per-fix table (gained / broke / rework), contained vs
  churn-risk classification, running share of fixes needing rework.
- **b0->b1 (R6) per-fix result, round 2 (records now ALIGNED 1:1):** 0 changes on Sea (oracle 26,575 + site 447,478),
  Jumbo / Elves / Niv (oracle 11,600 + site 44,626) and EDF (site 790,270). AA site 1,865,708: gained 40,077
  (34,869 UNMODELED->OK, 23,517 OK->GAIN, 3,373 MISS->OK), broke 3,339: 1,730 OK->FALSE-PAY "'Accomplished
  Alchemist' is already tapped" (Crab Umbra on the Alchemist: the newly modelled source exposes R2's re-tap
  certificate, NOT an R6 logic error), 1,441 OK->CERT-SHAPE (payments past the script's end = R1b), 162
  GAIN->FALSE-PAY "set-aside exceeds the floating pool" (stash accounting, R12-like). No rework of earlier fixes.
  Full output: build/scratch/mana-proto-a/var/reg01.txt. Still to run: reg.sh b1 b2, reg.sh b2 b3.
- Open groups, cheapest first: R12 (Generator Servant haste {C} stash, Niv), R13 (in-line Izzet Signet fed from the
  float), R9 (wild float), R7 (Lodge), R11, R3, R2 (churn risk: time grid). R1/R1b are harness/caller.

## Done (commits, oldest first)
- `bb18e4a64` the three handoff-1 certificate failures (painland faces = `Lane::alt` shared-cap alternatives; Karoo names
  one letter; fed filters tapped after feeders + `feed_color`), tap-ahead script form (ETB untappers), bare `tfcs` bill.
- `bb2d2ec08` fixed-colour Aura bonus = `Lane::role -1`; in-line card numbers (`Source::cert_num`, `HandNumber`); Auras on
  filter hosts; Auras are order-search enablers; `PainFaces`; in-line Signets; `MTG_RESOURCE_TRACE` (+`_TURN`).
- `b0a283bb8` order-free bound before the order search; fail_step bisection; board-part cache (`BoardFingerprint`;
  `MTG_RESOURCE_BOARD_CHECK=1` validates: 0 mismatches on Sea 200); wild floats (single-payment lines); unpinned Sprawl =
  provider `EtbChosenColor`; memo keys in-line numbers; ENGINE: `ApplyPreTapImpl` hybrid filter honours
  `PreTap::feed_color` (certificate-only; play never sets it).
- `b94e67767` `EffectOfActivation`, `UntapperLanes` (Arbor/Satyr), `EffectOfScalerGrowth`, `Source::until`, the untap
  first-tap rule in the certificate, continuation refusals, fed-filter candidates at Aura arrivals / untaps.
- Last commit (this handoff): R5 (`FindSrc` matches `cert_num`) and R10 ({0} equip `payments = 1`) + the report.
  Built (binary `build/scratch/mana-proto-a/mtg-a6`): unit tests 19/19 and the Sea repros clean; not yet measured on EDF / Jumbo.
- Results: Sea 200 games H2 26,575/26,575 agree with the engine, 0 false payables, 0 site certificate failures. Unit
  tests 19/19 at `b94e67767` (`build/Release/mtg-test -tc="manasolve*,resource solver*,*certificate*,*null prototype*,*LineQuery*"`).

## Running
- `a5-five20` (binary `mtg-a5` = `b94e67767`): `scripts/mana_shadow.py --solver resource --decks jumbo,niv,elves,edf,aa
  --games 20 --threads 12 --name a5-five20 --bin /workspaces/MagicDeckTester/build/scratch/mana-proto-a/mtg-a5`. Driver
  PID in `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/a5-five20.pid`, log `.../a5-five20.log`, report
  `logs/mana_shadow/a5-five20/report.md` when done. MY run (killable). Jumbo/Elves done; EDF/AA/Niv oracle arm slow
  (Niv: 0 records after ~25 min). If it is still slow, rerun without Niv or with `--games 10`.
- Group residuals: `python3 /workspaces/MagicDeckTester/build/scratch/mana-proto-a/ana2.py <oracle.err> <JobName> [N]`
  (JobName e.g. `EldraziDisplacerFlicker`, `AccomplishedAlchemist`).

## Remaining, in order
1. When `a5-five20` finishes, fill §2 of the report with its per-deck H2 table and
   site table; regroup with `ana2.py`; commit + push.
2. Fix the local residual groups in the report's §1 table, cheapest first: R6 (Alchemist lifegain growth in
   `EffectOfScalerGrowth`), R8 (Cavern `colored_creature_only` + `creature_route`), R4 (energy: alt faces + one shared
   node in `RunFlow`), R7 (Wirewood Lodge), R3 (`EffectOfTriggerPayment`), R2 (K activations as sub-positions), R11.
3. Rebase onto the harness when the coordinator says the harness R4/R5 fix is pushed; re-measure the gate / apco /
   consider site rows (until then their refusals are unconfirmed).
4. Cost: the order-search first-leaf idea and the aura-window dominance test (report §5).

## Method notes
- Build: `MTG_BUILD_JOBS=8 ./build.sh release -- --target mtg mtg-test`, 200 s after the last edit (9p). Copy the binary
  to `build/scratch/mana-proto-a/mtg-aN` before a run. Single-game trace: `MTG_MANA_SHADOW=resource
  MTG_MANA_SHADOW_SAMPLE=1 MTG_RESOURCE_TRACE=1 MTG_RESOURCE_TRACE_TURN=<T> <bin> <deck> --profile <p> --games 1 --seed S
  --game-index G` (add `MTG_MANA_ORACLE=2` for the oracle shadow). The trace prints the line model, the certificate and,
  for a refusal, whether the ENGINE's own apply realises the plan (`engine-apply=pass` = a real defect).
- `--sample 1` gives the warm (realistic) cost; sample 64 the cold upper bound. A sample-1 run of 10 Sea games writes
  ~570 MB of stderr.
- The oracle at `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_ONLY_TURN=<T>` prints its frontier payments (how many payments the
  engine asks per step: the source of the R3/R10 shape findings).

## Reading list (targeted)
- `docs/design/mana-proto-a-report.md` (all); design doc §9.1.1 / §9.3 / §9.4 (`docs/design/unified-mana-payment-solver.md`
  937-1030).
- `ResourceSolver.cpp`: the top-of-file comment, then by function (`grep -n '^[A-Za-z].*('`): `BoardSourceOf`,
  `EffectOf*`, `BuildLine`, `GroupsFor`, `BuildCertificate`, `SolveUncached`. Do not read the whole file at once.
- `Certificate.h` (per-step rule), `LineQuery.h` (Step / Pins / Certificate).

## USER rulings (verbatim, 2026-12-10)
- "I think we absolutely need to prioritize any redesign options that seem promising and don't have to make significant negative concessions even expecting some performance losses."
- "The size of the performance losses are something we will have to discuss. For now we can prototype some solutions and make a call based on what we find."
- "they don't need to 100% work out of the box against the oracle for the options we prototype, but it should be apparent that fixing the issues will be doable without extreme effort. From what you were saying of the previous design it sounds like it was too inflexible for what we need and that is a big reason why we were unable to get it to converge in around 1.5 months."
- On extra search: "With the extra search I think it could be okay under some circumstances, but I would want to review them because we want to keep this to a minimum. Most cases we want to be solved without any extra search." / "The review can be done post-implementation and usage so that you don't get stuck waiting on me, but it should be surfaced for my review at some point." / "Naturally, you may also find a specific addition adds a lot of cost. In that case, you would want to look for an alternative anyway."
- Coordinator 2026-12-10 (not a USER ruling): the harness R4/R5 defects (gate / apco / consider subset queries omit the
  credited land drop; consider's engine payable is not final for land-Aura subsets) are being fixed on the harness branch;
  treat refusals at those three sites as unconfirmed until then.

Brief constraints: `./build.sh` only, MTG_BUILD_JOBS=8; no `timeout`; <= 12 threads for shadow batches; binaries and
scratch under `build/scratch/`; never push phase-1-2-deck-analyzer, run tiers, accept GT or touch `references/`; push only
this branch; hand off past ~250K context.
