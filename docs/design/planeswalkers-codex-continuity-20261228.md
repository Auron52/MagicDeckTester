# Planeswalkers Codex continuation — 2026-12-28

Owner: `/root`, conversation `01a2be46-8058-7091-9a4a-e610d6d5c9d0`; the active global deck-landings goal covers this work. Primary handoff: `docs/design/claude-to-codex-handoff-20261228.md` in PRIMARY. Same-type backup `/root/continuity_backup` has verified tool access and a 30-minute timer; root watchers are cells 8 (30-minute progress, separate two-hour status, inherited Stage 4 completion) and 16 (PW baseline build). Host-closed survival is not established.

## Objective and current stage

Finish the missing USER-directed Planeswalkers discard buckets/pre-table bucket bottoming, and reduce real search cost without changing legal choices, mulligan policy, or shipped play settings. This isolated worktree starts at `a55ac2d60`; the landing worktree remains frozen while its current-source full unit target builds. No new build or simulation has started here. Exact-storage provider opt-in and an eager/lazy PW fixture are now implemented, awaiting compile/runtime verification; bucket implementation is next.

## Evidence

- Existing Stage 4 runs from **another** worktree: python 738193 / engine 738218, `build/scratch/claude-planeswalkers/stage4.{json,err,done}`. Do not duplicate or cancel it. Latest observed card-score index 678; engine RSS ~4.6 GiB, historical peak 15,430,948 KiB. Five-second CPU sample: 1.0 core, due to inherited memory admission at 25% of 18 GiB. Its worker cap remains 20 following five OOMs.
- Existing landing rebuild: shell PID 1204771, native session 11767, `bash build/scratch/claude-pw-land/build2-codex.sh`, common build lock plus two-slot memory-capped lane. Release rc 0; full unit compilation still active. Root must run units/scenarios after completion.
- Early suite cost probe (small sample): real PW 98,160 vs Hinata 58,165 ms/game = **1.688x**, required <=0.65x; units 1.451x. Final pooled probe remains required after the profile completes.
- Read-only review by continuity_backup: existing exact `PbLazyCompactPreparedActions` is reached for ordinary final candidate lists only in Triad contexts. PW residual walker×cast products retain full action vectors. Minimal experiment: opt PW into exact adjacent-run action rows in `PbAxesAndTwins` after all axes/twins, with `full_view=false` to preserve real representatives. Existing idle/putback/combat/Summit witness guards and eager cache prices must remain intact. Do not enable generically: other providers charge materialized vector size. This reduces retained/nested-list memory; it does not eliminate the initial eager construction peak.
- USER's latest discard rulings are preserved verbatim in `discard-bucket-drafts-curses-pw-triple.md`, copied from `wip/notrade-cantrips-20261222`. Duplicate walkers and duplicate Oath are live, duplicate walkers rank above surplus mana, and an ultimate-on-entry duplicate keeps its normal value. Ral is first except lethal Chandra; additional Season is middling. No new mulligan-profile generation is authorized before all five required deck landings.

## Next actions

1. Implement exact-storage opt-in as its own commit, with an actual PW eager/lazy equality fixture. Use per-job off/on arm; verify exact plans, prices, units/digests, and measure RSS on gi3/5/6/7 before adoption.
2. Implement USER-amended bucket policy, with targeted tests for net-of-board quotas, mana colour restrictions, duplicate walker/Oath handling, Season and lethal-Chandra promotions, and staged/required-piece protection. Measure effort saved and confounded quality before landing.
3. Build only through `./build.sh`, after current PW/Coin builds using the common build lock. Do not mutate their source trees.
4. Integrate validated commits into the PW landing branch; parent alone runs shared push-queue/GT/CI/viewer procedure.

Other agents own `curses-land-20261228` and `coin-fiery-target-20261228`. PRIMARY's `test/ref_bench.json` and untracked `build.lock`, `run4.pid`, `decks/Curses/`, `decks/Planeswalkers/` are unrelated and must be preserved. This tree owns only its new continuation, copied discard draft, and subsequent explicit PW changes.

## Implemented, not yet compiled

