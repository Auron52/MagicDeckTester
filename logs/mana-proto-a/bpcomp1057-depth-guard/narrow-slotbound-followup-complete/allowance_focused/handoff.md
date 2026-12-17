# Augment allowance prototype: handoff (2026-12-17 ~17:10 UTC)

## State
- Branch `wip/mana-proto-a-allowance-20261217` (pushed), worktree `/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance`.
- Commit `784cad797f99ce44981387acd5dcecbca85f097e`, HEAD:src `5f9e911b7d10f49d291455c8b311549f7f942384`, base be7f67573 (slim, src 5d68a43dfaac).
- Release build OK (`./build.sh` through box_lane, 2 slots): `build/Release/mtg` sha256 prefix `2d695df97e10`,
  snapshot copy `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/allowance/mtg-5f9e911b7d10` (run gates from the copy).
- NO GATE HAS BEEN RUN. Nothing is running. No PIDs.

## Switch
- `MTG_AUG_ALLOWANCE` (EnvOn, default off), `MTG_AUG_ALLOWANCE_PCT` (EnvInt, default 25, clamped 1..100): cap = Limit()/100*pct
  per SearchBudget object (Bruna's 20 ms decision: 18,000 units -> 4,500 allowance).
- Live only if switch on AND `manasolve::play::AugmentOn()` (per-job heurarm) AND budget != nullptr && !Unlimited().
- `MTG_AUG_ALLOWANCE_LOG=1` (print-only): per game `[aug-allow] job= gi= units= allow= base= scopes= refused=` on stderr
  (src/runner/BatchRunner.cpp:2805-2814). base = units - allow; that is the "base-budget units" to compare with original.

## Design as implemented
- src/ai/SearchBudget.h:158-203 -- allowance meter on SearchBudget: EnterAllowance(cap) (:174) saves m_used and the overrun
  ceiling, sets line = m_used + (cap - allow_used) and overrun ceiling = line; nested enters just count. LeaveAllowance (:183)
  on the outermost exit moves (m_used - entry) into m_allow_used and restores m_used and the overrun ceiling (never refunds
  into / borrows from base). Exhausted/ExhaustedQuiet/Remaining test CutLine() (:173) = allowance line inside a scope,
  m_limit outside (byte-identical when no scope opens). Consume still feeds gamework/decisionwork (safety meters count both).
- src/ai/TurnSolver.cpp direct `Used() vs Limit()` tests switched to CutLine(): 4669 (cachecharge::Affordable), 122411,
  123806, 126118, 129574 (CrossingPassCeiling).
- src/ai/TurnSolver.cpp:132262-132350 -- `namespace augallow` (:132284: SwitchOn, Cap, Live, Outer, Refuses) and
  `AugAllowanceScope` (:132306): opens the allowance on `budget` and on TurnSolver::DecisionBudget() if a different object;
  on the outermost close restores the run counters the base reads as completeness watermarks / per-pass deltas
  (g_fs_trunc_events, budgetbind::t_binds, g_condemn_drops, g_sibling_defer_skips, g_lt_cut_reads, g_fs_hexits,
  g_fs_leaf_evals, g_fs_cut_prunes, g_fs_leaf_wt_sum, g_fs_memo_*, g_tt_look_n/hit_n, p16::t_leaf_units) unless
  decisionwork::Exceeded/PricedExceeded or gamework::Abandoned fired. NOT restored: workctr::t_priced (safety meter; also the
  ladder's priced start gate reads it -> possible residual drift), budgetbind::t_reads (over-reading only declines caching).
- FSLineWin m1 plan loop: private sets aug_seen_states/aug_prefix_seen/aug_pin_seen/aug_twins + `post_dup` lambda (:133640-133660):
  an A plan reads the base set and records privately. Refusal+scope at :134310 (just before the plan's kFsPre unit; after
  ++scanned and the free folds). Private records at :134180 (put-bounce fold), prefix (pend) set, node-child dedup, ordinary
  record, variant dedup, combat-pin fold; twins_here.Close at :134755/:135118.
- m1 bp-wave loop :135327: refusal retires the slot via walker.Report(pre_view,0,0,0); scope; A variants neither read nor fill
  prefix_cache; dedup via post_dup; private twin Close.
- group waves :135605 and rev waves :135728: refusal returns true (skip), scope, private dedup.
- Refusal (allowance spent) does NOT count as a truncation/bind (base-faithful; means a node can be cached "complete" without
  its unscored A lines at THIS finite budget -- the same entry the original engine stores).

## NOT done / worrying (decide after gate 2)
1. Main-2 host (FSLineTail m2 loop, m2 waves, condemned tranche) is NOT scoped: A plans there still bill the base.
   A ready patch: `python3 /workspaces/MagicDeckTester/build/scratch/mana-proto-a/allowance/patch_m2.py` (asserts every anchor once;
   private m2_aug_seen/prefix/child sets, scope at the kFsMain2 / kFsM2Wave / kFsTranche units). After applying, delete the
   TurnSolver object before rebuilding (9p clock lag: `rm build/CMakeFiles/mtg.dir/Release/src/ai/TurnSolver.cpp.o` in the
   worktree's build dir, path may differ -- find it) then `bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 -- ./build.sh`.
2. SolveWithLookahead la_cand host (TurnSolver.cpp ~144149, waves ~144992/145111) NOT scoped (used in playouts at depth>0 and
   Moraug extra-combat crossings). Its dedup is more complex (reframe_seen, EotHoldFoldKey, LaWaveDup).
3. Per-node A-family bookkeeping still shared (bp_known_n.size() feeds the MTG_BP_WAVE_RESERVE_PCT=10 reserve test; walker
   seeds from A plans; xbase_host putback-fan collapse; BpLenRecord is keyed by plan fingerprint so family-local).
4. TT / line-cache / gamelc entries written inside an A subtree are only stored when complete by in-scope watermarks, so a base
   hit on them is sound but moves base units (fewer). Cached computations that replay counter deltas (TurnSolver ~120386
   `g_condemn_drops += ...`) could re-inject an A subtree's truncation into base -- second order, unmeasured.
5. EnumCharge (WalkExtra widening) billing is default-off (EnumChargeWeight 0); only canon-wave billing goes to g_cw_bill_budget
   (the same object, so inside a scope it is allowance). WalkExtra positions at base nodes are not billed separately.
6. Untested design risk: an A plan at the ROOT (or high in the tree) gets its whole subtree on <=25% of the budget, so A gains
   whose A plan sits near the root may be lost -> watch the 34 gains. If so, try MTG_AUG_ALLOWANCE_PCT=50/100 (AF_EXTRA).
7. Allowance is per SearchBudget object; ladder passes share one object, so early passes' A work reduces the last pass's allowance.

## Gates (commands)
All via the small lane; runner writes to /workspaces/MagicDeckTester/build/scratch/mana-proto-a/allowance/focused-<label>/.
Runner: `logs/mana-proto-a/allowance/run-allowance-focused.py` (in the worktree; 46 jobs = slim_focused 45 + heldout Bruna
1543641 from bruna1543641-trace/trial.json; arms original (A flags false), off, sidecar, allow; slim published flags from
slim_focused/result.json; MTG_AUG_ALLOWANCE=0 on all but allow; AF_EXTRA adds env to the allow arm only).
```
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance
nohup bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 -- python3 logs/mana-proto-a/allowance/run-allowance-focused.py g1 \
  /workspaces/MagicDeckTester/build/scratch/mana-proto-a/allowance/mtg-5f9e911b7d10 > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/allowance/g1.log 2>&1 &
# wait on .../focused-g1/DONE, then
python3 logs/mana-proto-a/allowance/compare-allowance-focused.py g1
```
- Gate 1 (switch off identity): compare script prints `gate1 off/sidecar: N/45 exact vs slim` (wt+digest+units against
  slim_focused/result.json) -> must be 45/45 both; sidecar-arm Bruna must be T6 1f7c5c6a79d26699 63918u; original-arm Bruna
  T5 f703b82e1a6cf31a 39229u.
- Gate 2: `GATE2` line -- allow-arm Bruna T5; 34/34 gain__ games keep the slim sidecar win turn (digest kept also printed);
  every control's turn <= slim sidecar (Hydras 1541284 T6, Mazes End 1541424 T5, Blood Sun 1541874 T6 named in brief).
- Base drift: per-game `|sidecar units - original|` vs `|allow base - original|`, closer/farther/exact counts; totals of
  units, base, allow, cpu_ms (per-job thread CPU from batch.out) per arm.
- ~2 min per arm at 2 threads (slim focused took <2 min for 2 arms). Default threads 2 (AF_THREADS).
- Population runner: NOT yet prepared -- copy
  `/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/run-slim-sidecar-population.py`
  with SOURCE = the allowance worktree, TREE = final HEAD:src, an `allow` arm (sidecar flags + MTG_AUG_ALLOWANCE=1,
  MTG_AUG_ALLOWANCE_LOG=1), out dir `allowance-<cohort>-<arm>`. Do not run it (parent schedules the big slot).

## USER rulings (verbatim, 2026-12-10)
- "the augment route must leave the play budget essentially untouched"
- "(part of the issue with them being searched is that the budget kicks in and quality degrades, in addition to the CPU hit)"
- "I think I would rather cost CPU than quality"
- Each extra-search site must be listed for the USER's review (mechanic, how often it fires, why it can't be solved directly).

## Extra-search sites added
None. The allowance adds no new search: it re-bills existing A-added plan scoring (m1 plans, bp/group/rev waves) to a capped
side meter, and private dedup sets can make an A plan re-score a state a base sibling's dedup would not have recorded for it
(A plans still READ base records, so no base-scored state is re-searched by A); a base plan may now re-score a state an A plan
reached first (the original engine scored it too). Firing counts are in the [aug-allow] scopes/refused fields once gates run.
