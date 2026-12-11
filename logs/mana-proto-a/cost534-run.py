from pathlib import Path
import hashlib,json,os,re,subprocess
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');records=[];baseline=None
for idx,arm in enumerate(['old','new','new','old']):
 name=f'cost534-{idx}-{arm}';binary=s/('mtg-i77-flashback-cost' if arm=='old' else 'mtg-i78-life-repair')
 with (s/(name+'.out')).open('w') as out,(s/(name+'.err')).open('w') as err:
  rc=subprocess.run([str(binary),'--batch',str(Path(__file__).with_name('cost534-input.json')),'--threads','1','--game-log-dir',str(s/(name+'-wins'))],stdout=out,stderr=err,env=dict(os.environ,MTG_PGO='0',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1')).returncode
 assert rc==0,(name,rc)
 stats=[dict(re.findall(r'(\w+)=([^ ]+)',l)) for l in (s/(name+'.err')).read_text().splitlines() if l.startswith('[mana-play]')]
 assert len(stats)==3
 actual={f.name:f.read_text() for f in (s/(name+'-wins')).iterdir()}
 if baseline is None:baseline=actual
 assert actual==baseline,name
 record=dict(name=name,arm=arm,engine_exit=rc,binary_sha256=hashlib.sha256(binary.read_bytes()).hexdigest(),stats=stats,stdout=(s/(name+'.out')).read_text(),cpu_ns=sum(int(x['game_ns']) for x in stats))
 records.append(record);print(name,record['cpu_ns']/1e9,flush=True)
 (s/'cost534.json').write_text(json.dumps(dict(status='COMPLETE' if idx==3 else 'RUNNING',scope='Balanced old/new/new/old Release development screen, three certificate-heavy games serially in one worker. No big job concurrent; old EDF pair in other two small slots. Exact per-game wins/digests/units checked. No all-deck PGO claim.',records=records),indent=2)+'\n')
print('ALL EXACT',flush=True)
