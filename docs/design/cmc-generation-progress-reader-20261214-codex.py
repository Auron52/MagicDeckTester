#!/usr/bin/env python3
"""Current CMC R5 generation observer; not a launcher or continuation scheduler.

Pins are specific to the 2026-12-14 active generation. Review forward before
using this after a stage or process transition. Owner checks require a separate
get_goal tool call; no Python code here can verify the conversation goal.
"""
import json,re,time
from pathlib import Path
b=Path('/workspaces/MagicDeckTester/build/scratch')
p=b/'codex-artifacts-20261214-r5-user-buckets/CMC_Burn/generate/receipt.json'
for n in range(10):
 try: r=json.loads(p.read_text());break
 except json.JSONDecodeError:
  if n==9: raise
  time.sleep(.01)
l=Path('/workspaces/MagicDeckTester/.claude/worktrees/coin-viewer-controls-codex/logs/CMC_Burn_mullgen/gen.log')
with l.open('rb') as f:
 f.seek(max(0,l.stat().st_size-131072));lines=f.read().decode(errors='replace').splitlines()
cut=max((i for i,x in enumerate(lines) if x.startswith('=== MULLIGAN PROFILE GEN SETTINGS ===')),default=0);lines=lines[cut:]
progress=next((x for x in reversed(lines) if '[keepgen]   continuous:' in x),next((x for x in reversed(lines) if 'continuous size-7:' in x),''))
monitor=next((x for x in reversed(lines) if '[keepgen]   monitor:' in x),'')
root=json.loads((b/'claude-triple-fold/rb/observer-poll-20261214-1705-heartbeat.json').read_text())
backup=json.loads((b/'claude-triple-fold/rb/standby-direct-observer-20261214-1745-heartbeat.json').read_text())
candidate=Path('/workspaces/MagicDeckTester/.claude/worktrees/coin-viewer-controls-codex/decks/CMC Burn/CMC Burn.keepmodel.exhaustive.profile.json')
pipeline_path=p.parent/'phase.log'
pipeline_tail=''
if pipeline_path.is_file():
 with pipeline_path.open('rb') as f:
  f.seek(max(0,pipeline_path.stat().st_size-8192));tail=f.read().decode(errors='replace').splitlines()
 pipeline_tail=next((x[:240] for x in reversed(tail) if x.strip()),'')
validation=None
ab_logs=list(l.parent.glob('ab_*_r[0-9]*.log'))
regression=l.parent/'regression.log'
if regression.is_file(): ab_logs.append(regression)
if ab_logs:
 active=max(ab_logs,key=lambda x:x.stat().st_mtime)
 match=re.fullmatch(r'ab_(keep|bottom_confounded|versus)_r(\d+)\.log',active.name)
 validation={'phase':active.stem,'log':str(active)}
 if match:
  mode={'bottom_confounded':'bottom'}.get(match[1],match[1])
  directory=l.parent.parent/f'keepmodel_exh_{mode}_CMC_Burn_r{match[2]}'
  batch=directory/'batch.log'
  complete=[]
  if batch.is_file():
   with batch.open('rb') as f:
    f.seek(max(0,batch.stat().st_size-65536));batch_lines=f.read().decode(errors='replace').splitlines()
   complete=[re.match(r's(\d+)@(\S+): played=(\d+)\b',x) for x in batch_lines]
   complete=[x.groups() for x in complete if x]
  seeds={}
  for seed,tag,games in complete: seeds.setdefault(seed,set()).add(tag)
  validation.update(completed_jobs=len(complete),completed_seed_pairs=sum(len(tags)==2 for tags in seeds.values()))
print(json.dumps({'observed':r.get('last_observed'),'stage':r.get('stage'),'guard':r.get('guard_fired'),'memoryGB':round(r.get('committed_bytes',0)/1e9,2),'ramGB':round(r.get('host_available_bytes',0)/1e9,2),'diskGB':round(r.get('host_disk_free_bytes',0)/1e9,2),'progress':progress,'monitor':monitor,'rootfire':root.get('last_fire'),'backupfire':backup.get('last_fire'),'candidate_profile_exists':candidate.is_file(),'pipeline_tail':pipeline_tail,'validation':validation}))

