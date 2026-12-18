#!/usr/bin/env python3
"""Drift summary for a focused allowance run: per game, base (allow arm) vs the original arm's units.
usage: drift.py <focused label> [<ref label>]   Gate 1 (off/sidecar/original vs ref, default m2p50) is printed too.
'same' = the allow arm ends at the original's win turn AND digest (A did not change the game)."""
import json, sys
from pathlib import Path
S = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/allowance')
r = json.loads((S / f'focused-{sys.argv[1]}' / 'result.json').read_text())['arms']
ref = json.loads((S / f'focused-{sys.argv[2] if len(sys.argv) > 2 else "m2p50"}' / 'result.json').read_text())['arms']
for arm in ('original', 'off', 'sidecar'):
    if arm in r and arm in ref:
        bad = [n for n in ref[arm]['rows'] if {k: v for k, v in r[arm]['rows'][n].items() if k != 'cpu_ms'}
               != {k: v for k, v in ref[arm]['rows'][n].items() if k != 'cpu_ms'}]
        print(f'gate1 {arm}: {len(ref[arm]["rows"]) - len(bad)}/{len(ref[arm]["rows"])} identical', bad[:5])
o, a = r['original']['rows'], r['allow']['rows']
tot = same_n = exact = 0
rows = []
for n in o:
    same = a[n]['wt'] == o[n]['wt'] and a[n]['digest'] == o[n]['digest']
    d = a[n]['base'] - o[n]['units']
    rows.append((n, same, o[n]['wt'], a[n]['wt'], o[n]['units'], a[n]['base'], a[n]['allow'], d))
    if same:
        same_n += 1; tot += abs(d); exact += d == 0
print(f'same-result games {same_n}/{len(o)}: exact {exact}, sum|base-original| = {tot}')
for n, same, ow, aw, ou, ab, al, d in rows:
    if d != 0 or not same:
        print(f'  {"SAME" if same else "DIFF"} {n}: wt {ow}->{aw} orig {ou} base {ab} allow {al} d={d:+d}')
