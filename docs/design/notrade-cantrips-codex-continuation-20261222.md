# No-trade handoff and Cantrips continuation

Owner: Codex `/root`, goal thread `01a29b50-a2ee-7de3-a124-459cf5650049`.
Objective: pull latest; finish `notrade-bound-handoff-20261222-claude.md` first;
then analyze Cantrips through the prescribed convergence workflow.

Stage: no-trade bound DISPROVEN by focused tests; PGO training active, pooled
census/A-B next. Full current-source regression unit executable PASS.
Fetched shared head `da5dd90a0`; requested handoff read. The original
`primary/viewer-landed-20261214` branch remains at `14d7b5bfc`, preserving its
66 local commits. Pull's first replay hit add/add documentation conflict; used
`git rebase --quit`, restored only that conflicted doc from fetched HEAD, then
created `wip/notrade-cantrips-20261222` from fetched HEAD. No reference was
discarded or overwritten.

Existing untracked files belonging to prior/user work: `build.lock`, `run4.pid`,
and `decks/Cantrips/`. Preserve and inspect before using. No other agents own
files in this task yet.

Next: finish current builds, execute focused equality tests and the prepared
pooled census/A-B, validate default-off instrumentation, then analyze Cantrips.

Continuity: owner active-turn recurring 30-minute timer is exec cell134 (armed
notification observed and verified running at01:57UTC; replaces prior cell9).
The first same-type `/root/standby` reported no exposed tools. A fresh same-type
standby with `fork_turns=none`, `/root/continuity_backup`, VERIFIED working
repository/shell access, read this checkpoint and CLAUDE.md, acknowledged the
assignment and armed a 30-minute active-turn timer (its exec cell 3). Its concrete
standby goal is thread `01a29b5d-1098-7881-a47b-415593a98d62`. One active owner:
`/root`; backup monitors only until takeover. No verified host mechanism
guarantees waking a closed turn or surviving host/session failure. Owner keeps
this turn active to completion.

Machine: `nproc` 32; 23 GiB RAM, 21 GiB initially available. No active engine or
compiler found in process inventory. PGO/Release binaries are stale (Dec 16,
PGO source aaba0cc; current source 45e0942). Donate paused worktree is protected.

## Bound validation checkpoint

Implementation checkpoint `e840a4a1e`, frozen source `310f48bb749193b860eba2465b433daa92ef74a0`.
Added per-job HeuristicArm slots for the existing experimental bound and DIAG
(both still default OFF), included the modes explicitly in the refine memo key,
and reset diagnostic eligibility before all early returns. Added diagnostic
witnesses and two direct equality counterexample tests (life and energy).
Runtime disproof now CONFIRMED (see focused test evidence below).

Initial Release development build was intentionally stopped before measurements
to add pooled A/B instrumentation. Its waiter cell 22 completed with rc 2; that
build is NOT evidence. Current PGO build session 24146 / completion waiter cell 44
is live, running under `flock build/heavy.lock`:

```
env MTG_RSS_CAP_GB=17 MTG_BUILD_JOBS=4 PGO_THREADS=32 ./build.sh pgo
```

Output: `build/scratch/notrade-cantrips-20261222/pgo-build.log`.
Four compile jobs are a RAM cap (measured current compiler sum ~10 GiB; no swap),
training/simulations retain all 32 workers. Separate two-hour timer cell 23 and
30-minute timer cell 9 verified live. No engine runs beside this build.

Prepared `docs/design/notrade-bound-validation-20261222.py prepare`: 672 pooled
jobs / 12,032 games; 1,792 DIAG census games plus 5,120 held-out paired physical
games (each off/on), standard and 2HG. The source scan matches GoldFishRunner's
main AND sideboard parameter scan. Eligible suite decks: Hinata, Jumbo Cactuar,
Selesnya Lifegain, EDF, Accomplished Alchemist, Elves, Wellwisher Elves, Green Stompy.
Pins: `build/scratch/notrade-cantrips-20261222/inputs.json`; manifest in same dir.
Arms are interleaved in alternating chunks, with equal seed AND game_index,
same_seed_inflight=0, shipping play settings (depth omitted), max_turns=8.

Next: finish PGO; run one pooled census/A-B with `MTG_DUMP_WINS=1`,
`MTG_PAY_REFINE_STATS=1`, `MTG_RSS_CAP_GB=17`, threads32, under heavy.lock.
Capture `batch.stdout` / `batch.stderr` beside manifest, then `...py report` and
`scripts/ab_wall.py` for balanced wall. Build current Release + mtg-regression-test
serially, run equality tests with OFF / DIAG / ON to verify the proof hole. Run
required regression checks for instrumentation and inspect movers. Resolve the
handoff's safe-default question from evidence, then begin Cantrips. Cantrips
analysis has NOT started.

Completed repository checks: `test/check_gt_logs.py` 1831 consistent, 0 stale,
0 missing; reference-safety scanner checked 250 trees and all changed/untracked
references are protected remotely. No references touched.

### Proof review (before runtime results)

The original condition is not sufficient even if every measured `net` is exact.
At equality, avoiding a cost (life, energy, counters) can be strictly better
without any face gaining that resource. Added direct tests for Brushland / Aether
Hub enchanted by Wild Growth paying `{1}{G}`. Both sources have two-unit faces;
choosing their painless/free `{C}` face saves life/energy with the same taps.

