#!/usr/bin/env python3
"""losses.jsonl: replace the engine's sticky own-death sentinel (dmgev::kLostLife = -(1<<28), DamageEvents.h) by life 0,
removing the excess from the damage bucket that carried it. Usage: fix_sentinel.py in.jsonl out.jsonl"""
import json, sys
K = 1 << 28
n = 0
with open(sys.argv[2], "w") as out:
    for l in open(sys.argv[1]):
        r = json.loads(l)
        if r.get("final_life", 0) <= -K // 2:
            excess = -r["final_life"]
            for k, v in r["dmg"].items():
                if v >= K // 2:
                    r["dmg"][k] = v - excess
            r["final_life"] = 0
            r["sentinel_fixed"] = True
            n += 1
        out.write(json.dumps(r) + "\n")
print("fixed", n, file=sys.stderr)
