import json,os,subprocess
from pathlib import Path
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-keybatch-20261216')
base=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-candidate-combined')
out=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/keybatch-20261216')
manifest=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/bpcomp1057-depth-guard/gods-current-cpu-profile-complete/manifest-trial.json')
flags={'MTG_BP_DEV_SEQ_ALL':'1','MTG_DVS_DEFER_DEPTH_GUARD':'1','MTG_AUGMENT_HASTE_SPLIT':'1',
       'MTG_EDF_EMPTY_M2_MIRROR':'1','MTG_FD_ORACLE':'1','MTG_DUMP_UNITS':'1','MTG_RSS_CAP_GB':'28'}
env={k:v for k,v in os.environ.items() if not k.startswith('MTG_')};env.update(flags)
for label,worktree in (('perf_base',base),('perf_test',root)):
 binary=worktree/'build/PGO/mtg'
 cmd=['perf','stat','--no-big-num','-e','instructions,cycles','-o',str(out/f'{label}.stat'),'--',str(binary),'--batch',str(manifest),'--threads','32']
 with (out/f'{label}.out').open('w') as so,(out/f'{label}.err').open('w') as se:
  rc=subprocess.call(cmd,cwd=worktree,env=env,stdout=so,stderr=se)
 print(label,rc,(out/f'{label}.stat').read_text(),flush=True)
 assert rc==0
