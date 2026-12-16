# Coin tie-break terminal-fragment recovery proposal

Preparation only. R2 is still healthy and must continue unchanged. No reuse,
new run, quality approval, or source change is authorized by this document.
If R2 stops its own resource guard, review and preserve that terminal attempt
before deciding whether to implement this recovery. Do not cancel R2 for it.

R2's recipe is still all 12,000 pairs / 24,000 physical games at production
d5/b20, horizon8, seeds1000000 through2100000, and both explicit per-job flags.
A future recovery must compute every missing physical game. It must not reduce
the sample, infer an answer from the other arm, or treat an unfinished game as
a loss. A recovered multi-fragment sample needs its own versioned reader and
verdict; it cannot impersonate a normally completed R2 run.

## Existing native mechanism

Frozen6b `src/runner/BatchRunner.cpp` already supports `skip_games` in a job.
The indices are global; skipped games are never enqueued and produce no result
line. The driver owns any answers supplied from elsewhere. ParseJob validates
the range and rejects duplicates. Game i retains shuffle seed `seed+i` and
opponent schedule `game_index+i`; the native comments explicitly require the
remaining games to be byte-identical despite omissions. No engine change is
needed to compute just the missing members of an unchanged job.

This proposal would carry only an actually completed result of the SAME arm,
same physical game, exact source/image/profile/input/settings. It would not use
the separate card-change reachability argument mentioned by the native comment.
The ordinary native `--resume` partial store is opt-in from the first launch;
R2 did not enable it. Do not fabricate native partial-store records.

Read-only evidence already exists: all2846 R1 completed records also completed
in R2 with identical win turns; the actual manifests are byte-identical SHA
`b08ab19f7bf9b8b512348477505fccea749c8eb66c3a79d706c26fc6db4287ad`.
BUILD `rb/coin-r1-r2-live-overlap-sanity-20261216.json` and its separate
`coin-r1-r2-live-overlap-provenance-20261216.json` bind the fixed R2 prefix,
all6 immutable R1 files and source/image identity. Standby independently checked
that evidence. This sanity check is not reuse approval or a paired quality gate.

## Required terminal review and implementation

1. Wait for exact driver completion, drain its main command, prove the captured
   PID/start identities and owned SID are empty, and archive the original raw
   output, manifest, receipt, helper and live-image proof with hashes. Classify
   the stop. A source/input/output-health problem is not a memory-only retry.
2. Rehash all R2 pins and the actual manifest. Parse complete raw `[win]` records
   strictly: exact known job, unique gi0..999, valid turn1..8 or-1, no trailing
   garbage. Ignore only an identified torn final line, preserving its bytes and
   recomputing that game. Retain all other findings for root review. No silent
   malformed-record forgiveness or duplicate collapse.
3. Derive a fresh native manifest from the original job objects, adding only
   sorted `skip_games` containing that job's completed indices. Omit a job only
   when all1000 games completed. Keep original name/seed/profile/flags/settings;
   no chunk offset or shuffled opponent schedule. Native output must contain
   exactly the missing (job,gi) set and no carried record. Use one guarded pool
   with a separately reviewed measured worker exception; no companion engine.
4. A new physical reader must verify each fragment independently, including
   terminal ownership, exact executable/input/settings, actual per-job play
   depth/budget/provider and every output-health finding. Its fresh-run footer
   and aggregate rows describe only games actually computed there. Reproduce
   those measured counts/averages; check any recorded per-game digests against
   that fragment's own footer. Never forge a24k R2 footer or invent unavailable
   per-game digests for the carried R2 win-turn records.
5. Union the two disjoint same-arm result sets and require exactly all24 jobs
   times1000 unique valid records. Recompute all12 blocks, changed-pair identities,
   halves and production net from this full set. Pin every consumed fragment
   and reader. Apply the unchanged canonical sign/sample bar, then selected-arm
   unlimited recovery for every regression. Version the selected-arm builder
   to consume the reviewed fragment evidence rather than its hardcoded R2 file.

Actual builder/guard/reader, corruption checks and independent review are UNRUN.
No existing frozen helper, strict R2 reader, R1/R2 receipt or source tree has
changed. Current authorization remains the healthy full R2 run; a future stop
requires an explicit recorded root recovery decision, never automatic retry.
