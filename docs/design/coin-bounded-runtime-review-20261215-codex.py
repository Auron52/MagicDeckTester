"""Independent streaming audit of all8 completed bounded-mode scalar games.
No full65536 viewer-menu, quality, tiebreak, GT or generation authorization.
"""
import datetime,hashlib,importlib.util,json
from pathlib import Path
P=Path('/workspaces/MagicDeckTester');O=P/'logs/Coin_Flip_generation/r10-bounded-runtime-invariants-20261215'
r=json.loads((O/'receipt.json').read_text())
assert r['stage']=='COMPLETE_BOUNDED_8_GAME_INVARIANTS_DEFAULT_VIEWER_ISSUE_OPEN'
assert r['returncode']==0 and not r.get('guard_fired')
assert r['viewer_replay_valve_positions']==8192 and r['default_65536_viewer_gate_pass'] is False
assert O.is_symlink() and O.resolve()==Path(r['physical_output']).resolve()
for path,digest in r['pins'].items():
 with Path(path).open('rb') as f:assert hashlib.file_digest(f,'sha256').hexdigest()==digest,path
spec=importlib.util.spec_from_file_location('bounded_scalar_check',P/'.claude/worktrees/coin-forward-readiness-codex/scripts/play_invariants.py')
check=importlib.util.module_from_spec(spec);spec.loader.exec_module(check)
games=json.loads((O/'worker-results.json').read_text())
expected=[(base+gi,gi) for base in (7001,8001) for gi in range(4)]
assert [(g['seed'],g['gi']) for g in games]==expected
assert games==r['completed_games'] and not any(g['flags'] for g in games)
index={key:g for key,g in zip(expected,games)}
state={key:{'decisions':0,'terminal':0,'original':[],'samples':[]} for key in expected}
for line in (O/'protocol.jsonl').open():
 row=json.loads(line);key=(row['current_seed'],row['current_gi']);st=state[key];game=index[key]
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
 'all8_fresh_bounded_mode_games_pass':True,'physical_games':8,'games':reviewed,
 'decisions':sum(g['decisions'] for g in reviewed),'independent_stateless_prefixes':24,
 'viewer_replay_valve_positions':8192,'default_65536_viewer_gate_pass':False,
 'default_viewer_issue':'Seed8003/gi2/prefix10 exceeds3GiB in default manual-menu ordering expansion; preserved separately',
 'transport_stats':json.loads((O/'transport-stats.json').read_text()),'generation_ready':False,
 'interpretation':'Scalar rules/invariants pass only in established bounded reference-replay mode; production tie-break and initial GT acceptance still separate gates.'}
q=O/'bounded-reviewed.json';assert not q.exists();q.write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result))
