#!/usr/bin/env python3
"""Reconcile focused Dragonstorm/Goblins CPU with deterministic units."""

import gzip
import hashlib
import json
from pathlib import Path


ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/bpcomp1057-depth-guard')
POP = ROOT / 'failing-decks-fresh-1527000-complete'
DEST = ROOT / 'failing-decks-fresh-1527000-cost'
DECKS = ('Dragonstorm', 'Goblins')


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def main():
    assert not DEST.exists(), DEST
    receipt = json.loads((POP / 'receipt.json').read_text())
    assert len(receipt) == 9
    for name, digest in receipt.items():
        assert sha256(POP / name) == digest, name
    result = json.loads((POP / 'result.json').read_text())
    assert result['status'] == 'COMPLETE' and result['games'] == 20000
    assert result['seed_base'] == 1527000 and result['games_per_arm_per_deck'] == 5000
    assert set(result['decks']) == set(DECKS)
    games = json.load(gzip.open(POP / 'all-games.json.gz', 'rt'))
    assert set(games) == set(DECKS)
    expected = {str(seed) for seed in range(1527000, 1532000)}
    cost = {}
    for deck in DECKS:
        arms = games[deck]
        assert set(arms) == {'old', 'trial'}
        assert set(arms['old']) == set(arms['trial']) == expected
        old_units = sum(row['units'] for row in arms['old'].values())
        A_units = sum(row['units'] for row in arms['trial'].values())
        unit_changed = sum(arms['old'][seed]['units'] != arms['trial'][seed]['units']
                           for seed in expected)
        digest_changed = sum(arms['old'][seed]['digest'] != arms['trial'][seed]['digest']
                             for seed in expected)
        turns_changed = sum(arms['old'][seed]['wt'] != arms['trial'][seed]['wt']
                            for seed in expected)
        row = result['decks'][deck]
        assert turns_changed == row['earlier'] + row['later'] == 0
        cpu = row['cpu_ms']
        assert cpu['old'] > 0 and cpu['trial'] > 0
        assert abs(cpu['trial'] / cpu['old'] - row['A_over_old_cpu_ratio']) < 1e-12
        cost[deck] = {'old_units': old_units, 'A_units': A_units,
                      'A_over_old_units': A_units / old_units,
                      'unit_changed_games': unit_changed,
                      'digest_changed_games': digest_changed,
                      'turn_changed_games': turns_changed,
                      'old_cpu_ms': cpu['old'], 'A_cpu_ms': cpu['trial'],
                      'A_over_old_cpu': cpu['trial'] / cpu['old']}
    DEST.mkdir()
    (DEST / 'result.json').write_text(json.dumps({
        'scope': 'focused candidate cost on fresh failing decks',
        'population_receipt_files_verified': len(receipt),
        'decks': cost}, indent=2) + '\n')
    lines = ['# Cost of A on fresh Dragonstorm and Goblins', '',
             'Derived from the complete 5,000-paired-seed-per-deck candidate archive.',
             'Its nine-file SHA receipt, all 10,000 paired game rows and archived',
             'per-job CPU totals were verified. Both decks use shipped play settings.', '',
             '| Deck | A/original CPU | A/original units | Unit changes | Digest changes | Turn changes |',
             '|---|---:|---:|---:|---:|---:|']
    for deck in DECKS:
        row = cost[deck]
        lines.append(f'| {deck} | {row["A_over_old_cpu"]:.5f} | '
                     f'{row["A_over_old_units"]:.5f} | {row["unit_changed_games"]:,} | '
                     f'{row["digest_changed_games"]:,} | {row["turn_changed_games"]} |')
    lines += ['', 'The CPU increase is larger than the deterministic-unit increase',
              'on this focused sample. Units are the search budget currency, not a',
              'complete instruction count, so this comparison does not isolate one',
              'code site or estimate the composite change\'s incremental cost.',
              'The unchanged win turns do not show that A has no useful lines',
              'outside these sampled seeds. No shared default changed.', '']
    (DEST / 'report.md').write_text('\n'.join(lines))
    (DEST / 'receipt.json').write_text(json.dumps(
        {path.name: sha256(path) for path in sorted(DEST.iterdir()) if path.is_file()},
        indent=2) + '\n')
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
