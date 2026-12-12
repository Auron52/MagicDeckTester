from pathlib import Path
import json,os,subprocess
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');env=dict(os.environ,MTG_PLAY_PLANS_CAP='0');rows=[]
cases=[('noland-rush','1,0,-1,-1,17,1,-1,-1',3),('noland-hold','1,0,-1,-1,31,-1,-1',3),('heroism-rush','1,0,-1,-1,28,0,-1,-1,6,0,-1,-1',4),('heroism-hold','1,0,-1,-1,28,0,-1,-1,14,-1,-1',4)]
for label,csv,turn in cases:
 for auto in [False,True]:
  name='556-'+label if auto else '556-'+label+f'-T{turn}';args=['python3',str(s/'mirror555.py'),csv,name]+(['auto'] if auto else [])
  with (s/f'mirror555-{name}.log').open('w') as f:r=subprocess.run(args,env=env,stdout=f,stderr=subprocess.STDOUT)
  assert r.returncode==0
  if not auto:
   d=json.loads((s/f'mirror555-{name}.json').read_text());assert d['type']=='main_phase' and d['turn']==turn and d['phase']=='pre_main',str(d)[:1000]
  else:
   d=json.loads((s/f'mirror555-{name}-traces/then_auto_s30024000_gi24000_game.json').read_text());print(label,d['result'],flush=True)
  rows.append({'label':name,'csv':csv,'auto':auto,'runner_exit':r.returncode})
(s/'mirror556-status.json').write_text(json.dumps(rows,indent=2)+'\n')
