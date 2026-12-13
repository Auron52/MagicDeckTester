"""(D8_SRC / D8_KINDS / D8_OUT: also used for later/lost backstops; verdict recovers / A-d8-miss.)
Useful-line evidence for fresh1017's EARLIER games: replay each at d8/b0 in both arms (one pooled big batch).

USER ruling (handoff 12-12): an original-arm d8/b0 miss of a line A finds is what justifies A's cost. For each
game A won earlier at play settings: if the ORIGINAL at d8/b0 still cannot reach A's play-setting turn, the gain is
a completeness gain (useful original miss); if it can, the gain is budget efficiency. Jobs from the fresh1017 arm
templates, games=1, depth 8, budget 0, ignore_play_profile, as recover1019. Output S8/earlier1022/.
"""
from pathlib import Path
import copy, datetime, hashlib, json, os, subprocess
root = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SRCRUN = os.environ.get('D8_SRC', 'fresh1017')
KINDS = set(os.environ.get('D8_KINDS', 'earlier').split(','))
src = s8 / SRCRUN
d = s8 / os.environ.get('D8_OUT', 'earlier1022')
d.mkdir()
fm = json.loads((src / 'meta.json').read_text())
binary = Path(fm['binary'])
assert hashlib.sha256(binary.read_bytes()).hexdigest() == fm['binary_sha256']
res = json.loads((src / 'result.json').read_text())
targets = [(deck, c['gi'], c['old_wt'], c['new_wt']) for deck, r in sorted(res['decks'].items())
           for c in r['changes'] if c['kind'] in KINDS]
tmpl = {}
for j in json.loads((s8 / 'fresh1017' / 'manifest.json').read_text())['jobs']:
    arm, rest = j['name'].split('__', 1)
    tmpl.setdefault((rest.rsplit('_fresh_c', 1)[0], arm), j)
jobs = []
for deck, gi, _, _ in targets:
    for arm in ('old', 'trial'):
        j = copy.deepcopy(tmpl[(deck, arm)])
        j.update(name=f'{arm}__{deck}_{gi}_d8b0', games=1, seed=gi, game_index=gi, depth=8, budget_ms=0,
                 ignore_play_profile=True)
        jobs.append(j)
(d / 'manifest.json').write_text(json.dumps(dict(same_seed_inflight=0, jobs=jobs), indent=2) + '\n')
workers = len(os.sched_getaffinity(0))
meta = dict(status='RUNNING', started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(), binary=str(binary),
            binary_sha256=fm['binary_sha256'], targets=[dict(deck=a, gi=b, play_old=c, play_new=e) for a, b, c, e in targets],
            workers=workers, rss_cap_gb=40, driver_pid=os.getpid(),
            scope='d8/b0 both arms for every fresh1017 earlier game: completeness vs budget-efficiency attribution.')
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
wins = {}
for j in jobs:
    p = d / 'wins' / (j['name'] + '.wins')
    if p.exists():
        a = p.read_text().split()
        wins[j['name']] = dict(wt=int(a[1]), digest=a[2])
rows = []
for deck, gi, po, pn in targets:
    o, n = wins.get(f'old__{deck}_{gi}_d8b0'), wins.get(f'trial__{deck}_{gi}_d8b0')
    if o is None or n is None:
        rows.append(dict(deck=deck, gi=gi, missing=True)); continue
    sc = lambda w: w if w > 0 else 9
    rows.append(dict(deck=deck, gi=gi, play_old=po, play_new=pn, d8_old=o['wt'], d8_new=n['wt'], same_digest=o['digest'] == n['digest'],
                     verdict=('original-d8-miss' if sc(o['wt']) > sc(pn) else 'budget-efficiency') if sc(pn) < sc(po) else
                     ('recovers' if sc(n['wt']) <= sc(po) else 'A-d8-miss')))
meta.update(status='COMPLETE' if rc == 0 else 'FAILED', engine_own_exit=rc, rows=rows,
            completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
(d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
import collections
print('earlier1022 exit', rc, collections.Counter(r.get('verdict', 'missing') for r in rows))
