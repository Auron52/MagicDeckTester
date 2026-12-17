#!/usr/bin/env python3
"""Same-binary A gain preservation sweep for the first priced stream."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-narrow-20261217')
FRESH = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-fresh1542000-complete'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-priced-stream-gains')
BINARY = SOURCE / 'build/Release/mtg'
TREE = '0efb95cf62027ebe0f631d340ad0cfea08e9778c'


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def jobs_for(rows, source_jobs, label):
    jobs = []
    for row in rows:
        deck, seed = row['deck'], row['seed']
        matches = [job for job in source_jobs
                   if job['name'].startswith(f'trial__{deck}_alpha_bloom_c')
                   and job['seed'] <= seed < job['seed'] + job['games']]
        assert len(matches) == 1, row
        job = dict(matches[0])
        job['name'] = f"{label}__{job['name'].split('__', 1)[1]}_{seed}"
        job['seed'] = job['game_index'] = seed
        job['games'] = 1
        jobs.append(job)
    assert len(jobs) == 34 and len({job['name'] for job in jobs}) == 34
    return jobs


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=SOURCE).strip()
    assert BINARY.is_file()
    fresh_meta = json.loads((FRESH / 'meta.json').read_text())
    result = json.loads((FRESH / 'result.json').read_text())
    rows = [row for row in result['changes'] if row['delta'] < 0]
    assert len(rows) == result['earlier'] == 34
    source_jobs = json.loads((FRESH / 'manifest.json').read_text())['jobs']
    OUT.mkdir(parents=True)
    flags = dict(fresh_meta['flags'])
    flags['MTG_BP_WAVE_RESERVE_PCT'] = '0'
    flags['MTG_RSS_CAP_GB'] = '12'
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_tree': TREE,
            'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'binary_sha256': sha256(BINARY), 'fresh_manifest_sha256': sha256(FRESH / 'manifest.json'),
            'fresh_result_sha256': sha256(FRESH / 'result.json'), 'runner_sha256': sha256(Path(__file__)),
            'jobs_per_arm': 34, 'workers': 2, 'flags': flags}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    for label, lever in [('base', '0'), ('stream', '1')]:
        group = OUT / label
        group.mkdir()
        manifest = group / 'manifest.json'
        manifest.write_text(json.dumps({'same_seed_inflight': 0,
                                        'jobs': jobs_for(rows, source_jobs, label)}, indent=2) + '\n')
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
