# duel-int integration + small-set census: handoff (agent: 1v1 duel INTEGRATION agent)

Brief: `docs/design/duel-small-set-stages.md` "Plan to stage 3", steps 1 (integrate) and 2 (census).
Worktree `.claude/worktrees/duel-int`, branch `wip/duel-int` (pushed to origin; never push feature/control-mode or
phase-1-2-deck-analyzer -- the parent lands via the push queue).

## HANDOFF (2026-12-22 04:25 UTC) -- READ THIS FIRST (integration agent stopped at ~250K context)

**Tip:** `wip/duel-int` 9859fdc31 (+ this handoff commit), pushed. Commits on top of df52af967, oldest first:
4d379a893 (plansig) 7fa9f1a26 (WP-L) d3004c6bb..037b322ec (WP-B x7) 6ff0d7f27 dfd457eb1 (lockmana) afbde2d80 0513d9cfe (ST3)
453dea9a0..9a97325a5 (WP-C1c x7, incl. 3b2bba71a b_flags) 2120285ae 6d6320067 (fetch-defer) e2a37475b 52a613b71 (landdrop)
6d2ee7671 fcf2359ee (threat tiers) 5d3a504ce (kcensus docs) 881531d40 399587a5a 6d4b943d9 (WP-A) 8997564eb 5145a69ab
1df6ec214 (WP-C2) 7477e5f3f (CYCLE_NEEDS_REPLACER -> heurarm slot) 6420afa82 9859fdc31 (integration build fixes), plus
logs-only commits 306643928 33d43e73f 16886189e.

**Integration build fixes so far** (each found by the lane build, fixed in place, retry marker touched):
* attempt 1 -> 6420afa82: lockmana's Force of Vigor sites (DecisionProviders.cpp EeNeedsEvening; TurnSolver lock-entrant
  board's DestroyUpToArtEnchOptions) lacked WP-B's new `src_colors` argument -> pass the spell's colour mask.
* attempt 2 -> 9859fdc31: Job::DuelSpec::b_flags was declared twice (c20359890 AND WP-L b492cc231 each implemented the
  side-B key). Kept WP-L's (it also folds the arm into B's shared-mulligan key, b_flags_key); removed c20359890's
  duplicate declaration, parse block and `dc.b.flags` assignment. Same manifest contract.
* **attempt 3 RUNNING** (started ~04:20 UTC, lane, 2 jobs). Ninja stops at the FIRST error, so more integration
  errors may follow. The protocol: build_units.sh writes `build/scratch/duel/int/build.FAIL` and WAITS holding its lane
  slot; read `build/scratch/duel/int/build.log`, fix + COMMIT in the worktree, then `touch build/scratch/duel/int/retry`
  (or `giveup`). Logs per attempt: build.<n>.log. After a green build it copies bin/mtg.int (+ .commit, .srctree,
  .dirty) and runs the FULL unit suite -> units.log, units.DONE, ALL.DONE (rc=...). Lane wrapper PID 1375362.
  Waiter tip: build.FAIL lingers up to 20 s after `retry` -- a waiter started at once exits immediately; sleep 30 first.
* If units fail: fix, commit, then a fresh build is needed -- the build job has ENDED by then, so requeue it:
  `rm build/scratch/duel/int/ALL.DONE; nohup env -C /workspaces/MagicDeckTester bash scripts/box_lane.sh --slots 2 --cap-gb 8 -- bash build/scratch/duel/int/build_units.sh &`
  (the smoke/census queues re-key automatically, below).

