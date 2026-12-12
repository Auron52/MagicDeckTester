from pathlib import Path
import collections,datetime,hashlib,json,os,re,subprocess
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');binary=s/'mtg-i91-pgo'
jobs=[j for j in json.load(open(root/'logs/mana-proto-a/audit597/manifest.json'))['jobs'] if j['name'].startswith('anti_lifegain@')]
assert len(jobs)==2 and sum(j['games'] for j in jobs)==20
(s/'grove665.json').write_text(json.dumps(dict(same_seed_inflight=0,jobs=jobs),indent=2)+'\n')
meta=dict(status='RUNNING',driver_pid=os.getpid(),source_commit='98179ab7a',binary_sha256=hashlib.sha256(binary.read_bytes()).hexdigest(),started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),workers=2,small_lane_slots=2,rss_cap_gb=8,scope='Current PGO oracle red/green on exact retained Anti-Lifegain20-game manifest, original/A payer. Both data copies are scratch; root cards/deck inputs remain frozen. No CPU comparison.',two_pools_reason='The card database is process-global and cannot vary by batch job. Each data input uses one pooled20-game batch; baseline is checked before the staged data run.',arms={})
def save():(s/'grove665-meta.json').write_text(json.dumps(meta,indent=2)+'\n')
save();env=dict(os.environ,MTG_MANA_ORACLE='2',MTG_RESOURCE_BOARD_CHECK='1',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1')
for k in list(env):
 if k.startswith(('MTG_P16','MTG_P17','MTG_AUGMENT_','MTG_AA_HOLD','MTG_EDF_HOLD')):env.pop(k,None)
try:
 for arm,cardfile in [('baseline','grove665-original-cards.json'),('staged','grove665-cards.json')]:
  with (s/f'grove665-{arm}.out').open('w') as o,(s/f'grove665-{arm}.err').open('w') as e:
   p=subprocess.Popen([str(binary),'--batch',str(s/'grove665.json'),'--cards-json',str(s/cardfile),'--threads','2','--game-log-dir',str(s/f'grove665-{arm}-wins')],cwd=root,env=env,stdout=o,stderr=e)
   meta['active_engine_pid']=p.pid;meta['active_arm']=arm;save();rc=p.wait()
  r=dict(engine_own_exit=rc,cards_sha256=hashlib.sha256((s/cardfile).read_bytes()).hexdigest());meta['arms'][arm]=r;save();assert rc==0,rc
  raw=(s/f'grove665-{arm}.err').read_text();counts=collections.defaultdict(collections.Counter)
  for line in raw.splitlines():
   m=re.match(r'\[mana-oracle\] ([A-Z][A-Z-]+) .*?job=(\S+)',line)
   if m:counts[m[2]][m[1]]+=1
  r['all_classes']={j['name']:dict(counts[j['name']]) for j in jobs};r['board_mismatches']=raw.count('BOARD-CHECK MISMATCH');r['enabler_mismatches']=raw.count('ENABLER-CHECK MISMATCH');r['fd_observations']=[l for l in raw.splitlines() if '[fd-diverge]' in l]
  assert not r['board_mismatches'] and not r['enabler_mismatches']
  for j in jobs:
   n=j['name'];assert len((s/f'grove665-{arm}-wins'/(n+'.wins')).read_text().splitlines())==10
  if arm=='baseline':assert all(counts[j['name']]['ORACLE-GAP']==8 for j in jobs),r
  save();print('grove665',arm,'own0',json.dumps(r['all_classes']),flush=True)
 meta['outcome_work_changes']=[]
 for j in jobs:
  for ext in ('wins','units'):
   name=j['name']+'.'+ext
   if (s/'grove665-baseline-wins'/name).read_bytes()!=(s/'grove665-staged-wins'/name).read_bytes():meta['outcome_work_changes'].append(name)
 assert hashlib.sha256((root/'src/cards/data/cards.json').read_bytes()).hexdigest()==meta['arms']['baseline']['cards_sha256']
 meta.update(status='COMPLETE',completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat());save();print('grove665 COMPLETE; inspect classes and changes before applying data fix',flush=True)
except BaseException as e:
 meta.update(status='FAILED',error=repr(e));save();raise
