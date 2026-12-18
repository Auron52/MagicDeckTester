# Manual references while the baseline profile is pending

Owner `/root`; standby `/root/postcompact_continuity_backup`. Same ongoing
Triple/Orchard/Coin objective, root status timer3867/start267968 and completion
observer129; standby timer6095/start321363. Root remains active. No verified
closed-conversation wake guarantee. Existing goal retains the resumed objective;
its obsolete blocked API label cannot be resumed with the available tools.

Objective: make Triple Triad selectable for manual reference recording in the
PRIMARY viewer, without inventing a baseline profile or claiming generation is
ready. The engine already accepts an absent profile and uses built-in defaults;
the deck picker is what currently disables it. Add an explicit viewer preference
for unprofiled decks, default off, with a visible pending-profile indication.
Human choices, engine source, profiles, saved references and automatic generation
remain unchanged. This is separate from completing the actual baseline run.

Stage: implementing the client preference on source6b/testfc2c135fe83d27a431c3e32c4586bef12b32e525,
branch `wip/triple-reference-access-20261216-codex` in the existing Coin-ready
checkout. Coin's exact6b readiness evidence remains in sibling readiness docs.
No new engine build or bulk benchmark is planned for this client-only change.

Actual Triple baseline continues independently: driver296312/start7291707,
child296343/start7291872, completion observer2167, main92920. Immutable source4030;
1000/d5/b20/max8/seed2215001, four workers, whole14GiB guard and independent
host4GiB floor. Outputs `PRIMARY/logs/Triple_Triad_viewer/baseline-lifetime-r7-20261216`.
No compiler or bulk companion. No partial result counts as a completed profile.

Next: verify the actual picker with jsdom and the existing viewer checks; then
exercise the existing PRIMARY human protocol without a profile, preserving all
references and resource guards. Land this client-only checkpoint on PRIMARY by
fast-forward, preserving the pinned engine and protected files. Serve only from
PRIMARY; no linked-worktree server. A real reference must not be saved by an
automated verification run or represented as user work.

Other work is protected: Orchard23/default adoption proposal and broad lifetime
candidate live in separate worktrees. Root is also assembling their later
combined delivery, which is not the engine used by this viewer change.
