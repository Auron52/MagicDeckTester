#!/usr/bin/env python3
"""Measure phase-A label throughput with every available worker busy.

Run this on an otherwise idle machine, using a PGO binary built from the same
source tree on each machine. The raw result is cached under build/. A validated
reference/local ratio is kept under logs/ so later source commits can reuse the
machine calibration without demanding a new 32-core reference for every commit.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import subprocess
import sys
import tempfile
import time


ROOT = Path(__file__).resolve().parents[1]
VERSION = 3
GAMES = 128
SEED = 881000
DECK = Path("decks/Burn/Burn.txt")
PROFILE = Path("decks/Burn/Burn.profile.json")
ARTIFACTS = (
    Path("decks/Burn/Burn.keepmodel.exhaustive.profile.json.gz"),
    Path("decks/Burn/Burn.value.json"),
)
PGO_BIN = Path("build/PGO/mtg")
PGO_STAMP = Path("build/PGO/SRC_TREE")
DEFAULT_CACHE = Path("build/valueleaf_machine_bench.json")
DEFAULT_CALIBRATION = Path("logs/valueleaf_machine_calibration.json")
JOB_RE = re.compile(r"^vlbench_(\d{3}): played=(\d+)\b.*\bunits=(\d+)\b", re.MULTILINE)


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def source_tree() -> str:
    return subprocess.check_output(
        ["git", "rev-parse", "HEAD:src"], cwd=ROOT, text=True
    ).strip()


def workers_available() -> int:
    return len(os.sched_getaffinity(0)) if hasattr(os, "sched_getaffinity") else os.cpu_count() or 1


def report(local: dict, reference_path: Path | None, calibration_path: Path) -> int:
    if reference_path is None:
        print(json.dumps(local, indent=2, sort_keys=True))
        return 0
    reference = json.loads(reference_path.read_text())
    if reference.get("workers") != 32:
        print("reference benchmark must have used all 32 workers", file=sys.stderr)
        return 2
    match_fields = (
        "benchmark_version", "source_tree", "deck_sha256", "profile_sha256",
        "artifact_sha256", "games", "seed", "k", "units", "rows_sha256",
    )
    mismatches = [field for field in match_fields if local.get(field) != reference.get(field)]
    if mismatches:
        print("reference benchmark differs in: " + ", ".join(mismatches), file=sys.stderr)
        return 2
    factor = reference["units_per_worker_second"] / local["units_per_worker_second"]
    scale = 1.0 if factor < 1.25 else min(factor, 2.0)
    wall_sec = round(14_400 * scale)
    result = {
        **local,
        "reference_workers": reference["workers"],
        "reference_units_per_worker_second": reference["units_per_worker_second"],
        "speed_factor": round(factor, 4),
        "cap_scale": round(scale, 4),
        "rows_wall_sec": wall_sec,
        "rows_slow_bar_sec": wall_sec // 2,
    }
    calibration = {
        "benchmark_version": VERSION,
        "reference_sha256": digest(reference_path),
        "host": platform.node(),
        "workers": workers_available(),
        "result": result,
    }
    calibration_path.parent.mkdir(parents=True, exist_ok=True)
    calibration_path.write_text(json.dumps(calibration, indent=2, sort_keys=True) + "\n")
    print(json.dumps(result, indent=2, sort_keys=True))
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", type=Path, default=DEFAULT_CACHE)
    parser.add_argument("--calibration", type=Path, default=DEFAULT_CALIBRATION)
    parser.add_argument("--force", action="store_true", help="ignore a matching cache")
    parser.add_argument("--reference", type=Path, help="32-core result from the same benchmark")
    args = parser.parse_args()

    binary = (ROOT / PGO_BIN).resolve()
    cache = (ROOT / args.cache).resolve()
    calibration = (ROOT / args.calibration).resolve()
    reference = (ROOT / args.reference).resolve() if args.reference else None
    if reference is not None and not reference.is_file():
        parser.error(f"missing reference result: {reference}")
    # The factor is a measured property of this machine under the fixed workload.
    # Reuse only a ratio already verified against this exact 32-core reference;
    # source changes then do not make every future value-leaf run abort.
    if reference is not None and calibration.is_file() and not args.force:
        prior_calibration = json.loads(calibration.read_text())
        if (prior_calibration.get("benchmark_version") == VERSION
                and prior_calibration.get("reference_sha256") == digest(reference)
                and prior_calibration.get("host") == platform.node()
                and prior_calibration.get("workers") == workers_available()):
            print(json.dumps({**prior_calibration["result"],
                              "calibration_reused": True,
                              "current_source_tree": source_tree()}, indent=2, sort_keys=True))
            return 0
    if not binary.is_file():
        parser.error(f"missing engine binary: {binary}")
    committed_src = source_tree()
    if not (ROOT / PGO_STAMP).is_file() or (ROOT / PGO_STAMP).read_text().strip() != committed_src:
        parser.error("PGO binary does not match HEAD:src; rebuild it before benchmarking")
    if subprocess.check_output(["git", "status", "--porcelain", "--", "src"], cwd=ROOT).strip():
        parser.error("src/ has local changes; benchmark only a frozen source tree")
    for rel in (DECK, PROFILE, *ARTIFACTS):
        if not (ROOT / rel).is_file():
            parser.error(f"missing benchmark input: {rel}")

    workers = workers_available()
    identity = {
        "benchmark_version": VERSION,
        "source_tree": committed_src,
        "deck_sha256": digest(ROOT / DECK),
        "profile_sha256": digest(ROOT / PROFILE),
        "artifact_sha256": {str(rel): digest(ROOT / rel) for rel in ARTIFACTS},
        "workers": workers,
        "engine": str(binary),
        "engine_sha256": digest(binary),  # cache key only; binaries differ across machines
    }
    if cache.is_file() and not args.force:
        prior = json.loads(cache.read_text())
        if all(prior.get(k) == v for k, v in identity.items()):
            return report(prior, reference, calibration)

    jobs = [
        {
            "name": f"vlbench_{i:03d}",
            "deck": str(DECK),
            "profile": str(PROFILE),
            "games": 1,
            "seed": SEED + i,
            "game_index": 0,
        }
        for i in range(GAMES)
    ]
    with tempfile.TemporaryDirectory(prefix="valueleaf-bench-", dir=ROOT / "build") as tmp:
        temp = Path(tmp)
        manifest = temp / "manifest.json"
        rows = temp / "rows.txt"
        manifest.write_text(json.dumps({"jobs": jobs}, separators=(",", ":")))
        # An inherited experiment flag would change the work while leaving the input
        # file hashes unchanged. Run the shipped defaults on both machines.
        env = {key: value for key, value in os.environ.items() if not key.startswith("MTG_")}
        env.update({"MTG_DUMP_VALUE_ROWS": str(rows), "MTG_EVAL_ROWS_K": "3"})
        start = time.monotonic()
        result = subprocess.run(
            [str(binary), "--batch", str(manifest), "--threads", str(workers)],
            cwd=ROOT, env=env, text=True, stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, check=False,
        )
        elapsed = time.monotonic() - start
        (temp / "run.log").write_text(result.stdout)
        matches = JOB_RE.findall(result.stdout)
        played = sum(int(m[1]) for m in matches)
        units = sum(int(m[2]) for m in matches)
        job_ids = {int(m[0]) for m in matches}
        if (result.returncode != 0 or len(matches) != GAMES or len(job_ids) != GAMES
                or played != GAMES or units <= 0 or not rows.is_file()):
            failed_log = cache.with_suffix(".failed.log")
            failed_log.write_text(result.stdout)
            print(f"benchmark incomplete (rc={result.returncode}, jobs={len(matches)}, "
                  f"played={played}); log: {failed_log}", file=sys.stderr)
            return 1
        sorted_rows = sorted(line for line in rows.read_text().splitlines() if line and not line.startswith("#"))
        if not sorted_rows:
            print("benchmark wrote no value-label rows", file=sys.stderr)
            return 1
        row_digest = hashlib.sha256(("\n".join(sorted_rows) + "\n").encode()).hexdigest()

    output = {
        **identity,
        "host": platform.node(),
        "games": GAMES,
        "seed": SEED,
        "k": 3,
        "elapsed_seconds": round(elapsed, 3),
        "units": units,
        "rows": len(sorted_rows),
        "rows_sha256": row_digest,
        "units_per_worker_second": round(units / (elapsed * workers), 3),
    }
    cache.parent.mkdir(parents=True, exist_ok=True)
    cache.write_text(json.dumps(output, indent=2, sort_keys=True) + "\n")
    return report(output, reference, calibration)


if __name__ == "__main__":
    raise SystemExit(main())
