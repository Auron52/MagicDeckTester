#!/usr/bin/env python3
"""Forecast-fidelity census (idea agent fcfid, 2027-01-02). READ-ONLY over duel-replay traces.

For every [duel-dev] line (world 0's development forecast that side X made of side Y's coming turns) compare the
forecast's FIRST turn with what Y really did in that turn:
  burn  : forecast ForecastTurn::burn            vs  X's life lost in Y's turn minus Y's combat damage
  atk   : forecast attacker count                vs  attackers Y declared
  perms : Y's permanents (lands incl.) at the end of the forecast turn vs at the end of Y's real turn
  dmg   : (actual total damage only; the forecast's combat damage is not printed)
  lethal: Y killed X in that turn; does the forecast's turn 1 show burn >= X's life?
World 0's hand is a posterior SAMPLE, the real hand is the real one: an unbiased forecast matches in the MEAN, so a
persistent per-deck gap over hundreds of turns is bias, not sampling.
Usage: census.py <trace_dir> [<trace_dir> ...]
"""
import glob
import json
import os
import re
import sys
from collections import defaultdict

DEV = re.compile(r"\[duel-dev\] job=(\S+) gi=(\d+) round=(\d+) by=([AB]) life=(-?\d+) turns=(\d+|lazy)(.*?) cpu_ms=")
TURN = re.compile(r"\[burn=(\d+) atk=(\d+) perms=(\d+)([^\]]*)\]")


def deck_of(job, side):
    # job name S11__<A deck>__<B deck>__NN  (also R14__/S10r__/AB__CH__ prefixes)
    parts = job.split("__")
    core = [p for p in parts if p not in ("AB", "CH") and not re.fullmatch(r"S\d+r?|R\d+|\d+|leafmana", p)]
    if len(core) < 2:
        return "?"
    return core[0] if side == "A" else core[1]


