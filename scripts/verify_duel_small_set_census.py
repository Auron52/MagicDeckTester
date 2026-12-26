#!/usr/bin/env python3
"""Check the five-deck duel census gate; this alone does not establish stage 3."""

import argparse
import collections
import json
import re
import subprocess
from pathlib import Path


DECKS = {"EE", "Stompy", "Merfolk", "Cyclone", "MBurn"}
JOB = re.compile(r"^(CEN|CNR)__([^_]+)__([^_]+)__(\d+)$")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("run_dir", type=Path)
    args = parser.parse_args()
    jobs = json.loads(args.manifest.read_text())["jobs"]
    errors, summary = check(jobs, args.run_dir)
    print(summary)
    for error in errors:
        print(f"FAIL: {error}")
    if errors:
        return 1
    print("PASS: census result gate; inference audit, agent-play, performance review and user levers remain")
    return 0


def check(jobs: list[dict], run_dir: Path, decks: set[str] | None = None,
          pairs: set[tuple[str, str]] | None = None, job_re: re.Pattern = JOB,
          base_arm: str = "CEN") -> tuple[list[str], str]:
    """The census gate as a function (scripts/duel_census.py reuses it for the standing duel census tier).

    decks: the deck short names a job may name (default the five small-set decks). pairs: the ORDERED pairings that
    must each have at least one base-arm job (default every ordered pair of distinct `decks`). job_re: the job-name
    pattern, groups (arm, A, B, deal). base_arm: the arm whose deals the seat / play-draw checks count (the "CNR"
    arm, when present, is checked against it as before). Returns (errors, one-line summary)."""
    decks = DECKS if decks is None else set(decks)
    if pairs is None:
        pairs = {(a, b) for a in decks for b in decks if a != b}
    errors: list[str] = []
    JOB = job_re
    DECKS_ = decks
    args = argparse.Namespace(run_dir=run_dir)
    expected = [job["name"] for job in jobs]
    jobs_by_name = {job["name"]: job for job in jobs}
    if any(job.get("games") != 1 for job in jobs):
        errors.append("this census gate requires one game per named job")
    if len(expected) != len(set(expected)):
        errors.append("duplicate job names in manifest")
    seats: collections.Counter[tuple[str, str]] = collections.Counter()
    cnr: collections.Counter[tuple[str, str]] = collections.Counter()
    for name in expected:
        match = JOB.fullmatch(name)
        if not match:
            errors.append(f"unexpected job name: {name}")
            continue
        arm, a, b, _ = match.groups()
        if a not in DECKS_ or b not in DECKS_ or a == b:
            errors.append(f"invalid small-set pairing: {name}")
        if arm == base_arm:
            seats[a, b] += 1
        else:
            cnr[a, b] += 1
            if "Cyclone" not in (a, b):
                errors.append(f"CNR arm without Cyclone: {name}")
    for a, b in sorted(pairs):
        if seats[a, b] == 0:
            errors.append(f"missing ordered pairing: {a} vs {b}")
    if seats and len(set(seats.values())) != 1:
        errors.append(f"unequal CEN deals per seat: {sorted(set(seats.values()))}")
    if cnr and len(set(cnr.values())) != 1:
        errors.append(f"unequal CNR deals per seat: {sorted(set(cnr.values()))}")
    for name in expected:
        match = JOB.fullmatch(name)
        if not match:
            continue
        arm, a, b, deal = match.groups()
        job = jobs_by_name[name]
        seed_pair = (job.get("seed"), job.get("duel", {}).get("seed"), job.get("game_index"))
        if a < b:
            reverse = f"{arm}__{b}__{a}__{deal}"
            opposite = jobs_by_name.get(reverse)
            if opposite is None:
                errors.append(f"missing seat swap: {name}")
            elif seed_pair != (opposite.get("duel", {}).get("seed"), opposite.get("seed"),
                               opposite.get("game_index")):
                errors.append(f"seat swap changes deal seeds or game index: {name} / {reverse}")
        if arm == "CNR":
            base_name = f"{base_arm}__{a}__{b}__{deal}"
            base = jobs_by_name.get(base_name)
            if base is None:
                errors.append(f"CNR has no base deal: {name}")
            elif seed_pair != (base.get("seed"), base.get("duel", {}).get("seed"),
                               base.get("game_index")):
                errors.append(f"CNR changes base deal seeds or game index: {name}")

    done = args.run_dir / "batch.DONE"
    status = done.read_text().strip() if done.exists() else "missing"
    if not re.search(r"\brc=0\b", status):
        errors.append(f"batch.DONE is not successful: {status}")
    if re.search(r"\bisolated=[1-9]\d*\b", status) or (args.run_dir / "isolated.txt").exists():
        errors.append("one or more duel jobs were isolated after an abort")

    results: dict[str, list[dict[str, str]]] = collections.defaultdict(list)
    stderr = args.run_dir / "batch.err"
    if stderr.exists():
        for line in stderr.open(errors="replace"):
            if not line.startswith("[duel] "):
                continue
            fields = dict(re.findall(r"(\w+)=(\S+)", line))
            if "job" in fields:
                results[fields["job"]].append(fields)
    missing = sorted(set(expected) - results.keys())
    extra = sorted(results.keys() - set(expected))
    duplicates = sorted(name for name, rows in results.items() if len(rows) != 1)
    if missing:
        errors.append(f"missing {len(missing)} results: {', '.join(missing[:8])}")
    if extra:
        errors.append(f"unexpected {len(extra)} results: {', '.join(extra[:8])}")
    if duplicates:
        errors.append(f"duplicate [duel] results: {', '.join(duplicates[:8])}")
    on_play: collections.Counter[tuple[str, str]] = collections.Counter()
    completed: collections.Counter[tuple[str, str]] = collections.Counter()
    missing_traces: list[str] = []
    for name, rows in results.items():
        if name not in expected or len(rows) != 1:
            continue
        row = rows[0]
        job = jobs_by_name[name]
        a_seed = job.get("seed")
        b_seed = job.get("duel", {}).get("seed")
        if not isinstance(a_seed, int) or not isinstance(b_seed, int):
            errors.append(f"shuffle seeds missing or invalid: {name}")
        else:
            expected_parity = "forced" if a_seed % 2 == b_seed % 2 else "ok"
            if row.get("parity") != expected_parity:
                errors.append(f"parity mismatch: {name}: expected {expected_parity}, got {row.get('parity')}")
        if row.get("winner") not in ("A", "B"):
            errors.append(f"winner missing or invalid: {name}: {row.get('winner')}")
        if row.get("a_play") not in ("0", "1"):
            errors.append(f"a_play missing or invalid: {name}")
        elif isinstance(a_seed, int) and row["a_play"] != str(int(a_seed % 2 == 0)):
            errors.append(f"a_play disagrees with A's shuffle seed: {name}")
        if row.get("a_play") in ("0", "1") and name.startswith(base_arm + "__"):
            match = JOB.fullmatch(name)
            if match:
                pair = (match[2], match[3])
                completed[pair] += 1
                if row["a_play"] == "1":
                    on_play[pair] += 1
        stem = f"{name}_gi{row.get('gi', '')}"
        traces = {side: args.run_dir / "trace" / f"{stem}_{side}.json"
                  for side in ("A", "B", "duel")}
        absent = [side for side, path in traces.items() if not path.is_file()]
        if absent:
            missing_traces.append(f"{name} ({', '.join(absent)})")
            continue
        try:
            replay = json.loads(traces["duel"].read_text())
        except (OSError, json.JSONDecodeError) as exc:
            errors.append(f"duel trace unreadable: {name}: {exc}")
            continue
        sides = replay.get("sides", {})
        ra, rb = sides.get("A", {}), sides.get("B", {})
        if (replay.get("job") != name or str(replay.get("gi")) != row.get("gi")
                or replay.get("result", {}).get("winner") != row.get("winner")
                or ra.get("seed") != a_seed or rb.get("seed") != b_seed
                or ra.get("onPlay") != (row.get("a_play") == "1")
                or rb.get("onPlay") != (row.get("a_play") == "0")):
            errors.append(f"duel trace disagrees with manifest or batch result: {name}")
    if missing_traces:
        errors.append(f"missing {len(missing_traces)} completed-job traces: {', '.join(missing_traces[:8])}")
    for pair, count in seats.items():
        if completed[pair] == count and abs(2 * on_play[pair] - count) > 1:
            errors.append(f"play/draw imbalance for {pair}: {on_play[pair]}/{count} A on play")

    paths = [str(args.run_dir / name) for name in ("batch.err", "logs", "trace")
             if (args.run_dir / name).exists()]
    if paths:
        search = subprocess.run(["rg", "-l", "unsupported:", *paths], capture_output=True, text=True)
        if search.returncode not in (0, 1):
            errors.append(f"unsupported scan failed: {search.stderr.strip()}")
        elif search.stdout:
            files = search.stdout.splitlines()
            errors.append(f"unsupported: appears in {len(files)} files: {', '.join(files[:5])}")
    slow = 0
    if stderr.exists():
        with stderr.open(errors="replace") as stream:
            slow = sum("SLOW-GAME" in line for line in stream)
    summary = (f"manifest={len(expected)} results={sum(map(len, results.values()))} "
               f"ordered_pairs={len(seats)} status={status} slow_games={slow}")
    return errors, summary


if __name__ == "__main__":
    raise SystemExit(main())
