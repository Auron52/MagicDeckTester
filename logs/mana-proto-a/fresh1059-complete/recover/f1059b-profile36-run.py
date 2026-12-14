#!/usr/bin/env python3
"""Guarded, profiled retry of the first fresh1059 AA depth-8 A seed.

The 30 GiB authoritative run must have ended before this diagnostic starts.
Use --preflight to inspect that condition without creating any output.
"""

import argparse
import datetime
import hashlib
import json
import os
import re
import subprocess
from pathlib import Path


ROOT = Path("/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a")
S8 = Path("/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8")
PREVIOUS = S8 / "recover1019-f1059b-trial30"
DEST = S8 / "recover1019-f1059b-profile36-1523401"
BINARY = S8 / "mtg-i137-fd"
BINARY_SHA = "9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af"
SOURCE_TREE = "af72a96edba169359c4d9b0ca5653be1109c6c9a"
JOB_NAME = "trial__AccomplishedAlchemist_1523401_d8b0"
MALLOC_CONF = "prof:true,prof_active:true,prof_final:true,prof_gdump:false,lg_prof_interval:36"


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def sha256(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def preflight():
    assert sha256(BINARY) == BINARY_SHA
    assert subprocess.check_output(["git", "rev-parse", "HEAD:src"], cwd=ROOT, text=True).strip() == SOURCE_TREE
    previous = json.loads((PREVIOUS / "meta.json").read_text())
    assert previous["binary_sha256"] == BINARY_SHA and previous["source_tree"] == SOURCE_TREE
    jobs = json.loads((PREVIOUS / "manifest.json").read_text())["jobs"]
    job = next(j for j in jobs if j["name"] == JOB_NAME)
    assert job["games"] == 1 and job["seed"] == 1523401 and job["game_index"] == 1523401
    assert job["depth"] == 8 and job["budget_ms"] == 0 and job["ignore_play_profile"] is True
    assert not DEST.exists(), f"diagnostic output already exists: {DEST}"
    prior_win = PREVIOUS / "wins" / (JOB_NAME + ".wins")
    prior_units = PREVIOUS / "wins" / (JOB_NAME + ".units")
    assert prior_win.exists() == prior_units.exists(), "predecessor has a partial win/unit pair"
    completed = prior_win.exists()
    if previous["status"] in {"COMPLETE", "FAILED"}:
        assert completed == (JOB_NAME in previous["results"])
    return previous["status"], completed, job


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--preflight", action="store_true")
    args = ap.parse_args()
    status, completed, job = preflight()
    allowed = status in {"COMPLETE", "FAILED"} and not completed
    print(json.dumps({"previous_status": status, "launch_allowed": allowed,
                      "predecessor_seed_complete": completed,
                      "binary_sha256": BINARY_SHA, "source_tree": SOURCE_TREE,
                      "job": JOB_NAME, "output": str(DEST)}), flush=True)
    if args.preflight:
        return
    if not allowed:
        raise SystemExit("Refusing retry: predecessor is live or seed 1523401 already completed")

    DEST.mkdir(exist_ok=False)
    (DEST / "manifest.json").write_text(json.dumps({"same_seed_inflight": 0, "jobs": [job]}, indent=2) + "\n")
    meta = {"status": "RUNNING", "started_utc": now(), "previous_status": status,
            "binary": str(BINARY), "binary_sha256": BINARY_SHA, "source_tree": SOURCE_TREE,
            "job": JOB_NAME, "rss_cap_gb": 36, "malloc_conf": MALLOC_CONF,
            "scope": "diagnostic profiled A-only depth-8/unlimited Alchemist 1523401"}
    (DEST / "meta.json").write_text(json.dumps(meta, indent=2) + "\n")
    env = dict(os.environ, MTG_FD_ORACLE="1", MTG_MANA_SOLVER_PLAY_STATS="1", MTG_DUMP_UNITS="1")
    for key in list(env):
        if key.startswith(("MTG_P16", "MTG_P17", "MTG_MANA_", "MTG_AUGMENT_", "MTG_AA_HOLD",
                           "MTG_EDF_HOLD", "MTG_FLUCT")) and key != "MTG_MANA_SOLVER_PLAY_STATS":
            env.pop(key)
    env["MALLOC_CONF"] = MALLOC_CONF + ",prof_prefix:" + str(DEST / "heap")
    cmd = ["bash", "scripts/box_lane.sh", "--slots", "1", "--cap-gb", "36", "--",
           str(BINARY), "--batch", str(DEST / "manifest.json"), "--threads", "1",
           "--game-log-dir", str(DEST / "wins"), "--game-trace-dir", str(DEST / "traces")]
    with (DEST / "batch.out").open("w") as out, (DEST / "batch.err").open("w") as err:
        rc = subprocess.call(cmd, cwd=ROOT, env=env, stdout=out, stderr=err)
    result = None
    win = DEST / "wins" / (JOB_NAME + ".wins")
    units = DEST / "wins" / (JOB_NAME + ".units")
    if win.exists() and units.exists():
        w = win.read_text().split()
        u = units.read_text().split()
        assert int(w[0]) == int(u[0]) == 1523401
        result = {"wt": int(w[1]), "digest": w[2], "units": int(u[1])}
    meta.update(status="COMPLETE" if rc == 0 else "FAILED", engine_own_exit=rc,
                result=result, cli_banners=len(re.findall(r"depth=8 budget=0ms source=cli", (DEST / "batch.err").read_text())),
                profile_count=len(list(DEST.glob("heap.*.heap"))), completed_utc=now())
    (DEST / "meta.json").write_text(json.dumps(meta, indent=2) + "\n")
    print(json.dumps({"exit": rc, "result": result, "profiles": meta["profile_count"]}), flush=True)


if __name__ == "__main__":
    main()
