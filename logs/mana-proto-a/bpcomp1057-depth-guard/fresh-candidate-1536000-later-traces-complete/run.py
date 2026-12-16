import datetime as dt
import hashlib
import json
import os
from pathlib import Path
import subprocess

ROOT=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-candidate-combined')
REVIEW=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SRC=REVIEW/'logs/mana-proto-a/bpcomp1057-depth-guard/full-candidate-combined-1536000-complete/manifest.json'
OUT=ROOT/'build/scratch/mana-proto-a/candidate-combined/fresh1536000-later-traces'
BIN=ROOT/'build/PGO/mtg'
SEEDS={1536734:'AccomplishedAlchemist',1536866:'AccomplishedAlchemist',
       1536988:'AccomplishedAlchemist',1536753:'AccomplishedAlchemist',
       1536506:'Hinata',1536040:'MazesEnd'}
SHA='427ae0c3ae757e313d3347a4f5f9be35370f133c255e4b3c7340e1748109659f'
assert hashlib.sha256(BIN.read_bytes()).hexdigest()==SHA
assert subprocess.check_output(['git','rev-parse','HEAD:src'],cwd=ROOT,text=True).strip()=='8b8debb67739aa68da565f1373a0bb8537c32a28'
source=json.loads(SRC.read_text())['jobs']
jobs=[]
for seed in sorted(SEEDS):
    found=[j for j in source if j['seed']<=seed<j['seed']+j['games'] and j['name'].split('__')[0] in ('old','trial')
           and j['name'].split('__',1)[1].startswith(SEEDS[seed]+'_')]
    assert len(found)==2 and {j['name'].split('__')[0] for j in found}=={'old','trial'},(seed,[j['name'] for j in found])
    for j in found:
        copy=dict(j)
        copy['name']=f'{j["name"]}_{seed}'
        copy['seed']=copy['game_index']=seed
        copy['games']=1
        jobs.append(copy)
manifest={'same_seed_inflight':0,'jobs':jobs}
(OUT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
flags={'MTG_BP_DEV_SEQ_ALL':'1','MTG_DVS_DEFER_DEPTH_GUARD':'1','MTG_AUGMENT_HASTE_SPLIT':'1',
       'MTG_EDF_EMPTY_M2_MIRROR':'1','MTG_DUMP_UNITS':'1','MTG_FD_ORACLE':'1'}
meta={'started_utc':dt.datetime.now(dt.timezone.utc).isoformat(),'source_manifest_sha256':hashlib.sha256(SRC.read_bytes()).hexdigest(),
      'source_tree':'8b8debb67739aa68da565f1373a0bb8537c32a28','binary_sha256':SHA,
      'seeds':sorted(SEEDS),'jobs':len(jobs),'flags':flags}
(OUT/'meta.json').write_text(json.dumps(meta,indent=2)+'\n')
env={k:v for k,v in os.environ.items() if not k.startswith('MTG_')}
env.update(flags)
cmd=['bash','scripts/box_lane.sh','--slots','1','--cap-gb','4','--',str(BIN),'--batch',str(OUT/'manifest.json'),
     '--threads','1','--game-log-dir',str(OUT/'wins'),'--game-trace-dir',str(OUT/'traces')]
with (OUT/'batch.out').open('w') as so,(OUT/'batch.err').open('w') as se:
    r=subprocess.run(cmd,cwd=ROOT,env=env,stdout=so,stderr=se)
meta['engine_exit']=r.returncode
meta['completed_utc']=dt.datetime.now(dt.timezone.utc).isoformat()
(OUT/'meta.json').write_text(json.dumps(meta,indent=2)+'\n')
print('engine_exit',r.returncode)
