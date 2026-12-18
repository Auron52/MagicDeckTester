#!/usr/bin/env python3
"""Replay chosen fresh-1543000 games, original (old__) / slim A (trial__, allowance off) / allowance (trial__, on).

usage: run_arms.py <binary> <outdir> <arm>[,<arm>...] [GAME ...] [-e KEY=VAL ...]
  arm: old | slim | pNN (allowance on at NN%)
  GAME: Deck:seed (default the AA 1543088 / EDF 1543574 / Bruna 1543641 trio)
Env: the archived allowance-p50 fresh run's global flags (meta.json), plus -e extras. Print-only.
"""
import json, os, subprocess, sys
from pathlib import Path

S = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
ALLOW = Path(os.environ['RA_ALLOW']) if os.environ.get('RA_ALLOW') else S / 'allowance-p50-fresh1543000'
SLIM = Path(os.environ['RA_SLIM']) if os.environ.get('RA_SLIM') else S / 'slim-sidecar-fresh1543000'
SRC = Path(os.environ.get('RA_SRC') or Path(__file__).resolve().parents[3])  # this tree (data identical to the leak tree's)
DEFAULT = [('AccomplishedAlchemist', 1543088), ('EldraziDisplacerFlicker', 1543574), ('Bruna', 1543641)]


def pick(jobs, prefix, deck, seed):
    src = [j for j in jobs if j['name'].startswith(f'{prefix}__{deck}') and j['seed'] <= seed < j['seed'] + j['games']]
    assert len(src) == 1, (prefix, deck, seed, [j['name'] for j in src])
    job = dict(src[0])
    job['name'] = f"{job['name']}_{seed}"
    job['seed'] = job['game_index'] = seed
    job['games'] = 1
    return job


def main():
    args = sys.argv[1:]
    extra = {}
    while '-e' in args:
        i = args.index('-e'); k, v = args[i + 1].split('=', 1); extra[k] = v; del args[i:i + 2]
    binary, out, arms = Path(args[0]), Path(args[1]), args[2].split(',')
    games = [(g.split(':')[0], int(g.split(':')[1])) for g in args[3:]] or DEFAULT
    meta = json.loads((ALLOW / 'meta.json').read_text())
    tjobs = json.loads((ALLOW / 'manifest.json').read_text())['jobs']
    ojobs = json.loads((SLIM / 'manifest.json').read_text())['jobs']
    for arm in arms:
        d = out / arm
        d.mkdir(parents=True, exist_ok=True)
        jobs = [pick(ojobs if arm == 'old' else tjobs, 'old' if arm == 'old' else 'trial', dk, sd) for dk, sd in games]
        (d / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2))
        env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
        env.update(meta['flags'])
        env['MTG_AUG_ALLOWANCE_LOG'] = '1'
        if arm == 'slim':
            env['MTG_AUG_ALLOWANCE'] = '0'
        elif arm.startswith('p'):
            env['MTG_AUG_ALLOWANCE'] = '1'; env['MTG_AUG_ALLOWANCE_PCT'] = arm[1:]
        env.update(extra)
        with (d / 'batch.out').open('w') as so, (d / 'batch.err').open('w') as se:
            rc = subprocess.call([str(binary), '--batch', str(d / 'manifest.json'), '--threads', '2',
                                  '--game-log-dir', str(d / 'wins')], cwd=SRC, env=env, stdout=so, stderr=se)
        print(arm, 'rc', rc, flush=True)
        for w in sorted((d / 'wins').glob('*.wins')):
            u = w.with_suffix('.units')
            print(arm, w.stem, w.read_text().strip(), u.read_text().strip() if u.exists() else '', flush=True)
        for ln in (d / 'batch.err').read_text().splitlines():
            if ln.startswith('[aug-allow]'):
                print(arm, ln, flush=True)


if __name__ == '__main__':
    main()
