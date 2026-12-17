#!/usr/bin/env python3
"""Digest smoke for the behavior-neutral FSLineWin wave scorer extraction."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-wave-stream-20261217')
ROOT = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
PROBE = ROOT / 'narrow-depth2-probe-complete/focused/depth1/manifest.json'
FRESH = ROOT / 'bp-wave-balanced-positive-fresh1542000-complete'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-wave-extraction-smoke')
BINARY = SOURCE / 'build/Release/mtg'
TREE = '16e7350c898c33d3bdc0e243f46e83a6853c006f'
RESERVE_TARGETS = {('Hydras', 1541284), ('StorageLands', 1542271),
                   ('BloodSun', 1542373), ('Goblins', 1526322)}


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def deck_of(job):
    stem = job['name'].split('__', 1)[1]
    return stem.split('_alpha_bloom_c', 1)[0] if '_alpha_bloom_c' in stem else 'Goblins'


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=SOURCE).strip()
    source_jobs = json.loads(PROBE.read_text())['jobs']
    assert len(source_jobs) == 7
    fm = json.loads((FRESH / 'meta.json').read_text())
    flags = dict(fm['flags'])
    flags['MTG_RSS_CAP_GB'] = '12'
    flags['MTG_BP_DEPTH'] = '1'
    OUT.mkdir(parents=True)
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_tree': TREE,
            'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'binary_sha256': sha256(BINARY), 'source_manifest_sha256': sha256(PROBE),
            'fresh_meta_sha256': sha256(FRESH / 'meta.json'),
            'runner_sha256': sha256(Path(__file__)), 'flags': flags, 'workers': 2}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    for label, pct in [('reserve0', '0'), ('reserve10', '10')]:
        group = OUT / label
        group.mkdir()
        selected = source_jobs if pct == '0' else [j for j in source_jobs
                                                  if (deck_of(j), j['seed']) in RESERVE_TARGETS]
        assert len(selected) == (7 if pct == '0' else 4)
        jobs = []
        for source in selected:
            job = dict(source)
            job['name'] = f"{label}__{source['name'].split('__', 1)[1]}"
            jobs.append(job)
        manifest = group / 'manifest.json'
        manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
        env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
        env.update(flags)
        env['MTG_BP_WAVE_RESERVE_PCT'] = pct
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
