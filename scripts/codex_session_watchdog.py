#!/usr/bin/env python3
"""Start or resume an isolated Codex worker when an IDE turn becomes inactive.

This is a local, session-scoped fallback when the host does not expose a
session automation tool. IDE-owned sessions retain an active writer lock after
their turns end, so the CLI cannot resume them directly. This watcher reads
only the owner's rollout event types and works in a separate checkout.
"""

from __future__ import annotations

import argparse
import datetime as dt
import fcntl
import json
import os
from pathlib import Path
import re
import signal
import subprocess
import sys
import time


def event_time(value: str) -> float:
    return dt.datetime.fromisoformat(value.replace("Z", "+00:00")).timestamp()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--session-id", required=True)
    parser.add_argument("--worktree", type=Path, required=True)
    parser.add_argument("--prompt-file", type=Path, required=True)
    parser.add_argument("--state-dir", type=Path, required=True)
    parser.add_argument("--idle-seconds", type=int, default=300)
    parser.add_argument("--poll-seconds", type=int, default=15)
    parser.add_argument("--max-hours", type=float, default=12)
    parser.add_argument("--once", action="store_true")
    args = parser.parse_args()

    if not re.fullmatch(r"[0-9a-f-]{36}", args.session_id):
        parser.error("--session-id must be a UUID")
    if not args.worktree.is_dir() or not args.prompt_file.is_file():
        parser.error("worktree and prompt file must exist")
    if args.idle_seconds < 0 or args.poll_seconds < 1 or args.max_hours <= 0:
        parser.error("invalid timer interval")

    codex_home = Path(os.environ.get("CODEX_HOME", Path.home() / ".codex"))
    matches = list((codex_home / "sessions").rglob(f"*{args.session_id}*.jsonl"))
    if len(matches) != 1:
        parser.error(f"expected one rollout for session, found {len(matches)}")
    rollout = matches[0]
    args.state_dir.mkdir(parents=True, exist_ok=True)
    lock = (args.state_dir / "watchdog.lock").open("w")
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        print("watchdog already running", flush=True)
        return 1
    (args.state_dir / "watchdog.pid").write_text(f"{os.getpid()}\n")

    offset = 0
    started = 0.0
    completed = 0.0
    last_attempt = 0.0
    deadline = time.monotonic() + args.max_hours * 3600
    prompt = args.prompt_file.read_text()

    worker_id_file = args.state_dir / "worker-session-id"
    worker_id = worker_id_file.read_text().strip() if worker_id_file.exists() else ""
    print(f"watching IDE owner {args.session_id} for up to {args.max_hours:g} hours", flush=True)

    def read_owner_activity() -> None:
        nonlocal offset, started, completed
        with rollout.open() as source:
            source.seek(offset)
            while line := source.readline():
                offset = source.tell()
                try:
                    item = json.loads(line)
                    kind = item.get("payload", {}).get("type")
                    when = event_time(item["timestamp"])
                except (ValueError, KeyError, TypeError):
                    continue
                if kind == "task_started":
                    started = max(started, when)
                elif kind == "task_complete":
                    completed = max(completed, when)

    try:
        while time.monotonic() < deadline:
            if (args.state_dir / "STOP").exists() or (args.state_dir / "DONE").exists():
                print("stop marker found", flush=True)
                break
            read_owner_activity()

            now = time.time()
            inactive = completed >= started and completed > 0
            idle_long_enough = now - completed >= args.idle_seconds
            retry_elapsed = time.monotonic() - last_attempt >= max(60, args.idle_seconds)
            if inactive and idle_long_enough and retry_elapsed:
                # Re-read just before starting to close the normal poll race.
                if rollout.stat().st_size != offset:
                    continue
                last_attempt = time.monotonic()
                stamp = dt.datetime.now(dt.timezone.utc).strftime("%Y%m%dT%H%M%SZ")
                run_log = args.state_dir / f"resume-{stamp}.log"
                label = "resuming worker" if worker_id else "starting worker"
                print(f"inactive since {completed:.0f}; {label} into {run_log}", flush=True)
                command = (["codex", "exec", "resume", worker_id, prompt] if worker_id else
                           ["codex", "exec", "-C", str(args.worktree), prompt])
                owner_completion_at_launch = completed
                with run_log.open("w") as output:
                    worker = subprocess.Popen(
                        command,
                        cwd=args.worktree,
                        stdin=subprocess.DEVNULL,
                        stdout=output,
                        stderr=subprocess.STDOUT,
                        start_new_session=True,
                    )
                    interrupted = False
                    while worker.poll() is None:
                        time.sleep(args.poll_seconds)
                        read_owner_activity()
                        if started > owner_completion_at_launch or (args.state_dir / "STOP").exists():
                            print("IDE owner active or stop requested; interrupting worker", flush=True)
                            worker.send_signal(signal.SIGINT)
                            interrupted = True
                            try:
                                worker.wait(timeout=15)
                            except subprocess.TimeoutExpired:
                                os.killpg(worker.pid, signal.SIGTERM)
                                try:
                                    worker.wait(timeout=15)
                                except subprocess.TimeoutExpired:
                                    os.killpg(worker.pid, signal.SIGKILL)
                                    worker.wait()
                            break
                    result = worker.wait()
                if not worker_id:
                    match = re.search(r"session id: ([0-9a-f-]{36})", run_log.read_text())
                    if match:
                        worker_id = match.group(1)
                        worker_id_file.write_text(f"{worker_id}\n")
                        print(f"worker session {worker_id}", flush=True)
                print(f"worker exit={result}{' (interrupted)' if interrupted else ''}", flush=True)
                if args.once:
                    return result
            time.sleep(args.poll_seconds)
    finally:
        (args.state_dir / "watchdog.pid").unlink(missing_ok=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
