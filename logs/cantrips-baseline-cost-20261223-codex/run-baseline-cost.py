import datetime,fcntl,hashlib,json,os,pathlib,subprocess,time
root=pathlib.Path('/workspaces/MagicDeckTester');out=root/'build/scratch/cantrips-analysis-20261222/convergence-reorder';stage=root/'build/runs/cantrips-baseline-followup-20261222-codex'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def sample():
 result={}
 for p in pathlib.Path('/proc/212787/task').glob('*/stat'):
  try:
   fields=p.read_text().split(') ',1)[1].split();result[p.parent.name]=int(fields[11])+int(fields[12])
  except FileNotFoundError:pass
 return result
before=sample();start=time.monotonic();time.sleep(2);after=sample();interval=time.monotonic()-start;hz=os.sysconf('SC_CLK_TCK');cores=sum(max(0,v-before.get(k,v)) for k,v in after.items())/hz/interval
workers=int(subprocess.check_output(['nproc'],text=True).strip());mem={k:int(v.split()[0])for k,v in (line.split(':',1)for line in pathlib.Path('/proc/meminfo').read_text().splitlines())};avail=mem['MemAvailable']/1024**2
assert cores<=workers/2,(cores,workers)
assert avail>=14,avail
st=json.loads((stage/'STAGED.json').read_text());assert st['immutable_baseline_complete']
for rel,h in st['pins'].items():assert sha(stage/rel)==h,rel
lock=(root/'build/cantrips-tail-next-big.lock').open('a');fcntl.flock(lock,fcntl.LOCK_EX)
# This measured overlap is expressly allowed for a long tail by CLAUDE.md.
plan={'status':'RUNNING','started_utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'pid':os.getpid(),'stage':str(stage),'argv':['bash',str(stage/'run-cost.sh')],'workers':workers,'measured_existing_train_pid':212787,'measured_existing_train_cpu_cores':cores,'measurement_seconds':interval,'available_gib':avail,'rss_cap_gb_each_engine':6,'cost_games_per_arm':200,'cost_total_games':400,'seed':97000001,'source_tree':st['source_tree'],'test_tree':st['test_tree'],'staged_receipt_sha256':sha(stage/'STAGED.json'),'root_approved_tail_overlap':'Existing a1629deckPGO in measuredlongtail <=half affinity; prototypebigbuildcomplete0, privatefullunits1smallslot, freshmemorysafe. Hold tail-next-big lock; existing a162 next-big lock remains. No otherbigwork until this process tails/finishes. Existing games unchanged.','support_script_pins':{str(p.relative_to(root/'.claude/worktrees/cantrips-convergence-20261222-codex')):sha(p)for p in (root/'.claude/worktrees/cantrips-convergence-20261222-codex/scripts').glob('*.py')}}
(out/'baseline-cost.STARTED.json').write_text(json.dumps(plan,indent=2)+'\n');print(json.dumps({k:v for k,v in plan.items()if k!='support_script_pins'}),flush=True)
env={k:v for k,v in os.environ.items()if not k.startswith(('MTG_','DOCTEST_','PGO_'))}
rc=subprocess.run(plan['argv'],cwd=root,env=env).returncode
(out/'baseline-cost.wrapper.rc').write_text(str(rc)+'\n')
for rel,h in st['pins'].items():assert sha(stage/rel)==h,rel
for rel,h in plan['support_script_pins'].items():assert sha(root/'.claude/worktrees/cantrips-convergence-20261222-codex'/rel)==h,rel
print('BASELINE_COST_NORMAL_RC',rc,flush=True)
raise SystemExit(rc)
