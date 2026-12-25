#!/usr/bin/env python3
"""Arm P walked to the END of the game (no stop at the turn boundary) for given (ref, turn) cases: does a lasting
payment difference (a depleted storage land, a cracked fetch) cost a later turn? usage: run_to_end.py <ref>:<turn> ..."""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import measure
os.chdir(measure.ROOT)
measure.load_module()
for arg in sys.argv[1:]:
    path, t = arg.rsplit(":", 1)
    h = measure.walk(path, False, False)
    p = measure.walk(path, False, False, drop=int(t))
    print(json.dumps({"case": arg, "H": [h["kind"], h["terminal"]], "P": [p["kind"], p["terminal"], p["detail"][:300]]}))
