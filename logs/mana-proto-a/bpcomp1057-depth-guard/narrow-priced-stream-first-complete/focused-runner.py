#!/usr/bin/env python3
"""Bounded original/A control for the first same-node priced stream."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-narrow-20261217')
ROOT = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
FRESH = ROOT / 'bp-wave-balanced-positive-fresh1542000-complete'
HYDRAS = ROOT / 'bp-wave-balanced-positive-hydras1541284-pgo-complete'
GOBLINS = ROOT / 'bp-wave-balanced-positive-goblins1526322-complete'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-priced-stream-focused')
BINARY = SOURCE / 'build/Release/mtg'
TREE = '0efb95cf62027ebe0f631d340ad0cfea08e9778c'
TARGETS = [('StorageLands', 1542271), ('StorageLands', 1542473),
           ('Hydras', 1541284), ('Goblins', 1526322),
           ('EldraziDisplacerFlicker', 1542488), ('Elves', 1542919)]


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def source_job(deck, seed):
    paths = [FRESH, HYDRAS, GOBLINS]
    jobs = [job for p in paths for job in json.loads((p / 'manifest.json').read_text())['jobs']
            if job['name'].startswith(f'trial__{deck}_')
            and job['seed'] <= seed < job['seed'] + job['games']]
    # The fresh pool owns its seeds; the other two controls own one seed each.
    assert len(jobs) == 1, (deck, seed, len(jobs))
    job = dict(jobs[0])
    job['seed'] = job['game_index'] = seed
    job['games'] = 1
    return job


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=SOURCE).strip(), 'commit source first'
    fresh_meta = json.loads((FRESH / 'meta.json').read_text())
    assert BINARY.is_file()
    jobs = [source_job(deck, seed) for deck, seed in TARGETS]
    for job in jobs:
        assert job['flags'].get('MTG_MANA_SOLVER_AUGMENT') is True
    OUT.mkdir(parents=True)
    flags = dict(fresh_meta['flags'])
    flags['MTG_BP_WAVE_RESERVE_PCT'] = '0'  # this ancestor has no reserve implementation
    flags['MTG_RSS_CAP_GB'] = '12'            # two-core small lane, same in both arms
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_tree': TREE,
            'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'binary_sha256': sha256(BINARY), 'fresh_manifest_sha256': sha256(FRESH / 'manifest.json'),
            'hydras_manifest_sha256': sha256(HYDRAS / 'manifest.json'),
            'goblins_manifest_sha256': sha256(GOBLINS / 'manifest.json'),
            'runner_sha256': sha256(Path(__file__)), 'workers': 2, 'targets': TARGETS,
            'flags': flags}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    for label, lever in [('base', '0'), ('stream', '1')]:
        group = OUT / label
        group.mkdir()
        arm_jobs = []
        for job in jobs:
            item = dict(job)
            item['name'] = f"{label}__{job['name'].split('__', 1)[1]}_{job['game_index']}"
            arm_jobs.append(item)
        manifest = group / 'manifest.json'
        manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': arm_jobs}, indent=2) + '\n')
        env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
        env.update(flags)
        env['MTG_MANA_PRICED_STREAM'] = lever
        cmd = [str(BINARY), '--batch', str(manifest), '--threads', '2',
               '--game-log-dir', str(group / 'wins')]
        with (group / 'batch.out').open('w') as stdout, (group / 'batch.err').open('w') as stderr:
            engine = subprocess.Popen(cmd, cwd=SOURCE, env=env, stdout=stdout, stderr=stderr)
            meta[label + '_pid'] = engine.pid
            (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
            print(label, 'pid', engine.pid, flush=True)
            rc = engine.wait()
        meta[label + '_exit'] = rc
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        assert rc == 0, (label, rc)
    meta['status'] = 'ENGINE_COMPLETE'
    meta['finished_utc'] = now()
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('complete', flush=True)


if __name__ == '__main__':
    main()
