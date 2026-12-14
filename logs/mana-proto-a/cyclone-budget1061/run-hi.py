from pathlib import Path
import copy,datetime,hashlib,json,os,re,subprocess
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s8=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
d=s8/'cyclone-budget1061-hi';d.mkdir(exist_ok=False)
binary=s8/'mtg-i137-fd';sha=hashlib.sha256(binary.read_bytes()).hexdigest()
assert sha=='9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af'
assert subprocess.check_output(['git','rev-parse','HEAD:src'],cwd=root,text=True).strip()=='af72a96edba169359c4d9b0ca5653be1109c6c9a'
base=json.loads((s8/'cyclone-budget1061/manifest.json').read_text())['jobs']
jobs=[]
for b in (160,320):
 for arm in ('old','trial'):
  orig=next(j for j in base if j['name']==f'{arm}__UnpredictableCyclone_1523884_b20')
  j=copy.deepcopy(orig);j['name']=f'{arm}__UnpredictableCyclone_1523884_b{b}';j['budget_ms']=b;jobs.append(j)
(d/'manifest.json').write_text(json.dumps({'same_seed_inflight':0,'jobs':jobs},indent=2)+'\n')
meta={'status':'RUNNING','started_utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'binary_sha256':sha,'source_tree':'af72a96edba169359c4d9b0ca5653be1109c6c9a','jobs':[j['name'] for j in jobs],'threads':2,'rss_cap_gb':16,'scope':'Cyclone 1523884 matched 160/320 ms play-budget sensitivity, frozen i137'}
(d/'meta.json').write_text(json.dumps(meta,indent=2)+'\n')
env=dict(os.environ,MTG_FD_ORACLE='1',MTG_DUMP_UNITS='1')
with (d/'batch.out').open('w') as out,(d/'batch.err').open('w') as err:
 rc=subprocess.call(['bash','scripts/box_lane.sh','--slots','2','--cap-gb','8','--',str(binary),'--batch',str(d/'manifest.json'),'--threads','2','--game-log-dir',str(d/'wins')],cwd=root,env=env,stdout=out,stderr=err)
raw=(d/'batch.err').read_text();res={}
for j in jobs:
 p=d/'wins'/(j['name']+'.wins');u=d/'wins'/(j['name']+'.units')
 if p.exists() and u.exists():
  x=p.read_text().split();y=u.read_text().split();res[j['name']]={'wt':int(x[1]),'digest':x[2],'units':int(y[1])}
meta.update(status='COMPLETE' if rc==0 else 'FAILED',engine_own_exit=rc,results=res,cli_banners=len(re.findall(r'\[play\].*budget=(?:160|320)ms source=',raw)),completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
(d/'meta.json').write_text(json.dumps(meta,indent=2)+'\n');print(json.dumps({'exit':rc,'results':res}),flush=True)