| Face family | What code establishes | Remaining proof obligation |
| --- | --- | --- |
| Fixed plain taps and fixed land-Aura bonuses | One scratch activation measures actual pool deltas | Resource-cost avoidance at equality; all sources must have strictly positive marginal yield to infer no released source |
| Board-scaled creature, power, devotion and domain yield | Yield is read from scratch state | Show preceding candidate taps cannot increase the read; a measurement alone is not a context-independent ceiling |
| Fed conversions | Measured with a generous feed prefill; net subtracts feed | Prove prefill and ordered feed choices preserve the ceiling and every other resource coordinate |
| Creature/big-spell restricted taps | Measured through the real restricted route | Restricted-pool cover and haste tags must remain consistent with the scalar total |
| Sacrifice, untap and triggered board mutation | `regular` checks only size/identity and tap pattern | General monotonicity is unproven; no unconditional bound from one measured face |
| Legacy land untappers | Human offer excludes the literal untap from mana faces, while ApplyEnginePreTap retains the legacy payer projection | The table can OMIT a source the engine used, explaining one concrete ceiling-below-made family; this is a conservative omission for this table, not itself evidence that one admitted face undercredits |

Added a third test to pin that last family: Forest + Wild Growth makes two
units, projected Arbor Elf adds two more, but the manual-face payment table can
use only the Forest. All three tests have now passed with the bound OFF.

PGO process chain: shell1201423, flock1201424, driver1201425; training PID1204764.
At 01:33 UTC training was active at >20 CPU cores, ~1.3 GiB RSS, ~19 GiB free.
Initial memory
check: ~10 GiB compiler RSS total, 11 GiB available, no swap. Build output at
instrumented stage completed; source remains frozen. `...validation...py report`
also verifies every pinned runtime input and every expected per-game result.

01:36 UTC: current Release `mtg-regression-test` target compiling in the authorized
small-job lane (`bash scripts/box_lane.sh --slots 2 --cap-gb 5 -- ./build.sh release
-- --target mtg-regression-test`); exec session31139, completion waiter cell69,
log `build/scratch/notrade-cantrips-20261222/unit-build.log`. No tests executed yet.
The pooled validation must also set `MTG_ESC_SKIP_LOG=1`; report now checks each
per-game digest/work record as well as the win result and lists changed games.

## Focused runtime evidence

Current-source Release regression target built successfully (session31139, waiter69,
rc0). `unit-off.log`: bound0/diag0, `--test-case='pay refine:*'`: 4 cases,
137 assertions, all PASS (includes the legacy untapper projection and release-bound
rotation checks). `unit-diag.log`: bound0/diag1, `--test-case='pay refine: no-trade*'`:
2 cases /21 assertions PASS; `eligible=2 found_among_eligible=2`, with Brushland:C
and Aether Hub:C witnesses. `unit-on.log`: bound1/diag0, same filter: both tests
FAIL at RefinePayment returning false, the expected direct disproof.

The full 984-case regression unit executable also completed rc0 at default OFF:
`unit-full.log` (session64817, waiter109). Current Release simulator/analyzer build
is in the two-slot lane: session7961, waiter109, `release-build.log`.

PGO training's remaining jobs at ~16min were only coinflip_d3/d5/2hg and
gen_coinflip; leave the training running, do not cancel. Task's first three
commits pushed to origin/wip/notrade-cantrips-20261222 at c07db5d1a; Windows CI
50946796382 has watcher session28769 / waiter98, `ci-watch.log`.

Use `scripts/vol_stage.py` to stage the prepared batch after PGO finishes. Its
historical VOLUME constant points at nonexistent MagicDeckTester2 on this host;
invoke as an imported module with VOLUME overridden to this checkout's actual
`build/runs` (ext4 verified), without changing the shared helper. Stage without
`--launch`, run generated run.sh under heavy.lock and an active completion waiter,
then publish with the same module override. Pins now include heuristic_defaults.env.

Eight-game Release pooled flag probe completed rc0: Jumbo and Alchemist, one
physical seed each, OFF / DIAG / ON / repeated OFF, threads2 through box_lane.
OFF=DIAG=repeat per-game win turns/digests/units on both decks; ON also matched
these two games. Diagnostic footer eligible5924/found0 (pooled counts include
ON eligibility). This is a plumbing/purity check, NOT the held-out A/B.
Outputs `probe.manifest.json`, `probe.stdout`, `probe.stderr` beside other scratch.

At 01:53 UTC PGO training remained five running Coin Flip workers, ~3 GiB RSS,
~17 GiB available and no swap; other jobs all completed. Current multistage PGO
driver holds heavy.lock, so its light training tail cannot be released by
heavy_run's single-batch-only policy (avoids a subsequent build starting beside
another heavy job). No cancellation or lock bypass. Native builds/units/probe
are complete; current owner remains active and monitors the training to completion.

02:00UTC: coinflip_d3 finished normally (2games,1,040,554ms,1,748,110units), leaving
the d5/2hg/gen Coin Flip tail. This is slow finite work, not a deadlocked worker.
Standby's first30min check fired at01:58UTC; owner active verified and standby
rearmed its timer cell6. Current root timer134 and two-hour timer23 remain active.
Report additionally validates the staged binary SHA/source stamp, exact manifest,
copied inputs and `rc=0` before interpreting results. Prepare rerun before staging
to include the new manifest hash in inputs.json; no runtime inputs changed.
