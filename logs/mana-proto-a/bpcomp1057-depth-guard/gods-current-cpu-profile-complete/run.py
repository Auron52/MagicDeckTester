import datetime as dt
import hashlib
import json
import os
from pathlib import Path
import subprocess

ROOT=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-candidate-combined')
REVIEW=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SRC=REVIEW/'logs/mana-proto-a/bpcomp1057-depth-guard/full-candidate-combined-1536000-complete/manifest.json'
OUT=ROOT/'build/scratch/mana-proto-a/candidate-combined/gods-cpu-profile-20261216'
BIN=ROOT/'build/PGO/mtg'
SHA='427ae0c3ae757e313d3347a4f5f9be35370f133c255e4b3c7340e1748109659f'
assert hashlib.sha256(BIN.read_bytes()).hexdigest()==SHA
assert subprocess.check_output(['git','rev-parse','HEAD:src'],cwd=ROOT,text=True).strip()=='8b8debb67739aa68da565f1373a0bb8537c32a28'
source=json.loads(SRC.read_text())['jobs']
flags={'MTG_BP_DEV_SEQ_ALL':'1','MTG_DVS_DEFER_DEPTH_GUARD':'1','MTG_AUGMENT_HASTE_SPLIT':'1',
       'MTG_EDF_EMPTY_M2_MIRROR':'1','MTG_FD_ORACLE':'1','MTG_DUMP_UNITS':'1','MTG_RSS_CAP_GB':'28'}
meta={'source_tree':'8b8debb67739aa68da565f1373a0bb8537c32a28','binary_sha256':SHA,
      'source_manifest_sha256':hashlib.sha256(SRC.read_bytes()).hexdigest(),
      'seeds':'1536000..1536199','deck':'Gods','workers':32,'flags':flags,'started_utc':dt.datetime.now(dt.timezone.utc).isoformat(),'passes':{}}
(OUT/'meta.json').write_text(json.dumps(meta,indent=2)+'\n')
env={k:v for k,v in os.environ.items() if not k.startswith('MTG_')}
env.update(flags)
for arm in ('old','trial'):
    jobs=[j for j in source if j['name'].startswith(arm+'__Gods_') and 1536000<=j['seed']<1536200]
    assert len(jobs)==20 and sum(j['games'] for j in jobs)==200
    manifest=OUT/f'manifest-{arm}.json'
    manifest.write_text(json.dumps({'same_seed_inflight':0,'jobs':jobs},indent=2)+'\n')
    perf=OUT/f'perf-{arm}.data'
    cmd=['perf','record','-F','19','-g','--call-graph','dwarf,16384','-o',str(perf),'--',
         str(BIN),'--batch',str(manifest),'--threads','32']
    with (OUT/f'{arm}.out').open('w') as so,(OUT/f'{arm}.err').open('w') as se:
        run=subprocess.run(cmd,cwd=ROOT,env=env,stdout=so,stderr=se)
    meta['passes'][arm]={'exit':run.returncode,'completed_utc':dt.datetime.now(dt.timezone.utc).isoformat()}
    (OUT/'meta.json').write_text(json.dumps(meta,indent=2)+'\n')
    print(arm,run.returncode,flush=True)
    if run.returncode!=0: break
    with (OUT/f'perf-{arm}-report.txt').open('w') as rep:
        subprocess.run(['perf','report','--stdio','--no-children','--sort','symbol','-i',str(perf)],
                       cwd=ROOT,stdout=rep,stderr=subprocess.DEVNULL)
