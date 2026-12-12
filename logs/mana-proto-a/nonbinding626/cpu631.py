from pathlib import Path
import datetime, hashlib, json, os, re, subprocess

root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a'); os.chdir(root)
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
templates={j['name']:j for j in json.loads((s/'walk609.json').read_text())['jobs']}
cases={
 'AAhold':'AA-known-augnative-hold-single',
 'EDFhold':'edf407-1020480-augnative-normal-hold',
 'Worldfire':'Worldfire-augnative-995541',
 'Godshot':'profile514-Gods-augnative',
}
jobs=[]
for rep in range(4):
 for ci,(case,name) in enumerate(cases.items()):
  for arm in (['off','on'] if (rep+ci)%2==0 else ['on','off']):
   j=json.loads(json.dumps(templates[name])); assert j['games']==1
   j['name']=arm+'__'+case+'_r'+str(rep)
   j['flags']['MTG_AUGMENT_NONBINDING_BOUND']=arm=='on'
   jobs.append(j)
manifest=s/'cpu631.json'; assert not manifest.exists()
manifest.write_text(json.dumps(dict(same_seed_inflight=0,jobs=jobs),indent=2)+'\n')
binary=s/'mtg-i88-nonbinding'
v=json.loads((s/'verify626.json').read_text())
assert hashlib.sha256(binary.read_bytes()).hexdigest()==v['binary_sha256']
for p,h in v['source_hashes'].items():assert hashlib.sha256((root/p).read_bytes()).hexdigest()==h,p
inputs=[root/'src/cards/data/cards.json',root/'src/ai/data/heuristic_defaults.env']
for p in {j['deck'] for j in jobs}:inputs.extend(f for f in (root/p).parent.iterdir() if f.is_file())
meta=dict(status='RUNNING',started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),binary=str(binary),binary_sha256=v['binary_sha256'],source_hashes=v['source_hashes'],compiler='Release quick development measurement, same frozen binary both arms; not a long PGO run or an all-deck cost claim',workers=len(os.sched_getaffinity(0)),rss_cap_gb=28,games=len(jobs),co_runner='EDF565 actuald8/b0 two small slots, about9.6GB; no second heavy job',cases=cases,inputs={str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in inputs})
def save():(s/'cpu631-meta.json').write_text(json.dumps(meta,indent=2)+'\n')
save()
env=dict(os.environ,MTG_RSS_CAP_GB='28',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1',MTG_FD_ORACLE='1',MTG_PGO='0')
for k in ['MTG_AUGMENT_WALK_CHECK','MTG_RESOURCE_BOARD_CHECK','MTG_AUGMENT_NONBINDING_BOUND']:env.pop(k,None)
try:
 with (s/'cpu631.out').open('w') as out,(s/'cpu631.err').open('w') as err:
  r=subprocess.run(['flock','/workspaces/MagicDeckTester/build/.heavy.lock',str(binary),'--batch',str(manifest),'--threads',str(meta['workers']),'--game-log-dir',str(s/'cpu631-wins')],stdout=out,stderr=err,env=env)
 meta['engine_own_exit']=r.returncode;save();assert r.returncode==0,r.returncode
 rx=re.compile(r'(?m)^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)')
 rows={m[1]:(int(m[2]),m[3],m[4],int(m[6])) for m in rx.finditer((s/'cpu631.out').read_text())}
 assert len(rows)==len(jobs)
 meta['equivalence_changes']=[]
 for j in jobs:
  if not j['name'].startswith('off__'):continue
  off=j['name'];on='on__'+off.split('__',1)[1]
  if rows[off]!=rows[on]:meta['equivalence_changes'].append(dict(off=off,on=on))
  for suffix in ['wins','units']:assert (s/'cpu631-wins'/(off+'.'+suffix)).read_bytes()==(s/'cpu631-wins'/(on+'.'+suffix)).read_bytes(),(off,suffix)
 raw=(s/'cpu631.err').read_text();stats={}
 for line in raw.splitlines():
  if line.startswith('[mana-play] '):
   f=dict(re.findall(r'(\w+)=(\S+)',line));stats[f['job']]=f
 assert len(stats)==len(jobs)
 for j in jobs:
  if j['name'].startswith('off__'):
   off=j['name'];on='on__'+off.split('__',1)[1];assert stats[off]['fp']==stats[on]['fp'],off
 meta['physical']={name:[int(x) for x in f['pf'].split('/')] for name,f in stats.items()}
 meta['fd_observations']=[dict(re.findall(r'(\w+)=(\S+)',line)) for line in raw.splitlines() if '[fd-diverge]' in line]
 assert not meta['equivalence_changes']
 for p,h in meta['inputs'].items():assert hashlib.sha256((root/p).read_bytes()).hexdigest()==h,p
 for p,h in meta['source_hashes'].items():assert hashlib.sha256((root/p).read_bytes()).hexdigest()==h,p
 for label in ['all',*cases]:
  sub=dict(same_seed_inflight=0,jobs=[j for j in jobs if label=='all' or '__'+label+'_' in j['name']])
  path=s/('cpu631-'+label+'.json');path.write_text(json.dumps(sub,indent=2)+'\n')
  with (s/('cpu631-'+label+'-wall.txt')).open('w') as out:subprocess.run(['python3','scripts/ab_wall.py',str(path),str(s/'cpu631.out'),'--base','off','--arms','on'],stdout=out,check=True)
 meta.update(status='COMPLETE',completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat());save()
 print('cpu631 complete32games, exactplay/work, balancedreports written',flush=True)
except BaseException as e:
 meta.update(status='FAILED',error=repr(e));save();raise
