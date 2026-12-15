#!/usr/bin/env python3
"""Current CMC R5 post-adoption / landing-preparation observer; not a launcher or continuation scheduler.

Pins are specific to the 2026-12-14 active generation. Review forward before
using this after a stage or process transition. Owner checks require a separate
get_goal tool call; no Python code here can verify the conversation goal.
"""
import json,datetime,subprocess,urllib.request,hashlib,time
from pathlib import Path
primary=Path('/workspaces/MagicDeckTester');native=primary/'.claude/worktrees/coin-viewer-controls-codex';rb=primary/'build/scratch/claude-triple-fold/rb'
now=datetime.datetime.now(datetime.timezone.utc)
root=json.loads((rb/'observer-poll-20261214-1705-heartbeat.json').read_text());standby=json.loads((rb/'standby-direct-observer-20261214-1745-heartbeat.json').read_text())
receipt=native/'logs/CMC_Burn_mullgen/r5-adoption-preparation-20261214/table-attribution-forward/receipt.json'
for attempt in range(10):
 try:r=json.loads(receipt.read_text());break
 except json.JSONDecodeError:
  if attempt==9:raise
  time.sleep(.01)
terminal=r['stage']=='CANONICAL_ATTRIBUTION_REPLAYS_COMPLETE_REQUIRES_RESIDUE_REVIEW'
assert r['stage'] in ('RUNNING','ARCHIVING_COMPLETE_TRACES','DECK_REPLAY_PRESERVED_REQUIRES_ALL_GAME_REVIEW') or terminal
assert not r.get('guard_fired')
if terminal: assert all(v['baselines_reproduced'] for v in r['decks'].values())
expected={4019788:'67159635',4095203:'68170506',110960:'70658088',361476:'75596317'}
if 'child_pid' in r: expected[r['child_pid']]=r['child_starttime']
processes={}
for pid,start in expected.items():
 path=Path(f'/proc/{pid}/stat')
 if (terminal and pid in (361476,r.get('child_pid'))) or (r['stage']=='ARCHIVING_COMPLETE_TRACES' and pid==r.get('child_pid')):
  s=path.read_text().split(') ',1)[1].split() if path.exists() else None
  assert s is None or s[19]!=start or s[0]=='Z','Retired canonical process still live'
  processes[str(pid)]={'live':False,'expected_retired':True,'original_starttime':start}
 else:
  s=path.read_text().split(') ',1)[1].split();assert s[19]==start and s[0]!='Z';processes[str(pid)]={'live':True,'state':s[0],'starttime':start}
for heartbeat,key in [(root,'observed'),(standby,'observed_at')]:assert (now-datetime.datetime.fromisoformat(heartbeat[key])).total_seconds()<60
assert r['stage'] in ('RUNNING','ARCHIVING_COMPLETE_TRACES','DECK_REPLAY_PRESERVED_REQUIRES_ALL_GAME_REVIEW','CANONICAL_ATTRIBUTION_REPLAYS_COMPLETE_REQUIRES_RESIDUE_REVIEW')
assert hashlib.sha256((native/'decks/CMC Burn/CMC Burn.buckets.json').read_bytes()).hexdigest()=='c213d2494ba45aed8dfeea3dc05eb56fa27bf9b1d931920458628f5745c3d58d'
git=lambda *a:subprocess.check_output(['git',*a],cwd=native,text=True).strip()
assert not git('status','--porcelain','--','src','test','scripts');trees={k:git('rev-parse','HEAD:'+k)for k in ['src','test','scripts']};assert trees=={'src':'c9aec00fb0c0af967049a904d9ab6256edc08f6b','test':'495dea9a5a3ec753dc39983c7e3ffe920bd78c25','scripts':'c16d6d71f731b1621d999ec47747821c9dcf47b0'}
refs=subprocess.check_output(['git','status','--porcelain','--','references'],cwd=primary,text=True).strip();assert not refs
p=Path('/workspaces/MagicDeckTester/build/scratch/cmc-adoption-attribution-r5-20261215')/(r['deck']+'.log');lines=p.read_text().splitlines() if p.exists() else [];progress=next((x for x in reversed(lines) if x.strip()),'')
record={'checked':now.isoformat(),'owner':'/root','goal':'active turn retained; separate get_goal verification','root_timer_fire':root['last_fire'],'standby_timer_fire':standby['last_fire'],'processes':processes,'root_heartbeat':root,'standby_heartbeat':standby,'completion_cell':1336,'exec_session':97694,'viewer_http':urllib.request.urlopen('http://localhost:8081',timeout=5).status,'primary_reference_changes':refs,'frozen_trees':trees,'adoption_attribution':{k:r.get(k)for k in ['stage','last_observed','committed_bytes','peak_committed_bytes','host_available_bytes','host_disk_free_bytes','guard_fired']},'latest_progress':progress,'rolling_backup_exists':(native/'decks/CMC Burn/CMC Burn.keepmodel.exhaustive.raw.json.journal.bak1').is_file(),'native_docs_head':git('rev-parse','HEAD'),'closed_host_wake_guarantee':False}
with (rb/'codex-root-ownership-checks.jsonl').open('a')as f:f.write(json.dumps(record)+'\n')
print(json.dumps({k:v for k,v in record.items()if k not in ['processes','root_heartbeat','standby_heartbeat']},indent=2))

