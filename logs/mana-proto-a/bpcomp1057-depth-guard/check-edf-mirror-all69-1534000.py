#!/usr/bin/env python3
"""Reconcile all 69,000 mirror-on games with the published paired population."""

import gzip
import hashlib
import json
import re
from collections import Counter, defaultdict
from pathlib import Path


BASE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/bpcomp1057-depth-guard')
PUBLISHED = BASE / 'full-shipped-1534000-complete'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/edf-mirror-all69-1534000')
ROW_RE = re.compile(r'^(\S+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')
CPU_RE = re.compile(r'\[mana-play\] job=(\S+) gi=(\d+) seed=(\d+) .*?game_ns=(\d+) ggi=(\d+) wt=(-?\d+) fp=(\d+)')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def score(wt):
    return wt if wt > 0 else 9


def fd_record(line):
    if '[fd-diverge]' not in line:
        return None
    return dict(re.findall(r'\b([a-z_]+)=([^\s]+)', line.split('[fd-diverge]', 1)[1]))


def main():
    meta = json.loads((OUT / 'meta.json').read_text())
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    assert meta['jobs'] == 6900 and meta['games'] == 69000 and meta['decks'] == 69
    assert sha256(PUBLISHED / 'manifest.json') == meta['published_manifest_sha256']
    assert sha256(PUBLISHED / 'all-games.json.gz') == meta['published_all_games_sha256']
    source = json.loads((PUBLISHED / 'manifest.json').read_text())['jobs']
    source_jobs = {job['name']: job for job in source if job['name'].startswith('trial__')}
    jobs = json.loads((OUT / 'manifest.json').read_text())['jobs']
    assert len(source_jobs) == len(jobs) == 6900
    for job in jobs:
        old = source_jobs[job['name']]
        want = dict(old)
        want['flags'] = dict(old['flags'])
        want['flags']['MTG_EDF_EMPTY_M2_MIRROR'] = True
        assert job == want, job['name']
    assert {job['name'] for job in jobs} == set(source_jobs)

    printed = {}
    for line in (OUT / 'batch.out').read_text().splitlines():
        m = ROW_RE.fullmatch(line)
        if m:
            name, played, units, cpu = m.groups()
            assert name in source_jobs and name not in printed
            printed[name] = {'played': int(played), 'units': int(units), 'cpu_ms': int(cpu)}
    assert set(printed) == set(source_jobs)
    with gzip.open(PUBLISHED / 'all-games.json.gz', 'rt') as stream:
        published = json.load(stream)
    assert len(published) == 69
    mirror = defaultdict(dict)
    hashes = {}
    for job in jobs:
        name = job['name']
        deck = name.split('__', 1)[1].rsplit('_fresh_c', 1)[0]
        chunk = int(name.rsplit('_c', 1)[1])
        assert deck in published and 0 <= chunk < 100
        assert job['seed'] == job['game_index'] == 1534000 + 10 * chunk
        assert job['games'] == printed[name]['played'] == 10
        win_file = OUT / 'wins' / (name + '.wins')
        unit_file = OUT / 'wins' / (name + '.units')
        wins, units = win_file.read_text().splitlines(), unit_file.read_text().splitlines()
        assert len(wins) == len(units) == 10
        unit_sum = 0
        for offset, (wline, uline) in enumerate(zip(wins, units)):
            seed, wt, digest = wline.split()
            useed, unit = uline.split()
            assert seed == useed and int(seed) == job['seed'] + offset
            assert seed not in mirror[deck]
            mirror[deck][seed] = {'wt': int(wt), 'digest': digest, 'units': int(unit)}
            unit_sum += int(unit)
        assert unit_sum == printed[name]['units']
        hashes[name] = {'wins': sha256(win_file), 'units': sha256(unit_file)}
    assert set(mirror) == set(published)
    assert all(set(rows) == {str(s) for s in range(1534000, 1535000)} for rows in mirror.values())

    actual_fd = []
    per_game_cpu = defaultdict(dict)
    per_game_fp = defaultdict(dict)
    for line in (OUT / 'batch.err').read_text().splitlines():
        m = CPU_RE.search(line)
        if m:
            name, gi, seed, ns, ggi, wt, fp = m.groups()
            assert name in source_jobs and seed == ggi
            deck = name.split('__', 1)[1].rsplit('_fresh_c', 1)[0]
            assert seed in mirror[deck] and mirror[deck][seed]['wt'] == int(wt)
            assert seed not in per_game_cpu[deck]
            per_game_cpu[deck][seed] = int(ns)
            per_game_fp[deck][seed] = fp
        record = fd_record(line)
        if record is not None:
            assert record.get('job') in source_jobs and 'seed' in record
            actual_fd.append(record)
    assert set(per_game_cpu) == set(mirror)
    assert all(set(per_game_cpu[deck]) == set(mirror[deck]) for deck in mirror)

    differences = defaultdict(lambda: {'earlier_vs_original': [], 'later_vs_original': [],
                                       'earlier_vs_A': [], 'later_vs_A': [],
                                       'digest_changed': [], 'units_changed': [],
                                       'fp_changed': []})
    decks = {}
    for deck in sorted(published):
        old = published[deck]['old']
        base = published[deck]['trial']
        rows = mirror[deck]
        assert set(old) == set(base) == set(rows)
        net_old = net_base = net_mirror = 0
        for seed in sorted(rows, key=int):
            o, b, v = old[seed], base[seed], rows[seed]
            net_old += score(o['wt'])
            net_base += score(b['wt'])
            net_mirror += score(v['wt'])
            if score(v['wt']) < score(o['wt']):
                differences[deck]['earlier_vs_original'].append(int(seed))
            if score(v['wt']) > score(o['wt']):
                differences[deck]['later_vs_original'].append(int(seed))
            if score(v['wt']) < score(b['wt']):
                differences[deck]['earlier_vs_A'].append(int(seed))
            if score(v['wt']) > score(b['wt']):
                differences[deck]['later_vs_A'].append(int(seed))
            if v['digest'] != b['digest']:
                differences[deck]['digest_changed'].append(int(seed))
            if v['units'] != b['units']:
                differences[deck]['units_changed'].append(int(seed))
            if per_game_fp[deck][seed] != b['fp']:
                differences[deck]['fp_changed'].append(int(seed))
        decks[deck] = {'published_A_net_turns': net_base - net_old,
                       'mirror_net_turns': net_mirror - net_old,
                       'mirror_vs_A_net_turns': net_mirror - net_base,
                       'earlier_vs_original': len(differences[deck]['earlier_vs_original']),
                       'later_vs_original': len(differences[deck]['later_vs_original']),
                       'earlier_vs_A': len(differences[deck]['earlier_vs_A']),
                       'later_vs_A': len(differences[deck]['later_vs_A']),
                       'digest_changed': len(differences[deck]['digest_changed']),
                       'units_changed': len(differences[deck]['units_changed']),
                       'fp_changed': len(differences[deck]['fp_changed']),
                       'mirror_cpu_ns': sum(per_game_cpu[deck].values()),
                       'published_A_cpu_ns': sum(row['cpu_ns'] for row in base.values())}

    published_result = json.loads((PUBLISHED / 'result.json').read_text())
    baseline_fd = [record for record in published_result['forecast_execution_divergences']
                   if record['job'].startswith('trial__')]
    assert all(set(record) == set(baseline_fd[0]) for record in actual_fd) if actual_fd else True
    canon = lambda record: json.dumps(record, sort_keys=True, separators=(',', ':'))
    extra_fd = [json.loads(row) for row in (Counter(map(canon, actual_fd)) - Counter(map(canon, baseline_fd))).elements()]
    lost_fd = [json.loads(row) for row in (Counter(map(canon, baseline_fd)) - Counter(map(canon, actual_fd))).elements()]
    counts = Counter('better' if row['mirror_net_turns'] < 0 else
                     'worse' if row['mirror_net_turns'] > 0 else 'tie' for row in decks.values())
    result = {'status': 'COMPLETE', 'source_commit': meta['source_commit'],
              'source_tree': meta['source_tree'], 'binary_sha256': meta['binary_sha256'],
              'manifest_sha256': sha256(OUT / 'manifest.json'),
              'published_manifest_sha256': meta['published_manifest_sha256'],
              'published_all_games_sha256': meta['published_all_games_sha256'],
              'engine_exit': meta['engine_exit'], 'jobs_checked': len(jobs),
              'games_checked': sum(len(x) for x in mirror.values()),
              'decks': decks, 'deck_counts_vs_original': dict(counts),
              'changed_win_turn_seeds': {d: {'earlier': r['earlier_vs_A'], 'later': r['later_vs_A']}
                                         for d, r in differences.items()
                                         if r['earlier_vs_A'] or r['later_vs_A']},
              'later_vs_original_seeds': {d: r['later_vs_original'] for d, r in differences.items()
                                          if r['later_vs_original']},
              'decks_changed_digest': {d: len(r['digest_changed']) for d, r in differences.items()
                                       if r['digest_changed']},
              'decks_changed_units': {d: len(r['units_changed']) for d, r in differences.items()
                                      if r['units_changed']},
              'decks_changed_fp': {d: len(r['fp_changed']) for d, r in differences.items()
                                   if r['fp_changed']},
              'forecast_divergences_variant': actual_fd,
              'forecast_divergences_baseline_A': baseline_fd,
              'forecast_divergences_extra': extra_fd,
              'forecast_divergences_missing': lost_fd,
              'cpu_ms_printed': sum(x['cpu_ms'] for x in printed.values()),
              'cpu_ns_mirror': sum(sum(rows.values()) for rows in per_game_cpu.values()),
              'cpu_ns_published_A': sum(row['cpu_ns'] for data in published.values()
                                        for row in data['trial'].values()),
              'job_sha256': hashes}
    assert result['games_checked'] == 69000
    (OUT / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps({k: result[k] for k in ('deck_counts_vs_original', 'changed_win_turn_seeds',
          'decks_changed_digest', 'decks_changed_units', 'decks_changed_fp', 'forecast_divergences_extra',
          'forecast_divergences_missing', 'cpu_ms_printed')}, indent=2))


if __name__ == '__main__':
    main()
