#!/usr/bin/env python3
"""Verify and publish a comparison-only matched Jumbo budget population.

Set JUMBO_BUDGET_MS=24 for the 24 ms follow-up; the default is 40 ms.
"""

import gzip
import hashlib
import json
import os
import re
import shutil
import subprocess
import tarfile
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
BUDGET = int(os.environ.get('JUMBO_BUDGET_MS', '40'))
assert BUDGET in (24, 40)
SOURCE = S8 / f'bpcomp1057dg-jumbo-b{BUDGET}'
DEST = MAIN / f'logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-b{BUDGET}-complete'
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-i137five-complete'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
BASE_SHA = 'a46450423489944476e3d4e94854c666936a2043fe85e8b8f4a23dadcb01db0e'
NAME_RE = re.compile(r'(old|trial)__JumboCactuar_fresh_c(\d+)')
ROW_RE = re.compile(r'^(\S+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)$')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def rows(path, fields):
    found = {}
    for line in path.read_text().splitlines():
        row = line.split()
        assert len(row) == fields, (path, line)
        seed = int(row[0])
        assert seed not in found
        found[seed] = row[1:]
    return found


def scored_turn(wt):
    return wt if wt > 0 else 9


def main():
    assert not DEST.exists(), DEST
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] == 'COMPLETE' and meta['engine_exit'] == 0, 'comparison still running or failed'
    assert meta['binary_sha256'] == BINARY_SHA and sha256(BINARY) == BINARY_SHA
    assert meta['source_tree'] == SOURCE_TREE
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE, text=True).strip() == SOURCE_TREE
    assert meta['source_manifest_sha256'] == sha256(BASE / 'manifest.json') == BASE_SHA
    assert meta['jobs'] == 1000 and meta['games'] == 10000
    assert meta['budget_ms'] == BUDGET and meta['workers'] == 1 and meta['rss_cap_gb'] == 4
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    source_jobs = json.loads((BASE / 'manifest.json').read_text())['jobs']
    jobs = json.loads((SOURCE / 'manifest.json').read_text())['jobs']
    assert len(jobs) == len(source_jobs) == 1000
    for old, new in zip(source_jobs, jobs):
        assert new == {**old, 'budget_ms': BUDGET}
        assert NAME_RE.fullmatch(new['name']) and new['games'] == 10

    err = (SOURCE / 'batch.err').read_text()
    banners = re.findall(r'^\[play\] (\S+) depth=(\d+) budget=(\d+)ms source=([^\n]+)$', err, re.MULTILINE)
    assert len(banners) == 1000 and {name for name, *_ in banners} == {j['name'] for j in jobs}
    assert all(depth == '6' and int(budget) == BUDGET and 'cli(budget)' in source for _, depth, budget, source in banners)
    fd = [line for line in err.splitlines() if '[fd-diverge]' in line]
    batch_rows = {}
    for line in (SOURCE / 'batch.out').read_text().splitlines():
        match = ROW_RE.fullmatch(line)
        if match:
            name, games, units, cpu = match.groups()
            assert name not in batch_rows
            batch_rows[name] = (int(games), int(units), int(cpu))
    assert set(batch_rows) == {j['name'] for j in jobs}
    current = {'old': {}, 'trial': {}}
    cpu_ms = {'old': 0, 'trial': 0}
    for job in jobs:
        name = job['name']
        side, _ = NAME_RE.fullmatch(name).groups()
        w = rows(SOURCE / 'wins' / (name + '.wins'), 3)
        u = rows(SOURCE / 'wins' / (name + '.units'), 2)
        assert set(w) == set(u) == set(range(job['seed'], job['seed'] + 10))
        assert batch_rows[name][:2] == (10, sum(int(x[0]) for x in u.values()))
        cpu_ms[side] += batch_rows[name][2]
        for seed, fields in w.items():
            assert seed not in current[side]
            wt, digest = int(fields[0]), fields[1]
            assert -1 <= wt <= 8 and re.fullmatch('[0-9a-f]{16}', digest)
            current[side][seed] = {'wt': wt, 'digest': digest, 'units': int(u[seed][0])}
    assert set(current['old']) == set(current['trial']) == set(range(1519000, 1524000))
    prior = json.load(gzip.open(BASE / 'all-games.json.gz', 'rt'))['JumboCactuar']
    earlier = later = recovered = lost = equal = 0
    changed = {'old': {'wt': 0, 'digest': 0, 'units': 0}, 'trial': {'wt': 0, 'digest': 0, 'units': 0}}
    turn_changes = []
    for seed in sorted(current['old']):
        for side in ('old', 'trial'):
            a = current[side][seed]
            b = prior[side][str(seed)]
            for field in changed[side]:
                changed[side][field] += a[field] != b[field]
        old, trial = current['old'][seed], current['trial'][seed]
        diff = scored_turn(trial['wt']) - scored_turn(old['wt'])
        if diff < 0: earlier += 1
        elif diff > 0: later += 1
        else: equal += 1
        if old['wt'] < 0 and trial['wt'] > 0: recovered += 1
        if old['wt'] > 0 and trial['wt'] < 0: lost += 1
        if diff:
            turn_changes.append({'seed': seed, 'old_wt': old['wt'], 'trial_wt': trial['wt'], 'delta': diff,
                                 'b20_old_wt': prior['old'][str(seed)]['wt'],
                                 'b20_trial_wt': prior['trial'][str(seed)]['wt']})
    delta = sum(x['delta'] for x in turn_changes)
    assert earlier + later + equal == 5000
    result = {'status': 'COMPLETE', 'scope': f'candidate guard-on Jumbo, seeds 1519000–1523999, 5000 per arm, budget {BUDGET} ms',
              'jobs': 1000, 'games': 10000, 'cli_banners': len(banners), 'fd_lines': fd,
              'earlier': earlier, 'later': later, 'same_turn': equal, 'recovered': recovered, 'lost': lost,
              'paired_turn_delta_sum': delta, 'paired_mean_delta': delta / 5000,
              'mean_old': sum(scored_turn(x['wt']) for x in current['old'].values()) / 5000,
              'mean_trial': sum(scored_turn(x['wt']) for x in current['trial'].values()) / 5000,
              'cpu_ms': cpu_ms, 'trial_over_old_cpu_ratio': cpu_ms['trial'] / cpu_ms['old'],
              'units': {side: sum(x['units'] for x in current[side].values()) for side in current},
              'vs_b20_changes': changed, 'turn_changes': turn_changes}
    result['trial_over_old_units_ratio'] = result['units']['trial'] / result['units']['old']
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    for name in ('manifest.json', 'meta.json'):
        shutil.copy2(SOURCE / name, stage / name)
    with gzip.open(stage / 'all-games.json.gz', 'wt') as out:
        json.dump({'JumboCactuar': {side: {str(seed): row for seed, row in current[side].items()}
                                    for side in current}}, out, sort_keys=True)
    with gzip.open(stage / 'batch.out.gz', 'wb') as out:
        out.write((SOURCE / 'batch.out').read_bytes())
    with gzip.open(stage / 'batch.err.gz', 'wb') as out:
        out.write((SOURCE / 'batch.err').read_bytes())
    with tarfile.open(stage / 'wins.tar.gz', 'w:gz') as archive:
        for path in sorted((SOURCE / 'wins').glob('*')):
            archive.add(path, arcname=path.name)
    (stage / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    lines = [f'# Comparison-only Jumbo {BUDGET} ms play budget', '',
             'The guard-on composite candidate ran the exact matched 5,000 seeds per arm from the published',
             f'Jumbo 20 ms population, with only each job\'s budget changed to {BUDGET} ms. The depth remained',
             'the deck\'s play depth 6. The binary, source tree and both shared comparison flags were pinned.',
             f'All 10,000 games completed: {len(banners)} play banners, {len(fd)} forecast divergences.', '',
             f'Original mean {result["mean_old"]:.4f}; A mean {result["mean_trial"]:.4f}; paired delta {result["paired_mean_delta"]:+.4f}.',
             f'{earlier} A earlier, {later} A later, {equal} same-turn; {recovered} recovered, {lost} lost.',
             f'A/original CPU {result["trial_over_old_cpu_ratio"]:.4f}; units {result["trial_over_old_units_ratio"]:.4f}.',
             f'Against candidate 20 ms: old changed {changed["old"]}; A changed {changed["trial"]}.', '',
             'This is a comparison-only deck budget experiment. No shipped profile, source default, ground truth',
             'or adoption state changed. It does not waive the existing 20 ms per-deck quality failure.', '',
             '## Paired turn changes', '']
    if turn_changes:
        lines += ['| Seed | Original | A | Delta | At 20 ms original/A |', '|---:|---:|---:|---:|---:|']
        lines += [f'| {x["seed"]} | {x["old_wt"]} | {x["trial_wt"]} | {x["delta"]:+d} | '
                  f'{x["b20_old_wt"]}/{x["b20_trial_wt"]} |' for x in turn_changes]
    else:
        lines.append('None.')
    (stage / 'report.md').write_text('\n'.join(lines) + '\n')
    (stage / 'receipt.json').write_text(json.dumps(
        {str(p.relative_to(stage)): sha256(p) for p in sorted(stage.rglob('*')) if p.is_file()}, indent=2) + '\n')
    stage.rename(DEST)
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
