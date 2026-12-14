#!/usr/bin/env python3
"""Verify and publish the Goblins 1526322 finite-budget grid."""

import hashlib
import json
import re
import shutil
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = S8 / 'bpcomp1057dg-goblins-budget-grid'
BASE = S8 / 'bpcomp1057dg-goblins-frozen/manifest.json'
POP = S8 / 'bpcomp1057dg-full-b24-1526000'
DEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/goblins-budget-grid-complete'
SEED = 1526322
BUDGETS = (60, 80, 120, 200)


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def main():
    assert not DEST.exists(), DEST
    assert sha256(POP / 'manifest.json') == 'b742d457d3f4a15612c88f9b52f59a70575cc122da395830bbed8552f10e88d1'
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    assert tuple(meta['budgets_ms']) == BUDGETS and meta['jobs'] == 8
    assert meta['source_manifest_sha256'] == sha256(BASE)
    assert meta['binary_sha256'] == 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
    assert meta['source_tree'] == '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    assert meta['workers'] == 1 and meta['rss_cap_gb'] == 4
    base = json.loads(BASE.read_text())
    assert base['same_seed_inflight'] == 0 and len(base['jobs']) == 2
    expected = [dict(job, name=f'{job["name"]}_b{budget}', budget_ms=budget)
                for job in base['jobs'] for budget in BUDGETS]
    assert json.loads((SOURCE / 'manifest.json').read_text()) == {'same_seed_inflight': 0, 'jobs': expected}
    err = (SOURCE / 'batch.err').read_text()
    assert '[fd-diverge]' not in err
    banners = [line for line in err.splitlines() if line.startswith('[play] ')]
    parsed = [re.fullmatch(r'\[play\] (\S+) depth=7 budget=(\d+)ms '
                           r'source=value_play\(depth\)\+cli\(budget\) provider=Goblins', line)
              for line in banners]
    assert len(parsed) == len(expected) and all(parsed)
    assert {match.group(1): int(match.group(2)) for match in parsed} == {
        job['name']: job['budget_ms'] for job in expected}
    assert len(list((SOURCE / 'wins').glob('*.wins'))) == len(expected)
    assert len(list((SOURCE / 'wins').glob('*.units'))) == len(expected)
    rows = {}
    for job in expected:
        name = job['name']
        w = (SOURCE / 'wins' / (name + '.wins')).read_text().split()
        u = (SOURCE / 'wins' / (name + '.units')).read_text().split()
        assert len(w) == 3 and len(u) == 2 and int(w[0]) == int(u[0]) == SEED
        rows[name] = {'wt': int(w[1]), 'digest': w[2], 'units': int(u[1])}
    for job in base['jobs']:
        name = job['name']
        wins = [line.split() for line in (POP / 'wins' / (name + '.wins')).read_text().splitlines()
                if line.split()[0] == str(SEED)]
        units = [line.split() for line in (POP / 'wins' / (name + '.units')).read_text().splitlines()
                 if line.split()[0] == str(SEED)]
        assert len(wins) == len(units) == 1
        assert rows[name + '_b60'] == {'wt': int(wins[0][1]), 'digest': wins[0][2],
                                       'units': int(units[0][1])}
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    shutil.copytree(SOURCE, stage)
    result = {'status': 'COMPLETE', 'seed': SEED, 'budgets_ms': BUDGETS,
              'source_population': 'full-b24-1526000',
              'population_manifest_sha256': sha256(POP / 'manifest.json'),
              'rows': rows, 'forecast_divergences': 0}
    (stage / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    lines = ['# Goblins 1526322 play-budget grid', '',
             'Candidate composite and guard flags on in both arms; exact',
             'depth-7 play profile with explicit 60/80/120/200 ms budgets.',
             'All eight jobs exited 0 with no FD. The 60 ms win/digest/unit',
             'rows match the paired 1526000 population exactly.', '',
             '| Budget ms | Original turn | A turn | Original units | A units |',
             '|---:|---:|---:|---:|---:|']
    for budget in BUDGETS:
        old = rows[f'old__Goblins_fresh_c32_b{budget}']
        trial = rows[f'trial__Goblins_fresh_c32_b{budget}']
        lines.append(f'| {budget} | {old["wt"]} | {trial["wt"]} | '
                     f'{old["units"]:,} | {trial["units"]:,} |')
    lines += ['', 'A recovers T3 at 80 ms, falls back to T4 at 120 ms, and',
              'recovers T3 again at 200 ms; original stays T3. This one-seed',
              'nonmonotonic result does not establish a safe deck budget',
              'change. No shared budget/profile/default changed.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    (stage / 'receipt.json').write_text(json.dumps({str(path.relative_to(stage)): sha256(path)
                                                   for path in sorted(stage.rglob('*')) if path.is_file()},
                                                  indent=2) + '\n')
    stage.rename(DEST)
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
