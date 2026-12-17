#!/usr/bin/env python3
"""Trace the walker slot type of the Hydras winning wave."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path

SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-hosted-nested-20261217')
BASE = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-slotbound-depth1-published')
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-hydras-slot-type')
BINARY = SOURCE / 'build/Release/mtg'
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'


def sha(path):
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
    meta = json.loads((BASE / 'meta.json').read_text())
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['source_tree'] == TREE
    template = next(job for job in json.loads((BASE / 'manifest.json').read_text())['jobs']
                    if job['name'] == 'trial__Hydras_alpha_bloom_c28')
    assert template['seed'] == 1541280 and template['games'] == 10
    job = dict(template, name='trace__Hydras_1541284', seed=1541284, game_index=1541284, games=1)
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': [job]}, indent=2) + '\n')
    source_diff = subprocess.check_output(['git', 'diff', '17ad75418', '--', 'src/ai/TurnSolver.cpp'], cwd=SOURCE)
    assert source_diff
    (OUT / 'source.diff').write_bytes(source_diff)
    record = {'status': 'RUNNING', 'started_utc': now(), 'source_tree': TREE,
              'source_file_sha256': sha(SOURCE / 'src/ai/TurnSolver.cpp'),
              'source_diff_sha256': sha(OUT / 'source.diff'),
              'binary_sha256': sha(BINARY), 'manifest_sha256': sha(manifest),
              'runner_sha256': sha(Path(__file__)), 'arms': {}}
    (OUT / 'meta.json').write_text(json.dumps(record, indent=2) + '\n')
    for label, cadence in [('cadence', '3'), ('no_stream', '0')]:
        arm = OUT / label
        arm.mkdir()
        flags = dict(meta['flags'], MTG_RSS_CAP_GB='6', MTG_MANA_WAVE_CADENCE=cadence,
                     MTG_FD_TRACE='1', MTG_BP_WAVE_PROBE='1', MTG_FSW_TRACE='1',
                     MTG_FSW_TURN='6', MTG_FS_ROOT_DUMP='6', MTG_MANA_SLOT_ORIGIN_TRACE_TURN='6')
        env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
        env.update(flags)
        with (arm / 'batch.out').open('w') as stdout, (arm / 'batch.err').open('w') as stderr:
            proc = subprocess.run([str(BINARY), '--batch', str(manifest), '--threads', '1',
                                   '--game-log-dir', str(arm / 'wins')],
                                  cwd=SOURCE, env=env, stdout=stdout, stderr=stderr)
        assert proc.returncode == 0, label
        seed, turn, digest = (arm / 'wins' / (job['name'] + '.wins')).read_text().split()
        unit_seed, units = (arm / 'wins' / (job['name'] + '.units')).read_text().split()
        assert int(seed) == int(unit_seed) == 1541284
        lines = (arm / 'batch.err').read_text().splitlines()
        record['arms'][label] = {
            'flags': flags, 'win_turn': int(turn), 'digest': digest, 'units': int(units),
            'wave_target': [line for line in lines if line.startswith('[fsw-wave]') and 'bp=0@1' in line],
            'slot_origin': [line for line in lines if line.startswith('[slot-origin]')],
            'slot_handout': [line for line in lines if line.startswith('[slot-handout]')],
            'root_scan_count': sum(line.startswith('[fs-root] scan') for line in lines),
            'batch_out_sha256': sha(arm / 'batch.out'), 'batch_err_sha256': sha(arm / 'batch.err')}
        (OUT / 'meta.json').write_text(json.dumps(record, indent=2) + '\n')
        print(label, turn, digest, 'target lines', len(record['arms'][label]['wave_target']),
              'origin lines', len(record['arms'][label]['slot_origin']),
              'handout lines', len(record['arms'][label]['slot_handout']), flush=True)
    record['status'] = 'COMPLETE'
    record['finished_utc'] = now()
    (OUT / 'result.json').write_text(json.dumps(record, indent=2) + '\n')
    (OUT / 'meta.json').write_text(json.dumps(record, indent=2) + '\n')


if __name__ == '__main__':
    main()
