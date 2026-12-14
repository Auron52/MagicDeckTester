# Why this frozen census requires eight distinct processes

The requested evidence compares BOTH decks separately across old/base/nr/ns,
using exact attributable branch counts and fold receipts. OLD requires its own
binary/tree. The candidate manifest flags DO support pooling base/nr/ns jobs for
play outcomes; per-job flags cannot attribute the existing process-global counters.

On frozen407fe source, src/ai/TurnSolver.cpp:260-269 defines one process-wide
set of atomic bfcensus counters and shared card maps, with no job/arm/deck key.
The single final printer at2329 emits one combined bf_census footer. Likewise
orchsamestate counters at104656 and orchroute counters at104748 are process-global
and printed once at exit. Per-job flags select a play lever but never partition
these counters or emit per-job branch/fold footers. Three workers interleave jobs,
so subtracting intermediate snapshots cannot attribute them either. Per-job
units/digests are available but do not reconstruct branch/fold counts.

Pooling any candidate deck/arm partitions would irreversibly mix the exact
counters needed by the zero-extra-branches comparison; pooling decks also mixes
old counters. Eight processes are therefore the minimum attribution partitions
for the existing frozen binaries:2decks x4arms. Each pools all its17or13physical
games over3workers, with no per-game process loop and no prefills. This is a real
measurement dependency on process-global instrumentation, not avoidable arm
scheduling. Root explicitly permitted this serial attribution exception12:29
in handoff14; current root review reconfirms the apparatus before eligibility.
Changing the engine to key every counter by job would invalidate the frozen
source/binary identity and all ongoing quality evidence.

Allocator provenance is checked through verify_frozen -> imported guard.verify:
run_guarded.py hashes /usr/lib/x86_64-linux-gnu/libjemalloc.so.2 against
coverage-audit allocator_sha256=567efa52ecf445d5966025e1dcfd6b927a986472d272be3742f74a4a373baf12.
This runs before each child and again after normal completion, alongside runtime
hash/stat/sibling-presence pins for BOTH trees. Actual /proc/<child>/environ is
parsed, and the entire MTG_ plus LD_PRELOAD/MALLOC_CONF subset must equal the
intended provenance environment exactly (including no MALLOC_CONF). The verified
subset is persisted per child; actual allocator maps and full32CPUchildaffinity
are independently required. No census/d8 process is eligible or launched yet.
