#!/usr/bin/env python3
"""Strict comparison of complete, separately attributable census processes."""
import json, re
from pathlib import Path
S=Path('/workspaces/MagicDeckTester/build/scratch/claude-orchard')
C=S/'codex26-census-r2'
assert 'DONE rc=0' in (S/'codex26-census-r2.status').read_text()
results={}
for part in json.loads((S/'codex22-census-partitions.json').read_text()):
    deck,arm=part['deck'],part['arm']
    d=C/(deck+'-'+arm)
    jobs=json.loads(Path(part['manifest']).read_text())['jobs']
    out=(d/'out.txt').read_text()
    err=(d/'err.txt').read_text()
    units=re.findall(r'\bunits_total=(\d+)',err)
    bf=re.findall(r'bf_census decisions=(\d+) candidates=(\d+) mean_width=([\d.]+) max_width=(\d+)',err)
    assert len(units)==len(bf)==1,(d,'missing/duplicate census footer')
    rows={}
    for job in jobs:
        assert job['games']==1
        name=job['name']
        entries=[tuple(map(int,line.split()[:2])) for line in (d/'w'/(name+'.wins')).read_text().splitlines() if line.strip()]
        assert len(entries)==1 and entries[0][0]==job.get('game_index',0),(d,name,'missing/duplicate game')
        matches=re.findall(r'^'+re.escape(name)+r': played=1 avg=[\d.-]+ digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)$',out,re.M)
        assert len(matches)==1,(d,name,'missing/duplicate result')
        key=name.rsplit('__',1)[0]
        assert key not in rows
        digest,ms,work,cpu=matches[0]
        rows[key]={'turn':entries[0][1],'units':int(work),'digest':digest,'job':job}
    assert len(rows)==part['games']
    fold_receipts=[line for line in err.splitlines() if line.startswith('[orchard-')]
    results[(deck,arm)]={'fold_receipts':fold_receipts,'units':int(units[0]),'decisions':int(bf[0][0]),'candidates':int(bf[0][1]),'max_width':int(bf[0][3]),'rows':rows}
(C/'fold-receipts.json').write_text(json.dumps({deck+'-'+arm:record['fold_receipts'] for (deck,arm),record in results.items()},indent=1)+'\n')
summary=[]
slower=[]
for deck in ['hinata','stuffy']:
    for candidate,reference in [('base','old'),('nr','old'),('ns','old'),('base','nr'),('base','ns'),('ns','nr')]:
        new,old=results[(deck,candidate)],results[(deck,reference)]
        assert new['rows'].keys()==old['rows'].keys()
        losses=gains=turns=0
        for key,n in new['rows'].items():
            o=old['rows'][key]
            j=n['job']
            cap=j.get('max_turns',8)+1
            delta=(n['turn'] if n['turn']>0 else cap)-(o['turn'] if o['turn']>0 else cap)
            losses+=delta>0
            gains+=delta<0
            turns+=delta
            if delta>0:
                slower.append({'row':key,'candidate':candidate,'reference':reference,'game_index':j.get('game_index',0),'seed':j['seed'],'old_turn':o['turn'],'new_turn':n['turn'],'searched':True,'job':j})
        report={'deck':deck,'candidate':candidate,'reference':reference,'games':len(new['rows']),'slower':losses,'faster':gains,'net':losses-gains,'turns':turns}
        for field in ['units','decisions','candidates','max_width']:
            report[field+'_candidate']=new[field]
            report[field+'_reference']=old[field]
            report[field+'_delta']=new[field]-old[field]
        summary.append(report)
        print(deck,candidate+'-'+reference,'games',report['games'],'net',report['net'],'turns',turns,'units',report['units_delta'],'decisions',report['decisions_delta'],'candidates',report['candidates_delta'])
(S/'codex22-census-comparison.json').write_text(json.dumps(summary,indent=1)+'\n')
(S/'codex22-census-slower.json').write_text(json.dumps(slower,indent=1)+'\n')
