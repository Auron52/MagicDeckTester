#!/usr/bin/env python3
"""One-game flag ablations for Dragonstorm 1534904's turn-2 fallback cost."""

import hashlib
import json
import os
import re
import subprocess
from pathlib import Path


ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-la-pass-trace')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
OUT = S8 / 'dragonstorm1534904-la-flag-ablation-20261215'
BINARY = ROOT / 'build/Release/mtg'
SOURCE_MANIFEST = S8 / 'dragonstorm1534904-la-pass-trace-20261215/trial_on/manifest.json'
EXPECTED_BINARY = '59e248bb6f30415fc0569312605cf9b73a9a4c7db553ba8648a4642cb14ba8e4'
OPTIONAL = (
    'MTG_MANA_PLAN_CERT', 'MTG_MANA_IDEAL_ORDER', 'MTG_MANA_NATIVE_TAIL',
    'MTG_AUGMENT_NONBINDING_BOUND', 'MTG_AUGMENT_NO_PLAN_PRICE',
    'MTG_AUGMENT_LAZY_CAND_RESET',
)
A_FLAGS = {
    'MTG_MANA_SOLVER_PLAY': False,
    'MTG_MANA_SOLVER_AUGMENT': True,
    'MTG_MANA_SOLVER_AUGMENT_EXT': False,
    **{flag: True for flag in OPTIONAL},
}
VARIANTS = {
    'old': {'MTG_MANA_SOLVER_PLAY': False, 'MTG_MANA_SOLVER_AUGMENT_EXT': False},
    'a_all': A_FLAGS,
    'augment_only': {**A_FLAGS, **{flag: False for flag in OPTIONAL}},
    'augment_off': {**A_FLAGS, 'MTG_MANA_SOLVER_AUGMENT': False},
    **{'without_' + flag.lower().replace('mtg_', ''): {**A_FLAGS, flag: False}
       for flag in OPTIONAL},
}
START = re.compile(r'^\[la-pass\] T2 d(\d+) before=(\d+) remaining=(\d+) prev=(\d+) prev2=(\d+) ratio=([\d.]+) estimate=([\d.]+) gate=([\d.]+) (ENTER|SKIP)$')
COMMIT = re.compile(r'^\[la-pass\] T2 d(\d+) COMMIT used=(\d+) delta=(\d+) win=(\d+) value=(\d+)$')


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    assert sha256(BINARY) == EXPECTED_BINARY
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip() == 'f53f6daa99f2168a7123ee795a4ec7ad5976ad19'
    source = json.loads(SOURCE_MANIFEST.read_text())
    assert len(source['jobs']) == 1 and source['jobs'][0]['seed'] == 1534904
    assert not OUT.exists(), OUT
    OUT.mkdir(parents=True)
    results = {}
    for label, flags in VARIANTS.items():
        dest = OUT / label
        dest.mkdir()
        manifest = json.loads(SOURCE_MANIFEST.read_text())
        manifest['jobs'][0]['name'] = label + '__Dragonstorm_1534904'
        manifest['jobs'][0]['flags'] = flags
        (dest / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
        env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
        env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1',
                   MTG_DUMP_UNITS='1', MTG_FD_ORACLE='1',
                   MTG_LA_PASS_TRACE='1534904', MTG_LA_PASS_TRACE_TURN='2')
        command = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '4', '--',
                   str(BINARY), '--batch', str(dest / 'manifest.json'), '--threads', '1',
                   '--game-log-dir', str(dest / 'wins')]
        with (dest / 'batch.out').open('w') as out, (dest / 'batch.err').open('w') as err:
            rc = subprocess.call(command, cwd=ROOT, env=env, stdout=out, stderr=err)
        stderr = (dest / 'batch.err').read_text()
        trace = [line for line in stderr.splitlines() if line.startswith('[la-pass]')]
        wins = (dest / 'wins' / (manifest['jobs'][0]['name'] + '.wins')).read_text().split()
        units = (dest / 'wins' / (manifest['jobs'][0]['name'] + '.units')).read_text().split()
        passes = [int(match.group(3)) for line in trace if (match := COMMIT.fullmatch(line))]
        skips = [int(match.group(1)) for line in trace if (match := START.fullmatch(line)) and match.group(9) == 'SKIP']
        result = {'exit': rc, 'flags': flags, 'win_turn': int(wins[1]), 'digest': wins[2],
                  'units': int(units[1]), 'pass_costs': passes, 'skips': skips,
                  'fd_count': stderr.count('[fd-diverge]')}
        results[label] = result
        (OUT / 'results.json').write_text(json.dumps(results, indent=2) + '\n')
        print(label, result['win_turn'], result['units'], passes, skips, 'FD', result['fd_count'], flush=True)
        if rc != 0:
            raise SystemExit(rc)
    assert results['old']['win_turn'] == 7 and results['old']['units'] == 46753
    assert results['a_all']['win_turn'] == -1 and results['a_all']['units'] == 36908
    print(OUT, flush=True)


if __name__ == '__main__':
    main()
