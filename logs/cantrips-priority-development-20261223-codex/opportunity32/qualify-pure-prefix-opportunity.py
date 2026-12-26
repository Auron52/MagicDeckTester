"""Reconcile completed development sample using persisted outcomes and summaries.
The original runner omitted ESC_SKIP_LOG and wrongly required its redundant gdg.
Preserve that verification negative; never rerun/rewrite games or claim gdg existed.
"""
from pathlib import Path
import datetime,hashlib,json,re
p=Path('/workspaces/MagicDeckTester');o=Path(__file__).resolve().parent
s=p/'build/runs/cantrips-pure-prefix-opportunity-20261223-codex'
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
st=json.loads((s/'STAGED.json').read_text());assert (s/'batch.rc').read_text().strip()=='0'
qualification=o/'verification-pure-prefix-v5.json'
assert sha(qualification)==st['qualification_sha256']
qualified=json.loads(qualification.read_text())
assert qualified['all_checks_passed'] and qualified['source_tree']==st['source_tree'] and qualified['test_tree']==st['test_tree']
assert sha(s/'bin/mtg')==qualified['binary_pins']['mtg']
assert (o/'pure-prefix-opportunity.wrapper.rc').read_text().strip()=='1'
actual=json.loads((o/'pure-prefix-opportunity.normal-process-exit.json').read_text());assert actual['exit_code']==1
negative=(o/'pure-prefix-opportunity.wrapper.log').read_text()
assert 'AssertionError' in negative and "assert re.findall(r'^\\[gdg\\] job='" in negative
for rel,h in st['pins'].items():assert sha(s/rel)==h,rel
assert 'MTG_ESC_SKIP_LOG' not in st['env']
err=(s/'batch.stderr').read_text();out=(s/'batch.stdout').read_text()
assert '[gdg] job=' not in err and '=== BATCH done (8 jobs, 32 games) ===' in out
assert not re.search(r'SWALLOWED:|terminate called|std::bad_alloc|MEMORY.*ABORT',err)
jobs=json.loads((s/'manifest.json').read_text())['jobs'];assert len(jobs)==8
records={}
for name,n,avg,dg,ms,units,cpu in re.findall(r'^(\S+): played=(\d+) avg=([\d.]+) digest=([0-9a-f]{16}) ms=(\d+) units=(\d+) cpu=(\d+)(?: .*)?$',out,re.M):
 assert name not in records;records[name]=dict(n=int(n),avg=float(avg),dg=dg,ms=int(ms),units=int(units),cpu=int(cpu))
assert set(records)=={j['name']for j in jobs}
win_records={}
for name,gi,wt in re.findall(r'\[win\] job=(\S+) gi=(\d+) wt=(-?\d+)(?=\n|$)',err):
 key=(name,int(gi));assert key not in win_records;win_records[key]=int(wt)
assert len(win_records)==err.count('[win] job=')==32
rows={};expected_keys=set()
def fold(digests):
 value=1469598103934665603
 for dg in digests:
  for b in int(dg,16).to_bytes(8,'little'):value=((value^b)*1099511628211)&((1<<64)-1)
 return f'{value:016x}'
