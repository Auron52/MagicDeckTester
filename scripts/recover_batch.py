#!/usr/bin/env python3
"""Resume a batch after an abort, isolating failing jobs without losing completed games.

Each engine process uses at most the machine's available CPU count and holds the
given big-run lock. A failed group is split until each failing job is named in
recovery_status.json. Restarting this script resumes from existing .wins files.
"""

import argparse
import fcntl
import json
import os
from pathlib import Path
import subprocess
import sys
import time


def atomic_json(path, value):
    tmp = path.with_suffix(path.suffix + ".tmp")
    tmp.write_text(json.dumps(value, indent=2) + "\n")
    tmp.replace(path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--cards-json", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True,
                        help="Batch output directory containing per-job .wins files")
    parser.add_argument("--workdir", type=Path, required=True)
    parser.add_argument("--lock", type=Path, required=True,
                        help="Exclusive lock shared with other big engine runs")
    parser.add_argument("--max-threads", type=int, default=len(os.sched_getaffinity(0)))
    parser.add_argument("--rss-cap-gb", type=int, default=34)
    args = parser.parse_args()
    if args.max_threads < 1 or args.rss_cap_gb < 1:
        parser.error("--max-threads and --rss-cap-gb must be positive")
    for key in ("manifest", "binary", "cards_json", "out", "workdir", "lock"):
        setattr(args, key, getattr(args, key).resolve())

    jobs = json.loads(args.manifest.read_text())["jobs"]
    by_name = {job["name"]: job for job in jobs}
    if len(by_name) != len(jobs):
        parser.error("manifest job names must be unique")
    for path in (args.binary, args.cards_json, args.workdir):
        if not path.exists():
            parser.error(f"missing path: {path}")
    args.out.mkdir(parents=True, exist_ok=True)
    attempts = args.out / "recovery_attempts"
    attempts.mkdir(exist_ok=True)
    status_path = args.out / "recovery_status.json"
    next_attempt = 1 + max((int(p.stem) for p in attempts.glob("[0-9][0-9][0-9][0-9].json")), default=0)

    def done(name):
        return (args.out / f"{name}.wins").exists()

    def status(stage, queue, quarantined):
        atomic_json(status_path, {
            "stage": stage,
            "utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
            "complete": sum(done(name) for name in by_name),
            "total": len(by_name),
            "queued_groups": len(queue),
            "quarantined": quarantined,
        })

    pending = [name for name in by_name if not done(name)]
    queue = [pending] if pending else []
    quarantined = []
    status("starting", queue, quarantined)
    with args.lock.open("a+") as lock:
        while queue:
            group = [name for name in queue.pop(0) if not done(name)]
            if not group:
                continue
            tag = f"{next_attempt:04d}"
            next_attempt += 1
            atomic_json(attempts / f"{tag}.json", {"jobs": [by_name[name] for name in group]})
            threads = min(args.max_threads, len(group))
            cmd = [str(args.binary), "--batch", str(attempts / f"{tag}.json"),
                   "--threads", str(threads), "--cards-json", str(args.cards_json),
                   "--game-log-dir", str(args.out), "--resume"]
            env = os.environ.copy()
            env["MTG_RSS_CAP_GB"] = str(args.rss_cap_gb)
            started = time.monotonic()
            with (attempts / f"{tag}.out").open("w") as stdout, \
                 (attempts / f"{tag}.err").open("w") as stderr:
                fcntl.flock(lock, fcntl.LOCK_EX)
                try:
                    process = subprocess.Popen(cmd, cwd=args.workdir, env=env,
                                               stdout=stdout, stderr=stderr)
                    while True:
                        status(f"running {tag} size={len(group)} threads={threads}", queue, quarantined)
                        try:
                            rc = process.wait(timeout=15)
                            break
                        except subprocess.TimeoutExpired:
                            pass
                finally:
                    fcntl.flock(lock, fcntl.LOCK_UN)
            left = [name for name in group if not done(name)]
            print(f"{tag} size={len(group)} rc={rc} finished={len(group)-len(left)} "
                  f"left={len(left)} sec={time.monotonic()-started:.0f}", flush=True)
            if not left:
                continue
            if len(left) == 1:
                quarantined.append({"job": left[0], "attempt": tag, "rc": rc})
                status(f"quarantined {left[0]}", queue, quarantined)
                continue
            mid = len(left) // 2
            queue.extend((left[:mid], left[mid:]))
            status(f"split {tag} size={len(left)}", queue, quarantined)
    status("complete" if not quarantined else "quarantined", [], quarantined)
    return 0 if not quarantined else 3


if __name__ == "__main__":
    sys.exit(main())
