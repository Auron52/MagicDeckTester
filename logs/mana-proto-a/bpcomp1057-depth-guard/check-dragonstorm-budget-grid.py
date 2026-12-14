#!/usr/bin/env python3
"""Verify and publish the two-seed Dragonstorm finite-budget grid."""

import gzip
import hashlib
import json
import re
import shutil
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = S8 / 'bpcomp1057dg-dragonstorm-budget-grid'
BASE = S8 / 'bpcomp1057dg-dragonstorm-frozen/manifest.json'
FULL = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-1525000-complete'
DEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm-budget-grid-complete'
BUDGETS = (20, 24, 32, 40, 80)


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def main():
    assert not DEST.exists(), DEST
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    assert tuple(meta['budgets_ms']) == BUDGETS and meta['jobs'] == 20
    assert meta['source_manifest_sha256'] == sha256(BASE)
    assert meta['binary_sha256'] == 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
    assert meta['source_tree'] == '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    assert meta['workers'] == 1 and meta['rss_cap_gb'] == 4
    base = json.loads(BASE.read_text())
    expected = [dict(job, name=f'{job["name"]}_b{budget}', budget_ms=budget)
                for job in base['jobs'] for budget in BUDGETS]
    manifest = json.loads((SOURCE / 'manifest.json').read_text())
    assert manifest == {'same_seed_inflight': 0, 'jobs': expected}
    err = (SOURCE / 'batch.err').read_text()
    assert '[fd-diverge]' not in err
    banners = [line for line in err.splitlines() if line.startswith('[play] ')]
    assert len(banners) == len(expected)
    parsed = [re.fullmatch(r'\[play\] (\S+) depth=5 budget=(\d+)ms '
                           r'source=value_play\(depth\)\+cli\(budget\) provider=Dragonstorm', line)
              for line in banners]
    assert all(parsed)
    assert {match.group(1): int(match.group(2)) for match in parsed} == {
        job['name']: job['budget_ms'] for job in expected}
    assert len(list((SOURCE / 'wins').glob('*.wins'))) == len(expected)
    assert len(list((SOURCE / 'wins').glob('*.units'))) == len(expected)
    rows = {}
    for job in expected:
        name, seed = job['name'], job['seed']
        w = (SOURCE / 'wins' / (name + '.wins')).read_text().split()
        u = (SOURCE / 'wins' / (name + '.units')).read_text().split()
        assert len(w) == 3 and len(u) == 2 and int(w[0]) == int(u[0]) == seed
        rows[name] = {'wt': int(w[1]), 'digest': w[2], 'units': int(u[1])}
    with gzip.open(FULL / 'all-games.json.gz', 'rt') as stream:
        full = json.load(stream)['Dragonstorm']
    for job in expected:
        if job['budget_ms'] == 20:
            arm = job['name'].split('__', 1)[0]
            prior = full[arm][str(job['seed'])]
            assert rows[job['name']] == {key: prior[key] for key in ('wt', 'digest', 'units')}
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    shutil.copytree(SOURCE, stage)
    result = {'status': 'COMPLETE', 'source_population': 'full-b24-1525000',
              'population_receipt_sha256': sha256(FULL / 'receipt.json'),
              'seed_budget_rows': rows, 'forecast_divergences': 0}
    (stage / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    lines = ['# Dragonstorm two-seed play-budget grid', '',
             'Candidate composite and guard flags were on in both arms. All',
             '20 jobs exited 0 at depth 5; 20 ms win/digest/unit rows match',
             'the complete held-out population exactly. No forecast divergence.', '',
             '| Seed | Budget ms | Original turn | A turn | Original units | A units |',
             '|---:|---:|---:|---:|---:|---:|']
    for seed, chunk in ((1525305, 30), (1525413, 41)):
        for budget in BUDGETS:
            old = rows[f'old__Dragonstorm_fresh_c{chunk}_b{budget}']
            trial = rows[f'trial__Dragonstorm_fresh_c{chunk}_b{budget}']
            lines.append(f'| {seed} | {budget} | {old["wt"]} | {trial["wt"]} | '
                         f'{old["units"]:,} | {trial["units"]:,} |')
    lines += ['', 'At 24 ms both A-later games remain. At 32–80 ms A catches',
              'up on 1525413, but both arms lose the turn-4 line at 1525305:',
              'a paired tie there masks an absolute quality regression.',
              'The two seeds therefore do not support a simple Dragonstorm',
              'budget increase. Neither shared profile nor default changed.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    (stage / 'receipt.json').write_text(json.dumps({str(path.relative_to(stage)): sha256(path)
                                                   for path in sorted(stage.rglob('*')) if path.is_file()},
                                                  indent=2) + '\n')
    stage.rename(DEST)
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
