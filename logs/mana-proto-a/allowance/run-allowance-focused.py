#!/usr/bin/env python3
"""Focused gate for the augment allowance (MTG_AUG_ALLOWANCE; branch wip/mana-proto-a-allowance-20261217).

The slim sidecar's 45-game focused set (ten controls, Blood Sun 1541874, the 34 fresh A-earlier games) plus the
held-out Bruna 1543641 loss, one game each, on ONE binary with the slim published flags. Arms (one batch each):
  original  - every job's A flags off (the original engine)
  off       - prior A, compound sidecar off, allowance off   (gate 1: must equal slim_focused/off)
  sidecar   - prior A + slim sidecar, allowance off          (gate 1: must equal slim_focused/sidecar)
  allow     - prior A + slim sidecar + MTG_AUG_ALLOWANCE=1   (gate 2)
usage: run-allowance-focused.py <out-label> [binary]    env: AF_ARMS (default all four), AF_THREADS (2), AF_EXTRA
(space-separated KEY=VAL added to the allow arm only).
"""

import datetime
import hashlib
import json
import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SOURCE = HERE.parents[2]
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/allowance')
REF = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/bpcomp1057-depth-guard/'
           'narrow-slotbound-followup-complete/slim_focused')
BRUNA = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/bruna1543641-trace/trial.json')
A_FLAGS = ('MTG_MANA_SOLVER_AUGMENT', 'MTG_MANA_PLAN_CERT', 'MTG_MANA_IDEAL_ORDER', 'MTG_MANA_NATIVE_TAIL',
           'MTG_AUGMENT_NONBINDING_BOUND', 'MTG_AUGMENT_NO_PLAN_PRICE', 'MTG_AUGMENT_LAZY_CAND_RESET')


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    label = sys.argv[1]
    binary = Path(sys.argv[2]) if len(sys.argv) > 2 else SOURCE / 'build/Release/mtg'
    out = SCRATCH / f'focused-{label}'
    assert not out.exists(), out
    ref = json.loads((REF / 'result.json').read_text())
    jobs = json.loads((REF / 'manifest.json').read_text())['jobs']
    assert len(jobs) == 45
    bruna = json.loads(BRUNA.read_text())['jobs'][0]
    bruna = dict(bruna, name='heldout__Bruna_1543641')
    jobs = jobs + [bruna]
    for j in jobs:
        assert all(j['flags'].get(k) is True for k in A_FLAGS), j['name']
    orig_jobs = []
    for j in jobs:
        f = dict(j['flags'])
        for k in A_FLAGS:
            f[k] = False
        orig_jobs.append(dict(j, flags=f))
    out.mkdir(parents=True)
    (out / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    (out / 'manifest-original.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': orig_jobs}, indent=2) + '\n')
    threads = int(os.environ.get('AF_THREADS', '2'))
    extra = dict(kv.split('=', 1) for kv in os.environ.get('AF_EXTRA', '').split())
    meta = {'started_utc': now(),
            'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'source_tree': subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip(),
            'src_dirty': bool(subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=SOURCE).strip()),
            'binary': str(binary), 'binary_sha256': sha(binary), 'threads': threads, 'flags': ref['flags'],
            'allow_extra': extra, 'arms': {}}
    arms = os.environ.get('AF_ARMS', 'original,off,sidecar,allow').split(',')
    for arm_name in arms:
        arm = out / arm_name
        arm.mkdir()
        env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
        env.update(ref['flags'])
        env['MTG_RSS_CAP_GB'] = os.environ.get('MTG_RSS_CAP_GB', '12')
        env['MTG_AUG_ALLOWANCE_LOG'] = '1'
        side = '0' if arm_name in ('original', 'off') else '1'
        for k in ('MTG_MANA_COMPOUND_EARLY', 'MTG_MANA_COMPOUND_SIDECAR', 'MTG_MANA_COMPOUND_NOW_ONLY'):
            env[k] = side
        env['MTG_AUG_ALLOWANCE'] = '1' if arm_name == 'allow' else '0'
        if arm_name == 'allow':
            env.update(extra)
        man = out / ('manifest-original.json' if arm_name == 'original' else 'manifest.json')
        t0 = now()
        with (arm / 'batch.out').open('w') as so, (arm / 'batch.err').open('w') as se:
            rc = subprocess.run([str(binary), '--batch', str(man), '--threads', str(threads),
                                 '--game-log-dir', str(arm / 'wins')], cwd=SOURCE, env=env, stdout=so, stderr=se).returncode
        assert rc == 0, (arm_name, rc)
        cpu = {}
        for line in (arm / 'batch.out').read_text().splitlines():
            if ': played=' in line and ' cpu=' in line:
                name = line.split(':', 1)[0]
                cpu[name] = int(line.rsplit(' cpu=', 1)[1].split()[0])
        allow = {}
        for line in (arm / 'batch.err').read_text().splitlines():
            if line.startswith('[aug-allow] '):
                f = dict(x.split('=', 1) for x in line.split()[1:])
                allow[f['job']] = {k: int(f[k]) for k in ('units', 'allow', 'base', 'scopes', 'refused')}
        rows = {}
        for j in jobs:
            s, wt, dg = (arm / 'wins' / (j['name'] + '.wins')).read_text().split()
            us, units = (arm / 'wins' / (j['name'] + '.units')).read_text().split()
            assert int(s) == int(us) == j['seed']
            a = allow.get(j['name'], {})
            rows[j['name']] = {'seed': j['seed'], 'wt': int(wt), 'digest': dg, 'units': int(units),
                               'allow': a.get('allow', 0), 'base': a.get('base', int(units)),
                               'scopes': a.get('scopes', 0), 'refused': a.get('refused', 0),
                               'cpu_ms': cpu.get(j['name'])}
        meta['arms'][arm_name] = {'started_utc': t0, 'finished_utc': now(), 'rows': rows}
        print(arm_name, 'done', flush=True)
    meta['finished_utc'] = now()
    (out / 'result.json').write_text(json.dumps(meta, indent=2) + '\n')
    (out / 'DONE').write_text('done\n')


if __name__ == '__main__':
    main()
