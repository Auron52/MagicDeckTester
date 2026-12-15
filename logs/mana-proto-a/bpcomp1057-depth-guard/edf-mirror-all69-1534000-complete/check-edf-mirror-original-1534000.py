#!/usr/bin/env python3
"""Reconcile original-arm EDF mirror rows and the paired mirror-on EDF gap."""

import gzip
import hashlib
import json
import re
from collections import Counter
from pathlib import Path


BASE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/bpcomp1057-depth-guard')
PUBLISHED = BASE / 'full-shipped-1534000-complete'
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
OLD = S8 / 'edf-mirror-original-edf-1534000'
TRIAL = S8 / 'edf-mirror-all69-1534000'
DECK = 'EldraziDisplacerFlicker'
ROW_RE = re.compile(r'^(\S+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')
CPU_RE = re.compile(r'\[mana-play\] job=(\S+) gi=(\d+) seed=(\d+) .*?game_ns=(\d+) ggi=(\d+) wt=(-?\d+) fp=(\d+)')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def score(turn):
    return turn if turn > 0 else 9


def fd_record(line):
    if '[fd-diverge]' in line:
        return dict(re.findall(r'\b([a-z_]+)=([^\s]+)', line.split('[fd-diverge]', 1)[1]))
    return None


def main():
    meta = json.loads((OLD / 'meta.json').read_text())
    trial_meta = json.loads((TRIAL / 'meta.json').read_text())
    trial_result = json.loads((TRIAL / 'result.json').read_text())
    assert meta['status'] == trial_meta['status'] == 'ENGINE_COMPLETE'
    assert meta['engine_exit'] == trial_meta['engine_exit'] == 0
    assert trial_result['status'] == 'COMPLETE'
    assert meta['binary_sha256'] == trial_meta['binary_sha256']
    assert meta['source_tree'] == trial_meta['source_tree']
    assert sha256(PUBLISHED / 'manifest.json') == meta['published_manifest_sha256']
    assert sha256(PUBLISHED / 'all-games.json.gz') == meta['published_all_games_sha256']
    published_jobs = {job['name']: job for job in json.loads((PUBLISHED / 'manifest.json').read_text())['jobs']
                      if job['name'].startswith('old__' + DECK + '_')}
    jobs = json.loads((OLD / 'manifest.json').read_text())['jobs']
    assert len(jobs) == len(published_jobs) == 100
    assert {job['name'] for job in jobs} == set(published_jobs)
    printed = {}
    for line in (OLD / 'batch.out').read_text().splitlines():
        match = ROW_RE.fullmatch(line)
        if match:
            name, played, units, cpu = match.groups()
            assert name in published_jobs and name not in printed
            printed[name] = (int(played), int(units), int(cpu))
    assert set(printed) == set(published_jobs)
    old = {}
    job_hashes = {}
    for job in jobs:
        name = job['name']
        want = dict(published_jobs[name])
        want['flags'] = dict(want['flags'])
        want['flags']['MTG_EDF_EMPTY_M2_MIRROR'] = True
        assert job == want
        wp, up = OLD / 'wins' / (name + '.wins'), OLD / 'wins' / (name + '.units')
        wins, units = wp.read_text().splitlines(), up.read_text().splitlines()
        assert len(wins) == len(units) == printed[name][0] == 10
        assert sum(int(row.split()[1]) for row in units) == printed[name][1]
        job_hashes[name] = {'wins': sha256(wp), 'units': sha256(up)}
        for offset, (win, unit) in enumerate(zip(wins, units)):
            seed, turn, digest = win.split()
            unit_seed, count = unit.split()
            assert seed == unit_seed and int(seed) == job['seed'] + offset and seed not in old
            old[seed] = {'wt': int(turn), 'digest': digest, 'units': int(count)}
    assert set(old) == {str(seed) for seed in range(1534000, 1535000)}
    cpu, fp, fd = {}, {}, []
    for line in (OLD / 'batch.err').read_text().splitlines():
        match = CPU_RE.search(line)
        if match:
            name, gi, seed, ns, ggi, turn, fingerprint = match.groups()
            assert name in published_jobs and seed == ggi and seed in old
            assert old[seed]['wt'] == int(turn) and seed not in cpu
            cpu[seed], fp[seed] = int(ns), fingerprint
        record = fd_record(line)
        if record is not None:
            assert record.get('job') in published_jobs and 'seed' in record
            fd.append(record)
    assert set(cpu) == set(fp) == set(old)
    with gzip.open(PUBLISHED / 'all-games.json.gz', 'rt') as stream:
        published = json.load(stream)[DECK]
    original_off = published['old']
    assert set(original_off) == set(old)
    baseline_fd = [record for record in json.loads((PUBLISHED / 'result.json').read_text())
                   ['forecast_execution_divergences'] if record['job'] in published_jobs]
    canon = lambda record: json.dumps(record, sort_keys=True, separators=(',', ':'))
    extra_fd = [json.loads(row) for row in (Counter(map(canon, fd)) - Counter(map(canon, baseline_fd))).elements()]
    missing_fd = [json.loads(row) for row in (Counter(map(canon, baseline_fd)) - Counter(map(canon, fd))).elements()]
    changes = {'win_turn': [], 'digest': [], 'units': [], 'fp': []}
    for seed in sorted(old, key=int):
        for field in changes:
            value = fp[seed] if field == 'fp' else old[seed]['wt' if field == 'win_turn' else field]
            baseline = original_off[seed]['fp' if field == 'fp' else 'wt' if field == 'win_turn' else field]
            if value != baseline:
                changes[field].append(int(seed))
    trial = {}
    for chunk in range(100):
        name = f'trial__{DECK}_fresh_c{chunk}'
        wins = (TRIAL / 'wins' / (name + '.wins')).read_text().splitlines()
        assert len(wins) == 10
        for row in wins:
            seed, turn, digest = row.split()
            assert seed not in trial
            trial[seed] = int(turn)
    assert set(trial) == set(old)
    published_net = sum(score(published['trial'][s]['wt']) - score(original_off[s]['wt']) for s in old)
    net_off = sum(score(trial[s]) - score(original_off[s]['wt']) for s in old)
    net_on = sum(score(trial[s]) - score(old[s]['wt']) for s in old)
    later_on = [int(s) for s in sorted(old, key=int) if score(trial[s]) > score(old[s]['wt'])]
    earlier_on = [int(s) for s in sorted(old, key=int) if score(trial[s]) < score(old[s]['wt'])]
    result = {'status': 'COMPLETE', 'source_tree': meta['source_tree'],
              'binary_sha256': meta['binary_sha256'], 'engine_exit': meta['engine_exit'],
              'jobs_checked': len(jobs), 'games_checked': len(old),
              'manifest_sha256': sha256(OLD / 'manifest.json'),
              'published_manifest_sha256': meta['published_manifest_sha256'],
              'published_all_games_sha256': meta['published_all_games_sha256'],
              'original_on_vs_off_changed_seeds': changes,
              'published_A_vs_original_off_net_turns': published_net,
              'mirror_A_vs_original_off_net_turns': net_off,
              'mirror_A_vs_original_on_net_turns': net_on,
              'mirror_A_vs_original_on_earlier_seeds': earlier_on,
              'mirror_A_vs_original_on_later_seeds': later_on,
              'original_on_cpu_ns': sum(cpu.values()),
              'mirror_A_cpu_ns': trial_result['decks'][DECK]['mirror_cpu_ns'],
              'forecast_divergences_extra': extra_fd,
              'forecast_divergences_missing': missing_fd,
              'job_sha256': job_hashes}
    (OLD / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps({key: result[key] for key in ('original_on_vs_off_changed_seeds',
        'mirror_A_vs_original_off_net_turns', 'mirror_A_vs_original_on_net_turns',
        'mirror_A_vs_original_on_earlier_seeds', 'mirror_A_vs_original_on_later_seeds',
        'forecast_divergences_extra', 'forecast_divergences_missing')}, indent=2))


if __name__ == '__main__':
    main()