**Queued, both automatic (they pick up the fixed binary by construction):**
* SMOKE: `build/scratch/duel/int/queue_smoke3.sh`, PID 1375416. Waits for life/QUEUE.DONE (WP-L chain PID 1297724), then
  `ALL.DONE == rc=0` AND `bin/mtg.int.srctree == git -C <wt> rev-parse HEAD:src` (so a later src commit without a rebuild
  holds it -- commit only docs/logs until smoke has run, or rebuild). Then both box locks, `env -C <wt> MTG_PGO=0 bash
  test/regression.sh --smoke` (worktree Release binary) -> smoke.out, smoke.HELD, smoke.DONE (rc=...), smoke.lock.log.
  NOT --accept. The WP-A A/B (PID 1327527, ~11 h) also waits on life/QUEUE.DONE for the locks: either may go first.
* CENSUS: `build/scratch/duel/int/census/queue_census2.sh`, PID 1379473 (census/queue.pid). Waits smoke.DONE (any rc),
  dry-parses census/manifest_dry.json on bin/mtg.int (dry.DONE; failure -> batch.DONE rc=dry-failed), both locks, 280 jobs
  on bin/mtg.int `--threads $(nproc)` MTG_PGO=0 MTG_RSS_CAP_GB=20 --resume -> census/batch.out, batch.err, logs/, trace/,
  locks.HELD, lock.log, isolated.txt, batch.DONE ("rc=.. isolated=N"). Abort isolation automatic (see census section).

**Verdict work owed (a FRESH agent):**
1. Build attempt 3 / units -> fix any further integration break (small, commit, retry).
2. SMOKE verdict, no accept: attribute EVERY changed config to a branch (per-difference verdict). Expected movers:
   plansig's Extra Turns configs (4 in its own smoke: #EP Expropriate vote dedup = completeness fix + churn; its held-out
   Extra Turns A/B passed -13 turns/950, CPU 1.005x -> accepted for landing), and possibly WP-B goldfish-visible items
   (MDFC Turntimber pay-or-tapped, annihilator sac folds, Force of Vigor protection, land-hate order) and ST3/Toxic
   Deluge port (goldfish-inert by default per their commits). WP-B / WP-C1 / WP-A / WP-C2 smokes were each 255/0 alone.
   Any other mover: root-cause it to a commit (single-game repro on mtg.int vs a branch binary). Report to the parent;
   the parent lands via the push queue (MDT_SHARED_BRANCH=feature/control-mode) and accepts GT there.
3. CENSUS report -> `logs/duel/small-set/census.md` (commit -f on wip/duel-int): `python3
   build/scratch/duel/int/census/report.py` gives per ordered pair win counts / on-play / mean win round / CPU mean+max,
   per pairing seat-independent win % (Wilson CI), per deck, SLOW-GAME lines, abort/unsupported lines, and the CNR
   paired table (Cyclone wins default vs CNR, flips, identical, CPU ratio). Owed by hand: for each CNR flip the FIRST
   DIFFERING ROUND (diff census/trace/CEN__X_gi*.json vs CNR__X...), every isolated job (isolated.txt) with its repro,
   and a first list of 1v1 gaps per NEW pairing (Stompy-Merfolk, Stompy-Cyclone, Stompy-MBurn, Merfolk-Cyclone,
   Merfolk-MBurn, Cyclone-MBurn, plus EE as side B and EE-MBurn): read a few traces per pairing -- card effects that
   never fire across sides, answers never used, Midrange Burn's `unsupported:` cards (Chandra, Torch of Defiance as a
   planeswalker; Chandra's Incinerator; Grim Lavamancer -- its duel provider is a 4-line stub; a separate agent is
   implementing Midrange Burn 1v1 in parallel).
4. Keep this file current; session may move to Codex.

**Coordinator rulings received by this agent (2026-12-22, verbatim where quoted):**
* Add wip/duel-rs1-wpc2 (98f54d196, e24edf1de, 3f989bd2b) "Keep the lever OFF (USER-owned default)."
* Census CNR arm: "every job that has Unpredictable Cyclone on either side ... repeated with
  MTG_DUEL_CYCLE_NEEDS_REPLACER=true on the Cyclone side ... same seeds, name prefix CNR. Report it in census.md as a
  paired comparison vs the default arm (Cyclone wins, flips with first differing round, CPU). This gives the USER data
  for the default question."
