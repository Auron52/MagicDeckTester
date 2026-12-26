import datetime,fcntl,hashlib,json,os,resource,subprocess,sys,time
from pathlib import Path
primary=Path('/workspaces/MagicDeckTester');out=Path(__file__).resolve().parent;root=out/'small-hand-fixture-tree'
inputs=json.loads((out/'a162-pgo.pre-training-inputs.json').read_text())
def git(*a):return subprocess.check_output(['git','-C',str(root),*a],text=True).strip()
def fresh():
 assert git('rev-parse','HEAD:src')==inputs['source_tree']
 assert git('rev-parse','HEAD:test')==inputs['test_tree']
 assert not git('status','--porcelain','--untracked-files=no')
 for rel,sha in inputs['pins'].items():assert hashlib.sha256((root/rel).read_bytes()).hexdigest()==sha,rel
fresh()
assert not (out/'a162-pgo.pid').exists(),'Do not duplicate'
(out/'a162-pgo.pid').write_text(str(os.getpid())+'\n')
workers=int(subprocess.check_output(['nproc'],text=True).strip())
def ticks(pid):
 r={}
 if not Path(f'/proc/{pid}/task').exists():return r
 for task in Path(f'/proc/{pid}/task').iterdir():
  try:
   s=task.joinpath('stat').read_text().rsplit(')',1)[1].split();r[task.name]=int(s[11])+int(s[12])
  except FileNotFoundError:pass
 return r
lock=(primary/'build/cantrips-next-big.lock').open('a');fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
start={p:ticks(p) for p in [42337,174275]};epoch=time.time();time.sleep(5);elapsed=time.time()-epoch;hz=os.sysconf('SC_CLK_TCK');rows={}
for pid,s in start.items():
 e=ticks(pid);d={k:v-s.get(k,v) for k,v in e.items()};rows[str(pid)]={'cpu_cores':sum(d.values())/hz/elapsed,'cpu_consuming_threads':sum(v/hz/elapsed>.5 for v in d.values()),'live_threads':len(e)}
mem={k:int(v.split()[0]) for k,v in (s.split(':',1) for s in Path('/proc/meminfo').read_text().splitlines())};avail=mem['MemAvailable']/1024**2
approval={'approved_by':'Codex /root','observed_epoch':time.time(),'sample_seconds':elapsed,'affinity_workers':workers,'available_gib':avail,'existing_processes':rows,'compile_jobs':1,'reason':'Existing old5bc PGO and no-trade are measured sparse CPU tails; next candidate compiles serially to bound overlap with old PGO phase3. No timing comparison. Old PRIVATE/source and PRIMARY remain unchanged. New owner holds next-big.lock; prior PGO retains tail-next-big.lock.'}
assert sum(x['cpu_consuming_threads'] for x in rows.values())<=workers//2
assert avail>=12
(out/'a162-pgo.tail-overlap-approval.json').write_text(json.dumps(approval,indent=2)+'\n')
fresh()
decks=['decks/Hinata','decks/Jumbo Cactuar','decks/Selesnya Lifegain','decks/Eldrazi Displacer Flicker','decks/Accomplished Alchemist','decks/Elves','decks/Wellwisher Elves','decks/Green Stompy','decks/Cantrips']
env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_'))}
env.update(MTG_BUILD_JOBS='1',PGO_COMPILE_JOBS='1',PGO_THREADS=str(workers),MTG_RSS_CAP_GB='6',MTG_CANTRIPS_BUCKETS='1',MTG_CANTRIPS_CANTRIP_PRUNE='1',MTG_CANTRIPS_SCRY_PRUNE='1',MTG_CANTRIPS_REORDER_PRUNE='1',MTG_HEURISTIC_DEFAULTS_FILE=str(root/'src/ai/data/heuristic_defaults.env'))
plan={'started_utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'source_tree':inputs['source_tree'],'test_tree':inputs['test_tree'],'root':str(root),'argv':['./build.sh','pgo',*decks],'workers':workers,'compile_jobs':1,'pinned_env':{k:v for k,v in env.items() if k.startswith(('MTG_','PGO_'))},'root_approved_tail_overlap':approval,'input_pins_sha256':hashlib.sha256((out/'a162-pgo.pre-training-inputs.json').read_bytes()).hexdigest(),'preview_sha256':hashlib.sha256((out/'a162-pgo.training-preview.json').read_bytes()).hexdigest(),'scope':'Official unchanged nine-deck named recipe48each432games. Compiler training, not quality/adoption. Source/test/build/deckinputs frozen through complete build. Sparseclone normal mtg/analyze use freshly built fullcore; extra EXCLUDE component targets not used.'}
(out/'a162-pgo.STARTED.json').write_text(json.dumps(plan,indent=2)+'\n');print(json.dumps(plan),flush=True)
resource.setrlimit(resource.RLIMIT_STACK,(65536*1024,resource.getrlimit(resource.RLIMIT_STACK)[1]))
r=subprocess.run(plan['argv'],cwd=root,env=env);(out/'a162-pgo.rc').write_text(str(r.returncode)+'\n')
if r.returncode==0:
 fresh();assert (root/'build/PGO/SRC_TREE').read_text().strip()==inputs['source_tree']
 assert json.loads((root/'build/pgo-work/train.manifest.json').read_text())==json.loads((out/'a162-pgo.training-preview.json').read_text())
 pins={rel:hashlib.sha256((root/rel).read_bytes()).hexdigest() for rel in ['build/PGO/mtg','build/PGO/mtg-analyze','build/PGO/SRC_TREE','build/PGO/TRAINED_ON','build/pgo-work/TRAIN_SRC_TREE','build/pgo-work/TRAIN_ARGS','build/pgo-work/train.log','build/pgo-work/train.err','build/pgo-work/train.manifest.json']}
 (out/'a162-pgo.qualified.json').write_text(json.dumps({'status':'PGO_BUILD_COMPLETE_NOT_POLICY_ADOPTED','source_tree':inputs['source_tree'],'test_tree':inputs['test_tree'],'pins':pins,'normal_rc':0},indent=2)+'\n')
sys.exit(r.returncode)
