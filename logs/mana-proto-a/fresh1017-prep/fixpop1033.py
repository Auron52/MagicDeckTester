"""fixpop1033: fixpop1029 generalised to several source runs (FIXPOP_SRC=fresh1021,fresh1025; default fresh1017).

Job names become trial__<deck>_fresh_c<srcnum>x<chunk> so pooled sources stay unique.

fixpop1029: population check of a candidate A build against fresh1017, trial arm only.

Runs fresh1017's TRIAL jobs (69 decks x 2000 games, seeds 1500000-1501999, same templates/flags) on a
candidate binary (default S8/mtg-i130-fd1026, the fd1026 landed-board order fix, Release). The original
arm cannot move (the fix is reachable only with A's flags), so each game is compared with fresh1017's
original and A arms: per deck changed win turns vs old A, vs original; FD lines. Release and PGO play
byte-identical games, so win turns/digests/units compare directly; CPU does not (different codegen).
Output S8/<FIXPOP_NAME, default fixpop1029>/.
"""
from pathlib import Path
import datetime, gzip, hashlib, json, os, subprocess, sys, collections, re
root = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
d = s8 / os.environ.get('FIXPOP_NAME', 'fixpop1029')
SRCS = os.environ.get('FIXPOP_SRC', 'fresh1017').split(',')
binary = Path(os.environ.get('FIXPOP_BINARY', str(s8 / 'mtg-i130-fd1026')))
sha = hashlib.sha256(binary.read_bytes()).hexdigest()
if not (d / 'meta.json').exists():
    d.mkdir()
    jobs = []
    for src in SRCS:
        for j in json.loads((s8 / src / 'manifest.json').read_text())['jobs']:
            if j['name'].startswith('trial__'):
                deck, c = j['name'].split('__', 1)[1].rsplit('_fresh_c', 1)
                j['name'] = f"trial__{deck}_fresh_c{src[len('fresh'):]}x{c}"
                jobs.append(j)
    only = os.environ.get('FIXPOP_DECKS')
    if only:
        keep = set(only.split(','))
        jobs = [j for j in jobs if j['name'].split('__', 1)[1].rsplit('_fresh_c', 1)[0] in keep]
    (d / 'manifest.json').write_text(json.dumps(dict(same_seed_inflight=0, jobs=jobs), indent=2) + '\n')
    workers = int(os.environ.get('FIXPOP_WORKERS', len(os.sched_getaffinity(0))))
    meta = dict(status='RUNNING', started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(), binary=str(binary),
                binary_sha256=sha, src_commit=subprocess.check_output(['git', '-C', str(root), 'rev-parse', 'HEAD'], text=True).strip(),
                sources=SRCS, jobs=len(jobs), workers=workers, rss_cap_gb=40, driver_pid=os.getpid())
    (d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = dict(os.environ, MTG_RSS_CAP_GB='40', MTG_FD_ORACLE='1', MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1')
    for k in list(env):
        if k.startswith(('MTG_P16', 'MTG_P17', 'MTG_MANA_', 'MTG_AUGMENT_', 'MTG_AA_HOLD', 'MTG_EDF_HOLD', 'MTG_FLUCT')) and k != 'MTG_MANA_SOLVER_PLAY_STATS':
            env.pop(k)
    for k in ['MTG_RESOURCE_BOARD_CHECK', 'MTG_TRACE', 'MTG_PGO']:
        env.pop(k, None)
    with (d / 'batch.out').open('w') as out, (d / 'batch.err').open('w') as err:
        rc = subprocess.call(['bash', str(root / 'scripts/heavy_run.sh'), str(binary), '--batch', str(d / 'manifest.json'),
                              '--threads', str(workers), '--game-log-dir', str(d / 'wins')], env=env, stdout=out, stderr=err)
    meta.update(engine_own_exit=rc, status='ENGINE_COMPLETE' if rc == 0 else 'FAILED')
    (d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    if rc != 0:
        sys.exit(rc)
meta = json.loads((d / 'meta.json').read_text())
base = {src: json.loads(gzip.decompress((s8 / src / 'all-games.json.gz').read_bytes())) for src in SRCS}
jobs = json.loads((d / 'manifest.json').read_text())['jobs']
sc = lambda w: w if w > 0 else 9
out = {}
for j in jobs:
    deck, c = j['name'].split('__', 1)[1].rsplit('_fresh_c', 1)
    src = 'fresh' + c.split('x')[0]
    p = d / 'wins' / (j['name'] + '.wins')
    for l in p.read_text().splitlines():
        a = l.split()
        if len(a) != 3: continue
        gi = a[0]; wt = int(a[1])
        o = base[src][deck]['old'][gi]['wt']; t = base[src][deck]['trial'][gi]['wt']
        r = out.setdefault(deck, dict(n=0, s_old=0, s_A=0, s_fix=0, fix_vs_A=collections.Counter(), changes=[]))
        r['n'] += 1; r['s_old'] += sc(o); r['s_A'] += sc(t); r['s_fix'] += sc(wt)
        if wt != t:
            r['fix_vs_A']['better' if sc(wt) < sc(t) else 'worse'] += 1
            r['changes'].append((int(gi), o, t, wt))
fd = [dict(re.findall(r'(\w+)=(\S+)', l)) for e in sorted(d.glob('batch*.err')) for l in e.open() if '[fd-diverge]' in l]
summary = {k: dict(n=v['n'], old=v['s_old'] / v['n'], A=v['s_A'] / v['n'], fix=v['s_fix'] / v['n'], fix_vs_A=dict(v['fix_vs_A']),
                   changes=v['changes']) for k, v in sorted(out.items())}
meta.update(status='COMPLETE', summary=summary, fd=fd, analysed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
(d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
tot = collections.Counter()
for v in out.values(): tot.update(v['fix_vs_A'])
print('fixpop', dict(tot), 'FD', len(fd))
for k, v in summary.items():
    if v['fix_vs_A']:
        print(f"{k:26s} old {v['old']:.4f} A {v['A']:.4f} fix {v['fix']:.4f} {v['fix_vs_A']} {v['changes'][:6]}")
