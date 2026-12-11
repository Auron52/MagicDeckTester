from pathlib import Path
import json,os,re,subprocess,hashlib
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
results=[]
base=json.loads(Path(__file__).with_name('cost521-input.json').read_text())['jobs'][0]
for idx,arm in enumerate(['old','new','new','old']):
 name=f'cost521-{idx}-{arm}'
 job=dict(base,name=name)
 manifest=s/(name+'.json');manifest.write_text(json.dumps(dict(jobs=[job]),indent=2)+'\n')
 binary=s/('mtg-i75-effective-fees' if arm=='old' else 'mtg-i77-flashback-cost')
 with (s/(name+'.out')).open('w') as out,(s/(name+'.err')).open('w') as err:
  rc=subprocess.run([str(binary),'--batch',str(manifest),'--threads','1','--game-log-dir',str(s/(name+'-wins'))],stdout=out,stderr=err,env=dict(os.environ,MTG_PGO='0',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1')).returncode
 assert rc==0,(name,rc)
 line=next(l for l in (s/(name+'.err')).read_text().splitlines() if l.startswith('[mana-play]'))
 stats=dict(re.findall(r'(\w+)=([^ ]+)',line))
 record=dict(name=name,arm=arm,engine_exit=rc,stats=stats,stdout=(s/(name+'.out')).read_text(),wins=(s/(name+'-wins')/(name+'.wins')).read_text(),units=(s/(name+'-wins')/(name+'.units')).read_text(),binary_sha256=hashlib.sha256(binary.read_bytes()).hexdigest())
 results.append(record);print(name,stats['game_ns'],stats['wt'],stats['fp'],flush=True)
 (s/'cost521.json').write_text(json.dumps(dict(status='RUNNING' if idx<3 else 'COMPLETE',scope='Serial Release development screen; order old/new/new/old. Same normal Gods1060480 A flags, one worker. Old EDF occupies two other small slots. No profiled timings or PGO claim.',records=results),indent=2)+'\n')
for r in results:
 assert r['wins']==results[0]['wins'] and r['units']==results[0]['units']
 for k in ['wt','fp','binds','reads','gate','rgate','pf','pfu','kcx']:
  if k in ['gate','rgate']:continue # final entry is timing, not a work counter
  assert r['stats'][k]==results[0]['stats'][k],(r['name'],k)
print('ALL EXACT',flush=True)
