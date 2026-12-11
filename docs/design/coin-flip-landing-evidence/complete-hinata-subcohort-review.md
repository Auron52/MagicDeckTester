# Complete Hinata subcohort review

PASS: an independently complete Hinata joint0 receipt can close this baseline cohort while the old f66 parent continues its unrelated CreatureGiving diagnostic tail. Waiting for whole-main `study.exit=0` is a script dependency, not a data-completeness requirement for these already closed jobs. Do not edit the executing scripts or cancel the parent. This review is a completed audit; the separate frozen export described below is a root-owned next action, not an export this reviewer created.

At 2026-12-11 19:16:52 UTC, all **52 quality jobs / 25,732 physical outcomes** passed, including all **26 joint0 jobs / 12,866 outcomes** eligible for the source-conditioned current baseline. The 26 historical joint1 jobs are complete historical proposal evidence, with no carry to the changed current joint1 policy. Per-job counts, hashes, average, digest and units are in `review.json`. Two parent CG diagnostics were still pending at this snapshot; their outcomes were not classified. Neither whole-study completion nor final adoption is claimed.

Each `.wins` has exactly the required unique game-index set and three valid fields. Each `.partial` ends on a complete line and contains the matching header, seed, outcome and digest for every game, with no abandonment (`limit=0`, `rel=-`). All partial record checksums passed. We recomputed horizon-scored averages, repository FNV case digests and sums of per-game work units against exactly one completed summary per job. All streams were re-read stable. The launch explicitly reports REUSED 0 games, so these are fresh physical f66 results. The runner closes the per-job partial writer before reducing and publishing that job summary; later unrelated jobs do not mutate a completed job's streams.

The actual live engine PID2553863/startticks45474676 resolves to the frozen PGO binary SHA256 `b74cb6816c24714c9d3c794c6ce2c048c2e9305a71ba01c50d473a707cc36978`. Its binary provenance, f66 source stamp, frozen Hinata inputs, before-study verification, and current endpoint were reverified. The actual six MTG environment values match the captured f66 runtime environment, including joint0 and both NC/FD detectors. The attached source proofs cover **f66 -> 24a50160 -> c9341c59** for Hinata joint0 outcome/digest/work-unit carry; HEAD aac86a416 only changes test fixtures. Preserve original execution source, binary and timing metadata. This closes the f66 quality environment question; it **does not close the separate old767/de914 ambient-environment gap**.

The captured complete-line stdout prefix includes every selected completed summary; the stderr prefix has zero `[nonconv]` and zero `[fd-diverge]`. Zero over that enclosing prefix proves zero for its completed Hinata subset. Old globalExtra signature verification is known to false-mismatch and is **not claimed clean**. The final current candidate still requires **all816 physical outcomes**, its own terminal global-zero signature verification and new NC/FD checks. No historical pending diagnostic, omission, timing result or guard waiver is supplied by this receipt.

## Exact independent receipt/export recipe

1. Select the exact26 joint0 objects from `grouped-manifest.json`, cross-checking the26 indexed Hinata arm0 names. Freeze full objects (including flags, seeds, game_index, horizons and absence of abandon limits), not just names. Also archive all52 streams if retaining historical comparisons.
2. Copy each selected `wins/<name>.wins` and `.partial` byte for byte to a separately named receipt directory. Re-read the original completed files and require equality to the copies. Hash the **copies**. Require exact unique IDs `[game_index, game_index+games)`, seed `seed+gi-game_index`, no missing/duplicate/extra rows and no abandonment.
3. Freeze the complete-line prefixes of the two live mutable logs **`run.log` -> `stdout.prefix` and `run.err` -> `stderr.prefix`**. Do not use a whole-file hash of live `run.log` as an immutable artifact. Record original path, prefix byte length, SHA256 and capture time; re-read those original prefix bytes to require equality, allowing later append only. Require exactly one matching completed summary per selected job inside the frozen stdout prefix; scan frozen stderr for NC/FD. The review snapshot lengths/hashes are in JSON, but actual export must freeze its own byte copies and audit those copies.
4. Freeze `grouped-manifest.json`, `manifest.json`, `index.json`, `scope.json`, `provenance.json`, `binary-provenance.json`, `provenance-before-study.log`, `body.sh`, `verify.py`; attach the f66 actual runtime capture and the three source-chain receipts named in JSON. Verify actual `/proc/<pid>/exe` bytes, `/proc/<pid>/stat` startticks and MTG environment at this endpoint. Reverify the same frozen Hinata inputs/source/binary checks made before study. Name it **subcohort endpoint**, not whole-study exit.
5. Recompute every check against the frozen copies. Average uses win turn if positive, otherwise `max_turns+1`, within the printed four-decimal tolerance `0.00005000001`. Repository FNV starts at **1469598103934665603**, multiplies by1099511628211 modulo2^64, and folds each game digest as8 little-endian bytes in game-index order. A partial record's misleadingly named Crc32Of is `(FNV64(body) ^ (FNV64(body)>>32)) & 0xffffffff`, not zlib CRC32; compare the text checksum and full fields. Sum per-game units and match the completed summary. Preserve actual old source/binary metadata and attach source-conditioned carry separately.
6. Write a separately named independent receipt listing exact selected names, checks and hashes. Never fabricate `study.exit`, never relabel live `resources.log` or `exit` as terminal, never claim global signature clean. Existing whole-main/paired audit scripts may keep waiting; independently verified current candidate execution need not wait for obsolete-for-final-CG diagnostics.

