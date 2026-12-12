from pathlib import Path
import datetime, hashlib, itertools, json, os, subprocess
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');os.chdir(root)
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');outdir=s/'whole651';outdir.mkdir()
pgo=json.loads((s/'pgo648-meta.json').read_text());gate=json.loads((s/'parity649-meta.json').read_text())
assert pgo['status']==gate['status']=='COMPLETE' and gate['engine_own_exit']==0
assert not any(gate[k] for k in ['summary_changes','combined_changes','file_changes','stats_changes','combined_stats_changes','board_mismatches','enabler_mismatches'])
binary=Path(pgo['binary']);assert hashlib.sha256(binary.read_bytes()).hexdigest()==pgo['binary_sha256']
historical=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inplay/whole553-refresh69-i79')
prior=json.loads((historical/'manifest.run.json').read_text())['jobs'];byname={j['name']:j for j in prior}
labels=[j['name'][:-4] for j in prior if j['name'].endswith('-off')];assert len(labels)==69
groups=[]
def group(label,cohort,seed,life,heads,hold=False,reused=False):
 suffix='hold' if hold and reused else ''
 old=json.loads(json.dumps(byname[label+'-off'+suffix]));trial=json.loads(json.dumps(byname[label+'-augnative'+suffix]))
 if hold:
  flag={'AccomplishedAlchemist':'MTG_AA_HOLD_EARLY_LIFE','EldraziDisplacerFlicker':'MTG_EDF_HOLD_EARLY_UNTAPPERS'}[label]
  old['flags'][flag]=trial['flags'][flag]=True
 trial['flags'].update(MTG_AUGMENT_NONBINDING_BOUND=True,MTG_AUGMENT_NO_PLAN_PRICE=True,MTG_AUGMENT_LAZY_CAND_RESET=True)
 arms={'old':old,'trial':trial}
 if label=='Fluctuator':
  trial['flags']['MTG_FLUCT_HOLLOW_FIRST']=True
  extra=json.loads(json.dumps(old));extra['flags']['MTG_FLUCT_HOLLOW_FIRST']=True;arms['old_hollow']=extra
 name=label+'_'+cohort
 groups.append(dict(name=name,deck=label,cohort=cohort,seed=seed,life=life,heads=heads,hold=hold,reused=reused,reference_old_job=old['name'] if reused else None,reference_A_job=byname[label+'-augnative'+suffix]['name'] if reused else None,arms=arms))
for label in labels:group(label,'reused_standard',1060000,20,1,reused=True)
for label in ['AccomplishedAlchemist','EldraziDisplacerFlicker']:group(label,'reused_hold_standard',1060000,20,1,hold=True,reused=True)
fresh=['AccomplishedAlchemist','EldraziDisplacerFlicker','Gods','JumboCactuar','LandfallElementals','MazesEnd','UnpredictableCyclone','Fluctuator']
for label in fresh:
 for fmt,life,heads in [('standard',20,1),('2hg',30,2)]:group(label,'fresh_'+fmt,1199000,life,heads,hold=label in ['AccomplishedAlchemist','EldraziDisplacerFlicker'])
jobs=[];chunks={}
for gi,g in enumerate(groups):
 orders=list(itertools.permutations(g['arms']))
 for chunk in range(100):
  key=g['name']+'_c'+str(chunk);chunks[key]=[]
  for arm in orders[(chunk+gi)%len(orders)]:
   j=json.loads(json.dumps(g['arms'][arm]));j.update(name=arm+'__'+key,games=10,seed=g['seed']+10*chunk,game_index=g['seed']+10*chunk,starting_life=g['life'],opponent_heads=g['heads'],max_turns=8,same_seed_inflight=0)
   jobs.append(j);chunks[key].append(j['name'])
assert len(groups)==87 and len(jobs)==17700 and sum(j['games'] for j in jobs)==177000
manifest=outdir/'manifest.json';manifest.write_text(json.dumps(dict(same_seed_inflight=0,jobs=jobs),indent=2)+'\n')
inputs=[root/'src/cards/data/cards.json',root/'src/ai/data/heuristic_defaults.env']
for p in {j['deck'] for j in jobs}:inputs.extend(f for f in (root/p).parent.iterdir() if f.is_file())
nproc=len(os.sched_getaffinity(0));assert nproc==int(subprocess.check_output(['nproc'],text=True))
workers=min(nproc,16)
meta=dict(status='RUNNING',started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),driver_pid=os.getpid(),binary=str(binary),binary_sha256=pgo['binary_sha256'],source_commit=pgo['source_commit'],source_tree=pgo['source_tree'],nproc=nproc,workers=workers,rss_cap_gb=28,worker_exception='Use observed safe16 for this long full69 class: whole553 and two-deck614 actually hit RSS guard137 with32workers;16 completed. No live run is restarted or slowed.',jobs=len(jobs),games=177000,groups=groups,chunk_arms=chunks,inputs={str(f.relative_to(root)):hashlib.sha256(f.read_bytes()).hexdigest() for f in inputs},historical_reference=str(historical),scope='Reused1000 standard across69decks +AA/EDF hold controls, fresh1000 standard/real2HG across8affected families. Original versus A with bound/price/lazy ON; funded Hollow-first ON for Fluctuator only, with separate original-Hollow control. All are one pooled experiment; defaults/GT/ledger unchanged.',co_runner='EDF565 actuald8/b0 two small slots; further small-lane probes may use the other two and must be logged.',adoption=False)
def save():
 p=outdir/'meta.tmp';p.write_text(json.dumps(meta,indent=2)+'\n');p.replace(outdir/'meta.json')
save();env=dict(os.environ,MTG_RSS_CAP_GB='28',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1',MTG_FD_ORACLE='1')
for k in ['MTG_MANA_SOLVER_PLAY','MTG_MANA_SOLVER_AUGMENT','MTG_MANA_PLAN_CERT','MTG_MANA_IDEAL_ORDER','MTG_MANA_NATIVE_TAIL','MTG_FLUCT_HOLLOW_FIRST','MTG_AA_HOLD_EARLY_LIFE','MTG_EDF_HOLD_EARLY_UNTAPPERS','MTG_AUGMENT_LAZY_CAND_RESET','MTG_AUGMENT_NO_PLAN_PRICE','MTG_AUGMENT_NONBINDING_BOUND','MTG_AUGMENT_WALK_CHECK','MTG_RESOURCE_BOARD_CHECK','MTG_P16_TRACE','MTG_P17_LEDGER','MTG_P17_ISOLATE','MTG_P16_ORACLE','MTG_TRACE','MTG_PGO']:env.pop(k,None)
try:
 with (outdir/'batch.out').open('w') as out,(outdir/'batch.err').open('w') as err:
  process=subprocess.Popen(['flock','-F','/workspaces/MagicDeckTester/build/.heavy.lock',str(binary),'--batch',str(manifest),'--threads',str(workers),'--game-log-dir',str(outdir/'wins')],stdout=out,stderr=err,env=env)
  meta['engine_pid']=process.pid;save();rc=process.wait()
 meta['engine_own_exit']=rc;save();assert rc==0,rc
 meta.update(status='ENGINE_COMPLETE',completed_engine_utc=datetime.datetime.now(datetime.timezone.utc).isoformat());save()
 for f,h in meta['inputs'].items():assert hashlib.sha256((root/f).read_bytes()).hexdigest()==h,f
 print('whole651 engine own0; full analysis remains owed',flush=True)
except BaseException as e:
 meta.update(status='FAILED',error=repr(e));save();raise
