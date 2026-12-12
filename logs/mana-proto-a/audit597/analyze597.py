from pathlib import Path
import collections,importlib.util,json,re
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');out=s/'conv597'
spec=importlib.util.spec_from_file_location('conv',s/'conv.py');conv=importlib.util.module_from_spec(spec);spec.loader.exec_module(conv)
assert (out/'DONE').read_text().strip()=='rc=0'
jobs=json.loads((out/'manifest.json').read_text())['jobs'];byname={j['name']:j for j in jobs}
finished={}
for line in (out/'run.out').read_text().splitlines():
 m=re.match(r'(\S+): played=(\d+) ',line)
 if m:finished[m[1]]=int(m[2])
assert set(finished)==set(byname) and all(finished[n]==j['games'] for n,j in byname.items())
assert len(jobs)==140 and sum(finished.values())==1126
cnt=collections.defaultdict(collections.Counter);played=collections.Counter()
for n,k in finished.items():played[n.split('__')[0]]+=k
for line in (out/'run.err').open():
 m=conv.COUNTER.match(line)
 if m and m['job'] in finished:cnt[m['job'].split('__')[0]][m['cls']]+=1
arms=['off','augideal'];decks=sorted({n.split('@')[0] for n in played});bydeck={}
for d in decks:
 bydeck[d]={}
 for arm in arms:
  k=f'{d}@{arm}';c=cnt[k];bydeck[d][arm]={'played':played[k],'selected_issues':{x:v for x,v in c.items() if x in conv.ISSUE},'all_classes':dict(c)}
alltot={a:dict(sum((cnt[f'{d}@{a}'] for d in decks),collections.Counter())) for a in arms}
selected={a:{x:v for x,v in c.items() if x in conv.ISSUE} for a,c in alltot.items()}
old=json.loads((s/'conv552/result.json').read_text())
result=dict(json.loads((out/'scope.json').read_text()),status='COMPLETE',engine_exit=0,all_jobs_complete=True,jobs=len(jobs),games=sum(finished.values()),decks=len(decks),no_observed_selected_issue={a:sum(not v[a]['selected_issues'] for v in bydeck.values()) for a in arms},selected_totals=selected,all_class_totals=alltot,by_deck=bydeck,comparison_to_conv552={'all_class_totals_exact':alltot==old['all_class_totals'],'every_per_deck_count_exact':bydeck==old['by_deck']})
text=(out/'run.err').read_text()
result['board_cache_mismatches']=text.count('BOARD-CHECK MISMATCH')
result['enabler_cache_mismatches']=text.count('ENABLER-CHECK MISMATCH')
if result['board_cache_mismatches'] or result['enabler_cache_mismatches']: result['status']='COMPLETE_WITH_CACHE_MISMATCHES'
(out/'result.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({k:v for k,v in result.items() if k not in ['by_deck','all_class_totals']},indent=2))

assert result['board_cache_mismatches']==0 and result['enabler_cache_mismatches']==0,'cache audit failed'
