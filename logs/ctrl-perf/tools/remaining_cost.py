#!/usr/bin/env python3
"""Per-deck remaining v4 work: games left in pass7's manifest x measured v4 cpu per game (all pass batch.out)."""
import glob, json, re, collections
V = "/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_v4"
rx = re.compile(r"^(\S+): played=(\d+) .* units=(\d+) cpu=(\d+)")
cpu = collections.Counter(); games = collections.Counter(); units = collections.Counter()
for f in glob.glob(V + "/pass*/batch.out"):
    for l in open(f):
        m = rx.match(l)
        if not m: continue
        name, n, u, c = m.group(1), int(m.group(2)), int(m.group(3)), int(m.group(4))
        d = name.split("__")[1]
        cpu[d] += c; games[d] += n; units[d] += u
man = json.load(open(V + "/pass7/manifest.json"))["jobs"]
left = collections.Counter()
for j in man:
    left[j["name"].split("__")[1]] += j["games"] - len(j.get("skip_games", []))
tot = 0; rows = []
for d in left:
    per = cpu[d] / games[d] / 1000 if games[d] else float("nan")
    rows.append((d, left[d], games[d], per))
known = [r for r in rows if r[2] > 0]
avg = sum(cpu[d] for d in cpu) / max(1, sum(games.values())) / 1000
for d, l, g, per in sorted(rows, key=lambda r: -(r[1] * (r[3] if r[2] else avg))):
    p = per if g else avg
    tot += l * p
    print("%-16s left=%6d measured_games=%6d s/game=%7.2f%s  core-h=%7.1f" % (d, l, g, p, "" if g else "(avg)", l * p / 3600))
print("TOTAL games_left=%d core-h=%.0f (at 24 thr: %.1f h)" % (sum(left.values()), tot / 3600, tot / 3600 / 24))
