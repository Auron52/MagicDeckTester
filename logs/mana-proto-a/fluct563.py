from pathlib import Path
import os,subprocess,json
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');rows=[]
for arm in [0,1]:
 env=dict(os.environ,MTG_FLUCT_HOLLOW_FIRST=str(arm),MTG_FD_ORACLE='1',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1')
 with (s/f'fluct563-{arm}.out').open('w') as out,(s/f'fluct563-{arm}.err').open('w') as err:r=subprocess.run([str(s/'mtg-fluct560-experiment'),'--batch',str(s/'fluct563.json'),'--threads','2','--game-log-dir',str(s/f'fluct563-{arm}-wins'),'--game-trace-dir',str(s/f'fluct563-{arm}-traces')],env=env,stdout=out,stderr=err)
 rows.append({'arm':arm,'exit':r.returncode});assert r.returncode==0
 print(arm,(s/f'fluct563-{arm}.out').read_text(),flush=True)
(s/'fluct563-status.json').write_text(json.dumps(rows,indent=2)+'\n')
