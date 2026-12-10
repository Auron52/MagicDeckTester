#!/usr/bin/env python3
"""Mana-solver spike: MEASURE the whole-game cost of answering every site query with a prototype solver.

Two arms over the same manifest, launched AT THE SAME TIME (same machine conditions), each its own process:
  plain  MTG_PAY_SITE_STATS=1                                   (today's code, H5 site timers on)
  cost   + MTG_MANA_SHADOW=<solver> MTG_MANA_SHADOW_SAMPLE=1 MTG_MANA_SHADOW_COST=1
         (every site call is also answered by the solver: query build + Solve, nothing else; see Shadow.cpp CostOn)
Play must be identical (digests compared). Reports, per deck: process CPU of both arms (the batch's per-job thread
CPU), the in-process shadow CPU (Frame thread-CPU, summed over games), the per-site solver calls / frame / Solve CPU,
and today's per-site H5 time (outer calls, shadow excluded) from the plain arm -- the code a migration would replace.

  python3 scripts/mana_cost.py --solver resource --decks sea,jumbo --games 200,100 --threads 4 --name c1 --bin <mtg>
"""
import argparse, collections, json, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ALIASES = {"sea": "Sea Creatures", "jumbo": "Jumbo Cactuar", "niv": "NivMizzetCombo", "elves": "Elves",
           "edf": "Eldrazi Displacer Flicker", "aa": "Accomplished Alchemist"}
OUT = re.compile(r"^(?P<job>\S+): played=(?P<played>\d+) avg=(?P<avg>\S+) digest=(?P<dig>\S+) .*\bcpu=(?P<cpu>\d+)")
SITES = ["gate", "consider", "spwf", "sps", "ops", "apco", "tfcs"]


