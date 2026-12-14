"""Reproduce the two one-game Gods game-line-cache verification jobs.

GLC_VERIFY_TAG may name a fresh output directory under S8/bpcomp1057/.
The archived on/off receipts were collected in gods-glc-verify{,-off}.
"""

import copy
import hashlib
import json
import os
import subprocess
from pathlib import Path

ROOT = Path("/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd")
S8 = Path("/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8")
BINARY = S8 / "bpcomp1057/mtg-bpc1"
SHA = "7b9a54c5571f1154517ce05ada0b71111dcadb6e6f4ee8af71eaf4459f356cc0"
TREE = "52a5f8bed028212baecd3a60f60c2d49c474fca4"

assert hashlib.sha256(BINARY.read_bytes()).hexdigest() == SHA
assert subprocess.check_output(["git", "rev-parse", "HEAD:src"], cwd=ROOT, text=True).strip() == TREE
base = json.loads((S8 / "bpcomp1057/gods-dump/manifest.json").read_text())["jobs"][0]
tag = os.environ.get("GLC_VERIFY_TAG", "gods-glc-verify-replay")
out = S8 / "bpcomp1057" / tag
out.mkdir(exist_ok=False)

for mode in ("off", "on"):
    d = out / mode
    d.mkdir()
    job = copy.deepcopy(base)
    job["name"] = f"glc_verify_{mode}__Gods_1519162_b20"
    (d / "manifest.json").write_text(json.dumps({"same_seed_inflight": 0, "jobs": [job]}, indent=2) + "\n")
    env = dict(os.environ, MTG_BP_DEV_SEQ_ALL="1" if mode == "on" else "0",
               MTG_GAME_LINE_CACHE_VERIFY="1", MTG_DUMP_UNITS="1", MTG_FD_ORACLE="1")
    with (d / "batch.out").open("w") as stdout, (d / "batch.err").open("w") as stderr:
        rc = subprocess.run(["bash", "scripts/box_lane.sh", "--slots", "1", "--cap-gb", "8", "--",
                             str(BINARY), "--batch", str(d / "manifest.json"), "--threads", "1",
                             "--game-log-dir", str(d / "wins")], cwd=ROOT, env=env,
                            stdout=stdout, stderr=stderr).returncode
    print(mode, rc, flush=True)
    if rc != 0:
        raise SystemExit(rc)
