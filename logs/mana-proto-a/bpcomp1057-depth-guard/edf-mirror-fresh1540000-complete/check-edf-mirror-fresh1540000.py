#!/usr/bin/env python3
"""Verify every paired EDF mirror screen row and summarize quality and CPU."""

import hashlib
import json
import re
from collections import Counter
from pathlib import Path


OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/edf-mirror-fresh1540000')
FIRST = 1540000
LAST = FIRST + 999
ARMS = ('old', 'trial', 'mirror')
ROW_RE = re.compile(r'^(\S+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')
CPU_RE = re.compile(r'^\[mana-play\] job=(\S+) gi=(\d+) seed=(\d+) .*?game_ns=(\d+) ggi=(\d+) wt=(-?\d+) fp=(\d+)')
FD_RE = re.compile(r'^\[fd-diverge\] seed=(\d+) job=(\S+)')


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def score(wt):
    return wt if wt > 0 else 9


def main():
    meta = json.loads((OUT / 'meta.json').read_text())
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0, meta
    manifest = json.loads((OUT / 'manifest.json').read_text())
    jobs = manifest['jobs']
    assert len(jobs) == 300 and sum(j['games'] for j in jobs) == 3000
    printed = {}
    for line in (OUT / 'batch.out').read_text().splitlines():
        match = ROW_RE.fullmatch(line)
        if match:
            name, games, units, cpu = match.groups()
            assert name not in printed
            printed[name] = {'games': int(games), 'units': int(units), 'cpu_ms': int(cpu)}
    assert set(printed) == {job['name'] for job in jobs}, (len(printed), len(jobs))
    rows = {arm: {} for arm in ARMS}
    by_job = {}
    for job in jobs:
        name = job['name']
        arm = name.split('__', 1)[0]
        assert arm in ARMS and job['games'] == 10
        assert job['flags']['MTG_EDF_EMPTY_M2_MIRROR'] is (arm == 'mirror')
        win_path = OUT / 'wins' / (name + '.wins')
        unit_path = OUT / 'wins' / (name + '.units')
        wins, units = win_path.read_text().splitlines(), unit_path.read_text().splitlines()
        assert len(wins) == len(units) == printed[name]['games'] == 10
        unit_sum = 0
        for offset, (win, unit) in enumerate(zip(wins, units)):
            seed_text, wt_text, digest = win.split()
            unit_seed, unit_text = unit.split()
            seed = int(seed_text)
            assert seed_text == unit_seed and seed == job['seed'] + offset
            assert FIRST <= seed <= LAST and seed not in rows[arm]
            row = {'wt': int(wt_text), 'digest': digest, 'units': int(unit_text)}
            rows[arm][seed] = row
            unit_sum += row['units']
        assert unit_sum == printed[name]['units']
        by_job[name] = {'wins_sha256': sha256(win_path), 'units_sha256': sha256(unit_path),
                        'cpu_ms': printed[name]['cpu_ms'], 'units': unit_sum}
    expected_seeds = set(range(FIRST, LAST + 1))
    ordered_seeds = sorted(expected_seeds)
    assert all(set(rows[arm]) == expected_seeds for arm in ARMS)
    cpu = {arm: {} for arm in ARMS}
    fd = {arm: set() for arm in ARMS}
    for line in (OUT / 'batch.err').read_text().splitlines():
        match = CPU_RE.match(line)
        if match:
            name, gi, seed, ns, ggi, wt, fp = match.groups()
            arm = name.split('__', 1)[0]
            seed = int(seed)
            assert arm in ARMS and name in by_job and int(ggi) == seed
            assert rows[arm][seed]['wt'] == int(wt)
            assert seed not in cpu[arm]
            cpu[arm][seed] = int(ns)
        match = FD_RE.match(line)
        if match:
            seed, name = match.groups()
            arm = name.split('__', 1)[0]
            assert arm in ARMS and FIRST <= int(seed) <= LAST
            fd[arm].add(int(seed))
    assert all(set(cpu[arm]) == expected_seeds for arm in ARMS), {arm: len(cpu[arm]) for arm in ARMS}
    comparisons = {}
    later_old = {}
    for arm in ('trial', 'mirror'):
        faster = [seed for seed in ordered_seeds if score(rows[arm][seed]['wt']) < score(rows['old'][seed]['wt'])]
        slower = [seed for seed in ordered_seeds if score(rows[arm][seed]['wt']) > score(rows['old'][seed]['wt'])]
        later_old[arm] = slower
        comparisons[arm] = {'earlier': len(faster), 'later_or_lost': len(slower),
                            'net_turns': sum(score(rows[arm][s]['wt']) - score(rows['old'][s]['wt'])
                                             for s in ordered_seeds),
                            'later_seeds': slower, 'earlier_seeds': faster}
    changed = [seed for seed in ordered_seeds if rows['trial'][seed]['wt'] != rows['mirror'][seed]['wt']]
    digest_changed = [seed for seed in ordered_seeds if rows['trial'][seed]['digest'] != rows['mirror'][seed]['digest']]
    units_changed = [seed for seed in ordered_seeds if rows['trial'][seed]['units'] != rows['mirror'][seed]['units']]
    mirror_later = [seed for seed in ordered_seeds if score(rows['mirror'][seed]['wt']) > score(rows['trial'][seed]['wt'])]
    mirror_earlier = [seed for seed in ordered_seeds if score(rows['mirror'][seed]['wt']) < score(rows['trial'][seed]['wt'])]
    result = {'status': 'COMPLETE', 'seed_count_per_arm': 1000,
              'source_commit': meta['source_commit'], 'source_tree': meta['source_tree'],
              'binary_sha256': meta['binary_sha256'], 'manifest_sha256': sha256(OUT / 'manifest.json'),
              'comparisons_vs_old': comparisons,
              'mirror_vs_trial': {'earlier': len(mirror_earlier), 'later': len(mirror_later),
                                  'earlier_seeds': mirror_earlier, 'later_seeds': mirror_later,
                                  'win_turn_changed_seeds': changed,
                                  'digest_changed_seeds': digest_changed,
                                  'units_changed_seeds': units_changed},
              'cpu_ns': {arm: sum(cpu[arm].values()) for arm in ARMS},
              'cpu_ratio_mirror_trial': sum(cpu['mirror'].values()) / sum(cpu['trial'].values()),
              'fd_seeds': {arm: sorted(fd[arm]) for arm in ARMS},
              'fd_only_mirror': sorted(fd['mirror'] - fd['old'] - fd['trial']),
              'job_checksums': by_job,
              'rows': {arm: {str(seed): rows[arm][seed] for seed in sorted(rows[arm])} for arm in ARMS}}
    (OUT / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps({key: result[key] for key in ('comparisons_vs_old', 'mirror_vs_trial',
                                                   'cpu_ns', 'cpu_ratio_mirror_trial', 'fd_seeds',
                                                   'fd_only_mirror')}, indent=2))


if __name__ == '__main__':
    main()
