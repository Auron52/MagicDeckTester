"""Independent forward proof coverage audit against all three raw slower lists."""
import collections, hashlib, json
from pathlib import Path
S=Path('/workspaces/MagicDeckTester/build/scratch/claude-orchard')
P='codex26-d8-all-slower'
jobs=json.loads((S/(P+'.json')).read_text())['jobs'];jobs={j['name']:j for j in jobs}
req=json.loads((S/(P+'-requirements.json')).read_text());assert jobs.keys()==req.keys()
raw={}
for f in ('codex22-comparison-slower.json','codex22-tier-slower.json','codex22-census-slower.json'):
    for i,r in enumerate(json.loads((S/f).read_text())):raw[f+':'+str(i)]=r
seen=set();mapping=[];groups=collections.Counter();duplicates=[]
for name,cell in req.items():
    j=jobs[name];assert j['games']==1 and j['depth']==8 and j['budget_ms']==0 and j['ignore_play_profile'] is True
    assert cell['required_turn']==min(a['old_turn'] for a in cell['aliases'])>0
    keys=[]
    for a in cell['aliases']:
        aid=a['alias_id'];assert aid not in seen;seen.add(aid);r=raw[aid];old=r['job']
        assert a['original_job']==old
        for k in ('row','candidate','reference','old_turn','new_turn','searched'):assert a[k]==r[k]
        assert j['seed']==r['seed'] and j['game_index']==r['game_index']
        assert j['seed']==old['seed']+j['game_index']-old.get('game_index',0)
        # All compared inputs are byte-equal except explicitly requested search,
        # single-game chunk geometry and scheduler-only name/weight.
        dropped={'name','weight','games','seed','game_index','depth','budget_ms','ignore_play_profile'}
        x={k:v for k,v in old.items() if k not in dropped and not(k=='flags' and not v)}
        y={k:v for k,v in j.items() if k not in dropped and not(k=='flags' and not v)}
        assert x==y,(aid,'Unrequested semantic change',x,y)
        key=a['strict_physical_key'];keys.append(key)
        assert key['format']=={'opponent_heads':old.get('opponent_heads',1),'starting_life':old.get('starting_life',20),'max_turns':8}
        assert key['original_opening_policy']['lookahead_bottoming']==r['searched']
        assert key['flags']==old.get('flags',{}) and key['full_game_index']==r['game_index'] and key['effective_seed']==r['seed']
        groups[(r['candidate'],'2hg' if old.get('opponent_heads',1)==2 else 'searched' if r['searched'] else 'd0')]+=1
        mapping.append({'alias_id':aid,'proof':name,'old_target':r['old_turn'],'strict_physical_key':key,'original_search':a['original_resolved_search']})
    assert all(k==keys[0] for k in keys),'Opening/format/apparatus merge'
    if len(cell['aliases'])>1:duplicates.append({'proof':name,'aliases':[a['alias_id'] for a in cell['aliases']],'old_targets':[a['old_turn'] for a in cell['aliases']],'required_turn':cell['required_turn']})
assert seen==raw.keys() and len(seen)==264 and len(jobs)==246
summary={'status':'INDEPENDENT_ALL_264_ALIAS_INPUT_SEMANTICS_AND_MIN_TARGET_PASS_NO_ENGINE_LAUNCHED','proofs':len(jobs),'aliases':len(seen),'duplicate_groups':duplicates,'candidate_format_counts':{str(k):v for k,v in groups.items()},'mapping':mapping}
(S/(P+'-independent-audit.json')).write_text(json.dumps(summary,indent=1)+'\n')
print(json.dumps({k:summary[k] for k in ('status','proofs','aliases','candidate_format_counts')}))
