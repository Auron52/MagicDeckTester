from pathlib import Path
import datetime,hashlib,json,os,re,subprocess
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');binary=s/'mtg-i91-pgo';jobs=json.load(open(s/'recovery663.json'))['jobs']
assert hashlib.sha256(binary.read_bytes()).hexdigest()=='abd384d656d572bf78a0fccb4323475dcd22f9217ed50a5129825e6204df5755'
files=[root/'src/cards/data/cards.json',root/'src/ai/data/heuristic_defaults.env']+[p for j in jobs for p in (root/j['deck']).parent.glob('*')]
inputs={str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files if p.is_file()}
meta=dict(status='RUNNING',driver_pid=os.getpid(),source_commit='98179ab7a',binary_sha256=hashlib.sha256(binary.read_bytes()).hexdigest(),started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),scope='Current-source full-game A actuald8/b0 recoveries, native-tailON; original normal targetsGods6/Cyclone4. No original-unrecoverability claim.',workers=2,rss_cap_gb=8,inputs=inputs)
def save():(s/'recovery663-meta.json').write_text(json.dumps(meta,indent=2)+'\n')
save();env=dict(os.environ,MTG_FD_ORACLE='1',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1')
for k in list(env):
 if k.startswith(('MTG_P16','MTG_P17','MTG_MANA_','MTG_AUGMENT_','MTG_AA_HOLD','MTG_EDF_HOLD')):env.pop(k,None)
env['MTG_MANA_SOLVER_PLAY_STATS']='1'
try:
 with (s/'recovery663.out').open('w') as o,(s/'recovery663.err').open('w') as e:
  p=subprocess.Popen(['bash','scripts/box_lane.sh','--slots','2','--cap-gb','4','--',str(binary),'--batch',str(s/'recovery663.json'),'--threads','2','--game-log-dir',str(s/'recovery663-wins'),'--game-trace-dir',str(s/'recovery663-traces')],cwd=root,env=env,stdout=o,stderr=e)
  meta['lane_pid']=p.pid;save();rc=p.wait()
 meta['engine_own_exit']=rc;save();assert rc==0,rc
 raw=(s/'recovery663.err').read_text();assert len(re.findall(r'depth=8 budget=0ms source=cli',raw))==2,raw[:3000]
 results={}
 for j in jobs:
  row=(s/'recovery663-wins'/(j['name']+'.wins')).read_text().split();assert len(row)==3
  results[j['name']]=dict(gi=int(row[0]),wt=int(row[1]),digest=row[2])
 for f,h in inputs.items():assert hashlib.sha256((root/f).read_bytes()).hexdigest()==h,f
 meta.update(status='COMPLETE',results=results,fd_observations=[l for l in raw.splitlines() if '[fd-diverge]' in l],completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat());save();print('recovery663 own0',json.dumps(results),flush=True)
except BaseException as e:
 meta.update(status='FAILED',error=repr(e));save();raise
