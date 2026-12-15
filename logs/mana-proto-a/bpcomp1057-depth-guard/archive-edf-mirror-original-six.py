#!/usr/bin/env python3
"""Archive the six-block mirror-on original EDF control and matched quality."""

import gzip
import hashlib
import json
import shutil
import tarfile
from pathlib import Path


BASE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/bpcomp1057-depth-guard')
SOURCE = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/edf-mirror-original-six')
DEST = BASE / 'edf-mirror-original-six-complete'
A_ARCHIVE = BASE / 'edf-mirror-heldout-six-complete'
BLOCKS = (1524000, 1525000, 1526000, 1532000, 1533000, 1534000)


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def score(turn):
    return turn if turn > 0 else 9


def main():
    assert not DEST.exists()
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists()
    meta = json.loads((SOURCE / 'meta.json').read_text())
    result = json.loads((SOURCE / 'result.json').read_text())
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    assert result['status'] == 'COMPLETE' and result['jobs_checked'] == 600
    assert result['games_checked'] == 6000 and not result['fd_original_on_only']
    assert sha256(A_ARCHIVE / 'result.json') == result['a_mirror_archive_result_sha256']
    assert sha256(A_ARCHIVE / 'wins.tar.gz') == result['a_mirror_archive_wins_sha256']
    assert set(map(int, result['blocks'])) == set(BLOCKS)
    d8 = json.loads((A_ARCHIVE / 'd8/meta.json').read_text())
    assert d8['engine_exit'] == 0 and d8['fd_lines'] == 0
    later = result['A_on_vs_original_on_later_seeds']
    for seed in later:
        block = next(block for block in BLOCKS if block <= seed < block + 1000)
        chunk = (seed - block) // 10
        name = f'oldmirror__EldraziDisplacerFlicker_{block}_c{chunk}'
        row = (SOURCE / 'wins' / (name + '.wins')).read_text().splitlines()[(seed - block) % 10]
        row_seed, old_on_turn, digest = row.split()
        assert int(row_seed) == seed
        d8_name = f'mirror__EldraziDisplacerFlicker_{seed}_d8b0'
        assert d8_name in d8['rows'], d8_name
        assert score(d8['rows'][d8_name]['wt']) <= score(int(old_on_turn)), d8_name
    stage.mkdir()
    for name in ('manifest.json', 'meta.json', 'result.json', 'batch.out'):
        shutil.copy2(SOURCE / name, stage / name)
    with (SOURCE / 'batch.err').open('rb') as stream, gzip.open(stage / 'batch.err.gz', 'wb') as out:
        shutil.copyfileobj(stream, out)
    with tarfile.open(stage / 'wins.tar.gz', 'w:gz') as archive:
        for path in sorted((SOURCE / 'wins').glob('*')):
            archive.add(path, arcname='wins/' + path.name)
    for name in ('run-edf-mirror-original-six.py', 'check-edf-mirror-original-six.py',
                 'verify-edf-mirror-original-six-archive.py'):
        shutil.copy2(BASE / name, stage / name)
    rows = result['blocks']
    lines = ['# EDF mirror: six-block original-arm control', '',
             'The isolated suite-trained PGO+LTO mirror binary replayed the',
             'original EDF arm with `MTG_EDF_EMPTY_M2_MIRROR=1` on all six',
             'published 1,000-seed blocks. Engine and raw-row checker exit 0:',
             '600 jobs, 6,000 games, complete per-game win, digest, unit,',
             'fingerprint and CPU receipts. The already archived mirror-on A',
             'run supplies the matching A arm on these exact seeds.',
             f'Source tree `{meta["source_tree"]}`; PGO binary SHA-256',
             f'`{meta["binary_sha256"]}`.', '',
             '| Seed block | Original-on vs original-off net turns | A-on vs original-on net turns | A later games |',
             '| --- | ---: | ---: | ---: |']
    for block in BLOCKS:
        row = rows[str(block)]
        lines.append(f'| {block}–{block+999} | {row["original_on_vs_off_net_turns"]:+d} | '
                     f'{row["A_on_vs_original_on_net_turns"]:+d} | '
                     f'{len(row["A_on_vs_original_on_later_seeds"])} |')
    lines += ['',
              f'Pooled A-on minus original-on: **{result["A_on_vs_original_on_net_turns"]:+d}** summed turns;',
              f'{len(result["A_on_vs_original_on_earlier_seeds"])} earlier and '
              f'{len(later)} later games.',
              f'Original-on changes {len(result["original_on_vs_off_changed_win_turn_seeds"])}',
              'win turns from original-off. There are no original-on-only',
              'forecast divergences. Every A-on later game versus original-on',
              'is in the archived exact depth-8/budget-0 replay and recovers',
              'by the matching original-on play turn.', '',
              'The original-on run uses PGO and the archived A-on run used',
              'Release; their CPU totals are not a causal arm comparison.',
              'This is a same-seed source comparison, not a new held-out block.',
              'The fixed composite candidate, shared defaults, profiles,',
              'ground truth, references and HOLD adoption verdict are unchanged.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    receipt = {'source_tree': meta['source_tree'], 'binary_sha256': meta['binary_sha256'],
               'a_mirror_archive_result_sha256': result['a_mirror_archive_result_sha256'],
               'a_mirror_archive_wins_sha256': result['a_mirror_archive_wins_sha256'],
               'files_sha256': {str(path.relative_to(stage)): sha256(path)
                                for path in sorted(stage.rglob('*')) if path.is_file()}}
    (stage / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    stage.rename(DEST)
    print(json.dumps({'archive': str(DEST), 'pooled_net': result['A_on_vs_original_on_net_turns'],
                      'later_games': len(later)}))


if __name__ == '__main__':
    main()
