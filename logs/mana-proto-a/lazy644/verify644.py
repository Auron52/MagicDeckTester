from pathlib import Path
import datetime, hashlib, json, os, re, shutil, subprocess
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');os.chdir(root)
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
prior=json.loads((s/'price638.json').read_text())['jobs'];jobs=[];pairs={}
for j in prior:
 jobs.append(j)
 if j.get('flags',{}).get('MTG_MANA_SOLVER_AUGMENT',False):
  n=json.loads(json.dumps(j));n['name']='lazy644-'+j['name'];n['flags']['MTG_AUGMENT_LAZY_CAND_RESET']=True;jobs.append(n);pairs[n['name']]=j['name']
manifest=s/'lazy644.json';assert not manifest.exists();manifest.write_text(json.dumps(dict(same_seed_inflight=0,jobs=jobs),indent=2)+'\n')
binary=s/'mtg-i90-lazy-candidate';assert not binary.exists();shutil.copy2(root/'build/Release/mtg',binary)
files=['src/ai/manasolve/ResourceSolver.cpp','src/ai/HeuristicArm.h','test/unit/test_manasolve_resource.cpp']
meta=dict(status='RUNNING',base_commit=subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip(),source_hashes={p:hashlib.sha256((root/p).read_bytes()).hexdigest() for p in files},binary=str(binary),binary_sha256=hashlib.sha256(binary.read_bytes()).hexdigest(),compiler='Release development equivalence, no CPU claim',workers=len(os.sched_getaffinity(0)),rss_cap_gb=28,jobs=len(jobs),games=sum(j['games'] for j in jobs),default='OFF',started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),purpose='All priceOFF/ON baseline outcomes/work exact638 and both lazy-reset modes exact, including useful actuald8/b0 witnesses. Only preparation per model build changes; physical rebuild counters need not fall.')
(s/'verify644.patch').write_bytes(subprocess.check_output(['git','diff','--',*files]))
def save():(s/'verify644.json').write_text(json.dumps(meta,indent=2)+'\n')
save();env=dict(os.environ,MTG_RSS_CAP_GB='28',MTG_RESOURCE_BOARD_CHECK='1',MTG_FD_ORACLE='1',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1',MTG_PGO='0')
for k in ['MTG_AUGMENT_LAZY_CAND_RESET','MTG_AUGMENT_NO_PLAN_PRICE','MTG_AUGMENT_NONBINDING_BOUND','MTG_AUGMENT_WALK_CHECK','MTG_P16_TRACE','MTG_P17_LEDGER','MTG_TRACE']:env.pop(k,None)
try:
 with (s/'lazy644.out').open('w') as out,(s/'lazy644.err').open('w') as err:
  r=subprocess.run(['flock','/workspaces/MagicDeckTester/build/.heavy.lock',str(binary),'--batch',str(manifest),'--threads',str(meta['workers']),'--game-log-dir',str(s/'lazy644-wins')],stdout=out,stderr=err,env=env)
 meta['engine_own_exit']=r.returncode;save();assert r.returncode==0,r.returncode
 rx=re.compile(r'(?m)^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)')
 def rows(label):return {m[1]:(int(m[2]),m[3],m[4],int(m[6])) for m in rx.finditer((s/(label+'.out')).read_text())}
 old=rows('price638');now=rows('lazy644');assert len(now)==len(jobs) and sum(v[0] for v in now.values())==meta['games']
 meta['default_control_changes']=[dict(job=n,old=v,new=now[n]) for n,v in old.items() if v!=now[n]]
 meta['on_off_changes']=[dict(on=n,off=p,old=now[p],new=now[n]) for n,p in pairs.items() if now[p]!=now[n]]
 meta['file_changes']=[]
 for suffix in ['wins','units']:
  for n in old:
   if (s/'price638-wins'/(n+'.'+suffix)).read_bytes()!=(s/'lazy644-wins'/(n+'.'+suffix)).read_bytes():meta['file_changes'].append(dict(kind='default',job=n,suffix=suffix))
  for n,p in pairs.items():
   if (s/'lazy644-wins'/(n+'.'+suffix)).read_bytes()!=(s/'lazy644-wins'/(p+'.'+suffix)).read_bytes():meta['file_changes'].append(dict(kind='on_off',job=n,suffix=suffix))
 raw=(s/'lazy644.err').read_text();stats={}
 for line in raw.splitlines():
  if line.startswith('[mana-play] '):
   f=dict(re.findall(r'(\w+)=(\S+)',line));stats[(f['job'],int(f['ggi']))]=f
 assert len(stats)==meta['games'];meta['on_off_stats_changes']=[]
 for (n,gi),f in stats.items():
  if n in pairs:
   p=stats[(pairs[n],gi)]
   if any(p[k]!=f[k] for k in ['wt','fp','walk_price']):meta['on_off_stats_changes'].append(dict(on=n,gi=gi,old=p,new=f))
 meta['board_mismatches']=raw.count('BOARD-CHECK MISMATCH');meta['enabler_mismatches']=raw.count('ENABLER-CHECK MISMATCH')
 meta['fd_observations']=[dict(re.findall(r'(\w+)=(\S+)',line)) for line in raw.splitlines() if '[fd-diverge]' in line]
 save();assert not any(meta[k] for k in ['default_control_changes','on_off_changes','file_changes','on_off_stats_changes','board_mismatches','enabler_mismatches'])
 for p,h in meta['source_hashes'].items():assert hashlib.sha256((root/p).read_bytes()).hexdigest()==h,p
 meta.update(status='COMPLETE',completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat());save();print('lazy644 complete1556 games, all exact default and priceOFF/ON x lazyOFF/ON',flush=True)
except BaseException as e:
 meta.update(status='FAILED',error=repr(e));save();raise
