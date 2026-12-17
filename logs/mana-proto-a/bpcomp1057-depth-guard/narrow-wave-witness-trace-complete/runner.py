#!/usr/bin/env python3
"""Separate each reserve/wave trace so its node records have a known seed."""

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
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-wave-witness-trace-separate')
BINARY = SOURCE / 'build/PGO/mtg'
TREE = 'b686d64021ee8da4d445dd80f13f443af61205f5'
TARGETS = [('Hydras', 1541284), ('StorageLands', 1542271), ('BloodSun', 1542373)]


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
    source_jobs = [j for p in (FRESH, HYDRAS)
                   for j in json.loads((p / 'manifest.json').read_text())['jobs']]
    flags = dict(fm['flags'])
    flags['MTG_RSS_CAP_GB'] = '12'
    flags['MTG_FSW_WAVE_WIN_UNITS'] = '1'
    flags['MTG_FSW_TURN'] = '6'
    flags['MTG_BP_WAVE_RESERVE_TRACE'] = '1'
    OUT.mkdir(parents=True)
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_tree': TREE,
            'source_commit': fm['source_commit'], 'binary_sha256': sha256(BINARY),
            'fresh_manifest_sha256': sha256(FRESH / 'manifest.json'),
            'hydras_manifest_sha256': sha256(HYDRAS / 'manifest.json'),
            'runner_sha256': sha256(Path(__file__)), 'flags': flags,
            'workers': 1, 'targets': TARGETS}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    for deck, seed in TARGETS:
        matches = [j for j in source_jobs if j['name'].startswith(f'trial__{deck}_alpha_bloom_c')
                   and j['seed'] <= seed < j['seed'] + j['games']]
        assert len(matches) == 1, (deck, seed)
        job = dict(matches[0])
        job['name'] = f'trace__{deck}_{seed}'
        job['seed'] = job['game_index'] = seed
        job['games'] = 1
        group = OUT / f'{deck}_{seed}'
        group.mkdir()
        manifest = group / 'manifest.json'
        manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': [job]}, indent=2) + '\n')
        env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
        env.update(flags)
        cmd = [str(BINARY), '--batch', str(manifest), '--threads', '1',
               '--game-log-dir', str(group / 'wins')]
        with (group / 'batch.out').open('w') as stdout, (group / 'batch.err').open('w') as stderr:
            engine = subprocess.Popen(cmd, cwd=SOURCE, env=env, stdout=stdout, stderr=stderr)
            meta[f'{deck}_{seed}_pid'] = engine.pid
            (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
            rc = engine.wait()
        meta[f'{deck}_{seed}_exit'] = rc
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        assert rc == 0, (deck, seed, rc)
        print(deck, seed, 'done', flush=True)
    meta['status'] = 'ENGINE_COMPLETE'
    meta['finished_utc'] = now()
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')


if __name__ == '__main__':
    main()
