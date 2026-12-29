# Active deck workflow: Codex continuation

Updated 2026-12-29 06:53 UTC. This is the short current-state index for
[the original handoff](claude-to-codex-handoff-20261228.md), whose historical evidence
and unresolved requirements remain authoritative. This workflow is **not complete**.

## Owner and goal

ROOT is the sole global owner. The replacement goal created 04:30:48 UTC is ACTIVE
in thread `01a2be46-8058-7091-9a4a-e610d6d5c9d0`: finish current-source PGO, final
profiles, verification/quality/cost/recovery/Codex-play/GT/viewer gates and land
Planeswalkers, Curses and Triple Triad, preserving inherited user work. Resume this
same objective on takeover. Coin/bucket/keep work and Donate K17 generation remain
ordered after all five required deck landings; do not start exhaustive generation early.

Same-Codex `continuity_backup` is the first standby, `curses_resume` the fallback.
Both acknowledge repository access and active ownership. Triple seed3 agent is on
engine HOLD after completing development play/replay; its formal gate remains open.
No duplicate global owner, engine launch or shared push. ROOT holds the push lease.

## Running work and exact next transition

Frozen worktree: `.claude/worktrees/decks-linear-20261229-codex`.
Production source tree: `4e60c49202a12901a51f7b82d4be8912ef720cee`.
PGO scratch: `build/scratch/codex-decks-linear-20261229-pgo-r4/`.
Canonical command: `./build.sh pgo`, launched by `python3 -u launch.py` through
`run.sh`; exact environment/activation/source/recipe/asset receipts are in that
scratch directory. Do not change frozen source, inputs, manifests or recipes.

PGO has 424 canonical jobs / 11,068 games, with manifest SHA256
`47fdf2cca7b0ca7f4b31698044eaefcedc47a461846c8783c7abeee66344f96f`.
The measured RAM exception uses two actual training workers, 3 GiB RSS cap,
2048 MiB soft budget, and one compiler/LTO worker while the inherited PW run lives.
Training exited naturally at06:49 after all11,068 outcomes. Independent read-only
verification confirms every424 manifest jobs/counts/gi/horizon/mean plus full current
stdout row grammar; receipt training.readonly-verified.json. Canonical profile-use/LTO
build is now running (7/32 steps at06:51:58), no abort/DONE or PGO adoption yet.

| Role | PID | `/proc` starttime |
| --- | ---: | ---: |
| PGO wrapper | 1532660 | 16840231 |
| PGO phase watcher | 1532668 | 16840348 |
| PGO completion waiter | 1532673 | 16840464 |
| PGO build controller | 1533207 | 16850457 |
| PGO resource guard | 1533208 | 16850457 |
| PGO training | 1533385 | 16851473 |
| ROOT timer | 1526885 | 16718807 |
| Global backup timer | 1477214 | 15462477 |
| Inherited PW controller | 738193 | 10128183 |
| Inherited PW engine | 738218 | 10128340 |

Read-only current check:
`python3 build/scratch/codex-decks-linear-20261229-pgo-r4/status_snapshot.py`.
Training PID1533385 is now closed as expected; other identities remain the current
phase's targets. ROOT's completion relay is functions cell735; timer relay695.
Backup's own relay603 ended on training closure and was replaced by verified618,
which accepts the expected build transition and still watches remaining processes.
ROOT progress observer PID1548021/start17184797/native71359 is owned by relay846.
Public relay909 replaced only file-reader887 after training ended, to report build
steps rather than missing CPU fields. It reads progress.jsonl every45 seconds, verified
emitting actual facts; it consumes no native session. Do not concurrently consume another
relay's native session. The observer starts, stops and adopts nothing.

**Next action:** continue observing training through canonical profile-use/LTO build.
Accept only strict `DONE` with integer `build:0, verification:0` plus inspected
training.complete, full manifest coverage, allocator, source, asset and binary
identity evidence. A running process or partial training is not PGO completion.
Never adopt r3: it is preserved as an explicitly superseded zero-game failed attempt.

Inherited USER PW Stage4 is in `.claude/worktrees/planeswalkers-20261224-claude`,
launched by `build/scratch/claude-planeswalkers/stage4_f7.sh`; outputs stage4.err,
stage4.json and stage4.done there. **Do not cancel, pause, restart or retune it.**
Its eventual old-source profile is bootstrap/historical evidence, not a current
profile. No stage4.done exists at this checkpoint. Its measured peak is14.716 GiB.

## Prepared dependent stages

`build/scratch/codex-decks-baselines-20261229/` contains reviewed, **unactivated**
canonical baseline runners and strict artifact checks. No activation, allocation,
engine or generated profile exists. After verified bootstrap PGO and inherited PW
natural completion, review fresh RAM, live timers/backup and explicit CPU IDs,
then run serial Curses → Triple Triad → PW. Resource proposals: Curses all fresh
CPUs; Triple actual24; PW actual20; cap18 GiB/soft10240 MiB/admit35/fresh20 GiB.
These are proposals, not proof that the complete current run fits or finishes.
Reviewed affinity reaches analyzer/provider/diagnostics and explicit discard workers.
Pin all eleven required recipe/proof files, including affinity.synthetic.json and
RESOURCE-PROPOSALS.json. Do not bypass fail-closed verification or auto-adopt.

