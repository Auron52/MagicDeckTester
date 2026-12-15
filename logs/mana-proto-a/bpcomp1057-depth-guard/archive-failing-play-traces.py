#!/usr/bin/env python3
"""Reconcile and archive paired play traces for the three failing seeds."""

import gzip
import hashlib
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
FIXED_WT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
SOURCE = S8 / 'failing-play-traces-20261215'
DEST = BASE / 'failing-play-traces-complete'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
TARGETS = (
    ('Dragonstorm', 1525305, 'full-b24-1525000-complete'),
    ('Dragonstorm', 1525413, 'full-b24-1525000-complete'),
    ('Goblins', 1526322, 'full-b24-1526000-complete'),
)
ROW_RE = re.compile(r'^(\S+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def expected_jobs():
    jobs, sources = [], {}
    for deck, seed, archive in TARGETS:
        path = BASE / archive / 'manifest.json'
        sources[archive] = sha256(path)
        original = json.loads(path.read_text())['jobs']
        found = [job for job in original
                 if job['name'].startswith((f'old__{deck}_fresh_c', f'trial__{deck}_fresh_c'))
                 and job['seed'] <= seed < job['seed'] + job['games']]
        assert len(found) == 2 and {j['name'].split('__')[0] for j in found} == {'old', 'trial'}
        for job in found:
            job = dict(job)
            job.update(name=f'{job["name"]}_{seed}', seed=seed, game_index=seed, games=1)
            jobs.append(job)
    return jobs, sources


def actions(trace):
    return [(phase['turn'], phase['phase'], phase['actions']) for phase in trace['turns']]


def short_actions(rows):
    return [f'{a.get("type", "?")}:{a.get("cardName", "?")}' for a in rows[:20]]


def main():
    assert sha256(BINARY) == BINARY_SHA
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=FIXED_WT,
                                   text=True).strip() == SOURCE_TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'],
                                       cwd=FIXED_WT).strip()
    meta = json.loads((SOURCE / 'meta.json').read_text())
    jobs, sources = expected_jobs()
    assert meta['source_manifests_sha256'] == sources
    assert meta['binary_sha256'] == BINARY_SHA and meta['source_tree'] == SOURCE_TREE
    assert meta['jobs'] == len(jobs) == 6 and meta['seeds'] == [x[1] for x in TARGETS]
    assert meta['flags'] == {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1',
                             'MTG_DUMP_UNITS': '1', 'MTG_FD_ORACLE': '1'}
    manifest = {'same_seed_inflight': 0, 'jobs': jobs}
    assert json.loads((SOURCE / 'manifest.json').read_text()) == manifest
    assert sha256(SOURCE / 'manifest.json') == meta['manifest_sha256']
    if sys.argv[1:] == ['--preflight']:
        print(json.dumps({'status': meta['status'], 'jobs': len(jobs),
                          'manifest_sha256': meta['manifest_sha256']}))
        return
    assert not sys.argv[1:] and not DEST.exists()
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    summaries = {}
    for line in (SOURCE / 'batch.out').read_text().splitlines():
        match = ROW_RE.fullmatch(line)
        if match:
            name, games, units, cpu = match.groups()
            assert name not in summaries
            summaries[name] = (int(games), int(units), int(cpu))
    assert set(summaries) == {j['name'] for j in jobs}
    err = (SOURCE / 'batch.err').read_text()
    assert '[fd-diverge]' not in err
    assert len(list((SOURCE / 'wins').glob('*.wins'))) == 6
    assert len(list((SOURCE / 'wins').glob('*.units'))) == 6
    assert len(list((SOURCE / 'traces').glob('*.json'))) == 6

    published = {}
    traces = {}
    for deck, seed, archive in TARGETS:
        if archive not in published:
            with gzip.open(BASE / archive / 'all-games.json.gz', 'rt') as stream:
                published[archive] = json.load(stream)
        for job in (j for j in jobs if j['name'].endswith(f'_{seed}')):
            arm = job['name'].split('__')[0]
            expected = published[archive][deck][arm][str(seed)]
            win = SOURCE / 'wins' / (job['name'] + '.wins')
            units = SOURCE / 'wins' / (job['name'] + '.units')
            wline, uline = win.read_text().strip().split(), units.read_text().strip().split()
            assert len(wline) == 3 and len(uline) == 2
            assert int(wline[0]) == int(uline[0]) == seed
            assert (int(wline[1]), wline[2], int(uline[1])) == (
                expected['wt'], expected['digest'], expected['units'])
            assert summaries[job['name']][:2] == (1, int(uline[1]))
            trace = SOURCE / 'traces' / f'{job["name"]}_gi{seed}.json'
            data = json.loads(trace.read_text())
            assert data['seed'] == seed and data['result']['turn'] == expected['wt']
            traces[(deck, seed, arm)] = data

    comparisons = []
    for deck, seed, _ in TARGETS:
        old, trial = traces[(deck, seed, 'old')], traces[(deck, seed, 'trial')]
        before, after = actions(old), actions(trial)
        first = next((i for i in range(min(len(before), len(after))) if before[i] != after[i]),
                     min(len(before), len(after)) if len(before) != len(after) else None)
        detail = None
        if first is not None:
            a = before[first] if first < len(before) else None
            b = after[first] if first < len(after) else None
            detail = {'phase_index': first,
                      'old': None if a is None else {'turn': a[0], 'phase': a[1], 'actions': short_actions(a[2])},
                      'trial': None if b is None else {'turn': b[0], 'phase': b[1], 'actions': short_actions(b[2])}}
        comparisons.append({'deck': deck, 'seed': seed,
                            'old_win_turn': old['result']['turn'], 'trial_win_turn': trial['result']['turn'],
                            'opening_hand_equal': old['openingHand'] == trial['openingHand'],
                            'first_action_divergence': detail})

    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists()
    shutil.copytree(SOURCE, stage)
    (stage / 'comparisons.json').write_text(json.dumps(comparisons, indent=2) + '\n')
    lines = ['# Paired play traces for the three failing seeds', '',
             'The six exact-candidate play-setting replays exited 0. Every win turn,',
             'digest and unit row matches its complete published population; all six',
             'game traces agree with those win turns. No forecast divergence was emitted.', '',
             '| Deck | Seed | Original | A | First action difference |',
             '|---|---:|---:|---:|---|']
    for row in comparisons:
        first = row['first_action_divergence']
        place = 'none' if first is None else (f'turn {first["trial"]["turn"]}, '
                f'{first["trial"]["phase"]}' if first['trial'] else 'after original trace')
        lines.append(f'| {row["deck"]} | {row["seed"]} | {row["old_win_turn"]} | '
                     f'{row["trial_win_turn"]} | {place} |')
    lines += ['', 'The detailed first-difference actions are in `comparisons.json`.',
              'A first action difference locates divergence; it does not by itself',
              'prove which search or payment decision caused it.',
              'The raw engine streams, manifests, win/unit rows and complete traces',
              'are retained here with SHA-256 receipt. No default changed.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    (stage / 'receipt.json').write_text(json.dumps({'files_sha256': {
        str(path.relative_to(stage)): sha256(path)
        for path in sorted(stage.rglob('*')) if path.is_file()}}, indent=2) + '\n')
    stage.rename(DEST)
    print(json.dumps({'archive': str(DEST), 'rows_checked': 6, 'comparisons': comparisons}))


if __name__ == '__main__':
    main()