def slug(s):
    return re.sub(r"[^A-Za-z0-9]", "", s)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--solver", required=True)
    ap.add_argument("--decks", required=True)
    ap.add_argument("--games", required=True, help="comma list, one per deck")
    ap.add_argument("--threads", type=int, default=4, help="threads PER ARM")
    ap.add_argument("--name", required=True)
    ap.add_argument("--bin", required=True)
    ap.add_argument("--corpus", default=os.path.join(ROOT, "test", "mana_spike_corpus.json"))
    a = ap.parse_args()
    corpus = json.load(open(a.corpus))
    base = corpus.get("seed_base", 30000000)
    by = {d["deck"]: d for d in corpus["decks"]}
    names = [ALIASES.get(x, x) for x in a.decks.split(",")]
    games = [int(g) for g in a.games.split(",")]
    jobs = []
    for n, g in zip(names, games):
        d = by[n]
        gi0 = d["game_index_start"]
        jobs.append({"name": slug(n), "deck": d["deck_file"], "profile": d["profile"], "games": g,
                     "seed": base + gi0, "game_index": gi0})
    scratch = os.path.join(ROOT, "build", "scratch", "mana-cost", a.name)
    out_dir = os.path.join(ROOT, "logs", "mana_cost", a.name)
    os.makedirs(scratch, exist_ok=True)
    os.makedirs(out_dir, exist_ok=True)
    man = os.path.join(scratch, "manifest.json")
    json.dump({"jobs": jobs}, open(man, "w"), indent=1)
    arms = {"plain": {"MTG_PAY_SITE_STATS": "1"},
            "cost": {"MTG_PAY_SITE_STATS": "1", "MTG_MANA_SHADOW": a.solver, "MTG_MANA_SHADOW_SAMPLE": "1",
                     "MTG_MANA_SHADOW_COST": "1"}}
    procs = {}
    for arm, extra in (arms.items() if not os.environ.get("MANA_COST_REPORT_ONLY") else []):
        env = dict(os.environ)
        for k in ("MTG_MANA_ORACLE", "MTG_MANA_SHADOW", "MTG_PAY_SITE_STATS", "MTG_MANA_SHADOW_SAMPLE",
                  "MTG_MANA_SHADOW_COST"):
            env.pop(k, None)
        env.update(extra)
        procs[arm] = subprocess.Popen([a.bin, "--batch", man, "--threads", str(a.threads)],
                                      stdout=open(os.path.join(scratch, arm + ".out"), "w"),
                                      stderr=open(os.path.join(scratch, arm + ".err"), "w"), env=env, cwd=ROOT)
    rcs = {arm: p.wait() for arm, p in procs.items()}
    rcs.update({arm: 0 for arm in arms if arm not in rcs})

    res = {}
    for arm in arms:
        o = {}
        for ln in open(os.path.join(scratch, arm + ".out"), errors="replace"):
            m = OUT.match(ln.strip())
            if m:
                o[m.group("job")] = (m.group("played"), m.group("avg"), m.group("dig"), int(m.group("cpu")))
        ps = collections.defaultdict(lambda: collections.Counter())
        for ln in open(os.path.join(scratch, arm + ".err"), errors="replace"):
            if not ln.startswith("[pay-site] "):
                continue
            kv = dict(t.split("=", 1) for t in ln.split()[1:] if "=" in t)
            c = ps[kv["job"]]
            c["games"] += 1
            c["game_ns"] += int(kv["game_ns"])
            c["shadow_ns"] += int(kv["shadow_ns"])
            for s in SITES:
                calls, outer, ns = (int(x) for x in kv[s].split("/"))
                c[s + ".calls"] += calls; c[s + ".outer"] += outer; c[s + ".ns"] += ns
                if "solver_" + s in kv:
                    f = [int(x) for x in kv["solver_" + s].split("/")]
                    if len(f) == 3:   # an older binary: no outer split (every call counted as outer)
                        f += [f[0], f[1]]
                    n, fns, sns, on, ofns = f
                    c["sv." + s + ".calls"] += n; c["sv." + s + ".frame"] += fns; c["sv." + s + ".solve"] += sns
                    c["sv." + s + ".outer"] += on; c["sv." + s + ".oframe"] += ofns
        res[arm] = (o, ps)

    po, pp = res["plain"]
    co, cp = res["cost"]
    ident = all(po.get(j["name"], ())[:3] == co.get(j["name"], ())[:3] and j["name"] in po for j in jobs)
    L = ["# Mana-solver whole-game cost: `%s` (%s)\n" % (a.solver, a.name),
         "Arms run concurrently, %d threads each; binary `%s`; rc plain %d, cost %d.\n" % (a.threads, a.bin, rcs["plain"], rcs["cost"]),
         "**Play identity: %s** (%s)\n" % ("IDENTICAL" if ident else "MOVED",
                                           "; ".join("%s %s / %s" % (j["name"], po.get(j["name"], ("-",) * 3)[2], co.get(j["name"], ("-",) * 3)[2]) for j in jobs)),
         "\n## Process CPU (measured)\n",
         "| deck | games | plain CPU s | cost-arm CPU s | delta | in-process shadow CPU s | shadow / plain | plain game_ns sum s | cost-arm game_ns (shadow excl.) s |",
         "|---|---|---|---|---|---|---|---|---|"]
    for j in jobs:
        n = j["name"]
        pc = po.get(n, (0, 0, 0, 0))[3] / 1000.0
        cc = co.get(n, (0, 0, 0, 0))[3] / 1000.0
        sh = cp[n]["shadow_ns"] / 1e9
        L.append("| %s | %d | %.1f | %.1f | %+.1f%% | %.1f | %+.1f%% | %.1f | %.1f |" % (
            n, j["games"], pc, cc, 100.0 * (cc - pc) / max(pc, 1e-9), sh, 100.0 * sh / max(pc, 1e-9),
            pp[n]["game_ns"] / 1e9, cp[n]["game_ns"] / 1e9))
    L += ["\n## Per site: the solver on every call (measured) vs today's site time (measured, H5 outer calls)\n",
          "| deck | site | solver calls (outer) | Solve CPU s | frame CPU s (query build + Solve), all / outer | per outer call us | today's site calls (outer) | today's site CPU s | today per outer call us | solver outer frame / today |",
          "|---|---|---|---|---|---|---|---|---|---|"]
    tot = collections.Counter()
    for j in jobs:
        n = j["name"]
        for s in SITES:
            k = cp[n]
            calls = k["sv." + s + ".calls"]
            if calls == 0 and pp[n][s + ".calls"] == 0:
                continue
            fr = k["sv." + s + ".frame"] / 1e9
            so = k["sv." + s + ".solve"] / 1e9
            oc, ofr = k["sv." + s + ".outer"], k["sv." + s + ".oframe"] / 1e9
            tc, to, tn = pp[n][s + ".calls"], pp[n][s + ".outer"], pp[n][s + ".ns"] / 1e9
            tot[n + ".oframe"] += ofr; tot[n + ".today"] += tn
            L.append("| %s | %s | %d (%d) | %.2f | %.2f / %.2f | %.2f | %d (%d) | %.2f | %.2f | %s |" % (
                n, s, calls, oc, so, fr, ofr, 1e6 * ofr / max(oc, 1), tc, to, tn, 1e6 * tn / max(to, 1),
                ("%.1fx" % (ofr / tn)) if tn > 0 else "-"))
    L += ["\n## Net estimate (ESTIMATED from the measured parts)\n",
          "net = plain CPU - today's timed site CPU + the solver's OUTER frame CPU. It assumes the migrated callers ask "
          "exactly the outer queries, that the replaced site code costs what H5 timed (gate / consider have no timer, "
          "so their replaced code is NOT subtracted: an upper bound), and that nothing else changes.\n",
          "| deck | plain CPU s | today's timed sites s | solver outer frames s | net CPU s | net change |", "|---|---|---|---|---|---|"]
    for j in jobs:
        n = j["name"]
        pc = po.get(n, (0, 0, 0, 0))[3] / 1000.0
        net = pc - tot[n + ".today"] + tot[n + ".oframe"]
        L.append("| %s | %.1f | %.1f | %.1f | %.1f | %+.1f%% |" % (n, pc, tot[n + ".today"], tot[n + ".oframe"], net,
                                                                100.0 * (net - pc) / max(pc, 1e-9)))
    L.append("\n`today's site CPU` counts OUTER calls only (a site nested in another site is inside its parent's time); "
             "`gate` and `consider` are inline verdicts with no H5 timer. `solver calls` counts every call, nested "
             "ones included (each would be one query to a migrated solver).\n")
    text = "\n".join(L) + "\n"
    open(os.path.join(out_dir, "report.md"), "w").write(text)
    print(text)
    return 0 if ident and not any(rcs.values()) else 1


if __name__ == "__main__":
    sys.exit(main())
