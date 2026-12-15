#!/usr/bin/env python3
"""Archive the exact Dragonstorm 1525413 turn-one decision-host traces."""

import gzip
import hashlib
import json
import shutil
from pathlib import Path


BASE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/bpcomp1057-depth-guard')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
DEST = BASE / 'dragonstorm1525413-turn1-host-complete'
PUBLISHED = BASE / 'full-b24-1525000-complete'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
RUNS = {'p16': 'dragonstorm1525413-p16-file',
        'solve-t1': 'dragonstorm1525413-t1',
        'fsw-t1': 'dragonstorm1525413-fsw-t1'}


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def main():
    assert not DEST.exists()
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists()
    assert sha256(BINARY) == BINARY_SHA
    with gzip.open(PUBLISHED / 'all-games.json.gz', 'rt') as stream:
        published = json.load(stream)['Dragonstorm']
    expected = {arm: published[arm]['1525413'] for arm in ('old', 'trial')}
    stage.mkdir()
    for tag, dirname in RUNS.items():
        source = S8 / dirname
        out = stage / tag
        out.mkdir()
        shutil.copy2(source / 'manifest.json', out / 'manifest.json')
        shutil.copy2(source / 'batch.out', out / 'batch.out')
        with (source / 'batch.err').open('rb') as stream, gzip.open(out / 'batch.err.gz', 'wb') as target:
            shutil.copyfileobj(stream, target)
        wins_dir = out / 'wins'
        wins_dir.mkdir()
        for path in sorted((source / 'wins').glob('*')):
            shutil.copy2(path, wins_dir / path.name)
        jobs = json.loads((source / 'manifest.json').read_text())['jobs']
        assert len(jobs) == 2 and len(list(wins_dir.iterdir())) == 4
        assert sum(': played=' in line for line in (source / 'batch.out').read_text().splitlines()) == 2
        assert '[fd-diverge]' not in (source / 'batch.err').read_text()
        for job in jobs:
            arm = job['name'].split('__', 1)[0]
            assert arm in expected and job['seed'] == job['game_index'] == 1525413 and job['games'] == 1
            seed, turn, digest = (wins_dir / (job['name'] + '.wins')).read_text().split()
            unit_seed, units = (wins_dir / (job['name'] + '.units')).read_text().split()
            assert seed == unit_seed == '1525413'
            assert (int(turn), digest, int(units)) == tuple(expected[arm][key] for key in ('wt', 'digest', 'units'))
    p16 = gzip.open(stage / 'p16/batch.err.gz', 'rt').read()
    fsw = gzip.open(stage / 'fsw-t1/batch.err.gz', 'rt').read()
    solve = gzip.open(stage / 'solve-t1/batch.err.gz', 'rt').read()
    assert 'T1 sm=0 used=15026 limit=18000 cd=4' in p16
    assert 'P4:14293/0/0/1/4' in p16
    assert 'T1 sm=0 used=18000 limit=18000 cd=2' in p16
    assert 'P4:17279/0/0/1/9' in p16
    assert '[fsw]  T1 d4 oppL=19 tc=-1 p=land=Dwarven Hold;Lotus Bloom,Lotus Bloom, fresh=0 after=19 tail=4' in fsw
    assert '[trace] T1' not in solve
    report = ['# Dragonstorm 1525413: turn-one search host', '',
              'The exact published original and A jobs were replayed at shipped',
              '20 ms play settings with the composite flags. Three print-only',
              'diagnostics used the pinned composite Release binary',
              f'`{BINARY_SHA}`. All six raw win turns, digests and search-unit',
              'receipts match the published population; no forecast divergence.', '',
              '| Arm | Published play | T1 leafless depth-4 pass | T1 commitment |',
              '| --- | ---: | --- | --- |',
              '| Original | T4 | 14,293 units, completed, projected T4 | depth 4 |',
              '| A | T5 | 17,279 units, completed, no projected win | depth 2 |', '',
              'The full-search trace shows the original depth-4 line under',
              '`Dwarven Hold; Lotus Bloom; Lotus Bloom` at the turn-one root.',
              'The existing SolveWithLookahead turn-one trace emitted no root',
              'records, so that diagnostic was aimed at the wrong host.',
              'This locates the quality divergence in the turn-one value-play',
              'leafless search. It does not prove why A fails to project the',
              'line, and it does not repair the deck. The candidate and HOLD',
              'verdict remain unchanged.', '',
              'The archive contains all three exact manifests, engine streams,',
              'raw win/unit receipts and a SHA-256 file.']
    (stage / 'report.md').write_text('\n'.join(report) + '\n')
    (stage / 'SHA256SUMS').write_text(''.join(
        f'{sha256(path)}  {path.relative_to(stage)}\n'
        for path in sorted(stage.rglob('*')) if path.is_file()))
    stage.rename(DEST)
    print(DEST)


if __name__ == '__main__':
    main()
