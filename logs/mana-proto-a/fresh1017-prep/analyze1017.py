"""Analyze fresh1017 (adapted from analyze798.py). Paired original-vs-A per deck on fresh seeds.

Outputs S8/fresh1017/result.json, all-games.json.gz, wall/*.txt and a markdown table
S8/fresh1017/main69-table.md. Scores: win turn, unwon = 9 (max_turns 8), as in whole651/798.
"""
from pathlib import Path
import collections, datetime, gzip, hashlib, json, os, re, subprocess, sys

root = Path(os.environ.get('FRESH_ROOT', '/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a'))
d = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8') / os.environ.get('FRESH_NAME', 'fresh1017')
sys.path.insert(0, str(root / 'scripts'))
import mana_inplay as mi
import collections as _c
from fd_reconstruct import read_forecast_divergences


def complete_all(jobs, stats, rows):
    # mi.complete_job scans every game key per job (quadratic); index once instead.
    by = _c.defaultdict(set)
    for (jn, gi) in stats:
        by[jn].add(gi)
    return {j['name'] for j in jobs if by[j['name']] == set(range(j['game_index'], j['game_index'] + j['games']))
            and int(rows.get(j['name'], {}).get('played', 0)) == j['games']}

meta = json.loads((d / 'meta.json').read_text())
assert meta['engine_own_exit'] == 0, meta.get('engine_own_exit')
jobs = json.loads((d / 'manifest.json').read_text())['jobs']
stats, rows = mi.read_results(str(d))
# A concurrent writer can split an FD line around a complete mana-play line.
# The generic parser only accepts a mana-play prefix at column zero, so restore
# that one embedded metric from the same raw repair record retained below.
fd, fd_repairs = read_forecast_divergences(d)
for repair in fd_repairs:
    raw = repair['raw_first']
    assert raw.count('[mana-play] ') == 1, repair
    metric = raw[raw.index('[mana-play] ') + len('[mana-play] '):]
    kv = mi.parse_kv(metric)
    assert re.fullmatch(r'(old|trial)__\S+', kv['job']), repair
    key = (kv['job'], int(kv['ggi']))
    assert kv['job'] in rows and key not in stats, repair
    stats[key] = kv
assert len(complete_all(jobs, stats, rows)) == len(jobs)
N = meta['games_per_arm']


def wins(path):
    return {int(a[0]): (int(a[1]), a[2]) for l in path.read_text().splitlines() if len(a := l.split()) == 3}


def units(path):
    return {int(a[0]): int(a[1]) for l in path.read_text().splitlines() if len(a := l.split()) == 2}


games = collections.defaultdict(lambda: collections.defaultdict(dict))
for j in jobs:
    name = j['name']
    arm, rest = name.split('__', 1)
    deck = rest.rsplit('_fresh_c', 1)[0]
    ws = wins(d / 'wins' / (name + '.wins'))
    us = units(d / 'wins' / (name + '.units'))
    exp = set(range(j['game_index'], j['game_index'] + j['games']))
    assert set(ws) == set(us) == exp and sum(us.values()) == int(rows[name]['units'])
    for gi, (wt, dg) in ws.items():
        f = stats[(name, gi)]
        assert int(f['wt']) == wt and gi not in games[deck][arm]
        games[deck][arm][gi] = dict(wt=wt, digest=dg, units=us[gi], fp=f['fp'], cpu_ns=int(f['game_ns']))

