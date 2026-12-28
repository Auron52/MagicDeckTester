# Handoff: duel hidden hand (wip/duel-hiddenhand), first agent -> next agent

Read first: `logs/duel/duel-hiddenhand.md` (gap with citations, design H1-H6, status). Base: origin/wip/ctl-int10
d49baa564 (origin/feature/control-mode was still 3d246d288 at start). Worktree:
`/workspaces/MagicDeckTester/.claude/worktrees/duel-hiddenhand`.

## Done (commit: see `git log` on wip/duel-hiddenhand, the WIP commit after d49baa564)
* Gap confirmed by code reading (ledger section 1). The repro is a unit test (H1 case: no-zone duel state -> no
  Thoughtseize variant; with the zone view -> variants).
* Implemented (untested, unbuilt):
  - H1 `ZoneReadsOf` P20 line (`src/duel/DuelZoneWire.cpp`), flag `MTG_DUEL_HIDDEN_HAND` (DEFAULT ON) read in
    `oppdiscard::DuelHiddenHandOn()` (`src/core/OpponentDiscard.h`).
  - H2 `Forecast::det_hand / det_hidden / det_hand_on` captured in `PlayForecast` (main forecast only, via `det_out`);
    `duel::AlignOpponentHandToForecast` (DuelZoneWire.cpp) used by `ResampleOpponentHidden` (sample k) and at turn start
    in both routes (`DuelRunner.cpp` ~6824, `DuelSplit.inc` ~3025).
  - H3 `RemovalCounterfactual` hand entries dest 4/5/6/7 + `ApplyForecastHandEdits` (`src/duel/DuelLandForecast.cpp`),
    maker passes them to `PlayForecast(..., hand_edits)` after `DeterminiseSample`; flag `MTG_DUEL_HAND_CF` (DEFAULT ON).
  - H4 `nck::RootKey` pick-free for opponent reveal-pick casts incl. the whiff (`src/ai/NcK.h`); whiff variant in
    `ExpandTargetedDiscardCast` for duel receiver states.
  - H5 `CoreRealHandScope` opened in `ResolveTargetedDiscard` (opponent target only) + searched pick via new
    `g_duel_resolution_chooser` (`src/core/GameLogger.h`, nulled by RevealLogPause), installed by
    `AIEngine::BlindRealTurnScope::DuelPick` (`src/ai/AIEngine.cpp`; main-1 valued pre-combat); `BlindChooseOutcome`
    now blinds only when `blindsearch::On()` (it was only ever called then: identical). Flag `MTG_DUEL_DISCARD_RESOLVE`.
  - H6 Syphon Mind: duel model sheds via `ChooseNonCleanupDiscardIndex` (not hand[0]); executor records the owner's
    discard through `duelhook::g_record_owner_discard` (`src/core/DuelHooks.h`, registered in `DuelChannel.cpp`, real
    state only).
  - Unit tests `test/unit/test_duel_hiddenhand.cpp` (registered in CMakeLists.txt).

## Running jobs
* UPDATE: burst `hh1` ended `build=cancelled test=cancelled` (cancelled before compiling; not by this agent). Nothing
  is running. Step 1 below starts with a fresh burst4.sh build of the committed tree.
* (was) Burst build `hh1` (PID 2865337, `burst4.sh ... duel-hiddenhand hh1 test`), queued behind rootkey / cards4a / delver
  bursts. Marker: `build/scratch/duel/stage3_stack/burst_hh1.DONE` ("build=RC test=RC"); logs `burst_hh1.build.out`,
  `burst_hh1.test.out`. It builds the tree as committed. Binary afterwards: `build/wt/duel-hiddenhand/Release/mtg`.
* No games running. Prepared, not run: `build/scratch/hiddenhand/run_arm.sh <arm> <binary>` (5 sanity duels from
  `mk_manifest.py`: Swamps vs Stompy/EE/Cyclone, Crucible vs Merfolk/Midrange Burn; KEEPCOND=1); base binary copied to
  `build/scratch/hiddenhand/mtg.base` (= int10, src tree 6aa4e6c4). Swamps/Crucible have no profile; the manifest omits
  it (untested whether the duel runner accepts that).
* A/B manifests written (120 jobs: Swamps, Crucible, RCS, Esper Curse Control x 5 small-set decks x both seats x 3
  seeds, held-out seeds +400000): `build/scratch/bigq/hiddenhand_{off,on}/manifest.json`. The `.job.pending` files are
  NOT written yet (2050-hiddenhand_{off,on}.job.pending, modelled on 2047/2048; arm off = `MTG_DUEL_HIDDEN_HAND=0`; both
  arms `MTG_DUEL_NC_KEEPCOND=1`; copy the final binary to each dir first).

