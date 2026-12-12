from pathlib import Path
import collections, json, re, subprocess, sys

root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
sys.path.insert(0,str(root/'scripts'))
import mana_inplay as mi

meta=json.loads((s/'quality614-final-meta.json').read_text())
assert meta['status']=='COMPLETE' and meta['all_jobs_complete'] and meta['last_resume_engine_exit']==0
manifest=json.loads((s/'quality614.json').read_text());jobs=manifest['jobs']
rows={m['job']:m.groupdict() for line in (s/'quality614-final.out').read_text().splitlines() if (m:=mi.JOBLINE.match(line.strip()))}
assert len(rows)==1800 and sum(int(v['played']) for v in rows.values())==18000
stats={}
fd=[]
for line in (s/'quality614-final.err').read_text().splitlines():
    if m:=mi.LINE.match(line.strip()):
        fields=mi.parse_kv(m.group(1));key=(fields['job'],int(fields['ggi']))
        assert key not in stats,key
        stats[key]=fields
    if '[fd-diverge]' in line:fd.append(dict(re.findall(r'(\w+)=(\S+)',line)))
assert all(mi.complete_job(j,stats,rows) for j in jobs)
assert len(stats)==18000 and all(j.get('max_turns',8)==8 for j in jobs)
groups=collections.defaultdict(lambda:collections.defaultdict(dict))
def read_wins(p):return {int(a[0]):(int(a[1]),a[2]) for l in p.read_text().splitlines() if len(a:=l.split())==3}
def read_units(p):return {int(a[0]):int(a[1]) for l in p.read_text().splitlines() if len(a:=l.split())==2}
for j in jobs:
    name=j['name'];arm,rest=name.split('__',1);group=rest.rsplit('_c',1)[0]
    ws=read_wins(s/'quality614-final-wins'/(name+'.wins'))
    us=read_units(s/'quality614-final-wins'/(name+'.units'))
    assert set(ws)==set(us)==set(range(j['game_index'],j['game_index']+j['games']))
    assert sum(us.values())==int(rows[name]['units'])
    for gi,(wt,digest) in ws.items():
        assert gi not in groups[group][arm]
        f=stats[(name,gi)];assert int(f['wt'])==wt
        groups[group][arm][gi]=dict(wt=wt,digest=digest,units=us[gi],fp=f['fp'],cpu_ns=int(f['game_ns']),paid=sum(int(f[site].split('/')[1]) for site in ['gate','consider']))
score=lambda w:w if w>0 else 9
def compare(a,b):
    assert set(a)==set(b) and len(a)==1000
    counts=dict(earlier=0,recovered=0,later=0,lost=0,same_turn_changed_final_fingerprint=0,same_turn_changed_play_digest=0)
    changes=[]
    for gi,o in a.items():
        n=b[gi]
        if o['wt']==n['wt']:
            counts['same_turn_changed_final_fingerprint']+=o['fp']!=n['fp']
            counts['same_turn_changed_play_digest']+=o['digest']!=n['digest']
            continue
        kind='recovered' if o['wt']<=0<n['wt'] else 'lost' if n['wt']<=0<o['wt'] else 'earlier' if n['wt']<o['wt'] else 'later'
        counts[kind]+=1;changes.append(dict(gi=gi,seed=gi,kind=kind,old=o,new=n))
    return dict(games=1000,old_mean=sum(score(v['wt']) for v in a.values())/1000,new_mean=sum(score(v['wt']) for v in b.values())/1000,counts=counts,changes=changes)
results={}
for group,arms in groups.items():
    assert set(arms)=={'old','A_native','A_full'} and all(len(v)==1000 for v in arms.values())
    results[group]=dict(arms={arm:dict(games=1000,mean=sum(score(v['wt']) for v in g.values())/1000,units=sum(v['units'] for v in g.values()),cpu_s=sum(v['cpu_ns'] for v in g.values())/1e9) for arm,g in arms.items()},A_native_vs_old=compare(arms['old'],arms['A_native']),A_full_vs_old=compare(arms['old'],arms['A_full']),A_full_vs_A_native=compare(arms['A_native'],arms['A_full']))
assert len(results)==6
controls=[]
base=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inplay/whole553-refresh69-i79/wins')
for deck in ['Gods','UnpredictableCyclone']:
    for arm,prior in [('old','off'),('A_native','augnative')]:
        ws=read_wins(base/(deck+'-'+prior+'.wins'));us=read_units(base/(deck+'-'+prior+'.units'))
        now=groups[deck+'_reused_standard'][arm]
        changes=[dict(gi=gi,old_wt=ws[gi][0],new_wt=now[gi]['wt'],old_digest=ws[gi][1],new_digest=now[gi]['digest'],old_units=us[gi],new_units=now[gi]['units']) for gi in ws if ws[gi]!=(now[gi]['wt'],now[gi]['digest']) or us[gi]!=now[gi]['units']]
        controls.append(dict(deck=deck,arm=arm,games=1000,all_outcomes_work_exact=not changes,changes=changes))
# The standard tool supplies the order-balanced reading, separately by cohort/deck.
for group in groups:
    for attempt,stdout in [(0,s/'quality614.out'),(1,s/'quality630/batch.out')]:
        js=[j for j in jobs if j['name'].split('__',1)[1].rsplit('_c',1)[0]==group and meta['attempt_owners'][j['name']]==attempt]
        if not js:continue
        p=s/('quality614-'+group+'-attempt'+str(attempt)+'.json');p.write_text(json.dumps(dict(same_seed_inflight=0,jobs=js),indent=2)+'\n')
        for label,base_arm,other in [('old','old','A_native,A_full'),('native','A_native','A_full')]:
            with (s/('quality614-'+group+'-attempt'+str(attempt)+'-wall-'+label+'.txt')).open('w') as out:
                subprocess.run(['python3',str(root/'scripts/ab_wall.py'),str(p),str(stdout),'--base',base_arm,'--arms',other],stdout=out,check=True)
out=dict(status='COMPLETE',scope=meta,concurrency_context=json.loads((s/'quality614-context.json').read_text()),jobs=1800,games=18000,results=results,reused_controls_against_whole553=controls,forecast_execution_divergences=fd,adoption=False,notes='All later/lost outcomes remain explicit. A_full is a forecast-policy alternative, not a proof of completeness. CPU totals above are descriptive; read the separate standard order-balanced reports with the co-run context for comparisons.')
(s/'quality614-result.json').write_text(json.dumps(out,indent=2)+'\n')
(s/'quality614-all-games.json').write_text(json.dumps({g:{a:{str(gi):v for gi,v in b.items()} for a,b in arms.items()} for g,arms in groups.items()},indent=2)+'\n')
print(json.dumps({g:{a:v['mean'] for a,v in r['arms'].items()} for g,r in results.items()},indent=2))
print('complete18k; FD observations',len(fd),'reused control changes',sum(len(v['changes']) for v in controls))
