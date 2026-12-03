#!/usr/bin/env python3
"""Per-gauntlet-deck replay cost from finished (or in-flight) control replay passes.

usage: cost_by_deck.py LABEL=<batch dir>[:<meta dir>[:<prefix>]] ...
  batch dir: holds batch.out and the .wins files (job names possibly prefixed, e.g. XA__)
  meta dir:  holds meta.json (unprefixed job names) and manifest.json (weights); default = batch dir
  prefix:    the job-name prefix in the batch dir (default none)
Several specs may share a LABEL; their rows pool.

Prints, per label and deck: jobs, games, cpu core-h, planned weight core-h (manifest weight is ms), cpu/weight,
mean rounds played (kill round, or the cap when unkilled), unkilled fraction, cpu s per game, cpu s per round,
units per game. Also writes a JSON of the per-deck rows to $OUT if set.
"""
import json
import os
import re
import sys
from collections import defaultdict

JOB_RE = re.compile(r"^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)")


def read_wins(p):
    out = {}
    with open(p) as f:
        for line in f:
            s = line.split()
            if len(s) >= 2:
                out[int(s[0])] = int(s[1])
    return out


def load(spec):
    parts = spec.split(":")
    bdir = parts[0]
    mdir = parts[1] if len(parts) > 1 and parts[1] else bdir
    pre = parts[2] if len(parts) > 2 else ""
    with open(os.path.join(mdir, "meta.json")) as f:
        meta = json.load(f)
    weights = {}
    mp = os.path.join(mdir, "manifest.json")
    if os.path.exists(mp):
        with open(mp) as f:
            for j in json.load(f)["jobs"]:
                weights[j["name"]] = j.get("weight", 0)
    res = {}
    with open(os.path.join(bdir, "batch.out"), errors="replace") as f:
        for line in f:
            m = JOB_RE.match(line.strip())
            if m:
                res[m.group(1)] = (int(m.group(2)), int(m.group(5)), int(m.group(6)), int(m.group(7)))
    rows = []
    for name, m in meta["jobs"].items():
        r = res.get(pre + name)
        if r is None:
            continue
        wp = os.path.join(bdir, pre + name + ".wins")
        if not os.path.exists(wp):
            continue
        w = read_wins(wp)
        cap = m["cap"]
        rounds = 0
        unk = 0
        n = 0
        for gi in m["gis"]:
            if gi not in w:
                continue
            wt = w[gi]
            if 0 < wt <= cap:
                rounds += wt
            else:
                rounds += cap
                unk += 1
            n += 1
        rows.append({"deck": m["deck"], "n": n, "rounds": rounds, "unk": unk, "ms": r[1], "units": r[2],
                     "cpu": r[3], "weight": weights.get(name, 0)})
    return rows


def main():
    by = defaultdict(list)
    for a in sys.argv[1:]:
        lab, spec = a.split("=", 1)
        by[lab].extend(load(spec))
    out = {}
    for lab, rows in by.items():
        agg = defaultdict(lambda: defaultdict(float))
        for r in rows:
            g = agg[r["deck"]]
            for k in ("n", "rounds", "unk", "ms", "units", "cpu", "weight"):
                g[k] += r[k]
            g["jobs"] += 1
        tot = defaultdict(float)
        for g in agg.values():
            for k, v in g.items():
                tot[k] += v
        agg["(all)"] = tot
        print("== %s" % lab)
        print("%-16s %6s %7s %8s %8s %6s %6s %6s %8s %8s %10s" % ("deck", "jobs", "games", "cpu_ch", "plan_ch",
                                                                  "c/w", "rnds", "unk%", "s/game", "s/round",
                                                                  "units/g"))
        out[lab] = {}
        for d in sorted(agg, key=lambda d: -agg[d]["cpu"]):
            g = agg[d]
            n = max(1, g["n"])
            row = {"jobs": int(g["jobs"]), "games": int(g["n"]), "cpu_ch": g["cpu"] / 3.6e6,
                   "plan_ch": g["weight"] / 3.6e6, "c_over_w": g["cpu"] / g["weight"] if g["weight"] else None,
                   "mean_rounds": g["rounds"] / n, "unk": g["unk"] / n, "s_per_game": g["cpu"] / 1e3 / n,
                   "s_per_round": g["cpu"] / 1e3 / max(1, g["rounds"]), "units_per_game": g["units"] / n}
            out[lab][d] = row
            print("%-16s %6d %7d %8.2f %8.2f %6s %6.2f %5.1f%% %8.2f %8.3f %10.0f" % (
                d[:16], row["jobs"], row["games"], row["cpu_ch"], row["plan_ch"],
                "%.2f" % row["c_over_w"] if row["c_over_w"] else "-", row["mean_rounds"], 100 * row["unk"],
                row["s_per_game"], row["s_per_round"], row["units_per_game"]))
    if os.environ.get("OUT"):
        with open(os.environ["OUT"], "w") as f:
            json.dump(out, f, indent=1)


if __name__ == "__main__":
    main()
