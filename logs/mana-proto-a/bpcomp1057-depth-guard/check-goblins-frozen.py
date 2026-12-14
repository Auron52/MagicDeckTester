#!/usr/bin/env python3
"""Verify and publish the frozen control for Goblins 1526322."""

import hashlib
import json
import re
import shutil
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = S8 / 'bpcomp1057dg-goblins-frozen'
POP = S8 / 'bpcomp1057dg-full-b24-1526000'
DEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/goblins-frozen-1526322-complete'
SEED = 1526322


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def outcomes(directory, jobs):
    assert len(list((directory / 'wins').glob('*.wins'))) == len(jobs)
    assert len(list((directory / 'wins').glob('*.units'))) == len(jobs)
    err = (directory / 'batch.err').read_text()
    assert '[fd-diverge]' not in err
    banners = [line for line in err.splitlines() if line.startswith('[play] ')]
    assert len(banners) == len(jobs)
    assert {re.fullmatch(r'\[play\] (\S+) depth=7 budget=60ms source=value_play provider=Goblins',
                         line).group(1) for line in banners} == {job['name'] for job in jobs}
    out = {}
    for job in jobs:
        name = job['name']
        w = (directory / 'wins' / (name + '.wins')).read_text().split()
        u = (directory / 'wins' / (name + '.units')).read_text().split()
        assert len(w) == 3 and len(u) == 2 and int(w[0]) == int(u[0]) == SEED
        out[name.split('__', 1)[0]] = {'wt': int(w[1]), 'digest': w[2], 'units': int(u[1])}
    return out


def main():
    assert not DEST.exists(), DEST
    assert sha256(POP / 'manifest.json') == 'b742d457d3f4a15612c88f9b52f59a70575cc122da395830bbed8552f10e88d1'
    manifest = json.loads((SOURCE / 'manifest.json').read_text())
    jobs = manifest['jobs']
    assert manifest['same_seed_inflight'] == 0 and len(jobs) == 2
    assert {job['seed'] for job in jobs} == {SEED}
    assert {job['name'] for job in jobs} == {'old__Goblins_fresh_c32', 'trial__Goblins_fresh_c32'}
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['jobs'] == 2
    assert meta['source_manifest_sha256'] == sha256(POP / 'manifest.json')
    assert meta['arms']['candidate']['engine_exit'] == meta['arms']['frozen']['engine_exit'] == 0
    assert meta['arms']['candidate']['shared_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1',
                                                         'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    assert meta['arms']['candidate']['source_tree'] == '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
    assert meta['arms']['frozen']['source_tree'] == 'af72a96edba169359c4d9b0ca5653be1109c6c9a'
    candidate = outcomes(SOURCE / 'candidate', jobs)
    frozen = outcomes(SOURCE / 'frozen', jobs)
    play = {}
    for job in jobs:
        name = job['name']
        arm = name.split('__', 1)[0]
        wins = [line.split() for line in (POP / 'wins' / (name + '.wins')).read_text().splitlines()
                if line.split()[0] == str(SEED)]
        units = [line.split() for line in (POP / 'wins' / (name + '.units')).read_text().splitlines()
                 if line.split()[0] == str(SEED)]
        assert len(wins) == len(units) == 1
        play[arm] = {'wt': int(wins[0][1]), 'digest': wins[0][2], 'units': int(units[0][1])}
    assert candidate == play
    assert (frozen['old']['wt'], frozen['trial']['wt']) == (3, 4)
    assert {arm: (frozen[arm]['wt'], frozen[arm]['digest']) for arm in ('old', 'trial')} == {
        arm: (candidate[arm]['wt'], candidate[arm]['digest']) for arm in ('old', 'trial')}
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    shutil.copytree(SOURCE, stage)
    result = {'status': 'COMPLETE', 'seed': SEED, 'candidate': candidate,
              'frozen_i137': frozen, 'population': 'full-b24-1526000',
              'population_manifest_sha256': sha256(POP / 'manifest.json'),
              'forecast_divergences': 0,
              'conclusion': 'A T4 versus original T3 predates the composite candidate.'}
    (stage / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    lines = ['# Goblins 1526322: frozen i137 control', '',
             'Two-arm one-game replays use the exact fresh 1526000 job template',
             'at the Goblins play profile (depth 7, 60 ms). Candidate rows',
             'exactly match the complete Goblins population slice in win',
             'turn, digest and units. All four games exit 0 with no FD.', '',
             '| Source | Original | A |', '|---|---:|---:|',
             '| Frozen i137 | T3 | T4 |', '| Composite candidate | T3 | T4 |', '',
             'The candidate changes search units slightly but neither win',
             'turn nor digest. This A-later seed predates the composite fix.',
             'The candidate A replay recovers T3 at depth 8/unlimited in',
             '`full-b24-1526000-recover/Goblins-1526322/`. The complete',
             '1,000-seed Goblins slice is still net +1, so it fails the',
             'strict per-deck adoption bar.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    (stage / 'receipt.json').write_text(json.dumps({str(path.relative_to(stage)): sha256(path)
                                                   for path in sorted(stage.rglob('*')) if path.is_file()},
                                                  indent=2) + '\n')
    stage.rename(DEST)
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
