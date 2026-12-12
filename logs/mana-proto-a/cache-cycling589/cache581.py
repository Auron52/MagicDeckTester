from pathlib import Path
import concurrent.futures,hashlib,json,os,re,shutil,subprocess
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');s8=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');os.chdir(root)
meta=dict(status='RUNNING',workers=2,base_commit=subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip(),cache_fix_files={str(f):hashlib.sha256((root/f).read_bytes()).hexdigest() for f in [Path('src/ai/manasolve/ResourceSolver.cpp'),Path('test/unit/test_manasolve_resource.cpp')]})
for name,target in [('mtg','mtg-i81-fuelcache'),('mtg-test','mtg-test-i81-fuelcache')]:
 dst=s8/target;assert not dst.exists();shutil.copy2(root/'build/Release'/name,dst);meta[target+'_sha256']=hashlib.sha256(dst.read_bytes()).hexdigest()
(s8/'cache581.patch').write_bytes(subprocess.check_output(['git','diff','--','src','test/unit/test_manasolve_resource.cpp','test/unit/test_fluctuator_order.cpp']))
def save(): (s8/'cache581.json').write_text(json.dumps(meta,indent=2)+'\n')
save()
def run(label,args,stats=True):
 env=dict(os.environ,MTG_RESOURCE_BOARD_CHECK='1')
 env.pop('MTG_FLUCT_HOLLOW_FIRST',None)
 for k in ['MTG_FD_ORACLE','MTG_MANA_SOLVER_PLAY_STATS','MTG_DUMP_UNITS']:
  if stats:env[k]='1'
  else:env.pop(k,None)
 with (s8/(label+'.out')).open('w') as out,(s8/(label+'.err')).open('w') as err:r=subprocess.run([str(x) for x in args],stdout=out,stderr=err,env=env)
 diagnostics=(s8/(label+'.err')).read_text();meta[label]={'exit':r.returncode,'board_mismatches':diagnostics.count('BOARD-CHECK MISMATCH'),'enabler_mismatches':diagnostics.count('ENABLER-CHECK MISMATCH'),'fd_divergences':diagnostics.count('[fd-diverge]')}
 assert r.returncode==0,(label,r.returncode)
 assert meta[label]['board_mismatches']==0 and meta[label]['enabler_mismatches']==0,label
 print(label+' OWNexit0',flush=True)
with concurrent.futures.ThreadPoolExecutor(max_workers=2) as ex:
 fs=[ex.submit(run,'full581',[s8/'mtg-test-i81-fuelcache'],False),ex.submit(run,'board581',[s8/'mtg-i81-fuelcache','--batch',s8/'board576.json','--threads','1','--game-log-dir',s8/'board581-wins'])]
 for f in fs:f.result()
save()
run('control581',[s8/'mtg-i81-fuelcache','--batch',s8/'rad546-new.json','--threads','2','--game-log-dir',s8/'control581-wins']);save()
rx=re.compile(r'(?m)^(.+): played=(\d+) avg=([\d.]+) digest=(\w+) ms=\d+ units=(\d+) cpu=(\d+)')
def rows(path):return {m[1]:m.groups()[1:5] for m in rx.finditer(path.read_text())}
a=rows(s8/'rad546-new.out');b=rows(s8/'control581.out');assert len(b)==68 and sum(int(r[0]) for r in b.values())==188
jobs=json.loads((s8/'rad546-new.json').read_text())['jobs']
meta['changed_summaries']=[dict(job=n,old=a[n],new=b[n]) for n in a if a[n]!=b[n]]
changes=[]
for j in jobs:
 n=j['name'];old=(s8/'rad546-new-wins'/(n+'.wins')).read_text();new=(s8/'control581-wins'/(n+'.wins')).read_text()
 if old!=new:changes.append(dict(job=n,old=old,new=new))
 if not j.get('flags',{}).get('MTG_MANA_SOLVER_AUGMENT',False):
  assert a[n]==b[n],n
  for suffix in ['wins','units']:assert (s8/'rad546-new-wins'/(n+'.'+suffix)).read_bytes()==(s8/'control581-wins'/(n+'.'+suffix)).read_bytes(),n
meta['changed_outcome_files']=changes
for path,expected in meta['cache_fix_files'].items():assert hashlib.sha256((root/path).read_bytes()).hexdigest()==expected,path
meta.update(status='COMPLETE',all_original_arm_outcomes_work_exact=True,jobs=68,games=188)
save();print(json.dumps(meta,indent=2),flush=True)
