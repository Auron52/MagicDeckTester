from pathlib import Path
import json,os,subprocess,re
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
env=dict(os.environ,MTG_RESOURCE_BOARD_CHECK='1')
with (s/'focus583.out').open('w') as out,(s/'focus583.err').open('w') as err:r=subprocess.run([str(s/'mtg-test-guard582'),'--test-case=Fluct*'],stdout=out,stderr=err,env=env)
print('focus583',r.returncode,flush=True);assert r.returncode==0
env.update(MTG_FD_ORACLE='1',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1')
with (s/'guard583.out').open('w') as out,(s/'guard583.err').open('w') as err:r=subprocess.run([str(s/'mtg-guard582'),'--batch',str(s/'guard583.json'),'--threads','1','--game-log-dir',str(s/'guard583-wins'),'--game-trace-dir',str(s/'guard583-traces')],stdout=out,stderr=err,env=env)
print('guard583',r.returncode,flush=True);assert r.returncode==0
rows={m[1]:float(m[2]) for m in re.finditer(r'(?m)^(.+): played=1 avg=([\d.]+)',(s/'guard583.out').read_text())}
assert len(rows)==16
for name,win in rows.items():
 expected=7 if '4306' in name else 3 if name.endswith('-1') else 4
 assert win==expected,(name,win,expected)
(s/'guard583-result.json').write_text(json.dumps(dict(status='COMPLETE',games=16,rows=rows),indent=2)+'\n')
print('All16 target wins satisfy both recoveries.',flush=True)