- Exact storage WIP commit `4ccf57d5c`: provider-owned `CompactMainPlanActions`, per-job `MTG_PW_COMPACT_ACTIONS`, calls the existing exact adjacent-run compactor after all axes. PW fixture compares every eager/lazy plan, actions, idle pass and cast+activation presence. Other providers stay off; no legal alternative is dropped.
- Bucket policy now authored from all latest rulings: five-land preference / six-source fungible mana parent, two best walkers, net-of-board Season/Oath, live duplicate walkers above surplus mana, ultimate-on-entry duplicate promotion, lethal castable Chandra above Ral, Narset promotion at six sources, complete distinct 34-card final tie-break. One candidate through engine staged/required protections; full shed order re-evaluates per shed. `MTG_PW_BUCKET_DISCARD` and `MTG_PW_BUCKET_BOTTOM` are default-on USER-directed draft levers, not a measured shipping result yet.
- Provisional readings to measure/review: where quotas cannot all fit, later-built quotas shed first (mana, walker floor, Season, Oath keep-build order); a Season in hand does not count as already doubling entry loyalty; Chandra immediate-lethal promotion requires current untapped mana and Season on board; Narset's six-source threshold is the existing draft's proposal; source colour distance uses visible board+hand potential, while Pool needs another non-Pool land and Beacon contributes one net source. Bucket ranks do not inspect library order or opponent hand. In-game `+1` Liliana remains searched; this policy only ranks its discard in the existing beyond-horizon path.
- Next: commit bucket WIP, then after the frozen landing build completes, run its full units/scenarios, cherry-pick these isolated commits into the landing tree, build through the shared lock, and run focused exact-storage/bucket fixtures before any pooled A/B. No result is certified yet.

### Independent source review corrections

Standby Codex reviewed the storage fold and bucket implementation without builds or mutations.
Storage review found the existing generic compactor preserves exact order, eager price and live
witnesses; retained storage, rather than initial construction peak, is the expected benefit.
Bucket review found and corrected Beacon walker-only colour leaking into Season/Oath/Birds,
Pool missing Beacon's reflected unrestricted colours, Oath erasing non-walker colour distance,
and overflow re-sorting losing the hand-duplicate classification. Separate unrestricted/walker
supply and need arrays now carry the restriction, and duplicate classification survives the floor
selection. Focused fixtures were added. All changes remain uncompiled and unmeasured WIP.

A follow-up source check also replaced the lethal-Chandra promotion's manually reconstructed
bill with the shared `EffectiveSpellCost`, so Beacon's restricted walker fix is honoured as well
as Oath. Added a five-source Beacon fixture. No compile/runtime evidence yet. Prepared (not
launched) exact-storage pooled manifest: `build/scratch/claude-pw-land/compact-codex/manifest.json`,
off/on gi3/5/6/7 with both new bucket flags OFF and a profile-free scratch deck. Arm-specific
peak RSS cannot be inferred from one pooled process; only paired timing/units/digests and an
overall process peak may be reported from that run.

### Frozen baseline runtime result (first check)

Release + current-source full unit target build at `a55ac2d60` both rc0. All eight PW/FiveColour
scenarios PASS (`build/scratch/claude-pw-land/scenarios-codex/summary.json`). Focused units find
22/23 pass: the newly inherited counter-powered Oko fixture fails at line651. The earlier 5d
fix corrected the initial target filter, but a SECOND `gain <= 0` filter still subtracts
`EffectivePower` and drops the same 6/7 Birds. Corrected this leftover gate to base power in the
isolated tree; the existing failing fixture directly covers it. The full frozen baseline unit
run is still active, so no final count yet. This fix changes real target availability and needs
its paired play validation/recovery, separately from exact-storage equality.

