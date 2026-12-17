#!/usr/bin/env python3
"""Probe early nested breakpoint candidates with the existing depth lever."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-bp-wave-balanced-20261216')
ROOT = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
FRESH = ROOT / 'bp-wave-balanced-positive-fresh1542000-complete'
HYDRAS = ROOT / 'bp-wave-balanced-positive-hydras1541284-pgo-complete'
GOBLINS = ROOT / 'bp-wave-balanced-positive-goblins1526322-complete'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-depth2-focused')
BINARY = SOURCE / 'build/PGO/mtg'
TREE = 'b686d64021ee8da4d445dd80f13f443af61205f5'
TARGETS = [('Hydras', 1541284), ('StorageLands', 1542271),
           ('StorageLands', 1542473), ('BloodSun', 1542373), ('Goblins', 1526322),
           ('EldraziDisplacerFlicker', 1542488), ('Elves', 1542919)]


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=SOURCE).strip()
    assert (SOURCE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
    fm = json.loads((FRESH / 'meta.json').read_text())
    assert fm['binary_sha256'] == sha256(BINARY)
    source_jobs = [j for p in (FRESH, HYDRAS, GOBLINS)
                   for j in json.loads((p / 'manifest.json').read_text())['jobs']]
    jobs = []
    for deck, seed in TARGETS:
        matches = [j for j in source_jobs if j['name'].startswith(f'trial__{deck}_')
                   and j['seed'] <= seed < j['seed'] + j['games']]
        assert len(matches) == 1, (deck, seed, len(matches))
        job = dict(matches[0])
        job['seed'] = job['game_index'] = seed
        job['games'] = 1
        jobs.append(job)
    OUT.mkdir(parents=True)
    flags = dict(fm['flags'])
    flags['MTG_BP_WAVE_RESERVE_PCT'] = '0'
    flags['MTG_RSS_CAP_GB'] = '12'
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_tree': TREE,
            'source_commit': fm['source_commit'], 'binary_sha256': sha256(BINARY),
            'fresh_manifest_sha256': sha256(FRESH / 'manifest.json'),
            'hydras_manifest_sha256': sha256(HYDRAS / 'manifest.json'),
            'goblins_manifest_sha256': sha256(GOBLINS / 'manifest.json'),
            'runner_sha256': sha256(Path(__file__)), 'flags': flags,
            'workers': 2, 'targets': TARGETS}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    for label, depth in [('depth1', '1'), ('depth2', '2')]:
        group = OUT / label
        group.mkdir()
        arm_jobs = []
        for source in jobs:
            job = dict(source)
            job['name'] = f"{label}__{source['name'].split('__', 1)[1]}_{job['seed']}"
            arm_jobs.append(job)
        manifest = group / 'manifest.json'
        manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': arm_jobs}, indent=2) + '\n')
        env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
        env.update(flags)
        env['MTG_BP_DEPTH'] = depth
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
