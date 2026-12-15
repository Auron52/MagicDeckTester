#!/usr/bin/env python3
"""Recompute six-block matched EDF result from archived original/A game rows."""

import gzip
import hashlib
import json
import re
import tarfile
from pathlib import Path


HERE = Path(__file__).resolve().parent
BASE = HERE.parent
A_ARCHIVE = BASE / 'edf-mirror-heldout-six-complete'
BLOCKS = {1524000: 'full-complete', 1525000: 'full-b24-1525000-complete',
          1526000: 'full-b24-1526000-complete', 1532000: 'full-shipped-1532000-complete',
          1533000: 'full-shipped-1533000-complete', 1534000: 'full-shipped-1534000-complete'}
CPU_RE = re.compile(r'^\[mana-play\] job=(\S+) gi=(\d+) seed=(\d+) .*?game_ns=(\d+) ggi=(\d+) wt=(-?\d+) fp=(\d+)')
FD_RE = re.compile(r'^\[fd-diverge\] seed=(\d+) job=(\S+)')
ROW_RE = re.compile(r'^(\S+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def score(turn):
    return turn if turn > 0 else 9


def main():
    receipt = json.loads((HERE / 'receipt.json').read_text())
    for name, expected in receipt['files_sha256'].items():
        assert sha256(HERE / name) == expected, name
    meta = json.loads((HERE / 'meta.json').read_text())
    result = json.loads((HERE / 'result.json').read_text())
    jobs = json.loads((HERE / 'manifest.json').read_text())['jobs']
    assert meta['status'] == 'ENGINE_COMPLETE' and result['status'] == 'COMPLETE'
    assert meta['engine_exit'] == 0 and len(jobs) == result['jobs_checked'] == 600
    assert sha256(HERE / 'manifest.json') == result['manifest_sha256']
    assert result['games_checked'] == 6000
    assert result['source_tree'] == receipt['source_tree']
    assert result['binary_sha256'] == receipt['binary_sha256']
    printed = {}
    for line in (HERE / 'batch.out').read_text().splitlines():
        match = ROW_RE.fullmatch(line)
        if match:
            name, games, units, cpu = match.groups()
            assert name not in printed
            printed[name] = (int(games), int(units), int(cpu))
    assert set(printed) == {job['name'] for job in jobs}
    old_on = {}
    with tarfile.open(HERE / 'wins.tar.gz', 'r:gz') as archive:
        assert len([x for x in archive.getmembers() if x.isfile()]) == 1200
        for job in jobs:
            name = job['name']
            wraw = archive.extractfile(f'wins/{name}.wins').read()
            uraw = archive.extractfile(f'wins/{name}.units').read()
            assert hashlib.sha256(wraw).hexdigest() == result['job_sha256'][name]['wins']
            assert hashlib.sha256(uraw).hexdigest() == result['job_sha256'][name]['units']
            wins, units = wraw.decode().splitlines(), uraw.decode().splitlines()
            assert len(wins) == len(units) == printed[name][0] == 10
            assert sum(int(line.split()[1]) for line in units) == printed[name][1]
            assert job['flags']['MTG_EDF_EMPTY_M2_MIRROR'] is True
            for offset, (win, unit) in enumerate(zip(wins, units)):
                seed, turn, digest = win.split()
                unit_seed, count = unit.split()
                assert seed == unit_seed and int(seed) == job['seed'] + offset
                assert int(seed) not in old_on
                old_on[int(seed)] = {'wt': int(turn), 'digest': digest, 'units': int(count)}
    assert len(old_on) == 6000
    cpu, fp, fd = {}, {}, set()
    with gzip.open(HERE / 'batch.err.gz', 'rt', errors='replace') as stream:
        for line in stream:
            match = CPU_RE.match(line)
            if match:
                name, gi, seed, ns, ggi, turn, fingerprint = match.groups()
                seed = int(seed)
                assert name in printed and seed == int(ggi)
                assert old_on[seed]['wt'] == int(turn) and seed not in cpu
                cpu[seed], fp[seed] = int(ns), fingerprint
            match = FD_RE.match(line)
            if match:
                seed, name = match.groups()
                assert name in printed
                fd.add(int(seed))
    assert set(cpu) == set(fp) == set(old_on)
    assert sum(cpu.values()) == result['original_on_cpu_ns']
    assert sorted(fd) == result['fd_original_on']
    assert not result['fd_original_on_only']

    a_result = json.loads((A_ARCHIVE / 'result.json').read_text())
    assert sha256(A_ARCHIVE / 'result.json') == receipt['a_mirror_archive_result_sha256']
    assert sha256(A_ARCHIVE / 'wins.tar.gz') == receipt['a_mirror_archive_wins_sha256']
    a_jobs = json.loads((A_ARCHIVE / 'manifest.json').read_text())['jobs']
    a_on = {}
    with tarfile.open(A_ARCHIVE / 'wins.tar.gz', 'r:gz') as archive:
        for job in a_jobs:
            for line in archive.extractfile(f'wins/{job["name"]}.wins').read().decode().splitlines():
                seed, turn, digest = line.split()
                assert int(seed) not in a_on
                a_on[int(seed)] = int(turn)
    assert set(a_on) == set(old_on) and len(a_on) == a_result['games'] == 6000
    changed_old, earlier, later = [], [], []
    for block, dirname in BLOCKS.items():
        path = BASE / dirname / 'all-games.json.gz'
        assert sha256(path) == result['published_all_games_sha256'][str(block)]
        with gzip.open(path, 'rt') as stream:
            off = json.load(stream)['EldraziDisplacerFlicker']['old']
        seeds = range(block, block + 1000)
        gain_old = [s for s in seeds if score(old_on[s]['wt']) < score(off[str(s)]['wt'])]
        loss_old = [s for s in seeds if score(old_on[s]['wt']) > score(off[str(s)]['wt'])]
        gain_a = [s for s in seeds if score(a_on[s]) < score(old_on[s]['wt'])]
        loss_a = [s for s in seeds if score(a_on[s]) > score(old_on[s]['wt'])]
        row = result['blocks'][str(block)]
        assert row['original_on_vs_off_earlier_seeds'] == gain_old
        assert row['original_on_vs_off_later_seeds'] == loss_old
        assert row['A_on_vs_original_on_earlier_seeds'] == gain_a
        assert row['A_on_vs_original_on_later_seeds'] == loss_a
        assert row['original_on_vs_off_net_turns'] == sum(
            score(old_on[s]['wt']) - score(off[str(s)]['wt']) for s in seeds)
        assert row['A_on_vs_original_on_net_turns'] == sum(
            score(a_on[s]) - score(old_on[s]['wt']) for s in seeds)
        changed_old.extend(gain_old + loss_old)
        earlier.extend(gain_a)
        later.extend(loss_a)
    assert sorted(changed_old) == result['original_on_vs_off_changed_win_turn_seeds']
    assert sorted(earlier) == result['A_on_vs_original_on_earlier_seeds']
    assert sorted(later) == result['A_on_vs_original_on_later_seeds']
    assert sum(score(a_on[s]) - score(old_on[s]['wt']) for s in old_on) == result['A_on_vs_original_on_net_turns']
    d8 = json.loads((A_ARCHIVE / 'd8/meta.json').read_text())
    assert d8['engine_exit'] == 0 and d8['fd_lines'] == 0
    for seed in later:
        name = f'mirror__EldraziDisplacerFlicker_{seed}_d8b0'
        assert name in d8['rows']
        assert score(d8['rows'][name]['wt']) <= score(old_on[seed]['wt'])
    print(f'PASS: 6,000 mirror-on original EDF games, {len(later)} matched A-later recoveries')


if __name__ == '__main__':
    main()
