from pathlib import Path
import datetime, hashlib, json, os, re, shutil, subprocess

root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');os.chdir(root)
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
base=json.loads((s/'walk609.json').read_text())['jobs'];jobs=[];pairs={}
for j in base:
 jobs.append(j)
 if j.get('flags',{}).get('MTG_MANA_SOLVER_AUGMENT',False):
  n=json.loads(json.dumps(j));n['name']='no-plan638-'+j['name'];n['flags']['MTG_AUGMENT_NO_PLAN_PRICE']=True;jobs.append(n);pairs[n['name']]=j['name']
manifest=s/'price638.json';assert not manifest.exists();manifest.write_text(json.dumps(dict(same_seed_inflight=0,jobs=jobs),indent=2)+'\n')
binary=s/'mtg-i89-no-plan-price';assert not binary.exists();shutil.copy2(root/'build/Release/mtg',binary)
files=['src/ai/TurnSolver.cpp','src/ai/HeuristicArm.h','src/ai/manasolve/Play.h','src/ai/manasolve/Play.cpp']
meta=dict(status='RUNNING',base_commit=subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip(),source_hashes={p:hashlib.sha256((root/p).read_bytes()).hexdigest() for p in files},binary=str(binary),binary_sha256=hashlib.sha256(binary.read_bytes()).hexdigest(),compiler='Release quick development gate; no PGO/all-deck cost claim',workers=len(os.sched_getaffinity(0)),rss_cap_gb=28,jobs=len(jobs),games=sum(j['games'] for j in jobs),default='OFF',started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),purpose='Default equivalence, exact unlimited controls and finite quality attribution for no-plan price credit. Actual callbacks and emission observers run; no legal position is pruned.')
(s/'verify638.patch').write_bytes(subprocess.check_output(['git','diff','--',*files]))
def save():(s/'verify638.json').write_text(json.dumps(meta,indent=2)+'\n')
save()
env=dict(os.environ,MTG_RSS_CAP_GB='28',MTG_RESOURCE_BOARD_CHECK='1',MTG_FD_ORACLE='1',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1',MTG_PGO='0')
for k in ['MTG_AUGMENT_NO_PLAN_PRICE','MTG_AUGMENT_NONBINDING_BOUND','MTG_AUGMENT_WALK_CHECK','MTG_P16_TRACE','MTG_P17_LEDGER','MTG_TRACE']:env.pop(k,None)
try:
 with (s/'price638.out').open('w') as out,(s/'price638.err').open('w') as err:
  r=subprocess.run(['flock','/workspaces/MagicDeckTester/build/.heavy.lock',str(binary),'--batch',str(manifest),'--threads',str(meta['workers']),'--game-log-dir',str(s/'price638-wins')],stdout=out,stderr=err,env=env)
 meta['engine_own_exit']=r.returncode;save();assert r.returncode==0,r.returncode
 rx=re.compile(r'(?m)^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)')
 def rows(n):return {m[1]:(int(m[2]),m[3],m[4],int(m[6])) for m in rx.finditer((s/(n+'.out')).read_text())}
 old=rows('walk609');now=rows('price638');assert len(now)==len(jobs) and sum(v[0] for v in now.values())==meta['games']
 meta['default_control_changes']=[dict(job=n,old=v,new=now[n]) for n,v in old.items() if v!=now[n]]
 meta['default_file_changes']=[]
 for suffix in ['wins','units']:
  for n in old:
   if (s/'walk609-wins'/(n+'.'+suffix)).read_bytes()!=(s/'price638-wins'/(n+'.'+suffix)).read_bytes():meta['default_file_changes'].append((n,suffix))
 raw=(s/'price638.err').read_text();stats={}
 for line in raw.splitlines():
  if line.startswith('[mana-play] '):
   f=dict(re.findall(r'(\w+)=(\S+)',line));stats[(f['job'],int(f['ggi']))]=f
 meta['on_off_comparisons']=[];templates={j['name']:j for j in base}
 def outcomes(n):
  ws={int(a[0]):(int(a[1]),a[2]) for l in (s/'price638-wins'/(n+'.wins')).read_text().splitlines() if len(a:=l.split())==3}
  us={int(a[0]):int(a[1]) for l in (s/'price638-wins'/(n+'.units')).read_text().splitlines() if len(a:=l.split())==2}
  assert set(ws)==set(us)
  return {gi:dict(wt=w,digest=d,units=us[gi],fp=stats[(n,gi)]['fp'],price=[int(x) for x in stats[(n,gi)]['walk_price'].split('/')]) for gi,(w,d) in ws.items()}
 meta['unlimited_jobs']=[];meta['unlimited_changes']=[];meta['finite_changes']=[]
 for n,p in pairs.items():
  a=outcomes(p);b=outcomes(n);assert set(a)==set(b)
  # Unpinned jobs use the normal nonzero shipped/default budget. Every unbounded witness explicitly pins0.
  unlimited=templates[p].get('budget_ms')==0
  if unlimited:meta['unlimited_jobs'].append(p)
  for gi,o in a.items():
   q=b[gi];changed=any(o[k]!=q[k] for k in ['wt','digest','units','fp'])
   rec=dict(off=p,on=n,gi=gi,unlimited=unlimited,old=o,new=q)
   meta['on_off_comparisons'].append(rec)
   if changed:(meta['unlimited_changes'] if unlimited else meta['finite_changes']).append(rec)
   if unlimited:assert q['price']==[0,0,0],rec
 meta['board_mismatches']=raw.count('BOARD-CHECK MISMATCH');meta['enabler_mismatches']=raw.count('ENABLER-CHECK MISMATCH')
 meta['fd_observations']=[dict(re.findall(r'(\w+)=(\S+)',line)) for line in raw.splitlines() if '[fd-diverge]' in line]
 save();assert not meta['default_control_changes'] and not meta['default_file_changes']
 assert not meta['unlimited_changes'] and not meta['board_mismatches'] and not meta['enabler_mismatches']
 for p,h in meta['source_hashes'].items():assert hashlib.sha256((root/p).read_bytes()).hexdigest()==h,p
 meta.update(status='COMPLETE',completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat());save()
 print('price638 complete972 games; default/unlimited exact; finite changes',len(meta['finite_changes']),flush=True)
except BaseException as e:
 meta.update(status='FAILED',error=repr(e));save();raise
