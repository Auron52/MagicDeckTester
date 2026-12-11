# duel-cand11-fix handoff (agent #4 for parent session 9343bb0f; 2026-12-11 ~10:55 UTC; handing off at ~225K)

Branch wip/duel-cand11-fix (worktree .claude/worktrees/duel-cand11-fix), REBASED onto origin/feature/control-mode
7c4c598f3 (NC landed). Pre-rebase tip 1f6511d98 = backup/2026-12-11/duel-cand11-fix-pre-nc (pushed). Rebased tip pushed
as wip/duel-cand11-fix-nc at b15500157 (CI 48724794304 GREEN). wip/duel-cand11-fix on origin is still the old c687660d5
(never force-pushed). Scratch: build/scratch/duel/c11fix4/ (bin = 40294e6dc build, binG = b15500157 build).

## Commits on the rebased branch (local tip df79cacce + this file)
* 763e26d9c..70687efdc: agents #1-#3 (TAX_PREPAY and LOOP_MACRO levers deleted; MTG_DUEL_HEX_SEARCH default OFF;
  MTG_DUEL_LOOP_ALWAYS_SWEEP lever default OFF; temporary MTG_DUEL_MACRO_SEARCH_ONLY lever).
* 40294e6dc: WM2 made UNCONDITIONAL (macro not offered when g_rollout_nest > 0 || g_greedy_solve_nest > 0), lever
  deleted. NOT ADOPTABLE (see results + USER ruling 2): the landing branch must instead RESTORE cand11 behaviour (macro
  offered everywhere, no lever) -- i.e. revert 40294e6dc's gate to `!HumanPlayActive() && WaveLoopSweepOffered(...)`.
* b15500157: TEMPORARY lever MTG_DUEL_ROLLOUT_PRECOMBAT_SWEEP (default OFF). Never measured: the NG arm (binG = WM2 +
  lever ON) was cancelled because WM2 failed on NC. Per ruling 4 its sweep-before-the-opponent's-attack becomes part of
  the always-sweep default (unconditional in the duel lookahead, lever deleted), measured on the cand11-behaviour base
  (WM2 reverted), NOT on top of WM2.

## USER rulings 12-11 ~10:40 UTC (from the coordinator; verbatim text in docs/design/duel-handoff.md last section,
## b63b6a659 on feature/control-mode)
1. ALWAYS-SWEEP: "Always sweep makes sense for any opponent creatures." Make the MTG_DUEL_LOOP_ALWAYS_SWEEP behaviour
   the DEFAULT whenever the opponent controls >= 1 creature, as EE's PROVIDER / deck-config restriction (a USER-owned
   prune of the hold), not a generic engine default; then DELETE the lever. Both sites: DuelRunner.cpp GenericWindow
   (the wins_ties option, ~line 1971 `s_always_sweep`) and the end-step sweep window (~line 3284 `s_always_sweep_end`).
   Check the windows really carry "opponent has a creature" and write that check EXPLICITLY. Unit test; units;
   identity 23/23 vs binland.
2. Q7 (WP10e macro fix adopted on net >= 0 per deck) is UNANSWERED -> the default (cand11 behaviour) stands.
3. Anchor = the FULL 21-deck set (target >= 50%). Report the ALL group first; creature13 is no longer the anchor.
4. ADDENDUM (coordinator, ~11:00 UTC): b15500157's lever is in the ruled area. USER verbatim: "Always sweep makes sense
   for any opponent creatures"; earlier: "always sweeping creatures immediately upon combo availability and when new
   creatures enter". So the LOOKAHEAD's sweep model must match the real policy: sweep as soon as the combo is live and
   the opponent has a creature, not only at the opponent's end step. A precombat / at-availability sweep in the rollout
   is PART OF the always-sweep default (not a separate USER question). Measure it (the NG idea: landfall/snow recovery
   vs merfolkturns), then land it WITH the always-sweep default, no lever left. If it hurts a deck, root-cause it and
   bring the mechanism; do not drop it.
Older (verbatim): TP "is NOT rules-correct ... and must never ship." "removing the macro is not an option; it was a
diagnostic". "Delete, don't lever."

