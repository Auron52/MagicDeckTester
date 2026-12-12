from pathlib import Path
import datetime, hashlib, json, os, re, shutil, subprocess
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');os.chdir(root)
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');pgo=json.loads((s/'pgo648-meta.json').read_text());assert pgo['status']=='COMPLETE'
binary=Path(pgo['binary']);assert hashlib.sha256(binary.read_bytes()).hexdigest()==pgo['binary_sha256']
base=json.loads((s/'lazy644.json').read_text())['jobs'];jobs=[];combined={}
for j in base:
 jobs.append(j)
 if j.get('flags',{}).get('MTG_MANA_SOLVER_AUGMENT',False):
  n=json.loads(json.dumps(j));n['name']='bound649-'+j['name'];n['flags']['MTG_AUGMENT_NONBINDING_BOUND']=True;jobs.append(n);combined[n['name']]=j['name']
manifest=s/'parity649.json';assert not manifest.exists();manifest.write_text(json.dumps(dict(same_seed_inflight=0,jobs=jobs),indent=2)+'\n')
meta=dict(status='RUNNING',source_commit=pgo['source_commit'],source_tree=pgo['source_tree'],binary=str(binary),binary_sha256=pgo['binary_sha256'],workers=len(os.sched_getaffinity(0)),rss_cap_gb=28,jobs=len(jobs),games=sum(j['games'] for j in jobs),started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),scope='All1556Release644 games replayed in PGO plus1168boundON A copies, testing all three flags together. Exact outcomes/work/finalFP/price counters required. No CPU comparison across binaries/batches.')
def save():(s/'parity649-meta.json').write_text(json.dumps(meta,indent=2)+'\n')
save();env=dict(os.environ,MTG_RSS_CAP_GB='28',MTG_RESOURCE_BOARD_CHECK='1',MTG_FD_ORACLE='1',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1')
for k in ['MTG_AUGMENT_LAZY_CAND_RESET','MTG_AUGMENT_NO_PLAN_PRICE','MTG_AUGMENT_NONBINDING_BOUND','MTG_AUGMENT_WALK_CHECK','MTG_P16_TRACE','MTG_P17_LEDGER','MTG_P17_ISOLATE','MTG_TRACE']:env.pop(k,None)
try:
 with (s/'parity649.out').open('w') as out,(s/'parity649.err').open('w') as err:
  r=subprocess.run(['flock','/workspaces/MagicDeckTester/build/.heavy.lock',str(binary),'--batch',str(manifest),'--threads',str(meta['workers']),'--game-log-dir',str(s/'parity649-wins')],stdout=out,stderr=err,env=env)
 meta['engine_own_exit']=r.returncode;save();assert r.returncode==0,r.returncode
 rx=re.compile(r'(?m)^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)')
 def rows(n):return {m[1]:(int(m[2]),m[3],m[4],int(m[6])) for m in rx.finditer((s/(n+'.out')).read_text())}
 old=rows('lazy644');now=rows('parity649');assert set(now)=={j['name'] for j in jobs} and set(old)=={j['name'] for j in base}
 meta['summary_changes']=[dict(job=n,old=v,new=now[n]) for n,v in old.items() if v!=now[n]];meta['file_changes']=[]
 meta['combined_changes']=[dict(on=n,off=p,old=now[p],new=now[n]) for n,p in combined.items() if now[n]!=now[p]]
 for j in base:
  for ext in ['wins','units']:
   n=j['name']+'.'+ext
   if (s/'lazy644-wins'/n).read_bytes()!=(s/'parity649-wins'/n).read_bytes():meta['file_changes'].append(n)
 for n,p in combined.items():
  for ext in ['wins','units']:
   if (s/'parity649-wins'/(n+'.'+ext)).read_bytes()!=(s/'parity649-wins'/(p+'.'+ext)).read_bytes():meta['file_changes'].append(n+'.'+ext)
 def stats(n):
  result={}
  for line in (s/(n+'.err')).read_text().splitlines():
   if line.startswith('[mana-play] '):
    f=dict(re.findall(r'(\w+)=(\S+)',line));result[(f['job'],int(f['ggi']))]=f
  return result
 a=stats('lazy644');b=stats('parity649');assert set(a)<=set(b) and len(b)==meta['games']
 def observable(f):return (f['wt'],f['fp'],f.get('walk_price','0/0/0'))
 for j in jobs:
  if j.get('flags',{}).get('MTG_MANA_SOLVER_AUGMENT',False) or j.get('flags',{}).get('MTG_MANA_SOLVER_PLAY',False):
   for gi in range(j['game_index'],j['game_index']+j['games']):assert 'walk_price' in b[(j['name'],gi)]
 meta['stats_changes']=[dict(job=n,gi=gi) for (n,gi),f in a.items() if observable(f)!=observable(b[(n,gi)])]
 meta['combined_stats_changes']=[dict(job=n,gi=gi) for (n,gi),f in b.items() if n in combined and observable(f)!=observable(b[(combined[n],gi)])]
 raw=(s/'parity649.err').read_text();meta['board_mismatches']=raw.count('BOARD-CHECK MISMATCH');meta['enabler_mismatches']=raw.count('ENABLER-CHECK MISMATCH')
 meta['fd_observations']=[dict(re.findall(r'(\w+)=(\S+)',line)) for line in raw.splitlines() if '[fd-diverge]' in line]
 save();assert not any(meta[k] for k in ['summary_changes','combined_changes','file_changes','stats_changes','combined_stats_changes','board_mismatches','enabler_mismatches'])
 assert subprocess.check_output(['git','rev-parse','HEAD:src'],text=True).strip()==pgo['source_tree']
 assert not subprocess.check_output(['git','status','--porcelain','--','src'],text=True).strip()
 meta.update(status='COMPLETE',completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat());save();print('parity649 own0 all1556exact Release/PGO plus1168combinedboundON exact',flush=True)
except BaseException as e:
 meta.update(status='FAILED',error=repr(e));save();raise
