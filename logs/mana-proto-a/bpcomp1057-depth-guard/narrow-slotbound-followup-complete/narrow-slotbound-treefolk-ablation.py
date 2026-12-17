#!/usr/bin/env python3
"""Single-seed, same-PGO-binary ablation of the residual Treefolk loss."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path

SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-wave-stream-20261217')
ROOT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
BASE = ROOT / 'narrow-slotbound-depth1-all-new-losses'
OUT = ROOT / 'narrow-slotbound-treefolk-ablation'
BINARY = SOURCE / 'build/PGO/mtg'
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert (SOURCE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
    source_meta = json.loads((BASE / 'meta.json').read_text())
    assert source_meta['status'] == 'ENGINE_COMPLETE'
    assert source_meta['binary_sha256'] == sha(BINARY)
    jobs = json.loads((BASE / 'manifest.json').read_text())['jobs']
    job = next(j for j in jobs if j['name'] == 'depth1__Treefolk_1541796')
    variants = {
        'depth1': {},
        'a_schedule': {'MTG_MANA_WAVE_CADENCE': '0', 'MTG_MANA_WAVE_BURST': '1',
                       'MTG_MANA_WAVE_EARLY_PCT': '0',
                       'MTG_BP_WAVE_RESERVE_MAX_UNSCANNED': '0',
                       'MTG_BP_WAVE_RESERVE_MAX_SLOTS': '0'},
        'no_stream': {'MTG_MANA_WAVE_CADENCE': '0'},
        'no_reserve': {'MTG_BP_WAVE_RESERVE_PCT': '0'},
        'no_early_cap': {'MTG_MANA_WAVE_EARLY_PCT': '0'},
        'no_slot_bound': {'MTG_BP_WAVE_RESERVE_MAX_SLOTS': '0'},
        'no_unscanned_bound': {'MTG_BP_WAVE_RESERVE_MAX_UNSCANNED': '0'},
    }
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': [job]}, indent=2) + '\n')
    results = []
    for label, overrides in variants.items():
        flags = dict(source_meta['flags'], MTG_RSS_CAP_GB='6')
        flags.update(overrides)
        env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
        env.update(flags)
        arm = OUT / label
        arm.mkdir()
        with (arm / 'batch.out').open('w') as stdout, (arm / 'batch.err').open('w') as stderr:
            proc = subprocess.run([str(BINARY), '--batch', str(manifest), '--threads', '1',
                                   '--game-log-dir', str(arm / 'wins')],
                                  cwd=SOURCE, env=env, stdout=stdout, stderr=stderr)
        assert proc.returncode == 0, label
        win = (arm / 'wins' / (job['name'] + '.wins')).read_text().split()
        unit = (arm / 'wins' / (job['name'] + '.units')).read_text().split()
        row = {'arm': label, 'flags': flags, 'wt': int(win[1]), 'digest': win[2],
               'units': int(unit[1]), 'batch_out': (arm / 'batch.out').read_text().strip()}
        results.append(row)
        print(label, row['wt'], row['digest'], row['units'], flush=True)
    (OUT / 'result.json').write_text(json.dumps({'status': 'COMPLETE',
        'finished_utc': now(), 'source_tree': TREE, 'binary_sha256': sha(BINARY),
        'source_meta_sha256': sha(BASE / 'meta.json'),
        'manifest_sha256': sha(manifest), 'runner_sha256': sha(Path(__file__)),
        'rows': results}, indent=2) + '\n')


if __name__ == '__main__':
    main()
