import hashlib,json,os,subprocess
from pathlib import Path
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-candidate-combined')
out=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/mirrorwing-fresh-hold-d8-four-20261216')
binary=root/'build/PGO/mtg'
common={'MTG_BP_DEV_SEQ_ALL':'1','MTG_DVS_DEFER_DEPTH_GUARD':'1','MTG_AUGMENT_HASTE_SPLIT':'1',
        'MTG_EDF_EMPTY_M2_MIRROR':'1','MTG_DUMP_UNITS':'1','MTG_RSS_CAP_GB':'4'}
meta={'binary_sha256':hashlib.sha256(binary.read_bytes()).hexdigest(),'runs':{}}
for label,extra in (('baseline',{}),('holdoff',{'MTG_PAYSAC_FRESH_HOLD':'0'})):
 flags=dict(common,**extra)
 env={k:v for k,v in os.environ.items() if not k.startswith('MTG_')};env.update(flags)
 cmd=['bash','scripts/box_lane.sh','--slots','1','--cap-gb','4','--',str(binary),'--batch',str(out/'manifest.json'),'--threads','1','--game-log-dir',str(out/f'{label}-wins')]
 with (out/f'{label}.out').open('w') as so,(out/f'{label}.err').open('w') as se:
  rc=subprocess.call(cmd,cwd=root,env=env,stdout=so,stderr=se)
 meta['runs'][label]={'exit':rc,'flags':flags}
 (out/'meta.json').write_text(json.dumps(meta,indent=2)+'\n')
 print(label,rc,flush=True)
 if rc!=0:break
