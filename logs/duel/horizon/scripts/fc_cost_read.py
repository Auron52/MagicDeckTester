#!/usr/bin/env python3
"""Forecast-length cost readout: per arm and side, CPU per game / per round, own-turn search, forecast (dev) CPU,
forecasts made, CPU per forecast, and the arm's ratio vs the develop_turns-3 arm on the SAME deals (paired by deal).
Usage: fc_cost_read.py batch.err manifest.json BASEARM ARM [ARM...]
  job names are <arm>__<deal> (fcost probe: HF3/HFd) or HZ_<arm>__<set>__<deal> (Part 2: S/Fd/Fdb)."""
import re, sys, json, os, collections, statistics as st

err, man, base, arms = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4:]
jobs = {j["name"]: j for j in json.load(open(man))["jobs"]}
deck = lambda p: os.path.basename(os.path.dirname(p))
def split(name):
    if name.startswith("HZ_"):
        arm, rest = name[3:].split("__", 1)
        return arm, rest
    arm, rest = name.split("__", 1)
    return arm, rest
res = {}
for l in open(err, errors="replace"):
    m = re.match(r"\[duel\] job=(\S+) gi=\d+ .* winner=(\S+) round=(\d+) .* a_cpu_ms=(\d+) b_cpu_ms=(\d+)", l)
    if m:
        res.setdefault(m.group(1), {})["g"] = dict(winner=m.group(2), round=int(m.group(3)),
                                                    A=int(m.group(4)) / 1e3, B=int(m.group(5)) / 1e3)
        continue
    m = re.match(r"\[duel-cost\] job=(\S+) gi=\d+ side=(\w) setup_cpu_ms=(\d+) fresh=(\d+)/\d+/(\d+) live=(\d+)/\d+/(\d+) "
                 r"skippable=(\d+)/\d+/(\d+) .*dev=(\d+)/(\d+)/", l)
    if m:
        res.setdefault(m.group(1), {})[m.group(2)] = dict(
            setup=int(m.group(3)) / 1e3, own_n=int(m.group(4)) + int(m.group(6)) + int(m.group(8)),
            own=(int(m.group(5)) + int(m.group(7)) + int(m.group(9))) / 1e3, dev_n=int(m.group(10)),
            dev=int(m.group(11)) / 1e3)
rows = collections.defaultdict(lambda: collections.defaultdict(list))
for name, r in res.items():
    if "g" not in r or name not in jobs:
        continue
    arm, deal = split(name)
    if arm not in [base] + arms:
        continue
    j = jobs[name]
    a, b = deck(j["deck"]), deck(j["duel"]["deck"])
    d = j["duel"]
    for side, me, opp in (("A", a, b), ("B", b, a)):
        c = r.get(side)
        if not c:
            continue
        dt = d.get(side.lower() + "_develop_turns", d.get("develop_turns", 3))
        rows[(me, opp, side)][(arm, deal)] = dict(cpu=r["g"][side], round=r["g"]["round"], dt=dt, **c)
print("| side vs opp | arm (develop_turns) | n | CPU-s/game | rounds | CPU-s/round | own-search CPU-s | forecasts | "
      "forecast CPU-s | CPU-s per forecast | forecast share | paired ratio vs %s: CPU/round, per-forecast |" % base)
print("|---|---|---|---|---|---|---|---|---|---|---|---|")
for k in sorted(rows):
    for arm in [base] + arms:
        v = {deal: x for (a_, deal), x in rows[k].items() if a_ == arm}
        if not v:
            continue
        m = lambda f: st.mean(f(x) for x in v.values())
        cpu, rnd, dev, devn = m(lambda x: x["cpu"]), m(lambda x: x["round"]), m(lambda x: x["dev"]), m(lambda x: x["dev_n"])
        per_fc = sum(x["dev"] for x in v.values()) / max(1, sum(x["dev_n"] for x in v.values()))
        ratio = ""
        if arm != base:
            pr, pf = [], []
            for deal, x in v.items():
                y = rows[k].get((base, deal))
                if not y:
                    continue
                pr.append((x["cpu"] / max(1, x["round"])) / max(1e-9, y["cpu"] / max(1, y["round"])))
                if x["dev_n"] and y["dev_n"] and y["dev"] > 0:
                    pf.append((x["dev"] / x["dev_n"]) / (y["dev"] / y["dev_n"]))
            if pr:
                ratio = "%.2fx (n=%d), %s" % (st.median(pr), len(pr), "%.2fx" % st.median(pf) if pf else "-")
        dts = sorted(set(x["dt"] for x in v.values()))
        print("| %s vs %s (%s) | %s (%s) | %d | %.0f | %.1f | %.0f | %.0f | %.1f | %.0f | %.2f | %.0f%% | %s |" % (
            k[0], k[1], k[2], arm, "/".join(map(str, dts)), len(v), cpu, rnd, cpu / max(rnd, 1e-9),
            m(lambda x: x["own"]), devn, dev, per_fc, 100 * dev / max(cpu, 1e-9), ratio))
