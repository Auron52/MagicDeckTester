# EDF 1534977: pinned search mechanism probe

2026-12-15. The binary is `bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4` (Release, source tree `949c0e3d77b59231a04f6c6305b34a6a76b31b12`). All runs copied the archived depth-8/budget-0 manifests, shared `MTG_BP_DEV_SEQ_ALL=1`, `MTG_DVS_DEFER_DEPTH_GUARD=1`, `MTG_FD_ORACLE=1`, `MTG_DUMP_UNITS=1`, and `MTG_MANA_SOLVER_PLAY_STATS=1`. Each engine exited 0; no `[fd-diverge]` appeared. The source manifests and raw stderr/stdout/wins/units are retained here. `SHA256SUMS` checks every file except itself.

| Arm and diagnostic | Real win turn | Digest | Search units |
| --- | ---: | --- | ---: |
| Original control | 3 | `69b7d8d4406565e5` | 2,232 |
| A control | 4 | `8a3ac248fdf21b83` | 4,751 |
| A, game line cache off | 4 | `8a3ac248fdf21b83` | 4,751 |
| A, game line cache verify | 4 | `8a3ac248fdf21b83` | 4,751 |
| A, EDF combo rule query at root and lookahead | 4 | `8a3ac248fdf21b83` | 4,751 |
| A, `MTG_EDF_M2=1` full searched second main | **3** | `7dbd5592fded06c8` | **417** |

`fd-trace` shows that neither control search projects the original turn-3 kill. Both find a verified turn-4 line at pass 4 and stop deepening, despite the requested depth 8. The original line plays Brushland/Wild Growth T1, Adarkar Wastes/Cloud/Emiel T2, Kitchen/Wild Growth/Emiel blink x1 T3; the real game then runs 388 further blinks in its empty post-combat pass and wins T3. A's line instead plays Aether Hub/Cloud T2, Adarkar Wastes/Emiel/Wild Growth T3, then goes off T4. `fsw-path-line` confirms the Wastes T2 candidate is still enumerated under A; it loses to the projected Hub line because the single-main search does not see the later empty-pass go-off.

The `MTG_EDF_M2=1` diagnostic opens a **full searched second main** and returns a verified turn-3 line at pass 3. It chooses the original T2 Wastes line and explicitly finds an empty T3 second-main plan with Emiel blink x388. This is a causal representability control, not a candidate default: the EDF design record contains the user's 2026-09-08 constraint against searching an extra main, and a prior full-M2 budgeted regression. The 417 versus 4,751 units compare only this one seed with different outcomes; they do not estimate pooled CPU cost.

`MTG_EDF_CO_ROOT=1` plus `MTG_EDF_CO_LOOK=1` did not change the result. The stats report 1 lookahead node with a go-off candidate, but the rule table did not accept it. The game line cache controls likewise reproduce the exact A line, ruling out that cache as this seed's cause. The remaining single-main repair hypothesis is to mirror the executor's automatic go-off on its empty post-combat pass inside the search, without enumerating a second main. That is an isolated experiment, not part of the pinned candidate or adoption evidence yet.
