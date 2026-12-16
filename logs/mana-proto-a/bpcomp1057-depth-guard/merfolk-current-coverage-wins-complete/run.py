import hashlib, json, os, subprocess
from pathlib import Path
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-candidate-combined')
out=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/merfolk-oracle-20261216')
source=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/bpcomp1057-depth-guard/current-source-coverage-conv896-complete/manifest.json')
binary=root/'build/PGO/mtg'
flags={'MTG_BP_DEV_SEQ_ALL':'1','MTG_DVS_DEFER_DEPTH_GUARD':'1','MTG_AUGMENT_HASTE_SPLIT':'1',
       'MTG_EDF_EMPTY_M2_MIRROR':'1','MTG_MANA_ORACLE':'2','MTG_RESOURCE_BOARD_CHECK':'1','MTG_RSS_CAP_GB':'4'}
env={k:v for k,v in os.environ.items() if not k.startswith('MTG_')};env.update(flags)
cmd=['bash','scripts/box_lane.sh','--slots','1','--cap-gb','4','--',str(binary),'--batch',str(out/'manifest.json'),'--threads','1','--game-log-dir',str(out/'wins')]
with (out/'run.out').open('w') as so,(out/'run.err').open('w') as se:
 rc=subprocess.call(cmd,cwd=root,env=env,stdout=so,stderr=se)
meta={'exit':rc,'binary_sha256':hashlib.sha256(binary.read_bytes()).hexdigest(),'source_manifest_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'flags':flags,'jobs':[j['name'] for j in json.loads((out/'manifest.json').read_text())['jobs']]}
(out/'meta.json').write_text(json.dumps(meta,indent=2)+'\n')
print(meta,flush=True)
assert rc==0
