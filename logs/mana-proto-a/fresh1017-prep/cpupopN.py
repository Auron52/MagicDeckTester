"""cpupopN (generalised cpupop1034: CPUPOP_NAME, CPUPOP_BASE, CPUPOP_CAND, CPUPOP_RSS_CAP_GB, CPUPOP_WORKERS).
Original docstring -- cpupop1034: population identity + CPU check of the cpu1032 A cost cuts (branch wip/mana-proto-a-cpu-20261213).

Runs fresh1017's TRIAL jobs for every deck, chunks c0..c(CPUPOP_CHUNKS-1) (10 games each; default 50 -> 500 games/deck,
34,500 games), once per binary: base (cpu1032/mtg-base = 47999f870 Release) then cand (cpu1032/mtg-c3 = 29f86ce93
Release), each a pooled `mtg --batch` through scripts/heavy_run.sh, same env and worker count. Compares every game's
win turn, digest and units (must be identical) and per-deck summed per-game thread CPU (game_ns) cand/base.
Resumable: a binary whose wins are complete (DONE_<arm>) is not re-run. Output S8/cpupop1034/.
"""
from pathlib import Path
import collections, datetime, hashlib, json, os, re, subprocess, sys
root = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
d = s8 / os.environ.get('CPUPOP_NAME', 'cpupop1034')
arms = dict(base=Path(os.environ.get('CPUPOP_BASE', s8 / 'cpu1032' / 'mtg-base')), cand=Path(os.environ.get('CPUPOP_CAND', s8 / 'cpu1032' / 'mtg-c3')))
cap = os.environ.get('CPUPOP_RSS_CAP_GB', '40')
nchunk = int(os.environ.get('CPUPOP_CHUNKS', '50'))
workers = int(os.environ.get('CPUPOP_WORKERS', len(os.sched_getaffinity(0))))
d.mkdir(exist_ok=True)
if not (d / 'manifest.json').exists():
    jobs = [j for j in json.loads((s8 / 'fresh1017' / 'manifest.json').read_text())['jobs']
            if j['name'].startswith('trial__') and int(j['name'].rsplit('_fresh_c', 1)[1]) < nchunk]
    (d / 'manifest.json').write_text(json.dumps(dict(same_seed_inflight=0, jobs=jobs), indent=2) + '\n')
    meta = dict(status='RUNNING', started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
                binaries={a: str(b) for a, b in arms.items()},
                sha256={a: hashlib.sha256(b.read_bytes()).hexdigest() for a, b in arms.items()},
                jobs=len(jobs), chunks=nchunk, workers=workers, rss_cap_gb=float(cap))
    (d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
meta = json.loads((d / 'meta.json').read_text())
jobs = json.loads((d / 'manifest.json').read_text())['jobs']
env = dict(os.environ, MTG_RSS_CAP_GB=cap, MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1')
for k in list(env):
    if k.startswith(('MTG_P16', 'MTG_P17', 'MTG_MANA_', 'MTG_AUGMENT_', 'MTG_AA_HOLD', 'MTG_EDF_HOLD', 'MTG_FLUCT')) and k != 'MTG_MANA_SOLVER_PLAY_STATS':
        env.pop(k)
for k in ['MTG_RESOURCE_BOARD_CHECK', 'MTG_TRACE', 'MTG_PGO', 'MTG_FD_ORACLE']:
    env.pop(k, None)
for arm, binary in arms.items():
    if (d / f'DONE_{arm}').exists():
        continue
    assert hashlib.sha256(binary.read_bytes()).hexdigest() == meta['sha256'][arm]
    with (d / f'{arm}.out').open('w') as out, (d / f'{arm}.err').open('w') as err:
        rc = subprocess.call(['bash', str(root / 'scripts/heavy_run.sh'), str(binary), '--batch', str(d / 'manifest.json'),
                              '--threads', str(workers), '--game-log-dir', str(d / f'wins-{arm}')], env=env, stdout=out, stderr=err)
    meta[f'exit_{arm}'] = rc
    (d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    if rc != 0:
        sys.exit(rc)
    (d / f'DONE_{arm}').write_text('ok\n')


def read(arm):
    g = {}
    for j in jobs:
        deck = j['name'].split('__', 1)[1].rsplit('_fresh_c', 1)[0]
        w = d / f'wins-{arm}' / (j['name'] + '.wins')
        u = d / f'wins-{arm}' / (j['name'] + '.units')
        us = {a[0]: int(a[1]) for l in u.read_text().splitlines() if len(a := l.split()) == 2}
        for l in w.read_text().splitlines():
            a = l.split()
            if len(a) == 3:
                g[(deck, a[0])] = [int(a[1]), a[2], us[a[0]], 0]
    for l in (d / f'{arm}.err').open():
        if l.startswith('[mana-play]'):
            f = dict(re.findall(r'(\w+)=(\S+)', l))
            deck = f['job'].split('__', 1)[1].rsplit('_fresh_c', 1)[0]
            g[(deck, f['ggi'])][3] = int(f['game_ns'])
    return g


b, c = read('base'), read('cand')
assert set(b) == set(c) and len(b) == 10 * len(jobs), (len(b), len(c))
diff = [k for k in b if b[k][:3] != c[k][:3]]
missing_ns = sum(1 for k in b if b[k][3] == 0 or c[k][3] == 0)
per = collections.defaultdict(lambda: [0, 0, 0])
for k in b:
    per[k[0]][0] += 1; per[k[0]][1] += b[k][3]; per[k[0]][2] += c[k][3]
tb = sum(v[1] for v in per.values()); tc = sum(v[2] for v in per.values())
res = dict(games=len(b), differing=len(diff), differing_per_deck=dict(collections.Counter(k[0] for k in diff)), differing_list=[list(k) + b[k][:3] + c[k][:3] for k in diff[:50]],
           games_missing_game_ns=missing_ns, cpu_ratio_all=tc / tb, base_cpu_s=tb / 1e9, cand_cpu_s=tc / 1e9,
           per_deck={k: dict(games=v[0], base_s=v[1] / 1e9, cand_s=v[2] / 1e9, ratio=v[2] / v[1]) for k, v in sorted(per.items())})
meta.update(status='COMPLETE', result=res, analysed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
(d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
print('differing per deck', dict(collections.Counter(k[0] for k in diff)))
print('cpupop: games', len(b), 'differing', len(diff), 'cpu ratio %.4f' % (tc / tb), 'missing ns', missing_ns)
for k, v in sorted(per.items(), key=lambda kv: kv[1][2] / kv[1][1]):
    print(f'{k:28s} {v[2] / v[1]:.3f}  base {v[1] / 1e9:8.1f}s')
