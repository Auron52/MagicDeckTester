from pathlib import Path
import json,os,subprocess
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');env=dict(os.environ,MTG_PLAY_PLANS_CAP='0');rows=[]
for label,csv in [('rush','1,0,-1,-1,1,1,0,-1,-1'),('hold','1,0,-1,-1,28,0,-1,-1')]:
 for auto in [False,True]:
  name=label if auto else label+'-T3';args=['python3',str(s/'mirror555.py'),csv,name]+(['auto'] if auto else [])
  with (s/f'mirror555-{name}.log').open('w') as f:r=subprocess.run(args,env=env,stdout=f,stderr=subprocess.STDOUT)
  assert r.returncode==0
  if not auto:
   d=json.loads((s/f'mirror555-{name}.json').read_text());assert d['type']=='main_phase' and d['turn']==3 and d['phase']=='pre_main',str(d)[:1000]
  else:
   d=json.loads((s/f'mirror555-{name}-traces/then_auto_s30024000_gi24000_game.json').read_text());print(label,d['result'],flush=True)
  rows.append({'label':name,'csv':csv,'auto':auto,'runner_exit':r.returncode})
(s/'mirror555-status.json').write_text(json.dumps(rows,indent=2)+'\n')
