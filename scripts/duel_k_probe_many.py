#!/usr/bin/env python3
"""Serial, resumable K4/8/16/32 probe of the states in duel_k_probe_plan.py.

Run under BOX.lock with a matching PGO build, after the one-deck pilot. Each arm is one engine process and
stops as soon as it prints the first target-turn main-phase choice. An intentional
SIGTERM means its duel outcome is not measured. The K32 choice is a convergence
reference, not a claim of optimal play.
"""

import argparse
import copy
import hashlib
import json
import os
import re
import subprocess
import time
from pathlib import Path


PROBE = re.compile(r"^\[nc-k-probe\] seed=(\d+) T(\d+) K=(\d+) sample_key=(\d+) choice=\{(.*)\}$")
KS = (4, 8, 16, 32)


def digest(path: Path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def marker_line(marker: Path, row, k, job_name, binary_hash, cards_hash):
    lines = marker.read_text().splitlines()
    if not lines or f'id={row["id"]}' not in lines or f'source={row["source"]}' not in lines \
            or f'job={job_name}' not in lines or f'binary_sha256={binary_hash}' not in lines \
            or f'cards_sha256={cards_hash}' not in lines:
        raise ValueError(f"stale probe marker: {marker}")
    match = PROBE.fullmatch(lines[0])
    if match is None or tuple(int(match[i]) for i in (1, 2, 3)) != (row["seed"], row["turn"], k):
        raise ValueError(f"invalid probe marker: {marker}")
    return match


def run_arm(row, k, binary: Path, cards: Path, output: Path, workdir: Path,
            binary_hash, cards_hash, dry_run: bool):
    job = copy.deepcopy(row["base_job"])
    job_name = f'Q{k}__{row["id"]}'
    job["name"] = job_name
    job["duel"]["a_nc_k"] = k
    job["duel"]["b_nc_k"] = 4
    job["duel"]["fov_window_k"] = 4
    dest = output / row["id"] / f"K{k}"
    marker = dest / "PROBED"
    if marker.exists():
        return marker_line(marker, row, k, job_name, binary_hash, cards_hash)
    if dry_run:
        print(f'would probe {row["id"]} K{k}: {job_name}', flush=True)
        return None
    dest.mkdir(parents=True, exist_ok=True)
    manifest = dest / "manifest.json"
    body = {"jobs": [job]}
    if manifest.exists() and json.loads(manifest.read_text()) != body:
        raise ValueError(f"different manifest already exists: {manifest}")
    manifest.write_text(json.dumps(body, indent=2) + "\n")
    env = dict(os.environ, MTG_DUEL_K_PROBE_TURN=str(row["turn"]))
    command = [str(binary), "--batch", str(manifest), "--threads", "1", "--cards-json", str(cards),
               "--game-log-dir", str(dest / "game")]
    matched = None
    started = time.monotonic()
    with (dest / "stdout.log").open("w") as out, (dest / "stderr.log").open("w") as err:
        proc = subprocess.Popen(command, cwd=workdir, env=env, stdout=out,
                                stderr=subprocess.PIPE, text=True, bufsize=1)
        try:
            for line in proc.stderr:
                err.write(line)
                err.flush()
                match = PROBE.fullmatch(line.rstrip("\n"))
                if match is not None and tuple(int(match[i]) for i in (1, 2, 3)) \
                        == (row["seed"], row["turn"], k):
                    matched = match
                    proc.terminate()
                    break
            rc = proc.wait()
        finally:
            if proc.poll() is None:
                proc.terminate()
                proc.wait()
            proc.stderr.close()
    if matched is None:
        (dest / "MISSING").write_text(f"rc={rc}: no target-turn choice\n")
        raise RuntimeError(f'{row["id"]} K{k}: no target-turn choice, rc={rc}')
    wall_s = time.monotonic() - started
    marker.write_text(matched[0] + f'\nid={row["id"]}\nsource={row["source"]}\n'
                      f'job={job_name}\nbinary_sha256={binary_hash}\ncards_sha256={cards_hash}\n'
                      f'intentional_stop_rc={rc}\nwall_s={wall_s:.1f}\n')
    print(f'{row["id"]} K{k} wall={wall_s:.1f}s: {matched[0]}', flush=True)
    return matched


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--plan", type=Path, required=True)
    ap.add_argument("--binary", type=Path, required=True)
    ap.add_argument("--cards", type=Path, required=True)
    ap.add_argument("--output", type=Path, required=True)
    ap.add_argument("--workdir", type=Path, required=True, help="checkout root for deck paths in the manifest")
    ap.add_argument("--dry-run", action="store_true")
    args = ap.parse_args()
    args.binary = args.binary.resolve()
    args.cards = args.cards.resolve()
    args.output = args.output.resolve()
    args.workdir = args.workdir.resolve()
    plan = json.loads(args.plan.read_text())
    if not plan["complete_k4"] and not args.dry_run:
        raise ValueError("refusing to run a completion-order-biased partial K4 sample")
    if not args.dry_run and not args.binary.is_file():
        raise ValueError(f"probe binary missing: {args.binary}")
    if not args.dry_run and not args.cards.is_file():
        raise ValueError(f"cards JSON missing: {args.cards}")
    if not args.dry_run:
        stamp = args.binary.parent / "SRC_TREE"
        source = subprocess.check_output(["git", "-C", str(args.workdir), "rev-parse", "HEAD:src"],
                                         text=True).strip()
        if args.binary.parent.name != "PGO" or not stamp.is_file() or stamp.read_text().strip() != source:
            raise ValueError("long K probe requires a PGO binary stamped for the current source tree")
    binary_hash = digest(args.binary) if not args.dry_run else ""
    cards_hash = digest(args.cards) if not args.dry_run else ""
    rows = plan["rows"]
    ids = [row["id"] for row in rows]
    if len(ids) != len(set(ids)):
        raise ValueError("duplicate plan IDs")
    for row in rows:
        keys = []
        for k in KS:
            match = run_arm(row, k, args.binary, args.cards, args.output, args.workdir,
                            binary_hash, cards_hash, args.dry_run)
            if match is not None:
                keys.append(match[4])
        if not args.dry_run and len(set(keys)) != 1:
            raise RuntimeError(f'{row["id"]}: arms reached different sample keys: {keys}')
    if not args.dry_run:
        args.output.mkdir(parents=True, exist_ok=True)
        (args.output / "DONE").write_text(f"states={len(rows)} arms={len(rows) * len(KS)}\n")


if __name__ == "__main__":
    main()
