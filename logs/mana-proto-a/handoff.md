# Prototype A (resource-time solver) -- handoff 3, 2026-12-10

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a`, branch `wip/mana-proto-a-20261210`, rebased on the
harness `0ab75bbd7` (origin/wip/mana-spike-harness-20261210). Pushed. Nothing touches play (every shadow run: identity
IDENTICAL). The §9.3 report is `docs/design/mana-proto-a-report.md`; its five-deck numbers come from run `a5-five20`
(see "Running"), still partial at handoff.

## Session 8 (2026-12-10) -- convergence run, fallback payer, consider cache, dominance -- READ THIS FIRST
Stopped early on the coordinator's instruction (near the context limit). USER rulings: unchanged (verbatim in the
Session 6 section and at the bottom), PLUS the USER's rulings on ordering cases A-E, verbatim in
`logs/mana-proto-a/ordering-rulings.md` (committed in 964088faf; NOT acted on yet -- the coordinator said not this round).
- Commit: `964088faf` (WIP, compiles; checks pending) + this handoff commit. Binaries: `s8/mtg-h0` = HEAD 6fed29a40 src
  (= session 7's mtg-g11), `s8/mtg-h1` = fallback + consider cache, `s8/mtg-h2` = 964088faf (h1 + dominance).
  (`S8 = /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8`.)
- What 964088faf adds (all default OFF in play; the two augment cuts default ON *within* augment, `=0` restores session 7):
  * `MTG_MANA_FALLBACK_PAY` (per-job heurarm slot; arm `augfb` in scripts/mana_inplay.py): FallbackPay (Play.h) -- only
    after the engine's cast payment failed, A is asked for that ONE cast on the current board; its certificate is served
    by a SAFE `manaoracle::RealPayScope` while the site's own payment call runs once more. Hook sites: TWO (apply_one in
    ApplyPlanDirect, after the reserved-host retry; AIEngine::CastSpellFromHand, same place) + `CastRiders::src_action`
    (set by CastRiders::Of). Casts only; activations / puts are further sites (ApplyPlanDirect ~88247 / ~88600 and their
    executor twins). Skipped on an oracle/certificate-scripted board (t_hook) and inside A. `[mana-play]` gets `fb=`
    (asks/apay/paid/refused/nocert/nofit/ns); with the audit, `afb=` (forced replays) and `afb<site>=` = A-admitted lines
    the engine drops that the fallback realises (compare with pay_drop / pay_drop_cert in the site field).
    Containment verdict so far (not yet measured): CONTAINED as a hook (2 cast sites + riders pointer, no copy, no
    plan-wide certificate, no breakpoint issue: it acts on the board as it stands). Its YIELD is the open question:
    it recovers only drops whose failing cast is payable on the board the engine's earlier payments left; a drop caused
    by an EARLIER mis-tap needs the plan-wide certificate (Stage 2). The afb numbers answer this.
  * `MTG_AUGMENT_CONSIDER_CACHE` (exact by construction; check with KEY_CHECK kcx=0): the consider board cached per
    (scope, phase, hold) -- `TurnSolver::UndecidedLandHold` / `BoardWithLandHold` split BoardWithPlanLandDrop's undecided
    branch -- and the fast memo probe on it (`ResourceAugmentMemoProbeOn`, its own AugPre slots, cleared with the boards).
  * `MTG_AUGMENT_DOMINANCE` (+ `_CHECK` diagnostic, `domx=`): a gate subset = an already-refused subset of the scope +
    only PURE consumers (`ResourceAugmentCandPure`) is refused before the full route. Argument in the Play.cpp comment;
    it must be checked empirically (domx=0) -- a cost reducer or a life-gain spell feeding a board Alchemist could be
    "pure" by the AugCand fields and break monotonicity. If domx > 0, tighten the purity test or drop the lever.
- RUNNING (mine, killable; their completion wakes NO agent):
  1. Convergence run `c8`: driver pid in `$S8/c8/driver.pid` (4131356), DONE marker `$S8/c8/DONE`. ONE pooled batch,
     32 threads, `mtg-h0`, `MTG_MANA_ORACLE=2`, every ledger deck x {off, augd} (per-job heurarm flags), the first N games
     of each deck's latest ledger block (same seed / game index), N sized to ~6000 core-s per deck per arm (3..500 games;
     `$S8/c8/meta.json`). Started 09:13 UTC; ~2-3 h. Read it with `python3 $S8/conv.py tally c8` (per deck/arm ISSUE
     counts by class, decks clean on the sample) and `python3 $S8/conv.py sigs c8` (-> `$S8/c8/sigs.json`, normalised plan
     signatures per deck/arm/class for the (a)-(d) grouping). A copy of conv.py is in `logs/mana-proto-a/conv8/`.
  2. `$S8/chk1.sh` (box_lane, 2 threads; progress `$S8/chk1.progress`, CHK1-DONE): lever-off identity of mtg-h1 vs HEAD
     (`$S8/ident/run.log`, sorted diff, must say IDENTICAL), then `s8k` (augd + augfb, 8 games/deck, --audit, KEY_CHECK:
     kcx must be 0; fb= / afb= numbers), then `s8c0` / `s8c1` (augd with the consider cache off / on: per-game fp must
     match). Reports `logs/mana-proto-a/inplay/s8*/report.md`, raw `build/scratch/mana-proto-a/inplay/s8*/batch.err`.
  3. `$S8/chk2.sh` (pid `$S8/chk2.pid`, waits for CHK1-DONE; progress `$S8/chk2.progress`, CHK2-DONE): identity of
     mtg-h2 (`$S8/ident2/run.log`), `s8d` (DOMINANCE/KEY/PREFILTER checks: domx, kcx, pfu all 0), `s8d0` / `s8d1`
     (both cuts off vs on: per-game fp and win turn must match).
- chk1 RESULTS (finished after the handoff was first written): lever-off identity of mtg-h1 == HEAD (96 games, sorted:
  IDENTICAL); KEY_CHECK kcx = 0 on all six decks (8 games each, consider probe included); consider cache off vs on:
  48 / 48 games identical fp and win turn. FALLBACK PAYER (s8k, 8 games/deck, augfb): ~576K asks in play, A pays 4 (all
  4 failed to fit the site's bill), paid 0; the audit's forced replays of the A-admitted dropped lines (AA 55, EDF 448,
  Niv 69, Sea 55 dropped; 26 / 416 / 65 / 55 of them replay by A's whole-line certificate) realise 0 (afb = 0 everywhere,
  every forced ask refused by A). Play augfb == augd on 48 / 48 games. VERDICT: contained, but useless -- on the board
  the engine's earlier payments leave, the failing cast is NOT payable (A agrees with the engine); every drop is a
  cross-step mis-payment, so recovery needs the earlier payments re-made (the plan-wide certificate / a rollback), not a
  per-cast fallback. It also costs CPU (fb ns up to ~0.7 s/game). Keep it default OFF; propose deleting it in §10.
- c8 ATTEMPT 0 DIED at 10:14 UTC (rc=137): the RSS cap (40 GB) with 28 Melira Pod oracle games in flight (the manifest
  was cost-sorted, so one heavy deck filled the workers). 1,934 of 4,080 jobs finished. RESUMED at ~10:20 UTC as attempt
  1: `conv.py resume c8 --bin mtg-h0 --threads 20` (driver pid 7504 in `c8/driver.pid`; the remaining jobs round-robin by
  deck; 20 threads = a deliberate memory exception, reason: the RSS cap; DONE marker `c8/DONE`). Attempt 0's output is
  `c8/run.0.{out,err}`; `conv.py tally|sigs` read every attempt and count an err line only for a job its own attempt
  finished. If attempt 1 dies too, run `conv.py resume c8 --bin <mtg-h0> --threads 12` again.
  Partial (attempt 0, finished jobs only; NOT the result): ISSUE totals off -> augd: APPLY-DROP 898 -> 1,203,
  APPLY-DROP-ORDER 428 -> 413, ENUM-GAP 1,144 -> 1,151 (augment removes almost no gate gaps), ORACLE-GAP 621 -> 592,
  DOMINATED-CREATURE 1,285 -> 1,301, CAPPED-DECISION 17,285 both, CAPPED 123 both, UNMODELED 225 both; clean decks on the
  sample 14 -> 14; more issues on augd: boars 402 -> 412, bruna 89 -> 104, mirrorwing 1,268 -> 1,420, cyclone 414 -> 525.
  First lead for the (a)-(d) grouping: why ENUM-GAPs survive augment (A refuses them? sac-for-mana "eat" payments --
  Goblins -- or the oracle's menu enumeration not reaching augment?). Check one augd ENUM-GAP with MTG_RESOURCE_TRACE.
- Remaining, in order:
  1. Read chk2. Any non-IDENTICAL, kcx, pfu or domx > 0: fix or drop that lever before anything else.
  2. Convergence (task 1): when c8 is DONE, tally + sigs; report per deck MISS off/on by class, decks clean off -> on
     (on the sample), and group the remaining MISS: (a) A does not model it (augd ENUM-GAP left), (b) the payer drops a
     line (APPLY-DROP; new-in-augd = lines A admitted), (c) ordering (APPLY-DROP-ORDER, and ENUM-GAPs whose payment needs
     another order -- now covered by the USER's rulings), (d) other (ORACLE-GAP / UNMODELED / CAPPED / CAPPED-DECISION /
     DOMINATED-*). Measurement only: no ledger edit, no accept.
  3. Fallback payer (task 2): the `s8k` afb numbers on 8 games; then 50 games/deck `--arms augd,augfb --audit` for
     realised/dropped, and play identity augfb vs augd (fp / win turn per game). Write the containment verdict.
  4. CPU (task 3): with chk2 clean, the 50-game interim (`--arms off,augd`, gi 950000) then ONE pooled ip500 at the end
     (`--games 500 --arms off,augd --gi0 950000 --threads 32`, MTG_PGO=0 -- mana_inplay.py takes --bin, use mtg-h2 or
     later). Session-7 per-route time (s7e, 50 games augd): Sea consider 3.6 s (memo hits 1.4 s, the landed board's cost
     -- the consider cache's target), Sea gate 2.7 s; AA gate bound 1.7 s + direct refusals 3.3 s; EDF gate bound 3.0 s +
     refusals 1.7 s + prefilter 1.1 s (the dominance's target). Remaining §9.5 levers if still short: IsEnabler cache by
     board-part key + step fragment, one board-source copy.
  5. Unit tests (task 4): `./build.sh release -- --target mtg-test` ONCE with full cores (after c8 finishes), then
     `mtg-test --source-file=*manasolve*` and the mana tests (test_mana_payment, test_mana_oracle, test_keep_mana*,
     test_sea_creatures_mana, test_izzet_mana_fidelity); a test expecting a non-rule reorder becomes an ordering case.
  6. Report §10 (convergence table, (a)-(d), fallback verdict, CPU before/after, unit tests), commit, push
     wip/mana-proto-a-20261210, `gh run watch <id> --interval 60 --exit-status` in the background (CI for 964088faf+ not
     yet checked; last known red was fixed in a91a2fff7).
  7. Encode the ordering rulings (ordering-rulings.md) + re-run the order census.

## Session 7 (2026-12-10) -- augment CPU, extension OFF, R15, ordering cases -- READ THIS FIRST
- USER rulings: unchanged from session 6 (verbatim below, in the Session 6 section). The target for augment stays "a few
  percent CPU at most on every deck, budget essentially untouched"; ordering cases are PROPOSALS only (USER agrees each).
- Commits: `bb2508658` (code: cuts, R15, key fixes, ext OFF, diagnostics), `a91a2fff7` (session-6 agent: test rename + my R15
  unit tests), `14a810716` (CI notes), `bc11a9b6a` (report, reports, regression outputs) + this handoff commit.
- Checks: lever-off play == HEAD `2b80aabba` on 96 games (`s7/ident/run.log`, sorted: IDENTICAL); manasolve unit tests
  20/20 (`mtg-test --source-file=*manasolve*`, incl. the two R15 tests); PREFILTER/KEY checks 0 on 24 games x 6 decks.
  Report: `docs/design/mana-proto-a-report.md` §1.1 (session-6 per-fix rows), §9.2 (Elves corrected), §9.3 (ip500s6
  4-arm table + extension decision), §9.4 (ordering cases), §9.5 (CPU diagnosis, cuts, funnel), §9.6 (R15).
- Binary of every session-7 measurement: `build/scratch/mana-proto-a/s7/mtg-g11` (= `bb2508658` src).
- Results: ip500s7 (`logs/mana-proto-a/inplay/ip500s7/report.md`): augd CPU Sea +19.7%, Jumbo +9.4%, Elves +5.6%,
  Niv +2.5%, EDF +8.2%, AA +17.5% (was +26.7 / +24.9 / +5.0 / +6.7 / +18.1 / +31.0); quality unchanged (no deck slower,
  EDF 3 faster games + 1 win). Mode 1 with R15: Elves d +0.034 -> +0.004.
- Elves 950093: NOT an engine bug (Concordant Crossroads was on the battlefield); fixed in A as R15.
- Extension (`MTG_MANA_SOLVER_AUGMENT_EXT`): default OFF (direct-only matched it on quality everywhere).
- Diagnostics added: `MTG_AUGMENT_PREFILTER_CHECK=1` (pfu=), `MTG_AUGMENT_KEY_CHECK=1` (kcx=), `MTG_AUGMENT_BOUND_TRACE=1`,
  `MTG_RESOURCE_DINIC=0`, `[resource-order-stats]` census under `MTG_RESOURCE_ORDER_SEARCH=1` +
  `scripts/mana_order_cases.py`. `[mana-play]` now carries `t<site>=` (ns per route), `pf=` (prefilter asks / refusals /
  scope rebuilds / candidate builds), `pfu=`, `unscoped=`, `kcx=`.
- Remaining, in order: (1) the consider-site lever (9.5: expose the greedy land choice, cache the landed board per
  (scope, land), fast probe for consider) -- Sea's biggest remaining cost; (2) the full-route refusals (per-step K/A
  exclusion after checking GroupsFor's no_pos for re-tap groups; cache IsEnabler; one source copy); (3) re-measure on
  500 games after each, with the PREFILTER/KEY checks at 0; (4) the ordering cases wait on the USER (9.4); (5) R11, and
  the late-grant R15 extension (a grant after an in-line dork, a board dork cast earlier this turn) if wanted.
- Running jobs: none at handoff (session-7 chain `s7/chain7.sh` finished: CHAIN7-DONE in `s7/chain7.progress`).

## Session 6 (2026-12-10) -- AUGMENT mode, no order search -- READ THIS FIRST
- Commits: `9748aafa3` (WIP: augment, no order search, cycle bound, AA loop, Jumbo untapper growth, budget binds) + the
  session-6 commit after it (verdict cache, report §9). Report: `docs/design/mana-proto-a-report.md` §9 (9.1-9.2 written;
  9.3+ = measurements, to fill from the chain below).
- USER rulings this session (verbatim, via the coordinator):
  * "It is kind of rough that the quality is degraded. We should work to avoid that. It might be best to avoid making the
    costs searched as much as possible. Technically we shouldn't need them to be searched in most situations, it is more
    'find additional payable lines'."
  * "(part of the issue with them being searched is that the budget kicks in and quality degrades, in addition to the CPU hit)".
  * "Which doesn't look great either in these examples." (on session 5's +24% .. +464% CPU) -> target for augment: a few
    percent CPU at most on every deck, budget essentially untouched.
  * "If there are ordering issues I think we can take those up explictly. I don't want to search every order."
  * "Yes, the order cases should be discussed with the user and agreed upon, just as previously. If we require a different
    order under circumstances then we encode that possibility under those circumstances. This is the one case where they
    may end up searched, but usually the conditions allow us to avoid any significant search expansion."
  * "That is because we can usually define an ideal order and fallback cases. We only consider the fallback cases when
    the other order doesn't work."
  -> ordering cases: list each group with a PROPOSED encoding (ideal order; fallback orders each with its condition;
     the fallback-firing rate = how often the ideal fails while the condition holds). Implement NONE; USER agrees first.
     Report section of its own.
- Levers: `MTG_MANA_SOLVER_AUGMENT` (+ `_EXT`, default ON within augment), heurarm slots; `MTG_RESOURCE_ORDER_RULE`
  now default ON; `MTG_RESOURCE_ORDER_SEARCH=1` diagnostic (prints `[resource-ordering-case]`); toggles for the per-fix
  rows: `MTG_RESOURCE_CYCLE_BOUND`, `MTG_RESOURCE_UNTAP_LOOP`, `MTG_RESOURCE_UNTAPPER_GROWTH` (all default ON).
- Identity: every lever off == HEAD 2b80aabba on 96 games (`build/scratch/mana-proto-a/s6/ident/run6.log`: IDENTICAL).
- A is never charged against the play budget (q.budget = nullptr; the budget is deterministic rollout units, so A's
  CPU is invisible to it). Budget effects can come only from the plan set changing (binds / units columns).
- Samples (50 games/deck, gi 950000+): `logs/mana-proto-a/inplay/s50a|s50b/report.md`. s50b (before the verdict cache):
  quality identical in aug / augd on all six decks (paired d = 0, <= 2 games changed of 50), units and binds unchanged
  except EDF; CPU aug Sea +27%, Jumbo +34%, Elves +4%, Niv +3%, EDF +32%, AA +59% (augd: +24 / +38 / +1 / +8 / +16 /
  +36%). Mode 1 now (no order search, fixes): Jumbo d +0.040 +- 0.028, Elves +0.020 +- 0.020, others 0.
- Elves finding: the engine's apply taps the summoning-sick Archdruid cast in the line (repro Elves gi/seed 950093 T4,
  `MTG_MANA_SOLVER_PLAY=1 MTG_RESOURCE_TRACE=1 MTG_RESOURCE_TRACE_TURN=4`, look for `+Elvish Archdruid[T]`): an engine
  rules question for the USER, not an A defect.
- RUNNING (mine, killable): `build/scratch/mana-proto-a/s6/chain3.sh` (pid in `s6/chain3.pid`, progress lines in
  `s6/chain3.progress`, CHAIN3-DONE at the end): ident (run7.log) -> s50c (off,aug,augd; verdict cache) -> corpus chain2
  (g0..g4 = per-fix rows, see chain2.sh: g0 == d6 refactor check; g1 cycle bound; g2 AA loop; g3 untapper growth, all
  with ORDER_SEARCH=1; g4 default = the order-search removal row; logs `build/scratch/mana-shadow/c-g*-{sea,jen,ea}/`)
  -> ip500s6 (off,on,aug,augd, 500/deck, gi 950000) -> t1s6 (audit, 20/deck, off,on,aug).
- s50c (mtg-f7 = with the Play verdict cache; ident run7 IDENTICAL): quality still identical everywhere; CPU aug / augd
  Sea +37 / +22%, Jumbo +30 / +32%, Elves +5 / +5%, Niv +6 / -1%, EDF +30 / +20%, AA +54 / +35%. The verdict cache did
  NOT move CPU, so the cost is not the memo-hit path. NEXT LEAD (do this before trusting augment's cost): perf a Sea
  augd game (`perf record -g` on `MTG_MANA_SOLVER_AUGMENT=1 MTG_MANA_SOLVER_AUGMENT_EXT=0 s6/mtg-f7 ... --games 4 --seed
  950000 --game-index 950000`) and look at (a) `AugBuild` (the scalar prefilter rebuilds ONE one-step model per
  candidate for every new (board, cands) tag -- likely ~30 BuildLine/BuildBoard per enumeration; count via
  `ResourceAugmentPrefilterStats`, not yet printed), (b) `AugTag` (hashes the battlefield and every action per ask), and
  (c) the ThreadCpuNs syscalls (two per ask). Cheapest likely fixes: build the per-cand data lazily (only cands that
  appear in an asked subset) and from the Actions' costs without models where the step adds no supply; hash the tag
  once per enumeration (cache by &st + acts.data() + a generation counter).
- CI: run 48499407265 (Windows) FAILED compiling test/unit/test_manasolve_resource.cpp:165 (MSVC C2513 on a local named
  `nearest`; the same failure since session 4). Renamed in `a91a2fff7`; its CI run is 48510100300 -- check it
  (`gh run view 48510100300`); if red, fix at once. The unit target was NOT built locally this session: run
  `./build.sh release -- --target mtg-test` and the manasolve / resource / certificate / LineQuery tests (the order
  search is gone, so any test expecting a non-rule reorder may now fail -- expected; update it to the ordering-case form).
- Remaining, in order: (1) per-fix rows: `bash build/scratch/mana-proto-a/var/regb.sh d6 g0` (must be ~0 apart from
  UNALIGNED games), then g0->g1, g1->g2, g2->g3, g3->g4 (adapt regb.sh paths: s6 runs are named c-g<k>-*); add the rows
  to report §1.1. (2) ordering cases: `grep '\[resource-ordering-case\]' build/scratch/mana-shadow/c-g3-*/*.err`, group
  by plan signature, one repro each, write the proposed ideal/fallback encodings + fallback-firing rates (the g3 -> g4
  OK->MISS records are exactly the lines the fallback must recover) as report §9.4. (3) fill §9.3 with ip500s6 + t1s6
  (cost, quality, play changed, slower/faster, units, binds, funnel, ext share, augment waste = t1s6 aug pay_drop) beside
  session 5's numbers; propose dropping or capping the extension if its pays are rare vs its CPU (s50b: AA ext 10.5 s
  of ~28 s extra). (4) if augment CPU is still above a few percent, look at the funnel: memo hits now answered by the
  Play verdict cache; the remaining cost is the bound / direct flows. (5) R11, R15 (haste grants) if wanted.
  (6) commit, push wip/mana-proto-a-20261210, `gh run watch <id> --interval 60 --exit-status` in background.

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
