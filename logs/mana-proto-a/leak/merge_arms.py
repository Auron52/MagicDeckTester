#!/usr/bin/env python3
"""Fill an allow-only focused result with the original/off/sidecar arms of another label (same binary semantics:
those arms run with the allowance off, where the sub-flags are inert).  usage: merge_arms.py <label> <donor label>"""
import json, sys
from pathlib import Path
S = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/allowance')
p = S / f'focused-{sys.argv[1]}' / 'result.json'
r = json.loads(p.read_text()); d = json.loads((S / f'focused-{sys.argv[2]}' / 'result.json').read_text())
for a in ('original', 'off', 'sidecar'):
    r['arms'].setdefault(a, d['arms'][a])
r['merged_from'] = sys.argv[2]
p.write_text(json.dumps(r, indent=2) + '\n')
