import hashlib,json,os,subprocess
from pathlib import Path
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-candidate-combined')
review=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
source=review/'logs/mana-proto-a/bpcomp1057-depth-guard/current-source-coverage-conv896-complete/manifest.json'
out=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/keybatch-20261216/mirrorwing')
out.mkdir(exist_ok=False)
jobs=[j for j in json.loads(source.read_text())['jobs'] if 'mirrorwing_dragon@' in j['name']]
assert len(jobs)==2 and all(j['games']==9 for j in jobs)
manifest=out/'manifest.json';manifest.write_text(json.dumps({'same_seed_inflight':0,'jobs':jobs},indent=2)+'\n')
flags={'MTG_BP_DEV_SEQ_ALL':'1','MTG_DVS_DEFER_DEPTH_GUARD':'1','MTG_AUGMENT_HASTE_SPLIT':'1',
       'MTG_EDF_EMPTY_M2_MIRROR':'1','MTG_MANA_ORACLE':'2','MTG_RESOURCE_BOARD_CHECK':'1','MTG_RSS_CAP_GB':'4'}
env={k:v for k,v in os.environ.items() if not k.startswith('MTG_')};env.update(flags)
binary=root/'build/PGO/mtg'
cmd=['bash','scripts/box_lane.sh','--slots','1','--cap-gb','4','--',str(binary),'--batch',str(manifest),'--threads','1','--game-log-dir',str(out/'wins')]
with (out/'run.out').open('w') as so,(out/'run.err').open('w') as se:
 rc=subprocess.call(cmd,cwd=root,env=env,stdout=so,stderr=se)
meta={'exit':rc,'binary_sha256':hashlib.sha256(binary.read_bytes()).hexdigest(),'source_manifest_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'flags':flags,'jobs':[j['name'] for j in jobs]}
(out/'meta.json').write_text(json.dumps(meta,indent=2)+'\n')
print(meta,flush=True)
assert rc==0
