#!/usr/bin/env python3
"""Verify mirror-on original EDF across six blocks against A mirror-on."""

import gzip
import hashlib
import json
import re
import tarfile
from pathlib import Path


BASE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/bpcomp1057-depth-guard')
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/edf-mirror-original-six')
A_ARCHIVE = BASE / 'edf-mirror-heldout-six-complete'
BLOCKS = {1524000: 'full-complete', 1525000: 'full-b24-1525000-complete',
          1526000: 'full-b24-1526000-complete', 1532000: 'full-shipped-1532000-complete',
          1533000: 'full-shipped-1533000-complete', 1534000: 'full-shipped-1534000-complete'}
JOB_RE = re.compile(r'^oldmirror__EldraziDisplacerFlicker_(\d+)_c(\d+)$')
ROW_RE = re.compile(r'^(\S+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')
CPU_RE = re.compile(r'^\[mana-play\] job=(\S+) gi=(\d+) seed=(\d+) .*?game_ns=(\d+) ggi=(\d+) wt=(-?\d+) fp=(\d+)')
FD_RE = re.compile(r'^\[fd-diverge\] seed=(\d+) job=(\S+)')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def score(wt):
    return wt if wt > 0 else 9


def read_a_mirror():
    result = json.loads((A_ARCHIVE / 'result.json').read_text())
    assert result['status'] == 'COMPLETE' and result['games'] == 6000
    manifest = json.loads((A_ARCHIVE / 'manifest.json').read_text())['jobs']
    assert len(manifest) == 600
    wins = {}
    with tarfile.open(A_ARCHIVE / 'wins.tar.gz', 'r:gz') as archive:
        for job in manifest:
            name = job['name']
            lines = archive.extractfile(f'wins/{name}.wins').read().decode().splitlines()
            assert len(lines) == 10
            for offset, line in enumerate(lines):
                seed, wt, digest = line.split()
                assert int(seed) == job['seed'] + offset and int(seed) not in wins
                wins[int(seed)] = {'wt': int(wt), 'digest': digest}
    assert len(wins) == 6000
    return wins, result


