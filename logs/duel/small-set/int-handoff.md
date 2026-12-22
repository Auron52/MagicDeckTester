# duel-int integration + small-set census: handoff (agent: 1v1 duel INTEGRATION agent)

Brief: `docs/design/duel-small-set-stages.md` "Plan to stage 3", steps 1 (integrate) and 2 (census).
Worktree `.claude/worktrees/duel-int`, branch `wip/duel-int` (pushed to origin; never push feature/control-mode or
phase-1-2-deck-analyzer -- the parent lands via the push queue).

## Status (2026-12-22 03:45 UTC)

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
