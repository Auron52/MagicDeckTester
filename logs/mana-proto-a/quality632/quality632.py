from pathlib import Path
import datetime, hashlib, json, os, re, subprocess

root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');os.chdir(root)
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
binary=s/'mtg-i83-pgo';sha='e551f6a064121b050a0438f1b1304c0eec210cfac11db3d320fefa41d695adca'
assert hashlib.sha256(binary.read_bytes()).hexdigest()==sha
source=json.loads((s/'quality611.json').read_text())['jobs']; jobs=[];controls={};extras={}
for j in source:
 if j['name'].rsplit('-',1)[-1] not in ['old','A','A_full_tail']:continue
 n=json.loads(json.dumps(j));n['name']=j['name'].replace('quality611-','quality632-');jobs.append(n);controls[n['name']]=j['name']
assert len(jobs)==39
for label,seed in [('Gods',1187815),('UnpredictableCyclone',1187092)]:
 for fmt,life,heads in [('standard',20,1),('2hg',30,2)]:
  for arm in ['old','A','A_full_tail']:
   j=next(j for j in source if j['name'].startswith('quality611-'+label+'-') and j['name'].endswith('-'+arm))
   n=json.loads(json.dumps(j));n.update(name=f'quality632-{label}-{seed}-{arm}-{fmt}',seed=seed,game_index=seed,starting_life=life,opponent_heads=heads)
   jobs.append(n);extras[n['name']]=(label+'_fresh_'+fmt,{'old':'old','A':'A_native','A_full_tail':'A_full'}[arm],seed)
manifest=s/'quality632.json';assert not manifest.exists();manifest.write_text(json.dumps(dict(same_seed_inflight=0,jobs=jobs),indent=2)+'\n')
meta=dict(status='RUNNING',started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),binary=str(binary),binary_sha256=sha,source_commit='c7d647c2eb88c8bee810a5701f7d49d3621c5a5f',workers=len(os.sched_getaffinity(0)),rss_cap_gb=28,games=len(jobs),scope='Print-only P16/P17 site ledger plus action traces on13known losses x3existing policies and two new adverse seeds in standard/real2HG; normal settings, no CPU claim, no repricing or new strategic branch',co_runner='EDF565 two small slots; possible small two-slot source-comment rebuild, not another big job')
inputs=[root/'src/cards/data/cards.json',root/'src/ai/data/heuristic_defaults.env']
for p in {j['deck'] for j in jobs}:inputs.extend(f for f in (root/p).parent.iterdir() if f.is_file())
meta['inputs']={str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in inputs}
def save():(s/'quality632-meta.json').write_text(json.dumps(meta,indent=2)+'\n')
save()
env=dict(os.environ,MTG_RSS_CAP_GB='28',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1',MTG_FD_ORACLE='1',MTG_P16_TRACE='1',MTG_P17_LEDGER='1')
for k in ['MTG_AUGMENT_WALK_CHECK','MTG_RESOURCE_BOARD_CHECK','MTG_AUGMENT_NONBINDING_BOUND','MTG_TRACE']:env.pop(k,None)
try:
 with (s/'quality632.out').open('w') as out,(s/'quality632.err').open('w') as err:
  r=subprocess.run(['flock','/workspaces/MagicDeckTester/build/.heavy.lock',str(binary),'--batch',str(manifest),'--threads',str(meta['workers']),'--game-log-dir',str(s/'quality632-wins'),'--game-trace-dir',str(s/'quality632-traces')],stdout=out,stderr=err,env=env)
 meta['engine_own_exit']=r.returncode;save();assert r.returncode==0,r.returncode
 rx=re.compile(r'(?m)^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)')
 def rows(name):return {m[1]:(int(m[2]),m[3],m[4],int(m[6])) for m in rx.finditer((s/name).read_text())}
 old=rows('quality611.out');now=rows('quality632.out');assert len(now)==len(jobs)
 meta['control_changes']=[dict(job=n,old=old[p],new=now[n]) for n,p in controls.items() if old[p]!=now[n]]
 for n,p in controls.items():
  for suffix in ['wins','units']:assert (s/'quality632-wins'/(n+'.'+suffix)).read_bytes()==(s/'quality611-wins'/(p+'.'+suffix)).read_bytes(),(n,suffix)
 assert not meta['control_changes']
 raw=(s/'quality632.err').read_text();stats={}
 for line in raw.splitlines():
  if line.startswith('[mana-play] '):
   f=dict(re.findall(r'(\w+)=(\S+)',line));stats[f['job']]=f
 assert len(stats)==len(jobs)
 population=json.loads((s/'quality614-all-games.json').read_text());meta['extra_changes']=[]
 for n,(g,a,gi) in extras.items():
  o=population[g][a][str(gi)];f=stats[n]
  wins=(s/'quality632-wins'/(n+'.wins')).read_text().split();units=(s/'quality632-wins'/(n+'.units')).read_text().split()
  assert int(wins[0])==int(units[0])==gi
  if (int(wins[1]),wins[2],int(units[1]),f['fp'])!=(o['wt'],o['digest'],o['units'],o['fp']):meta['extra_changes'].append(n)
 assert not meta['extra_changes'],meta['extra_changes']
 meta['fd_observations']=[dict(re.findall(r'(\w+)=(\S+)',line)) for line in raw.splitlines() if '[fd-diverge]' in line]
 meta['p17_lines']=sum(line.startswith('[p17] ') for line in raw.splitlines())
 assert meta['p17_lines']>0
 for p,h in meta['inputs'].items():assert hashlib.sha256((root/p).read_bytes()).hexdigest()==h,p
 meta.update(status='COMPLETE',completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat());save();print('quality632 complete51games exact all controls; site-ledger analysis remains owed',flush=True)
except BaseException as e:
 meta.update(status='FAILED',error=repr(e));save();raise
