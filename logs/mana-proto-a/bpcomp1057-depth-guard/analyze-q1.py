"""Compare the guard-on q1 run with the archived guard-off candidate q1."""

from collections import Counter, defaultdict
from pathlib import Path
import argparse
import gzip
import hashlib
import json
import re
import tarfile

root = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
prior = root / 'logs/mana-proto-a/bpcomp1057-q1'
expected_manifest_sha = '30ee35a5128312f92be8109ce9688d982c93254588c645c6f333c59655248523'
expected_binary_sha = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'

parser = argparse.ArgumentParser()
parser.add_argument('--self-test', action='store_true', help='compare the archived q1 run with itself')
args = parser.parse_args()

run = prior if args.self_test else s8 / 'bpcomp1057-dg-q1-1065'
manifest_bytes = (run / 'manifest.json').read_bytes()
assert hashlib.sha256(manifest_bytes).hexdigest() == expected_manifest_sha
jobs = json.loads(manifest_bytes)['jobs']
assert len(jobs) == 880 and sum(j['games'] for j in jobs) == 8800
if not args.self_test:
    meta = json.loads((run / 'meta.json').read_text())
    assert meta['status'] == 'COMPLETE' and meta['engine_exit'] == 0 and meta['complete_jobs'] == 880
    assert meta['binary_sha256'] == expected_binary_sha and meta['guard'] == 1

def job_cpu(path):
    lines = path.read_text().splitlines()
    assert lines[-1] == '=== BATCH done (880 jobs, 8800 games) ==='
    rows = {}
    for line in lines:
        match = re.match(r'^(\S+): played=(\d+) .* cpu=(\d+)$', line)
        if match:
            name, games, cpu = match.groups()
            assert name not in rows
            rows[name] = (int(games), int(cpu))
    assert len(rows) == 880
    return rows

old_cpu = job_cpu(prior / 'batch.out')
new_cpu = job_cpu(run / 'batch.out')
baseline = json.loads(gzip.decompress((prior / 'all-games.json.gz').read_bytes()))
archive = None
if args.self_test:
    with tarfile.open(prior / 'wins.tar.gz', 'r:gz') as tf:
        archive = {m.name: tf.extractfile(m).read().decode() for m in tf.getmembers() if m.isfile()}
    assert len(archive) == 1760

def game_rows(job):
    name = job['name']
    if archive is None:
        win_text = (run / 'wins' / (name + '.wins')).read_text()
        unit_text = (run / 'wins' / (name + '.units')).read_text()
    else:
        win_text = archive['wins/' + name + '.wins']
        unit_text = archive['wins/' + name + '.units']
    wins = {int(a[0]): (int(a[1]), a[2]) for line in win_text.splitlines() if len(a := line.split()) == 3}
    units = {int(a[0]): int(a[1]) for line in unit_text.splitlines() if len(a := line.split()) == 2}
    expected = set(range(job['game_index'], job['game_index'] + job['games']))
    assert set(wins) == set(units) == expected
    return {gi: {'wt': wins[gi][0], 'digest': wins[gi][1], 'units': units[gi]} for gi in expected}

current = defaultdict(lambda: defaultdict(dict))
cpu_by_deck = defaultdict(lambda: Counter())
for job in jobs:
    name = job['name']
    arm, rest = name.split('__', 1)
    deck = rest.rsplit('_fresh_c', 1)[0]
    assert old_cpu[name][0] == new_cpu[name][0] == job['games']
    cpu_by_deck[deck][f'{arm}_old_cpu_ms'] += old_cpu[name][1]
    cpu_by_deck[deck][f'{arm}_new_cpu_ms'] += new_cpu[name][1]
    current[deck][arm].update(game_rows(job))

score = lambda wt: wt if wt > 0 else 9
changed = []
same_score_digest_changed = []
deck_totals = {}
arm_totals = defaultdict(Counter)
for deck, arms in sorted(current.items()):
    deck_totals[deck] = {}
    for arm in ('old', 'trial'):
        counters = Counter()
        for seed, now in sorted(arms[arm].items()):
            before = baseline[deck][arm][str(seed)]
            counters['games'] += 1
            counters['old_units'] += before['units']
            counters['new_units'] += now['units']
            if score(now['wt']) != score(before['wt']):
                kind = 'earlier' if score(now['wt']) < score(before['wt']) else 'later'
                counters[kind] += 1
                changed.append({'deck': deck, 'arm': arm, 'seed': seed, 'kind': kind,
                                'guard_off': before, 'guard_on': now})
            elif now['digest'] != before['digest']:
                counters['same_score_digest_changed'] += 1
                same_score_digest_changed.append({'deck': deck, 'arm': arm, 'seed': seed,
                                                  'guard_off_digest': before['digest'],
                                                  'guard_on_digest': now['digest']})
        counters['old_cpu_ms'] = cpu_by_deck[deck][f'{arm}_old_cpu_ms']
        counters['new_cpu_ms'] = cpu_by_deck[deck][f'{arm}_new_cpu_ms']
        arm_totals[arm].update(counters)
        deck_totals[deck][arm] = dict(counters)
    seeds = set(arms['old'])
    assert seeds == set(arms['trial'])
    deck_totals[deck]['guard_off_paired_delta_sum'] = sum(
        score(baseline[deck]['trial'][str(seed)]['wt']) - score(baseline[deck]['old'][str(seed)]['wt'])
        for seed in seeds)
    deck_totals[deck]['guard_on_paired_delta_sum'] = sum(
        score(arms['trial'][seed]['wt']) - score(arms['old'][seed]['wt']) for seed in seeds)

old_fd = sorted(line for line in (prior / 'batch.err').read_text().splitlines() if '[fd-diverge]' in line)
new_fd = sorted(line for line in (run / 'batch.err').read_text().splitlines() if '[fd-diverge]' in line)
result = {'status': 'COMPLETE', 'baseline': 'bpcomp1057-q1, 880 identical jobs, guard off',
          'guard_on_binary_sha256': expected_binary_sha, 'guard_on_source_commit': '65b01c460',
          'decks': deck_totals, 'by_arm': {arm: dict(total) for arm, total in arm_totals.items()},
          'changed_win_turns': changed, 'same_score_digest_changed': same_score_digest_changed,
          'fd_old': old_fd, 'fd_new': new_fd}
if args.self_test:
    assert not changed and not same_score_digest_changed and old_fd == new_fd
    assert all(total['old_units'] == total['new_units'] and total['old_cpu_ms'] == total['new_cpu_ms']
               for total in arm_totals.values())
    print('self-test: 880 jobs / 8800 games, zero changes, identical units, CPU and FD')
else:
    (run / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    (run / 'all-games.json.gz').write_bytes(gzip.compress(json.dumps(current, separators=(',', ':')).encode(), mtime=0))
    print(json.dumps({'changed_win_turns': changed, 'by_arm': result['by_arm'],
                      'fd_old': len(old_fd), 'fd_new': len(new_fd)}, indent=2))
