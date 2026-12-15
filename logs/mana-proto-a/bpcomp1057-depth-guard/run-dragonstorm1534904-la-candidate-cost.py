#!/usr/bin/env python3
"""Pin turn-2 fallback candidate costs for old and A on seed 1534904."""

import hashlib
import json
import os
import re
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-la-pass-trace')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
OUT = S8 / 'dragonstorm1534904-la-candidate-cost-20261215'
BINARY = SOURCE / 'build/Release/mtg'
PUBLISHED = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm1534904-la-pass-cost-complete'
SOURCE_COMMIT = 'c7e3d3e2b'
PASS = re.compile(r'^\[la-pass\] T2 d(\d+) COMMIT used=(\d+) delta=(\d+) win=(\d+) value=(\d+)$')
CAND = re.compile(r'^\[la-cand\] d(\d+) ci=(\d+) before=(\d+) delta=(\d+) plan=(.*)$')


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    assert not OUT.exists(), OUT
    commit = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip()
    assert commit.startswith(SOURCE_COMMIT)
    tree = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip()
    binary_hash = sha256(BINARY)
    OUT.mkdir(parents=True)
    meta = {'source_commit': commit, 'source_tree': tree, 'binary_sha256': binary_hash,
            'controls': {}}
    for label in ('old', 'trial', 'trial_off'):
        dest = OUT / label
        dest.mkdir()
        pub = 'old_on' if label == 'old' else 'trial_on'
        manifest = json.loads((PUBLISHED / pub / 'manifest.json').read_text())
        assert len(manifest['jobs']) == 1 and manifest['jobs'][0]['seed'] == 1534904
        manifest['jobs'][0]['name'] = label + '__Dragonstorm_1534904'
        (dest / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
        env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
        env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1',
                   MTG_DUMP_UNITS='1', MTG_FD_ORACLE='1',
                   MTG_LA_PASS_TRACE='1534904', MTG_LA_PASS_TRACE_TURN='2')
        if label != 'trial_off':
            env.update(MTG_LA_CAND_TRACE='1534904', MTG_LA_CAND_TRACE_TURN='2')
        command = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '4', '--',
                   str(BINARY), '--batch', str(dest / 'manifest.json'), '--threads', '1',
                   '--game-log-dir', str(dest / 'wins')]
        with (dest / 'batch.out').open('w') as out, (dest / 'batch.err').open('w') as err:
            rc = subprocess.call(command, cwd=SOURCE, env=env, stdout=out, stderr=err)
        stderr = (dest / 'batch.err').read_text()
        passes = [(int(m.group(1)), int(m.group(3))) for line in stderr.splitlines()
                  if (m := PASS.fullmatch(line))]
        candidates = [(int(m.group(1)), int(m.group(2)), int(m.group(4)), m.group(5))
                      for line in stderr.splitlines() if (m := CAND.fullmatch(line))]
        name = manifest['jobs'][0]['name']
        win = (dest / 'wins' / (name + '.wins')).read_text().split()
        units = (dest / 'wins' / (name + '.units')).read_text().split()
        result = {'exit': rc, 'flags': {k: v for k, v in env.items() if k.startswith('MTG_')},
                  'win_turn': int(win[1]), 'digest': win[2], 'units': int(units[1]),
                  'passes': passes, 'candidate_count': len(candidates),
                  'candidate_units': {str(d): sum(row[2] for row in candidates if row[0] == d)
                                      for d in (2, 3)},
                  'fd_count': stderr.count('[fd-diverge]')}
        meta['controls'][label] = result
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print(label, result['win_turn'], result['units'], passes,
              result['candidate_count'], result['candidate_units'], flush=True)
        if rc != 0:
            raise SystemExit(rc)
    assert meta['controls']['old']['win_turn'] == 7
    assert meta['controls']['trial']['win_turn'] == -1
    assert meta['controls']['trial_off']['win_turn'] == -1
    print(OUT, flush=True)


if __name__ == '__main__':
    main()