## Remaining, in order
1. Read `burst_hh1.DONE`; fix compile errors / failing units (batch fixes, rebuild rarely via burst4.sh).
2. Goldfish identity: Swamps + 1-2 suite decks, old (`mtg.base`) vs new, via `scripts/box_lane.sh --slots 2 --cap-gb 6`
   (goldfish manifests may need `ignore_play_profile` when forcing --depth); digests must match.
3. Duel sanity via the lane (`run_arm.sh hh_new <new bin>`), read logs: discard cast, pick per opponent, re-solve at
   resolution (`MTG_BLIND_TRACE=1` prints `[blind-outcome] ... duel_discard_pick`), revealed cards tracked; watch CPU
   (H3 replays: up to ~7 forecast games per sample per pick decision; report the cost).
4. Write the two `.job.pending` files; finish the ledger (verdicts, cost, open questions); push wip/duel-hiddenhand.

## Open questions (defaults taken)
* KEEPCOND for the hidden-hand route: the USER ruled "Mulligans must be taken into account when modelling the
  opponent's hand"; mulligan-awareness here comes from the forecast's sampler, which is `MTG_DUEL_NC_KEEPCOND` (default
  OFF, its own A/B 4x-nckeep pending). Default taken: the sanity and A/B runs set KEEPCOND=1 on both arms; turning it on
  by default is the USER's call after 4x-nckeep.
* Owner-choice model in our worlds uses the generic non-cleanup ranking, not the opponent's own provider (gap noted).
* FC-HAND (per-turn forecast hand count) deferred to R8-D (no consumer yet).
* The leaf-burn term (`DuelChannel.cpp` ~2058) reads `opp.hand.size()`; it now sees the real count in duels with a P20
  list (it read 0 before). A correctness change that moves those duels; noted for the A/B.

## USER rulings from the brief (verbatim)
* "what we are optimizing for here is not the same as goldfishing. We should be optimizing for win% not win turn."
* "against burn we should be using basics whenever possible. (as long as it doesn't mess up our mana)"
* "Mulligans must be taken into account when modelling the opponent's hand; revealed cards must be tracked."
* Stone Brain (Q-B5-6) may use the opponent's decklist plus revealed cards.
* No greedy pick inside the search window; heuristics only in DecisionProviders and only to restrict/order options;
  "do nothing more" always an option. A prune that removes lines needs data showing it safe AND the USER's agreement.
  Clairvoyant wins are not regressions.
* X-3b: "we should use inference to analyze any changes in behaviour and think about whether it is a potential
  regression or not even if there was no change in the win status".
* Process: builds only via burst4.sh; games only via box_lane --slots 2 --cap-gb 6; push only wip/duel-hiddenhand.

## UPDATE 2026-12-28 (second agent) -- supersedes "Running jobs" and "Remaining" above
* USER: "Ideally if we do some CPU work it would be on a combined branch. (at the end)". Burst `hh1` was CANCELLED by the
  parent before it started; no per-agent build or game. My own lane runs (base arms on mtg.base) were stopped; partial
  base data kept (ledger 3.2). Nothing is running.
* Review-by-reading fixes committed on wip/duel-hiddenhand (see ledger 3.2): H5 no-win tie-break (the pick no longer
  degenerates to the order hint on the duel's no-win plateau), H6 viewer prompt held off, H4 key via ActionCastDef,
  gating (scope only on receiver + flag; forecast det_hand only when the other side reads Y's hand), include move.
* A/B jobs written: build/scratch/bigq/jobs/2050-hiddenhand_{off,on}.job.pending (+ hiddenhand_on/report.py); they need
  the combined binary as hiddenhand_{off,on}/mtg.kab and env -C / --cards-json repointed.
* Remaining = the parent's combined-branch validation: compile + mtg-test; goldfish identity (gf/manifest.json,
  run_gf.sh); 5 duel sanity games (run_arm.sh, MTG_BLIND_TRACE=1) read decision by decision; then the 2050 A/B.
* Integrator note: wip/duel-rootkey (ed0e622d9) rewrites nck::RootKey -- keep its tokens and re-apply H4's opponent-pick
  rule (`>@hand` for a reveal-pick pin at the opponent and for the unpinned whiff).