def main():
    meta = json.loads((OUT / 'meta.json').read_text())
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    assert meta['jobs'] == 600 and meta['games'] == 6000
    jobs = json.loads((OUT / 'manifest.json').read_text())['jobs']
    assert len(jobs) == 600 and sum(job['games'] for job in jobs) == 6000
    published = {}
    source_hashes = {}
    source_jobs = {}
    fd_old = set()
    for block, archive in BLOCKS.items():
        root = BASE / archive
        assert sha256(root / 'manifest.json') == meta['source_manifest_sha256'][str(block)]
        for source_job in json.loads((root / 'manifest.json').read_text())['jobs']:
            if source_job['name'].startswith('old__EldraziDisplacerFlicker_fresh_c'):
                chunk = int(source_job['name'].rsplit('_c', 1)[1])
                assert (block, chunk) not in source_jobs
                source_jobs[(block, chunk)] = source_job
        path = root / 'all-games.json.gz'
        source_hashes[str(block)] = sha256(path)
        with gzip.open(path, 'rt') as stream:
            published[block] = json.load(stream)['EldraziDisplacerFlicker']
        assert len(published[block]['old']) == len(published[block]['trial']) == 1000
        with gzip.open(root / 'batch.err.gz', 'rt', errors='replace') as stream:
            for line in stream:
                match = FD_RE.match(line)
                if match and match.group(2).startswith('old__EldraziDisplacerFlicker_'):
                    fd_old.add(int(match.group(1)))
    printed = {}
    for line in (OUT / 'batch.out').read_text().splitlines():
        match = ROW_RE.fullmatch(line)
        if match:
            name, games, units, cpu = match.groups()
            assert name not in printed
            printed[name] = (int(games), int(units), int(cpu))
    assert set(printed) == {job['name'] for job in jobs}
    assert len(source_jobs) == 600
    old_on = {}
    job_hashes = {}
    for job in jobs:
        name = job['name']
        match = JOB_RE.fullmatch(name)
        assert match
        block, chunk = map(int, match.groups())
        assert block in BLOCKS and 0 <= chunk < 100
        assert job['seed'] == job['game_index'] == block + 10 * chunk
        assert job['games'] == printed[name][0] == 10
        assert job['flags']['MTG_EDF_EMPTY_M2_MIRROR'] is True
        expected = dict(source_jobs[(block, chunk)])
        expected['name'] = name
        expected['flags'] = dict(expected['flags'])
        expected['flags']['MTG_EDF_EMPTY_M2_MIRROR'] = True
        assert job == expected
        wp, up = OUT / 'wins' / (name + '.wins'), OUT / 'wins' / (name + '.units')
        wins, units = wp.read_text().splitlines(), up.read_text().splitlines()
        assert len(wins) == len(units) == 10
        assert sum(int(row.split()[1]) for row in units) == printed[name][1]
        job_hashes[name] = {'wins': sha256(wp), 'units': sha256(up)}
        for offset, (wline, uline) in enumerate(zip(wins, units)):
            seed, wt, digest = wline.split()
            unit_seed, count = uline.split()
            assert seed == unit_seed and int(seed) == job['seed'] + offset
            assert int(seed) not in old_on
            old_on[int(seed)] = {'wt': int(wt), 'digest': digest, 'units': int(count)}
    assert len(old_on) == 6000
    cpu, fp, fd_mirror = {}, {}, set()
    for line in (OUT / 'batch.err').read_text().splitlines():
        match = CPU_RE.match(line)
        if match:
            name, gi, seed, ns, ggi, wt, fingerprint = match.groups()
            seed = int(seed)
            assert name in printed and int(ggi) == seed and old_on[seed]['wt'] == int(wt)
            assert seed not in cpu
            cpu[seed], fp[seed] = int(ns), fingerprint
        match = FD_RE.match(line)
        if match:
            seed, name = match.groups()
            assert name in printed
            fd_mirror.add(int(seed))
    assert set(cpu) == set(fp) == set(old_on)
    a_on, a_result = read_a_mirror()
    assert set(a_on) == set(old_on)
    by_block = {}
    changed_old = []
    later_matched = []
    earlier_matched = []
    for block in BLOCKS:
        seeds = range(block, block + 1000)
        old_off = published[block]['old']
        old_gain = [s for s in seeds if score(old_on[s]['wt']) < score(old_off[str(s)]['wt'])]
        old_loss = [s for s in seeds if score(old_on[s]['wt']) > score(old_off[str(s)]['wt'])]
        a_gain = [s for s in seeds if score(a_on[s]['wt']) < score(old_on[s]['wt'])]
        a_loss = [s for s in seeds if score(a_on[s]['wt']) > score(old_on[s]['wt'])]
        by_block[str(block)] = {
            'original_on_vs_off_net_turns': sum(score(old_on[s]['wt']) - score(old_off[str(s)]['wt']) for s in seeds),
            'original_on_vs_off_earlier_seeds': old_gain,
            'original_on_vs_off_later_seeds': old_loss,
            'A_on_vs_original_on_net_turns': sum(score(a_on[s]['wt']) - score(old_on[s]['wt']) for s in seeds),
            'A_on_vs_original_on_earlier_seeds': a_gain,
            'A_on_vs_original_on_later_seeds': a_loss,
            'original_on_cpu_ns': sum(cpu[s] for s in seeds),
        }
        changed_old.extend(old_gain + old_loss)
        earlier_matched.extend(a_gain)
        later_matched.extend(a_loss)
    result = {'status': 'COMPLETE', 'source_commit': meta['source_commit'],
              'source_tree': meta['source_tree'], 'binary_sha256': meta['binary_sha256'],
              'manifest_sha256': sha256(OUT / 'manifest.json'),
              'published_all_games_sha256': source_hashes,
              'a_mirror_archive_result_sha256': sha256(A_ARCHIVE / 'result.json'),
              'a_mirror_archive_wins_sha256': sha256(A_ARCHIVE / 'wins.tar.gz'),
              'jobs_checked': 600, 'games_checked': 6000, 'blocks': by_block,
              'original_on_vs_off_changed_win_turn_seeds': sorted(changed_old),
              'A_on_vs_original_on_net_turns': sum(row['A_on_vs_original_on_net_turns'] for row in by_block.values()),
              'A_on_vs_original_on_earlier_seeds': sorted(earlier_matched),
              'A_on_vs_original_on_later_seeds': sorted(later_matched),
              'A_on_vs_original_off_net_turns': a_result['pooled_net_turns_vs_old'],
              'fd_original_on': sorted(fd_mirror), 'fd_original_off': sorted(fd_old),
              'fd_original_on_only': sorted(fd_mirror - fd_old),
              'original_on_cpu_ns': sum(cpu.values()), 'job_sha256': job_hashes}
    (OUT / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps({key: result[key] for key in (
        'original_on_vs_off_changed_win_turn_seeds', 'A_on_vs_original_on_net_turns',
        'A_on_vs_original_on_earlier_seeds', 'A_on_vs_original_on_later_seeds',
        'fd_original_on_only')}, indent=2))


if __name__ == '__main__':
    main()