* USER change 12-22: Midrange Burn replaces Burn in the small set -- USER: "Burn is actually not a real deck we are using,
  just a one constructed by an agent." Use Midrange Burn's profile play setting (resolves d5 b20); "if a Midrange Burn
  game aborts the batch, isolate it as with the control-change abort and continue."
* DUEL-FETCH default: leave as the branch has it (OFF) and REPORT -- a USER question. P1 land-drop prune: lossy, OFF
  until the USER says. E1 / MER4 OFF. All USER-owned lever defaults untouched (list below).

## Earlier status (2026-12-22 03:45 UTC)

### Integration (GOAL A) -- picks DONE, build/units/smoke QUEUED
Base: `df52af967` (= origin/feature/control-mode c40293560 + 35 docs-only commits that are ALREADY in the parent's local
feature/control-mode by hash; plansig and WP-L were both built on df52af967). So the parent's local docs commits
rebase onto wip/duel-int trivially.

Picked (cherry-pick, no merges), in order:
1. wip/duel-plansig-bounce b4ffcf0cd (plan-signature target keys)
2. wip/duel-life b492cc231 (WP-L; its other 35 commits = the shared docs chain, deduped)
3. wip/duel-rs1-wpb a104a515b..fa84a8055 (7)
4. wip/duel-ee-lockmana 507fd80de dbebaccc3 -- CONFLICT TurnSolver Force of Vigor no-op lambda: kept lockmana's
   `noop_on(b)` lambda + WP-B's colour-mask argument (`actions[i].def->card.m_color_mask`).
5. wip/duel-stompy-st3 33b519d39 8121ac188
6. wip/duel-rs1-wpc1c b43091965..7eed13cb7 (7; contains wpc1b 86d41f3c9 as a prefix). HeuristicArm.h: union of slots.
7. wip/duel-fetch-defer dc7af1bf8 ca0ccbf94 (HeuristicArm.h / CMakeLists union)
8. wip/duel-landdrop 2773ecc30 37f72e266 -- conflicts: OpponentProfile has_interaction (ST3) + hand_disruption (P1) both
   kept (ToString prints both); DuelRunner job_name: kept the c20359890 (b_flags) version (job name on every side thread;
   diagnostic only).
9. wip/duel-threat-tiers 942f2eccd c216549a5 (589845374 = patch-identical to c20359890, skipped). TurnSolver: islandize
   hosts = WP-B OrderLandHateHosts partition THEN MER4 IslandizeHostOrder; bounce targets = E1 ThreatOrderTargets on
   bounce_idx BEFORE plansig's FoldedTargetNumbers (fold keeps first-member order).
10. wip/duel-kcensus a6e747708 only (1c833f146 + its revert 0c55aa95f net to nothing).
11. wip/duel-rs1-wpa 2cea0a8e2, then ac2f001ea's DuelSplit.inc half ONLY (new commit "split wire carries a side's
    per-job heurarm flags"); its BatchRunner `"duel": {"flags"}` half DROPPED -- `"duel": {"b_flags"}` is the one side-B
    key. Then a4be8dd82 (docs).
12. (coordinator addition 2026-12-22) wip/duel-rs1-wpc2 98f54d196 e24edf1de 3f989bd2b (clean), then 7477e5f3f:
    MTG_DUEL_CYCLE_NEEDS_REPLACER made a heurarm slot (was a bare EnvOn, so it could NOT be armed per job) -- default
    unchanged OFF (USER-owned lossy prune). The first lane build had NOT started (last in queue, nothing behind it): it
    was killed, the picks made, and the job requeued in the same position (wrapper PID in lane.pid).
wip/duel-landtie: already landed by patch (git cherry: 0 unique). EXCLUDED per brief: castorder, terastodon, burn-order,
rs1-wpc2.

