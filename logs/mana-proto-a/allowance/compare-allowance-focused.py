#!/usr/bin/env python3
"""Judge a run-allowance-focused.py result.  usage: compare-allowance-focused.py <label>
Gate 1: off/sidecar arms equal the slim reference (wt+digest+units) on the 45 games.
Gate 2: allow arm -- Bruna 1543641 T5; 34/34 gains keep their win turn; controls keep the sidecar arm's turn.
Then base-unit drift vs original, and units/CPU totals.
"""
import json
import sys
from pathlib import Path

SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/allowance')
REF = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/bpcomp1057-depth-guard/'
           'narrow-slotbound-followup-complete/slim_focused/result.json')
res = json.loads((SCRATCH / f'focused-{sys.argv[1]}' / 'result.json').read_text())
ref = json.loads(REF.read_text())['arms']
arms = {k: v['rows'] for k, v in res['arms'].items()}
print(f"tree {res['source_tree'][:12]} dirty={res['src_dirty']} binary {res['binary_sha256'][:12]} extra={res['allow_extra']}")
ok = True
for a in ('off', 'sidecar'):
    if a not in arms:
        continue
    same = sum((arms[a][n]['wt'], arms[a][n]['digest'], arms[a][n]['units']) == (r['wt'], r['digest'], r['units'])
               for n, r in ref[a].items())
    print(f"gate1 {a}: {same}/45 exact vs slim")
    ok &= same == 45
b = 'heldout__Bruna_1543641'
for a in arms:
    r = arms[a][b]
    print(f"  {a:8s} Bruna 1543641 T{r['wt']} {r['digest']} units={r['units']} base={r['base']} allow={r['allow']}")
if 'allow' in arms:
    al, sc = arms['allow'], arms.get('sidecar') or {n: dict(r) for n, r in ref['sidecar'].items()}
    g2 = al[b]['wt'] == 5
    gains = [n for n in ref['sidecar'] if n.startswith('gain__')]
    kept = [n for n in gains if al[n]['wt'] == ref['sidecar'][n]['wt']]
    dkept = [n for n in gains if al[n]['digest'] == ref['sidecar'][n]['digest']]
    print(f"gate2 Bruna T5: {g2};  gains kept turn {len(kept)}/{len(gains)}, digest {len(dkept)}/{len(gains)}")
    for n in gains:
        if n not in kept:
            print(f"   LOST {n}: allow T{al[n]['wt']} vs sidecar T{ref['sidecar'][n]['wt']}")
    for n in sorted(ref['sidecar']):
        if n.startswith('gain__'):
            continue
        r = ref['sidecar'][n]
        flag = '' if al[n]['wt'] == r['wt'] else '  <-- CHANGED'
        print(f"   control {n}: sidecar T{r['wt']} allow T{al[n]['wt']}{flag}")
        g2 &= al[n]['wt'] <= r['wt']
    g2 &= len(kept) == len(gains)
    print('GATE2', 'PASS' if g2 else 'FAIL')
if 'original' in arms and 'allow' in arms and 'sidecar' in arms:
    o, s, a = arms['original'], arms['sidecar'], arms['allow']
    closer = farther = same = exact = 0
    print('\nper game: original units | sidecar units (A total) | allow base (allow side)  -> |drift| sidecar vs allow')
    for n in sorted(o):
        ds = abs(s[n]['units'] - o[n]['units'])
        da = abs(a[n]['base'] - o[n]['units'])
        exact += a[n]['base'] == o[n]['units']
        if da < ds:
            closer += 1
        elif da > ds:
            farther += 1
        else:
            same += 1
        print(f"  {n:58s} {o[n]['units']:8d} | {s[n]['units']:8d} | {a[n]['base']:8d} ({a[n]['allow']:6d}) "
              f"T{o[n]['wt']}/{s[n]['wt']}/{a[n]['wt']}  {ds:6d} -> {da:6d}")
    print(f"base drift vs original: closer {closer}, farther {farther}, same {same}, exact {exact} of {len(o)}")
    tot = lambda arm, k: sum(r[k] or 0 for r in arm.values())
    for nm, arm in (('original', o), ('off', arms.get('off')), ('sidecar', s), ('allow', a)):
        if arm is None:
            continue
        print(f"  {nm:8s} units={tot(arm,'units'):>10,} base={tot(arm,'base'):>10,} allow={tot(arm,'allow'):>8,} "
              f"cpu_ms={tot(arm,'cpu_ms'):>8,} scopes={tot(arm,'scopes'):,} refused={tot(arm,'refused'):,}")
    print('sum |base - original|: sidecar', sum(abs(s[n]['units'] - o[n]['units']) for n in o),
          ' allow', sum(abs(a[n]['base'] - o[n]['units']) for n in o))
print('GATE1', 'PASS' if ok else 'FAIL')
