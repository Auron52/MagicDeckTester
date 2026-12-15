#!/usr/bin/env python3
"""Archive the isolated promotion-index full same-seed identity screen."""

import gzip
import hashlib
import json
import shutil
import subprocess
import tarfile
from collections import Counter
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
VARIANT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-promotehash')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = S8 / 'promotehash-full-shipped-1532000'
FIXED = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1532000-complete'
DEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-full-shipped-1532000-complete'
MANIFEST_SHA = '837f21a25f3dbe08fabc9c3e1550d381a03c2a3d696ad3e0aaa5a101565b8fa9'
BINARY_SHA = 'df02cab21f3b757df3362e213fd2cbecc04f73bd71aefd33b5015424529a50b9'
SOURCE_TREE = 'e4b0dd5d8126f931e8b0e9195e11cf4d8c439504'
SOURCE_COMMIT = 'b399ad4c35feade704ab24b90b3f8d6f10bdb0ec'
FIELDS = ('wt', 'digest', 'units', 'fp')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def read_games(path):
    with gzip.open(path, 'rt') as stream:
        return json.load(stream)


def main():
    assert not DEST.exists(), DEST
    assert sha256(SOURCE / 'manifest.json') == sha256(FIXED / 'manifest.json') == MANIFEST_SHA
    assert sha256(VARIANT / 'build/Release/mtg') == BINARY_SHA
    assert subprocess.check_output(['git', 'rev-parse', f'{SOURCE_COMMIT}:src'],
                                   cwd=VARIANT, text=True).strip() == SOURCE_TREE
    meta = json.loads((SOURCE / 'meta.json').read_text())
    fixed_meta = json.loads((FIXED / 'meta.json').read_text())
    assert meta['status'] == 'COMPLETE' and meta['engine_own_exit'] == 0
    assert meta['binary_sha256'] == BINARY_SHA and meta['source_tree'] == SOURCE_TREE
    assert meta['source_commit'] == SOURCE_COMMIT
    assert meta['seed_base'] == 1532000 and meta['games_per_arm'] == 1000
    assert meta['jobs'] == 13800 and meta['games'] == 138000
    assert meta['workers'] == 28 and meta['rss_cap_gb'] == 18.0
    assert meta['shared_engine_flags'] == fixed_meta['shared_engine_flags'] == {
        'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    assert meta['budget_overrides'] == fixed_meta['budget_overrides'] == {}
    assert meta['inputs'] == fixed_meta['inputs']
    result = json.loads((SOURCE / 'result.json').read_text())
    fixed_result = json.loads((FIXED / 'result.json').read_text())
    assert result['status'] == fixed_result['status'] == 'COMPLETE'
    assert result['binary_sha256'] == BINARY_SHA and result['source_tree'] == SOURCE_TREE
    assert set(result['decks']) == set(fixed_result['decks']) and len(result['decks']) == 69
    assert len(list((SOURCE / 'wins').glob('*.wins'))) == 13800
    assert len(list((SOURCE / 'wins').glob('*.units'))) == 13800
    fixed = read_games(FIXED / 'all-games.json.gz')
    variant = read_games(SOURCE / 'all-games.json.gz')
    assert set(fixed) == set(variant) == set(result['decks'])
    differences = []
    mismatched_games = set()
    field_counts = Counter()
    cpu_ns = {'fixed': Counter(), 'variant': Counter()}
    checked = 0
    for deck in sorted(fixed):
        assert set(fixed[deck]) == set(variant[deck]) == {'old', 'trial'}
        for arm in ('old', 'trial'):
            old_rows = fixed[deck][arm]
            new_rows = variant[deck][arm]
            assert set(old_rows) == set(new_rows) == {str(seed) for seed in range(1532000, 1533000)}
            for seed in sorted(old_rows):
                old, new = old_rows[seed], new_rows[seed]
                checked += 1
                cpu_ns['fixed'][arm] += old['cpu_ns']
                cpu_ns['variant'][arm] += new['cpu_ns']
                for field in FIELDS:
                    if old[field] != new[field]:
                        mismatched_games.add((deck, arm, seed))
                        field_counts[field] += 1
                        differences.append({'deck': deck, 'arm': arm, 'seed': int(seed),
                                            'field': field, 'fixed': old[field],
                                            'variant': new[field]})
    assert checked == 138000
    normalize = lambda row: json.dumps(row, sort_keys=True, separators=(',', ':'))
    fixed_fd = Counter(map(normalize, fixed_result['forecast_execution_divergences']))
    variant_fd = Counter(map(normalize, result['forecast_execution_divergences']))
    missing_fd = [json.loads(row) for row in (fixed_fd - variant_fd).elements()]
    added_fd = [json.loads(row) for row in (variant_fd - fixed_fd).elements()]
    identity = {'game_rows_checked': checked, 'mismatched_games': len(mismatched_games),
                'mismatched_fields': dict(field_counts), 'field_differences': differences,
                'forecast_divergences_fixed': sum(fixed_fd.values()),
                'forecast_divergences_variant': sum(variant_fd.values()),
                'forecast_divergences_missing': missing_fd,
                'forecast_divergences_added': added_fd,
                'fixed_cpu_ns': dict(cpu_ns['fixed']),
                'variant_cpu_ns': dict(cpu_ns['variant']),
                'fixed_A_original_cpu_ratio': cpu_ns['fixed']['trial'] / cpu_ns['fixed']['old'],
                'variant_A_original_cpu_ratio': cpu_ns['variant']['trial'] / cpu_ns['variant']['old'],
                'variant_fixed_cpu_ratio': sum(cpu_ns['variant'].values()) / sum(cpu_ns['fixed'].values())}
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    for name in ('manifest.json', 'meta.json', 'result.json', 'all-games.json.gz',
                 'main69-table.md', 'batch.out'):
        shutil.copy2(SOURCE / name, stage / name)
    (stage / 'wall').mkdir()
    shutil.copy2(SOURCE / 'wall/all.txt', stage / 'wall/all.txt')
    with (SOURCE / 'batch.err').open('rb') as src, gzip.open(stage / 'batch.err.gz', 'wb') as out:
        shutil.copyfileobj(src, out)
    with tarfile.open(stage / 'wins.tar.gz', 'w:gz') as archive:
        for path in sorted((SOURCE / 'wins').glob('*')):
            archive.add(path, arcname=path.name)
    (stage / 'identity.json').write_text(json.dumps(identity, indent=2) + '\n')
    status = ('IDENTICAL' if not differences and not missing_fd and not added_fd else 'DIFFERENT')
    lines = ['# Promotion-index full same-seed identity screen', '',
             'The isolated promotion-index binary replayed the exact fixed-candidate',
             'fourth-population 69-deck × 1,000 paired-seed manifest at shipped',
             'play settings. Both runs completed 13,800 jobs and 138,000 games.',
             f'Manifest SHA-256 `{MANIFEST_SHA}`; variant binary `{BINARY_SHA}`;',
             f'variant source tree `{SOURCE_TREE}`.', '',
             f'Game-row and forecast-divergence identity: **{status}**.',
             f'{checked} game rows checked across both arms; '
             f'{len(mismatched_games)} games and {len(differences)} fields differ.',
             f'Forecast-divergence records: fixed {sum(fixed_fd.values())}, '
             f'variant {sum(variant_fd.values())}; missing {len(missing_fd)}, added {len(added_fd)}.',
             f'Variant/fixed per-game thread CPU ratio: {identity["variant_fixed_cpu_ratio"]:.5f}.',
             'The runs had different concurrent loads and search stages; this',
             'ratio is descriptive, not a causal incremental CPU estimate.', '',
             'The complete row-level differences, if any, are in `identity.json`.',
             'Raw per-game win/unit rows, engine streams, analyzer output,',
             'manifest, and SHA-256 receipt are archived here. This is a',
             'same-seed source comparison, not a new held-out quality block.',
             'No shared default or adoption state changed.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    receipt = {'fixed_population_receipt_sha256': sha256(FIXED / 'receipt.json'),
               'variant_binary_sha256': BINARY_SHA, 'variant_source_tree': SOURCE_TREE,
               'files_sha256': {str(path.relative_to(stage)): sha256(path)
                                for path in sorted(stage.rglob('*')) if path.is_file()}}
    (stage / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    stage.rename(DEST)
    print(json.dumps({'archive': str(DEST), 'status': status,
                      'mismatched_games': len(mismatched_games),
                      'fd_missing': len(missing_fd), 'fd_added': len(added_fd)}))


if __name__ == '__main__':
    main()
