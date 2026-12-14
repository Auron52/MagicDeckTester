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

## 14:23 UTC — runtime coverage defect fixed; corrected attempt active

Found a real seed-allocation defect: `play_invariants.py::run_sweep` iterated global gi but passed the unchanged shuffle seed; `--game-index` does not advance the shuffle. The viewer auditor already documents the identical trap and uses base+gi. Fixed the invariant sweep to drive base+gi while retaining gi; private commit `a615ee999`. A protocol-boundary self-check reproduces old duplicate coverage, proves eight distinct corrected seeds, and verifies deterministic prefix rechecks (`seed-coverage-selftest.log`). No engine/test tree changed; frozen c9/0d3 and engine a939 remain exact.

Stopped ONLY this owner's superseded probe: exact driver125961 and then-current child132396, exit143. Original receipt/log retained as `SUPERSEDED_NOT_EVIDENCE`; no completed eight-game verdict existed. This was an agent-initiated probe with a concrete methodology defect, not cancellation of a user's protected run.

Corrected observational driver `.../coin-runtime-readiness-20261214/attempt2/run.py` is active PID134148/session62169, one4GiB lane slot. Exact completion waiter functions55 verified READY; it records completed per-game outcomes and observed decision types without altering the harness's choices. Original completion15 delivered and is retired. Timer4 and shared standby remain live. Reference-safety scanner PID127430/session21034 has exact completion waiter36.

Recovered source-matched existing smoke evidence rather than repeating it: snapshot SHA a939; common gi0..9 at base1001 has H8 penalized means d0/d3/d5=5.5/4.0/4.0, wins8/10,10/10,10/10, every d3=d5 and no deeper slowdown. Detailed pinned rows/hashes in sibling runtime JSON.

Full mismatch defaults remain UN-RUN; reviewable 360-game pooled recipe prepared only (240 default searched games +120 cheap paired d0) at `docs/design/coin-runtime-full-recipe-20261214-codex.py`. Parent can instead enable both detectors on the mandatory Coin overnight ENTRY tier and inspect suite-seed results, avoiding redundant work. No located Coin5c2 production tie-break receipt; record and let parent schedule BIG/PGo, never launch here. New viewer refs cover four expected types but not legend_keep, disclosed; no invented all-types pass.

## 14:28 UTC — narrow audit complete; parent dependencies explicit

No verification process remains active. Corrected attempt2 was stopped as this owner's probe (exact driver134148/child136015; session62169 exit143) after seed7002/gi1 passed300 decisions and individual stateless replay became expensive. Per parent's no-long narrow scope, this is a LONGdependency, not a completed eight-game gate or reported engine defect. Its exact unfinished command/choices and completed7001gi0 WIN7/25decisions/zerohard/zeroadvisories are preserved in attempt2/receipt.json and invariants.partial.json; before/after provenance PASS. Completion55 delivered terminal notification and is being drained. No actual400-decision cap failure was observed.

Separate bounded six-game pooled detector probe completed0: driver136113/engine136137/session86523, build-volume `coin-runtime-readiness-20261214/probe/`. All6physicalIDs present, zero nonconv/FD, before/after source/input/engine hashes exact. Seed1011gi10 wins3 atd0/d3/d5;72041gi0 wins4 throughout.3.25s wall. Source-matched10-game smoke sanity and completed10strictrefs/benchmark remain reused.

Reference-safety scanner127430/session21034 completed0:209trees, all untracked/modified references protected on origin/autosave; log retained. Its waiter36 and initial waiter15 drained. No viewer/PRIMARY/reference-original edit.

Remaining parent-owned work is exact in `coin-runtime-readiness-20261214-codex.{md,json}`: finish corrected eight-distinct-shuffle protocol gate, preferably combine full suite-seed mismatch diagnostics with missing Coin overnight ENTRY, locate/complete production5c2 tie-break receipt, then freeze matching PGO and run settings/scout alone before mulligan. No BIG/build/GTaccept/generation/settings timing launched here. Reviewable standalone360-game mismatch recipe is preparation-only by default; its syntax/provenance/apparatus/manifest preparation passed, actual execution unrun. Parent may reuse required overnight diagnostics instead of running both.

Private commits so far:032de0031(handoff),a615ee999(seedcoveragefix). Final evidence commit/push follows. Owner goal will complete only after private push and final report; broad generation authorization remains with active parent, not completed by this audit.

Final handoff state: this narrow audit is complete, with longer required runs explicitly handed back to the active parent. No child verification process remains. Source-fresh bounded probe and paired sanity are clean; corrected full protocol sample, full mismatch, overnight GT and production tie-break are not signed off. Ownership/two-hour timer4 will be stopped after private push; the shared standby has no pending takeover for this narrow audit. The parent's broader objective remains active.
