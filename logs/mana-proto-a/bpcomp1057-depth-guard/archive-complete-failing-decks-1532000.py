#!/usr/bin/env python3
"""Archive the two complete strict-quality decks while the fourth batch runs."""

import hashlib
import json
import re
import tarfile
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = S8 / 'bpcomp1057dg-full-shipped-1532000'
DEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1532000-failing-decks-interim'
DECKS = ('Dragonstorm', 'Goblins')
MANIFEST_SHA = '837f21a25f3dbe08fabc9c3e1550d381a03c2a3d696ad3e0aaa5a101565b8fa9'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
SUMMARY = re.compile(r'^(old|trial)__(Dragonstorm|Goblins)_fresh_c(\d+): '
                     r'played=(\d+) avg=\S+ digest=\S+ ms=(\d+) units=(\d+) cpu=(\d+)$')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def read_rows(path, fields, expected):
    lines = path.read_text().splitlines()
    assert len(lines) == 10, path
    rows = {}
    for line in lines:
        parts = line.split()
        assert len(parts) == fields, (path, line)
        seed = int(parts[0])
        assert seed not in rows, (path, seed)
        rows[seed] = parts[1:]
    assert set(rows) == expected, path
    return rows


def main():
    assert not DEST.exists(), DEST
    assert sha256(SOURCE / 'manifest.json') == MANIFEST_SHA
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] in ('RUNNING', 'ENGINE_COMPLETE', 'COMPLETE')
    assert meta['binary_sha256'] == BINARY_SHA and meta['source_tree'] == SOURCE_TREE
    assert meta['seed_base'] == 1532000 and meta['games_per_arm'] == 1000
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1',
                                           'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    assert sha256(S8 / 'bpcomp1057/mtg-bpc1-dg') == BINARY_SHA
    manifest = json.loads((SOURCE / 'manifest.json').read_text())
    jobs = {job['name']: job for job in manifest['jobs']}
    summary_lines = {}
    for line in (SOURCE / 'batch.out').read_text().splitlines():
        match = SUMMARY.fullmatch(line)
        if match:
            arm, deck, chunk, games, ms, units, cpu = match.groups()
            key = (deck, arm, int(chunk))
            assert key not in summary_lines, key
            summary_lines[key] = {'line': line, 'games': int(games),
                                  'wall_ms': int(ms), 'units': int(units),
                                  'thread_cpu_ms': int(cpu)}
    selected = []
    paths = []
    result = {}
    for deck in DECKS:
        per_arm = {}
        for arm in ('old', 'trial'):
            wins, units, summaries = {}, {}, []
            for chunk in range(100):
                name = f'{arm}__{deck}_fresh_c{chunk}'
                job = jobs[name]
                assert job['games'] == 10 and job['seed'] == 1532000 + 10 * chunk
                assert job['game_index'] == job['seed']
                selected.append(job)
                expected = set(range(job['seed'], job['seed'] + 10))
                win_path = SOURCE / 'wins' / (name + '.wins')
                unit_path = SOURCE / 'wins' / (name + '.units')
                rows = read_rows(win_path, 3, expected)
                urows = read_rows(unit_path, 2, expected)
                assert all(re.fullmatch(r'[0-9a-f]{16}', v[1]) for v in rows.values())
                assert not set(wins).intersection(rows)
                wins.update({seed: (int(v[0]), v[1]) for seed, v in rows.items()})
                units.update({seed: int(v[0]) for seed, v in urows.items()})
                paths += [win_path, unit_path]
                summary = summary_lines[deck, arm, chunk]
                assert summary['games'] == 10
                assert sum(units[seed] for seed in expected) == summary['units']
                summaries.append(summary)
            assert set(wins) == set(units) == set(range(1532000, 1533000))
            per_arm[arm] = {'wins': wins, 'units': units, 'summaries': summaries}
        old, trial = per_arm['old'], per_arm['trial']
        score = lambda wt: wt if wt > 0 else 9
        changes = [{'seed': seed, 'old_wt': old['wins'][seed][0],
                    'A_wt': trial['wins'][seed][0]}
                   for seed in sorted(old['wins'])
                   if score(old['wins'][seed][0]) != score(trial['wins'][seed][0])]
        result[deck] = {
            'seeds': 1000,
            'old_turn_sum': sum(score(v[0]) for v in old['wins'].values()),
            'A_turn_sum': sum(score(v[0]) for v in trial['wins'].values()),
            'win_turn_changes': changes,
            'digest_changes': sum(old['wins'][seed][1] != trial['wins'][seed][1]
                                  for seed in old['wins']),
            'old_units': sum(old['units'].values()),
            'A_units': sum(trial['units'].values()),
            'old_thread_cpu_ms': sum(x['thread_cpu_ms'] for x in old['summaries']),
            'A_thread_cpu_ms': sum(x['thread_cpu_ms'] for x in trial['summaries']),
        }
    assert len(selected) == 400 and len(paths) == 800
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    (stage / 'manifest_subset.json').write_text(json.dumps({'same_seed_inflight': 0,
                                                            'jobs': selected}, indent=2) + '\n')
    (stage / 'batch_rows.txt').write_text('\n'.join(summary_lines[key]['line']
                                               for key in sorted(summary_lines)) + '\n')
    (stage / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    with tarfile.open(stage / 'game_rows.tar.gz', 'w:gz') as archive:
        for path in sorted(paths):
            archive.add(path, arcname=str(path.relative_to(SOURCE)))
    receipt = {'full_manifest_sha256': MANIFEST_SHA,
               'binary_sha256': BINARY_SHA, 'source_tree': SOURCE_TREE,
               'population_meta_status_at_archive': meta['status'],
               'files_sha256': {path.name: sha256(path) for path in sorted(stage.iterdir())}}
    (stage / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    stage.rename(DEST)
    print(json.dumps({'archive': str(DEST), 'result': result}))


if __name__ == '__main__':
    main()
