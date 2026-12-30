#!/usr/bin/env python3
"""Fresh-seed paired PBS check: manifest, report, and slower-game recovery rows."""
import argparse
import collections
import json
import math
import re


DECKS = ("elementals keepmana creaturelessburn kittyv3 martyr mazesend pd "
         "shadowborn spirits walls gods firebreathing creature_giving").split()
LINE = re.compile(r"^(\S+): played=\d+ avg=(\S+) digest=(\S+) ms=\d+ "
                  r"units=(\d+) cpu=(\d+).*?bottom_msec=\d+ bottom_work=(\d+)")
NAME = re.compile(r"^(.+)__(base|gen)_([gf])(\d+)$")


def read_results(path):
    out = {}
    with open(path) as f:
        for line in f:
            m = LINE.match(line)
            if m:
                out[m[1]] = (float(m[2]), m[3], int(m[4]) - int(m[6]))
    return out


def pairs(path, tag):
    results = read_results(path)
    grouped = collections.defaultdict(dict)
    for name, result in results.items():
        m = NAME.match(name)
        if m and m[3] == tag and m[1] in DECKS:
            grouped[(m[1], int(m[4]))][m[2]] = result
    return {key: (v["base"], v["gen"]) for key, v in grouped.items()
            if "base" in v and "gen" in v}


def mean_se(values):
    n = len(values)
    mean = sum(values) / n if n else float("nan")
    se = math.sqrt(sum((x - mean) ** 2 for x in values) / (n - 1) / n) if n > 1 else 0.0
    return mean, se


def manifest(original_path, output_path, seed):
    old = json.load(open(original_path))["jobs"]
    by_deck = collections.defaultdict(dict)
    for job in old:
        m = NAME.match(job["name"])
        if m and m[1] in DECKS and m[3] == "g":
            by_deck[m[1]][m[2]] = job
    jobs = []
    for deck in DECKS:
        n = sum(1 for j in old if j["name"].startswith(f"{deck}__base_g"))
        for gi in range(4 * n):
            for arm in ("base", "gen"):
                job = by_deck[deck][arm].copy()
                job.update(name=f"{deck}__{arm}_f{gi:03d}", seed=seed + gi, game_index=gi)
                jobs.append(job)
    jobs.sort(key=lambda j: -j["weight"])
    with open(output_path, "w") as f:
        json.dump({"jobs": jobs}, f)
    print(f"{len(jobs)} jobs, {len(jobs)//2} fresh pairs, seed {seed} onward")


def report(original_path, fresh_path):
    original, fresh = pairs(original_path, "g"), pairs(fresh_path, "f")
    print("deck                 original n mean(se)       fresh n mean(se)          pooled n mean(se)      fresh +/- units ratio")
    for deck in DECKS:
        a = [v[1][0] - v[0][0] for (d, _), v in original.items() if d == deck]
        b = [v[1][0] - v[0][0] for (d, _), v in fresh.items() if d == deck]
        if not a or len(b) != 4 * len(a):
            raise SystemExit(f"incomplete pairs for {deck}: original={len(a)} fresh={len(b)} "
                             f"(expected {4 * len(a)} fresh)")
        am, ase = mean_se(a)
        bm, bse = mean_se(b)
        pm, pse = mean_se(a + b)
        fv = [v for (d, _), v in fresh.items() if d == deck]
        unit_ratio = sum(v[1][2] for v in fv) / sum(v[0][2] for v in fv)
        print(f"{deck:20} {len(a):4} {am:+.4f}({ase:.4f})  {len(b):4} {bm:+.4f}({bse:.4f})  "
              f"{len(a)+len(b):4} {pm:+.4f}({pse:.4f})  "
              f"{sum(x<0 for x in b):2}/{sum(x>0 for x in b):2}  {unit_ratio:.3f}x")
    slower = [(d, gi, base[0], gen[0]) for (d, gi), (base, gen) in fresh.items() if gen[0] > base[0]]
    print(f"fresh slower games: {len(slower)}")
    for d, gi, base, gen in sorted(slower):
        print(f"  {d} f{gi:03d}: {base:g}->{gen:g}")


def recovery_manifest(manifest_path, fresh_path, output_path):
    fresh = pairs(fresh_path, "f")
    source = {j["name"]: j for j in json.load(open(manifest_path))["jobs"]}
    jobs = []
    for (deck, gi), (base, gen) in sorted(fresh.items()):
        if gen[0] <= base[0]:
            continue
        job = source[f"{deck}__gen_f{gi:03d}"].copy()
        job.update(name=f"{deck}__d8_f{gi:03d}", depth=8, budget_ms=0,
                   ignore_play_profile=True)
        jobs.append(job)
    with open(output_path, "w") as f:
        json.dump({"jobs": jobs}, f)
    print(f"{len(jobs)} depth-8 unlimited-budget recovery jobs")


def recovery_report(fresh_path, recovery_path):
    fresh, results = pairs(fresh_path, "f"), read_results(recovery_path)
    failed = []
    for (deck, gi), (base, gen) in sorted(fresh.items()):
        if gen[0] <= base[0]:
            continue
        name = f"{deck}__d8_f{gi:03d}"
        win = results.get(name, (float("nan"),))[0]
        print(f"{name}: {base[0]:g}->{gen[0]:g}; d8 b0 {win:g}; "
              f"{'RECOVERED' if win <= base[0] else 'FAIL'}")
        if not win <= base[0]:
            failed.append(name)
    if failed:
        raise SystemExit(f"{len(failed)} slower games did not recover")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    sub = p.add_subparsers(dest="cmd", required=True)
    x = sub.add_parser("manifest"); x.add_argument("original"); x.add_argument("output"); x.add_argument("--seed", type=int, default=74000)
    x = sub.add_parser("report"); x.add_argument("original"); x.add_argument("fresh")
    x = sub.add_parser("recovery-manifest"); x.add_argument("manifest"); x.add_argument("fresh"); x.add_argument("output")
    x = sub.add_parser("recovery-report"); x.add_argument("fresh"); x.add_argument("recovery")
    a = p.parse_args()
    if a.cmd == "manifest": manifest(a.original, a.output, a.seed)
    elif a.cmd == "report": report(a.original, a.fresh)
    elif a.cmd == "recovery-manifest": recovery_manifest(a.manifest, a.fresh, a.output)
    else: recovery_report(a.fresh, a.recovery)


if __name__ == "__main__":
    main()
