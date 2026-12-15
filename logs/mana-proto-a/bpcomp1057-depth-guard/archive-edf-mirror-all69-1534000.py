#!/usr/bin/env python3
"""Archive the completed PGO EDF-mirror sixth-block integration screen."""

import gzip
import hashlib
import json
import shutil
import tarfile
from collections import Counter
from pathlib import Path


BASE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/bpcomp1057-depth-guard')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = S8 / 'edf-mirror-all69-1534000'
ORIGINAL = S8 / 'edf-mirror-original-edf-1534000'
DEPTH8 = S8 / 'edf-mirror-all69-1534000-d8'
DEST = BASE / 'edf-mirror-all69-1534000-complete'
PUBLISHED = BASE / 'full-shipped-1534000-complete'
EDF = 'EldraziDisplacerFlicker'


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def copy_run(source, destination):
    destination.mkdir()
    for name in ('manifest.json', 'meta.json', 'result.json', 'batch.out'):
        if (source / name).exists():
            shutil.copy2(source / name, destination / name)
    with (source / 'batch.err').open('rb') as stream, gzip.open(destination / 'batch.err.gz', 'wb') as out:
        shutil.copyfileobj(stream, out)
    with tarfile.open(destination / 'wins.tar.gz', 'w:gz') as archive:
        for path in sorted((source / 'wins').glob('*')):
            archive.add(path, arcname='wins/' + path.name)


def main():
    assert not DEST.exists(), DEST
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    full_meta = json.loads((SOURCE / 'meta.json').read_text())
    full = json.loads((SOURCE / 'result.json').read_text())
    original_meta = json.loads((ORIGINAL / 'meta.json').read_text())
    original = json.loads((ORIGINAL / 'result.json').read_text())
    d8 = json.loads((DEPTH8 / 'meta.json').read_text())
    assert full_meta['status'] == original_meta['status'] == 'ENGINE_COMPLETE'
    assert full_meta['engine_exit'] == original_meta['engine_exit'] == 0
    assert full['status'] == original['status'] == d8['status'] == 'COMPLETE'
    assert d8['engine_exit'] == 0 and not d8['fd_lines']
    assert full_meta['binary_sha256'] == original_meta['binary_sha256'] == d8['binary_sha256']
    assert full_meta['source_tree'] == original_meta['source_tree'] == d8['source_tree']
    assert full['jobs_checked'] == 6900 and full['games_checked'] == 69000
    assert original['jobs_checked'] == 100 and original['games_checked'] == 1000
    assert len(d8['rows']) == 5 and all(row['recovered'] for row in d8['rows'].values())
    assert sha256(PUBLISHED / 'manifest.json') == full_meta['published_manifest_sha256']
    assert sha256(PUBLISHED / 'all-games.json.gz') == full_meta['published_all_games_sha256']
    assert sha256(PUBLISHED / 'all-games.json.gz') == original_meta['published_all_games_sha256']
    assert not full['forecast_divergences_extra'] and not original['forecast_divergences_extra']

    matched = {deck: data['mirror_net_turns'] for deck, data in full['decks'].items()}
    assert len(matched) == 69 and matched[EDF] == original['mirror_A_vs_original_off_net_turns']
    matched[EDF] = original['mirror_A_vs_original_on_net_turns']
    counts = Counter('better' if net < 0 else 'worse' if net > 0 else 'tie' for net in matched.values())
    later = {deck: seeds for deck, seeds in full['later_vs_original_seeds'].items() if deck != EDF}
    if original['mirror_A_vs_original_on_later_seeds']:
        later[EDF] = original['mirror_A_vs_original_on_later_seeds']
    d8_rows = d8['rows']
    for deck, seeds in later.items():
        for seed in seeds:
            key = f'{deck}:{seed}'
            assert key in d8_rows, key
            assert d8_rows[key]['recovered'], key
    assert all(key in d8_rows for key in ('EldraziDisplacerFlicker:1534977',
                                          'Dragonstorm:1534904'))
    assert not full['forecast_divergences_extra']

    stage.mkdir()
    copy_run(SOURCE, stage / 'trial-all69')
    copy_run(ORIGINAL, stage / 'original-edf')
    copy_run(DEPTH8, stage / 'depth8')
    for name in ('run-edf-mirror-all69-1534000.py',
                 'check-edf-mirror-all69-1534000.py',
                 'run-edf-mirror-original-1534000.py',
                 'check-edf-mirror-original-1534000.py',
                 'run-edf-mirror-all69-1534000-d8.py',
                 'verify-edf-mirror-all69-archive.py'):
        shutil.copy2(BASE / name, stage / name)
    lines = ['# EDF mirror: sixth-block all-deck integration screen', '',
             'This is a same-seed source comparison against the published',
             '1534000–1534999 shipped-settings block, not a new held-out',
             'population. The isolated PGO+LTO mirror binary ran 69 trial',
             'decks (6,900 jobs / 69,000 games), then the original EDF arm',
             '(100 jobs / 1,000 games), with `MTG_EDF_EMPTY_M2_MIRROR=1`.',
             'Both engine runs and the independent raw-row checkers exited 0.',
             f'Source tree `{full_meta["source_tree"]}`; binary SHA-256',
             f'`{full_meta["binary_sha256"]}`.', '',
             f'Against the matching original arm, deck totals are',
             f'**{counts["better"]} better / {counts["tie"]} tied / {counts["worse"]} worse**.',
             f'EDF mirror-on A minus mirror-on original: **{matched[EDF]:+d}** summed turns',
             f'over 1,000 paired seeds (published A/original: '
             f'{original["published_A_vs_original_off_net_turns"]:+d}).',
             f'The mirror changes {len(original["original_on_vs_off_changed_seeds"]["win_turn"])}',
             'original-arm EDF win turns versus the published source.',
             f'All {sum(map(len, later.values()))} mirror-on later games versus',
             'the matching original arm recover at exact depth 8/budget 0;',
             'the five pinned sixth-block replay jobs all exited 0 with no FD.',
             f'Additional forecast divergences: trial '
             f'{len(full["forecast_divergences_extra"])}, original EDF '
             f'{len(original["forecast_divergences_extra"])}.', '',
             'The trial run uses PGO and the published baseline used Release;',
             'cross-run CPU ratios are descriptive. The two mirror-on EDF',
             'arms use the same PGO binary, but ran at different times.',
             'Raw win/unit rows, engine streams, manifests, per-game CPU',
             'records, depth-8 receipts and source scripts are archived here.',
             'The fixed composite candidate and HOLD adoption verdict remain',
             'unchanged; shared defaults, profiles, ground truth and references',
             'were not changed.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    (stage / 'summary.json').write_text(json.dumps({'matched_deck_net_turns': matched,
                                                     'matched_deck_counts': dict(counts),
                                                     'matched_later_seeds': later}, indent=2) + '\n')
    receipt = {'published_manifest_sha256': sha256(PUBLISHED / 'manifest.json'),
               'published_all_games_sha256': sha256(PUBLISHED / 'all-games.json.gz'),
               'source_tree': full_meta['source_tree'],
               'binary_sha256': full_meta['binary_sha256'],
               'files_sha256': {str(path.relative_to(stage)): sha256(path)
                                for path in sorted(stage.rglob('*')) if path.is_file()}}
    (stage / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    stage.rename(DEST)
    print(json.dumps({'archive': str(DEST), 'deck_counts': dict(counts),
                      'later_games': sum(map(len, later.values()))}))


if __name__ == '__main__':
    main()
