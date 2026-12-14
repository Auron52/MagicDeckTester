#!/usr/bin/env python3
"""Low-rate perf call-stack sample of the exact fresh1059 A CPU outlier."""

import datetime
import gzip
import hashlib
import json
import os
import subprocess
from pathlib import Path


ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
FRESH = ROOT / 'logs/mana-proto-a/fresh1059-complete'
OUT = S8 / 'aa-repair-perf-1523817-1072'
BINARY = S8 / 'mtg-i137-fd'
BINARY_SHA = '9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af'
SOURCE_TREE = 'af72a96edba169359c4d9b0ca5653be1109c6c9a'
SEED = 1523817


def utc():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert hashlib.sha256(BINARY.read_bytes()).hexdigest() == BINARY_SHA
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=ROOT, text=True).strip() == SOURCE_TREE
    jobs = json.loads((FRESH / 'manifest.json').read_text())['jobs']
    parent = [j for j in jobs if j['name'].startswith('trial__AccomplishedAlchemist_')
              and j['seed'] <= SEED < j['seed'] + j['games']]
    assert len(parent) == 1
    job = dict(parent[0], name=f'trial__AccomplishedAlchemist_{SEED}_perf',
               games=1, seed=SEED, game_index=SEED)
    with gzip.open(FRESH / 'all-games.json.gz', 'rt') as f:
        expected = json.load(f)['AccomplishedAlchemist']['trial'][str(SEED)]
    assert int(expected['wt']) == -1
    OUT.mkdir(exist_ok=False)
    (OUT / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': [job]}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utc(), 'binary_sha256': BINARY_SHA,
            'source_tree': SOURCE_TREE, 'seed': SEED, 'source_job': parent[0]['name'],
            'expected': {k: expected[k] for k in ('wt', 'digest', 'units')},
            'perf': '19 Hz DWARF 8192-byte stack; full one-game run', 'rss_cap_gb': 8,
            'scope': 'A-only play-settings CPU outlier 1523817; perf is diagnostic, not a CPU ratio'}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_') and k != 'MALLOC_CONF'}
    env.update(MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1', MTG_FD_ORACLE='1')
    cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '8', '--',
           'perf', 'record', '-F', '19', '-g', '--call-graph', 'dwarf,8192',
           '-o', str(OUT / 'perf.data'), '--', str(BINARY), '--batch', str(OUT / 'manifest.json'),
           '--threads', '1', '--game-log-dir', str(OUT / 'wins')]
    with (OUT / 'batch.out').open('w') as out, (OUT / 'batch.err').open('w') as err:
        rc = subprocess.call(cmd, cwd=ROOT, env=env, stdout=out, stderr=err)
    w = OUT / 'wins' / (job['name'] + '.wins')
    u = OUT / 'wins' / (job['name'] + '.units')
    result = None
    if w.exists() and u.exists():
        ww, uu = w.read_text().split(), u.read_text().split()
        assert int(ww[0]) == int(uu[0]) == SEED
        result = {'wt': int(ww[1]), 'digest': ww[2], 'units': int(uu[1])}
    meta.update(status='COMPLETE' if rc == 0 and result == meta['expected'] else 'FAILED',
                engine_exit=rc, result=result, completed_utc=utc())
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({'exit': rc, 'result': result, 'matches_fresh1059': result == meta['expected']}), flush=True)


if __name__ == '__main__':
    main()
