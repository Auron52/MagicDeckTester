#!/usr/bin/env python3
"""Verify packed read-only (pure) sidecar 69-deck arms against their raw game rows."""

import gzip
import hashlib
import json
import re
import sys
import tarfile
from collections import Counter, defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
PRIOR = HERE.parent / 'full-alpha-bloom-1541000-complete'
TREE = '297994f3ac5cb22796badb9dc96674bd1960f3dd'
ROW = re.compile(r'^([^:]+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')
FD = re.compile(r'^\[fd-diverge\] seed=(\d+) job=(\S+)')


def sha(data):
    return hashlib.sha256(data).hexdigest()


def score(turn):
    return turn if turn > 0 else 9


def main(label):
    assert label in ('published_pure_sidecar_off', 'published_pure_sidecar_sidecar', 'published_pure_sidecar_original')
    archive = HERE / label
    meta = json.loads((archive / 'meta.json').read_text())
    result = json.loads((archive / 'result.json').read_text())
    note = json.loads((archive / 'archive_manifest.json').read_text())
    manifest_bytes = (archive / 'manifest.json').read_bytes()
    jobs = json.loads(manifest_bytes)['jobs']
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    assert result['status'] == 'COMPLETE'
    arm = label.removeprefix('published_pure_sidecar_')
    prefix = 'old__' if arm == 'original' else 'trial__'
    ref = 'old' if arm == 'original' else 'trial'
    assert meta['arm'] == arm and meta['cohort'] == 'published'
    for flag in ('MTG_MANA_COMPOUND_EARLY', 'MTG_MANA_COMPOUND_SIDECAR', 'MTG_MANA_COMPOUND_NOW_ONLY'):
        assert meta['flags'][flag] == ('1' if arm == 'sidecar' else '0')
    assert meta['source_tree'] == result['source_tree'] == note['source_tree'] == TREE
    assert meta['binary_sha256'] == result['binary_sha256'] == note['binary_sha256']
    assert sha(manifest_bytes) == meta['manifest_sha256'] == result['manifest_sha256']
    assert len(jobs) == note['jobs'] == 6900
    assert sum(j['games'] for j in jobs) == note['games'] == 69000
    assert note['wins_files'] == note['units_files'] == 6900
    assert len(note['raw_wins_sha256']) == len(note['raw_units_sha256']) == 6900
    assert sha((PRIOR / 'all-games.json.gz').read_bytes()) == meta['published_all_games_sha256']
    job_by_name = {j['name']: j for j in jobs}
    assert len(job_by_name) == 6900
    printed = {}
    output = (archive / 'batch.out').read_text()
    assert '=== BATCH done (6900 jobs, 69000 games) ===' in output
    for line in output.splitlines():
        match = ROW.fullmatch(line)
        if match:
            name, games, units, cpu = match.groups()
            assert name not in printed
            printed[name] = (int(games), int(units), int(cpu))
    assert set(printed) == set(job_by_name)
    archived = json.load(gzip.open(archive / 'all-games.json.gz', 'rt'))
    prior = json.load(gzip.open(PRIOR / 'all-games.json.gz', 'rt'))
    assert set(archived) == set(prior) and len(archived) == 69
    cost = defaultdict(lambda: {'units': 0, 'cpu_ms': 0})
    seen = set()
    pending = {}
    with tarfile.open(archive / 'wins.tar.gz', 'r|gz') as files:
        for member in files:
            assert member.isfile() and member.name.startswith('wins/')
            basename = Path(member.name).name
            assert basename not in seen
            seen.add(basename)
            name, ext = basename.rsplit('.', 1)
            assert name in job_by_name and ext in ('wins', 'units')
            raw = files.extractfile(member).read()
            assert sha(raw) == note['raw_' + ext + '_sha256'][basename]
            parts = pending.setdefault(name, {})
            assert ext not in parts
            parts[ext] = raw.decode().splitlines()
            if len(parts) != 2:
                continue
            job = job_by_name[name]
            deck, chunk_text = name.removeprefix(prefix).rsplit('_alpha_bloom_c', 1)
            assert 0 <= int(chunk_text) < 100
            assert job['seed'] == job['game_index'] == 1541000 + 10 * int(chunk_text)
            assert job['games'] == printed[name][0] == len(parts['wins']) == len(parts['units']) == 10
            units_sum = 0
            for offset, (win, unit) in enumerate(zip(parts['wins'], parts['units'])):
                seed_text, turn_text, digest = win.split()
                unit_seed, count_text = unit.split()
                assert seed_text == unit_seed
                assert int(seed_text) == job['seed'] + offset
                row = {'wt': int(turn_text), 'digest': digest, 'units': int(count_text)}
                assert archived[deck][seed_text] == row
                units_sum += row['units']
            assert units_sum == printed[name][1]
            cost[deck]['units'] += units_sum
            cost[deck]['cpu_ms'] += printed[name][2]
            del pending[name]
    assert len(seen) == 13800 and not pending
    assert set(cost) == set(archived) == set(result['deck_summary'])
    changed = []
    outcome_changed = []
    new_later = []
    class_count = Counter()
    for deck in sorted(archived):
        rows = archived[deck]
        assert set(rows) == {str(x) for x in range(1541000, 1542000)}
        delta = earlier = later = 0
        for seed in range(1541000, 1542000):
            seed_text = str(seed)
            new = rows[seed_text]
            old = prior[deck]['old'][seed_text]
            prior_a = prior[deck][ref][seed_text]
            shift = score(new['wt']) - score(old['wt'])
            delta += shift
            earlier += shift < 0
            later += shift > 0
            if new != prior_a:
                item = {'deck': deck, 'seed': seed, 'old': old,
                        'prior_a': prior_a, 'new_a': new}
                changed.append(item)
                if (new['wt'], new['digest']) != (prior_a['wt'], prior_a['digest']):
                    outcome_changed.append(item)
                if score(new['wt']) > score(prior_a['wt']):
                    new_later.append(item)
        summary = {'net_turns': delta, 'earlier': earlier, 'later': later,
                   'a_cost': cost[deck]}
        assert result['deck_summary'][deck] == summary
        class_count['better' if delta < 0 else 'worse' if delta > 0 else 'tie'] += 1
    assert dict(class_count) == result['classification']
    assert changed == result['changed_vs_prior_a']
    assert outcome_changed == result['outcome_changed_vs_prior_a']
    assert new_later == result['new_later_vs_prior_a']
    assert {k: sum(v[k] for v in cost.values()) for k in ('units', 'cpu_ms')} == result['a_cost_totals']
    fd = set()
    for line in gzip.open(archive / 'batch.err.gz', 'rt'):
        match = FD.match(line)
        if match:
            seed, name = match.groups()
            deck = name.removeprefix(prefix).rsplit('_alpha_bloom_c', 1)[0]
            assert deck in archived and seed in archived[deck]
            fd.add((deck, int(seed)))
    prior_fd = {tuple(x) for x in json.loads((PRIOR / 'result.json').read_text())['fd']['old']}
    assert sorted([list(x) for x in fd]) == result['fd_trial']
    assert sorted([list(x) for x in fd - prior_fd]) == result['fd_only_trial']
    print('verified:', label, '6900 jobs, 69000 raw game rows,', len(new_later), 'new later games')


if __name__ == '__main__':
    assert len(sys.argv) == 2
    main(sys.argv[1])
