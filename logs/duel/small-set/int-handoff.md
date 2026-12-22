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
