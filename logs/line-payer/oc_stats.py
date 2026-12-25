#!/usr/bin/env python3
"""Per-deck one-cast demand cost from a run's .err: [linepay-live] oc_* and the demand-context HookA time,
plus user CPU from the job lines of the .out (cpu=). usage: oc_stats.py PREFIX [PREFIX...] (PREFIX.err / PREFIX.out)"""
import re, sys, collections
for pre in sys.argv[1:]:
    st = collections.defaultdict(lambda: collections.Counter())
    for l in open(pre + ".err"):
        if not l.startswith("[linepay-live]"): continue
        m = re.search(r"job=(\S+?)_s\d+@(\w+)", l)
        if not m: continue
        deck, ctx = m.group(1), m.group(2)
        kv = dict((k, int(v)) for k, v in re.findall(r" (\w+)=(-?\d+)", l))
        for k in ("oc_checks", "oc_nfail", "oc_strands", "oc_applied", "oc_us"): st[deck][k] += kv.get(k, 0)
        if ctx == "demand": st[deck]["demand_us"] += kv.get("us", 0)
    cpu = collections.Counter()
    for l in open(pre + ".out"):
        m = re.match(r"(\S+?)_s\d+: .*cpu=(\d+)", l)
        if m: cpu[m.group(1)] += int(m.group(2))
    print("==", pre)
    print(f"{'deck':24s} {'cpu_s':>9s} {'oc_s':>7s} {'dem_s':>7s} {'(oc+dem)%':>9s} {'checks':>9s} {'strands':>8s} {'applied':>8s}")
    T = collections.Counter()
    for d in sorted(set(st) | set(cpu)):
        s = st[d]; c = cpu[d] / 1000.0
        for k, v in s.items(): T[k] += v
        T["cpu"] += cpu[d]
        x = (s["oc_us"] + s["demand_us"]) / 1e6
        print(f"{d:24s} {c:9.1f} {s['oc_us']/1e6:7.1f} {s['demand_us']/1e6:7.1f} {100*x/c if c else 0:8.2f}% {s['oc_checks']:9d} {s['oc_strands']:8d} {s['oc_applied']:8d}")
    c = T["cpu"] / 1000.0; x = (T["oc_us"] + T["demand_us"]) / 1e6
    print(f"{'ALL':24s} {c:9.1f} {T['oc_us']/1e6:7.1f} {T['demand_us']/1e6:7.1f} {100*x/c if c else 0:8.2f}% {T['oc_checks']:9d} {T['oc_strands']:8d} {T['oc_applied']:8d}")