To avoid an unnecessary wait if PGO finishes before inherited PW, Curses agent owns
ONLY new `curses-overlap-proposal/` beneath baseline scratch: a concrete unactivated
Curses-only2CPU/soft2048/cap3 alternative, with all canonical samples/depth/diagnostics
unchanged, next-big serialization and an independently supervised owned-process
guard (conservative6GiB available-RAM floor). ROOT must independently review before
changing any default recipe or launching. No overlap is authorized by that proposal
alone, no current-source1000-game completion/safety claim, no blind retry. Existing
32/cap18 default and old-PW-end prerequisite remain in force pending that review.
Correction from exact source comparison: Tier1Ledger.h and MemBudget.cpp match
old Curses1e2d98227 success; no Tier1 increase occurred since that8/cap4 success.

After validated final profiles are adopted, ordinary canonical PGO must be retrained
against the changed assets. `build/scratch/codex-decks-formal-quality-20261228/`
contains an **uninvoked** 10,050-game quality/cost pool (9,600 quality +450 cost),
one Hinata cost arm and complete-inventory checks. Cost must be <=0.65 Hinata,
every slower case recovered at b80/b320/d8b0, and per-deck aggregate net<=0.
Final profile-backed Codex sweeps, per-deck 24K5c2, miner/labels/GT/viewer gates,
registration/PGO lineage, landing/push and PRIMARY viewer verification remain owed.
FiveColour existing apparatus stays pinned unless a demonstrated defect requires work.

Formal-pool read-only review found and corrected a stdout parser hole in the
ROOT-owned verify_pool.py: indented duplicate/foreign rows, partial digests and
missing accounting tails now fail. Thirty engine-free cases PASS; immutable2338
component verifier is unchanged and prior pool verifier is archived. At activation,
pin updated verifier plus imported verifier and complete intended inventories.
Generated component reports require verified links/copies of the SAME whole-pool
out.txt into PW/Triple directories; their local manifests remain filtered. Curses
summaries instead receive the absolute shared-pool directory argument. Do not
launch separate component batches. Prepared settings match historical jobs.
Independent read-only recheck matched the frozen main.cpp grammar and all30
acceptance/rejection outcomes and reasons. Pool verifier SHA256:
`968637a1018aee25e1ff9c3a10ca1497767df5edf7b73fd0afc3e379a2c1fafe`.
ROOT06:03:33/global06:04:11 timer events inspected; ownership stays ACTIVE.
Training reached969 records by06:09:13 with two busy workers/no guard reasons.

prepare.py now includes the remaining Curses2,800 jobs but is still **uninvoked**.
It requires all final profiles/PGO, verifies immutable2338 hashes, rebinds only
deck/profile paths and creates a NEW scoped component/report receipt without old
cost/dependency claims. Its actual rebind loop preserves all2,800 names/settings
in engine-free AST validation; independent integration review found no blocker.
SHA256 `34220934c73dc7dccbb6cdc4594516300a29306a2bb911afce3807c6def88774`.
Later prepare all9,600 quality jobs plus12 canonical cost jobs, then assemble the
exact9,612-job/10,050-game full manifest and freeze its intended union. Oracle
shares existing Curses bucket rows; do not duplicate400 baseline games or import
the historical cost recipe. No formal pool, generator or diagnostic was launched.

## Completed evidence and limits

Combined frozen candidate Release build and explicit unit target PASS:
5,934 tests /4,109,020 assertions; 21 positive diagnostics and expected negative PASS;
all scenarios/source/recipe/binary checks PASS. Windows52427856236 at00c515c19 GREEN.
PW positive fork gap is closed by1618be10d. Current native crash seed10510013 PASS.
No need to repeat these unless new source or evidence warrants it.

Triple seed10510003 development play wins T5 and exact51-decision replay is
byte-identical. Archive/client physical-identity check is recorded in
`build/scratch/codex-triple-archive-review-20261229/physical-identity.json`.
This was Release/profile ABSENT and does not satisfy the formal final-profile sweep.
Historical HARD_MISS and earlier failures remain failures; do not relabel them.

PRIMARY optimized build/current fresh-session pin PASS at05:29:43, receipt
`build/scratch/codex-primary-shared-refresh-20261229/DONE` build0/identity_http0.
Source d072ca25ba9a017ff468842d17dd4bc83e3cdea0. Viewer749450/start10229910 remains
in PRIMARY; no live user game was changed. This ordinary build adds no new unit verdict.

## User files and continuation limits

Preserve modified test/ref_bench.json and untracked decks/Curses/, decks/Planeswalkers/,
build.lock and run4.pid. Exact raw user deck/benchmark originals were copied with
metadata under `build/scratch/codex-primary-shared-refresh-20261229/user-originals/`,
receipt user-originals.json. Originals remain unchanged. Curses/PW list contents match
candidates after CRLF normalization, but check for new edits before landing.
Reference files are commit-only; promptly protect any new viewer references on origin.

Native ownership timers check at most30 minutes, with independent two-hour timers
and completion waiters. ROOT06:33:33 owner AND separate two-hour events inspected
06:34:10, goal reverified ACTIVE; inherited PW passed900/1000 and noDONE.
Next ROOT07:03:33/separate08:33:33; backup07:04:11 (also separate two-hour);
PGO phase06:53:48 (also separate two-hour), whose actual fire must be inspected.
They and the acknowledged standby are verified **active-session mechanisms only**.

Closed-conversation continuation was tested and **is unavailable on this host**.
The supplemental hourly task actually ran05:52:29–05:53:26 in a separate ChatGPT
environment without this repository, then paused itself. Do not resume or rely on it.
Receipt: `build/scratch/codex-root-resume-20261229/HOST-SCHEDULE.json`.
Read-only local Codex doctor found an ephemeral app server, no running persistent
daemon and no systemd-run/at/crontab. CLI help is not proof of durable continuation;
no daemon or duplicate CLI agent was started. **Keep the current turn active and
advance dependent stages; never describe a background process as autonomous completion.**
