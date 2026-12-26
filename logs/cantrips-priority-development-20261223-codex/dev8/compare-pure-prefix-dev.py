"""Qualify eight bounded development outcomes and real aggregate prune counts."""
import csv,hashlib,io,json,re
from pathlib import Path
s=Path('/workspaces/MagicDeckTester/build/runs/cantrips-pure-prefix-dev-20261223-codex')
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
st=json.loads((s/'STAGED.json').read_text())
for rel,h in st['pins'].items():assert sha(s/rel)==h,rel
assert (s/'batch.rc').read_text().strip()=='0'
stdout=(s/'batch.stdout').read_text();stderr=(s/'batch.stderr').read_text()
assert '=== BATCH done 'in stdout
jobs=json.loads((s/'manifest.json').read_text())['jobs'];assert len(jobs)==8
arms=('base','copy','trigger','both');rows={};traces={};pins={};controls={}
for n,j in enumerate(jobs):
 name=j['name'];arm=arms[n%4]
 assert j['games']==1 and j['seed']==7006 and j['game_index']==5 and j['depth']==5 and j['budget_ms']==20
 assert j['flags']['MTG_CANTRIPS_PRIORITY_COPY_PRUNE']is (arm in('copy','both'))
 assert j['flags']['MTG_CANTRIPS_TRIGGER_FIRST_PRUNE']is (arm in('trigger','both'))
 assert not j['flags']['MTG_CANTRIPS_MAIN1_PRUNE']and not j['flags']['MTG_CANTRIPS_LETHAL_RESPONSE_PRUNE']
 paths=[s/'wins'/(name+'.wins'),s/'wins'/(name+'.units'),s/'trace'/(name+'_gi5.json')]
 lines=lambda p:[line.split()for line in p.read_text().splitlines()if line and not line.startswith('#')]
 w,u=map(lines,paths[:2]);assert len(w)==len(u)==1 and len(w[0])==3 and len(u[0])==2
 assert w[0][0]==u[0][0]=='5'
 row=dict(win_turn=int(w[0][1]),digest=w[0][2],units=int(u[0][1]));rows[name]=row
 trace=json.loads(paths[2].read_text());assert trace['deckId']==name and trace['gameNumber']==5 and trace['seed']==7006
 del trace['deckId'];traces[name]=trace
 if n<4:controls[arm]=dict(row=row,trace=trace)
 else:assert controls[arm]==dict(row=row,trace=trace),arm
 matches=re.findall(r'^\[gdg\] job='+re.escape(name)+r' gi=5 wt=(-?\d+) dg=(\S+) u=(\d+)$',stderr,re.M)
 assert matches==[(str(row['win_turn']),row['digest'],str(row['units']))]
 for p in paths:pins[str(p.relative_to(s))]=sha(p)
base=controls['base'];assert base['row']==dict(win_turn=5,digest='9fcae128b500cfb5',units=324355)
comparisons={arm:dict(work_change=x['row']['units']-base['row']['units'],work_change_pct=100*(x['row']['units']-base['row']['units'])/base['row']['units'],same_turn=x['row']['win_turn']==base['row']['win_turn'],same_digest=x['row']['digest']==base['row']['digest'],same_trace=x['trace']==base['trace'])for arm,x in controls.items()if arm!='base'}
counts={}
pattern=r'^\[cantrips-priority-census\] copy=([01]) trigger=([01]) calls=(\d+) raw=(\d+) context=(\d+) trigger_ready=(\d+) trigger_removed=(\d+) copy_removed=(\d+)$'
for c,t,*vals in re.findall(pattern,stderr,re.M):
 arm=arms[int(c)+2*int(t)];assert arm not in counts
 counts[arm]=dict(zip(('calls','raw','context','trigger_ready','trigger_removed','copy_removed'),map(int,vals)))
assert set(counts)==set(arms),counts
assert counts['base']['copy_removed']==counts['base']['trigger_removed']==0
assert counts['copy']['trigger_removed']==counts['trigger']['copy_removed']==0
census={j['name']:dict(decision_rows=0,contended_rows=0,units_sum=0,main2_units=0,dead_cross_units=0)for j in jobs}
raw='\n'.join(x for x in(s/'turn-census.tsv').read_text().splitlines()if not x.startswith('#'))
for row in csv.DictReader(io.StringIO(raw),delimiter='\t'):
 m=re.match(r'\[([^]]+)\]',row['board']);assert m and m[1]in census
 q=census[m[1]];q['decision_rows']+=1;q['contended_rows']+=int(row['contended']);q['units_sum']+=int(row['units']);q['main2_units']+=int(row['u_fs_main2']);q['dead_cross_units']+=int(row['u_dead_cross'])
for f in ('batch.rc','batch.stdout','batch.stderr','turn-census.tsv','STAGED.json'):pins[f]=sha(s/f)
receipt=dict(status='COMPLETE_BOUNDED_PRIORITY_DEVELOPMENT',all_checks_passed=False,source_tree=st['source_tree'],test_tree=st['test_tree'],physical_outcomes=8,independent_physical_games=1,rows=rows,comparisons=comparisons,provider_prune_counts=counts,counts_scope='Per process, each policy arm aggregates TWO repeat outcomes of the same physical game; context includes native stamp, so inactive base is not an opportunity estimate.',census=census,pins=pins,scope='Release bounded development only. All four repeated controls deterministic; baseline matches a162 exact WT/DG/work. No aggregate quality, isolated wall-time, final profile or adoption evidence. Actual removed counts apply only to encoded narrow guards.')
dest=s/'comparison.json';assert not dest.exists();dest.write_text(json.dumps(receipt,indent=2)+'\n');print(json.dumps({k:v for k,v in receipt.items()if k not in('pins','census')},indent=2))
