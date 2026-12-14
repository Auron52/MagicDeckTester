# Coin runtime readiness — Codex handoff

Owner: `/root/coin_generation_runtime`; standby: `/root/continuity_backup`.
Objective: finish source-matched runtime/mismatch readiness verification against the frozen Coin engine. No builds/PGO, BIG jobs, tier runs/GT acceptance, artifact generation, settings timing, viewer changes, PRIMARY edits, or reference-original changes.

Stage: instruction/readiness evidence audit. Current owner active on 2026-12-14. No simulation process launched yet.

Worktree: `/workspaces/MagicDeckTester/.claude/worktrees/coin-viewer-controls-codex`, branch `wip/coin-viewer-controls-codex`.
Existing pins from parent: immutable attempt4 engine SHA256 `a939463ee45ac9c74e3431cea1e74813b6a5192989a97bb03dd8c439d9ba0a33`; src tree `c9aec00fb0c0af967049a904d9ab6256edc08f6b`; test tree `0d3eef11ffbac83c515f868f3af1ec8789eb1d2a`.

Next: read readiness/replay/benchmark evidence and authoritative workflow; identify actual unrun runtime/mismatch checks, verify frozen provenance, then use at most two small-lane slots (prefer one) for quick checks. If any remaining step is long/BIG, document exact pins/recipe for parent rather than launch. Commit/push readiness evidence to private branch only.

Other ownership: parent owns broadtree/production Merfolk build and H/S5 BIG jobs; other agents own Orchard. PRIMARY viewer Node PID 110960 on 8081 must not be restarted. Reference originals are untouched.

Continuity: an active-turn 30-minute ownership/progress timer and separate two-hour timer are being armed. These cannot survive closure of the host conversation; owner remains active until completion. Exact-process completion waiters will be attached if any long process is launched. Context handoff trigger is ~250K tokens; finish 250–350K and never exceed 400K.

## 14:12 UTC — quick verification running

Verified source `c9aec00fb0c0af967049a904d9ab6256edc08f6b`, test `0d3eef11ffbac83c515f868f3af1ec8789eb1d2a`, clean src/test and immutable engine SHA match. Binary is at PRIMARY build-volume scratch path, not this worktree's `build/scratch`.

Command (featuretree cwd): `bash scripts/box_lane.sh --slots 1 --cap-gb 4 -- python3 /workspaces/MagicDeckTester/build/scratch/coin-runtime-readiness-20261214/run.py`. Driver PID 125961, exec session 84821; outputs in the same directory (`receipt.json`, `invariants.json`, `sanity.{json,stdout,stderr}`, `run.log`). Exact-process completion observer is functions cell 15 (waits on PID 125961), ownership/separate-two-hour timer cell 4. Standby access/coverage acknowledged by `/root/continuity_backup`.

The driver runs the verifier's full 8-game protocol invariant sample (bases 7001/8001, gi0..3, H8) with the module's BIN rebound to immutable attempt4, then one pooled 6-game d0/d3/d5 probe on physical seed1011/gi10 and72041/gi0, b20/H8, with both detectors. Before/after hashes are recorded; no reference input is read or modified. Initial direct shell invocation failed before launch because box_lane.sh is not executable in this tree; corrected with explicit `bash` above. That failure is not test evidence.

Full `verify_deck.py` mismatch defaults are 2 bases ×60games ×2 arms (d3/nonconv; d5/FD), potentially long at Coin cost. Parent notified: do not launch that BIG scope here; prepare pinned recipe. Existing ten strict replays, benchmark, source-matched303-configuration smoke, scenarios and browser checks are reused.
