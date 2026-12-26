"""Qualify the completed immutable cost experiment; never runs the engine."""
import hashlib,json,re,statistics
from pathlib import Path
p=Path('/workspaces/MagicDeckTester');o=Path(__file__).resolve().parent
s=p/'build/runs/cantrips-baseline-followup-20261222-codex'
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
st=json.loads((s/'STAGED.json').read_text())
started=json.loads((o/'baseline-cost.STARTED.json').read_text())
for rel,h in st['pins'].items():assert sha(s/rel)==h,rel
for rel,h in started['support_script_pins'].items():
    assert sha(p/'.claude/worktrees/cantrips-convergence-20261222-codex'/rel)==h,rel
assert (s/'cost.rc').read_text().strip()=='0'
assert (o/'baseline-cost.wrapper.rc').read_text().strip()=='0'
exit_receipt=json.loads((o/'baseline-cost.normal-process-exit.json').read_text())
assert exit_receipt['normal_exit_code']==0,exit_receipt
d=s/'logs/analyze/Cantrips/cost_diag'
jobs=json.loads((d/'manifest.json').read_text())['jobs']
assert len(jobs)==2
for job,on in zip(jobs,(False,True)):
    assert job['games']==200 and job['seed']==97000001 and job['weight']==0
    assert job['flags']=={'MTG_COST_REFRAME':on}
assert {k:v for k,v in jobs[0].items()if k not in ('name','flags')}=={k:v for k,v in jobs[1].items()if k not in ('name','flags')}
text=(d/'batch.out').read_text();err=(d/'batch.err').read_text()
assert '=== BATCH done 'in text
summary={}
for name,n,avg,digest,ms,units in re.findall(r'^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+)',text,re.M):
    assert name not in summary
    summary[name]=dict(played=int(n),average=float(avg),digest=digest,thread_wall_ms=int(ms),units=int(units))
assert set(summary)=={j['name']for j in jobs}
rows={};pins={}
for job in jobs:
    name=job['name'];bygi={};work={}
    for ext,dest in [('wins',bygi),('units',work)]:
        f=d/'wins'/(name+'.'+ext);pins[str(f.relative_to(s))]=sha(f)
        for line in f.read_text().splitlines():
            if not line.strip()or line.startswith('#'):continue
            parts=line.split();gi=int(parts[0]);assert gi not in dest
            if ext=='wins':
                assert len(parts)==3
                wt=int(parts[1]);assert 1<=wt<=8 or wt==-1
                dest[gi]=dict(turn=wt,score=wt if wt>0 else 9,digest=parts[2])
            else:assert len(parts)==2;dest[gi]=int(parts[1])
    assert set(bygi)==set(work)==set(range(200))
    actual={int(gi):(int(wt),dg,int(u))for gi,wt,dg,u in re.findall(r'^\[gdg\] job='+re.escape(name)+r' gi=(\d+) wt=(-?\d+) dg=(\S+) u=(\d+)$',err,re.M)}
    assert len(actual)==200
    for gi,row in bygi.items():
        assert actual[gi]==(row['turn'],row['digest'],work[gi])
        row['units']=work[gi]
    q=summary[name];assert q['played']==200 and sum(work.values())==q['units']
    assert abs(statistics.mean(r['score']for r in bygi.values())-q['average'])<=0.000051
    assert re.search(r'^\[play\] '+re.escape(name)+r' depth=5 budget=20ms ',err,re.M)
    rows[name]=bygi
base,on=(rows[j['name']]for j in jobs)
changes=[dict(game_index=gi,physical_seed=97000001+gi,base=base[gi],reframe=on[gi])for gi in base if base[gi]!=on[gi]]
delta=[on[gi]['score']-base[gi]['score']for gi in base]
result=json.loads((s/'cost.result.json').read_text())
assert abs(result['avg_base']-statistics.mean(r['score']for r in base.values()))<=0.000051
assert abs(result['avg_reframe']-statistics.mean(r['score']for r in on.values()))<=0.000051
for rel in ['STAGED.json','cost.rc','cost.result.json','cost.stdout','cost.stderr','logs/analyze/Cantrips/cost_diag/manifest.json','logs/analyze/Cantrips/cost_diag/batch.out','logs/analyze/Cantrips/cost_diag/batch.err']:
    pins[rel]=sha(s/rel)
receipt=dict(status='COMPLETE_BASELINE_COST_REPORT_ONLY',source_tree=st['source_tree'],test_tree=st['test_tree'],normal_process_exit=exit_receipt,physical_outcomes=400,pairs=200,summary=summary,mean_turn_delta=statistics.mean(delta),reframe_slower=sum(x>0 for x in delta),reframe_faster=sum(x<0 for x in delta),digest_changes=sum(on[i]['digest']!=base[i]['digest']for i in base),work_changes=sum(on[i]['units']!=base[i]['units']for i in base),changed_games=changes,diagnostic=result,pins=pins,scope='Immutable old baseline, all four Cantrips prunes OFF. Same-batch PLAY cost reframe comparison only; not final candidate/profile/adoption or Hinata cost gate.')
dest=o/'baseline-cost.qualified.json';assert not dest.exists()
dest.write_text(json.dumps(receipt,indent=2)+'\n')
print(json.dumps({k:v for k,v in receipt.items()if k not in ('changed_games','pins')},indent=2))
