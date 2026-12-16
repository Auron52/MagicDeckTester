import hashlib,json,os,subprocess
from pathlib import Path
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-candidate-combined')
out=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/mirrorwing-pruneoff-20261216')
binary=root/'build/PGO/mtg'
flags={'MTG_BP_DEV_SEQ_ALL':'1','MTG_DVS_DEFER_DEPTH_GUARD':'1','MTG_AUGMENT_HASTE_SPLIT':'1',
       'MTG_EDF_EMPTY_M2_MIRROR':'1','MTG_DUMP_UNITS':'1','MTG_RSS_CAP_GB':'4',
       'MTG_PAYSAC_FRESH_HOLD':'0','MTG_MANA_PRUNE':'0','MTG_MANA_ORACLE':'2','MTG_RESOURCE_BOARD_CHECK':'1'}
env={k:v for k,v in os.environ.items() if not k.startswith('MTG_')};env.update(flags)
cmd=['bash','scripts/box_lane.sh','--slots','1','--cap-gb','4','--',str(binary),'--batch',str(out/'manifest.json'),'--threads','1','--game-log-dir',str(out/'both-wins')]
with (out/'both.out').open('w') as so,(out/'both.err').open('w') as se:
 rc=subprocess.call(cmd,cwd=root,env=env,stdout=so,stderr=se)
meta={'exit':rc,'binary_sha256':hashlib.sha256(binary.read_bytes()).hexdigest(),'flags':flags}
(out/'both-meta.json').write_text(json.dumps(meta,indent=2)+'\n')
print(meta,flush=True)
assert rc==0