The following **unrun export helper recipe** illustrates correct log freezing (root chooses a new destination). It performs no engine execution and is not a complete verifier; steps1-6 remain mandatory:

```python
from pathlib import Path
import hashlib, json

def freeze_prefix(source, destination):
    source, destination = Path(source), Path(destination)
    assert not destination.exists()
    with source.open("rb") as f:
        data = f.read()
    data = data[:data.rfind(b"\n") + 1]
    assert data
    destination.write_bytes(data)
    with source.open("rb") as f:
        assert f.read(len(data)) == data  # append after prefix is allowed
    frozen = destination.read_bytes()
    assert frozen == data
    return {"original": str(source), "frozen": str(destination),
            "bytes": len(frozen), "sha256": hashlib.sha256(frozen).hexdigest()}

# root creates a separate receipt directory, then calls:
# freeze_prefix(old / "run.log", receipt / "stdout.prefix")
# freeze_prefix(old / "run.err", receipt / "stderr.prefix")
# Final audit consumes only frozen bytes and copied completed job streams.
```

## Long-tail admission and lock ownership

CLAUDE.md:85-94 normally serializes one big run, then expressly says to start the next big process during a long tail after checking memory. That exception applies here if root verifies only the unrelated old diagnostic tail remains and admits exactly one next big final stage. Keep the old `/workspaces/MagicDeckTester/build/heavy.lock` held; do not unlock, remove, replace it or alter its executing launcher. Root can use a distinct final-stage lock for the exception, shared by **all** rival final-stage launchers, and record both locks, PIDs, sources and memory admission. This is a documented exception to the normal lock, not a claim that an unrelated new lock alone enforces global exclusion. Preserve one active owner; no duplicate big launch.

Use the proposed **12 workers / 9GiB candidate RSS guard** while the old tail and one4GiB unit lane overlap. At the snapshot: physical23.465GiB, oldRSS2.029GiB, oldhistoricalHWM6.599GiB. Historical6.599+9+4+3=**22.599GiB**, leaving about0.866GiB. The rejected10GiB candidate plan totals23.599GiB and exceeds physical RAM. The16-worker broader-family projection9.6GiB also cannot justify a9GiB cap. The smaller worker count is the documented memory exception to nproc-default concurrency, not a performance comparison.

This admission remains conditional on a fresh `free`/RSS check and monitoring: observed HWM is not a hard future bound, the old process still has a16GiB guard, and a guard does not guarantee staying below its threshold. Serialize further work when headroom narrows. Two4GiB PGO worktree-build lanes plus one4GiB unit lane plus6.599GiB historical oldmain and3GiB host total21.599GiB; admit each through the small-job lane and keep at most two concurrent worktree builds. Never overlap two16GiB pools. Paired audit can wait for the old main and units. No timing carry is justified under contention.

Only these two review artifacts were written. No source, engine, build or executing-script change and no engine/build execution occurred. Root remains owner and designated same-type backup.
