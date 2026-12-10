# Mana payment redesign spike: live checkpoint

Owner: the Claude session that ran the Sea mana chain (worktree `.claude/worktrees/sea-walk-color`).
Design: [unified-mana-payment-solver.md](unified-mana-payment-solver.md) (landed on the shared branch at 25c36677a).

## State (2026-12-10 01:30 UTC)

USER decision 2026-12-10: the redesign takes priority over the incremental mana-oracle route. Prototype the
promising options, report the measured performance loss, and let the USER decide. A prototype need not pass
the oracle out of the box, but its remaining misses must be clearly fixable without extreme effort. Extra
search is kept to a minimum: it may be used without approval, but every site is listed for the USER's review,
and a costly site gets an alternative. The rulings are recorded verbatim in the design doc's §11.

Running agents (each pushes only its own branch):
| Work | Worktree | Branch |
|---|---|---|
| Harness H2-H8 (oracle and site shadows, certificate checker, timers, null prototype, driver, corpus) | `.claude/worktrees/mana-spike-harness` | `wip/mana-spike-harness-20261210` (H1 = e0de1571d) |
| Prototype A, the resource-time solver | `.claude/worktrees/mana-proto-a` | `wip/mana-proto-a-20261210` |
| Prototype D, the engine-replay line search | `.claude/worktrees/mana-proto-d` | `wip/mana-proto-d-20261210` |

Box sharing: the harness agent owns the big runs (16 threads, builds at 12 jobs); the prototypes build at 8
jobs and run in the small lane (2 slots) until the harness is ready.

Landed: the oracle isolation fix (339472dd0, 5d8c3c442) and the design doc, as 25c36677a.

Parked (incremental route, do not resume without the USER): `wip/sea-enumgap-20261209`,
`wip/sea-walk-sound-20261209`, and the old chain checkpoint in
`handoff-mana-chain-to-claude-2026-11-17.md` on `wip/sea-walk-aura-color-20261209`.

## Next

When the harness and both prototypes report: compare them on the §9.3 reports (residual groups and fix sizes,
the flexibility record, extra-search sites, cost), and present the results to the USER for the call.

## 2026-12-10 update: prototype A round 4 done, in-play measurement started

- Round 4 (wip/mana-proto-a-20261210 36b3587ac): per-fix regression table over 9 fixes; rework share of shared logic 0/9. Fixed R13 (Remand rider), R4b (energy in memo key), R9 (wild stash), R12 (Servant pre-pass + creature haste {C}). Root-caused, open and contained: R3, R7, R11 (EDF's largest residual). Open: R14 (550 AA set-aside failures, not root-caused), R2 (churn risk), R1/R1b (harness/caller).
- Extra search: order-search (Sea 21.8% of solver time) and aura-window (21.4%) are the costly choices; each has a candidate non-search alternative. filter-mode, colour-pick and untap-select are small.
- Harness caveat: the site arm is not byte-stable between binaries; check `records:` for UNALIGNED before trusting break counts.
- Running: in-play measurement round (lever default off; A decides gate+consider; stage 2 = applier executes A's certificate; held-out A/B at play settings on Sea, Jumbo, Elves, Niv, EDF, AA; tries the two cost alternatives).
- Next: recommendation to the USER (correctness, per-fix trend, measured in-play cost, migration plan, D's role, extra-search sites of A only).

## 2026-12-10 ~10:30 UTC: handed off to Codex
Direction confirmed by the USER: A is a completeness layer over today's code (augment gate + narrow fallback payer), no order search (enforced ideal orders A-E per USER rulings), quality before CPU, the parked incremental branches closed (not merged, not deleted). The handoff is `docs/design/handoff-mana-redesign-to-codex-2026-12-10.md` on wip/mana-proto-a-20261210.
