#!/usr/bin/env python3
"""Compare a slim-sidecar focused run against the fe300fd68 focused reference, game by game.

usage: compare-slim-focused.py <label>   (reads build/scratch/mana-proto-a/pure-sidecar-focused-<label>/result.json)
Exit 0 only if every game of every arm matches in win turn, digest and units.
"""

import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REF = HERE / 'pure_sidecar_focused/result.json'
NEW = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a') / f'pure-sidecar-focused-{sys.argv[1]}' / 'result.json'

ref = json.loads(REF.read_text())
new = json.loads(NEW.read_text())
print(f"reference {ref['source_commit'][:9]} tree {ref['source_tree'][:12]}")
print(f"candidate {new['source_commit'][:9]} tree {new['source_tree'][:12]}  binary {new['binary']}")
assert ref['flags'] == new['flags'], 'flag sets differ'
ok = True
for arm, rrows in ref['arms'].items():
    nrows = new['arms'][arm]
    assert set(rrows) == set(nrows), (arm, set(rrows) ^ set(nrows))
    same = 0
    for name in sorted(rrows):
        r, n = rrows[name], nrows[name]
        if (r['wt'], r['digest'], r['units']) == (n['wt'], n['digest'], n['units']):
            same += 1
        else:
            ok = False
            print(f"  DIFF {arm} {name}: ref wt={r['wt']} {r['digest']} u={r['units']}"
                  f"  new wt={n['wt']} {n['digest']} u={n['units']}")
    ru = sum(r['units'] for r in rrows.values())
    nu = sum(r['units'] for r in nrows.values())
    print(f"{arm:8s} {same}/{len(rrows)} exact (wt+digest+units)  units ref={ru:,} new={nu:,}")
print('PASS' if ok else 'FAIL')
sys.exit(0 if ok else 1)
