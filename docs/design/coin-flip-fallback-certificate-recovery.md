# Coin Flip fallback certificate recovery — active investigation

Owner: root Codex, same active Coin admission/Triple Triad goal and root status timers/standby as coin-flip-codex-handoff.md. No policy adopted. This is the production-refinement candidate for the default-off p1 diagnostic in d4769a351, pending its first exact-state result.

## Evidence

Seed3015 game_index12 at default depth5/budget20: T3 fallback really simulated win4 (natural T4 Stitch48; m2 SteamVents46; extraT4 Mountain37/Recruiter21 fetching Tavern56 at breakpoint0; m2 ComboOff). Real T4 has identical physical hand, battlefield/taps, life, consumed flip map and next12 library IDs, but searches Efreet15 and wins5. Observer replay preserves original digest2bc5be8ccead75da and1613839units. CurrentFullSearchRootState is NOT read by Coin policy; its three current readers are Gods methods. The original null-versus-real-full-root context therefore does not withhold the witness's choices.

Broad MTG_LAZY_LEAF_BUDGETED=1 wins4 cheaply (173590units) but changes T2 tutor, so it does not establish exact-state repair. Diagnostic p1 probe currently uses a private scalar TT, shared original budget, constant horizon, original max_turns and current credited-round cutoff; only complete actual-current-round SearchLine may commit. TURN=4 isolates the original decision if the Orchard correction leaves its prefix identical. No miss becomes a negative proof and no search work is refunded.

## Narrow production candidate, only after feasibility is proved

1. Maintain a normal AIEngine fallback-win target, distinct from all read-only m_nonconv/m_fd diagnostics. Reset it in HandleMulligan. Update only for real pre-combat fallback decisions with a STRICTLY FUTURE, actually simulated in-horizon committed_win (turn<committed_win<=max_turns and committed_win-turn<=committed_sub_depth). Current-round SolveWithLookahead can use projected wins_this_turn shortcuts, so those are not a future simulation certificate. Keep the target0/no-target by default, and do not arm from a blind-search hypothetical library. Full-line replay already retains its own phases; the missing scalar fallback continuation is the specific trigger.
2. Pass that target to FullSearchLineHybrid as an optional final parameter (other callers default to no target). When the target is due, run the cheap depth1/current-round certificate pass BEFORE expensive rollout work. No overhead on earlier decisions and no activity inside keep/bottom trial games. The numeric TURN selector remains diagnostic-only for the first comparison; production need not depend on an arbitrary round number.
3. Treat the target only as a reason to search for a complete current-board certificate. It is not proof that a changed board still wins, must not bypass legality/replay, and must not alter or suppress nonconv/FD reporting. A failed probe falls through with its work charged; unresolved inconsistency remains a blocker.
4. Keep every m1/m2 phase and breakpoint record in the found line and use the existing committed queue across same-round extra turns. Do not enable the incomplete generic EtChain tape or introduce a second recording mechanism.
5. Preserve/reset normal per-game state when AIEngine is reused; prove a shared keep/bottom rollout cannot consume or update the real target. Do not use a diagnostics-enabled switch as a hidden behavior prerequisite.

## Required checks

- Default/unset and explicit0 arms keep the new-source baseline digest and work.
- Diagnostic ON/TURN4 preserves real T1–T3 plans and the full T4 prefix, then actually executes win4 or honestly reports probe miss/truncation.
- The history-triggered arm preserves that prefix too, reaches win4 with complete replay, and does not require the turn selector.
- Budget exhaustion never publishes a win or no-win claim from incomplete records; unlimited-budget behavior remains unchanged.
- Pooled versus solo replay and sequential same-worker games agree, including target reset.
- Measure all current-source changed games, blind policy study and cost gate; complete all3admission tiers. Existing broad lazy result is not an adoption measurement.

If the p1 search cannot retain/reproduce the witness within the original budget, investigate retaining the earlier actual fallback continuation instead; do not spend an uncharged allowance or waive the detector.

Read-only review also requires explicitly stashing/restoring this normal target alongside m_committed_line around shared-engine rollout entry, even when the rollout guards should keep it inert. No production code applied yet.

## Exact-state result (~16:08UTC)
Corrected-source default OFF completed0: exact3015win5, original digest2bc5be8ccead75da,1613843units (four more than observer source); both matching-draw Stuffy d0 repros now win4. ON/TURN4 completed0: actualwin4,1extra,546010units, aggregate digest77ea23e135679f44, CPU74082ms versus OFF293312ms. BUT T4traj committed_win9/subdepth0, so this is a probe miss/budget-reallocation effect, NOT a complete recovered p1certificate. T1-T3 plans/prefix remain identical. Do not adopt the target-hint candidate merely from actual faster outcome or detector silence. Investigate retaining the earlier actual simulated fallback suffix through existing phase recorder/replay. Logs orchard-p1-off.log and nonconv-3015-p1-turn4.log/wins preserve evidence.
