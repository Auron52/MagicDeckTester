#!/usr/bin/env python3
"""Replay chosen fresh-1543000 allowance games at play settings for several MTG_AUG_ALLOWANCE_PCT values (and off)."""

import json
import os
import subprocess
import sys
from pathlib import Path

SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-m2')
BINARY = SOURCE / 'build/Release/mtg'
RUN = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/allowance-p50-fresh1543000')
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/allowance-pct-probe')
GAMES = [('AccomplishedAlchemist', 1543088), ('EldraziDisplacerFlicker', 1543574)]


def main(arms):
    meta = json.loads((RUN / 'meta.json').read_text())
    src_jobs = json.loads((RUN / 'manifest.json').read_text())['jobs']
    for arm in arms:
        out = OUT / f'p{arm}'
        out.mkdir(parents=True, exist_ok=True)
        jobs = []
        for deck, seed in GAMES:
            src = [j for j in src_jobs if j['name'].startswith(f'trial__{deck}_alpha_bloom_c')
                   and j['seed'] <= seed < j['seed'] + j['games']]
            assert len(src) == 1
            job = dict(src[0])
            job['name'] = f"{job['name']}_{seed}"
            job['seed'] = job['game_index'] = seed
            job['games'] = 1
            jobs.append(job)
        (out / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2))
        env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
        env.update(meta['flags'])
        if arm == 'off':
            env['MTG_AUG_ALLOWANCE'] = '0'
        else:
            env['MTG_AUG_ALLOWANCE_PCT'] = arm
        with (out / 'batch.out').open('w') as so, (out / 'batch.err').open('w') as se:
            rc = subprocess.call([str(BINARY), '--batch', str(out / 'manifest.json'), '--threads', '2',
                                  '--game-log-dir', str(out / 'wins')], cwd=SOURCE, env=env, stdout=so, stderr=se)
        assert rc == 0, arm
        for w in sorted((out / 'wins').glob('*.wins')):
            print(arm, w.stem, w.read_text().strip(), flush=True)


if __name__ == '__main__':
    main(sys.argv[1:])