## Results
* ID4: 6/6 digest-IDENTICAL to cand11.
* WM2 vs cand11 (pre-NC, 850): +0.009 (se 0.005), 14/6. dragons 0 | hydras +1 | landfall -1 (1/2) | merfolk +1 (4/3)
  | merfolkturns +5 | mill 0 | snow -1 (0/1) | stompy +3. Gauntlet EE 46.6 -> 46.9.
  ->opp flips (rc2 traces, digests reproduce): in all three the WM2 tutor (Sterling Grove / Idyllic Tutor) fetched
  Enchanted Evening or nothing where cand11 fetched Opalescence (landfall e016_g15 T4, e124_g01 T3, snow e144_g05 T3).
  Hypothesis (untested): without the own-turn macro the lookahead's only sweep is the opponent's END STEP, after its
  attack (TurnSolver opponent_turn runs PerformWaveOpalSweep after t_opp_combat).
* WM2 on NC vs binland (abF 844/850; binland arm = abL 550 + ab4 300, ab4 == binland verified on 8 overlap keys):
  -0.002 (se 0.004), 5 ->EE / 7 ->opp. dragons -2 (0/2) | hydras 0 (1/1) | landfall +1 | merfolk -1 (0/1) |
  merfolkturns -2 (0/2) | mill 0 | snow +1 | stompy +1 (2/1). FAILS net >= 0 per deck -> NOT landed. Table:
  `python3 build/scratch/duel/c11fix4/pair4.py abF`. EE win% binland -> fix: dragons 56.0->53.3, hydras 66.7, landfall
  69.4->70.8, merfolk 31.5->30.9, merfolkturns 54.7->53.3, mill 38.4, snow 68.9->70.3, stompy 25.3->26.0.
* HX3 (MTG_DUEL_HEX_SEARCH=1) vs cand11, 150 Merfolk: -0.020 (se 0.029), 8/11 (HEX v1 +0.007, 11/10). Default OFF.
* Rebased 40294e6dc build: units 4650/4650; identity 23/23 vs nc/landid.

## abF memory (coordinator's leak question) -- partial answer
* abF died twice at the 22 GB cap (rc=137). Iter 2 died with only 2-3 games in flight at 23.2 GB, pools small
  (plan 425M, fsl 0) -> ~10+ GB held by ONE game: NF__merfolk__e153_g06 (in flight 4864 s; on binland the same duel is
  5 rounds, 335 s CPU; under the fix it runs to round 8+). binland peaks: abL 10.1 GB at 10/10 busy, ab4 11.7 GB at
  24/24 (~0.5 GB/worker) vs abF 19.8 GB at 15/15. Iter 3 (2/8 busy): rss 3.1 -> 4.3 -> 5.6 GB over 20 min, still
  e153_g06. The tail was also SERIALISED: e153_g06/g14/g05n/g18 share the EE seed (same_seed_inflight=1) so all wait
  behind the hog. Not yet shown whether it is a leak or one pathological search (next: run e153_g06 alone in the lane
  under both binaries with MTG_BATCH_HEARTBEAT and compare rss over time; or valgrind massif on a short repro).
* Agent #4 KILLED its own chain (iter 3) + the queued chainG at ~10:50 UTC to free BOX.lock (2/8 busy for hours);
  the 6 unfinished games rerun in the lane: c11fix4/tail.sh (PID tail.pid; box_lane --slots 2 --cap-gb 16, --threads 2,
  --resume into abF). Marker abF/TAIL.DONE; it then writes abF/batch.err (iters + tail). Re-run pair4.py abF after.

## Remaining, in order
1. Implement USER rulings 1 + 4 (always-sweep default in EE's provider/deck config, explicit "opponent controls a
   creature" check at both sites, lever deleted, unit test; the lookahead sweeps before the opponent's attack too, from
   b15500157's site, lever deleted). Revert 40294e6dc's gate (ruling 2).
2. ./build.sh (BOX.lock or lane), units, identity 23/23 vs build/scratch/duel/nc/landid (wp9/identity manifest; script
   pattern in c11fix4/chain.sh). Always-sweep changes duel play: measure it vs binland on the FULL 21-deck gauntlet
   (ab4 manifest, nc/ab4/manifest.json; reuse ab4 as the binland arm) and report ALL first (target >= 50%; ab4 EE 41.2%).
3. Push wip/duel-cand11-fix-land (rebased on current origin/feature/control-mode, no merges) for the parent to ff-land;
   `gh run watch <id> --interval 60 --exit-status` in the background.
4. Finish the abF memory question (above) and report.
5. Always-sweep valuation notes (now moot for the default where the opponent has creatures): race-key tie -> opponent
   life before board (giants e033_g12); SearchResponse already uses common seeds per determinisation (FovDetSeed).
