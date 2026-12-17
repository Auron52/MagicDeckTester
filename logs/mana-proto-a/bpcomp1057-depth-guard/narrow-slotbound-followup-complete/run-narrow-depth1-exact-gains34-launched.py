#!/usr/bin/env python3
"""Current-source exact replay of all 34 fresh A-earlier play games."""

import datetime
import hashlib
import json
import os
import re
import subprocess
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-wave-stream-20261217')
ROOT = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
FRESH = ROOT / 'bp-wave-balanced-positive-fresh1542000-complete'
ORIGINAL = ROOT / 'narrow-original-unlimited-fresh1542000-complete'
FLAGS = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-slotbound-depth1-published/meta.json')
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-slotbound-depth1-exact-gains34')
BINARY = SOURCE / 'build/PGO/mtg'
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'
PRINTED = re.compile(r'^([^:]+): played=1 .*? units=(\d+) cpu=(\d+)(?: .*)?$')


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert (SOURCE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
    base_meta = json.loads(FLAGS.read_text())
    assert base_meta['status'] == 'ENGINE_COMPLETE' and base_meta['binary_sha256'] == sha(BINARY)
    source_result = json.loads((FRESH / 'result.json').read_text())
    gains = [row for row in source_result['changes'] if row['delta'] < 0]
    assert len(gains) == 34
    templates = json.loads((FRESH / 'manifest.json').read_text())['jobs']
    jobs = []
    for row in gains:
        matches = [job for job in templates if job['name'].startswith(f"trial__{row['deck']}_alpha_bloom_c")
                   and job['seed'] <= row['seed'] < job['seed'] + job['games']]
        assert len(matches) == 1, row
        job = dict(matches[0], name=f"candidate__{row['deck']}_{row['seed']}_d8b0",
                   seed=row['seed'], game_index=row['seed'], games=1,
                   depth=8, budget_ms=0, ignore_play_profile=True)
        jobs.append(job)
    assert len({job['name'] for job in jobs}) == 34
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    flags = dict(base_meta['flags'], MTG_RSS_CAP_GB='12')
    env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
    env.update(flags)
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_tree': TREE,
            'binary_sha256': sha(BINARY), 'source_manifest_sha256': sha(FRESH / 'manifest.json'),
            'source_result_sha256': sha(FRESH / 'result.json'),
            'manifest_sha256': sha(manifest), 'runner_sha256': sha(Path(__file__)),
            'flags': flags, 'workers': 1, 'jobs': len(jobs)}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
        proc = subprocess.Popen([str(BINARY), '--batch', str(manifest), '--threads', '1',
                                 '--game-log-dir', str(OUT / 'wins')],
                                cwd=SOURCE, env=env, stdout=stdout, stderr=stderr)
        meta['engine_pid'] = proc.pid
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print('engine_pid', proc.pid, flush=True)
        rc = proc.wait()
    meta['engine_exit'] = rc
    meta['status'] = 'ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED'
    meta['finished_utc'] = now()
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    assert rc == 0
    original_exact = {}
    for group in ('non_alchemist', 'alchemist'):
        for path in (ORIGINAL / group / 'wins').glob('*.wins'):
            seed, turn, digest = path.read_text().split()
            original_exact[int(seed)] = {'wt': int(turn), 'digest': digest}
    assert len(original_exact) == 34
    printed = {}
    for line in (OUT / 'batch.out').read_text().splitlines():
        if match := PRINTED.fullmatch(line):
            printed[match[1]] = {'units': int(match[2]), 'cpu_ms': int(match[3])}
    assert len(printed) == 34
    rows = []
    for job, gain in zip(jobs, gains):
        seed_text, turn_text, digest = (OUT / 'wins' / (job['name'] + '.wins')).read_text().split()
        unit_seed, unit_text = (OUT / 'wins' / (job['name'] + '.units')).read_text().split()
        assert int(seed_text) == job['seed'] == int(unit_seed)
        assert int(unit_text) == printed[job['name']]['units']
        rows.append({'deck': gain['deck'], 'seed': job['seed'],
                     'play_a_wt': gain['trial_wt'], 'play_a_digest': gain['trial_digest'],
                     'original_exact': original_exact[job['seed']],
                     'candidate_exact': {'wt': int(turn_text), 'digest': digest,
                                         'units': int(unit_text)},
                     'cpu_ms': printed[job['name']]['cpu_ms']})
    result = {'status': 'COMPLETE', 'source_tree': TREE, 'binary_sha256': sha(BINARY),
              'rows': rows,
              'candidate_keeps_play_turn': sum(0 < row['candidate_exact']['wt'] <= row['play_a_wt'] for row in rows),
              'candidate_beats_original_exact': sum(row['candidate_exact']['wt'] > 0 and
                   (row['original_exact']['wt'] <= 0 or row['candidate_exact']['wt'] < row['original_exact']['wt'])
                   for row in rows)}
    (OUT / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print('keeps_play_turn', result['candidate_keeps_play_turn'],
          'beats_original_exact', result['candidate_beats_original_exact'], flush=True)


if __name__ == '__main__':
    main()