def main(dirs):
    rows = []
    for d in dirs:
        for f in sorted(glob.glob(os.path.join(d, "*_duel.json"))):
            try:
                g = json.load(open(f))
            except Exception:
                continue
            steps = g.get("steps", [])
            job = g.get("job", os.path.basename(f))
            begins = [i for i, s in enumerate(steps) if s.get("kind") == "TURN" and s.get("phase") == "BEGIN"]
            for bi, i in enumerate(begins):
                s = steps[i]
                y = s.get("actor")
                for w in s.get("why") or []:
                    m = DEV.search(w)
                    if not m or m.group(4) == y or m.group(6) == "lazy":
                        continue
                    x = m.group(4)
                    turns = [tuple(int(t[k]) for k in range(3)) + (t[3],) for t in TURN.findall(m.group(7))]
                    if not turns:
                        continue
                    j = begins[bi + 1] if bi + 1 < len(begins) else len(steps) - 1
                    l0 = s["boards"][x]["life"]
                    l1 = steps[j]["boards"][x]["life"]
                    combat = sum(st["action"].get("damage", 0) for st in steps[i:j]
                                 if st.get("kind") == "ATTACK" and st.get("actor") == y)
                    natk = 0
                    for st in steps[i:j]:
                        if st.get("kind") == "DECLARE_ATTACK" and st.get("actor") == y:
                            natk = max(natk, len(st["action"].get("attackers", [])))
                    perms = len(steps[j]["boards"][y]["battlefield"])
                    dmg = max(0, l0 - l1)
                    # X's creatures TAPPED at the forecast's snapshot (the previous TURN BEGIN = X's turn start, before
                    # X's untap): the forecast game keeps them tapped through every forecast turn (no top-level untap).
                    pb = steps[begins[bi - 1]] if bi >= 1 else s
                    xt = sum(1 for c in pb["boards"][x]["battlefield"] if c.get("isCreature") and c.get("tapped"))
                    xc = sum(1 for c in pb["boards"][x]["battlefield"] if c.get("isCreature"))
                    rows.append(dict(job=job, rnd=int(m.group(3)), x=deck_of(job, x), y=deck_of(job, y),
                                     life=l0, fc_burn=turns[0][0], fc_atk=turns[0][1], fc_perms=turns[0][2],
                                     fc_hits=turns[0][3].strip(), act_burn=max(0, dmg - combat), act_combat=combat,
                                     act_dmg=dmg, act_atk=natk, act_perms=perms, lethal=l1 <= 0 < l0, x_tapped=xt, x_creatures=xc))
    agg = defaultdict(lambda: defaultdict(float))
    for r in rows:
        a = agg[r["y"]]
        a["n"] += 1
        for k in ("fc_burn", "act_burn", "fc_atk", "act_atk", "fc_perms", "act_perms", "act_combat"):
            a[k] += r[k]
        a["lethal"] += r["lethal"]
        a["lethal_seen"] += r["lethal"] and r["fc_burn"] >= r["life"]
        a["under_burn"] += r["act_burn"] - r["fc_burn"] >= 4
        a["under_atk"] += r["act_atk"] - r["fc_atk"] >= 2
        a["under_perms"] += r["act_perms"] - r["fc_perms"] >= 2
        a["over_perms"] += r["fc_perms"] - r["act_perms"] >= 2
    print("forecast deck (Y) | n | burn fc/act | atk fc/act | perms fc/act | combat act | lethal (fc burn saw) |"
          " turns under-burn>=4 / under-atk>=2 / under-perms>=2 / over-perms>=2")
    for y, a in sorted(agg.items()):
        n = a["n"]
        print(f"{y:10s} | {int(n):4d} | {a['fc_burn']/n:5.2f}/{a['act_burn']/n:5.2f} | {a['fc_atk']/n:4.2f}/{a['act_atk']/n:4.2f}"
              f" | {a['fc_perms']/n:5.2f}/{a['act_perms']/n:5.2f} | {a['act_combat']/n:5.2f} |"
              f" {int(a['lethal'])} ({int(a['lethal_seen'])}) | {int(a['under_burn'])} / {int(a['under_atk'])} /"
              f" {int(a['under_perms'])} / {int(a['over_perms'])}")
    # by round bucket (early turns carry most of the forecast decisions)
    byr = defaultdict(lambda: defaultdict(float))
    for r in rows:
        k = (r["y"], min(r["rnd"], 6))
        b = byr[k]
        b["n"] += 1
        for kk in ("fc_burn", "act_burn", "fc_atk", "act_atk", "fc_perms", "act_perms"):
            b[kk] += r[kk]
    print("\nby forecast deck x round (6 = 6+): n burn fc/act atk fc/act perms fc/act")
    for (y, rnd), b in sorted(byr.items()):
        n = b["n"]
        print(f"{y:10s} r{rnd}: {int(n):3d}  {b['fc_burn']/n:4.1f}/{b['act_burn']/n:4.1f}  {b['fc_atk']/n:3.1f}/{b['act_atk']/n:3.1f}"
              f"  {b['fc_perms']/n:4.1f}/{b['act_perms']/n:4.1f}")
    print("\nX creatures tapped at the forecast snapshot (the forecast never untaps them): split of atk fc/act")
    sp = defaultdict(lambda: [0, 0.0, 0.0, 0.0, 0.0])
    for r in rows:
        if r["x_creatures"] == 0:
            continue
        k = (r["y"], "tapped>=1" if r["x_tapped"] >= 1 else "none-tapped")
        v = sp[k]
        v[0] += 1; v[1] += r["fc_atk"]; v[2] += r["act_atk"]; v[3] += r["fc_perms"]; v[4] += r["act_perms"]
    for k, v in sorted(sp.items()):
        n = v[0]
        print(f"{k[0]:10s} {k[1]:12s} n={n:4d} atk {v[1]/n:4.2f}/{v[2]/n:4.2f} (gap {(v[1]-v[2])/n:+.2f})  perms {v[3]/n:4.2f}/{v[4]/n:4.2f}")
    if os.environ.get("CENSUS_ROWS"):
        for r in rows:
            print(json.dumps(r))


if __name__ == "__main__":
    main(sys.argv[1:])