The Oko value-gate fix now has a per-job `MTG_ELK_BASE_POWER` A/B lever (default ON; OFF reproduces
`a55ac2d60`'s inherited value gate). The existing fixture checks OFF reproduces the missing target
and ON restores it. The exact-storage manifest pins this lever OFF in both arms, preserving the
historical heavy-game geometry; policy-quality comparisons will pin the same fix state in both
arms. A separate play-fix comparison remains owed.

### Separate cutoff optimization, WIP

Read-only scout confirmed `MTG_LEAF_KILL_ONLY_EXTRA` is already default ON, so the old5f extra-turn
label is misleading. Only the FREE-turn stand-down needs narrowing for that identity. Added PW's
`FreeTurnImpossibleThisTurn` sound certificate, per-job `MTG_PW_KILL_ONLY_LOCK_BOUND`: excludes rule
unarmed, nonzero active player, terminal/no-real-opponent, pending free/extra queues; then reuses
`!LockReachableThisTurn`. Full library reach, optimistic capacities and unknown/borrower fail-closed
behaviour remain. Engine consumes it ONLY at kill-only cutoff arming, after cheap gates; no global
NextTurnMayShareRound/extra-turn predicate changed. Tests cover guard failures, unknown library card,
Ral ultimate and borrower. Runtime fork-oracle, finite-budget play A/B, unlimited slower recoveries
and final cost probe are all still owed. Exact-storage manifest pins this new lever OFF in both arms.

Frozen baseline full units completed: **5,798/5,799** cases, **4,100,139/4,100,140** assertions;
only the same Oko line651 failure. Baseline mtg and mtg-test are copied with SHA256 identity to
`build/scratch/claude-pw-land/bin-a55ac2d60/`. Eight scenarios PASS. Source freeze may now end;
landing tree will rebase onto shared `149964dc3`, then receive these WIP commits for current-source
build/test. Upstream MSVC near/far fix is also cherry-picked into the isolated branch (`7e3b1e16c`)
for its Windows CI; skip that duplicate when landing onto `149964dc3`.

## Codex active continuation (2026-12-28 20:54 UTC)

Owner `/root` (active deck-landings goal), standby `/root/continuity_backup` verified tool access and
30-minute checks. PRIMARY handoff `docs/design/claude-to-codex-handoff-20261228.md`; detailed PW
continuation `docs/design/planeswalkers-codex-continuity-20261228.md`. No host-closure survival
claim; the current Codex turn stays active.

- Frozen `a55ac2d60` Release + full-unit-target builds rc0. Focused 22/23 and full **5798/5799**
  cases passed (4,100,139/4,100,140 assertions); only Oko counter-powered-target line651 failed.
  All eight PW/FiveColour scenarios PASS. Baseline binaries + hashes retained at
  `build/scratch/claude-pw-land/bin-a55ac2d60/`.
- This landing tree is now rebased onto shared `149964dc3` and includes nine root WIP commits,
  through `87ad17d4d`: USER-amended buckets/pre-table bottoming, exact action-storage opt-in,
  Beacon/Pool/Oath/duplicate fixes, completed Oko second-filter fix with per-job arm, and a
  separate kill-only no-free-turn certificate using the existing conservative PW lock bound.
  Source review passed; NEW CODE HAS NOT COMPILED OR RUN. No suite/cost/adoption claim yet.
- Source now freezes for `bash build/scratch/claude-pw-land/build3-codex.sh`. It first waits for
  Curses `build/scratch/claude-curses/land/FINAL_BUILD.DONE` rc0, giving its required incremental
  rerun priority, then takes the common build lock and two-slot lane cap3GiB/slot. It checks the
  pinned HEAD and clean source, runs canonical Release + full-unit-target builds, and records
  `build3-codex.{pid,status,log}`, `build3-codex-test.log`, `build3-codex.done` in this scratch dir.
- After build success: focused new fixtures, generic lazy-action fixtures, full units, eight
  scenarios; then exact-storage pooled eight-game manifest `compact-codex/manifest.json` (bucket,
  Oko fix and cutoff-bound flags OFF in both arms except storage), kill-only fork oracle and play
  A/B/recoveries, bucket cleanup labels and bottom quality/effort A/B. Full final cost probe/profile,
  suite/backstops/runtime gates and shared landing remain outstanding.
- Existing Stage4 python738193 / engine738218 continues from OLD worktree; last card-score
  progress700/1000, RSS~4.7GiB. Never cancel/duplicate it. Root timer/completion cell8 remains active.
- Coin and Curses worktrees/files belong to their agents. PRIMARY's unrelated ref_bench/untracked
  deck folders are preserved. Viewer remains PRIMARY only. Reference safety scan rc0, no refs changed.

### Pre-build evidence-infrastructure correction, 21:09 UTC

No new PW compilation had started (still waiting Curses final marker). Stopped ONLY the queued
build wrapper1259027 and queued validation1267167, then integrated testing-only per-job
`MTG_PW_DISCARD_FAN` (defaultOFF), plus the shared Panglacial reference snapshot. The fan lets
Stage5i compare every searched shed against the bucket's first pick; normal one-candidate play
is unchanged when it is off. Added a fixture for full order and staged/required protection.
Commit db91859db; data309be5bc4. New source remains uncompiled/unmeasured.

Root will re-pin build3 and validation wrappers to THIS documentation checkpoint, retaining the
same Curses prerequisite, canonical build commands, side/lane bounds, and eight scenarios.
Validation identity guards now execute AFTER admission and recheck HEAD/source/scenarios and
binary hashes again after completion. Exact-storage manifest explicitly disables the fan in both
arms. Triple's queued build waits the same PW success marker; it has not started either.
Latest wrapper IDs/waiters live in PRIMARY's tracked handoff and scratch watcher inventory.

