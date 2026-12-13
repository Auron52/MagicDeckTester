"""weather1037: compare the two Weather the Storm placements of A's ideal order (USER 2026-12-13) on the AA deck.

Arms, pooled in ONE batch on WX_BINARY (default S8/mtg-i133-weather, Release):
  wdef__   A's trial jobs as they are: Weather after one other spell, checked against "before the Alchemist tap".
  wlate__  the same jobs + MTG_MANA_IDEAL_WEATHER_LATE: as late as it can go before the Alchemist's first tap.
  old__    the first WX_OLD_CHUNKS original-arm chunks per source (sanity: the original engine cannot move).
Sources: the AA jobs of WX_SRC (default fresh1021,fresh1025: seeds 1502000-1505999 + 1506000-1515999, 14,000 games).
Baseline A = fixpop1033's trial outputs (HEAD-identical A, byte-checked by cpupop1034); original = each source's old arm.
WX_CHUNKS limits the chunks per source (a small-lane smoke); WX_WORKERS the threads (default all).
Output S8/<WX_NAME, default weather1037>/.
"""
from pathlib import Path
import datetime, gzip, hashlib, json, os, subprocess, sys, collections, re
root = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
d = s8 / os.environ.get('WX_NAME', 'weather1037')
SRCS = os.environ.get('WX_SRC', 'fresh1021,fresh1025').split(',')
DECK = 'AccomplishedAlchemist'
binary = Path(os.environ.get('WX_BINARY', str(s8 / 'mtg-i133-weather')))
chunks = int(os.environ.get('WX_CHUNKS', '100000'))
old_chunks = int(os.environ.get('WX_OLD_CHUNKS', '20'))
sha = hashlib.sha256(binary.read_bytes()).hexdigest()
if not (d / 'meta.json').exists():
    d.mkdir()
    jobs = []
    for src in SRCS:
        num = src[len('fresh'):]
        for j in json.loads((s8 / src / 'manifest.json').read_text())['jobs']:
            arm, rest = j['name'].split('__', 1)
            deck, c = rest.rsplit('_fresh_c', 1)
            if deck != DECK:
                continue
            if arm == 'trial' and int(c) < chunks:
                for new, extra in (('wdef', {}), ('wlate', {'MTG_MANA_IDEAL_WEATHER_LATE': True})):
                    k = json.loads(json.dumps(j))
                    k['name'] = f'{new}__{deck}_fresh_c{num}x{c}'
                    k['flags'].update(extra)
                    jobs.append(k)
            elif arm == 'old' and int(c) < min(old_chunks, chunks):
                k = json.loads(json.dumps(j))
                k['name'] = f'old__{deck}_fresh_c{num}x{c}'
                jobs.append(k)
    (d / 'manifest.json').write_text(json.dumps(dict(same_seed_inflight=0, jobs=jobs), indent=2) + '\n')
    workers = int(os.environ.get('WX_WORKERS', len(os.sched_getaffinity(0))))
    meta = dict(status='RUNNING', started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(), binary=str(binary),
                binary_sha256=sha, src_commit=subprocess.check_output(['git', '-C', str(root), 'rev-parse', 'HEAD'], text=True).strip(),
                sources=SRCS, jobs=len(jobs), workers=workers, rss_cap_gb=30, driver_pid=os.getpid())
    (d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = dict(os.environ, MTG_RSS_CAP_GB='30', MTG_FD_ORACLE='1', MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1')
    for k in list(env):
        if k.startswith(('MTG_P16', 'MTG_P17', 'MTG_MANA_', 'MTG_AUGMENT_', 'MTG_AA_HOLD', 'MTG_EDF_HOLD', 'MTG_FLUCT')) and k != 'MTG_MANA_SOLVER_PLAY_STATS':
            env.pop(k)
    for k in ['MTG_RESOURCE_BOARD_CHECK', 'MTG_TRACE', 'MTG_PGO']:
        env.pop(k, None)
    runner = [str(root / 'scripts/heavy_run.sh')] if os.environ.get('WX_LANE') != 'small' else \
        [str(root / 'scripts/box_lane.sh'), '--slots', str(workers), '--cap-gb', '4', '--']
    with (d / 'batch.out').open('w') as out, (d / 'batch.err').open('w') as err:
        rc = subprocess.call(['bash'] + runner + [str(binary), '--batch', str(d / 'manifest.json'),
                              '--threads', str(workers), '--game-log-dir', str(d / 'wins')], env=env, stdout=out, stderr=err)
    meta.update(engine_own_exit=rc, status='ENGINE_COMPLETE' if rc == 0 else 'FAILED')
    (d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    if rc != 0:
        sys.exit(rc)
meta = json.loads((d / 'meta.json').read_text())
# WX_RESUME=1 after an RSS-cap kill (exit 137; weather1037 at 24 workers / 30 GB, 2026-12-13 11:50 UTC): a job's .wins
# is written whole when the job ends, so a job with a .wins of `games` rows is complete. Re-run EVERY arm of a chunk
# with any incomplete arm (the arms of one chunk stay in one pool); earlier streams are kept as batch.<k>.out/.err.
if meta['status'] == 'FAILED' and os.environ.get('WX_RESUME') == '1':
    assert meta['engine_own_exit'] == 137 and sha == meta['binary_sha256'], meta
    k = 1
    while (d / f'batch.{k}.err').exists():
        k += 1
    (d / 'batch.out').rename(d / f'batch.{k}.out')
    (d / 'batch.err').rename(d / f'batch.{k}.err')
    jobs = json.loads((d / 'manifest.json').read_text())['jobs']
    def complete(j):
        p = d / 'wins' / (j['name'] + '.wins')
        return p.exists() and sum(1 for l in p.read_text().splitlines() if len(l.split()) == 3) == j['games']
    bad = {j['name'].split('__', 1)[1] for j in jobs if not complete(j)}
    todo = [j for j in jobs if j['name'].split('__', 1)[1] in bad]
    man = d / f'manifest.r{k}.json'
    man.write_text(json.dumps(dict(same_seed_inflight=0, jobs=todo), indent=2) + '\n')
    workers = int(os.environ.get('WX_WORKERS', meta['workers']))
    meta.setdefault('attempts', []).append(dict(workers=meta['workers'], exit=137, complete_jobs=len(jobs) - len(todo)))
    meta.update(status='RUNNING_RESUME', workers=workers, resume_jobs=len(todo), resume_chunks=len(bad),
                worker_exception='AA-only pool exceeded the 30 GB cap at 24 workers in 25 min; resumed with fewer workers')
    (d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('resume jobs', len(todo), 'chunks', len(bad), 'workers', workers, flush=True)
    env = dict(os.environ, MTG_RSS_CAP_GB='30', MTG_FD_ORACLE='1', MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1')
    for key in list(env):
        if key.startswith(('MTG_P16', 'MTG_P17', 'MTG_MANA_', 'MTG_AUGMENT_', 'MTG_AA_HOLD', 'MTG_EDF_HOLD', 'MTG_FLUCT')) and key != 'MTG_MANA_SOLVER_PLAY_STATS':
            env.pop(key)
    for key in ['MTG_RESOURCE_BOARD_CHECK', 'MTG_TRACE', 'MTG_PGO']:
        env.pop(key, None)
    with (d / 'batch.out').open('w') as out, (d / 'batch.err').open('w') as err:
        rc = subprocess.call(['bash', str(root / 'scripts/heavy_run.sh'), str(binary), '--batch', str(man),
                              '--threads', str(workers), '--game-log-dir', str(d / 'wins')], env=env, stdout=out, stderr=err)
    meta.update(engine_own_exit=rc, status='ENGINE_COMPLETE' if rc == 0 else 'FAILED')
    (d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    if rc != 0:
        sys.exit(rc)
    assert all(complete(j) for j in jobs)
assert meta['status'] in ('ENGINE_COMPLETE', 'COMPLETE'), meta['status']
base = {src: json.loads(gzip.decompress((s8 / src / 'all-games.json.gz').read_bytes()))[DECK] for src in SRCS}
fix = s8 / 'fixpop1033' / 'wins'
sc = lambda w: w if w > 0 else 9
def wins(p):
    r = {}
    for l in p.read_text().splitlines():
        a = l.split()
        if len(a) == 3: r[a[0]] = (int(a[1]), a[2])
    return r
out = {}
old_check = collections.Counter()
for j in json.loads((d / 'manifest.json').read_text())['jobs']:
    arm, rest = j['name'].split('__', 1)
    srcnum, c = rest.rsplit('_fresh_c', 1)[1].split('x')
    src = 'fresh' + srcnum
    got = wins(d / 'wins' / (j['name'] + '.wins'))
    if arm == 'old':
        for gi, (wt, fp) in got.items():
            old_check['same' if base[src]['old'][gi]['wt'] == wt else 'DIFFERENT'] += 1
        continue
    a_head = wins(fix / f'trial__{DECK}_fresh_c{srcnum}x{c}.wins')
    r = out.setdefault(arm, dict(n=0, s_old=0, s_A=0, s_arm=0, vs_A=collections.Counter(), vs_old=collections.Counter(),
                                 order_moved=0, changes=[]))
    for gi, (wt, fp) in got.items():
        o = base[src]['old'][gi]['wt']; t, tfp = a_head[gi]
        r['n'] += 1; r['s_old'] += sc(o); r['s_A'] += sc(t); r['s_arm'] += sc(wt)
        if fp != tfp: r['order_moved'] += 1
        if wt != t:
            r['vs_A']['better' if sc(wt) < sc(t) else 'worse'] += 1
            r['changes'].append((int(gi), o, t, wt))
        if wt != o:
            r['vs_old']['earlier' if sc(wt) < sc(o) else 'later'] += 1
fd = collections.Counter()
fd_lines = []
fd_seen = set()   # a resumed chunk re-plays its games: count each (job, seed) once across batch*.err
for e in sorted(d.glob('batch*.err')):
    for l in e.open():
        if '[fd-diverge]' in l:
            f = dict(re.findall(r'(\w+)=(\S+)', l))
            if (f.get('job'), f.get('seed')) in fd_seen:
                continue
            fd_seen.add((f.get('job'), f.get('seed')))
            fd[f['job'].split('__')[0]] += 1; fd_lines.append(f)
summary = {k: dict(n=v['n'], old=v['s_old'] / v['n'], A=v['s_A'] / v['n'], arm=v['s_arm'] / v['n'],
                   fingerprint_moved=v['order_moved'], vs_A=dict(v['vs_A']), vs_old=dict(v['vs_old']),
                   changes=v['changes']) for k, v in sorted(out.items())}
meta.update(status='COMPLETE', summary=summary, old_check=dict(old_check), fd=dict(fd), fd_lines=fd_lines,
            analysed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
(d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
print('old arm', dict(old_check), 'FD per arm', dict(fd))
for k, v in summary.items():
    print(f"{k:6s} n {v['n']} old {v['old']:.4f} A@HEAD {v['A']:.4f} arm {v['arm']:.4f} fp-moved {v['fingerprint_moved']} "
          f"vs A {v['vs_A']} vs old {v['vs_old']}")
    print('   changes (gi, old, A, arm):', v['changes'][:12])
