import collections
import json
from pathlib import Path
import re
import subprocess

ROOT=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-candidate-combined')
REVIEW=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
OUT=ROOT/'build/scratch/mana-proto-a/candidate-combined/gods-cpu-profile-20261216'
FULL=REVIEW/'logs/mana-proto-a/bpcomp1057-depth-guard/full-candidate-combined-1536000-complete/batch.out'
meta=json.loads((OUT/'meta.json').read_text())
assert all(meta['passes'][a]['exit']==0 for a in ('old','trial'))
pat=re.compile(r'^(\S+): played=(\d+) avg=([\d.]+) digest=([0-9a-f]+) ms=(\d+) units=(\d+) cpu=(\d+)')
def jobs(path):
    out={}
    for line in path.open():
        m=pat.match(line)
        if m:out[m[1]]={'played':int(m[2]),'avg':float(m[3]),'digest':m[4],
                          'ms':int(m[5]),'units':int(m[6]),'cpu':int(m[7])}
    return out
published=jobs(FULL)
rows={}
for arm in ('old','trial'):
    run=(OUT/f'{arm}.out').read_text()
    assert '=== BATCH done (20 jobs, 200 games) ===' in run
    r=jobs(OUT/f'{arm}.out')
    assert len(r)==20
    for k,v in r.items():
        assert k in published
        assert all(v[x]==published[k][x] for x in ('played','avg','digest','units')),(k,v,published[k])
    rows[arm]={'cpu_ms':sum(v['cpu'] for v in r.values()),'units':sum(v['units'] for v in r.values()),
               'games':sum(v['played'] for v in r.values())}

def symbols(arm):
    p=subprocess.run(['perf','report','--stdio','--no-children','--sort','symbol','--no-call-graph',
                      '--field-separator=|','-i',str(OUT/f'perf-{arm}.data')],cwd=ROOT,
                     capture_output=True,text=True,check=True)
    m=re.search(r"# Samples: (\d+)K of event 'cycles:Pu'",p.stdout)
    cnt=re.search(r'# Event count \(approx\.\): (\d+)',p.stdout)
    lost=re.search(r'# Total Lost Samples: (\d+)',p.stdout)
    assert m and cnt and lost and int(lost[1])==0
    total=int(cnt[1])
    sym=collections.Counter()
    for line in p.stdout.splitlines():
        z=re.match(r'^\s*(\d+(?:\.\d+)?)%\s*\|\[\.\]\s*(.*)',line)
        if not z:continue
        name=z[2].strip().split(' [clone ')[0]
        sym[name]+=float(z[1])/100*total
    return {'samples_k':int(m[1]),'lost':int(lost[1]),'event_cycles':total},sym
metrics={}; syms={}
for arm in ('old','trial'):
    metrics[arm],syms[arm]=symbols(arm)
base=metrics['old']['event_cycles']
delta=[(100*(syms['trial'][s]-syms['old'][s])/base,s,100*syms['old'][s]/base,
        100*syms['trial'][s]/base) for s in set(syms['old'])|set(syms['trial'])]
delta.sort(reverse=True)
report={'status':'COMPLETE','rows':rows,'perf':metrics,
        'trial_old_cpu_ratio':rows['trial']['cpu_ms']/rows['old']['cpu_ms'],
        'trial_old_units_ratio':rows['trial']['units']/rows['old']['units'],
        'trial_old_cycles_ratio':metrics['trial']['event_cycles']/base,
        'top_added_cycle_points':[{'name':s,'delta_pct_of_old_total':round(d,3),
                                   'old_pct_of_old_total':round(o,3),'trial_pct_of_old_total':round(t,3)}
                                  for d,s,o,t in delta[:30]]}
(OUT/'result.json').write_text(json.dumps(report,indent=2)+'\n')
print('rows',rows,'perf',metrics,'ratios',report['trial_old_cpu_ratio'],report['trial_old_cycles_ratio'])
for x in report['top_added_cycle_points'][:20]:print(x['delta_pct_of_old_total'],x['name'][:110])
