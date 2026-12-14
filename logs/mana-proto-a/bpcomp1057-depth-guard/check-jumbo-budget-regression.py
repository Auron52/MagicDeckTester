#!/usr/bin/env python3
"""Validate and archive Jumbo seed 1522949's finite-budget grid."""

import gzip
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
SOURCE = S8 / 'bpcomp1057dg-jumbo-1522949-grid'
DEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-1522949-grid-complete'
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-i137five-complete/manifest.json'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
SEED = 1522949
BUDGETS = (20, 24, 28, 32, 36, 40)
SOURCE_SHA = 'a46450423489944476e3d4e94854c666936a2043fe85e8b8f4a23dadcb01db0e'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
NAME_RE = re.compile(r'(old|trial)__JumboCactuar_1522949_b(20|24|28|32|36|40)')


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def main():
    assert not DEST.exists(), DEST
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] == 'COMPLETE' and meta['engine_exit'] == 0
    assert meta['seed'] == SEED and tuple(meta['budgets_ms']) == BUDGETS and meta['jobs'] == 12
    assert meta['source_manifest_sha256'] == sha256(BASE) == SOURCE_SHA
    assert meta['binary_sha256'] == sha256(BINARY) == BINARY_SHA
    assert meta['source_tree'] == subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE, text=True).strip() == SOURCE_TREE
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    assert meta['workers'] == 1 and meta['rss_cap_gb'] == 4
    source_jobs = json.loads(BASE.read_text())['jobs']
    manifest = json.loads((SOURCE / 'manifest.json').read_text())
    assert manifest['same_seed_inflight'] == 0 and len(manifest['jobs']) == 12
    archived = {
        20: json.load(gzip.open(MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-i137five-complete/all-games.json.gz', 'rt'))['JumboCactuar'],
        24: json.load(gzip.open(MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-b24-complete/all-games.json.gz', 'rt'))['JumboCactuar'],
    }
    results = {str(budget): {} for budget in BUDGETS}
    expected_names = set()
    for job in manifest['jobs']:
        match = NAME_RE.fullmatch(job['name'])
        assert match, job['name']
        arm, budget = match.group(1), int(match.group(2))
        assert job['seed'] == job['game_index'] == SEED and job['budget_ms'] == budget
        assert job['games'] == 1 and job['max_turns'] == 8
        chunk = (SEED - 1519000) // 10
        template = next(row for row in source_jobs if row['name'] == f'{arm}__JumboCactuar_fresh_c{chunk}')
        assert job == {**template, 'name': job['name'], 'games': 1,
                       'seed': SEED, 'game_index': SEED, 'budget_ms': budget}
        expected_names.add(job['name'])
        win = (SOURCE / 'wins' / (job['name'] + '.wins')).read_text().split()
        unit = (SOURCE / 'wins' / (job['name'] + '.units')).read_text().split()
        assert len(win) == 3 and len(unit) == 2 and int(win[0]) == int(unit[0]) == SEED
        assert re.fullmatch('[0-9a-f]{16}', win[2])
        row = {'wt': int(win[1]), 'digest': win[2], 'units': int(unit[1])}
        results[str(budget)][arm] = row
        if budget in archived:
            baseline = archived[budget][arm][str(SEED)]
            assert row == {field: baseline[field] for field in row}
    assert len(expected_names) == 12
    assert all(set(results[str(budget)]) == {'old', 'trial'} for budget in BUDGETS)
    err = (SOURCE / 'batch.err').read_text()
    banners = re.findall(r'^\[play\] (\S+) depth=(\d+) budget=(\d+)ms source=([^\n]+)$', err, re.MULTILINE)
    assert len(banners) == 12 and {row[0] for row in banners} == expected_names
    assert all(depth == '6' and int(budget) in BUDGETS and 'cli(budget)' in origin
               for _, depth, budget, origin in banners)
    fd = [line for line in err.splitlines() if '[fd-diverge]' in line]
    result = {'status': 'COMPLETE', 'seed': SEED, 'budgets_ms': BUDGETS,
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
    lines = ['# Jumbo seed 1522949: budget-induced shared regression', '',
             'The comparison-only candidate replayed the exact published Jumbo templates',
             'for both arms at finite play depth 6. One worker, pinned source, binary and',
             'shared flags. The 20 and 24 ms rows exactly match their published 5,000-seed',
             'population rows, including win turn, digest and deterministic units.',
             f'All 12 jobs exited 0 with {len(banners)} CLI banners and {len(fd)} forecast divergences.', '',
             '| Budget ms | Original turn | A turn | Original units | A units |',
             '|---:|---:|---:|---:|---:|']
    for budget in BUDGETS:
        row = results[str(budget)]
        lines.append(f'| {budget} | {row["old"]["wt"]} | {row["trial"]["wt"]} | '
                     f'{row["old"]["units"]:,} | {row["trial"]["units"]:,} |')
    lines += ['', 'This grid maps finite-budget behavior for one seed. It does not establish',
              'the depth-8/unlimited outcome or the net quality of a budget change.',
              'No shipped profile or shared defaults changed.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    (stage / 'receipt.json').write_text(json.dumps({str(path.relative_to(stage)): sha256(path)
                                                   for path in sorted(stage.rglob('*')) if path.is_file()}, indent=2) + '\n')
    stage.rename(DEST)
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
