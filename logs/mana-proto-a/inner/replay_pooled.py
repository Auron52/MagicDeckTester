#!/usr/bin/env python3
"""Replay single games of the pooled 4-cohort split-lists screen (build/scratch/mana-proto-a/lsplit-p100-pooled) on a
chosen binary, with that screen's global flags.
usage: replay_pooled.py <binary> <outdir> <arm>[,<arm>...] <Deck>:<seed>... [-e KEY=VAL ...]
  arm: original (every job A flag off, compound sidecar off, allowance off) | sidecar (allowance off) | pNN
Print-only; 2 threads; MTG_RSS_CAP_GB=12."""
import json, os, subprocess, sys
from pathlib import Path
S = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/lsplit-p100-pooled')
SRC = Path(__file__).resolve().parents[3]
A_FLAGS = ('MTG_MANA_SOLVER_AUGMENT', 'MTG_MANA_PLAN_CERT', 'MTG_MANA_IDEAL_ORDER', 'MTG_MANA_NATIVE_TAIL',
           'MTG_AUGMENT_NONBINDING_BOUND', 'MTG_AUGMENT_NO_PLAN_PRICE', 'MTG_AUGMENT_LAZY_CAND_RESET')
args = sys.argv[1:]
extra = {}
while '-e' in args:
    i = args.index('-e'); k, v = args[i + 1].split('=', 1); extra[k] = v; del args[i:i + 2]
binary, out, arms = Path(args[0]), Path(args[1]), args[2].split(',')
games = [(g.split(':')[0], int(g.split(':')[1])) for g in args[3:]]
meta = json.loads((S / 'meta.json').read_text())
jobs = json.loads((S / 'manifest.json').read_text())['jobs']
for arm in arms:
    d = out / arm
    d.mkdir(parents=True, exist_ok=True)
    js = []
    for deck, seed in games:
        src = [j for j in jobs if '__trial__' in j['name'] and f'__trial__{deck}_' in j['name']
               and j['seed'] <= seed < j['seed'] + j['games']]
        assert len(src) == 1, (deck, seed, [j['name'] for j in src])
        j = dict(src[0], name=f"{deck}_{seed}", seed=seed, game_index=seed, games=1)
        if arm == 'original':
            j['flags'] = {**j['flags'], **{k: False for k in A_FLAGS}}
        js.append(j)
    (d / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': js}, indent=2))
    env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
    env.update(meta['flags'])
    env['MTG_RSS_CAP_GB'] = '12'
    side = '0' if arm == 'original' else '1'
    for k in ('MTG_MANA_COMPOUND_EARLY', 'MTG_MANA_COMPOUND_SIDECAR', 'MTG_MANA_COMPOUND_NOW_ONLY'):
        env[k] = side
    env['MTG_AUG_ALLOWANCE'] = '1' if arm.startswith('p') else '0'
    if arm.startswith('p'):
        env['MTG_AUG_ALLOWANCE_PCT'] = arm[1:]
    env.update(extra)
    with (d / 'batch.out').open('w') as so, (d / 'batch.err').open('w') as se:
        rc = subprocess.call([str(binary), '--batch', str(d / 'manifest.json'), '--threads', '2',
                              '--game-log-dir', str(d / 'wins')], cwd=SRC, env=env, stdout=so, stderr=se)
    for j in js:
        n = j['name']
        w = (d / 'wins' / f'{n}.wins').read_text().split()
        u = (d / 'wins' / f'{n}.units').read_text().split()
        al = [ln for ln in (d / 'batch.err').read_text().splitlines() if ln.startswith(f'[aug-allow] job={n} ')]
        print(arm, n, 'rc', rc, 'wt', w[1], w[2], 'units', u[1], al[0].split(' ', 3)[3] if al else '', flush=True)
