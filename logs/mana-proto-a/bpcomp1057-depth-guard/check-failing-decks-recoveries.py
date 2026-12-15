#!/usr/bin/env python3
"""Reconcile every A-later fresh failing-deck game with a d8/b0 receipt."""

import gzip
import hashlib
import json
import re
from pathlib import Path


ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/bpcomp1057-depth-guard')
POP = ROOT / 'failing-decks-fresh-1527000-complete'
RECOVER = ROOT / 'failing-decks-fresh-1527000-recover'
DEST = RECOVER / 'all-deck-summary'
DECKS = ('Dragonstorm', 'Goblins')


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def verify_receipt(root):
    files = json.loads((root / 'receipt.json').read_text())
    assert isinstance(files, dict) and files
    for relative, expected in files.items():
        path = root / relative
        assert path.is_file() and sha256(path) == expected, path
    return len(files)


def score(turn):
    return turn if turn > 0 else 9


def main():
    assert not DEST.exists(), DEST
    population_files = verify_receipt(POP)
    result = json.loads((POP / 'result.json').read_text())
    assert result['status'] == 'COMPLETE' and result['seed_base'] == 1527000
    assert result['games_per_arm_per_deck'] == 5000 and result['jobs'] == 2000
    assert result['games'] == 20000 and set(result['decks']) == set(DECKS)
    games = json.load(gzip.open(POP / 'all-games.json.gz', 'rt'))
    assert set(games) == set(DECKS)
    expected_seed_set = {str(seed) for seed in range(1527000, 1532000)}
    later = []
    for deck in DECKS:
        current = games[deck]
        assert set(current) == {'old', 'trial'}
        assert set(current['old']) == set(current['trial']) == expected_seed_set
        changes = []
        for seed in sorted(expected_seed_set, key=int):
            old, trial = current['old'][seed]['wt'], current['trial'][seed]['wt']
            delta = score(trial) - score(old)
            if delta:
                changes.append({'seed': int(seed), 'old_wt': old,
                                'trial_wt': trial, 'delta': delta})
                if delta > 0:
                    later.append((deck, int(seed), old, trial))
        published = result['decks'][deck]
        assert changes == published['paired_turn_changes']
        assert sum(row['delta'] for row in changes) == published['paired_turn_delta_sum']
        assert sum(row['delta'] < 0 for row in changes) == published['earlier']
        assert sum(row['delta'] > 0 for row in changes) == published['later']

    verified = []
    for deck, seed, old_wt, trial_wt in later:
        dirs = sorted(RECOVER.glob(f'{deck}-{seed}-cap*'))
        assert dirs, f'missing d8 receipt for {deck}:{seed}'
        attempts = []
        for directory in dirs:
            assert directory.is_dir() and re.fullmatch(fr'{deck}-{seed}-cap\d+', directory.name)
            count = verify_receipt(directory)
            outcome = json.loads((directory / 'result.json').read_text())
            meta = json.loads((directory / 'meta.json').read_text())
            assert outcome['target'] == meta['target'] == f'{deck}:{seed}'
            assert outcome['play'] == meta['play']
            assert (outcome['play']['old']['wt'], outcome['play']['trial']['wt']) == (old_wt, trial_wt)
            assert outcome['d8_replay'] == meta['result']
            assert outcome['recovered'] == meta['recovered']
            assert outcome['engine_exit'] == meta['engine_own_exit']
            assert meta['cli_banners'] == 1
            assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1',
                                                    'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
            manifest = json.loads((directory / 'manifest.json').read_text())
            assert manifest['same_seed_inflight'] == 0 and len(manifest['jobs']) == 1
            job = manifest['jobs'][0]
            assert job['name'] == f'trial__{deck}_{seed}_d8b0'
            assert job['games'] == 1 and job['seed'] == job['game_index'] == seed
            assert job['depth'] == 8 and job['budget_ms'] == 0
            assert job['ignore_play_profile'] is True
            attempts.append({'archive': str(directory.relative_to(ROOT)),
                             'engine_exit': outcome['engine_exit'],
                             'd8_wt': outcome['d8_replay']['wt'] if outcome['d8_replay'] else None,
                             'recovered': outcome['recovered'],
                             'fd_lines': len(outcome['fd_lines']),
                             'receipt_files': count})
        successes = [attempt for attempt in attempts
                     if attempt['engine_exit'] == 0 and attempt['recovered']
                     and attempt['d8_wt'] is not None and 0 < attempt['d8_wt'] <= old_wt]
        assert successes, f'no verified d8 recovery for {deck}:{seed}'
        verified.append({'deck': deck, 'seed': seed, 'play_old_wt': old_wt,
                         'play_A_wt': trial_wt, 'attempts': attempts,
                         'accepted': successes[0]['archive']})

    DEST.mkdir(parents=True)
    summary = {'status': 'COMPLETE', 'scope': 'all A-later games in fresh failing-deck population',
               'population_receipt_files': population_files,
               'later_games': len(later), 'recovered_games': len(verified),
               'by_deck': {deck: sum(row['deck'] == deck for row in verified) for deck in DECKS},
               'verified': verified}
    (DEST / 'summary.json').write_text(json.dumps(summary, indent=2) + '\n')
    lines = ['# Fresh failing-deck depth-8 recovery gate', '',
             'The complete 5,000-paired-seed Dragonstorm/Goblins archive contains',
             f'{len(later)} A-later games. ' +
             ('Every one has a verified exact-candidate depth-8/unlimited replay '
              'at or before the original play win turn.' if later else
              'No depth-8 recovery replay is required for this block.'),
             f'Population SHA receipt verified {population_files} archived files.', '',
             '| Deck | Seed | Original play | A play | A d8/b0 | Receipt |',
             '|---|---:|---:|---:|---:|---|']
    for row in verified:
        accepted = next(a for a in row['attempts'] if a['archive'] == row['accepted'])
        lines.append(f'| {row["deck"]} | {row["seed"]} | {row["play_old_wt"]} | '
                     f'{row["play_A_wt"]} | **{accepted["d8_wt"]}** | '
                     f'[{row["accepted"]}](../../{row["accepted"]}/result.json) |')
    if not verified:
        lines.append('| None | — | — | — | — | — |')
    lines += ['', 'No shared defaults, profiles or adoption state changed.', '']
    (DEST / 'report.md').write_text('\n'.join(lines))
    (DEST / 'receipt.json').write_text(json.dumps(
        {path.name: sha256(path) for path in sorted(DEST.iterdir()) if path.is_file()},
        indent=2) + '\n')
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
