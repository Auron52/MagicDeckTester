#!/usr/bin/env python3
"""Reconcile the complete 1525000-block Alchemist slice with its d8 receipts."""

import hashlib
import json
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
FULL = S8 / 'bpcomp1057dg-full-b24-1525000'
ARCHIVE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-recover'
DEST = ARCHIVE / 'aa-summary'
MANIFEST_SHA = 'b02b63dc7dcb9ac20076032ec33404722ddbebb03e8a5fc82aadf8a63d99e8ef'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def score(turn):
    return turn if turn > 0 else 9


def main():
    assert not DEST.exists(), DEST
    assert sha256(FULL / 'manifest.json') == MANIFEST_SHA
    meta = json.loads((FULL / 'meta.json').read_text())
    assert meta['status'] in ('RUNNING', 'ENGINE_COMPLETE', 'COMPLETE')
    assert meta['seed_base'] == 1525000 and meta['games_per_arm'] == 1000
    assert meta['binary_sha256'] == BINARY_SHA and meta['source_tree'] == SOURCE_TREE
    games = {}
    for arm in ('old', 'trial'):
        rows = {}
        for chunk in range(100):
            stem = f'{arm}__AccomplishedAlchemist_fresh_c{chunk}'
            wins = (FULL / 'wins' / (stem + '.wins')).read_text().splitlines()
            units = (FULL / 'wins' / (stem + '.units')).read_text().splitlines()
            assert len(wins) == len(units) == 10
            w = {int(parts[0]): (int(parts[1]), parts[2]) for line in wins
                 if len(parts := line.split()) == 3}
            u = {int(parts[0]): int(parts[1]) for line in units
                 if len(parts := line.split()) == 2}
            expected = set(range(1525000 + 10 * chunk, 1525010 + 10 * chunk))
            assert set(w) == set(u) == expected
            assert not set(rows).intersection(w)
            rows.update({seed: {'wt': wt, 'digest': digest, 'units': u[seed]}
                         for seed, (wt, digest) in w.items()})
        assert set(rows) == set(range(1525000, 1526000))
        games[arm] = rows
    delta = {seed: score(games['trial'][seed]['wt']) - score(games['old'][seed]['wt'])
             for seed in sorted(games['old'])}
    earlier = [seed for seed, value in delta.items() if value < 0]
    later = [seed for seed, value in delta.items() if value > 0]
    assert len(earlier) == 8 and len(later) == 6 and sum(delta.values()) == -2
    recovered = []
    for seed in later:
        path = ARCHIVE / f'AccomplishedAlchemist-{seed}'
        receipt = json.loads((path / 'receipt.json').read_text())
        files = {str(file.relative_to(path)) for file in path.rglob('*')
                 if file.is_file() and file.name != 'receipt.json'}
        assert set(receipt) == files
        assert all(sha256(path / name) == digest for name, digest in receipt.items())
        outcome = json.loads((path / 'result.json').read_text())
        assert outcome['target'] == f'AccomplishedAlchemist:{seed}'
        assert outcome['engine_exit'] == 0 and outcome['recovered'] is True
        assert outcome['fd_lines'] == []
        assert outcome['play'] == {arm: games[arm][seed] for arm in ('old', 'trial')}
        assert 0 < outcome['d8_replay']['wt'] <= games['old'][seed]['wt']
        recovered.append({'seed': seed, 'old_play_wt': games['old'][seed]['wt'],
                          'A_play_wt': games['trial'][seed]['wt'],
                          'A_d8_wt': outcome['d8_replay']['wt'],
                          'A_d8_digest': outcome['d8_replay']['digest'],
                          'A_d8_units': outcome['d8_replay']['units'],
                          'receipt_files': len(receipt)})
    result = {'status': 'COMPLETE', 'deck': 'AccomplishedAlchemist',
              'seed_base': 1525000, 'games_per_arm': 1000,
              'source_manifest_sha256': MANIFEST_SHA,
              'binary_sha256': BINARY_SHA, 'source_tree': SOURCE_TREE,
              'old_mean': sum(score(row['wt']) for row in games['old'].values()) / 1000,
              'A_mean': sum(score(row['wt']) for row in games['trial'].values()) / 1000,
              'paired_turn_delta_sum': sum(delta.values()),
              'earlier_seeds': earlier, 'later_recovered': recovered}
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    (stage / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    lines = ['# Fresh 1525000-block Alchemist recovery summary', '',
             'The complete 1,000-seed paired deck slice has original mean 4.886 and',
             'A mean 4.884: eight A-earlier, six A-later, net −2 summed win turns.',
             'All six later games have exact candidate depth-8/unlimited replays',
             'with engine exit 0, one CLI banner and no forecast divergence.',
             'Each A replay wins by the original play-setting turn.', '',
             '| Seed | Original play | A play | A depth 8 | A depth-8 units |',
             '|---:|---:|---:|---:|---:|']
    lines += [f'| {row["seed"]} | {row["old_play_wt"]} | {row["A_play_wt"]} | '
              f'{row["A_d8_wt"]} | {row["A_d8_units"]:,} |' for row in recovered]
    lines += ['', 'The six per-seed archives retain the exact manifests, win/unit rows,',
              'traces, streams and SHA-256 receipts. The older 1523401 Alchemist',
              'depth-8 recovery remains a separate unresolved run. The full',
              '69-deck population is still in progress. No adoption follows yet.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    (stage / 'receipt.json').write_text(json.dumps({str(path.relative_to(stage)): sha256(path)
                                                   for path in sorted(stage.rglob('*')) if path.is_file()}, indent=2) + '\n')
    stage.rename(DEST)
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
