#!/usr/bin/env python3
"""Separate widened walk positions from exact-gate suspension on Dragonstorm."""

import hashlib
import json
import os
import subprocess
from pathlib import Path


ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-la-pass-trace')
MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
OUT = S8 / 'dragonstorm-walk-gate-four-20261215'
BINARY = ROOT / 'build/Release/mtg'
SOURCE_COMMIT = 'f1cff500a244c5199ddd3bdd872a54b6a95dc407'
ARCHIVE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
MANIFESTS = (
    ARCHIVE / 'dragonstorm-walk-extra-four-changed-complete/deficits/a_default/manifest.json',
    ARCHIVE / 'dragonstorm-walk-extra-four-changed-complete/benefit/a_default/manifest.json',
    ARCHIVE / 'dragonstorm1534904-walk-extra-ablation-complete/ablation/a_default/manifest.json',
)
CONTROLS = {
    'a_default': {},
    'a_gate_on': {'MTG_AUGMENT_WIDEN_SUSPEND_GATE': '1'},
    'a_gate_kept': {'MTG_AUGMENT_WIDEN_SUSPEND_GATE': '0'},
    'a_walk_off': {'MTG_AUGMENT_WALK_EXTRA': '0'},
}


def main():
    assert not OUT.exists(), OUT
    commit = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
    assert commit == SOURCE_COMMIT
    tree = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=ROOT, text=True).strip()
    templates = []
    for source in MANIFESTS:
        manifest = json.loads(source.read_text())
        templates.extend(manifest['jobs'])
    assert len(templates) == 4 and {job['seed'] for job in templates} == {1525305, 1525413, 1534607, 1534904}
    assert all(job['deck'] == 'decks/Dragonstorm/Dragonstorm.cod' and job['flags']['MTG_MANA_SOLVER_AUGMENT']
               for job in templates)
    OUT.mkdir(parents=True)
    meta = {'source_commit': commit, 'source_tree': tree,
            'binary_sha256': hashlib.sha256(BINARY.read_bytes()).hexdigest(), 'controls': {}}
    for label, extra_flags in CONTROLS.items():
        dest = OUT / label
        dest.mkdir()
        jobs = []
        for template in templates:
            job = dict(template)
            job['name'] = label + '__Dragonstorm_' + str(job['seed'])
            jobs.append(job)
        (dest / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
        env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
        env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1',
                   MTG_DUMP_UNITS='1', MTG_FD_ORACLE='1', MTG_MANA_SOLVER_PLAY_STATS='1')
        env.update(extra_flags)
        command = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '4', '--',
                   str(BINARY), '--batch', str(dest / 'manifest.json'), '--threads', '1',
                   '--game-log-dir', str(dest / 'wins')]
        with (dest / 'batch.out').open('w') as stdout, (dest / 'batch.err').open('w') as stderr:
            rc = subprocess.call(command, cwd=ROOT, env=env, stdout=stdout, stderr=stderr)
        rows = {}
        for job in jobs:
            name = job['name']
            win = (dest / 'wins' / (name + '.wins')).read_text().split()
            units = (dest / 'wins' / (name + '.units')).read_text().split()
            rows[str(job['seed'])] = {'win_turn': int(win[1]), 'digest': win[2], 'units': int(units[1])}
        stderr = (dest / 'batch.err').read_text()
        result = {'exit': rc, 'flags': {key: value for key, value in env.items() if key.startswith('MTG_')},
                  'rows': rows, 'fd_count': stderr.count('[fd-diverge]')}
        meta['controls'][label] = result
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print(label, rows, 'FD', result['fd_count'], flush=True)
        if rc != 0:
            raise SystemExit(rc)
    print(OUT, flush=True)


if __name__ == '__main__':
    main()
