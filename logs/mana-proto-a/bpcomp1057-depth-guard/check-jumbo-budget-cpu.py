#!/usr/bin/env python3
"""Verify and archive the matched 20-vs-24 ms Jumbo CPU replay."""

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
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = S8 / 'bpcomp1057dg-jumbo-budget-cpu'
DEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-budget-cpu-complete'
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-i137five-complete'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BASE_SHA = 'a46450423489944476e3d4e94854c666936a2043fe85e8b8f4a23dadcb01db0e'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
ORDER = ('b20_1', 'b24_1', 'b24_2', 'b20_2')
CHUNKS = set(range(0, 20)) | set(range(100, 120))
JOB_RE = re.compile(r'(old|trial)__JumboCactuar_fresh_c(\d+)')


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def game_rows(path, fields):
    rows = {}
    for line in path.read_text().splitlines():
        parts = line.split()
        assert len(parts) == fields, (path, line)
        seed = int(parts[0])
        assert seed not in rows
        rows[seed] = parts[1:]
    return rows


def score(turn):
    return turn if turn > 0 else 9


def main():
    assert not DEST.exists(), DEST
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] == 'COMPLETE' and tuple(meta['order']) == ORDER
    assert meta['jobs_per_pass'] == 80 and meta['games_per_pass'] == 800
    assert meta['cpu_affinity'] == [2]
    tail = meta['background_tail_at_start']
    assert tail['status'] in ('RUNNING', 'COMPLETE', 'FAILED')
    if tail['status'] == 'RUNNING':
        assert tail['pid'] == 676305 and set(tail['affinity']) <= {0, 1}
    assert set(meta['chunks']) == CHUNKS and set(meta['runs']) == set(ORDER)
    assert meta['source_manifest_sha256'] == sha256(BASE / 'manifest.json') == BASE_SHA
    assert meta['binary_sha256'] == sha256(BINARY) == BINARY_SHA
    assert meta['source_tree'] == SOURCE_TREE
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    candidate = MAIN.parent / 'mana-proto-a-fd'
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=candidate, text=True).strip() == SOURCE_TREE
    base = json.loads((BASE / 'manifest.json').read_text())
    selected = [job for job in base['jobs'] if (m := JOB_RE.fullmatch(job['name'])) and int(m.group(2)) in CHUNKS]
    assert len(selected) == 80
    archived = json.load(gzip.open(BASE / 'all-games.json.gz', 'rt'))['JumboCactuar']
    cpu = {}
    run_games = {}
    for label in ORDER:
        budget = int(label[1:3])
        directory = SOURCE / label
        manifest = json.loads((directory / 'manifest.json').read_text())
        assert manifest == {'same_seed_inflight': 0,
                            'jobs': [dict(job, budget_ms=budget) for job in selected]}
        run = meta['runs'][label]
        assert run['engine_exit'] == 0 and len(run['rows']) == 80
        assert run['total_cpu_ms'] == sum(row['cpu_ms'] for row in run['rows'].values())
        banners = {}
        for line in (directory / 'batch.err').read_text().splitlines():
            match = re.match(r'^\[play\] (\S+) depth=(\d+) budget=(\d+)ms source=(.+)$', line)
            if match:
                name, depth, ms, origin = match.groups()
                assert name not in banners
                banners[name] = (int(depth), int(ms), origin)
        assert set(banners) == {job['name'] for job in selected}
        assert all(banners[job['name']][:2] == (6, budget) and 'cli(budget)' in banners[job['name']][2]
                   for job in selected)
        rows = {'old': {}, 'trial': {}}
        for job in selected:
            name = job['name']
            arm = JOB_RE.fullmatch(name).group(1)
            wpath = directory / 'wins' / (name + '.wins')
            upath = directory / 'wins' / (name + '.units')
            assert sha256(wpath) == run['rows'][name]['wins_sha256']
            assert sha256(upath) == run['rows'][name]['units_sha256']
            wins = game_rows(wpath, 3)
            units = game_rows(upath, 2)
            assert set(wins) == set(units) == set(range(job['seed'], job['seed'] + job['games']))
            assert run['rows'][name]['games'] == job['games']
            assert run['rows'][name]['units'] == sum(int(value[0]) for value in units.values())
            for seed, value in wins.items():
                assert seed not in rows[arm]
                row = {'wt': int(value[0]), 'digest': value[1], 'units': int(units[seed][0])}
                rows[arm][seed] = row
                if budget == 20:
                    baseline = archived[arm][str(seed)]
                    assert row == {field: baseline[field] for field in row}
        seeds = set(range(1519000, 1519200)) | set(range(1520000, 1520200))
        assert set(rows['old']) == set(rows['trial']) == seeds
        cpu[label] = run['total_cpu_ms']
        run_games[label] = rows
    for budget in ('b20', 'b24'):
        assert run_games[budget + '_1'] == run_games[budget + '_2']
    ratio = math.sqrt(cpu['b24_1'] * cpu['b24_2'] / (cpu['b20_1'] * cpu['b20_2']))
    games = {budget: run_games[budget + '_1'] for budget in ('b20', 'b24')}
    quality = {}
    units = {}
    for budget, arms in games.items():
        deltas = [score(arms['trial'][seed]['wt']) - score(arms['old'][seed]['wt'])
                  for seed in sorted(arms['old'])]
        quality[budget] = {'paired_turn_delta_sum': sum(deltas),
                           'A_earlier': sum(delta < 0 for delta in deltas),
                           'A_later': sum(delta > 0 for delta in deltas)}
        units[budget] = {arm: sum(row['units'] for row in arms[arm].values()) for arm in arms}
    budget_changes = {arm: [{'seed': seed, 'b20_wt': games['b20'][arm][seed]['wt'],
                             'b24_wt': games['b24'][arm][seed]['wt']}
                            for seed in sorted(games['b20'][arm])
                            if games['b20'][arm][seed]['wt'] != games['b24'][arm][seed]['wt']]
                      for arm in ('old', 'trial')}
    result = {'status': 'COMPLETE', 'scope': '400 matched Jumbo seeds per arm; 800 games per pass; serial ABBA',
              'cpu_ms': cpu, 'b24_over_b20_geometric_cpu_ratio': ratio,
              'b20_repeat_ratio': cpu['b20_2'] / cpu['b20_1'],
              'b24_repeat_ratio': cpu['b24_2'] / cpu['b24_1'],
              'units': units, 'quality': quality, 'budget_turn_changes': budget_changes}
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    shutil.copy2(SOURCE / 'meta.json', stage / 'meta.json')
    (stage / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    with tarfile.open(stage / 'runs.tar.gz', 'w:gz') as archive:
        for label in ORDER:
            for path in sorted((SOURCE / label).rglob('*')):
                if path.is_file():
                    archive.add(path, arcname=str(path.relative_to(SOURCE)))
    lines = ['# Matched Jumbo 20 ms versus 24 ms CPU replay', '',
             'The candidate binary replayed 400 matched shipped Jumbo seeds per arm in',
             'serial 20/24/24/20 order, one worker per pass. Both known 20 ms loss',
             'seeds are included. The source, binary, manifest templates and shared',
             'flags were pinned. Every 20 ms win turn, digest and unit row matches',
             'the published 5,000-seed candidate population; repeats at each budget',
             'are identical. All passes exited 0.', '',
             '| Pass | In-game thread CPU ms |', '|---|---:|']
    lines += [f'| {label} | {cpu[label]:,} |' for label in ORDER]
    lines += ['', f'24/20 ms geometric ABBA CPU ratio: **{ratio:.6f}**.',
              f'20 ms repeat ratio {result["b20_repeat_ratio"]:.6f}; '
              f'24 ms repeat ratio {result["b24_repeat_ratio"]:.6f}.',
              f'At 20 ms: A earlier {quality["b20"]["A_earlier"]}, '
              f'later {quality["b20"]["A_later"]}, paired turn sum '
              f'{quality["b20"]["paired_turn_delta_sum"]:+d}.',
              f'At 24 ms: A earlier {quality["b24"]["A_earlier"]}, '
              f'later {quality["b24"]["A_later"]}, paired turn sum '
              f'{quality["b24"]["paired_turn_delta_sum"]:+d}.',
              f'Deterministic units old/A: 20 ms {units["b20"]["old"]:,}/{units["b20"]["trial"]:,}; '
              f'24 ms {units["b24"]["old"]:,}/{units["b24"]["trial"]:,}.',
              f'Budget changes: original {budget_changes["old"]}; A {budget_changes["trial"]}.',
              'This focused CPU sample measures the budget change on these 400 seeds.',
              'It is not an all-deck CPU estimate or an adoption decision.',
              f'CPU passes were pinned to core 2. Alchemist d8 tail at start: {tail}.',
              'The one-core background tail is recorded; ABBA repeat ratios show observed drift but cannot prove zero shared-cache interference.',
              '`runs.tar.gz` preserves every pass stream and win/unit row.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    (stage / 'receipt.json').write_text(json.dumps({str(path.relative_to(stage)): sha256(path)
                                                   for path in sorted(stage.rglob('*')) if path.is_file()}, indent=2) + '\n')
    stage.rename(DEST)
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
