from pathlib import Path
import concurrent.futures,hashlib,json,os,re,shutil,subprocess
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');os.chdir(root)
meta=dict(status='RUNNING',workers=2,base_commit=subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip(),default='OFF',adoption=False)
meta['source_hashes']={str(f):hashlib.sha256((root/f).read_bytes()).hexdigest() for f in [Path('src/ai/DecisionProviders.cpp'),Path('src/ai/HeuristicArm.h'),Path('src/ai/manasolve/ResourceSolver.cpp'),Path('test/unit/test_fluctuator_order.cpp'),Path('test/unit/test_manasolve_resource.cpp')]}
for name,target in [('mtg','mtg-i83-charge-and-funded'),('mtg-test','mtg-test-i83-charge-and-funded')]:
 dst=s/target;assert not dst.exists();shutil.copy2(root/'build/Release'/name,dst);meta[target+'_sha256']=hashlib.sha256(dst.read_bytes()).hexdigest()
(s/'verify589.patch').write_bytes(subprocess.check_output(['git','diff','--','src','test/unit/test_manasolve_resource.cpp','test/unit/test_fluctuator_order.cpp']))
def save(): (s/'verify589.json').write_text(json.dumps(meta,indent=2)+'\n')
save()
def run(label,args,stats=True):
 env=dict(os.environ,MTG_RESOURCE_BOARD_CHECK='1');env.pop('MTG_FLUCT_HOLLOW_FIRST',None)
 for k in ['MTG_FD_ORACLE','MTG_MANA_SOLVER_PLAY_STATS','MTG_DUMP_UNITS']:
  if stats:env[k]='1'
  else:env.pop(k,None)
 with (s/(label+'.out')).open('w') as out,(s/(label+'.err')).open('w') as err:r=subprocess.run([str(x) for x in args],stdout=out,stderr=err,env=env)
 err=(s/(label+'.err')).read_text();meta[label]=dict(exit=r.returncode,board_mismatches=err.count('BOARD-CHECK MISMATCH'),enabler_mismatches=err.count('ENABLER-CHECK MISMATCH'),fd_divergences=err.count('[fd-diverge]'))
 assert r.returncode==0,(label,r.returncode)
 assert not re.search(r'(BOARD|ENABLER)-CHECK MISMATCH',err),label
 print(label+' OWNexit0',flush=True)
run('focus589',[s/'mtg-test-i83-charge-and-funded','--test-case=resource solver: board cache follows*,Fluct*'],False);save()
run('tendo589',[s/'mtg-i83-charge-and-funded','--batch',s/'tendo587.json','--threads','1','--game-log-dir',s/'tendo589-wins']);save()
with concurrent.futures.ThreadPoolExecutor(max_workers=2) as ex:
 fs=[ex.submit(run,'full589',[s/'mtg-test-i83-charge-and-funded'],False),ex.submit(run,'board589',[s/'mtg-i83-charge-and-funded','--batch',s/'board576.json','--threads','1','--game-log-dir',s/'board589-wins'])]
 for f in fs:f.result()
save()
run('screen589',[s/'mtg-i83-charge-and-funded','--batch',s/'screen586.json','--threads','2','--game-log-dir',s/'screen589-wins','--game-trace-dir',s/'screen589-traces']);save()
rx=re.compile(r'(?m)^(.+): played=(\d+) avg=([\d.]+) digest=(\w+) ms=\d+ units=(\d+) cpu=(\d+)')
def rows(p):return {m[1]:m.groups()[1:5] for m in rx.finditer(p.read_text())}
r=rows(s/'screen589.out');assert len(r)==68 and sum(int(v[0]) for v in r.values())==464
hist=[]
for gi in [3845,4461,7063,7623,4306,5294,7885]:
 for ctx in ['normal','deep']:
  for arm in ['off','A']:
   name=f'fluct572-{gi}-{ctx}-{arm}';old,new=[float(r[name+'-'+str(flag)][1]) for flag in [0,1]]
   hist.append(dict(gi=gi,context=ctx,arm=arm,off=old,on=new));score=lambda w:w if w>0 else 9
   assert score(new)<=score(old),(name,old,new)
meta['historical_pairs']=hist
for ctx in ['normal','deep']:
 for arm in [0,1]:
  for flag in [0,1]:assert float(r[f'fluct569-witness-{ctx}-{arm}-{flag}'][1])==4-flag
fresh=[]
for arm in ['off','A']:
 for flag in [0,1]:
  name=f'fluct569-{arm}-{flag}-fresh';fresh.append(dict(job=name,summary=r[name]))
  if flag==0:
   prior='fluct563-'+arm+'-1060075'
   assert r[name]==rows(s/'fluct563-0.out')[prior]
   for suffix in ['wins','units']:assert (s/'screen589-wins'/(name+'.'+suffix)).read_bytes()==(s/'fluct563-0-wins'/(prior+'.'+suffix)).read_bytes()
meta['fresh_summaries']=fresh;save()
run('control589',[s/'mtg-i83-charge-and-funded','--batch',s/'rad546-new.json','--threads','2','--game-log-dir',s/'control589-wins']);save()
a=rows(s/'rad546-new.out');b=rows(s/'control589.out');assert len(b)==68 and sum(int(r[0]) for r in b.values())==188
meta['changed_control_summaries']=[dict(job=n,old=a[n],new=b[n]) for n in a if a[n]!=b[n]]
changes=[]
for j in json.loads((s/'rad546-new.json').read_text())['jobs']:
 n=j['name'];old=(s/'rad546-new-wins'/(n+'.wins')).read_text();new=(s/'control589-wins'/(n+'.wins')).read_text()
 if old!=new:changes.append(dict(job=n,old=old,new=new))
 if not j.get('flags',{}).get('MTG_MANA_SOLVER_AUGMENT',False):
  assert a[n]==b[n],n
  for suffix in ['wins','units']:assert (s/'rad546-new-wins'/(n+'.'+suffix)).read_bytes()==(s/'control589-wins'/(n+'.'+suffix)).read_bytes(),n
meta['changed_control_outcomes']=changes
for path,expected in meta['source_hashes'].items():assert hashlib.sha256((root/path).read_bytes()).hexdigest()==expected,path
meta.update(status='COMPLETE',control_games=188,screen_games=464,all_original_controls_exact=True)
save();print(json.dumps(meta,indent=2),flush=True)
