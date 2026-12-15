#!/usr/bin/env python3
"""Reconcile every later game in a completed full population with d8 receipts."""

import argparse
import gzip
import hashlib
import json
from pathlib import Path


BASE = Path(__file__).resolve().parent
POPULATIONS = {
    'full-b24-1525000': ('full-b24-1525000-complete', 'full-b24-recover', 1525000),
    'full-b24-1526000': ('full-b24-1526000-complete', 'full-b24-1526000-recover', 1526000),
    'full-shipped-1532000': ('full-shipped-1532000-complete', 'full-shipped-1532000-recover', 1532000),
    'full-shipped-1533000': ('full-shipped-1533000-complete', 'full-shipped-1533000-recover', 1533000),
    'full-shipped-1534000': ('full-shipped-1534000-complete', 'full-shipped-1534000-recover', 1534000),
}
POOLS = {
    ('full-shipped-1533000', 'AccomplishedAlchemist'):
        ('AccomplishedAlchemist-pool6', {1533153, 1533463, 1533526, 1533538, 1533689, 1533838}),
    ('full-shipped-1533000', 'EldraziDisplacerFlicker'):
        ('EldraziDisplacerFlicker-pool2', {1533865, 1533883}),
}


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def verified_receipt(target):
    receipt = json.loads((target / 'receipt.json').read_text())
    files = {str(path.relative_to(target)) for path in target.rglob('*')
             if path.is_file() and path.name != 'receipt.json'}
    assert set(receipt) == files, target
    assert all(sha256(target / name) == digest for name, digest in receipt.items()), target
    return receipt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--population', choices=POPULATIONS, default='full-b24-1525000')
    args = parser.parse_args()
    pop_name, recover_name, seed_base = POPULATIONS[args.population]
    pop = BASE / pop_name
    recover = BASE / recover_name
    dest = recover / 'all-deck-summary'
    assert not dest.exists(), dest
    population = json.loads((pop / 'result.json').read_text())
    assert population['status'] == 'COMPLETE' and len(population['decks']) == 69
    assert population['seed_base'] == seed_base and population['games_per_arm'] == 1000
    with gzip.open(pop / 'all-games.json.gz', 'rt') as stream:
        games = json.load(stream)
    assert set(games) == set(population['decks'])
    later = [(deck, row) for deck, result in sorted(population['decks'].items())
             for row in result['changes'] if row['kind'] in ('later', 'lost')]
    recovered = []
    pool_cache = {}
    for deck, change in later:
        seed = change['gi']
        target = recover / f'{deck}-{seed}'
        if target.exists():
            receipt = verified_receipt(target)
            result = json.loads((target / 'result.json').read_text())
        else:
            name, seeds = POOLS[(args.population, deck)]
            assert seed in seeds
            if name not in pool_cache:
                pool = recover / name
                pool_receipt = verified_receipt(pool)
                pool_result = json.loads((pool / 'result.json').read_text())
                assert pool_result['status'] == 'COMPLETE'
                assert pool_result['population'] == args.population and pool_result['engine_exit'] == 0
                assert pool_result['deck'] == deck
                assert pool_result['full_manifest_sha256'] == sha256(pop / 'manifest.json')
                assert set(pool_result['games']) == {str(value) for value in seeds}
                assert seeds <= {row['gi'] for d, row in later if d == deck}
                pool_cache[name] = (pool_result, pool_receipt)
            pool_result, receipt = pool_cache[name]
            result = pool_result['games'][str(seed)]
        assert result['target'] == f'{deck}:{seed}'
        assert result['engine_exit'] == 0 and result['recovered'] is True
        assert result['fd_lines'] == []
        assert result['play'] == {arm: {key: games[deck][arm][str(seed)][key]
                                         for key in ('wt', 'digest', 'units')}
                                  for arm in ('old', 'trial')}
        assert result['play']['old']['wt'] == change['old_wt']
        assert result['play']['trial']['wt'] == change['new_wt']
        assert 0 < result['d8_replay']['wt'] <= change['old_wt']
        recovered.append({'deck': deck, 'seed': seed, 'old_play_wt': change['old_wt'],
                          'A_play_wt': change['new_wt'],
                          'A_d8_wt': result['d8_replay']['wt'],
                          'A_d8_digest': result['d8_replay']['digest'],
                          'A_d8_units': result['d8_replay']['units'],
                          'receipt_files': len(receipt)})
    stage = dest.with_name(dest.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    summary = {'status': 'COMPLETE', 'population': args.population,
               'population_receipt_sha256': sha256(pop / 'receipt.json'),
               'later_count': len(later), 'recovered_count': len(recovered),
               'recoveries': recovered}
    (stage / 'result.json').write_text(json.dumps(summary, indent=2) + '\n')
    lines = [f'# Full {seed_base} population: depth-8 recovery gate', '',
             f'All {len(later)} A-later or lost games in the completed 69-deck',
             'population recovered by the original play turn at depth 8 with',
             'unlimited budget. Every replay exited 0 with no forecast divergence.',
             'Each archived replay has a verified file receipt and exact paired',
             'play rows matching the complete population.', '',
             '| Deck | Seed | Original play | A play | A depth 8 |',
             '|---|---:|---:|---:|---:|']
    lines += [f'| {row["deck"]} | {row["seed"]} | {row["old_play_wt"]} | '
              f'{row["A_play_wt"]} | {row["A_d8_wt"]} |' for row in recovered]
    lines += ['', 'This closes the recovery gate for this population only.',
              'It does not resolve the older Alchemist 1523401 replay or',
              'the deck-mean adoption gate.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    (stage / 'receipt.json').write_text(json.dumps({str(path.relative_to(stage)): sha256(path)
                                                   for path in sorted(stage.rglob('*')) if path.is_file()},
                                                  indent=2) + '\n')
    stage.rename(dest)
    print(dest / 'report.md')


if __name__ == '__main__':
    main()