Build + units: lane job `build/scratch/duel/int/build_units.sh` via box_lane (2 slots, 8 GB/slot), wrapper PID in
`build/scratch/duel/int/lane.pid`. Markers in build/scratch/duel/int: build.DONE, units.DONE, ALL.DONE. On a build
failure it writes build.FAIL and WAITS holding the slot: fix the tree, then `touch build/scratch/duel/int/retry`
(or `giveup`). Frozen binary for the census: build/scratch/duel/int/bin/mtg.int (+ .commit/.srctree).

Smoke: `build/scratch/duel/int/queue_smoke3.sh` PID in queue_smoke.pid; waits life/QUEUE.DONE (WP-L chain PID 1297724)
AND int/ALL.DONE == rc=0 AND bin/mtg.int.srctree == worktree HEAD:src (so commit docs freely; a src commit needs a rebuild), then both locks, `env -C <wt> MTG_PGO=0 bash test/regression.sh --smoke`. Output smoke.out,
marker smoke.DONE. NOT accepted -- per-difference attribution owed to the parent.

### Census (GOAL B) -- QUEUED
USER 2026-12-22: the small set is EE, Stompy, Merfolk, Cyclone, **Midrange Burn** ("Burn is actually not a real deck we
are using, just a one constructed by an agent."). Burn jobs replaced by Midrange Burn (name tag MBurn; its decision
budget/depth from its own profile -> resolves d5 b20, source=default; matches its shipped b20). Midrange Burn has never
played a duel (4-line stub provider): expect `unsupported:` lines (Chandra, Torch of Defiance; Chandra's Incinerator;
Grim Lavamancer) -- recorded, not fatal. Queue script is now census/queue_census2.sh (PID census/queue.pid): on a
SIGABRT/SIGSEGV it names the culprit job (census/culprit.py: last [duel-*] job before the untagged abort line, without a
result; validated on fetch-defer/ab5c's two control-change aborts), records it in census/isolated.txt, drops it from
census/manifest_work.json and relaunches with --resume (max 12). batch.DONE = "rc=.. isolated=N".
Manifest build/scratch/duel/int/census/manifest.json (generator make_manifest.py): 10 pairings x both seats x 10 deals =
200 CEN jobs + 80 CNR jobs (every Cyclone job again with MTG_DUEL_CYCLE_NEEDS_REPLACER on BOTH sides -- inert on a side
without a cycling-draw replacer; report as a paired comparison: Cyclone wins, flips + first differing round, CPU); seat-swap paired (deal k of {X,Y} gives X and Y the same library seeds in both seat orders). Seeds 9500001+
/ 9510001+, game_index 7000+ (fresh: no duel manifest uses 93..143e5; max gi used 6739). Set4 shape: K8 both, NC on,
100 ms turn budgets, race/respond/develop/develop_alt on, per-deck decision budget (Burn 30, else 20 ms), depth from
each deck's profile (EE d5, Merfolk d5, Burn d5, Cyclone d6, Stompy d6), same_seed_inflight 0, max_turns 15.
Dry parse on mtg.c1d: OK for the 200 CEN jobs (CNR needs the int binary's new slot; queue_census re-parses on mtg.int). Queue: census/queue_census.sh (PID census/queue.pid): waits int/smoke.DONE,
dry-parses on mtg.int (dry.DONE), both locks, `--threads $(nproc)` MTG_PGO=0 MTG_RSS_CAP_GB=20 --resume, logs/ trace/,
batch.out/err, batch.DONE. Note WP-A A/B (PID 1327527, ~11 h) also waits on life/QUEUE.DONE for the locks.

### Remaining, in order
1. Build/units result -> fix integration breakage (retry marker).
2. Smoke result -> attribute every changed config to a branch (expected: plansig Extra Turns 4 configs, accepted for
   landing per its held-out A/B; everything else duel-gated must be byte-identical) -> report to parent. Do NOT accept.
3. Push wip/duel-int.
4. Census done -> logs/duel/small-set/census.md (per ordered pair win rates, mean win round, CPU/game mean+max, aborts,
   `unsupported:` lines, SLOW-GAME, 1v1 gaps per new pairing from trace reads).

## USER-owned lever defaults in this tip (NOT flipped; report)
MTG_DUEL_FETCH_DEFER OFF (DUEL-FETCH; USER Q, recommend ON for Five Colour), MTG_EE_LANDDROP_P1/P2 OFF (P1 = H1 lossy
prune; P2 conflicts with "do nothing more"), MTG_DUEL_THREAT_ORDER (E1) OFF, MTG_DUEL_MER2/3/4 OFF, MTG_DUEL_DELUGE_RANKS /
LTP / FETCH / CYCLE OFF, MTG_DUEL_LIFE_TIE OFF, MTG_DUEL_HEX_TAX_ORDER OFF, MTG_DUEL_WAVE_LOOP_HOLD OFF,
MTG_DUEL_SAC_VALUE_ORDER OFF, MTG_DUEL_CYCLE_NEEDS_REPLACER OFF (WP-C2). ON: MTG_DUEL_WAVE_MODEL (USER-ruled), MTG_NC_REDRAW_SEEN (completeness fix),
MTG_DUEL_FETCHED_SHOCK (completeness), MTG_DUEL_PAIN_PAY (dominance fold), MTG_TOXIC_DELUGE_X_FOLD (sound fold),
ST3 adopted for Stompy (USER 2026-12-20).

## USER rulings (verbatim, from duel-small-set-stages.md)
* "I would like to have all of them able to play against each other before adding any other decks to that set."
* "So essentially all implemented decks will be divided into 1. Implemented, for Goldfish but not 1v1 2. Implemented for
  1v1, but not sufficiently tested 3. Validated for 1v1 by inference and tests and ready for user testing 4. User tested
  and accepted with sensible steps in between. ... So what I would like for now is that you work toward stage 3 for the
  small set and then set things up for stage 4 so that I can evaluate and play the necessary games."
* "Another step we will need for many decks in the process is a heuristic creating one to make performance more
  acceptable and address quality concerns. Ideally you would suggest some up front before I even begin to review and
  test 1v1 deck play (based on performance or quality issues) and then we can add more later after I begin testing."

## ADDENDUM (parent, 2026-12-22 ~08:10 UTC): default flips the USER ruled -- do these in the same pass as P1

All verbatim in `docs/design/duel-open-questions-2026-12-22.md` "Answered" (feature/control-mode bcf93aa9f).
Flip each default ON (HeuristicArm.h comment + the EnvOn default + any duel-class default), as ONE play change,
attributed in the smoke comparison and accepted through the normal GT flow:
1. `MTG_EE_LANDDROP_P1` (Q6, already listed above).
2. `MTG_STOMPY_NO_TARGET_RANK` (Q11 S1: "Craterhoof should be last so we can fix that"). This one moves GOLDFISH
   Stompy too (stompy2hg gi160 is the motivating row); expect Stompy smoke/regression rows to move, attribute them.
3. `MTG_DUEL_CYCLE_NEEDS_REPLACER` (Q12: "I think that makes sense").
4. `MTG_DUEL_DELUGE_RANKS`, `_LTP`, `_FETCH`, `_CYCLE` (Q13: "Yes, they should be on"). Refinements of CYCLE/FETCH
   go to a separate agent (wip/duel-deluge2); you only flip the defaults.
Q14 `MTG_NCK_VALUE_TIE` is NOT yours: it flips only after its A/B (cast-order agent).


## HANDOFF #2 (int agent #2, 2026-12-22 ~09:10 UTC) -- READ THIS FIRST (USER moved the work to Codex)

Paths: R=/workspaces/MagicDeckTester, S=$R/build/scratch/duel/int, F=$R/.claude/worktrees/duel-int-flips.
All jobs below are detached (nohup) and survive this session. The ONLY harness-tracked waiter was Claude task
`bsevm8k68` (`bash $S/flips/wait_any.sh $S/smoke.DONE $S/flips/build.FAIL $S/flips/ALL.DONE $S/flips/both.DONE`); it
dies with the Claude session. Codex: re-arm on the markers below (that script prints FIRED <file>, or TIMEOUT after
110 min -> re-arm; key on markers/PIDs with `kill -0`, never `pgrep -f`).

### Done
* the TIP of `wip/duel-int-flips` (pushed; = wip/duel-int + ONE commit "duel: USER-ruled default flips ON ..."; was 781315bc4 before a rebase onto this handoff commit): the USER-ruled default flips
  (addendum above) -- EnvOn(..., true) for MTG_EE_LANDDROP_P1 (EnchantedEveningDuel.cpp), MTG_STOMPY_NO_TARGET_RANK
  (DecisionProviders.cpp), MTG_DUEL_CYCLE_NEEDS_REPLACER (OpponentResponses.cpp), MTG_DUEL_DELUGE_RANKS / _LTP
  (DecisionProviders.cpp), _FETCH / _CYCLE (CycloneDuel.cpp); HeuristicArm.h + CycloneDuel.h comments; unit tests that
  read "off" from the default now arm 0 explicitly (test_duel_deluge.cpp: RANKS / LTP / FETCH / CYCLE tests;
  test_duel_wpc2.cpp: SetCycleNeedsReplacer("0")). P2 stays OFF, MTG_NCK_VALUE_TIE untouched. NOT YET BUILT.
  Done in a SEPARATE worktree on purpose: the queued int smoke (queue_smoke3.sh) requires the duel-int tree's HEAD:src ==
  bin/mtg.int.srctree and runs on the duel-int tree's build/Release binary, so the duel-int src must not move until it ran.
* K A/B manifest: $S/kab/manifest.json (600 jobs) from $S/kab/mkman_k.py = docs/design/duel-kcensus/mkman.py's design
  (EE side A, a_nc_k 8/12/16, side B K8, arms interleaved per deal, EE seed 8200001+e / gi e, e = 300+50*o+i, opp seed
  8100001+i / gi i) on the census job shape (CEN__EE__<opp>__00: Stompy, Merfolk, Cyclone, Midrange Burn (no side-B
  budget_ms -> its profile's d5 b20)), same_seed_inflight 0, no flags. Dry parse on mtg.int: rc=0, 600 jobs.

### Running jobs I started (leave them running)
| what | PID (file) | output | DONE marker |
|---|---|---|---|
| flips lane build + full units (box_lane --slots 2 --cap-gb 8; QUEUED in a congested lane at 09:00) | 1491590 ($S/flips/lane.pid) | $S/flips/build.<n>.log, build.log, units.log, bin/mtg.flips(+.commit/.srctree/.dirty) | $S/flips/build.DONE, units.DONE, **ALL.DONE** (rc=..); on a compile error **build.FAIL** and the job WAITS holding its slot |
| flips tier run (smoke+regression pooled, NO accept) | 1491715 ($S/flips/queue_both.pid) | $S/flips/both.out, lock.log; tier files in $F/test/logs/{smoke,regression}, $F/test/results | $S/flips/both.HELD, **both.DONE** (rc=..) |
| K 8/12/16 A/B queue | 1492220 ($S/kab/queue.pid) | $S/kab/batch.out/err, logs/, trace/, isolated.txt, lock.log | $S/kab/dry.DONE, locks.HELD, **batch.DONE** (rc=.. isolated=N) |
Still running from the previous agent: int smoke queue 1375416 ($S/smoke.DONE, $S/smoke.out), census queue 1379473
($S/census/batch.DONE). Big-box order now: WP-L A/B (life/ab, 119/300 at 08:50, ~3+ h left) -> int smoke -> (flips
--both, if its build is done and it wins the flock race; otherwise after the census) -> census (280 jobs) -> WP-A A/B
(~11 h, queue_after_census2) -> Terastodon -> horizon Part 2 (horizon/hz/hz.DONE) -> K A/B.
queue_both.sh: waits $S/smoke.DONE, then `grep ^rc=0 $S/flips/ALL.DONE` AND bin/mtg.flips.srctree == `git -C $F rev-parse
HEAD:src` (so a src commit in $F without a rebuild holds it), then both locks, `env -C $F MTG_PGO=0 bash
test/regression.sh --both`. queue_kab.sh: waits hz.DONE + flips ALL.DONE rc=0, copies mtg.flips to kab/bin/mtg.kab,
dry parse, both locks, `--threads $(nproc)` MTG_RSS_CAP_GB=20 --resume on the flips tree's cards.json, census abort
isolation ($S/census/culprit.py, max 12).

### What to do when each marker appears (in order)
1. **$S/flips/build.FAIL** -> read $S/flips/build.log, fix in $F, COMMIT (`git -C $F commit -- <paths>`), `touch
   $S/flips/retry`. (Waiter tip: build.FAIL lingers ~20 s after retry; sleep 30 before re-arming.)
2. **$S/flips/ALL.DONE rc!=0** (unit failure) -> read $S/flips/units.log; likely another unit test that reads "off"
   from a flipped default (arm 0 explicitly, as in the flips commit). Fix + commit in $F, then requeue the build:
   `rm $S/flips/ALL.DONE $S/flips/build.DONE $S/flips/units.DONE; nohup env -C $R bash scripts/box_lane.sh --slots 2
   --cap-gb 8 -- bash $S/flips/build_units.sh > $S/flips/lane.out 2>&1 &` (queue_both re-keys on srctree by itself).
3. **$S/smoke.DONE** (int smoke) -> attribute EVERY changed config in $S/smoke.out (no accept). Expected movers =
   plansig's 4 Extra Turns rows; its own smoke ($R/build/scratch/duel/plansig/smoke.log) had
   `extraturns_smoke_d0_s1001 got=5.5590/1664a02cbd6c3974`, `extraturns_smoke_d3_s1001 got=4.7200/6c4ec1fece3e86fb`,
   `extraturns_smoke_d5_s1001 got=4.7000/2348911e7a824bc7`, `extraturns2hg_smoke_d5_s1001 got=4.5600/394e8d096cd8d25d`
   (plansig held-out Extra Turns A/B passed: -13 turns/950, CPU 1.005x, accepted for landing). Identical got values =
   clean attribution. Any other mover: root-cause to a commit (single game on $S/bin/mtg.int vs the branch binary;
   `python3 test/explain_game.py smoke <config> <gi>`). WP-B/WP-C1/WP-A/WP-C2 smokes were each 255/0 alone.
4. **$S/flips/both.DONE** -> smoke tier: diff its per-config results vs the int smoke; the extra movers must be
   flip-caused. Expected: Stompy goldfish rows (MTG_STOMPY_NO_TARGET_RANK; stompy2hg gi160 is the motivating game, a
   T4/one-short fix); the duel-only flips (EE P1, CYCLE_NEEDS_REPLACER, DELUGE x4) should not move goldfish rows
   (DELUGE ranks read level 0 for the goldfish provider; P1 lives in EnchantedEveningDuel). Regression tier: movers =
   integration + flips together (no int-only regression run exists); attribute each (Extra Turns -> plansig, Stompy ->
   NO_TARGET_RANK, anything else root-caused; to isolate a flip use `MTG_STOMPY_NO_TARGET_RANK=0` etc. on one game).
   Adoption bar (CLAUDE.md): every slower searched game recovers at `--depth 8 --budget-ms 0`, net <= 0 per deck.
   Then accept in the flips tree: `env -C $F bash test/regression.sh --both --accept`, `python3 test/check_gt_logs.py`
   (run in $F), commit GT (`git -C $F commit -- test/regression_gt.txt test/gt_logs ...`; commit message: overnight GT
   left for the periodic overnight run). Then fast-forward wip/duel-int to it (`git -C
   $R/.claude/worktrees/duel-int merge --ff-only wip/duel-int-flips` -- a fast-forward, not a merge commit; do it only
   after the int smoke has run, census reads only cards.json from that tree so it is safe) and push wip/duel-int.
5. **Landing** (the PARENT / coordinator session does it, never a subagent): wip/duel-int onto feature/control-mode via
   `MDT_SHARED_BRANCH=feature/control-mode python3 scripts/push_queue.py join|wait|land` (CLAUDE.md push-queue
   section; rebase, never merge; references check first).
6. **$S/census/batch.DONE** -> census.md as the earlier section of this file says (report.py, CNR paired table, first
   differing round per flip, isolated jobs, 1v1 gaps per new pairing). Note: the census ran on mtg.int (flips OFF), so
   its CNR arm is the data behind Q12 (now ON by USER ruling) -- report it as such.
7. **$S/kab/batch.DONE** -> paired analysis per opponent: EE win % at K8/K12/K16 on the same deals (paired flips,
   Wilson / sign test), mean win round, CPU mean/max per arm; isolated jobs drop the whole deal from all arms. Report to
   the USER (Q7) with numbers; the K default is the USER's.

### USER rulings held (verbatim)
* Q6 (P1): *"Q6. There is no post-wipe mana with Enchanted Evening + Opalescence. An untapped land after Calming Verse
  seems realtively low priority since we can just use our mana before?"* -> read as P1 default ON.
* Q7: *"Q7. Sure, let's run is when we have the CPU available for it. It would be good to have some reasonable data on
  this."*
* Q11 S1: *"Craterhoof should be last so we can fix that"*; Q12: *"I think that makes sense"*; Q13: *"Yes, they should
  be on"* (all in docs/design/duel-open-questions-2026-12-22.md "Answered", feature/control-mode bcf93aa9f). Q14
  MTG_NCK_VALUE_TIE: flips only after its own A/B (not ours).
* Midrange Burn replaces Burn: *"Burn is actually not a real deck we are using, just a one constructed by an agent."*
* Plus the rulings listed in the earlier sections of this file (coordinator rulings, stage rulings).

### Open questions for the USER (none blocking)
* None new. The census CNR data and the K A/B numbers are reports, not questions, until they land.

## CODEX integrated smoke verdict (2026-12-22 ~14:27 UTC)

`build/scratch/duel/int/smoke.DONE` is `rc=1`: 251/255 configs match committed ground truth; the four
changed configs are precisely Extra Turns d0/d3/d5 and Extra Turns 2HG d5. Their got means and digests
match the independent plansig smoke listed above (`5.5590/1664a02cbd6c3974`,
`4.7200/6c4ec1fece3e86fb`, `4.7000/2348911e7a824bc7`, `4.5600/394e8d096cd8d25d`).
No other deck changed. The two searched slower smoke games are the same d5 gi24 and 2HG d5 gi24
already classified as churn by the plansig lane2 gate; both base and new win T4 at d8 b0.
The held-out 950-game Extra Turns A/B was -13 turns with CPU 1.005x, so the intended plansig change
meets the previous adoption review. No ground truth has been accepted yet. The next integration
gate is the flips pooled smoke+regression on its own binary; accept there only after attributing
its differences, then fast-forward this branch and land through the shared push queue.

The census waiter accepted the smoke marker by design (any rc), dry parse passed (`dry.DONE=rc=0`),
and it took both big-box locks at 14:26:43 UTC. Its frozen source stamp
`fa9b7cfce458330534af6d314205b1fe59c82f34` matches this branch's `HEAD:src`.
