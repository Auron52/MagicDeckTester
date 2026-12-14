"""Generalised resume1018 (FRESH_NAME, RESUME_WORKERS, RESUME_RSS_CAP_GB). First used: fresh1036, whose 24-worker
attempt hit the 30 GB RSS cap (shared-box cap) at 10:51 UTC after RSS climbed 20.6 -> 27.1 -> 30 GB over 1.6 h.

Original note (fresh1017 after its 32-worker attempt hit the 40 GB RSS cap, exit 137, 14,541/27,600 jobs done):

Re-runs BOTH arms of every chunk with any incomplete arm, so each old/trial chunk pair is timed inside one
pool. The first attempt's streams are kept as batch.1.out/.err; mana_inplay.read_results lets a later
attempt supersede an earlier one per job. Worker count 24 (recorded exception): at 32 workers RSS reached
40 GB with ~10 GB in bounded pools, so ~0.94 GB/worker unbounded -> ~32.5 GB expected at 24.
"""
from pathlib import Path
import datetime, hashlib, json, os, re, subprocess, sys

root = Path(os.environ.get('FRESH_ROOT', '/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a'))
d = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8') / os.environ['FRESH_NAME']
CAP = os.environ.get('RESUME_RSS_CAP_GB', '30')
sys.path.insert(0, str(root / 'scripts'))
import mana_inplay as mi
import collections as _c


def complete_all(jobs, stats, rows):
    # mi.complete_job scans every game key per job (quadratic); index once instead.
    by = _c.defaultdict(set)
    for (jn, gi) in stats:
        by[jn].add(gi)
    return {j['name'] for j in jobs if by[j['name']] == set(range(j['game_index'], j['game_index'] + j['games']))
            and int(rows.get(j['name'], {}).get('played', 0)) == j['games']}

meta = json.loads((d / 'meta.json').read_text())
assert meta['status'] == 'FAILED' and meta['engine_own_exit'] == 137
# Keep every attempt's streams: batch.1 = first attempt, batch.2 = first resume, ... (read_results reads batch.<k> in
# order, then batch, so a later attempt supersedes an earlier one per job; analyze reads FDs from every batch*.err).
k = 1
while (d / f'batch.{k}.out').exists():
    k += 1
(d / 'batch.out').rename(d / f'batch.{k}.out')
(d / 'batch.err').rename(d / f'batch.{k}.err')
jobs = json.loads((d / 'manifest.json').read_text())['jobs']
stats, rows = mi.read_results(str(d))
done = complete_all(jobs, stats, rows)
chunk = lambda n: n.split('__', 1)[1]
bad = {chunk(j['name']) for j in jobs if j['name'] not in done}
todo = [j for j in jobs if chunk(j['name']) in bad]
(d / 'manifest.2.json').write_text(json.dumps(dict(same_seed_inflight=0, jobs=todo), indent=2) + '\n')
binary = Path(meta['binary'])
assert hashlib.sha256(binary.read_bytes()).hexdigest() == meta['binary_sha256']
workers = int(os.environ.get('RESUME_WORKERS', '20'))
meta.setdefault('attempts', []).append(dict(attempt=k, workers=meta.get('workers_resume', meta['workers']), rss_cap_gb=meta['rss_cap_gb'], exit=137,
                                            complete_jobs=len(done), note='RSS cap exceeded (%s G) with %d workers' % (meta['rss_cap_gb'], meta['workers'])))
meta.update(status='RUNNING_RESUME', resume_jobs=len(todo), resume_chunks=len(bad), workers_resume=workers,
            resume_started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(), resume_driver_pid=os.getpid(),
            worker_exception='%d workers exceeded the %s GB RSS cap (RSS grows over the run); resume at %d workers, cap %s GB (shared box).' % (meta['workers'], meta['rss_cap_gb'], workers, CAP))
meta.pop('error', None)


def save():
    p = d / 'meta.tmp'
    p.write_text(json.dumps(meta, indent=2) + '\n')
    p.replace(d / 'meta.json')


save()
env = dict(os.environ, MTG_RSS_CAP_GB=CAP, MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1', MTG_FD_ORACLE='1')
for k in list(env):
    if k.startswith(('MTG_MANA_', 'MTG_AUGMENT_', 'MTG_P16', 'MTG_P17')) and k != 'MTG_MANA_SOLVER_PLAY_STATS':
        env.pop(k)
for k in ['MTG_AA_HOLD_EARLY_LIFE', 'MTG_EDF_HOLD_EARLY_UNTAPPERS', 'MTG_FLUCT_HOLLOW_FIRST', 'MTG_RESOURCE_BOARD_CHECK', 'MTG_TRACE', 'MTG_PGO']:
    env.pop(k, None)
env.update(meta.get('shared_engine_flags', {}))
print('resume jobs', len(todo), 'chunks', len(bad), 'already complete', len(done), flush=True)
with (d / 'batch.out').open('w') as out, (d / 'batch.err').open('w') as err:
    p = subprocess.Popen(['bash', str(root / 'scripts/heavy_run.sh'), str(binary), '--batch', str(d / 'manifest.2.json'),
                          '--threads', str(workers), '--game-log-dir', str(d / 'wins')], stdout=out, stderr=err, env=env)
    meta['engine_pid_resume'] = p.pid
    save()
    rc = p.wait()
meta['engine_own_exit'] = rc
if rc == 0:
    stats, rows = mi.read_results(str(d))
    assert len(complete_all(jobs, stats, rows)) == len(jobs)
    for f, h in meta['inputs'].items():
        assert hashlib.sha256((root / f).read_bytes()).hexdigest() == h, f
    meta.update(status='ENGINE_COMPLETE', completed_engine_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
else:
    meta.update(status='FAILED', error='resume exit %d' % rc)
save()
print('resume exit', rc, flush=True)
sys.exit(rc)
