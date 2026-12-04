#!/usr/bin/env python3
"""probe_abort.py <pass N> <cap GB> <parallel> [deck ...]: replay every game in flight at pass N's RSS-cap snapshots
ALONE (1 thread, its own process, MTG_RSS_CAP_GB=<cap>), <parallel> at a time, and print each game's peak RSS,
wall and outcome. Single-game manifests: seed = job seed + (gi - game_index), game_index = gi, games = 1.
Results -> memtest/probe_pass<N>/<tag>/ and memtest/probe_pass<N>/summary.txt."""
import copy
import json
import os
import re
import subprocess
import sys
import time

R = "/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_v4"
W = "/workspaces/MagicDeckTester/.claude/worktrees/control-mode"
FROZEN = "/workspaces/MagicDeckTester/build/frozen/control-mode/1097c7d98be3"
N, cap, par = int(sys.argv[1]), sys.argv[2], int(sys.argv[3])
decks = set(sys.argv[4:])
out = os.path.join(R, "memtest", "probe_pass%d" % N)
os.makedirs(out, exist_ok=True)
jobs = {j["name"]: j for j in json.load(open(os.path.join(R, "pass%d" % N, "manifest.json")))["jobs"]}
games = []
with open(os.path.join(R, "pass%d" % N, "batch.err"), errors="replace") as f:
    for line in f:
        if line.startswith("[rss-cap]   in flight:"):
            p = line.split()
            g = (p[3], int(p[4][3:]))
            if g not in games and (not decks or p[3].split("__")[1] in decks):
                games.append(g)
env = dict(os.environ, MTG_RSS_CAP_GB=cap, MTG_HEURISTIC_DEFAULTS_FILE=FROZEN + "/src/ai/data/heuristic_defaults.env")
todo = []
for name, gi in games:
    j = copy.deepcopy(jobs[name])
    j["seed"] += gi - j["game_index"]
    j["game_index"] = gi
    j["games"] = 1
    for k in ("skip_games", "same_seed_inflight", "cell"):
        j.pop(k, None)
    tag = "%s_%s_gi%d" % (name.split("__")[1], name.split("__")[2][:6], gi)
    d = os.path.join(out, tag)
    os.makedirs(d, exist_ok=True)
    json.dump({"jobs": [j]}, open(os.path.join(d, "m.json"), "w"))
    todo.append((tag, d))
running, res = [], {}
while todo or running:
    while todo and len(running) < par:
        tag, d = todo.pop(0)
        cmd = ["/usr/bin/time", "-v", "env", "-C", W, FROZEN + "/mtg", "--batch", os.path.join(d, "m.json"),
               "--cards-json", FROZEN + "/cards.json", "--threads", "1", "--game-log-dir", d]
        p = subprocess.Popen(cmd, env=env, stdout=open(os.path.join(d, "batch.out"), "w"),
                             stderr=open(os.path.join(d, "batch.err"), "w"))
        running.append((tag, d, p))
    for t in list(running):
        if t[2].poll() is not None:
            running.remove(t)
            err = open(os.path.join(t[1], "batch.err"), errors="replace").read()
            mx = re.search(r"Maximum resident set size \(kbytes\): (\d+)", err)
            el = re.search(r"Elapsed \(wall clock\) time \(h:mm:ss or m:ss\): (\S+)", err)
            res[t[0]] = (int(mx.group(1)) / 1048576 if mx else -1, el.group(1) if el else "?", t[2].returncode)
            line = "%-34s peak %6.2f GB  wall %8s  rc %d" % (t[0], res[t[0]][0], res[t[0]][1], res[t[0]][2])
            print(line, flush=True)
            with open(os.path.join(out, "summary.txt"), "a") as f:
                f.write(line + "\n")
    time.sleep(1)
print("DONE", flush=True)
open(os.path.join(out, "DONE"), "w").write("done\n")
