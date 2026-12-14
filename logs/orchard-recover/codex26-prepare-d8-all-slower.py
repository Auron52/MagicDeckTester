#!/usr/bin/env python3
"""Forward all-slower inventory. No engine execution; old searched-only files immutable."""
import argparse, collections, copy, hashlib, json
from pathlib import Path
S=Path('/workspaces/MagicDeckTester/build/scratch/claude-orchard')
W=Path('/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude')
Q=S/'codex25-validation-review'
SOURCES=('codex22-comparison-slower.json','codex22-tier-slower.json','codex22-census-slower.json')
OLD={'codex22-d8.json':'9f5d88b5753512a8883ae4a93a990d69d116ee8f3b2eb9ae14ef9765ae4a4092','codex22-d8-requirements.json':'e742ddac56ae9de8c801cf7a4eb5851174b7e7fc729dcb52982583f53778943a'}
PREFIX='codex26-d8-all-slower'
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def canonical(x): return json.dumps(x,sort_keys=True,separators=(',',':'))
def fingerprint(x): return hashlib.sha256(canonical(x).encode()).hexdigest()
def build():
    for n,h in OLD.items(): assert sha(S/n)==h,('Preserved searched-only artifact changed',n)
    audit=json.loads((Q/'coverage-audit.json').read_text())
    pooled={}; inventory=[]; apparatus={}; source_pins={}; counts=collections.Counter()
    allowed={'name','deck','profile','games','seed','depth','budget_ms','ignore_play_profile','weight','opponent_heads','starting_life','flags','game_index'}
    for filename in SOURCES:
        source_pins[filename]=sha(S/filename)
        rows=json.loads((S/filename).read_text())
        for index,row in enumerate(rows):
            j=copy.deepcopy(row['job']); assert not(set(j)-allowed),(filename,index,set(j)-allowed)
            assert row['old_turn']>0
            assert j.get('game_index',0)<=row['game_index']<j.get('game_index',0)+j['games']
            assert row['seed']==j['seed']+row['game_index']-j.get('game_index',0)
            profile=j['profile']; directory=str(Path(profile).parent)
            if directory not in apparatus:
                prof=json.loads((W/profile).read_text()); vp=json.loads((W/Path(profile).with_suffix('').with_suffix('.value.json')).read_text())['value_play']
                pins={n:p for n,p in audit['runtime_inputs'].items() if n=='src/cards/data/cards.json' or str(Path(n).parent)==directory}
                ap={'runtime_inputs':pins,'directory_presence':audit['runtime_directories'][directory],
                    'mulligan':prof['mulligan'],'embedded_keep_model_present':'keep_model' in prof,
                    'hand_score_threshold':prof['hand_score_threshold'],
                    'value_play':{k:v for k,v in vp.items() if k!='note'},
                    'attachment_policy':'base profile then presence-gated exhaustive keep/bottom, eval, value sidecars; no per-job overrides; existing table bottoming flag retained',
                    'independent_opening_overrides':{}}
                ap['fingerprint']=fingerprint(ap); apparatus[directory]=ap
            ap=apparatus[directory]; vp=ap['value_play']
            ignore=j.get('ignore_play_profile',False)
            if vp.get('enabled',False) and not ignore:
                assert 'depth' not in j; depth=vp['target_depth']; budget=j.get('budget_ms',vp['budget_ms'])
            else:
                depth=j.get('depth',5); budget=j.get('budget_ms',0 if 'depth' in j or 'budget_ms' in j else 20)
            assert bool(depth>0)==row['searched'],('Resolved depth mismatch',filename,index,depth)
            flags=j.get('flags',{})
            # Original LA class stays in the identity: do not pool d0 openings with
            # searched openings merely because both recovery jobs request depth 8.
            key={'deck':j['deck'],'profile':profile,'apparatus_fingerprint':ap['fingerprint'],
                 'effective_seed':row['seed'],'full_game_index':row['game_index'],
                 'format':{'opponent_heads':j.get('opponent_heads',1),'starting_life':j.get('starting_life',20),'max_turns':8},
                 'flags':flags,'original_opening_policy':{'lookahead_bottoming':depth>0,'independent_overrides':{}}}
            recovery={k:copy.deepcopy(v) for k,v in j.items() if k not in {'name','weight','games','seed','game_index','depth','budget_ms','ignore_play_profile'}}
            recovery.update(games=1,depth=8,budget_ms=0,ignore_play_profile=True,seed=row['seed'],game_index=row['game_index'])
            if not recovery.get('flags'): recovery.pop('flags',None)
            # Deliberately keep explicit/default format representation in the recovery
            # key too. Identical semantics may remain separate; unlike semantics never merge.
            pool_key=canonical({'strict_physical_key':key,'recovery_job':recovery})
            alias={'alias_id':filename+':'+str(index),'origin':filename,'origin_index':index,
                   **{k:row[k] for k in ('row','candidate','reference','old_turn','new_turn','searched')},
                   'original_job':j,'original_resolved_search':{'depth':depth,'budget_ms':budget,'ignore_play_profile':ignore,'lookahead_bottoming':depth>0},
                   'strict_physical_key':key,'physical_key_sha256':fingerprint(key),
                   'recovery_changes':{'depth':[depth,8],'budget_ms':[budget,0],'ignore_play_profile':[ignore,True],'derived_lookahead_bottoming':[depth>0,True]},
                   'retained_input_semantics':'exact flags, cards/deck/profile/all siblings and attachment policy, effective seed/full index, format/horizon, exhaustive keep/bottom table policy; no forced opening/mulligan overrides introduced'}
            inventory.append(alias); cell=pooled.setdefault(pool_key,{'job':recovery,'aliases':[],'strict_physical_key':key});cell['aliases'].append(alias)
            counts[filename]+=1;counts['searched' if row['searched'] else 'depth0']+=1
            if j.get('opponent_heads',1)==2: counts['2hg_aliases']+=1
    assert len(inventory)==264 and counts['depth0']==201 and counts['searched']==63
    jobs=[]; requirements={}
    for number,(_,cell) in enumerate(sorted(pooled.items())):
        j=cell['job'];deck='hinata' if 'Hinata' in j['deck'] else 'stuffy'
        name=f"d8all_{number:04d}_{deck}_s{j['seed']}_g{j['game_index']}";j['name']=name;jobs.append(j)
        for alias in cell['aliases']:alias['recovery_job']=name
        requirements[name]={'required_turn':min(a['old_turn'] for a in cell['aliases']),
             'strict_physical_key':cell['strict_physical_key'],'aliases':cell['aliases']}
    assert len({a['alias_id'] for a in inventory})==264
    # Full pre-dedup inventory and its mapping are material review evidence.
    manifest={'jobs':jobs}
    report={'status':'ALL_SLOWER_COVERED_NO_QUALITY_WAIVER','aliases':len(inventory),'proof_jobs':len(jobs),
         'counts':dict(counts),'source_sha256':source_pins,'preserved_searched_only_sha256':OLD,
         'apparatus':apparatus,'physical_key_fields':list(inventory[0]['strict_physical_key']),
         'deduplication':'Only equal strict physical key AND equal recovery job; retain original depth-derived LA class; minimum old_turn across genuine duplicates; every alias kept',
         'd0_la_change':'Frozen BatchRunner derives LA iff depth>0; no manifest LA toggle exists. Requested literal d8 necessarily changes d0 fallback LA false->true. Existing exhaustive bottoming/table policy retained. No opening hand forced.',
         'ignore_play_profile_scope':'ResolvePlaySettings selects requested depth/budget instead of enabled value_play settings; profile/keep/eval/value attachment and remaining arm semantics retained',
         'source_semantics':{'BatchRunner.cpp':'ParseJob lines1005-1049; profile loader452-490','MulliganProfile.h':'ResolvePlaySettings409-451'},
         'inventory':inventory}
    return {PREFIX+'.json':manifest,PREFIX+'-requirements.json':requirements,PREFIX+'-coverage.json':report}
def verify():
    expected=build()
    for n,data in expected.items(): assert json.loads((S/n).read_text())==data,('All-slower regenerated audit mismatch',n)
    return expected
if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--write',action='store_true');args=parser.parse_args()
    if args.write:
        for n,data in build().items():
            assert not(S/n).exists(),('Refuse overwrite',n)
            (S/n).write_text(json.dumps(data,indent=1)+'\n')
    data=verify();c=data[PREFIX+'-coverage.json'];print(json.dumps({k:c[k] for k in ('status','aliases','proof_jobs','counts')}));print('D8_ALL_SLOWER_PREPARATION_PASS; no engine launched')
