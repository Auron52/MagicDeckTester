from pathlib import Path
import collections,datetime,hashlib,json,os,re,subprocess,sys
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');d=s/'companion669';d.mkdir()
sys.path.insert(0,str(root/'scripts'));import mana_inplay as mi
assert '[doctest] Status: SUCCESS!' in (s/'companion669-unit.log').read_text()
binary=s/'mtg-i92-companion-report';meta=dict(status='RUNNING',driver_pid=os.getpid(),started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),binary_sha256=hashlib.sha256(binary.read_bytes()).hexdigest(),source_files=json.load(open(s/'companion668-source.json'))['files'],workers=2,small_lane_slots=2,rss_cap_gb=8,scope='New companion fee-drop bookkeeping: exact680 control games, then retained Beasts20 oracle games in old/new binaries. One pool per process-global binary/observer setting; no CPU comparison. Grove data remains original.',stages={})
def save():(d/'meta.json').write_text(json.dumps(meta,indent=2)+'\n')
save()
def run(stage,binary,jobs,oracle=False):
 p=d/stage;p.mkdir();(p/'manifest.json').write_text(json.dumps(dict(same_seed_inflight=0,jobs=jobs),indent=2)+'\n')
 env=dict(os.environ,MTG_RESOURCE_BOARD_CHECK='1',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1',MTG_FD_ORACLE='1')
 for k in list(env):
  if k.startswith(('MTG_P16','MTG_P17','MTG_AUGMENT_')) or k in ['MTG_MANA_ORACLE','MTG_AA_HOLD_EARLY_LIFE','MTG_EDF_HOLD_EARLY_UNTAPPERS']:env.pop(k,None)
 if oracle:env['MTG_MANA_ORACLE']='2'
 with (p/'batch.out').open('w') as o,(p/'batch.err').open('w') as e:
  proc=subprocess.Popen([str(binary),'--batch',str(p/'manifest.json'),'--threads','2','--game-log-dir',str(p/'wins')],cwd=root,env=env,stdout=o,stderr=e);meta['active_engine_pid']=proc.pid;meta['active_stage']=stage;save();rc=proc.wait()
 record=dict(engine_own_exit=rc);meta['stages'][stage]=record;save();assert rc==0,rc
 stats,rows=mi.read_results(str(p));assert all(mi.complete_job(j,stats,rows) for j in jobs)
 raw=(p/'batch.err').read_text();counts=collections.defaultdict(collections.Counter)
 for l in raw.splitlines():
  m=re.match(r'\[mana-oracle\] ([A-Z][A-Z-]+) .*?job=(\S+)',l)
  if m:counts[m[2]][m[1]]+=1
 record.update(jobs=len(jobs),games=len(stats),all_classes={k:dict(v) for k,v in counts.items()},fd_observations=[l for l in raw.splitlines() if '[fd-diverge]' in l],board_mismatches=raw.count('BOARD-CHECK MISMATCH'),enabler_mismatches=raw.count('ENABLER-CHECK MISMATCH'))
 assert not record['board_mismatches'] and not record['enabler_mismatches'];save();return stats,rows
try:
 jobs=json.load(open(s/'walk609.json'))['jobs'];stats,rows=run('controls',binary,jobs)
 prior={}
 for l in (s/'walk609.out').open():
  m=mi.JOBLINE.match(l.strip())
  if m:prior[m['job']]=m.groupdict()
 changes=[]
 for j in jobs:
  n=j['name']
  for field in ['played','avg','digest','units']:
   if rows[n][field]!=prior[n][field]:changes.append((n,field,prior[n][field],rows[n][field]))
  for ext in ['wins','units']:
   if (d/'controls/wins'/(n+'.'+ext)).read_bytes()!=(s/'walk609-wins'/(n+'.'+ext)).read_bytes():changes.append((n,ext))
 old_stats={}
 for l in (s/'walk609.err').open():
  if l.startswith('[mana-play]'):
   x=dict(re.findall(r'(\w+)=(\S+)',l));old_stats[(x['job'],int(x['ggi']))]=x
 for k,x in stats.items():
  if (x['wt'],x['fp'])!=(old_stats[k]['wt'],old_stats[k]['fp']):changes.append((k,'wt/fp'))
 meta['control_changes']=changes;save();assert not changes,changes[:4]
 source=json.load(open(root/'logs/mana-proto-a/audit597/manifest.json'))['jobs'];oj=[j for j in source if j['name'].startswith('beasts@')];assert len(oj)==2 and sum(j['games'] for j in oj)==20
 old,oldrows=run('old-oracle',s/'mtg-i91-pgo',oj,True);new,newrows=run('new-oracle',binary,oj,True)
 meta['oracle_control_changes']=[]
 for j in oj:
  n=j['name']
  for ext in ['wins','units']:
   if (d/'old-oracle/wins'/(n+'.'+ext)).read_bytes()!=(d/'new-oracle/wins'/(n+'.'+ext)).read_bytes():meta['oracle_control_changes'].append((n,ext))
  for gi in range(j['game_index'],j['game_index']+j['games']):
   if (old[(n,gi)]['wt'],old[(n,gi)]['fp'])!=(new[(n,gi)]['wt'],new[(n,gi)]['fp']):meta['oracle_control_changes'].append((n,gi,'wt/fp'))
 meta.update(status='COMPLETE',completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat());save();print('companion669 COMPLETE; controls',len(changes),'oracle changes',len(meta['oracle_control_changes']),'; inspect all report classes',flush=True)
except BaseException as e:meta.update(status='FAILED',error=repr(e));save();raise
