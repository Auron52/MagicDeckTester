#!/usr/bin/env python3
"""Verify 6,000 mirror-on EDF games against six published original/A blocks."""

import gzip
import hashlib
import json
import re
from pathlib import Path


BASE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/bpcomp1057-depth-guard')
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/edf-mirror-heldout-six')
BLOCKS = {
    1524000: 'full-complete', 1525000: 'full-b24-1525000-complete',
    1526000: 'full-b24-1526000-complete', 1532000: 'full-shipped-1532000-complete',
    1533000: 'full-shipped-1533000-complete', 1534000: 'full-shipped-1534000-complete',
}
JOB_RE = re.compile(r'^mirror__EldraziDisplacerFlicker_(\d+)_c(\d+)$')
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
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    jobs = json.loads((OUT / 'manifest.json').read_text())['jobs']
    assert len(jobs) == 600 and sum(job['games'] for job in jobs) == 6000
    published = {}
    source_hashes = {}
    fd_baseline = {'old': set(), 'trial': set()}
    for block, archive in BLOCKS.items():
        path = BASE / archive / 'all-games.json.gz'
        source_hashes[str(block)] = sha256(path)
        with gzip.open(path, 'rt') as stream:
            published[block] = json.load(stream)['EldraziDisplacerFlicker']
        for arm in ('old', 'trial'):
            assert len(published[block][arm]) == 1000
        with gzip.open(BASE / archive / 'batch.err.gz', 'rt', errors='replace') as stream:
            for line in stream:
                m = FD_RE.match(line)
                if m and m.group(2).startswith(('old__EldraziDisplacerFlicker_',
                                                  'trial__EldraziDisplacerFlicker_')):
                    fd_baseline[m.group(2).split('__', 1)[0]].add(int(m.group(1)))
    printed = {}
    for line in (OUT / 'batch.out').read_text().splitlines():
        m = ROW_RE.fullmatch(line)
        if m:
            name, games, units, cpu = m.groups()
            assert name not in printed
            printed[name] = {'games': int(games), 'units': int(units), 'cpu_ms': int(cpu)}
    assert set(printed) == {job['name'] for job in jobs}
    mirror = {}
    job_checksums = {}
    for job in jobs:
        name = job['name']
        m = JOB_RE.fullmatch(name)
        assert m, name
        block, chunk = map(int, m.groups())
        assert block in BLOCKS and 0 <= chunk < 100
        assert job['seed'] == job['game_index'] == block + 10 * chunk
        assert job['games'] == printed[name]['games'] == 10
        assert job['flags']['MTG_EDF_EMPTY_M2_MIRROR'] is True
        win_path = OUT / 'wins' / (name + '.wins')
        unit_path = OUT / 'wins' / (name + '.units')
        wins, units = win_path.read_text().splitlines(), unit_path.read_text().splitlines()
        assert len(wins) == len(units) == 10
        unit_sum = 0
        for offset, (wline, uline) in enumerate(zip(wins, units)):
            seed, wt, digest = wline.split()
            useed, unit = uline.split()
            assert seed == useed and int(seed) == job['seed'] + offset
            assert int(seed) not in mirror
            mirror[int(seed)] = {'wt': int(wt), 'digest': digest, 'units': int(unit)}
            unit_sum += int(unit)
        assert unit_sum == printed[name]['units']
        job_checksums[name] = {'wins_sha256': sha256(win_path), 'units_sha256': sha256(unit_path)}
    assert len(mirror) == 6000
    for block in BLOCKS:
        assert set(range(block, block + 1000)) <= set(mirror)
    cpu = {}
    fd_mirror = set()
    for line in (OUT / 'batch.err').read_text().splitlines():
        m = CPU_RE.match(line)
        if m:
            name, gi, seed, ns, ggi, wt, fp = m.groups()
            seed = int(seed)
            assert name in printed and int(ggi) == seed and mirror[seed]['wt'] == int(wt)
            assert seed not in cpu
            cpu[seed] = int(ns)
        m = FD_RE.match(line)
        if m:
            seed, name = m.groups()
            assert name in printed
            fd_mirror.add(int(seed))
    assert set(cpu) == set(mirror)
    by_block = {}
    all_change = []
    all_later = []
    for block in BLOCKS:
        seeds = range(block, block + 1000)
        old = published[block]['old']
        trial = published[block]['trial']
        earlier_old = [s for s in seeds if score(mirror[s]['wt']) < score(old[str(s)]['wt'])]
        later_old = [s for s in seeds if score(mirror[s]['wt']) > score(old[str(s)]['wt'])]
        earlier_a = [s for s in seeds if score(mirror[s]['wt']) < score(trial[str(s)]['wt'])]
        later_a = [s for s in seeds if score(mirror[s]['wt']) > score(trial[str(s)]['wt'])]
        changed_digest = [s for s in seeds if mirror[s]['digest'] != trial[str(s)]['digest']]
        changed_units = [s for s in seeds if mirror[s]['units'] != trial[str(s)]['units']]
        by_block[str(block)] = {
            'earlier_vs_old': len(earlier_old), 'later_vs_old': len(later_old),
            'net_turns_vs_old': sum(score(mirror[s]['wt']) - score(old[str(s)]['wt']) for s in seeds),
            'earlier_vs_A': earlier_a, 'later_vs_A': later_a,
            'digest_changed_vs_A': len(changed_digest), 'units_changed_vs_A': len(changed_units),
            'later_seeds_vs_old': later_old, 'earlier_seeds_vs_old': earlier_old,
            'mirror_cpu_ns': sum(cpu[s] for s in seeds),
        }
        all_change.extend(earlier_a + later_a)
        all_later.extend(later_old)
    result = {
        'status': 'COMPLETE', 'source_commit': meta['source_commit'],
        'source_tree': meta['source_tree'], 'binary_sha256': meta['binary_sha256'],
        'manifest_sha256': sha256(OUT / 'manifest.json'),
        'published_all_games_sha256': source_hashes,
        'games': len(mirror), 'blocks': by_block,
        'pooled_net_turns_vs_old': sum(x['net_turns_vs_old'] for x in by_block.values()),
        'pooled_earlier_vs_old': sum(x['earlier_vs_old'] for x in by_block.values()),
        'pooled_later_vs_old': sum(x['later_vs_old'] for x in by_block.values()),
        'mirror_vs_A_changed_win_turn_seeds': sorted(all_change),
        'mirror_later_vs_old_seeds': sorted(all_later),
        'fd_mirror': sorted(fd_mirror),
        'fd_old': sorted(fd_baseline['old']), 'fd_A': sorted(fd_baseline['trial']),
        'fd_mirror_only': sorted(fd_mirror - fd_baseline['old'] - fd_baseline['trial']),
        'mirror_cpu_ns': sum(cpu.values()), 'job_checksums': job_checksums,
    }
    (OUT / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps({key: result[key] for key in (
        'blocks', 'pooled_net_turns_vs_old', 'pooled_earlier_vs_old',
        'pooled_later_vs_old', 'mirror_vs_A_changed_win_turn_seeds',
        'mirror_later_vs_old_seeds', 'fd_mirror_only')}, indent=2))


if __name__ == '__main__':
    main()
