#!/usr/bin/env python3
"""Same-binary ablation of the new Soldiers 1541909 finite-budget loss."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-wave-stream-20261217')
ROOT = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-slotbound-soldiers1541909')
BINARY = SOURCE / 'build/PGO/mtg'
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'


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
    published = ROOT / 'full-alpha-bloom-1541000-complete/manifest.json'
    source = json.loads(published.read_text())['jobs']
    templates = [job for job in source if job['name'] == 'trial__Soldiers_alpha_bloom_c90']
    assert len(templates) == 1
    base = dict(templates[0])
    base.update(seed=1541909, game_index=1541909, games=1)
    flags = json.loads((ROOT / 'bp-wave-balanced-positive-fresh1542000-complete/meta.json').read_text())['flags']
    flags.update(MTG_RSS_CAP_GB='6', MTG_MANA_WAVE_TAIL='0',
                 MTG_BP_WAVE_RESERVE_MAX_TURN='0')
    OUT.mkdir(parents=True)
    arms = [
        ('published_A', 0, 1, 0, 1, 0, 10, 0, 0),
        ('candidate', 3, 16, 1, 2, 3, 10, 1, 4),
        ('no_depth2', 3, 16, 1, 1, 0, 10, 1, 4),
        ('no_stream', 0, 1, 0, 2, 3, 10, 1, 4),
        ('no_reserve', 3, 16, 1, 2, 3, 0, 1, 4),
        ('no_slotbound', 3, 16, 1, 2, 3, 10, 1, 0),
        ('no_early_cap', 3, 16, 0, 2, 3, 10, 1, 4),
    ]
    meta = {'status': 'RUNNING', 'started_utc': now(),
            'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'source_tree': TREE, 'binary_sha256': sha(BINARY),
            'source_manifest_sha256': sha(published), 'runner_sha256': sha(Path(__file__)),
            'arms': {}, 'workers': 1}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    for label, cadence, burst, cap, depth, onlyturn, reserve, max_unscanned, max_slots in arms:
        group = OUT / label
        group.mkdir()
        job = dict(base, name=f'{label}__Soldiers_1541909')
        manifest = group / 'manifest.json'
        manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': [job]}, indent=2) + '\n')
        arm_flags = dict(flags)
        arm_flags.update(MTG_MANA_WAVE_CADENCE=str(cadence), MTG_MANA_WAVE_BURST=str(burst),
                         MTG_MANA_WAVE_EARLY_PCT=str(cap), MTG_BP_DEPTH=str(depth),
                         MTG_BP_DEPTH_ONLY_TURN=str(onlyturn), MTG_BP_WAVE_RESERVE_PCT=str(reserve),
                         MTG_BP_WAVE_RESERVE_MAX_UNSCANNED=str(max_unscanned),
                         MTG_BP_WAVE_RESERVE_MAX_SLOTS=str(max_slots))
        env = {key: val for key, val in os.environ.items() if not key.startswith('MTG_')}
        env.update(arm_flags)
        meta['arms'][label] = {'status': 'RUNNING', 'flags': arm_flags,
                               'manifest_sha256': sha(manifest)}
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        with (group / 'batch.out').open('w') as stdout, (group / 'batch.err').open('w') as stderr:
            proc = subprocess.Popen([str(BINARY), '--batch', str(manifest), '--threads', '1',
                                     '--game-log-dir', str(group / 'wins')], cwd=SOURCE,
                                    env=env, stdout=stdout, stderr=stderr)
            meta['arms'][label]['engine_pid'] = proc.pid
            (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
            rc = proc.wait()
        win = (group / 'wins' / (job['name'] + '.wins')).read_text().split()
        units = (group / 'wins' / (job['name'] + '.units')).read_text().split()
        meta['arms'][label].update(status='COMPLETE' if rc == 0 else 'FAILED', exit=rc,
                                   win_turn=int(win[1]), digest=win[2], units=int(units[1]),
                                   finished_utc=now())
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print(label, 'T' + win[1], win[2], 'units', units[1], flush=True)
        assert rc == 0
    meta['status'] = 'COMPLETE'
    meta['finished_utc'] = now()
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')


if __name__ == '__main__':
    main()