score = lambda w: w if w > 0 else 9
result = {}
for deck, arms in sorted(games.items()):
    a, b = arms['old'], arms['trial']
    assert set(a) == set(b) and len(a) == N
    c = collections.Counter()
    changed = []
    for gi in sorted(a):
        o, n = a[gi], b[gi]
        if o['wt'] == n['wt']:
            c['same_turn_digest_changed'] += o['digest'] != n['digest']
            continue
        kind = ('recovered' if o['wt'] <= 0 < n['wt'] else 'lost' if n['wt'] <= 0 < o['wt']
                else 'earlier' if n['wt'] < o['wt'] else 'later')
        c[kind] += 1
        changed.append(dict(gi=gi, kind=kind, old_wt=o['wt'], new_wt=n['wt'], old_units=o['units'], new_units=n['units']))
    dm, dse = mi.mean_se([score(b[g]['wt']) - score(a[g]['wt']) for g in a])
    result[deck] = dict(games=N, old_mean=sum(score(v['wt']) for v in a.values()) / N,
                        new_mean=sum(score(v['wt']) for v in b.values()) / N, paired_delta_mean=dm, paired_delta_se=dse,
                        old_cpu_s=sum(v['cpu_ns'] for v in a.values()) / 1e9, new_cpu_s=sum(v['cpu_ns'] for v in b.values()) / 1e9,
                        old_units=sum(v['units'] for v in a.values()), new_units=sum(v['units'] for v in b.values()),
                        counts=dict(c), changes=changed)

# Include every attempt. Concurrent stderr writers can split one FD record
# around a complete mana-play line; preserve the two raw lines as evidence.
jobs_by_name = {job['name']: job for job in jobs}
for record in fd:
    job = jobs_by_name[record['job']]
    assert job['seed'] <= int(record['seed']) < job['seed'] + job['games']
wall = d / 'wall'
wall.mkdir(exist_ok=True)
with (wall / 'all.txt').open('w') as out:
    subprocess.run(['python3', str(root / 'scripts/ab_wall.py'), str(d / 'manifest.json'), str(d / 'batch.out'),
                    '--base', 'old', '--arms', 'trial'], stdout=out, check=True)

cls = lambda r: 'better' if r['new_mean'] < r['old_mean'] else 'worse' if r['new_mean'] > r['old_mean'] else 'tie'
counts = collections.Counter(cls(r) for r in result.values())
tot = collections.Counter()
for r in result.values():
    tot.update(r['counts'])
cpu_old = sum(r['old_cpu_s'] for r in result.values())
cpu_new = sum(r['new_cpu_s'] for r in result.values())
out = dict(status='COMPLETE', analysed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
           source_commit=meta['source_commit'], source_tree=meta['source_tree'], binary_sha256=meta['binary_sha256'],
           seed_base=meta['seed_base'], games_per_arm=N, deck_mean_counts=dict(counts), game_change_counts=dict(tot),
           per_game_thread_cpu_ratio=cpu_new / cpu_old, decks=result,
           forecast_execution_divergences=fd,
           forecast_divergence_interleaving_repairs=fd_repairs)
(d / 'result.json').write_text(json.dumps(out, indent=2) + '\n')
(d / 'all-games.json.gz').write_bytes(gzip.compress(json.dumps(games, separators=(',', ':')).encode(), mtime=0))
for f, h in meta['inputs'].items():
    assert hashlib.sha256((root / f).read_bytes()).hexdigest() == h, f

lines = ['| deck | original | A | delta (se) | earlier | later | lost | recovered | CPU A/orig |', '|---|---:|---:|---:|---:|---:|---:|---:|---:|']
for deck, r in sorted(result.items(), key=lambda kv: kv[1]['paired_delta_mean']):
    c = r['counts']
    lines.append(f"| {deck} | {r['old_mean']:.4f} | {r['new_mean']:.4f} | {r['paired_delta_mean']:+.4f} ({r['paired_delta_se']:.4f}) | "
                 f"{c.get('earlier', 0)} | {c.get('later', 0)} | {c.get('lost', 0)} | {c.get('recovered', 0)} | {r['new_cpu_s'] / r['old_cpu_s']:.3f} |")
(d / 'main69-table.md').write_text('\n'.join(lines) + '\n')
meta.update(status='COMPLETE', deck_mean_counts=dict(counts), game_change_counts=dict(tot))
(d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
print('fresh1017 analysed:', dict(counts), dict(tot), 'thread-CPU ratio %.4f' % (cpu_new / cpu_old), 'FD', len(fd))
