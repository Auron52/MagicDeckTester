"""Bounded Release development opportunity sample; no aggregate quality/adoption."""
from pathlib import Path
import datetime,hashlib,json,os,re,shutil,subprocess,sys
p=Path('/workspaces/MagicDeckTester');o=Path(__file__).resolve().parent
s=p/'build/runs/cantrips-pure-prefix-opportunity-20261223-codex'
ref=p/'build/runs/cantrips-pure-prefix-dev-20261223-codex'
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
def write(f,x):
 with f.open('x') as out:out.write(json.dumps(x,indent=2)+'\n')
if sys.argv[1]=='stage':
 q=json.loads((ref/'comparison.json').read_text());assert q['physical_outcomes']==8
 v=json.loads((o/'verification-pure-prefix-v5.json').read_text());assert v['all_checks_passed']
 assert not s.exists();s.mkdir(parents=True)
 for rel in ('bin/mtg','src/cards/data/cards.json','src/ai/data/heuristic_defaults.env','decks/Cantrips/Cantrips.cod'):
  dest=s/rel;dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(ref/rel,dest)
 jobs=[]
 base=json.loads((ref/'manifest.json').read_text())['jobs'][0]
 for heads in (1,2):
  for depth,budget in ((3,10),(5,20)):
   for enabled in (False,True):
    row=json.loads(json.dumps(base));row.update(name=f'opportunity_h{heads}_d{depth}_'+('on' if enabled else 'off'),games=4,seed=98100201+100*heads+10*depth,game_index=0,depth=depth,budget_ms=budget,starting_life=20 if heads==1 else 30,opponent_heads=heads)
    row['flags']['MTG_CANTRIPS_TRIGGER_FIRST_PRUNE']=enabled;jobs.append(row)
 write(s/'manifest.json',{'jobs':jobs})
 env={'MTG_PREP_CENSUS':'1','MTG_DUMP_WINS':'1','MTG_DUMP_UNITS':'1','MTG_RSS_CAP_GB':'3','MTG_HEURISTIC_DEFAULTS_FILE':str(s/'src/ai/data/heuristic_defaults.env')}
 write(s/'STAGED.json',{'source_tree':v['source_tree'],'test_tree':v['test_tree'],'qualification_sha256':sha(o/'verification-pure-prefix-v5.json'),'env':env,'pins':{str(f.relative_to(s)):sha(f) for f in s.rglob('*') if f.is_file()},'scope':'32 bounded Release development outcomes/16 paired physical games,4perstandardHG/depth3,5 cell. Two workers for quick developer opportunity diagnosis. No wall, quality, PGO or adoption certificate.'})
 print('STAGED32OUTCOMES')
else:
 t=json.loads((s/'STAGED.json').read_text())
 for rel,h in t['pins'].items():assert sha(s/rel)==h,rel
 assert not (s/'batch.rc').exists()
 env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','DOCTEST_'))};env.update(t['env'])
 with (s/'batch.stdout').open('x') as stdout,(s/'batch.stderr').open('x') as stderr:
  rc=subprocess.run(['bin/mtg','--batch','manifest.json','--threads','2','--gate-probe','--game-log-dir','wins'],cwd=s,env=env,stdout=stdout,stderr=stderr).returncode
 (s/'batch.rc').write_text(str(rc)+'\n');assert rc==0
 out=(s/'batch.stdout').read_text();err=(s/'batch.stderr').read_text();assert '=== BATCH done (8 jobs, 32 games) ===' in out
 jobs=json.loads((s/'manifest.json').read_text())['jobs'];rows={};comparisons={}
 for job in jobs:
  name=job['name'];wins=[x.split() for x in(s/'wins'/(name+'.wins')).read_text().splitlines() if x and not x.startswith('#')];units=[x.split() for x in(s/'wins'/(name+'.units')).read_text().splitlines() if x and not x.startswith('#')]
  assert len(wins)==len(units)==4
  rows[name]=[]
  for i,(w,u) in enumerate(zip(wins,units)):
   assert len(w)==3 and len(u)==2 and int(w[0])==int(u[0])==i
   r=dict(gi=i,wt=int(w[1]),dg=w[2],units=int(u[1]));rows[name].append(r)
   assert re.findall(r'^\[gdg\] job='+re.escape(name)+r' gi='+str(i)+r' wt=(-?\d+) dg=(\S+) u=(\d+)$',err,re.M)==[(str(r['wt']),r['dg'],str(r['units']))]
 for job in jobs[::2]:
  name=job['name'];a=rows[name];b=rows[name.removesuffix('_off')+'_on'];comparisons[name]=[dict(gi=x['gi'],win_turn_change=y['wt']-x['wt'],same_digest=x['dg']==y['dg'],work_change=y['units']-x['units']) for x,y in zip(a,b)]
 counts={}
 pattern=r'^\[cantrips-priority-census\] copy=0 trigger=([01]) calls=(\d+) raw=(\d+) context=(\d+) trigger_ready=(\d+) trigger_removed=(\d+) copy_removed=(\d+)$'
 for arm,*vals in re.findall(pattern,err,re.M):
  assert arm not in counts;counts[arm]=dict(zip(('calls','raw','context','trigger_ready','trigger_removed','copy_removed'),map(int,vals)))
 assert set(counts)=={'0','1'}
 for rel,h in t['pins'].items():assert sha(s/rel)==h,rel
 write(s/'comparison.json',dict(status='BOUNDED_RELEASE_OPPORTUNITY_COMPLETE',source_tree=t['source_tree'],test_tree=t['test_tree'],physical_outcomes=32,paired_physical_games=16,rows=rows,comparisons=comparisons,provider_counts=counts,pins={str(f.relative_to(s)):sha(f) for f in s.rglob('*') if f.is_file()},scope=t['scope']))
 print(json.dumps(dict(provider_counts=counts,comparisons=comparisons)))
