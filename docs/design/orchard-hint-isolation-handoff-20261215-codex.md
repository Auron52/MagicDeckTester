# Orchard hint isolation candidate — 2026-12-15

Owner Codex `/root/orchard_r4_counter_verdict`, sole writer in this checkout.
Parent `/root` is the acknowledged same-type backup, has repository/tool access,
and owns broad/Coin files and the live Coin 24k BIG run. No recursive backup.
Concrete scoped Codex goal ACTIVE; verified recurring 25-minute timer cell 26.
No verified wakeup after host/session closure; owner retains the active turn.

Objective: implement narrowly hint-only per-trial/per-consumer proof isolation
and meaningful populated/nested/sibling/state/work-charge tests; deliver a
compiled/tested candidate for parent review. No adoption, shared landing,
large held-out run or quality claim. The Hinata quality failure remains blocking.

New persistent checkout `.claude/worktrees/orchard-hint-isolation-codex`, branch
`wip/orchard-hint-isolation-codex`, from diagnostic verdict `2e237c27f`.
Frozen diagnostic checkout `.claude/worktrees/orchard-recover-claude` and its
src/test/helpers/logs remain untouched; original HS6 branch stays3012d276d.

Initial setup: sparse checkout completed normally (`git checkout`, PID580564,
tool72976 drained0).
Exact setup: `git worktree add --no-checkout -b wip/orchard-hint-isolation-codex
.claude/worktrees/orchard-hint-isolation-codex 2e237c27f`, then
`git sparse-checkout init --cone`, `git sparse-checkout set src test scripts docs
cmake tools .claude/skills .agents/skills decks/Hinata 'decks/Stuffy Doll'`,
`git checkout`. Host free space after setup started 7,595,638,784 bytes (>4GiB).

No build/engine launched. Initial host MemAvailable9.50GB cannot cover measured
4.5GB TS compiler plus8GiB host reserve. Before compilation require measured
small-lane admission, one compiler, own cap sufficient for TS, host8GiB,
SwapFree10GiB and host disk4GiB. Coordinate with parent if memory is insufficient.
Official `./build.sh` only; compiler output/binaries on BUILD volume. No PGO.

## Candidate authored — 08:36 UTC

TurnSolver now has separate HintIsolatedContext/HintIsolatedApply wrappers,
defined after IdHintScope. HintTrialScope detaches only g_idh_map, leaving caller
payload/nodes intact, and swaps out idhgame::t_prev. It restores ownership after
nested destructors, independently for each Context and whole Apply trial.
Both completed-list consumers use the wrappers. ForeignContext/Context/Apply
and public direct negative seam retain strict unsupported-context rejection.
No whole ThreadState swap and no work/budget restoration. No new flags.

Tests authored in existing test_rfx_pipeline TU (already included in the current
mtg-regression-test target): populated same-key/different-field maps and node
addresses; nested owning and borrowing scopes, previous-map fallback, private
state reset across repeated trials; A/B/A accepted/static/runtimeBP/lethal/
Spirit-lethal proofs with sentinel receipts and actual apply/payment/priced
charges; 14 unsupported contexts combined with populated hints; both actual
consumers fold repeated lists with hints while retaining all physical outcomes.

Static diff whitespace check PASS. No compile/runtime result yet. Host
MemAvailable fell to8.54GB, below compiler-plus8GiB reserve; parent notified for
serial resource coordination. Prepared next official command is one-compiler
`./build.sh release -- --target mtg mtg-analyze mtg-regression-test` in an
admitted guarded small lane. No CMake/test matrix changes. R4's unchanged
consumer counters report installed restored caller frames on a decline, so
future hint-map counts are not an exclusive cause after this repair.

Next: freeze/commit candidate, obtain measured resource admission, compile and
run focused Orchard tests under a separate completion waiter. Preserve every
failed attempt, repair any defect, then freeze a new source if needed. Parent
reviews candidate/evidence before any adoption or wider quality/cost work.
