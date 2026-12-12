"""Analyze the complete frozen 142-job run; never promote unfinished jobs."""
from pathlib import Path
import contextlib, json, re, sys

root = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
scratch = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inplay/whole553-refresh69-i79')
dest = root/'logs/mana-proto-a/inplay/whole553-refresh69-i79'
sys.path.insert(0,str(root/'scripts'))
import mana_inplay as mi

assert (scratch/'DONE').read_text().strip() == 'rc=0'
run = json.loads((scratch/'manifest.run.json').read_text())['jobs']
main = json.loads((scratch/'manifest.json').read_text())['jobs']
games, lines = mi.read_results(str(scratch))
missing = [j['name'] for j in run if not mi.complete_job(j,games,lines)]
assert not missing, 'Incomplete jobs: '+','.join(missing)
assert len(run) == 142 and sum(j['games'] for j in run) == 142000
assert len(main) == 138
by_job = {j['name']:{gi:g for (jn,gi),g in games.items() if jn == j['name']} for j in run}

def pair(a,b):
    old,new = by_job[a],by_job[b]
    assert set(old) == set(new) and len(old) == 1000
    changes=[]
    counts=dict(earlier=0,recovered=0,later=0,lost=0,changed_play=0)
    def score(w): return w if w > 0 else 9
    delta=0
    cpu_partitions={}
    for gi,o in old.items():
        n=new[gi];ow,nw=int(o['wt']),int(n['wt'])
        delta+=score(nw)-score(ow)
        paid=sum(int(n[site].split('/')[1]) for site in ('gate','consider'))
        same=(ow,o['fp'])==(nw,n['fp'])
        category=('same_win_and_final_fingerprint_' + ('zero_paid_asks' if paid==0 else 'positive_paid_asks')) if same else 'changed_win_or_final_fingerprint'
        part=cpu_partitions.setdefault(category,dict(games=0,old_cpu_s=0,new_cpu_s=0,A_paid_asks=0))
        part['games']+=1
        part['old_cpu_s']+=int(o['game_ns'])/1e9
        part['new_cpu_s']+=int(n['game_ns'])/1e9
        part['A_paid_asks']+=paid
        if (ow,o['fp']) != (nw,n['fp']):counts['changed_play']+=1
        if ow == nw:continue
        kind='recovered' if ow <= 0 < nw else 'lost' if nw <= 0 < ow else 'earlier' if nw < ow else 'later'
        counts[kind]+=1
        changes.append(dict(gi=gi,kind=kind,old_wt=ow,new_wt=nw,old_fp=o['fp'],new_fp=n['fp']))
    old_cpu=sum(int(g['game_ns']) for g in old.values())/1e9
    new_cpu=sum(int(g['game_ns']) for g in new.values())/1e9
    return dict(old_job=a,new_job=b,games=1000,old_mean=sum(score(int(g['wt'])) for g in old.values())/1000,
                new_mean=sum(score(int(g['wt'])) for g in new.values())/1000,turn_delta_sum=delta,
                old_cpu_s=old_cpu,new_cpu_s=new_cpu,cpu_ratio=new_cpu/old_cpu,
                old_units=int(lines[a]['units']),new_units=int(lines[b]['units']),counts=counts,changes=changes,cpu_partitions=cpu_partitions)

decks={}
for i in range(0,len(main),2):
    a,b=main[i:i+2];assert a['deck']==b['deck']
    decks[a['deck']]=pair(a['name'],b['name'])
assert len(decks)==69
policy={}
for name in ('AccomplishedAlchemist','EldraziDisplacerFlicker'):
    policy[name]={label:pair(name+'-'+a,name+'-'+b) for label,a,b in (
        ('old_hold_vs_old','off','offhold'),('A_hold_vs_A','augnative','augnativehold'),
        ('A_hold_vs_old_hold','offhold','augnativehold'),('combined_vs_original','off','augnativehold'))}
summary=dict(decks=69,paired_games=69000,deck_means_better=sum(v['turn_delta_sum']<0 for v in decks.values()),
             deck_means_equal=sum(v['turn_delta_sum']==0 for v in decks.values()),deck_means_worse=sum(v['turn_delta_sum']>0 for v in decks.values()),
             counts={k:sum(v['counts'][k] for v in decks.values()) for k in next(iter(decks.values()))['counts']},
             old_cpu_s=sum(v['old_cpu_s'] for v in decks.values()),new_cpu_s=sum(v['new_cpu_s'] for v in decks.values()))
