#!/usr/bin/env python3
"""Screen a narrow Apex float exception against four Dragonstorm changed seeds."""

import hashlib
import json
import os
import subprocess
from pathlib import Path


ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-la-pass-trace')
MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
OUT = S8 / 'dragonstorm-apex-gate-four-20261215'
BINARY = ROOT / 'build/Release/mtg'
SOURCE_COMMIT = '79781f7d26e23225c845f3729208a4f258a41cf2'
ARCHIVE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
MANIFESTS = {
    'old': (
        ARCHIVE / 'dragonstorm-walk-extra-four-changed-complete/deficits/old/manifest.json',
        ARCHIVE / 'dragonstorm-walk-extra-four-changed-complete/benefit/old/manifest.json',
        ARCHIVE / 'dragonstorm1534904-walk-extra-ablation-complete/ablation/old_default/manifest.json',
    ),
    'trial': (
        ARCHIVE / 'dragonstorm-walk-extra-four-changed-complete/deficits/a_default/manifest.json',
        ARCHIVE / 'dragonstorm-walk-extra-four-changed-complete/benefit/a_default/manifest.json',
        ARCHIVE / 'dragonstorm1534904-walk-extra-ablation-complete/ablation/a_default/manifest.json',
    ),
}
CONTROLS = {
    'old_default': ('old', {}),
    'old_apex': ('old', {'MTG_SEL_GATE_APEX_FLOAT_EXEMPT': '1'}),
    'a_default': ('trial', {}),
    'a_gate_kept': ('trial', {'MTG_AUGMENT_WIDEN_SUSPEND_GATE': '0'}),
    'a_gate_apex': ('trial', {'MTG_AUGMENT_WIDEN_SUSPEND_GATE': '0',
                            'MTG_SEL_GATE_APEX_FLOAT_EXEMPT': '1'}),
}


def main():
    assert not OUT.exists(), OUT
    commit = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
    assert commit == SOURCE_COMMIT
    tree = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=ROOT, text=True).strip()
    OUT.mkdir(parents=True)
    meta = {'source_commit': commit, 'source_tree': tree,
            'binary_sha256': hashlib.sha256(BINARY.read_bytes()).hexdigest(), 'controls': {}}
    for label, (arm, extra_flags) in CONTROLS.items():
        dest = OUT / label
        dest.mkdir()
        jobs = []
        for source in MANIFESTS[arm]:
            manifest = json.loads(source.read_text())
            for template in manifest['jobs']:
                job = dict(template)
                job['name'] = label + '__Dragonstorm_' + str(job['seed'])
                jobs.append(job)
        assert len(jobs) == 4 and {job['seed'] for job in jobs} == {1525305, 1525413, 1534607, 1534904}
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
