"""V6 for arm (d) on the v3 freeze: screened cells (rule 1: the first injection comes after the undisrupted kill) run
anyway must give k_ctrl == K_s. 6 random screened cells per gauntlet deck, drawn from the arm's own keys (v3 no-bodies
schedule, full only) and the first 20 gauntlet seeds. Adapted from v1's build/scratch/control-mode/vcheck/vcheck.py.

  ee-v2-d-v6.py make <dir>     manifest (run with launch_pass_v3.sh: the frozen v3 binary and cards.json)
  ee-v2-d-v6.py check <dir>
"""
import json
import os
import random
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import control_replay as cr  # noqa: E402
import control_gauntlet as cg  # noqa: E402

SCHED = os.path.join(ROOT, "logs/control-mode/schedule/v3/Enchanted_Evening.json")
BASE = os.path.join(ROOT, "logs/control-mode/baseline40-v3")
SEEDS = 20
PER_DECK = 6


def make(out):
    schedules = cr.load_schedules([SCHED])
    gauntlet = cg.gauntlet()
    tables = cr.load_gauntlet_tables(BASE, [], gauntlet)
    infos = cr.key_infos(schedules, False)
    rnd = random.Random(20261203)
    jobs, meta = [], {}
    for d in sorted(tables):
        t = tables[d]
        cand = []
        for key, inf in infos.items():
            for g in cr.opposite_seeds(t, inf["parity"], SEEDS):
                if g["k"] is not None and inf["inject_first"] > g["k"]:
                    cand.append((key, g["gi"], g["k"], g["digest"]))
        cand.sort()
        rnd.shuffle(cand)
        by_key = {}
        for key, gi, k, dg in cand[:PER_DECK]:
            by_key.setdefault(key, []).append((gi, k, dg))
        for i, (key, lst) in enumerate(sorted(by_key.items())):
            name = "v6__%s__%d" % (d, i)
            gis = sorted(x[0] for x in lst)
            lo, hi = gis[0], gis[-1]
            j = {"name": name, "deck": gauntlet[d]["deck"], "profile": gauntlet[d]["profile"], "games": hi - lo + 1,
                 "seed": t["stamp"]["seed_base"] + lo, "game_index": lo, "budget_ms": t["stamp"]["budget_ms"],
                 "max_turns": cr.MAP_H, "ctrl_inject": cr.key_spec(key)}
            skip = sorted(set(range(lo, hi + 1)) - set(gis))
            if skip:
                j["skip_games"] = skip
            jobs.append(j)
            meta[name] = {"deck": d, "key": key, "expect": {str(gi): [k, dg] for gi, k, dg in lst}}
    os.makedirs(out, exist_ok=True)
    json.dump({"jobs": jobs}, open(os.path.join(out, "manifest.json"), "w"), indent=1)
    json.dump(meta, open(os.path.join(out, "meta.json"), "w"), indent=1)
    print("%d jobs, %d screened cells over %d decks" % (len(jobs), sum(len(v["expect"]) for v in meta.values()),
                                                         len(tables)))


def check(out):
    meta = json.load(open(os.path.join(out, "meta.json")))
    ok = n = dsame = 0
    bad = []
    for name, m in sorted(meta.items()):
        p = os.path.join(out, name + ".wins")
        w = cg.read_wins(p) if os.path.exists(p) else {}
        for gi, (k, dg) in m["expect"].items():
            n += 1
            r = w.get(int(gi))
            if r is None:
                bad.append("%s gi %s: no result" % (name, gi))
                continue
            kk = cg.kill_round(r[0])
            if kk == k:
                ok += 1
            else:
                bad.append("%s %s gi %s: k_ctrl %s != K_s %s" % (m["deck"], m["key"], gi, kk, k))
            dsame += r[1] == dg
    txt = ("V6 screening exact (arm d, v3): %d / %d screened cells give k_ctrl == K_s %s (per-game digest identical to "
           "the baseline game in %d / %d)\n" % (ok, n, "PASS" if ok == n else "FAIL", dsame, n))
    txt += "".join("  %s\n" % b for b in bad[:20])
    open(os.path.join(out, "v6.txt"), "w").write(txt)
    print(txt, end="")


if __name__ == "__main__":
    {"make": make, "check": check}[sys.argv[1]](sys.argv[2])
