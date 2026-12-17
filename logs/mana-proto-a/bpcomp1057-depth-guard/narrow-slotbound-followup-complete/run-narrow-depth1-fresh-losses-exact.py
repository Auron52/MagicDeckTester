#!/usr/bin/env python3
"""Exact-depth recovery of new Hydras and Mazes End fresh paired losses."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path

SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-wave-stream-20261217')
ROOT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
BASE = ROOT / 'narrow-slotbound-depth1-heldout'
OUT = ROOT / 'narrow-depth1-fresh-losses-exact'
BINARY = SOURCE / 'build/PGO/mtg'
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'
CASES = (('Hydras', 1542488, 6), ('MazesEnd', 1542066, 6))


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
    base_meta = json.loads((BASE / 'meta.json').read_text())
    assert base_meta['status'] == 'ENGINE_COMPLETE' and base_meta['binary_sha256'] == sha(BINARY)
    templates = json.loads((BASE / 'manifest.json').read_text())['jobs']
    jobs = []
    for deck, seed, _ in CASES:
        matches = [job for job in templates if job['name'].startswith(f'trial__{deck}_alpha_bloom_c')
                   and job['seed'] <= seed < job['seed'] + job['games']]
        assert len(matches) == 1
        jobs.append(dict(matches[0], name=f'exact__{deck}_{seed}',
                         seed=seed, game_index=seed, games=1,
                         depth=8, budget_ms=0, ignore_play_profile=True))
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    flags = dict(base_meta['flags'], MTG_RSS_CAP_GB='12')
    env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
    env.update(flags)
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_tree': TREE,
            'binary_sha256': sha(BINARY), 'manifest_sha256': sha(manifest),
            'runner_sha256': sha(Path(__file__)), 'flags': flags,
            'cases': CASES, 'workers': 2}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
        proc = subprocess.Popen([str(BINARY), '--batch', str(manifest), '--threads', '2',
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
    rows = []
    for deck, seed, expected in CASES:
        name = f'exact__{deck}_{seed}'
        win_seed, turn, digest = (OUT / 'wins' / (name + '.wins')).read_text().split()
        unit_seed, units = (OUT / 'wins' / (name + '.units')).read_text().split()
        assert int(win_seed) == int(unit_seed) == seed
        rows.append({'deck': deck, 'seed': seed, 'expected_wt': expected,
                     'win_turn': int(turn), 'digest': digest, 'units': int(units),
                     'recovers': 0 < int(turn) <= expected})
    result = {'status': 'COMPLETE', 'source_tree': TREE, 'binary_sha256': sha(BINARY),
              'manifest_sha256': sha(manifest), 'runner_sha256': sha(Path(__file__)), 'rows': rows}
    (OUT / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(rows, flush=True)


if __name__ == '__main__':
    main()
