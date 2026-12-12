from pathlib import Path
import datetime, hashlib, json, os, re, subprocess
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');os.chdir(root)
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
v=json.loads((s/'verify644.json').read_text());assert v['status']=='COMPLETE'
v['source_hashes']={p:h for p,h in v['source_hashes'].items() if p.startswith('src/')}
templates=[j for j in json.loads((s/'walk609.json').read_text())['jobs'] if j['name'].startswith('quality599-') and '-augnative-' in j['name']]
templates.append(next(j for j in json.loads((s/'walk609.json').read_text())['jobs'] if j['name']=='profile514-Gods-augnative'))
assert len(templates)==14
jobs=[];pairs={}
for rep in range(4):
 for ci,t in enumerate(templates):
  case=t['name'].replace('quality599-','').replace('-augnative','')+'_r'+str(rep)
  for arm in (['off','on'] if (rep+ci)%2==0 else ['on','off']):
   j=json.loads(json.dumps(t));j['name']=arm+'__'+case;j['flags']['MTG_AUGMENT_NO_PLAN_PRICE']=True;j['flags']['MTG_AUGMENT_LAZY_CAND_RESET']=arm=='on';jobs.append(j)
   pairs[j['name']]=('lazy644-' if arm=='on' else '')+'no-plan638-'+t['name']
manifest=s/'cpu647.json';assert not manifest.exists();manifest.write_text(json.dumps(dict(same_seed_inflight=0,jobs=jobs),indent=2)+'\n')
binary=Path(v['binary']);assert hashlib.sha256(binary.read_bytes()).hexdigest()==v['binary_sha256']
for p,h in v['source_hashes'].items():assert hashlib.sha256((root/p).read_bytes()).hexdigest()==h,p
meta=dict(status='RUNNING',started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),binary=str(binary),binary_sha256=v['binary_sha256'],source_hashes=v['source_hashes'],compiler='Same Release binary, quick selected development screen; no PGO/all-deck CPU claim',workers=len(os.sched_getaffinity(0)),rss_cap_gb=28,jobs=len(jobs),games=len(jobs),scope='Lazy-reset OFF/ON with price fixedON on13known targets plus Gods hot control, four copies/arm, balanced order and same_seed_inflight0',co_runner='EDF565 two small slots, no second big job')
def save():(s/'cpu647-meta.json').write_text(json.dumps(meta,indent=2)+'\n')
save();env=dict(os.environ,MTG_RSS_CAP_GB='28',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1',MTG_FD_ORACLE='1',MTG_PGO='0')
for k in ['MTG_AUGMENT_LAZY_CAND_RESET','MTG_AUGMENT_NO_PLAN_PRICE','MTG_AUGMENT_NONBINDING_BOUND','MTG_AUGMENT_WALK_CHECK','MTG_RESOURCE_BOARD_CHECK','MTG_P16_TRACE','MTG_P17_LEDGER','MTG_TRACE']:env.pop(k,None)
try:
 with (s/'cpu647.out').open('w') as out,(s/'cpu647.err').open('w') as err:
  r=subprocess.run(['flock','/workspaces/MagicDeckTester/build/.heavy.lock',str(binary),'--batch',str(manifest),'--threads',str(meta['workers']),'--game-log-dir',str(s/'cpu647-wins')],stdout=out,stderr=err,env=env)
 meta['engine_own_exit']=r.returncode;save();assert r.returncode==0,r.returncode
 rx=re.compile(r'(?m)^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)')
 def rows(n):return {m[1]:(int(m[2]),m[3],m[4],int(m[6])) for m in rx.finditer((s/(n+'.out')).read_text())}
 old=rows('lazy644');now=rows('cpu647');assert len(now)==112
 meta['replay_changes']=[dict(job=n,prior=p) for n,p in pairs.items() if now[n]!=old[p]]
 for n,p in pairs.items():
  for ext in ['wins','units']:assert (s/'cpu647-wins'/(n+'.'+ext)).read_bytes()==(s/'lazy644-wins'/(p+'.'+ext)).read_bytes(),(n,ext)
 assert not meta['replay_changes']
 for label in ['all',*['case'+str(i) for i in range(14)]]:
  js=jobs if label=='all' else [j for j in jobs if j['name'].split('__',1)[1].rsplit('_r',1)[0]==templates[int(label[4:])]['name'].replace('quality599-','').replace('-augnative','')]
  p=s/('cpu647-'+label+'.json');p.write_text(json.dumps(dict(same_seed_inflight=0,jobs=js),indent=2)+'\n')
  with (s/('cpu647-'+label+'-wall.txt')).open('w') as out:subprocess.run(['python3','scripts/ab_wall.py',str(p),str(s/'cpu647.out'),'--base','off','--arms','on'],stdout=out,check=True)
 for p,h in meta['source_hashes'].items():assert hashlib.sha256((root/p).read_bytes()).hexdigest()==h,p
 meta.update(status='COMPLETE',completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat());save();print('cpu647 complete112 games, all exact644; balanced selected reports written',flush=True)
except BaseException as e:
 meta.update(status='FAILED',error=repr(e));save();raise
