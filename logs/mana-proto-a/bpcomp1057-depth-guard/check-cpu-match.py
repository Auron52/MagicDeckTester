#!/usr/bin/env python3
"""Verify and archive the terminal serial matched composite CPU replay."""

import gzip
import hashlib
import json
import math
import re
import shutil
import subprocess
import tarfile
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = S8 / 'bpcomp1057dg-cpu-match'
DEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/cpu-match-complete'
ORDER = ('frozen1', 'candidate1', 'candidate2', 'frozen2')
NAME_RE = re.compile(r'(old|trial)__(.+)_fresh_c([0-3])')
BINARIES = {
    'frozen': (S8 / 'mtg-i137-fd', '9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af'),
    'candidate': (S8 / 'bpcomp1057/mtg-bpc1-dg', 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'),
}


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def game_rows(path, fields):
    rows = {}
    for line in path.read_text().splitlines():
        row = line.split()
        assert len(row) == fields, (path, line)
        seed = int(row[0])
        assert seed not in rows
        rows[seed] = row[1:]
    return rows


def main():
    assert not DEST.exists(), DEST
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] == 'COMPLETE', 'CPU replay is still running or failed'
    assert tuple(meta['order']) == ORDER and set(meta['runs']) == set(ORDER)
    assert meta['jobs_per_run'] == 80 and meta['games_per_run'] == 800
    assert meta['cpu_affinity'] == [2]
    tail = meta['background_tail_at_start']
    assert tail['status'] in ('RUNNING', 'COMPLETE', 'FAILED')
    if tail['status'] == 'RUNNING':
        assert tail['pid'] == 676305 and set(tail['affinity']) <= {0, 1}
    assert meta['source_manifest_sha256'] == '30ee35a5128312f92be8109ce9688d982c93254588c645c6f333c59655248523'
    assert meta['binary_sha256'] == {arm: pair[1] for arm, pair in BINARIES.items()}
    for binary, expected in BINARIES.values():
        assert sha256(binary) == expected
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=MAIN, text=True).strip() == 'af72a96edba169359c4d9b0ca5653be1109c6c9a'
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE, text=True).strip() == '949c0e3d77b59231a04f6c6305b34a6a76b31b12'

    manifest = json.loads((SOURCE / 'manifest.json').read_text())
    archived = json.loads((MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/q1-complete/manifest.json').read_text())
    assert manifest['same_seed_inflight'] == 0
    assert manifest['jobs'] == [job for job in archived['jobs'] if NAME_RE.fullmatch(job['name'])]
    assert len(manifest['jobs']) == 80
    published = {
        'frozen': json.load(gzip.open(MAIN / 'logs/mana-proto-a/fresh1049-complete/all-games.json.gz', 'rt')),
        'candidate': json.load(gzip.open(MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/q1-complete/all-games.json.gz', 'rt')),
    }
    counts = {}
    for label in ORDER:
        arm = re.sub(r'\d+$', '', label)
        run = meta['runs'][label]
        assert run['engine_exit'] == 0 and len(run['rows']) == 80
        assert run['total_cpu_ms'] == sum(row['cpu_ms'] for row in run['rows'].values())
        counts[label] = run['total_cpu_ms']
        directory = SOURCE / label
        games = 0
        for job in manifest['jobs']:
            name = job['name']
            side, deck, _ = NAME_RE.fullmatch(name).groups()
            row = run['rows'][name]
            wins = directory / 'wins' / (name + '.wins')
            units = directory / 'wins' / (name + '.units')
            assert sha256(wins) == row['wins_sha256']
            assert sha256(units) == row['units_sha256']
            w = game_rows(wins, 3)
            u = game_rows(units, 2)
            assert set(w) == set(u) == set(range(job['seed'], job['seed'] + job['games']))
            assert row['games'] == len(w) == job['games']
            assert row['units'] == sum(int(fields[0]) for fields in u.values())
            for seed, fields in w.items():
                expected = published[arm][deck][side][str(seed)]
                assert (int(fields[0]), fields[1], int(u[seed][0])) == (expected['wt'], expected['digest'], expected['units'])
            games += len(w)
        assert games == 800
    ratio = math.sqrt(counts['candidate1'] * counts['candidate2'] /
                      (counts['frozen1'] * counts['frozen2']))
    units = {'frozen': 0, 'candidate': 0}
    win_changes = digest_changes = 0
    for job in manifest['jobs']:
        side, deck, _ = NAME_RE.fullmatch(job['name']).groups()
        for seed in range(job['seed'], job['seed'] + job['games']):
            old = published['frozen'][deck][side][str(seed)]
            new = published['candidate'][deck][side][str(seed)]
            units['frozen'] += old['units']
            units['candidate'] += new['units']
            win_changes += old['wt'] != new['wt']
            digest_changes += old['digest'] != new['digest']
    result = {'status': 'COMPLETE', 'scope': 'ten q1 decks, four ten-game chunks per arm, 800 games per pass',
              'total_cpu_ms': counts, 'games_verified_against_published': {label: 800 for label in ORDER},
              'candidate_over_frozen_geometric_ratio': ratio,
              'deterministic_units': units, 'candidate_over_frozen_units_ratio': units['candidate'] / units['frozen'],
              'candidate_vs_frozen_win_changes': win_changes, 'candidate_vs_frozen_digest_changes': digest_changes,
              'frozen_repeat_ratio': counts['frozen2'] / counts['frozen1'],
              'candidate_repeat_ratio': counts['candidate2'] / counts['candidate1']}
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    for name in ('manifest.json', 'meta.json'):
        shutil.copy2(SOURCE / name, stage / name)
    (stage / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    with tarfile.open(stage / 'runs.tar.gz', 'w:gz') as archive:
        for label in ORDER:
            for path in sorted((SOURCE / label).rglob('*')):
                if path.is_file():
                    archive.add(path, arcname=str(path.relative_to(SOURCE)))
    lines = ['# Matched composite CPU replay', '',
             'Frozen i137 and guard-on composite ran the same 80 q1 jobs (800 games)'
             ' serially in frozen/candidate/candidate/frozen order, one worker per pass.',
             'Both source trees, both binary hashes and the archived job templates were pinned.',
             'Every pass exited 0; all win turns, digests and units match published per-game data.', '',
             '| Pass | In-game thread CPU ms |', '|---|---:|']
    lines += [f'| {label} | {counts[label]:,} |' for label in ORDER]
    lines += ['', f'Candidate/frozen geometric ABBA ratio: **{ratio:.6f}**.',
              f'Frozen repeat ratio: {result["frozen_repeat_ratio"]:.6f}; candidate repeat ratio: {result["candidate_repeat_ratio"]:.6f}.',
              f'Deterministic units: frozen {units["frozen"]:,}, candidate {units["candidate"]:,} '
              f'(ratio {result["candidate_over_frozen_units_ratio"]:.6f}); '
              f'{win_changes} win-turn and {digest_changes} digest changes.',
              'This is a focused matched q1 CPU sample. It is not an all-deck CPU estimate or the adoption gate.',
              f'CPU passes were pinned to core 2. Alchemist d8 tail at start: {tail}.',
              'The one-core background tail is recorded; ABBA repeat ratios show observed drift but cannot prove zero shared-cache interference.',
              '`runs.tar.gz` preserves all pass streams and 640 win/unit files; `receipt.json` hashes the archive.']
    (stage / 'report.md').write_text('\n'.join(lines) + '\n')
    (stage / 'receipt.json').write_text(json.dumps(
        {str(p.relative_to(stage)): sha256(p) for p in sorted(stage.rglob('*')) if p.is_file()}, indent=2) + '\n')
    stage.rename(DEST)
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
