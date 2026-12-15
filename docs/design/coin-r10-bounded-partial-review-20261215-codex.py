"""Independent streaming audit of six complete R10 bounded scalar games.
No full65536 viewer-menu, quality, tiebreak, GT or generation authorization.
"""
import datetime,hashlib,importlib.util,json
from pathlib import Path
P=Path('/workspaces/MagicDeckTester');O=P/'logs/Coin_Flip_generation/r10-bounded-runtime-invariants-20261215'
r=json.loads((O/'receipt.json').read_text())
assert r['stage']=='FAILED_PRESERVED_NO_AUTO_RETRY' and r['guard_fired']
assert r['committed_bytes']<2*1024**3 and r['host_available_bytes']>4*1024**3
assert r['viewer_replay_valve_positions']==8192 and r['default_65536_viewer_gate_pass'] is False
assert O.is_symlink() and O.resolve()==Path(r['physical_output']).resolve()
for path,digest in r['pins'].items():
 with Path(path).open('rb') as f:assert hashlib.file_digest(f,'sha256').hexdigest()==digest,path
spec=importlib.util.spec_from_file_location('bounded_scalar_check',P/'.claude/worktrees/coin-forward-readiness-codex/scripts/play_invariants.py')
check=importlib.util.module_from_spec(spec);spec.loader.exec_module(check)
games=json.loads((O/'worker-results.json').read_text())
expected=[(7001,0),(7002,1),(7003,2),(7004,3),(8001,0),(8002,1)]
assert [(g['seed'],g['gi']) for g in games]==expected
assert len(games)==6 and not any(g['flags'] for g in games)
index={key:g for key,g in zip(expected,games)}
state={key:{'decisions':0,'terminal':0,'original':[],'samples':[]} for key in expected}
for line in (O/'protocol.jsonl').open():
 row=json.loads(line);key=(row['current_seed'],row['current_gi'])
 if key not in index:continue
 st=state[key];game=index[key]
 kind,obj,raw=check.extract(row['stdout'])
 assert row['prefix_length']==len(row['choices'])
 if row['transport']=='stateless-independent-recheck':
  assert row['rc']==70 and kind=='decision'
  st['samples'].append((row['choices'],raw))
 elif row['transport']=='interactive-scalar':
  if kind=='decision':
   assert row['rc']==70
   if st['decisions'] in {0,game['decisions']//2,game['decisions']-1}:st['original'].append((row['choices'],raw))
   st['decisions']+=1
  else:
   assert kind=='result' and row['rc']==0 and obj==game['result']
   st['terminal']+=1
 else:raise AssertionError(row['transport'])
reviewed=[]
for key in expected:
 st=state[key];game=index[key]
 assert st['decisions']==game['decisions'] and st['terminal']==1
 assert len(st['samples'])==len(st['original'])==3
 assert st['samples']==st['original'],'Independent stateless prefixes differ byte-for-byte'
 reviewed.append({'seed':key[0],'gi':key[1],'decisions':st['decisions'],'normal_terminal':True,'independent_stateless_checks':3,'flags':[]})
result={'reviewed':datetime.datetime.now(datetime.timezone.utc).isoformat(),'source':r['source'],'test':r['test'],
 'all8_fresh_bounded_mode_games_pass':False,'physical_games':6,'games':reviewed,
 'decisions':sum(g['decisions'] for g in reviewed),'independent_stateless_prefixes':18,
 'viewer_replay_valve_positions':8192,'default_65536_viewer_gate_pass':False,
 'default_viewer_issue':'Seed8003/gi2/prefix10 exceeds3GiB in default manual-menu ordering expansion; preserved separately',
 'resource_stop_preserved':True,'generation_ready':False,
 'interpretation':'Only six complete bounded-mode games reviewed; two still owed. Resource stop on HOST disk reserve before pending7th independent samples finished. Default viewer, full8, production tie-break and generation gates remain OPEN.'}
q=O/'partial-reviewed.json';assert not q.exists();q.write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result))
