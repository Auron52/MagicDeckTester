#!/usr/bin/env python3
"""Reconcile every sixth-block A-later/lost game, including failed d8 recoveries."""

import gzip
import hashlib
import json
from pathlib import Path


BASE = Path(__file__).resolve().parent
POP = BASE / 'full-shipped-1534000-complete'
RECOVER = BASE / 'full-shipped-1534000-recover'
CONTROL = BASE / 'edf1534977-old-d8-control'
DEST = RECOVER / 'all-deck-summary'
SEEDS = set(range(1534000, 1535000))
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def verified_receipt(target):
    receipt = json.loads((target / 'receipt.json').read_text())
    actual = {str(path.relative_to(target)) for path in target.rglob('*')
              if path.is_file() and path.name != 'receipt.json'}
    assert set(receipt) == actual, target
    for name, digest in receipt.items():
        assert sha256(target / name) == digest, (target, name)
    return receipt


def score(wt):
    return wt if wt > 0 else 9


def later_rows(population, games):
    assert set(population['decks']) == set(games)
    later = []
    for deck, result in sorted(population['decks'].items()):
        arms = games[deck]
        assert set(arms) == {'old', 'trial'}
        assert {int(seed) for seed in arms['old']} == SEEDS
        assert set(arms['old']) == set(arms['trial'])
        from_games = []
        for seed in sorted(SEEDS):
            old = arms['old'][str(seed)]['wt']
            trial = arms['trial'][str(seed)]['wt']
            if score(trial) > score(old):
                kind = 'lost' if trial <= 0 < old else 'later'
                from_games.append((seed, kind, old, trial))
        from_result = sorted((row['gi'], row['kind'], row['old_wt'], row['new_wt'])
                             for row in result['changes'] if row['kind'] in ('later', 'lost'))
        assert from_games == from_result, deck
        later.extend((deck, *row) for row in from_games)
    return later


def main():
    assert not DEST.exists(), DEST
    pop_receipt = verified_receipt(POP)
    assert len(pop_receipt) >= 10
    population = json.loads((POP / 'result.json').read_text())
    assert population['status'] == 'COMPLETE' and len(population['decks']) == 69
    assert population['seed_base'] == 1534000 and population['games_per_arm'] == 1000
    assert population['binary_sha256'] == BINARY_SHA
    assert population['source_tree'] == SOURCE_TREE
    with gzip.open(POP / 'all-games.json.gz', 'rt') as stream:
        games = json.load(stream)
    later = later_rows(population, games)
    rows = []
    for deck, seed, kind, old_wt, A_wt in later:
        target = RECOVER / f'{deck}-{seed}'
        receipt = verified_receipt(target)
        result = json.loads((target / 'result.json').read_text())
        meta = json.loads((target / 'meta.json').read_text())
        assert result['target'] == f'{deck}:{seed}' and result['engine_exit'] == 0
        assert meta['status'] == 'COMPLETE' and meta['engine_own_exit'] == 0
        assert meta['binary_sha256'] == BINARY_SHA and meta['source_tree'] == SOURCE_TREE
        assert meta['workers'] == 1 and 1 <= meta['rss_cap_gb'] <= 36
        assert result['fd_lines'] == []
        assert result['play'] == {arm: {key: games[deck][arm][str(seed)][key]
                                         for key in ('wt', 'digest', 'units')}
                                  for arm in ('old', 'trial')}
        assert (result['play']['old']['wt'], result['play']['trial']['wt']) == (old_wt, A_wt)
        d8 = result['d8_replay']
        assert d8 is not None
        recovered = 0 < d8['wt'] <= old_wt
        assert result['recovered'] is recovered
        rows.append({'deck': deck, 'seed': seed, 'kind': kind,
                     'old_play_wt': old_wt, 'A_play_wt': A_wt,
                     'A_d8_wt': d8['wt'], 'A_d8_digest': d8['digest'],
                     'A_d8_units': d8['units'], 'recovered': recovered,
                     'receipt_files': len(receipt)})

    failed = [row for row in rows if not row['recovered']]
    control_receipt = verified_receipt(CONTROL)
    control = json.loads((CONTROL / 'result.json').read_text())
    control_meta = json.loads((CONTROL / 'meta.json').read_text())
    assert len(control_receipt) == 8 and control['seed'] == 1534977
    failed_edf = next(row for row in failed if (row['deck'], row['seed']) ==
                      ('EldraziDisplacerFlicker', 1534977))
    assert control['engine_exit'] == 0 and control['fd_lines'] == []
    assert control_meta['binary_sha256'] == BINARY_SHA
    assert control_meta['source_tree'] == SOURCE_TREE
    assert control['old_depth8']['wt'] == control['original_play']['wt'] == 3
    assert control['old_depth8']['digest'] == control['original_play']['digest']
    assert control['A_depth8']['wt'] == failed_edf['A_d8_wt'] == 4
    assert control['A_depth8']['digest'] == failed_edf['A_d8_digest']

    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    summary = {'status': 'COMPLETE', 'population': 'full-shipped-1534000',
               'population_receipt_sha256': sha256(POP / 'receipt.json'),
               'later_or_lost_count': len(rows),
               'recovered_count': len(rows) - len(failed),
               'unrecovered_count': len(failed), 'recovery_gate_passed': not failed,
               'old_depth8_control_receipt_sha256': sha256(CONTROL / 'receipt.json'),
               'rows': rows}
    (stage / 'result.json').write_text(json.dumps(summary, indent=2) + '\n')
    lines = ['# Sixth heldout population: depth-8 recovery gate', '',
             f'Validated all 69 decks × 1,000 paired seeds and all {len(rows)} A-later/lost',
             'games against the complete population and SHA-256 replay receipts.',
             f'{len(rows) - len(failed)} recover; {len(failed)} does not. The recovery gate fails.',
             'Every replay exited 0 with no forecast divergence.', '',
             '| Deck | Seed | Original play | A play | A depth 8 | Recovered |',
             '|---|---:|---:|---:|---:|:---:|']
    lines += [f'| {row["deck"]} | {row["seed"]} | {row["old_play_wt"]} | '
              f'{row["A_play_wt"]} | {row["A_d8_wt"]} | '
              f'{"Yes" if row["recovered"] else "**No**"} |' for row in rows]
    lines += ['', 'The pinned original-arm depth-8 control for EDF 1534977',
              'retains its turn-3 win and play digest on the same candidate binary;',
              'A remains at turn 4. This is an A-specific recovery failure.',
              'The separate per-deck quality gate also fails.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    (stage / 'receipt.json').write_text(json.dumps({
        str(path.relative_to(stage)): sha256(path)
        for path in sorted(stage.rglob('*')) if path.is_file()}, indent=2) + '\n')
    stage.rename(DEST)
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
