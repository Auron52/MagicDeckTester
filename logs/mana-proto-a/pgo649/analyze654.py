from pathlib import Path
import datetime, json, re, subprocess
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
meta=json.loads((s/'parity649-postprocess-failed.json').read_text())
assert meta['engine_own_exit']==0 and meta['status']=='FAILED'
meta.pop('error',None);meta.update(status='ANALYZING',original_driver_own_exit=1,analysis_repair='Missing optional walk_price on original flagOFF statistics; normalize only that absent field to zero and require it on every A game. No engine replay.',analysis_script='analyze654.py')
pgo=json.loads((s/'pgo648-meta.json').read_text())
jobs=json.loads((s/'parity649.json').read_text())['jobs']
combined={j['name']:j['name'][len('bound649-'):] for j in jobs if j['name'].startswith('bound649-')}
base=[j for j in jobs if j['name'] not in combined]
def save():(s/'parity649-meta.json').write_text(json.dumps(meta,indent=2)+'\n')
rx=re.compile(r'(?m)^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)')
def rows(n):return {m[1]:(int(m[2]),m[3],m[4],int(m[6])) for m in rx.finditer((s/(n+'.out')).read_text())}
old=rows('lazy644');now=rows('parity649');assert set(now)=={j['name'] for j in jobs} and set(old)=={j['name'] for j in base}
meta['summary_changes']=[dict(job=n,old=v,new=now[n]) for n,v in old.items() if v!=now[n]];meta['file_changes']=[]
meta['combined_changes']=[dict(on=n,off=p,old=now[p],new=now[n]) for n,p in combined.items() if now[n]!=now[p]]
for j in base:
 for ext in ['wins','units']:
  n=j['name']+'.'+ext
  if (s/'lazy644-wins'/n).read_bytes()!=(s/'parity649-wins'/n).read_bytes():meta['file_changes'].append(n)
for n,p in combined.items():
 for ext in ['wins','units']:
  if (s/'parity649-wins'/(n+'.'+ext)).read_bytes()!=(s/'parity649-wins'/(p+'.'+ext)).read_bytes():meta['file_changes'].append(n+'.'+ext)
def stats(n):
 result={}
 for line in (s/(n+'.err')).read_text().splitlines():
  if line.startswith('[mana-play] '):
   f=dict(re.findall(r'(\w+)=(\S+)',line));result[(f['job'],int(f['ggi']))]=f
 return result
a=stats('lazy644');b=stats('parity649');assert set(a)<=set(b) and len(b)==meta['games']
def observable(f):return (f['wt'],f['fp'],f.get('walk_price','0/0/0'))
for j in jobs:
 if j.get('flags',{}).get('MTG_MANA_SOLVER_AUGMENT',False) or j.get('flags',{}).get('MTG_MANA_SOLVER_PLAY',False):
  for gi in range(j['game_index'],j['game_index']+j['games']):assert 'walk_price' in b[(j['name'],gi)]
meta['stats_changes']=[dict(job=n,gi=gi) for (n,gi),f in a.items() if observable(f)!=observable(b[(n,gi)])]
meta['combined_stats_changes']=[dict(job=n,gi=gi) for (n,gi),f in b.items() if n in combined and observable(f)!=observable(b[(combined[n],gi)])]
raw=(s/'parity649.err').read_text();meta['board_mismatches']=raw.count('BOARD-CHECK MISMATCH');meta['enabler_mismatches']=raw.count('ENABLER-CHECK MISMATCH')
meta['fd_observations']=[dict(re.findall(r'(\w+)=(\S+)',line)) for line in raw.splitlines() if '[fd-diverge]' in line]
save();assert not any(meta[k] for k in ['summary_changes','combined_changes','file_changes','stats_changes','combined_stats_changes','board_mismatches','enabler_mismatches'])
assert subprocess.check_output(['git','rev-parse','HEAD:src'],text=True).strip()==pgo['source_tree']
assert not subprocess.check_output(['git','status','--porcelain','--','src'],text=True).strip()
meta.update(status='COMPLETE',completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat());save();print('parity649 own0 all1556exact Release/PGO plus1168combinedboundON exact',flush=True)
