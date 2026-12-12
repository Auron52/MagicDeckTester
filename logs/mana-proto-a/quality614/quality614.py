from pathlib import Path
import datetime, hashlib, itertools, json, os, re, subprocess

root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');os.chdir(root)
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
binary=s/'mtg-i83-pgo';sha='e551f6a064121b050a0438f1b1304c0eec210cfac11db3d320fefa41d695adca'
assert hashlib.sha256(binary.read_bytes()).hexdigest()==sha
templates=json.loads((s/'quality599.json').read_text())['jobs']
decks={}
for label in ['Gods','UnpredictableCyclone']:
    decks[label]=next(j for j in templates if j['name'].startswith('quality599-'+label+'-augnative-'))
perms=list(itertools.permutations(['old','A_native','A_full']))
jobs=[]
for di,(label,template) in enumerate(decks.items()):
    for ci,(cohort,seed,life,heads) in enumerate([('reused_standard',1060000,20,1),('fresh_standard',1187000,20,1),('fresh_2hg',1187000,30,2)]):
        for chunk in range(100):
            for arm in perms[(chunk+di+ci)%len(perms)]:
                j=json.loads(json.dumps(template));j.update(name=arm+'__'+label+'_'+cohort+'_c'+str(chunk),games=10,seed=seed+10*chunk,game_index=seed+10*chunk,starting_life=life,opponent_heads=heads)
                j['flags'].update(MTG_MANA_SOLVER_AUGMENT=arm!='old',MTG_MANA_IDEAL_ORDER=arm!='old',MTG_MANA_PLAN_CERT=arm!='old',MTG_MANA_NATIVE_TAIL=arm=='A_native',MTG_FLUCT_HOLLOW_FIRST=False)
                jobs.append(j)
manifest=s/'quality614.json'
manifest.write_text(json.dumps(dict(same_seed_inflight=0,jobs=jobs),indent=2)+'\n')
assert len(jobs)==1800 and sum(j['games'] for j in jobs)==18000
inputs=[root/'src/cards/data/cards.json',root/'src/ai/data/heuristic_defaults.env']
for t in decks.values():inputs.extend(p for p in (root/t['deck']).parent.iterdir() if p.is_file())
meta=dict(status='RUNNING',source_commit='c7d647c2eb88c8bee810a5701f7d49d3621c5a5f',source_tree='73a7c1822fe67320d053ff2d886ca48af1bd9c1a',binary=str(binary),binary_sha256=sha,workers=len(os.sched_getaffinity(0)),rss_cap_gb=28,jobs=1800,games=18000,inputs={str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in inputs},scope='Two-deck forecast-tail policy measurement on frozen i83. Reused 1000 standard plus fresh1000 standard and real2HG per deck/arm. Separate original, A native tail and A full tail; not an adoption or a full69 remeasurement.',started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
def save():(s/'quality614-meta.json').write_text(json.dumps(meta,indent=2)+'\n')
save()
env=dict(os.environ,MTG_RSS_CAP_GB='28',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1',MTG_FD_ORACLE='1')
for k in ['MTG_AUGMENT_WALK_CHECK','MTG_RESOURCE_BOARD_CHECK','MTG_FLUCT_HOLLOW_FIRST']:env.pop(k,None)
try:
    with (s/'quality614.out').open('w') as out,(s/'quality614.err').open('w') as err:
        r=subprocess.run(['flock','/workspaces/MagicDeckTester/build/.heavy.lock',str(binary),'--batch',str(manifest),'--threads',str(meta['workers']),'--game-log-dir',str(s/'quality614-wins')],stdout=out,stderr=err,env=env)
    meta['engine_own_exit']=r.returncode;save();assert r.returncode==0,r.returncode
    rx=re.compile(r'(?m)^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)')
    rows={m[1]:dict(played=int(m[2]),mean=float(m[3]),digest=m[4],units=int(m[6])) for m in rx.finditer((s/'quality614.out').read_text())}
    assert len(rows)==len(jobs) and sum(v['played'] for v in rows.values())==18000
    for p,h in meta['inputs'].items():assert hashlib.sha256((root/p).read_bytes()).hexdigest()==h,p
    subprocess.run(['python3','scripts/ab_wall.py',str(manifest),str(s/'quality614.out'),'--base','old','--arms','A_native,A_full'],stdout=(s/'quality614-wall.txt').open('w'),check=True)
    meta.update(status='COMPLETE',all_jobs_complete=True,completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat());save()
    print('quality614 OWNexit0 all1800/18000 complete',flush=True)
except BaseException as e:
    meta.update(status='FAILED',error=repr(e));save();raise
