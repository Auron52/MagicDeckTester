#!/usr/bin/env python3
"""Gain-preservation sweep for the priced compound-seed comparison on 34 fresh A gains."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-hosted-nested-20261217')
FRESH = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-fresh1542000-complete'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-compound-early-gains34')
BINARY = SOURCE / 'build/Release/mtg'
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'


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
        matches = [j for j in source_jobs if j['name'].startswith(f'trial__{deck}_alpha_bloom_c')
                   and j['seed'] <= seed < j['seed'] + j['games']]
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
    assert subprocess.check_output(['git', 'rev-parse', '17ad75418:src'], cwd=SOURCE, text=True).strip() == TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=SOURCE).strip()
    fm = json.loads((FRESH / 'meta.json').read_text())
    result = json.loads((FRESH / 'result.json').read_text())
    rows = [r for r in result['changes'] if r['delta'] < 0]
    assert len(rows) == result['earlier'] == 34
    source_jobs = json.loads((FRESH / 'manifest.json').read_text())['jobs']
    OUT.mkdir(parents=True)
    flags = dict(fm['flags'])
    flags['MTG_BP_WAVE_RESERVE_PCT'] = '0'
    flags['MTG_RSS_CAP_GB'] = '12'
    flags['MTG_BP_DEPTH'] = '1'
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_tree': TREE,
            'source_commit': subprocess.check_output(['git','rev-parse','HEAD'],cwd=SOURCE,text=True).strip(),
            'source_file_sha256': sha256(SOURCE / 'src/ai/TurnSolver.cpp'), 'binary_sha256': sha256(BINARY),
            'fresh_manifest_sha256': sha256(FRESH / 'manifest.json'),
            'fresh_result_sha256': sha256(FRESH / 'result.json'),
            'runner_sha256': sha256(Path(__file__)), 'flags': flags,
            'workers': 1, 'jobs_per_arm': 34}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    for label, cadence, burst, depth, cap in [
        ('compound_early', '0', '16', '1', '1')]:
        group = OUT / label
        group.mkdir()
        manifest = group / 'manifest.json'
        manifest.write_text(json.dumps({'same_seed_inflight': 0,
                                        'jobs': jobs_for(rows, source_jobs, label)}, indent=2) + '\n')
        env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
        env.update(flags)
        env['MTG_BP_DEPTH'] = depth
        env['MTG_MANA_WAVE_TAIL'] = '0'
        env['MTG_MANA_WAVE_CADENCE'] = cadence
        env['MTG_MANA_COMPOUND_EARLY'] = '1'
        env['MTG_MANA_WAVE_BURST'] = burst
        env['MTG_MANA_WAVE_EARLY_PCT'] = cap
        env['MTG_BP_DEPTH_ONLY_TURN'] = '0'
        env['MTG_BP_WAVE_RESERVE_PCT'] = '10'
        env['MTG_BP_WAVE_RESERVE_MAX_UNSCANNED'] = '1'
        env['MTG_BP_WAVE_RESERVE_MAX_SLOTS'] = '4'
        cmd = [str(BINARY), '--batch', str(manifest), '--threads', '1',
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
