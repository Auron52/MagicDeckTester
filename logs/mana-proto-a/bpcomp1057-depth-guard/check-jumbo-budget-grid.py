#!/usr/bin/env python3
"""Validate and archive the two-seed candidate Jumbo budget grid."""

import hashlib
import json
import re
import shutil
import subprocess
import tarfile
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = S8 / 'bpcomp1057dg-jumbo-budget-grid'
DEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-budget-grid-complete'
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-i137five-complete/manifest.json'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
SEEDS = (1519021, 1520125)
BUDGETS = (20, 24, 28, 30, 32, 36, 40)
NAME_RE = re.compile(r'(old|trial)__JumboCactuar_(1519021|1520125)_b(20|24|28|30|32|36|40)')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def main():
    assert not DEST.exists(), DEST
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] == 'COMPLETE' and meta['engine_exit'] == 0
    assert tuple(meta['seeds']) == SEEDS and tuple(meta['budgets_ms']) == BUDGETS and meta['jobs'] == 28
    assert meta['source_manifest_sha256'] == sha256(BASE) == 'a46450423489944476e3d4e94854c666936a2043fe85e8b8f4a23dadcb01db0e'
    assert meta['binary_sha256'] == sha256(BINARY) == 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
    assert meta['source_tree'] == subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE, text=True).strip() == '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    assert meta['workers'] == 1 and meta['rss_cap_gb'] == 4
    source_jobs = json.loads(BASE.read_text())['jobs']
    manifest = json.loads((SOURCE / 'manifest.json').read_text())
    assert manifest['same_seed_inflight'] == 0 and len(manifest['jobs']) == 28
    results = {str(seed): {} for seed in SEEDS}
    expected_names = set()
    for job in manifest['jobs']:
        match = NAME_RE.fullmatch(job['name'])
        assert match, job['name']
        side, seed, budget = match.group(1), int(match.group(2)), int(match.group(3))
        assert seed == job['seed'] == job['game_index'] and budget == job['budget_ms']
        assert job['games'] == 1 and job['max_turns'] == 8
        chunk = (seed - 1519000) // 10
        template = next(x for x in source_jobs if x['name'] == f'{side}__JumboCactuar_fresh_c{chunk}')
        assert job == {**template, 'name': job['name'], 'games': 1,
                       'seed': seed, 'game_index': seed, 'budget_ms': budget}
        expected_names.add(job['name'])
        w = (SOURCE / 'wins' / (job['name'] + '.wins')).read_text().split()
        u = (SOURCE / 'wins' / (job['name'] + '.units')).read_text().split()
        assert len(w) == 3 and len(u) == 2 and int(w[0]) == int(u[0]) == seed
        assert re.fullmatch('[0-9a-f]{16}', w[2])
        results[str(seed)].setdefault(str(budget), {})[side] = {'wt': int(w[1]), 'digest': w[2], 'units': int(u[1])}
    assert len(expected_names) == 28
    assert all(set(results[str(seed)][str(budget)]) == {'old', 'trial'} for seed in SEEDS for budget in BUDGETS)
    err = (SOURCE / 'batch.err').read_text()
    banners = re.findall(r'^\[play\] (\S+) depth=(\d+) budget=(\d+)ms source=([^\n]+)$', err, re.MULTILINE)
    assert len(banners) == 28 and {row[0] for row in banners} == expected_names
    assert all(depth == '6' and int(budget) in BUDGETS and 'cli(budget)' in source
               for _, depth, budget, source in banners)
    fd = [line for line in err.splitlines() if '[fd-diverge]' in line]
    result = {'status': 'COMPLETE', 'seeds': SEEDS, 'budgets_ms': BUDGETS,
              'cli_banners': len(banners), 'fd_lines': fd, 'results': results}
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    for name in ('manifest.json', 'meta.json', 'batch.out', 'batch.err'):
        shutil.copy2(SOURCE / name, stage / name)
    with tarfile.open(stage / 'wins.tar.gz', 'w:gz') as archive:
        for path in sorted((SOURCE / 'wins').glob('*')):
            archive.add(path, arcname=path.name)
    (stage / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    lines = ['# Jumbo two-seed budget grid (composite candidate)', '',
             'Comparison-only exact play templates on the two known 20 ms A-later seeds,',
             'at the deck play depth 6. One worker, guard-on composite, pinned binary and source.',
             f'All 28 games exited 0 with {len(banners)} CLI play banners and {len(fd)} forecast divergences.', '',
             '| Seed | Budget ms | Original | A | Paired delta |', '|---:|---:|---:|---:|---:|']
    for seed in SEEDS:
        for budget in BUDGETS:
            row = results[str(seed)][str(budget)]
            old, trial = row['old']['wt'], row['trial']['wt']
            lines.append(f'| {seed} | {budget} | {old} | {trial} | {trial - old:+d} |')
    lines += ['', 'These two seeds locate budget thresholds only; the full matched 5,000-seed-per-arm',
              '40 ms comparison decides whether new slower games appear. No shipped play profile changed.']
    (stage / 'report.md').write_text('\n'.join(lines) + '\n')
    (stage / 'receipt.json').write_text(json.dumps(
        {str(p.relative_to(stage)): sha256(p) for p in sorted(stage.rglob('*')) if p.is_file()}, indent=2) + '\n')
    stage.rename(DEST)
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