summary['cpu_ratio']=summary['new_cpu_s']/summary['old_cpu_s']
summary['cpu_partitions']={}
for v in decks.values():
    for key,part in v['cpu_partitions'].items():
        total=summary['cpu_partitions'].setdefault(key,{field:0 for field in part})
        for field,value in part.items(): total[field]+=value
summary['cpu_partition_scope']='Outcome/final-state grouping only, not equality of complete action traces or a proof of strategic usefulness. Paid asks include explored nodes; zero paid asks does not exclude extra ordinary-paid selections exposed by the widened walk.'
# The original payment arm should retain the prior cohort exactly; measure it.
old_scratch=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inplay/whole476-fresh69-i73')
old_games,old_lines=mi.read_results(str(old_scratch))
old_main=json.loads((old_scratch/'manifest.json').read_text())['jobs']
assert old_main==main
source_control_changes=[]
for j in main:
    if not j['name'].endswith('-off'):continue
    name=j['name']
    for gi in range(j['game_index'],j['game_index']+j['games']):
        old_game,new_game=old_games[(name,gi)],games[(name,gi)]
        if (old_game['wt'],old_game['fp'])!=(new_game['wt'],new_game['fp']):
            source_control_changes.append({'job':name,'gi':gi,'old_wt':old_game['wt'],'new_wt':new_game['wt'],'old_fp':old_game['fp'],'new_fp':new_game['fp']})
    if (old_lines[name]['digest'],old_lines[name]['units'])!=(lines[name]['digest'],lines[name]['units']):
        source_control_changes.append({'job':name,'old_digest':old_lines[name]['digest'],'new_digest':lines[name]['digest'],'old_units':old_lines[name]['units'],'new_units':lines[name]['units']})
for j in main:
    if not j['name'].endswith('-off'): continue
    for suffix in ('wins','units'):
        assert (old_scratch/'wins'/(j['name']+'.'+suffix)).read_bytes()==(scratch/'wins'/(j['name']+'.'+suffix)).read_bytes(),(j['name'],suffix)
summary['original_arm_all_69_per_game_wins_and_unit_files_exact']=True
summary['original_arm_source_refresh_changes']=source_control_changes
summary['original_arm_source_refresh_all_69000_exact']=not source_control_changes
# Preserve forecast/execution disagreements independently of the quality means.
# The engine prints gi relative to each job here; retain that printed value and seed.
fd=[]
for line in (scratch/'batch.err').read_text().splitlines():
    if '[fd-diverge]' not in line: continue
    fields=dict(re.findall(r'(\w+)=(\S+)',line))
    assert fields.get('job') in by_job, line
    fd.append(dict(fields,raw=line))
summary['forecast_execution_divergences']=len(fd)
summary['forecast_execution_divergences_by_job']={name:sum(v['job']==name for v in fd) for name in sorted({v['job'] for v in fd})}
scope=json.loads((scratch/'scope.json').read_text())
scope.update(status='COMPLETE',all_jobs_complete=True,jobs=142,games=142000)
result=dict(scope=scope,summary=summary,by_deck=decks,holding_policy=policy,forecast_execution_divergences=fd,
            interpretation='Controlled refresh of whole476 held-out block; not a new independent holdout. Per-deck quality and every individual loss remain visible. No adoption.')
dest.mkdir(exist_ok=True)
(dest/'results.json').write_text(json.dumps(result,indent=2)+'\n')
(root/'logs/mana-proto-a/whole553-final.json').write_text(json.dumps(result,indent=2)+'\n')
(dest/'scope.json').write_text(json.dumps(scope,indent=2)+'\n')

# Reuse the established complete-job-only report with this manifest's explicit flags.
mi.ARM_FLAGS={j['name'].rsplit('-',1)[1]:j['flags'] for j in main}
sys.argv=['mana_inplay.py','--name',scratch.name,'--games','1000','--decks','ledger','--gi0','1060000',
          '--arms','off,augnative','--report-only','--bin',scope['binary']]
with (scratch/'quality-report.out').open('w') as out,contextlib.redirect_stdout(out):mi.main()
print(json.dumps(summary,indent=2))