for job in jobs:
 name=job['name'];heads=job['opponent_heads'];depth=job['depth']
 assert heads in (1,2) and depth in (3,5) and job['games']==4 and job['game_index']==0 and job['max_turns']==8
 assert job['budget_ms']==(10 if depth==3 else 20) and job['starting_life']==(20 if heads==1 else 30)
 assert job['seed']==98100201+100*heads+10*depth
 assert job['ignore_play_profile'] and job['flags']['MTG_CANTRIPS_TRIGGER_FIRST_PRUNE']==name.endswith('_on')
 assert all(job['flags'][f]for f in('MTG_CANTRIPS_BUCKETS','MTG_CANTRIPS_CANTRIP_PRUNE','MTG_CANTRIPS_SCRY_PRUNE','MTG_CANTRIPS_REORDER_PRUNE'))
 assert not any(job['flags'][f]for f in('MTG_CANTRIPS_MAIN1_PRUNE','MTG_CANTRIPS_LETHAL_RESPONSE_PRUNE','MTG_CANTRIPS_PRIORITY_COPY_PRUNE'))
 settings=re.findall(r'^\[play\] '+re.escape(name)+r' depth=(\d+) budget=(\d+)ms source=(\S+) provider=(\S+)(.*)$',err,re.M)
 assert len(settings)==1 and (int(settings[0][0]),int(settings[0][1]),settings[0][3])==(depth,job['budget_ms'],'Cantrips')
 parsed={}
 for ext,width in(('wins',3),('units',2)):
  values={}
  for line in(s/'wins'/(name+'.'+ext)).read_text().splitlines():
   if not line.strip()or line.startswith('#'):continue
   fields=line.split();assert len(fields)==width;gi=int(fields[0]);assert gi not in values;values[gi]=fields[1:]
  assert set(values)==set(range(4));parsed[ext]=values
 rows[name]=[]
 for gi in range(4):
  wt=int(parsed['wins'][gi][0]);dg=parsed['wins'][gi][1];units=int(parsed['units'][gi][0]);assert wt==-1 or 1<=wt<=8;assert re.fullmatch('[0-9a-f]{16}',dg)and units>=0
  assert win_records[name,gi]==wt;expected_keys.add((name,gi));rows[name].append(dict(gi=gi,seed=job['seed']+gi,wt=wt,dg=dg,units=units))
 record=records[name];assert record['n']==4 and record['units']==sum(x['units']for x in rows[name]);assert abs(record['avg']-sum(x['wt']if x['wt']>0 else 9 for x in rows[name])/4)<=0.000051
 assert record['dg']==fold(x['dg']for x in rows[name])
assert set(win_records)==expected_keys
comparisons={}
for job in jobs[::2]:
 name=job['name'];a=rows[name];b=rows[name.removesuffix('_off')+'_on']
 comparisons[name]=[dict(gi=x['gi'],seed=x['seed'],win_turn_change=y['wt']-x['wt'],score_change=(y['wt'] if y['wt']>0 else 9)-(x['wt'] if x['wt']>0 else 9),same_digest=x['dg']==y['dg'],work_change=y['units']-x['units'])for x,y in zip(a,b)]
counts={}
for arm,*vals in re.findall(r'^\[cantrips-priority-census\] copy=0 trigger=([01]) calls=(\d+) raw=(\d+) context=(\d+) trigger_ready=(\d+) trigger_removed=(\d+) copy_removed=(\d+)$',err,re.M):
 assert arm not in counts;counts[arm]=dict(zip(('calls','raw','context','trigger_ready','trigger_removed','copy_removed'),map(int,vals)))
assert set(counts)=={'0','1'}
for rel,h in st['pins'].items():assert sha(s/rel)==h,rel
result=dict(status='BOUNDED_RELEASE_OPPORTUNITY_RECONCILED_WITH_LOGGING_VERIFICATION_NEGATIVE',utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),source_tree=st['source_tree'],test_tree=st['test_tree'],engine_normal_exit_code=0,original_launcher_exit_code=1,physical_outcomes=32,paired_physical_games=16,rows=rows,case_summaries=records,comparisons=comparisons,provider_counts=counts,original_failure='ROOT developer recipe omitted MTG_ESC_SKIP_LOG but required redundant gdg. All32 persisted wins+units, streaming win identities and every aggregate count/average/FNVdigest/work independently verified. No gdg existed; no game rerun or evidence rewritten.',original_recipe_sha256=sha(o/'pure-prefix-opportunity.py'),qualifier_sha256=sha(Path(__file__)),original_launcher_exit=actual,pins={str(f.relative_to(s)):sha(f)for f in s.rglob('*')if f.is_file()},scope=st['scope'])
f=s/'reconciled-comparison.json';assert not f.exists();f.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({k:result[k]for k in('status','provider_counts','comparisons')}))
