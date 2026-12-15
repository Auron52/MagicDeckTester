#!/usr/bin/env python3
"""Screen emission-only gate rescue on known A gains and deficits."""

import hashlib
import json
import os
import subprocess
from pathlib import Path


ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-la-pass-trace')
MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/emit-gate-pay-full-bound-focused-20261215')
BINARY = ROOT / 'build/Release/mtg'
COMMIT = 'f2ca6a7a6c06743050e54bda06a606db6bf3712c'
ARCHIVE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/apex-gate-all-changed-complete/all_changed'
SEEDS = {
    'Dragonstorm': [1525305, 1525413, 1534607, 1534904],
    'Elves': [1524116, 1524344, 1533539],
    'EldraziDisplacerFlicker': [1525080],
    'Goblins': [1526322],
    'UnpredictableCyclone': [1525752],
}
ARMS = {'a_default': {},
        'a_emit_gate_pay': {'MTG_AUGMENT_EMIT_GATE_PAY': '1',
                            'MTG_SEL_GATE_APEX_FLOAT_EXEMPT': '1'}}


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip() == COMMIT
    tree = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=ROOT, text=True).strip()
    source_jobs = json.loads((ARCHIVE / 'a_default/manifest.json').read_text())['jobs']
    expected = json.loads((ARCHIVE / 'meta.json').read_text())['expected']
    wanted = {(deck, seed) for deck, seeds in SEEDS.items() for seed in seeds}
    jobs = [job for job in source_jobs if (job['name'].rsplit('_', 1)[0].removeprefix('a_default__'),
                                           job['seed']) in wanted]
    assert len(jobs) == len(wanted) == 10
    OUT.mkdir(parents=True)
    meta = {'source_commit': COMMIT, 'source_tree': tree,
            'binary_sha256': hashlib.sha256(BINARY.read_bytes()).hexdigest(),
            'selected_seeds': SEEDS, 'expected': {k: v for k, v in expected.items()
                                                  if (k.rsplit('_', 1)[0].removeprefix('trial__'),
                                                      int(k.rsplit('_', 1)[1])) in wanted},
            'arms': {}}
    for arm, extra_flags in ARMS.items():
        dest = OUT / arm
        dest.mkdir()
        arm_jobs = [dict(job, name=arm + job['name'].removeprefix('a_default')) for job in jobs]
        (dest / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': arm_jobs}, indent=2) + '\n')
        env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
        env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1',
                   MTG_DUMP_UNITS='1', MTG_FD_ORACLE='1')
        env.update(extra_flags)
        command = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '4', '--',
                   str(BINARY), '--batch', str(dest / 'manifest.json'), '--threads', '1',
                   '--game-log-dir', str(dest / 'wins')]
        with (dest / 'batch.out').open('w') as stdout, (dest / 'batch.err').open('w') as stderr:
            rc = subprocess.call(command, cwd=ROOT, env=env, stdout=stdout, stderr=stderr)
        rows = {}
        for job in arm_jobs:
            wins = (dest / 'wins' / (job['name'] + '.wins')).read_text().split()
            units = (dest / 'wins' / (job['name'] + '.units')).read_text().split()
            rows[job['name']] = {'win_turn': int(wins[1]), 'digest': wins[2], 'units': int(units[1])}
        result = {'exit': rc, 'flags': {k: v for k, v in env.items() if k.startswith('MTG_')},
                  'rows': rows, 'fd_count': (dest / 'batch.err').read_text().count('[fd-diverge]')}
        meta['arms'][arm] = result
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print(arm, rows, 'FD', result['fd_count'], flush=True)
        if rc != 0:
            raise SystemExit(rc)
    print(OUT, flush=True)


if __name__ == '__main__':
    main()
