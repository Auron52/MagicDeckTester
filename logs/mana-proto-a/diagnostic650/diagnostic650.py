from pathlib import Path
import datetime, hashlib, json, os, re, subprocess
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');os.chdir(root)
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
templates=json.loads((s/'walk609.json').read_text())['jobs'];jobs=[];controls={}
def make(label,seed,variant,hold=False,isolate=False,fmt='standard'):
 arm='off' if variant=='old' else 'augnative'
 t=next(j for j in templates if j['name'].startswith('quality599-'+label+'-'+arm+'-'))
 j=json.loads(json.dumps(t));j.update(seed=seed,game_index=seed,starting_life=30 if fmt=='2hg' else 20,opponent_heads=2 if fmt=='2hg' else 1)
 j['name']=f'diag650-{label}-{seed}-{fmt}-{variant}-h{int(hold)}-i{int(isolate)}'
 if variant in ['A_trial','A_full_trial']:
  j['flags'].update(MTG_AUGMENT_NONBINDING_BOUND=True,MTG_AUGMENT_NO_PLAN_PRICE=True,MTG_AUGMENT_LAZY_CAND_RESET=True)
 if variant=='A_full_trial':j['flags']['MTG_MANA_NATIVE_TAIL']=False
 j['flags']['MTG_AA_HOLD_EARLY_LIFE']=hold
 if isolate:j['flags']['MTG_P17_ISOLATE']=True
 jobs.append(j);return j
for seed in [1060761,1060958,1060994]:
 for hold in [False,True]:
  for variant in ['old','A_base','A_trial']:
   j=make('AccomplishedAlchemist',seed,variant,hold=hold)
   if not hold:
    prefix='no-plan638-' if variant=='A_trial' else ''
    controls[j['name']]=prefix+f'quality599-AccomplishedAlchemist-{"off" if variant=="old" else "augnative"}-{seed}'
for label,seed in [('Gods',1060172),('UnpredictableCyclone',1060419)]:
 for isolate in [False,True]:
  for variant in ['old','A_base','A_trial','A_full_trial']:
   j=make(label,seed,variant,isolate=isolate)
   if not isolate and variant!='A_full_trial':
    controls[j['name']]=('no-plan638-' if variant=='A_trial' else '')+f'quality599-{label}-{"off" if variant=="old" else "augnative"}-{seed}'
for label,seed in [('Gods',1187815),('UnpredictableCyclone',1187092)]:
 for fmt in ['standard','2hg']:
  for variant in ['old','A_trial','A_full_trial']:make(label,seed,variant,fmt=fmt)
assert len(jobs)==46
manifest=s/'diagnostic650.json';assert not manifest.exists();manifest.write_text(json.dumps(dict(same_seed_inflight=0,jobs=jobs),indent=2)+'\n')
v=json.loads((s/'verify644.json').read_text());binary=Path(v['binary']);assert hashlib.sha256(binary.read_bytes()).hexdigest()==v['binary_sha256']
meta=dict(status='RUNNING',started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),binary=str(binary),binary_sha256=v['binary_sha256'],source_commit='98179ab7a',games=len(jobs),workers=2,small_lane_slots=2,rss_cap_gb=8,scope='Existing policy/cache flags only: three remaining AA losses x hold0/1 x old/base/trial; two known forecast losses x fourpolicies x isolate0/1; two full-tail adverse seeds x twoformats x threepolicies. Normal settings, no CPU comparison beside PGO build.',controls=controls)
def save():(s/'diagnostic650-meta.json').write_text(json.dumps(meta,indent=2)+'\n')
save();env=dict(os.environ,MTG_P16_TRACE='1',MTG_P17_LEDGER='1',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1',MTG_FD_ORACLE='1')
for k in ['MTG_AUGMENT_LAZY_CAND_RESET','MTG_AUGMENT_NO_PLAN_PRICE','MTG_AUGMENT_NONBINDING_BOUND','MTG_AUGMENT_WALK_CHECK','MTG_RESOURCE_BOARD_CHECK','MTG_P17_ISOLATE','MTG_P16_ORACLE','MTG_TRACE']:env.pop(k,None)
try:
 with (s/'diagnostic650.out').open('w') as out,(s/'diagnostic650.err').open('w') as err:
  r=subprocess.run(['bash','scripts/box_lane.sh','--slots','2','--cap-gb','4','--',str(binary),'--batch',str(manifest),'--threads','2','--game-log-dir',str(s/'diagnostic650-wins'),'--game-trace-dir',str(s/'diagnostic650-traces')],stdout=out,stderr=err,env=env)
 meta['engine_own_exit']=r.returncode;save();assert r.returncode==0,r.returncode
 rx=re.compile(r'(?m)^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)')
 def rows(n):return {m[1]:(int(m[2]),m[3],m[4],int(m[6])) for m in rx.finditer((s/(n+'.out')).read_text())}
 prior=rows('price638');now=rows('diagnostic650');assert len(now)==46
 meta['control_changes']=[dict(job=n,prior=p,old=prior[p],new=now[n]) for n,p in controls.items() if now[n]!=prior[p]]
 meta['control_file_changes']=[]
 for n,p in controls.items():
  for ext in ['wins','units']:
   if (s/'diagnostic650-wins'/(n+'.'+ext)).read_bytes()!=(s/'price638-wins'/(p+'.'+ext)).read_bytes():meta['control_file_changes'].append((n,ext))
 raw=(s/'diagnostic650.err').read_text();meta['fd_observations']=[dict(re.findall(r'(\w+)=(\S+)',line)) for line in raw.splitlines() if '[fd-diverge]' in line]
 meta['results']={}
 for j in jobs:
  n=j['name'];w=(s/'diagnostic650-wins'/(n+'.wins')).read_text().split();u=(s/'diagnostic650-wins'/(n+'.units')).read_text().split()
  meta['results'][n]=dict(wt=int(w[1]),digest=w[2],units=int(u[1]))
 meta.update(status='COMPLETE',completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat());save();print('diagnostic650 complete46; inspect all results/controls/ledger before attribution',flush=True)
except BaseException as e:
 meta.update(status='FAILED',error=repr(e));save();raise
