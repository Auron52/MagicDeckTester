from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import copy,datetime,hashlib,json,os,re,subprocess
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
s8=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
scratch=s8/'bpcomp1057';out=scratch/'gods-cache';out.mkdir(exist_ok=False)
binary=scratch/'mtg-bpc1';sha=hashlib.sha256(binary.read_bytes()).hexdigest()
assert sha=='7b9a54c5571f1154517ce05ada0b71111dcadb6e6f4ee8af71eaf4459f356cc0'
assert subprocess.check_output(['git','rev-parse','HEAD:src'],cwd=root,text=True).strip()=='52a5f8bed028212baecd3a60f60c2d49c474fca4'
base=json.loads((scratch/'gods-dump/manifest.json').read_text())['jobs'][0]
configs={'glc_off':('0','1'),'inwin_off':('1','0'),'both_off':('0','0')}
def run(pair):
 cfg,mode=pair;d=out/cfg/mode;d.mkdir(parents=True)
 job=copy.deepcopy(base);job['name']=f'{cfg}_{mode}__Gods_1519162_b20';(d/'manifest.json').write_text(json.dumps({'same_seed_inflight':0,'jobs':[job]},indent=2)+'\n')
 glc,iw=configs[cfg]
 env=dict(os.environ,MTG_BP_DEV_SEQ_ALL='1' if mode=='on' else '0',MTG_GAME_LINE_CACHE=glc,MTG_INWIN_CACHE=iw,MTG_P16_TRACE='1',MTG_P17_LEDGER='1',MTG_DEV_SEQ_STATS='1',MTG_DUMP_UNITS='1',MTG_FD_ORACLE='1')
 with (d/'batch.out').open('w') as stdout,(d/'batch.err').open('w') as stderr:
  rc=subprocess.run(['bash','scripts/box_lane.sh','--slots','1','--cap-gb','8','--',str(binary),'--batch',str(d/'manifest.json'),'--threads','1','--game-log-dir',str(d/'wins')],cwd=root,env=env,stdout=stdout,stderr=stderr).returncode
 raw=(d/'batch.err').read_text();w=d/'wins'/(job['name']+'.wins');u=d/'wins'/(job['name']+'.units')
 result={}
 if w.exists() and u.exists():
  x=w.read_text().split();y=u.read_text().split();result={'wt':int(x[1]),'digest':x[2],'units':int(y[1])}
 meta={'status':'COMPLETE' if rc==0 else 'FAILED','engine_own_exit':rc,'completed_utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'binary_sha256':sha,'source_tree':'52a5f8bed028212baecd3a60f60c2d49c474fca4','config':cfg,'mode':mode,'glc':glc,'inwin':iw,'result':result,'cli_banners':len(re.findall(r'\[play\].*budget=20ms source=',raw)),'scope':'Gods 1519162 candidate on/off cache-toggle diagnostic; play budget20, print-only P16/P17'}
 (d/'meta.json').write_text(json.dumps(meta,indent=2)+'\n');return (cfg,mode,rc,result)
pairs=[(cfg,mode) for cfg in configs for mode in ('off','on')]
with ThreadPoolExecutor(max_workers=2) as pool:
 for x in pool.map(run,pairs):print(x,flush=True)
