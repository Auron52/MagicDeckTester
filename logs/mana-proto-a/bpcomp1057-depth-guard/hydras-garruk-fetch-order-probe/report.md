# Hydras Garruk plus fetch ordering probe: no witness closure

2026-12-16. Comparison-only source in the isolated `mana-proto-a-la-alpha` worktree,
built with `./build.sh` (optimized Release). Binary SHA-256:
`517c88bdc3576d28b1f4e155b77e7c62865b786c07432ff3f5dfdf1b7d96e963`.
The transient patch added a default-off `HydrasProvider::PlanMoveOrderFront` rule for
a plan combining Garruk, Primal Hunter's `ActivateLoyalty` ability index 1 (−3 draw)
with a cast of Search for Tomorrow, Nature's Lore, or Three Visits. It did not remove
or change any candidate or the user's Hydras cast order. The transient patch was
removed after this failed probe; the isolated branch is clean.

The off and on runs used the **same binary**, `manifest.json`, one thread, and the
shipped depth 5 / 20 ms Hydras seed 1541284. `MTG_DUMP_UNITS=1`; the only tested
change was `MTG_HYDRAS_GARRUK_FETCH_FRONT=0` versus `=1`.

| Arm | Win turn | Per-game digest | Units |
|---|---:|---|---:|
| Off | 7 | `5caf0d1c9843aa2f` | 77,389 |
| On | 7 | `5caf0d1c9843aa2f` | 77,389 |

The batch aggregate digest was `5fd39a5667e61cd5` in both arms, matching the
fresh held-out witness. A print-only `MTG_FSW_TRACE=1 MTG_FSW_TURN=6` on-run also
showed the same first turn-six `d1` plan sequence as the archived off trace:
Forest plus Garruk, then Forest plus Search for Tomorrow and Garruk. This simple
provider order does not reach the Nissa continuation earlier; no larger screen
was warranted. The extra turn-six enumeration charge identified in the
[budget census](../hydras1541284-wave-budget-probe/report.md) remains open.

The first draft of the probe looked for a Garruk *cast* and did not engage the
observed loyalty activation. The result above uses the corrected activation rule.
Raw off/on `.wins` and `.units` rows and the manifest are beside this report.
