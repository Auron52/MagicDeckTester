"""Read-only current queue-held build/smoke and status-timer progress."""
import json,re,time
from pathlib import Path
root=Path('/workspaces/MagicDeckTester');base=root/'logs/CMC_Burn_mullgen/r5-shared-landing-20261215'
def read(p):
 for a in range(10):
  try:return json.loads(p.read_text())
  except json.JSONDecodeError:
   if a==9:raise
   time.sleep(.01)
r=read(base/'receipt.json');log=base/f"{r['phase']}.log";lines=log.read_text().splitlines() if log.exists() else []
rb=root/'build/scratch/claude-triple-fold/rb'
print(json.dumps({'observed':r.get('last_observed'),'stage':r['stage'],'phase':r['phase'],
 'memoryGB':round(r.get('committed_bytes',0)/1e9,2),'peakGB':round(r['peak_committed_bytes']/1e9,2),
 'ramGB':round(r.get('host_available_bytes',0)/1e9,2),'diskGB':round(r.get('host_disk_free_bytes',0)/1e9,2),
 'guard':r.get('guard_fired'),'tail':next((s[:220] for s in reversed(lines) if s.strip()),''),
 'timers':[read(rb/'observer-poll-20261214-1705-heartbeat.json')['last_fire'],read(rb/'standby-direct-observer-20261214-1745-heartbeat.json')['last_fire']]}))
